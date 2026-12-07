// devalue/src/stringify.cp — `stringify` and `stringifyAsync`
const std = @import("std");
import { HOLE, NAN, NEGATIVE_INFINITY, NEGATIVE_ZERO, POSITIVE_INFINITY, SPARSE, UNDEFINED } from "./constants.cp";
import { encode64 } from "./base64.cp";
import { Value, ValueArena, isNegativeZero } from "./value.cp";
import { DevalueErr, KeyCache, PathSegment, stringifyString, decimalDigits } from "./utils.cp";
import { StringifyOperations, ObjectShapeKind, defaultStringifyOperations, defaultViewInfo } from "./operations.cp";

pub struct ReducerEntry {
    key: []const u8,
    reduceFn: fn(*Value, *ValueArena) -> !((*Value)?),
}

pub struct StringifyOptions {
    reducers: []const ReducerEntry = &.{},
    operations: StringifyOperations = defaultStringifyOperations,
}

pub fn stringifyPrimitive(allocator: std.mem.Allocator, val: *const Value) -> ![]u8 {
    switch (val.*) {
        .Undefined => return try std.fmt.allocPrint(allocator, "{d}", .{UNDEFINED}),
        .Null => return try allocator.dupe(u8, "null"),
        .Bool => |b| return try allocator.dupe(u8, if (b) "true" else "false"),
        .String => |s| return try stringifyString(allocator, s),
        .BigInt => |digits| return try std.fmt.allocPrint(allocator, "[\"BigInt\",\"{s}\"]", .{digits}),
        .Number => |n| {
            if (isNegativeZero(n)) return try std.fmt.allocPrint(allocator, "{d}", .{NEGATIVE_ZERO});
            return try formatJsNumber(allocator, n);
        },
        else => return try allocator.dupe(u8, "null"),
    }
}

pub fn formatJsNumber(allocator: std.mem.Allocator, n: f64) -> ![]u8 {
    if (n == 0.0) return try allocator.dupe(u8, "0");
    if (n == @trunc(n) && n >= -9007199254740991.0 && n <= 9007199254740991.0) {
        return try std.fmt.allocPrint(allocator, "{d}", .{@as(i64, @intFromFloat(n))});
    }
    return try std.fmt.allocPrint(allocator, "{d}", .{n});
}

struct Flattener {
    allocator: std.mem.Allocator,
    tempArena: ValueArena,
    asyncMode: bool,
    ops: StringifyOperations,
    reducers: []const ReducerEntry,
    stringified: std.ArrayList([]u8),
    indexes: std.AutoHashMap(usize, i64),
    keyCache: KeyCache,
    keys: std.ArrayList(PathSegment),
    nextIndex: i64,

    pub static fn init(allocator: std.mem.Allocator, asyncMode: bool, options: StringifyOptions): Flattener {
        return Flattener{
            .allocator = allocator,
            .tempArena = ValueArena.init(allocator),
            .asyncMode = asyncMode,
            .ops = options.operations,
            .reducers = options.reducers,
            .stringified = std.ArrayList([]u8).empty,
            .indexes = std.AutoHashMap(usize, i64).init(allocator),
            .keyCache = KeyCache.init(allocator),
            .keys = std.ArrayList(PathSegment).empty,
            .nextIndex = 0,
        };
    }

    pub fn deinit(*_) {
        for (slot of _.stringified.items) { if (slot.len > 0) _.allocator.free(slot); }
        _.stringified.deinit(_.allocator);
        _.indexes.deinit();
        _.keyCache.deinit();
        _.keys.deinit(_.allocator);
        _.tempArena.deinit();
    }

    fn ensureSlot(*_, idx: usize) -> !void {
        while (_.stringified.items.len <= idx) try _.stringified.append(_.allocator, "");
    }

    fn setSlot(*_, idx: usize, val: []u8) -> !void {
        try _.ensureSlot(idx);
        if (_.stringified.items[idx].len > 0) _.allocator.free(_.stringified.items[idx]);
        _.stringified.items[idx] = val;
    }

