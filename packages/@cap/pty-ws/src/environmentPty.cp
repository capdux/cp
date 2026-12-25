// Source: Absorbed from _ref/opencode/packages/core/src/{environment,persistent-pty,instance,workspace} @ f31f18c8 | Synced: 2026-12-26
// CP-Adaptation: 100% Pure Safe Strict-RAII CP using cap:col (OwnedBytes, ManagedVec, ManagedStringMap, ManagedMap) for Capdux Container multi-tenant Dux runtime
// Upstream-Candidate: yes -> @cap/opencode-environment-pty
// 100% Pure Safe CP (Strict-RAII compliant, zero manual heap allocations).

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap, ManagedAutoMap } from "cap:col/raiiContainers";

// ============================================================================
// 1. Errors, Constants & Shared Helpers
// ============================================================================

pub err EnvPtyError {
    OutOfMemory, InvalidArgument, NotFound, WrongKind, Failed,
    TransientLinkFailure, NotAbsolute, WindowsShareNotAllowed, MachineNotFound,
    DuplicateId, InvalidCwd, Unavailable, ProtocolMismatch, RegistrationMismatch,
    HandoffExpired, FrameTooLarge, TruncatedFrame, ProviderNotFound,
    ProviderError, InvalidState,
}

pub const LOCAL_ENV_ID: []const u8 = "local";
pub const PTY_PROTOCOL_VERSION: u32 = 9;
pub const PTY_MAX_FRAME_BYTES: usize = 8 * 1024 * 1024;
pub const PTY_ID_PREFIX: []const u8 = "pty_persistent_";
pub const EXEC_NOT_FOUND: i32 = 44;
pub const EXEC_WRONG_KIND: i32 = 45;
pub const EXEC_FAILED: i32 = 46;
pub const EXEC_MAX_DATA_BYTES: usize = 64 * 1024 * 1024;
pub const EXEC_MAX_ERROR_BYTES: usize = 64 * 1024;
pub const REMOTE_CHUNK_BYTES: usize = 4 * 1024 * 1024;
pub const FIRST_CHUNK_BYTES: usize = 256 * 1024;
pub const READS_AHEAD: usize = 3;

const MAX_SHORT_BUF: usize = 128;
const MAX_PATH_BUF: usize = 512;

fn copyFixed(dst: []u8, src: []const u8): usize {
    const n = if (src.len < dst.len) src.len else dst.len;
    if (n > 0) @memcpy(dst[0..n], src[0..n]);
    return n;
}

fn freeOwnedBytesVec(vec: *ManagedVec<OwnedBytes>) {
    let i: usize = 0;
    while (i < vec.length()) : (i += 1) {
        let p = vec.atMut(i).?;
        p.deinit();
    }
    vec.deinit();
}

fn isAsciiAlpha(c: u8): bool { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
fn isAsciiLower(c: u8): bool { return c >= 'a' && c <= 'z'; }
fn isAsciiDigit(c: u8): bool { return c >= '0' && c <= '9'; }

fn isWorkspaceId(name: []const u8): bool {
    if (!std.mem.startsWith(u8, name, "wrk_") || name.len <= 4) return false;
    let i: usize = 4;
    while (i < name.len) : (i += 1) {
        const c = name[i];
        if (!isAsciiAlpha(c) && !isAsciiDigit(c) && c != '_' && c != '-') return false;
    }
    return true;
}

fn isMachineName(name: []const u8): bool {
    if (name.len < 2 || name.len > 63) return false;
    if (std.mem.eql(u8, name, LOCAL_ENV_ID) || isWorkspaceId(name)) return false;
    if (!isAsciiLower(name[0]) && !isAsciiDigit(name[0])) return false;
    let i: usize = 1;
    while (i < name.len) : (i += 1) {
        const c = name[i];
        if (!isAsciiLower(c) && !isAsciiDigit(c) && c != '-' && c != '_' && c != '.') return false;
    }
    return true;
}

pub fn isReservedEnvPrefix(name: []const u8): bool {
    return std.mem.eql(u8, name, LOCAL_ENV_ID) || isWorkspaceId(name);
}

pub fn isEnvironmentPrefix(name: []const u8): bool {
    return isReservedEnvPrefix(name) || isMachineName(name);
}

fn isMachineLikePrefix(name: []const u8): bool {
    if (name.len < 2 || name.len > 63 || !isAsciiAlpha(name[0])) return false;
    let i: usize = 1;
    while (i < name.len) : (i += 1) {
        const c = name[i];
        if (!isAsciiAlpha(c) && !isAsciiDigit(c) && c != '.' && c != '_' && c != '-') return false;
    }
    return true;
}

fn isWindowsDriveRoot(s: []const u8): bool {
    return s.len >= 3 && isAsciiAlpha(s[0]) && s[1] == ':' && (s[2] == '\\' || s[2] == '/');
}

fn isBareWindowsDrive(s: []const u8): bool {
    return s.len >= 2 && isAsciiAlpha(s[0]) && s[1] == ':' && (s.len == 2 || (s[2] != '\\' && s[2] != '/'));
}

fn isWindowsUncOrDevice(s: []const u8): bool {
    return s.len >= 2 && ((s[0] == '\\' && s[1] == '\\') || (s[0] == '/' && s[1] == '/'));
}

fn isRootedRest(rest: []const u8): bool {
    if (rest.len == 0) return false;
    if (rest[0] == '/') return rest.len == 1 || rest[1] != '/';
    return rest[0] == '~' || rest[0] == '\\' || isWindowsDriveRoot(rest);
}

fn isRootedForEnv(env_id: []const u8, rest: []const u8, host_windows: bool): bool {
    if (rest.len == 0) return false;
    if (rest[0] == '/' || rest[0] == '~') return true;
    if (isMachineName(env_id) && (rest[0] == '\\' || isWindowsDriveRoot(rest))) return true;
    if (std.mem.eql(u8, env_id, LOCAL_ENV_ID) && host_windows) {
        if (isWindowsDriveRoot(rest) || (rest.len >= 2 && rest[0] == '\\' && rest[1] == '\\')) return true;
    }
    return false;
}

fn normalizePosix(alloc: std.mem.Allocator, raw: []const u8): OwnedBytes ! EnvPtyError {
    const is_abs = raw.len > 0 && raw[0] == '/';
    let segs = ManagedVec<OwnedBytes>.init(alloc);
    defer freeOwnedBytesVec(*segs);

    let i: usize = 0;
    while (i < raw.len) {
        while (i < raw.len && raw[i] == '/') : (i += 1) {}
        const start = i;
        while (i < raw.len && raw[i] != '/') : (i += 1) {}
        if (i == start) break;
        const part = raw[start..i];
        if (std.mem.eql(u8, part, ".")) continue;
        if (std.mem.eql(u8, part, "..")) {
            if (segs.length() > 0 && !std.mem.eql(u8, segs.atMut(segs.length() - 1).?.asSlice(), "..")) {
                let popped = segs.pop().?;
                popped.deinit();
                continue;
            }
            if (!is_abs) {
                let owned_dot = OwnedBytes.fromSlice(alloc, "..") catch return EnvPtyError.OutOfMemory;
                segs.push(move owned_dot) catch return EnvPtyError.OutOfMemory;
            }
            continue;
        }
        let owned = OwnedBytes.fromSlice(alloc, part) catch return EnvPtyError.OutOfMemory;
        segs.push(move owned) catch return EnvPtyError.OutOfMemory;
    }

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    if (is_abs) out.appendByte('/') catch return EnvPtyError.OutOfMemory;
    let j: usize = 0;
    while (j < segs.length()) : (j += 1) {
        if (j > 0) out.appendByte('/') catch return EnvPtyError.OutOfMemory;
        out.appendSlice(segs.atMut(j).?.asSlice()) catch return EnvPtyError.OutOfMemory;
    }
    if (out.asSlice().len == 0) out.appendSlice(if (is_abs) "/" else ".") catch return EnvPtyError.OutOfMemory;
    return out;
}

fn posixDirname(p: []const u8): []const u8 {
    if (p.len == 0) return ".";
    if (std.mem.eql(u8, p, "/")) return "/";
    let end = p.len;
    while (end > 1 && p[end - 1] == '/') : (end -= 1) {}
    let idx = end;
    while (idx > 0) : (idx -= 1) {
        if (p[idx - 1] == '/') return if (idx - 1 == 0) "/" else p[0 .. idx - 1];
    }
    return ".";
}

fn posixBasename(p: []const u8): []const u8 {
    if (p.len == 0 || std.mem.eql(u8, p, "/")) return "";
    let end = p.len;
    while (end > 1 && p[end - 1] == '/') : (end -= 1) {}
    let idx = end;
    while (idx > 0) : (idx -= 1) {
        if (p[idx - 1] == '/') return p[idx..end];
    }
    return p[0..end];
}

fn posixJoinNorm(alloc: std.mem.Allocator, base: []const u8, child: []const u8): OwnedBytes ! EnvPtyError {
    if (child.len > 0 && child[0] == '/') return normalizePosix(alloc, child);
    let combined = OwnedBytes.init(alloc);
    defer combined.deinit();
    combined.appendSlice(base) catch return EnvPtyError.OutOfMemory;
    if (base.len == 0 || base[base.len - 1] != '/') combined.appendByte('/') catch return EnvPtyError.OutOfMemory;
    combined.appendSlice(child) catch return EnvPtyError.OutOfMemory;
    return normalizePosix(alloc, combined.asSlice());
}

// ============================================================================
// 2. EnvironmentPath (absorbed from environment/path.ts)
// ============================================================================

pub enum PathPlatform { Posix, Windows }

pub struct ParsedEnvPath {
    pub env_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF],
    pub env_len: usize = 0,
    pub path_buf: [MAX_PATH_BUF]u8 = [0; MAX_PATH_BUF],
    pub path_len: usize = 0,

    pub fn envSlice(): []const u8 { return _.env_buf[0.._.env_len]; }
    pub fn pathSlice(): []const u8 { return _.path_buf[0.._.path_len]; }
}

