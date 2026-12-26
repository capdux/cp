// Origin: /data/dev/capcode/src/opencode/core/vcsCore.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// Pure-CP Strict-RAII Multi-File Unified Diff / Git Patch Splitter (cap:git/patchSplit).
// Zero `unsafe`, zero manual heap allocations; provides both zero-alloc slice views and RAII owned chunks.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

// ============================================================================
// 1. Errors & Data Structures
// ============================================================================

pub err PatchSplitError {
    OutOfMemory,
}

/// Added/deleted line and hunk counts for a unified diff chunk.
pub struct PatchLineCounts {
    pub additions: usize = 0,
    pub deletions: usize = 0,
    pub hunks: usize = 0,
}

/// Zero-copy single-file view sliced directly from a multi-file git/unified diff buffer.
pub struct GitPatchChunkView {
    pub file_path: []const u8 = "",
    pub old_path: []const u8 = "",
    pub new_path: []const u8 = "",
    pub raw: []const u8 = "",
    pub start_offset: usize = 0,
    pub end_offset: usize = 0,
    pub additions: usize = 0,
    pub deletions: usize = 0,
    pub hunks: usize = 0,
    pub is_new_file: bool = false,
    pub is_deleted_file: bool = false,
    pub is_renamed: bool = false,
    pub is_binary: bool = false,
}

/// Strict-RAII owned single-file patch chunk (independent lifetime from source diff buffer).
pub struct OwnedGitPatchChunk {
    pub file_path: OwnedBytes,
    pub old_path: OwnedBytes,
    pub new_path: OwnedBytes,
    pub raw: OwnedBytes,
    pub additions: usize = 0,
    pub deletions: usize = 0,
    pub hunks: usize = 0,
    pub is_new_file: bool = false,
    pub is_deleted_file: bool = false,
    pub is_renamed: bool = false,
    pub is_binary: bool = false,
    active: bool = true,

    pub fn filePathSlice(): []const u8 {
        return _.file_path.asSlice();
    }

    pub fn oldPathSlice(): []const u8 {
        return _.old_path.asSlice();
    }

    pub fn newPathSlice(): []const u8 {
        return _.new_path.asSlice();
    }

    pub fn rawSlice(): []const u8 {
        return _.raw.asSlice();
    }

