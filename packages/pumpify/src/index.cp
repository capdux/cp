// Source: npm/pumpify@2.0.1 (https://github.com/mafintosh/pumpify, MIT) | Upstream LOC: 60 -> CP LOC: 66 (110.0%)
// Combine an array of transform stages into a single duplex stream with cork/uncork & destroy handling.

const std = @import("std");

pub const StageFn = *const fn (std.mem.Allocator, []const u8) anyerror![]u8;

pub struct PumpifyOptions {
    pub object_mode: bool = false;
    pub high_water_mark: usize = 16384;
    pub auto_destroy: bool = false;
}

pub struct Pumpify {
    pub options: PumpifyOptions;
    pub stages: std.ArrayList(StageFn);
    pub output: std.ArrayList([]u8);
    pub corked: bool;
    pub ended: bool;
    pub destroyed: bool;

    pub static fn init(options: PumpifyOptions): Pumpify {
        return Pumpify{ options: options, stages: std.ArrayList(StageFn).empty, output: std.ArrayList([]u8).empty, corked: false, ended: false, destroyed: false };
    }

    pub static fn obj(): Pumpify {
        return Pumpify.init(PumpifyOptions{ object_mode: true, high_water_mark: 16 });
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.stages.deinit(allocator);
        for (chunk of _.output.items) unsafe { allocator.free(chunk); }
        _.output.deinit(allocator);
    }

    pub fn addStage(*_, allocator: std.mem.Allocator, stage: StageFn): !void {
        if (_.destroyed) return error.StreamDestroyed;
        try _.stages.append(allocator, stage);
    }

    pub fn setPipeline(*_, allocator: std.mem.Allocator, pipeline: []const StageFn): !void {
        if (_.destroyed) return error.StreamDestroyed;
        _.stages.clearRetainingCapacity();
        try _.stages.appendSlice(allocator, pipeline);
    }

    pub fn write(*_, allocator: std.mem.Allocator, chunk: []const u8): !void {
        if (_.destroyed) return error.StreamDestroyed;
        if (_.ended) return error.WriteAfterEnd;
        let cur = try unsafe { allocator.dupe(u8, chunk) };
        for (stage of _.stages.items) {
            const next = stage(allocator, cur) catch |e| { unsafe { allocator.free(cur); } _.destroy(); return e; };
            unsafe { allocator.free(cur); }
            cur = next;
        }
        try _.output.append(allocator, cur);
    }

    pub fn read(*_): ([]u8)? {
        if (_.output.items.len == 0) return null;
        return _.output.orderedRemove(0);
    }

    pub fn end(*_) { _.ended = true; _.corked = false; if (!_.options.auto_destroy) _.options.auto_destroy = true; }
    pub fn destroy(*_) { _.destroyed = true; _.ended = true; }
}
