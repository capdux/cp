// @cap/patch — Pure-CP Codex-style `apply_patch` engine.
// Supports Codex V4A patch format + Unified Diff, 3-tier fuzzy hunk matching,
// dry-run atomic multi-file transactions, and directory apply with path-traversal protection.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { ManagedVec } from "cap:col";

// ============================================================================
// 1. Error Types & Core Data Structures
// ============================================================================

pub err PatchError {
    InvalidEnvelope,
    MalformedPatch,
    EmptyPath,
    PathTraversal,
    EmptyHunk,
    InvalidHunkLine,
    HunkContextNotFound,
    FileNotFound,
    FileAlreadyExists,
    DuplicateTargetPath,
    IoError,
    OutOfMemory,
}

pub enum PatchLineKind {
    Context,
    Delete,
    Insert,
}

pub struct PatchLine {
    kind: PatchLineKind,
    text: []const u8,
}

pub struct PatchHunk {
    context_hint: []const u8 = "",
    old_start: usize = 0,
    end_of_file: bool = false,
    lines: ManagedVec<PatchLine>,
}

pub enum PatchOpKind {
    AddFile,
    DeleteFile,
    UpdateFile,
}

pub struct PatchOp {
    kind: PatchOpKind,
    path: []const u8,
    move_to: []const u8 = "",
    add_lines: ManagedVec<[]const u8>,
    hunks: ManagedVec<PatchHunk>,
}

fn deinitPatchHunk(hunk: *PatchHunk) {
    hunk.lines.deinit();
}

fn deinitPatchOp(op: *PatchOp) {
    op.add_lines.deinit();
    let i: usize = 0;
    while (i < op.hunks.items.len) {
        let h = *op.hunks.items[i];
        deinitPatchHunk(h);
        i += 1;
    }
    op.hunks.deinit();
}

/// Parsed patch representation owning its operation and hunk lists.
/// String slices (`path`, `move_to`, `context_hint`, line `text`) borrow from the source `patch_text`.
/// Deterministic `~init()` / `deinit()` RAII cleanup.
pub struct ParsedPatch {
    alloc: std.mem.Allocator,
    ops: ManagedVec<PatchOp>,
    active: bool = true,

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.ops.items.len) {
                let op = *_.ops.items[i];
                deinitPatchOp(op);
                i += 1;
            }
            _.ops.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn opCount(): usize {
        return _.ops.items.len;
    }

    pub fn getOp(*_, index: usize): (*const PatchOp)? {
        if (index >= _.ops.items.len) {
            return null;
        }
        return &_.ops.items[index];
    }
}

pub struct VfsFile {
    path: []const u8,
    content: []const u8,
}

pub struct OwnedVfsFile {
    path: []u8,
    content: []u8,
}

pub enum PatchActionKind {
    Added,
    Updated,
    Moved,
    Deleted,
}

pub struct PlannedFile {
    action: PatchActionKind,
    path: []u8,
    old_path: []u8,
    content: []u8,
}

pub struct PatchStats {
    files_added: usize = 0,
    files_updated: usize = 0,
    files_moved: usize = 0,
    files_deleted: usize = 0,
    lines_added: usize = 0,
    lines_removed: usize = 0,
}

