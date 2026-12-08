const std = @import("std");
import { getCrossReferenceHeader } from "./constants.cp";
import { SerovalError } from "./errors.cp";
import { NO_VAL, ValuePool, ReferenceMap, PluginRegistry } from "./value.cp";
import { nodeToJsonString } from "./node.cp";
import { ParserOptions, ParsedTree, parseSync } from "./parser.cp";
import { SerializerContext, serialize, crossSerialize, toJSON } from "./serializer.cp";
import { DeserializerOptions, DeserializerContext } from "./deserializer.cp";
import { parseJsonTree } from "./json_codec.cp";
import { BinaryEncoderOptions, binarySerialize } from "./binary_encoder.cp";
import { BinaryDecoderOptions, binaryDeserialize } from "./binary_decoder.cp";

pub enum StreamEventKind: u8 {
    Next,
    Throw,
    Return,
}

pub struct StreamEvent {
    pub kind: StreamEventKind,
    pub value_id: usize,
}

pub struct LiveStreamController {
    pub events: std.ArrayList(StreamEvent) = .empty,
    pub closed: bool = false,
    pub consumed: bool = false,
    pub output_ready: bool = true,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.events.deinit(allocator);
    }

    pub fn next(*_, allocator: std.mem.Allocator, value_id: usize): !void {
        if (_.closed) return error.LiveStream;
        if (!_.output_ready) return error.StreamOutputUnavailable;
        try _.events.append(allocator, StreamEvent{ kind: StreamEventKind.Next, value_id: value_id });
    }

    pub fn throwErr(*_, allocator: std.mem.Allocator, error_value_id: usize): !void {
        if (_.closed) return error.LiveStream;
        _.closed = true;
        try _.events.append(allocator, StreamEvent{ kind: StreamEventKind.Throw, value_id: error_value_id });
    }

    pub fn finish(*_, allocator: std.mem.Allocator, return_value_id: usize): !void {
        if (_.closed) return error.LiveStream;
        _.closed = true;
        try _.events.append(allocator, StreamEvent{ kind: StreamEventKind.Return, value_id: return_value_id });
    }

    pub fn consumeEvents(*_): ![]const StreamEvent {
        if (_.consumed) return error.StreamConsumed;
        _.consumed = true;
        return _.events.items;
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    pub fn eventCount(): usize {
        return _.events.items.len;
    }
}

pub struct CrossDeserializer {
    pub allocator: std.mem.Allocator,
    pub pool: *ValuePool,
    pub ctx: DeserializerContext,
    pub chunk_count: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, pool: *ValuePool, options: DeserializerOptions): CrossDeserializer {
        return CrossDeserializer{
            allocator: allocator,
            pool: pool,
            ctx: DeserializerContext.init(allocator, pool, options),
            chunk_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.ctx.deinit();
    }

    pub fn deserializeTree(*_, tree: *const ParsedTree): !usize {
        const vid = try _.ctx.deserializeNode(&tree.arena, tree.root, 0);
        _.chunk_count += 1;
        return vid;
    }

    pub fn deserializeJson(*_, json_str: []const u8): !usize {
        let tree = try parseJsonTree(_.allocator, json_str);
        defer tree.deinit(_.allocator);
        return try _.deserializeTree(&tree);
    }

    pub fn getReferenceValue(ref_id: usize): usize? {
        let i: usize = 0;
        while (i < _.ctx.ref_slots.items.len) : (i += 1) {
            if (_.ctx.ref_slots.items[i].ref_id == ref_id) return _.ctx.ref_slots.items[i].value_id;
        }
        return null;
    }
}

pub fn createCrossDeserializer(
    allocator: std.mem.Allocator,
    pool: *ValuePool,
    options: DeserializerOptions,
): CrossDeserializer {
    return CrossDeserializer.init(allocator, pool, options);
}

pub fn fromCrossJSON(
    allocator: std.mem.Allocator,
    json_str: []const u8,
    out_pool: *ValuePool,
    options: DeserializerOptions,
): !usize {
    let cd = createCrossDeserializer(allocator, out_pool, options);
    defer cd.deinit();
    return try cd.deserializeJson(json_str);
}

pub struct Serializer {
    pub allocator: std.mem.Allocator,
    pub options: ParserOptions = ParserOptions{},
    pub scope_id: ([]const u8)? = null,

    pub static fn init(allocator: std.mem.Allocator, options: ParserOptions, scope_id: ([]const u8)?): Serializer {
        return Serializer{
            allocator: allocator,
            options: options,
            scope_id: scope_id,
        };
    }

    pub fn header(): ![]u8 {
        return try getCrossReferenceHeader(_.allocator, _.scope_id);
    }

    pub fn serializeValue(pool: *const ValuePool, root_id: usize): ![]u8 {
        return try serialize(_.allocator, pool, root_id, _.options);
    }

    pub fn crossSerializeValue(pool: *const ValuePool, root_id: usize): ![]u8 {
        let opts = _.options;
        opts.scope_id = _.scope_id;
        return try crossSerialize(_.allocator, pool, root_id, opts);
    }

    pub fn toJsonString(pool: *const ValuePool, root_id: usize): ![]u8 {
        return try toJSON(_.allocator, pool, root_id, _.options);
    }

    pub fn toBinary(pool: *const ValuePool, root_id: usize): ![]u8 {
        return try binarySerialize(_.allocator, pool, root_id, BinaryEncoderOptions{
            depth_limit: _.options.depth_limit,
            max_array_length: _.options.max_array_length,
            refs: _.options.refs,
            plugins: _.options.plugins,
            aborted: _.options.aborted,
        });
    }

    pub fn fromBinary(data: []const u8, out_pool: *ValuePool): !usize {
        return try binaryDeserialize(_.allocator, data, out_pool, BinaryDecoderOptions{
            depth_limit: _.options.depth_limit,
            max_array_length: _.options.max_array_length,
            refs: _.options.refs,
            plugins: _.options.plugins,
        });
    }
}
