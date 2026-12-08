const std = @import("std");
import { isSpace, isDigit, hexVal } from "cap:ascii";
import {
    SerovalConstant, SerovalNodeType, ObjectFlag, WellKnownSymbol,
    ErrorKind, TypedArrayTag, BigIntTypedArrayTag,
    constantFromTag, symbolFromTag, errorKindFromTag,
    typedArrayFromTag, bigIntTypedArrayFromTag,
} from "./constants.cp";
import { SerovalError } from "./errors.cp";
import { ValuePool } from "./value.cp";
import { NO_NODE, NodeProp, NodeMapPair, SerovalNode, NodeArena } from "./node.cp";
import { ParsedTree } from "./parser.cp";
import { DeserializerOptions, fromParsedTree } from "./deserializer.cp";

struct JsonCursor {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len && isSpace(_.src[_.pos])) : (_.pos += 1) {}
    }

    fn peek(): u8? {
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    fn consume(*_, ch: u8): !void {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != ch) return error.MalformedNode;
        _.pos += 1;
    }

    fn parseStringAlloc(*_, allocator: std.mem.Allocator): ![]u8 {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') return error.MalformedNode;
        _.pos += 1;
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') return try buf.toOwnedSlice(allocator);
            if (c == '\\') {
                if (_.pos >= _.src.len) return error.MalformedNode;
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"') try buf.append(allocator, '"')
                else if (esc == '\\') try buf.append(allocator, '\\')
                else if (esc == '/') try buf.append(allocator, '/')
                else if (esc == 'n') try buf.append(allocator, '\n')
                else if (esc == 'r') try buf.append(allocator, '\r')
                else if (esc == 't') try buf.append(allocator, '\t')
                else if (esc == 'b') try buf.append(allocator, 0x08)
                else if (esc == 'f') try buf.append(allocator, 0x0C)
                else if (esc == 'u') {
                    if (_.pos + 4 > _.src.len) return error.MalformedNode;
                    const h0 = hexVal(_.src[_.pos]) ?? return error.MalformedNode;
                    const h1 = hexVal(_.src[_.pos + 1]) ?? return error.MalformedNode;
                    const h2 = hexVal(_.src[_.pos + 2]) ?? return error.MalformedNode;
                    const h3 = hexVal(_.src[_.pos + 3]) ?? return error.MalformedNode;
                    _.pos += 4;
                    const cp: u16 = (@as(u16, h0) << 12) | (@as(u16, h1) << 8) | (@as(u16, h2) << 4) | @as(u16, h3);
                    if (cp < 0x80) {
                        try buf.append(allocator, @intCast(cp));
                    } else if (cp < 0x800) {
                        try buf.append(allocator, @intCast(0xC0 | (cp >> 6)));
                        try buf.append(allocator, @intCast(0x80 | (cp & 0x3F)));
                    } else {
                        try buf.append(allocator, @intCast(0xE0 | (cp >> 12)));
                        try buf.append(allocator, @intCast(0x80 | ((cp >> 6) & 0x3F)));
                        try buf.append(allocator, @intCast(0x80 | (cp & 0x3F)));
                    }
                } else return error.MalformedNode;
            } else {
                try buf.append(allocator, c);
            }
        }
        return error.MalformedNode;
    }

    fn parseNumber(*_): !f64 {
        _.skipWs();
        const start = _.pos;
        if (_.pos < _.src.len && (_.src[_.pos] == '-' || _.src[_.pos] == '+')) _.pos += 1;
        while (_.pos < _.src.len && (isDigit(_.src[_.pos]) || _.src[_.pos] == '.' ||
            _.src[_.pos] == 'e' || _.src[_.pos] == 'E' || _.src[_.pos] == '+' || _.src[_.pos] == '-')) : (_.pos += 1) {}
        if (_.pos == start) return error.MalformedNode;
        return std.fmt.parseFloat(f64, _.src[start.._.pos]) catch return error.MalformedNode;
    }

    fn parseUsize(*_): !usize {
        _.skipWs();
        const start = _.pos;
        while (_.pos < _.src.len && isDigit(_.src[_.pos])) : (_.pos += 1) {}
        if (_.pos == start) return error.MalformedNode;
        return std.fmt.parseInt(usize, _.src[start.._.pos], 10) catch return error.MalformedNode;
    }

    fn skipValue(*_): !void {
        _.skipWs();
        const ch = _.peek() ?? return error.MalformedNode;
        if (ch == '"') {
            _.pos += 1;
            while (_.pos < _.src.len) {
                const c = _.src[_.pos];
                _.pos += 1;
                if (c == '\\') { _.pos += 1; continue; }
                if (c == '"') return;
            }
            return error.MalformedNode;
        } else if (ch == '{') {
            _.pos += 1;
            _.skipWs();
            if (_.peek() == '}') { _.pos += 1; return; }
            while (true) {
                try _.skipValue();
                try _.consume(':');
                try _.skipValue();
                _.skipWs();
                if (_.peek() == ',') { _.pos += 1; continue; }
                try _.consume('}');
                return;
            }
        } else if (ch == '[') {
            _.pos += 1;
            _.skipWs();
            if (_.peek() == ']') { _.pos += 1; return; }
            while (true) {
                try _.skipValue();
                _.skipWs();
                if (_.peek() == ',') { _.pos += 1; continue; }
                try _.consume(']');
                return;
            }
        } else {
            while (_.pos < _.src.len && !isSpace(_.src[_.pos]) &&
                _.src[_.pos] != ',' && _.src[_.pos] != '}' && _.src[_.pos] != ']') : (_.pos += 1) {}
        }
    }
}