/// Result of an atomic in-memory patch transaction (`applyPatchInMemory`).
/// Owns all updated file buffers and change records; cleaned up deterministically via `~init()` / `deinit()`.
pub struct PatchPlan {
    alloc: std.mem.Allocator,
    changes: ManagedVec<PlannedFile>,
    resulting_files: ManagedVec<OwnedVfsFile>,
    stats: PatchStats = PatchStats {},
    active: bool = true,

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.changes.items.len) {
                const ch = _.changes.items[i];
                if (ch.path.len > 0) freeBytes(_.alloc, ch.path);
                if (ch.old_path.len > 0) freeBytes(_.alloc, ch.old_path);
                if (ch.content.len > 0) freeBytes(_.alloc, ch.content);
                i += 1;
            }
            _.changes.deinit();

            let j: usize = 0;
            while (j < _.resulting_files.items.len) {
                const rf = _.resulting_files.items[j];
                if (rf.path.len > 0) freeBytes(_.alloc, rf.path);
                if (rf.content.len > 0) freeBytes(_.alloc, rf.content);
                j += 1;
            }
            _.resulting_files.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn fileCount(): usize {
        return _.resulting_files.items.len;
    }

    pub fn changeCount(): usize {
        return _.changes.items.len;
    }

    pub fn hasFile(path: []const u8): bool {
        let i: usize = 0;
        while (i < _.resulting_files.items.len) {
            if (std.mem.eql(u8, _.resulting_files.items[i].path, path)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn getFile(path: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.resulting_files.items.len) {
            if (std.mem.eql(u8, _.resulting_files.items[i].path, path)) {
                return _.resulting_files.items[i].content;
            }
            i += 1;
        }
        return null;
    }
}

// ============================================================================
// 2. Path Safety Validation & Line Splitting Helpers
// ============================================================================

/// Strictly validates that `raw_path` is a safe relative path that cannot escape a root directory.
/// Rejects empty paths, NUL bytes, absolute paths, Windows drive prefixes, trailing slashes, and `..` segments.
pub fn validateRelativePath(raw_path: []const u8): void! {
    const path = std.mem.trim(u8, raw_path, " \t\r\n");
    if (path.len == 0) {
        return PatchError.EmptyPath;
    }
    if (path[0] == '/' || path[0] == '\\') {
        return PatchError.PathTraversal;
    }
    if (path[path.len - 1] == '/' || path[path.len - 1] == '\\') {
        return PatchError.PathTraversal;
    }
    // Reject Windows drive prefix like "C:foo" or "C:\foo"
    if (path.len >= 2 && path[1] == ':') {
        const c0 = path[0];
        if ((c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z')) {
            return PatchError.PathTraversal;
        }
    }

    let i: usize = 0;
    let seg_start: usize = 0;
    let has_non_dot_seg = false;
    while (i <= path.len) {
        const is_end = (i == path.len);
        const is_sep = if (!is_end) (path[i] == '/' || path[i] == '\\') else true;
        if (!is_end && path[i] == 0) {
            return PatchError.PathTraversal;
        }
        if (is_sep) {
            const seg = path[seg_start..i];
            if (seg.len == 0) {
                return PatchError.PathTraversal;
            }
            if (std.mem.eql(u8, seg, "..")) {
                return PatchError.PathTraversal;
            }
            if (!std.mem.eql(u8, seg, ".")) {
                has_non_dot_seg = true;
            }
            seg_start = i + 1;
        }
        i += 1;
    }
    if (!has_non_dot_seg) {
        return PatchError.PathTraversal;
    }
}

fn stripCr(line: []const u8): []const u8 {
    if (line.len > 0 && line[line.len - 1] == '\r') {
        return line[0 .. line.len - 1];
    }
    return line;
}

fn allocBytes(alloc: std.mem.Allocator, n: usize): ([]u8)! {
    return unsafe { alloc.alloc(u8, n) } catch return PatchError.OutOfMemory;
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    unsafe {
        alloc.free(s);
    }
}

struct SplitLinesResult {
    lines: ManagedVec<[]const u8>,
    had_trailing_nl: bool,
}

fn splitTextLines(alloc: std.mem.Allocator, text: []const u8): SplitLinesResult! {
    let lines = ManagedVec<[]const u8>.init(alloc);
    errdefer lines.deinit();

    if (text.len == 0) {
        return SplitLinesResult {
            lines: lines,
            had_trailing_nl: false,
        };
    }

    const had_trailing_nl = (text[text.len - 1] == '\n');
    let start: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        if (text[i] == '\n') {
            const seg = stripCr(text[start..i]);
            lines.push(seg) catch return PatchError.OutOfMemory;
            start = i + 1;
        }
        i += 1;
    }
    if (start < text.len) {
        const seg = stripCr(text[start..text.len]);
        lines.push(seg) catch return PatchError.OutOfMemory;
    }

    return SplitLinesResult {
        lines: lines,
        had_trailing_nl: had_trailing_nl,
    };
}

fn joinLines(alloc: std.mem.Allocator, lines: []const []const u8, trailing_nl: bool): ([]u8)! {
    if (lines.len == 0) {
        return allocBytes(alloc, 0);
    }

    let total_len: usize = 0;
    let i: usize = 0;
    while (i < lines.len) {
        total_len += lines[i].len;
        if (i + 1 < lines.len || trailing_nl) {
            total_len += 1;
        }
        i += 1;
    }

    let buf = allocBytes(alloc, total_len)?;
    let pos: usize = 0;
    i = 0;
    while (i < lines.len) {
        const line = lines[i];
        if (line.len > 0) {
            @memcpy(buf[pos .. pos + line.len], line);
            pos += line.len;
        }
        if (i + 1 < lines.len || trailing_nl) {
            buf[pos] = '\n';
            pos += 1;
        }
        i += 1;
    }
    return buf;
}

fn dupBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    if (s.len == 0) {
        return allocBytes(alloc, 0);
    }
    const copy = allocBytes(alloc, s.len)?;
    @memcpy(copy, s);
    return copy;
}

// ============================================================================
// 3. Codex V4A Patch Parser (`parseV4aPatch`)
// ============================================================================

const V4A_BEGIN_PATCH: []const u8 = "*** Begin Patch";
const V4A_END_PATCH: []const u8 = "*** End Patch";
const V4A_ADD_FILE: []const u8 = "*** Add File:";
const V4A_DELETE_FILE: []const u8 = "*** Delete File:";
const V4A_UPDATE_FILE: []const u8 = "*** Update File:";
const V4A_MOVE_TO: []const u8 = "*** Move to:";
const V4A_END_OF_FILE: []const u8 = "*** End of File";

fn isV4aDirective(line: []const u8): bool {
    return std.mem.startsWith(u8, line, "*** ");
}

