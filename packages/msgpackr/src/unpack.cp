// msgpackr Unpackr / Decoder — full MessagePack + records + timestamps + extensions + unpackMultiple
const std = @import("std");
import {
    DECIMAL_ROUND, DECIMAL_FIT, C1_TOKEN,
    TIMESTAMP_EXT_TYPE, UNDEFINED_EXT_TYPE, BIGINT_EXT_TYPE,
    BUNDLED_STRINGS_EXT_TYPE, ERROR_EXT_TYPE, SET_EXT_TYPE,
    REGEXP_EXT_TYPE, RECORD_EXT_TYPE,
    MsgpackrError, Options, UnpackOptions, Value, ValueKind, MapEntry,
    Timestamp, ExtensionDef, roundFloat32, getU16BE, getU32BE, getU64BE,
} from "./types.cp";
import { StructureTable, decodeRecordTokenId } from "./structures.cp";

pub struct Unpackr {
    pub allocator: std.mem.Allocator;
    pub options: Options;
    pub structures: StructureTable;
    pub extensions: std.ArrayList(ExtensionDef);
    pub src: []const u8 = "";
    pub src_end: usize = 0;
    pub position: usize = 0;

    pub static fn init(allocator: std.mem.Allocator, options: Options): Unpackr {
        return Unpackr {
            allocator: allocator,
            options: options,
            structures: StructureTable.init(allocator, options.max_shared_structures, options.max_own_structures),
            extensions: .empty,
        };
    }

    pub static fn initDefault(allocator: std.mem.Allocator): Unpackr {
        return Unpackr.init(allocator, Options {});
    }

    pub fn deinit(*_) {
        _.structures.deinit();
        _.extensions.deinit(_.allocator);
    }

    pub fn addExtension(*_, ext: ExtensionDef): void! {
        try _.extensions.append(_.allocator, ext);
    }

    pub fn clearSource(*_) {
        _.src = "";
        _.src_end = 0;
        _.position = 0;
    }

    pub fn clearSharedData(*_) {
        _.structures.clear();
    }

    fn readByte(*_): u8 ! MsgpackrError {
        if (_.position >= _.src_end) return MsgpackrError.UnexpectedEnd;
        const b = _.src[_.position];
        _.position += 1;
        return b;
    }

    fn readSlice(*_, len: usize): ([]const u8) ! MsgpackrError {
        if (_.position + len > _.src_end) return MsgpackrError.UnexpectedEnd;
        const s = _.src[_.position.._.position + len];
        _.position += len;
        return s;
    }

    fn readU16(*_): u16 ! MsgpackrError {
        if (_.position + 2 > _.src_end) return MsgpackrError.UnexpectedEnd;
        const v = try getU16BE(_.src, _.position);
        _.position += 2;
        return v;
    }

    fn readU32(*_): u32 ! MsgpackrError {
        if (_.position + 4 > _.src_end) return MsgpackrError.UnexpectedEnd;
        const v = try getU32BE(_.src, _.position);
        _.position += 4;
        return v;
    }

    fn readU64(*_): u64 ! MsgpackrError {
        if (_.position + 8 > _.src_end) return MsgpackrError.UnexpectedEnd;
        const v = try getU64BE(_.src, _.position);
        _.position += 8;
        return v;
    }

    fn readStrValue(*_, len: usize): Value! {
        const s = try _.readSlice(len);
        const dup = try unsafe { _.allocator.dupe(u8, s) };
        return Value.fromStr(dup);
    }

    fn readBinValue(*_, len: usize): Value! {
        const b = try _.readSlice(len);
        const dup = try unsafe { _.allocator.dupe(u8, b) };
        return Value.fromBin(dup);
    }

    fn readArrayValue(*_, len: usize, depth: usize): Value! {
        if (len == 0) return Value.fromArray(&[]);
        let items = try unsafe { _.allocator.alloc(Value, len) };
        let built: usize = 0;
        errdefer {
            for (j of 0..built) items[j].deinit(_.allocator);
            unsafe { _.allocator.free(items); }
        }
        for (i of 0..len) {
            items[i] = try _.readValue(depth + 1);
            built += 1;
        }
        return Value.fromArray(items);
    }

    fn readMapValue(*_, len: usize, depth: usize): Value! {
        if (len == 0) return Value.fromMap(&[]);
        let entries = try unsafe { _.allocator.alloc(MapEntry, len) };
        let built: usize = 0;
        errdefer {
            for (j of 0..built) {
                entries[j].key.deinit(_.allocator);
                entries[j].val.deinit(_.allocator);
            }
            unsafe { _.allocator.free(entries); }
        }
        for (i of 0..len) {
            let k = try _.readValue(depth + 1);
            errdefer k.deinit(_.allocator);
            let v = try _.readValue(depth + 1);
            entries[i] = MapEntry { key: k, val: v };
            built += 1;
        }
        return Value.fromMap(entries);
    }

