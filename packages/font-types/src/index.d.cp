// Type definitions for CP

export fn readBeU16(bytes: [2]u8): u16;
export fn writeBeU16(val: u16): [2]u8;
export fn readBeI16(bytes: [2]u8): i16;
export fn writeBeI16(val: i16): [2]u8;
export fn readBeU32(bytes: [4]u8): u32;
export fn writeBeU32(val: u32): [4]u8;
export fn readBeI32(bytes: [4]u8): i32;
export fn writeBeI32(val: i32): [4]u8;
export fn readBeU64(bytes: [8]u8): u64;
export fn writeBeU64(val: u64): [8]u8;
export fn readBeI64(bytes: [8]u8): i64;
export fn writeBeI64(val: i64): [8]u8;
export class BeU16 {
    raw: [2]u8,
    fn new(raw: [2]u8): BeU16;
    fn fromVal(val: u16): BeU16;
    fn fromSlice(slice: &[]u8): BeU16?;
    fn get(): u16;
    fn set(_: auto, value: u16);
    fn eql(other: BeU16): bool;
}

export class BeI16 {
    raw: [2]u8,
    fn new(raw: [2]u8): BeI16;
    fn fromVal(val: i16): BeI16;
    fn fromSlice(slice: &[]u8): BeI16?;
    fn get(): i16;
    fn set(_: auto, value: i16);
    fn eql(other: BeI16): bool;
}

export class BeU32 {
    raw: [4]u8,
    fn new(raw: [4]u8): BeU32;
    fn fromVal(val: u32): BeU32;
    fn fromSlice(slice: &[]u8): BeU32?;
    fn get(): u32;
    fn set(_: auto, value: u32);
    fn eql(other: BeU32): bool;
}

export class BeI32 {
    raw: [4]u8,
    fn new(raw: [4]u8): BeI32;
    fn fromVal(val: i32): BeI32;
    fn fromSlice(slice: &[]u8): BeI32?;
    fn get(): i32;
    fn set(_: auto, value: i32);
    fn eql(other: BeI32): bool;
}

export class BeI64 {
    raw: [8]u8,
    fn new(raw: [8]u8): BeI64;
    fn fromVal(val: i64): BeI64;
    fn fromSlice(slice: &[]u8): BeI64?;
    fn get(): i64;
    fn set(_: auto, value: i64);
    fn eql(other: BeI64): bool;
}

export class TableDataRef {
    bytes: &[]u8,
    headerLen: usize,
    fn new(raw_bytes: &[]u8, minHeaderLen: usize): TableDataRef?;
    fn headerBytes(): &[]u8;
    fn data(): &[]u8;
    fn readU16At(offset: usize): u16?;
    fn readI16At(offset: usize): i16?;
    fn readU32At(offset: usize): u32?;
    fn readI32At(offset: usize): i32?;
}

export error InvalidTagError { InvalidLength, InvalidByte, ByteAfterSpace }

export enum InvalidTagKind {
    InvalidLength,
    InvalidByte,
    ByteAfterSpace
}

export class InvalidTag {
    kind: InvalidTagKind,
    pos: usize,
    byte: u8,
    len: usize,
    fn invalidLength(len: usize): InvalidTag;
    fn invalidByte(pos: usize, byte: u8): InvalidTag;
    fn byteAfterSpace(pos: usize): InvalidTag;
    fn eql(other: InvalidTag): bool;
}

export class Tag {
    raw: [4]u8,
    fn defaultTag(): Tag;
    fn new(src: [4]u8): Tag;
    fn read(src: &[]u8): Tag?;
    fn newChecked(src: &[]u8): !Tag;
    fn fromStr(src: &[]u8): !Tag;
    fn fromU32(src: u32): Tag;
    fn toU32(): u32;
    fn fromBeBytes(bytes: [4]u8): Tag;
    fn toBeBytes(): [4]u8;
    fn intoBytes(): [4]u8;
    fn validate(): !bool;
    fn eql(other: Tag): bool;
    fn eqlStr(other: &[]u8): bool;
    fn cmp(other: Tag): i8;
}