/// Parses `local:/a`, `gpu:/work/a`, `gpu:~/a`, `win:C:\a`, or `wrk_...:/workspace`.
pub fn parseEnvPath(text: []const u8, host_windows: bool): ParsedEnvPath? {
    const colon = std.mem.indexOfScalar(u8, text, ':') orelse return null;
    if (colon <= 1) return null;
    const prefix = text[0..colon];
    const rest = text[colon + 1 ..];
    if (std.mem.startsWith(u8, rest, "//") || !isEnvironmentPrefix(prefix)) return null;
    if (!isRootedForEnv(prefix, rest, host_windows)) return null;
    let out = ParsedEnvPath {};
    out.env_len = copyFixed(out.env_buf[0..], prefix);
    out.path_len = copyFixed(out.path_buf[0..], rest);
    return out;
}

/// Reads user-typed text: returns parsed environment path, null for plain path,
/// NotAbsolute for non-rooted known env, or MachineNotFound for typos like `GPU:/work/x`.
pub fn typedEnvPath(text: []const u8, has_env: bool, host_windows: bool): ParsedEnvPath? ! EnvPtyError {
    const colon = std.mem.indexOfScalar(u8, text, ':') orelse return null;
    if (colon <= 1) return null;
    const prefix = text[0..colon];
    const rest = text[colon + 1 ..];
    if (std.mem.startsWith(u8, rest, "//")) return null;
    if (isEnvironmentPrefix(prefix)) {
        if (isRootedForEnv(prefix, rest, host_windows)) {
            let out = ParsedEnvPath {};
            out.env_len = copyFixed(out.env_buf[0..], prefix);
            out.path_len = copyFixed(out.path_buf[0..], rest);
            return out;
        }
        if (has_env) return EnvPtyError.NotAbsolute;
        return null;
    }
    if (isMachineLikePrefix(prefix) && isRootedRest(rest)) return EnvPtyError.MachineNotFound;
    return null;
}

pub fn formatEnvPath(alloc: std.mem.Allocator, env_id: []const u8, path_val: []const u8): OwnedBytes ! EnvPtyError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.appendSlice(env_id) catch return EnvPtyError.OutOfMemory;
    out.appendByte(':') catch return EnvPtyError.OutOfMemory;
    out.appendSlice(path_val) catch return EnvPtyError.OutOfMemory;
    return out;
}

/// Formats an addressable resource: Windows drive paths use `/`; UNC shares preserve `\`.
pub fn formatEnvResource(alloc: std.mem.Allocator, env_id: []const u8, value: []const u8, platform: PathPlatform): OwnedBytes ! EnvPtyError {
    if (platform == PathPlatform.Posix) return formatEnvPath(alloc, env_id, value);
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.appendSlice(env_id) catch return EnvPtyError.OutOfMemory;
    out.appendByte(':') catch return EnvPtyError.OutOfMemory;
    const is_drive = isWindowsDriveRoot(value);
    let i: usize = 0;
    while (i < value.len) : (i += 1) {
        const c = value[i];
        out.appendByte(if (is_drive && c == '\\') '/' else c) catch return EnvPtyError.OutOfMemory;
    }
    return out;
}

pub fn isHomePath(written: []const u8, platform: PathPlatform): bool {
    if (std.mem.eql(u8, written, "~") || std.mem.startsWith(u8, written, "~/")) return true;
    return platform == PathPlatform.Windows && std.mem.startsWith(u8, written, "~\\");
}

pub struct ResolvePrefixedOptions {
    pub platform: PathPlatform = PathPlatform.Posix,
    pub home: ([]const u8)? = null,
    pub origin: ([]const u8)? = null,
    pub require_absolute: bool = true,
    pub reject_windows_share: bool = false,
}

/// Expands leading `~`, validates POSIX/Windows absoluteness and UNC share policy.
pub fn resolvePrefixedPath(alloc: std.mem.Allocator, written: []const u8, opts: ResolvePrefixedOptions): OwnedBytes ! EnvPtyError {
    let expanded = OwnedBytes.init(alloc);
    defer expanded.deinit();
    if (isHomePath(written, opts.platform)) {
        if (home_dir := opts.home) {
            expanded.appendSlice(home_dir) catch return EnvPtyError.OutOfMemory;
            if (written.len > 1) {
                const suffix = written[1..];
                const trim_slash = home_dir.len > 0 && (home_dir[home_dir.len - 1] == '/' || home_dir[home_dir.len - 1] == '\\');
                expanded.appendSlice(if (trim_slash) suffix[1..] else suffix) catch return EnvPtyError.OutOfMemory;
            }
        } else {
            expanded.appendSlice(written) catch return EnvPtyError.OutOfMemory;
        }
    } else {
        expanded.appendSlice(written) catch return EnvPtyError.OutOfMemory;
    }

    const rooted = expanded.asSlice();
    if (opts.reject_windows_share && opts.platform == PathPlatform.Windows && isWindowsUncOrDevice(rooted)) {
        return EnvPtyError.WindowsShareNotAllowed;
    }
    const is_abs = if (opts.platform == PathPlatform.Windows)
        (isWindowsDriveRoot(rooted) || isWindowsUncOrDevice(rooted))
    else
        (rooted.len > 0 && rooted[0] == '/');
    const bare_win_drive = opts.platform == PathPlatform.Windows && isBareWindowsDrive(rooted);
    if ((rooted.len > 0 && rooted[0] == '~') || (opts.require_absolute && !is_abs) || bare_win_drive) {
        return EnvPtyError.NotAbsolute;
    }
    if (opts.platform == PathPlatform.Posix) {
        if (origin := opts.origin) return posixJoinNorm(alloc, origin, rooted);
        return normalizePosix(alloc, rooted);
    }
    return OwnedBytes.fromSlice(alloc, rooted) catch return EnvPtyError.OutOfMemory;
}

/// Escapes a local path with `./` when it would otherwise parse as an environment path.
pub fn escapeLocalPath(alloc: std.mem.Allocator, path_val: []const u8, reserved_only: bool, host_windows: bool): OwnedBytes ! EnvPtyError {
    if (parsed := parseEnvPath(path_val, host_windows)) {
        if (reserved_only && !isReservedEnvPrefix(parsed.envSlice())) {
            return OwnedBytes.fromSlice(alloc, path_val) catch return EnvPtyError.OutOfMemory;
        }
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendSlice("./") catch return EnvPtyError.OutOfMemory;
        out.appendSlice(path_val) catch return EnvPtyError.OutOfMemory;
        return out;
    }
    return OwnedBytes.fromSlice(alloc, path_val) catch return EnvPtyError.OutOfMemory;
}

// ============================================================================
// 3. Environment Files, Exec-Defaults, Driver & MemoryFsDriver
// ============================================================================

pub enum FileType { File, Directory, Symlink, Other }

pub struct FileInfo {
    pub file_type: FileType = FileType.Other,
    pub size: u64 = 0,
    pub mtime_ms: i64 = 0,
}

pub struct DirEntry {
    pub name_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF],
    pub name_len: usize = 0,
    pub file_type: FileType = FileType.Other,
    pub fn nameSlice(): []const u8 { return _.name_buf[0.._.name_len]; }
}

pub struct ReadRange { pub offset: usize = 0, pub length: usize = 0 }
pub struct StreamOptions { pub offset: usize = 0, pub has_bytes_to_read: bool = false, pub bytes_to_read: usize = 0 }
pub struct ReadChunkPlan { pub offset: usize = 0, pub length: usize = 0 }

