// devalue/src/parse.cp — `parse` and `unflatten` with built-in JSON parser
// 1:1 port of src/parse.js

const std = @import("std");
import {
    HOLE,
    NAN,
    NEGATIVE_INFINITY,
    NEGATIVE_ZERO,
    POSITIVE_INFINITY,
    SPARSE,
    UNDEFINED,
} from "./constants.cp";
import { decode64 } from "./base64.cp";
import {
    Value,
    ValueArena,
    isTypedArrayTag,
    isTemporalTag,
} from "./value.cp";
import {
    DevalueErr,
    isValidArrayIndex,
    isValidArrayLen,
} from "./utils.cp";
import {
    ParseOperations,
    defaultParseOperations,
} from "./operations.cp";

// ============================================================================
// Lightweight JSON AST & Parser for `devalue.parse`
// ============================================================================

/// A key-value entry in a parsed JSON object.
pub struct JsonProp {
    key: []const u8,
    value: *JsonVal,
}

/// Parsed JSON value passed to `unflatten`.
pub union JsonVal {
    Null,
    Bool: bool,
    Int: i64,
    Float: f64,
    String: []const u8,
    Array: std.ArrayList(*JsonVal),
    Object: std.ArrayList(JsonProp),
}

struct JsonParser {
    allocator: std.mem.Allocator,
    src: []const u8,
    pos: usize,

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn allocNode(*_, v: JsonVal) -> DevalueErr!*JsonVal {
        let ptr = _.allocator.create(JsonVal) catch return DevalueErr.OutOfMemory;
        ptr.* = v;
        return ptr;
    }

    fn parseValue(*_) -> DevalueErr!*JsonVal {
        _.skipWs();
        if (_.pos >= _.src.len) return DevalueErr.InvalidInput;

        const c = _.src[_.pos];
        if (c == '"') {
            const s = try _.parseString();
            return try _.allocNode(JsonVal{ .String = s });
        }
        if (c == '[') return try _.parseArray();
        if (c == '{') return try _.parseObject();
        if (c == 't') {
            if ((_.pos + 4) <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
                _.pos += 4;
                return try _.allocNode(JsonVal{ .Bool = true });
            }
            return DevalueErr.InvalidInput;
        }
        if (c == 'f') {
            if ((_.pos + 5) <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
                _.pos += 5;
                return try _.allocNode(JsonVal{ .Bool = false });
            }
            return DevalueErr.InvalidInput;
        }
        if (c == 'n') {
            if ((_.pos + 4) <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
                _.pos += 4;
                return try _.allocNode(JsonVal.Null);
            }
            return DevalueErr.InvalidInput;
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            return try _.parseNumber();
        }
        return DevalueErr.InvalidInput;
    }

