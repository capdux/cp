const std = @import("std");
import { SerovalError } from "./errors.cp";
import { ValuePool } from "./value.cp";
import {
    BINARY_MAGIC, BinTag, ByteWriter, ByteReader,
    BinaryEncoderOptions, BinarySerializer,
} from "./binary_encoder.cp";
import {
    BinaryDecoderOptions, BinaryDeserializer,
} from "./binary_decoder.cp";

pub const BINARY_STREAM_MAGIC: [4]u8 = [ 'S', 'R', 'V', 'S' ];

pub enum BinaryFrameKind: u8 {
    Value = 1,
    PromiseResolve = 2,
    PromiseReject = 3,
    StreamNext = 4,
    StreamThrow = 5,
    StreamReturn = 6,
    End = 255,
}

pub struct DecodedBinaryFrame {
    pub kind: BinaryFrameKind,
    pub target_ref_id: u32,
    pub value_id: usize,
}

pub struct BinaryStreamEncoder {
    pub allocator: std.mem.Allocator,
    pub ser: BinarySerializer,
    pub started: bool = false,
    pub finished: bool = false,

    pub static fn init(allocator: std.mem.Allocator, pool: *const ValuePool, options: BinaryEncoderOptions): BinaryStreamEncoder {
        return BinaryStreamEncoder{
            allocator: allocator,
            ser: BinarySerializer.init(allocator, pool, options),
        };
    }

    pub fn deinit(*_) {
        _.ser.deinit();
    }

    fn ensureHeader(*_): !void {
        if (!_.started) {
            try _.ser.writer.writeBytes(&BINARY_STREAM_MAGIC);
            _.started = true;
        }
    }

    pub fn writeValueFrame(*_, value_id: usize): !void {
        if (_.finished) return error.StreamConsumed;
        try _.ensureHeader();
        try _.ser.writer.writeByte(@intFromEnum(BinaryFrameKind.Value));
        try _.ser.writer.writeU32(0);
        try _.ser.encodeValue(value_id, 0);
    }

    pub fn writePromiseResolveFrame(*_, target_ref_id: u32, value_id: usize): !void {
        if (_.finished) return error.StreamConsumed;
        try _.ensureHeader();
        try _.ser.writer.writeByte(@intFromEnum(BinaryFrameKind.PromiseResolve));
        try _.ser.writer.writeU32(target_ref_id);
        try _.ser.encodeValue(value_id, 0);
    }

    pub fn writePromiseRejectFrame(*_, target_ref_id: u32, error_id: usize): !void {
        if (_.finished) return error.StreamConsumed;
        try _.ensureHeader();
        try _.ser.writer.writeByte(@intFromEnum(BinaryFrameKind.PromiseReject));
        try _.ser.writer.writeU32(target_ref_id);
        try _.ser.encodeValue(error_id, 0);
    }

    pub fn writeStreamNextFrame(*_, target_ref_id: u32, value_id: usize): !void {
        if (_.finished) return error.StreamConsumed;
        try _.ensureHeader();
        try _.ser.writer.writeByte(@intFromEnum(BinaryFrameKind.StreamNext));
        try _.ser.writer.writeU32(target_ref_id);
        try _.ser.encodeValue(value_id, 0);
    }

    pub fn writeStreamThrowFrame(*_, target_ref_id: u32, error_id: usize): !void {
        if (_.finished) return error.StreamConsumed;
        try _.ensureHeader();
        try _.ser.writer.writeByte(@intFromEnum(BinaryFrameKind.StreamThrow));
        try _.ser.writer.writeU32(target_ref_id);
        try _.ser.encodeValue(error_id, 0);
    }

    pub fn writeStreamReturnFrame(*_, target_ref_id: u32, value_id: usize): !void {
        if (_.finished) return error.StreamConsumed;
        try _.ensureHeader();
        try _.ser.writer.writeByte(@intFromEnum(BinaryFrameKind.StreamReturn));
        try _.ser.writer.writeU32(target_ref_id);
        try _.ser.encodeValue(value_id, 0);
    }

    pub fn finish(*_): ![]u8 {
        try _.ensureHeader();
        if (!_.finished) {
            try _.ser.writer.writeByte(@intFromEnum(BinaryFrameKind.End));
            _.finished = true;
        }
        return try _.ser.writer.toOwnedSlice();
    }
}

fn frameKindFromByte(b: u8): !BinaryFrameKind {
    if (b == 1) return BinaryFrameKind.Value;
    if (b == 2) return BinaryFrameKind.PromiseResolve;
    if (b == 3) return BinaryFrameKind.PromiseReject;
    if (b == 4) return BinaryFrameKind.StreamNext;
    if (b == 5) return BinaryFrameKind.StreamThrow;
    if (b == 6) return BinaryFrameKind.StreamReturn;
    if (b == 255) return BinaryFrameKind.End;
    return error.MalformedBinaryType;
}

pub struct BinaryStreamDecoder {
    pub allocator: std.mem.Allocator,
    pub decoder: BinaryDeserializer,

    pub static fn init(allocator: std.mem.Allocator, pool: *ValuePool, options: BinaryDecoderOptions): BinaryStreamDecoder {
        return BinaryStreamDecoder{
            allocator: allocator,
            decoder: BinaryDeserializer.init(allocator, pool, options),
        };
    }

    pub fn deinit(*_) {
        _.decoder.deinit();
    }

    pub fn decodeAllFrames(*_, data: []const u8): ![]DecodedBinaryFrame {
        let reader = ByteReader.init(data);
        const magic = try reader.readSlice(4);
        if (!std.mem.eql(u8, magic, &BINARY_STREAM_MAGIC)) return error.MalformedBinarySource;

        let frames: std.ArrayList(DecodedBinaryFrame) = .empty;
        errdefer frames.deinit(_.allocator);

        while (reader.remaining() > 0) {
            const fk = try frameKindFromByte(try reader.readByte());
            if (fk == BinaryFrameKind.End) break;
            const target_ref = try reader.readU32();
            const val_id = try _.decoder.decodeValue(&reader, 0);
            try frames.append(_.allocator, DecodedBinaryFrame{
                kind: fk,
                target_ref_id: target_ref,
                value_id: val_id,
            });
        }
        return try frames.toOwnedSlice(_.allocator);
    }
}
