// Source: npm/http2-wrapper@2.2.4 (https://github.com/szmarczak/http2-wrapper, MIT) | Upstream LOC: 2323 -> CP LOC: 1885 (81.1%)
export {
    Http2WrapperError,
    ErrorCode,
    ErrorInfo,
    formatInvalidProtocolError,
    formatHeadersSentError,
    formatInvalidHttpTokenError,
    formatInvalidHeaderValueError,
    formatInvalidCharError,
    formatUnexpectedStatusCodeError,
    formatAlpnTimeoutError,
    NO_SOCKET_MANIPULATION_MSG,
} from "./errors.cp";

export {
    HTTP2_HEADER_METHOD,
    HTTP2_HEADER_SCHEME,
    HTTP2_HEADER_AUTHORITY,
    HTTP2_HEADER_PATH,
    HTTP2_HEADER_STATUS,
    HTTP2_METHOD_CONNECT,
    HTTP2_METHOD_GET,
    HTTP2_METHOD_HEAD,
    HTTP2_METHOD_DELETE,
    isRequestPseudoHeader,
    isValidHttpTokenChar,
    validateHeaderName,
    validateHeaderValue,
    isForbiddenHttp2Header,
    isIpv4Address,
    isIpv6Address,
    isIpAddress,
    calculateServerName,
    toLowerAlloc,
    HeaderEntry,
    HeaderMap,
    ParsedUrl,
    parseHttpUrl,
    Http2Constants,
    EventForwarder,
    ProxySocketHandle,
} from "./utils.cp";

export {
    defaultStatusMessage,
    IncomingMessage,
} from "./incoming_message.cp";

export {
    Http2Settings,
    Http2Stream,
    Http2Session,
    TlsCacheEntry,
    TlsSessionCache,
    SessionConnectOptions,
    PendingQueueEntry,
    PendingSessionQueue,
    AgentOptions,
    Http2Agent,
} from "./h2_agent.cp";

export {
    RequestOptions,
    ClientRequest,
    request,
    get,
} from "./client_request.cp";

export {
    ProtocolKind,
    ResolveProtocolResult,
    AlpnProbeFn,
    ProtocolCacheEntry,
    ProtocolCache,
    AutoRequestOptions,
    AutoRequestResult,
    AutoResolver,
} from "./auto.cp";

export {
    ProxyOptions,
    ProxyConnectResponse,
    ProxyConnectFn,
    ProxyTunnelResult,
    getAuthorizationHeaderValue,
    validateProxyOptions,
    HttpOverHttp2,
    createHttpsOverHttp2,
    Http2OverHttp,
    Http2OverHttp2,
} from "./proxies.cp";
