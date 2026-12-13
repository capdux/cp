// Type definitions for CP

export fn isSocketReservedEvent(ev: &[]u8): bool;
export fn isNamespaceReservedEvent(ev: &[]u8): bool;
export class Handshake {
    alloc: std.mem.Allocator,
    headers: std.ArrayList(KVEntry),
    query: std.ArrayList(KVEntry),
    auth: std.ArrayList(KVEntry),
    time: []u8,
    address: []u8,
    xdomain: bool,
    secure: bool,
    issued_ms: i64,
    url: []u8,
    fn init(alloc: std.mem.Allocator, address: &[]u8, url: &[]u8, issued_ms: i64): !Handshake;
    fn deinit(_: auto);
    fn setAuth(_: auto, key: &[]u8, val: &[]u8): !void;
    fn getAuth(key: &[]u8): (&[]u8)?;
    fn setHeader(_: auto, key: &[]u8, val: &[]u8): !void;
    fn getHeader(key: &[]u8): (&[]u8)?;
    fn setQuery(_: auto, key: &[]u8, val: &[]u8): !void;
    fn getQuery(key: &[]u8): (&[]u8)?;
}

export class StrictEventEmitter {
    alloc: std.mem.Allocator,
    listeners: std.ArrayList(ListenerEntry),
    history: std.ArrayList(EmittedEvent),
    fn init(alloc: std.mem.Allocator): StrictEventEmitter;
    fn deinit(_: auto);
    fn on(_: auto, event: &[]u8, tag: u32): !void;
    fn once(_: auto, event: &[]u8, tag: u32): !void;
    fn off(_: auto, event: &[]u8): usize;
    fn listenerCount(event: &[]u8): usize;
    fn emitRecord(_: auto, event: &[]u8, payload: &[]u8, nsp: &[]u8, ack_id: u64?): !usize;
}

export class BroadcastOperator {
    alloc: std.mem.Allocator,
    nsp: []u8,
    rooms: std.ArrayList([]u8),
    except_rooms: std.ArrayList([]u8),
    flags: EmitFlags,
    fn init(alloc: std.mem.Allocator, nsp: &[]u8): !BroadcastOperator;
    fn deinit(_: auto);
    fn clone(): !BroadcastOperator;
    fn to(_: auto, room: &[]u8): !&mut BroadcastOperator;
    fn inRoom(_: auto, room: &[]u8): !&mut BroadcastOperator;
    fn except(_: auto, room: &[]u8): !&mut BroadcastOperator;
    fn compress(_: auto, enabled: bool): &mut BroadcastOperator;
    fn setVolatile(_: auto): &mut BroadcastOperator;
    fn local(_: auto): &mut BroadcastOperator;
    fn timeout(_: auto, ms: u64): &mut BroadcastOperator;
    fn buildEmitAction(event: &[]u8, payload: &[]u8): !BroadcastAction;
    fn buildRoomAction(kind: BroadcastActionKind, target_room: &[]u8): !BroadcastAction;
    fn buildDisconnectAction(close_underlying: bool): !BroadcastAction;
    fn matchesSocket(socket_rooms: &[][]u8): bool;
}

