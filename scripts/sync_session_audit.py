#!/usr/bin/env python3
"""
SESSION.md / SESSION_H.md 全量无损审计、修复与补录脚本（零遗漏、零截断、严格 1-to-1 配对）

功能：
1. 扫描 /root/.agy/comm/queue.db 中所有涉及 cp_agy 的跨 AGY 工单（含入站/出站/deliveries），
   无截断完整写入或修复 [ticket:<task_id>]；
2. 扫描全部 CP 主会话 transcript_full.jsonl（默认覆盖 07bf4a4f 与 35247ac9）中的全部用户原始指令
   （USER_EXPLICIT）及其严格 1-to-1 对应的主智能体完整回复（本轮开始至下一条 USER_EXPLICIT 之间的
   全部非工具终端回复），按日期无损补录（< today -> SESSION_H.md，>= today -> SESSION.md）；
3. 零截断：绝不对用户指令、主智能体回复、工单报错或结单汇报做任何截断或改写；
4. 幂等运行：已记录的 [ticket:<id>] 与 [step:<N>] / [conv:<short>:step:<N>] 不重复写入。
"""
import argparse
import datetime
import json
import re
import sqlite3
from pathlib import Path

ROOT = Path("/data/dev/cp")
SESSION_HOT = ROOT / "SESSION.md"
SESSION_HIST = ROOT / "SESSION_H.md"
QUEUE_DB = Path("/root/.agy/comm/queue.db")
BRAIN_DIR = Path("/root/.agy/node1/.gemini/antigravity-cli/brain")
DEFAULT_CONVS = [
    "07bf4a4f-b4e5-42a0-a482-ba735a6138e5",
    "35247ac9-867f-4cbb-81d5-3a6f643de903",
]
LOCAL_TZ = datetime.timezone(datetime.timedelta(hours=11))


def to_local_dt(iso_str: str) -> tuple[str, str]:
    """Return (YYYY-MM-DD, YYYY-MM-DD HH:MM:SS) in local +11:00 timezone."""
    if not iso_str:
        now = datetime.datetime.now(LOCAL_TZ)
        return now.strftime("%Y-%m-%d"), now.strftime("%Y-%m-%d %H:%M:%S")
    s = iso_str.strip()
    if s.endswith("Z"):
        s = s[:-1] + "+00:00"
    try:
        dt = datetime.datetime.fromisoformat(s)
        if dt.tzinfo is None:
            dt_local = dt.replace(tzinfo=LOCAL_TZ)
        else:
            dt_local = dt.astimezone(LOCAL_TZ)
        return dt_local.strftime("%Y-%m-%d"), dt_local.strftime("%Y-%m-%d %H:%M:%S")
    except Exception:
        day = s[:10] if len(s) >= 10 else "2026-11-22"
        return day, s[:19].replace("T", " ")


def extract_user_body(raw: str) -> str:
    m = re.search(r"<USER_REQUEST>\s*(.*?)\s*</USER_REQUEST>", raw, re.S)
    return (m.group(1) if m else raw).strip()


def indent_quote(text: str) -> str:
    lines = text.splitlines() or [""]
    return "\n".join(f"  > {ln}" if ln.strip() else "  >" for ln in lines)


