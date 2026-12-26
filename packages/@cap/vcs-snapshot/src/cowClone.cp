// Origin: _ref/orca/native/worktree-cow-clone/ (stablyai/orca MIT, absorbed 2026-12-27)
// Pure Safe Strict-RAII CP Copy-on-Write (CoW) Reflink Worktree & Directory Cloner.
// Uses Linux FICLONE ioctl for zero-copy Btrfs/XFS/bcachefs reflinks with automatic
// 64 KiB buffered copy fallback, getdents64 traversal, symlink-escape protection,
// path traversal rejection, and RAII exclude filtering.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

// ============================================================================
// 1. Constants, Errors, Strategy & Stats
// ============================================================================

/// Linux `FICLONE` ioctl (`_IOW(0x94, 9, int)`) for instant Btrfs/XFS/bcachefs CoW reflinks.
pub const LINUX_IOCTL_FICLONE: u32 = 0x40049409;

/// Buffered fallback copy chunk size (64 KiB).
pub const COW_COPY_BUFFER_BYTES: usize = 65536;

/// Maximum supported POSIX path length (including NUL terminator).
pub const COW_PATH_MAX: usize = 4096;

/// Recommended default maximum directory recursion depth.
pub const COW_DEFAULT_MAX_DEPTH: usize = 64;

pub err CowCloneError {
    OutOfMemory,
    InvalidPath,
    PathTraversal,
    OpenSourceFailed,
    CreateDestFailed,
    CopyFailed,
    NotADirectory,
    MaxDepthExceeded,
}

pub enum CowCloneStrategy {
    ReflinkWithFallback,
    ReflinkOnly,
    CopyOnly,

    pub fn asName(): []const u8 {
        if (_ == .ReflinkWithFallback) return "reflink_with_fallback";
        if (_ == .ReflinkOnly) return "reflink_only";
        return "copy_only";
    }
}

pub struct CowCloneStats {
    files_reflinked: u64 = 0;
    files_copied: u64 = 0;
    dirs_created: u64 = 0;
    symlinks_skipped: u64 = 0;
    excluded_skipped: u64 = 0;
    bytes_cloned: u64 = 0;

    pub fn totalFiles(): u64 {
        return _.files_reflinked + _.files_copied;
    }
}

// ============================================================================
// 2. Filter & Path Safety (Strict-RAII)
// ============================================================================

struct SegmentSpan {
    off: usize = 0;
    len: usize = 0;
}

/// Returns `true` if `path` contains a NUL byte or any `..` traversal segment.
pub fn hasPathTraversal(path: []const u8): bool {
    let i: usize = 0;
    while (i < path.len) : (i += 1) {
        if (path[i] == 0) return true;
    }

    i = 0;
    while (i < path.len) {
        while (i < path.len && (path[i] == '/' || path[i] == '\\')) : (i += 1) {}
        if (i >= path.len) break;
        const start = i;
        while (i < path.len && path[i] != '/' && path[i] != '\\') : (i += 1) {}
        const seg = path[start..i];
        if (std.mem.eql(u8, seg, "..")) return true;
    }
    return false;
}

fn isDefaultExcludedSegment(seg: []const u8): bool {
    if (std.mem.eql(u8, seg, ".git")) return true;
    if (std.mem.eql(u8, seg, "temp")) return true;
    if (std.mem.eql(u8, seg, ".DS_Store")) return true;
    return false;
}

fn trimPathSlashes(raw: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = raw.len;
    while (start < end && (raw[start] == '/' || raw[start] == '\\')) : (start += 1) {}
    while (end > start && (raw[end - 1] == '/' || raw[end - 1] == '\\')) : (end -= 1) {}
    return raw[start..end];
}

fn pathContainsSlash(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '/' || s[i] == '\\') return true;
    }
    return false;
}

fn normalizedPathMatches(rel_path: []const u8, pattern: []const u8): bool {
    const a = trimPathSlashes(rel_path);
    const b = trimPathSlashes(pattern);
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const ca = if (a[i] == '\\') '/' else a[i];
        const cb = if (b[i] == '\\') '/' else b[i];
        if (ca != cb) return false;
    }
    return true;
}

