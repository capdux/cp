// Source: npm/engine.io-client@6.6.8 (https://github.com/socketio/socket.io, MIT) | Upstream LOC: 1854 -> CP LOC: 1949 (105.1%)

export {
    hasCORS,
    defaultBinaryType,
    QueryParam,
    ParsedUri,
    parseUri,
    encodeQueryString,
    decodeQueryString,
    appendPercentEncoded,
    percentDecodeAlloc,
    utf8Length,
    byteLength,
    randomString,
    CookieEntry,
    parseSetCookie,
    CookieJar,
    isAsciiSafe,
} from "./contrib.cp";

export {
    TransportReadyState,
    TransportKind,
    TransportError,
    HeaderPair,
    TransportOptions,
    TransportEventKind,
    TransportEvent,
    Transport,
} from "./transport.cp";

export {
    HttpMethod,
    XhrRequestState,
    XhrRequest,
    Polling,
    Fetch,
    XHR,
    WebSocketTransport,
    WebTransportClient,
} from "./transports.cp";

export {
    SocketReadyState,
    SocketOptions,
    HandshakeData,
    SocketEventKind,
    SocketEvent,
    QueuedPacket,
    ActiveTransport,
    Socket,
    parseHandshakeJson,
    createSocket,
} from "./socket.cp";

pub const protocol: u8 = 4;
