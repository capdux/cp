// msgpackr Packr / Encoder — full MessagePack + records + timestamps + extensions + buffer modes
const std = @import("std");
import {
    NEVER, ALWAYS, DECIMAL_ROUND, DECIMAL_FIT,
    REUSE_BUFFER_MODE, RESET_BUFFER_MODE, RESERVE_START_SPACE,
    C1_TOKEN, TIMESTAMP_EXT_TYPE, UNDEFINED_EXT_TYPE, BIGINT_EXT_TYPE,
    ERROR_EXT_TYPE, SET_EXT_TYPE, REGEXP_EXT_TYPE, RECORD_EXT_TYPE,
    MsgpackrError, Options, Value, ValueKind, MapEntry, Timestamp, ExtensionDef,
    canEncodeAsFloat32, putU16BE, putU32BE, putU64BE,
} from "./types.cp";
import { StructureTable, encodeRecordTokenId } from "./structures.cp";

pub struct Packr {
    pub allocator: std.mem.Allocator;
    pub options: Options;
    pub structures: StructureTable;
    pub extensions: std.ArrayList(ExtensionDef);
    pub target: std.ArrayList(u8);
    pub external_buf: ([]u8)? = null;
    pub position: usize = 0;
    pub offset: usize = 0;
    pub start: usize = 0;
    pub has_external_buf: bool = false;
    pub defined_ids: std.ArrayList(i32);

    pub static fn init(allocator: std.mem.Allocator, options: Options): Packr {
        return Packr {
            allocator: allocator,
            options: options,
            structures: StructureTable.init(allocator, options.max_shared_structures, options.max_own_structures),
            extensions: .empty,
            target: .empty,
            defined_ids: .empty,
        };
    }

    pub static fn initDefault(allocator: std.mem.Allocator): Packr {
        return Packr.init(allocator, Options {});
    }

    pub fn deinit(*_) {
        _.structures.deinit();
        _.extensions.deinit(_.allocator);
        _.target.deinit(_.allocator);
        _.defined_ids.deinit(_.allocator);
    }

    pub fn addExtension(*_, ext: ExtensionDef): void! {
        try _.extensions.append(_.allocator, ext);
    }

    pub fn useBuffer(*_, buf: []u8) {
        _.external_buf = buf;
        _.has_external_buf = true;
        _.position = 0;
        _.offset = 0;
        _.start = 0;
    }

    pub fn clearExternalBuffer(*_) {
        _.external_buf = null;
        _.has_external_buf = false;
        _.position = 0;
        _.offset = 0;
        _.start = 0;
    }

    pub fn clearSharedData(*_) {
        _.structures.clear();
        _.defined_ids.clearRetainingCapacity();
    }

    fn isIdDefined(id: i32): bool {
        for (i of 0.._.defined_ids.items.len) {
            if (_.defined_ids.items[i] == id) return true;
        }
        return false;
    }

    fn markIdDefined(*_, id: i32): void! {
        if (!_.isIdDefined(id)) {
            try _.defined_ids.append(_.allocator, id);
        }
    }

    fn ensureSpace(*_, extra: usize): void! {
        if (_.has_external_buf) {
            const buf = _.external_buf.?;
            if (_.position + extra > buf.len) {
                return MsgpackrError.BufferTooSmall;
            }
            return;
        }
        const needed = _.position + extra;
        if (needed > _.target.items.len) {
            try _.target.resize(_.allocator, needed);
        }
    }

    fn writeByte(*_, b: u8): void! {
        try _.ensureSpace(1);
        if (_.has_external_buf) {
            let buf = _.external_buf.?;
            buf[_.position] = b;
        } else {
            _.target.items[_.position] = b;
        }
        _.position += 1;
    }

    fn writeBytes(*_, data: []const u8): void! {
        if (data.len == 0) return;
        try _.ensureSpace(data.len);
        if (_.has_external_buf) {
            let buf = _.external_buf.?;
            @memcpy(buf[_.position.._.position + data.len], data);
        } else {
            @memcpy(_.target.items[_.position.._.position + data.len], data);
        }
        _.position += data.len;
    }

