// quick-protobuf/src/writer.cp
// Protobuf binary serialization (`Writer`, `BytesWriter`, `VecWriter`)
// matching crates.io/quick-protobuf@0.8.1 (src/writer.rs).

const std = @import("std");
import { writeU32LE, writeU64LE } from "cap:bin";
import { PbErrorSet } from "./errors.cp";
import {
    zigzagEncode32,
    zigzagEncode64,
    sizeofLen,
    sizeofInt32,
    sizeofInt64,
    sizeofUint32,
    sizeofUint64,
    sizeofSint32,
    sizeofSint64,
    sizeofBool,
} from "./sizeofs.cp";
import { UnknownValueKind, UnknownField, UnknownFields } from "./message.cp";

pub struct WriterBackendVTable {
    pub write_u8: *const fn (ctx: *anyopaque, x: u8) !void,
    pub write_u32: *const fn (ctx: *anyopaque, x: u32) !void,
    pub write_i32: *const fn (ctx: *anyopaque, x: i32) !void,
    pub write_f32: *const fn (ctx: *anyopaque, x: f32) !void,
    pub write_u64: *const fn (ctx: *anyopaque, x: u64) !void,
    pub write_i64: *const fn (ctx: *anyopaque, x: i64) !void,
    pub write_f64: *const fn (ctx: *anyopaque, x: f64) !void,
    pub write_all: *const fn (ctx: *anyopaque, buf: []const u8) !void,
}

pub struct DynWriterBackend {
    pub ctx: *anyopaque,
    pub vtable: *const WriterBackendVTable,

    pub fn pbWriteU8(*_, x: u8): !void { return _.vtable.write_u8(_.ctx, x); }
    pub fn pbWriteU32(*_, x: u32): !void { return _.vtable.write_u32(_.ctx, x); }
    pub fn pbWriteI32(*_, x: i32): !void { return _.vtable.write_i32(_.ctx, x); }
    pub fn pbWriteF32(*_, x: f32): !void { return _.vtable.write_f32(_.ctx, x); }
    pub fn pbWriteU64(*_, x: u64): !void { return _.vtable.write_u64(_.ctx, x); }
    pub fn pbWriteI64(*_, x: i64): !void { return _.vtable.write_i64(_.ctx, x); }
    pub fn pbWriteF64(*_, x: f64): !void { return _.vtable.write_f64(_.ctx, x); }
    pub fn pbWriteAll(*_, buf: []const u8): !void { return _.vtable.write_all(_.ctx, buf); }
}

pub struct BytesWriter {
    pub buf: []u8,
    pub cursor: usize,

    pub static fn init(buf: []u8): BytesWriter { return BytesWriter { buf: buf, cursor: 0 }; }
    pub fn written(): []const u8 { return _.buf[0.._.cursor]; }
    pub fn remaining(): usize { return _.buf.len - _.cursor; }

    pub fn pbWriteU8(*_, x: u8): !void {
        if (_.buf.len - _.cursor < 1) return PbErrorSet.UnexpectedEndOfBuffer;
        _.buf[_.cursor] = x;
        _.cursor += 1;
    }

    pub fn pbWriteU32(*_, x: u32): !void {
        if (_.buf.len - _.cursor < 4) return PbErrorSet.UnexpectedEndOfBuffer;
        * = writeU32LE(_.buf, _.cursor, x);
        _.cursor += 4;
    }

    pub fn pbWriteI32(*_, x: i32): !void { return _.pbWriteU32(@bitCast(x)); }
    pub fn pbWriteF32(*_, x: f32): !void { return _.pbWriteU32(@bitCast(x)); }

    pub fn pbWriteU64(*_, x: u64): !void {
        if (_.buf.len - _.cursor < 8) return PbErrorSet.UnexpectedEndOfBuffer;
        * = writeU64LE(_.buf, _.cursor, x);
        _.cursor += 8;
    }

    pub fn pbWriteI64(*_, x: i64): !void { return _.pbWriteU64(@bitCast(x)); }
    pub fn pbWriteF64(*_, x: f64): !void { return _.pbWriteU64(@bitCast(x)); }