    fn parseString(*_) -> DevalueErr![]u8 {
        if (_.pos >= _.src.len || _.src[_.pos] != '"') return DevalueErr.InvalidInput;
        _.pos += 1;
        let out = std.ArrayList(u8).empty;

        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') {
                return out.toOwnedSlice(_.allocator) catch return DevalueErr.OutOfMemory;
            }
            if (c == '\\') {
                if (_.pos >= _.src.len) return DevalueErr.InvalidInput;
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"') {
                    out.append(_.allocator, '"') catch return DevalueErr.OutOfMemory;
                } else if (esc == '\\') {
                    out.append(_.allocator, '\\') catch return DevalueErr.OutOfMemory;
                } else if (esc == '/') {
                    out.append(_.allocator, '/') catch return DevalueErr.OutOfMemory;
                } else if (esc == 'b') {
                    out.append(_.allocator, 0x08) catch return DevalueErr.OutOfMemory;
                } else if (esc == 'f') {
                    out.append(_.allocator, 0x0C) catch return DevalueErr.OutOfMemory;
                } else if (esc == 'n') {
                    out.append(_.allocator, '\n') catch return DevalueErr.OutOfMemory;
                } else if (esc == 'r') {
                    out.append(_.allocator, '\r') catch return DevalueErr.OutOfMemory;
                } else if (esc == 't') {
                    out.append(_.allocator, '\t') catch return DevalueErr.OutOfMemory;
                } else if (esc == 'u') {
                    if ((_.pos + 4) > _.src.len) return DevalueErr.InvalidInput;
                    const hex = _.src[_.pos .. _.pos + 4];
                    _.pos += 4;
                    const cp = std.fmt.parseInt(u21, hex, 16) catch return DevalueErr.InvalidInput;
                    let utf8Buf: [4]u8 = [0, 0, 0, 0];
                    const nBytes = std.unicode.utf8Encode(cp, &utf8Buf) catch return DevalueErr.InvalidInput;
                    out.appendSlice(_.allocator, utf8Buf[0..nBytes]) catch return DevalueErr.OutOfMemory;
                } else {
                    return DevalueErr.InvalidInput;
                }
            } else {
                out.append(_.allocator, c) catch return DevalueErr.OutOfMemory;
            }
        }
        return DevalueErr.InvalidInput;
    }

    fn parseNumber(*_) -> DevalueErr!*JsonVal {
        const start = _.pos;
        let isFloat = false;
        if (_.pos < _.src.len && _.src[_.pos] == '-') _.pos += 1;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') : (_.pos += 1) {}
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            isFloat = true;
            _.pos += 1;
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') : (_.pos += 1) {}
        }
        if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
            isFloat = true;
            _.pos += 1;
            if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) _.pos += 1;
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') : (_.pos += 1) {}
        }
        const slice = _.src[start.._.pos];
        if (!isFloat) {
            if (intVal := (std.fmt.parseInt(i64, slice, 10) catch null)) {
                return try _.allocNode(JsonVal{ .Int = intVal });
            }
        }
        const floatVal = std.fmt.parseFloat(f64, slice) catch return DevalueErr.InvalidInput;
        return try _.allocNode(JsonVal{ .Float = floatVal });
    }

    fn parseArray(*_) -> DevalueErr!*JsonVal {
        _.pos += 1; // skip '['
        let items = std.ArrayList(*JsonVal).empty;
        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == ']') {
            _.pos += 1;
            return try _.allocNode(JsonVal{ .Array = items });
        }
        while (true) {
            const elem = try _.parseValue();
            items.append(_.allocator, elem) catch return DevalueErr.OutOfMemory;
            _.skipWs();
            if (_.pos >= _.src.len) return DevalueErr.InvalidInput;
            if (_.src[_.pos] == ',') {
                _.pos += 1;
                continue;
            }
            if (_.src[_.pos] == ']') {
                _.pos += 1;
                return try _.allocNode(JsonVal{ .Array = items });
            }
            return DevalueErr.InvalidInput;
        }
    }

    fn parseObject(*_) -> DevalueErr!*JsonVal {
        _.pos += 1; // skip '{'
        let props = std.ArrayList(JsonProp).empty;
        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == '}') {
            _.pos += 1;
            return try _.allocNode(JsonVal{ .Object = props });
        }
        while (true) {
            _.skipWs();
            const key = try _.parseString();
            _.skipWs();
            if (_.pos >= _.src.len || _.src[_.pos] != ':') return DevalueErr.InvalidInput;
            _.pos += 1;
            const val = try _.parseValue();
            props.append(_.allocator, JsonProp{ .key = key, .value = val }) catch return DevalueErr.OutOfMemory;
            _.skipWs();
            if (_.pos >= _.src.len) return DevalueErr.InvalidInput;
            if (_.src[_.pos] == ',') {
                _.pos += 1;
                continue;
            }
            if (_.src[_.pos] == '}') {
                _.pos += 1;
                return try _.allocNode(JsonVal{ .Object = props });
            }
            return DevalueErr.InvalidInput;
        }
    }
}

/// Parse a JSON string into a `JsonVal` tree allocated inside `jsonArena`.
pub fn parseJson(allocator: std.mem.Allocator, src: []const u8) -> DevalueErr!*JsonVal {
    let parser = JsonParser{ .allocator = allocator, .src = src, .pos = 0 };
    const root = try parser.parseValue();
    parser.skipWs();
    if (parser.pos != parser.src.len) return DevalueErr.InvalidInput;
    return root;
}