    fn writeU16(*_, v: u16): void! {
        let tmp: [2]u8 = undefined;
        putU16BE(tmp[0..], 0, v);
        try _.writeBytes(tmp[0..]);
    }

    fn writeU32(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        putU32BE(tmp[0..], 0, v);
        try _.writeBytes(tmp[0..]);
    }

    fn writeU64(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        putU64BE(tmp[0..], 0, v);
        try _.writeBytes(tmp[0..]);
    }

    fn writeI16(*_, v: i16): void! {
        const u: u16 = @bitCast(v);
        try _.writeU16(u);
    }

    fn writeI32(*_, v: i32): void! {
        const u: u32 = @bitCast(v);
        try _.writeU32(u);
    }

    fn writeI64(*_, v: i64): void! {
        const u: u64 = @bitCast(v);
        try _.writeU64(u);
    }

    fn writeF32(*_, v: f32): void! {
        try _.writeByte(0xca);
        const bits: u32 = @bitCast(v);
        try _.writeU32(bits);
    }

    fn writeF64(*_, v: f64): void! {
        if (canEncodeAsFloat32(v, _.options.use_float32)) {
            const f32_v: f32 = @floatCast(v);
            try _.writeF32(f32_v);
            return;
        }
        try _.writeByte(0xcb);
        const bits: u64 = @bitCast(v);
        try _.writeU64(bits);
    }

    fn writeSignedInt(*_, v: i64): void! {
        if (v >= 0) {
            try _.writeUnsignedInt(@intCast(v));
            return;
        }
        if (v >= -32) {
            const b: i8 = @intCast(v);
            try _.writeByte(@bitCast(b));
        } else if (v >= -128) {
            try _.writeByte(0xd0);
            const b: i8 = @intCast(v);
            try _.writeByte(@bitCast(b));
        } else if (v >= -32768) {
            try _.writeByte(0xd1);
            try _.writeI16(@intCast(v));
        } else if (v >= -2147483648) {
            try _.writeByte(0xd2);
            try _.writeI32(@intCast(v));
        } else {
            try _.writeByte(0xd3);
            try _.writeI64(v);
        }
    }

    fn writeUnsignedInt(*_, v: u64): void! {
        if (v < 0x80) {
            // Note: when use_records is active, values 0x40..0x7f would collide with record tokens
            // only if decoded as records; standard msgpack uses 0x00..0x7f for positive fixint,
            // and msgpackr uses 0xcc for 64..127 only if needed — wait: msgpackr actually keeps
            // 0x00..0x3f as positive fixint and 0x40..0x7f as records ONLY when structures exist,
            // OR encodes 64..127 as uint8 (0xcc) when use_records is true!
            if (_.options.use_records && v >= 0x40) {
                try _.writeByte(0xcc);
                try _.writeByte(@intCast(v));
            } else {
                try _.writeByte(@intCast(v));
            }
        } else if (v <= 0xff) {
            try _.writeByte(0xcc);
            try _.writeByte(@intCast(v));
        } else if (v <= 0xffff) {
            try _.writeByte(0xcd);
            try _.writeU16(@intCast(v));
        } else if (v <= 0xffffffff) {
            try _.writeByte(0xce);
            try _.writeU32(@intCast(v));
        } else {
            try _.writeByte(0xcf);
            try _.writeU64(v);
        }
    }

    fn writeBigInt(*_, v: i128): void! {
        if (!_.options.use_bigint_extension) {
            if (v >= 0 && v <= 18446744073709551615) {
                try _.writeUnsignedInt(@intCast(v));
                return;
            }
            if (v >= -9223372036854775808 && v < 0) {
                try _.writeSignedInt(@intCast(v));
                return;
            }
        }
        if (_.options.large_bigint_to_float) {
            const f: f64 = @floatFromInt(v);
            try _.writeF64(f);
            return;
        }
        if (_.options.large_bigint_to_string) {
            let sbuf: [64]u8 = undefined;
            const s = std.fmt.bufPrint(sbuf[0..], "{d}", .{v}) catch return MsgpackrError.IntegerOverflow;
            try _.writeStr(s);
            return;
        }
        // Encode as BigInt extension (0x42) with 16-byte big-endian signed two's complement
        let raw: [16]u8 = undefined;
        const bits: u128 = @bitCast(v);
        putU64BE(raw[0..], 0, @intCast(bits >> 64));
        putU64BE(raw[0..], 8, @intCast(bits & 0xffffffffffffffff));
        try _.writeExt(BIGINT_EXT_TYPE, raw[0..]);
    }

