// Type definitions for CP

export enum HeaderDecodeError {
    version,
    frame_type
}

export enum FrameDecodeError {
    header,
    frame_too_large,
    unexpected_eof,
    io,
    out_of_memory
}

export enum GoAwayCode {
    Normal,
    ProtocolError,
    InternalError
}

export enum ConnectionError {
    io,
    decode,
    no_more_stream_ids,
    closed,
    too_many_streams,
    invalid_window_update,
    stream_not_found,
    stream_closed,
    stream_reset,
    protocol_error,
    out_of_memory
}

export class Chunk {
    data: []u8,
    pos: usize,
    fn init(data: []u8): Chunk;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isEmpty(): bool;
    fn len(): usize;
    fn offset(): usize;
    fn advance(_: auto, amount: usize);
    fn asSlice(): &[]u8;
}

export class Chunks {
    seq: std.ArrayList(Chunk),
    head: usize,
    total_raw_len: usize,
    fn init(): Chunks;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn pushOwned(_: auto, alloc: std.mem.Allocator, buf: []u8): !void;
    fn pushCopy(_: auto, alloc: std.mem.Allocator, bytes: &[]u8): !void;
    fn frontMut(_: auto): (&mut Chunk)?;
    fn pop(_: auto): Chunk?;
    fn readInto(_: auto, alloc: std.mem.Allocator, dst: []u8): usize;
}

export enum Tag {
    Data,
    WindowUpdate,
    Ping,
    GoAway
}

export class StreamId {
    raw: u32,
    fn init(v: u32): StreamId;
    fn val(): u32;
    fn isServer(): bool;
    fn isClient(): bool;
    fn isSession(): bool;
    fn eql(other: StreamId): bool;
}

export class Flags {
    raw: u16,
    fn none(): Flags;
    fn fromU16(v: u16): Flags;
    fn val(): u16;
    fn contains(other: Flags): bool;
    fn with(other: Flags): Flags;
    fn isSyn(): bool;
    fn isAck(): bool;
    fn isFin(): bool;
    fn isRst(): bool;
    fn eql(other: Flags): bool;
}

export class Header {
    version: u8,
    tag: Tag,
    flags: Flags,
    stream_id: StreamId,
    length: u32,
    fn data(id: StreamId, length: u32): Header;
    fn windowUpdate(id: StreamId, win_credit: u32): Header;
    fn ping(ping_id: u32): Header;
    fn goAway(code: GoAwayCode): Header;
    fn term(): Header;
    fn protocolError(): Header;
    fn internalError(): Header;
    fn setSyn(_: auto);
    fn setAck(_: auto);
    fn setFin(_: auto);
    fn setRst(_: auto);
    fn credit(): u32;
    fn pingId(): u32;
    fn goAwayCode(): GoAwayCode;
    fn eql(other: Header): bool;
    fn encode(): [HEADER_SIZE]u8;
    fn decode(buf: &[HEADER_SIZE]u8): HeaderDecodeResult;
}

export enum HeaderDecodeResult {
    ok,
    err
}

