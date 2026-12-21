// Core non-IO types, protocol/service enums, and error hierarchy for `gix-transport`.
// Ported from `crates.io/gix-transport@0.63.0` (`src/lib.rs`, `src/client/non_io_types.rs`).

const std = @import("std");
import { PacketLineRef } from "gix-packetline";

/// The version of the way client and server communicate.
pub enum Protocol {
    /// Version 0 is like V1, but doesn't show capabilities at all, at least when hosted without `git-daemon`.
    V0 = 0,
    /// Version 1 was the first one conceived and is stateful.
    V1 = 1,
    /// A command-based and stateless protocol with clear semantics. This is the default.
    V2 = 2,

    /// Return the default protocol version (`Protocol.V2`).
    pub static fn defaultVersion(): Protocol {
        return Protocol.V2;
    }

    /// Return the numeric protocol version value (0, 1, or 2).
    pub fn asUsize(): usize {
        return switch (_) {
            .V0 => 0,
            .V1 => 1,
            .V2 => 2,
        };
    }

    /// Return the wire representation of the protocol version (`"0"`, `"1"`, `"2"`).
    pub fn asStr(): []const u8 {
        return switch (_) {
            .V0 => "0",
            .V1 => "1",
            .V2 => "2",
        };
    }

    /// Return the `version=N` parameter string.
    pub fn asParamStr(): []const u8 {
        return switch (_) {
            .V0 => "version=0",
            .V1 => "version=1",
            .V2 => "version=2",
        };
    }

    /// Parse a protocol version from a version line such as `"version 1"` or `"version 2"`.
    pub static fn fromVersionLine(line: []const u8): Protocol? {
        if (std.mem.eql(u8, line, "version 0")) return Protocol.V0;
        if (std.mem.eql(u8, line, "version 1")) return Protocol.V1;
        if (std.mem.eql(u8, line, "version 2")) return Protocol.V2;
        return null;
    }

    /// Parse a protocol version from its numeric value (`0`, `1`, `2`).
    pub static fn fromUsize(v: usize): Protocol? {
        return switch (v) {
            0 => Protocol.V0,
            1 => Protocol.V1,
            2 => Protocol.V2,
            else => null,
        };
    }

    /// Check equality with another `Protocol`.
    pub fn eql(other: Protocol): bool {
        return _.asUsize() == other.asUsize();
    }

    /// Compare ordering with another `Protocol` (`-1`, `0`, `1`).
    pub fn cmp(other: Protocol): i8 {
        const a = _.asUsize();
        const b = other.asUsize();
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }
}

/// The kind of service to invoke on the client or the server side.
pub enum Service {
    /// The service sending packs from a server to the client. Used for fetching pack data.
    UploadPack,
    /// The service receiving packs produced by the client, who sends a pack to the server.
    ReceivePack,

    /// Render this instance as a string recognized by the git transport layer, like `git-upload-pack`.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .UploadPack => "git-upload-pack",
            .ReceivePack => "git-receive-pack",
        };
    }

    /// Render this instance as a subcommand understood by the `git` program, like `upload-pack`.
    pub fn asGitSubcommand(): []const u8 {
        return switch (_) {
            .UploadPack => "upload-pack",
            .ReceivePack => "receive-pack",
        };
    }

    /// Parse a service from its wire name (`git-upload-pack` or `git-receive-pack`).
    pub static fn fromStr(raw: []const u8): Service? {
        if (std.mem.eql(u8, raw, "git-upload-pack")) return Service.UploadPack;
        if (std.mem.eql(u8, raw, "git-receive-pack")) return Service.ReceivePack;
        return null;
    }

    /// Check equality with another `Service`.
    pub fn eql(other: Service): bool {
        return _ == other;
    }
}

/// Configure how a `RequestWriter` behaves when writing bytes.
pub enum WriteMode {
    /// Each write call writes the bytes verbatim as one or more packet lines.
    /// Typically used for sending packs whose exact size is not known in advance.
    Binary,
    /// Each write call assumes text in the input, assures a trailing newline and writes it as a single packet line.
    /// This is the default mode.
    OneLfTerminatedLinePerWriteCall,

