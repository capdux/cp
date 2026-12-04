// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 public Error, ProtoError, UserError, SendError, Initiator, Protocol (ext.rs),
// and migrated `proto_err!` and `ready!` macros from `src/lib.rs`.

import {
    Reason,
    REASON_NO_ERROR,
    REASON_PROTOCOL_ERROR,
    StreamId,
} from "./frame_core.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;
/// Compile-time feature gate mirroring Cargo `stream` feature.
const FEATURE_STREAM: bool = true;

/// Represents the `:protocol` pseudo-header used by the Extended CONNECT Protocol (RFC 8441).
///
/// Mirrors `h2::ext::Protocol` (`src/ext.rs`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Protocol {
    /// UTF-8 protocol token bytes (e.g. `"websocket"`, `"webtransport"`).
    pub value: string = "";

    /// Converts a static string into a `Protocol`.
    pub static fn fromStatic(val: string): Protocol {
        return Protocol{ value: val };
    }

    /// Converts a byte slice into a `Protocol`.
    pub static fn fromStr(val: string): Protocol {
        return Protocol{ value: val };
    }

    /// Returns a string representation of the `:protocol` header value.
    pub fn asStr(): string {
        return _.value;
    }

    /// Returns true if the protocol string is empty.
    pub fn isEmpty(): bool {
        return _.value.len == 0;
    }

    /// Returns true if two `Protocol` values are byte-for-byte equal.
    pub fn eq(other: Protocol): bool {
        if (_.value.len != other.value.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.value.len) {
            if (_.value[i] != other.value[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// Identifies which party initiated an HTTP/2 stream reset or connection GOAWAY.
///
/// Mirrors `h2::proto::Initiator` (`src/proto/error.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Initiator {
    /// Initiated explicitly by local user code (e.g. `SendStream::send_reset`).
    User,
    /// Initiated internally by the `h2` protocol library due to a detected error.
    Library,
    /// Received in a wire frame from the remote peer.
    Remote,

    /// Returns true if initiated by the `h2` library.
    pub fn isLibrary(): bool {
        return _.eq(Initiator.Library);
    }

    /// Returns true if initiated by local user code.
    pub fn isUser(): bool {
        return _.eq(Initiator.User);
    }

    /// Returns true if initiated by the remote peer.
    pub fn isRemote(): bool {
        return _.eq(Initiator.Remote);
    }

    /// Returns true if `self` equals `other`.
    pub fn eq(other: Initiator): bool {
        match (_) {
            Initiator.User => {
                match (other) {
                    Initiator.User => return true;
                    else => return false;
                }
            }
            Initiator.Library => {
                match (other) {
                    Initiator.Library => return true;
                    else => return false;
                }
            }
            Initiator.Remote => {
                match (other) {
                    Initiator.Remote => return true;
                    else => return false;
                }
            }
        }
    }
}

/// Errors resulting from invalid API usage by the local user of `h2`.
///
/// Mirrors `h2::codec::UserError` (`src/codec/error.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum UserError {
    /// The stream ID is no longer accepting frames.
    InactiveStreamId,
    /// The stream is not currently expecting a frame of this type.
    UnexpectedFrameType,
    /// The payload size is too big to fit in the configured frame size.
    PayloadTooBig,
    /// The application attempted to initiate too many streams to remote.
    Rejected,
    /// The released capacity is larger than claimed capacity.
    ReleaseCapacityTooBig,
    /// The stream ID space is overflowed; a new connection is needed.
    OverflowedStreamId,
    /// Illegal headers, such as connection-specific headers.
    MalformedHeaders,
    /// Request submitted with relative URI.
    MissingUriSchemeAndAuthority,
    /// Calls `SendResponse::poll_reset` after having called `send_response`.
    PollResetAfterSendResponse,
    /// Calls `PingPong::send_ping` before receiving a pong.
    SendPingWhilePending,
    /// Tries to update local SETTINGS while ACK has not been received.
    SendSettingsWhilePending,
    /// Tries to send push promise to peer who has disabled server push.
    PeerDisabledServerPush,
    /// Invalid HTTP/2 frame or header argument supplied by user.
    InvalidInput,
}

/// Returns a human-readable description for a [`UserError`].
pub fn userErrorDescription(err: UserError): string {
    match (err) {
        UserError.InactiveStreamId => return "inactive stream";
        UserError.UnexpectedFrameType => return "unexpected frame type";
        UserError.PayloadTooBig => return "payload too big";
        UserError.Rejected => return "rejected";
        UserError.ReleaseCapacityTooBig => return "release capacity too big";
        UserError.OverflowedStreamId => return "stream ID overflowed";
        UserError.MalformedHeaders => return "malformed headers";
        UserError.MissingUriSchemeAndAuthority => return "request URI missing scheme and authority";
        UserError.PollResetAfterSendResponse => return "poll_reset after send_response is illegal";
        UserError.SendPingWhilePending => return "send_ping before received previous pong";
        UserError.SendSettingsWhilePending => return "sending SETTINGS before received previous ACK";
        UserError.PeerDisabledServerPush => return "sending PUSH_PROMISE to peer who disabled server push";
        UserError.InvalidInput => return "invalid user input";
    }
}

/// Coarse I/O error classification mirroring `std::io::ErrorKind`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IoErrorKind {
    /// No I/O error.
    None,
    /// Connection was reset by peer.
    ConnectionReset,
    /// Connection was aborted.
    ConnectionAborted,
    /// Broken pipe during write.
    BrokenPipe,
    /// Operation would block (non-blocking I/O).
    WouldBlock,
    /// Unexpected end of file.
    UnexpectedEof,
    /// Operation timed out.
    TimedOut,
    /// Invalid data received on transport.
    InvalidData,
    /// Other transport error.
    Other,
}

/// Discriminant for [`ProtoError`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ProtoErrorKind {
    /// Stream-level reset error.
    Reset,
    /// Connection-level GOAWAY error.
    GoAway,
    /// Underlying transport I/O error.
    Io,
}

