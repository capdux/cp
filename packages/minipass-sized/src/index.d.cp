// Type definitions for CP

import { MinipassStream } from "../../minipass/src/index.cp";
export class SizeError {
    found: usize,
    expected: usize,
    code: string,
    name: string,
    fn init(found: usize, expected: usize): SizeError;
    fn formatMessage(alloc: std.mem.Allocator): ![]u8;
}

export class MinipassSized {
    stream: MinipassStream,
    found: usize,
    expected: usize,
    last_err: SizeError?,
    fn init(expected_size: i64, object_mode: bool): !MinipassSized;
    fn write(_: auto, chunk: &[]u8): !bool;
    fn end(_: auto): !void;
    fn read(_: auto, out: []u8): usize;
    fn isEnded(): bool;
    fn lastSizeError(): SizeError?;
}