/// Parses a Codex V4A format patch (`*** Begin Patch` ... `*** End Patch`).
/// Rejects malformed envelopes, empty paths, path-traversal (`..`), and invalid hunk lines.
pub fn parseV4aPatch(alloc: std.mem.Allocator, patch_text: []const u8): ParsedPatch! {
    let split = splitTextLines(alloc, patch_text)?;
    defer split.lines.deinit();

    const lines = split.lines.items;
    let idx: usize = 0;

    // Skip leading blank lines before envelope
    while (idx < lines.len && std.mem.trim(u8, lines[idx], " \t").len == 0) {
        idx += 1;
    }
    if (idx >= lines.len || !std.mem.eql(u8, std.mem.trim(u8, lines[idx], " \t"), V4A_BEGIN_PATCH)) {
        return PatchError.InvalidEnvelope;
    }
    idx += 1;

    let ops = ManagedVec<PatchOp>.init(alloc);
    errdefer {
        let k: usize = 0;
        while (k < ops.items.len) {
            let op = *ops.items[k];
            deinitPatchOp(op);
            k += 1;
        }
        ops.deinit();
    }

    let found_end = false;
    while (idx < lines.len) {
        const line = lines[idx];
        const trimmed = std.mem.trim(u8, line, " \t");

        if (std.mem.eql(u8, trimmed, V4A_END_PATCH)) {
            found_end = true;
            idx += 1;
            break;
        }
        if (trimmed.len == 0) {
            idx += 1;
            continue;
        }

        if (std.mem.startsWith(u8, line, V4A_ADD_FILE)) {
            const raw_path = std.mem.trim(u8, line[V4A_ADD_FILE.len..], " \t");
            validateRelativePath(raw_path)?;
            idx += 1;

            let op = PatchOp {
                kind: PatchOpKind.AddFile,
                path: raw_path,
                add_lines: ManagedVec<[]const u8>.init(alloc),
                hunks: ManagedVec<PatchHunk>.init(alloc),
            };
            errdefer deinitPatchOp(*op);

            while (idx < lines.len && !isV4aDirective(lines[idx])) {
                const body_line = lines[idx];
                if (body_line.len == 0 || body_line[0] != '+') {
                    return PatchError.MalformedPatch;
                }
                op.add_lines.push(body_line[1..]) catch return PatchError.OutOfMemory;
                idx += 1;
            }
            ops.push(op) catch return PatchError.OutOfMemory;
            continue;
        }

        if (std.mem.startsWith(u8, line, V4A_DELETE_FILE)) {
            const raw_path = std.mem.trim(u8, line[V4A_DELETE_FILE.len..], " \t");
            validateRelativePath(raw_path)?;
            idx += 1;

            // Ensure no stray non-blank, non-directive lines follow Delete File
            while (idx < lines.len && !isV4aDirective(lines[idx])) {
                if (std.mem.trim(u8, lines[idx], " \t").len != 0) {
                    return PatchError.MalformedPatch;
                }
                idx += 1;
            }

            const op = PatchOp {
                kind: PatchOpKind.DeleteFile,
                path: raw_path,
                add_lines: ManagedVec<[]const u8>.init(alloc),
                hunks: ManagedVec<PatchHunk>.init(alloc),
            };
            ops.push(op) catch return PatchError.OutOfMemory;
            continue;
        }

        if (std.mem.startsWith(u8, line, V4A_UPDATE_FILE)) {
            const raw_path = std.mem.trim(u8, line[V4A_UPDATE_FILE.len..], " \t");
            validateRelativePath(raw_path)?;
            idx += 1;

            let op = PatchOp {
                kind: PatchOpKind.UpdateFile,
                path: raw_path,
                add_lines: ManagedVec<[]const u8>.init(alloc),
                hunks: ManagedVec<PatchHunk>.init(alloc),
            };
            errdefer deinitPatchOp(*op);

            // Optional `*** Move to: <new_path>`
            if (idx < lines.len && std.mem.startsWith(u8, lines[idx], V4A_MOVE_TO)) {
                const raw_dest = std.mem.trim(u8, lines[idx][V4A_MOVE_TO.len..], " \t");
                validateRelativePath(raw_dest)?;
                op.move_to = raw_dest;
                idx += 1;
            }

            // Parse 1+ hunks until next `*** ` directive (except `*** End of File` which belongs to the hunk)
            while (idx < lines.len) {
                const cur = lines[idx];
                if (isV4aDirective(cur)) {
                    break;
                }
                if (std.mem.startsWith(u8, cur, "@@")) {
                    const hint = std.mem.trim(u8, cur[2..], " \t");
                    idx += 1;

                    let hunk = PatchHunk {
                        context_hint: hint,
                        old_start: 0,
                        end_of_file: false,
                        lines: ManagedVec<PatchLine>.init(alloc),
                    };
                    errdefer deinitPatchHunk(*hunk);

                    while (idx < lines.len) {
                        const hl = lines[idx];
                        if (std.mem.eql(u8, std.mem.trim(u8, hl, " \t"), V4A_END_OF_FILE)) {
                            hunk.end_of_file = true;
                            idx += 1;
                            break;
                        }
                        if (isV4aDirective(hl) || std.mem.startsWith(u8, hl, "@@")) {
                            break;
                        }
                        if (hl.len == 0) {
                            // Editors sometimes strip the leading space on blank context lines
                            hunk.lines.push(PatchLine {
                                kind: PatchLineKind.Context,
                                text: "",
                            }) catch return PatchError.OutOfMemory;
                        } else if (hl[0] == ' ') {
                            hunk.lines.push(PatchLine {
                                kind: PatchLineKind.Context,
                                text: hl[1..],
                            }) catch return PatchError.OutOfMemory;
                        } else if (hl[0] == '-') {
                            hunk.lines.push(PatchLine {
                                kind: PatchLineKind.Delete,
                                text: hl[1..],
                            }) catch return PatchError.OutOfMemory;
                        } else if (hl[0] == '+') {
                            hunk.lines.push(PatchLine {
                                kind: PatchLineKind.Insert,
                                text: hl[1..],
                            }) catch return PatchError.OutOfMemory;
                        } else {
                            return PatchError.InvalidHunkLine;
                        }
                        idx += 1;
                    }

                    if (hunk.lines.items.len == 0) {
                        return PatchError.EmptyHunk;
                    }
                    op.hunks.push(hunk) catch return PatchError.OutOfMemory;
                } else if (std.mem.trim(u8, cur, " \t").len == 0) {
                    idx += 1;
                } else {
                    return PatchError.MalformedPatch;
                }
            }

            if (op.hunks.items.len == 0 && op.move_to.len == 0) {
                return PatchError.EmptyHunk;
            }
            ops.push(op) catch return PatchError.OutOfMemory;
            continue;
        }

        return PatchError.MalformedPatch;
    }

    if (!found_end) {
        return PatchError.InvalidEnvelope;
    }
    if (ops.items.len == 0) {
        return PatchError.MalformedPatch;
    }

    return ParsedPatch {
        alloc: alloc,
        ops: ops,
        active: true,
    };
}

// ============================================================================
// 4. Unified Diff Parser (`parseUnifiedDiff`) & Auto-Detect (`parsePatch`)
// ============================================================================

fn stripUnifiedPathPrefix(raw: []const u8): []const u8 {
    // Strip optional timestamp after '\t'
    let end = raw.len;
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '\t') {
            end = i;
            break;
        }
        i += 1;
    }
    let p = std.mem.trim(u8, raw[0..end], " \t");
    if (std.mem.startsWith(u8, p, "a/") || std.mem.startsWith(u8, p, "b/")) {
        return p[2..];
    }
    return p;
}