/// Internal protocol-level error (`proto::Error`, `src/proto/error.rs`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ProtoError {
    /// Error variant discriminant.
    pub err_kind: ProtoErrorKind = ProtoErrorKind.GoAway;
    /// Stream identifier (meaningful when `err_kind == Reset`).
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// HTTP/2 reason code (meaningful for `Reset` and `GoAway`).
    pub err_reason: Reason = Reason{ code: 0 };
    /// Party that initiated the error.
    pub initiator: Initiator = Initiator.Library;
    /// Optional opaque GOAWAY debug data.
    pub debug_data: string = "";
    /// Transport I/O error kind (meaningful when `err_kind == Io`).
    pub io_kind: IoErrorKind = IoErrorKind.None;

    /// Constructs a connection-level `GoAway` protocol error.
    pub static fn goAway(debug: string, r: Reason, init: Initiator): ProtoError {
        return ProtoError{
            err_kind: ProtoErrorKind.GoAway,
            stream_id: StreamId.zero(),
            err_reason: r,
            initiator: init,
            debug_data: debug,
            io_kind: IoErrorKind.None,
        };
    }

    /// Constructs a stream-level `Reset` protocol error.
    pub static fn reset(sid: StreamId, r: Reason, init: Initiator): ProtoError {
        return ProtoError{
            err_kind: ProtoErrorKind.Reset,
            stream_id: sid,
            err_reason: r,
            initiator: init,
            debug_data: "",
            io_kind: IoErrorKind.None,
        };
    }

    /// Constructs a library-initiated `GoAway` error with reason `r`.
    pub static fn libraryGoAway(r: Reason): ProtoError {
        return ProtoError.goAway("", r, Initiator.Library);
    }

    /// Constructs a library-initiated `GoAway` error with debug data and reason `r`.
    pub static fn libraryGoAwayData(r: Reason, debug: string): ProtoError {
        return ProtoError.goAway(debug, r, Initiator.Library);
    }

    /// Constructs a library-initiated `Reset` error on stream `sid`.
    pub static fn libraryReset(sid: StreamId, r: Reason): ProtoError {
        return ProtoError.reset(sid, r, Initiator.Library);
    }

    /// Constructs a remote-initiated `GoAway` error.
    pub static fn remoteGoAway(debug: string, r: Reason): ProtoError {
        return ProtoError.goAway(debug, r, Initiator.Remote);
    }

    /// Constructs a remote-initiated `Reset` error.
    pub static fn remoteReset(sid: StreamId, r: Reason): ProtoError {
        return ProtoError.reset(sid, r, Initiator.Remote);
    }

    /// Constructs a user-initiated `Reset` error.
    pub static fn userReset(sid: StreamId, r: Reason): ProtoError {
        return ProtoError.reset(sid, r, Initiator.User);
    }

    /// Constructs an I/O transport error.
    pub static fn fromIo(kind: IoErrorKind, msg: string): ProtoError {
        return ProtoError{
            err_kind: ProtoErrorKind.Io,
            stream_id: StreamId.zero(),
            err_reason: REASON_NO_ERROR,
            initiator: Initiator.Library,
            debug_data: msg,
            io_kind: kind,
        };
    }

    /// Returns true if this is a connection-level `GoAway`.
    pub fn isGoAway(): bool {
        match (_.err_kind) {
            ProtoErrorKind.GoAway => return true;
            else => return false;
        }
    }

    /// Returns true if this is a stream-level `Reset`.
    pub fn isReset(): bool {
        match (_.err_kind) {
            ProtoErrorKind.Reset => return true;
            else => return false;
        }
    }

    /// Returns true if this is a transport `Io` error.
    pub fn isIo(): bool {
        match (_.err_kind) {
            ProtoErrorKind.Io => return true;
            else => return false;
        }
    }

    /// Returns true if this is a library-initiated error.
    pub fn isLibrary(): bool {
        return _.initiator.isLibrary();
    }

    /// Returns the HTTP/2 [`Reason`] if this is a `Reset` or `GoAway`.
    pub fn reason(): Reason? {
        match (_.err_kind) {
            ProtoErrorKind.Reset => return _.err_reason;
            ProtoErrorKind.GoAway => return _.err_reason;
            ProtoErrorKind.Io => return null;
        }
    }
}

