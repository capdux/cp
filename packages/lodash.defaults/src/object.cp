// lodash.defaults JS object model, prototype chain, type predicates, and keysIn
const std = @import("std");

/// Used as references for various `Number` constants.
pub const MAX_SAFE_INTEGER: u64 = 9007199254740991;
pub const MAX_ARRAY_INDEX: u64 = 4294967294;

pub const DefaultsError = error {
    OutOfMemory,
    InvalidIndex,
};

pub enum ObjKind: u8 {
    plain = 0,
    array = 1,
    arguments = 2,
    function = 3,
    prototype = 4,
    buffer = 5,
}

pub enum ValTag: u8 {
    undefined_val = 0,
    null_val = 1,
    bool_val = 2,
    num_val = 3,
    int_val = 4,
    str_val = 5,
    obj_val = 6,
    func_val = 7,
}

pub struct JsVal {
    tag: ValTag = .undefined_val,
    bool_data: bool = false,
    num_data: f64 = 0.0,
    int_data: i64 = 0,
    str_data: []const u8 = "",
    obj_data: (*JsObject)? = null,
    func_id: u64 = 0,

    pub static fn undef(): JsVal { return JsVal { tag: .undefined_val }; }
    pub static fn nullVal(): JsVal { return JsVal { tag: .null_val }; }
    pub static fn fromBool(b: bool): JsVal { return JsVal { tag: .bool_val, bool_data: b }; }
    pub static fn fromNum(n: f64): JsVal { return JsVal { tag: .num_val, num_data: n }; }
    pub static fn fromInt(n: i64): JsVal { return JsVal { tag: .int_val, int_data: n }; }
    pub static fn fromStr(s: []const u8): JsVal { return JsVal { tag: .str_val, str_data: s }; }
    pub static fn fromObj(o: *JsObject): JsVal { return JsVal { tag: .obj_val, obj_data: o }; }
    pub static fn fromFunc(id: u64): JsVal { return JsVal { tag: .func_val, func_id: id }; }

    pub fn isUndefined(): bool { return _.tag == .undefined_val; }
    pub fn isNull(): bool { return _.tag == .null_val; }
    pub fn isNaN(): bool { return _.tag == .num_val && std.math.isNan(_.num_data); }

    pub fn asFloat(): f64? {
        if (_.tag == .num_val) return _.num_data;
        if (_.tag == .int_val) return @floatFromInt(_.int_data);
        return null;
    }

    pub fn asObj(): (*JsObject)? {
        if (_.tag == .obj_val) return _.obj_data;
        return null;
    }
}

pub struct PropEntry {
    key: []const u8,
    value: JsVal,
    enumerable: bool = true,
}

pub struct JsObject {
    kind: ObjKind = .plain,
    props: std.ArrayListUnmanaged(PropEntry),
    proto: (*JsObject)? = null,
    is_object_proto: bool = false,
    length: usize? = null,
    alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): JsObject {
        return JsObject { props: .empty, alloc: alloc };
    }

    pub static fn initKind(alloc: std.mem.Allocator, kind: ObjKind, len_val: usize?): JsObject {
        return JsObject { kind: kind, props: .empty, length: len_val, alloc: alloc };
    }

    pub static fn initObjectProto(alloc: std.mem.Allocator): JsObject {
        return JsObject { kind: .prototype, props: .empty, is_object_proto: true, alloc: alloc };
    }

    pub fn deinit(*_) {
        _.props.deinit(_.alloc);
    }

    pub fn setProto(*_, parent: (*JsObject)?) {
        _.proto = parent;
    }

    pub fn ownIndex(key: []const u8): usize? {
        for (i of 0.._.props.items.len) {
            if (std.mem.eql(u8, _.props.items[i].key, key)) return @intCast(i);
        }
        return null;
    }

    pub fn hasOwnProperty(key: []const u8): bool {
        return _.ownIndex(key) != null;
    }

    pub fn getOwn(key: []const u8): JsVal? {
        if (idx := _.ownIndex(key)) {
            return _.props.items[idx].value;
        }
        return null;
    }

    /// Resolves property `key` along the own properties and prototype chain.
    pub fn get(key: []const u8): JsVal {
        if (val := _.getOwn(key)) return val;
        let cur = _.proto;
        let depth: usize = 0;
        while (p := cur) {
            if (depth >= 64) break;
            if (found := p.getOwn(key)) return found;
            cur = p.proto;
            depth += 1;
        }
        return JsVal.undef();
    }

    /// Sets an own enumerable property, updating in place if present.
    pub fn setOwn(*_, key: []const u8, value: JsVal): !void {
        if (idx := _.ownIndex(key)) {
            _.props.items[idx].value = value;
            return;
        }
        _.props.append(_.alloc, PropEntry {
            key: key,
            value: value,
            enumerable: true,
        }) catch return DefaultsError.OutOfMemory;
    }

    /// Sets an own non-enumerable property (e.g. prototype constructor).
    pub fn setOwnNonEnum(*_, key: []const u8, value: JsVal): !void {
        if (idx := _.ownIndex(key)) {
            _.props.items[idx].value = value;
            _.props.items[idx].enumerable = false;
            return;
        }
        _.props.append(_.alloc, PropEntry {
            key: key,
            value: value,
            enumerable: false,
        }) catch return DefaultsError.OutOfMemory;
    }

    pub fn deleteOwn(*_, key: []const u8): bool {
        if (idx := _.ownIndex(key)) {
            * = _.props.orderedRemove(idx);
            return true;
        }
        return false;
    }

    pub fn ownCount(): usize {
        return _.props.items.len;
    }
}

