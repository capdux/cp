// async-tungstenite/src/error.cp
// Error taxonomy for async WebSocket streams, handshakes, protocol, URL, capacity, I/O, and TLS.

const std = @import("std");

pub enum IoErrorKind: u8 {
    NotFound = 0,
    PermissionDenied = 1,
    ConnectionRefused = 2,
    ConnectionReset = 3,
    ConnectionAborted = 4,
    NotConnected = 5,
    AddrInUse = 6,
    AddrNotAvailable = 7,
    BrokenPipe = 8,
    AlreadyExists = 9,
    WouldBlock = 10,
    InvalidInput = 11,
    InvalidData = 12,
    TimedOut = 13,
    WriteZero = 14,
    Interrupted = 15,
    UnexpectedEof = 16,
    Unsupported = 17,
    Other = 18,

    fn isTransient(): bool { return _ == .WouldBlock || _ == .Interrupted; }

    fn label(): []const u8 {
        return switch (_) {
            .NotFound => "entity not found",
            .PermissionDenied => "permission denied",
            .ConnectionRefused => "connection refused",
            .ConnectionReset => "connection reset",
            .ConnectionAborted => "connection aborted",
            .NotConnected => "not connected",
            .AddrInUse => "address in use",
            .AddrNotAvailable => "address not available",
            .BrokenPipe => "broken pipe",
            .AlreadyExists => "entity already exists",
            .WouldBlock => "operation would block",
            .InvalidInput => "invalid input parameter",
            .InvalidData => "invalid data",
            .TimedOut => "timed out",
            .WriteZero => "write zero",
            .Interrupted => "operation interrupted",
            .UnexpectedEof => "unexpected end of file",
            .Unsupported => "unsupported",
            .Other => "other io error",
        };
    }
}

pub struct IoError {
    kind: IoErrorKind = .Other,
    message: []const u8 = "",

    static fn fromKind(kind: IoErrorKind): IoError { return IoError{ kind: kind, message: kind.label() }; }
    static fn new(kind: IoErrorKind, message: []const u8): IoError { return IoError{ kind: kind, message: message }; }
    static fn wouldBlock(): IoError { return IoError{ kind: .WouldBlock, message: "operation would block" }; }
    static fn unexpectedEof(): IoError { return IoError{ kind: .UnexpectedEof, message: "unexpected end of file" }; }
    static fn other(message: []const u8): IoError { return IoError{ kind: .Other, message: message }; }
    fn isWouldBlock(): bool { return _.kind == .WouldBlock; }
    fn isEof(): bool { return _.kind == .UnexpectedEof || _.kind == .BrokenPipe || _.kind == .ConnectionReset; }
}

pub enum UrlError: u8 {
    TlsFeatureNotEnabled = 0,
    NoHostName = 1,
    UnableToConnect = 2,
    UnsupportedUrlScheme = 3,
    EmptyHostName = 4,
    NoPathOrQuery = 5,
    InvalidUri = 6,
    InvalidPort = 7,

    fn description(): []const u8 {
        return switch (_) {
            .TlsFeatureNotEnabled => "TLS support not enabled",
            .NoHostName => "No host name in the URL",
            .UnableToConnect => "Unable to connect to remote host",
            .UnsupportedUrlScheme => "URL scheme not supported",
            .EmptyHostName => "URL contains empty host name",
            .NoPathOrQuery => "No path or query in URL",
            .InvalidUri => "Invalid WebSocket URI",
            .InvalidPort => "Invalid port in WebSocket URI",
        };
    }
}