    ~init() {
        if (_.active) {
            _.file_path.deinit();
            _.old_path.deinit();
            _.new_path.deinit();
            _.raw.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

fn freeOwnedPatchVec(vec: *ManagedVec<OwnedGitPatchChunk>) {
    let i: usize = 0;
    while (i < vec.length()) : (i += 1) {
        if (item := vec.atMut(i)) item.deinit();
    }
    vec.deinit();
}

/// Strict-RAII collection of owned per-file patch chunks with deterministic automatic cleanup.
pub struct GitPatchSplitResult {
    chunks: ManagedVec<OwnedGitPatchChunk>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): GitPatchSplitResult {
        return GitPatchSplitResult {
            chunks: ManagedVec<OwnedGitPatchChunk>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            freeOwnedPatchVec(*_.chunks);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn count(): usize {
        return _.chunks.length();
    }

    pub fn isEmpty(): bool {
        return _.chunks.length() == 0;
    }

    pub fn chunkAt(*_, idx: usize): (*OwnedGitPatchChunk)? {
        return _.chunks.atMut(idx);
    }

    pub fn filePathAt(*_, idx: usize): ([]const u8)? {
        const ch = _.chunks.atMut(idx) orelse return null;
        return ch.filePathSlice();
    }

    pub fn rawAt(*_, idx: usize): ([]const u8)? {
        const ch = _.chunks.atMut(idx) orelse return null;
        return ch.rawSlice();
    }
}

// ============================================================================
// 2. Path Extraction & Line Counting Helpers
// ============================================================================

fn stripPatchPath(raw_path: []const u8): ([]const u8)? {
    let token = raw_path;
    if (tab := std.mem.indexOfScalar(u8, token, '\t')) {
        token = token[0..tab];
    }
    token = std.mem.trim(u8, token, " \r\n");
    if (token.len >= 2 && token[0] == '"' && token[token.len - 1] == '"') {
        token = token[1 .. token.len - 1];
    }
    if (token.len == 0 || std.mem.eql(u8, token, "/dev/null")) return null;
    if (std.mem.startsWith(u8, token, "a/") || std.mem.startsWith(u8, token, "b/")) {
        return token[2..];
    }
    return token;
}

/// Counts added lines, deleted lines, and hunk headers (`@@ `) in a unified diff,
/// ignoring `+++` and `---` file header lines.
pub fn countPatchLines(patch: []const u8): PatchLineCounts {
    let counts = PatchLineCounts {};
    let start: usize = 0;
    let i: usize = 0;
    while (i <= patch.len) : (i += 1) {
        if (i == patch.len || patch[i] == '\n') {
            let end = i;
            if (end > start && patch[end - 1] == '\r') end -= 1;
            const line = patch[start..end];
            if (line.len > 0) {
                if (std.mem.startsWith(u8, line, "@@ ")) {
                    counts.hunks += 1;
                } else if (line[0] == '+' && !std.mem.startsWith(u8, line, "+++")) {
                    counts.additions += 1;
                } else if (line[0] == '-' && !std.mem.startsWith(u8, line, "---")) {
                    counts.deletions += 1;
                }
            }
            start = i + 1;
        }
    }
    return counts;
}

/// Extracts the primary target file path from a single-file git or unified diff chunk.
/// Resolution priority: `+++ ` > `rename to ` > `--- ` > `diff --git a/... b/...`.
pub fn extractFileFromPatchChunk(chunk: []const u8): ([]const u8)? {
    let plus_path: ([]const u8)? = null;
    let rename_to_path: ([]const u8)? = null;
    let minus_path: ([]const u8)? = null;
    let git_header_path: ([]const u8)? = null;

    let start: usize = 0;
    let i: usize = 0;
    while (i <= chunk.len) : (i += 1) {
        if (i == chunk.len || chunk[i] == '\n') {
            let end = i;
            if (end > start && chunk[end - 1] == '\r') end -= 1;
            const line = chunk[start..end];
            if (plus_path == null && std.mem.startsWith(u8, line, "+++ ")) {
                plus_path = stripPatchPath(line[4..]);
            } else if (rename_to_path == null && std.mem.startsWith(u8, line, "rename to ")) {
                rename_to_path = stripPatchPath(line[10..]);
            } else if (minus_path == null && std.mem.startsWith(u8, line, "--- ")) {
                minus_path = stripPatchPath(line[4..]);
            } else if (git_header_path == null && std.mem.startsWith(u8, line, "diff --git ")) {
                const rest = line[11..];
                if (sep := std.mem.indexOf(u8, rest, " b/")) {
                    git_header_path = stripPatchPath(rest[sep + 1 ..]);
                }
            }
            start = i + 1;
        }
    }

    if (p := plus_path) return p;
    if (r := rename_to_path) return r;
    if (m := minus_path) return m;
    return git_header_path;
}

fn buildChunkView(full_text: []const u8, start_off: usize, end_off: usize): GitPatchChunkView {
    const raw = full_text[start_off..end_off];
    let view = GitPatchChunkView {
        raw: raw,
        start_offset: start_off,
        end_offset: end_off,
    };

    let old_p: ([]const u8)? = null;
    let new_p: ([]const u8)? = null;
    let git_old: ([]const u8)? = null;
    let git_new: ([]const u8)? = null;

    let start: usize = 0;
    let i: usize = 0;
    while (i <= raw.len) : (i += 1) {
        if (i == raw.len || raw[i] == '\n') {
            let end = i;
            if (end > start && raw[end - 1] == '\r') end -= 1;
            const line = raw[start..end];
            if (std.mem.startsWith(u8, line, "diff --git ")) {
                const rest = line[11..];
                if (sep := std.mem.indexOf(u8, rest, " b/")) {
                    git_old = stripPatchPath(rest[0..sep]);
                    git_new = stripPatchPath(rest[sep + 1 ..]);
                }
            } else if (std.mem.startsWith(u8, line, "new file mode ")) {
                view.is_new_file = true;
            } else if (std.mem.startsWith(u8, line, "deleted file mode ")) {
                view.is_deleted_file = true;
            } else if (std.mem.startsWith(u8, line, "rename from ")) {
                old_p = stripPatchPath(line[12..]);
                view.is_renamed = true;
            } else if (std.mem.startsWith(u8, line, "rename to ")) {
                new_p = stripPatchPath(line[10..]);
                view.is_renamed = true;
            } else if (std.mem.startsWith(u8, line, "Binary files ") || std.mem.eql(u8, line, "GIT binary patch")) {
                view.is_binary = true;
            } else if (std.mem.startsWith(u8, line, "--- ")) {
                const parsed = stripPatchPath(line[4..]);
                if (parsed == null) {
                    view.is_new_file = true;
                } else if (old_p == null) {
                    old_p = parsed;
                }
            } else if (std.mem.startsWith(u8, line, "+++ ")) {
                const parsed = stripPatchPath(line[4..]);
                if (parsed == null) {
                    view.is_deleted_file = true;
                } else if (new_p == null) {
                    new_p = parsed;
                }
            } else if (std.mem.startsWith(u8, line, "@@ ")) {
                view.hunks += 1;
            } else if (line.len > 0 && line[0] == '+' && !std.mem.startsWith(u8, line, "+++")) {
                view.additions += 1;
            } else if (line.len > 0 && line[0] == '-' && !std.mem.startsWith(u8, line, "---")) {
                view.deletions += 1;
            }
            start = i + 1;
        }
    }

    const resolved_old = old_p orelse git_old;
    const resolved_new = new_p orelse git_new;
    view.old_path = resolved_old orelse "";
    view.new_path = resolved_new orelse "";
    view.file_path = resolved_new orelse (resolved_old orelse "");
    return view;
}

// ============================================================================
// 3. Zero-Alloc Streaming Splitter & RAII Multi-File Patch Splitters
// ============================================================================

fn findFirstBoundary(text: []const u8, marker: []const u8): usize? {
    if (text.len == 0) return null;
    if (std.mem.startsWith(u8, text, marker)) return 0;
    return findNextBoundaryAfter(text, 0, marker);
}

fn findNextBoundaryAfter(text: []const u8, cur_start: usize, marker: []const u8): usize? {
    let i = cur_start;
    while (i < text.len) : (i += 1) {
        if (text[i] == '\n' && i + 1 + marker.len <= text.len) {
            if (std.mem.eql(u8, text[i + 1 .. i + 1 + marker.len], marker)) {
                return i + 1;
            }
        }
    }
    return null;
}

fn isUnifiedHeaderAt(text: []const u8, line_start: usize): bool {
    if (!std.mem.startsWith(u8, text[line_start..], "--- ")) return false;
    const nl = std.mem.indexOfScalarPos(u8, text, line_start, '\n') orelse return false;
    const next_line = nl + 1;
    if (next_line + 4 > text.len) return false;
    return std.mem.startsWith(u8, text[next_line..], "+++ ");
}

fn findFirstUnifiedBoundary(text: []const u8): usize? {
    if (text.len == 0) return null;
    if (isUnifiedHeaderAt(text, 0)) return 0;
    return findNextUnifiedBoundaryAfter(text, 0);
}

fn findNextUnifiedBoundaryAfter(text: []const u8, cur_start: usize): usize? {
    let i = cur_start;
    while (i < text.len) : (i += 1) {
        if (text[i] == '\n' && i + 1 < text.len) {
            if (isUnifiedHeaderAt(text, i + 1)) return i + 1;
        }
    }
    return null;
}

/// Zero-heap-allocation iterator that splits a multi-file `git diff` (or plain unified diff)
/// into per-file `GitPatchChunkView` slices. When `truncated` is true, drops the final potentially
/// incomplete file chunk (exact parity with OpenCode `VcsPatch.splitGitPatch`).
pub struct GitPatchChunkIter {
    text: []const u8 = "",
    use_git_marker: bool = true,
    truncated: bool = false,
    next_start: usize? = null,

    pub static fn init(patch_text: []const u8, truncated: bool): GitPatchChunkIter {
        if (first_git := findFirstBoundary(patch_text, "diff --git ")) {
            return GitPatchChunkIter {
                text: patch_text,
                use_git_marker: true,
                truncated: truncated,
                next_start: first_git,
            };
        }
        if (first_uni := findFirstUnifiedBoundary(patch_text)) {
            return GitPatchChunkIter {
                text: patch_text,
                use_git_marker: false,
                truncated: truncated,
                next_start: first_uni,
            };
        }
        return GitPatchChunkIter {
            text: patch_text,
            use_git_marker: true,
            truncated: truncated,
            next_start: null,
        };
    }

    pub fn next(*_): GitPatchChunkView? {
        const cur_start = _.next_start orelse return null;
        const next_bound: usize? = if (_.use_git_marker)
            findNextBoundaryAfter(_.text, cur_start, "diff --git ")
        else
            findNextUnifiedBoundaryAfter(_.text, cur_start);

        if (nb := next_bound) {
            _.next_start = nb;
            return buildChunkView(_.text, cur_start, nb);
        }

        // Last chunk in the stream
        _.next_start = null;
        if (_.truncated) {
            return null;
        }
        return buildChunkView(_.text, cur_start, _.text.len);
    }
}

/// Splits multi-file unified diff / `git diff` text into a `ManagedVec<GitPatchChunkView>` of
/// zero-copy slices backed by `patch_text`.
pub fn splitGitPatchViews(
    alloc: std.mem.Allocator,
    patch_text: []const u8,
    truncated: bool,
): ManagedVec<GitPatchChunkView> ! PatchSplitError {
    let out = ManagedVec<GitPatchChunkView>.init(alloc);
    errdefer out.deinit();

    let it = GitPatchChunkIter.init(patch_text, truncated);
    while (view := it.next()) {
        out.push(view) catch return PatchSplitError.OutOfMemory;
    }
    return out;
}

/// Splits multi-file unified diff / `git diff` text into an RAII `GitPatchSplitResult` containing
/// independent owned per-file patch structs (with path, raw diff bytes, and hunk/line stats).
pub fn splitGitPatch(
    alloc: std.mem.Allocator,
    patch_text: []const u8,
    truncated: bool,
): GitPatchSplitResult ! PatchSplitError {
    let result = GitPatchSplitResult.init(alloc);
    errdefer result.deinit();

    let it = GitPatchChunkIter.init(patch_text, truncated);
    while (view := it.next()) {
        result.chunks.reserve(1) catch return PatchSplitError.OutOfMemory;
        let fp = OwnedBytes.fromSlice(alloc, view.file_path) catch return PatchSplitError.OutOfMemory;
        let op = OwnedBytes.fromSlice(alloc, view.old_path) catch {
            fp.deinit();
            return PatchSplitError.OutOfMemory;
        };
        let np = OwnedBytes.fromSlice(alloc, view.new_path) catch {
            fp.deinit();
            op.deinit();
            return PatchSplitError.OutOfMemory;
        };
        let rb = OwnedBytes.fromSlice(alloc, view.raw) catch {
            fp.deinit();
            op.deinit();
            np.deinit();
            return PatchSplitError.OutOfMemory;
        };
        let owned = OwnedGitPatchChunk {
            file_path: fp,
            old_path: op,
            new_path: np,
            raw: rb,
            additions: view.additions,
            deletions: view.deletions,
            hunks: view.hunks,
            is_new_file: view.is_new_file,
            is_deleted_file: view.is_deleted_file,
            is_renamed: view.is_renamed,
            is_binary: view.is_binary,
            active: true,
        };
        result.chunks.push(move owned) catch return PatchSplitError.OutOfMemory;
    }

    return result;
}
