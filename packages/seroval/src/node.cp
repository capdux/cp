const std = @import("std");
import { Base64, standard } from "cap:encoding";
import {
    SerovalConstant, SerovalNodeType, ObjectFlag, WellKnownSymbol,
    ErrorKind, TypedArrayTag, BigIntTypedArrayTag, TemporalKind,
    SpecialReference, escapeJsString, formatJsNumber,
} from "./constants.cp";
import { SerovalError } from "./errors.cp";

pub const NO_NODE: usize = 0xFFFFFFFFFFFFFFFF;
pub const DEFAULT_MAX_BASE64_LENGTH: usize = 64 * 1024 * 1024;

pub struct NodeProp {
    pub key: []u8,
    pub value_node: usize,
}

pub struct NodeMapPair {
    pub key_node: usize,
    pub value_node: usize,
}

pub struct SerovalNode {
    pub t: SerovalNodeType,
    pub i: usize? = null,
    pub s_num: f64 = 0.0,
    pub s_const: SerovalConstant = SerovalConstant.Undefined,
    pub s_str: []const u8 = "",
    pub owned_s: bool = false,
    pub c_str: []const u8 = "",
    pub owned_c: bool = false,
    pub m_str: []const u8 = "",
    pub owned_m: bool = false,
    pub error_kind: ErrorKind = ErrorKind.Error,
    pub typed_array_tag: TypedArrayTag = TypedArrayTag.Uint8Array,
    pub bigint_typed_array_tag: BigIntTypedArrayTag = BigIntTypedArrayTag.BigInt64Array,
    pub symbol_tag: WellKnownSymbol = WellKnownSymbol.Iterator,
    pub special_ref: SpecialReference = SpecialReference.MapSentinel,
    pub object_flag: ObjectFlag = ObjectFlag.None,
    pub a_items: std.ArrayList(usize) = .empty,
    pub p_props: std.ArrayList(NodeProp) = .empty,
    pub e_pairs: std.ArrayList(NodeMapPair) = .empty,
    pub f_node: usize = NO_NODE,
    pub b_offset: usize = 0,
    pub l_length: usize = 0,
    pub o_flag: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned_s && _.s_str.len > 0) unsafe { allocator.free(_.s_str); }
        if (_.owned_c && _.c_str.len > 0) unsafe { allocator.free(_.c_str); }
        if (_.owned_m && _.m_str.len > 0) unsafe { allocator.free(_.m_str); }
        _.a_items.deinit(allocator);
        let idx: usize = 0;
        while (idx < _.p_props.items.len) : (idx += 1) {
            unsafe { allocator.free(_.p_props.items[idx].key); }
        }
        _.p_props.deinit(allocator);
        _.e_pairs.deinit(allocator);
    }
}

pub fn encodeArrayBufferBase64(allocator: std.mem.Allocator, bytes: []const u8, max_len: usize): ![]u8 {
    if (max_len == 0) return error.InvalidMaxBase64Length;
    const enc_len = Base64.encodeLen(bytes.len);
    if (enc_len > max_len) return error.Base64LengthLimit;
    let dest = try unsafe { allocator.alloc(u8, enc_len) };
    const written = standard.Encoder.encode(dest, bytes);
    return dest[0..written];
}

pub fn decodeArrayBufferBase64(allocator: std.mem.Allocator, b64: []const u8, max_len: usize): ![]u8 {
    if (max_len == 0) return error.InvalidMaxBase64Length;
    if (b64.len > max_len) return error.Base64LengthLimit;
    if (b64.len == 0) return try unsafe { allocator.alloc(u8, 0) };
    return Base64.decodeAlloc(allocator, b64) catch return error.MalformedNode;
}

