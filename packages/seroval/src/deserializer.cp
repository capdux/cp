const std = @import("std");
import {
    SerovalNodeType, ObjectFlag, isValidPropertyKey,
    temporalKindFromTag,
} from "./constants.cp";
import { SerovalError } from "./errors.cp";
import {
    NO_VAL, ValuePool, ReferenceMap, PluginRegistry,
} from "./value.cp";
import {
    NO_NODE, DEFAULT_MAX_BASE64_LENGTH, NodeArena, decodeArrayBufferBase64,
} from "./node.cp";
import { ParsedTree } from "./parser.cp";

pub struct DeserializerOptions {
    pub max_base64_length: usize = DEFAULT_MAX_BASE64_LENGTH,
    pub max_array_length: usize = 1000000,
    pub depth_limit: usize = 1000,
    pub refs: (*const ReferenceMap)? = null,
    pub plugins: (*const PluginRegistry)? = null,
}

struct RefSlot {
    ref_id: usize,
    value_id: usize,
}

pub struct DeserializerContext {
    pub allocator: std.mem.Allocator,
    pub pool: *ValuePool,
    pub options: DeserializerOptions,
    pub ref_slots: std.ArrayList(RefSlot) = .empty,

    pub static fn init(allocator: std.mem.Allocator, pool: *ValuePool, options: DeserializerOptions): DeserializerContext {
        return DeserializerContext{
            allocator: allocator,
            pool: pool,
            options: options,
        };
    }

    pub fn deinit(*_) {
        _.ref_slots.deinit(_.allocator);
    }

    fn assignSlot(*_, ref_id: usize?, value_id: usize): !void {
        if (rid := ref_id) {
            let i: usize = 0;
            while (i < _.ref_slots.items.len) : (i += 1) {
                if (_.ref_slots.items[i].ref_id == rid) {
                    _.ref_slots.items[i].value_id = value_id;
                    return;
                }
            }
            try _.ref_slots.append(_.allocator, RefSlot{ ref_id: rid, value_id: value_id });
        }
    }

    fn lookupSlot(ref_id: usize): usize? {
        let i: usize = 0;
        while (i < _.ref_slots.items.len) : (i += 1) {
            if (_.ref_slots.items[i].ref_id == ref_id) return _.ref_slots.items[i].value_id;
        }
        return null;
    }

