// Type definitions for CP

export trait Default {
    fn default(): Self;
}

export trait Hasher {
    fn finish(): u64;
    fn write(_: auto, bytes: &[]u8);
}

export trait AddAssign {
    fn addAssign(_: auto, rhs: Rhs);
}

export trait RemAssign {
    fn remAssign(_: auto, quotient: Rhs);
}

export trait MulAssign {
    fn mulAssign(_: auto, rhs: Rhs);
}

export trait BufRead {
    fn fillBuf(_: auto): &[]u8;
    fn consume(_: auto, amt: usize);
}

export class U32X4 {
    v0: u32,
    v1: u32,
    v2: u32,
    v3: u32,
    fn fromBytes(bytes: &[]u8, offset: usize): U32X4;
    fn zero(): U32X4;
    fn horizontalSum(): u32;
}

export class Adler32 {
    s1: u32,
    s2: u32,
    fn init(): Adler32;
    fn new(): Adler32;
    fn fromValue(value: u32): Adler32;
    fn fromChecksum(value: u32): Adler32;
    fn compute(_: auto, bytes: &[]u8);
    fn update(_: auto, data: &[]u8);
    fn writeSlice(_: auto, data: &[]u8);
    fn writeStr(_: auto, s: string);
    fn updateByte(_: auto, b: u8);
    fn writeByte(_: auto, b: u8);
    fn writeU8(_: auto, v: u8);
    fn writeU16(_: auto, v: u16);
    fn writeU32(_: auto, v: u32);
    fn writeU64(_: auto, v: u64);
    fn roll(_: auto, window_len: usize, out_byte: u8, in_byte: u8);
    fn finalize(): u32;
    fn checksum(): u32;
    fn reset(_: auto);
}

export class SliceBufReader {
    data: &[]u8,
    pos: usize,
    chunk_size: usize,
    fn new(data: &[]u8): SliceBufReader;
    fn withCapacity(data: &[]u8, capacity: usize): SliceBufReader;
    fn remaining(): usize;
}

export fn adler32Reader(reader: &mut SliceBufReader): u32;
export fn adler32(data: &[]u8): u32;
export fn adler32Slice(data: &[]u8): u32;
export fn adler32Str(s: string): u32;
export fn combineAdler32(adler1: u32, adler2: u32, len2: u64): u32;
export fn adler32Combine(adler1: u32, adler2: u32, len2: u64): u32;
