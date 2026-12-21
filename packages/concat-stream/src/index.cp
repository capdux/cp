// Source: npm/concat-stream@2.0.0 (https://github.com/maxogden/concat-stream, MIT) | Upstream LOC: 144 -> CP LOC: 159 (110.4%)
const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";

pub enum Encoding { auto, buffer, string_enc, uint8array, array, object }
pub enum ChunkKind { buffer, uint8array, string_chunk, array, object }

pub fn parseEncoding(raw: ([]const u8)?): Encoding {
    if (raw == null) return Encoding.auto;
    const s = raw.?;
    if (s.len == 0) return Encoding.auto;
    if (eqIgnoreCase(s, "u8") || eqIgnoreCase(s, "uint8") || eqIgnoreCase(s, "uint8array")) {
        return Encoding.uint8array;
    }
    if (eqIgnoreCase(s, "string")) return Encoding.string_enc;
    if (eqIgnoreCase(s, "buffer")) return Encoding.buffer;
    if (eqIgnoreCase(s, "array")) return Encoding.array;
    if (eqIgnoreCase(s, "object")) return Encoding.object;
    return Encoding.buffer;
}

pub struct Chunk {
    pub kind: ChunkKind,
    pub bytes: []const u8 = "",
    pub items: []const []const u8 = &.{},

    pub static fn fromBuffer(data: []const u8): Chunk {
        return Chunk { kind: ChunkKind.buffer, bytes: data };
    }
    pub static fn fromUint8Array(data: []const u8): Chunk {
        return Chunk { kind: ChunkKind.uint8array, bytes: data };
    }
    pub static fn fromString(data: []const u8): Chunk {
        return Chunk { kind: ChunkKind.string_chunk, bytes: data };
    }
    pub static fn fromArray(items: []const []const u8): Chunk {
        return Chunk { kind: ChunkKind.array, items: items };
    }
    pub static fn fromObject(data: []const u8): Chunk {
        return Chunk { kind: ChunkKind.object, bytes: data };
    }
}

pub struct ConcatOptions {
    pub encoding: ([]const u8)? = null,
}

pub struct ConcatStream {
    pub allocator: std.mem.Allocator,
    pub encoding: Encoding,
    pub should_infer_encoding: bool,
    pub body: std.ArrayListUnmanaged(Chunk),
    pub finished: bool,

    pub static fn init(allocator: std.mem.Allocator, opts: ConcatOptions): ConcatStream {
        const enc = parseEncoding(opts.encoding);
        return ConcatStream {
            allocator: allocator,
            encoding: enc,
            should_infer_encoding: enc == Encoding.auto,
            body: .empty,
            finished: false,
        };
    }

    pub fn deinit(*_) {
        _.body.deinit(_.allocator);
    }

    pub fn write(*_, chunk: Chunk): !void {
        try _.body.append(_.allocator, chunk);
    }

    pub fn writeBytes(*_, data: []const u8): !void {
        try _.body.append(_.allocator, Chunk.fromBuffer(data));
    }

    pub fn writeString(*_, data: []const u8): !void {
        try _.body.append(_.allocator, Chunk.fromString(data));
    }

    pub fn writeUint8(*_, data: []const u8): !void {
        try _.body.append(_.allocator, Chunk.fromUint8Array(data));
    }

    pub fn writeArray(*_, items: []const []const u8): !void {
        try _.body.append(_.allocator, Chunk.fromArray(items));
    }

    pub fn inferEncoding(override: Chunk?): Encoding {
        const first: Chunk? = if (override != null) override else (if (_.body.items.len > 0) _.body.items[0] else null);
        if (first == null) return Encoding.buffer;
        return switch (first.?.kind) {
            ChunkKind.buffer => Encoding.buffer,
            ChunkKind.uint8array => Encoding.uint8array,
            ChunkKind.array => Encoding.array,
            ChunkKind.string_chunk => Encoding.string_enc,
            ChunkKind.object => Encoding.object,
        };
    }

    pub fn getBodyBytes(*_, alloc: std.mem.Allocator): ![]u8 {
        _.finished = true;
        if (_.encoding == Encoding.auto && _.body.items.len == 0) {
            return try unsafe { alloc.alloc(u8, 0) };
        }
        if (_.should_infer_encoding) _.encoding = _.inferEncoding(null);
        if (_.encoding == Encoding.string_enc) return try stringConcat(alloc, _.body.items);
        if (_.encoding == Encoding.uint8array) return try u8Concat(alloc, _.body.items);
        return try bufferConcat(alloc, _.body.items);
    }

    pub fn getBodyArray(*_, alloc: std.mem.Allocator): ![][]const u8 {
        _.finished = true;
        if (_.should_infer_encoding) _.encoding = _.inferEncoding(null);
        return try arrayConcat(alloc, _.body.items);
    }

    pub fn getBodyObjects(*_): []const Chunk {
        _.finished = true;
        if (_.should_infer_encoding) _.encoding = _.inferEncoding(null);
        return _.body.items;
    }
}

pub fn stringConcat(alloc: std.mem.Allocator, parts: []const Chunk): ![]u8 {
    return try bufferConcat(alloc, parts);
}

pub fn bufferConcat(alloc: std.mem.Allocator, parts: []const Chunk): ![]u8 {
    let total: usize = 0;
    for (i of 0..parts.len) total += parts[i].bytes.len;
    let out = try unsafe { alloc.alloc(u8, total) };
    let offset: usize = 0;
    for (i of 0..parts.len) {
        const b = parts[i].bytes;
        @memcpy(out[offset..offset + b.len], b);
        offset += b.len;
    }
    return out;
}

pub fn u8Concat(alloc: std.mem.Allocator, parts: []const Chunk): ![]u8 {
    return try bufferConcat(alloc, parts);
}

pub fn arrayConcat(alloc: std.mem.Allocator, parts: []const Chunk): ![][]const u8 {
    let total: usize = 0;
    for (i of 0..parts.len) total += parts[i].items.len;
    let out = try unsafe { alloc.alloc([]const u8, total) };
    let offset: usize = 0;
    for (i of 0..parts.len) {
        for (j of 0..parts[i].items.len) {
            out[offset] = parts[i].items[j];
            offset += 1;
        }
    }
    return out;
}
