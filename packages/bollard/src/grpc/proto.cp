// BuildKit Protobuf3 wire encoder/decoder and LLB Op builders (SourceOp, ExecOp, FileOp, Stat, DiffCopyPacket).
// Provides self-contained, zero-dependency wire serialization for BuildKit Control, FileSync, and Gateway RPCs.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { StringPair } from "../docker_types.cp";
import { DiffCopyPacket, DiffCopyPacketType } from "./filesync_server.cp";
import { ImageBuildPlatform } from "./build.cp";
import { LlbDefinition } from "./driver_types.cp";

/// Protobuf3 wire types.
pub const WIRE_VARINT: u32 = 0;
pub const WIRE_FIXED64: u32 = 1;
pub const WIRE_LEN: u32 = 2;
pub const WIRE_FIXED32: u32 = 5;

/// Protobuf3 wire encoder backed by `OwnedBytes`.
pub struct ProtoWriter {
    pub buf: OwnedBytes,

    pub static fn init(): ProtoWriter {
        return ProtoWriter { buf: OwnedBytes.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.buf.deinit();
    }

    pub fn writeVarint(*_, alloc: std.mem.Allocator, value: u64): !void {
        if (_.buf.buf.len == 0) _.buf.alloc = alloc;
        let v = value;
        while (v >= 0x80) {
            try _.buf.appendByte(u8((v & 0x7F) | 0x80));
            v >>= 7;
        }
        try _.buf.appendByte(u8(v));
    }

    pub fn writeTag(*_, alloc: std.mem.Allocator, field_num: u32, wire_type: u32): !void {
        const tag = (u64(field_num) << 3) | u64(wire_type & 0x7);
        try _.writeVarint(alloc, tag);
    }

    pub fn writeU32Field(*_, alloc: std.mem.Allocator, field_num: u32, value: u32): !void {
        if (value == 0) return;
        try _.writeTag(alloc, field_num, WIRE_VARINT);
        try _.writeVarint(alloc, u64(value));
    }

    pub fn writeI32Field(*_, alloc: std.mem.Allocator, field_num: u32, value: i32): !void {
        if (value == 0) return;
        try _.writeTag(alloc, field_num, WIRE_VARINT);
        const bits: u64 = @bitCast(i64(value));
        try _.writeVarint(alloc, bits);
    }

    pub fn writeI64Field(*_, alloc: std.mem.Allocator, field_num: u32, value: i64): !void {
        if (value == 0) return;
        try _.writeTag(alloc, field_num, WIRE_VARINT);
        const bits: u64 = @bitCast(value);
        try _.writeVarint(alloc, bits);
    }

    pub fn writeBoolField(*_, alloc: std.mem.Allocator, field_num: u32, value: bool): !void {
        if (!value) return;
        try _.writeTag(alloc, field_num, WIRE_VARINT);
        try _.writeVarint(alloc, 1);
    }

    pub fn writeBytesField(*_, alloc: std.mem.Allocator, field_num: u32, data: []const u8): !void {
        if (data.len == 0) return;
        try _.writeTag(alloc, field_num, WIRE_LEN);
        try _.writeVarint(alloc, u64(data.len));
        if (_.buf.buf.len == 0) _.buf.alloc = alloc;
        try _.buf.appendSlice(data);
    }

    pub fn writeStringField(*_, alloc: std.mem.Allocator, field_num: u32, text: []const u8): !void {
        try _.writeBytesField(alloc, field_num, text);
    }

    pub fn writeMapEntryField(*_, alloc: std.mem.Allocator, field_num: u32, key: []const u8, value: []const u8): !void {
        let entry = ProtoWriter.init();
        defer entry.deinit(alloc);
        try entry.writeStringField(alloc, 1, key);
        try entry.writeStringField(alloc, 2, value);
        try _.writeTag(alloc, field_num, WIRE_LEN);
        try _.writeVarint(alloc, u64(entry.buf.items.len));
        if (_.buf.buf.len == 0) _.buf.alloc = alloc;
        try _.buf.appendSlice(entry.buf.items);
    }

    pub fn toOwnedSlice(*_, alloc: std.mem.Allocator): ![]u8 {
        if (_.buf.buf.len == 0) _.buf.alloc = alloc;
        return _.buf.toOwnedSlice();
    }
}

/// Decoded Protobuf3 field header (field number + wire type).
pub struct ProtoTag {
    pub field_num: u32,
    pub wire_type: u32,
}

/// Zero-copy Protobuf3 wire reader over a byte slice.
pub struct ProtoReader {
    pub data: []const u8,
    pub pos: usize,

    pub static fn init(data: []const u8): ProtoReader {
        return ProtoReader { data: data, pos: 0 };
    }

    pub fn isEof(): bool {
        return _.pos >= _.data.len;
    }

    pub fn readVarint(*_): u64? {
        let result: u64 = 0;
        let shift: u6 = 0;
        while (_.pos < _.data.len) {
            const b = _.data[_.pos];
            _.pos += 1;
            result |= u64(b & 0x7F) << shift;
            if ((b & 0x80) == 0) return result;
            if (shift >= 63) return null;
            shift += 7;
        }
        return null;
    }

