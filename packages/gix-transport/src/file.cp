// Local file / SSH spawned-process transport and general URL connect dispatcher.
// Ported from `crates.io/gix-transport@0.63.0`
// (`src/client/blocking_io/file.rs`, `src/client/blocking_io/connect.rs`,
//  `src/client/async_io/connect.rs`).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Url, Scheme, SchemeKind, parse as parseUrl, expandPathForShell } from "gix-url";
import { Credentials } from "gix-sec";
import {
    Protocol,
    Service,
    ExtraParam,
    ErrorClass,
    IoErrorKind,
    TransportError,
} from "./types.cp";
import { TransportUnitResult } from "./bufread_ext.cp";
import {
    ProgramKind,
    SshConnectOptions,
    SshError,
    PreparedCommand,
    StdioMode,
    ConnectOptions,
    determineClientKindStatic,
    buildClientFeatureCheckCommand,
} from "./ssh.cp";

/// Git environment variables removed when spawning local helper processes (`git-upload-pack` / `git-receive-pack`)
/// so the parent repository's environment does not leak into the target repository.
pub const ENV_VARS_TO_REMOVE: [16][]const u8 = [
    "GIT_ALTERNATE_OBJECT_DIRECTORIES",
    "GIT_CONFIG",
    "GIT_CONFIG_PARAMETERS",
    "GIT_OBJECT_DIRECTORY",
    "GIT_DIR",
    "GIT_WORK_TREE",
    "GIT_IMPLICIT_WORK_TREE",
    "GIT_GRAFT_FILE",
    "GIT_INDEX_FILE",
    "GIT_NO_REPLACE_OBJECTS",
    "GIT_REPLACE_REF_BASE",
    "GIT_PREFIX",
    "GIT_INTERNAL_SUPER_PREFIX",
    "GIT_SHALLOW_FILE",
    "GIT_COMMON_DIR",
    "GIT_CONFIG_COUNT",
];

/// POSIX single-quote a path for remote SSH shell execution (mirrors `gix_quote::single`).
pub fn singleQuoteForShell(alloc: std.mem.Allocator, input: []const u8): ([]u8)? {
    let out = OwnedBytes.init(alloc);

    out.appendByte('\'') catch return null;
    for (b of input) {
        if (b == '\'') {
            out.appendSlice("'\\''") catch return null;
        } else {
            out.appendByte(b) catch return null;
        }
    }
    out.appendByte('\'') catch return null;
    return out.toOwnedSlice() catch null;
}

/// Result of preparing a `SpawnProcessOnDemand` command.
pub struct PrepareSpawnCommandResult {
    pub ok: bool = false;
    pub command: PreparedCommand = PreparedCommand {},
    pub ssh_kind: ProgramKind? = null;
    pub err: TransportError = TransportError {};

    /// Free owned resources.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.command.deinit(alloc);
        _.err.deinit(alloc);
    }
}

/// Utility to spawn a local `git-upload-pack`/`git-receive-pack` or remote `ssh` helper process on demand.
/// Mirrors `client::blocking_io::file::SpawnProcessOnDemand`.
pub struct SpawnProcessOnDemand {
    pub desired_version: Protocol = Protocol.V2;
    pub url: Url = Url.defaultUrl();
    pub path: []u8 = &.{};
    pub ssh_cmd: ([]u8)? = null;
    pub ssh_kind: ProgramKind? = null;
    pub ssh_disallow_shell: bool = false;
    pub git_protocol_env: ([]u8)? = null;
    pub trace: bool = false;
    pub connected: bool = false;

    /// Construct a `SpawnProcessOnDemand` for a local repository path (`file::connect`).
    pub static fn newLocal(
        alloc: std.mem.Allocator,
        path: []const u8,
        desired_version: Protocol,
        trace: bool,
    ): SpawnProcessOnDemand? {
        const path_copy = unsafe { alloc.dupe(u8, path) } catch return null;
        const url = Url.fromPartsUnchecked(Scheme.file(), null, null, null, null, path_copy, true);
        let proto_env: ([]u8)? = null;
        if (desired_version != .V1) {
            proto_env = unsafe { alloc.dupe(u8, desired_version.asParamStr()) } catch {
                unsafe { alloc.free(path_copy); }
                return null;
            };
        }
        return SpawnProcessOnDemand {
            desired_version: desired_version,
            url: url,
            path: path_copy,
            ssh_cmd: null,
            ssh_kind: null,
            ssh_disallow_shell: false,
            git_protocol_env: proto_env,
            trace: trace,
            connected: false,
        };
    }

