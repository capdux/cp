// msgpackr core types, constants, options, Value DOM, and IEEE-754 float32 rounding
const std = @import("std");
import { bytesEq, readU16BE, readU32BE, readU64BE, writeU16BE, writeU32BE, writeU64BE } from "cap:bin";

pub const NEVER: u8 = 0;
pub const ALWAYS: u8 = 1;
pub const DECIMAL_ROUND: u8 = 3;
pub const DECIMAL_FIT: u8 = 4;

pub const FLOAT32_OPTIONS = struct {
    pub const NEVER: u8 = 0;
    pub const ALWAYS: u8 = 1;
    pub const DECIMAL_ROUND: u8 = 3;
    pub const DECIMAL_FIT: u8 = 4;
};

pub const REUSE_BUFFER_MODE: u32 = 512;
pub const RESET_BUFFER_MODE: u32 = 1024;
pub const RESERVE_START_SPACE: u32 = 2048;
pub const DEFAULT_MAX_INCOMPLETE_BUFFER_SIZE: usize = 0x4000000;
pub const MAX_DEPTH: usize = 16384;
pub const C1_TOKEN: u8 = 0xc1;

// MessagePack & msgpackr extension type codes
pub const TIMESTAMP_EXT_TYPE: i8 = -1;
pub const UNDEFINED_EXT_TYPE: i8 = 0;
pub const BIGINT_EXT_TYPE: i8 = 0x42; // 'B'
pub const BUNDLED_STRINGS_EXT_TYPE: i8 = 0x62; // 'b'
pub const ERROR_EXT_TYPE: i8 = 0x65; // 'e'
pub const REF_DEF_EXT_TYPE: i8 = 0x69; // 'i'
pub const MAP_EXT_TYPE: i8 = 0x6d; // 'm'
pub const REF_EXT_TYPE: i8 = 0x70; // 'p'
pub const RECORD_EXT_TYPE: i8 = 0x72; // 'r'
pub const SET_EXT_TYPE: i8 = 0x73; // 's'
pub const REGEXP_EXT_TYPE: i8 = 0x78; // 'x'

pub const isNativeAccelerationEnabled: bool = true;

pub err MsgpackrError {
    UnexpectedEnd,
    InvalidToken,
    MaxDepthExceeded,
    MaxIncompleteBufferExceeded,
    InvalidUtf8,
    InvalidExtension,
    InvalidRecordId,
    UnsupportedType,
    BufferTooSmall,
    TrailingBytes,
    IntegerOverflow,
    InvalidTimestamp,
    InvalidChunk,
    StructureLimitExceeded,
    OutOfMemory,
}

pub enum Int64Mode {
    BigInt,
    Number,
    String,
}

pub struct Options {
    pub use_float32: u8 = NEVER;
    pub use_records: bool = true;
    pub more_types: bool = true;
    pub sequential: bool = false;
    pub max_incomplete_buffer_size: usize = DEFAULT_MAX_INCOMPLETE_BUFFER_SIZE;
    pub structured_clone: bool = false;
    pub maps_as_objects: bool = true;
    pub variable_map_size: bool = false;
    pub copy_buffers: bool = false;
    pub bundle_strings: bool = false;
    pub use_timestamp32: bool = false;
    pub large_bigint_to_float: bool = false;
    pub large_bigint_to_string: bool = false;
    pub use_bigint_extension: bool = false;
    pub encode_undefined_as_nil: bool = false;
    pub max_shared_structures: usize = 64;
    pub max_own_structures: usize = 32;
    pub int64_as_type: Int64Mode = Int64Mode.BigInt;
    pub max_depth: usize = MAX_DEPTH;
    pub initial_buffer_size: usize = 8192;

