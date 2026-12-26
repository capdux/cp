// Origin: /data/dev/capcode/src/opencode/core/vcsCore.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// @cap/vcs-snapshot — Pure-CP Strict-RAII VCS worktree lifecycle manager, .gitignore matcher,
// unified diff generator, file status tracker, and Zstd wire-frame workspace snapshot & rollback engine
// for Dux / Capdux Container runtimes.
// 100% Pure Safe CP (Strict-RAII compliant, zero FFI, zero unsafe, zero manual heap frees).

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

// ============================================================================
// 1. Constants & Errors
// ============================================================================

/// Effectively "full file" context; stays well below 2^30 to avoid signed 32-bit overflow.
pub const PATCH_CONTEXT_LINES: usize = 1_000_000;
pub const MAX_PATCH_BYTES: usize = 10_000_000;
pub const MAX_TOTAL_PATCH_BYTES: usize = 10_000_000;

/// Snapshot binary wire framing constants.
pub const SNAPSHOT_MAGIC: []const u8 = "OPENCODE_CODEMODE_SNAPSHOT";
pub const SNAPSHOT_VERSION: u8 = 1;
pub const SNAPSHOT_MAX_BYTES: usize = 64 * 1024 * 1024;
pub const SNAPSHOT_DEFAULT_RETENTION_MS: i64 = 7 * 24 * 60 * 60 * 1000;
pub const SNAPSHOT_DEFAULT_GRACE_MS: i64 = 60 * 60 * 1000;
pub const SNAPSHOT_ZSTD_LEVEL: i32 = 3;

const SNAPSHOT_VERSION_OFFSET: usize = 26; // SNAPSHOT_MAGIC.len
const SNAPSHOT_LENGTH_OFFSET: usize = 27;  // SNAPSHOT_VERSION_OFFSET + 1
const SNAPSHOT_HEADER_OFFSET: usize = 31;  // SNAPSHOT_LENGTH_OFFSET + 4

pub err VcsCoreError {
    OutOfMemory,
    InvalidArgument,
    NotFound,
    AlreadyExists,
    DirectoryUnavailable,
    UnsafePath,
    UnsafeRunId,
    WorktreeDirtyOrLocked,
    BranchProtected,
    TooLarge,
    CorruptSnapshot,
    CompressFailed,
    DecompressFailed,
}

// ============================================================================
// 2. Internal & Shared Utilities
// ============================================================================

/// Deterministic FNV-1a 64-bit hash for file content & branch head checks.
pub fn computeContentHash(content: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < content.len) : (i += 1) {
        h ^= content[i] as u64;
        h = h *% 1099511628211;
    }
    return h;
}

fn copyFixed(dst: []u8, src: []const u8): usize {
    const n = if (src.len < dst.len) src.len else dst.len;
    if (n > 0) @memcpy(dst[0..n], src[0..n]);
    return n;
}

fn writeU32Le(out: *OwnedBytes, v: u32): void ! VcsCoreError {
    const b: [4]u8 = [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
    ];
    out.appendSlice(b[0..]) catch return VcsCoreError.OutOfMemory;
}

fn readU32Le(data: []const u8, offset: usize): u32? {
    if (offset + 4 > data.len) return null;
    const b0 = data[offset] as u32;
    const b1 = data[offset + 1] as u32;
    const b2 = data[offset + 2] as u32;
    const b3 = data[offset + 3] as u32;
    return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
}

/// Validates that a run ID is a safe single path segment (no `/`, `\\`, NUL, `.`, `..`).
pub fn isSafeRunId(run_id: []const u8): bool {
    if (run_id.len == 0) return false;
    if (std.mem.eql(u8, run_id, ".") || std.mem.eql(u8, run_id, "..")) return false;
    for (c of run_id) {
        if (c == '/' || c == '\\' || c == 0) return false;
    }
    return true;
}

/// Canonicalizes a path: normalizes `\\` to `/`, collapses `//`, strips trailing `/`,
/// and rejects `..` traversal or NUL bytes.
pub fn canonicalizePath(alloc: std.mem.Allocator, raw_path: []const u8): OwnedBytes ! VcsCoreError {
    if (raw_path.len == 0) return VcsCoreError.UnsafePath;
    for (c of raw_path) {
        if (c == 0) return VcsCoreError.UnsafePath;
    }

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    const is_abs = raw_path[0] == '/' || raw_path[0] == '\\';
    if (is_abs) {
        out.appendByte('/') catch return VcsCoreError.OutOfMemory;
    }

    let i: usize = 0;
    let seg_count: usize = 0;
    while (i < raw_path.len) {
        while (i < raw_path.len && (raw_path[i] == '/' || raw_path[i] == '\\')) : (i += 1) {}
        if (i >= raw_path.len) break;
        const start = i;
        while (i < raw_path.len && raw_path[i] != '/' && raw_path[i] != '\\') : (i += 1) {}
        const seg = raw_path[start..i];
        if (std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) return VcsCoreError.UnsafePath;
        if (seg_count > 0) {
            out.appendByte('/') catch return VcsCoreError.OutOfMemory;
        }
        out.appendSlice(seg) catch return VcsCoreError.OutOfMemory;
        seg_count += 1;
    }

    if (out.length() == 0) {
        out.appendByte('.') catch return VcsCoreError.OutOfMemory;
    }
    return out;
}

// ============================================================================
// 3. VCS Branch & Worktree Manager
// ============================================================================

pub enum WorktreeKind {
    Root,
    Worktree,
}

pub enum WorktreeStrategyKind {
    Git,
    Copy,
    Virtual,
}

pub struct VcsBranchInfo {
    pub name_buf: [96]u8 = [0; 96],
    pub name_len: usize = 0,
    pub head_hash: u64 = 0,
    pub upstream_buf: [96]u8 = [0; 96],
    pub upstream_len: usize = 0,
    pub is_current: bool = false,
    pub created_at_ms: i64 = 0,

    pub fn nameSlice(): []const u8 {
        return _.name_buf[0.._.name_len];
    }

    pub fn upstreamSlice(): []const u8 {
        return _.upstream_buf[0.._.upstream_len];
    }
}

pub struct WorktreeEntry {
    pub directory_buf: [256]u8 = [0; 256],
    pub directory_len: usize = 0,
    pub branch_buf: [96]u8 = [0; 96],
    pub branch_len: usize = 0,
    pub kind: WorktreeKind = WorktreeKind.Worktree,
    pub strategy: WorktreeStrategyKind = WorktreeStrategyKind.Git,
    pub created_at_ms: i64 = 0,
    pub dirty: bool = false,
    pub locked: bool = false,

    pub fn directorySlice(): []const u8 {
        return _.directory_buf[0.._.directory_len];
    }

    pub fn branchSlice(): []const u8 {
        return _.branch_buf[0.._.branch_len];
    }
}