def load_transcript_turns(conv_id: str, tpath: Path):
    """Extract chronological (conv_short, step_index, local_day, local_ts, user_body, full_reply)."""
    if not tpath.exists():
        return []
    conv_short = conv_id[:8]
    steps = []
    with tpath.open("r", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            try:
                steps.append(json.loads(line))
            except Exception:
                continue

    turns = []
    for i, obj in enumerate(steps):
        if obj.get("type") == "USER_INPUT" and obj.get("source") == "USER_EXPLICIT":
            step_idx = obj.get("step_index")
            day, ts = to_local_dt(obj.get("created_at", ""))
            body = extract_user_body(obj.get("content", ""))
            if not body:
                continue
            # Collect ALL terminal PLANNER_RESPONSEs (no tool_calls & non-empty content)
            # strictly between THIS USER_EXPLICIT and the NEXT USER_EXPLICIT,
            # ignoring post-cron / subagent noise only if we already have replies?
            # Actually, keeping every terminal reply strictly before the next USER_EXPLICIT
            # ensures async build completions & final reports for THIS prompt are never lost,
            # while NEVER crossing into another user prompt's reply!
            terminal_replies = []
            fallback_reply = ""
            for j in range(i + 1, len(steps)):
                nxt = steps[j]
                if nxt.get("type") == "USER_INPUT" and nxt.get("source") == "USER_EXPLICIT":
                    break
                if nxt.get("type") == "PLANNER_RESPONSE":
                    c = (nxt.get("content") or "").strip()
                    has_tools = bool(nxt.get("tool_calls"))
                    if c:
                        if not fallback_reply:
                            fallback_reply = c
                        if not has_tools:
                            terminal_replies.append(c)
            if terminal_replies:
                reply = "\n\n---\n\n".join(terminal_replies)
            else:
                reply = fallback_reply
            turns.append((conv_short, step_idx, day, ts, body, reply))
    return turns


def load_queue_tickets(db_path: Path):
    if not db_path.exists():
        return []
    conn = sqlite3.connect(str(db_path))
    cur = conn.cursor()
    cur.execute(
        """
        SELECT task_id, project, category, created_by, status, created_at, resolved_at, error_msg, note
        FROM tasks
        WHERE target_agy_json LIKE '%cp_agy%'
           OR created_by = 'cp_agy'
           OR task_id IN (SELECT DISTINCT task_id FROM deliveries WHERE target_agent = 'cp_agy')
           OR project IN ('bun', 'capsurf')
        ORDER BY created_at ASC
        """
    )
    rows = cur.fetchall()
    conn.close()
    return rows


def format_ticket_entry(row) -> tuple[str, str]:
    task_id, project, category, created_by, status, created_at, resolved_at, error_msg, note = row
    day, ts = to_local_dt(created_at or "")
    err_full = (error_msg or "(无报错摘要)").strip()
    note_full = (note or "(处理中/未填写结单备注)").strip()
    entry = (
        f"### {day}（跨 AGY 协作工单：`{task_id}`）[ticket:{task_id}]\n"
        f"- **工单来源**：`{created_by}`（项目 `{project}` / 分类 `{category}`） | 创建：`{ts}` | 状态：`{status}` | 结单：`{resolved_at or '进行中'}`\n"
        f"- **原始需求/报错全文**：\n"
        f"{indent_quote(err_full)}\n"
        f"- **完整结单与处理汇报**：\n"
        f"{indent_quote(note_full)}"
    )
    return day, entry


def format_turn_entry(conv_short: str, step_idx: int, day: str, ts: str, body: str, reply: str) -> str:
    marker = f"[step:{step_idx}]" if conv_short == "07bf4a4f" else f"[conv:{conv_short}:step:{step_idx}]"
    reply_full = (reply or "(正在执行/待本轮结束落盘)").strip()
    return (
        f"### {day}（用户原始指令与完整回复 {ts}）{marker}\n"
        f"- **用户完整原始指令**：\n"
        f"{indent_quote(body)}\n"
        f"- **完整回复与执行汇报**：\n"
        f"{indent_quote(reply_full)}"
    )


def append_entries(target: Path, entries: list[str]):
    if not entries:
        return
    orig = target.read_text(encoding="utf-8")
    sep = "\n\n" if orig and not orig.endswith("\n\n") else ("\n" if orig and not orig.endswith("\n") else "")
    if orig.endswith("\n") and not orig.endswith("\n\n"):
        sep = "\n"
    payload = "\n\n".join(entries) + "\n"
    target.write_text(orig + sep + payload, encoding="utf-8")


def repair_existing_tickets(target: Path, ticket_map: dict[str, tuple]) -> int:
    """In-place replace truncated/stale [ticket:<id>] sections with 100% verbatim full content."""
    text = target.read_text(encoding="utf-8")
    lines = text.splitlines(keepends=True)
    out_parts = []
    cur = []
    repaired = 0

    def flush(sec_lines: list[str]):
        nonlocal repaired
        if not sec_lines:
            return
        sec = "".join(sec_lines)
        m = re.search(r"\[ticket:([^\]]+)\]", sec_lines[0])
        if m:
            tid = m.group(1)
            if tid in ticket_map and ("...(截断)" in sec or "（略）" in sec):
                _, new_sec = format_ticket_entry(ticket_map[tid])
                repaired += 1
                out_parts.append(new_sec + "\n\n")
                return
        out_parts.append(sec)

    for ln in lines:
        if ln.startswith("### "):
            flush(cur)
            cur = [ln]
        else:
            cur.append(ln)
    flush(cur)
    if repaired > 0:
        target.write_text("".join(out_parts).rstrip("\n") + "\n", encoding="utf-8")
    return repaired


def main():
    parser = argparse.ArgumentParser(description="Audit and losslessly backfill SESSION.md & SESSION_H.md.")
    parser.add_argument("--convs", nargs="+", default=DEFAULT_CONVS, help="Conversation IDs to audit.")
    parser.add_argument("--today", type=str, default=datetime.datetime.now(LOCAL_TZ).strftime("%Y-%m-%d"))
    parser.add_argument("--check", action="store_true", help="Only audit and print missing counts without writing.")
    parser.add_argument("--repair-tickets", action="store_true", help="Replace truncated [ticket:ID] entries with verbatim full text.")
    args = parser.parse_args()

    tickets = load_queue_tickets(QUEUE_DB)
    ticket_map = {row[0]: row for row in tickets}

    if args.repair_tickets and not args.check:
        r_hist = repair_existing_tickets(SESSION_HIST, ticket_map)
        r_hot = repair_existing_tickets(SESSION_HOT, ticket_map)
        print(f"[REPAIR_TICKETS_OK] restored verbatim full text: SESSION_H.md={r_hist}, SESSION.md={r_hot}")

    combined = SESSION_HOT.read_text(encoding="utf-8") + "\n" + SESSION_HIST.read_text(encoding="utf-8")

    # 1. Audit & format missing queue.db tickets (verbatim, zero truncation)
    hist_ticket_entries = []
    hot_ticket_entries = []
    for row in tickets:
        task_id = row[0]
        if f"[ticket:{task_id}]" in combined or task_id in combined:
            continue
        day, entry = format_ticket_entry(row)
        if day < args.today:
            hist_ticket_entries.append(entry)
        else:
            hot_ticket_entries.append(entry)

    # 2. Audit & format missing verbatim USER_EXPLICIT turns across ALL main conversations
    all_turns = []
    for conv_id in args.convs:
        tpath = BRAIN_DIR / conv_id / ".system_generated" / "logs" / "transcript_full.jsonl"
        all_turns.extend(load_transcript_turns(conv_id, tpath))

    hist_user_entries = []
    hot_user_entries = []
    for conv_short, step_idx, day, ts, body, reply in all_turns:
        marker = f"[step:{step_idx}]" if conv_short == "07bf4a4f" else f"[conv:{conv_short}:step:{step_idx}]"
        if marker in combined:
            continue
        entry = format_turn_entry(conv_short, step_idx, day, ts, body, reply)
        if day < args.today:
            hist_user_entries.append(entry)
        else:
            hot_user_entries.append(entry)

    trunc_hot = len(re.findall(r"\.\.\.\s*\(截断\)", SESSION_HOT.read_text(encoding="utf-8")))
    trunc_hist = len(re.findall(r"\.\.\.\s*\(截断\)", SESSION_HIST.read_text(encoding="utf-8")))

    print(
        f"[AUDIT] tickets_total={len(tickets)} missing_tickets={len(hist_ticket_entries) + len(hot_ticket_entries)} "
        f"(hist={len(hist_ticket_entries)}, hot={len(hot_ticket_entries)}) | "
        f"user_turns_total={len(all_turns)} missing_user_turns={len(hist_user_entries) + len(hot_user_entries)} "
        f"(hist={len(hist_user_entries)}, hot={len(hot_user_entries)}) | "
        f"truncations=(hot={trunc_hot}, hist={trunc_hist})"
    )

    if args.check:
        return

    append_entries(SESSION_HIST, hist_ticket_entries + hist_user_entries)
    append_entries(SESSION_HOT, hot_ticket_entries + hot_user_entries)
    print(
        f"[BACKFILL_OK] SESSION_H.md += {len(hist_ticket_entries)} tickets + {len(hist_user_entries)} user cmds | "
        f"SESSION.md += {len(hot_ticket_entries)} tickets + {len(hot_user_entries)} user cmds"
    )


if __name__ == "__main__":
    main()
