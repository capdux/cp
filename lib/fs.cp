// Source: crates.io/tempfile v3.27.0 (https://github.com/Stebalien/tempfile) + CP native stdlib
/**
 * CP File System SDK (cap:fs)
 * 使用 @is_nest 进行显式双模分支逻辑重构，并集成 1:1 Rust `tempfile` v3.27.0 临时文件与临时目录引擎。
 */

const builtin = @import("builtin");
import { OwnedBytes } from "cap:col";
import { SystemAction } from "cap:beam";

// ============================================================================
// Core CP Native & BEAM Dual-Mode File System Primitives (Preserved 100%)
// ============================================================================

/**
 * 生产级异步读取
 * 逻辑对开发者完全透明
 */
pub async fn readFile(path: string): string {
    if (@is_nest) {
        // --- BEAM 模式：委托 I/O 网关 ---
        // 发送 FS_READ 请求并让出执行权，等待唤醒
        return await @yield_to_beam(@intFromEnum(SystemAction.FS_READ), path);
    } else {
        // --- Native 模式：直连 Zig std.fs ---
        // 在原生 Reactor 环境下，此操作由编译器映射为同步读取或非阻塞 Poll
        return @fs_read_file(path);
    }
}

/**
 * 生产级异步写入
 */
pub async fn writeFile(path: string, content: string) {
    if (@is_nest) {
        // 构造包含 path 和 content 的载荷（此处简化为 path）
        // 真实的复杂载荷将通过 SharedTensor 或专用编码处理
        await @yield_to_beam(@intFromEnum(SystemAction.FS_WRITE), path);
    } else {
        @fs_write_file(path, content);
    }
}

/**
 * 生产级同步读取
 */
pub fn readFileSync(path: string): string {
    return @fs_read_file(path);
}

/**
 * 生产级同步写入
 */
pub fn writeFileSync(path: string, content: string) {
    @fs_write_file(path, content);
}

/**
 * 目录操作
 */
pub fn mkdir(path: string) {
    @fs_mkdir(path);
}

pub fn exists(path: string): bool {
    return @fs_exists(path);
}

pub fn remove(path: string) {
    @fs_remove(path);
}

pub fn rmdir(path: string) {
    @fs_rmdir(path);
}

pub fn rename(oldPath: string, newPath: string) {
    @fs_rename(oldPath, newPath);
}

pub fn copyFile(src: string, dest: string) {
    @fs_copy_file(src, dest);
}

// 异步版
pub async fn removeAsync(path: string) {
    if (@is_nest) {
        await @yield_to_beam(@intFromEnum(SystemAction.FS_REMOVE), path);
    } else {
        @fs_remove(path);
    }
}

pub async fn rmdirAsync(path: string) {
    if (@is_nest) {
        await @yield_to_beam(@intFromEnum(SystemAction.FS_RMDIR), path);
    } else {
        @fs_rmdir(path);
    }
}

pub async fn renameAsync(oldPath: string, newPath: string) {
    if (@is_nest) {
        // Mock payload passing
        await @yield_to_beam(@intFromEnum(SystemAction.FS_RENAME), oldPath);
    } else {
        @fs_rename(oldPath, newPath);
    }
}

pub async fn copyFileAsync(src: string, dest: string) {
    if (@is_nest) {
        await @yield_to_beam(@intFromEnum(SystemAction.FS_COPY), src);
    } else {
        @fs_copy_file(src, dest);
    }
}

pub fn statSize(path: string): i32 {
    return @fs_stat_size(path);
}

pub fn isDirectory(path: string): bool {
    return @fs_is_dir(path);
}

let tmp_counter: std.atomic.Value(u64) = std.atomic.Value(u64).init(1);

pub const FileSystem = struct {
    pub static fn tmpDir(): []const u8 {
        if (p := std.c.getenv("TMPDIR")) return std.mem.span(p);
        if (p := std.c.getenv("TEMP")) return std.mem.span(p);
        if (p := std.c.getenv("TMP")) return std.mem.span(p);
        if (@import("builtin").os.tag == .windows) return "C:\\Temp";
        return "/tmp";
    }

    pub static fn tmpPath(prefix: []const u8, suffix: []const u8, dest: []u8): []const u8 {
        const dir = FileSystem.tmpDir();
        const id = tmp_counter.fetchAdd(1, .monotonic);
        let seed: u64 = id;
        if (@import("builtin").os.tag == .linux) {
            let ts: std.os.linux.timespec = undefined;
            * = std.os.linux.clock_gettime(.MONOTONIC, &ts);
            seed ^= @as(u64, @intCast(ts.sec)) * std.time.ns_per_s + @as(u64, @intCast(ts.nsec));
        }
        return std.fmt.bufPrint(dest, "{s}/{s}_{x}{s}", .{ dir, prefix, seed, suffix }) catch "";
    }

    pub static fn writeAtomic(dest: string, content: string) {
        let tmp_buf: [1024]u8 = undefined;
        const dir = std.fs.path.dirname(dest) orelse FileSystem.tmpDir();
        const base = std.fs.path.basename(dest);
        const id = tmp_counter.fetchAdd(1, .monotonic);
        const tmp_name = std.fmt.bufPrint(&tmp_buf, "{s}/.{s}.tmp_{x}", .{ dir, base, id }) catch return;

        writeFileSync(tmp_name, content);
        rename(tmp_name, dest);
    }
};

pub const tmpDir = FileSystem.tmpDir;
pub const tmpPath = FileSystem.tmpPath;
pub const writeAtomic = FileSystem.writeAtomic;

// ============================================================================
// 1:1 Port of Rust `tempfile` v3.27.0
// (`env.rs`, `error.rs`, `util.rs`, `dir/`, `file/`, `spooled.rs`, `lib.rs`)
// ============================================================================

/// # Temporary Files and Directories (`tempfile` v3.27.0 Parity)
///
/// Secure, cross-platform temporary file and directory management ported 1:1
/// from Rust's `tempfile` v3.27.0 crate:
///
/// - **Unnamed temporary files**: `tempfile()`, `tempfileIn(dir)` — unlinked on
///   creation (using Linux `O_TMPFILE` with automatic create+unlink fallback) so
///   the OS automatically reclaims storage when the last handle closes.
/// - **Named temporary files**: `NamedTempFile`, `TempPath` — backed by a real
///   filesystem path with atomic `O_CREAT | O_EXCL` creation, `0o600` default
///   mode, `reopen()` with `(st_dev, st_ino)` identity verification, and atomic
///   `persist()` / `persistNoclobber()` (using `renameat2(RENAME_NOREPLACE)` or
///   `hard_link` + `unlink`).
/// - **Temporary directories**: `TempDir`, `tempdir()`, `tempdirIn(dir)` —
///   recursively deleted on `close()` or `deinit()` unless persisted with `keep()`
///   or `disableCleanup(true)`.
/// - **Spooled temporary files**: `SpooledTempFile`, `spooledTempfile(max_size)`
///   — keeps small payloads in an in-memory buffer and transparently rolls over
///   to an unnamed on-disk temporary file once `max_size` is exceeded.
/// - **Custom configuration**: `Builder` — configures `prefix`, `suffix`,
///   `randBytes`, `append`, `permissions`, and `disableCleanup`.
/// - **Global temp dir override**: `overrideTempDir(path)` and `tempDir()`.

// ============================================================================
// Local Compile-Time Feature Gates (`tempfile` v3.27.0 Cargo Features)
// ============================================================================

/// Mirrors Cargo's `getrandom` feature (`#[cfg(feature = "getrandom")]`) for OS entropy reseeding on retry 3.
const FEATURE_GETRANDOM: bool = true;

/// Mirrors `#[cfg(unix)]` platform backend selection.
const FEATURE_UNIX: bool = true;

/// Mirrors `#[cfg(windows)]` platform backend selection.
const FEATURE_WINDOWS: bool = false;

/// Mirrors `#[cfg(target_os = "wasi")]` platform backend selection.
const FEATURE_WASI: bool = false;

// ============================================================================
// Constants (1:1 port of tempfile/src/lib.rs)
// ============================================================================

/// The default number of random alphanumeric characters in generated temporary names (`NUM_RAND_CHARS`).
pub const NUM_RAND_CHARS: usize = 6;

/// The maximum number of collision retries when creating a randomized temporary path (`NUM_RETRIES`).
pub const NUM_RETRIES: u32 = 65535;