fn parseUsizePrefix(s: []const u8): usize {
    let val: usize = 0;
    let i: usize = 0;
    while (i < s.len && s[i] >= '0' && s[i] <= '9') {
        val = val * 10 + usize(s[i] - '0');
        i += 1;
    }
    return val;
}

/// Parses a standard Unified Diff (`--- a/...` / `+++ b/...` / `@@ -l,s +l,s @@ [hint]`).
pub fn parseUnifiedDiff(alloc: std.mem.Allocator, diff_text: []const u8): ParsedPatch! {
    let split = splitTextLines(alloc, diff_text)?;
    defer split.lines.deinit();

    const lines = split.lines.items;
    let ops = ManagedVec<PatchOp>.init(alloc);
    errdefer {
        let k: usize = 0;
        while (k < ops.items.len) {
            let op = *ops.items[k];
            deinitPatchOp(op);
            k += 1;
        }
        ops.deinit();
    }

    let idx: usize = 0;
    while (idx < lines.len) {
        const line = lines[idx];
        // Skip diff metadata lines (`diff --git`, `index`, `new file mode`, blank lines)
        if (!std.mem.startsWith(u8, line, "--- ")) {
            idx += 1;
            continue;
        }
        if (idx + 1 >= lines.len || !std.mem.startsWith(u8, lines[idx + 1], "+++ ")) {
            return PatchError.MalformedPatch;
        }

        const old_raw = stripUnifiedPathPrefix(line[4..]);
        const new_raw = stripUnifiedPathPrefix(lines[idx + 1][4..]);
        idx += 2;

        const is_add = std.mem.eql(u8, old_raw, "/dev/null");
        const is_del = std.mem.eql(u8, new_raw, "/dev/null");

        if (is_add && is_del) {
            return PatchError.MalformedPatch;
        }

        let op = PatchOp {
            kind: if (is_add) PatchOpKind.AddFile else if (is_del) PatchOpKind.DeleteFile else PatchOpKind.UpdateFile,
            path: if (is_add) new_raw else old_raw,
            add_lines: ManagedVec<[]const u8>.init(alloc),
            hunks: ManagedVec<PatchHunk>.init(alloc),
        };
        errdefer deinitPatchOp(*op);

        validateRelativePath(op.path)?;
        if (!is_add && !is_del && !std.mem.eql(u8, old_raw, new_raw)) {
            validateRelativePath(new_raw)?;
            op.move_to = new_raw;
        }

        while (idx < lines.len) {
            const cur = lines[idx];
            if (std.mem.startsWith(u8, cur, "--- ") || std.mem.startsWith(u8, cur, "diff --git ")) {
                break;
            }
            if (!std.mem.startsWith(u8, cur, "@@ ")) {
                idx += 1;
                continue;
            }

            // Parse `@@ -old_start[,old_count] +new_start[,new_count] @@ [hint]`
            let old_start: usize = 0;
            if (dash_pos := std.mem.indexOf(u8, cur, "-")) {
                old_start = parseUsizePrefix(cur[dash_pos + 1 ..]);
            }
            let hint: []const u8 = "";
            if (close_pos := std.mem.indexOfPos(u8, cur, 3, "@@")) {
                hint = std.mem.trim(u8, cur[close_pos + 2 ..], " \t");
            }
            idx += 1;

            let hunk = PatchHunk {
                context_hint: hint,
                old_start: old_start,
                end_of_file: false,
                lines: ManagedVec<PatchLine>.init(alloc),
            };
            errdefer deinitPatchHunk(*hunk);

            while (idx < lines.len) {
                const hl = lines[idx];
                if (std.mem.startsWith(u8, hl, "@@ ") || std.mem.startsWith(u8, hl, "--- ") || std.mem.startsWith(u8, hl, "diff --git ")) {
                    break;
                }
                if (std.mem.startsWith(u8, hl, "\\ No newline at end of file")) {
                    idx += 1;
                    continue;
                }
                if (hl.len == 0) {
                    hunk.lines.push(PatchLine {
                        kind: PatchLineKind.Context,
                        text: "",
                    }) catch return PatchError.OutOfMemory;
                } else if (hl[0] == ' ') {
                    hunk.lines.push(PatchLine {
                        kind: PatchLineKind.Context,
                        text: hl[1..],
                    }) catch return PatchError.OutOfMemory;
                } else if (hl[0] == '-') {
                    hunk.lines.push(PatchLine {
                        kind: PatchLineKind.Delete,
                        text: hl[1..],
                    }) catch return PatchError.OutOfMemory;
                } else if (hl[0] == '+') {
                    if (is_add) {
                        op.add_lines.push(hl[1..]) catch return PatchError.OutOfMemory;
                    }
                    hunk.lines.push(PatchLine {
                        kind: PatchLineKind.Insert,
                        text: hl[1..],
                    }) catch return PatchError.OutOfMemory;
                } else {
                    return PatchError.InvalidHunkLine;
                }
                idx += 1;
            }

            if (!is_add && !is_del) {
                if (hunk.lines.items.len == 0) {
                    return PatchError.EmptyHunk;
                }
                op.hunks.push(hunk) catch return PatchError.OutOfMemory;
            } else {
                deinitPatchHunk(*hunk);
            }
        }

        ops.push(op) catch return PatchError.OutOfMemory;
    }

    if (ops.items.len == 0) {
        return PatchError.MalformedPatch;
    }

    return ParsedPatch {
        alloc: alloc,
        ops: ops,
        active: true,
    };
}

/// Auto-detects Codex V4A vs Unified Diff format and parses accordingly.
pub fn parsePatch(alloc: std.mem.Allocator, text: []const u8): ParsedPatch! {
    if (std.mem.indexOf(u8, text, V4A_BEGIN_PATCH) != null) {
        return parseV4aPatch(alloc, text);
    }
    return parseUnifiedDiff(alloc, text);
}

