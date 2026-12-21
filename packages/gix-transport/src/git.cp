// Git daemon and spawned-process connection framing and transport implementation.
// Ported from `crates.io/gix-transport@0.63.0`
// (`src/client/git/mod.rs`, `src/client/git/blocking_io.rs`, `src/client/git/async_io.rs`).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { expandPathForShell } from "gix-url";
import { Credentials } from "gix-sec";
import {
    PacketLineError,
    PacketLineRef,
    StreamingPeekableIter,
    Writer,
} from "gix-packetline";
import {
    Protocol,
    Service,
    WriteMode,
    MessageKind,
    ExtraParam,
    IoErrorKind,
    TransportError,
} from "./types.cp";
import { Capabilities, detectHandshakeFromIter } from "./capabilities.cp";
import {
    V1_STOP_DELIMITERS,
    ExtendedPacketReader,
    RequestWriter,
    SetServiceResponse,
    TransportUnitResult,
} from "./bufread_ext.cp";
import { CommandCapability, invokeV2WithWriter } from "./traits.cp";

/// Default TCP port for the `git://` daemon protocol.
pub const DEFAULT_GIT_DAEMON_PORT: u16 = 9418;

/// The way to connect to a process speaking the `git` protocol.
pub enum ConnectMode {
    /// A git daemon (sends the initial `service path\0host=...\0` packet line).
    Daemon,
    /// A spawned `git` process to upload or receive a pack (receives arguments via CLI/env).
    Process,

    /// Check equality with another `ConnectMode`.
    pub fn eql(other: ConnectMode): bool {
        return _ == other;
    }
}

/// Virtual host (`<host>[:port]`) sent in the `host=` field of a git-daemon connect message.
pub struct VirtualHost {
    pub host: []u8 = &.{};
    pub port: u16? = null;
    pub owned: bool = false;

    /// Construct a borrowed `VirtualHost` without allocation.
    pub static fn borrowed(host: []const u8, port: u16?): VirtualHost {
        return VirtualHost {
            host: unsafe { @constCast(host) },
            port: port,
            owned: false,
        };
    }

    /// Construct an owned `VirtualHost` cloning `host`.
    pub static fn init(alloc: std.mem.Allocator, host: []const u8, port: u16?): VirtualHost? {
        const copy = unsafe { alloc.dupe(u8, host) } catch return null;
        return VirtualHost {
            host: copy,
            port: port,
            owned: true,
        };
    }

    /// Free owned host bytes.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.host.len > 0) {
            unsafe { alloc.free(_.host); }
        }
        _.host = &.{};
        _.owned = false;
    }
}

/// Result of parsing `<host>[:port]` (e.g. from `GIT_OVERRIDE_VIRTUAL_HOST`).
pub struct ParseHostResult {
    pub ok: bool = false;
    pub vhost: VirtualHost = VirtualHost {},
    pub err: TransportError = TransportError {};
}

/// Parse `<host>[:port]` into a `VirtualHost`.
/// Mirrors `client::git::blocking_io::connect::parse_host`.
pub fn parseVirtualHost(alloc: std.mem.Allocator, input: []const u8): ParseHostResult {
    if (colon := std.mem.indexOfScalar(u8, input, ':')) {
        const host_part = input[0..colon];
        const port_part = input[colon + 1 ..];
        const port = std.fmt.parseInt(u16, port_part, 10) catch {
            return ParseHostResult {
                ok: false,
                err: TransportError.io(.InvalidInput, "Could not parse virtual host with format <host>[:port]"),
            };
        };
        const vh_opt = VirtualHost.init(alloc, host_part, port);
        if (vh_opt == null) {
            return ParseHostResult {
                ok: false,
                err: TransportError.io(.OutOfMemory, "failed to allocate virtual host"),
            };
        }
        return ParseHostResult { ok: true, vhost: vh_opt.?, err: TransportError.ok() };
    }

    const vh_opt = VirtualHost.init(alloc, input, null);
    if (vh_opt == null) {
        return ParseHostResult {
            ok: false,
            err: TransportError.io(.OutOfMemory, "failed to allocate virtual host"),
        };
    }
    return ParseHostResult { ok: true, vhost: vh_opt.?, err: TransportError.ok() };
}

