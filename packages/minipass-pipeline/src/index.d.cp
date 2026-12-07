// Type definitions for CP

import { MinipassStream, MPASS_CAP } from "../../minipass/src/index.cp";
export class Stage {
    stream: MinipassStream,
    transform: TransformFn?,
    failed: bool,
    fn init(transform: TransformFn?): Stage;
    fn write(_: auto, data: &[]u8): bool;
    fn read(_: auto, out: []u8): usize;
    fn end(_: auto);
    fn pause(_: auto);
    fn destroy(_: auto);
}

export class Pipeline {
    alloc: std.mem.Allocator,
    stages: std.ArrayList(*Stage),
    output: MinipassStream,
    paused: bool,
    ended: bool,
    destroyed: bool,
    has_err: bool,
    fn init(alloc: std.mem.Allocator): Pipeline;
    fn deinit(_: auto);
    fn push(_: auto, stage: &mut Stage): !void;
    fn unshift(_: auto, stage: &mut Stage): !void;
    fn stageCount(): usize;
    fn pump(_: auto): usize;
    fn write(_: auto, data: &[]u8): bool;
    fn end(_: auto, final_chunk: (&[]u8)?): bool;
    fn read(_: auto, out: []u8): usize;
    fn pause(_: auto);
    fn resumeFlow(_: auto);
    fn destroy(_: auto);
    fn isEnded(): bool;
    fn isPaused(): bool;
    fn isDestroyed(): bool;
    fn hasError(): bool;
}

