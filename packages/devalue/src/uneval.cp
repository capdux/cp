// devalue/src/uneval.cp — `uneval` turning a Value graph into executable JavaScript source
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Value, isPrimitive, getTypeTag, isNegativeZero } from "./value.cp";
import { DevalueErr, getName, stringifySparseArray, stringifyString, safeKey, safeProp, decimalDigits } from "./utils.cp";
import { formatJsNumber } from "./stringify.cp";

pub fn unevalPrimitive(allocator: std.mem.Allocator, val: *const Value) -> ![]u8 {
    switch (val.*) {
        .Undefined => return try unsafe { allocator.dupe(u8, "void 0") },
        .Null => return try unsafe { allocator.dupe(u8, "null") },
        .Bool => |b| return try unsafe { allocator.dupe(u8, if (b) "true" else "false") },
        .String => |s| return try stringifyString(allocator, s),
        .BigInt => |digits| return try std.fmt.allocPrint(allocator, "{s}n", .{digits}),
        .Number => |n| {
            if (std.math.isNan(n)) return try unsafe { allocator.dupe(u8, "NaN") };
            if (std.math.isPositiveInf(n)) return try unsafe { allocator.dupe(u8, "Infinity") };
            if (std.math.isNegativeInf(n)) return try unsafe { allocator.dupe(u8, "-Infinity") };
            if (isNegativeZero(n)) return try unsafe { allocator.dupe(u8, "-0") };
            const raw = try formatJsNumber(allocator, n);
            if (std.mem.startsWith(u8, raw, "0.")) {
                defer { unsafe { allocator.free(raw); } }
                return try unsafe { allocator.dupe(u8, raw[1..]) };
            }
            if (std.mem.startsWith(u8, raw, "-0.")) {
                defer { unsafe { allocator.free(raw); } }
                return try std.fmt.allocPrint(allocator, "-.{s}", .{raw[3..]});
            }
            return raw;
        },
        else => return try unsafe { allocator.dupe(u8, "void 0") },
    }
}

fn formatFloatElem(allocator: std.mem.Allocator, fv: f64) -> ![]u8 {
    return if (isNegativeZero(fv)) try unsafe { allocator.dupe(u8, "-0") } else try formatJsNumber(allocator, fv);
}

fn stringifyTypedArrayElements(allocator: std.mem.Allocator, tag: []const u8, bytes: []const u8) -> ![]u8 {
    let out = OwnedBytes.init(allocator);

    if (std.mem.eql(u8, tag, "Int16Array") || std.mem.eql(u8, tag, "Uint16Array")) {
        const isSigned = std.mem.eql(u8, tag, "Int16Array");
        let i: usize = 0;
        while ((i + 1) < bytes.len) : (i += 2) {
            if (i > 0) try out.appendByte(',');
            const raw = std.mem.readInt(u16, bytes[i..][0..2], .little);
            const part = if (isSigned) try std.fmt.allocPrint(allocator, "{d}", .{@as(i16, @bitCast(raw))}) else try std.fmt.allocPrint(allocator, "{d}", .{raw});
            defer { unsafe { allocator.free(part); } }
            try out.appendSlice(part);
        }
        return try out.toOwnedSlice();
    }

    if (std.mem.eql(u8, tag, "Int32Array") || std.mem.eql(u8, tag, "Uint32Array") || std.mem.eql(u8, tag, "Float32Array")) {
        let i: usize = 0;
        while ((i + 3) < bytes.len) : (i += 4) {
            if (i > 0) try out.appendByte(',');
            const raw = std.mem.readInt(u32, bytes[i..][0..4], .little);
            const part = if (std.mem.eql(u8, tag, "Int32Array"))
                try std.fmt.allocPrint(allocator, "{d}", .{@as(i32, @bitCast(raw))})
            else if (std.mem.eql(u8, tag, "Uint32Array"))
                try std.fmt.allocPrint(allocator, "{d}", .{raw})
            else
                try formatFloatElem(allocator, @as(f64, @as(f32, @bitCast(raw))));
            defer { unsafe { allocator.free(part); } }
            try out.appendSlice(part);
        }
        return try out.toOwnedSlice();
    }

    if (std.mem.eql(u8, tag, "Float64Array") || std.mem.eql(u8, tag, "BigInt64Array") || std.mem.eql(u8, tag, "BigUint64Array")) {
        let i: usize = 0;
        while ((i + 7) < bytes.len) : (i += 8) {
            if (i > 0) try out.appendByte(',');
            const raw = std.mem.readInt(u64, bytes[i..][0..8], .little);
            const part = if (std.mem.eql(u8, tag, "BigInt64Array"))
                try std.fmt.allocPrint(allocator, "{d}n", .{@as(i64, @bitCast(raw))})
            else if (std.mem.eql(u8, tag, "BigUint64Array"))
                try std.fmt.allocPrint(allocator, "{d}n", .{raw})
            else
                try formatFloatElem(allocator, @as(f64, @bitCast(raw)));
            defer { unsafe { allocator.free(part); } }
            try out.appendSlice(part);
        }
        return try out.toOwnedSlice();
    }

    const isInt8 = std.mem.eql(u8, tag, "Int8Array");
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        if (i > 0) try out.appendByte(',');
        const part = if (isInt8) try std.fmt.allocPrint(allocator, "{d}", .{@as(i8, @bitCast(bytes[i]))}) else try std.fmt.allocPrint(allocator, "{d}", .{bytes[i]});
        defer { unsafe { allocator.free(part); } }
        try out.appendSlice(part);
    }
    return try out.toOwnedSlice();
}