export class Socket {
    alloc: std.mem.Allocator,
    id: []u8,
    pid: ([]u8)?,
    nsp_name: []u8,
    client_id: []u8,
    handshake: Handshake,
    connected: bool,
    recovered: bool,
    rooms: std.ArrayList([]u8),
    data: std.ArrayList(KVEntry),
    emitter: StrictEventEmitter,
    outbound: std.ArrayList(OutboundPacket),
    acks: std.ArrayList(PendingAck),
    middlewares: std.ArrayList(SocketMiddleware),
    flags: EmitFlags,
    next_ack_id: u64,
    disconnect_reason: DisconnectReason?,
    fn init(alloc: std.mem.Allocator, id: &[]u8, nsp_name: &[]u8, client_id: &[]u8, handshake: Handshake): !Socket;
    fn deinit(_: auto);
    fn setPrivateSessionId(_: auto, pid: &[]u8): !void;
    fn join(_: auto, room: &[]u8): !void;
    fn joinMany(_: auto, room_list: &[]&[]u8): !void;
    fn leave(_: auto, room: &[]u8): bool;
    fn inRoom(room: &[]u8): bool;
    fn setData(_: auto, key: &[]u8, val: &[]u8): !void;
    fn getData(key: &[]u8): (&[]u8)?;
    fn compress(_: auto, enabled: bool): &mut Socket;
    fn setVolatile(_: auto): &mut Socket;
    fn timeout(_: auto, ms: u64): &mut Socket;
    fn to(room: &[]u8): !BroadcastOperator;
    fn broadcast(): !BroadcastOperator;
    fn except(room: &[]u8): !BroadcastOperator;
    fn on(_: auto, event: &[]u8, tag: u32): !void;
    fn once(_: auto, event: &[]u8, tag: u32): !void;
    fn useDenyEvent(_: auto, name: &[]u8, denied_event: &[]u8): !void;
    fn emit(_: auto, event: &[]u8, payload: &[]u8): !void;
    fn emitWithAck(_: auto, event: &[]u8, payload: &[]u8, now_ms: i64): !u64;
    fn onIncomingEvent(_: auto, event: &[]u8, payload: &[]u8, ack_id: u64?): !bool;
    fn onAck(_: auto, ack_id: u64, response: &[]u8): !bool;
    fn checkAckTimeouts(_: auto, now_ms: i64): usize;
    fn sendConnectPacket(_: auto): !void;
    fn disconnect(_: auto, close_underlying: bool): !void;
    fn onClose(_: auto, reason: DisconnectReason): !void;
    fn outboundCount(): usize;
}

export class Client {
    alloc: std.mem.Allocator,
    id: []u8,
    remoteAddress: []u8,
    connect_timeout_ms: u64,
    connect_deadline_ms: i64,
    connected_nsps: std.ArrayList(NamespaceBinding),
    encoded_frames: std.ArrayList([]u8),
    closed: bool,
    close_reason: DisconnectReason?,
    fn init(alloc: std.mem.Allocator, id: &[]u8, remote: &[]u8, connect_timeout_ms: u64, now_ms: i64): !Client;
    fn deinit(_: auto);
    fn bindNamespace(_: auto, nsp: &[]u8, socket_id: &[]u8): !void;
    fn unbindNamespace(_: auto, nsp: &[]u8): bool;
    fn socketIdForNamespace(nsp: &[]u8): (&[]u8)?;
    fn isConnectedTo(nsp: &[]u8): bool;
    fn namespaceCount(): usize;
    fn checkConnectTimeout(_: auto, now_ms: i64): bool;
    fn encodeAndQueuePacket(_: auto, packet: Packet): !void;
    fn encodeConnectError(_: auto, nsp: &[]u8, message: &[]u8): ![]u8;
    fn close(_: auto, reason: DisconnectReason);
    fn clearFrames(_: auto);
}

export class Namespace {
    alloc: std.mem.Allocator,
    name: []u8,
    sockets: std.ArrayList(*Socket),
    middlewares: std.ArrayList(NamespaceMiddleware),
    emitter: StrictEventEmitter,
    id_gen: Base64Id,
    recovery_opts: ConnectionStateRecoveryOptions,
    sessions: std.ArrayList(RecoveredSession),
    event_offset: u64,
    server_side_events: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, name: &[]u8, recovery: ConnectionStateRecoveryOptions): !Namespace;
    fn deinit(_: auto);
    fn useRequireAuth(_: auto, mw_name: &[]u8, auth_key: &[]u8, expected_val: (&[]u8)?): !void;
    fn runMiddlewares(handshake: &Handshake): bool;
    fn addSocket(_: auto, client_id: &[]u8, handshake: Handshake, now_ms: i64): !(&mut Socket)?;
    fn persistSessionForRecovery(_: auto, sock: &Socket, now_ms: i64): !void;
    fn removeSocket(_: auto, socket_id: &[]u8, reason: DisconnectReason, now_ms: i64): !bool;
    fn findSocket(socket_id: &[]u8): (&mut Socket)?;
    fn socketCount(): usize;
    fn to(room: &[]u8): !BroadcastOperator;
    fn except(room: &[]u8): !BroadcastOperator;
    fn emit(_: auto, event: &[]u8, payload: &[]u8): !usize;
    fn applyBroadcast(_: auto, action: &BroadcastAction): !usize;
    fn socketsJoin(_: auto, target_room: &[]u8, filter: (&BroadcastOperator)?): !usize;
    fn socketsLeave(_: auto, target_room: &[]u8, filter: (&BroadcastOperator)?): usize;
    fn disconnectSockets(_: auto, close_underlying: bool, filter: (&BroadcastOperator)?): !usize;
    fn fetchSockets(filter: (&BroadcastOperator)?): !std.ArrayList(RemoteSocket);
    fn serverSideEmit(_: auto, event: &[]u8, payload: &[]u8): !void;
    fn allSockets(): !std.ArrayList([]u8);
}