    fn writeStr(*_, s: []const u8): void! {
        const len = s.len;
        if (len < 32) {
            try _.writeByte(@intCast(0xa0 + len));
        } else if (len <= 0xff) {
            try _.writeByte(0xd9);
            try _.writeByte(@intCast(len));
        } else if (len <= 0xffff) {
            try _.writeByte(0xda);
            try _.writeU16(@intCast(len));
        } else {
            try _.writeByte(0xdb);
            try _.writeU32(@intCast(len));
        }
        try _.writeBytes(s);
    }

    fn writeBin(*_, b: []const u8): void! {
        const len = b.len;
        if (len <= 0xff) {
            try _.writeByte(0xc4);
            try _.writeByte(@intCast(len));
        } else if (len <= 0xffff) {
            try _.writeByte(0xc5);
            try _.writeU16(@intCast(len));
        } else {
            try _.writeByte(0xc6);
            try _.writeU32(@intCast(len));
        }
        try _.writeBytes(b);
    }

    fn writeArrayHeader(*_, len: usize): void! {
        if (len < 16) {
            try _.writeByte(@intCast(0x90 + len));
        } else if (len <= 0xffff) {
            try _.writeByte(0xdc);
            try _.writeU16(@intCast(len));
        } else {
            try _.writeByte(0xdd);
            try _.writeU32(@intCast(len));
        }
    }

    fn writeMapHeader(*_, len: usize): void! {
        if (len < 16) {
            try _.writeByte(@intCast(0x80 + len));
        } else if (len <= 0xffff) {
            try _.writeByte(0xde);
            try _.writeU16(@intCast(len));
        } else {
            try _.writeByte(0xdf);
            try _.writeU32(@intCast(len));
        }
    }

    fn writeExt(*_, ext_type: i8, data: []const u8): void! {
        const len = data.len;
        const type_u8: u8 = @bitCast(ext_type);
        if (len == 1) {
            try _.writeByte(0xd4);
            try _.writeByte(type_u8);
        } else if (len == 2) {
            try _.writeByte(0xd5);
            try _.writeByte(type_u8);
        } else if (len == 4) {
            try _.writeByte(0xd6);
            try _.writeByte(type_u8);
        } else if (len == 8) {
            try _.writeByte(0xd7);
            try _.writeByte(type_u8);
        } else if (len == 16) {
            try _.writeByte(0xd8);
            try _.writeByte(type_u8);
        } else if (len <= 0xff) {
            try _.writeByte(0xc7);
            try _.writeByte(@intCast(len));
            try _.writeByte(type_u8);
        } else if (len <= 0xffff) {
            try _.writeByte(0xc8);
            try _.writeU16(@intCast(len));
            try _.writeByte(type_u8);
        } else {
            try _.writeByte(0xc9);
            try _.writeU32(@intCast(len));
            try _.writeByte(type_u8);
        }
        try _.writeBytes(data);
    }

    fn writeTimestamp(*_, ts: Timestamp): void! {
        if (_.options.use_timestamp32 || ts.canEncode32()) {
            if (ts.seconds >= 0 && ts.seconds <= 0xffffffff) {
                let buf: [4]u8 = undefined;
                putU32BE(buf[0..], 0, @intCast(ts.seconds));
                try _.writeExt(TIMESTAMP_EXT_TYPE, buf[0..]);
                return;
            }
        }
        if (ts.canEncode64()) {
            const ns64: u64 = @intCast(ts.nanoseconds);
            const sec64: u64 = @intCast(ts.seconds);
            const packed64: u64 = (ns64 << 34) | sec64;
            let buf: [8]u8 = undefined;
            putU64BE(buf[0..], 0, packed64);
            try _.writeExt(TIMESTAMP_EXT_TYPE, buf[0..]);
            return;
        }
        let buf: [12]u8 = undefined;
        putU32BE(buf[0..], 0, ts.nanoseconds);
        const sec_u64: u64 = @bitCast(ts.seconds);
        putU64BE(buf[0..], 4, sec_u64);
        try _.writeExt(TIMESTAMP_EXT_TYPE, buf[0..]);
    }

