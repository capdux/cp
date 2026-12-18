// Source: crates.io/endi@1.1.1 (https://github.com/zeenix/endi, MIT) | Upstream LOC: 225 -> CP LOC: 207 (92.0%)

const std = @import("std");

pub err EndiError {
    UnexpectedEof,
    BufferTooSmall,
}

pub enum Endian {
    Little,
    Big,

    pub static fn native(): Endian {
        const probe: u16 = 0x0001;
        return if ((probe & 0xFF) == 1) Endian.Little else Endian.Big;
    }

    fn zigEndian(): std.builtin.Endian {
        return if (_ == Endian.Little) std.builtin.Endian.little else std.builtin.Endian.big;
    }

    pub fn readU8(buf: []const u8): u8 { return buf[0]; }
    pub fn readU16(buf: []const u8): u16 { return std.mem.readInt(u16, buf[0..2], _.zigEndian()); }
    pub fn readU32(buf: []const u8): u32 { return std.mem.readInt(u32, buf[0..4], _.zigEndian()); }
    pub fn readU64(buf: []const u8): u64 { return std.mem.readInt(u64, buf[0..8], _.zigEndian()); }
    pub fn readU128(buf: []const u8): u128 { return std.mem.readInt(u128, buf[0..16], _.zigEndian()); }

    pub fn readI8(buf: []const u8): i8 { return @bitCast(_.readU8(buf)); }
    pub fn readI16(buf: []const u8): i16 { return @bitCast(_.readU16(buf)); }
    pub fn readI32(buf: []const u8): i32 { return @bitCast(_.readU32(buf)); }
    pub fn readI64(buf: []const u8): i64 { return @bitCast(_.readU64(buf)); }
    pub fn readI128(buf: []const u8): i128 { return @bitCast(_.readU128(buf)); }

    pub fn readF32(buf: []const u8): f32 { return @bitCast(_.readU32(buf)); }
    pub fn readF64(buf: []const u8): f64 { return @bitCast(_.readU64(buf)); }

    pub fn writeU8(buf: []u8, n: u8) { buf[0] = n; }
    pub fn writeU16(buf: []u8, n: u16) { std.mem.writeInt(u16, buf[0..2], n, _.zigEndian()); }
    pub fn writeU32(buf: []u8, n: u32) { std.mem.writeInt(u32, buf[0..4], n, _.zigEndian()); }
    pub fn writeU64(buf: []u8, n: u64) { std.mem.writeInt(u64, buf[0..8], n, _.zigEndian()); }
    pub fn writeU128(buf: []u8, n: u128) { std.mem.writeInt(u128, buf[0..16], n, _.zigEndian()); }

    pub fn writeI8(buf: []u8, n: i8) { _.writeU8(buf, @bitCast(n)); }
    pub fn writeI16(buf: []u8, n: i16) { _.writeU16(buf, @bitCast(n)); }
    pub fn writeI32(buf: []u8, n: i32) { _.writeU32(buf, @bitCast(n)); }
    pub fn writeI64(buf: []u8, n: i64) { _.writeU64(buf, @bitCast(n)); }
    pub fn writeI128(buf: []u8, n: i128) { _.writeU128(buf, @bitCast(n)); }

    pub fn writeF32(buf: []u8, n: f32) { _.writeU32(buf, @bitCast(n)); }
    pub fn writeF64(buf: []u8, n: f64) { _.writeU64(buf, @bitCast(n)); }
}

pub const LE: Endian = Endian.Little;
pub const BE: Endian = Endian.Big;
pub const NATIVE_ENDIAN: Endian = Endian.Little;
pub const NETWORK_ENDIAN: Endian = Endian.Big;

pub trait ReadBytes {
    fn readU8(*_, endian: Endian): u8 ! EndiError;
    fn readU16(*_, endian: Endian): u16 ! EndiError;
    fn readU32(*_, endian: Endian): u32 ! EndiError;
    fn readU64(*_, endian: Endian): u64 ! EndiError;
    fn readU128(*_, endian: Endian): u128 ! EndiError;
    fn readI8(*_, endian: Endian): i8 ! EndiError;
    fn readI16(*_, endian: Endian): i16 ! EndiError;
    fn readI32(*_, endian: Endian): i32 ! EndiError;
    fn readI64(*_, endian: Endian): i64 ! EndiError;
    fn readI128(*_, endian: Endian): i128 ! EndiError;
    fn readF32(*_, endian: Endian): f32 ! EndiError;
    fn readF64(*_, endian: Endian): f64 ! EndiError;
}