export class ParentNamespace {
    alloc: std.mem.Allocator,
    pattern_prefix: []u8,
    children: std.ArrayList(*Namespace),
    recovery_opts: ConnectionStateRecoveryOptions,
    inherited_auth_key: ([]u8)?,
    inherited_auth_val: ([]u8)?,
    child_counter: u64,
    fn init(alloc: std.mem.Allocator, pattern_prefix: &[]u8, recovery: ConnectionStateRecoveryOptions): !ParentNamespace;
    fn deinit(_: auto);
    fn matches(nsp_name: &[]u8): bool;
    fn useRequireAuth(_: auto, key: &[]u8, expected: (&[]u8)?): !void;
    fn createChild(_: auto, name: &[]u8): !&mut Namespace;
    fn emit(_: auto, event: &[]u8, payload: &[]u8): !usize;
    fn fetchSockets(filter: (&BroadcastOperator)?): !std.ArrayList(RemoteSocket);
    fn childCount(): usize;
}

export fn computeUwsTopic(alloc: std.mem.Allocator, nsp_name: &[]u8, room: (&[]u8)?): ![]u8;
export class UwsAdapterPatch {
    alloc: std.mem.Allocator,
    patched: bool,
    subscriptions: std.ArrayList(UwsTopicSubscription),
    published_count: u64,
    fn init(alloc: std.mem.Allocator): UwsAdapterPatch;
    fn deinit(_: auto);
    fn patchAdapter(_: auto);
    fn restoreAdapter(_: auto);
    fn subscribe(_: auto, nsp_name: &[]u8, socket_id: &[]u8, room: (&[]u8)?): !void;
    fn unsubscribe(_: auto, nsp_name: &[]u8, socket_id: &[]u8, room: (&[]u8)?): !bool;
    fn publish(_: auto, nsp_name: &[]u8, room: (&[]u8)?): !usize;
    fn subscriptionCount(): usize;
}

export fn resolveClientAsset(req_path: &[]u8, base_path: &[]u8): ClientBundleFile?;
export class Server {
    alloc: std.mem.Allocator,
    opts: ServerOptions,
    _path: []u8,
    _serveClient: bool,
    _connectTimeout: u64,
    eio: BaseServer,
    nsps: std.ArrayList(*Namespace),
    parentNsps: std.ArrayList(*ParentNamespace),
    clients: std.ArrayList(*Client),
    emitter: StrictEventEmitter,
    uws_patch: UwsAdapterPatch,
    port: u16,
    attached: bool,
    closed: bool,
    fn init(alloc: std.mem.Allocator, opts: ServerOptions): !Server;
    fn deinit(_: auto);
    fn path_slice(): []u8;
    fn path(): &[]u8;
    fn setPath(_: auto, v: &[]u8): !void;
    fn serveClient(): bool;
    fn setServeClient(_: auto, v: bool);
    fn connectTimeout(): u64;
    fn setConnectTimeout(_: auto, ms: u64);
    fn sockets(_: auto): &mut Namespace;
    fn of(_: auto, name: &[]u8): !&mut Namespace;
    fn ofDynamic(_: auto, prefix: &[]u8): !&mut ParentNamespace;
    fn onConnection(_: auto, engine_sid: &[]u8, remote_addr: &[]u8, now_ms: i64): !&mut Client;
    fn connectClientToNamespace(_: auto, client: &mut Client, nsp_name: &[]u8, handshake: Handshake, now_ms: i64): !(&mut Socket)?;
    fn handleHttpRequest(_: auto, req: &mut ServerRequest, res: &mut ServerResponse, now_ms: i64): !bool;
    fn listen(_: auto, port: u16): &mut Server;
    fn attach(_: auto): &mut Server;
    fn attachApp(_: auto): &mut Server;
    fn emit(_: auto, event: &[]u8, payload: &[]u8): !usize;
    fn to(_: auto, room: &[]u8): !BroadcastOperator;
    fn except(_: auto, room: &[]u8): !BroadcastOperator;
    fn useRequireAuth(_: auto, mw_name: &[]u8, auth_key: &[]u8, expected: (&[]u8)?): !void;
    fn socketsJoin(_: auto, room: &[]u8): !usize;
    fn socketsLeave(_: auto, room: &[]u8): usize;
    fn disconnectSockets(_: auto, close_underlying: bool): !usize;
    fn fetchSockets(_: auto): !std.ArrayList(RemoteSocket);
    fn serverSideEmit(_: auto, event: &[]u8, payload: &[]u8): !void;
    fn namespaceCount(): usize;
    fn clientCount(): usize;
    fn close(_: auto): !void;
}