    fn readRecordInstance(*_, id: i32, depth: usize): Value! {
        const rec_opt = _.structures.findById(id);
        if (rec_opt == null) return MsgpackrError.InvalidRecordId;
        const rec = rec_opt.?;
        const count = rec.keys.items.len;
        if (count == 0) return Value.fromMap(&[]);

        // Snapshot key slices before recursive readValue calls (in case nested definitions reallocate structures)
        let key_copies = try unsafe { _.allocator.alloc([]const u8, count) };
        let kbuilt: usize = 0;
        errdefer {
            for (j of 0..kbuilt) unsafe { _.allocator.free(key_copies[j]); }
            unsafe { _.allocator.free(key_copies); }
        }
        for (i of 0..count) {
            key_copies[i] = try unsafe { _.allocator.dupe(u8, rec.keys.items[i]) };
            kbuilt += 1;
        }

        let entries = try unsafe { _.allocator.alloc(MapEntry, count) };
        let built: usize = 0;
        errdefer {
            for (j of 0..built) {
                entries[j].key.deinit(_.allocator);
                entries[j].val.deinit(_.allocator);
            }
            unsafe { _.allocator.free(entries); }
            for (j of built..count) unsafe { _.allocator.free(key_copies[j]); }
            unsafe { _.allocator.free(key_copies); }
        }
        for (i of 0..count) {
            let v = try _.readValue(depth + 1);
            entries[i] = MapEntry {
                key: Value.fromStr(key_copies[i]),
                val: v,
            };
            built += 1;
        }
        unsafe { _.allocator.free(key_copies); }
        return Value.fromMap(entries);
    }

    fn decodeTimestamp(data: []const u8): Value ! MsgpackrError {
        if (data.len == 4) {
            const sec = try getU32BE(data, 0);
            return Value.fromTimestamp(Timestamp.init(@intCast(sec), 0));
        }
        if (data.len == 8) {
            const packed64 = try getU64BE(data, 0);
            const ns: u32 = @intCast(packed64 >> 34);
            const sec: i64 = @intCast(packed64 & 0x3ffffffff);
            if (ns >= 1_000_000_000) return MsgpackrError.InvalidTimestamp;
            return Value.fromTimestamp(Timestamp.init(sec, ns));
        }
        if (data.len == 12) {
            const ns = try getU32BE(data, 0);
            const sec_u64 = try getU64BE(data, 4);
            const sec: i64 = @bitCast(sec_u64);
            if (ns >= 1_000_000_000) return MsgpackrError.InvalidTimestamp;
            return Value.fromTimestamp(Timestamp.init(sec, ns));
        }
        return MsgpackrError.InvalidTimestamp;
    }

    fn decodeBigIntExt(data: []const u8): Value ! MsgpackrError {
        if (data.len == 16) {
            const hi: u128 = try getU64BE(data, 0);
            const lo: u128 = try getU64BE(data, 8);
            const bits: u128 = (hi << 64) | lo;
            const signed: i128 = @bitCast(bits);
            return Value.fromBigInt(signed);
        }
        if (data.len == 8) {
            const raw = try getU64BE(data, 0);
            const signed: i64 = @bitCast(raw);
            return Value.fromBigInt(signed);
        }
        return MsgpackrError.InvalidExtension;
    }

