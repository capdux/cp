// Line-by-line unified diff engine for `npm diff` and `npm patch`.
// Ported from npm@12.2.3 (lib/commands/diff.js, lib/utils/patch-diff.js, libnpmdiff).
const std = @import("std");
import {
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    PackageManifest,
    isAsciiSpace,
} from "./types.cp";

pub const MAX_DIFF_LINES: usize = 96;

pub enum DiffLineOp {
    context,
    added,
    removed,
}

pub struct DiffLine {
    pub op: DiffLineOp = .context,
    pub old_line: u32 = 0,
    pub new_line: u32 = 0,
    pub text: MedStr = MedStr{},
}

pub struct UnifiedDiffResult {
    pub old_path: PathStr = PathStr{},
    pub new_path: PathStr = PathStr{},
    pub lines: [MAX_DIFF_LINES]DiffLine = std.mem.zeroes([MAX_DIFF_LINES]DiffLine),
    pub line_count: usize = 0,
    pub insertions: usize = 0,
    pub deletions: usize = 0,
    pub identical: bool = true,
}

pub struct DiffOptions {
    pub ignore_all_space: bool = false,
    pub name_only: bool = false,
    pub unified_context: u32 = 3,
}

/// Compares two lines with optional `--diff-ignore-all-space`.
pub fn diffLinesEqual(a: []const u8, b: []const u8, ignore_all_space: bool): bool {
    if (!ignore_all_space) return std.mem.eql(u8, a, b);
    let ia: usize = 0;
    let ib: usize = 0;
    while (true) {
        while (ia < a.len and isAsciiSpace(a[ia])) ia += 1;
        while (ib < b.len and isAsciiSpace(b[ib])) ib += 1;
        if (ia >= a.len and ib >= b.len) return true;
        if (ia >= a.len or ib >= b.len) return false;
        if (a[ia] != b[ib]) return false;
        ia += 1;
        ib += 1;
    }
}

fn splitTextLines(text: []const u8, out: *[64][]const u8): usize {
    let count: usize = 0;
    if (text.len == 0) return 0;
    let start: usize = 0;
    while (start < text.len and count < 64) {
        let end = start;
        while (end < text.len and text[end] != '\n') end += 1;
        let line = text[start..end];
        if (line.len > 0 and line[line.len - 1] == '\r') {
            line = line[0 .. line.len - 1];
        }
        out.*[count] = line;
        count += 1;
        start = if (end < text.len) end + 1 else text.len;
    }
    return count;
}

/// Computes a line-level unified diff between two text buffers using LCS dynamic programming.
pub fn computeUnifiedDiff(
    old_path: []const u8,
    new_path: []const u8,
    old_text: []const u8,
    new_text: []const u8,
    opts: DiffOptions,
): UnifiedDiffResult {
    let res = UnifiedDiffResult{};
    res.old_path.set(old_path);
    res.new_path.set(new_path);

    let a_lines: [64][]const u8 = std.mem.zeroes([64][]const u8);
    let b_lines: [64][]const u8 = std.mem.zeroes([64][]const u8);
    const m = splitTextLines(old_text, &a_lines);
    const n = splitTextLines(new_text, &b_lines);

    // LCS DP table (flat [65 * 65])
    let dp: [65 * 65]u16 = std.mem.zeroes([65 * 65]u16);
    let i: usize = m;
    while (i > 0) {
        i -= 1;
        let j: usize = n;
        while (j > 0) {
            j -= 1;
            if (diffLinesEqual(a_lines[i], b_lines[j], opts.ignore_all_space)) {
                dp[i * 65 + j] = dp[(i + 1) * 65 + (j + 1)] + 1;
            } else {
                const down = dp[(i + 1) * 65 + j];
                const right = dp[i * 65 + (j + 1)];
                dp[i * 65 + j] = if (down >= right) down else right;
            }
        }
    }

    // Reconstruct edit script forward
    let ai: usize = 0;
    let bi: usize = 0;
    while ((ai < m or bi < n) and res.line_count < MAX_DIFF_LINES) {
        if (ai < m and bi < n and diffLinesEqual(a_lines[ai], b_lines[bi], opts.ignore_all_space)) {
            let dl = DiffLine{};
            dl.op = .context;
            dl.old_line = @intCast(ai + 1);
            dl.new_line = @intCast(bi + 1);
            dl.text.set(a_lines[ai]);
            res.lines[res.line_count] = dl;
            res.line_count += 1;
            ai += 1;
            bi += 1;
        } else if (ai < m and (bi >= n or dp[(ai + 1) * 65 + bi] >= dp[ai * 65 + (bi + 1)])) {
            let dl = DiffLine{};
            dl.op = .removed;
            dl.old_line = @intCast(ai + 1);
            dl.text.set(a_lines[ai]);
            res.lines[res.line_count] = dl;
            res.line_count += 1;
            res.deletions += 1;
            res.identical = false;
            ai += 1;
        } else {
            let dl = DiffLine{};
            dl.op = .added;
            dl.new_line = @intCast(bi + 1);
            dl.text.set(b_lines[bi]);
            res.lines[res.line_count] = dl;
            res.line_count += 1;
            res.insertions += 1;
            res.identical = false;
            bi += 1;
        }
    }

    return res;
}

