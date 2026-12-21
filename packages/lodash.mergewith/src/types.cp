// lodash.mergewith mutable JavaScript value model, type tags, predicates, and MergeArena
const std = @import("std");

pub const LARGE_ARRAY_SIZE: usize = 200;
pub const MAX_SAFE_INTEGER: u64 = 9007199254740991;
pub const HASH_UNDEFINED: []const u8 = "__lodash_hash_undefined__";

pub enum JsTag {
    undefined_tag,
    null_tag,
    bool_tag,
    number_tag,
    string_tag,
    symbol_tag,
    date_tag,
    regexp_tag,
    error_tag,
    func_tag,
    gen_tag,
    array_tag,
    args_tag,
    object_tag,
    map_tag,
    set_tag,
    buffer_tag,
    array_buffer_tag,
    data_view_tag,
    int8_array_tag,
    uint8_array_tag,
    uint8_clamped_array_tag,
    int16_array_tag,
    uint16_array_tag,
    int32_array_tag,
    uint32_array_tag,
    float32_array_tag,
    float64_array_tag,
}

pub fn getTagString(tag: JsTag): []const u8 {
    return switch (tag) {
        .undefined_tag => "[object Undefined]",
        .null_tag => "[object Null]",
        .bool_tag => "[object Boolean]",
        .number_tag => "[object Number]",
        .string_tag => "[object String]",
        .symbol_tag => "[object Symbol]",
        .date_tag => "[object Date]",
        .regexp_tag => "[object RegExp]",
        .error_tag => "[object Error]",
        .func_tag => "[object Function]",
        .gen_tag => "[object GeneratorFunction]",
        .array_tag => "[object Array]",
        .args_tag => "[object Arguments]",
        .object_tag => "[object Object]",
        .map_tag => "[object Map]",
        .set_tag => "[object Set]",
        .buffer_tag => "[object Uint8Array]",
        .array_buffer_tag => "[object ArrayBuffer]",
        .data_view_tag => "[object DataView]",
        .int8_array_tag => "[object Int8Array]",
        .uint8_array_tag => "[object Uint8Array]",
        .uint8_clamped_array_tag => "[object Uint8ClampedArray]",
        .int16_array_tag => "[object Int16Array]",
        .uint16_array_tag => "[object Uint16Array]",
        .int32_array_tag => "[object Int32Array]",
        .uint32_array_tag => "[object Uint32Array]",
        .float32_array_tag => "[object Float32Array]",
        .float64_array_tag => "[object Float64Array]",
    };
}

pub fn isTypedArrayTag(tag: JsTag): bool {
    return switch (tag) {
        .int8_array_tag,
        .uint8_array_tag,
        .uint8_clamped_array_tag,
        .int16_array_tag,
        .uint16_array_tag,
        .int32_array_tag,
        .uint32_array_tag,
        .float32_array_tag,
        .float64_array_tag,
        => true,
        else => false,
    };
}

pub struct JsRegExp {
    pub source: []const u8,
    pub flags: []const u8,

    pub static fn init(source: []const u8, flags: []const u8): JsRegExp {
        return JsRegExp { source: source, flags: flags };
    }
}

pub struct JsTypedArray {
    pub tag: JsTag,
    pub bytes: []u8,

    pub static fn init(tag: JsTag, bytes: []u8): JsTypedArray {
        return JsTypedArray { tag: tag, bytes: bytes };
    }
}

pub struct JsProp {
    pub key: []const u8,
    pub val: *JsValue,
    pub enumerable: bool,
    pub is_symbol: bool,
    pub is_inherited: bool,

    pub static fn named(key: []const u8, val: *JsValue): JsProp {
        return JsProp {
            key: key,
            val: val,
            enumerable: true,
            is_symbol: false,
            is_inherited: false,
        };
    }

    pub static fn inherited(key: []const u8, val: *JsValue): JsProp {
        return JsProp {
            key: key,
            val: val,
            enumerable: true,
            is_symbol: false,
            is_inherited: true,
        };
    }

    pub static fn hidden(key: []const u8, val: *JsValue): JsProp {
        return JsProp {
            key: key,
            val: val,
            enumerable: false,
            is_symbol: false,
            is_inherited: false,
        };
    }
}