    fn readExtValue(*_, len: usize, depth: usize): Value! {
        const type_u8 = try _.readByte();
        const ext_type: i8 = @bitCast(type_u8);
        const data = try _.readSlice(len);

        // Built-in MessagePack Timestamp (-1)
        if (ext_type == TIMESTAMP_EXT_TYPE) {
            return try decodeTimestamp(data);
        }
        // Undefined (0x00)
        if (ext_type == UNDEFINED_EXT_TYPE && data.len == 1 && data[0] == 0) {
            return Value.undef();
        }
        // Record Definition (0x72 'r'): defines structure ID, then reads the following value!
        if (ext_type == RECORD_EXT_TYPE) {
            if (data.len < 1) return MsgpackrError.InvalidRecordId;
            const id_opt = decodeRecordTokenId(data[0]);
            if (id_opt == null) return MsgpackrError.InvalidRecordId;
            const id = id_opt.?;

            // Read key array immediately following the record definition extension
            let keys_val = try _.readValue(depth + 1);
            defer keys_val.deinit(_.allocator);
            if (keys_val.kind != ValueKind.Array) return MsgpackrError.InvalidExtension;

            let key_slices = try unsafe { _.allocator.alloc([]const u8, keys_val.array_val.len) };
            defer { unsafe { _.allocator.free(key_slices); } }
            for (i of 0..keys_val.array_val.len) {
                if (keys_val.array_val[i].kind != ValueKind.Str) return MsgpackrError.InvalidExtension;
                key_slices[i] = keys_val.array_val[i].bytes_val;
            }
            try _.structures.registerWithId(id, key_slices, false);
            // Immediately read the actual value that follows the definition
            return try _.readValue(depth + 1);
        }
        // BigInt (0x42)
        if (ext_type == BIGINT_EXT_TYPE) {
            return try decodeBigIntExt(data);
        }
        // Set (0x73)
        if (ext_type == SET_EXT_TYPE && (_.options.more_types || _.options.structured_clone)) {
            let sub = Unpackr.init(_.allocator, Options { use_records: false, more_types: _.options.more_types });
            defer sub.deinit();
            let arr = try sub.unpack(data);
            if (arr.kind == ValueKind.Array) {
                return Value.fromSet(arr.array_val);
            }
            arr.deinit(_.allocator);
            return MsgpackrError.InvalidExtension;
        }
        // RegExp (0x78)
        if (ext_type == REGEXP_EXT_TYPE && (_.options.more_types || _.options.structured_clone)) {
            let sub = Unpackr.init(_.allocator, Options { use_records: false });
            defer sub.deinit();
            let arr = try sub.unpack(data);
            defer arr.deinit(_.allocator);
            if (arr.kind == ValueKind.Array && arr.array_val.len >= 2 &&
                arr.array_val[0].kind == ValueKind.Str && arr.array_val[1].kind == ValueKind.Str) {
                const pat = try unsafe { _.allocator.dupe(u8, arr.array_val[0].bytes_val) };
                errdefer { unsafe { _.allocator.free(pat); } }
                const flg = try unsafe { _.allocator.dupe(u8, arr.array_val[1].bytes_val) };
                return Value.fromRegExp(pat, flg);
            }
            return MsgpackrError.InvalidExtension;
        }
        // ErrorVal (0x65)
        if (ext_type == ERROR_EXT_TYPE && (_.options.more_types || _.options.structured_clone)) {
            let sub = Unpackr.init(_.allocator, Options { use_records: false });
            defer sub.deinit();
            let arr = try sub.unpack(data);
            defer arr.deinit(_.allocator);
            if (arr.kind == ValueKind.Array && arr.array_val.len >= 2 &&
                arr.array_val[0].kind == ValueKind.Str && arr.array_val[1].kind == ValueKind.Str) {
                const name = try unsafe { _.allocator.dupe(u8, arr.array_val[0].bytes_val) };
                errdefer { unsafe { _.allocator.free(name); } }
                const msg = try unsafe { _.allocator.dupe(u8, arr.array_val[1].bytes_val) };
                return Value.fromErrorVal(name, msg);
            }
            return MsgpackrError.InvalidExtension;
        }

        // Check registered custom extension unpackers
        for (i of 0.._.extensions.items.len) {
            const ext = _.extensions.items[i];
            if (ext.ext_type == ext_type) {
                if (uf := ext.unpack_fn) {
                    return try uf(_.allocator, data);
                }
            }
        }

        const dup = try unsafe { _.allocator.dupe(u8, data) };
        return Value.fromExt(ext_type, dup);
    }