/// Progressive read-ahead planner matching OpenCode `environment/files.ts` `readAhead`.
pub fn planReadAheadChunks(alloc: std.mem.Allocator, opts: StreamOptions, in_flight_cap: usize, chunk_bytes_cap: usize): ManagedVec<ReadChunkPlan> ! EnvPtyError {
    let plan = ManagedVec<ReadChunkPlan>.init(alloc);
    errdefer plan.deinit();
    if (!opts.has_bytes_to_read || opts.bytes_to_read == 0) return plan;
    const start = opts.offset;
    const end = start + opts.bytes_to_read;

    let largest: usize = REMOTE_CHUNK_BYTES;
    while (largest > 1 && largest * READS_AHEAD > in_flight_cap) largest = largest / 2;
    const eff_cap = if (chunk_bytes_cap > 0 && chunk_bytes_cap < largest) chunk_bytes_cap else largest;
    if (eff_cap == 0) return plan;

    const first_max = if (FIRST_CHUNK_BYTES < eff_cap) FIRST_CHUNK_BYTES else eff_cap;
    const first = if (first_max < (end - start)) first_max else (end - start);
    plan.push(ReadChunkPlan { offset: start, length: first }) catch return EnvPtyError.OutOfMemory;

    let offset = start + first;
    let size = if (FIRST_CHUNK_BYTES * 2 < largest) FIRST_CHUNK_BYTES * 2 else largest;
    while (offset < end) {
        let length = if (size < eff_cap) size else eff_cap;
        if (length > end - offset) length = end - offset;
        plan.push(ReadChunkPlan { offset: offset, length: length }) catch return EnvPtyError.OutOfMemory;
        offset += length;
        size = if (size * 2 < largest) size * 2 else largest;
    }
    return plan;
}

pub fn parseExecFileType(value: []const u8): FileType {
    if (std.mem.eql(u8, value, "regular file") || std.mem.eql(u8, value, "regular empty file") || std.mem.eql(u8, value, "f")) return FileType.File;
    if (std.mem.eql(u8, value, "directory") || std.mem.eql(u8, value, "d")) return FileType.Directory;
    if (std.mem.eql(u8, value, "symbolic link") || std.mem.eql(u8, value, "l")) return FileType.Symlink;
    return FileType.Other;
}

pub fn parseExecStatInfo(raw: []const u8): FileInfo ! EnvPtyError {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    const t1 = std.mem.indexOfScalar(u8, trimmed, '\t') orelse return EnvPtyError.Failed;
    const raw_type = trimmed[0..t1];
    const rest1 = trimmed[t1 + 1 ..];
    const t2 = std.mem.indexOfScalar(u8, rest1, '\t') orelse return EnvPtyError.Failed;
    const raw_size = rest1[0..t2];
    const raw_mtime = rest1[t2 + 1 ..];
    if (raw_type.len == 0 || raw_size.len == 0 || raw_mtime.len == 0) return EnvPtyError.Failed;
    const size = std.fmt.parseInt(u64, raw_size, 10) catch return EnvPtyError.Failed;
    const mtime_sec = std.fmt.parseInt(i64, raw_mtime, 10) catch return EnvPtyError.Failed;
    return FileInfo { file_type: parseExecFileType(raw_type), size: size, mtime_ms: mtime_sec * 1000 };
}

pub fn parseExecFindList(alloc: std.mem.Allocator, raw: []const u8): ManagedVec<DirEntry> ! EnvPtyError {
    let entries = ManagedVec<DirEntry>.init(alloc);
    errdefer entries.deinit();
    let pos: usize = 0;
    while (pos < raw.len) {
        const nul1 = std.mem.indexOfScalarPos(u8, raw, pos, 0) orelse return EnvPtyError.Failed;
        const next_pos = nul1 + 1;
        if (next_pos >= raw.len) return EnvPtyError.Failed;
        const nul2 = std.mem.indexOfScalarPos(u8, raw, next_pos, 0) orelse return EnvPtyError.Failed;
        let entry = DirEntry { file_type: parseExecFileType(raw[pos..nul1]) };
        entry.name_len = copyFixed(entry.name_buf[0..], raw[next_pos..nul2]);
        entries.push(entry) catch return EnvPtyError.OutOfMemory;
        pos = nul2 + 1;
    }
    return entries;
}

pub fn validateSpawnToFileCommand(command: []const u8): void ! EnvPtyError {
    if (command.len == 0 || command[0] == '-') return EnvPtyError.InvalidArgument;
}

pub enum FailureTag { None, EnvFailed, LinkClosed, WorkspaceDriverError }

pub fn isTransientLinkFailure(tag: FailureTag, transient: bool, nested_tag: FailureTag, nested_transient: bool): bool {
    if (tag == FailureTag.EnvFailed) return transient;
    if (tag == FailureTag.LinkClosed) return true;
    if (tag == FailureTag.WorkspaceDriverError) {
        if (nested_tag == FailureTag.EnvFailed) return nested_transient;
        if (nested_tag == FailureTag.LinkClosed) return true;
    }
    return false;
}

struct MemoryNode {
    pub file_type: FileType = FileType.File,
    pub bytes: OwnedBytes,
    pub target: OwnedBytes,
    pub mtime_ms: i64 = 0,

    pub static fn initFile(alloc: std.mem.Allocator, data: []const u8, now_ms: i64): MemoryNode ! EnvPtyError {
        let b = OwnedBytes.fromSlice(alloc, data) catch return EnvPtyError.OutOfMemory;
        return MemoryNode { file_type: FileType.File, bytes: move b, target: OwnedBytes.init(alloc), mtime_ms: now_ms };
    }
    pub static fn initDir(alloc: std.mem.Allocator, now_ms: i64): MemoryNode {
        return MemoryNode { file_type: FileType.Directory, bytes: OwnedBytes.init(alloc), target: OwnedBytes.init(alloc), mtime_ms: now_ms };
    }
    pub static fn initSymlink(alloc: std.mem.Allocator, link_target: []const u8, now_ms: i64): MemoryNode ! EnvPtyError {
        let t = OwnedBytes.fromSlice(alloc, link_target) catch return EnvPtyError.OutOfMemory;
        return MemoryNode { file_type: FileType.Symlink, bytes: OwnedBytes.init(alloc), target: move t, mtime_ms: now_ms };
    }
    pub fn deinit(*_) { _.bytes.deinit(); _.target.deinit(); }
    pub fn info(): FileInfo {
        const sz: u64 = if (_.file_type == FileType.File) _.bytes.asSlice().len else if (_.file_type == FileType.Symlink) _.target.asSlice().len else 0;
        return FileInfo { file_type: _.file_type, size: sz, mtime_ms: _.mtime_ms };
    }
}