// ============================================================================
// `parse` and `unflatten` (1:1 port of src/parse.js)
// ============================================================================

/// Custom reviver entry mapping a type name to a revival function.
pub struct ReviverEntry {
    key: []const u8,
    reviveFn: fn(*Value, *ValueArena) -> !*Value,
}

/// Options accepted by `parse` and `unflatten`.
pub struct ParseOptions {
    revivers: []const ReviverEntry = &.{},
    operations: ParseOperations = defaultParseOperations,
}

fn jsonAsInt(node: *const JsonVal): i64? {
    switch (node.*) {
        .Int => |i| return i,
        .Float => |f| {
            const t = @trunc(f);
            if (f == t && f >= -9007199254740991.0 && f <= 9007199254740991.0) {
                return @as(i64, @intFromFloat(f));
            }
            return null;
        },
        else => return null,
    }
}

struct Hydrator {
    allocator: std.mem.Allocator,
    arena: *ValueArena,
    ops: ParseOperations,
    revivers: []const ReviverEntry,
    values: std.ArrayList(*JsonVal),
    hydrated: std.ArrayList((*Value)?),
    hydrating: std.AutoHashMap(usize, void),

    fn findReviver(typeName: []const u8): (fn(*Value, *ValueArena) -> !*Value)? {
        for (entry of _.revivers) {
            if (std.mem.eql(u8, entry.key, typeName)) {
                return entry.reviveFn;
            }
        }
        return null;
    }

    fn getRaw(index: i64) -> DevalueErr!*JsonVal {
        if (!isValidArrayIndex(index)) return DevalueErr.InvalidInput;
        const uIdx = @as(usize, @intCast(index));
        if (uIdx >= _.values.items.len) return DevalueErr.InvalidInput;
        return _.values.items[uIdx];
    }

