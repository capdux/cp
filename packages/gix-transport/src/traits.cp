// Transport trait abstractions (blocking & async), V2 command invocation, and configuration types.
// Ported from `crates.io/gix-transport@0.63.0`
// (`src/client/traits.rs`, `src/client/blocking_io/traits.rs`,
//  `src/client/async_io/traits.rs`, `src/client/async_io/mod.rs`).

const std = @import("std");
import { Credentials } from "gix-sec";
import { PacketLineError } from "gix-packetline";
import {
    Protocol,
    Service,
    WriteMode,
    MessageKind,
    ExtraParam,
    IoErrorKind,
    TransportError,
} from "./types.cp";
import { Capabilities } from "./capabilities.cp";
import {
    ExtendedPacketReader,
    RequestWriter,
    SetServiceResponse,
    TransportUnitResult,
} from "./bufread_ext.cp";

/// A single capability entry (`name` or `name=value`) sent when invoking a Protocol V2 command.
pub struct CommandCapability {
    pub name: []const u8 = "";
    pub value: ([]const u8)? = null;

    /// Construct a bare capability toggle (no value).
    pub static fn flag(name: []const u8): CommandCapability {
        return CommandCapability { name: name, value: null };
    }

    /// Construct a `name=value` capability entry.
    pub static fn withValue(name: []const u8, value: []const u8): CommandCapability {
        return CommandCapability { name: name, value: value };
    }

    /// Format this capability into `out` as `name` or `name=value`.
    pub fn formatInto(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): bool {
        out.appendSlice(alloc, _.name) catch return false;
        if (val := _.value) {
            out.append(alloc, '=') catch return false;
            out.appendSlice(alloc, val) catch return false;
        }
        return true;
    }
}

/// Format a Protocol V2 `command=<cmd>` line, capabilities, and optional delimiter + arguments
/// into any `RequestWriter(W, R)` and convert it into the response `ExtendedPacketReader(R)`.
///
/// Mirrors `TransportV2Ext::invoke` in `client/blocking_io/traits.rs` and `client/async_io/traits.rs`.
pub fn invokeV2WithWriter(
    comptime W: type,
    comptime R: type,
    alloc: std.mem.Allocator,
    writer: *RequestWriter(W, R),
    command: []const u8,
    capabilities: []const CommandCapability,
    arguments: ([]const []const u8)?,
): PacketLineError!ExtendedPacketReader(R) {
    let line_buf = std.ArrayListUnmanaged(u8).empty;
    defer line_buf.deinit(alloc);

    line_buf.appendSlice(alloc, "command=") catch return PacketLineError.OutOfMemory;
    line_buf.appendSlice(alloc, command) catch return PacketLineError.OutOfMemory;
    try writer.writeAll(line_buf.items);

    for (cap of capabilities) {
        line_buf.clearRetainingCapacity();
        if (!cap.formatInto(alloc, &line_buf)) {
            return PacketLineError.OutOfMemory;
        }
        try writer.writeAll(line_buf.items);
    }

    if (args := arguments) {
        try writer.writeMessage(MessageKind.delimiter());
        for (arg of args) {
            try writer.writeAll(arg);
        }
    }

    return writer.intoRead();
}

/// Check whether `actual_protocol` is accepted by `supported_versions`.
/// An empty `supported_versions` slice accepts any protocol version.
pub fn isProtocolVersionSupported(supported_versions: []const Protocol, actual_protocol: Protocol): bool {
    if (supported_versions.len == 0) return true;
    for (v of supported_versions) {
        if (v.eql(actual_protocol)) return true;
    }
    return false;
}

/// Common non-I/O transport metadata shared across blocking and async transport implementations.
/// Mirrors `client::TransportWithoutIO`.
pub struct TransportInfo {
    pub url: []const u8 = "";
    pub persistent: bool = true;
    pub supports_auth: bool = false;
    pub supported_versions: []const Protocol = &.{};

    /// Return `true` if `version` is supported by this transport.
    pub fn supportsVersion(version: Protocol): bool {
        return isProtocolVersionSupported(_.supported_versions, version);
    }

    /// Return `true` if the transport connection persists across multiple requests.
    pub fn connectionPersistsAcrossMultipleRequests(): bool {
        return _.persistent;
    }
}

/// Lifecycle state for async transport operations (mirroring `client::async_io`).
pub enum AsyncTransportPhase {
    Idle,
    Handshaking,
    Ready,
    WritingRequest,
    ReadingResponse,
    Closed,
}

