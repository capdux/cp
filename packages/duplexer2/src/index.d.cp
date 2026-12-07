// Type definitions for CP

export class DuplexOptions {
    bubble_errors: bool,
    object_mode: bool,
    high_water_mark: usize,
}

export class StreamEndpoint {
    items: std.ArrayListUnmanaged([]const u8),
    head: usize,
    alloc: std.mem.Allocator,
    finished: bool,
    ended: bool,
    last_error: (&[]u8)?,
    fn init(alloc: std.mem.Allocator): StreamEndpoint;
    fn deinit(_: auto);
    fn write(_: auto, chunk: &[]u8): !bool;
    fn push(_: auto, chunk: (&[]u8)?): !void;
    fn read(_: auto): (&[]u8)?;
    fn end(_: auto);
    fn emitError(_: auto, msg: &[]u8);
}

export class DuplexWrapper {
    writable: &mut StreamEndpoint,
    readable: &mut StreamEndpoint,
    output: StreamEndpoint,
    options: DuplexOptions,
    waiting: bool,
    finished: bool,
    ended: bool,
    last_error: (&[]u8)?,
    fn init(alloc: std.mem.Allocator, options: DuplexOptions?, writable: &mut StreamEndpoint, readable: &mut StreamEndpoint): DuplexWrapper;
    fn deinit(_: auto);
    fn write(_: auto, chunk: &[]u8): !bool;
    fn end(_: auto);
    fn syncFinish(_: auto);
    fn pumpRead(_: auto): !usize;
    fn notifyReadable(_: auto): !void;
    fn read(_: auto): !(&[]u8)?;
    fn pollError(_: auto): (&[]u8)?;
}

export fn duplex2(alloc: std.mem.Allocator, options: DuplexOptions?, writable: &mut StreamEndpoint, readable: &mut StreamEndpoint): DuplexWrapper;
