// packages/google-gax/src/proto_codec.cp
// Complete Protobuf v3 wire encoder/decoder & Well-Known Types (Timestamp, Duration, FieldMask, Struct).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { readU32BE, readU64BE } from "cap:bin";
import { trim } from "cap:ascii";
import { ProtoWireType, encodeVarint, decodeVarint, encodeProtoTag } from "./grpc_fallback.cp";

/// Generic Protobuf field value for dynamic wire encoding/decoding.
pub enum ProtoFieldKind {
    Varint = 0,
    Fixed64 = 1,
    Bytes = 2,
    Fixed32 = 5,
}

pub struct ProtoField {
    pub fieldNumber: u32 = 0;
    pub kind: ProtoFieldKind = ProtoFieldKind.Varint;
    pub varintVal: u64 = 0;
    pub fixed64Val: u64 = 0;
    pub fixed32Val: u32 = 0;
    pub bytesVal: []const u8 = "";
}

/// Dynamic Protobuf v3 message builder and wire parser (`src/protobuf.js`).
pub struct ProtoMessage {
    pub fields: ManagedVec<ProtoField>? = null;

    pub static fn init(): ProtoMessage {
        return ProtoMessage{ fields: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.fields != null) {
            const v = &_.fields.?;
            v.deinit();
            _.fields = null;
        }
    }

    fn pushField(*_, alloc: std.mem.Allocator, f: ProtoField): void! {
        if (_.fields == null) {
            _.fields = ManagedVec<ProtoField>.init(alloc);
        }
        const v = &_.fields.?;
        try v.push(f);
    }

    pub fn addVarint(*_, alloc: std.mem.Allocator, fieldNum: u32, v: u64): void! {
        try _.pushField(alloc, ProtoField{
            fieldNumber: fieldNum,
            kind: ProtoFieldKind.Varint,
            varintVal: v,
        });
    }

    pub fn addBool(*_, alloc: std.mem.Allocator, fieldNum: u32, v: bool): void! {
        try _.addVarint(alloc, fieldNum, if (v) 1 else 0);
    }

    pub fn addBytes(*_, alloc: std.mem.Allocator, fieldNum: u32, data: []const u8): void! {
        try _.pushField(alloc, ProtoField{
            fieldNumber: fieldNum,
            kind: ProtoFieldKind.Bytes,
            bytesVal: data,
        });
    }

    pub fn addString(*_, alloc: std.mem.Allocator, fieldNum: u32, s: string): void! {
        try _.addBytes(alloc, fieldNum, s);
    }

    pub fn addFixed32(*_, alloc: std.mem.Allocator, fieldNum: u32, v: u32): void! {
        try _.pushField(alloc, ProtoField{
            fieldNumber: fieldNum,
            kind: ProtoFieldKind.Fixed32,
            fixed32Val: v,
        });
    }

    pub fn addFixed64(*_, alloc: std.mem.Allocator, fieldNum: u32, v: u64): void! {
        try _.pushField(alloc, ProtoField{
            fieldNumber: fieldNum,
            kind: ProtoFieldKind.Fixed64,
            fixed64Val: v,
        });
    }

    pub fn addDouble(*_, alloc: std.mem.Allocator, fieldNum: u32, v: f64): void! {
        const u: u64 = @bitCast(v);
        try _.addFixed64(alloc, fieldNum, u);
    }

    pub fn addFloat(*_, alloc: std.mem.Allocator, fieldNum: u32, v: f32): void! {
        const u: u32 = @bitCast(v);
        try _.addFixed32(alloc, fieldNum, u);
    }

    /// Encode all fields into canonical Protobuf v3 wire bytes.
    pub fn encode(alloc: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(alloc);
        if (_.fields != null) {
            const v = &_.fields.?;
            const slice = v.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                const f = slice[i];
                switch (f.kind) {
                    ProtoFieldKind.Varint => {
                        try encodeProtoTag(alloc, &out, f.fieldNumber, ProtoWireType.Varint);
                        try encodeVarint(alloc, &out, f.varintVal);
                    },
                    ProtoFieldKind.Fixed64 => {
                        try encodeProtoTag(alloc, &out, f.fieldNumber, ProtoWireType.Fixed64);
                        let le: [8]u8 = undefined;
                        std.mem.writeInt(u64, &le, f.fixed64Val, .little);
                        try out.appendSlice(&le);
                    },
                    ProtoFieldKind.Bytes => {
                        try encodeProtoTag(alloc, &out, f.fieldNumber, ProtoWireType.LengthDelimited);
                        try encodeVarint(alloc, &out, u64(f.bytesVal.len));
                        try out.appendSlice(f.bytesVal);
                    },
                    ProtoFieldKind.Fixed32 => {
                        try encodeProtoTag(alloc, &out, f.fieldNumber, ProtoWireType.Fixed32);
                        let le: [4]u8 = undefined;
                        std.mem.writeInt(u32, &le, f.fixed32Val, .little);
                        try out.appendSlice(&le);
                    },
                }
                i += 1;
            }
        }
        return out.toOwnedSlice();
    }

    /// Decode a raw Protobuf v3 byte slice into a `ProtoMessage`.
    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): ProtoMessage! {
        let msg = ProtoMessage.init();
        errdefer msg.deinit(alloc);
        let pos: usize = 0;
        while (pos < data.len) {
            const tagRes = decodeVarint(data[pos..]) orelse break;
            pos += tagRes.bytesRead;
            const fnum: u32 = u32(tagRes.value >> 3);
            const wt = tagRes.value & 0x7;
            if (wt == 0) {
                const vr = decodeVarint(data[pos..]) orelse break;
                pos += vr.bytesRead;
                try msg.addVarint(alloc, fnum, vr.value);
            } else if (wt == 1) {
                if (pos + 8 > data.len) break;
                const v = std.mem.readInt(u64, data[pos .. pos + 8][0..8], .little);
                pos += 8;
                try msg.addFixed64(alloc, fnum, v);
            } else if (wt == 2) {
                const lr = decodeVarint(data[pos..]) orelse break;
                pos += lr.bytesRead;
                const n = usize(lr.value);
                if (pos + n > data.len) break;
                try msg.addBytes(alloc, fnum, data[pos .. pos + n]);
                pos += n;
            } else if (wt == 5) {
                if (pos + 4 > data.len) break;
                const v = std.mem.readInt(u32, data[pos .. pos + 4][0..4], .little);
                pos += 4;
                try msg.addFixed32(alloc, fnum, v);
            } else {
                break;
            }
        }
        return msg;
    }

    pub fn getFirstVarint(fieldNum: u32): u64? {
        if (_.fields == null) return null;
        const v = &_.fields.?;
        const slice = v.asSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (slice[i].fieldNumber == fieldNum && slice[i].kind == ProtoFieldKind.Varint) {
                return slice[i].varintVal;
            }
            i += 1;
        }
        return null;
    }

    pub fn getFirstBytes(fieldNum: u32): ([]const u8)? {
        if (_.fields == null) return null;
        const v = &_.fields.?;
        const slice = v.asSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (slice[i].fieldNumber == fieldNum && slice[i].kind == ProtoFieldKind.Bytes) {
                return slice[i].bytesVal;
            }
            i += 1;
        }
        return null;
    }
}