/// RAII path filter for CoW worktree cloning.
/// By default excludes `.git`, `temp`, and `.DS_Store`.
pub struct CowCloneFilter {
    alloc: std.mem.Allocator;
    use_defaults: bool = true;
    names_buf: OwnedStr;
    spans: ManagedVec<SegmentSpan>;

    pub static fn init(alloc: std.mem.Allocator): CowCloneFilter {
        return CowCloneFilter{
            alloc: alloc,
            use_defaults: true,
            names_buf: OwnedStr.init(alloc),
            spans: ManagedVec<SegmentSpan>.init(alloc),
        };
    }

    pub static fn initEmpty(alloc: std.mem.Allocator): CowCloneFilter {
        return CowCloneFilter{
            alloc: alloc,
            use_defaults: false,
            names_buf: OwnedStr.init(alloc),
            spans: ManagedVec<SegmentSpan>.init(alloc),
        };
    }

    pub fn addExclude(*_, name: []const u8): void ! CowCloneError {
        let i: usize = 0;
        while (i < name.len) : (i += 1) {
            if (name[i] == 0) return CowCloneError.InvalidPath;
        }
        const trimmed = trimPathSlashes(name);
        if (trimmed.len == 0) return CowCloneError.InvalidPath;

        const off = _.names_buf.length();
        _.names_buf.appendSlice(trimmed) catch return CowCloneError.OutOfMemory;
        _.spans.push(SegmentSpan{ off: off, len: trimmed.len }) catch {
            _.names_buf.truncate(off);
            return CowCloneError.OutOfMemory;
        };
    }

    pub fn hasTraversal(path: []const u8): bool {
        return hasPathTraversal(path);
    }

    pub fn shouldExclude(rel_path: []const u8): bool {
        if (rel_path.len == 0) return false;

        const buf = _.names_buf.asSlice();
        const span_list = _.spans.asSlice();

        // Check multi-segment custom excludes against full relative path first.
        let s_idx: usize = 0;
        while (s_idx < span_list.len) : (s_idx += 1) {
            const sp = span_list[s_idx];
            const pat = buf[sp.off .. sp.off + sp.len];
            if (pathContainsSlash(pat) && normalizedPathMatches(rel_path, pat)) {
                return true;
            }
        }

        // Check every individual path segment against default and custom excludes.
        let i: usize = 0;
        while (i < rel_path.len) {
            while (i < rel_path.len && (rel_path[i] == '/' || rel_path[i] == '\\')) : (i += 1) {}
            if (i >= rel_path.len) break;
            const start = i;
            while (i < rel_path.len && rel_path[i] != '/' && rel_path[i] != '\\') : (i += 1) {}
            const seg = rel_path[start..i];

            if (_.use_defaults && isDefaultExcludedSegment(seg)) {
                return true;
            }

            let c_idx: usize = 0;
            while (c_idx < span_list.len) : (c_idx += 1) {
                const sp = span_list[c_idx];
                const pat = buf[sp.off .. sp.off + sp.len];
                if (!pathContainsSlash(pat) && std.mem.eql(u8, seg, pat)) {
                    return true;
                }
            }
        }
        return false;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.spans.deinit();
        _.names_buf.deinit();
    }
}

// ============================================================================
// 3. Linux Safe Syscall Primitives (No std.fs.cwd, No unsafe, No zig{})
// ============================================================================

fn toPathZ(path: []const u8, buf: *[4096]u8): ([*:0]const u8) ! CowCloneError {
    if (path.len == 0 || path.len >= COW_PATH_MAX) {
        return CowCloneError.InvalidPath;
    }
    let i: usize = 0;
    while (i < path.len) : (i += 1) {
        if (path[i] == 0) return CowCloneError.InvalidPath;
    }
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    return buf[0..path.len :0].ptr;
}