// ============================================================================
// 5. Multi-Tier Fuzzy Hunk Matcher (`applyUpdateHunks`)
// ============================================================================

fn linesMatchTier(file_line: []const u8, pat_line: []const u8, tier: u8): bool {
    if (tier == 1) {
        return std.mem.eql(u8, file_line, pat_line);
    }
    if (tier == 2) {
        return std.mem.eql(
            u8,
            std.mem.trimEnd(u8, file_line, " \t\r"),
            std.mem.trimEnd(u8, pat_line, " \t\r"),
        );
    }
    return std.mem.eql(
        u8,
        std.mem.trim(u8, file_line, " \t\r"),
        std.mem.trim(u8, pat_line, " \t\r"),
    );
}

fn matchAtPosition(lines: []const []const u8, pattern: []const []const u8, pos: usize, tier: u8): bool {
    if (pos + pattern.len > lines.len) {
        return false;
    }
    let j: usize = 0;
    while (j < pattern.len) {
        if (!linesMatchTier(lines[pos + j], pattern[j], tier)) {
            return false;
        }
        j += 1;
    }
    return true;
}

fn findPatternFrom(lines: []const []const u8, pattern: []const []const u8, start: usize, tier: u8): usize? {
    if (pattern.len == 0) {
        return start;
    }
    if (lines.len < pattern.len || start > lines.len - pattern.len) {
        return null;
    }
    const max_start = lines.len - pattern.len;
    let i: usize = start;
    while (i <= max_start) {
        if (matchAtPosition(lines, pattern, i, tier)) {
            return i;
        }
        i += 1;
    }
    return null;
}

fn findHintLine(lines: []const []const u8, hint: []const u8, start: usize): usize? {
    if (hint.len == 0 || start >= lines.len) {
        return null;
    }
    // Tier 1: exact
    let i: usize = start;
    while (i < lines.len) {
        if (linesMatchTier(lines[i], hint, 1)) return i;
        i += 1;
    }
    // Tier 2: trimRight
    i = start;
    while (i < lines.len) {
        if (linesMatchTier(lines[i], hint, 2)) return i;
        i += 1;
    }
    // Tier 3: trim
    i = start;
    while (i < lines.len) {
        if (linesMatchTier(lines[i], hint, 3)) return i;
        i += 1;
    }
    // Fallback: substring match on trimmed hint
    const trimmed_hint = std.mem.trim(u8, hint, " \t\r");
    if (trimmed_hint.len > 0) {
        i = start;
        while (i < lines.len) {
            if (std.mem.indexOf(u8, lines[i], trimmed_hint) != null) return i;
            i += 1;
        }
    }
    return null;
}

struct HunkMatch {
    index: usize,
    tier: u8,
}

fn locateHunk(
    lines: []const []const u8,
    pattern: []const []const u8,
    cursor: usize,
    context_hint: []const u8,
    old_start: usize,
    end_of_file: bool,
): HunkMatch? {
    // 1. If anchored to `*** End of File`, check exact EOF position first across Tier 1 -> 2 -> 3
    if (end_of_file && lines.len >= pattern.len) {
        const eof_pos = lines.len - pattern.len;
        if (eof_pos >= cursor) {
            let t: u8 = 1;
            while (t <= 3) {
                if (matchAtPosition(lines, pattern, eof_pos, t)) {
                    return HunkMatch { index: eof_pos, tier: t };
                }
                t += 1;
            }
        }
    }

    // 2. Compute optional biased search start from `context_hint` or unified `old_start`
    let biased_start: usize? = null;
    if (context_hint.len > 0) {
        if (hint_idx := findHintLine(lines, context_hint, cursor)) {
            biased_start = hint_idx;
        }
    } else if (old_start > 0) {
        const zero_based = old_start - 1;
        if (zero_based >= cursor && zero_based < lines.len) {
            biased_start = zero_based;
        }
    }

    // 3. Multi-tier search: Tier 1 (exact) -> Tier 2 (trimRight) -> Tier 3 (trim)
    let tier: u8 = 1;
    while (tier <= 3) {
        if (b_start := biased_start) {
            if (pos := findPatternFrom(lines, pattern, b_start, tier)) {
                return HunkMatch { index: pos, tier: tier };
            }
        }
        if (pos := findPatternFrom(lines, pattern, cursor, tier)) {
            return HunkMatch { index: pos, tier: tier };
        }
        tier += 1;
    }

    return null;
}