/// Default prefix used by `Builder.default()`.
pub const DEFAULT_TEMP_PREFIX: string = ".tmp";

/// Default Unix file permissions (`0o600`: owner read/write only).
pub const DEFAULT_FILE_MODE: u32 = 0o600;

/// Default Unix directory permissions (`0o777`, narrowed by process `umask`).
pub const DEFAULT_DIR_MODE: u32 = 0o777;

// ============================================================================
// Error Types & IoResultExt Trait (1:1 port of tempfile/src/error.rs)
// ============================================================================

/// Unified error set for temporary file, directory, and persistence operations.
pub error TempFileError {
    OutOfMemory,
    AlreadyExists,
    AddrInUse,
    NotFound,
    PermissionDenied,
    InvalidPath,
    FileReplaced,
    TooManyTempFiles,
    Unsupported,
    UnexpectedEof,
    InvalidSeek,
    IoFailure,
    OverrideAlreadySet,
    CleanupFailed,
    ReadOnlyNotSupported,
}

/// Structured I/O error enriched with the offending filesystem path (`tempfile::error::PathError`).
@[derive(Debug, Copy, Clone)]
pub struct PathError {
    /// Path where the I/O operation failed.
    pub path: string,
    /// Underlying error code.
    pub err: TempFileError,

    /// Constructs a new `PathError` associating `err` with `path`.
    pub static fn new(path: string, err: TempFileError): PathError {
        return PathError{ .path = path, .err = err };
    }

    /// Formats `"{err} at path \"{path}\""` into a newly allocated string.
    pub fn format(alloc: std.mem.Allocator): ([]u8) ! TempFileError {
        return unsafe { std.fmt.allocPrint(alloc, "{s} at path \"{s}\"", .{ @errorName(_.err), _.path }) } catch return TempFileError.OutOfMemory;
    }

    /// Returns the underlying `TempFileError` (`Error::source` parity).
    pub fn source(): TempFileError {
        return _.err;
    }
}

/// Trait providing path-context attachment for temporary filesystem errors (`tempfile::error::IoResultExt`).
pub trait IoResultExt {
    /// Attaches a filesystem `path` to produce a `PathError`.
    fn withErrPath(path: string): PathError;
}

/// Wrapper around `TempFileError` implementing `IoResultExt`.
@[derive(Debug, Copy, Clone)]
pub struct TempErrorCode {
    /// Underlying `TempFileError`.
    pub code: TempFileError,

    /// Wraps `err` into a `TempErrorCode`.
    pub static fn from(err: TempFileError): TempErrorCode {
        return TempErrorCode{ .code = err };
    }

    /// Attaches `path` to create a `PathError`.
    pub fn withErrPath(path: string): PathError {
        return PathError.new(path, _.code);
    }
}

impl IoResultExt for TempErrorCode {
    fn withErrPath(path: string): PathError {
        return _.withErrPath(path);
    }
}

/// Maps a Zig/POSIX file error into `TempFileError`.
fn mapPosixError(err: anyerror): TempFileError {
    return match (err) {
        error.PathAlreadyExists => TempFileError.AlreadyExists,
        error.FileNotFound => TempFileError.NotFound,
        error.AccessDenied => TempFileError.PermissionDenied,
        error.OutOfMemory => TempFileError.OutOfMemory,
        error.NameTooLong => TempFileError.InvalidPath,
        error.BadPathName => TempFileError.InvalidPath,
        error.EndOfStream => TempFileError.UnexpectedEof,
        error.NotOpenForReading => TempFileError.PermissionDenied,
        error.NotOpenForWriting => TempFileError.PermissionDenied,
        error.IsDir => TempFileError.InvalidPath,
        error.NotDir => TempFileError.InvalidPath,
        else => TempFileError.IoFailure,
    };
}

// ============================================================================
// Core Traits (`TempPathRef`, `TempCleanup`, `TempStream`)
// ============================================================================

/// Trait for temporary filesystem objects that expose a backing filesystem path (`AsRef<Path>`).
pub trait TempPathRef {
    /// Returns the filesystem path of this temporary object.
    fn path(): string;
}

/// Trait for temporary resources that support toggling automatic cleanup on drop/deinit.
pub trait TempCleanup {
    /// Enables or disables automatic filesystem removal when this handle is destroyed.
    fn disableCleanup(*_, disable_cleanup: bool);
    /// Returns `true` if automatic cleanup is currently disabled.
    fn isCleanupDisabled(): bool;
}

/// Seek origin matching `std::io::SeekFrom`.
@[derive(Debug, PartialEq, Eq, Copy, Clone)]
pub enum SeekFrom {
    /// Offset from the start of the file (byte 0).
    Start: u64,
    /// Offset relative to the end of the file.
    End: i64,
    /// Offset relative to the current cursor position.
    Current: i64,
}

/// Trait unifying `Read`, `Write`, and `Seek` operations for temporary file types.
pub trait TempStream {
    /// Reads up to `buf.len` bytes, returning the number of bytes read (`0` on EOF).
    fn read(*_, buf: []u8): usize ! TempFileError;
    /// Writes bytes from `buf`, returning the number of bytes written.
    fn write(*_, buf: []const u8): usize ! TempFileError;
    /// Flushes any buffered data to the underlying storage.
    fn flush(*_): void ! TempFileError;
    /// Repositions the stream cursor according to `pos`, returning the new offset from start.
    fn seek(*_, pos: SeekFrom): u64 ! TempFileError;
}

// ============================================================================
// Global Temporary Directory Override (1:1 port of tempfile/src/env.rs)
// ============================================================================

let OVERRIDE_STATE: std.atomic.Value(u8) = std.atomic.Value(u8).init(0);
let OVERRIDE_BUF: [4096]u8 = undefined;
let OVERRIDE_LEN: usize = 0;

/// Overrides the global default temporary directory used by `tempDir()`, `tempfile()`,
/// `tempdir()`, and `Builder` (`tempfile::env::override_temp_dir`).
///
/// Only the first call succeeds; subsequent calls return `TempFileError.OverrideAlreadySet`.
/// This function does not check whether `path` exists or is writable.
pub fn overrideTempDir(path: string): void ! TempFileError {
    if (path.len == 0 || path.len > OVERRIDE_BUF.len) {
        return TempFileError.InvalidPath;
    }
    if (OVERRIDE_STATE.cmpxchgStrong(0, 1, .acq_rel, .monotonic) != null) {
        return TempFileError.OverrideAlreadySet;
    }
    @memcpy(OVERRIDE_BUF[0..path.len], path);
    OVERRIDE_LEN = path.len;
    OVERRIDE_STATE.store(2, .release);
}

/// Returns the currently installed global temp dir override, or `null` if unset.
pub fn getTempDirOverride(): string? {
    if (OVERRIDE_STATE.load(.acquire) == 2) {
        return OVERRIDE_BUF[0..OVERRIDE_LEN];
    }
    return null;
}

/// Clears the global temp dir override (primarily for unit tests).
pub fn resetTempDirOverride() {
    OVERRIDE_STATE.store(0, .release);
    OVERRIDE_LEN = 0;
}

/// Returns the default temporary directory (`tempfile::env::temp_dir`).
///
/// Delegates to `FileSystem.tmpDir()` unless overridden via `overrideTempDir()`.
/// Does not cache environment variables so runtime `TMPDIR` changes take effect.
pub fn tempDir(): string {
    if (ov := getTempDirOverride()) {
        return ov;
    }
    return FileSystem.tmpDir();
}

// ============================================================================
// Fast PRNG & Path Generation (1:1 port of tempfile/src/util.rs + fastrand)
// ============================================================================

const ALPHANUMERIC_CHARS: string = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

/// Fast non-cryptographic Wyrand PRNG matching `fastrand::Rng` used by `tempfile::util`.
@[derive(Debug, Copy, Clone)]
pub struct FastRng {
    /// Internal 64-bit Wyrand state.
    pub state: u64,

    /// Creates a new `FastRng` seeded from monotonic counter + high-resolution clock.
    pub static fn new(): FastRng {
        const id = tmp_counter.fetchAdd(1, .monotonic);
        let seed_val: u64 = (id *% 0x9E3779B97F4A7C15) ^ 0xA0761D6478BD642F;
        if (builtin.os.tag == .linux) {
            let ts: std.os.linux.timespec = undefined;
            * = std.os.linux.clock_gettime(.MONOTONIC, &ts);
            const ns: u64 = @as(u64, @intCast(ts.sec)) *% std.time.ns_per_s +% @as(u64, @intCast(ts.nsec));
            seed_val ^= ns ^ (ns >> 27);
        }
        if (seed_val == 0) seed_val = 0x517CC1B727220A95;
        return FastRng{ .state = seed_val };
    }