    /// Return the default write mode (`OneLfTerminatedLinePerWriteCall`).
    pub static fn defaultMode(): WriteMode {
        return WriteMode.OneLfTerminatedLinePerWriteCall;
    }

    /// Return `true` if this mode is `Binary`.
    pub fn isBinary(): bool {
        return _ == .Binary;
    }

    /// Return `true` if this mode is `OneLfTerminatedLinePerWriteCall`.
    pub fn isText(): bool {
        return _ == .OneLfTerminatedLinePerWriteCall;
    }

    /// Check equality with another `WriteMode`.
    pub fn eql(other: WriteMode): bool {
        return _ == other;
    }
}

/// Discriminant for `MessageKind`.
pub enum MessageKindTag {
    Flush,
    Delimiter,
    ResponseEnd,
    Text,
}

/// The kind of packet line to write when transforming a `RequestWriter` into an `ExtendedBufRead`.
pub union(MessageKindTag) MessageKind {
    /// A `flush` packet (`0000`).
    Flush: void,
    /// A V2 delimiter (`0001`).
    Delimiter: void,
    /// The end of a response (`0002`).
    ResponseEnd: void,
    /// The given text line.
    Text: []const u8,

    /// Construct a `Flush` message kind.
    pub static fn flush(): MessageKind {
        return MessageKind { .Flush = {} };
    }

    /// Construct a `Delimiter` message kind.
    pub static fn delimiter(): MessageKind {
        return MessageKind { .Delimiter = {} };
    }

    /// Construct a `ResponseEnd` message kind.
    pub static fn responseEnd(): MessageKind {
        return MessageKind { .ResponseEnd = {} };
    }

    /// Construct a `Text` message kind.
    pub static fn text(bytes: []const u8): MessageKind {
        return MessageKind { .Text = bytes };
    }

    /// Convert a `PacketLineRef` delimiter into a `MessageKind`, or `null` for `Data`.
    pub static fn fromPacketLineRef(line: PacketLineRef): MessageKind? {
        return switch (line) {
            .Flush => MessageKind.flush(),
            .Delimiter => MessageKind.delimiter(),
            .ResponseEnd => MessageKind.responseEnd(),
            .Data => null,
        };
    }

    /// Convert a delimiter `MessageKind` to a `PacketLineRef`.
    pub fn toPacketLineRef(): PacketLineRef {
        return switch (_) {
            .Flush => PacketLineRef.flush(),
            .Delimiter => PacketLineRef.delimiter(),
            .ResponseEnd => PacketLineRef.responseEnd(),
            .Text => |t| PacketLineRef.data(t),
        };
    }

    /// Check equality with another `MessageKind`.
    pub fn eql(other: MessageKind): bool {
        return switch (_) {
            .Flush => other == .Flush,
            .Delimiter => other == .Delimiter,
            .ResponseEnd => other == .ResponseEnd,
            .Text => |a| switch (other) {
                .Text => |b| std.mem.eql(u8, a, b),
                else => false,
            },
        };
    }
}

/// An extra parameter passed during handshake (`key=value` or `key`).
pub struct ExtraParam {
    pub key: []const u8 = "";
    pub value: ([]const u8)? = null;

    /// Construct a `key=value` extra parameter.
    pub static fn keyValue(key: []const u8, value: []const u8): ExtraParam {
        return ExtraParam { key: key, value: value };
    }

    /// Construct a value-less `key` extra parameter.
    pub static fn keyOnly(key: []const u8): ExtraParam {
        return ExtraParam { key: key, value: null };
    }

    /// Append the formatted parameter (`key=value` or `key`) to `out`.
    pub fn appendTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): bool {
        out.appendSlice(alloc, _.key) catch return false;
        if (val := _.value) {
            out.append(alloc, '=') catch return false;
            out.appendSlice(alloc, val) catch return false;
        }
        return true;
    }
}

/// High-level error classification mirroring `gix_error::Class`.
pub enum ErrorClass {
    None,
    Validation,
    Unsupported,
    Corruption,
    Unauthenticated,
    Retryable,
    NotFound,
    ResourceExhausted,
    PermissionDenied,
    Io,
}

