// Type definitions for CP

export class PumpifyOptions {
    object_mode: bool,
    high_water_mark: usize,
    auto_destroy: bool,
}

export class Pumpify {
    options: PumpifyOptions,
    stages: std.ArrayList(StageFn),
    output: std.ArrayList([]u8),
    corked: bool,
    ended: bool,
    destroyed: bool,
    fn init(options: PumpifyOptions): Pumpify;
    fn obj(): Pumpify;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addStage(_: auto, allocator: std.mem.Allocator, stage: StageFn): !void;
    fn setPipeline(_: auto, allocator: std.mem.Allocator, pipeline: &[]StageFn): !void;
    fn write(_: auto, allocator: std.mem.Allocator, chunk: &[]u8): !void;
    fn read(_: auto): ([]u8)?;
    fn end(_: auto);
    fn destroy(_: auto);
}

