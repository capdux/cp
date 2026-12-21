// Value Serializer & ergonomic builders (`ValueSerializer`, `SeqSerializer`,
// `MapSerializer`, `ValueFormatter`).
// Mirrors `figment::value::ser`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Value, Num, Empty, FigmentDict } from "./value.cp";
import { Tag } from "./tag.cp";
import { quoteString } from "./escape.cp";

/// Fluent builder for constructing a `Value.Array`.
/// Mirrors `figment::value::ser::SeqSerializer`.
pub struct SeqSerializer {
    items: std.ArrayList(Value) = .empty,

    static fn init(): SeqSerializer {
        return SeqSerializer{ items: .empty };
    }

    fn push(*_, alloc: std.mem.Allocator, val: Value): ! {
        _.items.append(alloc, val)?;
    }

    fn pushStr(*_, alloc: std.mem.Allocator, s: []const u8): ! {
        _.items.append(alloc, Value.fromStrOwned(alloc, s)?)?;
    }

    fn pushInt(*_, alloc: std.mem.Allocator, n: i64): ! {
        _.items.append(alloc, Value.fromI64(n))?;
    }

    fn pushUint(*_, alloc: std.mem.Allocator, n: u64): ! {
        _.items.append(alloc, Value.fromU64(n))?;
    }

    fn pushFloat(*_, alloc: std.mem.Allocator, f: f64): ! {
        _.items.append(alloc, Value.fromF64(f))?;
    }

    fn pushBool(*_, alloc: std.mem.Allocator, b: bool): ! {
        _.items.append(alloc, Value.fromBool(b))?;
    }

    fn len(): usize {
        return _.items.items.len;
    }

    /// Consumes the builder and returns a `Value.Array`.
    fn finish(*_): Value {
        const res = Value.fromArray(_.items);
        _.items = .empty;
        return res;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        for (*item of _.items.items) {
            item.deinit(alloc);
        }
        _.items.deinit(alloc);
    }
}

/// Fluent builder for constructing a `Value.Dict`.
/// Mirrors `figment::value::ser::MapSerializer`.
pub struct MapSerializer {
    dict: FigmentDict = FigmentDict.init(),

    static fn init(): MapSerializer {
        return MapSerializer{ dict: FigmentDict.init() };
    }

    fn insert(*_, alloc: std.mem.Allocator, key: []const u8, val: Value): ! {
        _.dict.insert(alloc, key, val)?;
    }

    fn insertStr(*_, alloc: std.mem.Allocator, key: []const u8, s: []const u8): ! {
        _.dict.insert(alloc, key, Value.fromStrOwned(alloc, s)?)?;
    }

    fn insertInt(*_, alloc: std.mem.Allocator, key: []const u8, n: i64): ! {
        _.dict.insert(alloc, key, Value.fromI64(n))?;
    }

    fn insertUint(*_, alloc: std.mem.Allocator, key: []const u8, n: u64): ! {
        _.dict.insert(alloc, key, Value.fromU64(n))?;
    }

    fn insertFloat(*_, alloc: std.mem.Allocator, key: []const u8, f: f64): ! {
        _.dict.insert(alloc, key, Value.fromF64(f))?;
    }

    fn insertBool(*_, alloc: std.mem.Allocator, key: []const u8, b: bool): ! {
        _.dict.insert(alloc, key, Value.fromBool(b))?;
    }

    fn len(): usize {
        return _.dict.len();
    }

    /// Consumes the builder and returns the `FigmentDict`.
    fn finishDict(*_): FigmentDict {
        const d = _.dict;
        _.dict = FigmentDict.init();
        return d;
    }

    /// Consumes the builder and returns a `Value.Dict`.
    fn finish(*_): Value {
        return Value.fromDict(_.finishDict());
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.dict.deinit(alloc);
    }
}

/// Serializer facade converting CP values into Figment `Value`s and formatting
/// `Value`s back to JSON / debug representations.
pub static class ValueSerializer {
    pub fn serializeBool(v: bool): Value {
        return Value.fromBool(v);
    }

