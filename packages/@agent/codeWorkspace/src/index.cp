// @agent/codeWorkspace — Pure-CP multi-tenant coding agent workspace, precision patch & RepoMap engine
// Features:
//   1. Strict Tenant Path Sandbox (`TenantPathJail`):
//      Canonicalizes relative paths and blocks `..` traversal, null-byte / control-char injection,
//      Unix/UNC absolute escapes, Windows drive prefixes, and sensitive file blacklists
//      (`.env`, `.git/config`, `id_rsa`, `*.pem`, `*.key`, plus custom tenant deny rules).
//   2. Multi-Tenant In-Memory VFS & Quota Enforcement (`CodeWorkspaceHub`):
//      Complete physical tenant isolation, per-tenant `max_files` / `max_total_bytes` /
//      `max_file_bytes` quotas, revision audit log, and dirty changeset export.
//   3. Precision Patch Engine (`applyUnifiedPatch` / `applySearchReplace` / `applySearchReplaceBlocks`):
//      Multi-hunk Unified Diff (`@@ -a,b +c,d @@`) and exact `SEARCH/REPLACE` patching with strict
//      context/deletion verification and atomic rollback on any hunk or quota failure.
//   4. Compact Multi-Language RepoMap (`buildRepoMap`):
//      Zero-FFI top-level symbol skeleton extraction for `.cp`, `.zig`, `.rs`, `.ts`, `.js`, `.py`
//      with keyword-weighted relevance ranking and `max_chars` / `max_tokens_est` budget trimming.
//   5. Zstd Checkpoint Snapshot & Restore (`snapshotTenant` / `restoreTenant`):
//      Serializes a tenant's full file tree, quota, and revision history into a `"CWK1"` binary
//      payload compressed via `cap:pack` (RFC 8878 Zstd) for lossless Capdux hibernation & rollback.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const SNAPSHOT_MAGIC: []const u8 = "CWK1";
pub const SNAPSHOT_VERSION: u8 = 1;
pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_SNAPSHOT_BYTES: usize = 64 * 1024 * 1024;
pub const DEFAULT_MAX_PATH_LEN: usize = 512;
pub const DEFAULT_MAX_FILES: usize = 256;
pub const DEFAULT_MAX_TOTAL_BYTES: usize = 8 * 1024 * 1024;
pub const DEFAULT_MAX_FILE_BYTES: usize = 1024 * 1024;

pub err WorkspaceError {
    OutOfMemory,
    EmptyTenantId,
    EmptyPath,
    PathTooLong,
    PathTraversal,
    SensitivePathBlocked,
    QuotaExceeded,
    TenantNotFound,
    FileNotFound,
    ContextMismatch,
    PatchMalformed,
    AmbiguousMatch,
    CompressionFailed,
    DecompressionFailed,
    InvalidSnapshotBlob,
}

// ============================================================================
// 1. Enums & Configuration / Result Models
// ============================================================================

pub enum RevisionOp: u8 {
    Write = 0,
    Delete = 1,
    UnifiedPatch = 2,
    SearchReplace = 3,

    pub static fn fromU8(v: u8): RevisionOp! {
        return switch (v) {
            0 => .Write,
            1 => .Delete,
            2 => .UnifiedPatch,
            3 => .SearchReplace,
            else => WorkspaceError.InvalidSnapshotBlob,
        };
    }
}

pub enum SourceLang: u8 {
    Unknown = 0,
    Cp = 1,
    Zig = 2,
    Rust = 3,
    TypeScript = 4,
    JavaScript = 5,
    Python = 6,

    pub static fn fromPath(path: []const u8): SourceLang {
        if (endsWithIgnoreCase(path, ".cp")) return .Cp;
        if (endsWithIgnoreCase(path, ".zig")) return .Zig;
        if (endsWithIgnoreCase(path, ".rs")) return .Rust;
        if (endsWithIgnoreCase(path, ".ts") || endsWithIgnoreCase(path, ".tsx")) return .TypeScript;
        if (endsWithIgnoreCase(path, ".js") || endsWithIgnoreCase(path, ".jsx") || endsWithIgnoreCase(path, ".mjs")) return .JavaScript;
        if (endsWithIgnoreCase(path, ".py")) return .Python;
        return .Unknown;
    }
}

pub struct TenantQuota {
    max_files: usize = DEFAULT_MAX_FILES,
    max_total_bytes: usize = DEFAULT_MAX_TOTAL_BYTES,
    max_file_bytes: usize = DEFAULT_MAX_FILE_BYTES,
    zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
}

pub struct TenantStats {
    file_count: usize,
    total_bytes: usize,
    revision_count: usize,
    next_rev_id: u64,
    dirty_files: usize,
}

pub struct RepoMapOptions {
    query: []const u8 = "",
    max_chars: usize = 4096,
    max_tokens_est: usize = 0,
    max_symbols_per_file: usize = 32,
}

pub struct RepoMapResult {
    text: []u8,
    files_scanned: usize,
    files_included: usize,
    symbols_included: usize,
    truncated: bool,
    est_tokens: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.text.len > 0) {
            alloc.free(_.text);
            _.text = &.{};
        }
    }
}

pub struct ChangesetEntry {
    path: []u8,
    content: []u8,
    revision: u64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) alloc.free(_.path);
        if (_.content.len > 0) alloc.free(_.content);
        _.path = &.{};
        _.content = &.{};
    }
}

pub struct ChangesetExport {
    entries: std.ArrayListUnmanaged(ChangesetEntry) = .empty,

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(alloc);
            i += 1;
        }
        _.entries.deinit(alloc);
    }
}

pub struct SnapshotArtifact {
    compressed: []u8,
    raw_bytes: usize,
    compressed_bytes: usize,
    file_count: usize,
    revision_count: usize,

    pub fn compressionRatio(): f64 {
        if (_.compressed_bytes == 0) return 0.0;
        return (_.raw_bytes as f64) / (_.compressed_bytes as f64);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.compressed.len > 0) {
            alloc.free(_.compressed);
            _.compressed = &.{};
        }
    }
}

pub struct RestoreSummary {
    file_count: usize,
    total_bytes: usize,
    revision_count: usize,
    next_rev_id: u64,
}

// ============================================================================
// 2. Internal Byte / String / Serialization Helpers
// ============================================================================

fn dupeOrEmpty(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) return &.{};
    return alloc.dupe(u8, src) catch return WorkspaceError.OutOfMemory;
}