fn openatRetry(
    dirfd: std.os.linux.fd_t,
    path_z: [*:0]const u8,
    flags: std.os.linux.O,
    mode: std.os.linux.mode_t,
): std.os.linux.fd_t? {
    while (true) {
        const rc = std.os.linux.openat(dirfd, path_z, flags, mode);
        const e = std.os.linux.errno(rc);
        if (e == .SUCCESS) {
            return @as(std.os.linux.fd_t, @intCast(rc));
        }
        if (e == .INTR) continue;
        return null;
    }
}

fn statxPathNoFollow(path_z: [*:0]const u8, out_stx: *std.os.linux.Statx): bool {
    const mask = std.os.linux.STATX{ .TYPE = true, .MODE = true, .SIZE = true };
    const rc = std.os.linux.statx(
        std.os.linux.AT.FDCWD,
        path_z,
        std.os.linux.AT.SYMLINK_NOFOLLOW,
        mask,
        out_stx,
    );
    return std.os.linux.errno(rc) == .SUCCESS;
}

fn statxFd(fd: std.os.linux.fd_t, out_stx: *std.os.linux.Statx): bool {
    let empty_buf: [1]u8 = [0];
    const empty_z: [*:0]const u8 = empty_buf[0..0 :0].ptr;
    const mask = std.os.linux.STATX{ .TYPE = true, .MODE = true, .SIZE = true };
    const rc = std.os.linux.statx(
        fd,
        empty_z,
        std.os.linux.AT.EMPTY_PATH,
        mask,
        out_stx,
    );
    return std.os.linux.errno(rc) == .SUCCESS;
}

fn ensureDestDir(dst_z: [*:0]const u8, stats: *CowCloneStats): void ! CowCloneError {
    const rc = std.os.linux.mkdirat(std.os.linux.AT.FDCWD, dst_z, 0o755);
    const e = std.os.linux.errno(rc);
    if (e == .SUCCESS) {
        stats.dirs_created += 1;
        return;
    }
    if (e == .EXIST) {
        let stx: std.os.linux.Statx = undefined;
        if (!statxPathNoFollow(dst_z, *stx)) {
            return CowCloneError.CreateDestFailed;
        }
        if (!std.os.linux.S.ISDIR(stx.mode as std.os.linux.mode_t)) {
            return CowCloneError.NotADirectory;
        }
        return;
    }
    return CowCloneError.CreateDestFailed;
}

fn joinPathOwned(alloc: std.mem.Allocator, base: []const u8, name: []const u8): OwnedBytes ! CowCloneError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    if (base.len == 0) {
        out.appendSlice(name) catch return CowCloneError.OutOfMemory;
        return out;
    }

    let trimmed_base = base;
    while (trimmed_base.len > 1 && trimmed_base[trimmed_base.len - 1] == '/') {
        trimmed_base = trimmed_base[0 .. trimmed_base.len - 1];
    }

    out.appendSlice(trimmed_base) catch return CowCloneError.OutOfMemory;
    if (trimmed_base.len > 0 && trimmed_base[trimmed_base.len - 1] != '/') {
        out.appendByte('/') catch return CowCloneError.OutOfMemory;
    }
    out.appendSlice(name) catch return CowCloneError.OutOfMemory;
    return out;
}

// ============================================================================
// 4. File-Level CoW Clone (FICLONE + 64 KiB Buffered Fallback)
// ============================================================================