export fn formatFixedShortest(allocator: std.mem.Allocator, raw: i64, fractBits: u7): !&[]u8;
export class F2Dot14 {
    bits: i16,
    fn fromBits(bits: i16): F2Dot14;
    fn toBits(): i16;
    fn round(): F2Dot14;
    fn abs(): F2Dot14;
    fn floor(): F2Dot14;
    fn fract(): F2Dot14;
    fn wrappingAdd(other: F2Dot14): F2Dot14;
    fn saturatingAdd(other: F2Dot14): F2Dot14;
    fn checkedAdd(other: F2Dot14): F2Dot14?;
    fn wrappingSub(other: F2Dot14): F2Dot14;
    fn saturatingSub(other: F2Dot14): F2Dot14;
    fn neg(): F2Dot14;
    fn fromF32(x: f32): F2Dot14;
    fn toF32(): f32;
    fn fromF64(x: f64): F2Dot14;
    fn toF64(): f64;
    fn applyDelta(delta: F48Dot16): f32;
    fn toFixed(): Fixed;
    fn toBeBytes(): [2]u8;
    fn fromBeBytes(bytes: [2]u8): F2Dot14;
    fn read(slice: &[]u8): F2Dot14?;
    fn eql(other: F2Dot14): bool;
}

export class F4Dot12 {
    bits: i16,
    fn fromBits(bits: i16): F4Dot12;
    fn toBits(): i16;
    fn round(): F4Dot12;
    fn abs(): F4Dot12;
    fn floor(): F4Dot12;
    fn fract(): F4Dot12;
    fn wrappingAdd(other: F4Dot12): F4Dot12;
    fn saturatingAdd(other: F4Dot12): F4Dot12;
    fn wrappingSub(other: F4Dot12): F4Dot12;
    fn saturatingSub(other: F4Dot12): F4Dot12;
    fn neg(): F4Dot12;
    fn fromF32(x: f32): F4Dot12;
    fn toF32(): f32;
    fn fromF64(x: f64): F4Dot12;
    fn toF64(): f64;
    fn toBeBytes(): [2]u8;
    fn fromBeBytes(bytes: [2]u8): F4Dot12;
    fn read(slice: &[]u8): F4Dot12?;
    fn eql(other: F4Dot12): bool;
}

export class F6Dot10 {
    bits: i16,
    fn fromBits(bits: i16): F6Dot10;
    fn toBits(): i16;
    fn round(): F6Dot10;
    fn abs(): F6Dot10;
    fn floor(): F6Dot10;
    fn fract(): F6Dot10;
    fn wrappingAdd(other: F6Dot10): F6Dot10;
    fn saturatingAdd(other: F6Dot10): F6Dot10;
    fn wrappingSub(other: F6Dot10): F6Dot10;
    fn saturatingSub(other: F6Dot10): F6Dot10;
    fn neg(): F6Dot10;
    fn fromF32(x: f32): F6Dot10;
    fn toF32(): f32;
    fn fromF64(x: f64): F6Dot10;
    fn toF64(): f64;
    fn toBeBytes(): [2]u8;
    fn fromBeBytes(bytes: [2]u8): F6Dot10;
    fn read(slice: &[]u8): F6Dot10?;
    fn eql(other: F6Dot10): bool;
}

