// Source: npm/minipass-collect@2.0.1 (https://github.com/isaacs/minipass-collect, ISC) | Upstream LOC: 71 -> CP LOC: 83 (116.9%)
const std = @import("std");
import { MinipassStream } from "../../minipass/src/index.cp";

pub const CollectCallback = *const fn ([]const u8) void;

pub struct Collect {
    stream: MinipassStream,
    alloc: std.mem.Allocator,
    chunks: std.ArrayList(u8),
    length: usize,

    pub static fn init(alloc: std.mem.Allocator): Collect {
        return Collect{
            stream: MinipassStream.new(),
            alloc: alloc,
            chunks: std.ArrayList(u8).empty,
            length: 0,
        };
    }

    pub fn deinit(*_) {
        _.chunks.deinit(_.alloc);
    }

    pub fn write(*_, chunk: []const u8): !bool {
        if (_.stream.isEnded()) return false;
        try _.chunks.appendSlice(_.alloc, chunk);
        _.length += chunk.len;
        return true;
    }

    pub fn end(*_, final_chunk: ([]const u8)?): !void {
        if (fc := final_chunk) {
            * = try _.write(fc);
        }
        * = _.stream.write(_.chunks.items);
        _.stream.end();
    }

    pub fn read(*_, out: []u8): usize {
        return _.stream.read(out);
    }

    pub fn data(): []const u8 { return _.chunks.items; }
    pub fn isEnded(): bool { return _.stream.isEnded(); }
}

pub struct CollectPassThrough {
    stream: MinipassStream,
    alloc: std.mem.Allocator,
    chunks: std.ArrayList(u8),
    length: usize,
    on_collect: (CollectCallback)?,

    pub static fn init(alloc: std.mem.Allocator, on_collect: (CollectCallback)?): CollectPassThrough {
        return CollectPassThrough{
            stream: MinipassStream.new(),
            alloc: alloc,
            chunks: std.ArrayList(u8).empty,
            length: 0,
            on_collect: on_collect,
        };
    }

    pub fn deinit(*_) { _.chunks.deinit(_.alloc); }

    pub fn write(*_, chunk: []const u8): !bool {
        try _.chunks.appendSlice(_.alloc, chunk);
        _.length += chunk.len;
        return _.stream.write(chunk);
    }

    pub fn end(*_, final_chunk: ([]const u8)?): ![]const u8 {
        if (fc := final_chunk) { * = try _.write(fc); }
        if (cb := _.on_collect) { cb(_.chunks.items); }
        _.stream.end();
        return _.chunks.items;
    }

    pub fn read(*_, out: []u8): usize { return _.stream.read(out); }
    pub fn data(): []const u8 { return _.chunks.items; }
}