    pub fn serializeChar(c: u21): Value {
        return Value.fromChar(c);
    }

    pub fn serializeI8(v: i8): Value {
        return Value.fromI8(v);
    }

    pub fn serializeI16(v: i16): Value {
        return Value.fromI16(v);
    }

    pub fn serializeI32(v: i32): Value {
        return Value.fromI32(v);
    }

    pub fn serializeI64(v: i64): Value {
        return Value.fromI64(v);
    }

    pub fn serializeI128(v: i128): Value {
        return Value.fromI128(v);
    }

    pub fn serializeIsize(v: isize): Value {
        return Value.fromIsize(v);
    }

    pub fn serializeU8(v: u8): Value {
        return Value.fromU8(v);
    }

    pub fn serializeU16(v: u16): Value {
        return Value.fromU16(v);
    }

    pub fn serializeU32(v: u32): Value {
        return Value.fromU32(v);
    }

    pub fn serializeU64(v: u64): Value {
        return Value.fromU64(v);
    }

    pub fn serializeU128(v: u128): Value {
        return Value.fromU128(v);
    }

    pub fn serializeUsize(v: usize): Value {
        return Value.fromUsize(v);
    }

    pub fn serializeF32(v: f32): Value {
        return Value.fromF32(v);
    }

    pub fn serializeF64(v: f64): Value {
        return Value.fromF64(v);
    }

    pub fn serializeStr(alloc: std.mem.Allocator, s: []const u8): Value! {
        return Value.fromStrOwned(alloc, s);
    }

    pub fn serializeNone(): Value {
        return Value.none();
    }

    pub fn serializeUnit(): Value {
        return Value.unit();
    }

    pub fn beginSeq(): SeqSerializer {
        return SeqSerializer.init();
    }

    pub fn beginMap(): MapSerializer {
        return MapSerializer.init();
    }

    /// Formats a `Value` into compact JSON text.
    pub fn toJsonString(alloc: std.mem.Allocator, val: Value): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        writeValueJson(alloc, *out, val)?;
        return out.toOwnedSlice();
    }
}

fn writeValueJson(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: Value): ! {
    switch (val.kind) {
        .Empty => {
            out.appendSlice(alloc, "null")?;
        },
        .Bool => {
            out.appendSlice(alloc, if (val.bool_val) "true" else "false")?;
        },
        .Char => {
            let buf: [4]u8 = [0; 4];
            const n: usize = std.unicode.utf8Encode(val.char_val, &buf) catch 0;
            const quoted = quoteString(alloc, buf[0..n])?;
            defer { unsafe { alloc.free(quoted); } }
            out.appendSlice(alloc, quoted)?;
        },
        .String => {
            const quoted = quoteString(alloc, val.str_val)?;
            defer { unsafe { alloc.free(quoted); } }
            out.appendSlice(alloc, quoted)?;
        },
        .Num => {
            const num_str = val.num_val.formatAlloc(alloc)?;
            defer { unsafe { alloc.free(num_str); } }
            out.appendSlice(alloc, num_str)?;
        },
        .Array => {
            out.append(alloc, '[')?;
            let i: usize = 0;
            while (i < val.array_val.items.len) : (i += 1) {
                if (i > 0) out.append(alloc, ',')?;
                writeValueJson(alloc, out, val.array_val.items[i])?;
            }
            out.append(alloc, ']')?;
        },
        .Dict => {
            out.append(alloc, '{')?;
            let i: usize = 0;
            while (i < val.dict_val.entries.items.len) : (i += 1) {
                if (i > 0) out.append(alloc, ',')?;
                const entry = val.dict_val.entries.items[i];
                const qk = quoteString(alloc, entry.key)?;
                defer { unsafe { alloc.free(qk); } }
                out.appendSlice(alloc, qk)?;
                out.append(alloc, ':')?;
                writeValueJson(alloc, out, entry.value)?;
            }
            out.append(alloc, '}')?;
        },
    }
}