    pub fn withSequential(): Options {
        return Options {
            use_float32: _.use_float32,
            use_records: _.use_records,
            more_types: _.more_types,
            sequential: true,
            max_incomplete_buffer_size: _.max_incomplete_buffer_size,
            structured_clone: _.structured_clone,
            maps_as_objects: _.maps_as_objects,
            variable_map_size: _.variable_map_size,
            copy_buffers: _.copy_buffers,
            bundle_strings: _.bundle_strings,
            use_timestamp32: _.use_timestamp32,
            large_bigint_to_float: _.large_bigint_to_float,
            large_bigint_to_string: _.large_bigint_to_string,
            use_bigint_extension: _.use_bigint_extension,
            encode_undefined_as_nil: _.encode_undefined_as_nil,
            max_shared_structures: _.max_shared_structures,
            max_own_structures: _.max_own_structures,
            int64_as_type: _.int64_as_type,
            max_depth: _.max_depth,
            initial_buffer_size: _.initial_buffer_size,
        };
    }
}

pub struct UnpackOptions {
    pub start: usize = 0;
    pub end: usize? = null;
    pub lazy: bool = false;
}

pub struct Timestamp {
    pub seconds: i64 = 0;
    pub nanoseconds: u32 = 0;

    pub static fn init(seconds: i64, nanoseconds: u32): Timestamp {
        return Timestamp { seconds: seconds, nanoseconds: nanoseconds };
    }

    pub static fn fromMillis(ms: i64): Timestamp {
        const secs = @divFloor(ms, 1000);
        const rem = @mod(ms, 1000);
        return Timestamp {
            seconds: secs,
            nanoseconds: @intCast(rem * 1_000_000),
        };
    }

    pub fn toMillis(): i64 {
        return _.seconds * 1000 + @as(i64, @intCast(_.nanoseconds / 1_000_000));
    }

    pub fn eql(other: Timestamp): bool {
        return _.seconds == other.seconds && _.nanoseconds == other.nanoseconds;
    }

    pub fn canEncode32(): bool {
        return _.nanoseconds == 0 && _.seconds >= 0 && _.seconds <= 0xFFFFFFFF;
    }

    pub fn canEncode64(): bool {
        return _.seconds >= 0 && _.seconds <= 0x3FFFFFFFF && _.nanoseconds < 1_000_000_000;
    }
}

pub struct ExtValue {
    pub ext_type: i8;
    pub data: []const u8;
}

pub struct RegExpValue {
    pub pattern: []const u8;
    pub flags: []const u8;
}

pub struct ErrorValue {
    pub name: []const u8;
    pub msg: []const u8;
}

pub enum ValueKind {
    Nil,
    Undefined,
    Bool,
    Int,
    Uint,
    Float32,
    Float64,
    BigInt,
    Str,
    Bin,
    Array,
    Map,
    Ext,
    Timestamp,
    Set,
    RegExp,
    ErrorVal,
    C1,
}

pub struct MapEntry {
    pub key: Value;
    pub val: Value;
}

pub struct Value {
    pub kind: ValueKind = ValueKind.Nil;
    pub bool_val: bool = false;
    pub int_val: i64 = 0;
    pub uint_val: u64 = 0;
    pub float32_val: f32 = 0.0;
    pub float64_val: f64 = 0.0;
    pub bigint_val: i128 = 0;
    pub bytes_val: []const u8 = "";
    pub array_val: []Value = &[];
    pub map_val: []MapEntry = &[];
    pub ext_type: i8 = 0;
    pub timestamp_val: Timestamp = Timestamp {};
    pub regexp_flags: []const u8 = "";
    pub err_name: []const u8 = "";

    pub static fn nil(): Value {
        return Value { kind: ValueKind.Nil };
    }

    pub static fn undef(): Value {
        return Value { kind: ValueKind.Undefined };
    }

    pub static fn c1(): Value {
        return Value { kind: ValueKind.C1 };
    }

    pub static fn fromBool(v: bool): Value {
        return Value { kind: ValueKind.Bool, bool_val: v };
    }