export class RoomIndex {
    alloc: std.mem.Allocator,
    rooms: std.ArrayList(RoomEntry),
    room_created_events: u64,
    room_deleted_events: u64,
    join_events: u64,
    leave_events: u64,
    fn init(alloc: std.mem.Allocator): RoomIndex;
    fn deinit(_: auto);
    fn add(_: auto, sid: &[]u8, room: &[]u8): !void;
    fn del(_: auto, sid: &[]u8, room: &[]u8): bool;
    fn delAll(_: auto, sid: &[]u8): usize;
    fn roomSize(room: &[]u8): usize;
    fn roomCount(): usize;
    fn socketsInRoom(alloc: std.mem.Allocator, room: &[]u8): !std.ArrayList([]u8);
}

export class SessionRecoveryStore {
    alloc: std.mem.Allocator,
    max_duration_ms: i64,
    yeast: YeastGenerator,
    packets: std.ArrayList(PersistedPacket),
    fn init(alloc: std.mem.Allocator, max_duration_ms: i64): SessionRecoveryStore;
    fn deinit(_: auto);
    fn persistPacket(_: auto, event: &[]u8, payload: &[]u8, rooms: &[]&[]u8, except_rooms: &[]&[]u8, now_ms: i64): ![]u8;
    fn collectMissedPackets(alloc: std.mem.Allocator, last_offset: &[]u8, socket_rooms: &[]&[]u8): !std.ArrayList([]u8)?;
    fn pruneExpired(_: auto, now_ms: i64): usize;
    fn packetCount(): usize;
}

export fn parseWirePacket(alloc: std.mem.Allocator, raw: &[]u8): !ParsedWireFrame;
export fn formatWirePacket(alloc: std.mem.Allocator, ptype: PacketType, nsp: &[]u8, ack_id: u64?, data: &[]u8, attachments: usize): ![]u8;
export fn formatEventArrayJson(alloc: std.mem.Allocator, event: &[]u8, payload_json: &[]u8): ![]u8;
export class AnyHookRegistry {
    alloc: std.mem.Allocator,
    hooks: std.ArrayList(AnyHookEntry),
    fn init(alloc: std.mem.Allocator): AnyHookRegistry;
    fn deinit(_: auto);
    fn onAny(_: auto, id: u32): !void;
    fn prependAny(_: auto, id: u32): !void;
    fn onAnyOutgoing(_: auto, id: u32): !void;
    fn offAny(_: auto, id: u32): bool;
    fn notify(_: auto, is_outgoing: bool, event: &[]u8): !usize;
    fn count(is_outgoing: bool): usize;
}

export fn formatSnapshotJson(alloc: std.mem.Allocator, snap: NamespaceSnapshot): ![]u8;
export fn parseConnectAuthJson(alloc: std.mem.Allocator, raw: &[]u8): !std.ArrayList(KVEntry);
export class BroadcastAckCoordinator {
    alloc: std.mem.Allocator,
    requests: std.ArrayList(BroadcastAckRequest),
    seq: u64,
    fn init(alloc: std.mem.Allocator): BroadcastAckCoordinator;
    fn deinit(_: auto);
    fn createRequest(_: auto, expected_clients: usize, timeout_ms: u64, now_ms: i64): ![]u8;
    fn recordResponse(_: auto, request_id: &[]u8, payload: &[]u8): !bool;
    fn tick(_: auto, now_ms: i64): usize;
    fn findRequest(_: auto, request_id: &[]u8): (&BroadcastAckRequest)?;
    fn pendingCount(): usize;
}

export fn formatConnectResponseJson(alloc: std.mem.Allocator, sid: &[]u8, pid: (&[]u8)?): ![]u8;
export fn isValidNamespaceName(name: &[]u8): bool;