    pub fn pbWriteAll(*_, data: []const u8): !void {
        if (_.buf.len - _.cursor < data.len) return PbErrorSet.UnexpectedEndOfBuffer;
        @memcpy(_.buf[_.cursor .. _.cursor + data.len], data);
        _.cursor += data.len;
    }

    pub fn asBackend(*_): DynWriterBackend {
        return unsafe { DynWriterBackend { ctx: @ptrCast(_), vtable: &BYTES_WRITER_VTABLE } };
    }
}

fn bwWriteU8(ctx: *anyopaque, x: u8): !void { return unsafe { (@as(*BytesWriter, @ptrCast(ctx))).pbWriteU8(x) }; }
fn bwWriteU32(ctx: *anyopaque, x: u32): !void { return unsafe { (@as(*BytesWriter, @ptrCast(ctx))).pbWriteU32(x) }; }
fn bwWriteI32(ctx: *anyopaque, x: i32): !void { return unsafe { (@as(*BytesWriter, @ptrCast(ctx))).pbWriteI32(x) }; }
fn bwWriteF32(ctx: *anyopaque, x: f32): !void { return unsafe { (@as(*BytesWriter, @ptrCast(ctx))).pbWriteF32(x) }; }
fn bwWriteU64(ctx: *anyopaque, x: u64): !void { return unsafe { (@as(*BytesWriter, @ptrCast(ctx))).pbWriteU64(x) }; }
fn bwWriteI64(ctx: *anyopaque, x: i64): !void { return unsafe { (@as(*BytesWriter, @ptrCast(ctx))).pbWriteI64(x) }; }
fn bwWriteF64(ctx: *anyopaque, x: f64): !void { return unsafe { (@as(*BytesWriter, @ptrCast(ctx))).pbWriteF64(x) }; }
fn bwWriteAll(ctx: *anyopaque, buf: []const u8): !void { return unsafe { (@as(*BytesWriter, @ptrCast(ctx))).pbWriteAll(buf) }; }

const BYTES_WRITER_VTABLE: WriterBackendVTable = WriterBackendVTable {
    write_u8: bwWriteU8, write_u32: bwWriteU32, write_i32: bwWriteI32, write_f32: bwWriteF32,
    write_u64: bwWriteU64, write_i64: bwWriteI64, write_f64: bwWriteF64, write_all: bwWriteAll,
};

pub struct VecWriter {
    pub allocator: std.mem.Allocator,
    pub list: std.ArrayList(u8),

    pub static fn init(allocator: std.mem.Allocator): VecWriter {
        return VecWriter { allocator: allocator, list: .empty };
    }

    pub static fn initCapacity(allocator: std.mem.Allocator, cap: usize): !VecWriter {
        let list: std.ArrayList(u8) = .empty;
        list.ensureTotalCapacity(allocator, cap) catch return PbErrorSet.OutOfMemory;
        return VecWriter { allocator: allocator, list: list };
    }

    pub fn deinit(*_) { _.list.deinit(_.allocator); }
    pub fn items(): []const u8 { return _.list.items; }
    pub fn toOwnedSlice(*_): ![]u8 { return _.list.toOwnedSlice(_.allocator) catch return PbErrorSet.OutOfMemory; }
    pub fn pbWriteU8(*_, x: u8): !void { _.list.append(_.allocator, x) catch return PbErrorSet.OutOfMemory; }

    pub fn pbWriteU32(*_, x: u32): !void {
        let tmp: [4]u8 = undefined;
        * = writeU32LE(tmp[0..], 0, x);
        _.list.appendSlice(_.allocator, tmp[0..]) catch return PbErrorSet.OutOfMemory;
    }

    pub fn pbWriteI32(*_, x: i32): !void { return _.pbWriteU32(@bitCast(x)); }
    pub fn pbWriteF32(*_, x: f32): !void { return _.pbWriteU32(@bitCast(x)); }