pub enum ProtocolError: u8 {
    WrongHttpMethod = 0,
    WrongHttpVersion = 1,
    MissingConnectionUpgradeHeader = 2,
    MissingUpgradeWebSocketHeader = 3,
    MissingSecWebSocketVersionHeader = 4,
    MissingSecWebSocketKey = 5,
    SecWebSocketAcceptKeyMismatch = 6,
    JunkAfterRequest = 7,
    CustomResponseSuccessful = 8,
    InvalidHeader = 9,
    HandshakeIncomplete = 10,
    HttparseError = 11,
    SendAfterClosing = 12,
    ReceivedAfterClosing = 13,
    NonZeroReservedBits = 14,
    UnmaskedFrameFromClient = 15,
    MaskedFrameFromServer = 16,
    FragmentedControlFrame = 17,
    ControlFrameTooBig = 18,
    UnknownControlFrameType = 19,
    UnknownDataFrameType = 20,
    UnexpectedContinueFrame = 21,
    ExpectedFragment = 22,
    ResetWithoutClosingHandshake = 23,
    InvalidOpcode = 24,
    InvalidCloseSequence = 25,

    fn description(): []const u8 {
        return switch (_) {
            .WrongHttpMethod => "HTTP method must be GET",
            .WrongHttpVersion => "HTTP version must be 1.1 or higher",
            .MissingConnectionUpgradeHeader => "No \"Connection: upgrade\" header",
            .MissingUpgradeWebSocketHeader => "No \"Upgrade: websocket\" header",
            .MissingSecWebSocketVersionHeader => "No \"Sec-WebSocket-Version: 13\" header",
            .MissingSecWebSocketKey => "No \"Sec-WebSocket-Key\" header",
            .SecWebSocketAcceptKeyMismatch => "Key mismatch in \"Sec-WebSocket-Accept\" header",
            .JunkAfterRequest => "Junk after client request",
            .CustomResponseSuccessful => "Custom response must not be successful",
            .InvalidHeader => "Invalid header format",
            .HandshakeIncomplete => "Handshake not finished",
            .HttparseError => "HTTP parse error",
            .SendAfterClosing => "Sending after closing is not allowed",
            .ReceivedAfterClosing => "Remote sent after having closed",
            .NonZeroReservedBits => "Reserved bits are non-zero",
            .UnmaskedFrameFromClient => "Received an unmasked frame from client",
            .MaskedFrameFromServer => "Received a masked frame from server",
            .FragmentedControlFrame => "Fragmented control frame",
            .ControlFrameTooBig => "Control frame too big (payload must be 125 bytes or less)",
            .UnknownControlFrameType => "Unknown control frame type",
            .UnknownDataFrameType => "Unknown data frame type",
            .UnexpectedContinueFrame => "Continue frame but nothing to continue",
            .ExpectedFragment => "While waiting for more fragments received non-data",
            .ResetWithoutClosingHandshake => "Connection reset without closing handshake",
            .InvalidOpcode => "Encountered invalid opcode",
            .InvalidCloseSequence => "Status code in close frame is invalid",
        };
    }
}

pub enum CapacityError: u8 {
    TooManyHeaders = 0,
    MessageTooLong = 1,
    WriteBufferFull = 2,

    fn description(): []const u8 {
        return switch (_) {
            .TooManyHeaders => "Too many headers provided",
            .MessageTooLong => "Message too long",
            .WriteBufferFull => "Write buffer is full",
        };
    }
}

pub enum TlsError: u8 {
    InvalidDnsName = 0,
    HandshakeFailed = 1,
    ConnectorBuildFailed = 2,
    NativeCertLoadFailed = 3,
    PlatformVerifierFailed = 4,
    OpenSslError = 5,
    RustlsError = 6,
    NativeTlsError = 7,
    AsyncTlsError = 8,

    fn description(): []const u8 {
        return switch (_) {
            .InvalidDnsName => "Invalid DNS name for TLS SNI",
            .HandshakeFailed => "TLS handshake failed",
            .ConnectorBuildFailed => "Failed to construct TLS connector",
            .NativeCertLoadFailed => "Failed to load native root certificates",
            .PlatformVerifierFailed => "Platform TLS verifier initialization failed",
            .OpenSslError => "OpenSSL TLS error",
            .RustlsError => "Rustls TLS error",
            .NativeTlsError => "Native TLS error",
            .AsyncTlsError => "Async TLS error",
        };
    }
}