    fn hydrate(*_, index: i64, standalone: bool) -> DevalueErr!*Value {
        if (index == UNDEFINED) return _.arena.makeUndefined() catch return DevalueErr.OutOfMemory;
        if (index == NAN) return _.arena.makeNumber(std.math.nan(f64)) catch return DevalueErr.OutOfMemory;
        if (index == POSITIVE_INFINITY) return _.arena.makeNumber(std.math.inf(f64)) catch return DevalueErr.OutOfMemory;
        if (index == NEGATIVE_INFINITY) return _.arena.makeNumber(-std.math.inf(f64)) catch return DevalueErr.OutOfMemory;
        if (index == NEGATIVE_ZERO) return _.arena.makeNumber(-0.0) catch return DevalueErr.OutOfMemory;

        if (standalone || index < 0) return DevalueErr.InvalidInput;

        const uIdx = @as(usize, @intCast(index));
        if (uIdx >= _.values.items.len) return DevalueErr.InvalidInput;

        while (_.hydrated.items.len < _.values.items.len) {
            _.hydrated.append(_.allocator, null) catch return DevalueErr.OutOfMemory;
        }

        if (cached := _.hydrated.items[uIdx]) {
            return cached;
        }

        const rawNode = _.values.items[uIdx];

        switch (rawNode.*) {
            .Null => {
                const v = _.arena.makeNull() catch return DevalueErr.OutOfMemory;
                _.hydrated.items[uIdx] = v;
                return v;
            },
            .Bool => |b| {
                const v = _.arena.makeBool(b) catch return DevalueErr.OutOfMemory;
                _.hydrated.items[uIdx] = v;
                return v;
            },
            .Int => |i| {
                const v = _.arena.makeNumber(@as(f64, @floatFromInt(i))) catch return DevalueErr.OutOfMemory;
                _.hydrated.items[uIdx] = v;
                return v;
            },
            .Float => |f| {
                const v = _.arena.makeNumber(f) catch return DevalueErr.OutOfMemory;
                _.hydrated.items[uIdx] = v;
                return v;
            },
            .String => |s| {
                const v = _.arena.makeString(s) catch return DevalueErr.OutOfMemory;
                _.hydrated.items[uIdx] = v;
                return v;
            },
            .Array => |arr| {
                if (arr.items.len > 0) {
                    switch (arr.items[0].*) {
                        .String => |typeTag| {
                            // Check custom reviver first
                            if (reviveFn := _.findReviver(typeTag)) {
                                if (arr.items.len < 2) return DevalueErr.InvalidInput;
                                let payloadIdx: i64 = 0;
                                if (intIdx := jsonAsInt(arr.items[1])) {
                                    payloadIdx = intIdx;
                                } else {
                                    // Builtin-serialized payload munged into custom reviver format
                                    payloadIdx = @as(i64, @intCast(_.values.items.len));
                                    _.values.append(_.allocator, arr.items[1]) catch return DevalueErr.OutOfMemory;
                                    _.hydrated.append(_.allocator, null) catch return DevalueErr.OutOfMemory;
                                }

                                if (payloadIdx >= 0) {
                                    const pU = @as(usize, @intCast(payloadIdx));
                                    if (pU < _.hydrated.items.len) {
                                        if (already := _.hydrated.items[pU]) {
                                            const revived = reviveFn(already, _.arena) catch return DevalueErr.OutOfMemory;
                                            _.hydrated.items[uIdx] = revived;
                                            return revived;
                                        }
                                    }
                                    if (_.hydrating.contains(pU)) {
                                        return DevalueErr.InvalidCircularReference;
                                    }
                                    _.hydrating.put(pU, {}) catch return DevalueErr.OutOfMemory;
                                    const hydratedPayload = try _.hydrate(payloadIdx, false);
                                    * = _.hydrating.remove(pU);
                                    const revived = reviveFn(hydratedPayload, _.arena) catch return DevalueErr.OutOfMemory;
                                    _.hydrated.items[uIdx] = revived;
                                    return revived;
                                } else {
                                    const hydratedPayload = try _.hydrate(payloadIdx, false);
                                    const revived = reviveFn(hydratedPayload, _.arena) catch return DevalueErr.OutOfMemory;
                                    _.hydrated.items[uIdx] = revived;
                                    return revived;
                                }
                            }

                            if (std.mem.eql(u8, typeTag, "Date")) {
                                if (arr.items.len < 2) return DevalueErr.InvalidInput;
                                const iso = switch (arr.items[1].*) {
                                    .String => |s| s,
                                    else => return DevalueErr.InvalidInput,
                                };
                                const v = _.ops.fromISOStringFn(_.arena, iso) catch return DevalueErr.OutOfMemory;
                                _.hydrated.items[uIdx] = v;
                                return v;
                            }

                            if (std.mem.eql(u8, typeTag, "Set")) {
                                const setVal = _.ops.createSetFn(_.arena) catch return DevalueErr.OutOfMemory;
                                _.hydrated.items[uIdx] = setVal;
                                let k: usize = 1;
                                while (k < arr.items.len) : (k += 1) {
                                    const itemIdx = jsonAsInt(arr.items[k]) ?? return DevalueErr.InvalidInput;
                                    const itemVal = try _.hydrate(itemIdx, false);
                                    switch (_.hydrated.items[uIdx].?.*) {
                                        .Set => |*s| s.add(_.arena.allocator(), itemVal) catch return DevalueErr.OutOfMemory,
                                        else => {},
                                    }
                                }
                                return _.hydrated.items[uIdx].?;
                            }

                            if (std.mem.eql(u8, typeTag, "Map")) {
                                const mapVal = _.ops.createMapFn(_.arena) catch return DevalueErr.OutOfMemory;
                                _.hydrated.items[uIdx] = mapVal;
                                let k: usize = 1;
                                while ((k + 1) < arr.items.len) : (k += 2) {
                                    const keyIdx = jsonAsInt(arr.items[k]) ?? return DevalueErr.InvalidInput;
                                    const valIdx = jsonAsInt(arr.items[k + 1]) ?? return DevalueErr.InvalidInput;
                                    const kVal = try _.hydrate(keyIdx, false);
                                    const vVal = try _.hydrate(valIdx, false);
                                    switch (_.hydrated.items[uIdx].?.*) {
                                        .Map => |*m| m.setEntry(_.arena.allocator(), kVal, vVal) catch return DevalueErr.OutOfMemory,
                                        else => {},
                                    }
                                }
                                return _.hydrated.items[uIdx].?;
                            }

                            if (std.mem.eql(u8, typeTag, "RegExp")) {
                                if (arr.items.len < 2) return DevalueErr.InvalidInput;
                                const source = switch (arr.items[1].*) {
                                    .String => |s| s,
                                    else => return DevalueErr.InvalidInput,
                                };
                                const flags: []const u8 = if (arr.items.len >= 3) switch (arr.items[2].*) {
                                    .String => |s| s,
                                    else => "",
                                } else "";
                                const v = _.ops.fromRegExpInfoFn(_.arena, source, flags) catch return DevalueErr.OutOfMemory;
                                _.hydrated.items[uIdx] = v;
                                return v;
                            }

                            if (std.mem.eql(u8, typeTag, "Object")) {
                                if (arr.items.len < 2) return DevalueErr.InvalidInput;
                                const wrappedIdx = jsonAsInt(arr.items[1]) ?? return DevalueErr.InvalidInput;
                                const isBoxableSentinel = wrappedIdx == NAN ||
                                    wrappedIdx == POSITIVE_INFINITY ||
                                    wrappedIdx == NEGATIVE_INFINITY ||
                                    wrappedIdx == NEGATIVE_ZERO;

                                if (!isBoxableSentinel) {
                                    const wrappedRaw = try _.getRaw(wrappedIdx);
                                    const isBigInt = switch (wrappedRaw.*) {
                                        .Array => |wa| wa.items.len >= 1 && switch (wa.items[0].*) {
                                            .String => |s| std.mem.eql(u8, s, "BigInt"),
                                            else => false,
                                        },
                                        else => false,
                                    };
                                    const isObjOrArr = switch (wrappedRaw.*) {
                                        .Array, .Object, .Null => true,
                                        else => false,
                                    };
                                    if (isObjOrArr && !isBigInt) {
                                        return DevalueErr.InvalidInput;
                                    }
                                }
                                const innerVal = try _.hydrate(wrappedIdx, false);
                                const boxed = _.ops.boxFn(_.arena, innerVal) catch return DevalueErr.OutOfMemory;
                                _.hydrated.items[uIdx] = boxed;
                                return boxed;
                            }

                            if (std.mem.eql(u8, typeTag, "BigInt")) {
                                if (arr.items.len < 2) return DevalueErr.InvalidInput;
                                const digits = switch (arr.items[1].*) {
                                    .String => |s| s,
                                    else => return DevalueErr.InvalidInput,
                                };
                                const v = _.arena.makeBigInt(digits) catch return DevalueErr.OutOfMemory;
                                _.hydrated.items[uIdx] = v;
                                return v;
                            }

                            if (std.mem.eql(u8, typeTag, "null")) {
                                const objVal = _.ops.createNullPrototypeObjectFn(_.arena) catch return DevalueErr.OutOfMemory;
                                _.hydrated.items[uIdx] = objVal;
                                let k: usize = 1;
                                while ((k + 1) < arr.items.len) : (k += 2) {
                                    const keyStr = switch (arr.items[k].*) {
                                        .String => |s| s,
                                        else => return DevalueErr.NonStringObjectKey,
                                    };
                                    if (std.mem.eql(u8, keyStr, "__proto__")) {
                                        return DevalueErr.ProtoPropertyForbidden;
                                    }
                                    const valIdx = jsonAsInt(arr.items[k + 1]) ?? return DevalueErr.InvalidInput;
                                    const vVal = try _.hydrate(valIdx, false);
                                    const keyCopy = _.arena.allocator().dupe(u8, keyStr) catch return DevalueErr.OutOfMemory;
                                    switch (_.hydrated.items[uIdx].?.*) {
                                        .Object => |*o| o.setProp(_.arena.allocator(), keyCopy, vVal) catch return DevalueErr.OutOfMemory,
                                        else => {},
                                    }
                                }
                                return _.hydrated.items[uIdx].?;
                            }

                            if (isTypedArrayTag(typeTag) || std.mem.eql(u8, typeTag, "DataView")) {
                                if (arr.items.len < 2) return DevalueErr.InvalidInput;
                                const bufIdx = jsonAsInt(arr.items[1]) ?? return DevalueErr.InvalidInput;
                                const rawBuf = try _.getRaw(bufIdx);
                                const isAb = switch (rawBuf.*) {
                                    .Array => |ba| ba.items.len >= 1 && switch (ba.items[0].*) {
                                        .String => |s| std.mem.eql(u8, s, "ArrayBuffer"),
                                        else => false,
                                    },
                                    else => false,
                                };
                                if (!isAb) return DevalueErr.InvalidInput;

                                const bufVal = try _.hydrate(bufIdx, false);
                                let byteOffsetOpt: usize? = null;
                                let lenOpt: usize? = null;
                                if (arr.items.len >= 3) {
                                    const bo = jsonAsInt(arr.items[2]) ?? return DevalueErr.InvalidInput;
                                    if (bo < 0) return DevalueErr.InvalidInput;
                                    byteOffsetOpt = @as(usize, @intCast(bo));
                                }
                                if (arr.items.len >= 4) {
                                    const ln = jsonAsInt(arr.items[3]) ?? return DevalueErr.InvalidInput;
                                    if (ln < 0) return DevalueErr.InvalidInput;
                                    lenOpt = @as(usize, @intCast(ln));
                                }
                                const view = _.ops.fromViewInfoFn(_.arena, typeTag, bufVal, byteOffsetOpt, lenOpt) catch return DevalueErr.OutOfMemory;
                                _.hydrated.items[uIdx] = view;
                                return view;
                            }

                            if (std.mem.eql(u8, typeTag, "ArrayBuffer")) {
                                if (arr.items.len < 2) return DevalueErr.InvalidArrayBufferEncoding;
                                const b64 = switch (arr.items[1].*) {
                                    .String => |s| s,
                                    else => return DevalueErr.InvalidArrayBufferEncoding,
                                };
                                const decoded = decode64(_.allocator, b64) catch return DevalueErr.InvalidArrayBufferEncoding;
                                defer _.allocator.free(decoded);
                                const ab = _.ops.fromArrayBufferFn(_.arena, decoded) catch return DevalueErr.OutOfMemory;
                                _.hydrated.items[uIdx] = ab;
                                return ab;
                            }

                            if (std.mem.eql(u8, typeTag, "URL") ||
                                std.mem.eql(u8, typeTag, "URLSearchParams") ||
                                isTemporalTag(typeTag))
                            {
                                if (arr.items.len < 2) return DevalueErr.InvalidInput;
                                const text = switch (arr.items[1].*) {
                                    .String => |s| s,
                                    else => return DevalueErr.InvalidInput,
                                };
                                const v = _.ops.fromStringValueFn(_.arena, typeTag, text) catch return DevalueErr.OutOfMemory;
                                _.hydrated.items[uIdx] = v;
                                return v;
                            }

                            return DevalueErr.UnknownType;
                        },
                        else => {},
                    }

                    // Check for SPARSE array sentinel `[-7, len, idx, val, ...]`
                    if (firstInt := jsonAsInt(arr.items[0])) {
                        if (firstInt == SPARSE) {
                            if (arr.items.len < 2) return DevalueErr.InvalidInput;
                            const lenI64 = jsonAsInt(arr.items[1]) ?? return DevalueErr.InvalidInput;
                            if (!isValidArrayLen(lenI64)) return DevalueErr.InvalidInput;
                            const arrLen = @as(u64, @intCast(lenI64));
                            const arrVal = _.ops.createSparseArrayFn(_.arena, arrLen) catch return DevalueErr.OutOfMemory;
                            _.hydrated.items[uIdx] = arrVal;

                            let k: usize = 2;
                            while ((k + 1) < arr.items.len) : (k += 2) {
                                const elemIdxI64 = jsonAsInt(arr.items[k]) ?? return DevalueErr.InvalidInput;
                                if (!isValidArrayIndex(elemIdxI64)) return DevalueErr.InvalidInput;
                                const elemIdx = @as(u64, @intCast(elemIdxI64));
                                if (elemIdx >= arrLen) return DevalueErr.InvalidInput;

                                const valIdx = jsonAsInt(arr.items[k + 1]) ?? return DevalueErr.InvalidInput;
                                const elemVal = try _.hydrate(valIdx, false);
                                switch (_.hydrated.items[uIdx].?.*) {
                                    .Array => |*a| a.setIndex(_.arena.allocator(), elemIdx, elemVal) catch return DevalueErr.OutOfMemory,
                                    else => {},
                                }
                            }
                            return _.hydrated.items[uIdx].?;
                        }
                    }
                }

                // Dense array (possibly with HOLE sentinels)
                const denseArrVal = _.ops.createArrayFn(_.arena, @as(u64, @intCast(arr.items.len))) catch return DevalueErr.OutOfMemory;
                _.hydrated.items[uIdx] = denseArrVal;
                let k: usize = 0;
                while (k < arr.items.len) : (k += 1) {
                    const n = jsonAsInt(arr.items[k]) ?? return DevalueErr.InvalidInput;
                    if (n == HOLE) continue;
                    const elemVal = try _.hydrate(n, false);
                    switch (_.hydrated.items[uIdx].?.*) {
                        .Array => |*a| a.setIndex(_.arena.allocator(), @as(u64, @intCast(k)), elemVal) catch return DevalueErr.OutOfMemory,
                        else => {},
                    }
                }
                return _.hydrated.items[uIdx].?;
            },
            .Object => |obj| {
                const plainObjVal = _.ops.createObjectFn(_.arena) catch return DevalueErr.OutOfMemory;
                _.hydrated.items[uIdx] = plainObjVal;
                for (prop of obj.items) {
                    if (std.mem.eql(u8, prop.key, "__proto__")) {
                        return DevalueErr.ProtoPropertyForbidden;
                    }
                    const valIdx = jsonAsInt(prop.value) ?? return DevalueErr.InvalidInput;
                    const vVal = try _.hydrate(valIdx, false);
                    const keyCopy = _.arena.allocator().dupe(u8, prop.key) catch return DevalueErr.OutOfMemory;
                    switch (_.hydrated.items[uIdx].?.*) {
                        .Object => |*o| o.setProp(_.arena.allocator(), keyCopy, vVal) catch return DevalueErr.OutOfMemory,
                        else => {},
                    }
                }
                return _.hydrated.items[uIdx].?;
            },
        }
    }
}