/// Standardized I/O error kinds mirroring `std::io::ErrorKind` for transport classification.
pub enum IoErrorKind {
    Other,
    Interrupted,
    UnexpectedEof,
    TimedOut,
    BrokenPipe,
    AddrInUse,
    ConnectionAborted,
    ConnectionReset,
    ConnectionRefused,
    OutOfMemory,
    NotFound,
    PermissionDenied,
    InvalidInput,

    /// Conservative retry policy: only transient interruption/timeout errors are directly retryable.
    pub fn canRetry(): bool {
        return switch (_) {
            .Interrupted, .TimedOut => true,
            else => false,
        };
    }

    /// Lenient retry policy: includes connection resets, broken pipes, EOF, and resource exhaustion.
    pub fn canRetryLenient(): bool {
        return switch (_) {
            .Interrupted,
            .UnexpectedEof,
            .TimedOut,
            .BrokenPipe,
            .AddrInUse,
            .ConnectionAborted,
            .ConnectionReset,
            .ConnectionRefused,
            .OutOfMemory,
            => true,
            else => false,
        };
    }

    /// Return the semantic `ErrorClass` for this I/O error kind.
    pub fn classification(): ErrorClass {
        return switch (_) {
            .NotFound => ErrorClass.NotFound,
            .OutOfMemory => ErrorClass.ResourceExhausted,
            .PermissionDenied => ErrorClass.PermissionDenied,
            .InvalidInput => ErrorClass.Validation,
            else => ErrorClass.Io,
        };
    }

    /// Human-readable description of this I/O error kind.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .Other => "other error",
            .Interrupted => "operation interrupted",
            .UnexpectedEof => "unexpected end of file",
            .TimedOut => "timed out",
            .BrokenPipe => "broken pipe",
            .AddrInUse => "address in use",
            .ConnectionAborted => "connection aborted",
            .ConnectionReset => "connection reset",
            .ConnectionRefused => "connection refused",
            .OutOfMemory => "out of memory",
            .NotFound => "entity not found",
            .PermissionDenied => "permission denied",
            .InvalidInput => "invalid input",
        };
    }
}

/// Details carried by an HTTP 401 authentication failure.
/// Callers can inspect `www_authenticate` and forward challenges to credential helpers.
pub struct AuthenticationRequired {
    pub www_authenticate: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty;

    /// Construct an empty `AuthenticationRequired` payload.
    pub static fn init(): AuthenticationRequired {
        return AuthenticationRequired {};
    }

    /// Record a `WWW-Authenticate` header value in server-supplied order.
    pub fn addChallenge(*_, alloc: std.mem.Allocator, value: []const u8): bool {
        const copy = unsafe { alloc.dupe(u8, value) } catch return false;
        _.www_authenticate.append(alloc, copy) catch {
            unsafe { alloc.free(copy); }
            return false;
        };
        return true;
    }

    /// Return the number of recorded `WWW-Authenticate` challenges.
    pub fn len(): usize {
        return _.www_authenticate.items.len;
    }

    /// Return `true` if no challenges were recorded.
    pub fn isEmpty(): bool {
        return _.www_authenticate.items.len == 0;
    }

    /// Return the `i`-th `WWW-Authenticate` header value, or `null`.
    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.www_authenticate.items.len) return null;
        return _.www_authenticate.items[idx];
    }

    /// Return the error classification (`ErrorClass.Unauthenticated`).
    pub fn classification(): ErrorClass {
        return ErrorClass.Unauthenticated;
    }

    /// Return the display message (`"Received HTTP status 401"`).
    pub fn display(): []const u8 {
        return "Received HTTP status 401";
    }

    /// Free all owned challenge strings.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (item of _.www_authenticate.items) {
            unsafe { alloc.free(item); }
        }
        _.www_authenticate.deinit(alloc);
    }
}

/// Discriminant for `TransportError`.
pub enum TransportErrorKind {
    None,
    MissingHandshake,
    Io,
    Capabilities,
    LineDecode,
    ExpectedLine,
    ExpectedDataLine,
    AuthenticationUnsupported,
    AuthenticationRefused,
    UnsupportedProtocolVersion,
    InvokeProgram,
    Http,
    SshInvocation,
    AmbiguousPath,
}

