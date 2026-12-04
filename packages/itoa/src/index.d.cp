// Type definitions for CP

export class DivMod100 {
    div: u32,
    rem: u32,
}

export class DivRem1e16 {
    quot: u128,
    rem: u64,
}

export class DecimalPairs {
    data: [200]u8,
    fn init(): DecimalPairs;
    fn tens(pair: usize): u8;
    fn ones(pair: usize): u8;
}

export fn divmod100(value: u32): DivMod100;
export fn mulhiU128(x: u128, y: u128): u128;
export fn divRem1e16(n: u128): DivRem1e16;
export fn enc16lsd(buf: []u8, offset: usize, n: u64);
export trait Sealed {
    fn writeToBuf(buf: []u8): usize;
}

export trait Integer {
    fn maxStrLen(): usize;
    fn formatInto(buf: []u8): usize;
}

export trait Unsigned {
    fn fmtUnsigned(buf: []u8): usize;
}

export fn copyTail(src: &[]u8, start: usize, total: usize, dst: []u8): usize;
export fn fmtUnsignedU8(val: u8, buf: []u8): usize;
export fn fmtUnsignedU16(val: u16, buf: []u8): usize;
export fn fmtUnsignedU32(val: u32, buf: []u8): usize;
export fn fmtUnsignedU64(val: u64, buf: []u8): usize;
export fn fmtUnsignedU128(val: u128, buf: []u8): usize;
export fn formatU8(val: u8, out: []u8): usize;
export fn formatI8(val: i8, out: []u8): usize;
export fn formatU16(val: u16, out: []u8): usize;
export fn formatI16(val: i16, out: []u8): usize;
export fn formatU32(val: u32, out: []u8): usize;
export fn formatI32(val: i32, out: []u8): usize;
export fn formatU64(val: u64, out: []u8): usize;
export fn formatI64(val: i64, out: []u8): usize;
export fn formatU128(val: u128, out: []u8): usize;
export fn formatI128(val: i128, out: []u8): usize;
export fn formatUsize(val: usize, out: []u8): usize;
export fn formatIsize(val: isize, out: []u8): usize;
export class Buffer {
    bytes: [40]u8,
    start: usize,
    fn new(): Buffer;
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn formatU8(_: auto, val: u8): &[]u8;
    fn formatI8(_: auto, val: i8): &[]u8;
    fn formatU16(_: auto, val: u16): &[]u8;
    fn formatI16(_: auto, val: i16): &[]u8;
    fn formatU32(_: auto, val: u32): &[]u8;
    fn formatI32(_: auto, val: i32): &[]u8;
    fn formatU64(_: auto, val: u64): &[]u8;
    fn formatI64(_: auto, val: i64): &[]u8;
    fn formatU128(_: auto, val: u128): &[]u8;
    fn formatI128(_: auto, val: i128): &[]u8;
    fn formatUsize(_: auto, val: usize): &[]u8;
    fn formatIsize(_: auto, val: isize): &[]u8;
}

export fn formatHexU64(val: u64, uppercase: bool, out: []u8): usize;
export fn formatHexU128(val: u128, uppercase: bool, out: []u8): usize;
export fn formatRadixU64(val: u64, radix: u8, out: []u8): usize;