/// Mutable JS object with own and optional inherited properties.
pub struct JsObject {
    pub props: std.ArrayListUnmanaged(JsProp),
    pub proto_id: u64,
    pub is_plain: bool,
    pub is_prototype_obj: bool,

    pub static fn emptyPlain(): JsObject {
        return JsObject {
            props: std.ArrayListUnmanaged(JsProp).empty,
            proto_id: 0,
            is_plain: true,
            is_prototype_obj: false,
        };
    }

    pub static fn withProto(proto_id: u64, is_plain: bool): JsObject {
        return JsObject {
            props: std.ArrayListUnmanaged(JsProp).empty,
            proto_id: proto_id,
            is_plain: is_plain,
            is_prototype_obj: false,
        };
    }

    pub fn findProp(key: []const u8): JsProp? {
        for (i of 0.._.props.items.len) {
            if (!_.props.items[i].is_symbol && std.mem.eql(u8, _.props.items[i].key, key)) {
                return _.props.items[i];
            }
        }
        return null;
    }

    pub fn findPropMut(*_, key: []const u8): (*JsProp)? {
        for (i of 0.._.props.items.len) {
            if (!_.props.items[i].is_symbol && std.mem.eql(u8, _.props.items[i].key, key)) {
                return &_.props.items[i];
            }
        }
        return null;
    }

    pub fn get(key: []const u8): (*JsValue)? {
        if (p := _.findProp(key)) return p.val;
        return null;
    }

    pub fn set(*_, alloc: std.mem.Allocator, key: []const u8, val: *JsValue): !void {
        if (p := _.findPropMut(key)) {
            p.val = val;
            p.is_inherited = false;
            return;
        }
        const key_dup = try unsafe { alloc.dupe(u8, key) };
        try _.props.append(alloc, JsProp.named(key_dup, val));
    }

    pub fn len(): usize {
        return _.props.items.len;
    }
}

/// Mutable JS array backed by `ArrayListUnmanaged(*JsValue)`.
pub struct JsArray {
    pub items: std.ArrayListUnmanaged(*JsValue),

    pub static fn empty(): JsArray {
        return JsArray { items: std.ArrayListUnmanaged(*JsValue).empty };
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn get(idx: usize): (*JsValue)? {
        if (idx >= _.items.items.len) return null;
        return _.items.items[idx];
    }

    pub fn set(*_, alloc: std.mem.Allocator, idx: usize, val: *JsValue, undef_val: *JsValue): !void {
        while (_.items.items.len <= idx) {
            try _.items.append(alloc, undef_val);
        }
        _.items.items[idx] = val;
    }
}

pub union(enum) JsValue {
    undefined_val: void,
    null_val: void,
    bool_val: bool,
    num_val: f64,
    int_val: i64,
    str_val: []const u8,
    sym_val: u64,
    date_ms: f64,
    regexp_val: JsRegExp,
    func_id: u64,
    array_val: JsArray,
    args_val: JsArray,
    object_val: JsObject,
    buffer_val: []u8,
    array_buffer_val: []u8,
    typed_array_val: JsTypedArray,

    pub static fn undef(): JsValue { return .undefined_val; }
    pub static fn nullVal(): JsValue { return .null_val; }
    pub static fn fromBool(b: bool): JsValue { return JsValue { bool_val: b }; }
    pub static fn fromNum(n: f64): JsValue { return JsValue { num_val: n }; }
    pub static fn fromInt(n: i64): JsValue { return JsValue { int_val: n }; }
    pub static fn fromStr(s: []const u8): JsValue { return JsValue { str_val: s }; }
    pub static fn fromSym(id: u64): JsValue { return JsValue { sym_val: id }; }
    pub static fn fromDate(ms: f64): JsValue { return JsValue { date_ms: ms }; }
    pub static fn fromRegExp(source: []const u8, flags: []const u8): JsValue {
        return JsValue { regexp_val: JsRegExp.init(source, flags) };
    }
    pub static fn fromFunc(id: u64): JsValue { return JsValue { func_id: id }; }
    pub static fn fromArray(arr: JsArray): JsValue { return JsValue { array_val: arr }; }
    pub static fn fromArgs(arr: JsArray): JsValue { return JsValue { args_val: arr }; }
    pub static fn fromObject(obj: JsObject): JsValue { return JsValue { object_val: obj }; }
    pub static fn fromBuffer(bytes: []u8): JsValue { return JsValue { buffer_val: bytes }; }
    pub static fn fromArrayBuffer(bytes: []u8): JsValue { return JsValue { array_buffer_val: bytes }; }
    pub static fn fromTypedArray(ta: JsTypedArray): JsValue { return JsValue { typed_array_val: ta }; }

