// Type definitions for CP

export class FilterDecision {
    protocol: (&[]u8)?,
    err_msg: (&[]u8)?,
    fn pending(): FilterDecision;
    fn select(proto: &[]u8): FilterDecision;
    fn fail(msg: &[]u8): FilterDecision;
}

export class HoseSocket {
    paused: bool,
    attached_hose: bool,
    supports_unshift: bool,
    allocator: std.mem.Allocator,
    pending_data: std.ArrayListUnmanaged(u8),
    data_cb: DataListener?,
    data_ctx: (&mut anyopaque)?,
    fn init(allocator: std.mem.Allocator): HoseSocket;
    fn deinit(_: auto);
    fn pause(_: auto);
    fn resumeStream(_: auto);
    fn onData(_: auto, cb: DataListener, ctx: &mut anyopaque);
    fn unshift(_: auto, chunk: &[]u8): !void;
    fn deliver(_: auto, chunk: &[]u8);
}

export class Hose {
    socket: &mut HoseSocket,
    filter: FilterFn,
    buffer: std.ArrayListUnmanaged(u8),
    detached: bool,
    select_cb: SelectListener?,
    select_ctx: (&mut anyopaque)?,
    error_cb: ErrorListener?,
    error_ctx: (&mut anyopaque)?,
    fn create(socket: &mut HoseSocket, filter: FilterFn): Hose;
    fn deinit(_: auto);
    fn onSelect(_: auto, cb: SelectListener, ctx: &mut anyopaque);
    fn onErrorListener(_: auto, cb: ErrorListener, ctx: &mut anyopaque);
    fn detach(_: auto);
    fn reemit(_: auto): !void;
    fn onError(_: auto, err_msg: &[]u8);
    fn onData(_: auto, chunk: &[]u8): !void;
    fn onEnd(_: auto);
}