    pub fn pbWriteU64(*_, x: u64): !void {
        let tmp: [8]u8 = undefined;
        * = writeU64LE(tmp[0..], 0, x);
        _.list.appendSlice(_.allocator, tmp[0..]) catch return PbErrorSet.OutOfMemory;
    }

    pub fn pbWriteI64(*_, x: i64): !void { return _.pbWriteU64(@bitCast(x)); }
    pub fn pbWriteF64(*_, x: f64): !void { return _.pbWriteU64(@bitCast(x)); }
    pub fn pbWriteAll(*_, data: []const u8): !void { _.list.appendSlice(_.allocator, data) catch return PbErrorSet.OutOfMemory; }

    pub fn asBackend(*_): DynWriterBackend {
        return unsafe { DynWriterBackend { ctx: @ptrCast(_), vtable: &VEC_WRITER_VTABLE } };
    }
}

fn vwWriteU8(ctx: *anyopaque, x: u8): !void { return unsafe { (@as(*VecWriter, @ptrCast(ctx))).pbWriteU8(x) }; }
fn vwWriteU32(ctx: *anyopaque, x: u32): !void { return unsafe { (@as(*VecWriter, @ptrCast(ctx))).pbWriteU32(x) }; }
fn vwWriteI32(ctx: *anyopaque, x: i32): !void { return unsafe { (@as(*VecWriter, @ptrCast(ctx))).pbWriteI32(x) }; }
fn vwWriteF32(ctx: *anyopaque, x: f32): !void { return unsafe { (@as(*VecWriter, @ptrCast(ctx))).pbWriteF32(x) }; }
fn vwWriteU64(ctx: *anyopaque, x: u64): !void { return unsafe { (@as(*VecWriter, @ptrCast(ctx))).pbWriteU64(x) }; }
fn vwWriteI64(ctx: *anyopaque, x: i64): !void { return unsafe { (@as(*VecWriter, @ptrCast(ctx))).pbWriteI64(x) }; }
fn vwWriteF64(ctx: *anyopaque, x: f64): !void { return unsafe { (@as(*VecWriter, @ptrCast(ctx))).pbWriteF64(x) }; }
fn vwWriteAll(ctx: *anyopaque, buf: []const u8): !void { return unsafe { (@as(*VecWriter, @ptrCast(ctx))).pbWriteAll(buf) }; }

const VEC_WRITER_VTABLE: WriterBackendVTable = WriterBackendVTable {
    write_u8: vwWriteU8, write_u32: vwWriteU32, write_i32: vwWriteI32, write_f32: vwWriteF32,
    write_u64: vwWriteU64, write_i64: vwWriteI64, write_f64: vwWriteF64, write_all: vwWriteAll,
};

pub type WriteMessageFn = *const fn (ctx: *const anyopaque, writer: *Writer) !void;
pub type GetSizeFn = *const fn (ctx: *const anyopaque) usize;

pub struct Writer {
    pub inner: DynWriterBackend,

    pub static fn init(backend: DynWriterBackend): Writer { return Writer { inner: backend }; }
    pub fn writeU8(*_, byte: u8): !void { return _.inner.pbWriteU8(byte); }

    pub fn writeVarint(*_, val: u64): !void {
        let v = val;
        while (v > 0x7F) {
            try _.inner.pbWriteU8(((v & 0x7F) as u8) | 0x80);
            v >>= 7;
        }
        return _.inner.pbWriteU8(v as u8);
    }

