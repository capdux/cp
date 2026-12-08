// Type definitions for CP

import {  } from "./queue.cp";
export class HandleOptions {
    get_peer_name: (&[]u8)?,
    get_sock_name: (&[]u8)?,
}

export class Handle {
    options: HandleOptions,
    has_stream: bool,
    flowing: bool,
    reading: bool,
    closed: bool,
    shutdown_requested: bool,
    write_queue_size: usize,
    bytes_written: usize,
    bytes_read: usize,
    canceled_count: usize,
    completed_count: usize,
    pending: ReqQueue,
    write_buffer: std.ArrayList(u8),
    onread: OnReadFn?,
    fn init(has_stream: bool, options: HandleOptions): Handle;
    fn create(has_stream: bool, options: HandleOptions): Handle;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setStream(_: auto): !void;
    fn readStart(_: auto): i32;
    fn readStop(_: auto): i32;
    fn pushData(_: auto, chunk: &[]u8);
    fn pushEof(_: auto);
    fn writeBuffer(_: auto, allocator: std.mem.Allocator, data: &[]u8): !u64;
    fn writeUtf8String(_: auto, allocator: std.mem.Allocator, text: &[]u8): !u64;
    fn writeAsciiString(_: auto, allocator: std.mem.Allocator, text: &[]u8): !u64;
    fn shutdown(_: auto, allocator: std.mem.Allocator): !u64;
    fn close(_: auto);
    fn getPeerName(): &[]u8;
    fn getSockName(): &[]u8;
    fn writeLatin1String(_: auto, allocator: std.mem.Allocator, text: &[]u8): !u64;
    fn writeUcs2String(_: auto, allocator: std.mem.Allocator, data: &[]u8): !u64;
    fn isReading(): bool;
    fn isFlowing(): bool;
}