/// Pure in-memory POSIX filesystem driver with lstat/follow-symlink semantics & cycle detection.
pub struct MemoryFsDriver {
    alloc: std.mem.Allocator,
    nodes: ManagedStringMap<MemoryNode>,
    clock_ms: i64 = 1700000000000,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): MemoryFsDriver ! EnvPtyError {
        let drv = MemoryFsDriver { alloc: alloc, nodes: ManagedStringMap<MemoryNode>.init(alloc), active: true };
        errdefer drv.deinit();
        let root = MemoryNode.initDir(alloc, drv.clock_ms);
        drv.nodes.put("/", move root) catch return EnvPtyError.OutOfMemory;
        return drv;
    }

    ~init() {
        if (_.active) {
            const slots = _.nodes.slotCount();
            let i: usize = 0;
            while (i < slots) : (i += 1) {
                if (_.nodes.isOccupied(i)) {
                    let n = _.nodes.valuePtrAt(i);
                    n.deinit();
                }
            }
            _.nodes.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn setClock(*_, now_ms: i64) { _.clock_ms = now_ms; }

    fn normalizeKey(*_, raw: []const u8): OwnedBytes ! EnvPtyError {
        return posixJoinNorm(_.alloc, "/", raw);
    }

    fn resolveKey(*_, raw: []const u8, follow_final: bool, depth: usize): OwnedBytes? ! EnvPtyError {
        if (depth > 16) return null;
        let normalized = try _.normalizeKey(raw);
        defer normalized.deinit();
        const norm_s = normalized.asSlice();
        if (std.mem.eql(u8, norm_s, "/")) return OwnedBytes.fromSlice(_.alloc, "/") catch return EnvPtyError.OutOfMemory;

        let current = OwnedBytes.fromSlice(_.alloc, "/") catch return EnvPtyError.OutOfMemory;
        defer current.deinit();
        let pos: usize = 1;
        while (pos < norm_s.len) {
            const slash = std.mem.indexOfScalarPos(u8, norm_s, pos, '/');
            const part_end = slash orelse norm_s.len;
            const is_last = slash == null;
            let candidate = try posixJoinNorm(_.alloc, current.asSlice(), norm_s[pos..part_end]);
            defer candidate.deinit();

            if (node := _.nodes.getPtr(candidate.asSlice())) {
                if (node.file_type == FileType.Symlink && (follow_final || !is_last)) {
                    let resolved_target = try posixJoinNorm(_.alloc, posixDirname(candidate.asSlice()), node.target.asSlice());
                    defer resolved_target.deinit();
                    if (!is_last) {
                        let rest_joined = try posixJoinNorm(_.alloc, resolved_target.asSlice(), norm_s[part_end + 1 ..]);
                        defer rest_joined.deinit();
                        return _.resolveKey(rest_joined.asSlice(), follow_final, depth + 1);
                    }
                    return _.resolveKey(resolved_target.asSlice(), follow_final, depth + 1);
                }
            }
            current.clear();
            current.appendSlice(candidate.asSlice()) catch return EnvPtyError.OutOfMemory;
            if (s := slash) { pos = s + 1; } else { pos = norm_s.len; }
        }
        return OwnedBytes.fromSlice(_.alloc, current.asSlice()) catch return EnvPtyError.OutOfMemory;
    }

    fn resolveOrNorm(*_, raw: []const u8, follow_final: bool): OwnedBytes ! EnvPtyError {
        let resolved_opt = try _.resolveKey(raw, follow_final, 0);
        if (resolved_opt != null) {
            return OwnedBytes.fromSlice(_.alloc, resolved_opt.?.asSlice()) catch return EnvPtyError.OutOfMemory;
        }
        return _.normalizeKey(raw);
    }

    fn requireParent(*_, normalized_path: []const u8): void ! EnvPtyError {
        const parent_path = posixDirname(normalized_path);
        let key_owned = try _.resolveOrNorm(parent_path, true);
        defer key_owned.deinit();
        const parent = _.nodes.getPtr(key_owned.asSlice()) orelse return EnvPtyError.Failed;
        if (parent.file_type != FileType.Directory) return EnvPtyError.Failed;
    }

    pub fn mkdir(*_, path_val: []const u8): void ! EnvPtyError {
        let target_owned = try _.resolveOrNorm(path_val, false);
        defer target_owned.deinit();
        const target = target_owned.asSlice();
        if (existing := _.nodes.getPtr(target)) {
            if (existing.file_type == FileType.Directory) return;
            return EnvPtyError.Failed;
        }
        const parent = posixDirname(target);
        if (!std.mem.eql(u8, parent, target)) try _.mkdir(parent);
        let dir_node = MemoryNode.initDir(_.alloc, _.clock_ms);
        _.nodes.put(target, move dir_node) catch return EnvPtyError.OutOfMemory;
    }

    pub fn stat(*_, path_val: []const u8): FileInfo ! EnvPtyError {
        let target = try _.resolveOrNorm(path_val, false);
        defer target.deinit();
        const node = _.nodes.getPtr(target.asSlice()) orelse return EnvPtyError.NotFound;
        return node.info();
    }

    pub fn typeFollowing(*_, path_val: []const u8): FileType ! EnvPtyError {
        let resolved_opt = try _.resolveKey(path_val, true, 0);
        if (resolved_opt == null) return EnvPtyError.NotFound;
        const node = _.nodes.getPtr(resolved_opt.?.asSlice()) orelse return EnvPtyError.NotFound;
        return node.file_type;
    }

    pub fn exists(*_, path_val: []const u8): bool {
        const res = _.typeFollowing(path_val) catch return false;
        * = res;
        return true;
    }

    pub fn write(*_, path_val: []const u8, data: []const u8): void ! EnvPtyError {
        let norm = try _.normalizeKey(path_val);
        defer norm.deinit();
        try _.mkdir(posixDirname(norm.asSlice()));
        let resolved_opt = try _.resolveKey(path_val, true, 0);
        if (resolved_opt == null) return EnvPtyError.Failed;
        const target_slice = resolved_opt.?.asSlice();
        if (existing := _.nodes.getPtr(target_slice)) {
            if (existing.file_type == FileType.Directory) return EnvPtyError.Failed;
            existing.deinit();
        } else {
            try _.requireParent(target_slice);
        }
        let fnode = try MemoryNode.initFile(_.alloc, data, _.clock_ms);
        _.nodes.put(target_slice, move fnode) catch return EnvPtyError.OutOfMemory;
    }

    pub fn append(*_, path_val: []const u8, data: []const u8): void ! EnvPtyError {
        let target_owned = try _.resolveOrNorm(path_val, true);
        defer target_owned.deinit();
        const target = target_owned.asSlice();
        if (existing := _.nodes.getPtr(target)) {
            if (existing.file_type != FileType.File) return EnvPtyError.Failed;
            existing.bytes.appendSlice(data) catch return EnvPtyError.OutOfMemory;
            existing.mtime_ms = _.clock_ms;
            return;
        }
        try _.requireParent(target);
        let fnode = try MemoryNode.initFile(_.alloc, data, _.clock_ms);
        _.nodes.put(target, move fnode) catch return EnvPtyError.OutOfMemory;
    }

    pub fn read(*_, path_val: []const u8, range: ReadRange?): OwnedBytes ! EnvPtyError {
        let resolved_opt = try _.resolveKey(path_val, true, 0);
        if (resolved_opt == null) return EnvPtyError.NotFound;
        const node = _.nodes.getPtr(resolved_opt.?.asSlice()) orelse return EnvPtyError.NotFound;
        if (node.file_type != FileType.File) return EnvPtyError.WrongKind;
        const full = node.bytes.asSlice();
        if (rng := range) {
            if (rng.offset >= full.len || rng.length == 0) return OwnedBytes.init(_.alloc);
            const end = if (rng.offset + rng.length < full.len) rng.offset + rng.length else full.len;
            return OwnedBytes.fromSlice(_.alloc, full[rng.offset..end]) catch return EnvPtyError.OutOfMemory;
        }
        return OwnedBytes.fromSlice(_.alloc, full) catch return EnvPtyError.OutOfMemory;
    }

    pub fn symlink(*_, link_target: []const u8, link_path: []const u8): void ! EnvPtyError {
        let norm = try _.normalizeKey(link_path);
        defer norm.deinit();
        try _.requireParent(norm.asSlice());
        if (prev := _.nodes.getPtr(norm.asSlice())) prev.deinit();
        let snode = try MemoryNode.initSymlink(_.alloc, link_target, _.clock_ms);
        _.nodes.put(norm.asSlice(), move snode) catch return EnvPtyError.OutOfMemory;
    }

    pub fn list(*_, path_val: []const u8): ManagedVec<DirEntry> ! EnvPtyError {
        let target_owned = try _.resolveOrNorm(path_val, true);
        defer target_owned.deinit();
        const target = target_owned.asSlice();
        const node = _.nodes.getPtr(target) orelse return EnvPtyError.NotFound;
        if (node.file_type != FileType.Directory) return EnvPtyError.WrongKind;

        let entries = ManagedVec<DirEntry>.init(_.alloc);
        errdefer entries.deinit();
        const slots = _.nodes.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (!_.nodes.isOccupied(i)) continue;
            const k = _.nodes.keyAt(i);
            if (std.mem.eql(u8, k, target) || !std.mem.eql(u8, posixDirname(k), target)) continue;
            let entry = DirEntry { file_type: _.nodes.valuePtrAt(i).file_type };
            entry.name_len = copyFixed(entry.name_buf[0..], posixBasename(k));
            entries.push(entry) catch return EnvPtyError.OutOfMemory;
        }
        return entries;
    }

    pub fn remove(*_, path_val: []const u8): void ! EnvPtyError {
        let target_owned = try _.resolveOrNorm(path_val, false);
        defer target_owned.deinit();
        const target = target_owned.asSlice();
        let keys_to_del = ManagedVec<OwnedBytes>.init(_.alloc);
        defer freeOwnedBytesVec(*keys_to_del);

        const is_root = std.mem.eql(u8, target, "/");
        const slots = _.nodes.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (!_.nodes.isOccupied(i)) continue;
            const k = _.nodes.keyAt(i);
            const match_del = if (is_root)
                !std.mem.eql(u8, k, "/")
            else
                (std.mem.eql(u8, k, target) || (k.len > target.len && std.mem.startsWith(u8, k, target) && k[target.len] == '/'));
            if (match_del) {
                let owned_k = OwnedBytes.fromSlice(_.alloc, k) catch return EnvPtyError.OutOfMemory;
                keys_to_del.push(move owned_k) catch return EnvPtyError.OutOfMemory;
            }
        }
        let j: usize = 0;
        while (j < keys_to_del.length()) : (j += 1) {
            const dk = keys_to_del.atMut(j).?.asSlice();
            if (n := _.nodes.getPtr(dk)) n.deinit();
            * = _.nodes.remove(dk);
        }
    }

    pub fn movePath(*_, from_path: []const u8, to_path: []const u8): void ! EnvPtyError {
        let src_owned = try _.resolveOrNorm(from_path, false);
        defer src_owned.deinit();
        const source = src_owned.asSlice();
        const src_node = _.nodes.getPtr(source) orelse return EnvPtyError.NotFound;
        if (std.mem.eql(u8, source, "/")) return EnvPtyError.Failed;
        const src_is_dir = src_node.file_type == FileType.Directory;

        let req_owned = try _.resolveOrNorm(to_path, false);
        defer req_owned.deinit();
        const requested = req_owned.asSlice();

        let dest_owned = if (req_node := _.nodes.getPtr(requested)) (
            if (req_node.file_type == FileType.Directory)
                try posixJoinNorm(_.alloc, requested, posixBasename(source))
            else
                OwnedBytes.fromSlice(_.alloc, requested) catch return EnvPtyError.OutOfMemory
        ) else OwnedBytes.fromSlice(_.alloc, requested) catch return EnvPtyError.OutOfMemory;
        defer dest_owned.deinit();
        const dest = dest_owned.asSlice();

        if (src_is_dir && dest.len > source.len && std.mem.startsWith(u8, dest, source) && dest[source.len] == '/') return EnvPtyError.Failed;
        if (existing := _.nodes.getPtr(dest)) {
            if (src_is_dir && existing.file_type != FileType.Directory) return EnvPtyError.Failed;
        }
        try _.requireParent(dest);

        let src_keys = ManagedVec<OwnedBytes>.init(_.alloc);
        defer freeOwnedBytesVec(*src_keys);
        const slots = _.nodes.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (!_.nodes.isOccupied(i)) continue;
            const k = _.nodes.keyAt(i);
            if (std.mem.eql(u8, k, source) || (k.len > source.len && std.mem.startsWith(u8, k, source) && k[source.len] == '/')) {
                let owned_k = OwnedBytes.fromSlice(_.alloc, k) catch return EnvPtyError.OutOfMemory;
                src_keys.push(move owned_k) catch return EnvPtyError.OutOfMemory;
            }
        }

        let m: usize = 0;
        while (m < src_keys.length()) : (m += 1) {
            const old_k = src_keys.atMut(m).?.asSlice();
            let new_k = OwnedBytes.init(_.alloc);
            defer new_k.deinit();
            new_k.appendSlice(dest) catch return EnvPtyError.OutOfMemory;
            new_k.appendSlice(old_k[source.len..]) catch return EnvPtyError.OutOfMemory;

            const old_node = _.nodes.getPtr(old_k) orelse continue;
            let cloned = if (old_node.file_type == FileType.File)
                try MemoryNode.initFile(_.alloc, old_node.bytes.asSlice(), old_node.mtime_ms)
            else if (old_node.file_type == FileType.Symlink)
                try MemoryNode.initSymlink(_.alloc, old_node.target.asSlice(), old_node.mtime_ms)
            else
                MemoryNode.initDir(_.alloc, old_node.mtime_ms);

            if (prev := _.nodes.getPtr(new_k.asSlice())) prev.deinit();
            _.nodes.put(new_k.asSlice(), move cloned) catch return EnvPtyError.OutOfMemory;
            let orig = _.nodes.getPtr(old_k).?;
            orig.deinit();
            * = _.nodes.remove(old_k);
        }
    }
}