export class Fixed {
    bits: i32,
    fn fromBits(bits: i32): Fixed;
    fn toBits(): i32;
    fn fromI32(i: i32): Fixed;
    fn toI32(): i32;
    fn round(): Fixed;
    fn abs(): Fixed;
    fn floor(): Fixed;
    fn fract(): Fixed;
    fn wrappingAdd(other: Fixed): Fixed;
    fn saturatingAdd(other: Fixed): Fixed;
    fn checkedAdd(other: Fixed): Fixed?;
    fn wrappingSub(other: Fixed): Fixed;
    fn saturatingSub(other: Fixed): Fixed;
    fn neg(): Fixed;
    fn mulDiv(a: Fixed, b: Fixed): Fixed;
    fn mul(other: Fixed): Fixed;
    fn div(other: Fixed): Fixed;
    fn fromF64(x: f64): Fixed;
    fn toF64(): f64;
    fn toF32(): f32;
    fn toF26Dot6(): F26Dot6;
    fn toF2Dot14(): F2Dot14;
    fn toF48Dot16(): F48Dot16;
    fn applyDelta(delta: F48Dot16): f32;
    fn mulI32(value: i32): F48Dot16;
    fn toBeBytes(): [4]u8;
    fn fromBeBytes(bytes: [4]u8): Fixed;
    fn read(slice: &[]u8): Fixed?;
    fn eql(other: Fixed): bool;
}

export class F26Dot6 {
    bits: i32,
    fn fromBits(bits: i32): F26Dot6;
    fn toBits(): i32;
    fn fromI32(i: i32): F26Dot6;
    fn toI32(): i32;
    fn round(): F26Dot6;
    fn abs(): F26Dot6;
    fn floor(): F26Dot6;
    fn fract(): F26Dot6;
    fn wrappingAdd(other: F26Dot6): F26Dot6;
    fn saturatingAdd(other: F26Dot6): F26Dot6;
    fn wrappingSub(other: F26Dot6): F26Dot6;
    fn saturatingSub(other: F26Dot6): F26Dot6;
    fn neg(): F26Dot6;
    fn mul(other: F26Dot6): F26Dot6;
    fn div(other: F26Dot6): F26Dot6;
    fn fromF64(x: f64): F26Dot6;
    fn toF64(): f64;
    fn toF32(): f32;
    fn toBeBytes(): [4]u8;
    fn fromBeBytes(bytes: [4]u8): F26Dot6;
    fn eql(other: F26Dot6): bool;
}

export class F48Dot16 {
    bits: i64,
    fn fromBits(bits: i64): F48Dot16;
    fn toBits(): i64;
    fn fromI64(i: i64): F48Dot16;
    fn fromI32(i: i32): F48Dot16;
    fn toI64(): i64;
    fn toI32(): i32;
    fn round(): F48Dot16;
    fn abs(): F48Dot16;
    fn floor(): F48Dot16;
    fn fract(): F48Dot16;
    fn wrappingAdd(other: F48Dot16): F48Dot16;
    fn saturatingAdd(other: F48Dot16): F48Dot16;
    fn wrappingSub(other: F48Dot16): F48Dot16;
    fn saturatingSub(other: F48Dot16): F48Dot16;
    fn neg(): F48Dot16;
    fn fromF64(x: f64): F48Dot16;
    fn toF64(): f64;
    fn toF32(): f32;
    fn toFixed(): Fixed;
    fn toBeBytes(): [8]u8;
    fn fromBeBytes(bytes: [8]u8): F48Dot16;
    fn eql(other: F48Dot16): bool;
}

export error TryFromUint24Error { Overflow }

export class FWord {
    raw: i16,
    fn new(raw: i16): FWord;
    fn toI16(): i16;
    fn toFixed(): Fixed;
    fn applyDelta(delta: F48Dot16): f32;
    fn toBeBytes(): [2]u8;
    fn fromBeBytes(bytes: [2]u8): FWord;
    fn read(slice: &[]u8): FWord?;
    fn eql(other: FWord): bool;
}

export class UfWord {
    raw: u16,
    fn new(raw: u16): UfWord;
    fn toU16(): u16;
    fn toFixed(): Fixed;
    fn applyDelta(delta: F48Dot16): f32;
    fn toBeBytes(): [2]u8;
    fn fromBeBytes(bytes: [2]u8): UfWord;
    fn read(slice: &[]u8): UfWord?;
    fn eql(other: UfWord): bool;
}