    /// Construct a `SpawnProcessOnDemand` for an SSH remote (`ssh::connect`).
    pub static fn newSsh(
        alloc: std.mem.Allocator,
        url: Url,
        program: []const u8,
        path: []const u8,
        ssh_kind: ProgramKind,
        ssh_disallow_shell: bool,
        desired_version: Protocol,
        trace: bool,
    ): SpawnProcessOnDemand? {
        const path_copy = unsafe { alloc.dupe(u8, path) } catch return null;
        const prog_copy = unsafe { alloc.dupe(u8, program) } catch {
            unsafe { alloc.free(path_copy); }
            return null;
        };
        return SpawnProcessOnDemand {
            desired_version: desired_version,
            url: url,
            path: path_copy,
            ssh_cmd: prog_copy,
            ssh_kind: ssh_kind,
            ssh_disallow_shell: ssh_disallow_shell,
            git_protocol_env: null,
            trace: trace,
            connected: false,
        };
    }

    /// Return `true` if this transport uses SSH rather than a local process.
    pub fn isSsh(): bool {
        return _.ssh_cmd != null;
    }

    /// Prepare the command-line invocation for `service`, rejecting ambiguous `-`-prefixed repository paths.
    /// Mirrors `SpawnProcessOnDemand::prepare_command`.
    pub fn prepareCommand(alloc: std.mem.Allocator, service: Service): PrepareSpawnCommandResult {
        const trimmed_path = std.mem.trim(u8, _.path, " \t\r\n");
        if (trimmed_path.len > 0 && trimmed_path[0] == '-') {
            return PrepareSpawnCommandResult {
                ok: false,
                err: TransportError.ambiguousPathOwned(alloc, _.path),
            };
        }

        if (cmd_name := _.ssh_cmd) {
            const kind = _.ssh_kind ?? ProgramKind.Ssh;
            let inv = kind.prepareInvocation(alloc, cmd_name, _.url, _.desired_version, _.ssh_disallow_shell);
            if (!inv.ok) {
                const terr = inv.err.toTransportError();
                inv.err.deinit(alloc);
                return PrepareSpawnCommandResult { ok: false, err: terr };
            }
            * = inv.command.pushArg(alloc, service.asStr());
            const quoted_opt = singleQuoteForShell(alloc, _.path);
            if (quoted_opt == null) {
                inv.command.deinit(alloc);
                return PrepareSpawnCommandResult {
                    ok: false,
                    err: TransportError.io(.OutOfMemory, "failed to quote ssh path"),
                };
            }
            const quoted = quoted_opt.?;
            defer { unsafe { alloc.free(quoted); } }
            * = inv.command.pushArg(alloc, quoted);
            return PrepareSpawnCommandResult {
                ok: true,
                command: inv.command,
                ssh_kind: kind,
                err: TransportError.ok(),
            };
        }

        // Local repository invocation: `git-upload-pack <path>`
        const cmd_opt = PreparedCommand.init(alloc, service.asStr());
        if (cmd_opt == null) {
            return PrepareSpawnCommandResult {
                ok: false,
                err: TransportError.io(.OutOfMemory, "failed to allocate local command"),
            };
        }
        let cmd = cmd_opt.?;
        cmd.stderr_mode = StdioMode.Null;
        for (env_name of ENV_VARS_TO_REMOVE) {
            * = cmd.removeEnv(alloc, env_name);
        }
        if (proto := _.git_protocol_env) {
            * = cmd.setEnv(alloc, "GIT_PROTOCOL", proto);
        }
        * = cmd.pushArg(alloc, _.path);

        return PrepareSpawnCommandResult {
            ok: true,
            command: cmd,
            ssh_kind: null,
            err: TransportError.ok(),
        };
    }