pub trait WriteBytes {
    fn writeU8(*_, endian: Endian, n: u8): ! EndiError;
    fn writeU16(*_, endian: Endian, n: u16): ! EndiError;
    fn writeU32(*_, endian: Endian, n: u32): ! EndiError;
    fn writeU64(*_, endian: Endian, n: u64): ! EndiError;
    fn writeU128(*_, endian: Endian, n: u128): ! EndiError;
    fn writeI8(*_, endian: Endian, n: i8): ! EndiError;
    fn writeI16(*_, endian: Endian, n: i16): ! EndiError;
    fn writeI32(*_, endian: Endian, n: i32): ! EndiError;
    fn writeI64(*_, endian: Endian, n: i64): ! EndiError;
    fn writeI128(*_, endian: Endian, n: i128): ! EndiError;
    fn writeF32(*_, endian: Endian, n: f32): ! EndiError;
    fn writeF64(*_, endian: Endian, n: f64): ! EndiError;
}

pub struct ByteReader {
    pub data: []const u8,
    pub pos: usize,

    pub static fn init(data: []const u8): ByteReader {
        return ByteReader { data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    fn take(*_, count: usize): []const u8 ! EndiError {
        if (_.pos + count > _.data.len) return EndiError.UnexpectedEof;
        const slice = _.data[_.pos.._.pos + count];
        _.pos += count;
        return slice;
    }

    pub fn readU8(*_, endian: Endian): u8 ! EndiError {
        return endian.readU8(_.take(1)?);
    }
    pub fn readU16(*_, endian: Endian): u16 ! EndiError {
        return endian.readU16(_.take(2)?);
    }
    pub fn readU32(*_, endian: Endian): u32 ! EndiError {
        return endian.readU32(_.take(4)?);
    }
    pub fn readU64(*_, endian: Endian): u64 ! EndiError {
        return endian.readU64(_.take(8)?);
    }
    pub fn readU128(*_, endian: Endian): u128 ! EndiError {
        return endian.readU128(_.take(16)?);
    }
    pub fn readI8(*_, endian: Endian): i8 ! EndiError {
        return endian.readI8(_.take(1)?);
    }
    pub fn readI16(*_, endian: Endian): i16 ! EndiError {
        return endian.readI16(_.take(2)?);
    }
    pub fn readI32(*_, endian: Endian): i32 ! EndiError {
        return endian.readI32(_.take(4)?);
    }
    pub fn readI64(*_, endian: Endian): i64 ! EndiError {
        return endian.readI64(_.take(8)?);
    }
    pub fn readI128(*_, endian: Endian): i128 ! EndiError {
        return endian.readI128(_.take(16)?);
    }
    pub fn readF32(*_, endian: Endian): f32 ! EndiError {
        return endian.readF32(_.take(4)?);
    }
    pub fn readF64(*_, endian: Endian): f64 ! EndiError {
        return endian.readF64(_.take(8)?);
    }
}

pub struct ByteWriter {
    pub buf: []u8,
    pub pos: usize,

    pub static fn init(buf: []u8): ByteWriter {
        return ByteWriter { buf: buf, pos: 0 };
    }

    pub fn written(): []const u8 {
        return _.buf[0.._.pos];
    }

    pub fn remaining(): usize {
        if (_.pos >= _.buf.len) return 0;
        return _.buf.len - _.pos;
    }

    fn reserve(*_, count: usize): []u8 ! EndiError {
        if (_.pos + count > _.buf.len) return EndiError.BufferTooSmall;
        const slice = _.buf[_.pos.._.pos + count];
        _.pos += count;
        return slice;
    }

    pub fn writeU8(*_, endian: Endian, n: u8): void ! EndiError {
        endian.writeU8(_.reserve(1)?, n);
    }
    pub fn writeU16(*_, endian: Endian, n: u16): void ! EndiError {
        endian.writeU16(_.reserve(2)?, n);
    }
    pub fn writeU32(*_, endian: Endian, n: u32): void ! EndiError {
        endian.writeU32(_.reserve(4)?, n);
    }
    pub fn writeU64(*_, endian: Endian, n: u64): void ! EndiError {
        endian.writeU64(_.reserve(8)?, n);
    }
    pub fn writeU128(*_, endian: Endian, n: u128): void ! EndiError {
        endian.writeU128(_.reserve(16)?, n);
    }
    pub fn writeI8(*_, endian: Endian, n: i8): void ! EndiError {
        endian.writeI8(_.reserve(1)?, n);
    }
    pub fn writeI16(*_, endian: Endian, n: i16): void ! EndiError {
        endian.writeI16(_.reserve(2)?, n);
    }
    pub fn writeI32(*_, endian: Endian, n: i32): void ! EndiError {
        endian.writeI32(_.reserve(4)?, n);
    }
    pub fn writeI64(*_, endian: Endian, n: i64): void ! EndiError {
        endian.writeI64(_.reserve(8)?, n);
    }
    pub fn writeI128(*_, endian: Endian, n: i128): void ! EndiError {
        endian.writeI128(_.reserve(16)?, n);
    }
    pub fn writeF32(*_, endian: Endian, n: f32): void ! EndiError {
        endian.writeF32(_.reserve(4)?, n);
    }
    pub fn writeF64(*_, endian: Endian, n: f64): void ! EndiError {
        endian.writeF64(_.reserve(8)?, n);
    }
}