    pub fn readValue(*_, depth: usize): Value! {
        if (depth > _.options.max_depth) {
            return MsgpackrError.MaxDepthExceeded;
        }
        const token = try _.readByte();

        // 0x00..0x7f: positive fixint OR msgpackr inline record reference (0x40..0x7f)
        if (token < 0x80) {
            if (token >= 0x40 && _.options.use_records) {
                const id: i32 = @intCast(token & 0x3f);
                if (_.structures.findById(id) != null) {
                    return try _.readRecordInstance(id, depth);
                }
            }
            return Value.fromUint(@intCast(token));
        }

        // 0x80..0x8f: fixmap
        if (token < 0x90) {
            return try _.readMapValue(@intCast(token & 0x0f), depth);
        }
        // 0x90..0x9f: fixarray
        if (token < 0xa0) {
            return try _.readArrayValue(@intCast(token & 0x0f), depth);
        }
        // 0xa0..0xbf: fixstr
        if (token < 0xc0) {
            return try _.readStrValue(@intCast(token & 0x1f));
        }
        // 0xe0..0xff: negative fixint
        if (token >= 0xe0) {
            const signed: i8 = @bitCast(token);
            return Value.fromInt(@intCast(signed));
        }

        return switch (token) {
            0xc0 => Value.nil(),
            0xc1 => Value.c1(),
            0xc2 => Value.fromBool(false),
            0xc3 => Value.fromBool(true),
            0xc4 => try _.readBinValue(@intCast(try _.readByte())),
            0xc5 => try _.readBinValue(@intCast(try _.readU16())),
            0xc6 => try _.readBinValue(@intCast(try _.readU32())),
            0xc7 => try _.readExtValue(@intCast(try _.readByte()), depth),
            0xc8 => try _.readExtValue(@intCast(try _.readU16()), depth),
            0xc9 => try _.readExtValue(@intCast(try _.readU32()), depth),
            0xca => {
                const bits = try _.readU32();
                const f32_v: f32 = @bitCast(bits);
                if (_.options.use_float32 == DECIMAL_ROUND || _.options.use_float32 == DECIMAL_FIT) {
                    return Value.fromFloat64(roundFloat32(@floatCast(f32_v)));
                }
                return Value.fromFloat32(f32_v);
            },
            0xcb => {
                const bits = try _.readU64();
                const f64_v: f64 = @bitCast(bits);
                return Value.fromFloat64(f64_v);
            },
            0xcc => Value.fromUint(@intCast(try _.readByte())),
            0xcd => Value.fromUint(@intCast(try _.readU16())),
            0xce => Value.fromUint(@intCast(try _.readU32())),
            0xcf => Value.fromUint(try _.readU64()),
            0xd0 => {
                const b = try _.readByte();
                const s: i8 = @bitCast(b);
                return Value.fromInt(@intCast(s));
            },
            0xd1 => {
                const u = try _.readU16();
                const s: i16 = @bitCast(u);
                return Value.fromInt(@intCast(s));
            },
            0xd2 => {
                const u = try _.readU32();
                const s: i32 = @bitCast(u);
                return Value.fromInt(@intCast(s));
            },
            0xd3 => {
                const u = try _.readU64();
                const s: i64 = @bitCast(u);
                return Value.fromInt(s);
            },
            0xd4 => try _.readExtValue(1, depth),
            0xd5 => try _.readExtValue(2, depth),
            0xd6 => try _.readExtValue(4, depth),
            0xd7 => try _.readExtValue(8, depth),
            0xd8 => try _.readExtValue(16, depth),
            0xd9 => try _.readStrValue(@intCast(try _.readByte())),
            0xda => try _.readStrValue(@intCast(try _.readU16())),
            0xdb => try _.readStrValue(@intCast(try _.readU32())),
            0xdc => try _.readArrayValue(@intCast(try _.readU16()), depth),
            0xdd => try _.readArrayValue(@intCast(try _.readU32()), depth),
            0xde => try _.readMapValue(@intCast(try _.readU16()), depth),
            0xdf => try _.readMapValue(@intCast(try _.readU32()), depth),
            else => MsgpackrError.InvalidToken,
        };
    }

    pub fn unpackWithOptions(*_, data: []const u8, opts: UnpackOptions): Value! {
        if (!_.options.sequential) {
            _.structures.clearLocal();
        }
        _.src = data;
        _.position = opts.start;
        _.src_end = if (opts.end != null) opts.end.? else data.len;
        if (_.src_end > data.len || _.position > _.src_end) {
            return MsgpackrError.UnexpectedEnd;
        }
        return try _.readValue(0);
    }

    pub fn unpack(*_, data: []const u8): Value! {
        return _.unpackWithOptions(data, UnpackOptions {});
    }

    pub fn decode(*_, data: []const u8): Value! {
        return _.unpack(data);
    }

    pub fn unpackMultiple(*_, data: []const u8): ([]Value)! {
        if (!_.options.sequential) {
            _.structures.clearLocal();
        }
        _.src = data;
        _.position = 0;
        _.src_end = data.len;

        let values: std.ArrayList(Value) = .empty;
        errdefer {
            for (i of 0..values.items.len) values.items[i].deinit(_.allocator);
            values.deinit(_.allocator);
        }

        while (_.position < _.src_end) {
            const v = try _.readValue(0);
            try values.append(_.allocator, v);
        }
        return values.toOwnedSlice(_.allocator);
    }
}

pub type Decoder = Unpackr;

pub fn unpack(allocator: std.mem.Allocator, data: []const u8): Value! {
    let u = Unpackr.init(allocator, Options {});
    defer u.deinit();
    return u.unpack(data);
}

pub fn decode(allocator: std.mem.Allocator, data: []const u8): Value! {
    return unpack(allocator, data);
}

pub fn unpackMultiple(allocator: std.mem.Allocator, data: []const u8): ([]Value)! {
    let u = Unpackr.init(allocator, Options { sequential: true });
    defer u.deinit();
    return u.unpackMultiple(data);
}