/// Revive a value flattened with `devalue.stringify`.
pub fn unflatten(
    allocator: std.mem.Allocator,
    arena: *ValueArena,
    parsed: *JsonVal,
    options: ParseOptions,
) -> DevalueErr!*Value {
    let hydrator = Hydrator{
        .allocator = allocator,
        .arena = arena,
        .ops = options.operations,
        .revivers = options.revivers,
        .values = std.ArrayList(*JsonVal).empty,
        .hydrated = std.ArrayList((*Value)?).empty,
        .hydrating = std.AutoHashMap(usize, void).init(allocator),
    };
    defer hydrator.values.deinit(allocator);
    defer hydrator.hydrated.deinit(allocator);
    defer hydrator.hydrating.deinit();

    if (standaloneInt := jsonAsInt(parsed)) {
        return try hydrator.hydrate(standaloneInt, true);
    }

    const arr = switch (parsed.*) {
        .Array => |a| a,
        else => return DevalueErr.InvalidInput,
    };
    if (arr.items.len == 0) return DevalueErr.InvalidInput;

    for (item of arr.items) {
        hydrator.values.append(allocator, item) catch return DevalueErr.OutOfMemory;
        hydrator.hydrated.append(allocator, null) catch return DevalueErr.OutOfMemory;
    }

    return try hydrator.hydrate(0, false);
}

/// Revive a value serialized with `devalue.stringify`.
pub fn parse(
    allocator: std.mem.Allocator,
    arena: *ValueArena,
    serialized: []const u8,
    options: ParseOptions,
) -> DevalueErr!*Value {
    let jsonArena = std.heap.ArenaAllocator.init(allocator);
    defer jsonArena.deinit();

    const parsed = try parseJson(jsonArena.allocator(), serialized);
    return try unflatten(allocator, arena, parsed, options);
}