    pub fn writeTag(*_, tag: u32): !void { return _.writeVarint(tag as u64); }
    pub fn writeInt32(*_, v: i32): !void { return _.writeVarint(@bitCast(v as i64)); }
    pub fn writeInt64(*_, v: i64): !void { return _.writeVarint(@bitCast(v)); }
    pub fn writeUint32(*_, v: u32): !void { return _.writeVarint(v as u64); }
    pub fn writeUint64(*_, v: u64): !void { return _.writeVarint(v); }
    pub fn writeSint32(*_, v: i32): !void { return _.writeVarint(zigzagEncode32(v) as u64); }
    pub fn writeSint64(*_, v: i64): !void { return _.writeVarint(zigzagEncode64(v)); }
    pub fn writeFixed64(*_, v: u64): !void { return _.inner.pbWriteU64(v); }
    pub fn writeFixed32(*_, v: u32): !void { return _.inner.pbWriteU32(v); }
    pub fn writeSfixed64(*_, v: i64): !void { return _.inner.pbWriteI64(v); }
    pub fn writeSfixed32(*_, v: i32): !void { return _.inner.pbWriteI32(v); }
    pub fn writeFloat(*_, v: f32): !void { return _.inner.pbWriteF32(v); }
    pub fn writeDouble(*_, v: f64): !void { return _.inner.pbWriteF64(v); }
    pub fn writeBool(*_, v: bool): !void { return _.inner.pbWriteU8(if (v) 1 else 0); }
    pub fn writeEnum(*_, v: i32): !void { return _.writeInt32(v); }

    pub fn writeBytes(*_, bytes: []const u8): !void {
        try _.writeVarint(bytes.len as u64);
        return _.inner.pbWriteAll(bytes);
    }

    pub fn writeString(*_, s: []const u8): !void { return _.writeBytes(s); }

    pub fn writeBytesWithTag(*_, tag: u32, bytes: []const u8): !void {
        try _.writeTag(tag);
        return _.writeBytes(bytes);
    }

    pub fn writeStringWithTag(*_, tag: u32, s: []const u8): !void {
        try _.writeTag(tag);
        return _.writeString(s);
    }

    pub fn writeMessage(*_, ctx: *const anyopaque, get_size: GetSizeFn, write_fn: WriteMessageFn): !void {
        const msg_len = get_size(ctx);
        try _.writeVarint(msg_len as u64);
        return write_fn(ctx, _);
    }

    pub fn writeMessageWithTag(*_, tag: u32, ctx: *const anyopaque, get_size: GetSizeFn, write_fn: WriteMessageFn): !void {
        try _.writeTag(tag);
        return _.writeMessage(ctx, get_size, write_fn);
    }

    pub fn writePackedInt32WithTag(*_, tag: u32, vals: []const i32): !void {
        if (vals.len == 0) return;
        try _.writeTag(tag);
        let total: usize = 0;
        for (v of vals) total += sizeofInt32(v);
        try _.writeVarint(total as u64);
        for (v of vals) try _.writeInt32(v);
    }

    pub fn writePackedInt64WithTag(*_, tag: u32, vals: []const i64): !void {
        if (vals.len == 0) return;
        try _.writeTag(tag);
        let total: usize = 0;
        for (v of vals) total += sizeofInt64(v);
        try _.writeVarint(total as u64);
        for (v of vals) try _.writeInt64(v);
    }

    pub fn writePackedUint32WithTag(*_, tag: u32, vals: []const u32): !void {
        if (vals.len == 0) return;
        try _.writeTag(tag);
        let total: usize = 0;
        for (v of vals) total += sizeofUint32(v);
        try _.writeVarint(total as u64);
        for (v of vals) try _.writeUint32(v);
    }

    pub fn writePackedUint64WithTag(*_, tag: u32, vals: []const u64): !void {
        if (vals.len == 0) return;
        try _.writeTag(tag);
        let total: usize = 0;
        for (v of vals) total += sizeofUint64(v);
        try _.writeVarint(total as u64);
        for (v of vals) try _.writeUint64(v);
    }

    pub fn writePackedSint32WithTag(*_, tag: u32, vals: []const i32): !void {
        if (vals.len == 0) return;
        try _.writeTag(tag);
        let total: usize = 0;
        for (v of vals) total += sizeofSint32(v);
        try _.writeVarint(total as u64);
        for (v of vals) try _.writeSint32(v);
    }

    pub fn writePackedSint64WithTag(*_, tag: u32, vals: []const i64): !void {
        if (vals.len == 0) return;
        try _.writeTag(tag);
        let total: usize = 0;
        for (v of vals) total += sizeofSint64(v);
        try _.writeVarint(total as u64);
        for (v of vals) try _.writeSint64(v);
    }