    pub fn deserializeNode(*_, arena: *const NodeArena, node_idx: usize, depth: usize): !usize {
        if (depth > _.options.depth_limit) return error.DepthLimit;
        if (node_idx == NO_NODE) return NO_VAL;

        const n = arena.get(node_idx);

        if (n.t == SerovalNodeType.Constant) {
            return try _.pool.addConstant(_.allocator, n.s_const);
        }
        if (n.t == SerovalNodeType.Number) {
            return try _.pool.addNumber(_.allocator, n.s_num);
        }
        if (n.t == SerovalNodeType.String) {
            return try _.pool.addString(_.allocator, n.s_str);
        }
        if (n.t == SerovalNodeType.BigInt) {
            return try _.pool.addBigInt(_.allocator, n.s_str);
        }
        if (n.t == SerovalNodeType.IndexedValue) {
            const rid = n.i ?? return error.MalformedNode;
            return _.lookupSlot(rid) ?? return error.MissingReferenceForId;
        }
        if (n.t == SerovalNodeType.Date) {
            const vid = try _.pool.addDate(_.allocator, n.s_str);
            try _.assignSlot(n.i, vid);
            return vid;
        }
        if (n.t == SerovalNodeType.RegExp) {
            const vid = try _.pool.addRegExp(_.allocator, n.s_str, n.c_str);
            try _.assignSlot(n.i, vid);
            return vid;
        }
        if (n.t == SerovalNodeType.WKSymbol) {
            const vid = try _.pool.addWKSymbol(_.allocator, n.symbol_tag);
            try _.assignSlot(n.i, vid);
            return vid;
        }
        if (n.t == SerovalNodeType.Reference) {
            if (rmap := _.options.refs) {
                if (existing := rmap.getByKey(n.s_str)) {
                    try _.assignSlot(n.i, existing);
                    return existing;
                }
            }
            const vid = try _.pool.addReference(_.allocator, n.s_str);
            try _.assignSlot(n.i, vid);
            return vid;
        }
        if (n.t == SerovalNodeType.OpaqueReference) {
            const vid = try _.pool.addOpaqueReference(_.allocator, n.s_str);
            try _.assignSlot(n.i, vid);
            return vid;
        }
        if (n.t == SerovalNodeType.ArrayBuffer) {
            const raw = try decodeArrayBufferBase64(_.allocator, n.s_str, _.options.max_base64_length);
            defer { unsafe { _.allocator.free(raw); } }
            const vid = try _.pool.addArrayBuffer(_.allocator, raw);
            try _.assignSlot(n.i, vid);
            return vid;
        }
        if (n.t == SerovalNodeType.TypedArray) {
            const buf_id = try _.deserializeNode(arena, n.f_node, depth + 1);
            const vid = try _.pool.addTypedArray(_.allocator, n.typed_array_tag, buf_id, n.b_offset, n.l_length);
            try _.assignSlot(n.i, vid);
            return vid;
        }
        if (n.t == SerovalNodeType.BigIntTypedArray) {
            const buf_id = try _.deserializeNode(arena, n.f_node, depth + 1);
            const vid = try _.pool.addBigIntTypedArray(_.allocator, n.bigint_typed_array_tag, buf_id, n.b_offset, n.l_length);
            try _.assignSlot(n.i, vid);
            return vid;
        }
        if (n.t == SerovalNodeType.DataView) {
            const buf_id = try _.deserializeNode(arena, n.f_node, depth + 1);
            const vid = try _.pool.addDataView(_.allocator, buf_id, n.b_offset, n.l_length);
            try _.assignSlot(n.i, vid);
            return vid;
        }
        if (n.t == SerovalNodeType.Boxed) {
            const inner_id = try _.deserializeNode(arena, n.f_node, depth + 1);
            const vid = try _.pool.addBoxed(_.allocator, inner_id);
            try _.assignSlot(n.i, vid);
            return vid;
        }
        if (n.t == SerovalNodeType.Promise) {
            const inner_id = try _.deserializeNode(arena, n.f_node, depth + 1);
            const vid = try _.pool.addPromise(_.allocator, n.o_flag, inner_id);
            try _.assignSlot(n.i, vid);
            return vid;
        }
        if (n.t == SerovalNodeType.Custom) {
            if (preg := _.options.plugins) {
                if (!preg.has(n.c_str)) return error.MissingPlugin;
            }
            const payload_id = try _.deserializeNode(arena, n.f_node, depth + 1);
            const vid = try _.pool.addCustom(_.allocator, n.c_str, payload_id);
            try _.assignSlot(n.i, vid);
            return vid;
        }
        if (@intFromEnum(n.t) >= @intFromEnum(SerovalNodeType.TemporalInstant) &&
            @intFromEnum(n.t) <= @intFromEnum(SerovalNodeType.TemporalZonedDateTime)) {
            const tk_tag: u8 = @intFromEnum(n.t) - @intFromEnum(SerovalNodeType.TemporalInstant);
            const tk = temporalKindFromTag(tk_tag) ?? return error.MalformedNode;
            const vid = try _.pool.addTemporal(_.allocator, tk, n.s_str);
            try _.assignSlot(n.i, vid);
            return vid;
        }
        if (n.t == SerovalNodeType.Array) {
            if (n.a_items.items.len > _.options.max_array_length) return error.ArrayLengthLimit;
            const vid = try _.pool.addArray(_.allocator, n.object_flag);
            try _.assignSlot(n.i, vid);
            let i: usize = 0;
            while (i < n.a_items.items.len) : (i += 1) {
                const elem_id = try _.deserializeNode(arena, n.a_items.items[i], depth + 1);
                try _.pool.arrayPush(_.allocator, vid, elem_id);
            }
            return vid;
        }
        if (n.t == SerovalNodeType.Object || n.t == SerovalNodeType.NullConstructor) {
            const vid = try _.pool.addObject(_.allocator, n.t == SerovalNodeType.NullConstructor, n.object_flag);
            try _.assignSlot(n.i, vid);
            let i: usize = 0;
            while (i < n.p_props.items.len) : (i += 1) {
                const p = n.p_props.items[i];
                if (!isValidPropertyKey(p.key)) continue;
                const val_id = try _.deserializeNode(arena, p.value_node, depth + 1);
                try _.pool.objectSet(_.allocator, vid, p.key, val_id);
            }
            return vid;
        }
        if (n.t == SerovalNodeType.Set) {
            const vid = try _.pool.addSet(_.allocator);
            try _.assignSlot(n.i, vid);
            let i: usize = 0;
            while (i < n.a_items.items.len) : (i += 1) {
                const elem_id = try _.deserializeNode(arena, n.a_items.items[i], depth + 1);
                try _.pool.setAdd(_.allocator, vid, elem_id);
            }
            return vid;
        }
        if (n.t == SerovalNodeType.Map) {
            const vid = try _.pool.addMap(_.allocator);
            try _.assignSlot(n.i, vid);
            let i: usize = 0;
            while (i < n.e_pairs.items.len) : (i += 1) {
                const pair = n.e_pairs.items[i];
                const kid = try _.deserializeNode(arena, pair.key_node, depth + 1);
                const val_id = try _.deserializeNode(arena, pair.value_node, depth + 1);
                try _.pool.mapSet(_.allocator, vid, kid, val_id);
            }
            return vid;
        }
        if (n.t == SerovalNodeType.Error) {
            const vid = try _.pool.addError(_.allocator, n.error_kind, n.s_str, n.m_str);
            try _.assignSlot(n.i, vid);
            let i: usize = 0;
            while (i < n.p_props.items.len) : (i += 1) {
                const p = n.p_props.items[i];
                if (!isValidPropertyKey(p.key)) continue;
                const val_id = try _.deserializeNode(arena, p.value_node, depth + 1);
                try _.pool.objectSet(_.allocator, vid, p.key, val_id);
            }
            return vid;
        }
        if (n.t == SerovalNodeType.AggregateError) {
            const vid = try _.pool.addAggregateError(_.allocator, n.s_str, n.m_str);
            try _.assignSlot(n.i, vid);
            let i: usize = 0;
            while (i < n.a_items.items.len) : (i += 1) {
                const elem_id = try _.deserializeNode(arena, n.a_items.items[i], depth + 1);
                try _.pool.arrayPush(_.allocator, vid, elem_id);
            }
            i = 0;
            while (i < n.p_props.items.len) : (i += 1) {
                const p = n.p_props.items[i];
                if (!isValidPropertyKey(p.key)) continue;
                const val_id = try _.deserializeNode(arena, p.value_node, depth + 1);
                try _.pool.objectSet(_.allocator, vid, p.key, val_id);
            }
            return vid;
        }
        if (n.t == SerovalNodeType.Sequence) {
            const vid = try _.pool.addSequence(_.allocator);
            try _.assignSlot(n.i, vid);
            let i: usize = 0;
            while (i < n.a_items.items.len) : (i += 1) {
                const elem_id = try _.deserializeNode(arena, n.a_items.items[i], depth + 1);
                try _.pool.arrayPush(_.allocator, vid, elem_id);
            }
            return vid;
        }
        if (n.t == SerovalNodeType.StreamConstructor) {
            const vid = try _.pool.addStream(_.allocator, n.o_flag);
            try _.assignSlot(n.i, vid);
            let i: usize = 0;
            while (i < n.a_items.items.len) : (i += 1) {
                const elem_id = try _.deserializeNode(arena, n.a_items.items[i], depth + 1);
                try _.pool.arrayPush(_.allocator, vid, elem_id);
            }
            return vid;
        }
        return error.UnsupportedNode;
    }
}

pub fn fromParsedTree(allocator: std.mem.Allocator, tree: *const ParsedTree, out_pool: *ValuePool, options: DeserializerOptions): !usize {
    let ctx = DeserializerContext.init(allocator, out_pool, options);
    defer ctx.deinit();
    return try ctx.deserializeNode(&tree.arena, tree.root, 0);
}
