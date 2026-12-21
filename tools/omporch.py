#!/usr/bin/env python3
"""SharkOS 24h Multi-Session AI Orchestrator (adapted from rekkit's `make omporch`).

Runs three separate fresh AI sessions per iteration (same model/CLI, isolated context):
  1. PLANNER  — reads raw natural-language TASK + docs/omporch_api.md + handoff.md
                and produces plan.json (exact SharkOS serial API commands & success checks).
  2. EXECUTOR — executes plan.json against the ESP32-S3 over serial (or via agent CLI),
                logging raw observations to journal.log / hits.jsonl / exec_report.md.
  3. REFINER  — reads TASK + plan.json + exec_report.md + recent journal.log, decides
                status (done | continue | blocked), and updates handoff.md + next_strategy.md
                for the next fresh PLANNER session.

No strict task parser is used: the AI reads the raw natural-language TASK directly
and decides its own plan of attack against docs/omporch_api.md.

Configure the agent CLI with --ai-cmd or env OMPORCH_AI_CMD, e.g.:
  OMPORCH_AI_CMD="omp -p"           # reads prompt from stdin, prints response
  OMPORCH_AI_CMD="claude -p"
  OMPORCH_AI_CMD="codex exec"

If no AI CLI is configured or available, each role writes its exact prompt file under
target/omporch/<task_id>/prompts/ so another agent session can pick it up directly,
and the executor can still run any existing plan.json against the ESP32-S3.
"""

from __future__ import annotations

import argparse
import datetime as dt
import json
import os
import re
import shlex
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_hw_tests import SimpleSerial, detect_esp32_port  # noqa: E402

REPO_ROOT = Path(__file__).resolve().parent.parent
API_DOC = REPO_ROOT / "docs" / "omporch_api.md"


def utc_now() -> str:
    return dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def make_task_id(task: str, explicit: str | None) -> str:
    if explicit:
        return re.sub(r"[^a-zA-Z0-9._-]", "-", explicit)[:48]
    slug = re.sub(r"[^a-z0-9]+", "-", (task or "task").lower()).strip("-")[:40]
    return slug or "task"


def read_text(path: Path, max_chars: int = 12000) -> str:
    if not path.exists():
        return ""
    txt = path.read_text(encoding="utf-8", errors="replace")
    return txt[-max_chars:] if len(txt) > max_chars else txt


def extract_json_block(text: str) -> dict | None:
    """Extract the last JSON object from an AI session response."""
    fenced = re.findall(r"```(?:json)?\s*(\{.*?\})\s*```", text, flags=re.DOTALL)
    for blob in reversed(fenced):
        try:
            obj = json.loads(blob)
            if isinstance(obj, dict):
                return obj
        except json.JSONDecodeError:
            continue
    start = text.find("{")
    end = text.rfind("}")
    if start >= 0 and end > start:
        try:
            obj = json.loads(text[start : end + 1])
            if isinstance(obj, dict):
                return obj
        except json.JSONDecodeError:
            pass
    return None


