// lodash.groupby core value types, tags, and SameValueZero predicates
const std = @import("std");

pub const COMPARE_PARTIAL_FLAG: u8 = 1;
pub const COMPARE_UNORDERED_FLAG: u8 = 2;
pub const LARGE_ARRAY_SIZE: usize = 200;
pub const MAX_MEMOIZE_SIZE: usize = 500;
pub const MAX_SAFE_INTEGER: u64 = 9007199254740991;
pub const HASH_UNDEFINED: []const u8 = "__lodash_hash_undefined__";

pub enum JsTag {
    undefined_tag,
    null_tag,
    args_tag,
    array_tag,
    bool_tag,
    date_tag,
    error_tag,
    func_tag,
    map_tag,
    number_tag,
    object_tag,
    regexp_tag,
    set_tag,
    string_tag,
    symbol_tag,
    array_buffer_tag,
    data_view_tag,
    float32_tag,
    float64_tag,
    int8_tag,
    int16_tag,
    int32_tag,
    uint8_tag,
    uint8_clamped_tag,
    uint16_tag,
    uint32_tag,
}

pub fn getTagString(tag: JsTag): []const u8 {
    return switch (tag) {
        .undefined_tag => "[object Undefined]",
        .null_tag => "[object Null]",
        .args_tag => "[object Arguments]",
        .array_tag => "[object Array]",
        .bool_tag => "[object Boolean]",
        .date_tag => "[object Date]",
        .error_tag => "[object Error]",
        .func_tag => "[object Function]",
        .map_tag => "[object Map]",
        .number_tag => "[object Number]",
        .object_tag => "[object Object]",
        .regexp_tag => "[object RegExp]",
        .set_tag => "[object Set]",
        .string_tag => "[object String]",
        .symbol_tag => "[object Symbol]",
        .array_buffer_tag => "[object ArrayBuffer]",
        .data_view_tag => "[object DataView]",
        .float32_tag => "[object Float32Array]",
        .float64_tag => "[object Float64Array]",
        .int8_tag => "[object Int8Array]",
        .int16_tag => "[object Int16Array]",
        .int32_tag => "[object Int32Array]",
        .uint8_tag => "[object Uint8Array]",
        .uint8_clamped_tag => "[object Uint8ClampedArray]",
        .uint16_tag => "[object Uint16Array]",
        .uint32_tag => "[object Uint32Array]",
    };
}

pub fn isTypedArrayTag(tag: JsTag): bool {
    return switch (tag) {
        .float32_tag, .float64_tag, .int8_tag, .int16_tag, .int32_tag,
        .uint8_tag, .uint8_clamped_tag, .uint16_tag, .uint32_tag => true,
        else => false,
    };
}

pub struct JsRegExp {
    pub source: []const u8,
    pub flags: []const u8,
    pub global: bool = false,
    pub ignore_case: bool = false,
    pub multiline: bool = false,

    pub static fn init(source: []const u8, flags: []const u8): JsRegExp {
        let g = false;
        let ic = false;
        let m = false;
        for (ch of flags) {
            if (ch == 'g') g = true;
            if (ch == 'i') ic = true;
            if (ch == 'm') m = true;
        }
        return JsRegExp { source: source, flags: flags, global: g, ignore_case: ic, multiline: m };
    }

    pub fn eql(other: JsRegExp): bool {
        return std.mem.eql(u8, _.source, other.source) && std.mem.eql(u8, _.flags, other.flags);
    }
}

pub struct JsErrorObj {
    pub name: []const u8,
    pub msg: []const u8,

    pub static fn init(name: []const u8, msg: []const u8): JsErrorObj {
        return JsErrorObj { name: name, msg: msg };
    }

    pub fn eql(other: JsErrorObj): bool {
        return std.mem.eql(u8, _.name, other.name) && std.mem.eql(u8, _.msg, other.msg);
    }
}

pub struct JsTypedArray {
    pub tag: JsTag,
    pub bytes: []const u8,
    pub byte_offset: usize = 0,
    pub byte_length: usize = 0,

