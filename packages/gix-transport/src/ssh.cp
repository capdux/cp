// SSH program detection, invocation argument preparation, stderr classification, and options.
// Ported from `crates.io/gix-transport@0.63.0`
// (`src/client/blocking_io/ssh/mod.rs`, `src/client/blocking_io/ssh/program_kind.rs`).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Url, SchemeKind, ArgumentSafetyKind, expandPathForShell } from "gix-url";
import { Protocol, ErrorClass, IoErrorKind, TransportError } from "./types.cp";

/// Error kinds returned when preparing an SSH connection.
pub enum SshErrorKind {
    None,
    UnsupportedScheme,
    AmbiguousHostName,
    PrepareCommand,
}

/// Error returned by `sshConnect` and feature-check command building.
pub struct SshError {
    pub kind: SshErrorKind = SshErrorKind.None;
    pub detail: []const u8 = "";
    pub owned_detail: ([]u8)? = null;

    /// Construct a non-error sentinel.
    pub static fn ok(): SshError {
        return SshError {};
    }

    /// Construct `UnsupportedScheme`.
    pub static fn unsupportedScheme(alloc: std.mem.Allocator, url_str: []const u8): SshError {
        const copy = unsafe { alloc.dupe(u8, url_str) } catch return SshError {
            kind: SshErrorKind.UnsupportedScheme,
            detail: url_str,
        };
        return SshError {
            kind: SshErrorKind.UnsupportedScheme,
            detail: copy,
            owned_detail: copy,
        };
    }

    /// Construct `AmbiguousHostName`.
    pub static fn ambiguousHostName(alloc: std.mem.Allocator, host: []const u8): SshError {
        const copy = unsafe { alloc.dupe(u8, host) } catch return SshError {
            kind: SshErrorKind.AmbiguousHostName,
            detail: host,
        };
        return SshError {
            kind: SshErrorKind.AmbiguousHostName,
            detail: copy,
            owned_detail: copy,
        };
    }

    /// Construct `PrepareCommand`.
    pub static fn prepareCommand(detail: []const u8): SshError {
        return SshError {
            kind: SshErrorKind.PrepareCommand,
            detail: detail,
        };
    }

    /// Return the semantic `ErrorClass` for this SSH error.
    pub fn classification(): ErrorClass {
        return switch (_.kind) {
            .None => ErrorClass.None,
            .AmbiguousHostName => ErrorClass.Validation,
            .UnsupportedScheme => ErrorClass.Unsupported,
            .PrepareCommand => ErrorClass.Io,
        };
    }

    /// Free owned detail bytes.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (d := _.owned_detail) {
            unsafe { alloc.free(d); }
            _.owned_detail = null;
        }
    }
}

/// Error kinds returned when producing SSH invocation arguments.
pub enum SshInvocationErrorKind {
    None,
    AmbiguousUserName,
    AmbiguousHostName,
    Unsupported,
}

/// Error returned when preparing SSH invocation arguments (`ssh::invocation::Error`).
pub struct SshInvocationError {
    pub kind: SshInvocationErrorKind = SshInvocationErrorKind.None;
    pub value: []const u8 = "";
    pub function: []const u8 = "";
    pub owned_value: ([]u8)? = null;

    /// Construct a non-error sentinel.
    pub static fn ok(): SshInvocationError {
        return SshInvocationError {};
    }

    /// Construct `AmbiguousUserName`.
    pub static fn ambiguousUserName(alloc: std.mem.Allocator, user: []const u8): SshInvocationError {
        const copy = unsafe { alloc.dupe(u8, user) } catch return SshInvocationError {
            kind: SshInvocationErrorKind.AmbiguousUserName,
            value: user,
        };
        return SshInvocationError {
            kind: SshInvocationErrorKind.AmbiguousUserName,
            value: copy,
            owned_value: copy,
        };
    }

    /// Construct `AmbiguousHostName`.
    pub static fn ambiguousHostName(alloc: std.mem.Allocator, host: []const u8): SshInvocationError {
        const copy = unsafe { alloc.dupe(u8, host) } catch return SshInvocationError {
            kind: SshInvocationErrorKind.AmbiguousHostName,
            value: host,
        };
        return SshInvocationError {
            kind: SshInvocationErrorKind.AmbiguousHostName,
            value: copy,
            owned_value: copy,
        };
    }