/// Result of building a git-daemon connect message.
pub struct ConnectMessageResult {
    pub ok: bool = false;
    pub bytes: []u8 = &.{};
    pub err: TransportError = TransportError {};

    /// Free the allocated message buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.bytes.len > 0) {
            unsafe { alloc.free(_.bytes); }
            _.bytes = &.{};
        }
        _.err.deinit(alloc);
    }
}

/// Return `true` if `bytes` contains NUL (`0x00`) or LF (`'\n'`).
fn containsForbiddenDaemonByte(bytes: []const u8): bool {
    for (b of bytes) {
        if (b == 0 || b == '\n') return true;
    }
    return false;
}

/// Encode the git-daemon initial connect payload:
/// `<service> <expanded-path>\0[host=<host>[:<port>]\0][\0version=<N>\0][extra...\0]`
///
/// Mirrors `client::git::message::connect` byte-for-byte.
pub fn gitMessageConnect(
    alloc: std.mem.Allocator,
    service: Service,
    desired_version: Protocol,
    path: []const u8,
    virtual_host: VirtualHost?,
    extra_parameters: []const ExtraParam,
): ConnectMessageResult {
    const expanded = expandPathForShell(alloc, path) catch {
        return ConnectMessageResult {
            ok: false,
            err: TransportError.io(.OutOfMemory, "failed to expand path for shell"),
        };
    };
    defer { unsafe { alloc.free(expanded); } }

    if (containsForbiddenDaemonByte(expanded)) {
        return ConnectMessageResult {
            ok: false,
            err: TransportError.io(.InvalidInput, "git daemon repository paths must not contain NUL or LF"),
        };
    }

    if (vh := virtual_host) {
        if (containsForbiddenDaemonByte(vh.host)) {
            return ConnectMessageResult {
                ok: false,
                err: TransportError.io(.InvalidInput, "git daemon virtual hosts must not contain NUL or LF"),
            };
        }
    }

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, service.asStr()) catch {
        return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
    };
    out.append(alloc, ' ') catch {
        return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
    };
    out.appendSlice(alloc, expanded) catch {
        return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
    };
    out.append(alloc, 0) catch {
        return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
    };

    if (vh := virtual_host) {
        out.appendSlice(alloc, "host=") catch {
            return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
        };
        out.appendSlice(alloc, vh.host) catch {
            return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
        };
        if (p := vh.port) {
            out.append(alloc, ':') catch {
                return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
            };
            let port_buf: [16]u8 = undefined;
            const port_str = std.fmt.bufPrint(&port_buf, "{d}", .{p}) catch "";
            out.appendSlice(alloc, port_str) catch {
                return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
            };
        }
        out.append(alloc, 0) catch {
            return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
        };
    }

    // Only emit version=<N> when desired_version != V1 so V2 servers treat omitted version as V1.
    let extra_params_need_null_prefix = true;
    if (desired_version != .V1) {
        out.append(alloc, 0) catch {
            return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
        };
        out.appendSlice(alloc, desired_version.asParamStr()) catch {
            return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
        };
        out.append(alloc, 0) catch {
            return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
        };
        extra_params_need_null_prefix = false;
    }

    if (extra_parameters.len > 0) {
        if (extra_params_need_null_prefix) {
            out.append(alloc, 0) catch {
                return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
            };
        }
        for (param of extra_parameters) {
            if (!param.appendTo(alloc, &out)) {
                return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
            }
            out.append(alloc, 0) catch {
                return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
            };
        }
    }

    const owned = out.toOwnedSlice(alloc) catch {
        return ConnectMessageResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
    };
    return ConnectMessageResult { ok: true, bytes: owned, err: TransportError.ok() };
}