// ============================================================================
// 4. Environment Descriptor, Host & Working Directory Resolver
// ============================================================================

pub enum EnvironmentKind { Local, Bare, Workspace, Machine, Unavailable }

pub struct EnvironmentDescriptor {
    pub id_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF],
    pub id_len: usize = 0,
    pub kind: EnvironmentKind = EnvironmentKind.Bare,
    pub local: bool = false,
    pub available: bool = false,
    pub platform: PathPlatform = PathPlatform.Posix,
    pub case_insensitive: bool = false,
    pub shell_buf: [64]u8 = [0; 64],
    pub shell_len: usize = 0,
    pub home_buf: [MAX_PATH_BUF]u8 = [0; MAX_PATH_BUF],
    pub home_len: usize = 0,
    pub rg_buf: [64]u8 = [0; 64],
    pub rg_len: usize = 0,

    pub fn idSlice(): []const u8 { return _.id_buf[0.._.id_len]; }
    pub fn shellSlice(): []const u8 { return _.shell_buf[0.._.shell_len]; }
    pub fn homeSlice(): []const u8 { return _.home_buf[0.._.home_len]; }
    pub fn rgSlice(): []const u8 { return _.rg_buf[0.._.rg_len]; }

    pub static fn makeLocal(home_dir: []const u8, case_insensitive: bool, is_windows: bool): EnvironmentDescriptor {
        let desc = EnvironmentDescriptor {
            kind: EnvironmentKind.Local, local: true, available: true,
            platform: if (is_windows) PathPlatform.Windows else PathPlatform.Posix,
            case_insensitive: case_insensitive,
        };
        desc.id_len = copyFixed(desc.id_buf[0..], LOCAL_ENV_ID);
        desc.home_len = copyFixed(desc.home_buf[0..], home_dir);
        desc.rg_len = copyFixed(desc.rg_buf[0..], "rg");
        return desc;
    }

    pub static fn makeBare(): EnvironmentDescriptor {
        let desc = EnvironmentDescriptor { kind: EnvironmentKind.Bare, local: false, available: false };
        desc.id_len = copyFixed(desc.id_buf[0..], LOCAL_ENV_ID);
        return desc;
    }

    pub static fn makeWorkspace(workspace_id: []const u8, shell_opt: []const u8): EnvironmentDescriptor {
        let desc = EnvironmentDescriptor { kind: EnvironmentKind.Workspace, local: false, available: true };
        desc.id_len = copyFixed(desc.id_buf[0..], workspace_id);
        desc.shell_len = copyFixed(desc.shell_buf[0..], if (shell_opt.len > 0) shell_opt else "sh");
        desc.rg_len = copyFixed(desc.rg_buf[0..], "rg");
        return desc;
    }

    pub static fn makeUnavailable(env_id: []const u8): EnvironmentDescriptor {
        let desc = EnvironmentDescriptor { kind: EnvironmentKind.Unavailable, local: false, available: false };
        desc.id_len = copyFixed(desc.id_buf[0..], env_id);
        desc.shell_len = copyFixed(desc.shell_buf[0..], "sh");
        return desc;
    }
}

pub fn resolveWorkingDirectory(session_cwd: ([]const u8)?, location_dir: []const u8): []const u8 {
    if (cwd := session_cwd) { if (cwd.len > 0) return cwd; }
    return location_dir;
}

// ============================================================================
// 5. Persistent PTY Daemon Wire Codec & Service
// ============================================================================

pub fn formatPersistentPtyId(id: u64, out_buf: []u8): []const u8 {
    return std.fmt.bufPrint(out_buf, "{s}{d}", .{ PTY_ID_PREFIX, id }) catch "";
}

pub fn parsePersistentPtyId(value: []const u8): u64? {
    if (!std.mem.startsWith(u8, value, PTY_ID_PREFIX)) return null;
    const digits = value[PTY_ID_PREFIX.len..];
    if (digits.len == 0) return null;
    const parsed = std.fmt.parseInt(u64, digits, 10) catch return null;
    return if (parsed >= 1) parsed else null;
}

pub fn encodeDaemonFrame(alloc: std.mem.Allocator, payload: []const u8): OwnedBytes ! EnvPtyError {
    if (payload.len > PTY_MAX_FRAME_BYTES) return EnvPtyError.FrameTooLarge;
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let hdr: [4]u8 = [0; 4];
    std.mem.writeInt(u32, hdr[0..4], @intCast(payload.len), .big);
    out.appendSlice(hdr[0..4]) catch return EnvPtyError.OutOfMemory;
    out.appendSlice(payload) catch return EnvPtyError.OutOfMemory;
    return out;
}

pub struct DaemonFrameDecoder {
    alloc: std.mem.Allocator,
    pending: OwnedBytes,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): DaemonFrameDecoder {
        return DaemonFrameDecoder { alloc: alloc, pending: OwnedBytes.init(alloc), active: true };
    }
    ~init() { if (_.active) { _.pending.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }

    pub fn feed(*_, chunk: []const u8): void ! EnvPtyError {
        _.pending.appendSlice(chunk) catch return EnvPtyError.OutOfMemory;
    }

    pub fn nextFrame(*_): OwnedBytes? ! EnvPtyError {
        const buf = _.pending.asSlice();
        if (buf.len < 4) return null;
        const frame_len: usize = @intCast(std.mem.readInt(u32, buf[0..4], .big));
        if (frame_len > PTY_MAX_FRAME_BYTES) return EnvPtyError.FrameTooLarge;
        if (buf.len < frame_len + 4) return null;
        let frame = OwnedBytes.fromSlice(_.alloc, buf[4 .. 4 + frame_len]) catch return EnvPtyError.OutOfMemory;
        errdefer frame.deinit();
        const rem_start = 4 + frame_len;
        let next_pending = OwnedBytes.fromSlice(_.alloc, buf[rem_start..]) catch return EnvPtyError.OutOfMemory;
        _.pending.deinit();
        _.pending = move next_pending;
        return frame;
    }

    pub fn checkEof(): void ! EnvPtyError {
        if (_.pending.asSlice().len != 0) return EnvPtyError.TruncatedFrame;
    }
}

pub struct BinaryOutputFrame {
    pub start: u64 = 0,
    pub end: u64 = 0,
    pub data: OwnedBytes,
    pub fn deinit(*_) { _.data.deinit(); }
}

pub fn encodeBinaryOutputFrame(alloc: std.mem.Allocator, start: u64, end: u64, data: []const u8): OwnedBytes ! EnvPtyError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let hdr: [17]u8 = [0; 17];
    hdr[0] = 0;
    std.mem.writeInt(u64, hdr[1..9], start, .big);
    std.mem.writeInt(u64, hdr[9..17], end, .big);
    out.appendSlice(hdr[0..17]) catch return EnvPtyError.OutOfMemory;
    out.appendSlice(data) catch return EnvPtyError.OutOfMemory;
    return out;
}

