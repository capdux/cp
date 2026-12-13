// Type definitions for CP

export fn yeastCharValue(ch: u8): u8?;
export fn yeastEncode(alloc: std.mem.Allocator, num_in: u64): ![]u8;
export fn yeastDecode(str: &[]u8): u64?;
export class YeastGenerator {
    seed: u64,
    prev_ts: u64,
    has_prev: bool,
    fn init(): YeastGenerator;
    fn nextAt(_: auto, now_ms: u64): ![]u8;
    fn nextAtAlloc(_: auto, alloc: std.mem.Allocator, now_ms: u64): ![]u8;
}

export class BroadcastFlags {
    is_volatile: bool,
    compress: bool,
    local: bool,
    broadcast: bool,
    binary: bool,
    timeout_ms: u64?,
    fn defaults(): BroadcastFlags;
}

export class BroadcastOptions {
    rooms: &[]Room,
    except: &[]Room,
    flags: BroadcastFlags,
    fn all(): BroadcastOptions;
    fn toRooms(rooms: &[]Room): BroadcastOptions;
    fn toRoomsExcept(rooms: &[]Room, except: &[]Room): BroadcastOptions;
}

export class Packet {
    packet_type: u8,
    nsp: &[]u8,
    event: &[]u8,
    payload: &[]u8,
    ack_id: i64?,
    offset: (&[]u8)?,
    fn eventPacket(nsp: &[]u8, event: &[]u8, payload: &[]u8): Packet;
    fn withNsp(nsp: &[]u8): Packet;
    fn withNspOffset(nsp: &[]u8, off: (&[]u8)?): Packet;
}

export enum AdapterEventKind {
    create_room,
    delete_room,
    join_room,
    leave_room
}

export class AdapterEvent {
    kind: AdapterEventKind,
    room: &[]u8,
    sid: &[]u8,
}

export class DeliveredPacket {
    sid: &[]u8,
    event: &[]u8,
    payload: &[]u8,
    offset: (&[]u8)?,
    is_volatile: bool,
    compress: bool,
}

export class SocketHandle {
    id: &[]u8,
    connected: bool,
    closed_underlying: bool,
    data: &[]u8,
    delivered: std.ArrayListUnmanaged(DeliveredPacket),
    fn init(id: &[]u8, data: &[]u8): SocketHandle;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn deliver(_: auto, alloc: std.mem.Allocator, packet: Packet, flags: BroadcastFlags): !void;
}

export class SessionToPersist {
    sid: &[]u8,
    pid: &[]u8,
    rooms: &[]&[]u8,
    data: &[]u8,
    persisted_at_ms: u64,
}