export class Uint24 {
    raw: u32,
    fn new(val: u32): Uint24;
    fn checkedNew(val: u32): Uint24?;
    fn tryFromUsize(val: usize): !Uint24;
    fn toU32(): u32;
    fn toUsize(): usize;
    fn toBeBytes(): [3]u8;
    fn fromBeBytes(bytes: [3]u8): Uint24;
    fn read(slice: &[]u8): Uint24?;
    fn eql(other: Uint24): bool;
}

export class Int24 {
    raw: i32,
    fn new(val: i32): Int24;
    fn checkedNew(val: i32): Int24?;
    fn toI32(): i32;
    fn toBeBytes(): [3]u8;
    fn fromBeBytes(bytes: [3]u8): Int24;
    fn read(slice: &[]u8): Int24?;
    fn eql(other: Int24): bool;
}

export class LongDateTime {
    secs: i64,
    fn new(secs: i64): LongDateTime;
    fn asSecs(): i64;
    fn toBeBytes(): [8]u8;
    fn fromBeBytes(bytes: [8]u8): LongDateTime;
    fn read(slice: &[]u8): LongDateTime?;
    fn eql(other: LongDateTime): bool;
}

export class Offset16 {
    raw: u16,
    fn new(raw: u16): Offset16;
    fn isNull(): bool;
    fn toU32(): u32;
    fn toBeBytes(): [2]u8;
    fn fromBeBytes(bytes: [2]u8): Offset16;
    fn read(slice: &[]u8): Offset16?;
    fn eql(other: Offset16): bool;
}

export class Offset24 {
    raw: Uint24,
    fn new(raw: Uint24): Offset24;
    fn isNull(): bool;
    fn toU32(): u32;
    fn toBeBytes(): [3]u8;
    fn fromBeBytes(bytes: [3]u8): Offset24;
    fn read(slice: &[]u8): Offset24?;
    fn eql(other: Offset24): bool;
}

export class Offset32 {
    raw: u32,
    fn new(raw: u32): Offset32;
    fn isNull(): bool;
    fn toU32(): u32;
    fn toBeBytes(): [4]u8;
    fn fromBeBytes(bytes: [4]u8): Offset32;
    fn read(slice: &[]u8): Offset32?;
    fn eql(other: Offset32): bool;
}

export class NullableOffset16 {
    inner: Offset16,
    fn new(off: Offset16): NullableOffset16;
    fn offset(): Offset16;
    fn isNull(): bool;
    fn toU32(): u32;
    fn toBeBytes(): [2]u8;
    fn fromBeBytes(bytes: [2]u8): NullableOffset16;
    fn eql(other: NullableOffset16): bool;
}

export class NullableOffset24 {
    inner: Offset24,
    fn new(off: Offset24): NullableOffset24;
    fn offset(): Offset24;
    fn isNull(): bool;
    fn toU32(): u32;
    fn toBeBytes(): [3]u8;
    fn fromBeBytes(bytes: [3]u8): NullableOffset24;
    fn eql(other: NullableOffset24): bool;
}

export class NullableOffset32 {
    inner: Offset32,
    fn new(off: Offset32): NullableOffset32;
    fn offset(): Offset32;
    fn isNull(): bool;
    fn toU32(): u32;
    fn toBeBytes(): [4]u8;
    fn fromBeBytes(bytes: [4]u8): NullableOffset32;
    fn eql(other: NullableOffset32): bool;
}

export error TryFromGlyphIdError { GlyphIdTooLarge }

export class GlyphId16 {
    raw: u16,
    fn new(raw: u16): GlyphId16;
    fn toU16(): u16;
    fn toU32(): u32;
    fn toUsize(): usize;
    fn toGlyphId(): GlyphId;
    fn toBeBytes(): [2]u8;
    fn fromBeBytes(bytes: [2]u8): GlyphId16;
    fn read(slice: &[]u8): GlyphId16?;
    fn eql(other: GlyphId16): bool;
    fn eqlGlyphId(other: GlyphId): bool;
}