/// Discriminant for [`SendError`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SendErrorKind {
    /// Connection-level protocol error.
    Connection,
    /// Local user API misuse error.
    User,
}

/// Errors encountered when sending a frame (`codec::SendError`, `src/codec/error.rs`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SendError {
    /// Variant discriminant.
    pub err_kind: SendErrorKind = SendErrorKind.User;
    /// Connection error payload when `err_kind == Connection`.
    pub conn_err: ProtoError = ProtoError{
        err_kind: ProtoErrorKind.GoAway,
        stream_id: StreamId{ raw: 0 },
        err_reason: Reason{ code: 0 },
        initiator: Initiator.Library,
        debug_data: "",
        io_kind: IoErrorKind.None,
    };
    /// User error payload when `err_kind == User`.
    pub user_err: UserError = UserError.InvalidInput;

    /// Wraps a [`ProtoError`] as a `SendError`.
    pub static fn connection(e: ProtoError): SendError {
        return SendError{
            err_kind: SendErrorKind.Connection,
            conn_err: e,
            user_err: UserError.InvalidInput,
        };
    }

    /// Wraps a [`UserError`] as a `SendError`.
    pub static fn user(e: UserError): SendError {
        return SendError{
            err_kind: SendErrorKind.User,
            conn_err: ProtoError.libraryGoAway(REASON_NO_ERROR),
            user_err: e,
        };
    }

    /// Returns true if this is a connection error.
    pub fn isConnection(): bool {
        match (_.err_kind) {
            SendErrorKind.Connection => return true;
            else => return false;
        }
    }

    /// Returns true if this is a user error.
    pub fn isUser(): bool {
        match (_.err_kind) {
            SendErrorKind.User => return true;
            else => return false;
        }
    }
}

/// Discriminant for public [`H2Error`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum H2ErrorKind {
    /// A `RST_STREAM` frame was received or sent.
    Reset,
    /// A `GOAWAY` frame was received or sent.
    GoAway,
    /// Bare HTTP/2 `Reason` error.
    Reason,
    /// Local user error.
    User,
    /// Underlying transport I/O error.
    Io,
}