    pub static fn init(tag: JsTag, bytes: []const u8): JsTypedArray {
        return JsTypedArray { tag: tag, bytes: bytes, byte_offset: 0, byte_length: bytes.len };
    }

    pub static fn view(tag: JsTag, bytes: []const u8, offset: usize, length: usize): JsTypedArray {
        return JsTypedArray { tag: tag, bytes: bytes, byte_offset: offset, byte_length: length };
    }

    pub fn activeSlice(): []const u8 {
        const end = @min(_.byte_offset + _.byte_length, _.bytes.len);
        if (_.byte_offset >= end) return _.bytes[0..0];
        return _.bytes[_.byte_offset..end];
    }

    pub fn eql(other: JsTypedArray): bool {
        if (_.tag != other.tag) return false;
        if (_.byte_length != other.byte_length) return false;
        return std.mem.eql(u8, _.activeSlice(), other.activeSlice());
    }
}

pub struct JsProp {
    pub key: []const u8,
    pub val: *const JsValue,
    pub is_symbol: bool = false,
    pub symbol_id: u64 = 0,
    pub enumerable: bool = true,

    pub static fn named(key: []const u8, val: *const JsValue): JsProp {
        return JsProp { key: key, val: val, is_symbol: false, symbol_id: 0, enumerable: true };
    }

    pub static fn sym(symbol_id: u64, val: *const JsValue): JsProp {
        return JsProp { key: "", val: val, is_symbol: true, symbol_id: symbol_id, enumerable: true };
    }

    pub static fn hidden(key: []const u8, val: *const JsValue): JsProp {
        return JsProp { key: key, val: val, is_symbol: false, symbol_id: 0, enumerable: false };
    }

    pub fn sameKey(other: JsProp): bool {
        if (_.is_symbol != other.is_symbol) return false;
        if (_.is_symbol) return _.symbol_id == other.symbol_id;
        return std.mem.eql(u8, _.key, other.key);
    }
}

pub struct JsMapEntry {
    pub key: *const JsValue,
    pub val: *const JsValue,
}

pub struct JsObject {
    pub id: u64 = 0,
    pub ctor_id: u64 = 0,
    pub is_plain: bool = true,
    pub is_proto: bool = false,
    pub props: []const JsProp,

    pub static fn plain(props: []const JsProp): JsObject {
        return JsObject { id: 0, ctor_id: 0, is_plain: true, is_proto: false, props: props };
    }

    pub static fn withCtor(ctor_id: u64, props: []const JsProp): JsObject {
        return JsObject { id: 0, ctor_id: ctor_id, is_plain: false, is_proto: false, props: props };
    }

    pub fn findProp(key: []const u8): JsProp? {
        for (i of 0.._.props.len) {
            if (!_.props[i].is_symbol && std.mem.eql(u8, _.props[i].key, key)) {
                return _.props[i];
            }
        }
        return null;
    }

    pub fn findSymbol(symbol_id: u64): JsProp? {
        for (i of 0.._.props.len) {
            if (_.props[i].is_symbol && _.props[i].symbol_id == symbol_id) {
                return _.props[i];
            }
        }
        return null;
    }