    /// Prepare the fallback invocation (`git <subcommand> <path>`) used when `git-upload-pack`
    /// is not directly available in `PATH`.
    /// Mirrors `SpawnProcessOnDemand::prepare_fallback_command`.
    pub fn prepareFallbackCommand(alloc: std.mem.Allocator, service: Service): PrepareSpawnCommandResult {
        const cmd_opt = PreparedCommand.init(alloc, "git");
        if (cmd_opt == null) {
            return PrepareSpawnCommandResult {
                ok: false,
                err: TransportError.io(.OutOfMemory, "failed to allocate fallback command"),
            };
        }
        let cmd = cmd_opt.?;
        cmd.stderr_mode = StdioMode.Null;
        for (env_name of ENV_VARS_TO_REMOVE) {
            * = cmd.removeEnv(alloc, env_name);
        }
        if (proto := _.git_protocol_env) {
            * = cmd.setEnv(alloc, "GIT_PROTOCOL", proto);
        }
        * = cmd.pushArg(alloc, service.asGitSubcommand());
        * = cmd.pushArg(alloc, _.path);
        return PrepareSpawnCommandResult {
            ok: true,
            command: cmd,
            ssh_kind: null,
            err: TransportError.ok(),
        };
    }

    /// Update SSH username from credentials (only supported for `ssh://` URLs with username/password).
    pub fn setCredentials(*_, creds: Credentials): TransportUnitResult {
        if (_.url.scheme.kind == .Ssh && creds.isUsernamePassword()) {
            const uname = creds.username() ?? "";
            if (uname.len > 0) {
                * = _.url.setUser(uname);
            } else {
                * = _.url.setUser(null);
            }
            return TransportUnitResult.success();
        }
        return TransportUnitResult.fail(TransportError.authenticationUnsupported());
    }

    /// Render the canonical URL of this transport.
    pub fn toUrlAlloc(alloc: std.mem.Allocator): ([]const u8)? {
        return _.url.toBString(alloc) catch null;
    }

    /// Local and SSH process transports persist across multiple requests.
    pub fn connectionPersistsAcrossMultipleRequests(): bool {
        return true;
    }

    /// Free owned memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) {
            unsafe { alloc.free(_.path); }
            _.path = &.{};
        }
        if (cmd := _.ssh_cmd) {
            unsafe { alloc.free(cmd); }
            _.ssh_cmd = null;
        }
        if (env := _.git_protocol_env) {
            unsafe { alloc.free(env); }
            _.git_protocol_env = null;
        }
    }
}

/// Result of `sshConnect`.
pub struct SshConnectResult {
    pub ok: bool = false;
    pub transport: SpawnProcessOnDemand = SpawnProcessOnDemand {},
    pub err: SshError = SshError {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.transport.deinit(alloc);
        _.err.deinit(alloc);
    }
}

/// Connect to an SSH URL, validating scheme/host and preparing a `SpawnProcessOnDemand` handle.
/// Mirrors `client::blocking_io::ssh::connect`.
pub fn sshConnect(
    alloc: std.mem.Allocator,
    url: Url,
    desired_version: Protocol,
    options: SshConnectOptions,
    trace: bool,
): SshConnectResult {
    if (url.scheme.kind != .Ssh || url.getHost() == null) {
        const ustr = url.toBString(alloc) catch "";
        defer if (ustr.len > 0) unsafe { alloc.free(ustr); }
        return SshConnectResult {
            ok: false,
            err: SshError.unsupportedScheme(alloc, ustr),
        };
    }

    const ssh_cmd = options.sshCommand();
    const kind = determineClientKindStatic(options.kind, ssh_cmd);

    // Validate host safety when feature check would be needed.
    if (options.kind == null && kind == .Simple) {
        let check = buildClientFeatureCheckCommand(alloc, ssh_cmd, url, options.disallow_shell);
        if (!check.ok) {
            return SshConnectResult { ok: false, err: check.err };
        }
        check.deinit(alloc);
    }

    const expanded = expandPathForShell(alloc, url.path) catch {
        return SshConnectResult {
            ok: false,
            err: SshError.prepareCommand("failed to expand path for shell"),
        };
    };
    defer { unsafe { alloc.free(expanded); } }

    const transport_opt = SpawnProcessOnDemand.newSsh(
        alloc,
        url,
        ssh_cmd,
        expanded,
        kind,
        options.disallow_shell,
        desired_version,
        trace,
    );
    if (transport_opt == null) {
        return SshConnectResult {
            ok: false,
            err: SshError.prepareCommand("out of memory"),
        };
    }

    return SshConnectResult {
        ok: true,
        transport: transport_opt.?,
        err: SshError.ok(),
    };
}

