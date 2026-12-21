// packages/open/src/command.cp — Cross-platform command representation, launcher policies, and OS detection

const std = @import("std");
const builtin = @import("builtin");
import { eqIgnoreCase } from "cap:ascii";

pub const DETACHED_FAILURE_CHECK_TIMEOUT_MS: u64 = 250;
pub const MAX_CMD_ARGS: usize = 16;
pub const MAX_CMD_ENVS: usize = 8;
pub const MAX_LAUNCHERS: usize = 16;

/// Error set for opening paths/URLs and spawning system launchers.
pub const OpenError = error {
    NotFound,
    PermissionDenied,
    LauncherFailed,
    SpawnFailed,
    WaitFailed,
    UnsupportedPlatform,
    TooManyArguments,
    TooManyLaunchers,
    OutOfMemory,
    IoError,
};

/// Target operating system / desktop environment classification.
pub enum PlatformKind {
    Unix,
    Wsl,
    MacOS,
    Windows,
    Haiku,
    Redox,
    Ios,

    pub static fn current(): PlatformKind {
        return switch (builtin.os.tag) {
            .windows => PlatformKind.Windows,
            .macos => PlatformKind.MacOS,
            .ios => PlatformKind.Ios,
            .haiku => PlatformKind.Haiku,
            .linux => if (detectIsWsl()) PlatformKind.Wsl else PlatformKind.Unix,
            else => PlatformKind.Unix,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Unix => "unix",
            .Wsl => "wsl",
            .MacOS => "macos",
            .Windows => "windows",
            .Haiku => "haiku",
            .Redox => "redox",
            .Ios => "ios",
        };
    }
}

/// Whether a launcher's nonzero exit status should trigger trying the next fallback launcher.
pub enum ExitStatusPolicy {
    RetryOnFailure,
    StopOnFailure,
}

/// Outcome of launching a single candidate command.
pub enum LauncherStatusKind {
    Exited,
    Running,
    WaitError,
}

pub struct LauncherStatus {
    pub kind: LauncherStatusKind;
    pub exit_code: i32 = 0;

    pub static fn exited(code: i32): LauncherStatus {
        return LauncherStatus { kind: LauncherStatusKind.Exited, exit_code: code };
    }

    pub static fn running(): LauncherStatus {
        return LauncherStatus { kind: LauncherStatusKind.Running, exit_code: 0 };
    }

    pub static fn waitError(): LauncherStatus {
        return LauncherStatus { kind: LauncherStatusKind.WaitError, exit_code: -1 };
    }

    pub fn isSuccess(): bool {
        return _.kind == LauncherStatusKind.Running or (_.kind == LauncherStatusKind.Exited and _.exit_code == 0);
    }
}

/// Environment variable key/value pair attached to an `OpenCommand`.
pub struct EnvPair {
    pub key: []u8;
    pub val: []u8;
}

/// Portable command descriptor returned by `open::commands()` and `open::withCommand()`.
pub struct OpenCommand {
    pub alloc: std.mem.Allocator;
    pub program: []u8;
    pub args: [MAX_CMD_ARGS][]u8 = undefined;
    pub args_len: usize = 0;
    pub envs: [MAX_CMD_ENVS]EnvPair = undefined;
    pub envs_len: usize = 0;
    pub creation_flags: u32 = 0;
    pub exit_status_policy: ExitStatusPolicy = ExitStatusPolicy.StopOnFailure;

    pub static fn init(alloc: std.mem.Allocator, prog: []const u8): !OpenCommand {
        const duped = unsafe { alloc.dupe(u8, prog) } catch return OpenError.OutOfMemory;
        return OpenCommand {
            alloc: alloc,
            program: duped,
            args_len: 0,
            envs_len: 0,
            creation_flags: 0,
            exit_status_policy: ExitStatusPolicy.StopOnFailure,
        };
    }

    /// Append a single command-line argument.
    pub fn addArg(*_, arg_val: []const u8): !void {
        if (_.args_len >= MAX_CMD_ARGS) return OpenError.TooManyArguments;
        const duped = unsafe { _.alloc.dupe(u8, arg_val) } catch return OpenError.OutOfMemory;
        _.args[_.args_len] = duped;
        _.args_len += 1;
    }