/// Applies a sequence of `PatchHunk`s to `original` using 3-tier fuzzy matching:
/// - Tier 1: Exact line-by-line match (biased by `@@ context_hint` or unified `old_start`).
/// - Tier 2: Trailing-whitespace-trimmed match (`std.mem.trimRight`).
/// - Tier 3: Leading+trailing whitespace-trimmed match (`std.mem.trim`), preserving original context lines intact.
/// Returns `PatchError.HunkContextNotFound` if any hunk cannot be matched.
pub fn applyUpdateHunks(
    alloc: std.mem.Allocator,
    original: []const u8,
    hunks: []const PatchHunk,
): ([]u8)! {
    let split = splitTextLines(alloc, original)?;
    defer split.lines.deinit();

    const had_trailing_nl = split.had_trailing_nl;
    let cursor: usize = 0;

    let h_idx: usize = 0;
    while (h_idx < hunks.len) {
        const hunk = hunks[h_idx];

        // Extract old pattern (Context + Delete lines)
        let old_pattern = ManagedVec<[]const u8>.init(alloc);
        defer old_pattern.deinit();

        let li: usize = 0;
        while (li < hunk.lines.items.len) {
            const pl = hunk.lines.items[li];
            if (pl.kind == PatchLineKind.Context || pl.kind == PatchLineKind.Delete) {
                old_pattern.push(pl.text) catch return PatchError.OutOfMemory;
            }
            li += 1;
        }

        // Locate insertion/replacement position
        let match_pos: usize = 0;
        if (old_pattern.items.len == 0) {
            // Pure insertion hunk
            if (hunk.end_of_file) {
                match_pos = split.lines.items.len;
            } else if (hunk.context_hint.len > 0) {
                if (hint_idx := findHintLine(split.lines.items, hunk.context_hint, cursor)) {
                    match_pos = hint_idx + 1;
                } else {
                    return PatchError.HunkContextNotFound;
                }
            } else if (hunk.old_start > 0 && hunk.old_start <= split.lines.items.len) {
                match_pos = hunk.old_start;
            } else {
                match_pos = split.lines.items.len;
            }
        } else {
            const found = locateHunk(
                split.lines.items,
                old_pattern.items,
                cursor,
                hunk.context_hint,
                hunk.old_start,
                hunk.end_of_file,
            ) orelse return PatchError.HunkContextNotFound;
            match_pos = found.index;
        }

        // Build next line buffer: prefix + replacement (preserving original context lines) + suffix
        let next_lines = ManagedVec<[]const u8>.init(alloc);
        defer next_lines.deinit();

        let p: usize = 0;
        while (p < match_pos) {
            next_lines.push(split.lines.items[p]) catch return PatchError.OutOfMemory;
            p += 1;
        }

        let old_offset: usize = 0;
        let repl_count: usize = 0;
        li = 0;
        while (li < hunk.lines.items.len) {
            const pl = hunk.lines.items[li];
            if (pl.kind == PatchLineKind.Context) {
                // Preserve the original file's exact context line (crucial for Tier 2 / Tier 3 fuzzy matches)
                next_lines.push(split.lines.items[match_pos + old_offset]) catch return PatchError.OutOfMemory;
                old_offset += 1;
                repl_count += 1;
            } else if (pl.kind == PatchLineKind.Delete) {
                old_offset += 1;
            } else {
                next_lines.push(pl.text) catch return PatchError.OutOfMemory;
                repl_count += 1;
            }
            li += 1;
        }

        let s: usize = match_pos + old_pattern.items.len;
        while (s < split.lines.items.len) {
            next_lines.push(split.lines.items[s]) catch return PatchError.OutOfMemory;
            s += 1;
        }

        split.lines.clearRetainingCapacity();
        split.lines.reserve(next_lines.items.len) catch return PatchError.OutOfMemory;
        let ni: usize = 0;
        while (ni < next_lines.items.len) {
            split.lines.appendAssumeCapacity(next_lines.items[ni]);
            ni += 1;
        }
        cursor = match_pos + repl_count;
        h_idx += 1;
    }

    const final_trailing_nl = if (original.len == 0) (split.lines.items.len > 0) else had_trailing_nl;
    return joinLines(alloc, split.lines.items, final_trailing_nl);
}

// ============================================================================
// 6. In-Memory Atomic Multi-File Transaction (`applyPatchInMemory`)
// ============================================================================

fn findOwnedFileIndex(files: []const OwnedVfsFile, path: []const u8): usize? {
    let i: usize = 0;
    while (i < files.len) {
        if (std.mem.eql(u8, files[i].path, path)) {
            return i;
        }
        i += 1;
    }
    return null;
}

fn countTextLines(content: []const u8): usize {
    if (content.len == 0) return 0;
    let count: usize = 0;
    let i: usize = 0;
    while (i < content.len) {
        if (content[i] == '\n') {
            count += 1;
        }
        i += 1;
    }
    if (content[content.len - 1] != '\n') {
        count += 1;
    }
    return count;
}

