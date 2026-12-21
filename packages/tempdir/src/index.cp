// Source: crates.io/tempdir@0.3.7 (https://github.com/rust-lang/tempdir, MIT/Apache-2.0) | Upstream LOC: 360 -> CP LOC: 303 (84.2%)

//! Temporary directories of files.
//!
//! The `TempDir` type creates a directory on the file system that
//! is deleted once it is closed or deinitialized. At construction, the
//! `TempDir` creates a new directory with a randomly generated name
//! and a prefix of your choosing.
//!
//! # Examples
//!
//! ```cp
//! import { TempDir } from "tempdir";
//!
//! let tmp_dir = try TempDir.new(alloc, "example");
//! defer tmp_dir.deinit();
//! const dir_path = tmp_dir.path();
//! // Work inside `dir_path`, then explicitly `try tmp_dir.close()` or let `defer` clean up.
//! ```

const std = @import("std");
import { osTmpdir } from "os-tmpdir";

/// Errors returned by `TempDir` creation and cleanup operations.
pub const TempDirError = error{
    /// Exceeded `NUM_RETRIES` attempts without finding an unused directory name.
    TooManyTemporaryDirectories,
    /// Underlying filesystem directory creation failed.
    CreateDirFailed,
    /// Underlying filesystem recursive removal failed.
    RemoveDirFailed,
    /// Failed to resolve the current working directory for a relative base path.
    CurrentDirFailed,
    /// Failed to allocate memory for path buffers.
    OutOfMemory,
    /// `TempDir` has already been closed or consumed via `intoPath()`.
    AlreadyConsumed,
};

/// How many times should we (re)try finding an unused random name?
/// Mirrors upstream `NUM_RETRIES: u32 = 1 << 31`.
pub const NUM_RETRIES: u32 = 1 << 31;

/// How many characters should we include in a random directory name?
/// Mirrors upstream `NUM_RAND_CHARS: usize = 12`.
pub const NUM_RAND_CHARS: usize = 12;

/// ASCII alphanumeric character table matching Rust `rand::Rng::gen_ascii_chars`.
const ASCII_ALNUM: []const u8 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

/// Monotonic seed counter mixed with clock entropy so rapid successive calls
/// within the same tick always produce distinct pseudo-random suffixes.
let global_seed_counter: u64 = 0x9E3779B97F4A7C15;

fn getIo() -> std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

fn nextSeed() -> u64 {
    global_seed_counter +%= 0x517CC1B727220A95;
    let seed: u64 = global_seed_counter;
    const io = getIo();
    const ts = std.Io.Clock.real.now(io);
    const ns: u64 = @bitCast(@as(i64, @truncate(ts.nanoseconds)));
    seed ^= ns;
    seed ^= (ns << 17) | (ns >> 47);
    // SplitMix64 finalizer for thorough avalanche mixing.
    seed = (seed ^ (seed >> 30)) *% 0xBF58476D1CE4E5B9;
    seed = (seed ^ (seed >> 27)) *% 0x94D049BB133111EB;
    return seed ^ (seed >> 31);
}

/// Generates `NUM_RAND_CHARS` random ASCII alphanumeric characters into `out`.
pub fn fillRandSuffix(prng: *std.Random.DefaultPrng, out: *[NUM_RAND_CHARS]u8) {
    const rng = prng.random();
    for (i of 0..NUM_RAND_CHARS) {
        const idx = rng.uintLessThan(usize, ASCII_ALNUM.len);
        out.*[i] = ASCII_ALNUM[idx];
    }
}

/// Formats the leaf directory name from `prefix` and `suffix`.
///
/// If `prefix` is non-empty, produces `"{prefix}.{suffix}"`.
/// If `prefix` is empty, returns `suffix` directly so the directory does not
/// start with a leading dot (which would make it hidden on Unix systems).
pub fn formatLeafName(allocator: std.mem.Allocator, prefix: []const u8, suffix: []const u8) -> TempDirError![]u8 {
    if (prefix.len > 0) {
        return std.fmt.allocPrint(allocator, "{s}.{s}", .{ prefix, suffix }) catch return TempDirError.OutOfMemory;
    }
    return unsafe { allocator.dupe(u8, suffix) } catch return TempDirError.OutOfMemory;
}