/// The error type used across `gix-transport` client methods, preserving classification semantics.
pub struct TransportError {
    pub kind: TransportErrorKind = TransportErrorKind.None;
    pub io_kind: IoErrorKind = IoErrorKind.Other;
    pub class_override: ErrorClass = ErrorClass.None;
    pub explicit_retryable: bool = false;
    pub message: []const u8 = "";
    pub detail: []const u8 = "";
    pub owned_message: ([]u8)? = null;
    pub owned_detail: ([]u8)? = null;

    /// Construct a non-error sentinel.
    pub static fn ok(): TransportError {
        return TransportError {};
    }

    /// Return `true` if this represents no error.
    pub fn isOk(): bool {
        return _.kind == .None;
    }

    /// Construct `MissingHandshake`.
    pub static fn missingHandshake(): TransportError {
        return TransportError {
            kind: TransportErrorKind.MissingHandshake,
            message: "A request was performed without performing the handshake first",
        };
    }

    /// Construct an `Io` error with the specified `IoErrorKind`.
    pub static fn io(io_kind: IoErrorKind, detail: []const u8): TransportError {
        return TransportError {
            kind: TransportErrorKind.Io,
            io_kind: io_kind,
            message: "An IO error occurred when talking to the server",
            detail: if (detail.len > 0) detail else io_kind.asStr(),
        };
    }

    /// Construct a `Capabilities` parse error.
    pub static fn capabilities(detail: []const u8, err_class: ErrorClass): TransportError {
        return TransportError {
            kind: TransportErrorKind.Capabilities,
            class_override: err_class,
            message: "Capabilities could not be parsed",
            detail: detail,
        };
    }

    /// Construct a `LineDecode` error.
    pub static fn lineDecode(detail: []const u8): TransportError {
        return TransportError {
            kind: TransportErrorKind.LineDecode,
            class_override: ErrorClass.Corruption,
            message: "A packet line could not be decoded",
            detail: detail,
        };
    }

    /// Construct an `ExpectedLine` error (e.g. `"text"`, `"version"`).
    pub static fn expectedLine(expected: []const u8): TransportError {
        return TransportError {
            kind: TransportErrorKind.ExpectedLine,
            message: "An expected line was missing",
            detail: expected,
        };
    }

    /// Construct an `ExpectedDataLine` error.
    pub static fn expectedDataLine(): TransportError {
        return TransportError {
            kind: TransportErrorKind.ExpectedDataLine,
            message: "Expected a data line, but got a delimiter",
        };
    }

    /// Construct an `AuthenticationUnsupported` error.
    pub static fn authenticationUnsupported(): TransportError {
        return TransportError {
            kind: TransportErrorKind.AuthenticationUnsupported,
            message: "The transport layer does not support authentication",
        };
    }

    /// Construct an `AuthenticationRefused` error.
    pub static fn authenticationRefused(reason: []const u8): TransportError {
        return TransportError {
            kind: TransportErrorKind.AuthenticationRefused,
            message: "The transport layer refuses to use the given credentials",
            detail: reason,
        };
    }

    /// Construct an `UnsupportedProtocolVersion` error.
    pub static fn unsupportedProtocolVersion(version: []const u8): TransportError {
        return TransportError {
            kind: TransportErrorKind.UnsupportedProtocolVersion,
            message: "The protocol version indicated by server is unsupported",
            detail: version,
        };
    }

    /// Construct an `UnsupportedProtocolVersion` error with an owned copy of `version`.
    pub static fn unsupportedProtocolVersionOwned(alloc: std.mem.Allocator, version: []const u8): TransportError {
        const copy = unsafe { alloc.dupe(u8, version) } catch {
            return TransportError.unsupportedProtocolVersion(version);
        };
        return TransportError {
            kind: TransportErrorKind.UnsupportedProtocolVersion,
            message: "The protocol version indicated by server is unsupported",
            detail: copy,
            owned_detail: copy,
        };
    }

    /// Construct an `InvokeProgram` error.
    pub static fn invokeProgram(command: []const u8, io_kind: IoErrorKind): TransportError {
        return TransportError {
            kind: TransportErrorKind.InvokeProgram,
            io_kind: io_kind,
            message: "Failed to invoke program",
            detail: command,
        };
    }