    /// Creates a `FastRng` with an explicit deterministic seed.
    pub static fn withSeed(seed_val: u64): FastRng {
        return FastRng{ .state = if (seed_val == 0) 0x517CC1B727220A95 else seed_val };
    }

    /// Replaces the internal PRNG seed.
    pub fn seed(*_, seed_val: u64) {
        _.state = if (seed_val == 0) 0x517CC1B727220A95 else seed_val;
    }

    /// Generates the next 64-bit pseudorandom unsigned integer (Wyrand step).
    pub fn nextU64(*_): u64 {
        _.state +%= 0xA0761D6478BD642F;
        const mul: u128 = @as(u128, _.state) * @as(u128, _.state ^ 0xE7037ED1A0B428DB);
        const lo: u64 = @truncate(mul);
        const hi: u64 = @truncate(mul >> 64);
        return lo ^ hi;
    }

    /// Generates a uniform random ASCII alphanumeric byte (`0-9`, `A-Z`, `a-z`).
    pub fn alphanumeric(*_): u8 {
        const idx: usize = @intCast(_.nextU64() % ALPHANUMERIC_CHARS.len);
        return ALPHANUMERIC_CHARS[idx];
    }

    /// Obtains 64 bits of OS cryptographic entropy (`getrandom` feature parity).
    @cfg(FEATURE_GETRANDOM)
    pub static fn osSeed(): u64? {
        let buf: [8]u8 = undefined;
        std.crypto.random.bytes(&buf);
        return std.mem.readInt(u64, &buf, .little);
    }
}

/// Generates a randomized filename `<prefix><rand_len alphanumeric chars><suffix>` (`tempfile::util::tmpname`).
pub fn tmpname(alloc: std.mem.Allocator, rng: *FastRng, prefix: string, suffix: string, rand_len: usize): ([]u8) ! TempFileError {
    const cap = prefix.len + rand_len + suffix.len;
    let buf = unsafe { alloc.alloc(u8, cap) } catch return TempFileError.OutOfMemory;
    let pos: usize = 0;
    if (prefix.len > 0) {
        @memcpy(buf[pos .. pos + prefix.len], prefix);
        pos += prefix.len;
    }
    let i: usize = 0;
    while (i < rand_len) : (i += 1) {
        buf[pos] = rng.alphanumeric();
        pos += 1;
    }
    if (suffix.len > 0) {
        @memcpy(buf[pos .. pos + suffix.len], suffix);
        pos += suffix.len;
    }
    return buf;
}

/// Joins a base directory and a child filename into a newly allocated path string.
pub fn joinPath(alloc: std.mem.Allocator, base: string, name: string): ([]u8) ! TempFileError {
    if (base.len == 0) {
        return unsafe { alloc.dupe(u8, name) } catch return TempFileError.OutOfMemory;
    }
    const needs_sep = base[base.len - 1] != '/' && base[base.len - 1] != '\\';
    const total = base.len + (if (needs_sep) @as(usize, 1) else @as(usize, 0)) + name.len;
    let out = unsafe { alloc.alloc(u8, total) } catch return TempFileError.OutOfMemory;
    @memcpy(out[0..base.len], base);
    let pos = base.len;
    if (needs_sep) {
        out[pos] = if (builtin.os.tag == .windows) '\\' else '/';
        pos += 1;
    }
    @memcpy(out[pos .. pos + name.len], name);
    return out;
}

/// Resolves `base` to an absolute directory path so later `chdir()` calls cannot break cleanup.
pub fn absolutizeDir(alloc: std.mem.Allocator, base: string): ([]u8) ! TempFileError {
    if (std.fs.path.isAbsolute(base)) {
        return unsafe { alloc.dupe(u8, base) } catch return TempFileError.OutOfMemory;
    }
    let cwd_buf: [std.fs.max_path_bytes]u8 = undefined;
    const cwd = std.posix.getcwd(&cwd_buf) catch return TempFileError.IoFailure;
    return joinPath(alloc, cwd, base);
}

// ============================================================================
// Permissions & OpenOptions (1:1 port of std::fs types used by tempfile)
// ============================================================================

/// Cross-platform file/directory permission specification for `Builder.permissions()`.
@[derive(Debug, PartialEq, Eq, Copy, Clone)]
pub struct Permissions {
    /// Unix permission bits (e.g. `0o600`, `0o644`, `0o700`, `0o755`).
    pub mode_bits: u32,
    /// Cross-platform read-only flag (checked on Windows).
    pub readonly: bool,

    /// Creates a `Permissions` from Unix mode bits (`PermissionsExt::from_mode` parity).
    pub static fn fromMode(mode_bits: u32): Permissions {
        return Permissions{
            .mode_bits = mode_bits,
            .readonly = (mode_bits & 0o222) == 0,
        };
    }

    /// Returns the Unix permission mode bits (`PermissionsExt::mode` parity).
    pub fn mode(): u32 {
        return _.mode_bits;
    }

    /// Updates the `readonly` flag (`Permissions::set_readonly` parity).
    pub fn setReadonly(*_, readonly: bool) {
        _.readonly = readonly;
        if (readonly) {
            _.mode_bits &= ~@as(u32, 0o222);
        } else {
            _.mode_bits |= 0o200;
        }
    }

    /// Returns `true` if the permissions mark the file as read-only.
    pub fn isReadonly(): bool {
        return _.readonly;
    }
}

/// File open configuration matching `std::fs::OpenOptions` used internally by `Builder`.
@[derive(Debug, PartialEq, Eq, Copy, Clone)]
pub struct OpenOptions {
    /// Open for reading.
    pub read: bool,
    /// Open for writing.
    pub write: bool,
    /// Open in append-only mode.
    pub append: bool,
    /// Fail atomically if the file already exists (`O_CREAT | O_EXCL`).
    pub create_new: bool,
    /// Unix permission mode bits (`0o600` by default).
    pub mode_bits: u32,

    /// Returns a default `OpenOptions` for exclusive read/write temporary file creation.
    pub static fn new(): OpenOptions {
        return OpenOptions{
            .read = true,
            .write = true,
            .append = false,
            .create_new = true,
            .mode_bits = DEFAULT_FILE_MODE,
        };
    }

    /// Configures append mode and returns the updated `OpenOptions`.
    pub fn withAppend(append_flag: bool): OpenOptions {
        let next = _;
        next.append = append_flag;
        return next;
    }

    /// Configures Unix mode bits and returns the updated `OpenOptions`.
    pub fn withMode(mode_bits: u32): OpenOptions {
        let next = _;
        next.mode_bits = mode_bits;
        return next;
    }
}

// ============================================================================
// Platform Implementation Helpers (1:1 port of file/imp/unix.rs & dir/imp/)
// ============================================================================

/// Creates a new named file atomically with `O_CREAT | O_EXCL | O_RDWR` and specified permissions.
@cfg(FEATURE_UNIX)
fn impCreateNamed(path: string, opts: OpenOptions, perms: Permissions?): std.fs.File ! TempFileError {
    if (FEATURE_WINDOWS) {
        if (p := perms) {
            if (p.isReadonly()) return TempFileError.ReadOnlyNotSupported;
        }
    }
    const mode_val: std.posix.mode_t = if (p := perms) @intCast(p.mode() & 0o777) else @intCast(opts.mode_bits & 0o777);
    let flags: std.posix.O = .{
        .ACCMODE = .RDWR,
        .CREAT = true,
        .EXCL = opts.create_new,
        .APPEND = opts.append,
        .CLOEXEC = true,
    };
    const fd = std.posix.open(path, flags, mode_val) catch |e| return mapPosixError(e);
    return std.fs.File{ .handle = fd };
}

