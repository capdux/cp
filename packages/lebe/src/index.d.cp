// Type definitions for CP

export error EndianError { UnexpectedEof, BufferTooSmall, InvalidSliceLength }

export enum Endianness {
    Little,
    Big
}

export fn isLittleEndian(): bool;
export fn isBigEndian(): bool;
export fn nativeEndianness(): Endianness;
export trait Endian {
    fn swapBytes(_: auto);
    fn convertCurrentToLittleEndian(_: auto);
    fn convertCurrentToBigEndian(_: auto);
    fn convertLittleEndianToCurrent(_: auto);
    fn convertBigEndianToCurrent(_: auto);
}

export trait WriteEndian {
    fn writeExact(_: auto, bytes: &[]u8): !EndianError;
}

export trait ReadEndian {
    fn readExact(_: auto, dst: []u8): !EndianError;
}

export fn swapBytesU8(v: u8): u8;
export fn swapBytesI8(v: i8): i8;
export fn swapBytesU16(v: u16): u16;
export fn swapBytesI16(v: i16): i16;
export fn swapBytesU32(v: u32): u32;
export fn swapBytesI32(v: i32): i32;
export fn swapBytesU64(v: u64): u64;
export fn swapBytesI64(v: i64): i64;
export fn swapBytesU128(v: u128): u128;
export fn swapBytesI128(v: i128): i128;
export fn swapBytesF32(v: f32): f32;
export fn swapBytesF64(v: f64): f64;
export fn u16ToLe(v: u16): u16;
export fn u16ToBe(v: u16): u16;
export fn u16FromLe(v: u16): u16;
export fn u16FromBe(v: u16): u16;
export fn i16ToLe(v: i16): i16;
export fn i16ToBe(v: i16): i16;
export fn i16FromLe(v: i16): i16;
export fn i16FromBe(v: i16): i16;
export fn u32ToLe(v: u32): u32;
export fn u32ToBe(v: u32): u32;
export fn u32FromLe(v: u32): u32;
export fn u32FromBe(v: u32): u32;
export fn i32ToLe(v: i32): i32;
export fn i32ToBe(v: i32): i32;
export fn i32FromLe(v: i32): i32;
export fn i32FromBe(v: i32): i32;
export fn u64ToLe(v: u64): u64;
export fn u64ToBe(v: u64): u64;
export fn u64FromLe(v: u64): u64;
export fn u64FromBe(v: u64): u64;
export fn i64ToLe(v: i64): i64;
export fn i64ToBe(v: i64): i64;
export fn i64FromLe(v: i64): i64;
export fn i64FromBe(v: i64): i64;
export fn u128ToLe(v: u128): u128;
export fn u128ToBe(v: u128): u128;
export fn u128FromLe(v: u128): u128;
export fn u128FromBe(v: u128): u128;
export fn i128ToLe(v: i128): i128;
export fn i128ToBe(v: i128): i128;
export fn i128FromLe(v: i128): i128;
export fn i128FromBe(v: i128): i128;
export fn f32ToLe(v: f32): f32;
export fn f32ToBe(v: f32): f32;
export fn f32FromLe(v: f32): f32;
export fn f32FromBe(v: f32): f32;
export fn f64ToLe(v: f64): f64;
export fn f64ToBe(v: f64): f64;
export fn f64FromLe(v: f64): f64;
export fn f64FromBe(v: f64): f64;
export fn swapBytesSliceU8(slice: []u8);
export fn swapBytesSliceI8(slice: []i8);
export fn swapBytesSliceU16(slice: []u16);
export fn swapBytesSliceI16(slice: []i16);
export fn swapBytesSliceU32(slice: []u32);
export fn swapBytesSliceI32(slice: []i32);
export fn swapBytesSliceU64(slice: []u64);
export fn swapBytesSliceI64(slice: []i64);
export fn swapBytesSliceU128(slice: []u128);
export fn swapBytesSliceI128(slice: []i128);
export fn swapBytesSliceF32(slice: []f32);
export fn swapBytesSliceF64(slice: []f64);
export fn u16ToLeBytes(v: u16): [2]u8;
export fn u16ToBeBytes(v: u16): [2]u8;
export fn u16FromLeBytes(b: [2]u8): u16;
export fn u16FromBeBytes(b: [2]u8): u16;
export fn u32ToLeBytes(v: u32): [4]u8;
export fn u32ToBeBytes(v: u32): [4]u8;
export fn u32FromLeBytes(b: [4]u8): u32;
export fn u32FromBeBytes(b: [4]u8): u32;
export fn u64ToLeBytes(v: u64): [8]u8;
export fn u64ToBeBytes(v: u64): [8]u8;
export fn u64FromLeBytes(b: [8]u8): u64;
export fn u64FromBeBytes(b: [8]u8): u64;
export fn u128ToLeBytes(v: u128): [16]u8;
export fn u128ToBeBytes(v: u128): [16]u8;
export fn u128FromLeBytes(b: [16]u8): u128;
export fn u128FromBeBytes(b: [16]u8): u128;
export class EndianReader implements ReadEndian {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): EndianReader;
    fn remaining(): usize;
    fn remainingSlice(): &[]u8;
    fn readExact(_: auto, dst: []u8): !EndianError;
    fn readU8(_: auto): u8 ! EndianError;
    fn readI8(_: auto): i8 ! EndianError;
    fn readU16Le(_: auto): u16 ! EndianError;
    fn readU16Be(_: auto): u16 ! EndianError;
    fn readU16Ne(_: auto): u16 ! EndianError;
    fn readI16Le(_: auto): i16 ! EndianError;
    fn readI16Be(_: auto): i16 ! EndianError;
    fn readI16Ne(_: auto): i16 ! EndianError;
    fn readU32Le(_: auto): u32 ! EndianError;
    fn readU32Be(_: auto): u32 ! EndianError;
    fn readU32Ne(_: auto): u32 ! EndianError;
    fn readI32Le(_: auto): i32 ! EndianError;
    fn readI32Be(_: auto): i32 ! EndianError;
    fn readI32Ne(_: auto): i32 ! EndianError;
    fn readU64Le(_: auto): u64 ! EndianError;
    fn readU64Be(_: auto): u64 ! EndianError;
    fn readU64Ne(_: auto): u64 ! EndianError;
    fn readI64Le(_: auto): i64 ! EndianError;
    fn readI64Be(_: auto): i64 ! EndianError;
    fn readI64Ne(_: auto): i64 ! EndianError;
    fn readU128Le(_: auto): u128 ! EndianError;
    fn readU128Be(_: auto): u128 ! EndianError;
    fn readU128Ne(_: auto): u128 ! EndianError;
    fn readI128Le(_: auto): i128 ! EndianError;
    fn readI128Be(_: auto): i128 ! EndianError;
    fn readI128Ne(_: auto): i128 ! EndianError;
    fn readF32Le(_: auto): f32 ! EndianError;
    fn readF32Be(_: auto): f32 ! EndianError;
    fn readF32Ne(_: auto): f32 ! EndianError;
    fn readF64Le(_: auto): f64 ! EndianError;
    fn readF64Be(_: auto): f64 ! EndianError;
    fn readF64Ne(_: auto): f64 ! EndianError;
    fn readSliceU8(_: auto, dst: []u8): !EndianError;
    fn readSliceU16Le(_: auto, dst: []u16): !EndianError;
    fn readSliceU16Be(_: auto, dst: []u16): !EndianError;
    fn readSliceU32Le(_: auto, dst: []u32): !EndianError;
    fn readSliceU32Be(_: auto, dst: []u32): !EndianError;
    fn readSliceU64Le(_: auto, dst: []u64): !EndianError;
    fn readSliceU64Be(_: auto, dst: []u64): !EndianError;
    fn readSliceI32Le(_: auto, dst: []i32): !EndianError;
    fn readSliceI32Be(_: auto, dst: []i32): !EndianError;
    fn readSliceF32Le(_: auto, dst: []f32): !EndianError;
    fn readSliceF32Be(_: auto, dst: []f32): !EndianError;
    fn readSliceF64Le(_: auto, dst: []f64): !EndianError;
    fn readSliceF64Be(_: auto, dst: []f64): !EndianError;
}

