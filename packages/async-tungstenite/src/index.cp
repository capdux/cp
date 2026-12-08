// Source: crates.io/async-tungstenite@0.35.0 (https://github.com/sdroege/async-tungstenite, MIT) | Upstream LOC: 3632 -> CP LOC: 3517 (96.8%)
// Async WebSocket streams, handshakes, byte adapters, and runtime/TLS integrations in pure CP.

export {
    IoErrorKind,
    IoError,
    UrlError,
    ProtocolError,
    CapacityError,
    TlsError,
    WsErrorKind,
    WsError,
    HandshakeErrorKind,
    HandshakeError,
} from "./error.cp";

export {
    WS_MAGIC_GUID,
    Opcode,
    CloseCode,
    Mask,
    ClosePayload,
    FrameHeader,
    Role,
    Mode,
    CloseFrame,
    Frame,
    MessageKind,
    WsMessage,
    WebSocketConfig,
    HeaderEntry,
    HttpHeaders,
    UriParts,
    parseWsUri,
    ClientRequest,
    ServerResponse,
    domain,
    port,
    uriMode,
} from "./protocol.cp";

export {
    PollStatus,
    PollSize,
    PollUnit,
    PollWsUnit,
    IoResult,
    ContextWaker,
    AtomicWakerSlot,
    WakerProxy,
    TaskContext,
    MemoryTransport,
    AllowStd,
    cvt,
} from "./compat.cp";

export {
    TlsBackend,
    StreamVariant,
    StreamMetrics,
    StreamSwitcher,
    MaybeTlsStream,
} from "./stream.cp";

export {
    WebSocketStreamState,
    PollMessage,
    WebSocketCore,
    WebSocketStream,
    MessageSlot,
    sendHelper,
    SharedWebSocket,
    SplitPair,
    WebSocketSender,
    WebSocketReceiver,
    splitStream,
    reuniteStream,
} from "./websocket.cp";

export {
    Bytes,
    Utf8Bytes,
    ReadBuf,
    ByteWriterState,
    ByteWriter,
    ByteReader,
    convertWsError,
} from "./bytes.cp";

export {
    HandshakeRoleKind,
    HandshakePhase,
    CallbackDecision,
    HeaderCallback,
    NoCallback,
    ClientHandshakeOutput,
    ClientHandshakeResult,
    ServerHandshakeResult,
    ClientHandshake,
    ServerHandshake,
    MidClientHandshake,
    MidServerHandshake,
    withoutHandshake,
    clientAsync,
    clientAsyncWithConfig,
    clientAsyncRequestWithConfig,
    acceptAsync,
    acceptAsyncWithConfig,
    acceptHdrAsync,
    acceptHdrAsyncWithConfig,
} from "./handshake.cp";

export {
    TlsVersion,
    RootCertSource,
    ServerName,
    TlsConfig,
    TlsConnector,
    TlsClientHandshake,
    clientAsyncTls,
    clientAsyncTlsWithConfig,
    clientAsyncTlsWithConnector,
    clientAsyncTlsWithConnectorAndConfig,
} from "./tls.cp";

export {
    TokioAdapter,
    TokioConnectEndpoint,
    tokioResolveEndpoint,
    tokioClientAsync,
    tokioClientAsyncWithConfig,
    tokioAcceptAsync,
    tokioAcceptAsyncWithConfig,
    tokioAcceptHdrAsync,
    tokioAcceptHdrAsyncWithConfig,
    tokioClientAsyncTls,
    tokioClientAsyncTlsWithConfig,
    tokioClientAsyncTlsWithConnector,
    tokioClientAsyncTlsWithConnectorAndConfig,
    tokioConnectAsyncWithTransport,
} from "./tokio.cp";

export {
    AsyncStdEndpoint,
    asyncStdResolveEndpoint,
    asyncStdClientAsyncTls,
    asyncStdClientAsyncTlsWithConfig,
    asyncStdClientAsyncTlsWithConnector,
    asyncStdClientAsyncTlsWithConnectorAndConfig,
    asyncStdConnectAsyncWithTransport,
} from "./async_std.cp";

export {
    SmolEndpoint,
    smolResolveEndpoint,
    smolClientAsyncTls,
    smolClientAsyncTlsWithConfig,
    smolClientAsyncTlsWithConnector,
    smolClientAsyncTlsWithConnectorAndConfig,
    smolConnectAsyncWithTransport,
} from "./smol.cp";

export {
    GioErrorKind,
    GioError,
    toStdIoError,
    GioNetworkAddress,
    GioSocketClient,
    IOStreamAsyncReadWrite,
    GioConnectPlan,
    gioPlanConnect,
    gioConnectAsync,
    gioConnectAsyncWithConfig,
    gioAcceptAsync,
    gioAcceptAsyncWithConfig,
    gioAcceptHdrAsync,
    gioAcceptHdrAsyncWithConfig,
} from "./gio.cp";