/// Creates a named file and immediately unlinks its directory entry so only the open fd remains.
@cfg(FEATURE_UNIX)
fn impCreateUnlinked(alloc: std.mem.Allocator, path: string): std.fs.File ! TempFileError {
    let owned_abs: ([]u8)? = null;
    defer {
        if (a := owned_abs) unsafe { alloc.free(a); }
    }
    let target_path = path;
    if (!std.fs.path.isAbsolute(path)) {
        const abs = try absolutizeDir(alloc, path);
        owned_abs = abs;
        target_path = abs;
    }
    const f = try impCreateNamed(target_path, OpenOptions.new(), null);
    std.posix.unlink(target_path) catch {};
    return f;
}

/// Creates an anonymous unnamed temporary file in `dir` (Linux `O_TMPFILE` with create+unlink fallback).
@cfg(FEATURE_UNIX)
fn impCreateAnon(alloc: std.mem.Allocator, dir: string): std.fs.File ! TempFileError {
    if (builtin.os.tag == .linux) {
        const tmp_flags: std.posix.O = .{
            .ACCMODE = .RDWR,
            .TMPFILE = true,
            .CLOEXEC = true,
        };
        if (fd := std.posix.open(dir, tmp_flags, DEFAULT_FILE_MODE) catch null) {
            return std.fs.File{ .handle = fd };
        }
    }

    const abs_dir = try absolutizeDir(alloc, dir);
    defer unsafe { alloc.free(abs_dir); }

    let rng = FastRng.new();
    let i: u32 = 0;
    while (i < NUM_RETRIES) : (i += 1) {
        if (FEATURE_GETRANDOM && i == 3) {
            if (seed := FastRng.osSeed()) {
                rng.seed(seed);
            }
        }
        const name = try tmpname(alloc, &rng, DEFAULT_TEMP_PREFIX, "", NUM_RAND_CHARS);
        defer unsafe { alloc.free(name); }
        const full_path = try joinPath(alloc, abs_dir, name);
        defer unsafe { alloc.free(full_path); }

        const f = impCreateUnlinked(alloc, full_path) catch |e| {
            if (e == TempFileError.AlreadyExists || e == TempFileError.AddrInUse) {
                continue;
            }
            return e;
        };
        return f;
    }
    return TempFileError.TooManyTempFiles;
}

/// Reopens `path` and verifies via `fstat` that `(dev, ino)` matches the original open `file`.
@cfg(FEATURE_UNIX)
fn impReopen(file: std.fs.File, path: string): std.fs.File ! TempFileError {
    const flags: std.posix.O = .{
        .ACCMODE = .RDWR,
        .CLOEXEC = true,
    };
    const new_fd = std.posix.open(path, flags, 0) catch |e| return mapPosixError(e);
    const new_file = std.fs.File{ .handle = new_fd };

    const old_stat = std.posix.fstat(file.handle) catch {
        new_file.close();
        return TempFileError.IoFailure;
    };
    const new_stat = std.posix.fstat(new_file.handle) catch {
        new_file.close();
        return TempFileError.IoFailure;
    };
    if (old_stat.dev != new_stat.dev || old_stat.ino != new_stat.ino) {
        new_file.close();
        return TempFileError.FileReplaced;
    }
    return new_file;
}

/// Persists `old_path` to `new_path` atomically; when `overwrite` is `false`, fails if `new_path` exists.
@cfg(FEATURE_UNIX)
fn impPersist(old_path: string, new_path: string, overwrite: bool): void ! TempFileError {
    if (overwrite) {
        std.posix.rename(old_path, new_path) catch |e| return mapPosixError(e);
        return;
    }
    // Atomic noclobber: hard_link fails with EEXIST if new_path already exists, then unlink old_path.
    std.posix.link(old_path, new_path) catch |e| return mapPosixError(e);
    std.posix.unlink(old_path) catch {};
}

/// Marks a temporary file as kept on disk (no-op on Unix; clears `FILE_ATTRIBUTE_TEMPORARY` on Windows).
fn impKeep(path: string): void ! TempFileError {
    * = path;
}

/// Creates a directory at `path` with optional custom Unix `perms`.
@cfg(FEATURE_UNIX)
fn impCreateDir(path: string, perms: Permissions?): void ! TempFileError {
    const mode_val: std.posix.mode_t = if (p := perms) @intCast(p.mode() & 0o777) else @intCast(DEFAULT_DIR_MODE);
    std.posix.mkdir(path, mode_val) catch |e| return mapPosixError(e);
}

/// Removes a directory and all of its contents recursively (`std::fs::remove_dir_all` parity).
fn removeDirAll(path: string): void ! TempFileError {
    if (path.len == 0) return;
    std.fs.cwd().deleteTree(path) catch |e| return mapPosixError(e);
}

// ============================================================================
// Persistence Error Types (1:1 port of tempfile/src/file/mod.rs)
// ============================================================================

/// Error returned when persisting a `TempPath` fails, returning ownership of the `TempPath`.
@[derive(Debug)]
pub struct PathPersistError {
    /// Underlying filesystem error.
    pub error_code: TempFileError,
    /// The `TempPath` whose persistence failed (can be retried or closed).
    pub path: TempPath,

    /// Extracts the underlying `TempFileError`.
    pub fn intoError(): TempFileError {
        return _.error_code;
    }

    /// Consumes the error and returns the unpersisted `TempPath`.
    pub fn intoTempPath(): TempPath {
        return _.path;
    }
}

/// Error returned when persisting a `NamedTempFile` fails, returning ownership of the file.
@[derive(Debug)]
pub struct PersistError {
    /// Underlying filesystem error.
    pub error_code: TempFileError,
    /// The `NamedTempFile` whose persistence failed.
    pub file: NamedTempFile,

    /// Extracts the underlying `TempFileError`.
    pub fn intoError(): TempFileError {
        return _.error_code;
    }

    /// Consumes the error and returns the unpersisted `NamedTempFile`.
    pub fn intoFile(): NamedTempFile {
        return _.file;
    }
}

// ============================================================================
// TempPath (1:1 port of tempfile/src/file/mod.rs)
// ============================================================================

/// A path to a named temporary file without an open file handle.
///
/// The file at `path` is automatically unlinked when `deinit()` or `close()` is
/// called unless `keep()` or `disableCleanup(true)` was invoked.
@[derive(Debug)]
pub struct TempPath {
    alloc: std.mem.Allocator,
    path_buf: []u8,
    disable_cleanup: bool,

    /// Wraps an existing path into a `TempPath` that will be deleted on `deinit()`.
    pub static fn fromPath(alloc: std.mem.Allocator, raw_path: string): TempPath ! TempFileError {
        const dup = unsafe { alloc.dupe(u8, raw_path) } catch return TempFileError.OutOfMemory;
        return TempPath{
            .alloc = alloc,
            .path_buf = dup,
            .disable_cleanup = false,
        };
    }

    /// Wraps an existing path into an absolutized `TempPath` (`TempPath::try_from_path` parity).
    pub static fn tryFromPath(alloc: std.mem.Allocator, raw_path: string): TempPath ! TempFileError {
        const abs = try absolutizeDir(alloc, raw_path);
        return TempPath{
            .alloc = alloc,
            .path_buf = abs,
            .disable_cleanup = false,
        };
    }

    /// Internal constructor taking ownership of an already-allocated absolute path buffer.
    pub static fn fromOwned(alloc: std.mem.Allocator, owned_path: []u8, disable_cleanup: bool): TempPath {
        return TempPath{
            .alloc = alloc,
            .path_buf = owned_path,
            .disable_cleanup = disable_cleanup,
        };
    }

    /// Returns the filesystem path of this temporary file.
    pub fn path(): string {
        return _.path_buf;
    }

    /// Toggles automatic cleanup on `deinit()` (`TempPath::disable_cleanup`).
    pub fn disableCleanup(*_, disable_cleanup: bool) {
        _.disable_cleanup = disable_cleanup;
    }

    /// Returns `true` if automatic cleanup is currently disabled.
    pub fn isCleanupDisabled(): bool {
        return _.disable_cleanup;
    }

    /// Explicitly deletes the temporary file and releases path memory (`TempPath::close`).
    pub fn close(*_): void ! TempFileError {
        if (_.path_buf.len == 0) return;
        let err_opt: TempFileError? = null;
        std.posix.unlink(_.path_buf) catch |e| {
            err_opt = mapPosixError(e);
        };
        unsafe { _.alloc.free(_.path_buf); }
        _.path_buf = "";
        _.disable_cleanup = true;
        if (err := err_opt) return err;
    }