/// VCS Branch & Worktree Strategy Manager for isolated Dux / Capdux Container workspaces.
pub struct VcsWorktreeManager {
    alloc: std.mem.Allocator,
    repo_root: OwnedBytes,
    worktree_base_dir: OwnedBytes,
    current_branch_buf: [96]u8 = [0; 96],
    current_branch_len: usize = 0,
    selected_strategy: WorktreeStrategyKind = WorktreeStrategyKind.Git,
    strategies: ManagedStringMap<WorktreeStrategyKind>,
    branches: ManagedStringMap<VcsBranchInfo>,
    worktrees: ManagedStringMap<WorktreeEntry>,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        repo_root: []const u8,
        default_branch: []const u8,
        now_ms: i64,
    ): VcsWorktreeManager ! VcsCoreError {
        let canon_root = canonicalizePath(alloc, repo_root) catch |e| return e;
        errdefer canon_root.deinit();

        let base_dir = OwnedBytes.init(alloc);
        errdefer base_dir.deinit();
        base_dir.appendSlice(canon_root.asSlice()) catch return VcsCoreError.OutOfMemory;
        base_dir.appendSlice("/.cap/worktrees") catch return VcsCoreError.OutOfMemory;

        let mgr = VcsWorktreeManager {
            alloc: alloc,
            repo_root: move canon_root,
            worktree_base_dir: move base_dir,
            strategies: ManagedStringMap<WorktreeStrategyKind>.init(alloc),
            branches: ManagedStringMap<VcsBranchInfo>.init(alloc),
            worktrees: ManagedStringMap<WorktreeEntry>.init(alloc),
            active: true,
        };
        errdefer mgr.deinit();

        const branch_name = if (default_branch.len > 0) default_branch else "main";
        mgr.current_branch_len = copyFixed(mgr.current_branch_buf[0..], branch_name);

        mgr.strategies.put("git", WorktreeStrategyKind.Git) catch return VcsCoreError.OutOfMemory;

        let binfo = VcsBranchInfo {
            head_hash: computeContentHash(branch_name),
            is_current: true,
            created_at_ms: now_ms,
        };
        binfo.name_len = copyFixed(binfo.name_buf[0..], branch_name);
        mgr.branches.put(branch_name, binfo) catch return VcsCoreError.OutOfMemory;

        let root_wt = WorktreeEntry {
            kind: WorktreeKind.Root,
            strategy: WorktreeStrategyKind.Git,
            created_at_ms: now_ms,
        };
        root_wt.directory_len = copyFixed(root_wt.directory_buf[0..], mgr.repo_root.asSlice());
        root_wt.branch_len = copyFixed(root_wt.branch_buf[0..], branch_name);
        mgr.worktrees.put(mgr.repo_root.asSlice(), root_wt) catch return VcsCoreError.OutOfMemory;

        return mgr;
    }

    ~init() {
        if (_.active) {
            _.repo_root.deinit();
            _.worktree_base_dir.deinit();
            _.strategies.deinit();
            _.branches.deinit();
            _.worktrees.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn repoRoot(): []const u8 {
        return _.repo_root.asSlice();
    }

    pub fn currentBranch(): []const u8 {
        return _.current_branch_buf[0.._.current_branch_len];
    }

    pub fn worktreeBaseDir(): []const u8 {
        return _.worktree_base_dir.asSlice();
    }

    pub fn configureWorktreeDir(*_, dir: []const u8): void ! VcsCoreError {
        let canon = canonicalizePath(_.alloc, dir) catch |e| return e;
        _.worktree_base_dir.deinit();
        _.worktree_base_dir = move canon;
    }

    pub fn registerStrategy(*_, id: []const u8, kind: WorktreeStrategyKind): void ! VcsCoreError {
        if (id.len == 0) return VcsCoreError.InvalidArgument;
        _.strategies.put(id, kind) catch return VcsCoreError.OutOfMemory;
        _.selected_strategy = kind;
    }

    pub fn selectStrategy(*_, id: []const u8): void ! VcsCoreError {
        const kind = _.strategies.get(id) orelse return VcsCoreError.NotFound;
        _.selected_strategy = kind;
    }

    pub fn selectedStrategy(): WorktreeStrategyKind {
        return _.selected_strategy;
    }

    pub fn createBranch(*_, name: []const u8, head_hash: u64, upstream: []const u8, now_ms: i64): VcsBranchInfo ! VcsCoreError {
        if (name.len == 0 || name.len > 96) return VcsCoreError.InvalidArgument;
        if (_.branches.contains(name)) return VcsCoreError.AlreadyExists;
        let info = VcsBranchInfo {
            head_hash: head_hash,
            is_current: false,
            created_at_ms: now_ms,
        };
        info.name_len = copyFixed(info.name_buf[0..], name);
        info.upstream_len = copyFixed(info.upstream_buf[0..], upstream);
        _.branches.put(name, info) catch return VcsCoreError.OutOfMemory;
        return info;
    }

    pub fn switchBranch(*_, name: []const u8): void ! VcsCoreError {
        if (!_.branches.contains(name)) return VcsCoreError.NotFound;
        const cur = _.currentBranch();
        if (prev_ptr := _.branches.getPtr(cur)) {
            prev_ptr.is_current = false;
        }
        if (next_ptr := _.branches.getPtr(name)) {
            next_ptr.is_current = true;
        }
        _.current_branch_len = copyFixed(_.current_branch_buf[0..], name);
        if (root_wt := _.worktrees.getPtr(_.repo_root.asSlice())) {
            root_wt.branch_len = copyFixed(root_wt.branch_buf[0..], name);
        }
    }

    pub fn setBranchHead(*_, name: []const u8, head_hash: u64): void ! VcsCoreError {
        let ptr = _.branches.getPtr(name) orelse return VcsCoreError.NotFound;
        ptr.head_hash = head_hash;
    }

    pub fn deleteBranch(*_, name: []const u8): void ! VcsCoreError {
        if (std.mem.eql(u8, name, _.currentBranch())) return VcsCoreError.BranchProtected;
        if (!_.branches.contains(name)) return VcsCoreError.NotFound;
        const slots = _.worktrees.slotCount();
        let s: usize = 0;
        while (s < slots) : (s += 1) {
            if (_.worktrees.isOccupied(s)) {
                const wt = _.worktrees.valueAt(s);
                if (std.mem.eql(u8, wt.branchSlice(), name)) {
                    return VcsCoreError.BranchProtected;
                }
            }
        }
        * = _.branches.remove(name);
    }

    pub fn getBranch(name: []const u8): VcsBranchInfo? {
        return _.branches.get(name);
    }

    pub fn branchCount(): usize {
        return _.branches.count();
    }

    pub fn createWorktree(
        *_,
        directory: []const u8,
        branch: []const u8,
        now_ms: i64,
    ): WorktreeEntry ! VcsCoreError {
        let canon = canonicalizePath(_.alloc, directory) catch |e| return e;
        defer canon.deinit();

        if (_.worktrees.contains(canon.asSlice())) return VcsCoreError.AlreadyExists;

        const target_branch = if (branch.len > 0) branch else _.currentBranch();
        if (!_.branches.contains(target_branch)) {
            * = _.createBranch(target_branch, computeContentHash(target_branch), "", now_ms) catch |e| return e;
        }

        let entry = WorktreeEntry {
            kind: WorktreeKind.Worktree,
            strategy: _.selected_strategy,
            created_at_ms: now_ms,
        };
        entry.directory_len = copyFixed(entry.directory_buf[0..], canon.asSlice());
        entry.branch_len = copyFixed(entry.branch_buf[0..], target_branch);
        _.worktrees.put(canon.asSlice(), entry) catch return VcsCoreError.OutOfMemory;
        return entry;
    }

    pub fn markWorktreeDirty(*_, directory: []const u8, dirty: bool): void ! VcsCoreError {
        let canon = canonicalizePath(_.alloc, directory) catch |e| return e;
        defer canon.deinit();
        let wt = _.worktrees.getPtr(canon.asSlice()) orelse return VcsCoreError.NotFound;
        wt.dirty = dirty;
    }

    pub fn setWorktreeLocked(*_, directory: []const u8, locked: bool): void ! VcsCoreError {
        let canon = canonicalizePath(_.alloc, directory) catch |e| return e;
        defer canon.deinit();
        let wt = _.worktrees.getPtr(canon.asSlice()) orelse return VcsCoreError.NotFound;
        wt.locked = locked;
    }

    pub fn removeWorktree(*_, directory: []const u8, force: bool): void ! VcsCoreError {
        let canon = canonicalizePath(_.alloc, directory) catch |e| return e;
        defer canon.deinit();
        const wt = _.worktrees.get(canon.asSlice()) orelse return VcsCoreError.NotFound;
        if (wt.kind == WorktreeKind.Root) return VcsCoreError.BranchProtected;
        if ((wt.dirty || wt.locked) && !force) return VcsCoreError.WorktreeDirtyOrLocked;
        * = _.worktrees.remove(canon.asSlice());
    }

    pub fn getWorktree(*_, directory: []const u8): WorktreeEntry? {
        let canon = canonicalizePath(_.alloc, directory) catch return null;
        defer canon.deinit();
        return _.worktrees.get(canon.asSlice());
    }

    pub fn worktreeCount(): usize {
        return _.worktrees.count();
    }

    pub fn listWorktrees(alloc: std.mem.Allocator): ManagedVec<WorktreeEntry> ! VcsCoreError {
        let out = ManagedVec<WorktreeEntry>.init(alloc);
        errdefer out.deinit();
        const slots = _.worktrees.slotCount();
        let s: usize = 0;
        while (s < slots) : (s += 1) {
            if (_.worktrees.isOccupied(s)) {
                out.push(_.worktrees.valueAt(s)) catch return VcsCoreError.OutOfMemory;
            }
        }
        return out;
    }
}

// ============================================================================
// 4. `.gitignore`-Style Path Ignore Matcher
// ============================================================================

pub struct IgnoreRule {
    pub pattern: OwnedBytes,
    pub negated: bool = false,
    pub dir_only: bool = false,
    pub anchored: bool = false,
    pub has_slash: bool = false,
    pub active: bool = true,

    pub fn patternSlice(): []const u8 {
        return _.pattern.asSlice();
    }

    pub fn deinit(*_) {
        if (_.active) {
            _.pattern.deinit();
            _.active = false;
        }
    }
}

fn matchSegmentGlob(pat: []const u8, text: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_p: usize = pat.len;
    let star_t: usize = 0;
    let has_star: bool = false;

    while (ti < text.len) {
        if (pi < pat.len && pat[pi] == '*') {
            star_p = pi;
            star_t = ti;
            has_star = true;
            pi += 1;
        } else if (pi < pat.len && (pat[pi] == '?' || pat[pi] == text[ti])) {
            pi += 1;
            ti += 1;
        } else if (has_star) {
            pi = star_p + 1;
            star_t += 1;
            ti = star_t;
        } else {
            return false;
        }
    }

    while (pi < pat.len && pat[pi] == '*') : (pi += 1) {}
    return pi == pat.len;
}

/// Glob matcher supporting `*` (single segment, no `/`), `?`, and `**` (zero or more segments).
fn matchPathGlob(pat: []const u8, path: []const u8): bool {
    return matchPathGlobAt(pat, 0, path, 0);
}

fn matchPathGlobAt(pat: []const u8, pi_init: usize, path: []const u8, ti_init: usize): bool {
    let pi = pi_init;
    let ti = ti_init;

    while (pi < pat.len) {
        if (pi + 1 < pat.len && pat[pi] == '*' && pat[pi + 1] == '*') {
            let next_pi = pi + 2;
            while (next_pi < pat.len && pat[next_pi] == '*') : (next_pi += 1) {}
            if (next_pi < pat.len && pat[next_pi] == '/') {
                next_pi += 1;
            }
            if (next_pi >= pat.len) return true;
            if (matchPathGlobAt(pat, next_pi, path, ti)) return true;
            let scan = ti;
            while (scan < path.len) : (scan += 1) {
                if (path[scan] == '/') {
                    if (matchPathGlobAt(pat, next_pi, path, scan + 1)) return true;
                }
            }
            return false;
        }

        if (pat[pi] == '*') {
            const next_pi = pi + 1;
            let scan = ti;
            while (true) {
                if (matchPathGlobAt(pat, next_pi, path, scan)) return true;
                if (scan >= path.len || path[scan] == '/') break;
                scan += 1;
            }
            return false;
        }

        if (ti >= path.len) return false;
        if (pat[pi] == '?') {
            if (path[ti] == '/') return false;
            pi += 1;
            ti += 1;
        } else if (pat[pi] == path[ti]) {
            pi += 1;
            ti += 1;
        } else {
            return false;
        }
    }

    return ti == path.len;
}

fn trimLeadingSlash(path: []const u8): []const u8 {
    let start: usize = 0;
    while (start < path.len && (path[start] == '/' || path[start] == '\\')) : (start += 1) {}
    return path[start..];
}

fn trimTrailingSlash(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 0 && (path[end - 1] == '/' || path[end - 1] == '\\')) : (end -= 1) {}
    return path[0..end];
}