    pub static fn fromInt(v: i64): Value {
        return Value { kind: ValueKind.Int, int_val: v };
    }

    pub static fn fromUint(v: u64): Value {
        return Value { kind: ValueKind.Uint, uint_val: v };
    }

    pub static fn fromFloat32(v: f32): Value {
        return Value { kind: ValueKind.Float32, float32_val: v };
    }

    pub static fn fromFloat64(v: f64): Value {
        return Value { kind: ValueKind.Float64, float64_val: v };
    }

    pub static fn fromBigInt(v: i128): Value {
        return Value { kind: ValueKind.BigInt, bigint_val: v };
    }

    pub static fn fromStr(s: []const u8): Value {
        return Value { kind: ValueKind.Str, bytes_val: s };
    }

    pub static fn fromBin(b: []const u8): Value {
        return Value { kind: ValueKind.Bin, bytes_val: b };
    }

    pub static fn fromArray(items: []Value): Value {
        return Value { kind: ValueKind.Array, array_val: items };
    }

    pub static fn fromMap(entries: []MapEntry): Value {
        return Value { kind: ValueKind.Map, map_val: entries };
    }

    pub static fn fromSet(items: []Value): Value {
        return Value { kind: ValueKind.Set, array_val: items };
    }

    pub static fn fromExt(ext_type: i8, data: []const u8): Value {
        return Value { kind: ValueKind.Ext, ext_type: ext_type, bytes_val: data };
    }

    pub static fn fromTimestamp(ts: Timestamp): Value {
        return Value { kind: ValueKind.Timestamp, timestamp_val: ts };
    }

    pub static fn fromRegExp(pattern: []const u8, flags: []const u8): Value {
        return Value { kind: ValueKind.RegExp, bytes_val: pattern, regexp_flags: flags };
    }

    pub static fn fromErrorVal(name: []const u8, msg: []const u8): Value {
        return Value { kind: ValueKind.ErrorVal, err_name: name, bytes_val: msg };
    }

    pub fn isNil(): bool {
        return _.kind == ValueKind.Nil;
    }

    pub fn asBool(): bool? {
        return if (_.kind == ValueKind.Bool) _.bool_val else null;
    }

    pub fn asInt(): i64? {
        return switch (_.kind) {
            .Int => _.int_val,
            .Uint => if (_.uint_val <= 9223372036854775807) @intCast(_.uint_val) else null,
            else => null,
        };
    }

    pub fn asUint(): u64? {
        return switch (_.kind) {
            .Uint => _.uint_val,
            .Int => if (_.int_val >= 0) @intCast(_.int_val) else null,
            else => null,
        };
    }

    pub fn asFloat(): f64? {
        return switch (_.kind) {
            .Float64 => _.float64_val,
            .Float32 => @floatCast(_.float32_val),
            .Int => @floatFromInt(_.int_val),
            .Uint => @floatFromInt(_.uint_val),
            else => null,
        };
    }

    pub fn asStr(): ([]const u8)? {
        return if (_.kind == ValueKind.Str) _.bytes_val else null;
    }

    pub fn asBin(): ([]const u8)? {
        return if (_.kind == ValueKind.Bin) _.bytes_val else null;
    }

    pub fn getField(key: []const u8): Value? {
        if (_.kind != ValueKind.Map) return null;
        for (i of 0.._.map_val.len) {
            const entry = &_.map_val[i];
            if (entry.key.kind == ValueKind.Str && bytesEq(entry.key.bytes_val, key)) {
                return entry.val;
            }
        }
        return null;
    }