/// Performs a SameValueZero comparison between two values.
pub fn eq(value: JsVal, other: JsVal): bool {
    if (fa := value.asFloat()) {
        if (fb := other.asFloat()) {
            if (std.math.isNan(fa) && std.math.isNan(fb)) return true;
            return fa == fb;
        }
        return false;
    }
    if (value.tag != other.tag) return false;
    return switch (value.tag) {
        .undefined_val => true,
        .null_val => true,
        .bool_val => value.bool_data == other.bool_data,
        .str_val => std.mem.eql(u8, value.str_data, other.str_data),
        .obj_val => value.obj_data == other.obj_data,
        .func_val => value.func_id == other.func_id,
        else => false,
    };
}

/// Checks if `value` is the language type of `Object`.
pub fn isObject(value: JsVal): bool {
    return value.tag == .obj_val || value.tag == .func_val;
}

/// Checks if `value` is object-like (not null and typeof == 'object').
pub fn isObjectLike(value: JsVal): bool {
    return value.tag == .obj_val && value.obj_data != null;
}

/// Checks if `value` is classified as a `Function` object.
pub fn isFunction(value: JsVal): bool {
    if (value.tag == .func_val) return true;
    if (obj := value.asObj()) {
        return obj.kind == .function;
    }
    return false;
}

/// Checks if `value` is a valid array-like length.
pub fn isLength(value: JsVal): bool {
    if (value.tag == .int_val) {
        return value.int_data >= 0 && @as(u64, @intCast(value.int_data)) <= MAX_SAFE_INTEGER;
    }
    if (value.tag == .num_val) {
        const n = value.num_data;
        if (std.math.isNan(n) || std.math.isInf(n) || n < 0.0) return false;
        if (@floor(n) != n) return false;
        return n <= @as(f64, @floatFromInt(MAX_SAFE_INTEGER));
    }
    return false;
}

/// Checks if `value` is classified as an `arguments` object.
pub fn isArguments(value: JsVal): bool {
    if (obj := value.asObj()) {
        return obj.kind == .arguments;
    }
    return false;
}

/// Checks if `value` is array-like (not a function and has valid `length`).
pub fn isArrayLike(value: JsVal): bool {
    if (value.isNull() || value.isUndefined() || isFunction(value)) return false;
    if (value.tag == .str_val) return true;
    if (obj := value.asObj()) {
        if (len := obj.length) {
            return @as(u64, @intCast(len)) <= MAX_SAFE_INTEGER;
        }
        const len_prop = obj.get("length");
        return isLength(len_prop);
    }
    return false;
}

/// Like `isArrayLike` except it also checks if `value` is an object.
pub fn isArrayLikeObject(value: JsVal): bool {
    return isObjectLike(value) && isArrayLike(value);
}

/// Checks if `value` is a valid array-like index.
pub fn isIndex(key: []const u8, length_opt: usize?): bool {
    if (key.len == 0) return false;
    if (key.len > 1 && key[0] == '0') return false;
    const limit: u64 = if (l := length_opt) @intCast(l) else MAX_SAFE_INTEGER;
    if (limit == 0) return false;
    let parsed: u64 = 0;
    for (ch of key) {
        if (ch < '0' || ch > '9') return false;
        parsed = parsed * 10 + @as(u64, ch - '0');
        if (parsed >= limit) return false;
    }
    return parsed < limit;
}

/// Checks if `value` is likely a prototype object.
pub fn isPrototype(obj: *const JsObject): bool {
    return obj.kind == .prototype || obj.is_object_proto;
}

/// Checks if the given arguments are from an iteratee call.
pub fn isIterateeCall(value: JsVal, index: JsVal, object: JsVal): bool {
    if (!isObject(object)) return false;
    if (obj := object.asObj()) {
        if (index.tag == .int_val && index.int_data >= 0 && isArrayLike(object)) {
            let idx_buf: [32]u8 = undefined;
            const idx_str = std.fmt.bufPrint(&idx_buf, "{d}", .{index.int_data}) catch return false;
            return eq(obj.get(idx_str), value);
        }
        if (index.tag == .str_val) {
            if (obj.hasOwnProperty(index.str_data)) {
                return eq(obj.get(index.str_data), value);
            }
        }
    }
    return false;
}