    /// Persists the temporary file to `new_path`, overwriting any existing file (`TempPath::persist`).
    pub fn persist(*_, new_path: string): void ! TempFileError {
        if (_.path_buf.len == 0) return TempFileError.InvalidPath;
        try impPersist(_.path_buf, new_path, true);
        unsafe { _.alloc.free(_.path_buf); }
        _.path_buf = "";
        _.disable_cleanup = true;
    }

    /// Persists the temporary file to `new_path` without overwriting an existing file (`TempPath::persist_noclobber`).
    pub fn persistNoclobber(*_, new_path: string): void ! TempFileError {
        if (_.path_buf.len == 0) return TempFileError.InvalidPath;
        try impPersist(_.path_buf, new_path, false);
        unsafe { _.alloc.free(_.path_buf); }
        _.path_buf = "";
        _.disable_cleanup = true;
    }

    /// Keeps the temporary file at its current path and transfers ownership of the path slice (`TempPath::keep`).
    pub fn keep(*_): ([]u8) ! TempFileError {
        if (_.path_buf.len == 0) return TempFileError.InvalidPath;
        try impKeep(_.path_buf);
        const out = _.path_buf;
        _.path_buf = "";
        _.disable_cleanup = true;
        return out;
    }

    /// Destructor: removes the temporary file if cleanup is enabled and frees the path buffer.
    pub fn deinit(*_) {
        if (_.path_buf.len > 0) {
            if (!_.disable_cleanup) {
                std.posix.unlink(_.path_buf) catch {};
            }
            unsafe { _.alloc.free(_.path_buf); }
            _.path_buf = "";
        }
    }
}

impl TempPathRef for TempPath {
    fn path(): string {
        return _.path();
    }
}

impl TempCleanup for TempPath {
    fn disableCleanup(*_, disable_cleanup: bool) {
        _.disableCleanup(disable_cleanup);
    }

    fn isCleanupDisabled(): bool {
        return _.isCleanupDisabled();
    }
}

// ============================================================================
// NamedTempFile (1:1 port of tempfile/src/file/mod.rs)
// ============================================================================

/// A named temporary file with an open read/write handle and automatic cleanup.
///
/// Mirrors `tempfile::NamedTempFile`.
pub struct NamedTempFile {
    /// Underlying open OS file handle.
    pub file: std.fs.File,
    /// Managed temporary path that unlinks on `close()` / `deinit()`.
    pub temp_path: TempPath,
    /// Tracks whether `file` has already been closed or transferred.
    pub closed: bool,

    /// Creates a new `NamedTempFile` inside `tempDir()`.
    pub static fn new(alloc: std.mem.Allocator): NamedTempFile ! TempFileError {
        return Builder.new().tempfile(alloc);
    }

    /// Creates a new `NamedTempFile` inside `dir`.
    pub static fn newIn(alloc: std.mem.Allocator, dir: string): NamedTempFile ! TempFileError {
        return Builder.new().tempfileIn(alloc, dir);
    }

    /// Creates a new `NamedTempFile` with a custom filename `prefix` inside `tempDir()`.
    pub static fn withPrefix(alloc: std.mem.Allocator, prefix_str: string): NamedTempFile ! TempFileError {
        let b = Builder.new();
        * = b.prefix(prefix_str);
        return b.tempfile(alloc);
    }

    /// Creates a new `NamedTempFile` with a custom filename `prefix` inside `dir`.
    pub static fn withPrefixIn(alloc: std.mem.Allocator, prefix_str: string, dir: string): NamedTempFile ! TempFileError {
        let b = Builder.new();
        * = b.prefix(prefix_str);
        return b.tempfileIn(alloc, dir);
    }

    /// Creates a new `NamedTempFile` with a custom filename `suffix` inside `tempDir()`.
    pub static fn withSuffix(alloc: std.mem.Allocator, suffix_str: string): NamedTempFile ! TempFileError {
        let b = Builder.new();
        * = b.suffix(suffix_str);
        return b.tempfile(alloc);
    }

    /// Creates a new `NamedTempFile` with a custom filename `suffix` inside `dir`.
    pub static fn withSuffixIn(alloc: std.mem.Allocator, suffix_str: string, dir: string): NamedTempFile ! TempFileError {
        let b = Builder.new();
        * = b.suffix(suffix_str);
        return b.tempfileIn(alloc, dir);
    }

    /// Constructs a `NamedTempFile` from an existing file handle and `TempPath`.
    pub static fn fromParts(file: std.fs.File, temp_path: TempPath): NamedTempFile {
        return NamedTempFile{
            .file = file,
            .temp_path = temp_path,
            .closed = false,
        };
    }

    /// Returns the filesystem path of this temporary file.
    pub fn path(): string {
        return _.temp_path.path();
    }

    /// Returns a read-only reference to the underlying `std.fs.File`.
    pub fn asFile(): std.fs.File {
        return _.file;
    }

    /// Returns a pointer to the underlying `std.fs.File`.
    pub fn asFileMut(*_): *std.fs.File {
        return &_.file;
    }

    /// Toggles automatic cleanup when this `NamedTempFile` is destroyed.
    pub fn disableCleanup(*_, disable_cleanup: bool) {
        _.temp_path.disableCleanup(disable_cleanup);
    }

    /// Returns `true` if automatic cleanup is disabled.
    pub fn isCleanupDisabled(): bool {
        return _.temp_path.isCleanupDisabled();
    }

    /// Closes the file handle and deletes the temporary file, reporting any error.
    pub fn close(*_): void ! TempFileError {
        if (!_.closed) {
            _.file.close();
            _.closed = true;
        }
        return _.temp_path.close();
    }

    /// Persists the temporary file to `new_path`, overwriting any existing file.
    /// Returns the open `std.fs.File` handle.
    pub fn persist(*_, new_path: string): std.fs.File ! TempFileError {
        try _.temp_path.persist(new_path);
        const f = _.file;
        _.closed = true;
        return f;
    }

    /// Persists the temporary file to `new_path` without overwriting an existing file.
    /// Returns the open `std.fs.File` handle.
    pub fn persistNoclobber(*_, new_path: string): std.fs.File ! TempFileError {
        try _.temp_path.persistNoclobber(new_path);
        const f = _.file;
        _.closed = true;
        return f;
    }

    /// Keeps the temporary file at its current path, returning ownership of its path slice.
    pub fn keep(*_): ([]u8) ! TempFileError {
        const kept_path = try _.temp_path.keep();
        return kept_path;
    }

    /// Closes the path cleanup (unlinking the file immediately) and returns the open `std.fs.File`.
    pub fn intoFile(*_): std.fs.File {
        _.temp_path.deinit();
        const f = _.file;
        _.closed = true;
        return f;
    }

    /// Closes the open file handle and returns the `TempPath` for later persistence or cleanup.
    pub fn intoTempPath(*_): TempPath {
        if (!_.closed) {
            _.file.close();
            _.closed = true;
        }
        const tp = _.temp_path;
        _.temp_path.path_buf = "";
        _.temp_path.disable_cleanup = true;
        return tp;
    }

    /// Opens a second independent read/write handle to the same temporary file after verifying `(dev, ino)`.
    pub fn reopen(): std.fs.File ! TempFileError {
        return impReopen(_.file, _.temp_path.path());
    }

    /// Reads bytes from the temporary file into `buf`.
    pub fn read(*_, buf: []u8): usize ! TempFileError {
        return _.file.read(buf) catch |e| return mapPosixError(e);
    }

    /// Reads all remaining bytes from the temporary file into a newly allocated buffer.
    pub fn readToEnd(*_, alloc: std.mem.Allocator, max_bytes: usize): ([]u8) ! TempFileError {
        return _.file.readToEndAlloc(alloc, max_bytes) catch |e| return mapPosixError(e);
    }

    /// Writes bytes from `buf` into the temporary file.
    pub fn write(*_, buf: []const u8): usize ! TempFileError {
        return _.file.write(buf) catch |e| return mapPosixError(e);
    }

    /// Writes all bytes from `buf` into the temporary file.
    pub fn writeAll(*_, buf: []const u8): void ! TempFileError {
        _.file.writeAll(buf) catch |e| return mapPosixError(e);
    }

    /// Syncs/flushes buffered OS writes for this file.
    pub fn flush(*_): void ! TempFileError {
        _.file.sync() catch |e| return mapPosixError(e);
    }