    pub fn flatten(*_, thing: *Value, forcedIndex: i64?) -> DevalueErr!i64 {
        const valType = _.ops.typeOfFn(thing);
        if (std.mem.eql(u8, valType, "undefined")) return UNDEFINED;

        if (std.mem.eql(u8, valType, "number")) {
            const n = switch (thing.*) { .Number => |num| num, else => 0.0 };
            if (std.math.isNan(n)) return NAN;
            if (std.math.isPositiveInf(n)) return POSITIVE_INFINITY;
            if (std.math.isNegativeInf(n)) return NEGATIVE_INFINITY;
            if (isNegativeZero(n)) return NEGATIVE_ZERO;
        }

        const ptrId: usize = unsafe { @intFromPtr(thing) };
        if (forcedIndex == null) {
            if (existing := _.indexes.get(ptrId)) return existing;
        }

        let index: i64 = 0;
        if (fi := forcedIndex) {
            index = fi;
        } else {
            index = _.nextIndex;
            _.nextIndex += 1;
        }
        const slotIdx = @as(usize, @intCast(index));
        try _.ensureSlot(slotIdx);
        try _.indexes.put(ptrId, index);

        for (reducer of _.reducers) {
            const reducedOpt = reducer.reduceFn(thing, &_.tempArena) catch return DevalueErr.OutOfMemory;
            if (reduced := reducedOpt) {
                const subIdx = try _.flatten(reduced, null);
                try _.setSlot(slotIdx, try std.fmt.allocPrint(_.allocator, "[\"{s}\",{d}]", .{ reducer.key, subIdx }));
                return index;
            }
        }

        if (std.mem.eql(u8, valType, "function")) return DevalueErr.CannotStringifyFunction;
        if (std.mem.eql(u8, valType, "symbol")) return DevalueErr.CannotStringifySymbol;

        if (!std.mem.eql(u8, valType, "object")) {
            try _.setSlot(slotIdx, try stringifyPrimitive(_.allocator, thing));
            return index;
        }

        if (_.ops.isThenableFn(thing)) {
            if (!_.asyncMode) return DevalueErr.CannotStringifyPromise;
            const resolved = switch (thing.*) { .Promise => |inner| inner, else => thing };
            const resolvedIdx = try _.flatten(resolved, index);
            if (resolvedIdx < 0) try _.setSlot(slotIdx, try std.fmt.allocPrint(_.allocator, "{d}", .{resolvedIdx}));
            return resolvedIdx;
        }

        const tag = _.ops.tagOfFn(thing);

        if (std.mem.eql(u8, tag, "Number") || std.mem.eql(u8, tag, "String") || std.mem.eql(u8, tag, "Boolean") || std.mem.eql(u8, tag, "BigInt")) {
            const inner = switch (thing.*) { .Boxed => |b| b.inner, else => thing };
            const innerIdx = try _.flatten(inner, null);
            try _.setSlot(slotIdx, try std.fmt.allocPrint(_.allocator, "[\"Object\",{d}]", .{innerIdx}));
            return index;
        }

        if (std.mem.eql(u8, tag, "Date")) {
            try _.setSlot(slotIdx, try std.fmt.allocPrint(_.allocator, "[\"Date\",\"{s}\"]", .{_.ops.toISOStringFn(thing)}));
            return index;
        }

        if (std.mem.eql(u8, tag, "URL") || std.mem.eql(u8, tag, "URLSearchParams") || std.mem.startsWith(u8, tag, "Temporal.")) {
            const quoted = try stringifyString(_.allocator, _.ops.toStringValueFn(thing));
            defer _.allocator.free(quoted);
            try _.setSlot(slotIdx, try std.fmt.allocPrint(_.allocator, "[\"{s}\",{s}]", .{ tag, quoted }));
            return index;
        }

        if (std.mem.eql(u8, tag, "RegExp")) {
            const info = _.ops.regExpInfoFn(thing);
            const quotedSrc = try stringifyString(_.allocator, info.source);
            defer _.allocator.free(quotedSrc);
            const encoded = if (info.flags.len > 0)
                try std.fmt.allocPrint(_.allocator, "[\"RegExp\",{s},\"{s}\"]", .{ quotedSrc, info.flags })
            else
                try std.fmt.allocPrint(_.allocator, "[\"RegExp\",{s}]", .{quotedSrc});
            try _.setSlot(slotIdx, encoded);
            return index;
        }

        if (std.mem.eql(u8, tag, "Array")) {
            const arr = switch (thing.*) { .Array => |a| a, else => return DevalueErr.InvalidInput };
            try _.setSlot(slotIdx, try _.flattenArray(arr.length, arr.entries.items));
            return index;
        }

        if (std.mem.eql(u8, tag, "Set")) {
            const setVal = switch (thing.*) { .Set => |s| s, else => return DevalueErr.InvalidInput };
            let buf = std.ArrayList(u8).empty;
            errdefer buf.deinit(_.allocator);
            try buf.appendSlice(_.allocator, "[\"Set\"");
            for (item of setVal.items.items) {
                const subIdx = try _.flatten(item, null);
                const part = try std.fmt.allocPrint(_.allocator, ",{d}", .{subIdx});
                defer _.allocator.free(part);
                try buf.appendSlice(_.allocator, part);
            }
            try buf.append(_.allocator, ']');
            try _.setSlot(slotIdx, try buf.toOwnedSlice(_.allocator));
            return index;
        }

        if (std.mem.eql(u8, tag, "Map")) {
            const mapVal = switch (thing.*) { .Map => |m| m, else => return DevalueErr.InvalidInput };
            let buf = std.ArrayList(u8).empty;
            errdefer buf.deinit(_.allocator);
            try buf.appendSlice(_.allocator, "[\"Map\"");
            for (entry of mapVal.entries.items) {
                const kIdx = try _.flatten(entry.key, null);
                const vIdx = try _.flatten(entry.value, null);
                const part = try std.fmt.allocPrint(_.allocator, ",{d},{d}", .{ kIdx, vIdx });
                defer _.allocator.free(part);
                try buf.appendSlice(_.allocator, part);
            }
            try buf.append(_.allocator, ']');
            try _.setSlot(slotIdx, try buf.toOwnedSlice(_.allocator));
            return index;
        }

        if (std.mem.eql(u8, tag, "ArrayBuffer")) {
            const bytes = switch (thing.*) { .ArrayBuffer => |ab| ab.bytes, else => return DevalueErr.InvalidInput };
            const b64 = try encode64(_.allocator, bytes);
            defer _.allocator.free(b64);
            try _.setSlot(slotIdx, try std.fmt.allocPrint(_.allocator, "[\"ArrayBuffer\",\"{s}\"]", .{b64}));
            return index;
        }

        if (info := defaultViewInfo(thing)) {
            const bufIdx = try _.flatten(info.buffer, null);
            const isDataView = std.mem.eql(u8, tag, "DataView");
            const encoded = if (info.byteLength != info.bufferByteLength)
                try std.fmt.allocPrint(_.allocator, "[\"{s}\",{d},{d},{d}]", .{ tag, bufIdx, info.byteOffset, if (isDataView) info.byteLength else info.length })
            else
                try std.fmt.allocPrint(_.allocator, "[\"{s}\",{d}]", .{ tag, bufIdx });
            try _.setSlot(slotIdx, encoded);
            return index;
        }

        const shape = _.ops.shapeOfFn(thing);
        if (shape.kind == ObjectShapeKind.NotPlain) return DevalueErr.CannotStringifyNonPojo;
        if (shape.kind == ObjectShapeKind.SymbolKeys) return DevalueErr.CannotStringifySymbolKeys;
        const objVal = switch (thing.*) { .Object => |o| o, else => return DevalueErr.CannotStringifyNonPojo };

        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(_.allocator);
        const isNullProto = shape.kind == ObjectShapeKind.NullProto;
        if (isNullProto) try buf.appendSlice(_.allocator, "[\"null\"") else try buf.append(_.allocator, '{');

        let started = false;
        for (prop of objVal.props.items) {
            if (std.mem.eql(u8, prop.key, "__proto__")) return DevalueErr.CannotStringifyProtoKey;
            const quotedKey = try _.keyCache.quoteKey(prop.key);
            defer if (prop.key.len > 64) _.allocator.free(quotedKey);
            try _.keys.append(_.allocator, PathSegment{ .Prop = prop.key });
            const vIdx = try _.flatten(prop.value, null);
            * = _.keys.pop();
            if (isNullProto) {
                const part = try std.fmt.allocPrint(_.allocator, ",{s},{d}", .{ quotedKey, vIdx });
                defer _.allocator.free(part);
                try buf.appendSlice(_.allocator, part);
            } else {
                if (started) try buf.append(_.allocator, ',');
                started = true;
                const part = try std.fmt.allocPrint(_.allocator, "{s}:{d}", .{ quotedKey, vIdx });
                defer _.allocator.free(part);
                try buf.appendSlice(_.allocator, part);
            }
        }
        try buf.append(_.allocator, if (isNullProto) ']' else '}');
        try _.setSlot(slotIdx, try buf.toOwnedSlice(_.allocator));
        return index;
    }