/// Clones a single regular file from `src_path` to `dst_path`.
/// Returns `true` if Linux `FICLONE` CoW reflink succeeded, or `false` if copied via buffered fallback.
pub fn cowCloneFile(
    src_path: []const u8,
    dst_path: []const u8,
    strategy: CowCloneStrategy,
    stats: *CowCloneStats,
): bool ! CowCloneError {
    if (src_path.len == 0 || dst_path.len == 0) {
        return CowCloneError.InvalidPath;
    }
    if (hasPathTraversal(src_path) || hasPathTraversal(dst_path)) {
        return CowCloneError.PathTraversal;
    }

    let src_buf: [4096]u8 = undefined;
    let dst_buf: [4096]u8 = undefined;
    const src_z = toPathZ(src_path, *src_buf)?;
    const dst_z = toPathZ(dst_path, *dst_buf)?;

    const src_flags = std.os.linux.O{
        .ACCMODE = .RDONLY,
        .NOFOLLOW = true,
        .CLOEXEC = true,
    };
    const maybe_src_fd = openatRetry(std.os.linux.AT.FDCWD, src_z, src_flags, 0);
    if (maybe_src_fd == null) {
        return CowCloneError.OpenSourceFailed;
    }
    const src_fd = maybe_src_fd.?;
    defer * = std.os.linux.close(src_fd);

    let src_stx: std.os.linux.Statx = undefined;
    if (!statxFd(src_fd, *src_stx)) {
        return CowCloneError.OpenSourceFailed;
    }
    if (!std.os.linux.S.ISREG(src_stx.mode as std.os.linux.mode_t)) {
        return CowCloneError.OpenSourceFailed;
    }
    const src_size: u64 = src_stx.size;
    const src_mode: std.os.linux.mode_t = (src_stx.mode & 0o777) as std.os.linux.mode_t;

    const dst_flags = std.os.linux.O{
        .ACCMODE = .WRONLY,
        .CREAT = true,
        .TRUNC = true,
        .NOFOLLOW = true,
        .CLOEXEC = true,
    };
    const maybe_dst_fd = openatRetry(std.os.linux.AT.FDCWD, dst_z, dst_flags, 0o644);
    if (maybe_dst_fd == null) {
        return CowCloneError.CreateDestFailed;
    }
    const dst_fd = maybe_dst_fd.?;
    defer * = std.os.linux.close(dst_fd);

    // Attempt zero-copy Linux FICLONE ioctl unless CopyOnly was requested.
    if (strategy != .CopyOnly) {
        const ioctl_rc = std.os.linux.ioctl(
            dst_fd,
            LINUX_IOCTL_FICLONE,
            @as(usize, @intCast(src_fd)),
        );
        if (std.os.linux.errno(ioctl_rc) == .SUCCESS) {
            if (src_mode != 0) {
                * = std.os.linux.fchmod(dst_fd, src_mode);
            }
            stats.files_reflinked += 1;
            stats.bytes_cloned += src_size;
            return true;
        }
        if (strategy == .ReflinkOnly) {
            * = std.os.linux.unlinkat(std.os.linux.AT.FDCWD, dst_z, 0);
            return CowCloneError.CopyFailed;
        }
    }

    // Fast 64 KiB stack-buffered read/write fallback.
    let copy_buf: [COW_COPY_BUFFER_BYTES]u8 = undefined;
    let total_copied: u64 = 0;

    while (true) {
        const r_rc = std.os.linux.read(src_fd, &copy_buf, copy_buf.len);
        const r_err = std.os.linux.errno(r_rc);
        if (r_err == .INTR) continue;
        if (r_err != .SUCCESS) {
            * = std.os.linux.unlinkat(std.os.linux.AT.FDCWD, dst_z, 0);
            return CowCloneError.CopyFailed;
        }
        if (r_rc == 0) break;

        let written: usize = 0;
        while (written < r_rc) {
            const chunk = copy_buf[written..r_rc];
            const w_rc = std.os.linux.write(dst_fd, chunk.ptr, chunk.len);
            const w_err = std.os.linux.errno(w_rc);
            if (w_err == .INTR) continue;
            if (w_err != .SUCCESS || w_rc == 0) {
                * = std.os.linux.unlinkat(std.os.linux.AT.FDCWD, dst_z, 0);
                return CowCloneError.CopyFailed;
            }
            written += w_rc;
        }
        total_copied += r_rc as u64;
    }

    if (src_mode != 0) {
        * = std.os.linux.fchmod(dst_fd, src_mode);
    }
    stats.files_copied += 1;
    stats.bytes_cloned += total_copied;
    return false;
}

// ============================================================================
// 5. Recursive Tree Clone (`getdents64`, Bounded Depth, Symlink Safe)
// ============================================================================