    /// Construct `Unsupported`.
    pub static fn unsupported(alloc: std.mem.Allocator, command: []const u8, function: []const u8): SshInvocationError {
        const copy = unsafe { alloc.dupe(u8, command) } catch return SshInvocationError {
            kind: SshInvocationErrorKind.Unsupported,
            value: command,
            function: function,
        };
        return SshInvocationError {
            kind: SshInvocationErrorKind.Unsupported,
            value: copy,
            function: function,
            owned_value: copy,
        };
    }

    /// Return the semantic `ErrorClass`.
    pub fn classification(): ErrorClass {
        return switch (_.kind) {
            .None => ErrorClass.None,
            .AmbiguousUserName, .AmbiguousHostName => ErrorClass.Validation,
            .Unsupported => ErrorClass.Unsupported,
        };
    }

    /// Convert to a `TransportError.SshInvocation`.
    pub fn toTransportError(): TransportError {
        return TransportError.sshInvocation(_.value, _.classification());
    }

    /// Free owned value bytes.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.owned_value) {
            unsafe { alloc.free(v); }
            _.owned_value = null;
        }
    }
}

/// Environment key-value pair attached to a prepared process invocation.
pub struct EnvPair {
    pub key: []u8 = &.{};
    pub value: []u8 = &.{};

    /// Free owned key and value slices.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) unsafe { alloc.free(_.key); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
    }
}

/// Standard I/O redirection mode for a prepared command.
pub enum StdioMode {
    Inherit,
    Piped,
    Null,
}

/// A prepared command specification (executable, arguments, environment, shell policy, stdio).
/// Mirrors `gix_command::Prepare` usage in `gix-transport`.
pub struct PreparedCommand {
    pub program: []u8 = &.{};
    pub args: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty;
    pub envs: std.ArrayListUnmanaged(EnvPair) = std.ArrayListUnmanaged(EnvPair).empty;
    pub remove_envs: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty;
    pub use_shell: bool = false;
    pub stdin_mode: StdioMode = StdioMode.Piped;
    pub stdout_mode: StdioMode = StdioMode.Piped;
    pub stderr_mode: StdioMode = StdioMode.Null;

    /// Construct a `PreparedCommand` for `program`.
    pub static fn init(alloc: std.mem.Allocator, program: []const u8): PreparedCommand? {
        const copy = unsafe { alloc.dupe(u8, program) } catch return null;
        return PreparedCommand { program: copy };
    }

    /// Append a command-line argument.
    pub fn pushArg(*_, alloc: std.mem.Allocator, arg: []const u8): bool {
        const copy = unsafe { alloc.dupe(u8, arg) } catch return false;
        _.args.append(alloc, copy) catch {
            unsafe { alloc.free(copy); }
            return false;
        };
        return true;
    }

    /// Set an environment variable `key=value`.
    pub fn setEnv(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): bool {
        const k = unsafe { alloc.dupe(u8, key) } catch return false;
        const v = unsafe { alloc.dupe(u8, value) } catch {
            unsafe { alloc.free(k); }
            return false;
        };
        _.envs.append(alloc, EnvPair { key: k, value: v }) catch {
            unsafe { alloc.free(k); }
            unsafe { alloc.free(v); }
            return false;
        };
        return true;
    }

    /// Schedule an environment variable to be removed before spawning.
    pub fn removeEnv(*_, alloc: std.mem.Allocator, key: []const u8): bool {
        _.remove_envs.append(alloc, key) catch return false;
        return true;
    }

    /// Find an environment variable value by `key`, or `null` if not set.
    pub fn getEnv(key: []const u8): ([]const u8)? {
        for (pair of _.envs.items) {
            if (std.mem.eql(u8, pair.key, key)) return pair.value;
        }
        return null;
    }

    /// Return `true` if `arg` appears in `args`.
    pub fn hasArg(arg: []const u8): bool {
        for (a of _.args.items) {
            if (std.mem.eql(u8, a, arg)) return true;
        }
        return false;
    }