export class GlyphId24 {
    raw: Uint24,
    fn new(val: u32): GlyphId24;
    fn checkedNew(val: u32): GlyphId24?;
    fn toU32(): u32;
    fn toUsize(): usize;
    fn toGlyphId(): GlyphId;
    fn toBeBytes(): [3]u8;
    fn fromBeBytes(bytes: [3]u8): GlyphId24;
    fn read(slice: &[]u8): GlyphId24?;
    fn eql(other: GlyphId24): bool;
}

export class GlyphId {
    raw: u32,
    fn new(raw: u32): GlyphId;
    fn fromU16(val: u16): GlyphId;
    fn toU32(): u32;
    fn tryToGlyphId16(): !GlyphId16;
    fn tryToGlyphId24(): !GlyphId24;
    fn eql(other: GlyphId): bool;
    fn eqlGlyphId16(other: GlyphId16): bool;
}

export class NameId {
    raw: u16,
    fn defaultId(): NameId;
    fn new(raw: u16): NameId;
    fn toU16(): u16;
    fn isReserved(): bool;
    fn checkedAdd(rhs: u16): NameId?;
    fn toBeBytes(): [2]u8;
    fn fromBeBytes(bytes: [2]u8): NameId;
    fn read(slice: &[]u8): NameId?;
    fn predefinedName(): (&[]u8)?;
    fn eql(other: NameId): bool;
}

export class VersionPair {
    major: u16,
    minor: u16,
}

export class Version16Dot16 {
    raw: u32,
    fn new(major: u16, minor: u16): Version16Dot16;
    fn fromBits(raw: u32): Version16Dot16;
    fn toMajorMinor(): VersionPair;
    fn compatible(other: Version16Dot16): bool;
    fn compatiblePair(major: u16, minor: u16): bool;
    fn toBeBytes(): [4]u8;
    fn fromBeBytes(bytes: [4]u8): Version16Dot16;
    fn read(slice: &[]u8): Version16Dot16?;
    fn eql(other: Version16Dot16): bool;
}

export class MajorMinor {
    major: u16,
    minor: u16,
    fn new(major: u16, minor: u16): MajorMinor;
    fn compatible(other: MajorMinor): bool;
    fn compatiblePair(major: u16, minor: u16): bool;
    fn toBeBytes(): [4]u8;
    fn fromBeBytes(bytes: [4]u8): MajorMinor;
    fn read(slice: &[]u8): MajorMinor?;
    fn eql(other: MajorMinor): bool;
}

export class BoundingBoxI32 {
    xMin: i32,
    yMin: i32,
    xMax: i32,
    yMax: i32,
    fn new(xMin: i32, yMin: i32, xMax: i32, yMax: i32): BoundingBoxI32;
    fn scale(factor: i32): BoundingBoxI32;
    fn isNormalized(): bool;
    fn normalize(): BoundingBoxI32;
    fn eql(other: BoundingBoxI32): bool;
}

export class BoundingBoxF32 {
    xMin: f32,
    yMin: f32,
    xMax: f32,
    yMax: f32,
    fn new(xMin: f32, yMin: f32, xMax: f32, yMax: f32): BoundingBoxF32;
    fn scale(factor: f32): BoundingBoxF32;
    fn isNormalized(): bool;
    fn normalize(): BoundingBoxF32;
    fn eql(other: BoundingBoxF32): bool;
}

export class BoundingBoxFixed {
    xMin: Fixed,
    yMin: Fixed,
    xMax: Fixed,
    yMax: Fixed,
    fn new(xMin: Fixed, yMin: Fixed, xMax: Fixed, yMax: Fixed): BoundingBoxFixed;
    fn scale(factor: Fixed): BoundingBoxFixed;
    fn isNormalized(): bool;
    fn normalize(): BoundingBoxFixed;
    fn eql(other: BoundingBoxFixed): bool;
}