/// Represents public HTTP/2 operation errors (`h2::Error`, `src/error.rs`).
///
/// Covers protocol errors caused by the remote peer, transport I/O errors,
/// and errors caused by invalid local API usage.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct H2Error {
    /// Error category discriminant.
    pub err_kind: H2ErrorKind = H2ErrorKind.Reason;
    /// Stream identifier (when `err_kind == Reset`).
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// HTTP/2 reason code (when `Reset`, `GoAway`, or `Reason`).
    pub err_reason: Reason = Reason{ code: 0 };
    /// Error initiator (`User`, `Library`, or `Remote`).
    pub initiator: Initiator = Initiator.Library;
    /// Optional debug data or message.
    pub debug_data: string = "";
    /// Local user error code (when `err_kind == User`).
    pub user_err: UserError = UserError.InvalidInput;
    /// Transport I/O error kind (when `err_kind == Io`).
    pub io_kind: IoErrorKind = IoErrorKind.None;

    /// Creates an `H2Error` from a [`ProtoError`].
    pub static fn fromProto(src: ProtoError): H2Error {
        match (src.err_kind) {
            ProtoErrorKind.Reset => {
                return H2Error{
                    err_kind: H2ErrorKind.Reset,
                    stream_id: src.stream_id,
                    err_reason: src.err_reason,
                    initiator: src.initiator,
                    debug_data: src.debug_data,
                    user_err: UserError.InvalidInput,
                    io_kind: IoErrorKind.None,
                };
            }
            ProtoErrorKind.GoAway => {
                return H2Error{
                    err_kind: H2ErrorKind.GoAway,
                    stream_id: StreamId.zero(),
                    err_reason: src.err_reason,
                    initiator: src.initiator,
                    debug_data: src.debug_data,
                    user_err: UserError.InvalidInput,
                    io_kind: IoErrorKind.None,
                };
            }
            ProtoErrorKind.Io => {
                return H2Error{
                    err_kind: H2ErrorKind.Io,
                    stream_id: StreamId.zero(),
                    err_reason: REASON_NO_ERROR,
                    initiator: Initiator.Library,
                    debug_data: src.debug_data,
                    user_err: UserError.InvalidInput,
                    io_kind: src.io_kind,
                };
            }
        }
    }

    /// Creates an `H2Error` from a bare [`Reason`].
    pub static fn fromReason(r: Reason): H2Error {
        return H2Error{
            err_kind: H2ErrorKind.Reason,
            stream_id: StreamId.zero(),
            err_reason: r,
            initiator: Initiator.Library,
            debug_data: "",
            user_err: UserError.InvalidInput,
            io_kind: IoErrorKind.None,
        };
    }

    /// Creates an `H2Error` from a [`UserError`].
    pub static fn fromUser(u: UserError): H2Error {
        return H2Error{
            err_kind: H2ErrorKind.User,
            stream_id: StreamId.zero(),
            err_reason: REASON_NO_ERROR,
            initiator: Initiator.User,
            debug_data: userErrorDescription(u),
            user_err: u,
            io_kind: IoErrorKind.None,
        };
    }

    /// Creates an `H2Error` from a [`SendError`].
    pub static fn fromSend(s: SendError): H2Error {
        match (s.err_kind) {
            SendErrorKind.User => return H2Error.fromUser(s.user_err);
            SendErrorKind.Connection => return H2Error.fromProto(s.conn_err);
        }
    }

    /// Creates an `H2Error` from a transport [`IoErrorKind`].
    pub static fn fromIo(kind: IoErrorKind, msg: string): H2Error {
        return H2Error{
            err_kind: H2ErrorKind.Io,
            stream_id: StreamId.zero(),
            err_reason: REASON_NO_ERROR,
            initiator: Initiator.Library,
            debug_data: msg,
            user_err: UserError.InvalidInput,
            io_kind: kind,
        };
    }

    /// Returns the HTTP/2 [`Reason`] if this error carries one.
    pub fn reason(): Reason? {
        match (_.err_kind) {
            H2ErrorKind.Reset => return _.err_reason;
            H2ErrorKind.GoAway => return _.err_reason;
            H2ErrorKind.Reason => return _.err_reason;
            else => return null;
        }
    }

    /// Returns true if the error is an I/O transport error.
    pub fn isIo(): bool {
        match (_.err_kind) {
            H2ErrorKind.Io => return true;
            else => return false;
        }
    }

    /// Returns the transport [`IoErrorKind`] if this is an I/O error.
    pub fn getIo(): IoErrorKind? {
        match (_.err_kind) {
            H2ErrorKind.Io => return _.io_kind;
            else => return null;
        }
    }

    /// Returns true if the error originated from a `GOAWAY` frame.
    pub fn isGoAway(): bool {
        match (_.err_kind) {
            H2ErrorKind.GoAway => return true;
            else => return false;
        }
    }

    /// Returns true if the error originated from a `RST_STREAM` frame.
    pub fn isReset(): bool {
        match (_.err_kind) {
            H2ErrorKind.Reset => return true;
            else => return false;
        }
    }

    /// Returns true if the error was received in a frame from the remote peer.
    pub fn isRemote(): bool {
        match (_.err_kind) {
            H2ErrorKind.GoAway => return _.initiator.isRemote();
            H2ErrorKind.Reset => return _.initiator.isRemote();
            else => return false;
        }
    }

    /// Returns true if the error was created internally by the `h2` library.
    pub fn isLibrary(): bool {
        match (_.err_kind) {
            H2ErrorKind.GoAway => return _.initiator.isLibrary();
            H2ErrorKind.Reset => return _.initiator.isLibrary();
            else => return false;
        }
    }

    /// Returns a human-readable summary description of this error.
    pub fn message(): string {
        match (_.err_kind) {
            H2ErrorKind.Reset => return _.err_reason.description();
            H2ErrorKind.GoAway => return _.err_reason.description();
            H2ErrorKind.Reason => return _.err_reason.description();
            H2ErrorKind.User => return userErrorDescription(_.user_err);
            H2ErrorKind.Io => return _.debug_data;
        }
    }
}