    pub fn isUndefined(): bool {
        return switch (_) {
            .undefined_val => true,
            else => false,
        };
    }

    pub fn isNull(): bool {
        return switch (_) {
            .null_val => true,
            else => false,
        };
    }

    pub fn asFloat(): f64? {
        return switch (_) {
            .num_val => |n| n,
            .int_val => |i| @floatFromInt(i),
            else => null,
        };
    }
}

pub fn baseGetTag(value: *const JsValue): JsTag {
    return switch (value.*) {
        .undefined_val => .undefined_tag,
        .null_val => .null_tag,
        .bool_val => .bool_tag,
        .num_val, .int_val => .number_tag,
        .str_val => .string_tag,
        .sym_val => .symbol_tag,
        .date_ms => .date_tag,
        .regexp_val => .regexp_tag,
        .func_id => .func_tag,
        .array_val => .array_tag,
        .args_val => .args_tag,
        .object_val => .object_tag,
        .buffer_val => .buffer_tag,
        .array_buffer_val => .array_buffer_tag,
        .typed_array_val => |ta| ta.tag,
    };
}

pub fn isObject(value: *const JsValue): bool {
    return switch (value.*) {
        .undefined_val, .null_val, .bool_val, .num_val, .int_val, .str_val, .sym_val => false,
        else => true,
    };
}

pub fn isObjectLike(value: *const JsValue): bool {
    return switch (value.*) {
        .undefined_val, .null_val, .bool_val, .num_val, .int_val, .str_val, .sym_val, .func_id => false,
        else => true,
    };
}

pub fn isPlainObject(value: *const JsValue): bool {
    return switch (value.*) {
        .object_val => |obj| obj.is_plain,
        else => false,
    };
}

pub fn isArray(value: *const JsValue): bool {
    return switch (value.*) {
        .array_val => true,
        else => false,
    };
}

pub fn isBuffer(value: *const JsValue): bool {
    return switch (value.*) {
        .buffer_val => true,
        else => false,
    };
}

pub fn isFunction(value: *const JsValue): bool {
    return switch (value.*) {
        .func_id => true,
        else => false,
    };
}

pub fn isArguments(value: *const JsValue): bool {
    return switch (value.*) {
        .args_val => true,
        else => false,
    };
}

pub fn isTypedArray(value: *const JsValue): bool {
    return switch (value.*) {
        .typed_array_val => |ta| isTypedArrayTag(ta.tag),
        else => false,
    };
}

pub fn isPrototype(value: *const JsValue): bool {
    return switch (value.*) {
        .object_val => |obj| obj.is_prototype_obj,
        else => false,
    };
}

pub fn isLength(n: u64): bool {
    return n <= MAX_SAFE_INTEGER;
}

pub fn isArrayLike(value: *const JsValue): bool {
    return switch (value.*) {
        .array_val, .args_val, .str_val, .buffer_val, .typed_array_val => true,
        else => false,
    };
}

pub fn isArrayLikeObject(value: *const JsValue): bool {
    return isObjectLike(value) && isArrayLike(value);
}

pub fn isIndex(key: []const u8, length: u64): bool {
    if (key.len == 0) return false;
    const limit = if (length == 0) MAX_SAFE_INTEGER else length;
    let acc: u64 = 0;
    for (ch of key) {
        if (ch < '0' || ch > '9') return false;
        acc = acc * 10 + @as(u64, ch - '0');
        if (acc >= limit) return false;
    }
    if (key.len > 1 && key[0] == '0') return false;
    return acc < limit;
}

/// SameValueZero equality (`_.eq`).
pub fn eq(value: *const JsValue, other: *const JsValue): bool {
    const same_ptr = unsafe { @intFromPtr(value) == @intFromPtr(other) };
    if (same_ptr) return true;
    switch (value.*) {
        .undefined_val => return other.* == .undefined_val,
        .null_val => return other.* == .null_val,
        .bool_val => |a| return other.* == .bool_val && other.bool_val == a,
        .int_val => |a| {
            return switch (other.*) {
                .int_val => |b| a == b,
                .num_val => |b| !std.math.isNan(b) && @as(f64, @floatFromInt(a)) == b,
                else => false,
            };
        },
        .num_val => |a| {
            return switch (other.*) {
                .num_val => |b| (std.math.isNan(a) && std.math.isNan(b)) || a == b,
                .int_val => |b| !std.math.isNan(a) && a == @as(f64, @floatFromInt(b)),
                else => false,
            };
        },
        .str_val => |a| return other.* == .str_val && std.mem.eql(u8, a, other.str_val),
        .sym_val => |a| return other.* == .sym_val && a == other.sym_val,
        .func_id => |a| return other.* == .func_id && a == other.func_id,
        else => return false,
    }
}

pub fn isKeyable(value: *const JsValue): bool {
    return switch (value.*) {
        .str_val, .num_val, .int_val, .sym_val, .bool_val, .null_val, .undefined_val => true,
        else => false,
    };
}

pub fn ptrKey(ptr: *const JsValue): usize {
    return unsafe { @intFromPtr(ptr) };
}

pub fn identity(val: *JsValue): *JsValue {
    return val;
}

pub fn stubFalse(): bool {
    return false;
}

/// Arena allocator helper for constructing and mutating `JsValue` trees during `mergeWith`.
pub struct MergeArena {
    pub arena: std.heap.ArenaAllocator,