/// `.gitignore`-compatible path ignore matcher supporting comments, `!` negation,
/// trailing `/` directory-only rules, leading `/` anchored rules, `*`, `?`, and `**`.
pub struct GitIgnoreMatcher {
    alloc: std.mem.Allocator,
    rules: ManagedVec<IgnoreRule>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): GitIgnoreMatcher {
        return GitIgnoreMatcher {
            alloc: alloc,
            rules: ManagedVec<IgnoreRule>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.rules.length()) : (i += 1) {
                if (r := _.rules.atMut(i)) r.deinit();
            }
            _.rules.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn ruleCount(): usize {
        return _.rules.length();
    }

    pub fn addPattern(*_, raw_line: []const u8): void ! VcsCoreError {
        let line = std.mem.trim(u8, raw_line, " \t\r\n");
        if (line.len == 0 || line[0] == '#') return;

        let negated = false;
        if (line[0] == '!') {
            negated = true;
            line = line[1..];
        }
        if (line.len == 0) return;

        let dir_only = false;
        if (line[line.len - 1] == '/') {
            dir_only = true;
            line = trimTrailingSlash(line);
        }
        if (line.len == 0) return;

        let anchored = false;
        if (line[0] == '/') {
            anchored = true;
            line = trimLeadingSlash(line);
        }
        if (line.len == 0) return;

        const has_slash = std.mem.indexOfScalar(u8, line, '/') != null;
        if (has_slash) anchored = true;

        let owned = OwnedBytes.fromSlice(_.alloc, line) catch return VcsCoreError.OutOfMemory;
        let rule = IgnoreRule {
            pattern: move owned,
            negated: negated,
            dir_only: dir_only,
            anchored: anchored,
            has_slash: has_slash,
            active: true,
        };
        _.rules.push(move rule) catch return VcsCoreError.OutOfMemory;
    }

    pub fn loadRules(*_, gitignore_text: []const u8): void ! VcsCoreError {
        let start: usize = 0;
        let i: usize = 0;
        while (i <= gitignore_text.len) : (i += 1) {
            if (i == gitignore_text.len || gitignore_text[i] == '\n') {
                _.addPattern(gitignore_text[start..i]) catch |e| return e;
                start = i + 1;
            }
        }
    }

    pub fn addDefaultVcsIgnores(*_): void ! VcsCoreError {
        _.loadRules(".git/\nnode_modules/\n.cap/\nbin/\ntemp/\n*.tmp\n") catch |e| return e;
    }

    static fn matchesRule(rule: IgnoreRule, rel_path: []const u8, is_dir: bool): bool {
        const pat = rule.patternSlice();
        if (rule.dir_only) {
            if (is_dir) {
                if (rule.anchored) {
                    if (matchPathGlob(pat, rel_path)) return true;
                } else {
                    const base = if (idx := std.mem.lastIndexOfScalar(u8, rel_path, '/')) rel_path[idx + 1..] else rel_path;
                    if (matchSegmentGlob(pat, base)) return true;
                }
            }
            let i: usize = 0;
            while (i < rel_path.len) : (i += 1) {
                if (rel_path[i] == '/') {
                    const prefix = rel_path[0..i];
                    if (rule.anchored) {
                        if (matchPathGlob(pat, prefix)) return true;
                    } else {
                        const base = if (idx := std.mem.lastIndexOfScalar(u8, prefix, '/')) prefix[idx + 1..] else prefix;
                        if (matchSegmentGlob(pat, base)) return true;
                    }
                }
            }
            return false;
        }

        if (rule.anchored) {
            return matchPathGlob(pat, rel_path);
        }

        const base = if (idx := std.mem.lastIndexOfScalar(u8, rel_path, '/')) rel_path[idx + 1..] else rel_path;
        if (matchSegmentGlob(pat, base)) return true;
        return matchPathGlob(pat, rel_path);
    }

    pub fn isIgnored(raw_rel_path: []const u8, is_dir: bool): bool {
        const rel = trimTrailingSlash(trimLeadingSlash(raw_rel_path));
        if (rel.len == 0) return false;
        let ignored = false;
        const slice = _.rules.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            const rule = slice[i];
            if (GitIgnoreMatcher.matchesRule(rule, rel, is_dir)) {
                ignored = !rule.negated;
            }
        }
        return ignored;
    }
}

// ============================================================================
// 5. Unified Line-Diff Generator & Git Patch Utilities
// ============================================================================

pub struct PatchCounts {
    pub additions: usize = 0,
    pub deletions: usize = 0,
}