    /// Construct an `Http` error.
    pub static fn http(detail: []const u8, err_class: ErrorClass, io_kind: IoErrorKind, retryable: bool): TransportError {
        return TransportError {
            kind: TransportErrorKind.Http,
            io_kind: io_kind,
            class_override: err_class,
            explicit_retryable: retryable,
            message: detail,
            detail: detail,
        };
    }

    /// Construct an `SshInvocation` error.
    pub static fn sshInvocation(detail: []const u8, err_class: ErrorClass): TransportError {
        return TransportError {
            kind: TransportErrorKind.SshInvocation,
            class_override: err_class,
            message: "Failed to prepare SSH invocation",
            detail: detail,
        };
    }

    /// Construct an `AmbiguousPath` error.
    pub static fn ambiguousPath(path: []const u8): TransportError {
        return TransportError {
            kind: TransportErrorKind.AmbiguousPath,
            message: "The repository path could be mistaken for a command-line argument",
            detail: path,
        };
    }

    /// Construct an `AmbiguousPath` error with an owned copy of `path`.
    pub static fn ambiguousPathOwned(alloc: std.mem.Allocator, path: []const u8): TransportError {
        const copy = unsafe { alloc.dupe(u8, path) } catch return TransportError.ambiguousPath(path);
        return TransportError {
            kind: TransportErrorKind.AmbiguousPath,
            message: "The repository path could be mistaken for a command-line argument",
            detail: copy,
            owned_detail: copy,
        };
    }

    /// Return the effective error classification.
    pub fn classification(): ErrorClass {
        if (_.class_override != .None) return _.class_override;
        return switch (_.kind) {
            .None => ErrorClass.None,
            .MissingHandshake, .AmbiguousPath => ErrorClass.Validation,
            .AuthenticationUnsupported, .UnsupportedProtocolVersion => ErrorClass.Unsupported,
            .ExpectedLine, .ExpectedDataLine, .LineDecode => ErrorClass.Corruption,
            .Io, .InvokeProgram => _.io_kind.classification(),
            .Http => if (_.explicit_retryable) ErrorClass.Retryable else _.io_kind.classification(),
            .Capabilities => ErrorClass.Corruption,
            .SshInvocation => ErrorClass.Validation,
            .AuthenticationRefused => ErrorClass.None,
        };
    }

    /// Return `true` if the error is classified as `Validation`.
    pub fn isValidation(): bool {
        return _.classification() == .Validation;
    }

    /// Return `true` if the error is classified as `Unsupported`.
    pub fn isUnsupported(): bool {
        return _.classification() == .Unsupported;
    }

    /// Return `true` if the error is classified as `Corruption`.
    pub fn isCorrupted(): bool {
        return _.classification() == .Corruption;
    }

    /// Return `true` if the error is classified as `Unauthenticated`.
    pub fn isUnauthenticated(): bool {
        return _.classification() == .Unauthenticated;
    }

    /// Return `true` if the error is classified as `NotFound`.
    pub fn isNotFound(): bool {
        return _.classification() == .NotFound;
    }

    /// Return `true` if the error is classified as `ResourceExhausted`.
    pub fn isResourceExhausted(): bool {
        return _.classification() == .ResourceExhausted;
    }

    /// Return `true` if the error carries an explicit retryable marker.
    pub fn isRetryable(): bool {
        return _.explicit_retryable || _.classification() == .Retryable;
    }

    /// Conservative retry check (matches `gix_error::classify(err).can_retry()`).
    pub fn canRetry(): bool {
        if (_.explicit_retryable) return true;
        return switch (_.kind) {
            .Io, .InvokeProgram, .Http => _.io_kind.canRetry(),
            else => false,
        };
    }

    /// Lenient retry check (matches `gix_error::classify(err).can_retry_lenient()`).
    pub fn canRetryLenient(): bool {
        if (_.explicit_retryable) return true;
        return switch (_.kind) {
            .Io, .InvokeProgram, .Http => _.io_kind.canRetryLenient(),
            else => false,
        };
    }

    /// Free any heap-owned strings inside this error.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (m := _.owned_message) {
            unsafe { alloc.free(m); }
            _.owned_message = null;
        }
        if (d := _.owned_detail) {
            unsafe { alloc.free(d); }
            _.owned_detail = null;
        }
    }
}