pub fn decodeBinaryOutputFrame(alloc: std.mem.Allocator, frame: []const u8): BinaryOutputFrame ! EnvPtyError {
    if (frame.len < 17 || frame[0] != 0) return EnvPtyError.ProtocolMismatch;
    let data = OwnedBytes.fromSlice(alloc, frame[17..]) catch return EnvPtyError.OutOfMemory;
    return BinaryOutputFrame {
        start: std.mem.readInt(u64, frame[1..9], .big),
        end: std.mem.readInt(u64, frame[9..17], .big),
        data: move data,
    };
}

pub enum ProcessMode { Pty, Pipe }
pub enum ProcessLifecycleStatus { Running, Exited, Failed }
pub enum PtyRole { Controller, Observer }
pub enum ProcessSignal { SigTerm, SigInt, SigKill }
pub enum DaemonErrorKind { Connect, Response, Registration, Protocol, Spawn, Request }

pub fn isRetryablePipeError(kind: DaemonErrorKind): bool {
    return kind != DaemonErrorKind.Request && kind != DaemonErrorKind.Response;
}

pub struct PtyHandoffTicket {
    pub directory_buf: [MAX_PATH_BUF]u8 = [0; MAX_PATH_BUF],
    pub directory_len: usize = 0,
    pub instance_id_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF],
    pub instance_id_len: usize = 0,
    pub ticket_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF],
    pub ticket_len: usize = 0,
    pub expires_at: i64 = 0,
    pub fn directorySlice(): []const u8 { return _.directory_buf[0.._.directory_len]; }
    pub fn instanceIdSlice(): []const u8 { return _.instance_id_buf[0.._.instance_id_len]; }
    pub fn ticketSlice(): []const u8 { return _.ticket_buf[0.._.ticket_len]; }
}

pub struct DaemonRegistration {
    pub instance_id_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF],
    pub instance_id_len: usize = 0,
    pub pid: u32 = 0,
    pub protocol: u32 = PTY_PROTOCOL_VERSION,
    pub socket_buf: [MAX_PATH_BUF]u8 = [0; MAX_PATH_BUF],
    pub socket_len: usize = 0,
    pub fn instanceIdSlice(): []const u8 { return _.instance_id_buf[0.._.instance_id_len]; }
    pub fn socketSlice(): []const u8 { return _.socket_buf[0.._.socket_len]; }
}

pub struct PtyAttachResult {
    pub pty_id: u64 = 0,
    pub role: PtyRole = PtyRole.Observer,
    pub generation: u64 = 0,
    pub requested_offset: u64 = 0,
    pub available_offset: u64 = 0,
    pub end_offset: u64 = 0,
    pub truncated: bool = false,
}

pub struct PersistentProcessRecord {
    pub id: u64 = 0,
    pub mode: ProcessMode = ProcessMode.Pty,
    pub pid: u32 = 0,
    pub command_buf: [MAX_PATH_BUF]u8 = [0; MAX_PATH_BUF],
    pub command_len: usize = 0,
    pub cwd_buf: [MAX_PATH_BUF]u8 = [0; MAX_PATH_BUF],
    pub cwd_len: usize = 0,
    pub group_id_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF],
    pub group_id_len: usize = 0,
    pub lifecycle: ProcessLifecycleStatus = ProcessLifecycleStatus.Running,
    pub exit_code: i32? = null,
    pub signal: ProcessSignal? = null,
    pub output_head: u64 = 0,
    pub output_tail: u64 = 0,
    pub started_at: i64 = 0,
    pub exited_at: i64? = null,
    pub title_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF],
    pub title_len: usize = 0,
    pub user_title_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF],
    pub user_title_len: usize = 0,
    pub has_user_title: bool = false,
    pub cols: u16 = 80,
    pub rows: u16 = 24,
    pub controller_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF],
    pub controller_len: usize = 0,
    pub generation: u64 = 1,
    pub screen: OwnedBytes,
    pub output_path_buf: [MAX_PATH_BUF]u8 = [0; MAX_PATH_BUF],
    pub output_path_len: usize = 0,
    pub output_lines: u64 = 0,
    pub metadata_json: OwnedBytes,

    pub fn groupIdSlice(): []const u8 { return _.group_id_buf[0.._.group_id_len]; }
    pub fn controllerSlice(): []const u8 { return _.controller_buf[0.._.controller_len]; }
    pub fn deinit(*_) { _.screen.deinit(); _.metadata_json.deinit(); }
}