    pub static fn init(child_allocator: std.mem.Allocator): MergeArena {
        return MergeArena { arena: std.heap.ArenaAllocator.init(child_allocator) };
    }

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn allocator(*_): std.mem.Allocator {
        return _.arena.allocator();
    }

    pub fn allocValue(*_, val: JsValue): !*JsValue {
        let ptr = try _.arena.allocator().create(JsValue);
        ptr.* = val;
        return ptr;
    }

    pub fn undef(*_): !*JsValue { return try _.allocValue(JsValue.undef()); }
    pub fn nullVal(*_): !*JsValue { return try _.allocValue(JsValue.nullVal()); }
    pub fn boolean(*_, b: bool): !*JsValue { return try _.allocValue(JsValue.fromBool(b)); }
    pub fn number(*_, n: f64): !*JsValue { return try _.allocValue(JsValue.fromNum(n)); }
    pub fn intVal(*_, n: i64): !*JsValue { return try _.allocValue(JsValue.fromInt(n)); }
    pub fn str(*_, s: []const u8): !*JsValue {
        const dup = try _.arena.allocator().dupe(u8, s);
        return try _.allocValue(JsValue.fromStr(dup));
    }
    pub fn func(*_, id: u64): !*JsValue { return try _.allocValue(JsValue.fromFunc(id)); }

    pub fn array(*_, items: []const *JsValue): !*JsValue {
        let arr = JsArray.empty();
        try arr.items.appendSlice(_.arena.allocator(), items);
        return try _.allocValue(JsValue.fromArray(arr));
    }

    pub fn argsObj(*_, items: []const *JsValue): !*JsValue {
        let arr = JsArray.empty();
        try arr.items.appendSlice(_.arena.allocator(), items);
        return try _.allocValue(JsValue.fromArgs(arr));
    }

    pub fn object(*_, props: []const JsProp): !*JsValue {
        let obj = JsObject.emptyPlain();
        for (p of props) {
            const k = try _.arena.allocator().dupe(u8, p.key);
            try obj.props.append(_.arena.allocator(), JsProp {
                key: k,
                val: p.val,
                enumerable: p.enumerable,
                is_symbol: p.is_symbol,
                is_inherited: p.is_inherited,
            });
        }
        return try _.allocValue(JsValue.fromObject(obj));
    }

    pub fn buffer(*_, bytes: []const u8): !*JsValue {
        const copy = try _.arena.allocator().dupe(u8, bytes);
        return try _.allocValue(JsValue.fromBuffer(copy));
    }

    pub fn typedArray(*_, tag: JsTag, bytes: []const u8): !*JsValue {
        const copy = try _.arena.allocator().dupe(u8, bytes);
        return try _.allocValue(JsValue.fromTypedArray(JsTypedArray.init(tag, copy)));
    }
}