fn endsWithIgnoreCase(haystack: []const u8, suffix: []const u8): bool {
    if (haystack.len < suffix.len) return false;
    const tail = haystack[haystack.len - suffix.len ..];
    return std.ascii.eqlIgnoreCase(tail, suffix);
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.ascii.eqlIgnoreCase(haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn writeU32Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): void! {
    let tmp: [4]u8 = undefined;
    std.mem.writeInt(u32, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch return WorkspaceError.OutOfMemory;
}

fn writeU64Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): void! {
    let tmp: [8]u8 = undefined;
    std.mem.writeInt(u64, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch return WorkspaceError.OutOfMemory;
}

fn writeI64Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): void! {
    let tmp: [8]u8 = undefined;
    std.mem.writeInt(i64, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch return WorkspaceError.OutOfMemory;
}

fn readU32Le(src: []const u8, pos: *usize): u32! {
    if (pos.* + 4 > src.len) return WorkspaceError.InvalidSnapshotBlob;
    const v = std.mem.readInt(u32, src[pos.* .. pos.* + 4][0..4], .little);
    pos.* += 4;
    return v;
}

fn readU64Le(src: []const u8, pos: *usize): u64! {
    if (pos.* + 8 > src.len) return WorkspaceError.InvalidSnapshotBlob;
    const v = std.mem.readInt(u64, src[pos.* .. pos.* + 8][0..8], .little);
    pos.* += 8;
    return v;
}

fn readI64Le(src: []const u8, pos: *usize): i64! {
    if (pos.* + 8 > src.len) return WorkspaceError.InvalidSnapshotBlob;
    const v = std.mem.readInt(i64, src[pos.* .. pos.* + 8][0..8], .little);
    pos.* += 8;
    return v;
}

fn readLenSlice(src: []const u8, pos: *usize): []const u8! {
    const n = readU32Le(src, pos)? as usize;
    if (pos.* + n > src.len) return WorkspaceError.InvalidSnapshotBlob;
    const out = src[pos.* .. pos.* + n];
    pos.* += n;
    return out;
}

// ============================================================================
// 3. Strict Tenant Path Sandbox (`TenantPathJail`)
// ============================================================================

pub struct TenantPathJail {
    alloc: std.mem.Allocator,
    max_path_len: usize = DEFAULT_MAX_PATH_LEN,
    block_default_sensitive: bool = true,
    custom_denied: std.ArrayListUnmanaged([]u8) = .empty,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): TenantPathJail {
        return TenantPathJail {
            alloc: alloc,
            max_path_len: DEFAULT_MAX_PATH_LEN,
            block_default_sensitive: true,
            custom_denied: .empty,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.custom_denied.items.len) {
                if (_.custom_denied.items[i].len > 0) {
                    _.alloc.free(_.custom_denied.items[i]);
                }
                i += 1;
            }
            _.custom_denied.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Adds a custom sensitive path pattern (exact path/basename, suffix `*ext`, or dir prefix `dir/`).
    pub fn addDeniedPattern(*_, pattern: []const u8): void! {
        if (pattern.len == 0) return WorkspaceError.EmptyPath;
        const owned = _.alloc.dupe(u8, pattern) catch return WorkspaceError.OutOfMemory;
        errdefer _.alloc.free(owned);
        _.custom_denied.append(_.alloc, owned) catch return WorkspaceError.OutOfMemory;
    }

    /// Validates and canonicalizes a tenant-relative workspace path.
    /// Rejects `..` traversal, null/control bytes, Unix/UNC absolute paths, Windows drive prefixes,
    /// and sensitive file patterns. Caller owns returned slice.
    pub fn normalizePath(alloc: std.mem.Allocator, raw_path: []const u8): []u8! {
        if (raw_path.len == 0) return WorkspaceError.EmptyPath;
        if (raw_path.len > _.max_path_len) return WorkspaceError.PathTooLong;

        // 1. Reject null bytes and ASCII control characters
        let ci: usize = 0;
        while (ci < raw_path.len) {
            const c = raw_path[ci];
            if (c == 0 || c < 0x20 || c == 0x7f) {
                return WorkspaceError.PathTraversal;
            }
            ci += 1;
        }

        // 2. Reject Unix absolute paths, UNC paths, and Windows drive prefixes (e.g. C:\foo or C:foo)
        if (raw_path[0] == '/' || raw_path[0] == '\\') {
            return WorkspaceError.PathTraversal;
        }
        if (raw_path.len >= 2 && std.ascii.isAlphabetic(raw_path[0]) && raw_path[1] == ':') {
            return WorkspaceError.PathTraversal;
        }

        // 3. Split on '/' and '\', reject any '..' segment, skip '.' and empty segments
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        let pos: usize = 0;
        let seg_count: usize = 0;
        while (pos < raw_path.len) {
            while (pos < raw_path.len && (raw_path[pos] == '/' || raw_path[pos] == '\\')) {
                pos += 1;
            }
            if (pos >= raw_path.len) break;

            const seg_start = pos;
            while (pos < raw_path.len && raw_path[pos] != '/' && raw_path[pos] != '\\') {
                pos += 1;
            }
            const seg = raw_path[seg_start..pos];

            if (std.mem.eql(u8, seg, ".")) {
                continue;
            }
            if (std.mem.eql(u8, seg, "..")) {
                return WorkspaceError.PathTraversal;
            }
            // Also reject Windows-style embedded drive/colon segments like "C:"
            if (seg.len >= 2 && std.ascii.isAlphabetic(seg[0]) && seg[1] == ':') {
                return WorkspaceError.PathTraversal;
            }

            if (seg_count > 0) {
                out.append(alloc, '/') catch return WorkspaceError.OutOfMemory;
            }
            out.appendSlice(alloc, seg) catch return WorkspaceError.OutOfMemory;
            seg_count += 1;
        }

        if (out.items.len == 0) {
            return WorkspaceError.EmptyPath;
        }

        // 4. Sensitive file blacklist enforcement
        if (_.isSensitivePath(out.items)) {
            return WorkspaceError.SensitivePathBlocked;
        }

        return out.toOwnedSlice(alloc) catch return WorkspaceError.OutOfMemory;
    }

    pub fn isSensitivePath(canonical_path: []const u8): bool {
        const base = pathBasename(canonical_path);

        if (_.block_default_sensitive) {
            if (std.ascii.eqlIgnoreCase(base, ".env")) return true;
            if (base.len > 5 && std.ascii.eqlIgnoreCase(base[0..5], ".env.")) return true;
            if (std.ascii.eqlIgnoreCase(base, "id_rsa") || std.ascii.eqlIgnoreCase(base, "id_rsa.pub")) return true;
            if (std.ascii.eqlIgnoreCase(base, "id_ed25519") || std.ascii.eqlIgnoreCase(base, "id_ed25519.pub")) return true;
            if (std.ascii.eqlIgnoreCase(base, "id_ecdsa") || std.ascii.eqlIgnoreCase(base, "id_ecdsa.pub")) return true;
            if (std.ascii.eqlIgnoreCase(base, ".npmrc") || std.ascii.eqlIgnoreCase(base, ".netrc")) return true;
            if (std.ascii.eqlIgnoreCase(base, "secrets.json") || std.ascii.eqlIgnoreCase(base, "credentials.json")) return true;
            if (endsWithIgnoreCase(base, ".pem") || endsWithIgnoreCase(base, ".key") ||
                endsWithIgnoreCase(base, ".p12") || endsWithIgnoreCase(base, ".pfx"))
            {
                return true;
            }
            if (std.ascii.eqlIgnoreCase(canonical_path, ".git/config") ||
                std.ascii.eqlIgnoreCase(canonical_path, ".git/credentials") ||
                containsIgnoreCase(canonical_path, "/.git/config") ||
                containsIgnoreCase(canonical_path, "/.git/credentials"))
            {
                return true;
            }
        }

        let i: usize = 0;
        while (i < _.custom_denied.items.len) {
            const pat = _.custom_denied.items[i];
            if (matchesDenyPattern(canonical_path, base, pat)) {
                return true;
            }
            i += 1;
        }

        return false;
    }
}

fn pathBasename(path: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, path, '/')) {
        return path[idx + 1 ..];
    }
    return path;
}

fn matchesDenyPattern(path: []const u8, base: []const u8, pattern: []const u8): bool {
    if (pattern.len == 0) return false;
    if (pattern[0] == '*') {
        const suffix = pattern[1..];
        return endsWithIgnoreCase(path, suffix) || endsWithIgnoreCase(base, suffix);
    }
    if (pattern[pattern.len - 1] == '/') {
        if (path.len >= pattern.len && std.ascii.eqlIgnoreCase(path[0..pattern.len], pattern)) {
            return true;
        }
        return containsIgnoreCase(path, pattern);
    }
    return std.ascii.eqlIgnoreCase(path, pattern) || std.ascii.eqlIgnoreCase(base, pattern);
}

// ============================================================================
// 4. Precision Patch Engine (`applyUnifiedPatchContent` & `applySearchReplace*`)
// ============================================================================

struct HunkHeader {
    old_start: usize,
    old_count: usize,
    new_start: usize,
    new_count: usize,
}

fn splitLines(alloc: std.mem.Allocator, text: []const u8): std.ArrayListUnmanaged([]const u8)! {
    let lines: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer lines.deinit(alloc);

    if (text.len == 0) return lines;

    let start: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        if (text[i] == '\n') {
            let end = i;
            if (end > start && text[end - 1] == '\r') {
                end -= 1;
            }
            lines.append(alloc, text[start..end]) catch return WorkspaceError.OutOfMemory;
            start = i + 1;
        }
        i += 1;
    }
    if (start < text.len) {
        let end = text.len;
        if (end > start && text[end - 1] == '\r') {
            end -= 1;
        }
        lines.append(alloc, text[start..end]) catch return WorkspaceError.OutOfMemory;
    }
    return lines;
}