/// Manages persistent PTY terminals & background pipes with protocol v9 validation and handoff.
pub struct PersistentPtyService {
    alloc: std.mem.Allocator,
    runtime_root_buf: [MAX_PATH_BUF]u8 = [0; MAX_PATH_BUF],
    runtime_root_len: usize = 0,
    registration: DaemonRegistration? = null,
    handoff_expires_at: i64 = 0,
    next_id: u64 = 1,
    processes: ManagedAutoMap<u64, PersistentProcessRecord>,
    current_by_session: ManagedStringMap<u64>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, runtime_root: []const u8): PersistentPtyService {
        let svc = PersistentPtyService {
            alloc: alloc,
            processes: ManagedAutoMap<u64, PersistentProcessRecord>.init(alloc),
            current_by_session: ManagedStringMap<u64>.init(alloc),
            active: true,
        };
        svc.runtime_root_len = copyFixed(svc.runtime_root_buf[0..], runtime_root);
        return svc;
    }

    ~init() {
        if (_.active) {
            _.freeAllProcesses();
            _.processes.deinit();
            _.current_by_session.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }

    fn freeAllProcesses(*_) {
        const slots = _.processes.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (_.processes.isOccupied(i)) {
                let rec = _.processes.valuePtrAt(i);
                rec.deinit();
            }
        }
    }

    pub fn registerDaemon(*_, instance_id: []const u8, pid: u32, protocol: u32, socket_path: []const u8): void ! EnvPtyError {
        if (protocol != PTY_PROTOCOL_VERSION) return EnvPtyError.ProtocolMismatch;
        if (instance_id.len == 0 || socket_path.len == 0) return EnvPtyError.RegistrationMismatch;
        let reg = DaemonRegistration { pid: pid, protocol: protocol };
        reg.instance_id_len = copyFixed(reg.instance_id_buf[0..], instance_id);
        reg.socket_len = copyFixed(reg.socket_buf[0..], socket_path);
        _.registration = reg;
    }

    pub fn prepareHandoff(*_, ticket: []const u8, expires_at: i64): PtyHandoffTicket ! EnvPtyError {
        const reg = _.registration orelse return EnvPtyError.Unavailable;
        if (ticket.len == 0) return EnvPtyError.InvalidArgument;
        let out = PtyHandoffTicket { expires_at: expires_at };
        out.directory_len = copyFixed(out.directory_buf[0..], _.runtime_root_buf[0.._.runtime_root_len]);
        out.instance_id_len = copyFixed(out.instance_id_buf[0..], reg.instanceIdSlice());
        out.ticket_len = copyFixed(out.ticket_buf[0..], ticket);
        _.handoff_expires_at = expires_at;
        return out;
    }

    pub fn handoffPrepared(now_ms: i64): bool { return now_ms < _.handoff_expires_at; }

    pub fn adoptHandoff(*_, handoff: PtyHandoffTicket, now_ms: i64): void ! EnvPtyError {
        if (handoff.expires_at <= now_ms) return EnvPtyError.HandoffExpired;
        const reg = _.registration orelse return EnvPtyError.RegistrationMismatch;
        if (!std.mem.eql(u8, reg.instanceIdSlice(), handoff.instanceIdSlice())) return EnvPtyError.RegistrationMismatch;
        _.handoff_expires_at = handoff.expires_at;
    }

    pub fn createPty(*_, session_id: []const u8, command: []const u8, cwd: []const u8, title: []const u8, cols: u16, rows: u16, now_ms: i64): u64 ! EnvPtyError {
        if (session_id.len == 0) return EnvPtyError.InvalidArgument;
        if (cwd.len == 0 || cwd[0] != '/') return EnvPtyError.InvalidCwd;
        const id = _.next_id;
        _.next_id += 1;
        let rec = PersistentProcessRecord {
            id: id, mode: ProcessMode.Pty, pid: @intCast(10000 + id), started_at: now_ms,
            cols: if (cols > 0) cols else 80, rows: if (rows > 0) rows else 24,
            screen: OwnedBytes.init(_.alloc), metadata_json: OwnedBytes.init(_.alloc),
        };
        rec.command_len = copyFixed(rec.command_buf[0..], if (command.len > 0) command else "sh");
        rec.cwd_len = copyFixed(rec.cwd_buf[0..], cwd);
        rec.group_id_len = copyFixed(rec.group_id_buf[0..], session_id);
        rec.title_len = copyFixed(rec.title_buf[0..], title);
        _.processes.put(id, move rec) catch return EnvPtyError.OutOfMemory;
        return id;
    }

    pub fn getPty(*_, pty_id_str: []const u8): (*PersistentProcessRecord) ! EnvPtyError {
        const id = parsePersistentPtyId(pty_id_str) orelse return EnvPtyError.NotFound;
        let rec = _.processes.getPtr(id) orelse return EnvPtyError.NotFound;
        if (rec.mode != ProcessMode.Pty) return EnvPtyError.NotFound;
        return rec;
    }

    pub fn attach(*_, pty_id_str: []const u8, attachment_id: []const u8, role: PtyRole, cursor: u64, takeover: bool): PtyAttachResult ! EnvPtyError {
        let rec = try _.getPty(pty_id_str);
        if (role == PtyRole.Controller) {
            if (takeover || rec.controller_len == 0 || std.mem.eql(u8, rec.controllerSlice(), attachment_id)) {
                rec.controller_len = copyFixed(rec.controller_buf[0..], attachment_id);
                rec.generation += 1;
            }
            _.current_by_session.put(rec.groupIdSlice(), rec.id) catch return EnvPtyError.OutOfMemory;
        }
        return PtyAttachResult {
            pty_id: rec.id, role: role, generation: rec.generation,
            requested_offset: cursor, available_offset: rec.output_head,
            end_offset: rec.output_tail, truncated: cursor < rec.output_head,
        };
    }

    pub fn resize(*_, pty_id_str: []const u8, cols: u16, rows: u16): void ! EnvPtyError {
        let rec = try _.getPty(pty_id_str);
        rec.cols = cols;
        rec.rows = rows;
        rec.generation += 1;
        _.current_by_session.put(rec.groupIdSlice(), rec.id) catch return EnvPtyError.OutOfMemory;
    }

    pub fn writeInput(*_, pty_id_str: []const u8, attachment_id: []const u8, data: []const u8): void ! EnvPtyError {
        let rec = try _.getPty(pty_id_str);
        rec.controller_len = copyFixed(rec.controller_buf[0..], attachment_id);
        rec.screen.appendSlice(data) catch return EnvPtyError.OutOfMemory;
        rec.output_tail += data.len;
        _.current_by_session.put(rec.groupIdSlice(), rec.id) catch return EnvPtyError.OutOfMemory;
    }

    pub fn rename(*_, pty_id_str: []const u8, new_title: ([]const u8)?): void ! EnvPtyError {
        let rec = try _.getPty(pty_id_str);
        if (t := new_title) {
            rec.user_title_len = copyFixed(rec.user_title_buf[0..], t);
            rec.has_user_title = true;
        } else {
            rec.user_title_len = 0;
            rec.has_user_title = false;
        }
    }

    pub fn readCurrentForSession(*_, session_id: []const u8, lines: u32?): ([]const u8)? ! EnvPtyError {
        if (l := lines) { if (l < 1 || l > 65535) return EnvPtyError.InvalidArgument; }
        const id = _.current_by_session.get(session_id) orelse return null;
        const rec = _.processes.getPtr(id) orelse {
            * = _.current_by_session.remove(session_id);
            return null;
        };
        if (rec.mode != ProcessMode.Pty || !std.mem.eql(u8, rec.groupIdSlice(), session_id)) {
            * = _.current_by_session.remove(session_id);
            return null;
        }
        return rec.screen.asSlice();
    }

    pub fn removePty(*_, pty_id_str: []const u8): void ! EnvPtyError {
        let rec = try _.getPty(pty_id_str);
        const id = rec.id;
        let sess_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF];
        const sess_len = copyFixed(sess_buf[0..], rec.groupIdSlice());
        if (cur := _.current_by_session.get(sess_buf[0..sess_len])) {
            if (cur == id) * = _.current_by_session.remove(sess_buf[0..sess_len]);
        }
        rec.deinit();
        * = _.processes.remove(id);
    }

    pub fn removeSessionPtys(*_, session_id: []const u8): usize ! EnvPtyError {
        let ids = ManagedVec<u64>.init(_.alloc);
        defer ids.deinit();
        const slots = _.processes.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (!_.processes.isOccupied(i)) continue;
            const rec = _.processes.valuePtrAt(i);
            if (rec.mode == ProcessMode.Pty && std.mem.eql(u8, rec.groupIdSlice(), session_id)) {
                ids.push(rec.id) catch return EnvPtyError.OutOfMemory;
            }
        }
        let j: usize = 0;
        while (j < ids.length()) : (j += 1) {
            const id = ids.get(j).?;
            if (rec := _.processes.getPtr(id)) rec.deinit();
            * = _.processes.remove(id);
        }
        * = _.current_by_session.remove(session_id);
        return ids.length();
    }

    pub fn createPipe(*_, program: []const u8, cwd: []const u8, group_id: []const u8, output_path: []const u8, metadata_json: []const u8, now_ms: i64): u64 ! EnvPtyError {
        if (program.len == 0 || cwd.len == 0 || cwd[0] != '/' || output_path.len == 0 || output_path[0] != '/') {
            return EnvPtyError.InvalidArgument;
        }
        const id = _.next_id;
        _.next_id += 1;
        let meta = OwnedBytes.fromSlice(_.alloc, metadata_json) catch return EnvPtyError.OutOfMemory;
        let rec = PersistentProcessRecord {
            id: id, mode: ProcessMode.Pipe, pid: @intCast(20000 + id), started_at: now_ms,
            screen: OwnedBytes.init(_.alloc), metadata_json: move meta,
        };
        rec.command_len = copyFixed(rec.command_buf[0..], program);
        rec.cwd_len = copyFixed(rec.cwd_buf[0..], cwd);
        rec.group_id_len = copyFixed(rec.group_id_buf[0..], group_id);
        rec.output_path_len = copyFixed(rec.output_path_buf[0..], output_path);
        _.processes.put(id, move rec) catch return EnvPtyError.OutOfMemory;
        return id;
    }

    pub fn signalPipe(*_, pipe_id: u64, sig: ProcessSignal): void ! EnvPtyError {
        let rec = _.processes.getPtr(pipe_id) orelse return EnvPtyError.NotFound;
        if (rec.mode != ProcessMode.Pipe) return EnvPtyError.NotFound;
        rec.signal = sig;
    }

    pub fn setPipeMetadata(*_, pipe_id: u64, metadata_json: []const u8): void ! EnvPtyError {
        let rec = _.processes.getPtr(pipe_id) orelse return EnvPtyError.NotFound;
        if (rec.mode != ProcessMode.Pipe) return EnvPtyError.NotFound;
        let next_meta = OwnedBytes.fromSlice(_.alloc, metadata_json) catch return EnvPtyError.OutOfMemory;
        rec.metadata_json.deinit();
        rec.metadata_json = move next_meta;
    }

    pub fn markPipeExited(*_, pipe_id: u64, exit_code: i32?, final_offset: u64, output_lines: u64, now_ms: i64): void ! EnvPtyError {
        let rec = _.processes.getPtr(pipe_id) orelse return EnvPtyError.NotFound;
        if (rec.mode != ProcessMode.Pipe) return EnvPtyError.NotFound;
        rec.lifecycle = ProcessLifecycleStatus.Exited;
        rec.exit_code = exit_code;
        rec.output_tail = final_offset;
        rec.output_lines = output_lines;
        rec.exited_at = now_ms;
    }

    pub fn terminatePipe(*_, pipe_id: u64): void ! EnvPtyError {
        let rec = _.processes.getPtr(pipe_id) orelse return EnvPtyError.NotFound;
        if (rec.mode != ProcessMode.Pipe) return EnvPtyError.NotFound;
        rec.deinit();
        * = _.processes.remove(pipe_id);
    }

    pub fn countByMode(mode: ProcessMode): usize {
        let count: usize = 0;
        const slots = _.processes.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (_.processes.isOccupied(i) && _.processes.valueAt(i).mode == mode) count += 1;
        }
        return count;
    }

    pub fn shutdown(*_) {
        _.handoff_expires_at = 0;
        _.registration = null;
        _.freeAllProcesses();
        _.processes.clearRetainingCapacity();
        _.current_by_session.clearRetainingCapacity();
    }
}

// ============================================================================
// 6. Session Instance Selector (absorbed from instance/service.ts)
// ============================================================================

pub enum InstanceState { Booting, Live, Disposed }

pub struct SessionInstanceEntry {
    pub session_id_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF], pub session_id_len: usize = 0,
    pub env_id_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF], pub env_id_len: usize = 0,
    pub workspace_id_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF], pub workspace_id_len: usize = 0,
    pub state: InstanceState = InstanceState.Booting,
    pub created_at: i64 = 0, pub last_provided_at: i64 = 0, pub reuse_count: u64 = 0,
    pub fn sessionIdSlice(): []const u8 { return _.session_id_buf[0.._.session_id_len]; }
    pub fn envIdSlice(): []const u8 { return _.env_id_buf[0.._.env_id_len]; }
}

