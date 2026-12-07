// Type definitions for CP

import { MinipassStream } from "../../minipass/src/index.cp";
export class Flush {
    stream: MinipassStream,
    flush_fn: FlushFn?,
    ctx: (&mut anyopaque)?,
    flushing: bool,
    flushed: bool,
    failed: bool,
    fn init(flush_fn: FlushFn?, ctx: (&mut anyopaque)?): !Flush;
    fn write(_: auto, data: &[]u8): bool;
    fn read(_: auto, out: []u8): usize;
    fn emitEnd(_: auto): !bool;
    fn end(_: auto): !bool;
    fn isFlushed(): bool;
    fn isEnded(): bool;
    fn hasFailed(): bool;
}