class OmporchSessionLoop:
    def __init__(self, args: argparse.Namespace) -> None:
        self.args = args
        self.task = args.task.strip()
        self.task_id = make_task_id(self.task, args.task_id)
        self.out_dir = REPO_ROOT / "target" / "omporch" / self.task_id
        self.prompts_dir = self.out_dir / "prompts"
        self.out_dir.mkdir(parents=True, exist_ok=True)
        self.prompts_dir.mkdir(parents=True, exist_ok=True)

        self.state_path = self.out_dir / "state.json"
        self.handoff_path = self.out_dir / "handoff.md"
        self.strategy_path = self.out_dir / "next_strategy.md"
        self.plan_path = self.out_dir / "plan.json"
        self.exec_report_path = self.out_dir / "exec_report.md"
        self.journal_path = self.out_dir / "journal.log"
        self.hits_path = self.out_dir / "hits.jsonl"
        self.ai_cmd = args.ai_cmd or os.environ.get("OMPORCH_AI_CMD", "").strip()
        self.state = self._load_or_init_state()

    def _load_or_init_state(self) -> dict:
        if self.state_path.exists() and not self.args.reset:
            try:
                data = json.loads(self.state_path.read_text(encoding="utf-8"))
                if data.get("task") == self.task:
                    return data
            except (OSError, json.JSONDecodeError):
                pass
        now = time.time()
        return {
            "task_id": self.task_id,
            "task": self.task,
            "status": "running",
            "started_at": utc_now(),
            "started_epoch": now,
            "deadline_epoch": now + self.args.max_hours * 3600.0,
            "max_hours": self.args.max_hours,
            "port": self.args.port or "",
            "iteration": 0,
            "ai_cmd": self.ai_cmd,
            "hits": 0,
            "last_role": "",
            "last_error": "",
            "updated_at": utc_now(),
        }

    def journal(self, msg: str) -> None:
        line = f"[{utc_now()}] {msg}"
        print(line, flush=True)
        with self.journal_path.open("a", encoding="utf-8") as fh:
            fh.write(line + "\n")

    def save_state(self) -> None:
        self.state["updated_at"] = utc_now()
        self.state_path.write_text(json.dumps(self.state, indent=2) + "\n", encoding="utf-8")
        if not self.handoff_path.exists():
            self.write_handoff("Initial handoff created. Waiting for first planner session.")

    def write_handoff(self, notes: str) -> None:
        remaining_h = max(0.0, (self.state["deadline_epoch"] - time.time()) / 3600.0)
        resume_cmd = (
            f'make omporch TASK="{self.task}" '
            f"PORT={self.state.get('port') or '<auto>'} HOURS={self.args.max_hours}"
        )
        content = (
            f"# SharkOS Omporch Handoff — `{self.task_id}`\n\n"
            f"- **Status:** `{self.state['status']}`\n"
            f"- **Task (raw natural language):** {self.task}\n"
            f"- **Port:** `{self.state.get('port') or 'unassigned'}`\n"
            f"- **Iteration:** `{self.state['iteration']}`\n"
            f"- **Last role:** `{self.state.get('last_role') or 'none'}`\n"
            f"- **Time remaining:** `{remaining_h:.2f} h` (started `{self.state['started_at']}`)\n"
            f"- **Hits logged:** `{self.state['hits']}`\n"
            f"- **AI CLI:** `{self.ai_cmd or 'external/manual session'}`\n"
            f"- **Last error:** `{self.state['last_error'] or 'none'}`\n\n"
            f"## Notes\n\n{notes.strip()}\n\n"
            f"## Resume Command\n\n```bash\n{resume_cmd}\n```\n\n"
            f"## Artifacts\n\n"
            f"- `state.json` — loop status & deadline\n"
            f"- `plan.json` — latest PLANNER session output\n"
            f"- `exec_report.md` — latest EXECUTOR session report\n"
            f"- `next_strategy.md` — latest REFINER guidance for next PLANNER\n"
            f"- `journal.log` — append-only timestamped log\n"
            f"- `hits.jsonl` — evidence lines captured by EXECUTOR\n"
            f"- `prompts/` — exact isolated prompts for planner, executor, and refiner\n"
            f"- API doc: `docs/omporch_api.md`\n"
        )
        self.handoff_path.write_text(content, encoding="utf-8")

    def invoke_fresh_agent(self, role: str, prompt: str) -> str | None:
        """Spawn a fresh isolated agent session via OMPORCH_AI_CMD (stdin -> stdout)."""
        it = self.state["iteration"]
        prompt_file = self.prompts_dir / f"iter{it:03d}_{role}.md"
        prompt_file.write_text(prompt, encoding="utf-8")
        self.state["last_role"] = role
        self.save_state()

        if not self.ai_cmd:
            self.journal(f"[{role}] No OMPORCH_AI_CMD set — wrote prompt to {prompt_file}")
            return None

        self.journal(f"[{role}] Starting fresh AI session via: {self.ai_cmd}")
        try:
            proc = subprocess.run(
                shlex.split(self.ai_cmd),
                input=prompt,
                text=True,
                capture_output=True,
                timeout=self.args.role_timeout_s,
                cwd=str(REPO_ROOT),
                encoding="utf-8",
                errors="replace",
            )
            out_file = self.prompts_dir / f"iter{it:03d}_{role}.out.md"
            out_file.write_text(proc.stdout or proc.stderr, encoding="utf-8")
            if proc.returncode != 0:
                self.journal(f"[{role}] exited rc={proc.returncode} (see {out_file})")
                return None
            return proc.stdout
        except Exception as exc:  # noqa: BLE001
            self.journal(f"[{role}] invocation failed: {exc}")
            return None

    def run_planner(self) -> dict | None:
        api = read_text(API_DOC, 10000)
        handoff = read_text(self.handoff_path, 4000)
        strategy = read_text(self.strategy_path, 3000)
        prompt = (
            "You are the **PLANNER** agent in a fresh, isolated session.\n"
            "Read the user's raw natural-language task and the SharkOS Serial API doc below.\n"
            "Decide a concrete plan of attack using ONLY commands documented in the API.\n"
            "Do NOT execute anything. Respond with a single JSON code block:\n\n"
            "```json\n"
            "{\n"
            '  "rationale": "why this sequence attacks the task",\n'
            '  "match_hint": "what evidence in serial output counts as a hit",\n'
            '  "steps": [\n'
            '    {"label": "short name", "command": "serial line or JSON command", "stop_command": "optional stop line", "dwell_s": 4}\n'
            "  ]\n"
            "}\n"
            "```\n\n"
            f"## Task (raw)\n{self.task}\n\n"
            f"## Refiner Strategy from Previous Iteration\n{strategy or '(first iteration)'}\n\n"
            f"## Current Handoff\n{handoff}\n\n"
            f"## SharkOS API Reference (docs/omporch_api.md)\n{api}\n"
        )
        reply = self.invoke_fresh_agent("planner", prompt)
        if reply:
            plan = extract_json_block(reply)
            if plan and isinstance(plan.get("steps"), list):
                self.plan_path.write_text(json.dumps(plan, indent=2) + "\n", encoding="utf-8")
                self.journal(f"[planner] Wrote plan.json with {len(plan['steps'])} step(s)")
                return plan
            self.journal("[planner] Reply did not contain a valid plan JSON block.")
        if self.plan_path.exists():
            try:
                plan = json.loads(self.plan_path.read_text(encoding="utf-8"))
                self.journal(f"[planner] Using existing plan.json ({len(plan.get('steps', []))} step(s))")
                return plan
            except (OSError, json.JSONDecodeError):
                pass
        return None

    def run_executor(self, ser: SimpleSerial | None, plan: dict) -> str:
        """Execute plan.json steps over serial (and optionally ask an executor agent to summarize)."""
        steps = plan.get("steps", [])
        it = self.state["iteration"]
        findings: list[str] = [f"# Executor Report — Iteration {it} ({utc_now()})", "", f"**Rationale:** {plan.get('rationale', '')}", ""]

        if ser is None:
            findings.append("No serial connection open; plan was prepared but not run against hardware.")
            report = "\n".join(findings) + "\n"
            self.exec_report_path.write_text(report, encoding="utf-8")
            return report

        for idx, step in enumerate(steps, 1):
            if time.time() >= self.state["deadline_epoch"]:
                findings.append(f"- Step {idx}: skipped (24h deadline reached)")
                break
            label = str(step.get("label") or f"step-{idx}")
            cmd = step.get("command", "")
            cmd_line = json.dumps(cmd) if isinstance(cmd, dict) else str(cmd)
            stop_cmd = step.get("stop_command") or ""
            dwell_s = float(step.get("dwell_s", 4.0))

            self.journal(f"[executor] Step {idx}/{len(steps)} {label}: {cmd_line} ({dwell_s}s)")
            ser.write_line(cmd_line)
            t0 = time.time()
            lines: list[str] = []
            while time.time() - t0 < dwell_s:
                raw = ser.read_line(0.35)
                if not raw:
                    continue
                ls = raw.strip()
                if ls:
                    lines.append(ls)
            if stop_cmd:
                ser.write_line(str(stop_cmd))
                time.sleep(0.25)

            sample = lines[:8]
            findings.append(f"## Step {idx}: `{label}`")
            findings.append(f"- Command: `{cmd_line}`")
            findings.append(f"- Lines captured: `{len(lines)}`")
            if sample:
                findings.append("- Sample:")
                for s_line in sample:
                    findings.append(f"  - `{s_line[:220]}`")
            findings.append("")

        report = "\n".join(findings) + "\n"
        self.exec_report_path.write_text(report, encoding="utf-8")

        # Also let an isolated EXECUTOR AI session inspect the raw report & flag hits if AI CLI is configured.
        exec_prompt = (
            "You are the **EXECUTOR** agent in a fresh, isolated session.\n"
            "Inspect the raw ESP32 serial execution report against the task and plan.\n"
            "Record any notable observations or hits concisely. Output a JSON block if you found evidence:\n"
            '```json\n{"hits": [{"evidence": "...", "confidence": "high|medium|low"}], "summary": "..."}\n```\n\n'
            f"## Task (raw)\n{self.task}\n\n"
            f"## Plan\n```json\n{json.dumps(plan, indent=2)}\n```\n\n"
            f"## Raw Execution Report\n{report}\n"
        )
        reply = self.invoke_fresh_agent("executor", exec_prompt)
        if reply:
            parsed = extract_json_block(reply)
            if parsed and isinstance(parsed.get("hits"), list):
                for h in parsed["hits"]:
                    self.state["hits"] += 1
                    with self.hits_path.open("a", encoding="utf-8") as fh:
                        fh.write(json.dumps({"ts": utc_now(), "iteration": it, **h}) + "\n")
                report += f"\n## Executor Agent Analysis\n{parsed.get('summary', reply[:1500])}\n"
                self.exec_report_path.write_text(report, encoding="utf-8")
        return report

    def run_refiner(self, plan: dict, exec_report: str) -> str:
        """Fresh REFINER session judges progress and writes next_strategy.md + handoff.md."""
        journal_tail = read_text(self.journal_path, 3000)
        prompt = (
            "You are the **REFINER** agent in a fresh, isolated session.\n"
            "You did NOT write the plan and did NOT run the commands.\n"
            "Critique what happened, note dead ends, and propose how the next fresh PLANNER\n"
            "session should refine the approach (different bands, modulations, dwell times, or commands).\n"
            "Respond with a single JSON code block:\n\n"
            "```json\n"
            "{\n"
            '  "status": "continue | done | blocked",\n'
            '  "handoff_notes": "concise factual notes for the next agent",\n'
            '  "next_strategy": "concrete adjustment for the next PLANNER session"\n'
            "}\n"
            "```\n\n"
            f"## Task (raw)\n{self.task}\n\n"
            f"## Plan Executed\n```json\n{json.dumps(plan, indent=2)}\n```\n\n"
            f"## Executor Report\n{exec_report}\n\n"
            f"## Recent Journal\n{journal_tail}\n"
        )
        reply = self.invoke_fresh_agent("refiner", prompt)
        if reply:
            parsed = extract_json_block(reply)
            if parsed:
                status = str(parsed.get("status") or "continue").lower()
                if status not in ("continue", "done", "blocked"):
                    status = "continue"
                notes = str(parsed.get("handoff_notes") or "").strip()
                strategy = str(parsed.get("next_strategy") or "").strip()
                self.strategy_path.write_text(strategy + "\n", encoding="utf-8")
                self.state["status"] = "done" if status == "done" else ("blocked" if status == "blocked" else "running")
                self.write_handoff(notes or "Refiner completed iteration.")
                self.journal(f"[refiner] status={status}")
                return status

        self.write_handoff(
            f"Iteration {self.state['iteration']} executed. Waiting for refiner session "
            f"(see `{self.prompts_dir.name}/iter{self.state['iteration']:03d}_refiner.md`)."
        )
        return "awaiting_agent"

    def run(self) -> int:
        if self.args.status:
            self.save_state()
            print(self.handoff_path.read_text(encoding="utf-8"))
            return 0

        port = self.args.port or detect_esp32_port()
        self.state["port"] = port or ""
        self.save_state()
        self.journal(
            f"Starting omporch task_id={self.task_id} max_hours={self.args.max_hours} "
            f"port={port or 'none'} ai_cmd={self.ai_cmd or '(prompt-handoff mode)'}"
        )

        ser: SimpleSerial | None = None
        if port:
            try:
                ser = SimpleSerial(port, self.args.baud)
                ser.drain()
            except Exception as exc:  # noqa: BLE001
                self.state["last_error"] = f"serial open failed: {exc}"
                self.journal(self.state["last_error"])
                ser = None

        try:
            while time.time() < self.state["deadline_epoch"]:
                self.state["iteration"] += 1
                self.save_state()
                self.journal(f"=== Iteration {self.state['iteration']} ===")

                plan = self.run_planner()
                if not plan:
                    self.state["status"] = "awaiting_planner"
                    self.write_handoff(
                        f"Fresh PLANNER prompt written to `prompts/iter{self.state['iteration']:03d}_planner.md`. "
                        "Provide `plan.json` or set `OMPORCH_AI_CMD` to run autonomously."
                    )
                    return 0

                exec_report = self.run_executor(ser, plan)
                decision = self.run_refiner(plan, exec_report)
                if decision == "done":
                    self.journal("Task marked DONE by refiner.")
                    return 0
                if decision == "blocked":
                    self.journal("Task marked BLOCKED by refiner.")
                    return 2
                if decision == "awaiting_agent" or self.args.once:
                    self.journal("Stopping after single iteration (--once or awaiting external AI session).")
                    return 0

            self.state["status"] = "deadline_reached"
            self.write_handoff("Reached max runtime without completion.")
            return 1
        except KeyboardInterrupt:
            self.state["status"] = "interrupted"
            self.write_handoff("Interrupted by user. Safe to resume.")
            return 130
        finally:
            if ser is not None:
                try:
                    ser.write_line("subghz.read.stop")
                except Exception:  # noqa: BLE001
                    pass
                ser.close()


def main() -> int:
    ap = argparse.ArgumentParser(description="SharkOS 24h multi-session AI orchestrator (omporch)")
    ap.add_argument("--task", required=True, help="Raw natural-language goal (no strict syntax)")
    ap.add_argument("--task-id", default=None, help="Optional folder name under target/omporch/")
    ap.add_argument("--port", default=None, help="Serial port (e.g. COM4 or /dev/cu.usbmodem*)")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--max-hours", type=float, default=24.0)
    ap.add_argument("--ai-cmd", default=None, help="Agent CLI command (reads prompt on stdin, e.g. 'omp -p')")
    ap.add_argument("--role-timeout-s", type=int, default=300)
    ap.add_argument("--once", action="store_true", help="Run one planner->executor->refiner cycle")
    ap.add_argument("--reset", action="store_true", help="Reset saved state for this task")
    ap.add_argument("--status", action="store_true", help="Print current handoff summary and exit")
    args = ap.parse_args()
    return OmporchSessionLoop(args).run()


if __name__ == "__main__":
    raise SystemExit(main())