    pub fn writePackedFixed32WithTag(*_, tag: u32, vals: []const u32): !void {
        if (vals.len == 0) return;
        try _.writeTag(tag);
        try _.writeVarint((vals.len * 4) as u64);
        for (v of vals) try _.writeFixed32(v);
    }

    pub fn writePackedFixed64WithTag(*_, tag: u32, vals: []const u64): !void {
        if (vals.len == 0) return;
        try _.writeTag(tag);
        try _.writeVarint((vals.len * 8) as u64);
        for (v of vals) try _.writeFixed64(v);
    }

    pub fn writePackedFloatWithTag(*_, tag: u32, vals: []const f32): !void {
        if (vals.len == 0) return;
        try _.writeTag(tag);
        try _.writeVarint((vals.len * 4) as u64);
        for (v of vals) try _.writeFloat(v);
    }

    pub fn writePackedDoubleWithTag(*_, tag: u32, vals: []const f64): !void {
        if (vals.len == 0) return;
        try _.writeTag(tag);
        try _.writeVarint((vals.len * 8) as u64);
        for (v of vals) try _.writeDouble(v);
    }

    pub fn writePackedBoolWithTag(*_, tag: u32, vals: []const bool): !void {
        if (vals.len == 0) return;
        try _.writeTag(tag);
        let total: usize = 0;
        for (v of vals) total += sizeofBool(v);
        try _.writeVarint(total as u64);
        for (v of vals) try _.writeBool(v);
    }

    pub fn writeMap(
        *_,
        entry_size: usize,
        tag_key: u32,
        key_ctx: *const anyopaque,
        write_key: WriteMessageFn,
        tag_val: u32,
        val_ctx: *const anyopaque,
        write_val: WriteMessageFn,
    ): !void {
        try _.writeVarint(entry_size as u64);
        try _.writeTag(tag_key);
        try write_key(key_ctx, _);
        try _.writeTag(tag_val);
        return write_val(val_ctx, _);
    }

    pub fn writeUnknownField(*_, field: UnknownField): !void {
        try _.writeTag(field.tag());
        return switch (field.kind) {
            UnknownValueKind.Varint => _.writeVarint(field.varint_val),
            UnknownValueKind.Fixed64 => _.writeFixed64(field.fixed64_val),
            UnknownValueKind.Fixed32 => _.writeFixed32(field.fixed32_val),
            UnknownValueKind.LengthDelimited => _.writeBytes(field.bytes_val),
        };
    }

    pub fn writeUnknownFields(*_, unknown: *const UnknownFields): !void {
        for (f of unknown.fields.items) try _.writeUnknownField(f);
    }
}

pub fn serializeIntoVec(
    allocator: std.mem.Allocator,
    ctx: *const anyopaque,
    get_size: GetSizeFn,
    write_fn: WriteMessageFn,
): ![]u8 {
    const msg_len = get_size(ctx);
    let vw = try VecWriter.initCapacity(allocator, sizeofLen(msg_len));
    errdefer vw.deinit();
    let writer = Writer.init(vw.asBackend());
    try writer.writeMessage(ctx, get_size, write_fn);
    return vw.toOwnedSlice();
}

pub fn serializeIntoSlice(
    ctx: *const anyopaque,
    get_size: GetSizeFn,
    write_fn: WriteMessageFn,
    out: []u8,
): !usize {
    const needed = sizeofLen(get_size(ctx));
    if (out.len < needed) return PbErrorSet.OutputBufferTooSmall;
    let bw = BytesWriter.init(out);
    let writer = Writer.init(bw.asBackend());
    try writer.writeMessage(ctx, get_size, write_fn);
    return bw.cursor;
}

export {
    WriterBackendVTable,
    DynWriterBackend,
    BytesWriter,
    VecWriter,
    WriteMessageFn,
    GetSizeFn,
    Writer,
    serializeIntoVec,
    serializeIntoSlice,
};