/// Shared connection state between blocking and async git-protocol connections.
pub struct ConnectionState {
    pub path: []u8 = &.{};
    pub virtual_host: VirtualHost? = null;
    pub desired_version: Protocol = Protocol.V2;
    pub custom_url: ([]u8)? = null;
    pub mode: ConnectMode = ConnectMode.Daemon;

    /// Construct a `ConnectionState` cloning `repository_path`.
    pub static fn init(
        alloc: std.mem.Allocator,
        repository_path: []const u8,
        virtual_host: VirtualHost?,
        desired_version: Protocol,
        mode: ConnectMode,
    ): ConnectionState? {
        const path_copy = unsafe { alloc.dupe(u8, repository_path) } catch return null;
        return ConnectionState {
            path: path_copy,
            virtual_host: virtual_host,
            desired_version: desired_version,
            custom_url: null,
            mode: mode,
        };
    }

    /// Set or clear the custom URL returned by `toUrl()`.
    pub fn setCustomUrl(*_, alloc: std.mem.Allocator, url: ([]const u8)?): bool {
        if (old := _.custom_url) {
            unsafe { alloc.free(old); }
            _.custom_url = null;
        }
        if (u := url) {
            const copy = unsafe { alloc.dupe(u8, u) } catch return false;
            _.custom_url = copy;
        }
        return true;
    }

    /// Render the canonical URL (`custom_url` if set, otherwise `file://<path>`).
    pub fn toUrlAlloc(alloc: std.mem.Allocator): ([]u8)? {
        if (custom := _.custom_url) {
            return unsafe { alloc.dupe(u8, custom) } catch null;
        }
        let out = OwnedBytes.init(alloc);
        out.appendSlice("file://") catch {
            out.deinit();
            return null;
        };
        out.appendSlice(_.path) catch {
            out.deinit();
            return null;
        };
        return out.toOwnedSlice() catch {
            out.deinit();
            return null;
        };
    }

    /// Free all owned memory in `ConnectionState`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) {
            unsafe { alloc.free(_.path); }
            _.path = &.{};
        }
        if (v := _.virtual_host) {
            let mut_v = v;
            mut_v.deinit(alloc);
            _.virtual_host = null;
        }
        if (custom := _.custom_url) {
            unsafe { alloc.free(custom); }
            _.custom_url = null;
        }
    }
}