struct DirEntrySpan {
    off: usize = 0;
    len: usize = 0;
    d_type: u8 = 0;
}

fn readDirEntries(
    src_dir_z: [*:0]const u8,
    names_buf: *OwnedBytes,
    entries: *ManagedVec<DirEntrySpan>,
): void ! CowCloneError {
    const dir_flags = std.os.linux.O{
        .ACCMODE = .RDONLY,
        .DIRECTORY = true,
        .NOFOLLOW = true,
        .CLOEXEC = true,
    };
    const maybe_dfd = openatRetry(std.os.linux.AT.FDCWD, src_dir_z, dir_flags, 0);
    if (maybe_dfd == null) {
        return CowCloneError.OpenSourceFailed;
    }
    const dfd = maybe_dfd.?;
    defer * = std.os.linux.close(dfd);

    let raw_buf: [4096]u8 = undefined;
    while (true) {
        const rc = std.os.linux.getdents64(dfd, &raw_buf, @as(c_uint, @intCast(raw_buf.len)));
        const e = std.os.linux.errno(rc);
        if (e == .INTR) continue;
        if (e != .SUCCESS) return CowCloneError.OpenSourceFailed;
        if (rc == 0) break;

        let idx: usize = 0;
        while (idx + 19 <= rc) {
            const reclen: usize = (raw_buf[idx + 16] as usize) | ((raw_buf[idx + 17] as usize) << 8);
            if (reclen < 19 || idx + reclen > rc) break;

            const d_type: u8 = raw_buf[idx + 18];
            const name_start: usize = idx + 19;
            let name_end: usize = name_start;
            const rec_end: usize = idx + reclen;
            while (name_end < rec_end && raw_buf[name_end] != 0) : (name_end += 1) {}
            const name = raw_buf[name_start..name_end];

            idx = rec_end;

            if (name.len == 0) continue;
            if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;

            const off = names_buf.length();
            names_buf.appendSlice(name) catch return CowCloneError.OutOfMemory;
            entries.push(DirEntrySpan{
                off: off,
                len: name.len,
                d_type: d_type,
            }) catch return CowCloneError.OutOfMemory;
        }
    }
}

fn cloneDirRecursive(
    alloc: std.mem.Allocator,
    src_dir: []const u8,
    dst_dir: []const u8,
    rel_prefix: []const u8,
    strategy: CowCloneStrategy,
    filter: CowCloneFilter,
    depth: usize,
    max_depth: usize,
    stats: *CowCloneStats,
): void ! CowCloneError {
    let src_z_buf: [4096]u8 = undefined;
    const src_dir_z = toPathZ(src_dir, *src_z_buf)?;

    // Read all entries and close the directory fd before recursing to prevent EMFILE.
    let names_buf = OwnedBytes.init(alloc);
    defer names_buf.deinit();
    let entries = ManagedVec<DirEntrySpan>.init(alloc);
    defer entries.deinit();

    readDirEntries(src_dir_z, *names_buf, *entries)?;

    const name_bytes = names_buf.asSlice();
    const entry_list = entries.asSlice();
    let i: usize = 0;
    while (i < entry_list.len) : (i += 1) {
        const ent = entry_list[i];
        const name = name_bytes[ent.off .. ent.off + ent.len];

        if (hasPathTraversal(name)) {
            return CowCloneError.PathTraversal;
        }

        let child_rel = joinPathOwned(alloc, rel_prefix, name)?;
        defer child_rel.deinit();

        if (filter.shouldExclude(child_rel.asSlice())) {
            stats.excluded_skipped += 1;
            continue;
        }

        let child_src = joinPathOwned(alloc, src_dir, name)?;
        defer child_src.deinit();
        let child_dst = joinPathOwned(alloc, dst_dir, name)?;
        defer child_dst.deinit();

        let kind = ent.d_type;
        if (kind == std.os.linux.DT.UNKNOWN) {
            let cs_buf: [4096]u8 = undefined;
            const cs_z = toPathZ(child_src.asSlice(), *cs_buf)?;
            let cstx: std.os.linux.Statx = undefined;
            if (!statxPathNoFollow(cs_z, *cstx)) {
                return CowCloneError.OpenSourceFailed;
            }
            const m = cstx.mode as std.os.linux.mode_t;
            if (std.os.linux.S.ISREG(m)) {
                kind = std.os.linux.DT.REG;
            } else if (std.os.linux.S.ISDIR(m)) {
                kind = std.os.linux.DT.DIR;
            } else if ((m & std.os.linux.S.IFMT) == std.os.linux.S.IFLNK) {
                kind = std.os.linux.DT.LNK;
            }
        }

        if (kind == std.os.linux.DT.LNK) {
            stats.symlinks_skipped += 1;
            continue;
        }

        if (kind == std.os.linux.DT.DIR) {
            if (depth >= max_depth) {
                return CowCloneError.MaxDepthExceeded;
            }
            let cd_buf: [4096]u8 = undefined;
            const cd_z = toPathZ(child_dst.asSlice(), *cd_buf)?;
            ensureDestDir(cd_z, stats)?;
            cloneDirRecursive(
                alloc,
                child_src.asSlice(),
                child_dst.asSlice(),
                child_rel.asSlice(),
                strategy,
                filter,
                depth + 1,
                max_depth,
                stats,
            )?;
            continue;
        }

        if (kind == std.os.linux.DT.REG) {
            * = cowCloneFile(child_src.asSlice(), child_dst.asSlice(), strategy, stats)?;
            continue;
        }
    }
}

