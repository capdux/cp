// Source: crates.io/lebe@0.5.3 (https://github.com/johannesvollmer/lebe, BSD-3-Clause) | Upstream LOC: 578 -> CP LOC: 464 (80.3%)
pub err EndianError {
    UnexpectedEof,
    BufferTooSmall,
    InvalidSliceLength,
}
pub enum Endianness { Little, Big, }
pub fn isLittleEndian(): bool {
    const probe: u16 = 0x0001;
    const low: u8 = (probe & 0xFF) as u8;
    return low == 1;
}
pub fn isBigEndian(): bool { return !isLittleEndian(); }
pub fn nativeEndianness(): Endianness {
    if (isLittleEndian()) { return Endianness.Little; }
    return Endianness.Big;
}
pub trait Endian {
    fn swapBytes(*_);
    fn convertCurrentToLittleEndian(*_) {
        if (isBigEndian()) { _.swapBytes(); }
    }
    fn convertCurrentToBigEndian(*_) {
        if (isLittleEndian()) { _.swapBytes(); }
    }
    fn convertLittleEndianToCurrent(*_) {
        if (isBigEndian()) { _.swapBytes(); }
    }
    fn convertBigEndianToCurrent(*_) {
        if (isLittleEndian()) { _.swapBytes(); }
    }
}
pub trait WriteEndian {
    fn writeExact(*_, bytes: []const u8): EndianError!void;
}
pub trait ReadEndian {
    fn readExact(*_, dst: []u8): EndianError!void;
}
pub fn swapBytesU8(v: u8): u8 { return v; }
pub fn swapBytesI8(v: i8): i8 { return v; }
pub fn swapBytesU16(v: u16): u16 { return @byteSwap(v); }
pub fn swapBytesI16(v: i16): i16 { return @byteSwap(v); }
pub fn swapBytesU32(v: u32): u32 { return @byteSwap(v); }
pub fn swapBytesI32(v: i32): i32 { return @byteSwap(v); }
pub fn swapBytesU64(v: u64): u64 { return @byteSwap(v); }
pub fn swapBytesI64(v: i64): i64 { return @byteSwap(v); }
pub fn swapBytesU128(v: u128): u128 { return @byteSwap(v); }
pub fn swapBytesI128(v: i128): i128 { return @byteSwap(v); }
pub fn swapBytesF32(v: f32): f32 { return @bitCast(@byteSwap(@as(u32, @bitCast(v)))); }
pub fn swapBytesF64(v: f64): f64 { return @bitCast(@byteSwap(@as(u64, @bitCast(v)))); }
pub fn u16ToLe(v: u16): u16 { if (isBigEndian()) return swapBytesU16(v); return v; }
pub fn u16ToBe(v: u16): u16 { if (isLittleEndian()) return swapBytesU16(v); return v; }
pub fn u16FromLe(v: u16): u16 { if (isBigEndian()) return swapBytesU16(v); return v; }
pub fn u16FromBe(v: u16): u16 { if (isLittleEndian()) return swapBytesU16(v); return v; }
pub fn i16ToLe(v: i16): i16 { if (isBigEndian()) return swapBytesI16(v); return v; }
pub fn i16ToBe(v: i16): i16 { if (isLittleEndian()) return swapBytesI16(v); return v; }
pub fn i16FromLe(v: i16): i16 { if (isBigEndian()) return swapBytesI16(v); return v; }
pub fn i16FromBe(v: i16): i16 { if (isLittleEndian()) return swapBytesI16(v); return v; }
pub fn u32ToLe(v: u32): u32 { if (isBigEndian()) return swapBytesU32(v); return v; }
pub fn u32ToBe(v: u32): u32 { if (isLittleEndian()) return swapBytesU32(v); return v; }
pub fn u32FromLe(v: u32): u32 { if (isBigEndian()) return swapBytesU32(v); return v; }
pub fn u32FromBe(v: u32): u32 { if (isLittleEndian()) return swapBytesU32(v); return v; }
pub fn i32ToLe(v: i32): i32 { if (isBigEndian()) return swapBytesI32(v); return v; }
pub fn i32ToBe(v: i32): i32 { if (isLittleEndian()) return swapBytesI32(v); return v; }
pub fn i32FromLe(v: i32): i32 { if (isBigEndian()) return swapBytesI32(v); return v; }
pub fn i32FromBe(v: i32): i32 { if (isLittleEndian()) return swapBytesI32(v); return v; }
pub fn u64ToLe(v: u64): u64 { if (isBigEndian()) return swapBytesU64(v); return v; }
pub fn u64ToBe(v: u64): u64 { if (isLittleEndian()) return swapBytesU64(v); return v; }
pub fn u64FromLe(v: u64): u64 { if (isBigEndian()) return swapBytesU64(v); return v; }
pub fn u64FromBe(v: u64): u64 { if (isLittleEndian()) return swapBytesU64(v); return v; }
pub fn i64ToLe(v: i64): i64 { if (isBigEndian()) return swapBytesI64(v); return v; }
pub fn i64ToBe(v: i64): i64 { if (isLittleEndian()) return swapBytesI64(v); return v; }
pub fn i64FromLe(v: i64): i64 { if (isBigEndian()) return swapBytesI64(v); return v; }
pub fn i64FromBe(v: i64): i64 { if (isLittleEndian()) return swapBytesI64(v); return v; }
pub fn u128ToLe(v: u128): u128 { if (isBigEndian()) return swapBytesU128(v); return v; }
pub fn u128ToBe(v: u128): u128 { if (isLittleEndian()) return swapBytesU128(v); return v; }
pub fn u128FromLe(v: u128): u128 { if (isBigEndian()) return swapBytesU128(v); return v; }
pub fn u128FromBe(v: u128): u128 { if (isLittleEndian()) return swapBytesU128(v); return v; }
pub fn i128ToLe(v: i128): i128 { if (isBigEndian()) return swapBytesI128(v); return v; }
pub fn i128ToBe(v: i128): i128 { if (isLittleEndian()) return swapBytesI128(v); return v; }
pub fn i128FromLe(v: i128): i128 { if (isBigEndian()) return swapBytesI128(v); return v; }
pub fn i128FromBe(v: i128): i128 { if (isLittleEndian()) return swapBytesI128(v); return v; }
pub fn f32ToLe(v: f32): f32 { if (isBigEndian()) return swapBytesF32(v); return v; }
pub fn f32ToBe(v: f32): f32 { if (isLittleEndian()) return swapBytesF32(v); return v; }
pub fn f32FromLe(v: f32): f32 { if (isBigEndian()) return swapBytesF32(v); return v; }
pub fn f32FromBe(v: f32): f32 { if (isLittleEndian()) return swapBytesF32(v); return v; }
pub fn f64ToLe(v: f64): f64 { if (isBigEndian()) return swapBytesF64(v); return v; }
pub fn f64ToBe(v: f64): f64 { if (isLittleEndian()) return swapBytesF64(v); return v; }
pub fn f64FromLe(v: f64): f64 { if (isBigEndian()) return swapBytesF64(v); return v; }
pub fn f64FromBe(v: f64): f64 { if (isLittleEndian()) return swapBytesF64(v); return v; }
pub fn swapBytesSliceU8(slice: []u8) { * = slice; }
pub fn swapBytesSliceI8(slice: []i8) { * = slice; }
pub fn swapBytesSliceU16(slice: []u16) {
    let i: usize = 0;
    while (i < slice.len) { slice[i] = swapBytesU16(slice[i]); i += 1; }
}
pub fn swapBytesSliceI16(slice: []i16) {
    let i: usize = 0;
    while (i < slice.len) { slice[i] = swapBytesI16(slice[i]); i += 1; }
}
pub fn swapBytesSliceU32(slice: []u32) {
    let i: usize = 0;
    while (i < slice.len) { slice[i] = swapBytesU32(slice[i]); i += 1; }
}
pub fn swapBytesSliceI32(slice: []i32) {
    let i: usize = 0;
    while (i < slice.len) { slice[i] = swapBytesI32(slice[i]); i += 1; }
}
pub fn swapBytesSliceU64(slice: []u64) {
    let i: usize = 0;
    while (i < slice.len) { slice[i] = swapBytesU64(slice[i]); i += 1; }
}
pub fn swapBytesSliceI64(slice: []i64) {
    let i: usize = 0;
    while (i < slice.len) { slice[i] = swapBytesI64(slice[i]); i += 1; }
}
pub fn swapBytesSliceU128(slice: []u128) {
    let i: usize = 0;
    while (i < slice.len) { slice[i] = swapBytesU128(slice[i]); i += 1; }
}
pub fn swapBytesSliceI128(slice: []i128) {
    let i: usize = 0;
    while (i < slice.len) { slice[i] = swapBytesI128(slice[i]); i += 1; }
}
pub fn swapBytesSliceF32(slice: []f32) {
    let i: usize = 0;
    while (i < slice.len) { slice[i] = swapBytesF32(slice[i]); i += 1; }
}
pub fn swapBytesSliceF64(slice: []f64) {
    let i: usize = 0;
    while (i < slice.len) { slice[i] = swapBytesF64(slice[i]); i += 1; }
}
pub fn u16ToLeBytes(v: u16): [2]u8 { return [(v & 0xFF) as u8, ((v >> 8) & 0xFF) as u8]; }
pub fn u16ToBeBytes(v: u16): [2]u8 { return [((v >> 8) & 0xFF) as u8, (v & 0xFF) as u8]; }
pub fn u16FromLeBytes(b: [2]u8): u16 { return (b[0] as u16) | ((b[1] as u16) << 8); }
pub fn u16FromBeBytes(b: [2]u8): u16 { return ((b[0] as u16) << 8) | (b[1] as u16); }
pub fn u32ToLeBytes(v: u32): [4]u8 {
    return [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
    ];
}
pub fn u32ToBeBytes(v: u32): [4]u8 {
    return [
        ((v >> 24) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        (v & 0xFF) as u8,
    ];
}
pub fn u32FromLeBytes(b: [4]u8): u32 {
    return (b[0] as u32)
        | ((b[1] as u32) << 8)
        | ((b[2] as u32) << 16)
        | ((b[3] as u32) << 24);
}
pub fn u32FromBeBytes(b: [4]u8): u32 {
    return ((b[0] as u32) << 24)
        | ((b[1] as u32) << 16)
        | ((b[2] as u32) << 8)
        | (b[3] as u32);
}
pub fn u64ToLeBytes(v: u64): [8]u8 {
    return [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
        ((v >> 32) & 0xFF) as u8,
        ((v >> 40) & 0xFF) as u8,
        ((v >> 48) & 0xFF) as u8,
        ((v >> 56) & 0xFF) as u8,
    ];
}
pub fn u64ToBeBytes(v: u64): [8]u8 {
    return [
        ((v >> 56) & 0xFF) as u8,
        ((v >> 48) & 0xFF) as u8,
        ((v >> 40) & 0xFF) as u8,
        ((v >> 32) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        (v & 0xFF) as u8,
    ];
}
pub fn u64FromLeBytes(b: [8]u8): u64 {
    return (b[0] as u64)
        | ((b[1] as u64) << 8)
        | ((b[2] as u64) << 16)
        | ((b[3] as u64) << 24)
        | ((b[4] as u64) << 32)
        | ((b[5] as u64) << 40)
        | ((b[6] as u64) << 48)
        | ((b[7] as u64) << 56);
}
pub fn u64FromBeBytes(b: [8]u8): u64 {
    return ((b[0] as u64) << 56)
        | ((b[1] as u64) << 48)
        | ((b[2] as u64) << 40)
        | ((b[3] as u64) << 32)
        | ((b[4] as u64) << 24)
        | ((b[5] as u64) << 16)
        | ((b[6] as u64) << 8)
        | (b[7] as u64);
}
pub fn u128ToLeBytes(v: u128): [16]u8 {
    const lo = u64ToLeBytes((v & 0xFFFFFFFFFFFFFFFF) as u64);
    const hi = u64ToLeBytes(((v >> 64) & 0xFFFFFFFFFFFFFFFF) as u64);
    return [
        lo[0], lo[1], lo[2], lo[3], lo[4], lo[5], lo[6], lo[7],
        hi[0], hi[1], hi[2], hi[3], hi[4], hi[5], hi[6], hi[7],
    ];
}
pub fn u128ToBeBytes(v: u128): [16]u8 {
    const hi = u64ToBeBytes(((v >> 64) & 0xFFFFFFFFFFFFFFFF) as u64);
    const lo = u64ToBeBytes((v & 0xFFFFFFFFFFFFFFFF) as u64);
    return [
        hi[0], hi[1], hi[2], hi[3], hi[4], hi[5], hi[6], hi[7],
        lo[0], lo[1], lo[2], lo[3], lo[4], lo[5], lo[6], lo[7],
    ];
}
pub fn u128FromLeBytes(b: [16]u8): u128 {
    const lo = u64FromLeBytes([b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7]]) as u128;
    const hi = u64FromLeBytes([b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]]) as u128;
    return lo | (hi << 64);
}
pub fn u128FromBeBytes(b: [16]u8): u128 {
    const hi = u64FromBeBytes([b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7]]) as u128;
    const lo = u64FromBeBytes([b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]]) as u128;
    return (hi << 64) | lo;
}
pub struct EndianReader implements ReadEndian {
    pub data: []const u8;
    pub pos: usize = 0;
    pub static fn init(data: []const u8): EndianReader { return EndianReader { data: data, pos: 0 }; }
    pub fn remaining(): usize { if (_.pos >= _.data.len) return 0; return _.data.len - _.pos; }
    pub fn remainingSlice(): []const u8 { if (_.pos >= _.data.len) return _.data[_.data.len.._.data.len]; return _.data[_.pos.._.data.len]; }
    pub fn readExact(*_, dst: []u8): EndianError!void {
        if (_.pos + dst.len > _.data.len) { return EndianError.UnexpectedEof; }
        let i: usize = 0;
        while (i < dst.len) { dst[i] = _.data[_.pos + i]; i += 1; }
        _.pos += dst.len;
    }
    pub fn readU8(*_): u8 ! EndianError {
        if (_.pos + 1 > _.data.len) return EndianError.UnexpectedEof;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn readI8(*_): i8 ! EndianError { const b = _.readU8()?; return @bitCast(b); }
    pub fn readU16Le(*_): u16 ! EndianError {
        let buf: [2]u8 = [0; 2];
        _.readExact(buf[0..2])?;
        return u16FromLeBytes(buf);
    }
    pub fn readU16Be(*_): u16 ! EndianError {
        let buf: [2]u8 = [0; 2];
        _.readExact(buf[0..2])?;
        return u16FromBeBytes(buf);
    }
    pub fn readU16Ne(*_): u16 ! EndianError { if (isLittleEndian()) return _.readU16Le(); return _.readU16Be(); }
    pub fn readI16Le(*_): i16 ! EndianError { const bits = _.readU16Le()?; return @bitCast(bits); }
    pub fn readI16Be(*_): i16 ! EndianError { const bits = _.readU16Be()?; return @bitCast(bits); }
    pub fn readI16Ne(*_): i16 ! EndianError { const bits = _.readU16Ne()?; return @bitCast(bits); }
    pub fn readU32Le(*_): u32 ! EndianError {
        let buf: [4]u8 = [0; 4];
        _.readExact(buf[0..4])?;
        return u32FromLeBytes(buf);
    }
    pub fn readU32Be(*_): u32 ! EndianError {
        let buf: [4]u8 = [0; 4];
        _.readExact(buf[0..4])?;
        return u32FromBeBytes(buf);
    }
    pub fn readU32Ne(*_): u32 ! EndianError { if (isLittleEndian()) return _.readU32Le(); return _.readU32Be(); }
    pub fn readI32Le(*_): i32 ! EndianError { const bits = _.readU32Le()?; return @bitCast(bits); }
    pub fn readI32Be(*_): i32 ! EndianError { const bits = _.readU32Be()?; return @bitCast(bits); }
    pub fn readI32Ne(*_): i32 ! EndianError { const bits = _.readU32Ne()?; return @bitCast(bits); }
    pub fn readU64Le(*_): u64 ! EndianError {
        let buf: [8]u8 = [0; 8];
        _.readExact(buf[0..8])?;
        return u64FromLeBytes(buf);
    }
    pub fn readU64Be(*_): u64 ! EndianError {
        let buf: [8]u8 = [0; 8];
        _.readExact(buf[0..8])?;
        return u64FromBeBytes(buf);
    }
    pub fn readU64Ne(*_): u64 ! EndianError { if (isLittleEndian()) return _.readU64Le(); return _.readU64Be(); }
    pub fn readI64Le(*_): i64 ! EndianError { const bits = _.readU64Le()?; return @bitCast(bits); }
    pub fn readI64Be(*_): i64 ! EndianError { const bits = _.readU64Be()?; return @bitCast(bits); }
    pub fn readI64Ne(*_): i64 ! EndianError { const bits = _.readU64Ne()?; return @bitCast(bits); }
    pub fn readU128Le(*_): u128 ! EndianError {
        let buf: [16]u8 = [0; 16];
        _.readExact(buf[0..16])?;
        return u128FromLeBytes(buf);
    }
    pub fn readU128Be(*_): u128 ! EndianError {
        let buf: [16]u8 = [0; 16];
        _.readExact(buf[0..16])?;
        return u128FromBeBytes(buf);
    }
    pub fn readU128Ne(*_): u128 ! EndianError { if (isLittleEndian()) return _.readU128Le(); return _.readU128Be(); }
    pub fn readI128Le(*_): i128 ! EndianError { const bits = _.readU128Le()?; return @bitCast(bits); }
    pub fn readI128Be(*_): i128 ! EndianError { const bits = _.readU128Be()?; return @bitCast(bits); }
    pub fn readI128Ne(*_): i128 ! EndianError { const bits = _.readU128Ne()?; return @bitCast(bits); }
    pub fn readF32Le(*_): f32 ! EndianError { const bits = _.readU32Le()?; return @bitCast(bits); }
    pub fn readF32Be(*_): f32 ! EndianError { const bits = _.readU32Be()?; return @bitCast(bits); }
    pub fn readF32Ne(*_): f32 ! EndianError { const bits = _.readU32Ne()?; return @bitCast(bits); }
    pub fn readF64Le(*_): f64 ! EndianError { const bits = _.readU64Le()?; return @bitCast(bits); }
    pub fn readF64Be(*_): f64 ! EndianError { const bits = _.readU64Be()?; return @bitCast(bits); }
    pub fn readF64Ne(*_): f64 ! EndianError { const bits = _.readU64Ne()?; return @bitCast(bits); }
    pub fn readSliceU8(*_, dst: []u8): EndianError!void { _.readExact(dst)?; }
    pub fn readSliceU16Le(*_, dst: []u16): EndianError!void {
        let i: usize = 0;
        while (i < dst.len) { dst[i] = _.readU16Le()?; i += 1; }
    }
    pub fn readSliceU16Be(*_, dst: []u16): EndianError!void {
        let i: usize = 0;
        while (i < dst.len) { dst[i] = _.readU16Be()?; i += 1; }
    }
    pub fn readSliceU32Le(*_, dst: []u32): EndianError!void {
        let i: usize = 0;
        while (i < dst.len) { dst[i] = _.readU32Le()?; i += 1; }
    }
    pub fn readSliceU32Be(*_, dst: []u32): EndianError!void {
        let i: usize = 0;
        while (i < dst.len) { dst[i] = _.readU32Be()?; i += 1; }
    }
    pub fn readSliceU64Le(*_, dst: []u64): EndianError!void {
        let i: usize = 0;
        while (i < dst.len) { dst[i] = _.readU64Le()?; i += 1; }
    }
    pub fn readSliceU64Be(*_, dst: []u64): EndianError!void {
        let i: usize = 0;
        while (i < dst.len) { dst[i] = _.readU64Be()?; i += 1; }
    }
    pub fn readSliceI32Le(*_, dst: []i32): EndianError!void {
        let i: usize = 0;
        while (i < dst.len) { dst[i] = _.readI32Le()?; i += 1; }
    }
    pub fn readSliceI32Be(*_, dst: []i32): EndianError!void {
        let i: usize = 0;
        while (i < dst.len) { dst[i] = _.readI32Be()?; i += 1; }
    }
    pub fn readSliceF32Le(*_, dst: []f32): EndianError!void {
        let i: usize = 0;
        while (i < dst.len) { dst[i] = _.readF32Le()?; i += 1; }
    }
    pub fn readSliceF32Be(*_, dst: []f32): EndianError!void {
        let i: usize = 0;
        while (i < dst.len) { dst[i] = _.readF32Be()?; i += 1; }
    }
    pub fn readSliceF64Le(*_, dst: []f64): EndianError!void {
        let i: usize = 0;
        while (i < dst.len) { dst[i] = _.readF64Le()?; i += 1; }
    }
    pub fn readSliceF64Be(*_, dst: []f64): EndianError!void {
        let i: usize = 0;
        while (i < dst.len) { dst[i] = _.readF64Be()?; i += 1; }
    }
}
pub struct EndianWriter implements WriteEndian {
    pub buf: []u8;
    pub pos: usize = 0;
    pub static fn init(buf: []u8): EndianWriter { return EndianWriter { buf: buf, pos: 0 }; }
    pub fn written(): []const u8 { return _.buf[0.._.pos]; }
    pub fn remaining(): usize { if (_.pos >= _.buf.len) return 0; return _.buf.len - _.pos; }
    pub fn reset(*_) { _.pos = 0; }
    pub fn writeExact(*_, bytes: []const u8): EndianError!void {
        if (_.pos + bytes.len > _.buf.len) { return EndianError.BufferTooSmall; }
        let i: usize = 0;
        while (i < bytes.len) { _.buf[_.pos + i] = bytes[i]; i += 1; }
        _.pos += bytes.len;
    }
    pub fn writeU8(*_, v: u8): EndianError!void {
        if (_.pos + 1 > _.buf.len) return EndianError.BufferTooSmall;
        _.buf[_.pos] = v;
        _.pos += 1;
    }
    pub fn writeI8(*_, v: i8): EndianError!void { const b: u8 = @bitCast(v); _.writeU8(b)?; }
    pub fn writeU16Le(*_, v: u16): EndianError!void { const bytes = u16ToLeBytes(v); _.writeExact(bytes[0..2])?; }
    pub fn writeU16Be(*_, v: u16): EndianError!void { const bytes = u16ToBeBytes(v); _.writeExact(bytes[0..2])?; }
    pub fn writeU16Ne(*_, v: u16): EndianError!void { if (isLittleEndian()) { _.writeU16Le(v)?; } else { _.writeU16Be(v)?; } }
    pub fn writeI16Le(*_, v: i16): EndianError!void { const bits: u16 = @bitCast(v); _.writeU16Le(bits)?; }
    pub fn writeI16Be(*_, v: i16): EndianError!void { const bits: u16 = @bitCast(v); _.writeU16Be(bits)?; }
    pub fn writeI16Ne(*_, v: i16): EndianError!void { const bits: u16 = @bitCast(v); _.writeU16Ne(bits)?; }
    pub fn writeU32Le(*_, v: u32): EndianError!void { const bytes = u32ToLeBytes(v); _.writeExact(bytes[0..4])?; }
    pub fn writeU32Be(*_, v: u32): EndianError!void { const bytes = u32ToBeBytes(v); _.writeExact(bytes[0..4])?; }
    pub fn writeU32Ne(*_, v: u32): EndianError!void { if (isLittleEndian()) { _.writeU32Le(v)?; } else { _.writeU32Be(v)?; } }
    pub fn writeI32Le(*_, v: i32): EndianError!void { const bits: u32 = @bitCast(v); _.writeU32Le(bits)?; }
    pub fn writeI32Be(*_, v: i32): EndianError!void { const bits: u32 = @bitCast(v); _.writeU32Be(bits)?; }
    pub fn writeI32Ne(*_, v: i32): EndianError!void { const bits: u32 = @bitCast(v); _.writeU32Ne(bits)?; }
    pub fn writeU64Le(*_, v: u64): EndianError!void { const bytes = u64ToLeBytes(v); _.writeExact(bytes[0..8])?; }
    pub fn writeU64Be(*_, v: u64): EndianError!void { const bytes = u64ToBeBytes(v); _.writeExact(bytes[0..8])?; }
    pub fn writeU64Ne(*_, v: u64): EndianError!void { if (isLittleEndian()) { _.writeU64Le(v)?; } else { _.writeU64Be(v)?; } }
    pub fn writeI64Le(*_, v: i64): EndianError!void { const bits: u64 = @bitCast(v); _.writeU64Le(bits)?; }
    pub fn writeI64Be(*_, v: i64): EndianError!void { const bits: u64 = @bitCast(v); _.writeU64Be(bits)?; }
    pub fn writeI64Ne(*_, v: i64): EndianError!void { const bits: u64 = @bitCast(v); _.writeU64Ne(bits)?; }
    pub fn writeU128Le(*_, v: u128): EndianError!void { const bytes = u128ToLeBytes(v); _.writeExact(bytes[0..16])?; }
    pub fn writeU128Be(*_, v: u128): EndianError!void { const bytes = u128ToBeBytes(v); _.writeExact(bytes[0..16])?; }
    pub fn writeU128Ne(*_, v: u128): EndianError!void { if (isLittleEndian()) { _.writeU128Le(v)?; } else { _.writeU128Be(v)?; } }
    pub fn writeI128Le(*_, v: i128): EndianError!void { const bits: u128 = @bitCast(v); _.writeU128Le(bits)?; }
    pub fn writeI128Be(*_, v: i128): EndianError!void { const bits: u128 = @bitCast(v); _.writeU128Be(bits)?; }
    pub fn writeI128Ne(*_, v: i128): EndianError!void { const bits: u128 = @bitCast(v); _.writeU128Ne(bits)?; }
    pub fn writeF32Le(*_, v: f32): EndianError!void { const bits: u32 = @bitCast(v); _.writeU32Le(bits)?; }
    pub fn writeF32Be(*_, v: f32): EndianError!void { const bits: u32 = @bitCast(v); _.writeU32Be(bits)?; }
    pub fn writeF32Ne(*_, v: f32): EndianError!void { const bits: u32 = @bitCast(v); _.writeU32Ne(bits)?; }
    pub fn writeF64Le(*_, v: f64): EndianError!void { const bits: u64 = @bitCast(v); _.writeU64Le(bits)?; }
    pub fn writeF64Be(*_, v: f64): EndianError!void { const bits: u64 = @bitCast(v); _.writeU64Be(bits)?; }
    pub fn writeF64Ne(*_, v: f64): EndianError!void { const bits: u64 = @bitCast(v); _.writeU64Ne(bits)?; }
    pub fn writeSliceU8(*_, src: []const u8): EndianError!void { _.writeExact(src)?; }
    pub fn writeSliceU16Le(*_, src: []const u16): EndianError!void {
        let i: usize = 0;
        while (i < src.len) { _.writeU16Le(src[i])?; i += 1; }
    }
    pub fn writeSliceU16Be(*_, src: []const u16): EndianError!void {
        let i: usize = 0;
        while (i < src.len) { _.writeU16Be(src[i])?; i += 1; }
    }
    pub fn writeSliceU32Le(*_, src: []const u32): EndianError!void {
        let i: usize = 0;
        while (i < src.len) { _.writeU32Le(src[i])?; i += 1; }
    }
    pub fn writeSliceU32Be(*_, src: []const u32): EndianError!void {
        let i: usize = 0;
        while (i < src.len) { _.writeU32Be(src[i])?; i += 1; }
    }
    pub fn writeSliceU64Le(*_, src: []const u64): EndianError!void {
        let i: usize = 0;
        while (i < src.len) { _.writeU64Le(src[i])?; i += 1; }
    }
    pub fn writeSliceU64Be(*_, src: []const u64): EndianError!void {
        let i: usize = 0;
        while (i < src.len) { _.writeU64Be(src[i])?; i += 1; }
    }
    pub fn writeSliceI32Le(*_, src: []const i32): EndianError!void {
        let i: usize = 0;
        while (i < src.len) { _.writeI32Le(src[i])?; i += 1; }
    }
    pub fn writeSliceI32Be(*_, src: []const i32): EndianError!void {
        let i: usize = 0;
        while (i < src.len) { _.writeI32Be(src[i])?; i += 1; }
    }
    pub fn writeSliceF32Le(*_, src: []const f32): EndianError!void {
        let i: usize = 0;
        while (i < src.len) { _.writeF32Le(src[i])?; i += 1; }
    }
    pub fn writeSliceF32Be(*_, src: []const f32): EndianError!void {
        let i: usize = 0;
        while (i < src.len) { _.writeF32Be(src[i])?; i += 1; }
    }
    pub fn writeSliceF64Le(*_, src: []const f64): EndianError!void {
        let i: usize = 0;
        while (i < src.len) { _.writeF64Le(src[i])?; i += 1; }
    }
    pub fn writeSliceF64Be(*_, src: []const f64): EndianError!void {
        let i: usize = 0;
        while (i < src.len) { _.writeF64Be(src[i])?; i += 1; }
    }
}