fn parseRangePair(s: []const u8): struct { start: usize, count: usize }! {
    if (s.len == 0) return WorkspaceError.PatchMalformed;
    if (comma := std.mem.indexOfScalar(u8, s, ',')) {
        const a = std.fmt.parseInt(usize, s[0..comma], 10) catch return WorkspaceError.PatchMalformed;
        const b = std.fmt.parseInt(usize, s[comma + 1 ..], 10) catch return WorkspaceError.PatchMalformed;
        return .{ start: a, count: b };
    }
    const a = std.fmt.parseInt(usize, s, 10) catch return WorkspaceError.PatchMalformed;
    return .{ start: a, count: 1 };
}

fn parseHunkHeader(line: []const u8): HunkHeader! {
    if (!std.mem.startsWith(u8, line, "@@ -")) return WorkspaceError.PatchMalformed;
    const after_minus = line[4..];
    const space_idx = std.mem.indexOfScalar(u8, after_minus, ' ') orelse return WorkspaceError.PatchMalformed;
    const old_part = after_minus[0..space_idx];

    const rest1 = after_minus[space_idx + 1 ..];
    if (!std.mem.startsWith(u8, rest1, "+")) return WorkspaceError.PatchMalformed;
    const after_plus = rest1[1..];
    const close_idx = std.mem.indexOf(u8, after_plus, " @@") orelse return WorkspaceError.PatchMalformed;
    const new_part = after_plus[0..close_idx];

    const old_pair = parseRangePair(old_part)?;
    const new_pair = parseRangePair(new_part)?;

    return HunkHeader {
        old_start: old_pair.start,
        old_count: old_pair.count,
        new_start: new_pair.start,
        new_count: new_pair.count,
    };
}

/// Pure, atomic multi-hunk Unified Diff engine (`@@ -a,b +c,d @@`).
/// Validates every context (' ') and deletion ('-') line strictly against `original`.
/// Returns a newly allocated patched buffer on full success, or `ContextMismatch`/`PatchMalformed`
/// without mutating `original`.
pub fn applyUnifiedPatchContent(
    alloc: std.mem.Allocator,
    original: []const u8,
    diff_text: []const u8,
): []u8! {
    if (diff_text.len == 0) return WorkspaceError.PatchMalformed;

    const had_trailing_nl = original.len > 0 && original[original.len - 1] == '\n';

    let orig_lines = splitLines(alloc, original)?;
    defer orig_lines.deinit(alloc);

    let diff_lines = splitLines(alloc, diff_text)?;
    defer diff_lines.deinit(alloc);

    let out_lines: std.ArrayListUnmanaged([]const u8) = .empty;
    defer out_lines.deinit(alloc);

    let orig_cursor: usize = 0;
    let di: usize = 0;
    let hunk_count: usize = 0;

    // Skip optional diff headers before first hunk
    while (di < diff_lines.items.len && !std.mem.startsWith(u8, diff_lines.items[di], "@@ ")) {
        const hdr = diff_lines.items[di];
        if (std.mem.startsWith(u8, hdr, "--- ") ||
            std.mem.startsWith(u8, hdr, "+++ ") ||
            std.mem.startsWith(u8, hdr, "diff ") ||
            std.mem.startsWith(u8, hdr, "index ") ||
            hdr.len == 0)
        {
            di += 1;
            continue;
        }
        return WorkspaceError.PatchMalformed;
    }

    while (di < diff_lines.items.len) {
        const line = diff_lines.items[di];
        if (line.len == 0) {
            di += 1;
            continue;
        }
        if (!std.mem.startsWith(u8, line, "@@ ")) {
            return WorkspaceError.PatchMalformed;
        }

        const hunk = parseHunkHeader(line)?;
        hunk_count += 1;
        di += 1;

        // Compute 0-based target start index in original
        const target_idx: usize = if (hunk.old_count == 0)
            (if (hunk.old_start == 0) 0 else hunk.old_start)
        else
            (if (hunk.old_start == 0) return WorkspaceError.PatchMalformed else hunk.old_start - 1);

        if (target_idx < orig_cursor || target_idx > orig_lines.items.len) {
            return WorkspaceError.ContextMismatch;
        }

        // Copy untouched lines prior to this hunk
        while (orig_cursor < target_idx) {
            out_lines.append(alloc, orig_lines.items[orig_cursor]) catch return WorkspaceError.OutOfMemory;
            orig_cursor += 1;
        }

        let seen_old: usize = 0;
        let seen_new: usize = 0;

        while (seen_old < hunk.old_count || seen_new < hunk.new_count) {
            if (di >= diff_lines.items.len) {
                return WorkspaceError.PatchMalformed;
            }
            const hline = diff_lines.items[di];
            di += 1;

            if (hline.len == 0) {
                // Treat bare empty line inside hunk as empty context line
                if (orig_cursor >= orig_lines.items.len || orig_lines.items[orig_cursor].len != 0) {
                    return WorkspaceError.ContextMismatch;
                }
                out_lines.append(alloc, orig_lines.items[orig_cursor]) catch return WorkspaceError.OutOfMemory;
                orig_cursor += 1;
                seen_old += 1;
                seen_new += 1;
                continue;
            }

            const tag = hline[0];
            const body = hline[1..];

            if (tag == ' ') {
                if (seen_old >= hunk.old_count || seen_new >= hunk.new_count) {
                    return WorkspaceError.PatchMalformed;
                }
                if (orig_cursor >= orig_lines.items.len || !std.mem.eql(u8, orig_lines.items[orig_cursor], body)) {
                    return WorkspaceError.ContextMismatch;
                }
                out_lines.append(alloc, orig_lines.items[orig_cursor]) catch return WorkspaceError.OutOfMemory;
                orig_cursor += 1;
                seen_old += 1;
                seen_new += 1;
            } else if (tag == '-') {
                if (seen_old >= hunk.old_count) {
                    return WorkspaceError.PatchMalformed;
                }
                if (orig_cursor >= orig_lines.items.len || !std.mem.eql(u8, orig_lines.items[orig_cursor], body)) {
                    return WorkspaceError.ContextMismatch;
                }
                orig_cursor += 1;
                seen_old += 1;
            } else if (tag == '+') {
                if (seen_new >= hunk.new_count) {
                    return WorkspaceError.PatchMalformed;
                }
                out_lines.append(alloc, body) catch return WorkspaceError.OutOfMemory;
                seen_new += 1;
            } else if (tag == '\\') {
                // "\ No newline at end of file" marker — ignore cleanly
                continue;
            } else {
                return WorkspaceError.PatchMalformed;
            }
        }

        // Skip optional trailing "\ No newline at end of file" marker after hunk
        if (di < diff_lines.items.len && std.mem.startsWith(u8, diff_lines.items[di], "\\")) {
            di += 1;
        }
    }

    if (hunk_count == 0) {
        return WorkspaceError.PatchMalformed;
    }

    // Copy remaining untouched lines after final hunk
    while (orig_cursor < orig_lines.items.len) {
        out_lines.append(alloc, orig_lines.items[orig_cursor]) catch return WorkspaceError.OutOfMemory;
        orig_cursor += 1;
    }

    // Assemble final output buffer
    let result: std.ArrayListUnmanaged(u8) = .empty;
    errdefer result.deinit(alloc);

    let oi: usize = 0;
    while (oi < out_lines.items.len) {
        if (oi > 0) {
            result.append(alloc, '\n') catch return WorkspaceError.OutOfMemory;
        }
        result.appendSlice(alloc, out_lines.items[oi]) catch return WorkspaceError.OutOfMemory;
        oi += 1;
    }
    if (out_lines.items.len > 0 && (had_trailing_nl || original.len == 0)) {
        result.append(alloc, '\n') catch return WorkspaceError.OutOfMemory;
    }

    return result.toOwnedSlice(alloc) catch return WorkspaceError.OutOfMemory;
}

