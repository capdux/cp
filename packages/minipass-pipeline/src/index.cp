// Source: npm/minipass-pipeline@3.0.1 (https://github.com/isaacs/minipass-pipeline, BlueOak-1.0.0) | Upstream LOC: 113 -> CP LOC: 127 (112.4%)
const std = @import("std");
import { MinipassStream, MPASS_CAP } from "../../minipass/src/index.cp";

pub const TransformFn = *const fn ([]const u8, []u8) usize;

pub struct Stage {
    stream: MinipassStream,
    transform: (TransformFn)?,
    failed: bool,

    pub static fn init(transform: (TransformFn)?): Stage {
        return Stage{
            stream: MinipassStream.new(),
            transform: transform,
            failed: false,
        };
    }

    pub fn write(*_, data: []const u8): bool {
        if (_.failed) return false;
        if (tf := _.transform) {
            let tmp: [MPASS_CAP]u8 = undefined;
            const n = tf(data, &tmp);
            return _.stream.write(tmp[0..n]);
        }
        return _.stream.write(data);
    }

    pub fn read(*_, out: []u8): usize { return _.stream.read(out); }
    pub fn end(*_) { _.stream.end(); }
    pub fn pause(*_) { _.stream.pause(); }
    pub fn destroy(*_) { _.stream.destroy(); }
}

pub struct Pipeline {
    alloc: std.mem.Allocator,
    stages: std.ArrayList(*Stage),
    output: MinipassStream,
    paused: bool,
    ended: bool,
    destroyed: bool,
    has_err: bool,

    pub static fn init(alloc: std.mem.Allocator): Pipeline {
        return Pipeline{
            alloc: alloc,
            stages: std.ArrayList(*Stage).empty,
            output: MinipassStream.new(),
            paused: false,
            ended: false,
            destroyed: false,
            has_err: false,
        };
    }

    pub fn deinit(*_) { _.stages.deinit(_.alloc); }
    pub fn push(*_, stage: *Stage): !void { try _.stages.append(_.alloc, stage); }
    pub fn unshift(*_, stage: *Stage): !void { try _.stages.insert(_.alloc, 0, stage); }
    pub fn stageCount(): usize { return _.stages.items.len; }

    pub fn pump(*_): usize {
        if (_.destroyed || _.paused || _.stages.items.len == 0) return 0;
        let tmp: [MPASS_CAP]u8 = undefined;
        let total: usize = 0;
        const count = _.stages.items.len;
        for (i of 0..count) {
            let cur = _.stages.items[i];
            if (cur.failed) {
                _.has_err = true;
                return total;
            }
            const n = cur.read(&tmp);
            if (n > 0) {
                if (i + 1 < count) {
                    let nxt = _.stages.items[i + 1];
                    * = nxt.write(tmp[0..n]);
                } else {
                    * = _.output.write(tmp[0..n]);
                    total += n;
                }
            }
        }
        return total;
    }

    pub fn write(*_, data: []const u8): bool {
        if (_.destroyed || _.ended) return false;
        if (_.stages.items.len == 0) return _.output.write(data);
        let head = _.stages.items[0];
        const ok = head.write(data);
        if (!_.paused) * = _.pump();
        return ok;
    }

    pub fn end(*_, final_chunk: ([]const u8)?): bool {
        if (_.destroyed) return false;
        if (fc := final_chunk) { * = _.write(fc); }
        for (i of 0.._.stages.items.len) {
            _.stages.items[i].end();
            * = _.pump();
        }
        _.output.end();
        _.ended = true;
        return !_.has_err;
    }

    pub fn read(*_, out: []u8): usize { return _.output.read(out); }
    pub fn pause(*_) {
        _.paused = true;
        if (_.stages.items.len > 0) _.stages.items[_.stages.items.len - 1].pause();
    }
    pub fn resumeFlow(*_) {
        _.paused = false;
        * = _.pump();
    }
    pub fn destroy(*_) {
        for (i of 0.._.stages.items.len) { _.stages.items[i].destroy(); }
        _.output.destroy();
        _.destroyed = true;
        _.ended = true;
    }
    pub fn isEnded(): bool { return _.ended; }
    pub fn isPaused(): bool { return _.paused; }
    pub fn isDestroyed(): bool { return _.destroyed; }
    pub fn hasError(): bool { return _.has_err; }
}
