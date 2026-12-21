// Port of `serde_cbor/src/de.rs` — RFC 7049 / RFC 8949 CBOR Deserializer
// supporting all 8 major types, definite & indefinite-length byte/text strings,
// arrays, and maps, IEEE-754 f16 (via `packages/half`), f32, f64, semantic tags
// (`currentCborTag()` & `Tagged(T)`), recursion depth limiting, packed structs,
// `StreamDeserializer`, and zero-copy slice readers.

const std = @import("std");
import { f16_to_f64 } from "half";
import { CborError } from "./error.cp";
import { SliceRead, SliceReadFixed, MutSliceRead, EitherLifetime } from "./read.cp";
import { setCurrentCborTag, TAG_SELF_DESCRIBE } from "./tags.cp";
import { Value, MapEntry } from "./value.cp";

/// Default maximum nesting depth for arrays, maps, and tags (matches upstream 128).
export const DEFAULT_RECURSION_LIMIT: u32 = 128;

/// Decoded CBOR item header `(major_type, arg, is_indefinite)`.
export struct CborHeader {
    major: u8,
    arg: u64,
    indefinite: bool,
}

/// Generic CBOR deserializer over any reader `R` (`SliceRead`, `SliceReadFixed`,
/// `MutSliceRead`). Mirrors `serde_cbor::Deserializer<R>`.
export fn Deserializer(comptime R: type) -> type {
    return struct {
        const Self = @This();

        read: R,
        remaining_depth: u32,
        disable_recursion_limit: bool,
        accept_packed: bool,
        accept_legacy_enums: bool,

        pub static fn init(reader: R) -> Self {
            return Self {
                read: reader,
                remaining_depth: DEFAULT_RECURSION_LIMIT,
                disable_recursion_limit: false,
                accept_packed: true,
                accept_legacy_enums: true,
            };
        }

        pub fn deinit(*_) {
            _.read.deinit();
        }

        /// Disables the default 128-level recursion depth guard.
        pub fn disableRecursionLimit(*_) -> *Self {
            _.disable_recursion_limit = true;
            return _;
        }

        /// Sets a custom maximum recursion depth.
        pub fn setMaxDepth(*_, depth: u32) -> *Self {
            _.remaining_depth = depth;
            _.disable_recursion_limit = false;
            return _;
        }

        /// Returns the current byte offset into the underlying input stream.
        pub fn byteOffset() -> usize {
            return _.read.byteOffset();
        }

        /// Verifies that no unread trailing bytes remain (mirrors `Deserializer::end`).
        pub fn end() -> !void {
            if (_.read.peek() != null) {
                return CborError.TrailingData;
            }
        }

        fn enterDepth(*_) -> !void {
            if (!_.disable_recursion_limit) {
                if (_.remaining_depth == 0) {
                    return CborError.RecursionLimitExceeded;
                }
                _.remaining_depth -= 1;
            }
        }

        fn exitDepth(*_) {
            if (!_.disable_recursion_limit) {
                _.remaining_depth += 1;
            }
        }

        // ====================================================================
        // Low-Level CBOR Argument & Chunked String Decoding
        // ====================================================================

        /// Reads the additional-info integer argument for initial byte `ib`.
        fn readArg(*_, ai: u8) -> !u64 {
            if (ai <= 23) {
                return @as(u64, ai);
            }
            return switch (ai) {
                24 => @as(u64, try _.read.nextByte()),
                25 => @as(u64, try _.read.readU16Be()),
                26 => @as(u64, try _.read.readU32Be()),
                27 => try _.read.readU64Be(),
                else => CborError.UnassignedCode,
            };
        }

        /// Reads a CBOR header (major type 0..7 + argument or indefinite flag).
        pub fn readHeader(*_) -> !CborHeader {
            const ib = try _.read.nextByte();
            const major = ib >> 5;
            const ai = ib & 0x1f;
            if (ai == 31) {
                return CborHeader { major: major, arg: 0, indefinite: true };
            }
            const arg = try _.readArg(ai);
            return CborHeader { major: major, arg: arg, indefinite: false };
        }

        /// Reads a definite or indefinite-length byte string (major type 2).
        fn readBytesBody(*_, ai: u8) -> !EitherLifetime {
            if (ai != 31) {
                const len_u64 = try _.readArg(ai);
                if (len_u64 > std.math.maxInt(usize)) return CborError.LengthOutOfRange;
                return try _.read.readSlice(@as(usize, @intCast(len_u64)));
            }
            // Indefinite-length byte string: sequence of definite byte string chunks until 0xff
            _.read.clearBuffer();
            while (true) {
                const b = try _.read.nextByte();
                if (b == 0xff) break;
                const chunk_major = b >> 5;
                const chunk_ai = b & 0x1f;
                if (chunk_major != 2 or chunk_ai == 31) {
                    return CborError.UnexpectedCode;
                }
                const chunk_len_u64 = try _.readArg(chunk_ai);
                if (chunk_len_u64 > std.math.maxInt(usize)) return CborError.LengthOutOfRange;
                try _.read.readToEndScratch(@as(usize, @intCast(chunk_len_u64)));
            }
            return _.read.takeScratch();
        }

        /// Reads a definite or indefinite-length UTF-8 text string (major type 3),
        /// validating UTF-8 on every chunk per RFC 7049 §2.2.2.
        fn readTextBody(*_, ai: u8) -> !EitherLifetime {
            if (ai != 31) {
                const len_u64 = try _.readArg(ai);
                if (len_u64 > std.math.maxInt(usize)) return CborError.LengthOutOfRange;
                const el = try _.read.readSlice(@as(usize, @intCast(len_u64)));
                if (!std.unicode.utf8ValidateSlice(el.asSlice())) {
                    return CborError.InvalidUtf8;
                }
                return el;
            }
            // Indefinite-length text string: each chunk MUST itself be valid UTF-8
            _.read.clearBuffer();
            while (true) {
                const b = try _.read.nextByte();
                if (b == 0xff) break;
                const chunk_major = b >> 5;
                const chunk_ai = b & 0x1f;
                if (chunk_major != 3 or chunk_ai == 31) {
                    return CborError.UnexpectedCode;
                }
                const chunk_len_u64 = try _.readArg(chunk_ai);
                if (chunk_len_u64 > std.math.maxInt(usize)) return CborError.LengthOutOfRange;
                const before_len = _.read.takeScratch().len();
                try _.read.readToEndScratch(@as(usize, @intCast(chunk_len_u64)));
                const after = _.read.takeScratch().asSlice();
                if (!std.unicode.utf8ValidateSlice(after[before_len..])) {
                    return CborError.InvalidUtf8;
                }
            }
            return _.read.takeScratch();
        }

        /// Decodes an IEEE-754 binary16 / binary32 / binary64 float into `f64`,
        /// reusing `packages/half` for exact f16 decoding (including subnormals/Inf/NaN).
        fn readFloatBody(*_, ai: u8) -> !f64 {
            return switch (ai) {
                25 => {
                    const bits = try _.read.readU16Be();
                    return f16_to_f64(bits);
                },
                26 => {
                    const bits = try _.read.readU32Be();
                    const f: f32 = @bitCast(bits);
                    return @as(f64, f);
                },
                27 => {
                    const bits = try _.read.readU64Be();
                    return @as(f64, @bitCast(bits));
                },
                else => CborError.UnexpectedCode,
            };
        }

        /// Skips a single complete CBOR value without allocating (used for unknown struct fields).
        pub fn skipValue(*_) -> !void {
            try _.enterDepth();
            defer _.exitDepth();

            const ib = try _.read.nextByte();
            const major = ib >> 5;
            const ai = ib & 0x1f;

            switch (major) {
                0, 1 => {
                    * = try _.readArg(ai);
                },
                2 => {
                    * = try _.readBytesBody(ai);
                },
                3 => {
                    * = try _.readTextBody(ai);
                },
                4 => {
                    if (ai == 31) {
                        while (true) {
                            const next_b = _.read.peek() orelse return CborError.EofWhileParsingArray;
                            if (next_b == 0xff) {
                                _.read.discard();
                                break;
                            }
                            try _.skipValue();
                        }
                    } else {
                        const count = try _.readArg(ai);
                        let i: u64 = 0;
                        while (i < count) {
                            try _.skipValue();
                            i += 1;
                        }
                    }
                },
                5 => {
                    if (ai == 31) {
                        while (true) {
                            const next_b = _.read.peek() orelse return CborError.EofWhileParsingMap;
                            if (next_b == 0xff) {
                                _.read.discard();
                                break;
                            }
                            try _.skipValue();
                            try _.skipValue();
                        }
                    } else {
                        const count = try _.readArg(ai);
                        let i: u64 = 0;
                        while (i < count) {
                            try _.skipValue();
                            try _.skipValue();
                            i += 1;
                        }
                    }
                },
                6 => {
                    * = try _.readArg(ai);
                    try _.skipValue();
                },
                7 => {
                    switch (ai) {
                        0..23 => {},
                        24 => {
                            * = try _.read.nextByte();
                        },
                        25 => {
                            * = try _.read.readU16Be();
                        },
                        26 => {
                            * = try _.read.readU32Be();
                        },
                        27 => {
                            * = try _.read.readU64Be();
                        },
                        else => return CborError.UnexpectedCode,
                    }
                },
                else => return CborError.UnexpectedCode,
            }
        }

        // ====================================================================
        // Dynamic `Value` Deserialization
        // ====================================================================

        /// Deserializes the next CBOR item into an owned dynamic `Value`.
        pub fn deserializeValue(*_, alloc: std.mem.Allocator) -> !Value {
            try _.enterDepth();
            defer _.exitDepth();

            const ib = try _.read.nextByte();
            const major = ib >> 5;
            const ai = ib & 0x1f;

            switch (major) {
                0 => {
                    const u = try _.readArg(ai);
                    return Value.fromInt(@as(i128, u));
                },
                1 => {
                    const u = try _.readArg(ai);
                    return Value.fromInt(-1 - @as(i128, u));
                },
                2 => {
                    const el = try _.readBytesBody(ai);
                    return try Value.fromBytes(alloc, el.asSlice());
                },
                3 => {
                    const el = try _.readTextBody(ai);
                    return try Value.fromText(alloc, el.asSlice());
                },
                4 => {
                    if (ai == 31) {
                        let list = std.ArrayListUnmanaged(Value).empty;
                        errdefer {
                            for (i of 0..list.items.len) list.items[i].deinit(alloc);
                            list.deinit(alloc);
                        }
                        while (true) {
                            const nb = _.read.peek() orelse return CborError.EofWhileParsingArray;
                            if (nb == 0xff) {
                                _.read.discard();
                                break;
                            }
                            let elem = try _.deserializeValue(alloc);
                            errdefer elem.deinit(alloc);
                            list.append(alloc, elem) catch return CborError.OutOfMemory;
                        }
                        const owned = list.toOwnedSlice(alloc) catch return CborError.OutOfMemory;
                        return Value.fromArray(owned);
                    } else {
                        const count_u64 = try _.readArg(ai);
                        if (count_u64 > std.math.maxInt(usize)) return CborError.LengthOutOfRange;
                        const count: usize = @intCast(count_u64);
                        if (count > _.read.remaining()) return CborError.EofWhileParsingArray;
                        let arr = unsafe { alloc.alloc(Value, count) } catch return CborError.OutOfMemory;
                        let done: usize = 0;
                        errdefer {
                            for (i of 0..done) arr[i].deinit(alloc);
                            unsafe { alloc.free(arr); }
                        }
                        for (i of 0..count) {
                            arr[i] = try _.deserializeValue(alloc);
                            done += 1;
                        }
                        return Value.fromArray(arr);
                    }
                },
                5 => {
                    if (ai == 31) {
                        let list = std.ArrayListUnmanaged(MapEntry).empty;
                        errdefer {
                            for (i of 0..list.items.len) list.items[i].deinit(alloc);
                            list.deinit(alloc);
                        }
                        while (true) {
                            const nb = _.read.peek() orelse return CborError.EofWhileParsingMap;
                            if (nb == 0xff) {
                                _.read.discard();
                                break;
                            }
                            let k = try _.deserializeValue(alloc);
                            errdefer k.deinit(alloc);
                            let v = try _.deserializeValue(alloc);
                            errdefer v.deinit(alloc);
                            list.append(alloc, MapEntry { key: k, value: v }) catch return CborError.OutOfMemory;
                        }
                        const owned = list.toOwnedSlice(alloc) catch return CborError.OutOfMemory;
                        return Value.fromMap(owned);
                    } else {
                        const count_u64 = try _.readArg(ai);
                        if (count_u64 > std.math.maxInt(usize)) return CborError.LengthOutOfRange;
                        const count: usize = @intCast(count_u64);
                        if (count * 2 > _.read.remaining()) return CborError.EofWhileParsingMap;
                        let entries = unsafe { alloc.alloc(MapEntry, count) } catch return CborError.OutOfMemory;
                        let done: usize = 0;
                        errdefer {
                            for (i of 0..done) entries[i].deinit(alloc);
                            unsafe { alloc.free(entries); }
                        }
                        for (i of 0..count) {
                            let k = try _.deserializeValue(alloc);
                            errdefer k.deinit(alloc);
                            let v = try _.deserializeValue(alloc);
                            entries[i] = MapEntry { key: k, value: v };
                            done += 1;
                        }
                        return Value.fromMap(entries);
                    }
                },
                6 => {
                    const tag_num = try _.readArg(ai);
                    // Self-describe CBOR tag (55799) is transparently unwrapped when decoding Value
                    if (tag_num == TAG_SELF_DESCRIBE) {
                        return try _.deserializeValue(alloc);
                    }
                    const prev = setCurrentCborTag(tag_num);
                    defer * = setCurrentCborTag(prev);
                    let inner = try _.deserializeValue(alloc);
                    errdefer inner.deinit(alloc);
                    return try Value.fromTag(alloc, tag_num, inner);
                },
                7 => {
                    return switch (ai) {
                        20 => Value.fromBool(false),
                        21 => Value.fromBool(true),
                        22, 23 => Value.Null,
                        25, 26, 27 => Value.fromFloat(try _.readFloatBody(ai)),
                        24 => {
                            const simple_val = try _.read.nextByte();
                            if (simple_val < 32) return CborError.UnassignedCode;
                            return Value.fromInt(@as(i128, simple_val));
                        },
                        31 => CborError.UnexpectedCode,
                        else => CborError.UnassignedCode,
                    };
                },
                else => return CborError.UnexpectedCode,
            }
        }

        // ====================================================================
        // Generic Comptime Typed Deserialization (mirrors `serde::Deserialize`)
        // ====================================================================

        /// Deserializes the next CBOR item directly into strongly-typed `T`.
        pub fn deserialize(*_, comptime T: type, alloc: std.mem.Allocator) -> !T {
            if (T == Value) {
                return try _.deserializeValue(alloc);
            }

            try _.enterDepth();
            defer _.exitDepth();

            // Unwrap transparent self-describe tag (55799) or capture tag for Tagged(T)
            if (comptime isTaggedStruct(T)) {
                const next_b = _.read.peek() orelse return CborError.EofWhileParsingValue;
                if ((next_b >> 5) == 6) {
                    const ib = try _.read.nextByte();
                    const tag_num = try _.readArg(ib & 0x1f);
                    const prev = setCurrentCborTag(tag_num);
                    defer * = setCurrentCborTag(prev);
                    const inner = try _.deserialize(T.ValueType, alloc);
                    return T.init(tag_num, inner);
                }
                const inner = try _.deserialize(T.ValueType, alloc);
                return T.untagged(inner);
            }

            // Skip any semantic tags wrapping non-Tagged targets (recording in currentCborTag)
            while (true) {
                const pb = _.read.peek() orelse return CborError.EofWhileParsingValue;
                if ((pb >> 5) == 6) {
                    const ib = try _.read.nextByte();
                    const tag_num = try _.readArg(ib & 0x1f);
                    * = setCurrentCborTag(tag_num);
                    continue;
                }
                break;
            }

            const info = @typeInfo(T);
            switch (info) {
                .void => {
                    const ib = try _.read.nextByte();
                    if (ib == 0xf6 or ib == 0xf7) return {};
                    return CborError.TypeMismatch;
                },
                .bool => {
                    const ib = try _.read.nextByte();
                    if (ib == 0xf4) return false;
                    if (ib == 0xf5) return true;
                    return CborError.TypeMismatch;
                },
                .int => {
                    const ib = try _.read.nextByte();
                    const major = ib >> 5;
                    const ai = ib & 0x1f;
                    let val128: i128 = 0;
                    if (major == 0) {
                        val128 = @as(i128, try _.readArg(ai));
                    } else if (major == 1) {
                        val128 = -1 - @as(i128, try _.readArg(ai));
                    } else {
                        return CborError.TypeMismatch;
                    }
                    if (val128 < std.math.minInt(T) or val128 > std.math.maxInt(T)) {
                        return CborError.IntegerOverflow;
                    }
                    return @intCast(val128);
                },
                .float => {
                    const ib = try _.read.nextByte();
                    const major = ib >> 5;
                    const ai = ib & 0x1f;
                    if (major == 7 and (ai == 25 or ai == 26 or ai == 27)) {
                        const f = try _.readFloatBody(ai);
                        return @floatCast(f);
                    }
                    if (major == 0) {
                        const u = try _.readArg(ai);
                        return @floatFromInt(u);
                    }
                    if (major == 1) {
                        const u = try _.readArg(ai);
                        const neg: i128 = -1 - @as(i128, u);
                        return @floatFromInt(neg);
                    }
                    return CborError.TypeMismatch;
                },
                .optional => |opt| {
                    const pb = _.read.peek() orelse return CborError.EofWhileParsingValue;
                    if (pb == 0xf6 or pb == 0xf7) {
                        _.read.discard();
                        return @as(T, null);
                    }
                    return try _.deserialize(opt.child, alloc);
                },
                .@"enum" => |en| {
                    const ib = try _.read.nextByte();
                    const major = ib >> 5;
                    const ai = ib & 0x1f;
                    if (major == 3) {
                        const el = try _.readTextBody(ai);
                        const name = el.asSlice();
                        inline for (i of 0..en.field_names.len) {
                            if (std.mem.eql(u8, name, en.field_names[i])) {
                                return @enumFromInt(en.field_values[i]);
                            }
                        }
                        return CborError.WrongEnumFormat;
                    }
                    if (major == 0) {
                        const idx = try _.readArg(ai);
                        inline for (i of 0..en.field_names.len) {
                            if (idx == i) return @enumFromInt(en.field_values[i]);
                        }
                        return CborError.WrongEnumFormat;
                    }
                    return CborError.WrongEnumFormat;
                },
                .pointer => |ptr| {
                    if (ptr.size == .slice and ptr.child == u8) {
                        const ib = try _.read.nextByte();
                        const major = ib >> 5;
                        const ai = ib & 0x1f;
                        if (major == 3) {
                            const el = try _.readTextBody(ai);
                            return unsafe { alloc.dupe(u8, el.asSlice()) } catch return CborError.OutOfMemory;
                        }
                        if (major == 2) {
                            const el = try _.readBytesBody(ai);
                            return unsafe { alloc.dupe(u8, el.asSlice()) } catch return CborError.OutOfMemory;
                        }
                        return CborError.TypeMismatch;
                    }
                    if (ptr.size == .slice) {
                        return try _.deserializeSlice(ptr.child, alloc);
                    }
                    return CborError.TypeMismatch;
                },
                .array => |arr_info| {
                    const ib = try _.read.nextByte();
                    const major = ib >> 5;
                    const ai = ib & 0x1f;
                    if (arr_info.child == u8 and major == 2) {
                        const el = try _.readBytesBody(ai);
                        const bytes = el.asSlice();
                        if (bytes.len < arr_info.len) return CborError.ArrayTooShort;
                        if (bytes.len > arr_info.len) return CborError.ArrayTooLong;
                        let out: T = undefined;
                        @memcpy(&out, bytes);
                        return out;
                    }
                    if (major != 4) return CborError.TypeMismatch;
                    let out: T = undefined;
                    if (ai == 31) {
                        let count: usize = 0;
                        while (true) {
                            const nb = _.read.peek() orelse return CborError.EofWhileParsingArray;
                            if (nb == 0xff) {
                                _.read.discard();
                                break;
                            }
                            if (count >= arr_info.len) return CborError.ArrayTooLong;
                            out[count] = try _.deserialize(arr_info.child, alloc);
                            count += 1;
                        }
                        if (count < arr_info.len) return CborError.ArrayTooShort;
                        return out;
                    } else {
                        const len_u64 = try _.readArg(ai);
                        if (len_u64 < arr_info.len) return CborError.ArrayTooShort;
                        if (len_u64 > arr_info.len) return CborError.ArrayTooLong;
                        for (i of 0..arr_info.len) {
                            out[i] = try _.deserialize(arr_info.child, alloc);
                        }
                        return out;
                    }
                },
                .@"struct" => |st| {
                    return try _.deserializeStruct(T, st, alloc);
                },
                .@"union" => |un| {
                    return try _.deserializeUnion(T, un, alloc);
                },
                else => return CborError.TypeMismatch,
            }
        }

        fn deserializeSlice(*_, comptime Elem: type, alloc: std.mem.Allocator) -> ![]Elem {
            const ib = try _.read.nextByte();
            const major = ib >> 5;
            const ai = ib & 0x1f;
            if (major != 4) return CborError.TypeMismatch;

            if (ai == 31) {
                let list = std.ArrayListUnmanaged(Elem).empty;
                errdefer list.deinit(alloc);
                while (true) {
                    const nb = _.read.peek() orelse return CborError.EofWhileParsingArray;
                    if (nb == 0xff) {
                        _.read.discard();
                        break;
                    }
                    const item = try _.deserialize(Elem, alloc);
                    list.append(alloc, item) catch return CborError.OutOfMemory;
                }
                return list.toOwnedSlice(alloc) catch return CborError.OutOfMemory;
            } else {
                const count_u64 = try _.readArg(ai);
                if (count_u64 > std.math.maxInt(usize)) return CborError.LengthOutOfRange;
                const count: usize = @intCast(count_u64);
                if (count > _.read.remaining()) return CborError.EofWhileParsingArray;
                let out = unsafe { alloc.alloc(Elem, count) } catch return CborError.OutOfMemory;
                errdefer { unsafe { alloc.free(out); } }
                for (i of 0..count) {
                    out[i] = try _.deserialize(Elem, alloc);
                }
                return out;
            }
        }

        fn deserializeStruct(
            *_,
            comptime T: type,
            comptime st: std.builtin.Type.Struct,
            alloc: std.mem.Allocator,
        ) -> !T {
            const ib = try _.read.nextByte();
            const major = ib >> 5;
            const ai = ib & 0x1f;
            if (major != 5) return CborError.WrongStructFormat;

            const is_indef = (ai == 31);
            const expected_pairs: u64 = if (is_indef) 0 else try _.readArg(ai);

            let out: T = undefined;
            let seen: [st.field_names.len]bool = [false; st.field_names.len];

            let pair_idx: u64 = 0;
            while (true) {
                if (is_indef) {
                    const nb = _.read.peek() orelse return CborError.EofWhileParsingMap;
                    if (nb == 0xff) {
                        _.read.discard();
                        break;
                    }
                } else {
                    if (pair_idx >= expected_pairs) break;
                }
                pair_idx += 1;

                // Read key: either text string (named format) or unsigned int (packed format)
                const k_ib = try _.read.nextByte();
                const k_major = k_ib >> 5;
                const k_ai = k_ib & 0x1f;
                let matched = false;

                if (k_major == 3) {
                    const el = try _.readTextBody(k_ai);
                    const kname = el.asSlice();
                    inline for (f_idx of 0..st.field_names.len) {
                        const fname = st.field_names[f_idx];
                        const FType = st.field_types[f_idx];
                        if (std.mem.eql(u8, kname, fname)) {
                            @field(out, fname) = try _.deserialize(FType, alloc);
                            seen[f_idx] = true;
                            matched = true;
                        }
                    }
                } else if (k_major == 0) {
                    const kidx = try _.readArg(k_ai);
                    inline for (f_idx of 0..st.field_names.len) {
                        const fname = st.field_names[f_idx];
                        const FType = st.field_types[f_idx];
                        if (kidx == f_idx) {
                            @field(out, fname) = try _.deserialize(FType, alloc);
                            seen[f_idx] = true;
                            matched = true;
                        }
                    }
                } else {
                    return CborError.WrongStructFormat;
                }

                if (!matched) {
                    try _.skipValue();
                }
            }

            // Fill defaults or fail on missing required fields
            inline for (f_idx of 0..st.field_names.len) {
                const fname = st.field_names[f_idx];
                const FType = st.field_types[f_idx];
                if (!seen[f_idx]) {
                    if (def_val := st.field_attrs[f_idx].defaultValue(FType)) {
                        @field(out, fname) = def_val;
                    } else if (@typeInfo(FType) == .optional) {
                        @field(out, fname) = null;
                    } else {
                        return CborError.MissingField;
                    }
                }
            }

            return out;
        }

        fn deserializeUnion(
            *_,
            comptime T: type,
            comptime un: std.builtin.Type.Union,
            alloc: std.mem.Allocator,
        ) -> !T {
            if (un.tag_type == null) return CborError.WrongEnumFormat;
            const ib = try _.read.nextByte();
            const major = ib >> 5;
            const ai = ib & 0x1f;

            // Unit variant as text string or integer index
            if (major == 3) {
                const el = try _.readTextBody(ai);
                const name = el.asSlice();
                inline for (i of 0..un.field_names.len) {
                    const fname = un.field_names[i];
                    if (un.field_types[i] == void and std.mem.eql(u8, name, fname)) {
                        return @unionInit(T, fname, {});
                    }
                }
                return CborError.WrongEnumFormat;
            }
            if (major == 0) {
                const idx = try _.readArg(ai);
                inline for (i of 0..un.field_names.len) {
                    const fname = un.field_names[i];
                    if (un.field_types[i] == void and idx == i) {
                        return @unionInit(T, fname, {});
                    }
                }
                return CborError.WrongEnumFormat;
            }
            // Externally tagged map: { "Variant": payload }
            if (major == 5) {
                const len = try _.readArg(ai);
                if (len != 1) return CborError.WrongEnumFormat;
                const k_ib = try _.read.nextByte();
                if ((k_ib >> 5) != 3) return CborError.WrongEnumFormat;
                const el = try _.readTextBody(k_ib & 0x1f);
                const name = el.asSlice();
                inline for (i of 0..un.field_names.len) {
                    const fname = un.field_names[i];
                    const FType = un.field_types[i];
                    if (std.mem.eql(u8, name, fname)) {
                        if (FType == void) {
                            * = try _.deserialize(void, alloc);
                            return @unionInit(T, fname, {});
                        }
                        const payload = try _.deserialize(FType, alloc);
                        return @unionInit(T, fname, payload);
                    }
                }
                return CborError.WrongEnumFormat;
            }
            // Legacy packed array: [variant_index, payload]
            if (major == 4) {
                const len = try _.readArg(ai);
                if (len != 2) return CborError.WrongEnumFormat;
                const k_ib = try _.read.nextByte();
                if ((k_ib >> 5) != 0) return CborError.WrongEnumFormat;
                const idx = try _.readArg(k_ib & 0x1f);
                inline for (i of 0..un.field_names.len) {
                    const fname = un.field_names[i];
                    const FType = un.field_types[i];
                    if (idx == i) {
                        if (FType == void) {
                            * = try _.deserialize(void, alloc);
                            return @unionInit(T, fname, {});
                        }
                        const payload = try _.deserialize(FType, alloc);
                        return @unionInit(T, fname, payload);
                    }
                }
                return CborError.WrongEnumFormat;
            }
            return CborError.WrongEnumFormat;
        }
    };
}