    fn flattenArray(*_, length: u64, entries: []const @import("./value.cp").ArrayEntry) -> DevalueErr![]u8 {
        const population: u64 = @as(u64, @intCast(entries.len));
        if (population < length) {
            const d: u64 = @as(u64, @intCast(decimalDigits(length)));
            if ((length - population) * 3 > 4 + d + population * (d + 1)) {
                let buf = std.ArrayList(u8).empty;
                errdefer buf.deinit(_.allocator);
                const hdr = try std.fmt.allocPrint(_.allocator, "[{d},{d}", .{ SPARSE, length });
                defer _.allocator.free(hdr);
                try buf.appendSlice(_.allocator, hdr);
                for (entry of entries) {
                    try _.keys.append(_.allocator, PathSegment{ .Index = entry.index });
                    const vIdx = try _.flatten(entry.value, null);
                    * = _.keys.pop();
                    const pair = try std.fmt.allocPrint(_.allocator, ",{d},{d}", .{ entry.index, vIdx });
                    defer _.allocator.free(pair);
                    try buf.appendSlice(_.allocator, pair);
                }
                try buf.append(_.allocator, ']');
                return try buf.toOwnedSlice(_.allocator);
            }
        }

        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(_.allocator);
        try buf.append(_.allocator, '[');
        let i: u64 = 0;
        while (i < length) : (i += 1) {
            if (i > 0) try buf.append(_.allocator, ',');
            let found: (*Value)? = null;
            for (e of entries) { if (e.index == i) { found = e.value; break; } }
            const slotNum: i64 = if (val := found) blk: {
                try _.keys.append(_.allocator, PathSegment{ .Index = i });
                const vIdx = try _.flatten(val, null);
                * = _.keys.pop();
                break :blk vIdx;
            } else HOLE;
            const numStr = try std.fmt.allocPrint(_.allocator, "{d}", .{slotNum});
            defer _.allocator.free(numStr);
            try buf.appendSlice(_.allocator, numStr);
        }
        try buf.append(_.allocator, ']');
        return try buf.toOwnedSlice(_.allocator);
    }

    fn finish(*_, rootIndex: i64) -> ![]u8 {
        if (rootIndex < 0) return try std.fmt.allocPrint(_.allocator, "{d}", .{rootIndex});
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(_.allocator);
        try out.append(_.allocator, '[');
        let i: usize = 0;
        while (i < _.stringified.items.len) : (i += 1) {
            if (i > 0) try out.append(_.allocator, ',');
            try out.appendSlice(_.allocator, _.stringified.items[i]);
        }
        try out.append(_.allocator, ']');
        return try out.toOwnedSlice(_.allocator);
    }
}

pub fn stringify(allocator: std.mem.Allocator, value: *Value, options: StringifyOptions) -> DevalueErr![]u8 {
    let flattener = Flattener.init(allocator, false, options);
    defer flattener.deinit();
    return try flattener.finish(try flattener.flatten(value, null));
}

pub fn stringifyAsync(allocator: std.mem.Allocator, value: *Value, options: StringifyOptions) -> DevalueErr![]u8 {
    let flattener = Flattener.init(allocator, true, options);
    defer flattener.deinit();
    return try flattener.finish(try flattener.flatten(value, null));
}