fn nodeTypeFromByte(b: u8): !SerovalNodeType {
    if (b > 44) return error.MalformedNode;
    return @enumFromInt(b);
}

fn parseObjectFlagByte(b: u8): !ObjectFlag {
    if (b == 0) return ObjectFlag.None;
    if (b == 1) return ObjectFlag.NonExtensible;
    if (b == 2) return ObjectFlag.Sealed;
    if (b == 3) return ObjectFlag.Frozen;
    return error.MalformedNode;
}

fn parseNodeFromCursor(allocator: std.mem.Allocator, cur: *JsonCursor, arena: *NodeArena, depth: usize): !usize {
    if (depth > 1000) return error.DepthLimit;
    cur.skipWs();
    if (cur.pos + 4 <= cur.src.len && std.mem.eql(u8, cur.src[cur.pos .. cur.pos + 4], "null")) {
        cur.pos += 4;
        return NO_NODE;
    }
    try cur.consume('{');

    let has_t = false;
    let node = SerovalNode{ t: SerovalNodeType.Constant };
    errdefer node.deinit(allocator);
    let raw_s_num: f64? = null;
    let raw_c_num: usize? = null;
    let raw_o_num: usize? = null;

    cur.skipWs();
    if (cur.peek() != '}') {
        while (true) {
            const key = try cur.parseStringAlloc(allocator);
            defer allocator.free(key);
            try cur.consume(':');
            cur.skipWs();

            if (std.mem.eql(u8, key, "t")) {
                const tv = try cur.parseUsize();
                if (tv > 255) return error.MalformedNode;
                node.t = try nodeTypeFromByte(@intCast(tv));
                has_t = true;
            } else if (std.mem.eql(u8, key, "i")) {
                node.i = try cur.parseUsize();
            } else if (std.mem.eql(u8, key, "s")) {
                if (cur.peek() == '"') {
                    const s = try cur.parseStringAlloc(allocator);
                    if (node.owned_s && node.s_str.len > 0) allocator.free(node.s_str);
                    node.s_str = s;
                    node.owned_s = s.len > 0;
                } else {
                    raw_s_num = try cur.parseNumber();
                }
            } else if (std.mem.eql(u8, key, "c")) {
                if (cur.peek() == '"') {
                    const s = try cur.parseStringAlloc(allocator);
                    if (node.owned_c && node.c_str.len > 0) allocator.free(node.c_str);
                    node.c_str = s;
                    node.owned_c = s.len > 0;
                } else {
                    raw_c_num = try cur.parseUsize();
                }
            } else if (std.mem.eql(u8, key, "m")) {
                const s = try cur.parseStringAlloc(allocator);
                if (node.owned_m && node.m_str.len > 0) allocator.free(node.m_str);
                node.m_str = s;
                node.owned_m = s.len > 0;
            } else if (std.mem.eql(u8, key, "b")) {
                node.b_offset = try cur.parseUsize();
            } else if (std.mem.eql(u8, key, "l")) {
                node.l_length = try cur.parseUsize();
            } else if (std.mem.eql(u8, key, "o")) {
                raw_o_num = try cur.parseUsize();
            } else if (std.mem.eql(u8, key, "f")) {
                node.f_node = try parseNodeFromCursor(allocator, cur, arena, depth + 1);
            } else if (std.mem.eql(u8, key, "a")) {
                try cur.consume('[');
                cur.skipWs();
                if (cur.peek() != ']') {
                    while (true) {
                        const child = try parseNodeFromCursor(allocator, cur, arena, depth + 1);
                        try node.a_items.append(allocator, child);
                        cur.skipWs();
                        if (cur.peek() == ',') { cur.pos += 1; continue; }
                        break;
                    }
                }
                try cur.consume(']');
            } else if (std.mem.eql(u8, key, "p")) {
                try cur.consume('{');
                let keys_list: std.ArrayList([]u8) = .empty;
                defer {
                    let ki: usize = 0;
                    while (ki < keys_list.items.len) : (ki += 1) allocator.free(keys_list.items[ki]);
                    keys_list.deinit(allocator);
                }
                let vals_list: std.ArrayList(usize) = .empty;
                defer vals_list.deinit(allocator);
                cur.skipWs();
                if (cur.peek() != '}') {
                    while (true) {
                        const pk = try cur.parseStringAlloc(allocator);
                        defer allocator.free(pk);
                        try cur.consume(':');
                        if (std.mem.eql(u8, pk, "k")) {
                            try cur.consume('[');
                            cur.skipWs();
                            if (cur.peek() != ']') {
                                while (true) {
                                    try keys_list.append(allocator, try cur.parseStringAlloc(allocator));
                                    cur.skipWs();
                                    if (cur.peek() == ',') { cur.pos += 1; continue; }
                                    break;
                                }
                            }
                            try cur.consume(']');
                        } else if (std.mem.eql(u8, pk, "v")) {
                            try cur.consume('[');
                            cur.skipWs();
                            if (cur.peek() != ']') {
                                while (true) {
                                    try vals_list.append(allocator, try parseNodeFromCursor(allocator, cur, arena, depth + 1));
                                    cur.skipWs();
                                    if (cur.peek() == ',') { cur.pos += 1; continue; }
                                    break;
                                }
                            }
                            try cur.consume(']');
                        } else {
                            try cur.skipValue();
                        }
                        cur.skipWs();
                        if (cur.peek() == ',') { cur.pos += 1; continue; }
                        break;
                    }
                }
                try cur.consume('}');
                if (keys_list.items.len != vals_list.items.len) return error.MalformedNode;
                let pi: usize = 0;
                while (pi < keys_list.items.len) : (pi += 1) {
                    try node.p_props.append(allocator, NodeProp{
                        key: try allocator.dupe(u8, keys_list.items[pi]),
                        value_node: vals_list.items[pi],
                    });
                }
            } else if (std.mem.eql(u8, key, "e")) {
                try cur.consume('{');
                let k_nodes: std.ArrayList(usize) = .empty;
                defer k_nodes.deinit(allocator);
                let v_nodes: std.ArrayList(usize) = .empty;
                defer v_nodes.deinit(allocator);
                cur.skipWs();
                if (cur.peek() != '}') {
                    while (true) {
                        const ek = try cur.parseStringAlloc(allocator);
                        defer allocator.free(ek);
                        try cur.consume(':');
                        if (std.mem.eql(u8, ek, "k")) {
                            try cur.consume('[');
                            cur.skipWs();
                            if (cur.peek() != ']') {
                                while (true) {
                                    try k_nodes.append(allocator, try parseNodeFromCursor(allocator, cur, arena, depth + 1));
                                    cur.skipWs();
                                    if (cur.peek() == ',') { cur.pos += 1; continue; }
                                    break;
                                }
                            }
                            try cur.consume(']');
                        } else if (std.mem.eql(u8, ek, "v")) {
                            try cur.consume('[');
                            cur.skipWs();
                            if (cur.peek() != ']') {
                                while (true) {
                                    try v_nodes.append(allocator, try parseNodeFromCursor(allocator, cur, arena, depth + 1));
                                    cur.skipWs();
                                    if (cur.peek() == ',') { cur.pos += 1; continue; }
                                    break;
                                }
                            }
                            try cur.consume(']');
                        } else {
                            try cur.skipValue();
                        }
                        cur.skipWs();
                        if (cur.peek() == ',') { cur.pos += 1; continue; }
                        break;
                    }
                }
                try cur.consume('}');
                if (k_nodes.items.len != v_nodes.items.len) return error.MalformedNode;
                let ei: usize = 0;
                while (ei < k_nodes.items.len) : (ei += 1) {
                    try node.e_pairs.append(allocator, NodeMapPair{
                        key_node: k_nodes.items[ei],
                        value_node: v_nodes.items[ei],
                    });
                }
            } else {
                try cur.skipValue();
            }

            cur.skipWs();
            if (cur.peek() == ',') { cur.pos += 1; continue; }
            break;
        }
    }
    try cur.consume('}');
    if (!has_t) return error.MalformedNode;

    // Resolve typed numeric fields based on node.t
    if (sn := raw_s_num) {
        if (node.t == SerovalNodeType.Number) {
            node.s_num = sn;
        } else if (node.t == SerovalNodeType.Constant) {
            const ct: u8 = @intFromFloat(sn);
            node.s_const = constantFromTag(ct) ?? return error.MalformedNode;
        } else if (node.t == SerovalNodeType.WKSymbol) {
            const st: u8 = @intFromFloat(sn);
            node.symbol_tag = symbolFromTag(st) ?? return error.MalformedNode;
        } else if (node.t == SerovalNodeType.Error || node.t == SerovalNodeType.AggregateError) {
            const kt: u8 = @intFromFloat(sn);
            node.error_kind = errorKindFromTag(kt) ?? return error.MalformedNode;
        }
    }
    if (cn := raw_c_num) {
        if (node.t == SerovalNodeType.TypedArray) {
            node.typed_array_tag = typedArrayFromTag(@intCast(cn)) ?? return error.UnknownTypedArray;
        } else if (node.t == SerovalNodeType.BigIntTypedArray) {
            node.bigint_typed_array_tag = bigIntTypedArrayFromTag(@intCast(cn)) ?? return error.UnknownTypedArray;
        }
    }
    if (on := raw_o_num) {
        if (node.t == SerovalNodeType.Promise || node.t == SerovalNodeType.StreamConstructor) {
            node.o_flag = on != 0;
        } else {
            node.object_flag = try parseObjectFlagByte(@intCast(on));
        }
    }

    if (node.t == SerovalNodeType.Error || node.t == SerovalNodeType.AggregateError) {
        // In JSON format, 'c' holds error name string, swap into s_str
        if (node.owned_s && node.s_str.len > 0) allocator.free(node.s_str);
        node.s_str = node.c_str;
        node.owned_s = node.owned_c;
        node.c_str = "";
        node.owned_c = false;
    }

    return try arena.push(allocator, node);
}