export class EndianWriter implements WriteEndian {
    buf: []u8,
    pos: usize,
    fn init(buf: []u8): EndianWriter;
    fn written(): &[]u8;
    fn remaining(): usize;
    fn reset(_: auto);
    fn writeExact(_: auto, bytes: &[]u8): !EndianError;
    fn writeU8(_: auto, v: u8): !EndianError;
    fn writeI8(_: auto, v: i8): !EndianError;
    fn writeU16Le(_: auto, v: u16): !EndianError;
    fn writeU16Be(_: auto, v: u16): !EndianError;
    fn writeU16Ne(_: auto, v: u16): !EndianError;
    fn writeI16Le(_: auto, v: i16): !EndianError;
    fn writeI16Be(_: auto, v: i16): !EndianError;
    fn writeI16Ne(_: auto, v: i16): !EndianError;
    fn writeU32Le(_: auto, v: u32): !EndianError;
    fn writeU32Be(_: auto, v: u32): !EndianError;
    fn writeU32Ne(_: auto, v: u32): !EndianError;
    fn writeI32Le(_: auto, v: i32): !EndianError;
    fn writeI32Be(_: auto, v: i32): !EndianError;
    fn writeI32Ne(_: auto, v: i32): !EndianError;
    fn writeU64Le(_: auto, v: u64): !EndianError;
    fn writeU64Be(_: auto, v: u64): !EndianError;
    fn writeU64Ne(_: auto, v: u64): !EndianError;
    fn writeI64Le(_: auto, v: i64): !EndianError;
    fn writeI64Be(_: auto, v: i64): !EndianError;
    fn writeI64Ne(_: auto, v: i64): !EndianError;
    fn writeU128Le(_: auto, v: u128): !EndianError;
    fn writeU128Be(_: auto, v: u128): !EndianError;
    fn writeU128Ne(_: auto, v: u128): !EndianError;
    fn writeI128Le(_: auto, v: i128): !EndianError;
    fn writeI128Be(_: auto, v: i128): !EndianError;
    fn writeI128Ne(_: auto, v: i128): !EndianError;
    fn writeF32Le(_: auto, v: f32): !EndianError;
    fn writeF32Be(_: auto, v: f32): !EndianError;
    fn writeF32Ne(_: auto, v: f32): !EndianError;
    fn writeF64Le(_: auto, v: f64): !EndianError;
    fn writeF64Be(_: auto, v: f64): !EndianError;
    fn writeF64Ne(_: auto, v: f64): !EndianError;
    fn writeSliceU8(_: auto, src: &[]u8): !EndianError;
    fn writeSliceU16Le(_: auto, src: &[]u16): !EndianError;
    fn writeSliceU16Be(_: auto, src: &[]u16): !EndianError;
    fn writeSliceU32Le(_: auto, src: &[]u32): !EndianError;
    fn writeSliceU32Be(_: auto, src: &[]u32): !EndianError;
    fn writeSliceU64Le(_: auto, src: &[]u64): !EndianError;
    fn writeSliceU64Be(_: auto, src: &[]u64): !EndianError;
    fn writeSliceI32Le(_: auto, src: &[]i32): !EndianError;
    fn writeSliceI32Be(_: auto, src: &[]i32): !EndianError;
    fn writeSliceF32Le(_: auto, src: &[]f32): !EndianError;
    fn writeSliceF32Be(_: auto, src: &[]f32): !EndianError;
    fn writeSliceF64Le(_: auto, src: &[]f64): !EndianError;
    fn writeSliceF64Be(_: auto, src: &[]f64): !EndianError;
}