/// Recursively removes a directory and all of its contents.
///
/// Mirrors upstream `remove_dir_all::remove_dir_all`.
pub fn removeDirAll(dir_path: []const u8) -> TempDirError!void {
    const io = getIo();
    std.Io.Dir.deleteTree(.cwd(), io, dir_path) catch return TempDirError.RemoveDirFailed;
}

/// Resolves `base_dir` to an absolute path if it is relative, returning an owned slice.
fn resolveBaseDir(allocator: std.mem.Allocator, base_dir: []const u8) -> TempDirError![]u8 {
    if (std.fs.path.isAbsolute(base_dir)) {
        return unsafe { allocator.dupe(u8, base_dir) } catch return TempDirError.OutOfMemory;
    }
    const io = getIo();
    let cwd_buf: [std.fs.max_path_bytes]u8 = undefined;
    const cwd_len = std.Io.Dir.realPath(.cwd(), io, &cwd_buf) catch return TempDirError.CurrentDirFailed;
    const cwd_slice = cwd_buf[0..cwd_len];
    const parts: [2][]const u8 = [cwd_slice, base_dir];
    return std.fs.path.join(allocator, &parts) catch return TempDirError.OutOfMemory;
}

/// A directory in the filesystem that is automatically deleted when
/// it is closed or deinitialized.
///
/// The `TempDir` type creates a directory on the file system that
/// is deleted once `close()` or `deinit()` is called. At construction,
/// `TempDir` creates a new directory with a randomly generated name
/// and a prefix of your choosing.
///
/// The default constructor, `TempDir.new`, creates directories in
/// the location returned by `osTmpdir()`, but `TempDir` can be
/// configured to manage a temporary directory in any location by
/// constructing with `TempDir.newIn`.
///
/// After creating a `TempDir`, work with the file system by doing
/// standard filesystem operations on its path, which can be retrieved
/// with `TempDir.path()`. Once `deinit()` runs, the directory at the
/// path will be deleted, along with any files and directories it
/// contains. The `deinit()` destructor silently ignores any errors
/// in deleting the directory; to instead handle errors call
/// `TempDir.close()`.
///
/// Note that if the program exits before `deinit()` runs (e.g. via
/// process exit or fatal signal), the temporary directory will not
/// be deleted.
pub struct TempDir {
    allocator: std.mem.Allocator,
    dir_path: ([]u8)?,

    /// Attempts to make a temporary directory inside of `osTmpdir()` whose
    /// name will have the prefix `prefix`. The directory and everything
    /// inside it will be automatically deleted once the returned `TempDir`
    /// is closed or deinitialized.
    ///
    /// # Errors
    ///
    /// If the directory cannot be created, returns a `TempDirError`.
    pub static fn new(allocator: std.mem.Allocator, prefix: []const u8) -> TempDirError!TempDir {
        const sys_tmp = osTmpdir(allocator) catch return TempDirError.OutOfMemory;
        defer { unsafe { allocator.free(sys_tmp); } }
        return TempDir.newIn(allocator, sys_tmp, prefix);
    }

    /// Attempts to make a temporary directory inside of `tmpdir` whose
    /// name will have the prefix `prefix`. The directory and everything
    /// inside it will be automatically deleted once the returned `TempDir`
    /// is closed or deinitialized.
    ///
    /// If `tmpdir` is a relative path, it is resolved against the current
    /// working directory so that subsequent `chdir` calls do not affect
    /// cleanup.
    ///
    /// # Errors
    ///
    /// If the directory cannot be created, returns a `TempDirError`.
    pub static fn newIn(allocator: std.mem.Allocator, tmpdir: []const u8, prefix: []const u8) -> TempDirError!TempDir {
        return TempDir.newInWithRetries(allocator, tmpdir, prefix, NUM_RETRIES);
    }