    fn writeRecordDefinition(*_, id: i32, entries: []const MapEntry): void! {
        // msgpackr inline record definition: fixext1(0x72, token_byte) followed by array of key strings
        if (tok := encodeRecordTokenId(id)) {
            let id_byte: [1]u8 = [tok];
            try _.writeExt(RECORD_EXT_TYPE, id_byte[0..]);
            try _.writeArrayHeader(entries.len);
            for (i of 0..entries.len) {
                try _.writeStr(entries[i].key.bytes_val);
            }
            try _.markIdDefined(id);
        } else {
            return MsgpackrError.InvalidRecordId;
        }
    }

    fn writeMapValue(*_, entries: []const MapEntry, depth: usize): void! {
        // Use msgpackr record optimization when enabled and all keys are strings
        if (_.options.use_records && entries.len > 0 && _.structures.allStringKeys(entries)) {
            if (existing := _.structures.findMatchingEntries(entries)) {
                if (tok := encodeRecordTokenId(existing.id)) {
                    if (!_.isIdDefined(existing.id) && !existing.shared) {
                        try _.writeRecordDefinition(existing.id, entries);
                    }
                    try _.writeByte(tok);
                    for (i of 0..entries.len) {
                        try _.writeValue(entries[i].val, depth + 1);
                    }
                    return;
                }
            } else {
                const new_id_res = _.structures.registerFromEntries(entries, false);
                if (new_id := new_id_res catch null) {
                    if (tok := encodeRecordTokenId(new_id)) {
                        try _.writeRecordDefinition(new_id, entries);
                        try _.writeByte(tok);
                        for (i of 0..entries.len) {
                            try _.writeValue(entries[i].val, depth + 1);
                        }
                        return;
                    }
                }
            }
        }

        // Standard MessagePack map encoding
        try _.writeMapHeader(entries.len);
        for (i of 0..entries.len) {
            try _.writeValue(entries[i].key, depth + 1);
            try _.writeValue(entries[i].val, depth + 1);
        }
    }

    fn writeSetValue(*_, items: []const Value, depth: usize): void! {
        if (!_.options.more_types && !_.options.structured_clone) {
            try _.writeArrayHeader(items.len);
            for (i of 0..items.len) try _.writeValue(items[i], depth + 1);
            return;
        }
        // Encode inner array into temporary Packr and wrap in SET_EXT_TYPE (0x73)
        let sub = Packr.init(_.allocator, Options { use_records: false, more_types: _.options.more_types });
        defer sub.deinit();
        try sub.writeArrayHeader(items.len);
        for (i of 0..items.len) try sub.writeValue(items[i], depth + 1);
        try _.writeExt(SET_EXT_TYPE, sub.target.items[0..sub.position]);
    }

    fn writeRegExpValue(*_, pattern: []const u8, flags: []const u8): void! {
        let sub = Packr.init(_.allocator, Options { use_records: false });
        defer sub.deinit();
        try sub.writeArrayHeader(2);
        try sub.writeStr(pattern);
        try sub.writeStr(flags);
        try _.writeExt(REGEXP_EXT_TYPE, sub.target.items[0..sub.position]);
    }

    fn writeErrorValue(*_, name: []const u8, msg: []const u8): void! {
        let sub = Packr.init(_.allocator, Options { use_records: false });
        defer sub.deinit();
        try sub.writeArrayHeader(2);
        try sub.writeStr(name);
        try sub.writeStr(msg);
        try _.writeExt(ERROR_EXT_TYPE, sub.target.items[0..sub.position]);
    }

