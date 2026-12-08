import {
    readU16Endian,
    writeU16Endian,
    readU32Endian,
    writeU32Endian,
    readU64Endian,
    writeU64Endian,
} from "./codec.cp";
import { TypedArrayError, ArrayBuffer } from "./buffer.cp";

pub struct DataView {
    pub buffer: *ArrayBuffer,
    pub byteOffset: usize,
    pub byteLength: usize,

    pub fn init(buf: *ArrayBuffer, byte_offset: usize, byte_length: usize?): !DataView {
        if (byte_offset > buf.byteLength) {
            return TypedArrayError.ByteOffsetOutOfRange;
        }
        const blen = byte_length ?? (buf.byteLength - byte_offset);
        if (byte_offset + blen > buf.byteLength) {
            return TypedArrayError.OutOfBounds;
        }
        return DataView{
            .buffer = buf,
            .byteOffset = byte_offset,
            .byteLength = blen,
        };
    }

    fn checkRange(offset: usize, width: usize): !usize {
        if (offset + width > _.byteLength) {
            return TypedArrayError.OutOfBounds;
        }
        return _.byteOffset + offset;
    }

    pub fn getInt8(byte_offset: usize): !i8 {
        const off = try _.checkRange(byte_offset, 1);
        return @bitCast(_.buffer.bytes[off]);
    }

    pub fn getUint8(byte_offset: usize): !u8 {
        const off = try _.checkRange(byte_offset, 1);
        return _.buffer.bytes[off];
    }

    pub fn getInt16(byte_offset: usize, little_endian: bool): !i16 {
        const off = try _.checkRange(byte_offset, 2);
        const raw = readU16Endian(_.buffer.bytes, off, little_endian) ?? return TypedArrayError.OutOfBounds;
        return @bitCast(raw);
    }

    pub fn getUint16(byte_offset: usize, little_endian: bool): !u16 {
        const off = try _.checkRange(byte_offset, 2);
        return readU16Endian(_.buffer.bytes, off, little_endian) ?? return TypedArrayError.OutOfBounds;
    }

    pub fn getInt32(byte_offset: usize, little_endian: bool): !i32 {
        const off = try _.checkRange(byte_offset, 4);
        const raw = readU32Endian(_.buffer.bytes, off, little_endian) ?? return TypedArrayError.OutOfBounds;
        return @bitCast(raw);
    }

    pub fn getUint32(byte_offset: usize, little_endian: bool): !u32 {
        const off = try _.checkRange(byte_offset, 4);
        return readU32Endian(_.buffer.bytes, off, little_endian) ?? return TypedArrayError.OutOfBounds;
    }

    pub fn getFloat32(byte_offset: usize, little_endian: bool): !f32 {
        const off = try _.checkRange(byte_offset, 4);
        const raw = readU32Endian(_.buffer.bytes, off, little_endian) ?? return TypedArrayError.OutOfBounds;
        return @bitCast(raw);
    }

    pub fn getFloat64(byte_offset: usize, little_endian: bool): !f64 {
        const off = try _.checkRange(byte_offset, 8);
        const raw = readU64Endian(_.buffer.bytes, off, little_endian) ?? return TypedArrayError.OutOfBounds;
        return @bitCast(raw);
    }

    pub fn setInt8(*_, byte_offset: usize, value: i8): !void {
        const off = try _.checkRange(byte_offset, 1);
        _.buffer.bytes[off] = @bitCast(value);
    }

    pub fn setUint8(*_, byte_offset: usize, value: u8): !void {
        const off = try _.checkRange(byte_offset, 1);
        _.buffer.bytes[off] = value;
    }

    pub fn setInt16(*_, byte_offset: usize, value: i16, little_endian: bool): !void {
        const off = try _.checkRange(byte_offset, 2);
        if (!writeU16Endian(_.buffer.bytes, off, @bitCast(value), little_endian)) {
            return TypedArrayError.OutOfBounds;
        }
    }

    pub fn setUint16(*_, byte_offset: usize, value: u16, little_endian: bool): !void {
        const off = try _.checkRange(byte_offset, 2);
        if (!writeU16Endian(_.buffer.bytes, off, value, little_endian)) {
            return TypedArrayError.OutOfBounds;
        }
    }

    pub fn setInt32(*_, byte_offset: usize, value: i32, little_endian: bool): !void {
        const off = try _.checkRange(byte_offset, 4);
        if (!writeU32Endian(_.buffer.bytes, off, @bitCast(value), little_endian)) {
            return TypedArrayError.OutOfBounds;
        }
    }

    pub fn setUint32(*_, byte_offset: usize, value: u32, little_endian: bool): !void {
        const off = try _.checkRange(byte_offset, 4);
        if (!writeU32Endian(_.buffer.bytes, off, value, little_endian)) {
            return TypedArrayError.OutOfBounds;
        }
    }

    pub fn setFloat32(*_, byte_offset: usize, value: f32, little_endian: bool): !void {
        const off = try _.checkRange(byte_offset, 4);
        const bits: u32 = @bitCast(value);
        if (!writeU32Endian(_.buffer.bytes, off, bits, little_endian)) {
            return TypedArrayError.OutOfBounds;
        }
    }

    pub fn setFloat64(*_, byte_offset: usize, value: f64, little_endian: bool): !void {
        const off = try _.checkRange(byte_offset, 8);
        const bits: u64 = @bitCast(value);
        if (!writeU64Endian(_.buffer.bytes, off, bits, little_endian)) {
            return TypedArrayError.OutOfBounds;
        }
    }
}
