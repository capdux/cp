// Source: npm/socket.io@4.8.4 (https://github.com/socketio/socket.io, MIT) | Upstream LOC: 3533 -> CP LOC: 2885 (81.7%)

export {
    SOCKET_RESERVED_EVENTS,
    NAMESPACE_RESERVED_EVENTS,
    isSocketReservedEvent,
    isNamespaceReservedEvent,
    DisconnectReason,
    EmitFlags,
    ConnectionStateRecoveryOptions,
    KVEntry,
    Handshake,
    EmittedEvent,
    ListenerEntry,
    StrictEventEmitter,
} from "./types.cp";

export {
    RemoteSocket,
    BroadcastActionKind,
    BroadcastAction,
    BroadcastOperator,
} from "./broadcast_operator.cp";

export {
    PendingAck,
    OutboundPacket,
    SocketMiddleware,
    Socket,
} from "./socket.cp";

export {
    NamespaceBinding,
    Client,
} from "./client.cp";

export {
    NamespaceMiddleware,
    RecoveredSession,
    Namespace,
} from "./namespace.cp";

export {
    ParentNamespace,
} from "./parent_namespace.cp";

export {
    UwsTopicSubscription,
    computeUwsTopic,
    UwsAdapterPatch,
    ClientBundleFile,
    resolveClientAsset,
} from "./uws.cp";

export {
    ServerOptions,
    Server,
} from "./server.cp";

export {
    ClusterMessageType,
    ClusterMessage,
    RoomEntry,
    RoomIndex,
    PersistedPacket,
    SessionRecoveryStore,
} from "./adapter_bridge.cp";

export {
    ParsedWireFrame,
    parseWirePacket,
    formatWirePacket,
    formatEventArrayJson,
    AnyHookEntry,
    AnyHookRegistry,
    TokenBucketLimiter,
    NamespaceSnapshot,
    formatSnapshotJson,
} from "./packet_router.cp";

export {
    parseConnectAuthJson,
    BroadcastAckRequest,
    BroadcastAckCoordinator,
    formatConnectResponseJson,
    isValidNamespaceName,
} from "./handshake_codec.cp";

pub const version: []const u8 = "4.8.4";