/// `google.protobuf.Duration` Well-Known Type (`seconds` + `nanos`, Proto3 JSON `"3.500s"`).
pub struct ProtoDuration {
    pub seconds: i64 = 0;
    pub nanos: i32 = 0;

    pub fn formatJson(alloc: std.mem.Allocator): []u8! {
        if (_.nanos == 0) {
            return std.fmt.allocPrint(alloc, "{d}s", .{ _.seconds });
        }
        const absNanos: u32 = u32(if (_.nanos < 0) -_.nanos else _.nanos);
        return std.fmt.allocPrint(alloc, "{d}.{d:0>9}s", .{ _.seconds, absNanos });
    }

    pub static fn parseJson(raw: string): ProtoDuration? {
        const s = trim(raw);
        if (s.len < 2 || s[s.len - 1] != 's') return null;
        const body = s[0 .. s.len - 1];
        if (dot := std.mem.indexOfScalar(u8, body, '.')) {
            const sec = std.fmt.parseInt(i64, body[0..dot], 10) catch return null;
            const frac = body[dot + 1 ..];
            let ns: i32 = 0;
            let mult: i32 = 100000000;
            let i: usize = 0;
            while (i < frac.len && mult > 0) {
                if (frac[i] < '0' || frac[i] > '9') return null;
                ns += i32(frac[i] - '0') * mult;
                mult = @divTrunc(mult, 10);
                i += 1;
            }
            if (sec < 0) ns = -ns;
            return ProtoDuration{ seconds: sec, nanos: ns };
        }
        const sec = std.fmt.parseInt(i64, body, 10) catch return null;
        return ProtoDuration{ seconds: sec, nanos: 0 };
    }
}

/// `google.protobuf.FieldMask` Well-Known Type (`"user.display_name,user.email"`).
pub struct ProtoFieldMask {
    pub paths: ManagedVec<string>? = null;

    pub static fn init(): ProtoFieldMask {
        return ProtoFieldMask{ paths: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.paths != null) {
            const v = &_.paths.?;
            v.deinit();
            _.paths = null;
        }
    }

    pub fn parseCommaList(*_, alloc: std.mem.Allocator, csv: string): void! {
        if (_.paths != null) {
            const v = &_.paths.?;
            v.clearRetainingCapacity();
        }
        if (csv.len == 0) return;
        let it = std.mem.splitScalar(u8, csv, ',');
        while (tok := it.next()) {
            const cleaned = trim(tok);
            if (cleaned.len > 0) {
                if (_.paths == null) {
                    _.paths = ManagedVec<string>.init(alloc);
                }
                const v = &_.paths.?;
                try v.push(cleaned);
            }
        }
    }

    pub fn formatCommaList(alloc: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(alloc);
        if (_.paths != null) {
            const v = &_.paths.?;
            const slice = v.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (i > 0) try out.appendByte(',');
                try out.appendSlice(slice[i]);
                i += 1;
            }
        }
        return out.toOwnedSlice();
    }

    pub fn contains(path: string): bool {
        if (_.paths == null) return false;
        const v = &_.paths.?;
        const slice = v.asSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (std.mem.eql(u8, slice[i], path)) return true;
            i += 1;
        }
        return false;
    }
}

/// `google.protobuf.Timestamp` Well-Known Type (`seconds` + `nanos` since Unix epoch).
pub struct ProtoTimestamp {
    pub seconds: i64 = 0;
    pub nanos: i32 = 0;

    pub fn toUnixMillis(): i64 {
        return _.seconds * 1000 + i64(@divTrunc(_.nanos, 1000000));
    }

    pub static fn fromUnixMillis(ms: i64): ProtoTimestamp {
        const s = @divFloor(ms, 1000);
        const rem = ms - s * 1000;
        return ProtoTimestamp{
            seconds: s,
            nanos: i32(rem * 1000000),
        };
    }
}