struct UnevalContext {
    allocator: std.mem.Allocator,
    seen: std.AutoHashMap(usize, void),
    names: std.AutoHashMap(usize, []u8),
    nameOrder: std.ArrayList(usize),
    reserved: std.StringHashMap(void),
    statements: std.ArrayList([]u8),
    nameIndex: usize,

    pub static fn init(allocator: std.mem.Allocator): UnevalContext {
        return UnevalContext{
            .allocator = allocator,
            .seen = std.AutoHashMap(usize, void).init(allocator),
            .names = std.AutoHashMap(usize, []u8).init(allocator),
            .nameOrder = std.ArrayList(usize).empty,
            .reserved = std.StringHashMap(void).init(allocator),
            .statements = std.ArrayList([]u8).empty,
            .nameIndex = 0,
        };
    }

    pub fn deinit(*_) {
        _.seen.deinit();
        let it = _.names.iterator();
        while (entry := it.next()) { if (entry.value_ptr.*.len > 0) unsafe { _.allocator.free(entry.value_ptr.*); } }
        _.names.deinit();
        _.nameOrder.deinit(_.allocator);
        _.reserved.deinit();
        for (stmt of _.statements.items) unsafe { _.allocator.free(stmt); }
        _.statements.deinit(_.allocator);
    }

    fn nextName(*_) -> ![]u8 {
        while (true) {
            const candidate = try getName(_.allocator, _.nameIndex);
            _.nameIndex += 1;
            if (!_.reserved.contains(candidate)) return candidate;
            unsafe { _.allocator.free(candidate); }
        }
    }

    fn pushStmt(*_, stmt: []u8) -> DevalueErr!void {
        _.statements.append(_.allocator, stmt) catch return DevalueErr.OutOfMemory;
    }