    pub fn readTag(*_): ProtoTag? {
        if (_.pos >= _.data.len) return null;
        const raw = _.readVarint() orelse return null;
        return ProtoTag {
            field_num: u32(raw >> 3),
            wire_type: u32(raw & 0x7),
        };
    }

    pub fn readBytes(*_): ([]const u8)? {
        const len_u64 = _.readVarint() orelse return null;
        const len = usize(len_u64);
        if (_.pos + len > _.data.len) return null;
        const slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return slice;
    }

    pub fn skipField(*_, wire_type: u32): bool {
        if (wire_type == WIRE_VARINT) {
            return _.readVarint() != null;
        }
        if (wire_type == WIRE_FIXED64) {
            if (_.pos + 8 > _.data.len) return false;
            _.pos += 8;
            return true;
        }
        if (wire_type == WIRE_LEN) {
            return _.readBytes() != null;
        }
        if (wire_type == WIRE_FIXED32) {
            if (_.pos + 4 > _.data.len) return false;
            _.pos += 4;
            return true;
        }
        return false;
    }
}

/// Encode a `DiffCopyPacket` into BuildKit `fsutil.types.Packet` Protobuf3 wire bytes.
/// Field numbers match `fsutil/types/wire.proto`:
/// 1: type (enum), 2: stat (Stat), 3: ID (uint32), 4: data (bytes).
pub fn encodeDiffCopyPacketAlloc(alloc: std.mem.Allocator, pkt: *const DiffCopyPacket): ![]u8 {
    let w = ProtoWriter.init();
    errdefer w.deinit(alloc);

    const ptype_i32: i32 = @intFromEnum(pkt.packet_type);
    try w.writeI32Field(alloc, 1, ptype_i32);

    if (sp := pkt.stat_path) {
        let sw = ProtoWriter.init();
        defer sw.deinit(alloc);
        try sw.writeStringField(alloc, 1, sp);
        try sw.writeU32Field(alloc, 2, pkt.stat_mode);
        try sw.writeI64Field(alloc, 5, pkt.stat_size);
        try sw.writeI64Field(alloc, 6, pkt.stat_mtime_ns);
        try w.writeBytesField(alloc, 2, sw.buf.items);
    }

    try w.writeU32Field(alloc, 3, pkt.id);
    try w.writeBytesField(alloc, 4, pkt.data);
    return w.toOwnedSlice(alloc);
}

/// Decode BuildKit `fsutil.types.Packet` Protobuf3 wire bytes back into a `DiffCopyPacket`.
pub fn decodeDiffCopyPacketAlloc(alloc: std.mem.Allocator, wire: []const u8): !DiffCopyPacket? {
    let r = ProtoReader.init(wire);
    let pkt = DiffCopyPacket {
        packet_type: DiffCopyPacketType.PacketStat,
        id: 0,
        stat_path: null,
        stat_mode: 0,
        stat_size: 0,
        stat_mtime_ns: 0,
        data: [],
    };
    errdefer pkt.deinit(alloc);

    while (!r.isEof()) {
        const tag = r.readTag() orelse return null;
        if (tag.field_num == 1 && tag.wire_type == WIRE_VARINT) {
            const v = r.readVarint() orelse return null;
            if (v == 0) pkt.packet_type = DiffCopyPacketType.PacketStat
            else if (v == 1) pkt.packet_type = DiffCopyPacketType.PacketReq
            else if (v == 2) pkt.packet_type = DiffCopyPacketType.PacketData
            else if (v == 3) pkt.packet_type = DiffCopyPacketType.PacketFin
            else pkt.packet_type = DiffCopyPacketType.PacketErr;
        } else if (tag.field_num == 2 && tag.wire_type == WIRE_LEN) {
            const stat_bytes = r.readBytes() orelse return null;
            let sr = ProtoReader.init(stat_bytes);
            while (!sr.isEof()) {
                const stag = sr.readTag() orelse return null;
                if (stag.field_num == 1 && stag.wire_type == WIRE_LEN) {
                    const p = sr.readBytes() orelse return null;
                    if (old := pkt.stat_path) unsafe { alloc.free(old); }
                    pkt.stat_path = try unsafe { alloc.dupe(u8, p) };
                } else if (stag.field_num == 2 && stag.wire_type == WIRE_VARINT) {
                    const m = sr.readVarint() orelse return null;
                    pkt.stat_mode = u32(m);
                } else if (stag.field_num == 5 && stag.wire_type == WIRE_VARINT) {
                    const sz = sr.readVarint() orelse return null;
                    pkt.stat_size = @bitCast(sz);
                } else if (stag.field_num == 6 && stag.wire_type == WIRE_VARINT) {
                    const mt = sr.readVarint() orelse return null;
                    pkt.stat_mtime_ns = @bitCast(mt);
                } else {
                    if (!sr.skipField(stag.wire_type)) return null;
                }
            }
        } else if (tag.field_num == 3 && tag.wire_type == WIRE_VARINT) {
            const id_val = r.readVarint() orelse return null;
            pkt.id = u32(id_val);
        } else if (tag.field_num == 4 && tag.wire_type == WIRE_LEN) {
            const d = r.readBytes() orelse return null;
            if (pkt.data.len > 0) unsafe { alloc.free(pkt.data); }
            pkt.data = try unsafe { alloc.dupe(u8, d) };
        } else {
            if (!r.skipField(tag.wire_type)) return null;
        }
    }
    return pkt;
}

/// BuildKit LLB `pb.SourceOp` builder (e.g. `docker-image://alpine:latest`, `local://context`).
pub struct LlbSourceOp {
    pub identifier: []const u8,
    pub attrs: []const StringPair = [],
    pub platform: ImageBuildPlatform? = null,