    /// Free all owned strings and lists.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.program.len > 0) unsafe { alloc.free(_.program); }
        for (a of _.args.items) unsafe { alloc.free(a); }
        _.args.deinit(alloc);
        for (e of _.envs.items) {
            let mut_e = e;
            mut_e.deinit(alloc);
        }
        _.envs.deinit(alloc);
        _.remove_envs.deinit(alloc);
    }
}

/// Result of preparing an SSH invocation.
pub struct PrepareInvocationResult {
    pub ok: bool = false;
    pub command: PreparedCommand = PreparedCommand {},
    pub err: SshInvocationError = SshInvocationError {},

    /// Free all owned resources.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.command.deinit(alloc);
        _.err.deinit(alloc);
    }
}

/// Result of classifying a single SSH stderr line.
pub struct StderrLineClassification {
    pub matched: bool = false;
    pub io_kind: IoErrorKind = IoErrorKind.Other;
    pub line: []const u8 = "";
}

/// Extract the file stem (basename without final extension) from a path using `/` or `\`.
fn fileStem(path: []const u8): []const u8 {
    let base = path;
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') {
            base = path[i + 1 ..];
            break;
        }
    }
    if (base.len == 0) return base;
    if (dot := std.mem.lastIndexOfScalar(u8, base, '.')) {
        if (dot > 0) return base[0..dot];
    }
    return base;
}

/// Return `true` if `command` appears to be a shell script / command line needing a shell.
fn commandMayNeedShell(command: []const u8): bool {
    for (b of command) {
        if (b == ' ' || b == '\t' || b == '"' || b == '\'' || b == ';' || b == '|' || b == '&' || b == '$') {
            return true;
        }
    }
    return false;
}

/// The kind of SSH programs with built-in support.
pub enum ProgramKind {
    /// The standard OpenSSH `ssh` program.
    Ssh,
    /// The `plink` binary (typically on Windows).
    Plink,
    /// The `putty` binary (typically on Windows).
    Putty,
    /// The `tortoiseplink.exe` binary (Windows).
    TortoisePlink,
    /// A minimal SSH client that supports no extra options.
    Simple,

    /// Return the default executable name for this `ProgramKind`, or `null` for `Simple`.
    pub fn exe(): ([]const u8)? {
        return switch (_) {
            .Ssh => "ssh",
            .Plink => "plink",
            .Putty => "putty",
            .TortoisePlink => "tortoiseplink.exe",
            .Simple => null,
        };
    }

    /// Infer `ProgramKind` from an executable path/command stem (case-insensitive).
    pub static fn fromCommand(cmd: []const u8): ProgramKind {
        const stem = fileStem(cmd);
        if (stem.len == 0) return ProgramKind.Simple;
        if (std.ascii.eqlIgnoreCase(stem, "ssh")) return ProgramKind.Ssh;
        if (std.ascii.eqlIgnoreCase(stem, "plink")) return ProgramKind.Plink;
        if (std.ascii.eqlIgnoreCase(stem, "putty")) return ProgramKind.Putty;
        if (std.ascii.eqlIgnoreCase(stem, "tortoiseplink")) return ProgramKind.TortoisePlink;
        return ProgramKind.Simple;
    }