    fn walk(*_, thing: *Value) -> DevalueErr!void {
        if (isPrimitive(thing)) {
            switch (thing.*) { .Symbol => return DevalueErr.CannotStringifySymbol, else => return }
        }
        const ptrId: usize = unsafe { @intFromPtr(thing) };
        if (_.seen.contains(ptrId)) {
            if (!_.names.contains(ptrId)) {
                _.names.put(ptrId, "") catch return DevalueErr.OutOfMemory;
                _.nameOrder.append(_.allocator, ptrId) catch return DevalueErr.OutOfMemory;
            }
            return;
        }
        _.seen.put(ptrId, {}) catch return DevalueErr.OutOfMemory;

        switch (thing.*) {
            .Function => return DevalueErr.CannotStringifyFunction,
            .Promise => return DevalueErr.CannotStringifyPromise,
            .NonPojo => return DevalueErr.CannotStringifyNonPojo,
            .SymbolKeyedObject => return DevalueErr.CannotStringifySymbolKeys,
            .Boxed => |b| { if (b.kind == .BigInt || b.kind == .String) try _.walk(b.inner); },
            .Date, .RegExp, .Url, .UrlSearchParams, .ArrayBuffer, .Temporal => {},
            .Array => |a| { for (entry of a.entries.items) try _.walk(entry.value); },
            .Set => |s| { for (item of s.items.items) try _.walk(item); },
            .Map => |m| { for (entry of m.entries.items) { try _.walk(entry.key); try _.walk(entry.value); } },
            .TypedArray => |ta| try _.walk(ta.buffer),
            .DataView => |dv| try _.walk(dv.buffer),
            .Object => |o| {
                for (prop of o.props.items) {
                    if (std.mem.eql(u8, prop.key, "__proto__")) return DevalueErr.CannotStringifyProtoKey;
                    try _.walk(prop.value);
                }
            },
            .Custom => |c| try _.walk(c.payload),
            else => {},
        }
    }

    fn emit(*_, thing: *Value) -> DevalueErr![]u8 {
        const ptrId: usize = unsafe { @intFromPtr(thing) };
        if (name := _.names.get(ptrId)) {
            if (!_.seen.contains(ptrId)) {
                if (isPrimitive(thing)) {
                    _.seen.put(ptrId, {}) catch return DevalueErr.OutOfMemory;
                    const lit = unevalPrimitive(_.allocator, thing) catch return DevalueErr.OutOfMemory;
                    defer { unsafe { _.allocator.free(lit); } }
                    try _.pushStmt(std.fmt.allocPrint(_.allocator, "let {s}={s}", .{ name, lit }) catch return DevalueErr.OutOfMemory);
                    return unsafe { _.allocator.dupe(u8, name) } catch return DevalueErr.OutOfMemory;
                }
                switch (thing.*) {
                    .Object => |o| {
                        _.seen.put(ptrId, {}) catch return DevalueErr.OutOfMemory;
                        try _.pushStmt(std.fmt.allocPrint(_.allocator, "let {s}={s}", .{ name, if (o.nullProto) "Object.create(null)" else "{}" }) catch return DevalueErr.OutOfMemory);
                        for (prop of o.props.items) {
                            const propAcc = safeProp(_.allocator, prop.key) catch return DevalueErr.OutOfMemory;
                            defer { unsafe { _.allocator.free(propAcc); } }
                            const valExpr = try _.emit(prop.value);
                            defer { unsafe { _.allocator.free(valExpr); } }
                            try _.pushStmt(std.fmt.allocPrint(_.allocator, "{s}{s}={s}", .{ name, propAcc, valExpr }) catch return DevalueErr.OutOfMemory);
                        }
                    },
                    .Array => |a| {
                        _.seen.put(ptrId, {}) catch return DevalueErr.OutOfMemory;
                        const pop: u64 = @as(u64, @intCast(a.entries.items.len));
                        const arrInit = if (a.length > (32 + 2 * pop))
                            stringifySparseArray(_.allocator, a.length) catch return DevalueErr.OutOfMemory
                        else
                            std.fmt.allocPrint(_.allocator, "Array({d})", .{a.length}) catch return DevalueErr.OutOfMemory;
                        defer { unsafe { _.allocator.free(arrInit); } }
                        try _.pushStmt(std.fmt.allocPrint(_.allocator, "let {s}={s}", .{ name, arrInit }) catch return DevalueErr.OutOfMemory);
                        for (entry of a.entries.items) {
                            const valExpr = try _.emit(entry.value);
                            defer { unsafe { _.allocator.free(valExpr); } }
                            try _.pushStmt(std.fmt.allocPrint(_.allocator, "{s}[{d}]={s}", .{ name, entry.index, valExpr }) catch return DevalueErr.OutOfMemory);
                        }
                    },
                    .Set => |s| {
                        _.seen.put(ptrId, {}) catch return DevalueErr.OutOfMemory;
                        try _.pushStmt(std.fmt.allocPrint(_.allocator, "let {s}=new Set", .{name}) catch return DevalueErr.OutOfMemory);
                        for (item of s.items.items) {
                            const valExpr = try _.emit(item);
                            defer { unsafe { _.allocator.free(valExpr); } }
                            try _.pushStmt(std.fmt.allocPrint(_.allocator, "{s}.add({s})", .{ name, valExpr }) catch return DevalueErr.OutOfMemory);
                        }
                    },
                    .Map => |m| {
                        _.seen.put(ptrId, {}) catch return DevalueErr.OutOfMemory;
                        try _.pushStmt(std.fmt.allocPrint(_.allocator, "let {s}=new Map", .{name}) catch return DevalueErr.OutOfMemory);
                        for (entry of m.entries.items) {
                            const kExpr = try _.emit(entry.key);
                            defer { unsafe { _.allocator.free(kExpr); } }
                            const vExpr = try _.emit(entry.value);
                            defer { unsafe { _.allocator.free(vExpr); } }
                            try _.pushStmt(std.fmt.allocPrint(_.allocator, "{s}.set({s},{s})", .{ name, kExpr, vExpr }) catch return DevalueErr.OutOfMemory);
                        }
                    },
                    else => {
                        const expr = try _.actuallyEmit(thing);
                        defer { unsafe { _.allocator.free(expr); } }
                        if (!_.seen.contains(ptrId)) {
                            try _.pushStmt(std.fmt.allocPrint(_.allocator, "let {s}={s}", .{ name, expr }) catch return DevalueErr.OutOfMemory);
                        }
                        _.seen.put(ptrId, {}) catch return DevalueErr.OutOfMemory;
                    },
                }
            }
            return unsafe { _.allocator.dupe(u8, name) } catch return DevalueErr.OutOfMemory;
        }
        if (isPrimitive(thing)) return unevalPrimitive(_.allocator, thing) catch return DevalueErr.OutOfMemory;
        return try _.actuallyEmit(thing);
    }

