const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    SerovalNodeType, ObjectFlag, REFERENCES_KEY, GLOBAL_CONTEXT_R,
    constantToString, symbolDescription, errorKindName, typedArrayName,
    bigIntTypedArrayName, temporalKindName, isValidIdentifier, getIdentifier,
    escapeJsString, formatJsNumber, getCrossReferenceHeader,
} from "./constants.cp";
import { SerovalError } from "./errors.cp";
import { ValuePool } from "./value.cp";
import { NO_NODE, NodeArena, nodeToJsonString } from "./node.cp";
import { ParserOptions, ParsedTree, parseSync } from "./parser.cp";

pub struct SerializerOptions {
    pub parser: ParserOptions = ParserOptions{},
    pub cross: bool = false,
    pub scope_id: ([]const u8)? = null,
}

struct DeferredAssign {
    code: []u8,
}

struct VarBinding {
    ref_id: usize,
    name: []u8,
}

pub struct SerializerContext {
    pub allocator: std.mem.Allocator,
    pub tree: *const ParsedTree,
    pub cross: bool = false,
    pub scope_id: ([]const u8)? = null,
    pub bindings: std.ArrayList(VarBinding) = .empty,
    pub deferred: std.ArrayList(DeferredAssign) = .empty,
    pub stack_ids: std.ArrayList(usize) = .empty,
    pub next_var_idx: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, tree: *const ParsedTree, cross: bool, scope_id: ([]const u8)?): SerializerContext {
        return SerializerContext{
            allocator: allocator,
            tree: tree,
            cross: cross,
            scope_id: scope_id,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.bindings.items.len) : (i += 1) unsafe { _.allocator.free(_.bindings.items[i].name); }
        _.bindings.deinit(_.allocator);
        i = 0;
        while (i < _.deferred.items.len) : (i += 1) unsafe { _.allocator.free(_.deferred.items[i].code); }
        _.deferred.deinit(_.allocator);
        _.stack_ids.deinit(_.allocator);
    }

    fn getVarName(*_, ref_id: usize): ![]const u8 {
        let i: usize = 0;
        while (i < _.bindings.items.len) : (i += 1) {
            if (_.bindings.items[i].ref_id == ref_id) return _.bindings.items[i].name;
        }
        let name: []u8 = undefined;
        if (_.cross) {
            if (sid := _.scope_id) {
                const esc = try escapeJsString(_.allocator, sid);
                defer { unsafe { _.allocator.free(esc); } }
                name = try std.fmt.allocPrint(_.allocator, "$R[\"{s}\"][{d}]", .{ esc, ref_id });
            } else {
                name = try std.fmt.allocPrint(_.allocator, "$R[{d}]", .{ref_id});
            }
        } else {
            name = try getIdentifier(_.allocator, _.next_var_idx);
            _.next_var_idx += 1;
        }
        try _.bindings.append(_.allocator, VarBinding{ ref_id: ref_id, name: name });
        return name;
    }

    fn isOnStack(ref_id: usize): bool {
        let i: usize = 0;
        while (i < _.stack_ids.items.len) : (i += 1) {
            if (_.stack_ids.items[i] == ref_id) return true;
        }
        return false;
    }

    fn wrapWithAssign(*_, ref_id: usize?, expr: []u8): ![]u8 {
        if (rid := ref_id) {
            if (_.cross || _.tree.isMarked(rid)) {
                const vname = try _.getVarName(rid);
                const wrapped = try std.fmt.allocPrint(_.allocator, "({s}={s})", .{ vname, expr });
                unsafe { _.allocator.free(expr); }
                return wrapped;
            }
        }
        return expr;
    }

    fn emitPropertyKey(key: []const u8): ![]u8 {
        if (isValidIdentifier(key)) return try unsafe { _.allocator.dupe(u8, key) };
        const esc = try escapeJsString(_.allocator, key);
        defer { unsafe { _.allocator.free(esc); } }
        return try std.fmt.allocPrint(_.allocator, "\"{s}\"", .{esc});
    }

    fn emitPropertyAccess(target: []const u8, key: []const u8): ![]u8 {
        if (isValidIdentifier(key)) {
            return try std.fmt.allocPrint(_.allocator, "{s}.{s}", .{ target, key });
        }
        const esc = try escapeJsString(_.allocator, key);
        defer { unsafe { _.allocator.free(esc); } }
        return try std.fmt.allocPrint(_.allocator, "{s}[\"{s}\"]", .{ target, esc });
    }

    fn scheduleObjectFlag(*_, ref_id: usize, flag: ObjectFlag): !void {
        if (flag == ObjectFlag.None) return;
        const vname = try _.getVarName(ref_id);
        const fn_name = if (flag == ObjectFlag.Frozen)
            "Object.freeze"
        else if (flag == ObjectFlag.Sealed)
            "Object.seal"
        else
            "Object.preventExtensions";
        const stmt = try std.fmt.allocPrint(_.allocator, "{s}({s})", .{ fn_name, vname });
        try _.deferred.append(_.allocator, DeferredAssign{ code: stmt });
    }

    pub fn serializeNode(*_, node_idx: usize): ![]u8 {
        if (node_idx == NO_NODE) return try unsafe { _.allocator.dupe(u8, "") };
        const n = _.tree.arena.get(node_idx);

        if (n.t == SerovalNodeType.Constant) {
            return try unsafe { _.allocator.dupe(u8, constantToString(n.s_const)) };
        }
        if (n.t == SerovalNodeType.Number) {
            return try formatJsNumber(_.allocator, n.s_num);
        }
        if (n.t == SerovalNodeType.String) {
            const esc = try escapeJsString(_.allocator, n.s_str);
            defer { unsafe { _.allocator.free(esc); } }
            return try std.fmt.allocPrint(_.allocator, "\"{s}\"", .{esc});
        }
        if (n.t == SerovalNodeType.BigInt) {
            return try std.fmt.allocPrint(_.allocator, "{s}n", .{n.s_str});
        }
        if (n.t == SerovalNodeType.IndexedValue) {
            const rid = n.i ?? return error.MalformedNode;
            const vname = try _.getVarName(rid);
            return try unsafe { _.allocator.dupe(u8, vname) };
        }
        if (n.t == SerovalNodeType.WKSymbol) {
            const expr = try unsafe { _.allocator.dupe(u8, symbolDescription(n.symbol_tag)) };
            return try _.wrapWithAssign(n.i, expr);
        }
        if (n.t == SerovalNodeType.Reference) {
            const esc = try escapeJsString(_.allocator, n.s_str);
            defer { unsafe { _.allocator.free(esc); } }
            const expr = try std.fmt.allocPrint(_.allocator, "globalThis.{s}.get(\"{s}\")", .{ REFERENCES_KEY, esc });
            return try _.wrapWithAssign(n.i, expr);
        }
        if (n.t == SerovalNodeType.OpaqueReference) {
            const esc = try escapeJsString(_.allocator, n.s_str);
            defer { unsafe { _.allocator.free(esc); } }
            const expr = try std.fmt.allocPrint(_.allocator, "/*opaque:{s}*/void 0", .{esc});
            return try _.wrapWithAssign(n.i, expr);
        }
        if (n.t == SerovalNodeType.Date) {
            const expr = if (n.s_str.len == 0)
                try unsafe { _.allocator.dupe(u8, "new Date(0/0)") }
            else blk: {
                const esc = try escapeJsString(_.allocator, n.s_str);
                defer { unsafe { _.allocator.free(esc); } }
                break :blk try std.fmt.allocPrint(_.allocator, "new Date(\"{s}\")", .{esc});
            };
            return try _.wrapWithAssign(n.i, expr);
        }
        if (n.t == SerovalNodeType.RegExp) {
            const src = if (n.s_str.len == 0) "(?:)" else n.s_str;
            const expr = try std.fmt.allocPrint(_.allocator, "/{s}/{s}", .{ src, n.c_str });
            return try _.wrapWithAssign(n.i, expr);
        }
        if (n.t == SerovalNodeType.ArrayBuffer) {
            const esc = try escapeJsString(_.allocator, n.s_str);
            defer { unsafe { _.allocator.free(esc); } }
            const expr = try std.fmt.allocPrint(_.allocator, "Uint8Array.from(atob(\"{s}\"),c=>c.charCodeAt(0)).buffer", .{esc});
            return try _.wrapWithAssign(n.i, expr);
        }
        if (n.t == SerovalNodeType.TypedArray) {
            const inner = try _.serializeNode(n.f_node);
            defer { unsafe { _.allocator.free(inner); } }
            const expr = try std.fmt.allocPrint(_.allocator, "new {s}({s},{d},{d})", .{
                typedArrayName(n.typed_array_tag), inner, n.b_offset, n.l_length,
            });
            return try _.wrapWithAssign(n.i, expr);
        }
        if (n.t == SerovalNodeType.BigIntTypedArray) {
            const inner = try _.serializeNode(n.f_node);
            defer { unsafe { _.allocator.free(inner); } }
            const expr = try std.fmt.allocPrint(_.allocator, "new {s}({s},{d},{d})", .{
                bigIntTypedArrayName(n.bigint_typed_array_tag), inner, n.b_offset, n.l_length,
            });
            return try _.wrapWithAssign(n.i, expr);
        }
        if (n.t == SerovalNodeType.DataView) {
            const inner = try _.serializeNode(n.f_node);
            defer { unsafe { _.allocator.free(inner); } }
            const expr = try std.fmt.allocPrint(_.allocator, "new DataView({s},{d},{d})", .{
                inner, n.b_offset, n.l_length,
            });
            return try _.wrapWithAssign(n.i, expr);
        }
        if (n.t == SerovalNodeType.Boxed) {
            const inner = try _.serializeNode(n.f_node);
            defer { unsafe { _.allocator.free(inner); } }
            const expr = try std.fmt.allocPrint(_.allocator, "Object({s})", .{inner});
            return try _.wrapWithAssign(n.i, expr);
        }
        if (n.t == SerovalNodeType.Promise) {
            const inner = try _.serializeNode(n.f_node);
            defer { unsafe { _.allocator.free(inner); } }
            const method = if (n.o_flag) "Promise.resolve" else "Promise.reject";
            const expr = try std.fmt.allocPrint(_.allocator, "{s}({s})", .{ method, inner });
            return try _.wrapWithAssign(n.i, expr);
        }
        if (n.t == SerovalNodeType.Custom) {
            const inner = try _.serializeNode(n.f_node);
            defer { unsafe { _.allocator.free(inner); } }
            const esc = try escapeJsString(_.allocator, n.c_str);
            defer { unsafe { _.allocator.free(esc); } }
            const expr = try std.fmt.allocPrint(_.allocator, "/*plugin:{s}*/({s})", .{ esc, inner });
            return try _.wrapWithAssign(n.i, expr);
        }
        if (@intFromEnum(n.t) >= @intFromEnum(SerovalNodeType.TemporalInstant) &&
            @intFromEnum(n.t) <= @intFromEnum(SerovalNodeType.TemporalZonedDateTime)) {
            const tk_idx: u8 = @intFromEnum(n.t) - @intFromEnum(SerovalNodeType.TemporalInstant);
            const tname = temporalKindName(@enumFromInt(tk_idx));
            const esc = try escapeJsString(_.allocator, n.s_str);
            defer { unsafe { _.allocator.free(esc); } }
            const expr = try std.fmt.allocPrint(_.allocator, "Temporal.{s}.from(\"{s}\")", .{ tname, esc });
            return try _.wrapWithAssign(n.i, expr);
        }
        if (n.t == SerovalNodeType.Array) {
            return try _.serializeArray(node_idx);
        }
        if (n.t == SerovalNodeType.Object || n.t == SerovalNodeType.NullConstructor) {
            return try _.serializeObject(node_idx);
        }
        if (n.t == SerovalNodeType.Set) {
            return try _.serializeSet(node_idx);
        }
        if (n.t == SerovalNodeType.Map) {
            return try _.serializeMap(node_idx);
        }
        if (n.t == SerovalNodeType.Error || n.t == SerovalNodeType.AggregateError) {
            return try _.serializeError(node_idx);
        }
        if (n.t == SerovalNodeType.Sequence || n.t == SerovalNodeType.StreamConstructor) {
            return try _.serializeArray(node_idx);
        }
        return error.UnsupportedNode;
    }

    fn serializeArray(*_, node_idx: usize): ![]u8 {
        const n = _.tree.arena.get(node_idx);
        const rid = n.i ?? 0;
        try _.stack_ids.append(_.allocator, rid);
        defer * = _.stack_ids.pop();

        let buf = OwnedBytes.init(_.allocator);
        try buf.appendByte('[');
        let i: usize = 0;
        while (i < n.a_items.items.len) : (i += 1) {
            if (i > 0) try buf.appendByte(',');
            const elem_idx = n.a_items.items[i];
            if (elem_idx == NO_NODE) {
                // Sparse array hole
                if (i + 1 == n.a_items.items.len) try buf.appendByte(',');
                continue;
            }
            const elem_node = _.tree.arena.get(elem_idx);
            if (elem_node.t == SerovalNodeType.IndexedValue) {
                if (eref := elem_node.i) {
                    if (_.isOnStack(eref)) {
                        const target_v = try _.getVarName(rid);
                        const ref_v = try _.getVarName(eref);
                        const patch = try std.fmt.allocPrint(_.allocator, "{s}[{d}]={s}", .{ target_v, i, ref_v });
                        try _.deferred.append(_.allocator, DeferredAssign{ code: patch });
                        continue;
                    }
                }
            }
            const part = try _.serializeNode(elem_idx);
            defer { unsafe { _.allocator.free(part); } }
            try buf.appendSlice(part);
        }
        try buf.appendByte(']');
        try _.scheduleObjectFlag(rid, n.object_flag);
        const raw = try buf.toOwnedSlice();
        return try _.wrapWithAssign(n.i, raw);
    }

    fn serializeObject(*_, node_idx: usize): ![]u8 {
        const n = _.tree.arena.get(node_idx);
        const rid = n.i ?? 0;
        const is_null_proto = n.t == SerovalNodeType.NullConstructor;
        try _.stack_ids.append(_.allocator, rid);
        defer * = _.stack_ids.pop();

        let buf = OwnedBytes.init(_.allocator);
        if (is_null_proto) {
            try buf.appendSlice("Object.assign(Object.create(null),{");
        } else {
            try buf.appendByte('{');
        }

        let emitted: usize = 0;
        let i: usize = 0;
        while (i < n.p_props.items.len) : (i += 1) {
            const p = n.p_props.items[i];
            const val_node = _.tree.arena.get(p.value_node);
            if (val_node.t == SerovalNodeType.IndexedValue) {
                if (vref := val_node.i) {
                    if (_.isOnStack(vref)) {
                        const target_v = try _.getVarName(rid);
                        const ref_v = try _.getVarName(vref);
                        const lhs = try _.emitPropertyAccess(target_v, p.key);
                        defer { unsafe { _.allocator.free(lhs); } }
                        const patch = try std.fmt.allocPrint(_.allocator, "{s}={s}", .{ lhs, ref_v });
                        try _.deferred.append(_.allocator, DeferredAssign{ code: patch });
                        continue;
                    }
                }
            }
            if (emitted > 0) try buf.appendByte(',');
            const kstr = try _.emitPropertyKey(p.key);
            defer { unsafe { _.allocator.free(kstr); } }
            const vstr = try _.serializeNode(p.value_node);
            defer { unsafe { _.allocator.free(vstr); } }
            try buf.appendSlice(kstr);
            try buf.appendByte(':');
            try buf.appendSlice(vstr);
            emitted += 1;
        }
        if (is_null_proto) {
            try buf.appendSlice("})");
        } else {
            try buf.appendByte('}');
        }
        try _.scheduleObjectFlag(rid, n.object_flag);
        const raw = try buf.toOwnedSlice();
        return try _.wrapWithAssign(n.i, raw);
    }

    fn serializeSet(*_, node_idx: usize): ![]u8 {
        const n = _.tree.arena.get(node_idx);
        const rid = n.i ?? 0;
        try _.stack_ids.append(_.allocator, rid);
        defer * = _.stack_ids.pop();

        let buf = OwnedBytes.init(_.allocator);
        try buf.appendSlice("new Set([");
        let emitted: usize = 0;
        let i: usize = 0;
        while (i < n.a_items.items.len) : (i += 1) {
            const elem_idx = n.a_items.items[i];
            const en = _.tree.arena.get(elem_idx);
            if (en.t == SerovalNodeType.IndexedValue) {
                if (eref := en.i) {
                    if (_.isOnStack(eref)) {
                        const tv = try _.getVarName(rid);
                        const rv = try _.getVarName(eref);
                        const patch = try std.fmt.allocPrint(_.allocator, "{s}.add({s})", .{ tv, rv });
                        try _.deferred.append(_.allocator, DeferredAssign{ code: patch });
                        continue;
                    }
                }
            }
            if (emitted > 0) try buf.appendByte(',');
            const part = try _.serializeNode(elem_idx);
            defer { unsafe { _.allocator.free(part); } }
            try buf.appendSlice(part);
            emitted += 1;
        }
        try buf.appendSlice("])");
        const raw = try buf.toOwnedSlice();
        return try _.wrapWithAssign(n.i, raw);
    }

    fn serializeMap(*_, node_idx: usize): ![]u8 {
        const n = _.tree.arena.get(node_idx);
        const rid = n.i ?? 0;
        try _.stack_ids.append(_.allocator, rid);
        defer * = _.stack_ids.pop();

        let buf = OwnedBytes.init(_.allocator);
        try buf.appendSlice("new Map([");
        let emitted: usize = 0;
        let i: usize = 0;
        while (i < n.e_pairs.items.len) : (i += 1) {
            const pair = n.e_pairs.items[i];
            const kn = _.tree.arena.get(pair.key_node);
            const vn = _.tree.arena.get(pair.value_node);
            let cyclic = false;
            if (kn.t == SerovalNodeType.IndexedValue) {
                if (kr := kn.i) { if (_.isOnStack(kr)) cyclic = true; }
            }
            if (vn.t == SerovalNodeType.IndexedValue) {
                if (vr := vn.i) { if (_.isOnStack(vr)) cyclic = true; }
            }
            if (cyclic) {
                const tv = try _.getVarName(rid);
                const ks = try _.serializeNode(pair.key_node);
                defer { unsafe { _.allocator.free(ks); } }
                const vs = try _.serializeNode(pair.value_node);
                defer { unsafe { _.allocator.free(vs); } }
                const patch = try std.fmt.allocPrint(_.allocator, "{s}.set({s},{s})", .{ tv, ks, vs });
                try _.deferred.append(_.allocator, DeferredAssign{ code: patch });
                continue;
            }
            if (emitted > 0) try buf.appendByte(',');
            const ks = try _.serializeNode(pair.key_node);
            defer { unsafe { _.allocator.free(ks); } }
            const vs = try _.serializeNode(pair.value_node);
            defer { unsafe { _.allocator.free(vs); } }
            try buf.appendByte('[');
            try buf.appendSlice(ks);
            try buf.appendByte(',');
            try buf.appendSlice(vs);
            try buf.appendByte(']');
            emitted += 1;
        }
        try buf.appendSlice("])");
        const raw = try buf.toOwnedSlice();
        return try _.wrapWithAssign(n.i, raw);
    }

    fn serializeError(*_, node_idx: usize): ![]u8 {
        const n = _.tree.arena.get(node_idx);
        const rid = n.i ?? 0;
        const esc_msg = try escapeJsString(_.allocator, n.m_str);
        defer { unsafe { _.allocator.free(esc_msg); } }
        let expr: []u8 = undefined;
        if (n.t == SerovalNodeType.AggregateError) {
            let errs_buf = OwnedBytes.init(_.allocator);
            try errs_buf.appendByte('[');
            let i: usize = 0;
            while (i < n.a_items.items.len) : (i += 1) {
                if (i > 0) try errs_buf.appendByte(',');
                const part = try _.serializeNode(n.a_items.items[i]);
                defer { unsafe { _.allocator.free(part); } }
                try errs_buf.appendSlice(part);
            }
            try errs_buf.appendByte(']');
            expr = try std.fmt.allocPrint(_.allocator, "new AggregateError({s},\"{s}\")", .{ errs_buf.items, esc_msg });
        } else {
            expr = try std.fmt.allocPrint(_.allocator, "new {s}(\"{s}\")", .{ errorKindName(n.error_kind), esc_msg });
        }

        if (n.p_props.items.len > 0) {
            const tv = try _.getVarName(rid);
            let i: usize = 0;
            while (i < n.p_props.items.len) : (i += 1) {
                const p = n.p_props.items[i];
                const lhs = try _.emitPropertyAccess(tv, p.key);
                defer { unsafe { _.allocator.free(lhs); } }
                const vs = try _.serializeNode(p.value_node);
                defer { unsafe { _.allocator.free(vs); } }
                const patch = try std.fmt.allocPrint(_.allocator, "{s}={s}", .{ lhs, vs });
                try _.deferred.append(_.allocator, DeferredAssign{ code: patch });
            }
            const assigned = try std.fmt.allocPrint(_.allocator, "({s}={s})", .{ tv, expr });
            unsafe { _.allocator.free(expr); }
            return assigned;
        }
        return try _.wrapWithAssign(n.i, expr);
    }

    pub fn emitProgram(*_): ![]u8 {
        const body = try _.serializeNode(_.tree.root);
        defer { unsafe { _.allocator.free(body); } }

        if (_.cross) {
            if (_.deferred.items.len == 0) return try unsafe { _.allocator.dupe(u8, body) };
            let out: std.ArrayList(u8) = .empty;
            errdefer out.deinit(_.allocator);
            try out.appendSlice(_.allocator, "((");
            try out.appendSlice(_.allocator, body);
            let i: usize = 0;
            while (i < _.deferred.items.len) : (i += 1) {
                try out.append(_.allocator, ',');
                try out.appendSlice(_.allocator, _.deferred.items[i].code);
            }
            try out.appendSlice(_.allocator, "))");
            return try out.toOwnedSlice(_.allocator);
        }

        if (_.bindings.items.len == 0 && _.deferred.items.len == 0) {
            return try unsafe { _.allocator.dupe(u8, body) };
        }

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(_.allocator);
        try out.appendSlice(_.allocator, "((");
        let i: usize = 0;
        while (i < _.bindings.items.len) : (i += 1) {
            if (i > 0) try out.append(_.allocator, ',');
            try out.appendSlice(_.allocator, _.bindings.items[i].name);
        }
        try out.appendSlice(_.allocator, ")=>{");
        if (_.deferred.items.len > 0) {
            try out.appendSlice(_.allocator, "const _r=");
            try out.appendSlice(_.allocator, body);
            try out.append(_.allocator, ';');
            i = 0;
            while (i < _.deferred.items.len) : (i += 1) {
                try out.appendSlice(_.allocator, _.deferred.items[i].code);
                try out.append(_.allocator, ';');
            }
            try out.appendSlice(_.allocator, "return _r})()");
        } else {
            try out.appendSlice(_.allocator, "return ");
            try out.appendSlice(_.allocator, body);
            try out.appendSlice(_.allocator, "})()");
        }
        return try out.toOwnedSlice(_.allocator);
    }
}

pub fn serialize(allocator: std.mem.Allocator, pool: *const ValuePool, root_id: usize, options: ParserOptions): ![]u8 {
    let tree = try parseSync(allocator, pool, root_id, options);
    defer tree.deinit(allocator);
    let ctx = SerializerContext.init(allocator, &tree, false, null);
    defer ctx.deinit();
    return try ctx.emitProgram();
}

pub fn crossSerialize(allocator: std.mem.Allocator, pool: *const ValuePool, root_id: usize, options: ParserOptions): ![]u8 {
    let tree = try parseSync(allocator, pool, root_id, options);
    defer tree.deinit(allocator);
    let ctx = SerializerContext.init(allocator, &tree, true, options.scope_id);
    defer ctx.deinit();
    return try ctx.emitProgram();
}

pub fn toJSON(allocator: std.mem.Allocator, pool: *const ValuePool, root_id: usize, options: ParserOptions): ![]u8 {
    let tree = try parseSync(allocator, pool, root_id, options);
    defer tree.deinit(allocator);
    return try nodeToJsonString(allocator, &tree.arena, tree.root, tree.features);
}