/// Selects and caches per-session capability instances for Dux sessions inside a Capdux Container.
pub struct InstanceSelector {
    alloc: std.mem.Allocator,
    instances: ManagedStringMap<SessionInstanceEntry>,
    active: bool = true,
    pub static fn init(alloc: std.mem.Allocator): InstanceSelector {
        return InstanceSelector { alloc: alloc, instances: ManagedStringMap<SessionInstanceEntry>.init(alloc), active: true };
    }
    ~init() { if (_.active) { _.instances.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
    pub fn provide(*_, session_id: []const u8, env_id: []const u8, workspace_id: ([]const u8)?, now_ms: i64): SessionInstanceEntry ! EnvPtyError {
        if (session_id.len == 0 || env_id.len == 0) return EnvPtyError.InvalidArgument;
        if (existing := _.instances.getPtr(session_id)) {
            if (existing.state != InstanceState.Disposed) {
                existing.last_provided_at = now_ms;
                existing.reuse_count += 1;
                return existing.*;
            }
        }
        let entry = SessionInstanceEntry { state: InstanceState.Booting, created_at: now_ms, last_provided_at: now_ms };
        entry.session_id_len = copyFixed(entry.session_id_buf[0..], session_id);
        entry.env_id_len = copyFixed(entry.env_id_buf[0..], env_id);
        if (wid := workspace_id) entry.workspace_id_len = copyFixed(entry.workspace_id_buf[0..], wid);
        _.instances.put(session_id, entry) catch return EnvPtyError.OutOfMemory;
        return entry;
    }
    pub fn markLive(*_, session_id: []const u8): void ! EnvPtyError {
        let entry = _.instances.getPtr(session_id) orelse return EnvPtyError.NotFound;
        if (entry.state == InstanceState.Disposed) return EnvPtyError.InvalidState;
        entry.state = InstanceState.Live;
    }
    pub fn isLive(session_id: []const u8): bool {
        if (entry := _.instances.get(session_id)) return entry.state == InstanceState.Booting || entry.state == InstanceState.Live;
        return false;
    }
    pub fn dispose(*_, session_id: []const u8): bool {
        if (entry := _.instances.getPtr(session_id)) { entry.state = InstanceState.Disposed; return true; }
        return false;
    }
    pub fn liveCount(): usize {
        let count: usize = 0;
        const slots = _.instances.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (!_.instances.isOccupied(i)) continue;
            const st = _.instances.valueAt(i).state;
            if (st == InstanceState.Booting || st == InstanceState.Live) count += 1;
        }
        return count;
    }
}

// ============================================================================
// 7. Workspace Provider Registry & SQLite Table Schema
// ============================================================================
pub const WORKSPACE_TABLE_DDL: []const u8 =
    "CREATE TABLE IF NOT EXISTS workspace (id TEXT PRIMARY KEY NOT NULL, provider TEXT NOT NULL, binding TEXT, created_at INTEGER NOT NULL, last_used_at INTEGER NOT NULL);";

pub enum WorkspaceState { Provisioning, Running, Suspended, Destroyed }

pub struct WorkspaceProviderConfig {
    pub name_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF], pub name_len: usize = 0,
    pub default_shell_buf: [64]u8 = [0; 64], pub default_shell_len: usize = 0,
    pub platform: PathPlatform = PathPlatform.Posix, pub has_rg: bool = true, pub exposes_seed: bool = false,
    pub fn nameSlice(): []const u8 { return _.name_buf[0.._.name_len]; }
    pub fn defaultShellSlice(): []const u8 { return _.default_shell_buf[0.._.default_shell_len]; }
}

pub struct WorkspaceRecord {
    pub id_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF], pub id_len: usize = 0,
    pub provider_buf: [MAX_SHORT_BUF]u8 = [0; MAX_SHORT_BUF], pub provider_len: usize = 0,
    pub binding_json: OwnedBytes, pub has_binding: bool = false,
    pub state: WorkspaceState = WorkspaceState.Provisioning, pub created_at: i64 = 0, pub last_used_at: i64 = 0,
    pub fn idSlice(): []const u8 { return _.id_buf[0.._.id_len]; }
    pub fn providerSlice(): []const u8 { return _.provider_buf[0.._.provider_len]; }
    pub fn bindingSlice(): []const u8 { return _.binding_json.asSlice(); }
    pub fn deinit(*_) { _.binding_json.deinit(); }
}

/// Manages workspace providers, idempotent create-or-adopt, binding persistence & idle suspend.
pub struct WorkspaceProviderRegistry {
    alloc: std.mem.Allocator,
    providers: ManagedStringMap<WorkspaceProviderConfig>,
    records: ManagedStringMap<WorkspaceRecord>,
    active: bool = true,
    pub static fn init(alloc: std.mem.Allocator): WorkspaceProviderRegistry {
        return WorkspaceProviderRegistry { alloc: alloc, providers: ManagedStringMap<WorkspaceProviderConfig>.init(alloc), records: ManagedStringMap<WorkspaceRecord>.init(alloc), active: true };
    }
    ~init() {
        if (_.active) {
            const slots = _.records.slotCount();
            let i: usize = 0;
            while (i < slots) : (i += 1) {
                if (_.records.isOccupied(i)) { let rec = _.records.valuePtrAt(i); rec.deinit(); }
            }
            _.records.deinit();
            _.providers.deinit();
            _.active = false;
        }
    }
    pub fn deinit(*_) { _.~init(); }
    pub fn registerProvider(*_, name: []const u8, default_shell: []const u8, platform: PathPlatform, has_rg: bool): void ! EnvPtyError {
        if (name.len == 0) return EnvPtyError.InvalidArgument;
        let cfg = WorkspaceProviderConfig { platform: platform, has_rg: has_rg, exposes_seed: false };
        cfg.name_len = copyFixed(cfg.name_buf[0..], name);
        cfg.default_shell_len = copyFixed(cfg.default_shell_buf[0..], if (default_shell.len > 0) default_shell else "sh");
        _.providers.put(name, cfg) catch return EnvPtyError.OutOfMemory;
    }
    pub fn getProvider(name: []const u8): WorkspaceProviderConfig ! EnvPtyError {
        return _.providers.get(name) orelse return EnvPtyError.ProviderNotFound;
    }
    pub fn createOrAdopt(*_, workspace_id: []const u8, provider_name: []const u8, initial_binding_json: []const u8, now_ms: i64): WorkspaceState ! EnvPtyError {
        if (!isWorkspaceId(workspace_id)) return EnvPtyError.InvalidArgument;
        * = try _.getProvider(provider_name);
        if (existing := _.records.getPtr(workspace_id)) {
            if (existing.state != WorkspaceState.Destroyed) { existing.last_used_at = now_ms; return existing.state; }
            existing.deinit();
        }
        let binding = OwnedBytes.fromSlice(_.alloc, initial_binding_json) catch return EnvPtyError.OutOfMemory;
        let rec = WorkspaceRecord { binding_json: move binding, has_binding: initial_binding_json.len > 0, state: WorkspaceState.Running, created_at: now_ms, last_used_at: now_ms };
        rec.id_len = copyFixed(rec.id_buf[0..], workspace_id);
        rec.provider_len = copyFixed(rec.provider_buf[0..], provider_name);
        _.records.put(workspace_id, move rec) catch return EnvPtyError.OutOfMemory;
        return WorkspaceState.Running;
    }
    pub fn connectWorkspace(*_, workspace_id: []const u8, now_ms: i64): EnvironmentDescriptor ! EnvPtyError {
        let rec = _.records.getPtr(workspace_id) orelse return EnvPtyError.NotFound;
        if (rec.state == WorkspaceState.Destroyed) return EnvPtyError.Unavailable;
        const cfg = try _.getProvider(rec.providerSlice());
        rec.state = WorkspaceState.Running;
        rec.last_used_at = now_ms;
        return EnvironmentDescriptor.makeWorkspace(workspace_id, cfg.defaultShellSlice());
    }
    pub fn saveBinding(*_, workspace_id: []const u8, binding_json: []const u8, now_ms: i64): void ! EnvPtyError {
        let rec = _.records.getPtr(workspace_id) orelse return EnvPtyError.NotFound;
        let next_b = OwnedBytes.fromSlice(_.alloc, binding_json) catch return EnvPtyError.OutOfMemory;
        rec.binding_json.deinit();
        rec.binding_json = move next_b;
        rec.has_binding = binding_json.len > 0;
        rec.last_used_at = now_ms;
    }
    pub fn suspendForIdle(*_, workspace_id: []const u8, now_ms: i64): void ! EnvPtyError {
        let rec = _.records.getPtr(workspace_id) orelse return EnvPtyError.NotFound;
        if (rec.state == WorkspaceState.Destroyed) return EnvPtyError.InvalidState;
        rec.state = WorkspaceState.Suspended;
        rec.last_used_at = now_ms;
    }
    pub fn destroyWorkspace(*_, workspace_id: []const u8) {
        if (rec := _.records.getPtr(workspace_id)) { rec.deinit(); * = _.records.remove(workspace_id); }
    }
    pub fn getRecord(*_, workspace_id: []const u8): (*WorkspaceRecord)? { return _.records.getPtr(workspace_id); }
    pub fn count(): usize { return _.records.count(); }
}