/// The base implementation of `_.times` generating string index keys `0..n-1`.
pub fn baseTimesIndices(alloc: std.mem.Allocator, n: usize): ![][]u8 {
    let list: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (item of list.items) unsafe { alloc.free(item); }
        list.deinit(alloc);
    }
    for (i of 0..n) {
        const s = std.fmt.allocPrint(alloc, "{d}", .{i}) catch return DefaultsError.OutOfMemory;
        list.append(alloc, s) catch {
            unsafe { alloc.free(s); }
            return DefaultsError.OutOfMemory;
        };
    }
    return list.toOwnedSlice(alloc) catch return DefaultsError.OutOfMemory;
}

/// Frees a key list allocated by `keysIn`, `baseKeysIn`, or `arrayLikeKeys`.
pub fn freeKeyList(alloc: std.mem.Allocator, keys: [][]u8) {
    for (k of keys) unsafe { alloc.free(k); }
    unsafe { alloc.free(keys); }
}

fn containsKey(list: []const []u8, key: []const u8): bool {
    for (k of list) {
        if (std.mem.eql(u8, k, key)) return true;
    }
    return false;
}

/// Creates an array of the enumerable property names of the array-like `value`.
pub fn arrayLikeKeys(alloc: std.mem.Allocator, obj: *const JsObject, inherited: bool): ![][]u8 {
    const is_arr = obj.kind == .array;
    const is_arg = obj.kind == .arguments;
    const is_buf = obj.kind == .buffer;
    const skip_indexes = is_arr || is_arg || is_buf;
    const len_val = obj.length ?? 0;

    let result: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (item of result.items) unsafe { alloc.free(item); }
        result.deinit(alloc);
    }
    if (skip_indexes) {
        for (i of 0..len_val) {
            const idx_s = std.fmt.allocPrint(alloc, "{d}", .{i}) catch return DefaultsError.OutOfMemory;
            result.append(alloc, idx_s) catch {
                unsafe { alloc.free(idx_s); }
                return DefaultsError.OutOfMemory;
            };
        }
    }
    let cur: (*const JsObject)? = obj;
    let depth: usize = 0;
    while (node := cur) {
        if (depth >= 64) break;
        for (p of node.props.items) {
            if (!p.enumerable) continue;
            if (!inherited && depth > 0) continue;
            if (skip_indexes && (std.mem.eql(u8, p.key, "length") || isIndex(p.key, len_val))) continue;
            if (!containsKey(result.items, p.key)) {
                const dup = unsafe { alloc.dupe(u8, p.key) } catch return DefaultsError.OutOfMemory;
                result.append(alloc, dup) catch {
                    unsafe { alloc.free(dup); }
                    return DefaultsError.OutOfMemory;
                };
            }
        }
        if (!inherited) break;
        cur = node.proto;
        depth += 1;
    }
    return result.toOwnedSlice(alloc) catch return DefaultsError.OutOfMemory;
}

/// Collects all own and inherited enumerable property names of `object`.
pub fn nativeKeysIn(alloc: std.mem.Allocator, obj: *const JsObject): ![][]u8 {
    let result: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (item of result.items) unsafe { alloc.free(item); }
        result.deinit(alloc);
    }
    let cur: (*const JsObject)? = obj;
    let depth: usize = 0;
    while (node := cur) {
        if (depth >= 64) break;
        for (p of node.props.items) {
            if (!p.enumerable) continue;
            if (!containsKey(result.items, p.key)) {
                const dup = unsafe { alloc.dupe(u8, p.key) } catch return DefaultsError.OutOfMemory;
                result.append(alloc, dup) catch {
                    unsafe { alloc.free(dup); }
                    return DefaultsError.OutOfMemory;
                };
            }
        }
        cur = node.proto;
        depth += 1;
    }
    return result.toOwnedSlice(alloc) catch return DefaultsError.OutOfMemory;
}

/// The base implementation of `_.keysIn`, skipping `constructor` on prototypes.
pub fn baseKeysIn(alloc: std.mem.Allocator, obj: *const JsObject): ![][]u8 {
    const is_proto = isPrototype(obj);
    let result: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (item of result.items) unsafe { alloc.free(item); }
        result.deinit(alloc);
    }
    const all_keys = try nativeKeysIn(alloc, obj);
    defer freeKeyList(alloc, all_keys);
    for (k of all_keys) {
        if (std.mem.eql(u8, k, "constructor") && (is_proto || !obj.hasOwnProperty(k))) {
            continue;
        }
        const dup = unsafe { alloc.dupe(u8, k) } catch return DefaultsError.OutOfMemory;
        result.append(alloc, dup) catch {
            unsafe { alloc.free(dup); }
            return DefaultsError.OutOfMemory;
        };
    }
    return result.toOwnedSlice(alloc) catch return DefaultsError.OutOfMemory;
}

/// Creates an array of the own and inherited enumerable property names of `object`.
pub fn keysIn(alloc: std.mem.Allocator, obj: *const JsObject): ![][]u8 {
    const is_arr_like = if (obj.kind == .function) false else if (len := obj.length) @as(u64, @intCast(len)) <= MAX_SAFE_INTEGER else isLength(obj.get("length"));
    if (is_arr_like) {
        return arrayLikeKeys(alloc, obj, true);
    }
    return baseKeysIn(alloc, obj);
}