    fn actuallyEmit(*_, thing: *Value) -> DevalueErr![]u8 {
        switch (thing.*) {
            .Boxed => |b| {
                const innerExpr = try _.emit(b.inner);
                defer { unsafe { _.allocator.free(innerExpr); } }
                return std.fmt.allocPrint(_.allocator, "Object({s})", .{innerExpr}) catch return DevalueErr.OutOfMemory;
            },
            .RegExp => |r| {
                const qSrc = stringifyString(_.allocator, r.source) catch return DevalueErr.OutOfMemory;
                defer { unsafe { _.allocator.free(qSrc); } }
                if (r.flags.len > 0) return std.fmt.allocPrint(_.allocator, "new RegExp({s},\"{s}\")", .{ qSrc, r.flags }) catch return DevalueErr.OutOfMemory;
                return std.fmt.allocPrint(_.allocator, "new RegExp({s})", .{qSrc}) catch return DevalueErr.OutOfMemory;
            },
            .Date => |d| {
                if (!d.valid) return unsafe { _.allocator.dupe(u8, "new Date(NaN)") } catch return DevalueErr.OutOfMemory;
                return std.fmt.allocPrint(_.allocator, "new Date({d})", .{d.timeMs}) catch return DevalueErr.OutOfMemory;
            },
            .Url => |u| {
                const q = stringifyString(_.allocator, u) catch return DevalueErr.OutOfMemory;
                defer { unsafe { _.allocator.free(q); } }
                return std.fmt.allocPrint(_.allocator, "new URL({s})", .{q}) catch return DevalueErr.OutOfMemory;
            },
            .UrlSearchParams => |u| {
                const q = stringifyString(_.allocator, u) catch return DevalueErr.OutOfMemory;
                defer { unsafe { _.allocator.free(q); } }
                return std.fmt.allocPrint(_.allocator, "new URLSearchParams({s})", .{q}) catch return DevalueErr.OutOfMemory;
            },
            .Temporal => |t| {
                const q = stringifyString(_.allocator, t.text) catch return DevalueErr.OutOfMemory;
                defer { unsafe { _.allocator.free(q); } }
                return std.fmt.allocPrint(_.allocator, "{s}.from({s})", .{ t.tag, q }) catch return DevalueErr.OutOfMemory;
            },
            .Array => |a| {
                const pop: u64 = @as(u64, @intCast(a.entries.items.len));
                if (pop < a.length) {
                    const d: u64 = @as(u64, @intCast(decimalDigits(a.length)));
                    const sparseAlloc = stringifySparseArray(_.allocator, a.length) catch return DevalueErr.OutOfMemory;
                    defer { unsafe { _.allocator.free(sparseAlloc); } }
                    if (a.length + 2 > @as(u64, @intCast(sparseAlloc.len)) + 18 + pop * (d + 2)) {
                        let out = std.ArrayList(u8).empty;
                        errdefer out.deinit(_.allocator);
                        const hdr = std.fmt.allocPrint(_.allocator, "Object.assign({s},{{", .{sparseAlloc}) catch return DevalueErr.OutOfMemory;
                        defer { unsafe { _.allocator.free(hdr); } }
                        out.appendSlice(_.allocator, hdr) catch return DevalueErr.OutOfMemory;
                        let k: usize = 0;
                        while (k < a.entries.items.len) : (k += 1) {
                            if (k > 0) out.append(_.allocator, ',') catch return DevalueErr.OutOfMemory;
                            const valExpr = try _.emit(a.entries.items[k].value);
                            defer { unsafe { _.allocator.free(valExpr); } }
                            const pair = std.fmt.allocPrint(_.allocator, "{d}:{s}", .{ a.entries.items[k].index, valExpr }) catch return DevalueErr.OutOfMemory;
                            defer { unsafe { _.allocator.free(pair); } }
                            out.appendSlice(_.allocator, pair) catch return DevalueErr.OutOfMemory;
                        }
                        out.appendSlice(_.allocator, "})") catch return DevalueErr.OutOfMemory;
                        return out.toOwnedSlice(_.allocator) catch return DevalueErr.OutOfMemory;
                    }
                }
                let out = std.ArrayList(u8).empty;
                errdefer out.deinit(_.allocator);
                out.append(_.allocator, '[') catch return DevalueErr.OutOfMemory;
                let lastPopulated = true;
                let i: u64 = 0;
                while (i < a.length) : (i += 1) {
                    if (i > 0) out.append(_.allocator, ',') catch return DevalueErr.OutOfMemory;
                    let found: (*Value)? = null;
                    for (e of a.entries.items) { if (e.index == i) { found = e.value; break; } }
                    if (val := found) {
                        const elemExpr = try _.emit(val);
                        defer { unsafe { _.allocator.free(elemExpr); } }
                        out.appendSlice(_.allocator, elemExpr) catch return DevalueErr.OutOfMemory;
                        lastPopulated = true;
                    } else {
                        lastPopulated = false;
                    }
                }
                if (a.length > 0 && !lastPopulated) out.append(_.allocator, ',') catch return DevalueErr.OutOfMemory;
                out.append(_.allocator, ']') catch return DevalueErr.OutOfMemory;
                return out.toOwnedSlice(_.allocator) catch return DevalueErr.OutOfMemory;
            },
            .Set => |s| {
                let out = std.ArrayList(u8).empty;
                errdefer out.deinit(_.allocator);
                out.appendSlice(_.allocator, "new Set([") catch return DevalueErr.OutOfMemory;
                let k: usize = 0;
                while (k < s.items.items.len) : (k += 1) {
                    if (k > 0) out.append(_.allocator, ',') catch return DevalueErr.OutOfMemory;
                    const itemExpr = try _.emit(s.items.items[k]);
                    defer { unsafe { _.allocator.free(itemExpr); } }
                    out.appendSlice(_.allocator, itemExpr) catch return DevalueErr.OutOfMemory;
                }
                out.appendSlice(_.allocator, "])") catch return DevalueErr.OutOfMemory;
                return out.toOwnedSlice(_.allocator) catch return DevalueErr.OutOfMemory;
            },
            .Map => |m| {
                let out = std.ArrayList(u8).empty;
                errdefer out.deinit(_.allocator);
                out.appendSlice(_.allocator, "new Map([") catch return DevalueErr.OutOfMemory;
                let k: usize = 0;
                while (k < m.entries.items.len) : (k += 1) {
                    if (k > 0) out.append(_.allocator, ',') catch return DevalueErr.OutOfMemory;
                    const kExpr = try _.emit(m.entries.items[k].key);
                    defer { unsafe { _.allocator.free(kExpr); } }
                    const vExpr = try _.emit(m.entries.items[k].value);
                    defer { unsafe { _.allocator.free(vExpr); } }
                    const pair = std.fmt.allocPrint(_.allocator, "[{s},{s}]", .{ kExpr, vExpr }) catch return DevalueErr.OutOfMemory;
                    defer { unsafe { _.allocator.free(pair); } }
                    out.appendSlice(_.allocator, pair) catch return DevalueErr.OutOfMemory;
                }
                out.appendSlice(_.allocator, "])") catch return DevalueErr.OutOfMemory;
                return out.toOwnedSlice(_.allocator) catch return DevalueErr.OutOfMemory;
            },
            .ArrayBuffer => |ab| {
                const elems = stringifyTypedArrayElements(_.allocator, "Uint8Array", ab.bytes) catch return DevalueErr.OutOfMemory;
                defer { unsafe { _.allocator.free(elems); } }
                return std.fmt.allocPrint(_.allocator, "new Uint8Array([{s}]).buffer", .{elems}) catch return DevalueErr.OutOfMemory;
            },
            .TypedArray => |ta| {
                const abBytes: []const u8 = switch (ta.buffer.*) { .ArrayBuffer => |ab| ab.bytes, else => "" };
                const bufPtr: usize = unsafe { @intFromPtr(ta.buffer) };
                if (ta.bytesPerElement > 0 && (abBytes.len % ta.bytesPerElement) != 0) {
                    const bufExpr = try _.emit(ta.buffer);
                    defer { unsafe { _.allocator.free(bufExpr); } }
                    return std.fmt.allocPrint(_.allocator, "new {s}({s},{d},{d})", .{ ta.tag, bufExpr, ta.byteOffset, ta.length }) catch return DevalueErr.OutOfMemory;
                }
                const base = if (!_.names.contains(bufPtr)) blk: {
                    const elems = stringifyTypedArrayElements(_.allocator, ta.tag, abBytes) catch return DevalueErr.OutOfMemory;
                    defer { unsafe { _.allocator.free(elems); } }
                    break :blk std.fmt.allocPrint(_.allocator, "new {s}([{s}])", .{ ta.tag, elems }) catch return DevalueErr.OutOfMemory;
                } else blk: {
                    const bufExpr = try _.emit(ta.buffer);
                    defer { unsafe { _.allocator.free(bufExpr); } }
                    break :blk std.fmt.allocPrint(_.allocator, "new {s}({s})", .{ ta.tag, bufExpr }) catch return DevalueErr.OutOfMemory;
                };
                if (ta.byteLength != abBytes.len && ta.bytesPerElement > 0) {
                    defer { unsafe { _.allocator.free(base); } }
                    const start = ta.byteOffset / ta.bytesPerElement;
                    return std.fmt.allocPrint(_.allocator, "{s}.subarray({d},{d})", .{ base, start, start + ta.length }) catch return DevalueErr.OutOfMemory;
                }
                return base;
            },
            .DataView => |dv| {
                const abBytes: []const u8 = switch (dv.buffer.*) { .ArrayBuffer => |ab| ab.bytes, else => "" };
                const bufPtr: usize = unsafe { @intFromPtr(dv.buffer) };
                let out = std.ArrayList(u8).empty;
                errdefer out.deinit(_.allocator);
                if (!_.names.contains(bufPtr)) {
                    const elems = stringifyTypedArrayElements(_.allocator, "Uint8Array", abBytes) catch return DevalueErr.OutOfMemory;
                    defer { unsafe { _.allocator.free(elems); } }
                    const hdr = std.fmt.allocPrint(_.allocator, "new DataView(new Uint8Array([{s}]).buffer", .{elems}) catch return DevalueErr.OutOfMemory;
                    defer { unsafe { _.allocator.free(hdr); } }
                    out.appendSlice(_.allocator, hdr) catch return DevalueErr.OutOfMemory;
                } else {
                    const bufExpr = try _.emit(dv.buffer);
                    defer { unsafe { _.allocator.free(bufExpr); } }
                    const hdr = std.fmt.allocPrint(_.allocator, "new DataView({s}", .{bufExpr}) catch return DevalueErr.OutOfMemory;
                    defer { unsafe { _.allocator.free(hdr); } }
                    out.appendSlice(_.allocator, hdr) catch return DevalueErr.OutOfMemory;
                }
                if (dv.byteLength != abBytes.len) {
                    const sub = std.fmt.allocPrint(_.allocator, ",{d},{d}", .{ dv.byteOffset, dv.byteLength }) catch return DevalueErr.OutOfMemory;
                    defer { unsafe { _.allocator.free(sub); } }
                    out.appendSlice(_.allocator, sub) catch return DevalueErr.OutOfMemory;
                }
                out.append(_.allocator, ')') catch return DevalueErr.OutOfMemory;
                return out.toOwnedSlice(_.allocator) catch return DevalueErr.OutOfMemory;
            },
            .Object => |o| {
                let out = std.ArrayList(u8).empty;
                errdefer out.deinit(_.allocator);
                out.append(_.allocator, '{') catch return DevalueErr.OutOfMemory;
                let k: usize = 0;
                while (k < o.props.items.len) : (k += 1) {
                    if (k > 0) out.append(_.allocator, ',') catch return DevalueErr.OutOfMemory;
                    const sk = safeKey(_.allocator, o.props.items[k].key) catch return DevalueErr.OutOfMemory;
                    defer { unsafe { _.allocator.free(sk); } }
                    const vExpr = try _.emit(o.props.items[k].value);
                    defer { unsafe { _.allocator.free(vExpr); } }
                    const pair = std.fmt.allocPrint(_.allocator, "{s}:{s}", .{ sk, vExpr }) catch return DevalueErr.OutOfMemory;
                    defer { unsafe { _.allocator.free(pair); } }
                    out.appendSlice(_.allocator, pair) catch return DevalueErr.OutOfMemory;
                }
                if (o.nullProto) out.appendSlice(_.allocator, if (o.props.items.len > 0) ",__proto__:null" else "__proto__:null") catch return DevalueErr.OutOfMemory;
                out.append(_.allocator, '}') catch return DevalueErr.OutOfMemory;
                return out.toOwnedSlice(_.allocator) catch return DevalueErr.OutOfMemory;
            },
            else => {
                * = getTypeTag(thing);
                return DevalueErr.CannotStringifyNonPojo;
            },
        }
    }
}