pub struct NodeArena {
    pub nodes: std.ArrayList(SerovalNode) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let idx: usize = 0;
        while (idx < _.nodes.items.len) : (idx += 1) {
            _.nodes.items[idx].deinit(allocator);
        }
        _.nodes.deinit(allocator);
    }

    pub fn get(idx: usize): *const SerovalNode {
        const slice = _.nodes.items;
        return &slice[idx];
    }

    pub fn getMut(*_, idx: usize): *SerovalNode {
        const slice = _.nodes.items;
        return &slice[idx];
    }

    pub fn push(*_, allocator: std.mem.Allocator, node: SerovalNode): !usize {
        const idx = _.nodes.items.len;
        try _.nodes.append(allocator, node);
        return idx;
    }

    pub fn createConstantNode(*_, allocator: std.mem.Allocator, c: SerovalConstant): !usize {
        return try _.push(allocator, SerovalNode{ t: SerovalNodeType.Constant, s_const: c });
    }

    pub fn createNumberNode(*_, allocator: std.mem.Allocator, n: f64): !usize {
        if (std.math.isNan(n)) return try _.createConstantNode(allocator, SerovalConstant.NaN);
        if (std.math.isPositiveInf(n)) return try _.createConstantNode(allocator, SerovalConstant.Infinity);
        if (std.math.isNegativeInf(n)) return try _.createConstantNode(allocator, SerovalConstant.NegativeInfinity);
        if (n == 0.0) {
            const bits: u64 = @bitCast(n);
            if ((bits >> 63) != 0) return try _.createConstantNode(allocator, SerovalConstant.NegativeZero);
        }
        return try _.push(allocator, SerovalNode{ t: SerovalNodeType.Number, s_num: n });
    }

    pub fn createStringNode(*_, allocator: std.mem.Allocator, s: []const u8): !usize {
        const dup = if (s.len > 0) try unsafe { allocator.dupe(u8, s) } else &.{};
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.String,
            s_str: dup,
            owned_s: s.len > 0,
        });
    }

    pub fn createBigIntNode(*_, allocator: std.mem.Allocator, decimal_str: []const u8): !usize {
        const dup = if (decimal_str.len > 0) try unsafe { allocator.dupe(u8, decimal_str) } else &.{};
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.BigInt,
            s_str: dup,
            owned_s: decimal_str.len > 0,
        });
    }

    pub fn createIndexedValueNode(*_, allocator: std.mem.Allocator, ref_id: usize): !usize {
        return try _.push(allocator, SerovalNode{ t: SerovalNodeType.IndexedValue, i: ref_id });
    }

    pub fn createDateNode(*_, allocator: std.mem.Allocator, id: usize, iso: []const u8): !usize {
        const dup = if (iso.len > 0) try unsafe { allocator.dupe(u8, iso) } else &.{};
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.Date,
            i: id,
            s_str: dup,
            owned_s: iso.len > 0,
        });
    }

    pub fn createRegExpNode(*_, allocator: std.mem.Allocator, id: usize, source: []const u8, flags: []const u8): !usize {
        const ds = if (source.len > 0) try unsafe { allocator.dupe(u8, source) } else &.{};
        const dc = if (flags.len > 0) try unsafe { allocator.dupe(u8, flags) } else &.{};
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.RegExp,
            i: id,
            s_str: ds,
            owned_s: source.len > 0,
            c_str: dc,
            owned_c: flags.len > 0,
        });
    }

    pub fn createArrayNode(*_, allocator: std.mem.Allocator, id: usize, flag: ObjectFlag): !usize {
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.Array,
            i: id,
            object_flag: flag,
        });
    }

    pub fn createObjectNode(*_, allocator: std.mem.Allocator, id: usize, null_proto: bool, flag: ObjectFlag): !usize {
        return try _.push(allocator, SerovalNode{
            t: if (null_proto) SerovalNodeType.NullConstructor else SerovalNodeType.Object,
            i: id,
            object_flag: flag,
        });
    }

    pub fn createSetNode(*_, allocator: std.mem.Allocator, id: usize): !usize {
        return try _.push(allocator, SerovalNode{ t: SerovalNodeType.Set, i: id });
    }

    pub fn createMapNode(*_, allocator: std.mem.Allocator, id: usize): !usize {
        return try _.push(allocator, SerovalNode{ t: SerovalNodeType.Map, i: id });
    }

    pub fn createErrorNode(*_, allocator: std.mem.Allocator, id: usize, kind: ErrorKind, name: []const u8, msg: []const u8): !usize {
        const ds = if (name.len > 0) try unsafe { allocator.dupe(u8, name) } else &.{};
        const dm = if (msg.len > 0) try unsafe { allocator.dupe(u8, msg) } else &.{};
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.Error,
            i: id,
            error_kind: kind,
            s_str: ds,
            owned_s: name.len > 0,
            m_str: dm,
            owned_m: msg.len > 0,
        });
    }

    pub fn createAggregateErrorNode(*_, allocator: std.mem.Allocator, id: usize, name: []const u8, msg: []const u8): !usize {
        const ds = if (name.len > 0) try unsafe { allocator.dupe(u8, name) } else &.{};
        const dm = if (msg.len > 0) try unsafe { allocator.dupe(u8, msg) } else &.{};
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.AggregateError,
            i: id,
            s_str: ds,
            owned_s: name.len > 0,
            m_str: dm,
            owned_m: msg.len > 0,
        });
    }

    pub fn createArrayBufferNode(*_, allocator: std.mem.Allocator, id: usize, bytes: []const u8, max_b64: usize): !usize {
        const b64 = try encodeArrayBufferBase64(allocator, bytes, max_b64);
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.ArrayBuffer,
            i: id,
            s_str: b64,
            owned_s: b64.len > 0,
            l_length: bytes.len,
        });
    }

    pub fn createTypedArrayNode(*_, allocator: std.mem.Allocator, id: usize, tag: TypedArrayTag, buf_node: usize, byte_offset: usize, elem_len: usize): !usize {
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.TypedArray,
            i: id,
            typed_array_tag: tag,
            f_node: buf_node,
            b_offset: byte_offset,
            l_length: elem_len,
        });
    }

    pub fn createBigIntTypedArrayNode(*_, allocator: std.mem.Allocator, id: usize, tag: BigIntTypedArrayTag, buf_node: usize, byte_offset: usize, elem_len: usize): !usize {
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.BigIntTypedArray,
            i: id,
            bigint_typed_array_tag: tag,
            f_node: buf_node,
            b_offset: byte_offset,
            l_length: elem_len,
        });
    }

    pub fn createDataViewNode(*_, allocator: std.mem.Allocator, id: usize, buf_node: usize, byte_offset: usize, byte_len: usize): !usize {
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.DataView,
            i: id,
            f_node: buf_node,
            b_offset: byte_offset,
            l_length: byte_len,
        });
    }

    pub fn createWKSymbolNode(*_, allocator: std.mem.Allocator, id: usize, sym: WellKnownSymbol): !usize {
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.WKSymbol,
            i: id,
            symbol_tag: sym,
        });
    }

    pub fn createBoxedNode(*_, allocator: std.mem.Allocator, id: usize, inner_node: usize): !usize {
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.Boxed,
            i: id,
            f_node: inner_node,
        });
    }

    pub fn createReferenceNode(*_, allocator: std.mem.Allocator, id: usize, ref_key: []const u8): !usize {
        const ds = if (ref_key.len > 0) try unsafe { allocator.dupe(u8, ref_key) } else &.{};
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.Reference,
            i: id,
            s_str: ds,
            owned_s: ref_key.len > 0,
        });
    }

    pub fn createPromiseNode(*_, allocator: std.mem.Allocator, id: usize, resolved: bool, inner_node: usize): !usize {
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.Promise,
            i: id,
            o_flag: resolved,
            f_node: inner_node,
        });
    }

    pub fn createSequenceNode(*_, allocator: std.mem.Allocator, id: usize): !usize {
        return try _.push(allocator, SerovalNode{ t: SerovalNodeType.Sequence, i: id });
    }

    pub fn createStreamConstructorNode(*_, allocator: std.mem.Allocator, id: usize, is_live: bool): !usize {
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.StreamConstructor,
            i: id,
            o_flag: is_live,
        });
    }

    pub fn createTemporalNode(*_, allocator: std.mem.Allocator, id: usize, kind: TemporalKind, iso: []const u8): !usize {
        let nt = SerovalNodeType.TemporalInstant;
        if (kind == TemporalKind.Duration) nt = SerovalNodeType.TemporalDuration
        else if (kind == TemporalKind.PlainDate) nt = SerovalNodeType.TemporalPlainDate
        else if (kind == TemporalKind.PlainDateTime) nt = SerovalNodeType.TemporalPlainDateTime
        else if (kind == TemporalKind.PlainMonthDay) nt = SerovalNodeType.TemporalPlainMonthDay
        else if (kind == TemporalKind.PlainTime) nt = SerovalNodeType.TemporalPlainTime
        else if (kind == TemporalKind.PlainYearMonth) nt = SerovalNodeType.TemporalPlainYearMonth
        else if (kind == TemporalKind.ZonedDateTime) nt = SerovalNodeType.TemporalZonedDateTime;
        const ds = if (iso.len > 0) try unsafe { allocator.dupe(u8, iso) } else &.{};
        return try _.push(allocator, SerovalNode{
            t: nt,
            i: id,
            s_str: ds,
            owned_s: iso.len > 0,
        });
    }

    pub fn createOpaqueReferenceNode(*_, allocator: std.mem.Allocator, id: usize, key: []const u8): !usize {
        const ds = if (key.len > 0) try unsafe { allocator.dupe(u8, key) } else &.{};
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.OpaqueReference,
            i: id,
            s_str: ds,
            owned_s: key.len > 0,
        });
    }

    pub fn createCustomNode(*_, allocator: std.mem.Allocator, id: usize, tag: []const u8, payload_node: usize): !usize {
        const dc = if (tag.len > 0) try unsafe { allocator.dupe(u8, tag) } else &.{};
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.Custom,
            i: id,
            c_str: dc,
            owned_c: tag.len > 0,
            f_node: payload_node,
        });
    }

    pub fn createSpecialReferenceNode(*_, allocator: std.mem.Allocator, id: usize, sr: SpecialReference): !usize {
        return try _.push(allocator, SerovalNode{
            t: SerovalNodeType.SpecialReference,
            i: id,
            special_ref: sr,
        });
    }
}