    /// Configurable retry variant of `newIn` (useful for deterministic retry limit testing).
    pub static fn newInWithRetries(
        allocator: std.mem.Allocator,
        tmpdir: []const u8,
        prefix: []const u8,
        max_retries: u32,
    ) -> TempDirError!TempDir {
        const abs_base = try resolveBaseDir(allocator, tmpdir);
        defer { unsafe { allocator.free(abs_base); } }

        const io = getIo();
        let prng = std.Random.DefaultPrng.init(nextSeed());
        let suffix_buf: [NUM_RAND_CHARS]u8 = undefined;

        let attempt: u32 = 0;
        while (attempt < max_retries) {
            attempt += 1;
            fillRandSuffix(&prng, &suffix_buf);
            const leaf = try formatLeafName(allocator, prefix, &suffix_buf);
            defer { unsafe { allocator.free(leaf); } }

            const parts: [2][]const u8 = [abs_base, leaf];
            const full_path = std.fs.path.join(allocator, &parts) catch {
                return TempDirError.OutOfMemory;
            };

            let created = true;
            std.Io.Dir.createDir(.cwd(), io, full_path, .default_dir) catch |e| {
                unsafe { allocator.free(full_path); }
                if (e == error.PathAlreadyExists) {
                    created = false;
                } else {
                    return TempDirError.CreateDirFailed;
                }
            };
            if (created) {
                return TempDir {
                    allocator: allocator,
                    dir_path: full_path,
                };
            }
        }

        return TempDirError.TooManyTemporaryDirectories;
    }

    /// Accesses the path to the temporary directory.
    ///
    /// Panics if the `TempDir` has already been closed or consumed via `intoPath()`.
    pub fn path() -> []const u8 {
        return _.dir_path.?;
    }

    /// Returns the path if still owned, or `null` if already closed/consumed.
    pub fn tryPath() -> ([]const u8)? {
        if (p := _.dir_path) {
            return p;
        }
        return null;
    }

    /// Alias mirroring Rust `AsRef<Path> for TempDir`.
    pub fn asRef() -> []const u8 {
        return _.path();
    }

    /// Unwraps the owned path contained in the `TempDir` and returns it.
    ///
    /// This consumes the `TempDir` without deleting the directory represented
    /// by the returned path. The caller becomes responsible for freeing the
    /// returned slice with the same allocator and removing the directory.
    pub fn intoPath(*_) -> []u8 {
        const owned = _.dir_path.?;
        _.dir_path = null;
        return owned;
    }

    /// Closes and removes the temporary directory, returning any error.
    ///
    /// Although `TempDir.deinit()` removes the directory automatically,
    /// `deinit()` silently ignores errors. To detect errors cleaning up
    /// the temporary directory, call `close()` instead.
    pub fn close(*_) -> TempDirError!void {
        const p = _.dir_path orelse return TempDirError.AlreadyConsumed;
        // Prevent `deinit()` from attempting to remove the directory a second time.
        _.dir_path = null;
        defer { unsafe { _.allocator.free(p); } }
        try removeDirAll(p);
    }

    /// Formats a debug representation matching Rust's `fmt::Debug for TempDir`:
    /// `TempDir { path: "<path>" }`.
    pub fn debugString(allocator: std.mem.Allocator) -> TempDirError![]u8 {
        const p = _.dir_path orelse "<consumed>";
        return std.fmt.allocPrint(allocator, "TempDir {{ path: \"{s}\" }}", .{p}) catch {
            return TempDirError.OutOfMemory;
        };
    }

    /// Joins a relative sub-path onto this temporary directory's path.
    ///
    /// Convenience helper equivalent to `tmp_dir.path().join(subpath)` in Rust.
    pub fn join(subpath: []const u8) -> TempDirError![]u8 {
        const base = _.dir_path orelse return TempDirError.AlreadyConsumed;
        const parts: [2][]const u8 = [base, subpath];
        return std.fs.path.join(_.allocator, &parts) catch {
            return TempDirError.OutOfMemory;
        };
    }

    /// Returns `true` if the temporary directory currently exists on disk.
    pub fn exists() -> bool {
        const p = _.dir_path orelse return false;
        const io = getIo();
        const st = std.Io.Dir.statFile(.cwd(), io, p, .{}) catch return false;
        return st.kind == .directory;
    }

    /// Destructor mirroring Rust `impl Drop for TempDir`.
    ///
    /// Removes the temporary directory and frees the owned path buffer if
    /// neither `close()` nor `intoPath()` has been called. Any filesystem
    /// deletion errors are silently ignored.
    pub fn deinit(*_) {
        if (p := _.dir_path) {
            _.dir_path = null;
            removeDirAll(p) catch {};
            unsafe { _.allocator.free(p); }
        }
    }
}