/// Alias matching upstream `h2::Error`.
pub type Error = H2Error;

/// Poll readiness state mirroring Rust `std::task::Poll`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PollState {
    /// Operation is ready and produced a value or error.
    Ready,
    /// Operation is pending and will wake when progress can be made.
    Pending,
}

/// Generic poll result wrapper used across `h2` state machines.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PollUnit {
    /// Whether the poll is `Ready` or `Pending`.
    pub state: PollState = PollState.Pending;
    /// Optional protocol error when `state == Ready`.
    pub err: ProtoError? = null;

    /// Constructs a `Poll::Pending` result.
    pub static fn pending(): PollUnit {
        return PollUnit{ state: PollState.Pending, err: null };
    }

    /// Constructs a `Poll::Ready(Ok(()))` result.
    pub static fn readyOk(): PollUnit {
        return PollUnit{ state: PollState.Ready, err: null };
    }

    /// Constructs a `Poll::Ready(Err(e))` result.
    pub static fn readyErr(e: ProtoError): PollUnit {
        return PollUnit{ state: PollState.Ready, err: e };
    }

    /// Returns true if `state == Ready`.
    pub fn isReady(): bool {
        match (_.state) {
            PollState.Ready => return true;
            PollState.Pending => return false;
        }
    }

    /// Returns true if `state == Pending`.
    pub fn isPending(): bool {
        match (_.state) {
            PollState.Pending => return true;
            PollState.Ready => return false;
        }
    }
}

/// Migrated from Rust `macro_rules! proto_err!` (`src/lib.rs:92`).
///
/// Creates a library-initiated connection `GoAway` protocol error with diagnostic message.
pub fn protoErrConn(reason: Reason, msg: string): ProtoError {
    return ProtoError.libraryGoAwayData(reason, msg);
}

/// Migrated from Rust `macro_rules! proto_err!` (`src/lib.rs:92`) for stream-level errors.
///
/// Creates a library-initiated stream `Reset` protocol error with diagnostic message.
pub fn protoErrStream(sid: StreamId, reason: Reason, msg: string): ProtoError {
    return ProtoError{
        err_kind: ProtoErrorKind.Reset,
        stream_id: sid,
        err_reason: reason,
        initiator: Initiator.Library,
        debug_data: msg,
        io_kind: IoErrorKind.None,
    };
}

/// Migrated from Rust `macro_rules! proto_err!` (`src/lib.rs:92`) for default protocol errors.
pub fn protoErrProtocol(msg: string): ProtoError {
    return ProtoError.libraryGoAwayData(REASON_PROTOCOL_ERROR, msg);
}

/// Migrated from Rust `macro_rules! ready!` (`src/lib.rs:101`).
///
/// Returns `true` when `p` is ready (allowing caller to continue), or `false` when pending.
pub fn readyPoll(p: PollUnit): bool {
    return p.isReady();
}