pub fn parseJsonTree(allocator: std.mem.Allocator, json_str: []const u8): !ParsedTree {
    let cur = JsonCursor{ src: json_str, pos: 0 };
    try cur.consume('{');
    let tree = ParsedTree{};
    errdefer tree.deinit(allocator);

    cur.skipWs();
    if (cur.peek() != '}') {
        while (true) {
            const key = try cur.parseStringAlloc(allocator);
            defer allocator.free(key);
            try cur.consume(':');
            if (std.mem.eql(u8, key, "f")) {
                tree.features = @intCast(try cur.parseUsize());
            } else if (std.mem.eql(u8, key, "t")) {
                tree.root = try parseNodeFromCursor(allocator, &cur, &tree.arena, 0);
            } else {
                try cur.skipValue();
            }
            cur.skipWs();
            if (cur.peek() == ',') { cur.pos += 1; continue; }
            break;
        }
    }
    try cur.consume('}');
    if (tree.root == NO_NODE) return error.MalformedNode;
    return tree;
}

pub fn fromJSON(
    allocator: std.mem.Allocator,
    json_str: []const u8,
    out_pool: *ValuePool,
    options: DeserializerOptions,
): !usize {
    let tree = try parseJsonTree(allocator, json_str);
    defer tree.deinit(allocator);
    return try fromParsedTree(allocator, &tree, out_pool, options);
}