fn writeJsonEscaped(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '"') try out.appendSlice(allocator, "\\\"")
        else if (c == '\\') try out.appendSlice(allocator, "\\\\")
        else if (c == '\n') try out.appendSlice(allocator, "\\n")
        else if (c == '\r') try out.appendSlice(allocator, "\\r")
        else if (c == '\t') try out.appendSlice(allocator, "\\t")
        else if (c < 0x20) {
            const esc = try std.fmt.allocPrint(allocator, "\\u{x:0>4}", .{c});
            defer { unsafe { allocator.free(esc); } }
            try out.appendSlice(allocator, esc);
        } else try out.append(allocator, c);
    }
    try out.append(allocator, '"');
}

fn appendNodeJson(allocator: std.mem.Allocator, arena: *const NodeArena, node_idx: usize, out: *std.ArrayList(u8)): !void {
    if (node_idx == NO_NODE) {
        try out.appendSlice(allocator, "null");
        return;
    }
    const n = arena.get(node_idx);
    const t_val: u8 = @intFromEnum(n.t);
    const head = try std.fmt.allocPrint(allocator, "{{\"t\":{d}", .{t_val});
    defer { unsafe { allocator.free(head); } }
    try out.appendSlice(allocator, head);

    if (id := n.i) {
        const id_str = try std.fmt.allocPrint(allocator, ",\"i\":{d}", .{id});
        defer { unsafe { allocator.free(id_str); } }
        try out.appendSlice(allocator, id_str);
    }

    if (n.t == SerovalNodeType.Number) {
        const ns = try formatJsNumber(allocator, n.s_num);
        defer { unsafe { allocator.free(ns); } }
        try out.appendSlice(allocator, ",\"s\":");
        try out.appendSlice(allocator, ns);
    } else if (n.t == SerovalNodeType.Constant) {
        const cs = try std.fmt.allocPrint(allocator, ",\"s\":{d}", .{@intFromEnum(n.s_const)});
        defer { unsafe { allocator.free(cs); } }
        try out.appendSlice(allocator, cs);
    } else if (n.t == SerovalNodeType.String || n.t == SerovalNodeType.BigInt ||
        n.t == SerovalNodeType.Date || n.t == SerovalNodeType.ArrayBuffer ||
        n.t == SerovalNodeType.Reference || n.t == SerovalNodeType.OpaqueReference ||
        @intFromEnum(n.t) >= @intFromEnum(SerovalNodeType.TemporalInstant) &&
        @intFromEnum(n.t) <= @intFromEnum(SerovalNodeType.TemporalZonedDateTime)) {
        try out.appendSlice(allocator, ",\"s\":");
        try writeJsonEscaped(allocator, out, n.s_str);
    } else if (n.t == SerovalNodeType.RegExp) {
        try out.appendSlice(allocator, ",\"s\":");
        try writeJsonEscaped(allocator, out, n.s_str);
        try out.appendSlice(allocator, ",\"c\":");
        try writeJsonEscaped(allocator, out, n.c_str);
    } else if (n.t == SerovalNodeType.WKSymbol) {
        const ss = try std.fmt.allocPrint(allocator, ",\"s\":{d}", .{@intFromEnum(n.symbol_tag)});
        defer { unsafe { allocator.free(ss); } }
        try out.appendSlice(allocator, ss);
    } else if (n.t == SerovalNodeType.Error || n.t == SerovalNodeType.AggregateError) {
        const ks = try std.fmt.allocPrint(allocator, ",\"s\":{d}", .{@intFromEnum(n.error_kind)});
        defer { unsafe { allocator.free(ks); } }
        try out.appendSlice(allocator, ks);
        try out.appendSlice(allocator, ",\"c\":");
        try writeJsonEscaped(allocator, out, n.s_str);
        try out.appendSlice(allocator, ",\"m\":");
        try writeJsonEscaped(allocator, out, n.m_str);
    } else if (n.t == SerovalNodeType.TypedArray) {
        const ts = try std.fmt.allocPrint(allocator, ",\"c\":{d},\"b\":{d},\"l\":{d}", .{
            @intFromEnum(n.typed_array_tag), n.b_offset, n.l_length,
        });
        defer { unsafe { allocator.free(ts); } }
        try out.appendSlice(allocator, ts);
    } else if (n.t == SerovalNodeType.BigIntTypedArray) {
        const ts = try std.fmt.allocPrint(allocator, ",\"c\":{d},\"b\":{d},\"l\":{d}", .{
            @intFromEnum(n.bigint_typed_array_tag), n.b_offset, n.l_length,
        });
        defer { unsafe { allocator.free(ts); } }
        try out.appendSlice(allocator, ts);
    } else if (n.t == SerovalNodeType.DataView) {
        const ds = try std.fmt.allocPrint(allocator, ",\"b\":{d},\"l\":{d}", .{ n.b_offset, n.l_length });
        defer { unsafe { allocator.free(ds); } }
        try out.appendSlice(allocator, ds);
    } else if (n.t == SerovalNodeType.Custom) {
        try out.appendSlice(allocator, ",\"c\":");
        try writeJsonEscaped(allocator, out, n.c_str);
    } else if (n.t == SerovalNodeType.Promise || n.t == SerovalNodeType.StreamConstructor) {
        try out.appendSlice(allocator, if (n.o_flag) ",\"o\":1" else ",\"o\":0");
    }

    if (n.object_flag != ObjectFlag.None) {
        const fs = try std.fmt.allocPrint(allocator, ",\"o\":{d}", .{@intFromEnum(n.object_flag)});
        defer { unsafe { allocator.free(fs); } }
        try out.appendSlice(allocator, fs);
    }
    if (n.f_node != NO_NODE) {
        try out.appendSlice(allocator, ",\"f\":");
        try appendNodeJson(allocator, arena, n.f_node, out);
    }
    if (n.a_items.items.len > 0) {
        try out.appendSlice(allocator, ",\"a\":[");
        let ai: usize = 0;
        while (ai < n.a_items.items.len) : (ai += 1) {
            if (ai > 0) try out.append(allocator, ',');
            try appendNodeJson(allocator, arena, n.a_items.items[ai], out);
        }
        try out.append(allocator, ']');
    }
    if (n.p_props.items.len > 0) {
        try out.appendSlice(allocator, ",\"p\":{\"k\":[");
        let pi: usize = 0;
        while (pi < n.p_props.items.len) : (pi += 1) {
            if (pi > 0) try out.append(allocator, ',');
            try writeJsonEscaped(allocator, out, n.p_props.items[pi].key);
        }
        try out.appendSlice(allocator, "],\"v\":[");
        pi = 0;
        while (pi < n.p_props.items.len) : (pi += 1) {
            if (pi > 0) try out.append(allocator, ',');
            try appendNodeJson(allocator, arena, n.p_props.items[pi].value_node, out);
        }
        try out.appendSlice(allocator, "]}");
    }
    if (n.e_pairs.items.len > 0) {
        try out.appendSlice(allocator, ",\"e\":{\"k\":[");
        let ei: usize = 0;
        while (ei < n.e_pairs.items.len) : (ei += 1) {
            if (ei > 0) try out.append(allocator, ',');
            try appendNodeJson(allocator, arena, n.e_pairs.items[ei].key_node, out);
        }
        try out.appendSlice(allocator, "],\"v\":[");
        ei = 0;
        while (ei < n.e_pairs.items.len) : (ei += 1) {
            if (ei > 0) try out.append(allocator, ',');
            try appendNodeJson(allocator, arena, n.e_pairs.items[ei].value_node, out);
        }
        try out.appendSlice(allocator, "]}");
    }
    try out.append(allocator, '}');
}

pub fn nodeToJsonString(allocator: std.mem.Allocator, arena: *const NodeArena, root_idx: usize, features: u32): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    const hdr = try std.fmt.allocPrint(allocator, "{{\"f\":{d},\"t\":", .{features});
    defer { unsafe { allocator.free(hdr); } }
    try out.appendSlice(allocator, hdr);
    try appendNodeJson(allocator, arena, root_idx, &out);
    try out.append(allocator, '}');
    return try out.toOwnedSlice(allocator);
}