    pub static fn dockerImage(image_ref: []const u8): LlbSourceOp {
        return LlbSourceOp { identifier: image_ref };
    }

    pub static fn localContext(name: []const u8): LlbSourceOp {
        return LlbSourceOp { identifier: name };
    }

    /// Encode this `SourceOp` wrapped in a `pb.Op` message (`Op.source = field 3`).
    pub fn encodeOpAlloc(alloc: std.mem.Allocator): ![]u8 {
        let src_w = ProtoWriter.init();
        defer src_w.deinit(alloc);
        try src_w.writeStringField(alloc, 1, _.identifier);
        let i: usize = 0;
        while (i < _.attrs.len) {
            try src_w.writeMapEntryField(alloc, 2, _.attrs[i].key, _.attrs[i].value);
            i += 1;
        }

        let op_w = ProtoWriter.init();
        errdefer op_w.deinit(alloc);
        try op_w.writeBytesField(alloc, 3, src_w.buf.items);
        if (plat := _.platform) {
            let pw = ProtoWriter.init();
            defer pw.deinit(alloc);
            try pw.writeStringField(alloc, 1, plat.architecture);
            try pw.writeStringField(alloc, 2, plat.os);
            if (v := plat.variant) try pw.writeStringField(alloc, 5, v);
            try op_w.writeBytesField(alloc, 10, pw.buf.items);
        }
        return op_w.toOwnedSlice(alloc);
    }
}

/// BuildKit LLB `pb.ExecOp` builder (`RUN` command inside a container rootfs).
pub struct LlbExecOp {
    pub args: []const []const u8 = [],
    pub env: []const []const u8 = [],
    pub cwd: []const u8 = "/",
    pub user: []const u8 = "",
    pub input_digest: []const u8 = "",

    /// Encode this `ExecOp` wrapped in a `pb.Op` message (`Op.inputs = field 1`, `Op.exec = field 2`).
    pub fn encodeOpAlloc(alloc: std.mem.Allocator): ![]u8 {
        let meta_w = ProtoWriter.init();
        defer meta_w.deinit(alloc);
        let i: usize = 0;
        while (i < _.args.len) {
            try meta_w.writeStringField(alloc, 1, _.args[i]);
            i += 1;
        }
        let j: usize = 0;
        while (j < _.env.len) {
            try meta_w.writeStringField(alloc, 2, _.env[j]);
            j += 1;
        }
        try meta_w.writeStringField(alloc, 3, _.cwd);
        try meta_w.writeStringField(alloc, 4, _.user);

        let exec_w = ProtoWriter.init();
        defer exec_w.deinit(alloc);
        try exec_w.writeBytesField(alloc, 1, meta_w.buf.items);

        let op_w = ProtoWriter.init();
        errdefer op_w.deinit(alloc);
        if (_.input_digest.len > 0) {
            let inp_w = ProtoWriter.init();
            defer inp_w.deinit(alloc);
            try inp_w.writeStringField(alloc, 1, _.input_digest);
            try op_w.writeBytesField(alloc, 1, inp_w.buf.items);
        }
        try op_w.writeBytesField(alloc, 2, exec_w.buf.items);
        return op_w.toOwnedSlice(alloc);
    }
}

/// Compute the SHA-256 content digest `"sha256:<hex>"` of a serialized LLB `pb.Op` vertex.
pub fn computeLlbOpDigestAlloc(alloc: std.mem.Allocator, op_bytes: []const u8): ![]u8 {
    let digest: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(op_bytes, &digest, .{});
    const hex_chars = "0123456789abcdef";
    let out = try unsafe { alloc.alloc(u8, 7 + 64) };
    @memcpy(out[0..7], "sha256:");
    let i: usize = 0;
    while (i < 32) {
        out[7 + i * 2] = hex_chars[(digest[i] >> 4) & 0x0F];
        out[7 + i * 2 + 1] = hex_chars[digest[i] & 0x0F];
        i += 1;
    }
    return out;
}

/// Encode an entire `LlbDefinition` into BuildKit `pb.Definition` wire bytes (`field 1: repeated bytes def`).
pub fn encodeLlbDefinitionAlloc(alloc: std.mem.Allocator, def: *const LlbDefinition): ![]u8 {
    let w = ProtoWriter.init();
    errdefer w.deinit(alloc);
    let i: usize = 0;
    while (i < def.ops.items.len) {
        try w.writeBytesField(alloc, 1, def.ops.items[i]);
        i += 1;
    }
    return w.toOwnedSlice(alloc);
}