    pub fn clone(allocator: std.mem.Allocator): Value! {
        return switch (_.kind) {
            .Nil, .Undefined, .C1, .Bool, .Int, .Uint, .Float32, .Float64, .BigInt, .Timestamp => _.*,
            .Str => Value.fromStr(try unsafe { allocator.dupe(u8, _.bytes_val) }),
            .Bin => Value.fromBin(try unsafe { allocator.dupe(u8, _.bytes_val) }),
            .Ext => Value.fromExt(_.ext_type, try unsafe { allocator.dupe(u8, _.bytes_val) }),
            .RegExp => Value.fromRegExp(
                try unsafe { allocator.dupe(u8, _.bytes_val) },
                try unsafe { allocator.dupe(u8, _.regexp_flags) },
            ),
            .ErrorVal => Value.fromErrorVal(
                try unsafe { allocator.dupe(u8, _.err_name) },
                try unsafe { allocator.dupe(u8, _.bytes_val) },
            ),
            .Array, .Set => {
                let items = try unsafe { allocator.alloc(Value, _.array_val.len) };
                let built: usize = 0;
                errdefer {
                    for (j of 0..built) items[j].deinit(allocator);
                    unsafe { allocator.free(items); }
                }
                for (i of 0.._.array_val.len) {
                    items[i] = try _.array_val[i].clone(allocator);
                    built += 1;
                }
                return if (_.kind == ValueKind.Set) Value.fromSet(items) else Value.fromArray(items);
            },
            .Map => {
                let entries = try unsafe { allocator.alloc(MapEntry, _.map_val.len) };
                let built: usize = 0;
                errdefer {
                    for (j of 0..built) {
                        entries[j].key.deinit(allocator);
                        entries[j].val.deinit(allocator);
                    }
                    unsafe { allocator.free(entries); }
                }
                for (i of 0.._.map_val.len) {
                    let k = try _.map_val[i].key.clone(allocator);
                    errdefer k.deinit(allocator);
                    let v = try _.map_val[i].val.clone(allocator);
                    entries[i] = MapEntry { key: k, val: v };
                    built += 1;
                }
                return Value.fromMap(entries);
            },
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.kind) {
            .Str, .Bin, .Ext => {
                if (_.bytes_val.len > 0) unsafe { allocator.free(_.bytes_val); }
                _.bytes_val = "";
            },
            .RegExp => {
                if (_.bytes_val.len > 0) unsafe { allocator.free(_.bytes_val); }
                if (_.regexp_flags.len > 0) unsafe { allocator.free(_.regexp_flags); }
                _.bytes_val = "";
                _.regexp_flags = "";
            },
            .ErrorVal => {
                if (_.err_name.len > 0) unsafe { allocator.free(_.err_name); }
                if (_.bytes_val.len > 0) unsafe { allocator.free(_.bytes_val); }
                _.err_name = "";
                _.bytes_val = "";
            },
            .Array, .Set => {
                for (i of 0.._.array_val.len) _.array_val[i].deinit(allocator);
                if (_.array_val.len > 0) unsafe { allocator.free(_.array_val); }
                _.array_val = &[];
            },
            .Map => {
                for (i of 0.._.map_val.len) {
                    _.map_val[i].key.deinit(allocator);
                    _.map_val[i].val.deinit(allocator);
                }
                if (_.map_val.len > 0) unsafe { allocator.free(_.map_val); }
                _.map_val = &[];
            },
            else => {},
        }
    }