/// Lightweight async transport state tracker for cooperative state-machine drivers
/// (`client::async_io::{traits, request, bufread_ext, connect}`).
pub struct AsyncTransportState {
    pub phase: AsyncTransportPhase = AsyncTransportPhase.Idle;
    pub desired_version: Protocol = Protocol.V2;
    pub actual_version: Protocol = Protocol.V2;
    pub service: Service? = null;
    pub persistent: bool = true;
    pub trace: bool = false;
    pub bytes_sent: u64 = 0;
    pub bytes_received: u64 = 0;

    /// Initialize an async transport state tracker.
    pub static fn init(desired_version: Protocol, persistent: bool, trace: bool): AsyncTransportState {
        return AsyncTransportState {
            phase: AsyncTransportPhase.Idle,
            desired_version: desired_version,
            actual_version: desired_version,
            service: null,
            persistent: persistent,
            trace: trace,
            bytes_sent: 0,
            bytes_received: 0,
        };
    }

    /// Transition to `Handshaking` for `service`.
    pub fn beginHandshake(*_, service: Service) {
        _.service = service;
        _.phase = AsyncTransportPhase.Handshaking;
    }

    /// Record handshake completion with the negotiated `actual_version`.
    pub fn completeHandshake(*_, actual_version: Protocol) {
        _.actual_version = actual_version;
        _.phase = AsyncTransportPhase.Ready;
    }

    /// Transition to `WritingRequest` (fails with `MissingHandshake` if handshake has not completed).
    pub fn beginRequest(*_): TransportUnitResult {
        if (_.service == null || _.phase == .Idle || _.phase == .Closed) {
            return TransportUnitResult.fail(TransportError.missingHandshake());
        }
        _.phase = AsyncTransportPhase.WritingRequest;
        return TransportUnitResult.success();
    }

    /// Transition from `WritingRequest` to `ReadingResponse`.
    pub fn beginResponse(*_) {
        _.phase = AsyncTransportPhase.ReadingResponse;
    }

    /// Mark the current request/response cycle complete and return to `Ready`.
    pub fn finishResponse(*_) {
        _.phase = AsyncTransportPhase.Ready;
    }

    /// Close the async transport.
    pub fn close(*_) {
        _.phase = AsyncTransportPhase.Closed;
    }

    /// Record bytes written over the transport.
    pub fn recordSent(*_, n: usize) {
        _.bytes_sent += @as(u64, n);
    }

    /// Record bytes read from the transport.
    pub fn recordReceived(*_, n: usize) {
        _.bytes_received += @as(u64, n);
    }
}

/// Non-owning vtable for `TransportWithoutIO` dynamic dispatch across concrete transports.
pub struct TransportWithoutIOVTable {
    pub setCredentials: *const fn (ctx: *anyopaque, creds: Credentials) TransportUnitResult;
    pub toUrl: *const fn (ctx: *anyopaque) []const u8;
    pub supportedProtocolVersions: *const fn (ctx: *anyopaque) []const Protocol;
    pub connectionPersists: *const fn (ctx: *anyopaque) bool;
}

/// Type-erased handle implementing `TransportWithoutIO`.
pub struct DynTransportWithoutIO {
    pub ctx: *anyopaque;
    pub vtable: *const TransportWithoutIOVTable;

    /// Set credentials on the underlying transport.
    pub fn setCredentials(*_, creds: Credentials): TransportUnitResult {
        return _.vtable.setCredentials(_.ctx, creds);
    }

    /// Return the canonical URL of the underlying transport.
    pub fn toUrl(): []const u8 {
        return _.vtable.toUrl(_.ctx);
    }

    /// Return supported protocol versions (empty means any version is accepted).
    pub fn supportedProtocolVersions(): []const Protocol {
        return _.vtable.supportedProtocolVersions(_.ctx);
    }

    /// Return `true` if the connection persists across multiple requests.
    pub fn connectionPersistsAcrossMultipleRequests(): bool {
        return _.vtable.connectionPersists(_.ctx);
    }
}

/// Default `set_credentials` helper returning `AuthenticationUnsupported`.
pub fn defaultSetCredentialsUnsupported(_: Credentials): TransportUnitResult {
    return TransportUnitResult.fail(TransportError.authenticationUnsupported());
}