/// Connect to a local repository path via `SpawnProcessOnDemand`.
/// Mirrors `client::blocking_io::file::connect`.
pub fn fileConnect(
    alloc: std.mem.Allocator,
    path: []const u8,
    desired_version: Protocol,
    trace: bool,
): SpawnProcessOnDemand? {
    return SpawnProcessOnDemand.newLocal(alloc, path, desired_version, trace);
}

/// Target transport kind resolved by `resolveConnectPlan`.
pub enum ResolvedTransportKind {
    File,
    Ssh,
    GitDaemon,
    Http,
    Https,
}

/// Result of validating and dispatching a Git URL according to `client::blocking_io::connect::connect`.
pub struct ConnectPlanResult {
    pub ok: bool = false;
    pub kind: ResolvedTransportKind = ResolvedTransportKind.File;
    pub url: Url = Url.defaultUrl();
    pub err: TransportError = TransportError {};
}

/// Parse and validate a URL string for transport dispatch, enforcing the exact scheme and unused-field
/// rules of `client::blocking_io::connect::connect` and `client::async_io::connect::connect`.
pub fn resolveConnectPlan(alloc: std.mem.Allocator, url_str: []const u8): ConnectPlanResult {
    const url = parseUrl(alloc, url_str) catch {
        return ConnectPlanResult {
            ok: false,
            err: TransportError.io(.InvalidInput, "Could not parse URL"),
        };
    };

    switch (url.scheme.kind) {
        .Ext, .Helper, .HelperUrl => {
            return ConnectPlanResult {
                ok: false,
                err: TransportError.http(
                    "The remote helper/ext protocol is currently unsupported",
                    ErrorClass.Unsupported,
                    IoErrorKind.Other,
                    false,
                ),
            };
        },
        .File => {
            if (url.getUser() != null || url.getPassword() != null || url.getHost() != null || url.port != null) {
                return ConnectPlanResult {
                    ok: false,
                    err: TransportError.http(
                        "The file URL contains user, password, host, or port information that would not be used",
                        ErrorClass.Validation,
                        IoErrorKind.InvalidInput,
                        false,
                    ),
                };
            }
            return ConnectPlanResult {
                ok: true,
                kind: ResolvedTransportKind.File,
                url: url,
                err: TransportError.ok(),
            };
        },
        .Ssh => {
            return ConnectPlanResult {
                ok: true,
                kind: ResolvedTransportKind.Ssh,
                url: url,
                err: TransportError.ok(),
            };
        },
        .Git => {
            if (url.getUser() != null) {
                return ConnectPlanResult {
                    ok: false,
                    err: TransportError.http(
                        "The git URL contains user information that would not be used",
                        ErrorClass.Validation,
                        IoErrorKind.InvalidInput,
                        false,
                    ),
                };
            }
            return ConnectPlanResult {
                ok: true,
                kind: ResolvedTransportKind.GitDaemon,
                url: url,
                err: TransportError.ok(),
            };
        },
        .Http => {
            return ConnectPlanResult {
                ok: true,
                kind: ResolvedTransportKind.Http,
                url: url,
                err: TransportError.ok(),
            };
        },
        .Https => {
            return ConnectPlanResult {
                ok: true,
                kind: ResolvedTransportKind.Https,
                url: url,
                err: TransportError.ok(),
            };
        },
    }
}