    pub fn writeValue(*_, val: Value, depth: usize): void! {
        if (depth > _.options.max_depth) {
            return MsgpackrError.MaxDepthExceeded;
        }
        switch (val.kind) {
            .Nil => try _.writeByte(0xc0),
            .C1 => try _.writeByte(C1_TOKEN),
            .Undefined => {
                if (_.options.encode_undefined_as_nil) {
                    try _.writeByte(0xc0);
                } else {
                    let zero: [1]u8 = [0];
                    try _.writeExt(UNDEFINED_EXT_TYPE, zero[0..]);
                }
            },
            .Bool => try _.writeByte(if (val.bool_val) 0xc3 else 0xc2),
            .Int => try _.writeSignedInt(val.int_val),
            .Uint => try _.writeUnsignedInt(val.uint_val),
            .Float32 => try _.writeF32(val.float32_val),
            .Float64 => try _.writeF64(val.float64_val),
            .BigInt => try _.writeBigInt(val.bigint_val),
            .Str => try _.writeStr(val.bytes_val),
            .Bin => try _.writeBin(val.bytes_val),
            .Array => {
                try _.writeArrayHeader(val.array_val.len);
                for (i of 0..val.array_val.len) {
                    try _.writeValue(val.array_val[i], depth + 1);
                }
            },
            .Map => try _.writeMapValue(val.map_val, depth),
            .Set => try _.writeSetValue(val.array_val, depth),
            .Timestamp => try _.writeTimestamp(val.timestamp_val),
            .RegExp => try _.writeRegExpValue(val.bytes_val, val.regexp_flags),
            .ErrorVal => try _.writeErrorValue(val.err_name, val.bytes_val),
            .Ext => {
                // Check registered custom extension packers
                for (i of 0.._.extensions.items.len) {
                    const ext = _.extensions.items[i];
                    if (ext.ext_type == val.ext_type) {
                        if (pf := ext.pack_fn) {
                            const custom_bytes = try pf(_.allocator, val);
                            defer { unsafe { _.allocator.free(custom_bytes); } }
                            try _.writeExt(val.ext_type, custom_bytes);
                            return;
                        }
                    }
                }
                try _.writeExt(val.ext_type, val.bytes_val);
            },
        }
    }

    /// Pack a `Value` into a newly owned byte slice (or slice of the active buffer).
    pub fn pack(*_, val: Value, encode_options: u32): ([]u8)! {
        const reserve = (encode_options & RESERVE_START_SPACE) != 0;
        const reuse = (encode_options & REUSE_BUFFER_MODE) != 0;
        const reset = (encode_options & RESET_BUFFER_MODE) != 0;

        if (!_.options.sequential) {
            _.defined_ids.clearRetainingCapacity();
            _.structures.clearLocal();
        }

        if (reset || !reuse) {
            _.position = 0;
            _.start = 0;
        }
        if (reserve) {
            const pad: usize = 8;
            try _.ensureSpace(pad);
            for (i of 0..pad) {
                if (_.has_external_buf) {
                    let buf = _.external_buf.?;
                    buf[_.position + i] = 0;
                } else {
                    _.target.items[_.position + i] = 0;
                }
            }
            _.start = _.position;
            _.position += pad;
        } else {
            _.start = _.position;
        }

        try _.writeValue(val, 0);
        _.offset = _.position;

        const src = if (_.has_external_buf)
            _.external_buf.?[_.start.._.position]
        else
            _.target.items[_.start.._.position];

        return try unsafe { _.allocator.dupe(u8, src) };
    }

    pub fn encode(*_, val: Value): ([]u8)! {
        return _.pack(val, 0);
    }

    pub fn packMultiple(*_, values: []const Value): ([]u8)! {
        _.position = 0;
        _.start = 0;
        if (!_.options.sequential) {
            _.defined_ids.clearRetainingCapacity();
            _.structures.clearLocal();
        }
        for (i of 0..values.len) {
            try _.writeValue(values[i], 0);
        }
        _.offset = _.position;
        const src = if (_.has_external_buf)
            _.external_buf.?[0.._.position]
        else
            _.target.items[0.._.position];
        return try unsafe { _.allocator.dupe(u8, src) };
    }
}

pub type Encoder = Packr;

pub fn pack(allocator: std.mem.Allocator, val: Value): ([]u8)! {
    let p = Packr.init(allocator, Options { use_records: false });
    defer p.deinit();
    return p.pack(val, 0);
}

pub fn encode(allocator: std.mem.Allocator, val: Value): ([]u8)! {
    return pack(allocator, val);
}