export class PointI32 {
    x: i32,
    y: i32,
    fn new(x: i32, y: i32): PointI32;
    fn broadcast(xy: i32): PointI32;
    fn add(rhs: PointI32): PointI32;
    fn sub(rhs: PointI32): PointI32;
    fn mul(rhs: PointI32): PointI32;
    fn mulScalar(s: i32): PointI32;
    fn neg(): PointI32;
    fn eql(other: PointI32): bool;
}

export class PointF32 {
    x: f32,
    y: f32,
    fn new(x: f32, y: f32): PointF32;
    fn broadcast(xy: f32): PointF32;
    fn add(rhs: PointF32): PointF32;
    fn sub(rhs: PointF32): PointF32;
    fn mul(rhs: PointF32): PointF32;
    fn mulScalar(s: f32): PointF32;
    fn div(rhs: PointF32): PointF32;
    fn divScalar(s: f32): PointF32;
    fn neg(): PointF32;
    fn eql(other: PointF32): bool;
}

export class PointF64 {
    x: f64,
    y: f64,
    fn new(x: f64, y: f64): PointF64;
    fn broadcast(xy: f64): PointF64;
    fn add(rhs: PointF64): PointF64;
    fn sub(rhs: PointF64): PointF64;
    fn mulScalar(s: f64): PointF64;
    fn toF26Dot6(): PointF26Dot6;
    fn neg(): PointF64;
    fn eql(other: PointF64): bool;
}

export class PointF26Dot6 {
    x: F26Dot6,
    y: F26Dot6,
    fn new(x: F26Dot6, y: F26Dot6): PointF26Dot6;
    fn broadcast(xy: F26Dot6): PointF26Dot6;
    fn add(rhs: PointF26Dot6): PointF26Dot6;
    fn sub(rhs: PointF26Dot6): PointF26Dot6;
    fn mul(rhs: PointF26Dot6): PointF26Dot6;
    fn neg(): PointF26Dot6;
    fn eql(other: PointF26Dot6): bool;
}

export class PointFixed {
    x: Fixed,
    y: Fixed,
    fn new(x: Fixed, y: Fixed): PointFixed;
    fn broadcast(xy: Fixed): PointFixed;
    fn add(rhs: PointFixed): PointFixed;
    fn sub(rhs: PointFixed): PointFixed;
    fn mul(rhs: PointFixed): PointFixed;
    fn neg(): PointFixed;
    fn eql(other: PointFixed): bool;
}

export class MatrixF32 {
    xx: f32,
    yx: f32,
    xy: f32,
    yy: f32,
    dx: f32,
    dy: f32,
    fn fromElements(elems: [6]f32): MatrixF32;
    fn elements(): [6]f32;
    fn transformPoint(p: PointF32): PointF32;
    fn mul(rhs: MatrixF32): MatrixF32;
    fn eql(other: MatrixF32): bool;
}

export class MatrixF64 {
    xx: f64,
    yx: f64,
    xy: f64,
    yy: f64,
    dx: f64,
    dy: f64,
    fn fromElements(elems: [6]f64): MatrixF64;
    fn elements(): [6]f64;
    fn transformPoint(p: PointF64): PointF64;
    fn mul(rhs: MatrixF64): MatrixF64;
    fn eql(other: MatrixF64): bool;
}

export class MatrixFixed {
    xx: Fixed,
    yx: Fixed,
    xy: Fixed,
    yy: Fixed,
    dx: Fixed,
    dy: Fixed,
    fn fromElements(elems: [6]Fixed): MatrixFixed;
    fn elements(): [6]Fixed;
    fn transformPoint(p: PointFixed): PointFixed;
    fn mul(rhs: MatrixFixed): MatrixFixed;
    fn eql(other: MatrixFixed): bool;
}