pub enum WsErrorKind: u8 {
    ConnectionClosed = 0,
    AlreadyClosed = 1,
    Io = 2,
    Tls = 3,
    Capacity = 4,
    Protocol = 5,
    WriteBufferFull = 6,
    Utf8 = 7,
    AttackAttempt = 8,
    Url = 9,
    Http = 10,
    HttpFormat = 11,
}

pub struct WsError {
    kind: WsErrorKind = .ConnectionClosed,
    io: IoError = IoError{},
    url: UrlError = .InvalidUri,
    protocol: ProtocolError = .HandshakeIncomplete,
    capacity: CapacityError = .MessageTooLong,
    tls: TlsError = .HandshakeFailed,
    http_status: u16 = 0,
    detail: []const u8 = "",

    static fn connectionClosed(): WsError { return WsError{ kind: .ConnectionClosed, detail: "Connection closed normally" }; }
    static fn alreadyClosed(): WsError { return WsError{ kind: .AlreadyClosed, detail: "Trying to work with closed connection" }; }
    static fn fromIo(io_err: IoError): WsError { return WsError{ kind: .Io, io: io_err, detail: io_err.message }; }
    static fn wouldBlock(): WsError { return WsError.fromIo(IoError.wouldBlock()); }
    static fn fromUrl(url_err: UrlError): WsError { return WsError{ kind: .Url, url: url_err, detail: url_err.description() }; }
    static fn fromProtocol(proto_err: ProtocolError): WsError { return WsError{ kind: .Protocol, protocol: proto_err, detail: proto_err.description() }; }
    static fn fromCapacity(cap_err: CapacityError): WsError { return WsError{ kind: .Capacity, capacity: cap_err, detail: cap_err.description() }; }
    static fn fromTls(tls_err: TlsError): WsError { return WsError{ kind: .Tls, tls: tls_err, detail: tls_err.description() }; }
    static fn writeBufferFull(): WsError { return WsError{ kind: .WriteBufferFull, capacity: .WriteBufferFull, detail: "Write buffer is full" }; }
    static fn utf8(): WsError { return WsError{ kind: .Utf8, detail: "UTF-8 encoding error" }; }
    static fn httpStatus(status: u16, reason: []const u8): WsError { return WsError{ kind: .Http, http_status: status, detail: reason }; }
    static fn httpFormat(msg: []const u8): WsError { return WsError{ kind: .HttpFormat, detail: msg }; }

    fn isWouldBlock(): bool { return _.kind == .Io && _.io.isWouldBlock(); }
    fn isClosed(): bool { return _.kind == .ConnectionClosed || _.kind == .AlreadyClosed; }

    fn toIoError(): IoError {
        if (_.kind == .Io) return _.io;
        return IoError.other(_.description());
    }

    fn description(): []const u8 {
        if (_.detail.len > 0) return _.detail;
        return switch (_.kind) {
            .ConnectionClosed => "Connection closed normally",
            .AlreadyClosed => "Trying to work with closed connection",
            .Io => _.io.kind.label(),
            .Tls => _.tls.description(),
            .Capacity => _.capacity.description(),
            .Protocol => _.protocol.description(),
            .WriteBufferFull => "Write buffer is full",
            .Utf8 => "UTF-8 encoding error",
            .AttackAttempt => "Protocol guard violation",
            .Url => _.url.description(),
            .Http => "HTTP error",
            .HttpFormat => "HTTP format error",
        };
    }
}

pub enum HandshakeErrorKind: u8 {
    Interrupted = 0,
    Failure = 1,
}

pub struct HandshakeError {
    kind: HandshakeErrorKind = .Failure,
    failure: WsError = WsError.connectionClosed(),

    static fn interrupted(): HandshakeError { return HandshakeError{ kind: .Interrupted }; }
    static fn fromWsError(e: WsError): HandshakeError { return HandshakeError{ kind: .Failure, failure: e }; }
    fn isInterrupted(): bool { return _.kind == .Interrupted; }
    fn intoWsError(): WsError {
        if (_.kind == .Failure) return _.failure;
        return WsError.fromIo(IoError.other("handshake interrupted"));
    }
}
