// Source: npm/engine.io@6.6.13 (https://github.com/socketio/socket.io, MIT) | Upstream LOC: 3706 -> CP LOC: 3023 (81.6%)

export {
    ServerErrorCode,
    SameSite,
    CookieOptions,
    serializeCookie,
    Base64Id,
    HeaderKV,
    QueryKV,
    ServerRequest,
    ServerResponse,
    trimWhitespace,
} from "./contrib.cp";

export {
    PROTOCOL_V3,
    packetTypeToV3Char,
    packetTypeFromV3Char,
    packetTypeToV3Byte,
    packetTypeFromV3Byte,
    V3Encoded,
    encodePacketV3,
    encodeBase64PacketV3,
    decodePacketV3,
    decodeBase64PacketV3,
    encodePayloadV3,
    encodePayloadAsBinaryV3,
    decodePayloadV3,
    decodePayloadAsBinaryV3,
    ucs2Decode,
    utf8EncodeCodepoint,
} from "./parser_v3.cp";

export {
    ServerTransportReadyState,
    ServerTransportKind,
    ServerTransportEventKind,
    ServerTransportEvent,
    ServerTransport,
} from "./transport.cp";

export {
    ServerPolling,
    ServerWebSocket,
    ServerWebTransport,
} from "./transports.cp";

export {
    ServerSocketReadyState,
    ServerSocketEventKind,
    ServerSocketEvent,
    ServerQueuedPacket,
    ServerActiveTransport,
    SocketTimingConfig,
    ServerSocket,
} from "./socket.cp";

export {
    CorsOptions,
    ServerOptions,
    VerifyResult,
    ServerEventKind,
    ServerEvent,
    BaseServer,
    Server,
    uServer,
    listen,
    attach,
} from "./server.cp";

export {
    WS_GUID,
    CompressionEncoding,
    HttpCompressionConfig,
    negotiateEncoding,
    computeWebSocketAccept,
    WebSocketResponse,
    MiddlewareVerdict,
    MiddlewareRule,
    MiddlewareChain,
    parseSessionId,
    EntryPair,
    findEntry,
    ServerStats,
    errorCodeFromVerdict,
} from "./middleware.cp";

export {
    UwsBackpressureState,
    UwsUpgradeInfo,
    ResponseWrapper,
    UwsAppRouter,
} from "./userver.cp";

export {
    WsOpcode,
    WsCloseCode,
    WsFrame,
    WsParseResult,
    parseWsFrame,
    encodeWsFrame,
    encodeWsClosePayload,
    PerMessageDeflateConfig,
    PerMessageDeflateNegotiation,
    negotiatePerMessageDeflate,
} from "./ws_frame.cp";

pub const protocol: u8 = 4;