/// Pure exact `SEARCH/REPLACE` patch over `original`.
/// When `require_unique` is true, rejects ambiguous multiple matches with `AmbiguousMatch`.
pub fn applySearchReplaceContent(
    alloc: std.mem.Allocator,
    original: []const u8,
    search: []const u8,
    replace: []const u8,
    require_unique: bool,
): []u8! {
    if (search.len == 0) return WorkspaceError.PatchMalformed;

    const first = std.mem.indexOf(u8, original, search) orelse return WorkspaceError.ContextMismatch;
    if (require_unique) {
        if (std.mem.indexOfPos(u8, original, first + 1, search) != null) {
            return WorkspaceError.AmbiguousMatch;
        }
    }

    const new_len = original.len - search.len + replace.len;
    let out = alloc.alloc(u8, new_len) catch return WorkspaceError.OutOfMemory;

    @memcpy(out[0..first], original[0..first]);
    @memcpy(out[first .. first + replace.len], replace);
    const tail_src = first + search.len;
    const tail_dst = first + replace.len;
    @memcpy(out[tail_dst..], original[tail_src..]);

    return out;
}

/// Applies one or more standard `<<<<<<< SEARCH` / `=======` / `>>>>>>> REPLACE` blocks atomically.
/// If any block fails to parse or match, nothing is committed and all intermediate memory is freed.
pub fn applySearchReplaceBlocksContent(
    alloc: std.mem.Allocator,
    original: []const u8,
    blocks_text: []const u8,
    require_unique: bool,
): []u8! {
    const start_marker = "<<<<<<< SEARCH\n";
    const mid_marker = "\n=======\n";
    const end_marker = "\n>>>>>>> REPLACE";

    let current = alloc.dupe(u8, original) catch return WorkspaceError.OutOfMemory;
    errdefer alloc.free(current);

    let pos: usize = 0;
    let applied: usize = 0;

    while (pos < blocks_text.len) {
        const s_idx_opt = std.mem.indexOfPos(u8, blocks_text, pos, start_marker);
        if (s_idx_opt == null) {
            break;
        }
        const s_idx = s_idx_opt.?;
        const search_start = s_idx + start_marker.len;

        const m_idx = std.mem.indexOfPos(u8, blocks_text, search_start, mid_marker) orelse return WorkspaceError.PatchMalformed;
        const replace_start = m_idx + mid_marker.len;

        const e_idx = std.mem.indexOfPos(u8, blocks_text, replace_start, end_marker) orelse return WorkspaceError.PatchMalformed;

        const search_body = blocks_text[search_start..m_idx];
        const replace_body = blocks_text[replace_start..e_idx];

        const next = applySearchReplaceContent(alloc, current, search_body, replace_body, require_unique)?;
        alloc.free(current);
        current = next;

        applied += 1;
        pos = e_idx + end_marker.len;
    }

    if (applied == 0) {
        return WorkspaceError.PatchMalformed;
    }

    return current;
}

// ============================================================================
// 5. Multi-Language RepoMap Symbol Skeleton Scanner
// ============================================================================

struct SymbolEntry {
    line: usize,
    signature: []const u8,
}

fn trimLeftSpaces(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && (s[i] == ' ' || s[i] == '\t')) {
        i += 1;
    }
    return s[i..];
}

fn trimRightSpacesAndBrace(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r')) {
        end -= 1;
    }
    if (end > 0 && s[end - 1] == '{') {
        end -= 1;
        while (end > 0 && (s[end - 1] == ' ' || s[end - 1] == '\t')) {
            end -= 1;
        }
    }
    return s[0..end];
}

fn indentDepth(line: []const u8): usize {
    let n: usize = 0;
    while (n < line.len && (line[n] == ' ' || line[n] == '\t')) {
        n += 1;
    }
    return n;
}

fn isSymbolLine(lang: SourceLang, line: []const u8): bool {
    const indent = indentDepth(line);
    const trimmed = trimLeftSpaces(line);
    if (trimmed.len == 0) return false;

    // Skip comments
    if (std.mem.startsWith(u8, trimmed, "//") ||
        std.mem.startsWith(u8, trimmed, "/*") ||
        std.mem.startsWith(u8, trimmed, "*") ||
        std.mem.startsWith(u8, trimmed, "#"))
    {
        return false;
    }

    return switch (lang) {
        .Cp => {
            if (indent > 4) return false;
            return std.mem.startsWith(u8, trimmed, "pub fn ") ||
                std.mem.startsWith(u8, trimmed, "pub static fn ") ||
                std.mem.startsWith(u8, trimmed, "pub struct ") ||
                std.mem.startsWith(u8, trimmed, "pub class ") ||
                std.mem.startsWith(u8, trimmed, "pub enum ") ||
                std.mem.startsWith(u8, trimmed, "pub trait ") ||
                std.mem.startsWith(u8, trimmed, "pub actor ") ||
                std.mem.startsWith(u8, trimmed, "pub err ") ||
                (indent == 0 && (std.mem.startsWith(u8, trimmed, "fn ") ||
                    std.mem.startsWith(u8, trimmed, "struct ") ||
                    std.mem.startsWith(u8, trimmed, "class ") ||
                    std.mem.startsWith(u8, trimmed, "enum ") ||
                    std.mem.startsWith(u8, trimmed, "trait ") ||
                    std.mem.startsWith(u8, trimmed, "actor ") ||
                    std.mem.startsWith(u8, trimmed, "err ")));
        },
        .Zig => {
            if (indent > 4) return false;
            if (std.mem.startsWith(u8, trimmed, "pub fn ") || (indent == 0 && std.mem.startsWith(u8, trimmed, "fn "))) {
                return true;
            }
            if (indent == 0 && (std.mem.startsWith(u8, trimmed, "pub const ") || std.mem.startsWith(u8, trimmed, "const "))) {
                return std.mem.indexOf(u8, trimmed, " = struct") != null ||
                    std.mem.indexOf(u8, trimmed, " = enum") != null ||
                    std.mem.indexOf(u8, trimmed, " = union") != null ||
                    std.mem.indexOf(u8, trimmed, " = error{") != null;
            }
            return false;
        },
        .Rust => {
            if (indent > 4) return false;
            return std.mem.startsWith(u8, trimmed, "pub fn ") ||
                std.mem.startsWith(u8, trimmed, "pub async fn ") ||
                std.mem.startsWith(u8, trimmed, "pub struct ") ||
                std.mem.startsWith(u8, trimmed, "pub enum ") ||
                std.mem.startsWith(u8, trimmed, "pub trait ") ||
                std.mem.startsWith(u8, trimmed, "pub type ") ||
                (indent == 0 && (std.mem.startsWith(u8, trimmed, "fn ") ||
                    std.mem.startsWith(u8, trimmed, "async fn ") ||
                    std.mem.startsWith(u8, trimmed, "struct ") ||
                    std.mem.startsWith(u8, trimmed, "enum ") ||
                    std.mem.startsWith(u8, trimmed, "trait ") ||
                    std.mem.startsWith(u8, trimmed, "impl ")));
        },
        .TypeScript, .JavaScript => {
            if (indent > 4) return false;
            return std.mem.startsWith(u8, trimmed, "export function ") ||
                std.mem.startsWith(u8, trimmed, "export async function ") ||
                std.mem.startsWith(u8, trimmed, "export default function ") ||
                std.mem.startsWith(u8, trimmed, "export class ") ||
                std.mem.startsWith(u8, trimmed, "export interface ") ||
                std.mem.startsWith(u8, trimmed, "export type ") ||
                std.mem.startsWith(u8, trimmed, "export enum ") ||
                (indent == 0 && (std.mem.startsWith(u8, trimmed, "function ") ||
                    std.mem.startsWith(u8, trimmed, "async function ") ||
                    std.mem.startsWith(u8, trimmed, "class ") ||
                    std.mem.startsWith(u8, trimmed, "interface ")));
        },
        .Python => {
            if (indent > 4) return false;
            return std.mem.startsWith(u8, trimmed, "def ") ||
                std.mem.startsWith(u8, trimmed, "async def ") ||
                std.mem.startsWith(u8, trimmed, "class ");
        },
        .Unknown => false,
    };
}