/// Validates and applies all operations in `patch` against `vfs_files` atomically in memory.
/// If any path, file existence check, or hunk fails, returns the error with zero leaks and zero mutations.
pub fn applyPatchInMemory(
    alloc: std.mem.Allocator,
    vfs_files: []const VfsFile,
    patch: *const ParsedPatch,
): PatchPlan! {
    // 1. Pre-validate all paths in the patch
    let op_i: usize = 0;
    while (op_i < patch.ops.items.len) {
        const op = patch.ops.items[op_i];
        validateRelativePath(op.path)?;
        if (op.move_to.len > 0) {
            validateRelativePath(op.move_to)?;
        }
        op_i += 1;
    }

    let changes = ManagedVec<PlannedFile>.init(alloc);
    errdefer {
        let ci: usize = 0;
        while (ci < changes.items.len) {
            const ch = changes.items[ci];
            if (ch.path.len > 0) freeBytes(alloc, ch.path);
            if (ch.old_path.len > 0) freeBytes(alloc, ch.old_path);
            if (ch.content.len > 0) freeBytes(alloc, ch.content);
            ci += 1;
        }
        changes.deinit();
    }

    let resulting_files = ManagedVec<OwnedVfsFile>.init(alloc);
    errdefer {
        let ri: usize = 0;
        while (ri < resulting_files.items.len) {
            const rf = resulting_files.items[ri];
            if (rf.path.len > 0) freeBytes(alloc, rf.path);
            if (rf.content.len > 0) freeBytes(alloc, rf.content);
            ri += 1;
        }
        resulting_files.deinit();
    }

    let stats = PatchStats {};

    // 2. Clone initial VFS snapshot into owned working set
    let vf_i: usize = 0;
    while (vf_i < vfs_files.len) {
        const p_copy = dupBytes(alloc, vfs_files[vf_i].path)?;
        errdefer if (p_copy.len > 0) freeBytes(alloc, p_copy);
        const c_copy = dupBytes(alloc, vfs_files[vf_i].content)?;
        errdefer if (c_copy.len > 0) freeBytes(alloc, c_copy);

        resulting_files.push(OwnedVfsFile {
            path: p_copy,
            content: c_copy,
        }) catch return PatchError.OutOfMemory;
        vf_i += 1;
    }

    // 3. Apply each operation sequentially to the working snapshot
    op_i = 0;
    while (op_i < patch.ops.items.len) {
        const op = patch.ops.items[op_i];

        if (op.kind == PatchOpKind.AddFile) {
            if (findOwnedFileIndex(resulting_files.items, op.path) != null) {
                return PatchError.FileAlreadyExists;
            }
            const new_content = joinLines(alloc, op.add_lines.items, op.add_lines.items.len > 0)?;
            errdefer if (new_content.len > 0) freeBytes(alloc, new_content);

            const path_snap = dupBytes(alloc, op.path)?;
            errdefer if (path_snap.len > 0) freeBytes(alloc, path_snap);

            const path_chg = dupBytes(alloc, op.path)?;
            errdefer if (path_chg.len > 0) freeBytes(alloc, path_chg);

            const content_chg = dupBytes(alloc, new_content)?;
            errdefer if (content_chg.len > 0) freeBytes(alloc, content_chg);

            const empty_old = allocBytes(alloc, 0)?;
            errdefer if (empty_old.len > 0) freeBytes(alloc, empty_old);

            // Reserve capacity BEFORE transferring ownership so no OOM can trigger double-free via errdefer
            resulting_files.ensureUnusedCapacity(1) catch return PatchError.OutOfMemory;
            changes.ensureUnusedCapacity(1) catch return PatchError.OutOfMemory;

            resulting_files.appendAssumeCapacity(OwnedVfsFile {
                path: path_snap,
                content: new_content,
            });

            changes.appendAssumeCapacity(PlannedFile {
                action: PatchActionKind.Added,
                path: path_chg,
                old_path: empty_old,
                content: content_chg,
            });

            stats.files_added += 1;
            stats.lines_added += op.add_lines.items.len;
        } else if (op.kind == PatchOpKind.DeleteFile) {
            const idx = findOwnedFileIndex(resulting_files.items, op.path) orelse return PatchError.FileNotFound;
            const removed_lines = countTextLines(resulting_files.items[idx].content);

            const path_chg = dupBytes(alloc, op.path)?;
            errdefer if (path_chg.len > 0) freeBytes(alloc, path_chg);

            const empty_old = allocBytes(alloc, 0)?;
            const empty_content = allocBytes(alloc, 0)?;
            changes.ensureUnusedCapacity(1) catch return PatchError.OutOfMemory;

            if (old_entry := resulting_files.orderedRemove(idx)) {
                if (old_entry.path.len > 0) freeBytes(alloc, old_entry.path);
                if (old_entry.content.len > 0) freeBytes(alloc, old_entry.content);
            }

            changes.appendAssumeCapacity(PlannedFile {
                action: PatchActionKind.Deleted,
                path: path_chg,
                old_path: empty_old,
                content: empty_content,
            });

            stats.files_deleted += 1;
            stats.lines_removed += removed_lines;
        } else {
            // UpdateFile (with optional Move to)
            const idx = findOwnedFileIndex(resulting_files.items, op.path) orelse return PatchError.FileNotFound;
            const is_move = (op.move_to.len > 0 && !std.mem.eql(u8, op.move_to, op.path));
            if (is_move) {
                if (findOwnedFileIndex(resulting_files.items, op.move_to) != null) {
                    return PatchError.FileAlreadyExists;
                }
            }

            const updated_content = if (op.hunks.items.len > 0)
                applyUpdateHunks(alloc, resulting_files.items[idx].content, op.hunks.items)?
            else
                dupBytes(alloc, resulting_files.items[idx].content)?;
            errdefer if (updated_content.len > 0) freeBytes(alloc, updated_content);

            // Tally added/removed lines across hunks
            let hi: usize = 0;
            while (hi < op.hunks.items.len) {
                let li: usize = 0;
                while (li < op.hunks.items[hi].lines.items.len) {
                    const lk = op.hunks.items[hi].lines.items[li].kind;
                    if (lk == PatchLineKind.Insert) {
                        stats.lines_added += 1;
                    } else if (lk == PatchLineKind.Delete) {
                        stats.lines_removed += 1;
                    }
                    li += 1;
                }
                hi += 1;
            }

            const target_path = if (is_move) op.move_to else op.path;
            const path_chg = dupBytes(alloc, target_path)?;
            errdefer if (path_chg.len > 0) freeBytes(alloc, path_chg);

            const old_path_chg = if (is_move) dupBytes(alloc, op.path)? else allocBytes(alloc, 0)?;
            errdefer if (old_path_chg.len > 0) freeBytes(alloc, old_path_chg);

            const content_chg = dupBytes(alloc, updated_content)?;
            errdefer if (content_chg.len > 0) freeBytes(alloc, content_chg);

            const new_snap_path: ([]u8)? = if (is_move) dupBytes(alloc, op.move_to)? else null;
            errdefer if (nsp := new_snap_path) {
                if (nsp.len > 0) freeBytes(alloc, nsp);
            }

            // Reserve capacity BEFORE mutating working snapshot so no OOM can double-free updated_content
            changes.ensureUnusedCapacity(1) catch return PatchError.OutOfMemory;

            // Commit to working snapshot (infallible past this point)
            if (nsp := new_snap_path) {
                if (resulting_files.items[idx].path.len > 0) {
                    freeBytes(alloc, resulting_files.items[idx].path);
                }
                resulting_files.items[idx].path = nsp;
            }
            if (resulting_files.items[idx].content.len > 0) {
                freeBytes(alloc, resulting_files.items[idx].content);
            }
            resulting_files.items[idx].content = updated_content;

            changes.appendAssumeCapacity(PlannedFile {
                action: if (is_move) PatchActionKind.Moved else PatchActionKind.Updated,
                path: path_chg,
                old_path: old_path_chg,
                content: content_chg,
            });

            stats.files_updated += 1;
            if (is_move) {
                stats.files_moved += 1;
            }
        }

        op_i += 1;
    }

    return PatchPlan {
        alloc: alloc,
        changes: changes,
        resulting_files: resulting_files,
        stats: stats,
        active: true,
    };
}