    /// Seeks the file cursor according to `pos` and returns the new byte offset.
    pub fn seek(*_, pos: SeekFrom): u64 ! TempFileError {
        match (pos) {
            .Start => |off| {
                _.file.seekTo(off) catch |e| return mapPosixError(e);
            },
            .End => |off| {
                _.file.seekFromEnd(off) catch |e| return mapPosixError(e);
            },
            .Current => |off| {
                _.file.seekBy(off) catch |e| return mapPosixError(e);
            },
        }
        return _.file.getPos() catch |e| return mapPosixError(e);
    }

    /// Truncates or extends the temporary file to `size` bytes.
    pub fn setLen(*_, size: u64): void ! TempFileError {
        _.file.setEndPos(size) catch |e| return mapPosixError(e);
    }

    /// Destructor: closes the file handle (if still open) and cleans up the `TempPath`.
    pub fn deinit(*_) {
        if (!_.closed) {
            _.file.close();
            _.closed = true;
        }
        _.temp_path.deinit();
    }
}

impl TempPathRef for NamedTempFile {
    fn path(): string {
        return _.path();
    }
}

impl TempCleanup for NamedTempFile {
    fn disableCleanup(*_, disable_cleanup: bool) {
        _.disableCleanup(disable_cleanup);
    }

    fn isCleanupDisabled(): bool {
        return _.isCleanupDisabled();
    }
}

impl TempStream for NamedTempFile {
    fn read(*_, buf: []u8): usize ! TempFileError {
        return _.read(buf);
    }

    fn write(*_, buf: []const u8): usize ! TempFileError {
        return _.write(buf);
    }

    fn flush(*_): void ! TempFileError {
        return _.flush();
    }

    fn seek(*_, pos: SeekFrom): u64 ! TempFileError {
        return _.seek(pos);
    }
}

// ============================================================================
// TempDir (1:1 port of tempfile/src/dir/mod.rs)
// ============================================================================

/// A directory in the filesystem that is automatically deleted recursively when destroyed.
///
/// Mirrors `tempfile::TempDir`.
@[derive(Debug)]
pub struct TempDir {
    alloc: std.mem.Allocator,
    path_buf: []u8,
    disable_cleanup: bool,

    /// Creates a new `TempDir` inside `tempDir()`.
    pub static fn new(alloc: std.mem.Allocator): TempDir ! TempFileError {
        return Builder.new().tempdir(alloc);
    }

    /// Creates a new `TempDir` inside `dir`.
    pub static fn newIn(alloc: std.mem.Allocator, dir: string): TempDir ! TempFileError {
        return Builder.new().tempdirIn(alloc, dir);
    }

    /// Creates a new `TempDir` with a custom `prefix` inside `tempDir()`.
    pub static fn withPrefix(alloc: std.mem.Allocator, prefix_str: string): TempDir ! TempFileError {
        let b = Builder.new();
        * = b.prefix(prefix_str);
        return b.tempdir(alloc);
    }

    /// Creates a new `TempDir` with a custom `prefix` inside `dir`.
    pub static fn withPrefixIn(alloc: std.mem.Allocator, prefix_str: string, dir: string): TempDir ! TempFileError {
        let b = Builder.new();
        * = b.prefix(prefix_str);
        return b.tempdirIn(alloc, dir);
    }

    /// Creates a new `TempDir` with a custom `suffix` inside `tempDir()`.
    pub static fn withSuffix(alloc: std.mem.Allocator, suffix_str: string): TempDir ! TempFileError {
        let b = Builder.new();
        * = b.suffix(suffix_str);
        return b.tempdir(alloc);
    }

    /// Creates a new `TempDir` with a custom `suffix` inside `dir`.
    pub static fn withSuffixIn(alloc: std.mem.Allocator, suffix_str: string, dir: string): TempDir ! TempFileError {
        let b = Builder.new();
        * = b.suffix(suffix_str);
        return b.tempdirIn(alloc, dir);
    }

    /// Returns the filesystem path of this temporary directory.
    pub fn path(): string {
        return _.path_buf;
    }

    /// Deprecated alias for `TempDir.keep()` (`TempDir::into_path` parity).
    pub fn intoPath(*_): []u8 {
        return _.keep();
    }

    /// Persists the temporary directory on disk and transfers ownership of its path slice (`TempDir::keep`).
    pub fn keep(*_): []u8 {
        _.disable_cleanup = true;
        const out = _.path_buf;
        _.path_buf = "";
        return out;
    }

    /// Disables or re-enables automatic recursive deletion on `deinit()`.
    pub fn disableCleanup(*_, disable_cleanup: bool) {
        _.disable_cleanup = disable_cleanup;
    }

    /// Returns `true` if automatic cleanup is disabled.
    pub fn isCleanupDisabled(): bool {
        return _.disable_cleanup;
    }

    /// Explicitly deletes the directory and all its contents, returning any I/O error (`TempDir::close`).
    pub fn close(*_): void ! TempFileError {
        if (_.path_buf.len == 0) return;
        const res = removeDirAll(_.path_buf);
        unsafe { _.alloc.free(_.path_buf); }
        _.path_buf = "";
        _.disable_cleanup = true;
        return res;
    }

    /// Destructor: recursively removes the directory unless cleanup is disabled, and frees path memory.
    pub fn deinit(*_) {
        if (_.path_buf.len > 0) {
            if (!_.disable_cleanup) {
                removeDirAll(_.path_buf) catch {};
            }
            unsafe { _.alloc.free(_.path_buf); }
            _.path_buf = "";
        }
    }
}

impl TempPathRef for TempDir {
    fn path(): string {
        return _.path();
    }
}

impl TempCleanup for TempDir {
    fn disableCleanup(*_, disable_cleanup: bool) {
        _.disableCleanup(disable_cleanup);
    }

    fn isCleanupDisabled(): bool {
        return _.isCleanupDisabled();
    }
}

/// Creates a new temporary directory inside `tempDir()` (`tempfile::tempdir`).
pub fn tempdir(alloc: std.mem.Allocator): TempDir ! TempFileError {
    return TempDir.new(alloc);
}

/// Creates a new temporary directory inside `dir` (`tempfile::tempdir_in`).
pub fn tempdirIn(alloc: std.mem.Allocator, dir: string): TempDir ! TempFileError {
    return TempDir.newIn(alloc, dir);
}

// ============================================================================
// Unnamed Temporary Files (1:1 port of tempfile/src/file/mod.rs)
// ============================================================================

/// Creates a new anonymous temporary file inside `tempDir()` (`tempfile::tempfile`).
///
/// The file is unlinked immediately on creation (or opened with `O_TMPFILE` on Linux)
/// so the OS automatically reclaims disk space when the file handle is closed.
pub fn tempfile(alloc: std.mem.Allocator): std.fs.File ! TempFileError {
    return tempfileIn(alloc, tempDir());
}

/// Creates a new anonymous temporary file inside `dir` (`tempfile::tempfile_in`).
pub fn tempfileIn(alloc: std.mem.Allocator, dir: string): std.fs.File ! TempFileError {
    return impCreateAnon(alloc, dir);
}

// ============================================================================
// Builder (1:1 port of tempfile/src/lib.rs)
// ============================================================================

/// Configurable builder for creating customized `NamedTempFile` and `TempDir` instances.
///
/// Mirrors `tempfile::Builder`.
@[derive(Debug, PartialEq, Eq, Copy, Clone)]
pub struct Builder {
    /// Number of random alphanumeric characters in the generated name (default: `6`).
    pub random_len: usize,
    /// Custom filename prefix (default: `".tmp"`).
    pub prefix_str: string,
    /// Custom filename suffix (default: `""`).
    pub suffix_str: string,
    /// Whether to open created files in append-only mode (default: `false`).
    pub append_mode: bool,
    /// Optional custom permissions for created files/directories.
    pub perms: Permissions?,
    /// Whether to suppress automatic cleanup on drop/deinit (default: `false`).
    pub disable_cleanup: bool,

    /// Returns a `Builder` initialized with default settings.
    pub static fn default(): Builder {
        return Builder{
            .random_len = NUM_RAND_CHARS,
            .prefix_str = DEFAULT_TEMP_PREFIX,
            .suffix_str = "",
            .append_mode = false,
            .perms = null,
            .disable_cleanup = false,
        };
    }

    /// Creates a new `Builder` (`Builder::new`).
    pub static fn new(): Builder {
        return Builder.default();
    }