fn isTaggedStruct(comptime T: type) -> bool {
    const info = @typeInfo(T);
    if (info == .@"struct") {
        return @hasDecl(T, "IS_CBOR_TAGGED");
    }
    return false;
}

/// Iterator that deserializes a sequence of consecutive CBOR values from a
/// single input stream (mirrors `serde_cbor::StreamDeserializer`).
export fn StreamDeserializer(comptime R: type, comptime T: type) -> type {
    return struct {
        de: Deserializer(R),
        alloc: std.mem.Allocator,

        pub static fn init(reader: R, alloc: std.mem.Allocator) -> @This() {
            return @This() {
                de: Deserializer(R).init(reader),
                alloc: alloc,
            };
        }

        pub fn deinit(*_) {
            _.de.deinit();
        }

        pub fn byteOffset() -> usize {
            return _.de.byteOffset();
        }

        /// Reads the next item in the stream, or returns `null` cleanly at EOF.
        pub fn next(*_) -> !T? {
            if (_.de.read.peek() == null) {
                return null;
            }
            return try _.de.deserialize(T, _.alloc);
        }
    };
}

// ============================================================================
// Top-Level Deserialization Convenience Functions
// ============================================================================

/// Deserializes `T` from an immutable CBOR byte slice (mirrors `serde_cbor::from_slice`).
/// Fails with `CborError.TrailingData` if unread bytes remain after the value.
export fn fromSlice(comptime T: type, alloc: std.mem.Allocator, slice: []const u8) -> !T {
    let de = Deserializer(SliceRead).init(SliceRead.initWithAlloc(slice, alloc));
    defer de.deinit();
    const val = try de.deserialize(T, alloc);
    try de.end();
    return val;
}

/// Deserializes `T` from a mutable CBOR byte slice, coalescing indefinite-length
/// chunked byte/text strings in-place without allocating scratch memory
/// (mirrors `serde_cbor::de::from_mut_slice`).
export fn fromMutSlice(comptime T: type, alloc: std.mem.Allocator, slice: []u8) -> !T {
    let de = Deserializer(MutSliceRead).init(MutSliceRead.init(slice));
    defer de.deinit();
    const val = try de.deserialize(T, alloc);
    try de.end();
    return val;
}

/// Deserializes `T` from an immutable CBOR byte slice using a caller-supplied
/// fixed scratch buffer (mirrors `serde_cbor::de::from_slice_with_scratch`).
export fn fromSliceWithScratch(
    comptime T: type,
    alloc: std.mem.Allocator,
    slice: []const u8,
    scratch: []u8,
) -> !T {
    let de = Deserializer(SliceReadFixed).init(SliceReadFixed.init(slice, scratch));
    defer de.deinit();
    const val = try de.deserialize(T, alloc);
    try de.end();
    return val;
}
