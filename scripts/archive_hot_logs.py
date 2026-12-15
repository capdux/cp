#!/usr/bin/env python3
"""
一次性/可复用热日志无损滚动归档脚本：
将 SESSION.md / CHANGELOG.md / DEVLOG.md 中早于今日（--today）的条目无损追加至对应的 *_H.md 末尾，
热文件仅保留今日（>= today）活跃记录（或通过 --keep N 保留末尾 N 条），确保 100% 零内容丢失。
"""
import argparse
import datetime
import re
from pathlib import Path

ROOT = Path("/data/dev/cp")
DATE_RE = re.compile(r"(20\d{2}-\d{2}-\d{2})")


def split_sections(text: str, heading_prefix: str):
    lines = text.splitlines(keepends=True)
    header_lines = []
    sections = []
    current = []
    in_sections = False
    for line in lines:
        if line.startswith(heading_prefix):
            in_sections = True
            if current:
                sections.append("".join(current))
            current = [line]
        else:
            if not in_sections:
                header_lines.append(line)
            else:
                current.append(line)
    if current:
        sections.append("".join(current))
    return "".join(header_lines), sections


def extract_section_date(section: str) -> str | None:
    first_line = section.splitlines()[0] if section else ""
    m = DATE_RE.search(first_line)
    return m.group(1) if m else None


def archive_file(
    hot_name: str,
    hist_name: str,
    heading_prefix: str,
    today: str | None,
    keep: int | None,
    dry_run: bool = False,
) -> tuple[int, int, int]:
    hot_path = ROOT / hot_name
    hist_path = ROOT / hist_name
    hot_text = hot_path.read_text(encoding="utf-8")
    hist_text = hist_path.read_text(encoding="utf-8")

    header, sections = split_sections(hot_text, heading_prefix)
    total = len(sections)
    if total == 0:
        return 0, 0, 0

    if keep is not None:
        if total <= keep:
            return total, total, 0
        archive_sections = sections[:-keep]
        keep_sections = sections[-keep:]
    else:
        assert today is not None
        archive_sections = []
        keep_sections = []
        for sec in sections:
            sec_date = extract_section_date(sec)
            if sec_date is not None and sec_date >= today:
                keep_sections.append(sec)
            else:
                archive_sections.append(sec)

    # 严格零内容丢失校验：条目总数 + 逐字节全量一致（绝不截断、绝不丢弃）
    assert len(keep_sections) + len(archive_sections) == total, f"{hot_name} section count mismatch"
    assert sorted(keep_sections + archive_sections) == sorted(sections), f"{hot_name} content integrity mismatch"

    if not archive_sections:
        return total, len(keep_sections), 0

    archived_payload = "".join(archive_sections).strip("\n")
    if archived_payload:
        if not hist_text:
            sep = ""
        elif hist_text.endswith("\n\n"):
            sep = ""
        elif hist_text.endswith("\n"):
            sep = "\n"
        else:
            sep = "\n\n"
        new_hist = hist_text + sep + archived_payload + "\n"
    else:
        new_hist = hist_text

    # 更新热文件头部日期（若存在 "# ... - YYYY-MM-DD (热数据)"）
    updated_header = header
    if today and updated_header:
        updated_header = re.sub(
            r"(-\s*)20\d{2}-\d{2}-\d{2}(\s*\(热数据\))",
            rf"\g<1>{today}\g<2>",
            updated_header,
            count=1,
        )

    keep_body = "".join(keep_sections).lstrip("\n")
    if updated_header.strip():
        new_hot = updated_header.rstrip("\n") + "\n\n" + keep_body
    else:
        new_hot = keep_body
    if new_hot and not new_hot.endswith("\n"):
        new_hot += "\n"

    # 二次校验：历史文件必须严格以原内容为前缀，绝不修改或删除任何旧归档记录
    assert new_hist.startswith(hist_text), f"{hist_name} existing history mutated!"

    if not dry_run:
        hist_path.write_text(new_hist, encoding="utf-8")
        hot_path.write_text(new_hot, encoding="utf-8")
    return total, len(keep_sections), len(archive_sections)


def main():
    parser = argparse.ArgumentParser(
        description="Losslessly archive older entries from hot logs into *_H.md."
    )
    parser.add_argument(
        "--today",
        default=datetime.date.today().isoformat(),
        help="Keep entries dated >= TODAY in hot logs (default: local today YYYY-MM-DD).",
    )
    parser.add_argument(
        "--keep",
        type=int,
        default=None,
        help="Optional: instead of date filtering, keep the last N entries in each hot file.",
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Verify split and integrity checks without writing files.",
    )
    args = parser.parse_args()

    # 三个热日志均为时间正序（旧在上、新在下）
    jobs = [
        ("SESSION.md", "SESSION_H.md", "### "),
        ("CHANGELOG.md", "CHANGELOG_H.md", "## "),
        ("DEVLOG.md", "DEVLOG_H.md", "## "),
    ]
    for hot_name, hist_name, prefix in jobs:
        total, kept, archived = archive_file(
            hot_name, hist_name, prefix, args.today, args.keep, dry_run=args.dry_run
        )
        hot_lines = len((ROOT / hot_name).read_text(encoding="utf-8").splitlines())
        hist_lines = len((ROOT / hist_name).read_text(encoding="utf-8").splitlines())
        tag = "DRY_RUN" if args.dry_run else "ARCHIVE_OK"
        print(
            f"[{tag}] {hot_name} -> {hist_name}: total={total}, kept={kept}, "
            f"archived={archived}, hot_lines={hot_lines}, hist_lines={hist_lines}"
        )


if __name__ == "__main__":
    main()