    /// Prepare the command-line invocation for connecting to `url` with `desired_version`.
    /// Mirrors `ProgramKind::prepare_invocation`.
    pub fn prepareInvocation(
        alloc: std.mem.Allocator,
        ssh_cmd: []const u8,
        url: Url,
        desired_version: Protocol,
        disallow_shell: bool,
    ): PrepareInvocationResult {
        const cmd_opt = PreparedCommand.init(alloc, ssh_cmd);
        if (cmd_opt == null) {
            return PrepareInvocationResult {
                ok: false,
                err: SshInvocationError.unsupported(alloc, ssh_cmd, "out of memory"),
            };
        }
        let cmd = cmd_opt.?;
        cmd.use_shell = !disallow_shell && commandMayNeedShell(ssh_cmd);
        cmd.stderr_mode = StdioMode.Piped;

        switch (_) {
            .Ssh => {
                if (desired_version != .V1) {
                    * = cmd.pushArg(alloc, "-o");
                    * = cmd.pushArg(alloc, "SendEnv=GIT_PROTOCOL");
                    * = cmd.setEnv(alloc, "GIT_PROTOCOL", desired_version.asParamStr());
                }
                if (port := url.port) {
                    let pbuf: [24]u8 = undefined;
                    const pstr = std.fmt.bufPrint(&pbuf, "-p{d}", .{port}) catch "";
                    * = cmd.pushArg(alloc, pstr);
                }
            },
            .Plink, .Putty, .TortoisePlink => {
                if (_ == .TortoisePlink) {
                    * = cmd.pushArg(alloc, "-batch");
                }
                if (port := url.port) {
                    * = cmd.pushArg(alloc, "-P");
                    let pbuf: [16]u8 = undefined;
                    const pstr = std.fmt.bufPrint(&pbuf, "{d}", .{port}) catch "";
                    * = cmd.pushArg(alloc, pstr);
                }
            },
            .Simple => {
                if (url.port != null) {
                    cmd.deinit(alloc);
                    return PrepareInvocationResult {
                        ok: false,
                        err: SshInvocationError.unsupported(alloc, ssh_cmd, "setting the port"),
                    };
                }
            },
        }

        const user_arg = url.userAsArgument();
        const host_arg = url.hostAsArgument();

        let target_buf = OwnedBytes.init(alloc);

        if (user_arg.kind == .Dangerous) {
            cmd.deinit(alloc);
            return PrepareInvocationResult {
                ok: false,
                err: SshInvocationError.ambiguousUserName(alloc, user_arg.value orelse ""),
            };
        }

        if (user_arg.kind == .Usable) {
            if (host_arg.kind == .Absent) {
                cmd.deinit(alloc);
                return PrepareInvocationResult {
                    ok: false,
                    err: SshInvocationError.ambiguousHostName(alloc, ""),
                };
            }
            // `user@` prefix makes even a leading-dash host safe.
            target_buf.appendSlice(user_arg.value orelse "") catch {};
            target_buf.appendByte('@') catch {};
            target_buf.appendSlice((host_arg.value orelse "")) catch {};
        } else {
            if (host_arg.kind == .Dangerous) {
                cmd.deinit(alloc);
                return PrepareInvocationResult {
                    ok: false,
                    err: SshInvocationError.ambiguousHostName(alloc, (host_arg.value orelse "")),
                };
            }
            if (host_arg.kind == .Absent) {
                cmd.deinit(alloc);
                return PrepareInvocationResult {
                    ok: false,
                    err: SshInvocationError.ambiguousHostName(alloc, ""),
                };
            }
            target_buf.appendSlice((host_arg.value orelse "")) catch {};
        }

        * = cmd.pushArg(alloc, target_buf.items);
        * = cmd.setEnv(alloc, "LANG", "C");
        * = cmd.setEnv(alloc, "LC_ALL", "C");

        return PrepareInvocationResult {
            ok: true,
            command: cmd,
            err: SshInvocationError.ok(),
        };
    }

    /// Classify an English stderr line emitted by the SSH program into an `IoErrorKind`.
    /// Mirrors `ProgramKind::line_to_err`.
    pub fn lineToErr(line: []const u8): StderrLineClassification {
        switch (_) {
            .Ssh, .Simple => {
                if (std.mem.indexOf(u8, line, "Permission denied") != null ||
                    std.mem.indexOf(u8, line, "permission denied") != null)
                {
                    return StderrLineClassification {
                        matched: true,
                        io_kind: IoErrorKind.PermissionDenied,
                        line: line,
                    };
                }
                if (std.mem.indexOf(u8, line, "resolve hostname") != null) {
                    return StderrLineClassification {
                        matched: true,
                        io_kind: IoErrorKind.ConnectionRefused,
                        line: line,
                    };
                }
                if (std.mem.indexOf(u8, line, "connect to host") != null ||
                    std.mem.indexOf(u8, line, "Connection to ") != null ||
                    std.mem.indexOf(u8, line, "Connection closed by ") != null)
                {
                    return StderrLineClassification {
                        matched: true,
                        io_kind: IoErrorKind.NotFound,
                        line: line,
                    };
                }
                return StderrLineClassification { matched: false, line: line };
            },
            .Plink, .Putty, .TortoisePlink => {
                if (std.mem.indexOf(u8, line, "publickey") != null) {
                    return StderrLineClassification {
                        matched: true,
                        io_kind: IoErrorKind.PermissionDenied,
                        line: line,
                    };
                }
                return StderrLineClassification { matched: false, line: line };
            },
        }
    }
}