/// Recursively CoW-clones `src_dir` into `dst_dir` using Linux `FICLONE` with fallback,
/// rejecting path traversal, bounding recursion to `max_depth`, skipping symlinks safely,
/// and applying `filter` exclusions.
pub fn cowCloneTree(
    alloc: std.mem.Allocator,
    src_dir: []const u8,
    dst_dir: []const u8,
    strategy: CowCloneStrategy,
    filter: CowCloneFilter,
    max_depth: usize,
): CowCloneStats ! CowCloneError {
    if (src_dir.len == 0 || dst_dir.len == 0) {
        return CowCloneError.InvalidPath;
    }
    if (hasPathTraversal(src_dir) || hasPathTraversal(dst_dir)) {
        return CowCloneError.PathTraversal;
    }

    let src_buf: [4096]u8 = undefined;
    let dst_buf: [4096]u8 = undefined;
    const src_z = toPathZ(src_dir, *src_buf)?;
    const dst_z = toPathZ(dst_dir, *dst_buf)?;

    let src_stx: std.os.linux.Statx = undefined;
    if (!statxPathNoFollow(src_z, *src_stx)) {
        return CowCloneError.OpenSourceFailed;
    }
    if (!std.os.linux.S.ISDIR(src_stx.mode as std.os.linux.mode_t)) {
        return CowCloneError.NotADirectory;
    }

    let stats = CowCloneStats{};
    ensureDestDir(dst_z, *stats)?;

    cloneDirRecursive(
        alloc,
        src_dir,
        dst_dir,
        "",
        strategy,
        filter,
        0,
        max_depth,
        *stats,
    )?;

    return stats;
}

// ============================================================================
// 6. Stats JSON Serialization
// ============================================================================

/// Serializes `CowCloneStats` into a compact JSON `OwnedBytes` buffer.
pub fn formatCowCloneStatsJson(alloc: std.mem.Allocator, stats: CowCloneStats): OwnedBytes ! CowCloneError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendFmt(
        "{{\"files_reflinked\":{d},\"files_copied\":{d},\"dirs_created\":{d},\"symlinks_skipped\":{d},\"excluded_skipped\":{d},\"bytes_cloned\":{d}}}",
        .{
            stats.files_reflinked,
            stats.files_copied,
            stats.dirs_created,
            stats.symlinks_skipped,
            stats.excluded_skipped,
            stats.bytes_cloned,
        },
    ) catch return CowCloneError.OutOfMemory;

    return out;
}