    pub fn enumerableCount(): usize {
        let n: usize = 0;
        for (p of _.props) {
            if (p.enumerable) n += 1;
        }
        return n;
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
    err_val: JsErrorObj,
    func_id: u64,
    array_val: []const *const JsValue,
    args_val: []const *const JsValue,
    object_val: JsObject,
    map_val: []const JsMapEntry,
    set_val: []const *const JsValue,
    buffer_val: []const u8,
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
    pub static fn fromErr(name: []const u8, msg: []const u8): JsValue {
        return JsValue { err_val: JsErrorObj.init(name, msg) };
    }
    pub static fn fromFunc(id: u64): JsValue { return JsValue { func_id: id }; }
    pub static fn fromArray(items: []const *const JsValue): JsValue { return JsValue { array_val: items }; }
    pub static fn fromArgs(items: []const *const JsValue): JsValue { return JsValue { args_val: items }; }
    pub static fn fromObject(obj: JsObject): JsValue { return JsValue { object_val: obj }; }
    pub static fn fromMap(entries: []const JsMapEntry): JsValue { return JsValue { map_val: entries }; }
    pub static fn fromSet(items: []const *const JsValue): JsValue { return JsValue { set_val: items }; }
    pub static fn fromBuffer(bytes: []const u8): JsValue { return JsValue { buffer_val: bytes }; }
    pub static fn fromTypedArray(ta: JsTypedArray): JsValue { return JsValue { typed_array_val: ta }; }

    pub fn asFloat(): f64? {
        return switch (_) {
            .num_val => |n| n,
            .int_val => |i| @floatFromInt(i),
            else => null,
        };
    }

    pub fn isNaN(): bool {
        return switch (_) {
            .num_val => |n| std.math.isNan(n),
            else => false,
        };
    }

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
        .err_val => .error_tag,
        .func_id => .func_tag,
        .array_val => .array_tag,
        .args_val => .args_tag,
        .object_val => .object_tag,
        .map_val => .map_tag,
        .set_val => .set_tag,
        .buffer_val => .uint8_tag,
        .typed_array_val => |ta| ta.tag,
    };
}

pub fn isObject(value: *const JsValue): bool {
    return switch (value.*) {
        .date_ms, .regexp_val, .err_val, .func_id, .array_val, .args_val,
        .object_val, .map_val, .set_val, .buffer_val, .typed_array_val => true,
        else => false,
    };
}

pub fn isObjectLike(value: *const JsValue): bool {
    return switch (value.*) {
        .date_ms, .regexp_val, .err_val, .array_val, .args_val,
        .object_val, .map_val, .set_val, .buffer_val, .typed_array_val => true,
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

pub fn isSymbol(value: *const JsValue): bool {
    return switch (value.*) {
        .sym_val => true,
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
        .object_val => |obj| obj.is_proto,
        else => false,
    };
}

pub fn isLength(value: u64): bool {
    return value <= MAX_SAFE_INTEGER;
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

pub fn isIndex(key: []const u8, max_len: usize): bool {
    if (key.len == 0) return false;
    let acc: usize = 0;
    for (ch of key) {
        if (ch < '0' || ch > '9') return false;
        acc = acc * 10 + @as(usize, ch - '0');
        if (acc >= max_len) return false;
    }
    return true;
}

/// SameValueZero comparison for primitives and reference identity for objects.
pub fn eq(value: *const JsValue, other: *const JsValue): bool {
    if (value == other) return true;
    if (fa := value.asFloat()) {
        if (fb := other.asFloat()) {
            if (std.math.isNan(fa) && std.math.isNan(fb)) return true;
            return fa == fb;
        }
        return false;
    }
    return switch (value.*) {
        .undefined_val => other.isUndefined(),
        .null_val => other.isNull(),
        .bool_val => |a| switch (other.*) { .bool_val => |b| a == b, else => false },
        .str_val => |a| switch (other.*) { .str_val => |b| std.mem.eql(u8, a, b), else => false },
        .sym_val => |a| switch (other.*) { .sym_val => |b| a == b, else => false },
        .func_id => |a| switch (other.*) { .func_id => |b| a == b, else => false },
        else => false,
    };
}

pub fn isStrictComparable(value: *const JsValue): bool {
    if (isObject(value)) return false;
    if (value.isNaN()) return false;
    return true;
}

pub fn isKeyable(value: *const JsValue): bool {
    return switch (value.*) {
        .str_val, .num_val, .int_val, .bool_val, .sym_val, .null_val, .undefined_val => true,
        else => false,
    };
}

pub fn ptrKey(p: *const JsValue): usize {
    return unsafe { @intFromPtr(p) };
}

pub fn identity(value: *const JsValue): *const JsValue {
    return value;
}