    pub fn eql(other: Value): bool {
        if (_.kind != other.kind) {
            // Allow Int/Uint numeric equality when in overlapping range
            if (_.kind == ValueKind.Int && other.kind == ValueKind.Uint) {
                return _.int_val >= 0 && @as(u64, @intCast(_.int_val)) == other.uint_val;
            }
            if (_.kind == ValueKind.Uint && other.kind == ValueKind.Int) {
                return other.int_val >= 0 && _.uint_val == @as(u64, @intCast(other.int_val));
            }
            return false;
        }
        return switch (_.kind) {
            .Nil, .Undefined, .C1 => true,
            .Bool => _.bool_val == other.bool_val,
            .Int => _.int_val == other.int_val,
            .Uint => _.uint_val == other.uint_val,
            .Float32 => _.float32_val == other.float32_val,
            .Float64 => _.float64_val == other.float64_val,
            .BigInt => _.bigint_val == other.bigint_val,
            .Str, .Bin => bytesEq(_.bytes_val, other.bytes_val),
            .Ext => _.ext_type == other.ext_type && bytesEq(_.bytes_val, other.bytes_val),
            .Timestamp => _.timestamp_val.eql(other.timestamp_val),
            .RegExp => bytesEq(_.bytes_val, other.bytes_val) && bytesEq(_.regexp_flags, other.regexp_flags),
            .ErrorVal => bytesEq(_.err_name, other.err_name) && bytesEq(_.bytes_val, other.bytes_val),
            .Array, .Set => {
                if (_.array_val.len != other.array_val.len) return false;
                for (i of 0.._.array_val.len) {
                    if (!_.array_val[i].eql(other.array_val[i])) return false;
                }
                return true;
            },
            .Map => {
                if (_.map_val.len != other.map_val.len) return false;
                for (i of 0.._.map_val.len) {
                    if (!_.map_val[i].key.eql(other.map_val[i].key)) return false;
                    if (!_.map_val[i].val.eql(other.map_val[i].val)) return false;
                }
                return true;
            },
        };
    }
}

/// Rounds an IEEE-754 float32 value to clean decimal precision (matching msgpackr `roundFloat32`).
pub fn roundFloat32(float32_num: f64): f64 {
    if (!std.math.isFinite(float32_num) || float32_num == 0.0) return float32_num;
    const f32_v: f32 = @floatCast(float32_num);
    const as_f64: f64 = @floatCast(f32_v);
    const abs_v = @abs(as_f64);
    if (abs_v < 1e-30 || abs_v > 1e30) return as_f64;
    const exp = @floor(@log10(abs_v));
    const scale = std.math.pow(f64, 10.0, 6.0 - exp);
    return @round(as_f64 * scale) / scale;
}

/// Checks if `v` can be represented losslessly or within decimal rounding as IEEE-754 float32.
pub fn canEncodeAsFloat32(v: f64, mode: u8): bool {
    if (mode == NEVER) return false;
    if (mode == ALWAYS) return true;
    if (!std.math.isFinite(v)) return true;
    const f32_v: f32 = @floatCast(v);
    const back: f64 = @floatCast(f32_v);
    if (back == v) return true;
    if (mode == DECIMAL_ROUND || mode == DECIMAL_FIT) {
        return roundFloat32(back) == v;
    }
    return false;
}

// Big-endian helper wrappers delegating to `cap:bin`
pub fn getU16BE(src: []const u8, off: usize): u16 ! MsgpackrError {
    if (v := readU16BE(src, off)) return v;
    return MsgpackrError.UnexpectedEnd;
}

pub fn getU32BE(src: []const u8, off: usize): u32 ! MsgpackrError {
    if (v := readU32BE(src, off)) return v;
    return MsgpackrError.UnexpectedEnd;
}

pub fn getU64BE(src: []const u8, off: usize): u64 ! MsgpackrError {
    if (v := readU64BE(src, off)) return v;
    return MsgpackrError.UnexpectedEnd;
}

pub fn putU16BE(dst: []u8, off: usize, v: u16) {
    * = writeU16BE(dst, off, v);
}

pub fn putU32BE(dst: []u8, off: usize, v: u32) {
    * = writeU32BE(dst, off, v);
}

pub fn putU64BE(dst: []u8, off: usize, v: u64) {
    * = writeU64BE(dst, off, v);
}

pub struct ExtensionDef {
    pub ext_type: i8;
    pub pack_fn: (*const fn (std.mem.Allocator, Value) anyerror![]u8)? = null;
    pub unpack_fn: (*const fn (std.mem.Allocator, []const u8) anyerror!Value)? = null;
}