/// A connection speaking the Git wire protocol over a reader `R` and writer `W`.
/// Works identically for git daemons (`ConnectMode.Daemon`) and spawned local/SSH processes (`ConnectMode.Process`).
pub fn GitConnection(comptime R: type, comptime W: type): type {
    return struct {
        const Self = @This();
        const Ssr = SetServiceResponse(R);

        pub alloc: std.mem.Allocator;
        pub writer: W;
        pub line_provider: StreamingPeekableIter(R);
        pub state: ConnectionState;

        /// Handshake result returned by `GitConnection.handshake`.
        pub const HandshakeOutcome = struct {
            pub ok: bool = false;
            pub response: Ssr = Ssr {},
            pub err: TransportError = TransportError {};

            pub fn deinit(*_, alloc: std.mem.Allocator) {
                _.response.deinit(alloc);
                _.err.deinit(alloc);
            }
        };

        /// Construct a new `GitConnection`.
        pub static fn init(
            alloc: std.mem.Allocator,
            reader: R,
            writer: W,
            desired_version: Protocol,
            repository_path: []const u8,
            virtual_host: VirtualHost?,
            mode: ConnectMode,
            trace: bool,
        ): Self? {
            const state = ConnectionState.init(alloc, repository_path, virtual_host, desired_version, mode) ?? return null;
            return Self {
                alloc: alloc,
                writer: writer,
                line_provider: StreamingPeekableIter(R).init(alloc, reader, &V1_STOP_DELIMITERS, trace) catch unreachable,
                state: state,
            };
        }

        /// Construct a `GitConnection` configured for a spawned local or SSH process.
        pub static fn newForSpawnedProcess(
            alloc: std.mem.Allocator,
            reader: R,
            writer: W,
            desired_version: Protocol,
            repository_path: []const u8,
            trace: bool,
        ): Self? {
            return Self.init(alloc, reader, writer, desired_version, repository_path, null, ConnectMode.Process, trace);
        }

        /// Optionally override the canonical URL returned by `toUrlAlloc`.
        pub fn setCustomUrl(*_, url: ([]const u8)?): bool {
            return _.state.setCustomUrl(_.alloc, url);
        }

        /// Return the canonical URL of this connection.
        pub fn toUrlAlloc(): ([]u8)? {
            return _.state.toUrlAlloc(_.alloc);
        }

        /// Git daemon and process connections persist across multiple requests.
        pub fn connectionPersistsAcrossMultipleRequests(): bool {
            return true;
        }

        /// Plain git connections do not support authentication.
        pub fn setCredentials(*_, _: Credentials): TransportUnitResult {
            return TransportUnitResult.fail(TransportError.authenticationUnsupported());
        }

        /// Perform the Git protocol handshake for `service` with `extra_parameters`.
        pub fn handshake(*_, service: Service, extra_parameters: []const ExtraParam): HandshakeOutcome {
            if (_.state.mode == .Daemon) {
                let msg = gitMessageConnect(
                    _.alloc,
                    service,
                    _.state.desired_version,
                    _.state.path,
                    _.state.virtual_host,
                    extra_parameters,
                );
                defer msg.deinit(_.alloc);
                if (!msg.ok) {
                    return HandshakeOutcome { ok: false, err: msg.err };
                }

                let line_writer = Writer(*W).init(&_.writer);
                line_writer.enableBinaryMode();
                line_writer.writeAll(msg.bytes) catch |e| {
                    return HandshakeOutcome {
                        ok: false,
                        err: TransportError.io(.BrokenPipe, @errorName(e)),
                    };
                };
                line_writer.flush() catch |e| {
                    return HandshakeOutcome {
                        ok: false,
                        err: TransportError.io(.BrokenPipe, @errorName(e)),
                    };
                };
            }

            const detected = detectHandshakeFromIter(R, _.alloc, &_.line_provider);
            if (!detected.ok) {
                return HandshakeOutcome {
                    ok: false,
                    err: detected.err,
                };
            }

            const refs_reader: ExtendedPacketReader(R)? = if (detected.has_refs)
                ExtendedPacketReader(R).init(&_.line_provider)
            else
                null;

            return HandshakeOutcome {
                ok: true,
                response: Ssr {
                    actual_protocol: detected.protocol,
                    capabilities: detected.capabilities,
                    refs: refs_reader,
                },
                err: TransportError.ok(),
            };
        }

        /// Open a `RequestWriter` for sending a request and reading the server's response.
        pub fn request(
            *_,
            write_mode: WriteMode,
            on_into_read: MessageKind,
            trace: bool,
        ): RequestWriter(*W, R) {
            return RequestWriter(*W, R).newFromBufread(
                &_.writer,
                ExtendedPacketReader(R).init(&_.line_provider),
                write_mode,
                on_into_read,
                trace,
            );
        }

        /// Invoke a Protocol V2 command with `capabilities` and optional `arguments`.
        pub fn invoke(
            *_,
            command: []const u8,
            capabilities: []const CommandCapability,
            arguments: ([]const []const u8)?,
            trace: bool,
        ): PacketLineError!ExtendedPacketReader(R) {
            let req = _.request(WriteMode.OneLfTerminatedLinePerWriteCall, MessageKind.flush(), trace);
            return invokeV2WithWriter(*W, R, _.alloc, &req, command, capabilities, arguments);
        }

        /// Free all owned resources of this connection.
        pub fn deinit(*_) {
            _.line_provider.deinit();
            _.state.deinit(_.alloc);
        }
    };
}