    /// Sets a custom filename prefix.
    pub fn prefix(*_, prefix_str: string): *Builder {
        _.prefix_str = prefix_str;
        return _;
    }

    /// Sets a custom filename suffix.
    pub fn suffix(*_, suffix_str: string): *Builder {
        _.suffix_str = suffix_str;
        return _;
    }

    /// Sets the number of random alphanumeric bytes in the generated filename.
    pub fn randBytes(*_, rand: usize): *Builder {
        _.random_len = rand;
        return _;
    }

    /// Configures whether the created file is opened in append-only mode.
    pub fn append(*_, append_mode: bool): *Builder {
        _.append_mode = append_mode;
        return _;
    }

    /// Sets custom `Permissions` for the newly created temporary file or directory.
    pub fn permissions(*_, perms: Permissions): *Builder {
        _.perms = perms;
        return _;
    }

    /// Disables automatic cleanup when the created `NamedTempFile` or `TempDir` is destroyed.
    pub fn disableCleanup(*_, disable_cleanup: bool): *Builder {
        _.disable_cleanup = disable_cleanup;
        return _;
    }

    /// Deprecated alias for `Builder.disableCleanup()`.
    pub fn keep(*_, keep_flag: bool): *Builder {
        return _.disableCleanup(keep_flag);
    }

    /// Creates a `NamedTempFile` inside `tempDir()`.
    pub fn tempfile(alloc: std.mem.Allocator): NamedTempFile ! TempFileError {
        return _.tempfileIn(alloc, tempDir());
    }

    /// Creates a `NamedTempFile` inside `dir` with collision retry and OS-entropy reseeding.
    pub fn tempfileIn(alloc: std.mem.Allocator, dir: string): NamedTempFile ! TempFileError {
        const abs_dir = try absolutizeDir(alloc, dir);
        defer unsafe { alloc.free(abs_dir); }

        const num_retries: u32 = if (_.random_len != 0) NUM_RETRIES else 1;
        const opts = OpenOptions.new().withAppend(_.append_mode);
        let rng = FastRng.new();

        let i: u32 = 0;
        while (i < num_retries) : (i += 1) {
            if (FEATURE_GETRANDOM && i == 3) {
                if (seed := FastRng.osSeed()) {
                    rng.seed(seed);
                }
            }
            const name = try tmpname(alloc, &rng, _.prefix_str, _.suffix_str, _.random_len);
            defer unsafe { alloc.free(name); }
            const full_path = try joinPath(alloc, abs_dir, name);

            const file = impCreateNamed(full_path, opts, _.perms) catch |e| {
                unsafe { alloc.free(full_path); }
                if ((e == TempFileError.AlreadyExists || e == TempFileError.AddrInUse) && num_retries > 1) {
                    continue;
                }
                return e;
            };
            const tp = TempPath.fromOwned(alloc, full_path, _.disable_cleanup);
            return NamedTempFile.fromParts(file, tp);
        }
        return TempFileError.TooManyTempFiles;
    }

    /// Creates a `TempDir` inside `tempDir()`.
    pub fn tempdir(alloc: std.mem.Allocator): TempDir ! TempFileError {
        return _.tempdirIn(alloc, tempDir());
    }

    /// Creates a `TempDir` inside `dir` with collision retry and OS-entropy reseeding.
    pub fn tempdirIn(alloc: std.mem.Allocator, dir: string): TempDir ! TempFileError {
        const abs_dir = try absolutizeDir(alloc, dir);
        defer unsafe { alloc.free(abs_dir); }

        const num_retries: u32 = if (_.random_len != 0) NUM_RETRIES else 1;
        let rng = FastRng.new();

        let i: u32 = 0;
        while (i < num_retries) : (i += 1) {
            if (FEATURE_GETRANDOM && i == 3) {
                if (seed := FastRng.osSeed()) {
                    rng.seed(seed);
                }
            }
            const name = try tmpname(alloc, &rng, _.prefix_str, _.suffix_str, _.random_len);
            defer unsafe { alloc.free(name); }
            const full_path = try joinPath(alloc, abs_dir, name);

            impCreateDir(full_path, _.perms) catch |e| {
                unsafe { alloc.free(full_path); }
                if ((e == TempFileError.AlreadyExists || e == TempFileError.AddrInUse) && num_retries > 1) {
                    continue;
                }
                return e;
            };
            return TempDir{
                .alloc = alloc,
                .path_buf = full_path,
                .disable_cleanup = _.disable_cleanup,
            };
        }
        return TempFileError.TooManyTempFiles;
    }

    /// Creates a custom temporary resource inside `tempDir()` using callback `factory` (`Builder::make`).
    pub fn make(alloc: std.mem.Allocator, factory: *const fn(path: string): std.fs.File ! TempFileError): NamedTempFile ! TempFileError {
        return _.makeIn(alloc, tempDir(), factory);
    }

    /// Creates a custom temporary resource inside `dir` using callback `factory` (`Builder::make_in`).
    pub fn makeIn(alloc: std.mem.Allocator, dir: string, factory: *const fn(path: string): std.fs.File ! TempFileError): NamedTempFile ! TempFileError {
        const abs_dir = try absolutizeDir(alloc, dir);
        defer unsafe { alloc.free(abs_dir); }

        const num_retries: u32 = if (_.random_len != 0) NUM_RETRIES else 1;
        let rng = FastRng.new();

        let i: u32 = 0;
        while (i < num_retries) : (i += 1) {
            if (FEATURE_GETRANDOM && i == 3) {
                if (seed := FastRng.osSeed()) {
                    rng.seed(seed);
                }
            }
            const name = try tmpname(alloc, &rng, _.prefix_str, _.suffix_str, _.random_len);
            defer unsafe { alloc.free(name); }
            const full_path = try joinPath(alloc, abs_dir, name);

            const file = factory(full_path) catch |e| {
                unsafe { alloc.free(full_path); }
                if ((e == TempFileError.AlreadyExists || e == TempFileError.AddrInUse) && num_retries > 1) {
                    continue;
                }
                return e;
            };
            const tp = TempPath.fromOwned(alloc, full_path, _.disable_cleanup);
            return NamedTempFile.fromParts(file, tp);
        }
        return TempFileError.TooManyTempFiles;
    }
}

// ============================================================================
// SpooledTempFile (1:1 port of tempfile/src/spooled.rs)
// ============================================================================

/// Backing storage state for `SpooledTempFile` (`tempfile::SpooledData`).
@[derive(Debug, PartialEq, Eq, Copy, Clone)]
pub enum SpooledState {
    /// Data currently resides in the in-memory byte buffer.
    InMemory,
    /// Data has been rolled over to an anonymous on-disk temporary file.
    OnDisk,
}

/// Temporary file that keeps data in memory until `max_size` is exceeded, then
/// transparently rolls over to an unnamed temporary file on disk.
///
/// Mirrors `tempfile::SpooledTempFile`.
pub struct SpooledTempFile {
    alloc: std.mem.Allocator,
    max_size: usize,
    dir: ([]u8)?,
    state: SpooledState,
    mem_buf: OwnedBytes,
    cursor: usize,
    disk_file: std.fs.File?,

    /// Constructs a new `SpooledTempFile` backed by `tempDir()` upon rollover.
    pub static fn new(alloc: std.mem.Allocator, max_size: usize): SpooledTempFile {
        return SpooledTempFile{
            .alloc = alloc,
            .max_size = max_size,
            .dir = null,
            .state = SpooledState.InMemory,
            .mem_buf = OwnedBytes.init(alloc),
            .cursor = 0,
            .disk_file = null,
        };
    }

    /// Constructs a new `SpooledTempFile` backed by a specific `dir` upon rollover.
    pub static fn newIn(alloc: std.mem.Allocator, max_size: usize, dir_path: string): SpooledTempFile ! TempFileError {
        const dup = unsafe { alloc.dupe(u8, dir_path) } catch return TempFileError.OutOfMemory;
        return SpooledTempFile{
            .alloc = alloc,
            .max_size = max_size,
            .dir = dup,
            .state = SpooledState.InMemory,
            .mem_buf = OwnedBytes.init(alloc),
            .cursor = 0,
            .disk_file = null,
        };
    }

    /// Returns `true` if the data has been rolled over to disk (`SpooledTempFile::is_rolled`).
    pub fn isRolled(): bool {
        return _.state == SpooledState.OnDisk;
    }