/// Renders a `UnifiedDiffResult` in standard `git diff` / `npm diff` unified format.
pub fn formatUnifiedDiff(diff: UnifiedDiffResult, name_only: bool, out: *HugeStr) {
    out.clear();
    if (diff.identical) return;
    if (name_only) {
        out.set(diff.new_path.slice());
        return;
    }
    out.append("diff --git a/");
    out.append(diff.old_path.slice());
    out.append(" b/");
    out.append(diff.new_path.slice());
    out.append("\n--- a/");
    out.append(diff.old_path.slice());
    out.append("\n+++ b/");
    out.append(diff.new_path.slice());
    out.append("\n@@ -1 +1 @@");

    let i: usize = 0;
    while (i < diff.line_count) {
        out.appendByte('\n');
        const dl = diff.lines[i];
        switch (dl.op) {
            .context => out.appendByte(' '),
            .added => out.appendByte('+'),
            .removed => out.appendByte('-'),
        }
        out.append(dl.text.slice());
        i += 1;
    }
}

pub struct ManifestDiffReport {
    pub version_changed: bool = false,
    pub deps_added: usize = 0,
    pub deps_removed: usize = 0,
    pub deps_changed: usize = 0,
    pub scripts_changed: usize = 0,
}

/// Compares two `PackageManifest` snapshots (used by `npm diff` and `npm publish` checks).
pub fn diffManifests(old_m: PackageManifest, new_m: PackageManifest): ManifestDiffReport {
    let rep = ManifestDiffReport{};
    rep.version_changed = !old_m.version.eql(new_m.version.slice());

    let i: usize = 0;
    while (i < new_m.dep_count) {
        const nd = new_m.deps[i];
        if (od := old_m.findDep(nd.name.slice())) {
            if (!od.spec.eql(nd.spec.slice())) rep.deps_changed += 1;
        } else {
            rep.deps_added += 1;
        }
        i += 1;
    }
    let j: usize = 0;
    while (j < old_m.dep_count) {
        if (new_m.findDep(old_m.deps[j].name.slice()) == null) {
            rep.deps_removed += 1;
        }
        j += 1;
    }
    let s: usize = 0;
    while (s < new_m.script_count) {
        if (os := old_m.getScript(new_m.scripts[s].name.slice())) {
            if (!std.mem.eql(u8, os, new_m.scripts[s].command.slice())) rep.scripts_changed += 1;
        } else {
            rep.scripts_changed += 1;
        }
        s += 1;
    }
    return rep;
}