fn extractFileSymbols(
    alloc: std.mem.Allocator,
    lang: SourceLang,
    content: []const u8,
    max_symbols: usize,
): std.ArrayListUnmanaged(SymbolEntry)! {
    let syms: std.ArrayListUnmanaged(SymbolEntry) = .empty;
    errdefer syms.deinit(alloc);

    if (lang == .Unknown || content.len == 0 || max_symbols == 0) return syms;

    let line_no: usize = 1;
    let start: usize = 0;
    let i: usize = 0;

    while (i <= content.len && syms.items.len < max_symbols) {
        if (i == content.len || content[i] == '\n') {
            let end = i;
            if (end > start && content[end - 1] == '\r') {
                end -= 1;
            }
            const line = content[start..end];
            if (isSymbolLine(lang, line)) {
                const sig = trimRightSpacesAndBrace(trimLeftSpaces(line));
                if (sig.len > 0) {
                    syms.append(alloc, SymbolEntry {
                        line: line_no,
                        signature: sig,
                    }) catch return WorkspaceError.OutOfMemory;
                }
            }
            line_no += 1;
            start = i + 1;
        }
        i += 1;
    }

    return syms;
}

fn tokenizeKeywords(alloc: std.mem.Allocator, query: []const u8): std.ArrayListUnmanaged([]const u8)! {
    let toks: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer toks.deinit(alloc);

    let pos: usize = 0;
    while (pos < query.len) {
        while (pos < query.len && !isKeywordChar(query[pos])) {
            pos += 1;
        }
        const start = pos;
        while (pos < query.len && isKeywordChar(query[pos])) {
            pos += 1;
        }
        if (pos - start >= 2) {
            toks.append(alloc, query[start..pos]) catch return WorkspaceError.OutOfMemory;
        }
    }
    return toks;
}

fn isKeywordChar(c: u8): bool {
    return std.ascii.isAlphanumeric(c) || c == '_' || c == '-' || c == '.';
}

// ============================================================================
// 6. Multi-Tenant VFS Data Structures & `CodeWorkspaceHub`
// ============================================================================

pub struct WorkspaceFile {
    path: []u8,
    content: []u8,
    revision: u64,
    updated_ms: i64,
    dirty: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) alloc.free(_.path);
        if (_.content.len > 0) alloc.free(_.content);
        _.path = &.{};
        _.content = &.{};
    }
}

pub struct RevisionRecord {
    rev_id: u64,
    timestamp_ms: i64,
    op: RevisionOp,
    delta_bytes: i64,
    path: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) alloc.free(_.path);
        _.path = &.{};
    }
}