/// Options for connecting via the `ssh` protocol (`ssh::connect::Options`).
pub struct SshConnectOptions {
    /// Custom SSH command or script; defaults to `kind.exe()` or `"ssh"`.
    pub command: ([]const u8)? = null;
    /// If `true`, never invoke a shell to execute `command`.
    pub disallow_shell: bool = false;
    /// Explicit SSH variant; inferred from `command` basename when `null`.
    pub kind: ProgramKind? = null;

    /// Construct default SSH options.
    pub static fn defaultOptions(): SshConnectOptions {
        return SshConnectOptions {};
    }

    /// Return the configured SSH command, falling back to `kind.exe()` or `"ssh"`.
    pub fn sshCommand(): []const u8 {
        if (cmd := _.command) return cmd;
        if (k := _.kind) {
            if (exe := k.exe()) return exe;
        }
        return "ssh";
    }
}

/// Result of building the `ssh -G <host>` feature-check command.
pub struct FeatureCheckResult {
    pub ok: bool = false;
    pub command: PreparedCommand = PreparedCommand {},
    pub err: SshError = SshError {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.command.deinit(alloc);
        _.err.deinit(alloc);
    }
}

/// Build the `ssh -G <host>` feature-check command used to detect OpenSSH-compatible wrappers.
/// Mirrors `build_client_feature_check_command`.
pub fn buildClientFeatureCheckCommand(
    alloc: std.mem.Allocator,
    ssh_cmd: []const u8,
    url: Url,
    disallow_shell: bool,
): FeatureCheckResult {
    const host_arg = url.hostAsArgument();
    if (host_arg.kind == .Dangerous) {
        return FeatureCheckResult {
            ok: false,
            err: SshError.ambiguousHostName(alloc, (host_arg.value orelse "")),
        };
    }
    if (host_arg.kind == .Absent) {
        return FeatureCheckResult {
            ok: false,
            err: SshError.prepareCommand("host missing in SSH URL"),
        };
    }

    const cmd_opt = PreparedCommand.init(alloc, ssh_cmd);
    if (cmd_opt == null) {
        return FeatureCheckResult {
            ok: false,
            err: SshError.prepareCommand("out of memory"),
        };
    }
    let cmd = cmd_opt.?;
    cmd.stdin_mode = StdioMode.Null;
    cmd.stdout_mode = StdioMode.Null;
    cmd.stderr_mode = StdioMode.Null;
    cmd.use_shell = !disallow_shell && commandMayNeedShell(ssh_cmd);
    * = cmd.pushArg(alloc, "-G");
    * = cmd.pushArg(alloc, (host_arg.value orelse ""));

    return FeatureCheckResult {
        ok: true,
        command: cmd,
        err: SshError.ok(),
    };
}

/// Determine the `ProgramKind` from options and command name without spawning a subprocess.
pub fn determineClientKindStatic(known_kind: ProgramKind?, ssh_cmd: []const u8): ProgramKind {
    if (k := known_kind) return k;
    return ProgramKind.fromCommand(ssh_cmd);
}

/// Options for general-purpose `connect(url, options)` (`client::non_io_types::connect::Options`).
pub struct ConnectOptions {
    /// Desired Git protocol version (server may downgrade).
    pub version: Protocol = Protocol.V2;
    /// SSH-specific options when connecting to `ssh://` URLs.
    pub ssh: SshConnectOptions = SshConnectOptions {};
    /// If `true`, trace all sent/received packet lines.
    pub trace: bool = false;

    /// Construct default `ConnectOptions`.
    pub static fn defaultOptions(): ConnectOptions {
        return ConnectOptions {};
    }
}
