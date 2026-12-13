// Type definitions for CP

export error FsStreamError { FileNotFound, AccessDenied, AlreadyExists, InvalidFlags, InvalidPath, WriteAfterEnd, ReadableOnly, IoError, OutOfMemory }

export fn toPathZ(buf: &mut [4096]u8, path: &[]u8): [*:0]&u8! ! FsStreamError;
export fn mapLinuxErrno(e: std.os.linux.E): FsStreamError;
export class ReadStreamOptions {
    fd: i32?,
    read_size: usize,
    size: usize?,
    auto_close: bool,
    on_open: (&(i32) => void)?,
    on_data: (&(&[]u8) => void)?,
    on_end: (&() => void)?,
    on_close: (&() => void)?,
    on_error: (&(FsStreamError) => void)?,
}

export class ReadStream {
    alloc: std.mem.Allocator,
    path: []u8,
    readable: bool,
    writable: bool,
    fd: i32?,
    read_size: usize,
    size: usize?,
    remain: usize?,
    auto_close: bool,
    reading: bool,
    ended: bool,
    closed: bool,
    errored: bool,
    buffer: std.ArrayListUnmanaged(u8),
    read_offset: usize,
    on_open: (&(i32) => void)?,
    on_data: (&(&[]u8) => void)?,
    on_end: (&() => void)?,
    on_close: (&() => void)?,
    on_error: (&(FsStreamError) => void)?,
    fn init(alloc: std.mem.Allocator, path: &[]u8, opts: ReadStreamOptions): ReadStream ! FsStreamError;
    fn deinit(_: auto);
    fn getFd(): i32?;
    fn getPath(): &[]u8;
    fn write(_: auto, _: &[]u8): bool ! FsStreamError;
    fn end(_: auto): void ! FsStreamError;
    fn emitError(_: auto, e: FsStreamError);
    fn open(_: auto): void ! FsStreamError;
    fn nextReadLen(): usize;
    fn close(_: auto);
    fn pumpOnce(_: auto): usize ! FsStreamError;
    fn finishRead(_: auto);
    fn pumpAll(_: auto): void ! FsStreamError;
    fn read(_: auto, alloc: std.mem.Allocator, max_bytes: usize?): []u8 ! FsStreamError;
    fn readAll(_: auto, alloc: std.mem.Allocator): []u8 ! FsStreamError;
}

export class ReadStreamSync {
    inner: ReadStream,
    fn init(alloc: std.mem.Allocator, path: &[]u8, opts: ReadStreamOptions): ReadStreamSync ! FsStreamError;
    fn deinit(_: auto);
    fn readAll(_: auto, alloc: std.mem.Allocator): []u8 ! FsStreamError;
    fn isEnded(): bool;
    fn isClosed(): bool;
}

export class WriteStreamOptions {
    fd: i32?,
    mode: u32,
    start: u64?,
    auto_close: bool,
    flags: (&[]u8)?,
    on_open: (&(i32) => void)?,
    on_drain: (&() => void)?,
    on_finish: (&() => void)?,
    on_close: (&() => void)?,
    on_error: (&(FsStreamError) => void)?,
}

export fn parseOpenFlags(flag_str: &[]u8): std.os.linux.O ! FsStreamError;
export class WriteStream {
    alloc: std.mem.Allocator,
    path: []u8,
    readable: bool,
    writable: bool,
    fd: i32?,
    mode: u32,
    pos: u64?,
    auto_close: bool,
    default_flag: bool,
    flags: &[]u8,
    writing: bool,
    ended: bool,
    finished: bool,
    closed: bool,
    errored: bool,
    need_drain: bool,
    bytes_written: usize,
    queue: std.ArrayListUnmanaged([]u8),
    on_open: (&(i32) => void)?,
    on_drain: (&() => void)?,
    on_finish: (&() => void)?,
    on_close: (&() => void)?,
    on_error: (&(FsStreamError) => void)?,
    fn init(alloc: std.mem.Allocator, path: &[]u8, opts: WriteStreamOptions): WriteStream ! FsStreamError;
    fn deinit(_: auto);
    fn getFd(): i32?;
    fn getPath(): &[]u8;
    fn emitError(_: auto, e: FsStreamError);
    fn open(_: auto): void ! FsStreamError;
    fn write(_: auto, data: &[]u8): bool ! FsStreamError;
    fn writeRaw(_: auto, data: &[]u8): void ! FsStreamError;
    fn onWriteDone(_: auto, bw: usize);
    fn flush(_: auto): void ! FsStreamError;
    fn end(_: auto, data: (&[]u8)?): void ! FsStreamError;
    fn close(_: auto);
}