struct TenantWorkspace {
    tenant_id: []u8,
    quota: TenantQuota,
    files: std.ArrayListUnmanaged(WorkspaceFile) = .empty,
    revisions: std.ArrayListUnmanaged(RevisionRecord) = .empty,
    next_rev_id: u64 = 1,
    total_bytes: usize = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) alloc.free(_.tenant_id);
        let fi: usize = 0;
        while (fi < _.files.items.len) {
            _.files.items[fi].deinit(alloc);
            fi += 1;
        }
        _.files.deinit(alloc);

        let ri: usize = 0;
        while (ri < _.revisions.items.len) {
            _.revisions.items[ri].deinit(alloc);
            ri += 1;
        }
        _.revisions.deinit(alloc);
    }

    fn findFileIndex(canonical_path: []const u8): usize? {
        let i: usize = 0;
        while (i < _.files.items.len) {
            if (std.mem.eql(u8, _.files.items[i].path, canonical_path)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn recordRevision(
        *_,
        alloc: std.mem.Allocator,
        op: RevisionOp,
        canonical_path: []const u8,
        delta_bytes: i64,
        now_ms: i64,
    ): u64! {
        const rev_id = _.next_rev_id;
        const owned_path = dupeOrEmpty(alloc, canonical_path)?;
        errdefer if (owned_path.len > 0) alloc.free(owned_path);

        _.revisions.append(alloc, RevisionRecord {
            rev_id: rev_id,
            timestamp_ms: now_ms,
            op: op,
            delta_bytes: delta_bytes,
            path: owned_path,
        }) catch return WorkspaceError.OutOfMemory;

        _.next_rev_id += 1;
        return rev_id;
    }
}

struct RankedFile {
    file_idx: usize,
    score: u32,
    syms: std.ArrayListUnmanaged(SymbolEntry),
}

pub struct CodeWorkspaceHub {
    alloc: std.mem.Allocator,
    default_quota: TenantQuota = .{},
    jail: TenantPathJail,
    tenants: std.ArrayListUnmanaged(TenantWorkspace) = .empty,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): CodeWorkspaceHub {
        return CodeWorkspaceHub {
            alloc: alloc,
            default_quota: .{},
            jail: TenantPathJail.init(alloc),
            tenants: .empty,
            active: true,
        };
    }

    pub static fn initWithQuota(alloc: std.mem.Allocator, default_quota: TenantQuota): CodeWorkspaceHub {
        return CodeWorkspaceHub {
            alloc: alloc,
            default_quota: default_quota,
            jail: TenantPathJail.init(alloc),
            tenants: .empty,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let ti: usize = 0;
            while (ti < _.tenants.items.len) {
                _.tenants.items[ti].deinit(_.alloc);
                ti += 1;
            }
            _.tenants.deinit(_.alloc);
            _.jail.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Adds a custom sensitive file pattern to the workspace path jail.
    pub fn addDeniedPattern(*_, pattern: []const u8): void! {
        return _.jail.addDeniedPattern(pattern);
    }

    /// Validates and canonicalizes a relative path using the hub's path jail.
    pub fn validatePath(alloc: std.mem.Allocator, raw_path: []const u8): []u8! {
        return _.jail.normalizePath(alloc, raw_path);
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn ensureTenantIndex(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return WorkspaceError.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) {
            return idx;
        }
        const owned_tid = _.alloc.dupe(u8, tenant_id) catch return WorkspaceError.OutOfMemory;
        errdefer _.alloc.free(owned_tid);

        _.tenants.append(_.alloc, TenantWorkspace {
            tenant_id: owned_tid,
            quota: _.default_quota,
            files: .empty,
            revisions: .empty,
            next_rev_id: 1,
            total_bytes: 0,
        }) catch return WorkspaceError.OutOfMemory;

        return _.tenants.items.len - 1;
    }

    /// Creates or updates a tenant's quota policy.
    pub fn setTenantQuota(*_, tenant_id: []const u8, quota: TenantQuota): void! {
        const idx = _.ensureTenantIndex(tenant_id)?;
        _.tenants.items[idx].quota = quota;
    }

    /// Writes or overwrites a file in `tenant_id`'s isolated workspace after jail + quota checks.
    pub fn writeFile(
        *_,
        tenant_id: []const u8,
        raw_path: []const u8,
        content: []const u8,
        now_ms: i64,
    ): u64! {
        if (tenant_id.len == 0) return WorkspaceError.EmptyTenantId;
        const canonical = _.jail.normalizePath(_.alloc, raw_path)?;
        errdefer _.alloc.free(canonical);

        const tidx = _.ensureTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[tidx];

        if (content.len > tenant.quota.max_file_bytes) {
            return WorkspaceError.QuotaExceeded;
        }

        if (fidx := tenant.findFileIndex(canonical)) {
            const old_len = tenant.files.items[fidx].content.len;
            const projected = tenant.total_bytes - old_len + content.len;
            if (projected > tenant.quota.max_total_bytes) {
                return WorkspaceError.QuotaExceeded;
            }

            const owned_content = dupeOrEmpty(_.alloc, content)?;
            errdefer if (owned_content.len > 0) _.alloc.free(owned_content);

            const delta: i64 = (content.len as i64) - (old_len as i64);
            const rev_id = tenant.recordRevision(_.alloc, .Write, canonical, delta, now_ms)?;

            if (tenant.files.items[fidx].content.len > 0) {
                _.alloc.free(tenant.files.items[fidx].content);
            }
            tenant.files.items[fidx].content = owned_content;
            tenant.files.items[fidx].revision = rev_id;
            tenant.files.items[fidx].updated_ms = now_ms;
            tenant.files.items[fidx].dirty = true;
            tenant.total_bytes = projected;

            _.alloc.free(canonical);
            return rev_id;
        }

        // New file: check file count and total bytes quota
        if (tenant.files.items.len >= tenant.quota.max_files) {
            return WorkspaceError.QuotaExceeded;
        }
        if (tenant.total_bytes + content.len > tenant.quota.max_total_bytes) {
            return WorkspaceError.QuotaExceeded;
        }

        const owned_content = dupeOrEmpty(_.alloc, content)?;
        errdefer if (owned_content.len > 0) _.alloc.free(owned_content);

        const rev_id = tenant.recordRevision(_.alloc, .Write, canonical, content.len as i64, now_ms)?;

        tenant.files.append(_.alloc, WorkspaceFile {
            path: canonical,
            content: owned_content,
            revision: rev_id,
            updated_ms: now_ms,
            dirty: true,
        }) catch return WorkspaceError.OutOfMemory;

        tenant.total_bytes += content.len;
        return rev_id;
    }

    /// Reads a file from `tenant_id`'s isolated workspace (borrowed slice valid until next mutation).
    pub fn readFile(tenant_id: []const u8, raw_path: []const u8): []const u8! {
        if (tenant_id.len == 0) return WorkspaceError.EmptyTenantId;
        const canonical = _.jail.normalizePath(_.alloc, raw_path)?;
        defer _.alloc.free(canonical);

        const tidx = _.findTenantIndex(tenant_id) orelse return WorkspaceError.TenantNotFound;
        const tenant = &_.tenants.items[tidx];
        const fidx = tenant.findFileIndex(canonical) orelse return WorkspaceError.FileNotFound;
        return tenant.files.items[fidx].content;
    }

    /// Checks whether a valid path exists in `tenant_id`'s workspace.
    pub fn fileExists(tenant_id: []const u8, raw_path: []const u8): bool {
        const canonical = _.jail.normalizePath(_.alloc, raw_path) catch return false;
        defer _.alloc.free(canonical);
        const tidx = _.findTenantIndex(tenant_id) orelse return false;
        return _.tenants.items[tidx].findFileIndex(canonical) != null;
    }

    /// Deletes a file from `tenant_id`'s workspace and reclaims its byte quota.
    pub fn deleteFile(*_, tenant_id: []const u8, raw_path: []const u8, now_ms: i64): void! {
        if (tenant_id.len == 0) return WorkspaceError.EmptyTenantId;
        const canonical = _.jail.normalizePath(_.alloc, raw_path)?;
        defer _.alloc.free(canonical);

        const tidx = _.findTenantIndex(tenant_id) orelse return WorkspaceError.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const fidx = tenant.findFileIndex(canonical) orelse return WorkspaceError.FileNotFound;

        const old_len = tenant.files.items[fidx].content.len;
        * = tenant.recordRevision(_.alloc, .Delete, canonical, -(old_len as i64), now_ms)?;

        tenant.files.items[fidx].deinit(_.alloc);
        * = tenant.files.orderedRemove(fidx);
        tenant.total_bytes -= old_len;
    }

    /// Returns statistics for `tenant_id`.
    pub fn tenantStats(tenant_id: []const u8): TenantStats! {
        const tidx = _.findTenantIndex(tenant_id) orelse return WorkspaceError.TenantNotFound;
        const tenant = &_.tenants.items[tidx];
        let dirty: usize = 0;
        let i: usize = 0;
        while (i < tenant.files.items.len) {
            if (tenant.files.items[i].dirty) dirty += 1;
            i += 1;
        }
        return TenantStats {
            file_count: tenant.files.items.len,
            total_bytes: tenant.total_bytes,
            revision_count: tenant.revisions.items.len,
            next_rev_id: tenant.next_rev_id,
            dirty_files: dirty,
        };
    }

    /// Exports all dirty files for `tenant_id` as a self-contained changeset.
    pub fn exportChangeset(alloc: std.mem.Allocator, tenant_id: []const u8): ChangesetExport! {
        const tidx = _.findTenantIndex(tenant_id) orelse return WorkspaceError.TenantNotFound;
        const tenant = &_.tenants.items[tidx];

        let out = ChangesetExport { entries: .empty };
        errdefer out.deinit(alloc);

        let i: usize = 0;
        while (i < tenant.files.items.len) {
            const f = tenant.files.items[i];
            if (f.dirty) {
                const p = dupeOrEmpty(alloc, f.path)?;
                errdefer if (p.len > 0) alloc.free(p);
                const c = dupeOrEmpty(alloc, f.content)?;
                errdefer if (c.len > 0) alloc.free(c);

                out.entries.append(alloc, ChangesetEntry {
                    path: p,
                    content: c,
                    revision: f.revision,
                }) catch return WorkspaceError.OutOfMemory;
            }
            i += 1;
        }
        return out;
    }

    /// Marks all files in `tenant_id`'s workspace as clean (e.g. after syncing to remote git).
    pub fn markTenantClean(*_, tenant_id: []const u8): void! {
        const tidx = _.findTenantIndex(tenant_id) orelse return WorkspaceError.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        let i: usize = 0;
        while (i < tenant.files.items.len) {
            tenant.files.items[i].dirty = false;
            i += 1;
        }
    }

    /// Removes and frees all files and revision history belonging to `tenant_id`.
    pub fn evictTenant(*_, tenant_id: []const u8): bool {
        const tidx = _.findTenantIndex(tenant_id) orelse return false;
        _.tenants.items[tidx].deinit(_.alloc);
        * = _.tenants.orderedRemove(tidx);
        return true;
    }

    // ========================================================================
    // 7. Hub-Integrated Atomic Patching
    // ========================================================================

    fn commitPatchedContent(
        *_,
        tidx: usize,
        fidx: usize,
        canonical: []const u8,
        patched: []u8,
        op: RevisionOp,
        now_ms: i64,
    ): u64! {
        let tenant = &_.tenants.items[tidx];
        const old_len = tenant.files.items[fidx].content.len;

        if (patched.len > tenant.quota.max_file_bytes) {
            _.alloc.free(patched);
            return WorkspaceError.QuotaExceeded;
        }
        const projected = tenant.total_bytes - old_len + patched.len;
        if (projected > tenant.quota.max_total_bytes) {
            _.alloc.free(patched);
            return WorkspaceError.QuotaExceeded;
        }

        const delta: i64 = (patched.len as i64) - (old_len as i64);
        const rev_id = tenant.recordRevision(_.alloc, op, canonical, delta, now_ms) catch |e| {
            _.alloc.free(patched);
            return e;
        };

        if (tenant.files.items[fidx].content.len > 0) {
            _.alloc.free(tenant.files.items[fidx].content);
        }
        tenant.files.items[fidx].content = patched;
        tenant.files.items[fidx].revision = rev_id;
        tenant.files.items[fidx].updated_ms = now_ms;
        tenant.files.items[fidx].dirty = true;
        tenant.total_bytes = projected;
        return rev_id;
    }

    /// Applies a multi-hunk Unified Diff to a file in `tenant_id`'s workspace.
    /// Atomic: if any hunk fails context check or exceeds quota, the file is left 100% untouched.
    pub fn applyUnifiedPatch(
        *_,
        tenant_id: []const u8,
        raw_path: []const u8,
        diff_text: []const u8,
        now_ms: i64,
    ): u64! {
        if (tenant_id.len == 0) return WorkspaceError.EmptyTenantId;
        const canonical = _.jail.normalizePath(_.alloc, raw_path)?;
        defer _.alloc.free(canonical);

        const tidx = _.findTenantIndex(tenant_id) orelse return WorkspaceError.TenantNotFound;
        const fidx = _.tenants.items[tidx].findFileIndex(canonical) orelse return WorkspaceError.FileNotFound;
        const original = _.tenants.items[tidx].files.items[fidx].content;

        const patched = applyUnifiedPatchContent(_.alloc, original, diff_text)?;
        return _.commitPatchedContent(tidx, fidx, canonical, patched, .UnifiedPatch, now_ms);
    }

    /// Applies an exact `SEARCH/REPLACE` patch to a file in `tenant_id`'s workspace.
    /// Atomic: if search fails, is ambiguous (when `require_unique`), or exceeds quota, file is untouched.
    pub fn applySearchReplace(
        *_,
        tenant_id: []const u8,
        raw_path: []const u8,
        search: []const u8,
        replace: []const u8,
        require_unique: bool,
        now_ms: i64,
    ): u64! {
        if (tenant_id.len == 0) return WorkspaceError.EmptyTenantId;
        const canonical = _.jail.normalizePath(_.alloc, raw_path)?;
        defer _.alloc.free(canonical);

        const tidx = _.findTenantIndex(tenant_id) orelse return WorkspaceError.TenantNotFound;
        const fidx = _.tenants.items[tidx].findFileIndex(canonical) orelse return WorkspaceError.FileNotFound;
        const original = _.tenants.items[tidx].files.items[fidx].content;

        const patched = applySearchReplaceContent(_.alloc, original, search, replace, require_unique)?;
        return _.commitPatchedContent(tidx, fidx, canonical, patched, .SearchReplace, now_ms);
    }

    /// Applies one or more `<<<<<<< SEARCH` / `=======` / `>>>>>>> REPLACE` blocks atomically.
    pub fn applySearchReplaceBlocks(
        *_,
        tenant_id: []const u8,
        raw_path: []const u8,
        blocks_text: []const u8,
        require_unique: bool,
        now_ms: i64,
    ): u64! {
        if (tenant_id.len == 0) return WorkspaceError.EmptyTenantId;
        const canonical = _.jail.normalizePath(_.alloc, raw_path)?;
        defer _.alloc.free(canonical);

        const tidx = _.findTenantIndex(tenant_id) orelse return WorkspaceError.TenantNotFound;
        const fidx = _.tenants.items[tidx].findFileIndex(canonical) orelse return WorkspaceError.FileNotFound;
        const original = _.tenants.items[tidx].files.items[fidx].content;

        const patched = applySearchReplaceBlocksContent(_.alloc, original, blocks_text, require_unique)?;
        return _.commitPatchedContent(tidx, fidx, canonical, patched, .SearchReplace, now_ms);
    }

    // ========================================================================
    // 8. Compact Multi-Language RepoMap Builder (`buildRepoMap`)
    // ========================================================================

    /// Scans all supported source files in `tenant_id`'s workspace (`.cp`, `.zig`, `.rs`,
    /// `.ts`, `.js`, `.py`), ranks them by query keyword relevance, and emits a compact
    /// RepoMap skeleton strictly bounded by `opts.max_chars` and `opts.max_tokens_est`.
    pub fn buildRepoMap(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        opts: RepoMapOptions,
    ): RepoMapResult! {
        const tidx = _.findTenantIndex(tenant_id) orelse return WorkspaceError.TenantNotFound;
        const tenant = &_.tenants.items[tidx];

        let budget_chars = opts.max_chars;
        if (opts.max_tokens_est > 0) {
            const token_chars = opts.max_tokens_est * 4;
            if (budget_chars == 0 || token_chars < budget_chars) {
                budget_chars = token_chars;
            }
        }
        if (budget_chars < 64) {
            budget_chars = 64;
        }

        let keywords = tokenizeKeywords(alloc, opts.query)?;
        defer keywords.deinit(alloc);

        let ranked: std.ArrayListUnmanaged(RankedFile) = .empty;
        defer {
            let ri: usize = 0;
            while (ri < ranked.items.len) {
                ranked.items[ri].syms.deinit(alloc);
                ri += 1;
            }
            ranked.deinit(alloc);
        }

        let files_scanned: usize = 0;
        let fi: usize = 0;
        while (fi < tenant.files.items.len) {
            const f = tenant.files.items[fi];
            const lang = SourceLang.fromPath(f.path);
            if (lang != .Unknown) {
                files_scanned += 1;
                let syms = extractFileSymbols(alloc, lang, f.content, opts.max_symbols_per_file)?;
                errdefer syms.deinit(alloc);

                let score: u32 = if (syms.items.len > 0) 1 else 0;
                let ki: usize = 0;
                while (ki < keywords.items.len) {
                    const kw = keywords.items[ki];
                    if (containsIgnoreCase(f.path, kw)) {
                        score += 10;
                    }
                    let si: usize = 0;
                    while (si < syms.items.len) {
                        if (containsIgnoreCase(syms.items[si].signature, kw)) {
                            score += 3;
                        }
                        si += 1;
                    }
                    ki += 1;
                }

                ranked.append(alloc, RankedFile {
                    file_idx: fi,
                    score: score,
                    syms: syms,
                }) catch return WorkspaceError.OutOfMemory;
            }
            fi += 1;
        }

        // Insertion sort by descending score, then ascending path for deterministic output
        let a: usize = 1;
        while (a < ranked.items.len) {
            const key_item = ranked.items[a];
            const key_path = tenant.files.items[key_item.file_idx].path;
            let b = a;
            while (b > 0) {
                const prev_item = ranked.items[b - 1];
                const prev_path = tenant.files.items[prev_item.file_idx].path;
                const should_swap = (key_item.score > prev_item.score) ||
                    (key_item.score == prev_item.score && std.mem.order(u8, key_path, prev_path) == .lt);
                if (!should_swap) break;
                ranked.items[b] = prev_item;
                b -= 1;
            }
            ranked.items[b] = key_item;
            a += 1;
        }

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        const trunc_marker = "... [truncated]\n";
        let files_included: usize = 0;
        let symbols_included: usize = 0;
        let truncated = false;

        // Emit header line
        let hdr_buf: [160]u8 = undefined;
        const hdr = std.fmt.bufPrint(&hdr_buf, "# RepoMap ({s})\n", .{tenant_id}) catch "# RepoMap\n";
        if (out.items.len + hdr.len <= budget_chars) {
            out.appendSlice(alloc, hdr) catch return WorkspaceError.OutOfMemory;
        }

        let ri: usize = 0;
        while (ri < ranked.items.len) {
            const rf = ranked.items[ri];
            const fpath = tenant.files.items[rf.file_idx].path;

            if (rf.syms.items.len == 0) {
                ri += 1;
                continue;
            }

            // Need room for "<path>:\n" plus at least one symbol line (and reserve trunc_marker if more remain)
            const file_hdr_len = fpath.len + 2;
            const reserve = if (ri + 1 < ranked.items.len) trunc_marker.len else 0;
            if (out.items.len + file_hdr_len + reserve > budget_chars) {
                truncated = true;
                break;
            }

            out.appendSlice(alloc, fpath) catch return WorkspaceError.OutOfMemory;
            out.appendSlice(alloc, ":\n") catch return WorkspaceError.OutOfMemory;
            files_included += 1;

            let si: usize = 0;
            while (si < rf.syms.items.len) {
                const sym = rf.syms.items[si];
                let num_buf: [32]u8 = undefined;
                const prefix = std.fmt.bufPrint(&num_buf, "  L{d}: ", .{sym.line}) catch "  L0: ";
                const max_sig_len: usize = 120;
                const sig_slice = if (sym.signature.len > max_sig_len) sym.signature[0..max_sig_len] else sym.signature;
                const line_len = prefix.len + sig_slice.len + 1;

                const has_more = (si + 1 < rf.syms.items.len) || (ri + 1 < ranked.items.len);
                const sym_reserve = if (has_more) trunc_marker.len else 0;

                if (out.items.len + line_len + sym_reserve > budget_chars) {
                    truncated = true;
                    break;
                }

                out.appendSlice(alloc, prefix) catch return WorkspaceError.OutOfMemory;
                out.appendSlice(alloc, sig_slice) catch return WorkspaceError.OutOfMemory;
                out.append(alloc, '\n') catch return WorkspaceError.OutOfMemory;
                symbols_included += 1;
                si += 1;
            }

            if (truncated) break;
            ri += 1;
        }

        if (truncated && out.items.len + trunc_marker.len <= budget_chars) {
            out.appendSlice(alloc, trunc_marker) catch return WorkspaceError.OutOfMemory;
        }

        const owned_text = out.toOwnedSlice(alloc) catch return WorkspaceError.OutOfMemory;
        const est_tokens = (owned_text.len + 3) / 4;

        return RepoMapResult {
            text: owned_text,
            files_scanned: files_scanned,
            files_included: files_included,
            symbols_included: symbols_included,
            truncated: truncated,
            est_tokens: est_tokens,
        };
    }

    // ========================================================================
    // 9. Zstd Checkpoint Snapshot & Restore (`snapshotTenant` / `restoreTenant`)
    // ========================================================================

    /// Serializes `tenant_id`'s entire workspace (files, quota, and revision history)
    /// into a `"CWK1"` binary payload and compresses it with RFC 8878 Zstd via `cap:pack`.
    pub fn snapshotTenant(alloc: std.mem.Allocator, tenant_id: []const u8): SnapshotArtifact! {
        const tidx = _.findTenantIndex(tenant_id) orelse return WorkspaceError.TenantNotFound;
        const tenant = &_.tenants.items[tidx];

        let raw: std.ArrayListUnmanaged(u8) = .empty;
        defer raw.deinit(alloc);

        // Header: 4B magic ("CWK1") + 1B version + 4B tid_len + tid + 3*8B quota + 8B next_rev_id + 4B file_count + 4B rev_count
        raw.appendSlice(alloc, SNAPSHOT_MAGIC) catch return WorkspaceError.OutOfMemory;
        raw.append(alloc, SNAPSHOT_VERSION) catch return WorkspaceError.OutOfMemory;
        writeU32Le(&raw, alloc, tenant.tenant_id.len as u32)?;
        raw.appendSlice(alloc, tenant.tenant_id) catch return WorkspaceError.OutOfMemory;
        writeU64Le(&raw, alloc, tenant.quota.max_files as u64)?;
        writeU64Le(&raw, alloc, tenant.quota.max_total_bytes as u64)?;
        writeU64Le(&raw, alloc, tenant.quota.max_file_bytes as u64)?;
        writeU64Le(&raw, alloc, tenant.next_rev_id)?;
        writeU32Le(&raw, alloc, tenant.files.items.len as u32)?;
        writeU32Le(&raw, alloc, tenant.revisions.items.len as u32)?;

        // Files section
        let fi: usize = 0;
        while (fi < tenant.files.items.len) {
            const f = tenant.files.items[fi];
            writeU32Le(&raw, alloc, f.path.len as u32)?;
            raw.appendSlice(alloc, f.path) catch return WorkspaceError.OutOfMemory;
            writeU32Le(&raw, alloc, f.content.len as u32)?;
            raw.appendSlice(alloc, f.content) catch return WorkspaceError.OutOfMemory;
            writeU64Le(&raw, alloc, f.revision)?;
            writeI64Le(&raw, alloc, f.updated_ms)?;
            raw.append(alloc, if (f.dirty) 1 else 0) catch return WorkspaceError.OutOfMemory;
            fi += 1;
        }

        // Revisions section
        let ri: usize = 0;
        while (ri < tenant.revisions.items.len) {
            const r = tenant.revisions.items[ri];
            writeU64Le(&raw, alloc, r.rev_id)?;
            writeI64Le(&raw, alloc, r.timestamp_ms)?;
            raw.append(alloc, @intFromEnum(r.op)) catch return WorkspaceError.OutOfMemory;
            writeI64Le(&raw, alloc, r.delta_bytes)?;
            writeU32Le(&raw, alloc, r.path.len as u32)?;
            raw.appendSlice(alloc, r.path) catch return WorkspaceError.OutOfMemory;
            ri += 1;
        }

        const raw_bytes = raw.items.len;
        const compressed = zstdCompressWithLevel(alloc, raw.items, tenant.quota.zstd_level, true) catch {
            return WorkspaceError.CompressionFailed;
        };

        return SnapshotArtifact {
            compressed: compressed,
            raw_bytes: raw_bytes,
            compressed_bytes: compressed.len,
            file_count: tenant.files.items.len,
            revision_count: tenant.revisions.items.len,
        };
    }

    /// Decompresses a `"CWK1"` Zstd snapshot and atomically restores (or replaces) the tenant
    /// workspace in this hub. Re-validates every path through `TenantPathJail`.
    pub fn restoreTenant(*_, compressed: []const u8): RestoreSummary! {
        const raw = zstdDecompress(_.alloc, compressed, DEFAULT_MAX_SNAPSHOT_BYTES) catch {
            return WorkspaceError.DecompressionFailed;
        };
        defer _.alloc.free(raw);

        if (raw.len < 45 || !std.mem.eql(u8, raw[0..4], SNAPSHOT_MAGIC)) {
            return WorkspaceError.InvalidSnapshotBlob;
        }
        if (raw[4] != SNAPSHOT_VERSION) {
            return WorkspaceError.InvalidSnapshotBlob;
        }

        let pos: usize = 5;
        const tid_slice = readLenSlice(raw, &pos)?;
        if (tid_slice.len == 0) return WorkspaceError.InvalidSnapshotBlob;

        const max_files = readU64Le(raw, &pos)? as usize;
        const max_total_bytes = readU64Le(raw, &pos)? as usize;
        const max_file_bytes = readU64Le(raw, &pos)? as usize;
        const next_rev_id = readU64Le(raw, &pos)?;
        const file_count = readU32Le(raw, &pos)? as usize;
        const rev_count = readU32Le(raw, &pos)? as usize;

        const owned_tid = _.alloc.dupe(u8, tid_slice) catch return WorkspaceError.OutOfMemory;
        let restored = TenantWorkspace {
            tenant_id: owned_tid,
            quota: TenantQuota {
                max_files: max_files,
                max_total_bytes: max_total_bytes,
                max_file_bytes: max_file_bytes,
                zstd_level: _.default_quota.zstd_level,
            },
            files: .empty,
            revisions: .empty,
            next_rev_id: next_rev_id,
            total_bytes: 0,
        };
        errdefer restored.deinit(_.alloc);

        // Restore files (defense-in-depth: re-verify every path via TenantPathJail)
        let fi: usize = 0;
        while (fi < file_count) {
            const p_slice = readLenSlice(raw, &pos)?;
            const c_slice = readLenSlice(raw, &pos)?;
            const revision = readU64Le(raw, &pos)?;
            const updated_ms = readI64Le(raw, &pos)?;
            if (pos + 1 > raw.len) return WorkspaceError.InvalidSnapshotBlob;
            const dirty_byte = raw[pos];
            pos += 1;
            if (dirty_byte > 1) return WorkspaceError.InvalidSnapshotBlob;

            const canonical_path = _.jail.normalizePath(_.alloc, p_slice)?;
            errdefer _.alloc.free(canonical_path);

            const owned_content = dupeOrEmpty(_.alloc, c_slice)?;
            errdefer if (owned_content.len > 0) _.alloc.free(owned_content);

            restored.files.append(_.alloc, WorkspaceFile {
                path: canonical_path,
                content: owned_content,
                revision: revision,
                updated_ms: updated_ms,
                dirty: dirty_byte == 1,
            }) catch return WorkspaceError.OutOfMemory;

            restored.total_bytes += owned_content.len;
            fi += 1;
        }

        // Restore revision records
        let ri: usize = 0;
        while (ri < rev_count) {
            const rev_id = readU64Le(raw, &pos)?;
            const ts_ms = readI64Le(raw, &pos)?;
            if (pos + 1 > raw.len) return WorkspaceError.InvalidSnapshotBlob;
            const op = RevisionOp.fromU8(raw[pos])?;
            pos += 1;
            const delta_bytes = readI64Le(raw, &pos)?;
            const rpath_slice = readLenSlice(raw, &pos)?;

            const owned_rpath = dupeOrEmpty(_.alloc, rpath_slice)?;
            errdefer if (owned_rpath.len > 0) _.alloc.free(owned_rpath);

            restored.revisions.append(_.alloc, RevisionRecord {
                rev_id: rev_id,
                timestamp_ms: ts_ms,
                op: op,
                delta_bytes: delta_bytes,
                path: owned_rpath,
            }) catch return WorkspaceError.OutOfMemory;
            ri += 1;
        }

        if (pos != raw.len) {
            return WorkspaceError.InvalidSnapshotBlob;
        }

        const summary = RestoreSummary {
            file_count: restored.files.items.len,
            total_bytes: restored.total_bytes,
            revision_count: restored.revisions.items.len,
            next_rev_id: restored.next_rev_id,
        };

        // Atomically replace existing tenant or append new tenant
        if (existing_idx := _.findTenantIndex(restored.tenant_id)) {
            _.tenants.items[existing_idx].deinit(_.alloc);
            _.tenants.items[existing_idx] = restored;
        } else {
            _.tenants.append(_.alloc, restored) catch return WorkspaceError.OutOfMemory;
        }

        return summary;
    }
}