    /// Set an environment variable override for the spawned child process.
    pub fn addEnv(*_, key: []const u8, val: []const u8): !void {
        if (_.envs_len >= MAX_CMD_ENVS) return OpenError.TooManyArguments;
        const dk = unsafe { _.alloc.dupe(u8, key) } catch return OpenError.OutOfMemory;
        const dv = unsafe { _.alloc.dupe(u8, val) } catch {
            unsafe { _.alloc.free(dk); }
            return OpenError.OutOfMemory;
        };
        _.envs[_.envs_len] = EnvPair { key: dk, val: dv };
        _.envs_len += 1;
    }

    /// Set Windows `CREATE_*` process creation flags.
    pub fn setCreationFlags(*_, flags: u32) {
        _.creation_flags = flags;
    }

    /// Set fallback retry policy on nonzero exit status.
    pub fn setExitPolicy(*_, policy: ExitStatusPolicy) {
        _.exit_status_policy = policy;
    }

    /// Return the program name slice.
    pub fn getProgram(): []const u8 {
        return _.program;
    }

    /// Return the number of arguments.
    pub fn argCount(): usize {
        return _.args_len;
    }

    /// Return the argument at `index`, or `null` if out of bounds.
    pub fn getArg(index: usize): ([]const u8)? {
        if (index >= _.args_len) return null;
        return _.args[index];
    }

    /// Look up an environment override by key name.
    pub fn getEnv(key: []const u8): ([]const u8)? {
        for (i of 0.._.envs_len) {
            if (std.mem.eql(u8, _.envs[i].key, key)) {
                return _.envs[i].val;
            }
        }
        return null;
    }

    /// Free all owned strings in this command.
    pub fn deinit(*_) {
        if (_.program.len > 0) {
            unsafe { _.alloc.free(_.program); }
            let empty: [0]u8 = [];
            _.program = empty[0..0];
        }
        for (i of 0.._.args_len) {
            unsafe { _.alloc.free(_.args[i]); }
        }
        _.args_len = 0;
        for (i of 0.._.envs_len) {
            unsafe { _.alloc.free(_.envs[i].key); }
            unsafe { _.alloc.free(_.envs[i].val); }
        }
        _.envs_len = 0;
    }
}

/// Ordered list of candidate `OpenCommand`s to attempt sequentially.
pub struct CommandList {
    pub items: [MAX_LAUNCHERS]OpenCommand = undefined;
    pub len: usize = 0;

    pub static fn init(): CommandList {
        return CommandList { len: 0 };
    }

    pub fn push(*_, cmd: OpenCommand): !void {
        if (_.len >= MAX_LAUNCHERS) {
            return OpenError.TooManyLaunchers;
        }
        _.items[_.len] = cmd;
        _.len += 1;
    }

    pub fn get(index: usize): OpenCommand? {
        if (index >= _.len) return null;
        return _.items[index];
    }

    pub fn deinit(*_) {
        for (i of 0.._.len) {
            _.items[i].deinit();
        }
        _.len = 0;
    }
}

/// Read an environment variable via `std.c.getenv` returning a borrowed slice or `null`.
pub fn getEnvVar(name: [*:0]const u8): ([]const u8)? {
    const ptr = std.c.getenv(name) orelse return null;
    return std.mem.span(ptr);
}

/// Detect whether the current Linux environment is Windows Subsystem for Linux (WSL).
pub fn detectIsWsl(): bool {
    if (builtin.os.tag != .linux) return false;
    if (getEnvVar("WSL_DISTRO_NAME") != null) return true;
    if (getEnvVar("WSL_INTEROP") != null) return true;
    const fd = std.c.open("/proc/sys/kernel/osrelease", .{ .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
    if (fd < 0) return false;
    defer * = std.c.close(fd);
    let buf: [256]u8 = undefined;
    const n = std.c.read(fd, &buf, buf.len);
    if (n <= 0) return false;
    const text = buf[0..@as(usize, @intCast(n))];
    return containsIgnoreCase(text, "microsoft") or containsIgnoreCase(text, "wsl");
}

/// Detect whether the process is running under Wine via standard Wine environment variables.
pub fn isRunningUnderWine(): bool {
    return getEnvVar("WINEPREFIX") != null or
        getEnvVar("WINELOADER") != null or
        getEnvVar("WINEDEBUG") != null;
}

/// Case-insensitive ASCII substring search helper.
pub fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    const limit = haystack.len - needle.len + 1;
    for (i of 0..limit) {
        const idx: usize = @intCast(i);
        if (eqIgnoreCase(haystack[idx..(idx + needle.len)], needle)) {
            return true;
        }
    }
    return false;
}