pub fn uneval(allocator: std.mem.Allocator, value: *Value) -> DevalueErr![]u8 {
    let ctx = UnevalContext.init(allocator);
    defer ctx.deinit();
    try ctx.walk(value);
    for (ptrId of ctx.nameOrder.items) {
        const assigned = ctx.nextName() catch return DevalueErr.OutOfMemory;
        ctx.names.put(ptrId, assigned) catch return DevalueErr.OutOfMemory;
    }
    ctx.seen.clearRetainingCapacity();

    const expr = try ctx.emit(value);
    if (ctx.statements.items.len == 0) return expr;
    defer { unsafe { allocator.free(expr); } }

    let out = OwnedBytes.init(allocator);
    out.appendSlice("(function(){") catch return DevalueErr.OutOfMemory;
    let i: usize = 0;
    while (i < ctx.statements.items.len) : (i += 1) {
        if (i > 0) out.appendByte(';') catch return DevalueErr.OutOfMemory;
        out.appendSlice(ctx.statements.items[i]) catch return DevalueErr.OutOfMemory;
    }
    out.appendSlice(";return ") catch return DevalueErr.OutOfMemory;
    out.appendSlice(expr) catch return DevalueErr.OutOfMemory;
    out.appendSlice("}())") catch return DevalueErr.OutOfMemory;
    return out.toOwnedSlice() catch return DevalueErr.OutOfMemory;
}