// ============================================================================
// 7. Atomic Directory Apply (`applyPatchToDir`)
// ============================================================================

const MAX_PATCH_FILE_BYTES: usize = 32 * 1024 * 1024;

fn pathAlreadyLoaded(loaded: []const OwnedVfsFile, path: []const u8): bool {
    return findOwnedFileIndex(loaded, path) != null;
}

/// Atomically validates ALL operations and hunks in `patch` against files inside `root_dir`,
/// then commits writes/renames/deletes only if 100% of validations succeed.
/// Strictly rejects any path escaping `root_dir`.
pub fn applyPatchToDir(
    alloc: std.mem.Allocator,
    root_dir: []const u8,
    patch: *const ParsedPatch,
): PatchStats! {
    // 1. Validate all paths strictly before touching the filesystem
    let op_i: usize = 0;
    while (op_i < patch.ops.items.len) {
        const op = patch.ops.items[op_i];
        validateRelativePath(op.path)?;
        if (op.move_to.len > 0) {
            validateRelativePath(op.move_to)?;
        }
        op_i += 1;
    }

    // 2. Open root directory via std.Io.Dir
    const io = std.Io.Threaded.global_single_threaded.io();
    let dir = if (std.fs.path.isAbsolute(root_dir))
        std.Io.Dir.openDirAbsolute(io, root_dir, .{}) catch return PatchError.IoError
    else
        std.Io.Dir.cwd().openDir(io, root_dir, .{}) catch return PatchError.IoError;
    defer dir.close(io);

    // 3. Load all referenced existing files from disk into an in-memory snapshot
    let loaded = ManagedVec<OwnedVfsFile>.init(alloc);
    defer {
        let k: usize = 0;
        while (k < loaded.items.len) {
            if (loaded.items[k].path.len > 0) freeBytes(alloc, loaded.items[k].path);
            if (loaded.items[k].content.len > 0) freeBytes(alloc, loaded.items[k].content);
            k += 1;
        }
        loaded.deinit();
    }

    op_i = 0;
    while (op_i < patch.ops.items.len) {
        const op = patch.ops.items[op_i];
        // Probe op.path
        if (!pathAlreadyLoaded(loaded.items, op.path)) {
            let probe_err = false;
            const maybe_bytes: ([]u8)? = dir.readFileAlloc(io, op.path, alloc, .limited(MAX_PATCH_FILE_BYTES)) catch |e| {
                if (e != error.FileNotFound) {
                    probe_err = true;
                }
                null
            };
            if (probe_err) {
                return PatchError.IoError;
            }
            if (bytes := maybe_bytes) {
                errdefer freeBytes(alloc, bytes);
                const p_copy = dupBytes(alloc, op.path)?;
                errdefer if (p_copy.len > 0) freeBytes(alloc, p_copy);
                loaded.push(OwnedVfsFile {
                    path: p_copy,
                    content: bytes,
                }) catch return PatchError.OutOfMemory;
            }
        }
        // Probe op.move_to (to detect FileAlreadyExists during dry-run)
        if (op.move_to.len > 0 && !pathAlreadyLoaded(loaded.items, op.move_to)) {
            let probe_err = false;
            const maybe_bytes: ([]u8)? = dir.readFileAlloc(io, op.move_to, alloc, .limited(MAX_PATCH_FILE_BYTES)) catch |e| {
                if (e != error.FileNotFound) {
                    probe_err = true;
                }
                null
            };
            if (probe_err) {
                return PatchError.IoError;
            }
            if (bytes := maybe_bytes) {
                errdefer freeBytes(alloc, bytes);
                const p_copy = dupBytes(alloc, op.move_to)?;
                errdefer if (p_copy.len > 0) freeBytes(alloc, p_copy);
                loaded.push(OwnedVfsFile {
                    path: p_copy,
                    content: bytes,
                }) catch return PatchError.OutOfMemory;
            }
        }
        op_i += 1;
    }

    // Build VfsFile view slice for dry-run atomic validation
    let vfs_views = ManagedVec<VfsFile>.init(alloc);
    defer vfs_views.deinit();
    let li: usize = 0;
    while (li < loaded.items.len) {
        vfs_views.push(VfsFile {
            path: loaded.items[li].path,
            content: loaded.items[li].content,
        }) catch return PatchError.OutOfMemory;
        li += 1;
    }

    // 4. Dry-run atomic validation & computation in memory (ZERO disk writes yet)
    let plan = applyPatchInMemory(alloc, vfs_views.items, patch)?;
    defer plan.deinit();

    // 5. Commit validated changes to `root_dir`
    let ci: usize = 0;
    while (ci < plan.changes.items.len) {
        const ch = plan.changes.items[ci];
        if (ch.action == PatchActionKind.Added || ch.action == PatchActionKind.Updated || ch.action == PatchActionKind.Moved) {
            if (parent_dir := std.fs.path.dirname(ch.path)) {
                if (parent_dir.len > 0) {
                    dir.createDirPath(io, parent_dir) catch return PatchError.IoError;
                }
            }
            dir.writeFile(io, .{ .sub_path = ch.path, .data = ch.content }) catch return PatchError.IoError;
            if (ch.action == PatchActionKind.Moved && ch.old_path.len > 0) {
                dir.deleteFile(io, ch.old_path) catch return PatchError.IoError;
            }
        } else if (ch.action == PatchActionKind.Deleted) {
            dir.deleteFile(io, ch.path) catch return PatchError.IoError;
        }
        ci += 1;
    }

    return plan.stats;
}

export * from "./aiderSearchReplace.cp";