export class Frame {
    header: Header,
    body: []u8,
    fn init(header: Header, body: []u8): Frame;
    fn dataOwned(id: StreamId, body: []u8): Frame;
    fn dataCopy(alloc: std.mem.Allocator, id: StreamId, payload: &[]u8): !Frame;
    fn windowUpdate(id: StreamId, credit: u32): Frame;
    fn ping(ping_id: u32): Frame;
    fn pong(ping_id: u32): Frame;
    fn goAway(code: GoAwayCode): Frame;
    fn term(): Frame;
    fn protocolError(): Frame;
    fn internalError(): Frame;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encodeTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export enum DecodeFrameResult {
    frame,
    need_more,
    err
}

export class FrameCodec {
    rx_buf: std.ArrayList(u8),
    rx_pos: usize,
    max_frame_size: usize,
    fn init(max_frame_size: usize): FrameCodec;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn bufferedLen(): usize;
    fn feed(_: auto, alloc: std.mem.Allocator, bytes: &[]u8): !void;
    fn compact(_: auto);
    fn decodeNext(_: auto, alloc: std.mem.Allocator): DecodeFrameResult;
}

export class Config {
    max_connection_receive_window: usize?,
    max_num_streams: usize,
    read_after_close: bool,
    split_send_size: usize,
    fn defaultValue(): Config;
    fn validate(): bool;
    fn setMaxConnectionReceiveWindow(_: auto, n: usize?);
    fn setMaxNumStreams(_: auto, n: usize);
    fn setReadAfterClose(_: auto, b: bool);
    fn setSplitSendSize(_: auto, n: usize);
}

export enum RttAction {
    none,
    terminate
}

export class Rtt {
    rtt_ns: u64?,
    state: RttState,
    next_id: u32,
    fn init(now_ns: u64): Rtt;
    fn nextPing(_: auto, now_ns: u64): Frame?;
    fn handlePong(_: auto, received_id: u32, now_ns: u64): RttAction;
    fn get(): u64?;
}

export class FlowController {
    last_window_update_ns: u64,
    receive_window: u32,
    max_receive_window: u32,
    send_window: u32,
    fn init(receive_window: u32, send_window: u32, now_ns: u64): FlowController;
    fn releaseWindow(_: auto, accumulated_max_stream_windows: &mut usize);
    fn nextWindowUpdate(_: auto, buffer_len: usize, now_ns: u64, accumulated_max_stream_windows: &mut usize, rtt_ns_opt: u64?, config: &Config): u32?;
    fn sendWindow(): u32;
    fn receiveWindow(): u32;
    fn maxReceiveWindow(): u32;
    fn consumeSendWindow(_: auto, amount: u32): bool;
    fn increaseSendWindowBy(_: auto, credit: u32): bool;
    fn consumeReceiveWindow(_: auto, amount: u32): bool;
}

export enum StreamState {
    Open,
    SendClosed,
    RecvClosed,
    Closed
}

export enum HandshakeFlag {
    None,
    Syn,
    Ack
}

export class Stream {
    id: StreamId,
    state: StreamState,
    is_outbound: bool,
    handshake: HandshakeFlag,
    acked: bool,
    reset_received: bool,
    read_after_close: bool,
    flow: FlowController,
    recv_buf: Chunks,
    fn initOutbound(id: StreamId, read_after_close: bool, now_ns: u64): Stream;
    fn initInbound(id: StreamId, read_after_close: bool, now_ns: u64): Stream;
    fn deinit(_: auto, alloc: std.mem.Allocator, accumulated_max_stream_windows: &mut usize);
    fn streamId(): StreamId;
    fn isOpen(): bool;
    fn isClosed(): bool;
    fn isSendClosed(): bool;
    fn isRecvClosed(): bool;
    fn readableBytes(): usize;
    fn sendWindow(): u32;
    fn receiveWindow(): u32;
    fn maxReceiveWindow(): u32;
    fn applyHandshakeFlag(_: auto, frame: &mut Frame);
    fn onRecvFin(_: auto);
    fn onRecvRst(_: auto, alloc: std.mem.Allocator);
    fn onSendFin(_: auto);
    fn markAcked(_: auto): bool;
    fn onRecvData(_: auto, alloc: std.mem.Allocator, payload: []u8): ConnectionError?;
    fn onRecvWindowUpdate(_: auto, credit: u32): ConnectionError?;
    fn read(_: auto, alloc: std.mem.Allocator, dst: []u8, now_ns: u64, accumulated_max_stream_windows: &mut usize, rtt_ns: u64?, config: &Config): StreamReadResult;
    fn prepareWriteFrames(_: auto, alloc: std.mem.Allocator, data: &[]u8, config: &Config, out_frames: &mut std.ArrayList(Frame)): StreamWriteResult;
    fn buildFinFrame(_: auto): Frame?;
    fn buildRstFrame(_: auto, alloc: std.mem.Allocator): Frame;
}

export enum StreamReadResult {
    data,
    would_block,
    eof,
    err
}

export enum StreamWriteResult {
    written,
    err
}

export enum Mode {
    Client,
    Server
}

export enum ConnectionState {
    Active,
    Closing,
    Closed
}

export enum ConnectionEvent {
    inbound_stream,
    stream_data,
    stream_fin,
    stream_rst,
    ping_received,
    pong_received,
    go_away
}

export enum OpenStreamResult {
    ok,
    err
}

export enum ConnReadResult {
    bytes,
    would_block,
    eof,
    err
}

export enum ConnWriteResult {
    bytes,
    err
}

export class Connection {
    mode: Mode,
    config: Config,
    state: ConnectionState,
    next_stream_id: u32,
    stream_id_exhausted: bool,
    ack_backlog: usize,
    accumulated_max_stream_windows: usize,
    rtt: Rtt,
    codec: FrameCodec,
    streams: std.AutoHashMapUnmanaged(u32, Stream),
    inbound_queue: std.ArrayList(StreamId),
    inbound_head: usize,
    outbound_wire: std.ArrayList(u8),
    events: std.ArrayList(ConnectionEvent),
    remote_go_away: GoAwayCode?,
    now_ns: u64,
    fn init(config: Config, mode: Mode, now_ns: u64): Connection;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setNowNs(_: auto, now_ns: u64);
    fn isClosed(): bool;
    fn activeStreamCount(): usize;
    fn rttNs(): u64?;
    fn pendingOutboundBytes(): usize;
    fn takeOutboundBytes(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn nextInboundStream(_: auto): StreamId?;
    fn takeEvents(_: auto, alloc: std.mem.Allocator): ![]ConnectionEvent;
    fn getStream(id: StreamId): (&Stream)?;
    fn enqueueFrame(_: auto, alloc: std.mem.Allocator, frame: &mut Frame): ConnectionError?;
    fn pollRttPing(_: auto, alloc: std.mem.Allocator): ConnectionError?;
    fn openOutboundStream(_: auto, alloc: std.mem.Allocator): OpenStreamResult;
    fn writeStream(_: auto, alloc: std.mem.Allocator, id: StreamId, data: &[]u8): ConnWriteResult;
    fn readStream(_: auto, alloc: std.mem.Allocator, id: StreamId, dst: []u8): ConnReadResult;
    fn closeStream(_: auto, alloc: std.mem.Allocator, id: StreamId): ConnectionError?;
    fn resetStream(_: auto, alloc: std.mem.Allocator, id: StreamId): ConnectionError?;
    fn close(_: auto, alloc: std.mem.Allocator): ConnectionError?;
    fn removeStream(_: auto, alloc: std.mem.Allocator, id: StreamId);
    fn cleanupClosedStream(_: auto, alloc: std.mem.Allocator, id: StreamId);
    fn feedWireBytes(_: auto, alloc: std.mem.Allocator, wire_bytes: &[]u8): ConnectionError?;
    fn processFrame(_: auto, alloc: std.mem.Allocator, frame: &mut Frame): ConnectionError?;
    fn onPing(_: auto, alloc: std.mem.Allocator, hdr: Header): ConnectionError?;
    fn onGoAway(_: auto, alloc: std.mem.Allocator, hdr: Header): ConnectionError?;
    fn ensureInboundStream(_: auto, alloc: std.mem.Allocator, sid: StreamId): ConnectionError?;
    fn onData(_: auto, alloc: std.mem.Allocator, frame: &mut Frame): ConnectionError?;
    fn onWindowUpdate(_: auto, alloc: std.mem.Allocator, hdr: Header): ConnectionError?;
}

export enum ReadState {
    init,
    header,
    body
}

export enum WriteState {
    idle,
    writing_header,
    writing_body
}

export class FrameIo {
    read_state: ReadState,
    write_state: WriteState,
    max_frame_size: usize,
    bytes_read_total: u64,
    bytes_written_total: u64,
    frames_read_total: u64,
    frames_written_total: u64,
    fn init(max_frame_size: usize): FrameIo;
    fn initDefault(): FrameIo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasPendingWrite(): bool;
    fn startWrite(_: auto, frame: &mut Frame): bool;
    fn pollWriteBytes(_: auto, alloc: std.mem.Allocator, dst: []u8): usize;
    fn pollReadBytes(_: auto, alloc: std.mem.Allocator, src: &[]u8): ReadStepResult;
    fn onEof(_: auto, alloc: std.mem.Allocator): FrameDecodeError?;
}

export class ReadStepResult {
    consumed: usize,
    result: DecodeFrameResult,
}

export class TaggedStream {
    tag: u64,
    stream_id: StreamId,
    closed: bool,
    fn init(tag: u64, stream_id: StreamId): TaggedStream;
    fn getTag(): u64;
    fn getStreamId(): StreamId;
    fn markClosed(_: auto);
    fn isClosed(): bool;
}

export enum ClosingPhase {
    FlushingPendingFrames,
    SendingGoAway,
    ClosingSocket,
    Done
}

export class Closing {
    phase: ClosingPhase,
    pending_frames: std.ArrayList(Frame),
    pending_head: usize,
    go_away_code: GoAwayCode,
    fn init(go_away_code: GoAwayCode): Closing;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn enqueuePending(_: auto, alloc: std.mem.Allocator, frame: Frame): !void;
    fn step(_: auto, alloc: std.mem.Allocator, out_wire: &mut std.ArrayList(u8)): !bool;
    fn isDone(): bool;
}

export enum CleanupPhase {
    DrainingStreams,
    Done
}

export class Cleanup {
    phase: CleanupPhase,
    stream_ids: std.ArrayList(StreamId),
    cursor: usize,
    fn init(): Cleanup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addStream(_: auto, alloc: std.mem.Allocator, sid: StreamId): !void;
    fn nextStreamToClean(_: auto): StreamId?;
    fn isDone(): bool;
}

export class ConnectionMetrics {
    streams_opened: u64,
    streams_accepted: u64,
    streams_closed: u64,
    bytes_sent: u64,
    bytes_received: u64,
    pings_sent: u64,
    pongs_received: u64,
    fn zero(): ConnectionMetrics;
}

export enum Packet {
    stream,
    ping,
    go_away
}

export class LoopbackPair {
    client: Connection,
    server: Connection,
    total_c2s_bytes: u64,
    total_s2c_bytes: u64,
    fn init(client_cfg: Config, server_cfg: Config, start_ns: u64): LoopbackPair;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn advanceTime(_: auto, delta_ns: u64);
    fn pump(_: auto, alloc: std.mem.Allocator): ConnectionError?;
    fn pumpClientToServer(_: auto, alloc: std.mem.Allocator): !bool;
    fn pumpServerToClient(_: auto, alloc: std.mem.Allocator): !bool;
}

export class StreamHandle {
    conn: &mut Connection,
    id: StreamId,
    fn init(conn: &mut Connection, id: StreamId): StreamHandle;
    fn streamId(): StreamId;
    fn isClient(): bool;
    fn isServer(): bool;
    fn sendWindow(): u32;
    fn receiveWindow(): u32;
    fn maxReceiveWindow(): u32;
    fn readableBytes(): usize;
    fn isOpen(): bool;
    fn isClosed(): bool;
    fn write(_: auto, alloc: std.mem.Allocator, data: &[]u8): ConnWriteResult;
    fn read(_: auto, alloc: std.mem.Allocator, dst: []u8): ConnReadResult;
    fn close(_: auto, alloc: std.mem.Allocator): ConnectionError?;
    fn reset(_: auto, alloc: std.mem.Allocator): ConnectionError?;
}

export fn frameTagName(tag: Tag): &[]u8;
export fn formatHeaderSummary(alloc: std.mem.Allocator, hdr: Header, out: &mut std.ArrayList(u8)): !void;
export fn collectActiveStreamIds(alloc: std.mem.Allocator, conn: &Connection, out: &mut std.ArrayList(StreamId)): !void;
