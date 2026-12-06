// Type definitions for CP

export error EndiError { UnexpectedEof, BufferTooSmall }

export enum Endian {
    Little,
    Big
}

export trait ReadBytes {
    fn readU8(_: auto, endian: Endian): u8 ! EndiError;
    fn readU16(_: auto, endian: Endian): u16 ! EndiError;
    fn readU32(_: auto, endian: Endian): u32 ! EndiError;
    fn readU64(_: auto, endian: Endian): u64 ! EndiError;
    fn readU128(_: auto, endian: Endian): u128 ! EndiError;
    fn readI8(_: auto, endian: Endian): i8 ! EndiError;
    fn readI16(_: auto, endian: Endian): i16 ! EndiError;
    fn readI32(_: auto, endian: Endian): i32 ! EndiError;
    fn readI64(_: auto, endian: Endian): i64 ! EndiError;
    fn readI128(_: auto, endian: Endian): i128 ! EndiError;
    fn readF32(_: auto, endian: Endian): f32 ! EndiError;
    fn readF64(_: auto, endian: Endian): f64 ! EndiError;
}

export trait WriteBytes {
    fn writeU8(_: auto, endian: Endian, n: u8): !EndiError;
    fn writeU16(_: auto, endian: Endian, n: u16): !EndiError;
    fn writeU32(_: auto, endian: Endian, n: u32): !EndiError;
    fn writeU64(_: auto, endian: Endian, n: u64): !EndiError;
    fn writeU128(_: auto, endian: Endian, n: u128): !EndiError;
    fn writeI8(_: auto, endian: Endian, n: i8): !EndiError;
    fn writeI16(_: auto, endian: Endian, n: i16): !EndiError;
    fn writeI32(_: auto, endian: Endian, n: i32): !EndiError;
    fn writeI64(_: auto, endian: Endian, n: i64): !EndiError;
    fn writeI128(_: auto, endian: Endian, n: i128): !EndiError;
    fn writeF32(_: auto, endian: Endian, n: f32): !EndiError;
    fn writeF64(_: auto, endian: Endian, n: f64): !EndiError;
}

export class ByteReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): ByteReader;
    fn remaining(): usize;
    fn take(_: auto, count: usize): &[]u8 ! EndiError;
    fn readU8(_: auto, endian: Endian): u8 ! EndiError;
    fn readU16(_: auto, endian: Endian): u16 ! EndiError;
    fn readU32(_: auto, endian: Endian): u32 ! EndiError;
    fn readU64(_: auto, endian: Endian): u64 ! EndiError;
    fn readU128(_: auto, endian: Endian): u128 ! EndiError;
    fn readI8(_: auto, endian: Endian): i8 ! EndiError;
    fn readI16(_: auto, endian: Endian): i16 ! EndiError;
    fn readI32(_: auto, endian: Endian): i32 ! EndiError;
    fn readI64(_: auto, endian: Endian): i64 ! EndiError;
    fn readI128(_: auto, endian: Endian): i128 ! EndiError;
    fn readF32(_: auto, endian: Endian): f32 ! EndiError;
    fn readF64(_: auto, endian: Endian): f64 ! EndiError;
}

export class ByteWriter {
    buf: []u8,
    pos: usize,
    fn init(buf: []u8): ByteWriter;
    fn written(): &[]u8;
    fn remaining(): usize;
    fn reserve(_: auto, count: usize): []u8 ! EndiError;
    fn writeU8(_: auto, endian: Endian, n: u8): !EndiError;
    fn writeU16(_: auto, endian: Endian, n: u16): !EndiError;
    fn writeU32(_: auto, endian: Endian, n: u32): !EndiError;
    fn writeU64(_: auto, endian: Endian, n: u64): !EndiError;
    fn writeU128(_: auto, endian: Endian, n: u128): !EndiError;
    fn writeI8(_: auto, endian: Endian, n: i8): !EndiError;
    fn writeI16(_: auto, endian: Endian, n: i16): !EndiError;
    fn writeI32(_: auto, endian: Endian, n: i32): !EndiError;
    fn writeI64(_: auto, endian: Endian, n: i64): !EndiError;
    fn writeI128(_: auto, endian: Endian, n: i128): !EndiError;
    fn writeF32(_: auto, endian: Endian, n: f32): !EndiError;
    fn writeF64(_: auto, endian: Endian, n: f64): !EndiError;
}