    /// Returns the current `SpooledState` (`InMemory` or `OnDisk`).
    pub fn storageState(): SpooledState {
        return _.state;
    }

    /// Returns the current read/write cursor position (for in-memory state).
    pub fn position(): u64 {
        if (f := _.disk_file) {
            return f.getPos() catch 0;
        }
        return @intCast(_.cursor);
    }

    /// Forces rollover from in-memory buffer to an anonymous on-disk temporary file (`SpooledTempFile::roll`).
    /// No-op if already rolled over.
    pub fn roll(*_): void ! TempFileError {
        if (_.state == SpooledState.OnDisk) return;

        let f = if (d := _.dir) (try tempfileIn(_.alloc, d)) else (try tempfile(_.alloc));
        errdefer f.close();

        if (_.mem_buf.length() > 0) {
            f.writeAll(_.mem_buf.asSlice()) catch |e| return mapPosixError(e);
        }
        f.seekTo(@intCast(_.cursor)) catch |e| return mapPosixError(e);

        _.mem_buf.deinit();
        _.mem_buf = OwnedBytes.init(_.alloc);
        _.disk_file = f;
        _.state = SpooledState.OnDisk;
    }

    /// Truncates or extends the spooled file to `size` bytes, rolling to disk if `size > max_size`.
    pub fn setLen(*_, size: u64): void ! TempFileError {
        if (size > @as(u64, @intCast(_.max_size))) {
            try _.roll();
        }
        if (f := _.disk_file) {
            f.setEndPos(size) catch |e| return mapPosixError(e);
            return;
        }
        const target_len: usize = @intCast(size);
        const cur_len = _.mem_buf.length();
        if (target_len > cur_len) {
            _.mem_buf.reserve(target_len - cur_len) catch return TempFileError.OutOfMemory;
            let k = cur_len;
            while (k < target_len) : (k += 1) {
                _.mem_buf.appendByte(0) catch return TempFileError.OutOfMemory;
            }
        } else {
            _.mem_buf.len = target_len;
            _.mem_buf.items = _.mem_buf.buf[0..target_len];
        }
    }

    /// Converts into an unnamed on-disk `std.fs.File`, rolling over if still in memory (`SpooledTempFile::into_file`).
    pub fn intoFile(*_): std.fs.File ! TempFileError {
        try _.roll();
        if (f := _.disk_file) {
            _.disk_file = null;
            if (d := _.dir) {
                unsafe { _.alloc.free(d); }
                _.dir = null;
            }
            return f;
        }
        return TempFileError.IoFailure;
    }

    /// Reads up to `buf.len` bytes into `buf` (`Read::read` parity).
    pub fn read(*_, buf: []u8): usize ! TempFileError {
        if (f := _.disk_file) {
            return f.read(buf) catch |e| return mapPosixError(e);
        }
        const slice = _.mem_buf.asSlice();
        if (_.cursor >= slice.len) return 0;
        const avail = slice.len - _.cursor;
        const n = if (buf.len < avail) buf.len else avail;
        @memcpy(buf[0..n], slice[_.cursor .. _.cursor + n]);
        _.cursor += n;
        return n;
    }

    /// Reads exactly `buf.len` bytes or returns `TempFileError.UnexpectedEof` (`Read::read_exact`).
    pub fn readExact(*_, buf: []u8): void ! TempFileError {
        let filled: usize = 0;
        while (filled < buf.len) {
            const n = try _.read(buf[filled..]);
            if (n == 0) return TempFileError.UnexpectedEof;
            filled += n;
        }
    }

    /// Reads all remaining bytes from the current cursor position into a newly allocated slice.
    pub fn readToEnd(*_, alloc: std.mem.Allocator): ([]u8) ! TempFileError {
        if (f := _.disk_file) {
            return f.readToEndAlloc(alloc, 64 * 1024 * 1024) catch |e| return mapPosixError(e);
        }
        const cur_slice = _.mem_buf.asSlice();
        if (_.cursor >= cur_slice.len) {
            return unsafe { alloc.alloc(u8, 0) } catch return TempFileError.OutOfMemory;
        }
        const slice = cur_slice[_.cursor..];
        const out = unsafe { alloc.dupe(u8, slice) } catch return TempFileError.OutOfMemory;
        _.cursor = cur_slice.len;
        return out;
    }

    /// Writes `buf`, rolling over to disk automatically if `cursor + buf.len > max_size` (`Write::write`).
    pub fn write(*_, buf: []const u8): usize ! TempFileError {
        if (_.state == SpooledState.InMemory) {
            const end_pos = _.cursor + buf.len;
            if (end_pos > _.max_size) {
                try _.roll();
            }
        }
        if (f := _.disk_file) {
            return f.write(buf) catch |e| return mapPosixError(e);
        }
        const end_pos = _.cursor + buf.len;
        if (end_pos > _.mem_buf.length()) {
            const old_len = _.mem_buf.length();
            _.mem_buf.reserve(end_pos - old_len) catch return TempFileError.OutOfMemory;
            let k = old_len;
            while (k < end_pos) : (k += 1) {
                _.mem_buf.appendByte(0) catch return TempFileError.OutOfMemory;
            }
        }
        @memcpy(_.mem_buf.asMutSlice()[_.cursor..end_pos], buf);
        _.cursor = end_pos;
        return buf.len;
    }

    /// Writes all bytes from `buf` into the spooled file.
    pub fn writeAll(*_, buf: []const u8): void ! TempFileError {
        let written: usize = 0;
        while (written < buf.len) {
            const n = try _.write(buf[written..]);
            if (n == 0) return TempFileError.IoFailure;
            written += n;
        }
    }

    /// Flushes buffered data (syncs if rolled to disk; no-op in memory).
    pub fn flush(*_): void ! TempFileError {
        if (f := _.disk_file) {
            f.sync() catch |e| return mapPosixError(e);
        }
    }

    /// Repositions the cursor according to `pos` and returns the new offset (`Seek::seek`).
    pub fn seek(*_, pos: SeekFrom): u64 ! TempFileError {
        if (f := _.disk_file) {
            match (pos) {
                .Start => |off| {
                    f.seekTo(off) catch |e| return mapPosixError(e);
                },
                .End => |off| {
                    f.seekFromEnd(off) catch |e| return mapPosixError(e);
                },
                .Current => |off| {
                    f.seekBy(off) catch |e| return mapPosixError(e);
                },
            }
            return f.getPos() catch |e| return mapPosixError(e);
        }

        const base_signed: i64 = match (pos) {
            .Start => |off| @intCast(off),
            .End => |off| @as(i64, @intCast(_.mem_buf.length())) + off,
            .Current => |off| @as(i64, @intCast(_.cursor)) + off,
        };
        if (base_signed < 0) return TempFileError.InvalidSeek;
        _.cursor = @intCast(base_signed);
        return @intCast(_.cursor);
    }

    /// Releases in-memory buffers, directory path copy, and closes any on-disk temporary file.
    pub fn deinit(*_) {
        _.mem_buf.deinit();
        _.mem_buf = OwnedBytes.init(_.alloc);
        if (f := _.disk_file) {
            f.close();
            _.disk_file = null;
        }
        if (d := _.dir) {
            unsafe { _.alloc.free(d); }
            _.dir = null;
        }
    }
}

impl TempStream for SpooledTempFile {
    fn read(*_, buf: []u8): usize ! TempFileError {
        return _.read(buf);
    }

    fn write(*_, buf: []const u8): usize ! TempFileError {
        return _.write(buf);
    }

    fn flush(*_): void ! TempFileError {
        return _.flush();
    }

    fn seek(*_, pos: SeekFrom): u64 ! TempFileError {
        return _.seek(pos);
    }
}

/// Creates a new `SpooledTempFile` that spills to `tempDir()` once `max_size` bytes are exceeded (`tempfile::spooled_tempfile`).
pub fn spooledTempfile(alloc: std.mem.Allocator, max_size: usize): SpooledTempFile {
    return SpooledTempFile.new(alloc, max_size);
}

/// Creates a new `SpooledTempFile` that spills to `dir` once `max_size` bytes are exceeded (`tempfile::spooled_tempfile_in`).
pub fn spooledTempfileIn(alloc: std.mem.Allocator, max_size: usize, dir: string): SpooledTempFile ! TempFileError {
    return SpooledTempFile.newIn(alloc, max_size, dir);
}