export class RestoredSession {
    sid: &[]u8,
    pid: &[]u8,
    rooms: []&[]u8,
    data: &[]u8,
    missed_packets: []Packet,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PersistedPacket {
    id: &[]u8,
    emitted_at_ms: u64,
    packet: Packet,
    rooms: []&[]u8,
    except: []&[]u8,
}

export class Adapter {
    alloc: std.mem.Allocator,
    nsp: &[]u8,
    rooms: std.StringHashMapUnmanaged(std.StringHashMapUnmanaged(u8)),
    sids: std.StringHashMapUnmanaged(std.StringHashMapUnmanaged(u8)),
    sockets_map: std.StringHashMapUnmanaged(*SocketHandle),
    events: std.ArrayListUnmanaged(AdapterEvent),
    server_side_emits: std.ArrayListUnmanaged([]const u8),
    fn init(alloc: std.mem.Allocator, nsp: &[]u8): Adapter;
    fn deinit(_: auto);
    fn initAdapter(_: auto);
    fn close(_: auto);
    fn serverCount(): usize;
    fn registerSocket(_: auto, sock: &mut SocketHandle): !void;
    fn emitEvent(_: auto, kind: AdapterEventKind, room: &[]u8, sid: &[]u8): !void;
    fn addAll(_: auto, id: SocketId, rooms_to_join: &[]Room): !void;
    fn del(_: auto, id: SocketId, room: Room): !void;
    fn delFromRoom(_: auto, id: SocketId, room: Room): !void;
    fn delAll(_: auto, id: SocketId): !void;
    fn computeExceptSids(alloc: std.mem.Allocator, except_rooms: &[]Room): !std.StringHashMapUnmanaged(u8);
    fn resolveTargetSids(alloc: std.mem.Allocator, opts: BroadcastOptions): ![]&[]u8;
    fn broadcast(_: auto, packet_in: Packet, opts: BroadcastOptions): !usize;
    fn broadcastWithAck(_: auto, packet_in: Packet, opts: BroadcastOptions, ack_cb: AckCallbackFn?, ctx: &mut anyopaque): !usize;
    fn sockets(alloc: std.mem.Allocator, rooms_filter: &[]Room): ![]&[]u8;
    fn socketRooms(alloc: std.mem.Allocator, id: SocketId): !([]&[]u8)?;
    fn fetchSockets(alloc: std.mem.Allocator, opts: BroadcastOptions): ![]&mut SocketHandle;
    fn addSockets(_: auto, opts: BroadcastOptions, rooms_to_add: &[]Room): !usize;
    fn delSockets(_: auto, opts: BroadcastOptions, rooms_to_del: &[]Room): !usize;
    fn disconnectSockets(_: auto, opts: BroadcastOptions, close_underlying: bool): !usize;
    fn serverSideEmit(_: auto, payload: &[]u8): !void;
    fn roomSize(room: Room): usize;
}

export class SessionAwareAdapter {
    base: Adapter,
    max_disconnection_duration_ms: u64,
    sessions: std.StringHashMapUnmanaged(SessionToPersist),
    packets: std.ArrayListUnmanaged(PersistedPacket),
    yeast: YeastGenerator,
    fn init(alloc: std.mem.Allocator, nsp: &[]u8, max_disconnection_duration_ms: u64): SessionAwareAdapter;
    fn deinit(_: auto);
    fn persistSession(_: auto, session: SessionToPersist, now_ms: u64): !void;
    fn broadcastAt(_: auto, packet_in: Packet, opts: BroadcastOptions, now_ms: u64): !&[]u8;
    fn sliceContains(haystack: &[]&[]u8, needle: &[]u8): bool;
    fn shouldIncludePacket(session_rooms: &[]&[]u8, pp: PersistedPacket): bool;
    fn restoreSession(_: auto, pid: PrivateSessionId, offset: &[]u8, now_ms: u64): !RestoredSession?;
    fn pruneExpired(_: auto, now_ms: u64): usize;
}

export enum MessageType {
    initial_heartbeat = 1,
    heartbeat = 2,
    broadcast = 3,
    sockets_join = 4,
    sockets_leave = 5,
    disconnect_sockets = 6,
    fetch_sockets = 7,
    fetch_sockets_response = 8,
    server_side_emit = 9,
    server_side_emit_response = 10,
    broadcast_client_count = 11,
    broadcast_ack = 12,
    adapter_close = 13
}

export class ClusterAdapterOptions {
    heartbeat_interval_ms: u64,
    heartbeat_timeout_ms: u64,
    fn defaults(): ClusterAdapterOptions;
}

export class EncodedBroadcastOpts {
    rooms: &[]Room,
    except: &[]Room,
    flags: BroadcastFlags,
    fn fromOptions(opts: BroadcastOptions): EncodedBroadcastOpts;
    fn toOptions(): BroadcastOptions;
}

export class ClusterMessage {
    uid: ServerId,
    nsp: &[]u8,
    msg_type: MessageType,
    opts: EncodedBroadcastOpts,
    packet: Packet,
    rooms_arg: &[]Room,
    close_flag: bool,
    request_id: (&[]u8)?,
    server_emit_payload: &[]u8,
}

export class RemoteSocketInfo {
    id: &[]u8,
    data: &[]u8,
    rooms: &[]&[]u8,
}

export class ClusterResponse {
    uid: ServerId,
    nsp: &[]u8,
    msg_type: MessageType,
    request_id: &[]u8,
    sockets_info: &[]RemoteSocketInfo,
    payload: &[]u8,
    client_count: usize,
}

export class ClusterTransport {
    publish_fn: PublishMessageFn,
    publish_response_fn: PublishResponseFn,
    ctx: &mut anyopaque,
}

export class PendingClusterRequest {
    request_id: &[]u8,
    msg_type: MessageType,
    expected_responses: usize,
    received_responses: usize,
    remote_sockets: std.ArrayListUnmanaged(RemoteSocketInfo),
    payloads: std.ArrayListUnmanaged([]const u8),
    total_client_count: usize,
    completed: bool,
    fn init(request_id: &[]u8, msg_type: MessageType, expected: usize): PendingClusterRequest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ClusterAdapter {
    base: Adapter,
    uid: ServerId,
    transport: ClusterTransport?,
    next_req_seq: u64,
    requests: std.StringHashMapUnmanaged(PendingClusterRequest),
    last_offset: (&[]u8)?,
    fn init(alloc: std.mem.Allocator, nsp: &[]u8, uid: ServerId): ClusterAdapter;
    fn deinit(_: auto);
    fn setTransport(_: auto, transport: ClusterTransport);
    fn allocRequestId(_: auto): ![]u8;
    fn publish(_: auto, msg_in: ClusterMessage): !Offset;
    fn publishResponse(_: auto, requester_uid: ServerId, resp_in: ClusterResponse): !void;
    fn broadcast(_: auto, packet_in: Packet, opts: BroadcastOptions): !usize;
    fn addSockets(_: auto, opts: BroadcastOptions, rooms_to_add: &[]Room): !usize;
    fn delSockets(_: auto, opts: BroadcastOptions, rooms_to_del: &[]Room): !usize;
    fn disconnectSockets(_: auto, opts: BroadcastOptions, close_underlying: bool): !usize;
    fn startFetchSockets(_: auto, opts: BroadcastOptions, peer_count: usize): !&[]u8;
    fn serverSideEmit(_: auto, payload: &[]u8, expect_ack: bool, peer_count: usize): !(&[]u8)?;
    fn onMessage(_: auto, message: ClusterMessage, offset: (&[]u8)?): !void;
    fn onResponse(_: auto, response: ClusterResponse): !void;
}

export class ClusterAdapterWithHeartbeat {
    cluster: ClusterAdapter,
    opts: ClusterAdapterOptions,
    nodes_map: std.StringHashMapUnmanaged(u64),
    last_heartbeat_sent_ms: u64,
    fn init(alloc: std.mem.Allocator, nsp: &[]u8, uid: ServerId, opts: ClusterAdapterOptions): ClusterAdapterWithHeartbeat;
    fn deinit(_: auto);
    fn start(_: auto, now_ms: u64): !void;
    fn close(_: auto): !void;
    fn tickHeartbeat(_: auto, now_ms: u64): !bool;
    fn onMessage(_: auto, message: ClusterMessage, offset: (&[]u8)?, now_ms: u64): !void;
    fn recordPeer(_: auto, peer_uid: ServerId, now_ms: u64): !void;
    fn removeNode(_: auto, peer_uid: ServerId);
    fn cleanupStaleNodes(_: auto, now_ms: u64): !usize;
    fn serverCount(): usize;
}