/// Counts changed lines in a unified diff, ignoring `+++` and `---` file headers.
pub fn countPatchLines(patch: []const u8): PatchCounts {
    let counts = PatchCounts {};
    let start: usize = 0;
    let i: usize = 0;
    while (i <= patch.len) : (i += 1) {
        if (i == patch.len || patch[i] == '\n') {
            const line = patch[start..i];
            if (line.len > 0) {
                if (line[0] == '+' && !std.mem.startsWith(u8, line, "+++")) {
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

struct LineRange {
    start: usize = 0,
    end: usize = 0,
}

enum EditOpKind {
    Equal,
    Delete,
    Insert,
}

struct DiffOp {
    kind: EditOpKind = EditOpKind.Equal,
    old_idx: usize = 0,
    new_idx: usize = 0,
}

fn splitLines(alloc: std.mem.Allocator, text: []const u8): ManagedVec<LineRange> ! VcsCoreError {
    let lines = ManagedVec<LineRange>.init(alloc);
    errdefer lines.deinit();
    if (text.len == 0) return lines;

    let start: usize = 0;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        if (text[i] == '\n') {
            const end = if (i > start && text[i - 1] == '\r') i - 1 else i;
            lines.push(LineRange { start: start, end: end }) catch return VcsCoreError.OutOfMemory;
            start = i + 1;
        }
    }
    if (start < text.len) {
        const end = if (text.len > start && text[text.len - 1] == '\r') text.len - 1 else text.len;
        lines.push(LineRange { start: start, end: end }) catch return VcsCoreError.OutOfMemory;
    }
    return lines;
}

/// Computes line-level edit operations using prefix/suffix trimming + LCS DP table
/// (falls back to linear replace if product exceeds 1,000,000 cells to bound memory).
fn computeLineOps(
    alloc: std.mem.Allocator,
    before: []const u8,
    after: []const u8,
    old_lines: []const LineRange,
    new_lines: []const LineRange,
): ManagedVec<DiffOp> ! VcsCoreError {
    let ops = ManagedVec<DiffOp>.init(alloc);
    errdefer ops.deinit();

    let prefix: usize = 0;
    while (prefix < old_lines.len && prefix < new_lines.len) : (prefix += 1) {
        const a = before[old_lines[prefix].start..old_lines[prefix].end];
        const b = after[new_lines[prefix].start..new_lines[prefix].end];
        if (!std.mem.eql(u8, a, b)) break;
    }

    let suffix: usize = 0;
    while (suffix + prefix < old_lines.len && suffix + prefix < new_lines.len) : (suffix += 1) {
        const oi = old_lines.len - 1 - suffix;
        const ni = new_lines.len - 1 - suffix;
        const a = before[old_lines[oi].start..old_lines[oi].end];
        const b = after[new_lines[ni].start..new_lines[ni].end];
        if (!std.mem.eql(u8, a, b)) break;
    }

    let p: usize = 0;
    while (p < prefix) : (p += 1) {
        ops.push(DiffOp { kind: EditOpKind.Equal, old_idx: p, new_idx: p }) catch return VcsCoreError.OutOfMemory;
    }

    const mid_old = old_lines.len - prefix - suffix;
    const mid_new = new_lines.len - prefix - suffix;

    if (mid_old > 0 && mid_new > 0 && mid_old * mid_new <= 1_000_000) {
        const cols = mid_new + 1;
        const total = (mid_old + 1) * cols;
        let dp = ManagedVec<u32>.init(alloc);
        defer dp.deinit();
        dp.reserve(total) catch return VcsCoreError.OutOfMemory;
        let z: usize = 0;
        while (z < total) : (z += 1) {
            dp.push(0) catch return VcsCoreError.OutOfMemory;
        }
        let dp_mut = dp.asMutSlice();

        let i = mid_old;
        while (i > 0) {
            i -= 1;
            const a = before[old_lines[prefix + i].start..old_lines[prefix + i].end];
            let j = mid_new;
            while (j > 0) {
                j -= 1;
                const b = after[new_lines[prefix + j].start..new_lines[prefix + j].end];
                if (std.mem.eql(u8, a, b)) {
                    dp_mut[i * cols + j] = dp_mut[(i + 1) * cols + (j + 1)] + 1;
                } else {
                    const down = dp_mut[(i + 1) * cols + j];
                    const right = dp_mut[i * cols + (j + 1)];
                    dp_mut[i * cols + j] = if (down >= right) down else right;
                }
            }
        }

        let bi: usize = 0;
        let bj: usize = 0;
        while (bi < mid_old || bj < mid_new) {
            if (bi < mid_old && bj < mid_new) {
                const a = before[old_lines[prefix + bi].start..old_lines[prefix + bi].end];
                const b = after[new_lines[prefix + bj].start..new_lines[prefix + bj].end];
                if (std.mem.eql(u8, a, b)) {
                    ops.push(DiffOp { kind: EditOpKind.Equal, old_idx: prefix + bi, new_idx: prefix + bj }) catch return VcsCoreError.OutOfMemory;
                    bi += 1;
                    bj += 1;
                    continue;
                }
            }
            if (bi < mid_old && (bj >= mid_new || dp_mut[(bi + 1) * cols + bj] >= dp_mut[bi * cols + (bj + 1)])) {
                ops.push(DiffOp { kind: EditOpKind.Delete, old_idx: prefix + bi, new_idx: prefix + bj }) catch return VcsCoreError.OutOfMemory;
                bi += 1;
            } else {
                ops.push(DiffOp { kind: EditOpKind.Insert, old_idx: prefix + bi, new_idx: prefix + bj }) catch return VcsCoreError.OutOfMemory;
                bj += 1;
            }
        }
    } else {
        let di: usize = 0;
        while (di < mid_old) : (di += 1) {
            ops.push(DiffOp { kind: EditOpKind.Delete, old_idx: prefix + di, new_idx: prefix }) catch return VcsCoreError.OutOfMemory;
        }
        let ii: usize = 0;
        while (ii < mid_new) : (ii += 1) {
            ops.push(DiffOp { kind: EditOpKind.Insert, old_idx: prefix + mid_old, new_idx: prefix + ii }) catch return VcsCoreError.OutOfMemory;
        }
    }

    let s: usize = 0;
    while (s < suffix) : (s += 1) {
        ops.push(DiffOp {
            kind: EditOpKind.Equal,
            old_idx: old_lines.len - suffix + s,
            new_idx: new_lines.len - suffix + s,
        }) catch return VcsCoreError.OutOfMemory;
    }

    return ops;
}

/// Generates a standard unified diff with configurable `context_lines` (including hunk merging).
pub fn generateUnifiedDiff(
    alloc: std.mem.Allocator,
    file_path: []const u8,
    before: []const u8,
    after: []const u8,
    context_lines: usize,
): OwnedBytes ! VcsCoreError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendFmt("--- a/{s}\n+++ b/{s}\n", .{ file_path, file_path }) catch return VcsCoreError.OutOfMemory;

    if (std.mem.eql(u8, before, after)) {
        return out;
    }

    let old_lines_vec = splitLines(alloc, before) catch |e| return e;
    defer old_lines_vec.deinit();
    let new_lines_vec = splitLines(alloc, after) catch |e| return e;
    defer new_lines_vec.deinit();

    const old_lines = old_lines_vec.asSlice();
    const new_lines = new_lines_vec.asSlice();

    let ops_vec = computeLineOps(alloc, before, after, old_lines, new_lines) catch |e| return e;
    defer ops_vec.deinit();
    const ops = ops_vec.asSlice();

    let idx: usize = 0;
    while (idx < ops.len) {
        while (idx < ops.len && ops[idx].kind == EditOpKind.Equal) : (idx += 1) {}
        if (idx >= ops.len) break;

        const hunk_start = if (idx > context_lines) idx - context_lines else 0;
        let hunk_end = idx;

        while (true) {
            while (hunk_end < ops.len && ops[hunk_end].kind != EditOpKind.Equal) : (hunk_end += 1) {}
            const eq_start = hunk_end;
            while (hunk_end < ops.len && ops[hunk_end].kind == EditOpKind.Equal) : (hunk_end += 1) {}
            const eq_len = hunk_end - eq_start;
            if (hunk_end < ops.len && eq_len <= context_lines * 2) {
                continue;
            }
            const tail = if (eq_len < context_lines) eq_len else context_lines;
            hunk_end = eq_start + tail;
            break;
        }

        let old_count: usize = 0;
        let new_count: usize = 0;
        let first_old: usize = ops[hunk_start].old_idx;
        let first_new: usize = ops[hunk_start].new_idx;
        let k = hunk_start;
        while (k < hunk_end) : (k += 1) {
            if (ops[k].kind != EditOpKind.Insert) old_count += 1;
            if (ops[k].kind != EditOpKind.Delete) new_count += 1;
        }
        const old_start_1 = if (old_count == 0) first_old else first_old + 1;
        const new_start_1 = if (new_count == 0) first_new else first_new + 1;

        out.appendFmt("@@ -{d},{d} +{d},{d} @@\n", .{ old_start_1, old_count, new_start_1, new_count }) catch return VcsCoreError.OutOfMemory;

        k = hunk_start;
        while (k < hunk_end) : (k += 1) {
            const op = ops[k];
            if (op.kind == EditOpKind.Equal) {
                const r = old_lines[op.old_idx];
                out.appendByte(' ') catch return VcsCoreError.OutOfMemory;
                out.appendSlice(before[r.start..r.end]) catch return VcsCoreError.OutOfMemory;
                out.appendByte('\n') catch return VcsCoreError.OutOfMemory;
            } else if (op.kind == EditOpKind.Delete) {
                const r = old_lines[op.old_idx];
                out.appendByte('-') catch return VcsCoreError.OutOfMemory;
                out.appendSlice(before[r.start..r.end]) catch return VcsCoreError.OutOfMemory;
                out.appendByte('\n') catch return VcsCoreError.OutOfMemory;
            } else {
                const r = new_lines[op.new_idx];
                out.appendByte('+') catch return VcsCoreError.OutOfMemory;
                out.appendSlice(after[r.start..r.end]) catch return VcsCoreError.OutOfMemory;
                out.appendByte('\n') catch return VcsCoreError.OutOfMemory;
            }
        }

        idx = hunk_end;
    }

    return out;
}

/// Generates a git-formatted diff chunk (`diff --git a/<file> b/<file>\n...`).
pub fn generateGitDiff(
    alloc: std.mem.Allocator,
    file_path: []const u8,
    before: []const u8,
    after: []const u8,
    context_lines: usize,
): OwnedBytes ! VcsCoreError {
    let body = generateUnifiedDiff(alloc, file_path, before, after, context_lines) catch |e| return e;
    defer body.deinit();

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.appendFmt("diff --git a/{s} b/{s}\n", .{ file_path, file_path }) catch return VcsCoreError.OutOfMemory;
    out.appendSlice(body.asSlice()) catch return VcsCoreError.OutOfMemory;
    return out;
}

pub fn emptyPatch(alloc: std.mem.Allocator, file_path: []const u8): OwnedBytes ! VcsCoreError {
    return generateUnifiedDiff(alloc, file_path, "", "", 0);
}

pub fn addPatch(alloc: std.mem.Allocator, file_path: []const u8, content: []const u8): OwnedBytes ! VcsCoreError {
    return generateUnifiedDiff(alloc, file_path, "", content, 0);
}

pub fn deletePatch(alloc: std.mem.Allocator, file_path: []const u8, content: []const u8): OwnedBytes ! VcsCoreError {
    return generateUnifiedDiff(alloc, file_path, content, "", 0);
}

fn stripAbPrefix(raw_path: []const u8): ([]const u8)? {
    let token = raw_path;
    if (tab := std.mem.indexOfScalar(u8, token, '\t')) {
        token = token[0..tab];
    }
    token = std.mem.trim(u8, token, " \r\n");
    if (token.len == 0 || std.mem.eql(u8, token, "/dev/null")) return null;
    if (std.mem.startsWith(u8, token, "a/") || std.mem.startsWith(u8, token, "b/")) {
        return token[2..];
    }
    return token;
}

/// Extracts the target file path from a git diff chunk (`+++ `, `--- `, or `diff --git a/... b/...`).
pub fn extractFileFromPatchChunk(chunk: []const u8): ([]const u8)? {
    let plus_path: ([]const u8)? = null;
    let minus_path: ([]const u8)? = null;
    let git_header_path: ([]const u8)? = null;

    let start: usize = 0;
    let i: usize = 0;
    while (i <= chunk.len) : (i += 1) {
        if (i == chunk.len || chunk[i] == '\n') {
            const line = chunk[start..i];
            if (plus_path == null && std.mem.startsWith(u8, line, "+++ ")) {
                plus_path = stripAbPrefix(line[4..]);
            } else if (minus_path == null && std.mem.startsWith(u8, line, "--- ")) {
                minus_path = stripAbPrefix(line[4..]);
            } else if (git_header_path == null && std.mem.startsWith(u8, line, "diff --git ")) {
                const rest = line[11..];
                if (sep := std.mem.indexOf(u8, rest, " b/")) {
                    git_header_path = stripAbPrefix(rest[sep + 1..]);
                }
            }
            start = i + 1;
        }
    }

    if (p := plus_path) return p;
    if (m := minus_path) return m;
    return git_header_path;
}

/// Splits `git diff`-format output into per-file chunks, dropping a trailing partial chunk when `truncated` is true.
pub fn splitGitPatch(
    alloc: std.mem.Allocator,
    patch_text: []const u8,
    truncated: bool,
): ManagedVec<OwnedBytes> ! VcsCoreError {
    let starts = ManagedVec<usize>.init(alloc);
    defer starts.deinit();

    const needle = "diff --git ";
    if (std.mem.startsWith(u8, patch_text, needle)) {
        starts.push(0) catch return VcsCoreError.OutOfMemory;
    }

    let i: usize = 0;
    while (i < patch_text.len) : (i += 1) {
        if (patch_text[i] == '\n' && i + 1 + needle.len <= patch_text.len) {
            if (std.mem.eql(u8, patch_text[i + 1..i + 1 + needle.len], needle)) {
                starts.push(i + 1) catch return VcsCoreError.OutOfMemory;
            }
        }
    }

    let chunks = ManagedVec<OwnedBytes>.init(alloc);
    errdefer {
        let c: usize = 0;
        while (c < chunks.length()) : (c += 1) {
            if (item := chunks.atMut(c)) item.deinit();
        }
        chunks.deinit();
    }

    const s_slice = starts.asSlice();
    const count = if (truncated && s_slice.len > 0) s_slice.len - 1 else s_slice.len;
    let k: usize = 0;
    while (k < count) : (k += 1) {
        const s_idx = s_slice[k];
        const e_idx = if (k + 1 < s_slice.len) s_slice[k + 1] else patch_text.len;
        let owned = OwnedBytes.fromSlice(alloc, patch_text[s_idx..e_idx]) catch return VcsCoreError.OutOfMemory;
        chunks.push(move owned) catch return VcsCoreError.OutOfMemory;
    }

    return chunks;
}

// ============================================================================
// 6. File Change Status Tracker (Added / Modified / Deleted / Unchanged)
// ============================================================================

pub enum FileChangeStatus {
    Unchanged,
    Added,
    Modified,
    Deleted,
}

pub struct FileStatusEntry {
    pub path: OwnedBytes,
    pub status: FileChangeStatus = FileChangeStatus.Unchanged,
    pub before_hash: u64 = 0,
    pub after_hash: u64 = 0,
    pub before_bytes: usize = 0,
    pub after_bytes: usize = 0,
    pub additions: usize = 0,
    pub deletions: usize = 0,
    pub active: bool = true,

    pub fn pathSlice(): []const u8 {
        return _.path.asSlice();
    }

    pub fn deinit(*_) {
        if (_.active) {
            _.path.deinit();
            _.active = false;
        }
    }
}

pub struct ChangeSummary {
    pub added: usize = 0,
    pub modified: usize = 0,
    pub deleted: usize = 0,
    pub total_additions: usize = 0,
    pub total_deletions: usize = 0,
}

fn freeOwnedMap(map: *ManagedStringMap<OwnedBytes>) {
    const slots = map.slotCount();
    let s: usize = 0;
    while (s < slots) : (s += 1) {
        if (map.isOccupied(s)) {
            map.valuePtrAt(s).deinit();
        }
    }
    map.clearRetainingCapacity();
}

fn putOwnedMap(alloc: std.mem.Allocator, map: *ManagedStringMap<OwnedBytes>, key: []const u8, content: []const u8): void ! VcsCoreError {
    if (key.len == 0) return VcsCoreError.InvalidArgument;
    let owned = OwnedBytes.fromSlice(alloc, content) catch return VcsCoreError.OutOfMemory;
    if (prev := map.getPtr(key)) {
        prev.deinit();
    }
    map.put(key, move owned) catch return VcsCoreError.OutOfMemory;
}

fn removeOwnedMap(map: *ManagedStringMap<OwnedBytes>, key: []const u8): bool {
    if (prev := map.getPtr(key)) {
        prev.deinit();
    }
    return map.remove(key);
}

/// Tracks baseline vs working workspace file states and produces Added/Modified/Deleted statuses
/// with optional `.gitignore` filtering and unified line diff counts.
pub struct FileStatusTracker {
    alloc: std.mem.Allocator,
    baseline: ManagedStringMap<OwnedBytes>,
    working: ManagedStringMap<OwnedBytes>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): FileStatusTracker {
        return FileStatusTracker {
            alloc: alloc,
            baseline: ManagedStringMap<OwnedBytes>.init(alloc),
            working: ManagedStringMap<OwnedBytes>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            freeOwnedMap(*_.baseline);
            _.baseline.deinit();
            freeOwnedMap(*_.working);
            _.working.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn setBaselineFile(*_, path: []const u8, content: []const u8): void ! VcsCoreError {
        return putOwnedMap(_.alloc, *_.baseline, path, content);
    }

    pub fn removeBaselineFile(*_, path: []const u8): bool {
        return removeOwnedMap(*_.baseline, path);
    }

    pub fn setWorkingFile(*_, path: []const u8, content: []const u8): void ! VcsCoreError {
        return putOwnedMap(_.alloc, *_.working, path, content);
    }

    pub fn removeWorkingFile(*_, path: []const u8): bool {
        return removeOwnedMap(*_.working, path);
    }

    /// Snapshots baseline into working (initializes working tree from HEAD).
    pub fn resetWorkingToBaseline(*_): void ! VcsCoreError {
        freeOwnedMap(*_.working);
        const slots = _.baseline.slotCount();
        let s: usize = 0;
        while (s < slots) : (s += 1) {
            if (_.baseline.isOccupied(s)) {
                const k = _.baseline.keyAt(s);
                const v = _.baseline.valueAt(s);
                putOwnedMap(_.alloc, *_.working, k, v.asSlice()) catch |e| return e;
            }
        }
    }

    /// Commits current working tree into baseline (advances HEAD).
    pub fn commitWorkingToBaseline(*_): void ! VcsCoreError {
        freeOwnedMap(*_.baseline);
        const slots = _.working.slotCount();
        let s: usize = 0;
        while (s < slots) : (s += 1) {
            if (_.working.isOccupied(s)) {
                const k = _.working.keyAt(s);
                const v = _.working.valueAt(s);
                putOwnedMap(_.alloc, *_.baseline, k, v.asSlice()) catch |e| return e;
            }
        }
    }

    pub fn statusOf(*_, path: []const u8): FileChangeStatus {
        const b_ptr = _.baseline.getPtr(path);
        const w_ptr = _.working.getPtr(path);
        if (b_ptr == null && w_ptr == null) return FileChangeStatus.Unchanged;
        if (b_ptr == null && w_ptr != null) return FileChangeStatus.Added;
        if (b_ptr != null && w_ptr == null) return FileChangeStatus.Deleted;
        if (std.mem.eql(u8, b_ptr.?.asSlice(), w_ptr.?.asSlice())) {
            return FileChangeStatus.Unchanged;
        }
        return FileChangeStatus.Modified;
    }

    pub fn computeStatuses(
        *_,
        alloc: std.mem.Allocator,
        ignore_matcher: (*GitIgnoreMatcher)?,
    ): ManagedVec<FileStatusEntry> ! VcsCoreError {
        let out = ManagedVec<FileStatusEntry>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < out.length()) : (i += 1) {
                if (item := out.atMut(i)) item.deinit();
            }
            out.deinit();
        }

        const w_slots = _.working.slotCount();
        let s: usize = 0;
        while (s < w_slots) : (s += 1) {
            if (!_.working.isOccupied(s)) continue;
            const path = _.working.keyAt(s);
            if (matcher := ignore_matcher) {
                if (matcher.isIgnored(path, false)) continue;
            }
            const after = _.working.valueAt(s).asSlice();
            if (b_ptr := _.baseline.getPtr(path)) {
                const before = b_ptr.asSlice();
                if (!std.mem.eql(u8, before, after)) {
                    let diff = generateUnifiedDiff(alloc, path, before, after, 0) catch |e| return e;
                    defer diff.deinit();
                    const counts = countPatchLines(diff.asSlice());
                    let path_owned = OwnedBytes.fromSlice(alloc, path) catch return VcsCoreError.OutOfMemory;
                    out.push(FileStatusEntry {
                        path: move path_owned,
                        status: FileChangeStatus.Modified,
                        before_hash: computeContentHash(before),
                        after_hash: computeContentHash(after),
                        before_bytes: before.len,
                        after_bytes: after.len,
                        additions: counts.additions,
                        deletions: counts.deletions,
                        active: true,
                    }) catch return VcsCoreError.OutOfMemory;
                }
            } else {
                let diff = addPatch(alloc, path, after) catch |e| return e;
                defer diff.deinit();
                const counts = countPatchLines(diff.asSlice());
                let path_owned = OwnedBytes.fromSlice(alloc, path) catch return VcsCoreError.OutOfMemory;
                out.push(FileStatusEntry {
                    path: move path_owned,
                    status: FileChangeStatus.Added,
                    before_hash: 0,
                    after_hash: computeContentHash(after),
                    before_bytes: 0,
                    after_bytes: after.len,
                    additions: counts.additions,
                    deletions: counts.deletions,
                    active: true,
                }) catch return VcsCoreError.OutOfMemory;
            }
        }

        const b_slots = _.baseline.slotCount();
        s = 0;
        while (s < b_slots) : (s += 1) {
            if (!_.baseline.isOccupied(s)) continue;
            const path = _.baseline.keyAt(s);
            if (_.working.contains(path)) continue;
            if (matcher := ignore_matcher) {
                if (matcher.isIgnored(path, false)) continue;
            }
            const before = _.baseline.valueAt(s).asSlice();
            let diff = deletePatch(alloc, path, before) catch |e| return e;
            defer diff.deinit();
            const counts = countPatchLines(diff.asSlice());
            let path_owned = OwnedBytes.fromSlice(alloc, path) catch return VcsCoreError.OutOfMemory;
            out.push(FileStatusEntry {
                path: move path_owned,
                status: FileChangeStatus.Deleted,
                before_hash: computeContentHash(before),
                after_hash: 0,
                before_bytes: before.len,
                after_bytes: 0,
                additions: counts.additions,
                deletions: counts.deletions,
                active: true,
            }) catch return VcsCoreError.OutOfMemory;
        }

        return out;
    }

    pub fn summaryCounts(*_, ignore_matcher: (*GitIgnoreMatcher)?): ChangeSummary ! VcsCoreError {
        let entries = _.computeStatuses(_.alloc, ignore_matcher) catch |e| return e;
        defer {
            let i: usize = 0;
            while (i < entries.length()) : (i += 1) {
                if (item := entries.atMut(i)) item.deinit();
            }
            entries.deinit();
        }
        let sum = ChangeSummary {};
        const slice = entries.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            const e = slice[i];
            if (e.status == FileChangeStatus.Added) sum.added += 1;
            if (e.status == FileChangeStatus.Modified) sum.modified += 1;
            if (e.status == FileChangeStatus.Deleted) sum.deleted += 1;
            sum.total_additions += e.additions;
            sum.total_deletions += e.deletions;
        }
        return sum;
    }
}

// ============================================================================
// 7. Zstd Workspace Snapshot Create / Diff / Restore / Sweep Engine
// ============================================================================

pub struct SnapshotHeader {
    pub fingerprint_buf: [64]u8 = [0; 64],
    pub fingerprint_len: usize = 0,
    pub run_id_buf: [64]u8 = [0; 64],
    pub run_id_len: usize = 0,
    pub session_id_buf: [64]u8 = [0; 64],
    pub session_id_len: usize = 0,
    pub repl: bool = false,
    pub created_at_ms: i64 = 0,
    pub file_count: usize = 0,
    pub raw_bytes: usize = 0,
    pub compressed_bytes: usize = 0,

    pub fn fingerprintSlice(): []const u8 {
        return _.fingerprint_buf[0.._.fingerprint_len];
    }

    pub fn runIdSlice(): []const u8 {
        return _.run_id_buf[0.._.run_id_len];
    }

    pub fn sessionIdSlice(): []const u8 {
        return _.session_id_buf[0.._.session_id_len];
    }
}

pub struct SnapshotRecord {
    pub header: SnapshotHeader = SnapshotHeader {},
    pub state_json: OwnedBytes,
    pub wire_frame: OwnedBytes,
    pub active: bool = true,

    pub fn stateJsonSlice(): []const u8 {
        return _.state_json.asSlice();
    }

    pub fn wireFrameSlice(): []const u8 {
        return _.wire_frame.asSlice();
    }

    pub fn deinit(*_) {
        if (_.active) {
            _.state_json.deinit();
            _.wire_frame.deinit();
            _.active = false;
        }
    }
}

pub struct SnapshotRestoreResult {
    pub file_count: usize = 0,
    pub total_bytes: usize = 0,
    pub raw_archive_bytes: usize = 0,
    pub compressed_bytes: usize = 0,
}

pub struct SnapshotDiffReport {
    pub added: usize = 0,
    pub modified: usize = 0,
    pub deleted: usize = 0,
    pub total_additions: usize = 0,
    pub total_deletions: usize = 0,
    pub unified_patch: OwnedBytes,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): SnapshotDiffReport {
        return SnapshotDiffReport {
            unified_patch: OwnedBytes.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.unified_patch.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn patchSlice(): []const u8 {
        return _.unified_patch.asSlice();
    }
}

pub struct SnapshotSweepResult {
    pub kept_count: usize = 0,
    pub swept_count: usize = 0,
    pub freed_bytes: usize = 0,
}

/// Encodes a file map into a deterministic binary workspace archive:
/// `[u32 LE file_count] ([u32 LE path_len][path][u32 LE content_len][content])*`
fn encodeWorkspaceArchive(alloc: std.mem.Allocator, files: *ManagedStringMap<OwnedBytes>): OwnedBytes ! VcsCoreError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    const count = files.count();
    writeU32Le(*out, count as u32) catch |e| return e;

    const slots = files.slotCount();
    let s: usize = 0;
    while (s < slots) : (s += 1) {
        if (!files.isOccupied(s)) continue;
        const path = files.keyAt(s);
        const content = files.valueAt(s).asSlice();
        writeU32Le(*out, path.len as u32) catch |e| return e;
        out.appendSlice(path) catch return VcsCoreError.OutOfMemory;
        writeU32Le(*out, content.len as u32) catch |e| return e;
        out.appendSlice(content) catch return VcsCoreError.OutOfMemory;
    }

    return out;
}

/// Decodes a binary workspace archive into `target_files`, clearing any previous entries.
fn decodeWorkspaceArchive(
    alloc: std.mem.Allocator,
    archive: []const u8,
    target_files: *ManagedStringMap<OwnedBytes>,
): SnapshotRestoreResult ! VcsCoreError {
    const count_u32 = readU32Le(archive, 0) orelse return VcsCoreError.CorruptSnapshot;
    const file_count = count_u32 as usize;

    freeOwnedMap(target_files);
    let pos: usize = 4;
    let total_bytes: usize = 0;
    let i: usize = 0;
    while (i < file_count) : (i += 1) {
        const path_len_u32 = readU32Le(archive, pos) orelse return VcsCoreError.CorruptSnapshot;
        pos += 4;
        const path_len = path_len_u32 as usize;
        if (pos + path_len > archive.len) return VcsCoreError.CorruptSnapshot;
        const path = archive[pos..pos + path_len];
        pos += path_len;

        const body_len_u32 = readU32Le(archive, pos) orelse return VcsCoreError.CorruptSnapshot;
        pos += 4;
        const body_len = body_len_u32 as usize;
        if (pos + body_len > archive.len) return VcsCoreError.CorruptSnapshot;
        const body = archive[pos..pos + body_len];
        pos += body_len;

        putOwnedMap(alloc, target_files, path, body) catch |e| return e;
        total_bytes += body_len;
    }

    if (pos != archive.len) return VcsCoreError.CorruptSnapshot;

    return SnapshotRestoreResult {
        file_count: file_count,
        total_bytes: total_bytes,
        raw_archive_bytes: archive.len,
        compressed_bytes: 0,
    };
}

/// Validates binary snapshot wire framing (`SNAPSHOT_MAGIC` + version + u32 LE header len)
/// and returns the Zstd payload slice.
pub fn extractSnapshotPayload(wire_frame: []const u8): ([]const u8) ! VcsCoreError {
    if (wire_frame.len < SNAPSHOT_HEADER_OFFSET) return VcsCoreError.CorruptSnapshot;
    if (!std.mem.eql(u8, wire_frame[0..SNAPSHOT_VERSION_OFFSET], SNAPSHOT_MAGIC)) {
        return VcsCoreError.CorruptSnapshot;
    }
    if (wire_frame[SNAPSHOT_VERSION_OFFSET] != SNAPSHOT_VERSION) {
        return VcsCoreError.CorruptSnapshot;
    }
    const hdr_len = readU32Le(wire_frame, SNAPSHOT_LENGTH_OFFSET) orelse return VcsCoreError.CorruptSnapshot;
    const payload_start = SNAPSHOT_HEADER_OFFSET + (hdr_len as usize);
    if (hdr_len == 0 || payload_start > wire_frame.len) return VcsCoreError.CorruptSnapshot;
    return wire_frame[payload_start..];
}

/// Zstd Workspace Snapshot Create / Diff / Restore / Sweep Engine for Dux / Capdux Container sessions.
pub struct WorkspaceSnapshotEngine {
    alloc: std.mem.Allocator,
    max_bytes: usize = SNAPSHOT_MAX_BYTES,
    zstd_level: i32 = SNAPSHOT_ZSTD_LEVEL,
    snapshots: ManagedStringMap<SnapshotRecord>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): WorkspaceSnapshotEngine {
        return WorkspaceSnapshotEngine {
            alloc: alloc,
            max_bytes: SNAPSHOT_MAX_BYTES,
            zstd_level: SNAPSHOT_ZSTD_LEVEL,
            snapshots: ManagedStringMap<SnapshotRecord>.init(alloc),
            active: true,
        };
    }

    pub static fn initWithLimit(alloc: std.mem.Allocator, max_bytes: usize, zstd_level: i32): WorkspaceSnapshotEngine {
        return WorkspaceSnapshotEngine {
            alloc: alloc,
            max_bytes: max_bytes,
            zstd_level: zstd_level,
            snapshots: ManagedStringMap<SnapshotRecord>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            const slots = _.snapshots.slotCount();
            let s: usize = 0;
            while (s < slots) : (s += 1) {
                if (_.snapshots.isOccupied(s)) {
                    _.snapshots.valuePtrAt(s).deinit();
                }
            }
            _.snapshots.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn snapshotCount(): usize {
        return _.snapshots.count();
    }

    pub fn hasSnapshot(run_id: []const u8): bool {
        return _.snapshots.contains(run_id);
    }

    pub fn getHeader(run_id: []const u8): SnapshotHeader? {
        if (rec := _.snapshots.get(run_id)) {
            return rec.header;
        }
        return null;
    }

    /// Serializes `files` into a binary archive, Zstd-compresses via `cap:pack`, wraps with
    /// binary snapshot wire framing, enforces `max_bytes`, and stores it under `run_id`.
    pub fn createSnapshot(
        *_,
        run_id: []const u8,
        session_id: []const u8,
        fingerprint: []const u8,
        state_json: []const u8,
        repl: bool,
        files: *ManagedStringMap<OwnedBytes>,
        now_ms: i64,
    ): SnapshotHeader ! VcsCoreError {
        if (!isSafeRunId(run_id)) return VcsCoreError.UnsafeRunId;

        let raw_archive = encodeWorkspaceArchive(_.alloc, files) catch |e| return e;
        defer raw_archive.deinit();

        const compressed_slice = zstdCompressWithLevel(_.alloc, raw_archive.asSlice(), _.zstd_level, true) catch return VcsCoreError.CompressFailed;
        let compressed_guard = OwnedBytes {
            alloc: _.alloc,
            buf: compressed_slice,
            len: compressed_slice.len,
            items: compressed_slice,
        };
        defer compressed_guard.deinit();

        let header_json = OwnedBytes.init(_.alloc);
        defer header_json.deinit();
        const fp = if (fingerprint.len > 0) fingerprint else "capdux-vcs-v1";
        const state_val = if (state_json.len > 0) state_json else "{}";
        header_json.appendFmt(
            "{{\"fingerprint\":\"{s}\",\"runID\":\"{s}\",\"sessionID\":\"{s}\",\"repl\":{s},\"state\":{s}}}",
            .{ fp, run_id, session_id, if (repl) "true" else "false", state_val },
        ) catch return VcsCoreError.OutOfMemory;

        const wire_size = SNAPSHOT_HEADER_OFFSET + header_json.length() + compressed_guard.length();
        if (wire_size > _.max_bytes) return VcsCoreError.TooLarge;

        let wire = OwnedBytes.init(_.alloc);
        errdefer wire.deinit();
        wire.reserve(wire_size) catch return VcsCoreError.OutOfMemory;
        wire.appendSlice(SNAPSHOT_MAGIC) catch return VcsCoreError.OutOfMemory;
        wire.appendByte(SNAPSHOT_VERSION) catch return VcsCoreError.OutOfMemory;
        writeU32Le(*wire, header_json.length() as u32) catch |e| return e;
        wire.appendSlice(header_json.asSlice()) catch return VcsCoreError.OutOfMemory;
        wire.appendSlice(compressed_guard.asSlice()) catch return VcsCoreError.OutOfMemory;

        let state_owned = OwnedBytes.fromSlice(_.alloc, state_val) catch return VcsCoreError.OutOfMemory;
        errdefer state_owned.deinit();

        let hdr = SnapshotHeader {
            repl: repl,
            created_at_ms: now_ms,
            file_count: files.count(),
            raw_bytes: raw_archive.length(),
            compressed_bytes: compressed_guard.length(),
        };
        hdr.fingerprint_len = copyFixed(hdr.fingerprint_buf[0..], fp);
        hdr.run_id_len = copyFixed(hdr.run_id_buf[0..], run_id);
        hdr.session_id_len = copyFixed(hdr.session_id_buf[0..], session_id);

        let rec = SnapshotRecord {
            header: hdr,
            state_json: move state_owned,
            wire_frame: move wire,
            active: true,
        };

        if (prev := _.snapshots.getPtr(run_id)) {
            prev.deinit();
        }
        _.snapshots.put(run_id, move rec) catch return VcsCoreError.OutOfMemory;
        return hdr;
    }

    /// Decompresses and restores a stored snapshot into `target_files` (point-in-time rollback).
    pub fn restoreSnapshot(
        *_,
        run_id: []const u8,
        target_files: *ManagedStringMap<OwnedBytes>,
    ): SnapshotRestoreResult ! VcsCoreError {
        if (!isSafeRunId(run_id)) return VcsCoreError.UnsafeRunId;
        const rec = _.snapshots.getPtr(run_id) orelse return VcsCoreError.NotFound;

        const payload = extractSnapshotPayload(rec.wireFrameSlice()) catch |e| return e;
        const decompressed_slice = zstdDecompress(_.alloc, payload, _.max_bytes) catch return VcsCoreError.DecompressFailed;
        let decompressed_guard = OwnedBytes {
            alloc: _.alloc,
            buf: decompressed_slice,
            len: decompressed_slice.len,
            items: decompressed_slice,
        };
        defer decompressed_guard.deinit();

        let res = decodeWorkspaceArchive(_.alloc, decompressed_guard.asSlice(), target_files) catch |e| return e;
        res.compressed_bytes = payload.len;
        return res;
    }

    /// Diffs two stored snapshots (`from_run_id` -> `to_run_id`) and returns file counts + unified git diff.
    pub fn diffSnapshots(
        *_,
        alloc: std.mem.Allocator,
        from_run_id: []const u8,
        to_run_id: []const u8,
        context_lines: usize,
    ): SnapshotDiffReport ! VcsCoreError {
        let tracker = FileStatusTracker.init(alloc);
        defer tracker.deinit();

        * = _.restoreSnapshot(from_run_id, *tracker.baseline) catch |e| return e;
        * = _.restoreSnapshot(to_run_id, *tracker.working) catch |e| return e;

        return buildDiffReport(alloc, *tracker, context_lines);
    }

    /// Diffs a stored snapshot against a live workspace file map.
    pub fn diffAgainstWorkspace(
        *_,
        alloc: std.mem.Allocator,
        run_id: []const u8,
        live_files: *ManagedStringMap<OwnedBytes>,
        context_lines: usize,
    ): SnapshotDiffReport ! VcsCoreError {
        let tracker = FileStatusTracker.init(alloc);
        defer tracker.deinit();

        * = _.restoreSnapshot(run_id, *tracker.baseline) catch |e| return e;
        const slots = live_files.slotCount();
        let s: usize = 0;
        while (s < slots) : (s += 1) {
            if (live_files.isOccupied(s)) {
                const k = live_files.keyAt(s);
                const v = live_files.valueAt(s).asSlice();
                tracker.setWorkingFile(k, v) catch |e| return e;
            }
        }

        return buildDiffReport(alloc, *tracker, context_lines);
    }

    pub fn removeSnapshot(*_, run_id: []const u8): bool {
        if (!isSafeRunId(run_id)) return false;
        if (prev := _.snapshots.getPtr(run_id)) {
            prev.deinit();
        }
        return _.snapshots.remove(run_id);
    }

    /// Sweeps expired or unreferenced snapshots:
    /// - Snapshots in `keep_run_ids` are deleted only when older than `max_age_ms` (retention).
    /// - Unreferenced snapshots are deleted when older than `grace_ms` (in-flight write grace window).
    pub fn sweep(
        *_,
        keep_run_ids: []const []const u8,
        now_ms: i64,
        max_age_ms: i64,
        grace_ms: i64,
    ): SnapshotSweepResult ! VcsCoreError {
        let to_remove = ManagedVec<OwnedBytes>.init(_.alloc);
        defer {
            let i: usize = 0;
            while (i < to_remove.length()) : (i += 1) {
                if (item := to_remove.atMut(i)) item.deinit();
            }
            to_remove.deinit();
        }

        const retention_cutoff = now_ms - max_age_ms;
        const grace_cutoff = now_ms - grace_ms;
        let res = SnapshotSweepResult {};

        const slots = _.snapshots.slotCount();
        let s: usize = 0;
        while (s < slots) : (s += 1) {
            if (!_.snapshots.isOccupied(s)) continue;
            const run_id = _.snapshots.keyAt(s);
            const rec = _.snapshots.valuePtrAt(s);

            let is_kept = false;
            for (kid of keep_run_ids) {
                if (std.mem.eql(u8, kid, run_id)) {
                    is_kept = true;
                    break;
                }
            }

            const cutoff = if (is_kept) retention_cutoff else grace_cutoff;
            if (rec.header.created_at_ms < cutoff) {
                res.freed_bytes += rec.wireFrameSlice().len;
                let owned_id = OwnedBytes.fromSlice(_.alloc, run_id) catch return VcsCoreError.OutOfMemory;
                to_remove.push(move owned_id) catch return VcsCoreError.OutOfMemory;
            } else {
                res.kept_count += 1;
            }
        }

        let r: usize = 0;
        while (r < to_remove.length()) : (r += 1) {
            if (id_ptr := to_remove.atMut(r)) {
                if (_.removeSnapshot(id_ptr.asSlice())) {
                    res.swept_count += 1;
                }
            }
        }

        return res;
    }
}

fn buildDiffReport(
    alloc: std.mem.Allocator,
    tracker: *FileStatusTracker,
    context_lines: usize,
): SnapshotDiffReport ! VcsCoreError {
    let report = SnapshotDiffReport.init(alloc);
    errdefer report.deinit();

    let entries = tracker.computeStatuses(alloc, null) catch |e| return e;
    defer {
        let i: usize = 0;
        while (i < entries.length()) : (i += 1) {
            if (item := entries.atMut(i)) item.deinit();
        }
        entries.deinit();
    }

    const slice = entries.asSlice();
    let i: usize = 0;
    while (i < slice.len) : (i += 1) {
        const entry = slice[i];
        const path = entry.pathSlice();
        if (entry.status == FileChangeStatus.Added) {
            report.added += 1;
            const after = tracker.working.getPtr(path).?.asSlice();
            let chunk = generateGitDiff(alloc, path, "", after, context_lines) catch |e| return e;
            defer chunk.deinit();
            report.unified_patch.appendSlice(chunk.asSlice()) catch return VcsCoreError.OutOfMemory;
        } else if (entry.status == FileChangeStatus.Modified) {
            report.modified += 1;
            const before = tracker.baseline.getPtr(path).?.asSlice();
            const after = tracker.working.getPtr(path).?.asSlice();
            let chunk = generateGitDiff(alloc, path, before, after, context_lines) catch |e| return e;
            defer chunk.deinit();
            report.unified_patch.appendSlice(chunk.asSlice()) catch return VcsCoreError.OutOfMemory;
        } else if (entry.status == FileChangeStatus.Deleted) {
            report.deleted += 1;
            const before = tracker.baseline.getPtr(path).?.asSlice();
            let chunk = generateGitDiff(alloc, path, before, "", context_lines) catch |e| return e;
            defer chunk.deinit();
            report.unified_patch.appendSlice(chunk.asSlice()) catch return VcsCoreError.OutOfMemory;
        }
        report.total_additions += entry.additions;
        report.total_deletions += entry.deletions;
    }

    return report;
}

export * from "./cowClone.cp";
