// Type definitions for CP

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

export class Limits {
}

export error ReadError { OutOfBounds, MalformedData, NullOffset, InvalidFormat, InvalidVersion, TableIsMissing, InvalidCollectionIndex, InvalidSfnt, InvalidTtc, GlyphNotFound, Overflow, NestingLimitExceeded, InvalidEncoding, OutOfMemory, UnexpectedEof, InvalidPostScript, InvalidVariation, CycleDetected }

export class ReadErrorDetail {
    kind: ReadErrorKind,
    offset: usize,
    tag: Tag,
    format: u16,
    message: &[]u8,
    fn outOfBounds(offset: usize): ReadErrorDetail;
    fn tableMissing(tag: Tag): ReadErrorDetail;
    fn invalidFormat(format: u16, offset: usize): ReadErrorDetail;
    fn malformed(msg: &[]u8, offset: usize): ReadErrorDetail;
}

export enum ReadErrorKind {
    OutOfBounds,
    MalformedData,
    NullOffset,
    InvalidFormat,
    InvalidVersion,
    TableIsMissing,
    InvalidCollectionIndex,
    InvalidSfnt,
    InvalidTtc,
    GlyphNotFound,
    Overflow,
    NestingLimitExceeded,
    InvalidEncoding,
    OutOfMemory,
    UnexpectedEof,
    InvalidPostScript,
    InvalidVariation,
    CycleDetected
}

export class FontData {
    bytes: &[]u8,
    fn new(bytes: &[]u8): FontData;
    fn fromTableDataRef(td: TableDataRef): FontData;
    fn toTableDataRef(): TableDataRef;
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn cursor(): Cursor;
    fn cursorAt(offset: usize): !Cursor;
    fn splitOff(offset: usize): FontData?;
    fn splitOffChecked(offset: usize): !FontData;
    fn sliceRange(start: usize, end: usize): FontData?;
    fn sliceRangeChecked(start: usize, end: usize): !FontData;
    fn readBytes(offset: usize, count: usize): !&[]u8;
    fn readSubData(offset: usize, count: usize): !FontData;
    fn readU8(offset: usize): !u8;
    fn readI8(offset: usize): !i8;
    fn readU16(offset: usize): !u16;
    fn readI16(offset: usize): !i16;
    fn readUint24(offset: usize): !Uint24;
    fn readInt24(offset: usize): !Int24;
    fn readU32(offset: usize): !u32;
    fn readI32(offset: usize): !i32;
    fn readU64(offset: usize): !u64;
    fn readI64(offset: usize): !i64;
    fn readTag(offset: usize): !Tag;
    fn readFixed(offset: usize): !Fixed;
    fn readF2Dot14(offset: usize): !F2Dot14;
    fn readFWord(offset: usize): !FWord;
    fn readUfWord(offset: usize): !UfWord;
    fn readLongDateTime(offset: usize): !LongDateTime;
    fn readGlyphId16(offset: usize): !GlyphId16;
    fn readGlyphId24(offset: usize): !GlyphId24;
    fn readNameId(offset: usize): !NameId;
    fn readVersion16Dot16(offset: usize): !Version16Dot16;
    fn readMajorMinor(offset: usize): !MajorMinor;
    fn readOffset16(offset: usize): !Offset16;
    fn readOffset24(offset: usize): !Offset24;
    fn readOffset32(offset: usize): !Offset32;
    fn resolveOffset16(off: Offset16): !FontData;
    fn resolveNullableOffset16(off: Offset16): !FontData?;
    fn resolveOffset24(off: Offset24): !FontData;
    fn resolveNullableOffset24(off: Offset24): !FontData?;
    fn resolveOffset32(off: Offset32): !FontData;
    fn resolveNullableOffset32(off: Offset32): !FontData?;
    fn readAndResolveOffset16(fieldOffset: usize): !FontData;
    fn readAndResolveNullableOffset16(fieldOffset: usize): !FontData?;
    fn readAndResolveOffset32(fieldOffset: usize): !FontData;
    fn readAndResolveNullableOffset32(fieldOffset: usize): !FontData?;
    fn computeChecksum(): u32;
}

export class Cursor {
    data: FontData,
    pos: usize,
    fn new(data: FontData): Cursor;
    fn position(): usize;
    fn remainingBytes(): usize;
    fn isEmpty(): bool;
    fn remainingData(): FontData;
    fn advance(_: auto, n: usize): !void;
    fn skip(_: auto, n: usize): !void;
    fn seek(_: auto, offset: usize): !void;
    fn readBytes(_: auto, count: usize): !&[]u8;
    fn readSubData(_: auto, count: usize): !FontData;
    fn readU8(_: auto): !u8;
    fn readI8(_: auto): !i8;
    fn readU16(_: auto): !u16;
    fn readI16(_: auto): !i16;
    fn readUint24(_: auto): !Uint24;
    fn readInt24(_: auto): !Int24;
    fn readU32(_: auto): !u32;
    fn readI32(_: auto): !i32;
    fn readU64(_: auto): !u64;
    fn readI64(_: auto): !i64;
    fn readTag(_: auto): !Tag;
    fn readFixed(_: auto): !Fixed;
    fn readF2Dot14(_: auto): !F2Dot14;
    fn readFWord(_: auto): !FWord;
    fn readUfWord(_: auto): !UfWord;
    fn readLongDateTime(_: auto): !LongDateTime;
    fn readGlyphId16(_: auto): !GlyphId16;
    fn readGlyphId24(_: auto): !GlyphId24;
    fn readNameId(_: auto): !NameId;
    fn readVersion16Dot16(_: auto): !Version16Dot16;
    fn readMajorMinor(_: auto): !MajorMinor;
    fn readOffset16(_: auto): !Offset16;
    fn readOffset24(_: auto): !Offset24;
    fn readOffset32(_: auto): !Offset32;
    fn peekU16(): !u16;
    fn peekU32(): !u32;
    fn peekMajorMinor(): !MajorMinor;
    fn peekVersion16Dot16(): !Version16Dot16;
}

export class U16Array {
    data: FontData,
    count: usize,
    fn new(data: FontData, offset: usize, count: usize): !U16Array;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): u16?;
    fn getChecked(index: usize): !u16;
    fn binarySearch(target: u16): usize?;
}

export class I16Array {
    data: FontData,
    count: usize,
    fn new(data: FontData, offset: usize, count: usize): !I16Array;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): i16?;
}

export class U32Array {
    data: FontData,
    count: usize,
    fn new(data: FontData, offset: usize, count: usize): !U32Array;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): u32?;
    fn binarySearch(target: u32): usize?;
}

export class GlyphId16Array {
    inner: U16Array,
    fn new(data: FontData, offset: usize, count: usize): !GlyphId16Array;
    fn len(): usize;
    fn get(index: usize): GlyphId16?;
    fn binarySearch(gid: GlyphId16): usize?;
}

export class TagArray {
    data: FontData,
    count: usize,
    fn new(data: FontData, offset: usize, count: usize): !TagArray;
    fn len(): usize;
    fn get(index: usize): Tag?;
}

export class Offset16Array {
    base: FontData,
    offsets: U16Array,
    fn new(base: FontData, arrayOffset: usize, count: usize): !Offset16Array;
    fn len(): usize;
    fn isEmpty(): bool;
    fn rawOffset(index: usize): Offset16?;
    fn resolve(index: usize): !FontData;
    fn resolveNullable(index: usize): !FontData?;
}

export class Offset32Array {
    base: FontData,
    offsets: U32Array,
    fn new(base: FontData, arrayOffset: usize, count: usize): !Offset32Array;
    fn len(): usize;
    fn isEmpty(): bool;
    fn rawOffset(index: usize): Offset32?;
    fn resolve(index: usize): !FontData;
    fn resolveNullable(index: usize): !FontData?;
}

export fn checkedMulUsize(a: usize, b: usize): !usize;
export fn checkedAddUsize(a: usize, b: usize): !usize;
export fn align4(offset: usize): usize;
export class TableRecord {
    tag: Tag,
    checksum: u32,
    offset: u32,
    length: u32,
    fn read(data: FontData, byteOffset: usize): !TableRecord;
    fn endOffset(): !usize;
    fn sliceFrom(fontData: FontData): !FontData;
    fn eql(other: TableRecord): bool;
}

export class TableDirectory {
    data: FontData,
    sfntVersion: u32,
    numTables: u16,
    searchRange: u16,
    entrySelector: u16,
    rangeShift: u16,
    fn read(data: FontData): !TableDirectory;
    fn tableCount(): usize;
    fn isTrueType(): bool;
    fn isOpenTypeCff(): bool;
    fn recordAt(index: usize): TableRecord?;
    fn tableRecord(tag: Tag): TableRecord?;
    fn contains(tag: Tag): bool;
    fn iter(): TableRecordIter;
}

export class TableRecordIter {
    dir: TableDirectory,
    index: usize,
    fn next(_: auto): TableRecord?;
}

export fn isValidSfntVersion(version: u32): bool;
export class TtcHeader {
    data: FontData,
    version: MajorMinor,
    numFonts: u32,
    dsigTag: u32,
    dsigLength: u32,
    dsigOffset: u32,
    fn read(data: FontData): !TtcHeader;
    fn tableDirectoryOffset(index: u32): !u32;
    fn hasDsig(): bool;
}

export class CollectionRef {
    data: FontData,
    header: TtcHeader,
    fn new(bytes: &[]u8): !CollectionRef;
    fn len(): u32;
    fn isEmpty(): bool;
    fn get(index: u32): !FontRef;
}

export enum FileRefKind {
    Font,
    Collection
}

export class FileRef {
    kind: FileRefKind,
    data: FontData,
    fontCount: u32,
    fn new(bytes: &[]u8): !FileRef;
    fn isCollection(): bool;
    fn len(): u32;
    fn fontAt(index: u32): !FontRef;
}

export class FontRef {
    data: FontData,
    tableDirectory: TableDirectory,
    fn new(bytes: &[]u8): !FontRef;
    fn fromIndex(bytes: &[]u8, index: u32): !FontRef;
    fn rawData(): FontData;
    fn tableData(tag: Tag): FontData?;
    fn expectTableData(tag: Tag): !FontData;
    fn hasTable(tag: Tag): bool;
    fn tableCount(): usize;
    fn isVariable(): bool;
    fn hasTrueTypeOutlines(): bool;
    fn hasCffOutlines(): bool;
    fn isColorFont(): bool;
    fn head(): !Head;
    fn maxp(): !Maxp;
    fn hhea(): !Hhea;
    fn hmtx(): !Hmtx;
    fn vhea(): !Vhea;
    fn vmtx(): !Vmtx;
    fn vorg(): !Vorg;
    fn cvar(): !Cvar;
    fn name(): !Name;
    fn post(): !Post;
    fn os2(): !Os2;
    fn cmap(): !Cmap;
    fn gasp(): !Gasp;
    fn hdmx(): !Hdmx;
    fn ltsh(): !Ltsh;
    fn pclt(): !Pclt;
    fn vdmx(): !Vdmx;
    fn dsig(): !Dsig;
    fn loca(): !Loca;
    fn glyf(): !Glyf;
    fn fpgm(): !FontData;
    fn prep(): !FontData;
    fn cvt(): !FontData;
    fn fvar(): !Fvar;
    fn avar(): !Avar;
    fn stat(): !Stat;
    fn gvar(): !Gvar;
    fn hvar(): !Hvar;
    fn vvar(): !Vvar;
    fn mvar(): !Mvar;
    fn gdef(): !Gdef;
    fn gsub(): !Gsub;
    fn gpos(): !Gpos;
    fn base(): !Base;
    fn jstf(): !Jstf;
    fn math(): !MathTable;
    fn colr(): !Colr;
    fn cpal(): !Cpal;
    fn sbix(): !Sbix;
    fn cblc(): !Cblc;
    fn cbdt(): !Cbdt;
    fn eblc(): !Eblc;
    fn ebdt(): !Ebdt;
    fn svg(): !Svg;
    fn meta(): !Meta;
    fn kern(): !Kern;
    fn kerx(): !Kerx;
    fn ankr(): !Ankr;
    fn feat(): !Feat;
    fn ltag(): !Ltag;
    fn trak(): !Trak;
    fn mort(): !Mort;
    fn morx(): !Morx;
    fn ift(): !Ift;
    fn iftx(): !Ift;
    fn varc(): !Varc;
    fn cff(): !Cff;
    fn cff2(): !Cff2;
    fn glyphCount(): u16;
    fn unitsPerEm(): u16;
    fn verifyChecksums(): usize;
}

export class BitPage {
    words: [BIT_PAGE_WORDS]u64,
    cachedLen: u32,
    fn newZeroes(): BitPage;
    fn newOnes(): BitPage;
    fn recomputeLen(_: auto);
    fn len(): u32;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn clear(_: auto);
    fn insert(_: auto, val: u32): bool;
    fn remove(_: auto, val: u32): bool;
    fn contains(val: u32): bool;
    fn insertRange(_: auto, rangeStart: u32, rangeEnd: u32);
    fn removeRange(_: auto, rangeStart: u32, rangeEnd: u32);
    fn nextSetBit(minMinor: u32): u32?;
    fn first(): u32?;
    fn last(): u32?;
    fn unionWith(_: auto, other: BitPage);
    fn intersectWith(_: auto, other: BitPage);
    fn subtractWith(_: auto, other: BitPage);
    fn symmetricDifferenceWith(_: auto, other: BitPage);
    fn intersects(other: BitPage): bool;
    fn isSubsetOf(other: BitPage): bool;
    fn eql(other: BitPage): bool;
}

export class PageInfo {
    majorValue: u32,
    pageIndex: u32,
}

export class BitSet {
    pages: std.ArrayListUnmanaged(BitPage),
    pageMap: std.ArrayListUnmanaged(PageInfo),
    totalLen: u64,
    fn empty(): BitSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn len(): u64;
    fn isEmpty(): bool;
    fn pageCount(): usize;
    fn clone(allocator: std.mem.Allocator): !BitSet;
    fn findPageMapIndex(major: u32): usize?;
    fn lowerBoundPageMap(major: u32): usize;
    fn ensurePage(_: auto, allocator: std.mem.Allocator, major: u32): !usize;
    fn insert(_: auto, allocator: std.mem.Allocator, val: u32): !bool;
    fn remove(_: auto, val: u32): bool;
    fn contains(val: u32): bool;
    fn insertRange(_: auto, allocator: std.mem.Allocator, rangeStart: u32, rangeEnd: u32): !void;
    fn removeRange(_: auto, rangeStart: u32, rangeEnd: u32);
    fn first(): u32?;
    fn last(): u32?;
    fn nextAfter(val: u32): u32?;
    fn nextFrom(val: u32): u32?;
    fn unionWith(_: auto, allocator: std.mem.Allocator, other: BitSet): !void;
    fn intersectWith(_: auto, other: BitSet);
    fn subtractWith(_: auto, other: BitSet);
    fn symmetricDifferenceWith(_: auto, allocator: std.mem.Allocator, other: BitSet): !void;
    fn intersects(other: BitSet): bool;
    fn isSubsetOf(other: BitSet): bool;
    fn iter(): BitSetIter;
    fn toSlice(allocator: std.mem.Allocator): ![]u32;
}

export class BitSetIter {
    set: BitSet,
    nextCandidate: u32,
    done: bool,
    fn next(_: auto): u32?;
}

export class IntSet {
    bits: BitSet,
    inverted: bool,
    fn empty(): IntSet;
    fn all(): IntSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn invert(_: auto);
    fn isInverted(): bool;
    fn len(): u64?;
    fn isEmpty(): bool;
    fn clone(allocator: std.mem.Allocator): !IntSet;
    fn insert(_: auto, allocator: std.mem.Allocator, val: u32): !bool;
    fn remove(_: auto, allocator: std.mem.Allocator, val: u32): !bool;
    fn contains(val: u32): bool;
    fn insertRange(_: auto, allocator: std.mem.Allocator, rangeStart: u32, rangeEnd: u32): !void;
    fn removeRange(_: auto, allocator: std.mem.Allocator, rangeStart: u32, rangeEnd: u32): !void;
    fn extendSlice(_: auto, allocator: std.mem.Allocator, vals: &[]u32): !void;
    fn unionWith(_: auto, allocator: std.mem.Allocator, other: IntSet): !void;
    fn intersectWith(_: auto, allocator: std.mem.Allocator, other: IntSet): !void;
    fn first(): u32?;
    fn last(): u32?;
    fn iter(): BitSetIter;
    fn toRanges(allocator: std.mem.Allocator): ![]U32Range;
}

export enum BranchFactor {
    Two,
    Four,
    Eight,
    ThirtyTwo
}

export class InputBitStream {
    bytes: &[]u8,
    bytePos: usize,
    bitOffset: u3,
    branchFactor: BranchFactor,
    fn new(bytes: &[]u8, branchFactor: BranchFactor): InputBitStream;
    fn remainingBits(): usize;
    fn isEmpty(): bool;
    fn readBits(_: auto, count: u32): u32?;
    fn nextNode(_: auto): u32?;
    fn readAlignedByte(_: auto): u8?;
}

export class OutputBitStream {
    bytes: std.ArrayListUnmanaged(u8),
    currentByte: u8,
    bitOffset: u3,
    hasPendingByte: bool,
    branchFactor: BranchFactor,
    fn new(branchFactor: BranchFactor): OutputBitStream;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn writeBits(_: auto, allocator: std.mem.Allocator, value: u32, count: u32): !void;
    fn writeNode(_: auto, allocator: std.mem.Allocator, node: u32): !void;
    fn finish(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export class SparseBitSet {
    fn decode(allocator: std.mem.Allocator, data: &[]u8): !IntSet;
}

export class U32Range {
    start: u32,
    end: u32,
    fn single(val: u32): U32Range;
    fn new(start: u32, end: u32): U32Range;
    fn contains(val: u32): bool;
    fn len(): u64;
    fn overlapsOrAdjacent(other: U32Range): bool;
    fn eql(other: U32Range): bool;
}

export class RangeSet {
    ranges: std.ArrayListUnmanaged(U32Range),
    fn empty(): RangeSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn isEmpty(): bool;
    fn rangeCount(): usize;
    fn totalCount(): u64;
    fn contains(val: u32): bool;
    fn insert(_: auto, allocator: std.mem.Allocator, val: u32): !void;
    fn insertRange(_: auto, allocator: std.mem.Allocator, start: u32, end: u32): !void;
    fn asSlice(): &[]U32Range;
}

export enum IndexToLocFormat {
    Short,
    Long
}

export fn indexToLocFormatFromI16(raw: i16): !IndexToLocFormat;
export fn indexToLocFormatToI16(fmt: IndexToLocFormat): i16;
export class MacStyle {
    bits: u16,
    fn fromBits(bits: u16): MacStyle;
    fn fromBitsTruncate(bits: u16): MacStyle;
    fn toBits(): u16;
    fn isEmpty(): bool;
    fn contains(other: MacStyle): bool;
    fn intersects(other: MacStyle): bool;
    fn unionWith(other: MacStyle): MacStyle;
    fn intersection(other: MacStyle): MacStyle;
    fn difference(other: MacStyle): MacStyle;
    fn isBold(): bool;
    fn isItalic(): bool;
    fn isUnderline(): bool;
    fn isOutline(): bool;
    fn isShadow(): bool;
    fn isCondensed(): bool;
    fn isExtended(): bool;
    fn eql(other: MacStyle): bool;
}

export class HeadFlags {
    bits: u16,
    fn fromBits(bits: u16): HeadFlags;
    fn toBits(): u16;
    fn isEmpty(): bool;
    fn contains(other: HeadFlags): bool;
    fn intersects(other: HeadFlags): bool;
    fn unionWith(other: HeadFlags): HeadFlags;
    fn hasBaselineAtY0(): bool;
    fn hasLsbAtX0(): bool;
    fn instructionsDependOnPointSize(): bool;
    fn forcePpemToInteger(): bool;
    fn instructionsMayAlterAdvance(): bool;
    fn isOptimizedForClearType(): bool;
    fn isLastResortFont(): bool;
    fn eql(other: HeadFlags): bool;
}

export class Head {
    data: FontData,
    fn read(data: FontData): !Head;
    fn readStrict(data: FontData): !Head;
    fn offsetData(): FontData;
    fn version(): MajorMinor;
    fn fontRevision(): Fixed;
    fn checksumAdjustment(): u32;
    fn magicNumber(): u32;
    fn hasValidMagicNumber(): bool;
    fn flagsRaw(): u16;
    fn flags(): HeadFlags;
    fn unitsPerEm(): u16;
    fn created(): LongDateTime;
    fn modified(): LongDateTime;
    fn xMin(): i16;
    fn yMin(): i16;
    fn xMax(): i16;
    fn yMax(): i16;
    fn bboxWidth(): i32;
    fn bboxHeight(): i32;
    fn macStyle(): MacStyle;
    fn lowestRecPpem(): u16;
    fn fontDirectionHint(): i16;
    fn indexToLocFormatRaw(): i16;
    fn indexToLocFormat(): !IndexToLocFormat;
    fn usesLongLocaOffsets(): bool;
    fn glyphDataFormat(): i16;
}

export class Maxp05 {
    data: FontData,
    fn read(data: FontData): !Maxp05;
    fn version(): Version16Dot16;
    fn numGlyphs(): u16;
}

export class Maxp10 {
    data: FontData,
    fn read(data: FontData): !Maxp10;
    fn version(): Version16Dot16;
    fn numGlyphs(): u16;
    fn maxPoints(): u16;
    fn maxContours(): u16;
    fn maxCompositePoints(): u16;
    fn maxCompositeContours(): u16;
    fn maxZones(): u16;
    fn maxTwilightPoints(): u16;
    fn maxStorage(): u16;
    fn maxFunctionDefs(): u16;
    fn maxInstructionDefs(): u16;
    fn maxStackElements(): u16;
    fn maxSizeOfInstructions(): u16;
    fn maxComponentElements(): u16;
    fn maxComponentDepth(): u16;
    fn totalMaxPoints(): u16;
    fn totalMaxContours(): u16;
}

export class Maxp {
    data: FontData,
    ver: Version16Dot16,
    fn read(data: FontData): !Maxp;
    fn offsetData(): FontData;
    fn version(): Version16Dot16;
    fn isVersion05(): bool;
    fn isVersion10(): bool;
    fn asV05(): Maxp05?;
    fn asV10(): Maxp10?;
    fn numGlyphs(): u16;
    fn maxPoints(): u16?;
    fn maxContours(): u16?;
    fn maxCompositePoints(): u16?;
    fn maxCompositeContours(): u16?;
    fn maxZones(): u16?;
    fn maxTwilightPoints(): u16?;
    fn maxStorage(): u16?;
    fn maxFunctionDefs(): u16?;
    fn maxInstructionDefs(): u16?;
    fn maxStackElements(): u16?;
    fn maxSizeOfInstructions(): u16?;
    fn maxComponentElements(): u16?;
    fn maxComponentDepth(): u16?;
}

export class GaspRangeBehavior {
    bits: u16,
    fn fromBits(bits: u16): GaspRangeBehavior;
    fn toBits(): u16;
    fn contains(other: GaspRangeBehavior): bool;
    fn gridfit(): bool;
    fn doGray(): bool;
    fn symmetricGridfit(): bool;
    fn symmetricSmoothing(): bool;
    fn eql(other: GaspRangeBehavior): bool;
}

export class GaspRange {
    rangeMaxPpem: u16,
    rangeGaspBehavior: GaspRangeBehavior,
    fn isSentinel(): bool;
}

export class Gasp {
    data: FontData,
    ver: u16,
    count: u16,
    fn read(data: FontData): !Gasp;
    fn version(): u16;
    fn numRanges(): u16;
    fn range(index: usize): GaspRange?;
    fn behaviorForPpem(ppem: u16): GaspRangeBehavior?;
    fn iter(): GaspRangeIter;
}

export class GaspRangeIter {
    gasp: Gasp,
    index: usize,
    fn next(_: auto): GaspRange?;
}

export class HdmxDeviceRecord {
    pixelSize: u8,
    maxWidth: u8,
    widths: &[]u8,
    fn widthForGlyph(gid: GlyphId): u8?;
    fn widthForGlyph16(gid: GlyphId16): u8?;
}

export class Hdmx {
    data: FontData,
    ver: u16,
    numRecs: u16,
    sizeDeviceRec: u32,
    numGlyphs: u16,
    fn read(data: FontData, numGlyphs: u16): !Hdmx;
    fn version(): u16;
    fn numRecords(): u16;
    fn sizeDeviceRecord(): u32;
    fn record(index: usize): HdmxDeviceRecord?;
    fn recordForSize(ppem: u8): HdmxDeviceRecord?;
    fn widthFor(ppem: u8, gid: GlyphId): u8?;
    fn iter(): HdmxRecordIter;
}

export class HdmxRecordIter {
    hdmx: Hdmx,
    index: usize,
    fn next(_: auto): HdmxDeviceRecord?;
}

export class Ltsh {
    data: FontData,
    ver: u16,
    count: u16,
    fn read(data: FontData): !Ltsh;
    fn version(): u16;
    fn numGlyphs(): u16;
    fn yPels(): &[]u8;
    fn thresholdForGlyph(gid: GlyphId): u8?;
    fn isLinearAt(gid: GlyphId, ppem: u16): bool;
}

export class Pclt {
    data: FontData,
    fn read(data: FontData): !Pclt;
    fn version(): MajorMinor;
    fn fontNumber(): u32;
    fn pitch(): u16;
    fn xHeight(): u16;
    fn style(): u16;
    fn posture(): u8;
    fn appearanceWidth(): u8;
    fn structure(): u8;
    fn typeFamily(): u16;
    fn vendorCode(): u8;
    fn familyCode(): u16;
    fn capHeight(): u16;
    fn symbolSet(): u16;
    fn typeface(): &[]u8;
    fn characterComplement(): &[]u8;
    fn fileName(): &[]u8;
    fn strokeWeight(): i8;
    fn widthType(): i8;
    fn serifStyle(): u8;
    fn reserved(): u8;
}

export class VdmxRatio {
    bCharSet: u8,
    xRatio: u8,
    yStartRatio: u8,
    yEndRatio: u8,
    fn matchesAllRatios(): bool;
    fn matchesAspect(xRes: u32, yRes: u32): bool;
}

export class VdmxVTable {
    yPelHeight: u16,
    yMax: i16,
    yMin: i16,
    fn pixelHeight(): i32;
}

export class VdmxGroup {
    data: FontData,
    recs: u16,
    startSize: u8,
    endSize: u8,
    fn read(data: FontData): !VdmxGroup;
    fn numEntries(): u16;
    fn entry(index: usize): VdmxVTable?;
    fn findByHeight(yPelHeight: u16): VdmxVTable?;
    fn iter(): VdmxVTableIter;
}

export class VdmxVTableIter {
    group: VdmxGroup,
    index: usize,
    fn next(_: auto): VdmxVTable?;
}

export class Vdmx {
    data: FontData,
    ver: u16,
    numRecs: u16,
    numRatios: u16,
    fn read(data: FontData): !Vdmx;
    fn version(): u16;
    fn numGroups(): u16;
    fn ratioCount(): u16;
    fn ratio(index: usize): VdmxRatio?;
    fn groupOffset(index: usize): Offset16?;
    fn groupForRatio(index: usize): !VdmxGroup;
    fn groupForAspect(xRes: u32, yRes: u32): !VdmxGroup?;
}

export class DsigSignatureRecord {
    format: u32,
    length: u32,
    signatureBlockOffset: Offset32,
    fn signatureBlock(tableData: FontData): !DsigSignatureBlock;
}

export class DsigSignatureBlock {
    data: FontData,
    reserved1: u16,
    reserved2: u16,
    signatureLength: u32,
    fn read(data: FontData): !DsigSignatureBlock;
    fn signatureBytes(): &[]u8;
}

export class DsigPermissionFlags {
    bits: u16,
    fn fromBits(bits: u16): DsigPermissionFlags;
    fn cannotBeResigned(): bool;
}

export class Dsig {
    data: FontData,
    ver: u32,
    numSigs: u16,
    rawFlags: u16,
    fn read(data: FontData): !Dsig;
    fn offsetData(): FontData;
    fn version(): u32;
    fn numSignatures(): u16;
    fn flagsRaw(): u16;
    fn flags(): DsigPermissionFlags;
    fn isEmpty(): bool;
    fn signatureRecord(index: usize): DsigSignatureRecord?;
    fn signatureBlock(index: usize): !DsigSignatureBlock;
    fn iter(): DsigRecordIter;
}

export class DsigRecordIter {
    dsig: Dsig,
    index: usize,
    fn next(_: auto): DsigSignatureRecord?;
}

export class LongMetric {
    advance: u16,
    sideBearing: i16,
    fn new(adv: u16, sb: i16): LongMetric;
    fn readAt(data: FontData, offset: usize): !LongMetric;
    fn eql(other: LongMetric): bool;
}

export class LongMetricArray {
    data: FontData,
    count: usize,
    fn new(data: FontData, offset: usize, count: usize): !LongMetricArray;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): LongMetric?;
    fn last(): LongMetric?;
    fn iter(): LongMetricIter;
}

export class LongMetricIter {
    arr: LongMetricArray,
    index: usize,
    fn next(_: auto): LongMetric?;
}

export class Hhea {
    data: FontData,
    fn read(data: FontData): !Hhea;
    fn offsetData(): FontData;
    fn version(): MajorMinor;
    fn ascender(): FWord;
    fn descender(): FWord;
    fn lineGap(): FWord;
    fn advanceWidthMax(): UfWord;
    fn minLeftSideBearing(): FWord;
    fn minRightSideBearing(): FWord;
    fn xMaxExtent(): FWord;
    fn caretSlopeRise(): i16;
    fn caretSlopeRun(): i16;
    fn caretOffset(): i16;
    fn metricDataFormat(): i16;
    fn numberOfHMetrics(): u16;
    fn lineHeight(): i32;
    fn isUprightCaret(): bool;
}

export class Hmtx {
    data: FontData,
    metrics: LongMetricArray,
    lsbs: I16Array,
    fn read(data: FontData, numberOfHMetrics: u16): !Hmtx;
    fn offsetData(): FontData;
    fn hMetrics(): LongMetricArray;
    fn leftSideBearings(): I16Array;
    fn glyphCount(): usize;
    fn advance(gid: GlyphId): u16?;
    fn advance16(gid: GlyphId16): u16?;
    fn sideBearing(gid: GlyphId): i16?;
    fn sideBearing16(gid: GlyphId16): i16?;
    fn metric(gid: GlyphId): LongMetric?;
    fn iter(): HmtxIter;
}

export class HmtxIter {
    hmtx: Hmtx,
    index: usize,
    total: usize,
    fn next(_: auto): LongMetric?;
}

export class Vhea {
    data: FontData,
    fn read(data: FontData): !Vhea;
    fn offsetData(): FontData;
    fn version(): Version16Dot16;
    fn ascender(): FWord;
    fn descender(): FWord;
    fn lineGap(): FWord;
    fn advanceHeightMax(): UfWord;
    fn minTopSideBearing(): FWord;
    fn minBottomSideBearing(): FWord;
    fn yMaxExtent(): FWord;
    fn caretSlopeRise(): i16;
    fn caretSlopeRun(): i16;
    fn caretOffset(): i16;
    fn metricDataFormat(): i16;
    fn numberOfLongVerMetrics(): u16;
}

export class Vmtx {
    data: FontData,
    metrics: LongMetricArray,
    tsbs: I16Array,
    fn read(data: FontData, numberOfLongVerMetrics: u16): !Vmtx;
    fn offsetData(): FontData;
    fn vMetrics(): LongMetricArray;
    fn topSideBearings(): I16Array;
    fn glyphCount(): usize;
    fn advance(gid: GlyphId): u16?;
    fn advance16(gid: GlyphId16): u16?;
    fn sideBearing(gid: GlyphId): i16?;
    fn sideBearing16(gid: GlyphId16): i16?;
    fn metric(gid: GlyphId): LongMetric?;
    fn iter(): VmtxIter;
}

export class VmtxIter {
    vmtx: Vmtx,
    index: usize,
    total: usize,
    fn next(_: auto): LongMetric?;
}

export class VertOriginYMetrics {
    glyphIndex: GlyphId16,
    vertOriginY: i16,
    fn eql(other: VertOriginYMetrics): bool;
}

export class Vorg {
    data: FontData,
    ver: MajorMinor,
    defaultY: i16,
    numEntries: u16,
    fn read(data: FontData): !Vorg;
    fn offsetData(): FontData;
    fn version(): MajorMinor;
    fn defaultVertOriginY(): i16;
    fn numVertOriginYMetrics(): u16;
    fn metricAt(index: usize): VertOriginYMetrics?;
    fn verticalOriginY(gid: GlyphId): i16;
    fn verticalOriginY16(gid: GlyphId16): i16;
    fn iter(): VorgIter;
}

export class VorgIter {
    vorg: Vorg,
    index: usize,
    fn next(_: auto): VertOriginYMetrics?;
}

export class CvarTupleVariationCount {
    raw: u16,
    fn fromBits(raw: u16): CvarTupleVariationCount;
    fn toBits(): u16;
    fn sharedPointNumbers(): bool;
    fn count(): u16;
}

export class CvarTupleIndex {
    raw: u16,
    fn fromBits(raw: u16): CvarTupleIndex;
    fn hasEmbeddedPeakTuple(): bool;
    fn hasIntermediateRegion(): bool;
    fn hasPrivatePointNumbers(): bool;
    fn sharedTupleIndex(): u16;
}

export class CvarTupleVariationHeader {
    variationDataSize: u16,
    tupleIndex: CvarTupleIndex,
    peakTupleData: FontData,
    intermediateStartData: FontData,
    intermediateEndData: FontData,
    serializedData: FontData,
    axisCount: u16,
    fn peakCoord(axisIndex: usize): F2Dot14?;
    fn intermediateStartCoord(axisIndex: usize): F2Dot14?;
    fn intermediateEndCoord(axisIndex: usize): F2Dot14?;
    fn computeScalar(coords: &[]F2Dot14): Fixed;
}

export class CvtDelta {
    position: u16,
    value: i32,
    fn applyScalar(scalar: Fixed): Fixed;
}

export class SplitPointNumbers {
    pointData: FontData,
    remainder: FontData,
    pointCount: u16,
}

export class CvarPackedPointNumbers {
    data: FontData,
    totalCount: u16,
    fn splitOffFront(buf: FontData): !SplitPointNumbers;
    fn isAllPoints(): bool;
    fn iter(): CvarPointNumberIter;
}

export class CvarPointNumberIter {
    data: FontData,
    pos: usize,
    remainingTotal: u16,
    runRemaining: u8,
    isU16: bool,
    prevPoint: u16,
    fn next(_: auto): u16?;
}

export class CvarPackedDeltaIter {
    data: FontData,
    pos: usize,
    runRemaining: u8,
    runKind: u8,
    fn new(data: FontData): CvarPackedDeltaIter;
    fn next(_: auto): i32?;
}

export class CvarVariationData {
    tupleCount: CvarTupleVariationCount,
    axisCount: u16,
    hasSharedPoints: bool,
    sharedPointNumbers: CvarPackedPointNumbers,
    headerData: FontData,
    serializedData: FontData,
    fn len(): usize;
    fn isEmpty(): bool;
    fn tupleHeaders(): CvarTupleHeaderIter;
    fn accumulateDeltas(coords: &[]F2Dot14, outDeltas: &mut []i32);
}

export class CvarTupleHeaderIter {
    headerData: FontData,
    serializedData: FontData,
    headerPos: usize,
    dataPos: usize,
    remaining: u16,
    axisCount: u16,
    fn next(_: auto): CvarTupleVariationHeader?;
}

export class Cvar {
    data: FontData,
    ver: MajorMinor,
    rawTupleCount: CvarTupleVariationCount,
    rawDataOffset: Offset16,
    fn read(data: FontData): !Cvar;
    fn offsetData(): FontData;
    fn version(): MajorMinor;
    fn tupleVariationCount(): CvarTupleVariationCount;
    fn dataOffset(): Offset16;
    fn rawTupleHeaderData(): FontData;
    fn rawSerializedData(): !FontData;
    fn variationData(axisCount: u16): !CvarVariationData;
    fn computeDeltas(axisCount: u16, coords: &[]F2Dot14, outDeltas: &mut []i32): !void;
}

export enum PlatformId {
    Unicode,
    Macintosh,
    Iso,
    Windows,
    Custom,
    Unknown
}

export fn platformIdFromU16(raw: u16): PlatformId;
export fn platformIdToU16(pid: PlatformId): u16;
export enum NameEncoding {
    Utf16Be,
    MacRoman,
    Unknown
}

export fn nameEncodingFromIds(platformId: u16, encodingId: u16): NameEncoding;
export class MacRomanEncodeEntry {
    unicode: u16,
    macByte: u8,
}

export class MacRomanDecoder {
    data: &[]u8,
    pos: usize,
    fn new(bytes: &[]u8): MacRomanDecoder;
    fn decodeByte(raw: u8): u32;
    fn encodeCodepoint(cp: u32): u8?;
    fn next(_: auto): u32?;
}

export class Utf16BeIter {
    data: &[]u8,
    pos: usize,
    fn new(bytes: &[]u8): Utf16BeIter;
    fn bumpU16(_: auto): u16?;
    fn next(_: auto): u32?;
}

export class NameString {
    bytes: &[]u8,
    encoding: NameEncoding,
    fn new(bytes: &[]u8, encoding: NameEncoding): NameString;
    fn rawBytes(): &[]u8;
    fn isSupportedEncoding(): bool;
    fn chars(): NameCharIter;
    fn charCount(): usize;
    fn eqlAscii(expected: &[]u8): bool;
    fn toUtf8(allocator: std.mem.Allocator): ![]u8;
}

export class NameCharIter {
    utf16: Utf16BeIter,
    mac: MacRomanDecoder,
    encoding: NameEncoding,
    fn next(_: auto): u32?;
}

export class NameRecord {
    platformIdRaw: u16,
    encodingId: u16,
    languageId: u16,
    nameId: NameId,
    length: u16,
    stringOffset: Offset16,
    fn platformId(): PlatformId;
    fn encoding(): NameEncoding;
    fn isUnicode(): bool;
    fn usesLangTag(): bool;
    fn langTagIndex(): usize?;
    fn string(strData: FontData): !NameString;
}

export class LangTagRecord {
    length: u16,
    langTagOffset: Offset16,
    fn langTag(strData: FontData): !NameString;
}

export class Name {
    data: FontData,
    ver: u16,
    recCount: u16,
    strOffset: u16,
    tagCount: u16,
    tagArrayOffset: usize,
    fn read(data: FontData): !Name;
    fn offsetData(): FontData;
    fn format(): u16;
    fn count(): u16;
    fn storageOffset(): u16;
    fn stringData(): FontData;
    fn nameRecord(index: usize): NameRecord?;
    fn langTagCount(): u16;
    fn langTagRecord(index: usize): LangTagRecord?;
    fn findBestRecord(targetId: NameId): NameRecord?;
    fn getString(targetId: NameId): NameString?;
    fn iter(): NameRecordIter;
}

export class NameRecordIter {
    table: Name,
    index: usize,
    fn next(_: auto): NameRecord?;
}

export enum PostVersion {
    Version10,
    Version20,
    Version25,
    Version30,
    Version40,
    Unknown
}

export fn postVersionFromFixed(ver: Version16Dot16): PostVersion;
export class PostStringIter {
    data: &[]u8,
    pos: usize,
    fn new(bytes: &[]u8): PostStringIter;
    fn next(_: auto): (&[]u8)?;
    fn getAt(bytes: &[]u8, targetIndex: usize): (&[]u8)?;
}

export class PostGlyphNameEntry {
    glyphId: GlyphId,
    name: &[]u8,
}

export class Post {
    data: FontData,
    rawVer: Version16Dot16,
    fn read(data: FontData): !Post;
    fn offsetData(): FontData;
    fn version(): Version16Dot16;
    fn postVersion(): PostVersion;
    fn italicAngle(): Fixed;
    fn underlinePosition(): FWord;
    fn underlineThickness(): FWord;
    fn isFixedPitch(): u32;
    fn isMonospace(): bool;
    fn minMemType42(): u32;
    fn maxMemType42(): u32;
    fn minMemType1(): u32;
    fn maxMemType1(): u32;
    fn numGlyphs(): u16?;
    fn glyphNameIndex(): U16Array?;
    fn stringDataBytes(): (&[]u8)?;
    fn stringIter(): PostStringIter;
    fn numNames(): usize;
    fn glyphName(gid: GlyphId): (&[]u8)?;
    fn glyphName16(gid: GlyphId16): (&[]u8)?;
    fn glyphNames(): PostGlyphNamesIter;
}

export class PostGlyphNamesIter {
    post: Post,
    numNames: usize,
    curIdx: usize,
    mode: u8,
    checkpointStride: usize,
    checkpoints: [POST_NUM_CHECKPOINTS]u32,
    hasLastActual: bool,
    lastActualIdx: usize,
    lastOffset: usize,
    stringsEnd: usize,
    fn next(_: auto): PostGlyphNameEntry?;
    fn resolveV2(_: auto, glyphIdx: usize): (&[]u8)?;
}

export class SelectionFlags {
    bits: u16,
    fn fromBits(bits: u16): SelectionFlags;
    fn fromBitsTruncate(bits: u16): SelectionFlags;
    fn toBits(): u16;
    fn isEmpty(): bool;
    fn contains(other: SelectionFlags): bool;
    fn intersects(other: SelectionFlags): bool;
    fn unionWith(other: SelectionFlags): SelectionFlags;
    fn intersection(other: SelectionFlags): SelectionFlags;
    fn difference(other: SelectionFlags): SelectionFlags;
    fn isItalic(): bool;
    fn isUnderscore(): bool;
    fn isNegative(): bool;
    fn isOutlined(): bool;
    fn isStrikeout(): bool;
    fn isBold(): bool;
    fn isRegular(): bool;
    fn useTypoMetrics(): bool;
    fn isWws(): bool;
    fn isOblique(): bool;
    fn eql(other: SelectionFlags): bool;
}

export class FsType {
    bits: u16,
    fn fromBits(bits: u16): FsType;
    fn toBits(): u16;
    fn usagePermissions(): u16;
    fn isInstallable(): bool;
    fn isRestrictedLicense(): bool;
    fn isPreviewAndPrint(): bool;
    fn isEditable(): bool;
    fn noSubsetting(): bool;
    fn bitmapEmbeddingOnly(): bool;
    fn eql(other: FsType): bool;
}

export class Panose {
    bytes: [10]u8,
    fn fromBytes(raw: [10]u8): Panose;
    fn fromSlice(slice: &[]u8): !Panose;
    fn asBytes(): [10]u8;
    fn familyType(): u8;
    fn serifStyle(): u8;
    fn weight(): u8;
    fn proportion(): u8;
    fn contrast(): u8;
    fn strokeVariation(): u8;
    fn armStyle(): u8;
    fn letterform(): u8;
    fn midline(): u8;
    fn xHeight(): u8;
    fn isMonospace(): bool;
    fn eql(other: Panose): bool;
}

export class Os2UnicodeRangeEntry {
    start: u32,
    end: u32,
    bit: u8,
}

export class UnicodeRange {
    range1: u32,
    range2: u32,
    range3: u32,
    range4: u32,
    fn new(r1: u32, r2: u32, r3: u32, r4: u32): UnicodeRange;
    fn isBitSet(bit: u8): bool;
    fn bitForCodepoint(codepoint: u32): u8?;
    fn containsCodepoint(codepoint: u32): bool;
    fn isEmpty(): bool;
    fn eql(other: UnicodeRange): bool;
}

export class CodePageRange {
    range1: u32,
    range2: u32,
    fn new(r1: u32, r2: u32): CodePageRange;
    fn isBitSet(bit: u8): bool;
    fn isEmpty(): bool;
    fn eql(other: CodePageRange): bool;
}

export class Os2 {
    data: FontData,
    ver: u16,
    fn read(data: FontData): !Os2;
    fn offsetData(): FontData;
    fn version(): u16;
    fn xAvgCharWidth(): i16;
    fn usWeightClass(): u16;
    fn usWidthClass(): u16;
    fn fsTypeRaw(): u16;
    fn fsType(): FsType;
    fn ySubscriptXSize(): i16;
    fn ySubscriptYSize(): i16;
    fn ySubscriptXOffset(): i16;
    fn ySubscriptYOffset(): i16;
    fn ySuperscriptXSize(): i16;
    fn ySuperscriptYSize(): i16;
    fn ySuperscriptXOffset(): i16;
    fn ySuperscriptYOffset(): i16;
    fn yStrikeoutSize(): i16;
    fn yStrikeoutPosition(): i16;
    fn sFamilyClass(): i16;
    fn familyClassId(): u8;
    fn familySubclassId(): u8;
    fn panose(): Panose;
    fn ulUnicodeRange1(): u32;
    fn ulUnicodeRange2(): u32;
    fn ulUnicodeRange3(): u32;
    fn ulUnicodeRange4(): u32;
    fn unicodeRange(): UnicodeRange;
    fn achVendId(): Tag;
    fn fsSelection(): SelectionFlags;
    fn usFirstCharIndex(): u16;
    fn usLastCharIndex(): u16;
    fn sTypoAscender(): i16;
    fn sTypoDescender(): i16;
    fn sTypoLineGap(): i16;
    fn typoLineHeight(): i32;
    fn usWinAscent(): u16;
    fn usWinDescent(): u16;
    fn ulCodePageRange1(): u32?;
    fn ulCodePageRange2(): u32?;
    fn codePageRange(): CodePageRange?;
    fn sxHeight(): i16?;
    fn sCapHeight(): i16?;
    fn usDefaultChar(): u16?;
    fn usBreakChar(): u16?;
    fn usMaxContext(): u16?;
    fn usLowerOpticalPointSize(): u16?;
    fn usUpperOpticalPointSize(): u16?;
    fn lowerOpticalPointSizePt(): f32?;
    fn upperOpticalPointSizePt(): f32?;
    fn weightClassName(): &[]u8;
    fn widthClassName(): &[]u8;
}

export class CmapMapping {
    codepoint: u32,
    glyphId: GlyphId,
    fn eql(other: CmapMapping): bool;
}

export class CmapIterLimits {
    maxChar: u32,
    glyphCount: u32,
    fn defaultLimits(): CmapIterLimits;
    fn unbounded(): CmapIterLimits;
    fn forGlyphCount(numGlyphs: u32): CmapIterLimits;
}

export enum MapVariantKind {
    UseDefault,
    Variant
}

export class MapVariant {
    kind: MapVariantKind,
    glyphId: GlyphId,
    fn useDefault(): MapVariant;
    fn variant(gid: GlyphId): MapVariant;
    fn isUseDefault(): bool;
    fn isVariant(): bool;
    fn variantGlyph(): GlyphId?;
    fn eql(other: MapVariant): bool;
}

export class SequentialMapGroup {
    startCharCode: u32,
    endCharCode: u32,
    startGlyphId: u32,
    fn readAt(data: FontData, offset: usize): !SequentialMapGroup;
    fn mapCodepoint(cp: u32): GlyphId?;
}

export class ConstantMapGroup {
    startCharCode: u32,
    endCharCode: u32,
    glyphId: u32,
    fn readAt(data: FontData, offset: usize): !ConstantMapGroup;
    fn mapCodepoint(cp: u32): GlyphId?;
}

export class Cmap0 {
    data: FontData,
    fn read(data: FontData): !Cmap0;
    fn format(): u16;
    fn length(): u16;
    fn language(): u16;
    fn glyphIdArray(): &[]u8;
    fn mapCodepoint(codepoint: u32): GlyphId?;
    fn iter(): Cmap0Iter;
}

export class Cmap0Iter {
    glyphIds: &[]u8,
    pos: u32,
    fn next(_: auto): CmapMapping?;
}

export class Cmap2SubHeader {
    firstCode: u16,
    entryCount: u16,
    idDelta: i16,
    idRangeOffset: u16,
}

export class Cmap2 {
    data: FontData,
    fn read(data: FontData): !Cmap2;
    fn format(): u16;
    fn length(): u16;
    fn language(): u16;
    fn subHeaderKey(highByte: u8): u16;
    fn subHeaderByKey(keyOffset: u16): Cmap2SubHeader?;
    fn mapCodepoint(codepoint: u32): GlyphId?;
}

export class Cmap4 {
    data: FontData,
    segCount: usize,
    endCodeOffset: usize,
    startCodeOffset: usize,
    idDeltaOffset: usize,
    idRangeOffsetOffset: usize,
    glyphIdArrayOffset: usize,
    glyphIdArrayLen: usize,
    fn read(data: FontData): !Cmap4;
    fn format(): u16;
    fn length(): u16;
    fn language(): u16;
    fn segCountX2(): u16;
    fn searchRange(): u16;
    fn entrySelector(): u16;
    fn rangeShift(): u16;
    fn endCode(segIndex: usize): u16?;
    fn startCode(segIndex: usize): u16?;
    fn idDelta(segIndex: usize): i16?;
    fn idRangeOffset(segIndex: usize): u16?;
    fn glyphIdArrayEntry(index: usize): u16?;
    fn mapInSegment(segIndex: usize, codepoint16: u16): GlyphId?;
    fn mapCodepoint(codepoint: u32): GlyphId?;
    fn iter(): Cmap4Iter;
}

export class Cmap4Iter {
    cmap: Cmap4,
    segIndex: usize,
    curCode: u32,
    curEnd: u32,
    done: bool,
    fn loadSegment(_: auto, idx: usize);
    fn next(_: auto): CmapMapping?;
}

export class Cmap6 {
    data: FontData,
    firstCodeVal: u16,
    entryCountVal: u16,
    fn read(data: FontData): !Cmap6;
    fn format(): u16;
    fn length(): u16;
    fn language(): u16;
    fn firstCode(): u16;
    fn entryCount(): u16;
    fn glyphIdArray(): U16Array;
    fn mapCodepoint(codepoint: u32): GlyphId?;
    fn iter(): Cmap6Iter;
}

export class Cmap6Iter {
    cmap: Cmap6,
    index: usize,
    fn next(_: auto): CmapMapping?;
}

export class Cmap8 {
    data: FontData,
    groupCount: u32,
    fn read(data: FontData): !Cmap8;
    fn format(): u16;
    fn length(): u32;
    fn language(): u32;
    fn is32(): &[]u8;
    fn numGroups(): u32;
    fn group(index: usize): SequentialMapGroup?;
    fn mapCodepoint(codepoint: u32): GlyphId?;
}

export class Cmap10 {
    data: FontData,
    startChar: u32,
    charCount: u32,
    fn read(data: FontData): !Cmap10;
    fn format(): u16;
    fn length(): u32;
    fn language(): u32;
    fn startCharCode(): u32;
    fn numChars(): u32;
    fn glyphIdArray(): U16Array;
    fn mapCodepoint(codepoint: u32): GlyphId?;
    fn iter(): Cmap10Iter;
}

export class Cmap10Iter {
    cmap: Cmap10,
    index: usize,
    fn next(_: auto): CmapMapping?;
}

export class Cmap12 {
    data: FontData,
    groupCount: u32,
    fn read(data: FontData): !Cmap12;
    fn format(): u16;
    fn length(): u32;
    fn language(): u32;
    fn numGroups(): u32;
    fn group(index: usize): SequentialMapGroup?;
    fn mapCodepoint(codepoint: u32): GlyphId?;
    fn iter(): Cmap12Iter;
    fn iterWithLimits(limits: CmapIterLimits): Cmap12Iter;
}

export class Cmap12Iter {
    cmap: Cmap12,
    limits: CmapIterLimits,
    groupIndex: usize,
    curCode: u32,
    curEnd: u32,
    curGlyph: u32,
    done: bool,
    fn loadGroup(_: auto, idx: usize);
    fn next(_: auto): CmapMapping?;
}

export class Cmap13 {
    data: FontData,
    groupCount: u32,
    fn read(data: FontData): !Cmap13;
    fn format(): u16;
    fn length(): u32;
    fn language(): u32;
    fn numGroups(): u32;
    fn group(index: usize): ConstantMapGroup?;
    fn mapCodepoint(codepoint: u32): GlyphId?;
    fn iter(): Cmap13Iter;
    fn iterWithLimits(limits: CmapIterLimits): Cmap13Iter;
}

export class Cmap13Iter {
    cmap: Cmap13,
    limits: CmapIterLimits,
    groupIndex: usize,
    curCode: u32,
    curEnd: u32,
    curGlyph: u32,
    done: bool,
    fn loadGroup(_: auto, idx: usize);
    fn next(_: auto): CmapMapping?;
}

export class UvsUnicodeRange {
    startUnicodeValue: u32,
    additionalCount: u8,
    fn endUnicodeValue(): u32;
    fn contains(codepoint: u32): bool;
}

export class DefaultUvs {
    data: FontData,
    rangeCount: u32,
    fn read(data: FontData): !DefaultUvs;
    fn numUnicodeValueRanges(): u32;
    fn range(index: usize): UvsUnicodeRange?;
    fn contains(codepoint: u32): bool;
}

export class UvsMapping {
    unicodeValue: u32,
    glyphId: GlyphId16,
}

export class NonDefaultUvs {
    data: FontData,
    mappingCount: u32,
    fn read(data: FontData): !NonDefaultUvs;
    fn numUvsMappings(): u32;
    fn mapping(index: usize): UvsMapping?;
    fn lookup(codepoint: u32): GlyphId?;
}

export class VariationSelectorRecord {
    varSelector: u32,
    defaultUvsOffset: Offset32,
    nonDefaultUvsOffset: Offset32,
    fn defaultUvs(cmap14Data: FontData): !DefaultUvs?;
    fn nonDefaultUvs(cmap14Data: FontData): !NonDefaultUvs?;
}

export class Cmap14 {
    data: FontData,
    numRecords: u32,
    fn read(data: FontData): !Cmap14;
    fn format(): u16;
    fn length(): u32;
    fn numVarSelectorRecords(): u32;
    fn varSelectorRecord(index: usize): VariationSelectorRecord?;
    fn findSelector(selector: u32): VariationSelectorRecord?;
    fn mapVariant(codepoint: u32, selector: u32): MapVariant?;
    fn iterSelectors(): Cmap14SelectorIter;
}

export class Cmap14SelectorIter {
    cmap14: Cmap14,
    index: usize,
    fn next(_: auto): VariationSelectorRecord?;
}

export enum CmapSubtableFormat {
    Format0,
    Format2,
    Format4,
    Format6,
    Format8,
    Format10,
    Format12,
    Format13,
    Format14
}

export class CmapSubtable {
    fmt: CmapSubtableFormat,
    data: FontData,
    fn read(data: FontData): !CmapSubtable;
    fn format(): CmapSubtableFormat;
    fn formatNumber(): u16;
    fn asFormat0(): Cmap0?;
    fn asFormat2(): Cmap2?;
    fn asFormat4(): Cmap4?;
    fn asFormat6(): Cmap6?;
    fn asFormat8(): Cmap8?;
    fn asFormat10(): Cmap10?;
    fn asFormat12(): Cmap12?;
    fn asFormat13(): Cmap13?;
    fn asFormat14(): Cmap14?;
    fn language(): u32;
    fn mapCodepoint(codepoint: u32): GlyphId?;
    fn iter(): CmapSubtableIter;
    fn iterWithLimits(limits: CmapIterLimits): CmapSubtableIter;
}

export class CmapSubtableIter {
    activeFmt: u8,
    iter0: Cmap0Iter,
    iter4: Cmap4Iter,
    iter6: Cmap6Iter,
    iter10: Cmap10Iter,
    iter12: Cmap12Iter,
    iter13: Cmap13Iter,
    fn next(_: auto): CmapMapping?;
}

export class EncodingRecord {
    platformId: u16,
    encodingId: u16,
    subtableOffset: Offset32,
    fn isSymbol(): bool;
    fn isMacRoman(): bool;
    fn isUnicode(): bool;
    fn isVariationSequences(): bool;
    fn subtable(tableData: FontData): !CmapSubtable;
}

export class BestCmapSubtable {
    index: u16,
    record: EncodingRecord,
    subtable: CmapSubtable,
}

export class UvsCmapSubtable {
    index: u16,
    subtable: Cmap14,
}

export class Cmap {
    data: FontData,
    ver: u16,
    tableCount: u16,
    fn read(data: FontData): !Cmap;
    fn offsetData(): FontData;
    fn version(): u16;
    fn numTables(): u16;
    fn encodingRecord(index: usize): EncodingRecord?;
    fn subtable(index: u16): !CmapSubtable;
    fn findSubtable(platformId: u16, encodingId: u16): BestCmapSubtable?;
    fn bestSubtable(): BestCmapSubtable?;
    fn uvsSubtable(): UvsCmapSubtable?;
    fn mapCodepoint(codepoint: u32): GlyphId?;
    fn mapVariant(codepoint: u32, selector: u32): MapVariant?;
    fn iterRecords(): EncodingRecordIter;
}

export class EncodingRecordIter {
    cmap: Cmap,
    index: usize,
    fn next(_: auto): EncodingRecord?;
}

export enum LocaFormat {
    Short,
    Long
}

export class GlyphByteRange {
    start: u32,
    end: u32,
    fn new(start: u32, end: u32): GlyphByteRange;
    fn isEmpty(): bool;
    fn byteLen(): u32;
    fn startUsize(): usize;
    fn endUsize(): usize;
    fn eql(other: GlyphByteRange): bool;
}

export class Loca {
    format: LocaFormat,
    shortOffsets: U16Array,
    longOffsets: U32Array,
    fn read(data: FontData, useLong: bool): !Loca;
    fn readFromFormat(data: FontData, indexToLocFormat: i16): !Loca;
    fn isLong(): bool;
    fn isShort(): bool;
    fn entryCount(): usize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn getRaw(idx: usize): u32?;
    fn getRawForGlyph(gid: GlyphId): u32?;
    fn getRange(gid: GlyphId): GlyphByteRange?;
    fn allOffsetsAreAscending(): bool;
    fn get(gid: GlyphId, glyf: Glyf): Glyph?;
    fn getGlyf(gid: GlyphId, glyf: Glyf): !Glyph?;
    fn nonEmptyGlyphCount(): usize;
    fn maxGlyphByteLen(): u32;
}

export class Glyf {
    data: FontData,
    fn read(data: FontData): !Glyf;
    fn offsetData(): FontData;
    fn len(): usize;
    fn isEmpty(): bool;
    fn glyphAtRange(range: GlyphByteRange): !Glyph;
    fn glyphForId(gid: GlyphId, loca: Loca): !Glyph;
}

export class GlyphHeader {
    numberOfContours: i16,
    xMin: i16,
    yMin: i16,
    xMax: i16,
    yMax: i16,
    fn read(data: FontData): !GlyphHeader;
    fn isComposite(): bool;
    fn isSimple(): bool;
    fn bbox(): BoundingBoxI32;
    fn width(): i32;
    fn height(): i32;
    fn eql(other: GlyphHeader): bool;
}

export enum GlyphKind {
    Empty,
    Simple,
    Composite
}

export class Glyph {
    kind: GlyphKind,
    simple: SimpleGlyph,
    composite: CompositeGlyph,
    fn empty(): Glyph;
    fn fromSimple(s: SimpleGlyph): Glyph;
    fn fromComposite(c: CompositeGlyph): Glyph;
    fn read(data: FontData): !Glyph;
    fn isEmpty(): bool;
    fn isSimple(): bool;
    fn isComposite(): bool;
    fn asSimple(): SimpleGlyph?;
    fn asComposite(): CompositeGlyph?;
    fn numberOfContours(): i16;
    fn xMin(): i16;
    fn yMin(): i16;
    fn xMax(): i16;
    fn yMax(): i16;
    fn bbox(): BoundingBoxI32;
    fn instructions(): (&[]u8)?;
}

export class SimpleGlyphFlags {
    bits: u8,
    fn empty(): SimpleGlyphFlags;
    fn fromBits(bits: u8): SimpleGlyphFlags;
    fn toBits(): u8;
    fn contains(other: SimpleGlyphFlags): bool;
    fn intersects(other: SimpleGlyphFlags): bool;
    fn unionWith(other: SimpleGlyphFlags): SimpleGlyphFlags;
    fn isOnCurve(): bool;
    fn isXShort(): bool;
    fn isYShort(): bool;
    fn isRepeat(): bool;
    fn isXSameOrPositive(): bool;
    fn isYSameOrPositive(): bool;
    fn isOverlapSimple(): bool;
    fn isCubic(): bool;
    fn xDeltaByteLen(): usize;
    fn yDeltaByteLen(): usize;
    fn eql(other: SimpleGlyphFlags): bool;
}

export class PointMarker {
    bits: u8,
    fn fromBits(bits: u8): PointMarker;
    fn unionWith(other: PointMarker): PointMarker;
    fn eql(other: PointMarker): bool;
}

export class PointFlags {
    bits: u8,
    fn onCurve(): PointFlags;
    fn offCurveQuad(): PointFlags;
    fn offCurveCubic(): PointFlags;
    fn fromBits(bits: u8): PointFlags;
    fn fromRawBits(bits: u8): PointFlags;
    fn isOnCurve(): bool;
    fn isOffCurveQuad(): bool;
    fn isOffCurveCubic(): bool;
    fn isOffCurve(): bool;
    fn flipOnCurve(_: auto);
    fn setOnCurve(_: auto);
    fn clearOnCurve(_: auto);
    fn hasMarker(marker: PointMarker): bool;
    fn setMarker(_: auto, marker: PointMarker);
    fn clearMarker(_: auto, marker: PointMarker);
    fn clearAllMarkers(_: auto);
    fn withoutMarkers(): PointFlags;
    fn toBits(): u8;
    fn eql(other: PointFlags): bool;
}

export class CurvePoint {
    x: i16,
    y: i16,
    onCurve: bool,
    cubic: bool,
    fn new(x: i16, y: i16, onCurve: bool): CurvePoint;
    fn onCurvePoint(x: i16, y: i16): CurvePoint;
    fn offCurvePoint(x: i16, y: i16): CurvePoint;
    fn offCurveCubic(x: i16, y: i16): CurvePoint;
    fn toPointI32(): PointI32;
    fn toPointFlags(): PointFlags;
    fn eql(other: CurvePoint): bool;
}

export class FieldLengths {
    flags: u32,
    xCoords: u32,
    yCoords: u32,
    fn total(): u32;
}

export fn resolveCoordsLen(data: &[]u8, pointsTotal: u16): !FieldLengths;
export class PointDecoder {
    flagsCursor: Cursor,
    xCursor: Cursor,
    yCursor: Cursor,
    remainingPoints: usize,
    flagRepeats: u16,
    curFlags: SimpleGlyphFlags,
    curX: i16,
    curY: i16,
    fn empty(): PointDecoder;
    fn new(flags: &[]u8, xCoords: &[]u8, yCoords: &[]u8, numPoints: usize): PointDecoder;
    fn remaining(): usize;
    fn advanceFlags(_: auto): bool;
    fn advanceCoords(_: auto);
    fn next(_: auto): CurvePoint?;
}

export class SimpleGlyph {
    data: FontData,
    header: GlyphHeader,
    endPts: U16Array,
    instructionLen: u16,
    instructionsOffset: usize,
    glyphDataOffset: usize,
    fn empty(): SimpleGlyph;
    fn read(data: FontData): !SimpleGlyph;
    fn offsetData(): FontData;
    fn numberOfContours(): i16;
    fn contourCount(): usize;
    fn xMin(): i16;
    fn yMin(): i16;
    fn xMax(): i16;
    fn yMax(): i16;
    fn bbox(): BoundingBoxI32;
    fn endPtsOfContours(): U16Array;
    fn instructionLength(): u16;
    fn instructions(): &[]u8;
    fn glyphData(): &[]u8;
    fn numPoints(): usize;
    fn hasOverlappingContours(): bool;
    fn hasValidContourEndPoints(): bool;
    fn contourPointRange(contourIdx: usize): ContourRange?;
    fn readPointsFast(points: &mut []PointI32, flags: &mut []PointFlags): !void;
    fn readCurvePointsFast(out: &mut []CurvePoint): !void;
    fn pointDecoder(): PointDecoder?;
    fn computeActualBbox(): BoundingBoxI32?;
    fn readPointsAlloc(allocator: std.mem.Allocator): !DecodedSimplePoints;
}

export class ContourRange {
    start: usize,
    end: usize,
    fn len(): usize;
    fn isEmpty(): bool;
}

export class DecodedSimplePoints {
    points: []PointI32,
    flags: []PointFlags,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CompositeGlyphFlags {
    bits: u16,
    fn empty(): CompositeGlyphFlags;
    fn fromBits(bits: u16): CompositeGlyphFlags;
    fn toBits(): u16;
    fn contains(other: CompositeGlyphFlags): bool;
    fn intersects(other: CompositeGlyphFlags): bool;
    fn unionWith(other: CompositeGlyphFlags): CompositeGlyphFlags;
    fn argsAreWords(): bool;
    fn argsAreXyValues(): bool;
    fn roundXyToGrid(): bool;
    fn hasScale(): bool;
    fn hasMoreComponents(): bool;
    fn hasXyScale(): bool;
    fn hasTwoByTwo(): bool;
    fn hasInstructions(): bool;
    fn useMyMetrics(): bool;
    fn isOverlapCompound(): bool;
    fn scaledComponentOffset(): bool;
    fn unscaledComponentOffset(): bool;
    fn isGid24Bit(): bool;
    fn argsByteLen(): usize;
    fn transformByteLen(): usize;
    fn eql(other: CompositeGlyphFlags): bool;
}

export enum ComponentAnchorKind {
    Offset,
    Point
}

export class ComponentAnchor {
    kind: ComponentAnchorKind,
    x: i16,
    y: i16,
    base: u16,
    component: u16,
    fn offset(x: i16, y: i16): ComponentAnchor;
    fn point(base: u16, component: u16): ComponentAnchor;
    fn isOffset(): bool;
    fn isPoint(): bool;
    fn eql(other: ComponentAnchor): bool;
}

export class ComponentTransform {
    xx: F2Dot14,
    yx: F2Dot14,
    xy: F2Dot14,
    yy: F2Dot14,
    fn identity(): ComponentTransform;
    fn uniformScale(scale: F2Dot14): ComponentTransform;
    fn xyScale(sx: F2Dot14, sy: F2Dot14): ComponentTransform;
    fn new(xx: F2Dot14, yx: F2Dot14, xy: F2Dot14, yy: F2Dot14): ComponentTransform;
    fn isIdentity(): bool;
    fn transformPointF32(px: f32, py: f32): [2]f32;
    fn transformPointI32(pt: PointI32): PointI32;
    fn scaleFactors(): [2]f32;
    fn eql(other: ComponentTransform): bool;
}

export class Component {
    flags: CompositeGlyphFlags,
    glyph: GlyphId,
    anchor: ComponentAnchor,
    transform: ComponentTransform,
    fn eql(other: Component): bool;
}

export class ComponentGlyphIdFlags {
    glyph: GlyphId,
    flags: CompositeGlyphFlags,
}

export class CompositeCountAndInstructions {
    count: usize,
    instructions: (&[]u8)?,
}

export class ComponentIter {
    curFlags: CompositeGlyphFlags,
    done: bool,
    cursor: Cursor,
    fn new(componentData: &[]u8): ComponentIter;
    fn next(_: auto): Component?;
}

export class ComponentGlyphIdFlagsIter {
    curFlags: CompositeGlyphFlags,
    done: bool,
    cursor: Cursor,
    fn new(componentData: &[]u8): ComponentGlyphIdFlagsIter;
    fn next(_: auto): ComponentGlyphIdFlags?;
}

export class CompositeGlyph {
    data: FontData,
    header: GlyphHeader,
    fn empty(): CompositeGlyph;
    fn read(data: FontData): !CompositeGlyph;
    fn offsetData(): FontData;
    fn numberOfContours(): i16;
    fn xMin(): i16;
    fn yMin(): i16;
    fn xMax(): i16;
    fn yMax(): i16;
    fn bbox(): BoundingBoxI32;
    fn componentData(): &[]u8;
    fn components(): ComponentIter;
    fn componentGlyphsAndFlags(): ComponentGlyphIdFlagsIter;
    fn countAndInstructions(): CompositeCountAndInstructions;
    fn instructions(): (&[]u8)?;
    fn componentCount(): usize;
    fn hasOverlappingComponents(): bool;
    fn metricsComponentGlyph(): GlyphId?;
}

export enum OutlineSegmentKind {
    MoveTo,
    LineTo,
    QuadTo,
    CurveTo,
    Close
}

export class OutlineSegment {
    kind: OutlineSegmentKind,
    x0: f32,
    y0: f32,
    x1: f32,
    y1: f32,
    x2: f32,
    y2: f32,
    fn moveTo(x: f32, y: f32): OutlineSegment;
    fn lineTo(x: f32, y: f32): OutlineSegment;
    fn quadTo(cx: f32, cy: f32, x: f32, y: f32): OutlineSegment;
    fn curveTo(cx0: f32, cy0: f32, cx1: f32, cy1: f32, x: f32, y: f32): OutlineSegment;
    fn close(): OutlineSegment;
}

export fn contourToSegments(allocator: std.mem.Allocator, points: &[]PointI32, flags: &[]PointFlags, out: &mut std.ArrayList(OutlineSegment)): !void;
export fn simpleGlyphToSegments(allocator: std.mem.Allocator, glyph: SimpleGlyph, out: &mut std.ArrayList(OutlineSegment)): !void;
export class PhantomPoints {
    left: PointI32,
    right: PointI32,
    top: PointI32,
    bottom: PointI32,
    fn compute(xMin: i16, yMax: i16, lsb: i16, advanceWidth: u16, tsb: i16, advanceHeight: u16): PhantomPoints;
    fn toArray(): [4]PointI32;
}

export enum Program {
    Font,
    ControlValue,
    Glyph
}

export fn programTag(prog: Program): Tag;
export fn programName(prog: Program): &[]u8;
export error DecodeError { UnexpectedEndOfBytecode, OutOfMemory, InvalidProgramCounter }

export enum HintErrorKind {
    UnexpectedEndOfBytecode,
    UnhandledOpcode,
    DefinitionInGlyphProgram,
    NestedDefinition,
    DefinitionTooLarge,
    TooManyDefinitions,
    InvalidDefinition,
    ValueStackOverflow,
    ValueStackUnderflow,
    CallStackOverflow,
    CallStackUnderflow,
    InvalidStackValue,
    InvalidPointIndex,
    InvalidPointRange,
    InvalidContourIndex,
    InvalidCvtIndex,
    InvalidStorageIndex,
    DivideByZero,
    InvalidZoneIndex,
    NegativeLoopCounter,
    InvalidJump,
    ExceededExecutionBudget
}

export fn hintErrorKindMessage(kind: HintErrorKind): &[]u8;
export class HintError {
    program: Program,
    glyphId: GlyphId?,
    pc: usize,
    opcode: Opcode?,
    kind: HintErrorKind,
    value: i64,
    value2: i64,
    fn new(program: Program, pc: usize, kind: HintErrorKind): HintError;
    fn withContext(program: Program, glyphId: GlyphId?, pc: usize, opcode: Opcode?, kind: HintErrorKind): HintError;
    fn message(): &[]u8;
}

export enum OpcodeCategory {
    Push,
    GraphicsState,
    Stack,
    StorageAndCvt,
    Outline,
    ControlFlow,
    ArithmeticAndLogic,
    Delta,
    Environment,
    Reserved
}

export enum DistanceColor {
    Gray,
    Black,
    White,
    Reserved
}

export class MdrpMirpFlags {
    setRp0: bool,
    keepMinDistance: bool,
    roundDistance: bool,
    color: DistanceColor,
    fn fromOpcodeByte(byte: u8): MdrpMirpFlags;
}

export class Opcode {
    raw: u8,
    fn fromByte(byte: u8): Opcode;
    fn toByte(): u8;
    fn name(): &[]u8;
    fn encodedLength(): i8;
    fn isPush(): bool;
    fn isPushWords(): bool;
    fn isPushBytes(): bool;
    fn isVariableLength(): bool;
    fn fixedInlineOperandCount(): usize?;
    fn isMdrp(): bool;
    fn isMirp(): bool;
    fn mdrpMirpFlags(): MdrpMirpFlags?;
    fn isDelta(): bool;
    fn isReserved(): bool;
    fn category(): OpcodeCategory;
    fn eql(other: Opcode): bool;
}

export class InlineOperands {
    bytes: &[]u8,
    isWords: bool,
    fn empty(): InlineOperands;
    fn new(bytes: &[]u8, useWords: bool): InlineOperands;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): i32?;
    fn values(): InlineOperandsIter;
    fn copyInto(out: &mut []i32): usize;
}

export class InlineOperandsIter {
    operands: InlineOperands,
    index: usize,
    fn remaining(): usize;
    fn next(_: auto): i32?;
}

export class Instruction {
    opcode: Opcode,
    inlineOperands: InlineOperands,
    pc: usize,
    byteLen: usize,
    fn nextPc(): usize;
    fn name(): &[]u8;
    fn isPush(): bool;
    fn operandCount(): usize;
}

export class BytecodeDecoder {
    bytecode: &[]u8,
    pc: usize,
    fn new(bytecode: &[]u8, startPc: usize): BytecodeDecoder;
    fn position(): usize;
    fn remainingBytes(): usize;
    fn isFinished(): bool;
    fn seek(_: auto, targetPc: usize): !void;
    fn peekOpcode(): Opcode?;
    fn decodeNext(_: auto): !Instruction?;
    fn skipNext(_: auto): !bool;
}

export fn decodeAll(allocator: std.mem.Allocator, bytecode: &[]u8, startPc: usize): ![]Instruction;
export fn validateBytecode(bytecode: &[]u8, startPc: usize): bool;
export fn countInstructions(bytecode: &[]u8, startPc: usize): !usize;
export class ProgramAnalysis {
    instructionCount: usize,
    pushCount: usize,
    totalInlineOperands: usize,
    maxInlineOperands: usize,
    hasFunctionDefs: bool,
    hasCalls: bool,
    hasDeltas: bool,
    hasVariations: bool,
    hasReservedOpcodes: bool,
    isTruncated: bool,
    fn analyze(bytecode: &[]u8): ProgramAnalysis;
}

export class BytecodeEncoder {
    buffer: std.ArrayList(u8),
    fn init(): BytecodeEncoder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn asBytes(): &[]u8;
    fn encodeOpcode(_: auto, allocator: std.mem.Allocator, opcode: Opcode): !void;
    fn encodePush(_: auto, allocator: std.mem.Allocator, values: &[]i16): !void;
}

export class FloatItemDelta {
    raw: F48Dot16,
    fn zero(): FloatItemDelta;
    fn fromF48Dot16(v: F48Dot16): FloatItemDelta;
    fn fromI32(v: i32): FloatItemDelta;
    fn fromF64(v: f64): FloatItemDelta;
    fn fromF32(v: f32): FloatItemDelta;
    fn toF48Dot16(): F48Dot16;
    fn toI32(): i32;
    fn toF64(): f64;
    fn toF32(): f32;
    fn toFixed(): Fixed;
    fn isZero(): bool;
    fn add(other: FloatItemDelta): FloatItemDelta;
    fn neg(): FloatItemDelta;
    fn applyToF32(base: f32): f32;
    fn applyToI32(base: i32): i32;
    fn eql(other: FloatItemDelta): bool;
}

export class DeltaSetIndex {
    outer: u16,
    inner: u16,
    fn new(outer: u16, inner: u16): DeltaSetIndex;
    fn fromU32(rawVal: u32): DeltaSetIndex;
    fn toU32(): u32;
    fn isNoVariation(): bool;
    fn eql(other: DeltaSetIndex): bool;
}

export class EntryFormat {
    bits: u8,
    fn fromBits(bits: u8): EntryFormat;
    fn toBits(): u8;
    fn entrySize(): u8;
    fn bitCount(): u8;
    fn mapByteLen(mapCount: u32): !usize;
    fn eql(other: EntryFormat): bool;
}

export enum DeltaSetIndexMapFormat {
    Format0,
    Format1
}

export class DeltaSetIndexMap {
    format: DeltaSetIndexMapFormat,
    entryFormat: EntryFormat,
    mapCount: u32,
    mapData: FontData,
    fn read(data: FontData): !DeltaSetIndexMap;
    fn isFormat0(): bool;
    fn isFormat1(): bool;
    fn len(): u32;
    fn isEmpty(): bool;
    fn get(index: u32): !DeltaSetIndex;
}

export class RegionAxisCoordinates {
    startCoord: F2Dot14,
    peakCoord: F2Dot14,
    endCoord: F2Dot14,
    fn new(startCoord: F2Dot14, peakCoord: F2Dot14, endCoord: F2Dot14): RegionAxisCoordinates;
    fn read(data: FontData, offset: usize): !RegionAxisCoordinates;
    fn isValid(): bool;
    fn eql(other: RegionAxisCoordinates): bool;
}

export class VariationRegion {
    data: FontData,
    axisCount: u16,
    fn new(data: FontData, axisCount: u16): !VariationRegion;
    fn len(): usize;
    fn getAxis(axisIndex: usize): RegionAxisCoordinates?;
    fn computeScalar(coords: &[]F2Dot14): Fixed;
    fn computeScalarF32(coords: &[]F2Dot14): f32;
}

export class VariationRegionList {
    data: FontData,
    axisCount: u16,
    regionCount: u16,
    fn read(data: FontData): !VariationRegionList;
    fn len(): usize;
    fn isEmpty(): bool;
    fn regionByteLen(): usize;
    fn getRegion(regionIndex: usize): !VariationRegion;
}

export class ItemDeltaIter {
    bytes: &[]u8,
    bytePos: usize,
    wordDeltaCount: u16,
    longWords: bool,
    regionCount: u16,
    index: u16,
    fn remaining(): usize;
    fn next(_: auto): i32?;
}

export class ItemVariationData {
    data: FontData,
    itemCount: u16,
    rawWordDeltaCount: u16,
    regionIndexCount: u16,
    regionIndexes: U16Array,
    deltaSetsData: FontData,
    fn deltaRowLen(rawWordDeltaCount: u16, regionIndexCount: u16): usize;
    fn deltaSetsLen(itemCount: u16, rawWordDeltaCount: u16, regionIndexCount: u16): !usize;
    fn read(data: FontData): !ItemVariationData;
    fn hasLongWords(): bool;
    fn wordDeltaCount(): u16;
    fn getDeltaRowLen(): usize;
    fn deltaSet(innerIndex: u16): ItemDeltaIter;
}

export class ItemVariationStore {
    data: FontData,
    format: u16,
    regionListOffset: Offset32,
    itemVariationDataCount: u16,
    itemVariationDataOffsets: Offset32Array,
    fn read(data: FontData): !ItemVariationStore;
    fn variationRegionList(): !VariationRegionList;
    fn itemVariationData(outerIndex: usize): !ItemVariationData?;
    fn computeScalars(coords: &[]F2Dot14, out: &mut []Fixed): usize;
    fn computeDeltaWithScalars(index: DeltaSetIndex, coords: &[]F2Dot14, scalars: &[]Fixed): FloatItemDelta?;
    fn computeDelta(index: DeltaSetIndex, coords: &[]F2Dot14): FloatItemDelta?;
    fn computeDeltaI32(index: DeltaSetIndex, coords: &[]F2Dot14): !i32;
}

export fn computeDelta(store: ItemVariationStore, index: DeltaSetIndex, coords: &[]F2Dot14): FloatItemDelta?;
export class Tuple {
    data: FontData,
    axisCount: u16,
    fn new(data: FontData, axisCount: u16): !Tuple;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(axisIndex: usize): F2Dot14?;
}

export class SharedTuples {
    data: FontData,
    count: usize,
    axisCount: u16,
    fn new(data: FontData, count: usize, axisCount: u16): !SharedTuples;
    fn len(): usize;
    fn get(index: usize): Tuple?;
}

export class TupleIndex {
    bits: u16,
    fn fromBits(bits: u16): TupleIndex;
    fn toBits(): u16;
    fn embeddedPeakTuple(): bool;
    fn intermediateRegion(): bool;
    fn privatePointNumbers(): bool;
    fn tupleRecordsIndex(): u16?;
}

export class TupleVariationCount {
    bits: u16,
    fn fromBits(bits: u16): TupleVariationCount;
    fn toBits(): u16;
    fn hasSharedPointNumbers(): bool;
    fn count(): u16;
}

export class TupleVariationHeader {
    data: FontData,
    axisCount: u16,
    variationDataSize: u16,
    tupleIndex: TupleIndex,
    headerByteLen: usize,
    fn read(data: FontData, axisCount: u16): !TupleVariationHeader;
    fn byteLen(): usize;
    fn peakTuple(): Tuple?;
    fn intermediateStartTuple(): Tuple?;
    fn intermediateEndTuple(): Tuple?;
}

export fn computeScalar(peak: Tuple, interStart: Tuple?, interEnd: Tuple?, coords: &[]F2Dot14): Fixed?;
export fn computeHeaderScalar(header: TupleVariationHeader, sharedTuples: SharedTuples?, coords: &[]F2Dot14, cachedScalars: &[]Fixed): Fixed?;
export class SplitPointNumbers {
    points: PackedPointNumbers,
    remainder: FontData,
}

export class PackedPointNumbers {
    data: FontData,
    fn new(data: FontData): PackedPointNumbers;
    fn splitOffFront(data: FontData): SplitPointNumbers;
    fn countHeader(): PointCountHeader;
    fn count(): u16;
    fn isAllPoints(): bool;
    fn totalByteLen(): usize;
    fn iter(): PackedPointNumbersIter;
}

export class PackedPointNumbersIter {
    totalCount: u16,
    seen: u16,
    lastVal: u16,
    runRemaining: u8,
    runTwoBytes: bool,
    cursor: Cursor,
    fn next(_: auto): u16?;
}

export enum DeltaRunType {
    Zero,
    I8,
    I16,
    I32
}

export fn deltaRunTypeFromControl(control: u8): DeltaRunType;
export fn deltaRunTypeByteWidth(rt: DeltaRunType): usize;
export fn countAllPackedDeltas(data: FontData): usize;
export class PackedDeltas {
    data: FontData,
    expectedCount: usize?,
    fn new(data: FontData, expectedCount: usize): PackedDeltas;
    fn consumeAll(data: FontData): PackedDeltas;
    fn countOrCompute(): usize;
    fn iter(): DeltaRunIter;
    fn fetcher(): PackedDeltaFetcher;
    fn xDeltas(): DeltaRunIter;
    fn yDeltas(): DeltaRunIter;
}

export class DeltaRunIter {
    limit: usize?,
    remainingInRun: u8,
    valueType: DeltaRunType,
    cursor: Cursor,
    fn new(cursor: Cursor, limit: usize?): DeltaRunIter;
    fn readNextControl(_: auto): bool;
    fn skipFast(_: auto, n: usize);
    fn next(_: auto): i32?;
}

export class PackedDeltaFetcher {
    data: &[]u8,
    pos: usize,
    runCount: usize,
    valueType: DeltaRunType,
    remainingTotal: usize?,
    fn new(data: &[]u8, count: usize?): PackedDeltaFetcher;
    fn ensureRun(_: auto): !void;
    fn skip(_: auto, n: usize): !void;
    fn addToF32Scaled(_: auto, out: &mut []f32, scale: f32): !void;
}

export class TupleDelta {
    position: u16,
    x: i32,
    y: i32,
    fn new(position: u16, x: i32, y: i32): TupleDelta;
    fn scalar(position: u16, delta: i32): TupleDelta;
    fn applyScalar(scalarVal: Fixed): PointI32;
    fn eql(other: TupleDelta): bool;
}

export class TupleDeltaIter {
    cur: usize,
    isPoint: bool,
    hasSparsePoints: bool,
    pointsIter: PackedPointNumbersIter,
    nextPoint: usize,
    xIter: DeltaRunIter,
    yIter: DeltaRunIter,
    fn new(points: PackedPointNumbers, deltas: PackedDeltas, isPoint: bool): TupleDeltaIter;
    fn next(_: auto): TupleDelta?;
}

export class TuplePointAndDeltaData {
    pointNumbers: PackedPointNumbers,
    packedDeltas: FontData,
}

export class TupleVariation {
    axisCount: u16,
    header: TupleVariationHeader,
    sharedTuples: SharedTuples?,
    serializedData: FontData,
    sharedPointNumbers: PackedPointNumbers?,
    fn hasDeltasForAllPoints(): bool;
    fn peak(): Tuple;
    fn intermediateStart(): Tuple?;
    fn intermediateEnd(): Tuple?;
    fn computeScalarAt(coords: &[]F2Dot14): Fixed?;
    fn pointNumbersAndPackedDeltas(): TuplePointAndDeltaData;
    fn deltas(isPoint: bool): TupleDeltaIter;
}

export class TupleVariationHeaderIter {
    data: FontData,
    totalHeaders: usize,
    current: usize,
    axisCount: u16,
    fn new(data: FontData, totalHeaders: usize, axisCount: u16): TupleVariationHeaderIter;
    fn next(_: auto): !TupleVariationHeader?;
}

export class ActiveTupleVariation {
    tuple: TupleVariation,
    scalar: Fixed,
}

export class TupleVariationData {
    axisCount: u16,
    sharedTuples: SharedTuples?,
    sharedPointNumbers: PackedPointNumbers?,
    tupleCount: TupleVariationCount,
    headerData: FontData,
    serializedData: FontData,
    fn read(data: FontData, axisCount: u16, sharedTuples: SharedTuples?): !TupleVariationData;
    fn len(): usize;
    fn isEmpty(): bool;
    fn tuples(): TupleVariationIter;
    fn activeTuplesAt(coords: &[]F2Dot14, cachedScalars: &[]Fixed): ActiveTupleVariationIter;
}

export class TupleVariationIter {
    parent: TupleVariationData,
    headerIter: TupleVariationHeaderIter,
    dataOffset: usize,
    fn next(_: auto): TupleVariation?;
}

export class ActiveTupleVariationIter {
    parent: TupleVariationData,
    headerIter: TupleVariationHeaderIter,
    coords: &[]F2Dot14,
    cachedScalars: &[]Fixed,
    dataOffset: usize,
    fn next(_: auto): ActiveTupleVariation?;
}

export class UserCoordinate {
    tag: Tag,
    value: Fixed,
    fn new(tag: Tag, value: Fixed): UserCoordinate;
    fn fromF64(tag: Tag, value: f64): UserCoordinate;
}

export class VariationAxisFlags {
    bits: u16,
    fn fromBits(bits: u16): VariationAxisFlags;
    fn isHidden(): bool;
    fn toBits(): u16;
}

export class VariationAxisRecord {
    axisTag: Tag,
    minValue: Fixed,
    defaultValue: Fixed,
    maxValue: Fixed,
    flags: u16,
    axisNameId: NameId,
    fn read(data: FontData, offset: usize): !VariationAxisRecord;
    fn isHidden(): bool;
    fn normalize(value: Fixed): Fixed;
    fn normalizeToF2Dot14(value: Fixed): F2Dot14;
    fn eql(other: VariationAxisRecord): bool;
}

export class FixedArray {
    data: FontData,
    count: usize,
    fn new(data: FontData, offset: usize, count: usize): !FixedArray;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): Fixed?;
}

export class InstanceRecord {
    subfamilyNameId: NameId,
    flags: u16,
    coordinates: FixedArray,
    postScriptNameId: NameId?,
    fn read(data: FontData, numAxes: u16, instanceSize: u16): !InstanceRecord;
    fn axisCount(): usize;
    fn coordinate(axisIndex: usize): Fixed?;
}

export class Fvar {
    data: FontData,
    version: MajorMinor,
    axesArrayOffset: Offset16,
    axisCount: u16,
    axisSize: u16,
    instanceCount: u16,
    instanceSize: u16,
    fn read(data: FontData): !Fvar;
    fn numAxes(): usize;
    fn numInstances(): usize;
    fn axis(index: usize): !VariationAxisRecord;
    fn findAxis(tag: Tag): VariationAxisRecord?;
    fn findAxisIndex(tag: Tag): usize?;
    fn instance(index: usize): !InstanceRecord;
    fn userToNormalized(avar: Avar?, userCoords: &[]UserCoordinate, normalizedCoords: &mut []F2Dot14);
}

export class AxisValueMap {
    fromCoordinate: F2Dot14,
    toCoordinate: F2Dot14,
    fn new(fromCoord: F2Dot14, toCoord: F2Dot14): AxisValueMap;
    fn read(data: FontData, offset: usize): !AxisValueMap;
    fn eql(other: AxisValueMap): bool;
}

export class SegmentMaps {
    data: FontData,
    positionMapCount: u16,
    fn read(data: FontData): !SegmentMaps;
    fn len(): usize;
    fn isEmpty(): bool;
    fn byteLen(): usize;
    fn get(index: usize): AxisValueMap?;
    fn apply(coord: Fixed): Fixed;
}

export fn normalizeCoordinate(axisRec: VariationAxisRecord, segMap: SegmentMaps?, userValue: Fixed): F2Dot14;
export class Avar {
    data: FontData,
    version: MajorMinor,
    axisCount: u16,
    segmentMapsEndOffset: usize,
    axisIndexMapOffset: Offset32,
    varStoreOffset: Offset32,
    fn read(data: FontData): !Avar;
    fn isAvar2(): bool;
    fn numAxes(): usize;
    fn segmentMap(axisIndex: usize): SegmentMaps?;
    fn axisIndexMap(): !DeltaSetIndexMap?;
    fn varStore(): !ItemVariationStore?;
}

export class AxisRecord {
    axisTag: Tag,
    axisNameId: NameId,
    axisOrdering: u16,
    fn read(data: FontData, offset: usize): !AxisRecord;
    fn eql(other: AxisRecord): bool;
}

export class AxisValueFlags {
    bits: u16,
    fn fromBits(bits: u16): AxisValueFlags;
    fn toBits(): u16;
    fn isOlderSiblingFontAttribute(): bool;
    fn isElidable(): bool;
    fn eql(other: AxisValueFlags): bool;
}

export class AxisValueFormat1 {
    axisIndex: u16,
    flags: AxisValueFlags,
    valueNameId: NameId,
    value: Fixed,
    fn read(data: FontData): !AxisValueFormat1;
}

export class AxisValueFormat2 {
    axisIndex: u16,
    flags: AxisValueFlags,
    valueNameId: NameId,
    nominalValue: Fixed,
    rangeMinValue: Fixed,
    rangeMaxValue: Fixed,
    fn read(data: FontData): !AxisValueFormat2;
    fn containsValue(v: Fixed): bool;
}

export class AxisValueFormat3 {
    axisIndex: u16,
    flags: AxisValueFlags,
    valueNameId: NameId,
    value: Fixed,
    linkedValue: Fixed,
    fn read(data: FontData): !AxisValueFormat3;
}

export class AxisValueRecord {
    axisIndex: u16,
    value: Fixed,
    fn read(data: FontData, offset: usize): !AxisValueRecord;
}

export class AxisValueFormat4 {
    data: FontData,
    axisCount: u16,
    flags: AxisValueFlags,
    valueNameId: NameId,
    fn read(data: FontData): !AxisValueFormat4;
    fn len(): usize;
    fn getRecord(index: usize): AxisValueRecord?;
}

export enum AxisValueKind {
    Format1,
    Format2,
    Format3,
    Format4
}

export class AxisValue {
    kind: AxisValueKind,
    format1: AxisValueFormat1,
    format2: AxisValueFormat2,
    format3: AxisValueFormat3,
    format4: AxisValueFormat4,
    fn read(data: FontData): !AxisValue;
    fn flags(): AxisValueFlags;
    fn valueNameId(): NameId;
    fn value(): Fixed?;
    fn linkedValue(): Fixed?;
    fn axisIndex(): u16?;
}

export class Stat {
    data: FontData,
    version: MajorMinor,
    designAxisSize: u16,
    designAxisCount: u16,
    designAxesOffset: Offset32,
    axisValueCount: u16,
    offsetToAxisValueOffsets: Offset32,
    elidedFallbackNameId: NameId?,
    fn read(data: FontData): !Stat;
    fn numDesignAxes(): usize;
    fn numAxisValues(): usize;
    fn designAxis(index: usize): !AxisRecord;
    fn axisValueOffsets(): !Offset16Array?;
    fn axisValue(index: usize): !AxisValue;
}

export class GvarFlags {
    bits: u16,
    fn fromBits(bits: u16): GvarFlags;
    fn toBits(): u16;
    fn isLongOffsets(): bool;
    fn eql(other: GvarFlags): bool;
}

export class GvarDataRange {
    start: usize,
    end: usize,
    fn isEmpty(): bool;
    fn len(): usize;
}

export class GlyphVariationData {
    inner: TupleVariationData,
    fn read(data: FontData, numAxes: u16, sharedTuples: SharedTuples): !GlyphVariationData;
    fn tupleCount(): usize;
    fn isEmpty(): bool;
    fn axisCount(): u16;
    fn computeSimpleDeltas(coords: &[]F2Dot14, cachedScalars: &[]Fixed, origPoints: &[]PointI32, contourEnds: &[]u16, outDeltas: &mut []PointI32, iupScratch: &mut []PointI32, touchedScratch: &mut []bool): !void;
    fn computeCompositeDeltas(coords: &[]F2Dot14, cachedScalars: &[]Fixed, outDeltas: &mut []PointI32);
}

export class Gvar {
    data: FontData,
    version: MajorMinor,
    axisCount: u16,
    sharedTupleCount: u16,
    sharedTuplesOffset: Offset32,
    glyphCount: u16,
    flags: GvarFlags,
    glyphVariationDataArrayOffset: u32,
    fn read(data: FontData): !Gvar;
    fn offsetData(): FontData;
    fn sharedTuples(): !SharedTuples;
    fn rawGlyphOffset(idx: usize): !u32;
    fn dataRangeForGid(gid: GlyphId): !GvarDataRange;
    fn dataForGid(gid: GlyphId): !FontData?;
    fn glyphVariationData(gid: GlyphId): !GlyphVariationData?;
    fn computeScalars(coords: &[]F2Dot14, out: &mut []Fixed): usize;
}

export class IupInterpolator {
    fn interpolateCoord(c: i32, c1: i32, c2: i32, d1: i32, d2: i32): i32;
    fn interpolateBetween(origPoints: &[]PointI32, deltas: &mut []PointI32, contourStart: usize, contourLen: usize, p1Rel: usize, p2Rel: usize);
    fn interpolateContour(origPoints: &[]PointI32, touched: &[]bool, deltas: &mut []PointI32, contourStart: usize, contourEnd: usize);
    fn interpolateContours(origPoints: &[]PointI32, contourEnds: &[]u16, touched: &[]bool, deltas: &mut []PointI32);
}

export class Hvar {
    data: FontData,
    version: MajorMinor,
    itemVariationStoreOffset: Offset32,
    advanceWidthMappingOffset: Offset32,
    lsbMappingOffset: Offset32,
    rsbMappingOffset: Offset32,
    fn read(data: FontData): !Hvar;
    fn itemVariationStore(): !ItemVariationStore;
    fn advanceWidthMapping(): !DeltaSetIndexMap?;
    fn lsbMapping(): !DeltaSetIndexMap?;
    fn rsbMapping(): !DeltaSetIndexMap?;
    fn computeScalars(coords: &[]F2Dot14, out: &mut []Fixed): usize;
    fn advanceWidthDeltaWithScalars(gid: GlyphId, coords: &[]F2Dot14, scalars: &[]Fixed): FloatItemDelta?;
    fn advanceWidthDelta(gid: GlyphId, coords: &[]F2Dot14): FloatItemDelta?;
    fn lsbDeltaWithScalars(gid: GlyphId, coords: &[]F2Dot14, scalars: &[]Fixed): FloatItemDelta?;
    fn lsbDelta(gid: GlyphId, coords: &[]F2Dot14): FloatItemDelta?;
    fn rsbDeltaWithScalars(gid: GlyphId, coords: &[]F2Dot14, scalars: &[]Fixed): FloatItemDelta?;
    fn rsbDelta(gid: GlyphId, coords: &[]F2Dot14): FloatItemDelta?;
}

export class Vvar {
    data: FontData,
    version: MajorMinor,
    itemVariationStoreOffset: Offset32,
    advanceHeightMappingOffset: Offset32,
    tsbMappingOffset: Offset32,
    bsbMappingOffset: Offset32,
    vOrgMappingOffset: Offset32,
    fn read(data: FontData): !Vvar;
    fn itemVariationStore(): !ItemVariationStore;
    fn advanceHeightMapping(): !DeltaSetIndexMap?;
    fn tsbMapping(): !DeltaSetIndexMap?;
    fn bsbMapping(): !DeltaSetIndexMap?;
    fn vOrgMapping(): !DeltaSetIndexMap?;
    fn computeScalars(coords: &[]F2Dot14, out: &mut []Fixed): usize;
    fn advanceHeightDeltaWithScalars(gid: GlyphId, coords: &[]F2Dot14, scalars: &[]Fixed): FloatItemDelta?;
    fn advanceHeightDelta(gid: GlyphId, coords: &[]F2Dot14): FloatItemDelta?;
    fn tsbDeltaWithScalars(gid: GlyphId, coords: &[]F2Dot14, scalars: &[]Fixed): FloatItemDelta?;
    fn tsbDelta(gid: GlyphId, coords: &[]F2Dot14): FloatItemDelta?;
    fn bsbDeltaWithScalars(gid: GlyphId, coords: &[]F2Dot14, scalars: &[]Fixed): FloatItemDelta?;
    fn bsbDelta(gid: GlyphId, coords: &[]F2Dot14): FloatItemDelta?;
    fn vOrgDeltaWithScalars(gid: GlyphId, coords: &[]F2Dot14, scalars: &[]Fixed): FloatItemDelta?;
    fn vOrgDelta(gid: GlyphId, coords: &[]F2Dot14): FloatItemDelta?;
}

export class MvarTags {
}

export class ValueRecordMvar {
    valueTag: Tag,
    deltaSetOuterIndex: u16,
    deltaSetInnerIndex: u16,
    fn read(data: FontData, offset: usize): !ValueRecordMvar;
    fn deltaSetIndex(): DeltaSetIndex;
    fn eql(other: ValueRecordMvar): bool;
}

export class Mvar {
    data: FontData,
    version: MajorMinor,
    valueRecordSize: u16,
    valueRecordCount: u16,
    itemVariationStoreOffset: Offset16,
    fn read(data: FontData): !Mvar;
    fn len(): usize;
    fn isEmpty(): bool;
    fn itemVariationStore(): !ItemVariationStore?;
    fn valueRecord(index: usize): !ValueRecordMvar;
    fn findValueRecord(tag: Tag): ValueRecordMvar?;
    fn metricDeltaExact(tag: Tag, coords: &[]F2Dot14): FloatItemDelta?;
    fn metricDelta(tag: Tag, coords: &[]F2Dot14): Fixed?;
    fn at(coords: &[]F2Dot14): MvarInstance?;
}

export class MvarInstance {
    mvar: Mvar,
    store: ItemVariationStore,
    coords: &[]F2Dot14,
    fn get(tag: Tag): FloatItemDelta?;
    fn getI32(tag: Tag): i32?;
}

export enum CoverageFormat {
    Format1,
    Format2
}

export enum ClassDefFormat {
    Format1,
    Format2
}

export enum DeltaFormat {
    Local2BitDeltas,
    Local4BitDeltas,
    Local8BitDeltas,
    VariationIndex
}

export enum FeatureParamsKind {
    None,
    Size,
    StylisticSet,
    CharacterVariant
}

export enum ConditionFormat {
    Format1,
    Format2,
    Format3,
    Format4,
    Format5
}

export enum ContextFormat {
    Format1,
    Format2,
    Format3
}

export class LookupFlag {
    bits: u16,
    fn fromBits(bits: u16): LookupFlag;
    fn toBits(): u16;
    fn isEmpty(): bool;
    fn isRightToLeft(): bool;
    fn ignoreBaseGlyphs(): bool;
    fn ignoreLigatures(): bool;
    fn ignoreMarks(): bool;
    fn useMarkFilteringSet(): bool;
    fn markAttachmentType(): u8;
    fn contains(mask: u16): bool;
    fn unionWith(other: LookupFlag): LookupFlag;
    fn intersectionWith(other: LookupFlag): LookupFlag;
    fn eql(other: LookupFlag): bool;
}

export class ScriptRecord {
    scriptTag: Tag,
    scriptOffset: Offset16,
    fn read(data: FontData, offset: usize): !ScriptRecord;
    fn resolve(scriptListData: FontData): !Script;
}

export class ScriptList {
    data: FontData,
    count: u16,
    fn read(data: FontData): !ScriptList;
    fn scriptCount(): u16;
    fn len(): usize;
    fn isEmpty(): bool;
    fn getRecord(index: usize): !ScriptRecord;
    fn getScript(index: usize): !Script;
    fn findScriptIndex(tag: Tag): usize?;
    fn findScript(tag: Tag): !Script?;
    fn selectScript(tags: &[]Tag): !Script?;
}

export class LangSysRecord {
    langSysTag: Tag,
    langSysOffset: Offset16,
    fn read(data: FontData, offset: usize): !LangSysRecord;
    fn resolve(scriptData: FontData): !LangSys;
}

export class Script {
    data: FontData,
    defaultLangSysOffset: Offset16,
    count: u16,
    fn read(data: FontData): !Script;
    fn defaultLangSys(): !LangSys?;
    fn langSysCount(): u16;
    fn len(): usize;
    fn getLangSysRecord(index: usize): !LangSysRecord;
    fn getLangSys(index: usize): !LangSys;
    fn findLangSysIndex(tag: Tag): usize?;
    fn findLangSys(tag: Tag): !LangSys?;
    fn langSysForTag(tag: Tag): !LangSys?;
}

export class LangSys {
    data: FontData,
    lookupOrderOffset: Offset16,
    requiredFeatureIndexRaw: u16,
    featureIndexCount: u16,
    fn read(data: FontData): !LangSys;
    fn requiredFeatureIndex(): u16?;
    fn featureCount(): u16;
    fn len(): usize;
    fn featureIndices(): !U16Array;
    fn getFeatureIndex(index: usize): u16?;
    fn containsFeatureIndex(featureIdx: u16): bool;
}

export class FeatureRecord {
    featureTag: Tag,
    featureOffset: Offset16,
    fn read(data: FontData, offset: usize): !FeatureRecord;
    fn resolve(featureListData: FontData): !Feature;
}

export class FeatureList {
    data: FontData,
    count: u16,
    fn read(data: FontData): !FeatureList;
    fn featureCount(): u16;
    fn len(): usize;
    fn isEmpty(): bool;
    fn getRecord(index: usize): !FeatureRecord;
    fn getFeature(index: usize): !Feature;
    fn findFeatureIndex(tag: Tag): usize?;
    fn findFeature(tag: Tag): !Feature?;
    fn countFeaturesWithTag(tag: Tag): usize;
}

export class SizeParams {
    designSize: u16,
    subfamilyIdentifier: u16,
    subfamilyNameId: NameId,
    rangeStart: u16,
    rangeEnd: u16,
    fn read(data: FontData): !SizeParams;
    fn designSizePoints(): f32;
    fn rangeStartPoints(): f32;
    fn rangeEndPoints(): f32;
}

export class StylisticSetParams {
    version: u16,
    uiNameId: NameId,
    fn read(data: FontData): !StylisticSetParams;
}

export class CharacterVariantParams {
    data: FontData,
    format: u16,
    featUiLabelNameId: NameId,
    featUiTooltipTextNameId: NameId,
    sampleTextNameId: NameId,
    numNamedParameters: u16,
    firstParamUiNameId: NameId,
    charCount: u16,
    fn read(data: FontData): !CharacterVariantParams;
    fn character(index: usize): u32?;
    fn paramUiNameId(paramIndex: u16): NameId?;
}

export fn isStylisticSetTag(tag: Tag): bool;
export fn isCharacterVariantTag(tag: Tag): bool;
export class FeatureParams {
    kind: FeatureParamsKind,
    size: SizeParams?,
    stylisticSet: StylisticSetParams?,
    characterVariant: CharacterVariantParams?,
    fn readForTag(data: FontData, tag: Tag): !FeatureParams;
    fn asSize(): SizeParams?;
    fn asStylisticSet(): StylisticSetParams?;
    fn asCharacterVariant(): CharacterVariantParams?;
}

export class Feature {
    data: FontData,
    featureParamsOffset: Offset16,
    lookupIndexCount: u16,
    fn read(data: FontData): !Feature;
    fn hasFeatureParams(): bool;
    fn featureParamsData(): !FontData?;
    fn featureParams(tag: Tag): !FeatureParams?;
    fn lookupCount(): u16;
    fn len(): usize;
    fn lookupListIndices(): !U16Array;
    fn getLookupIndex(index: usize): u16?;
}

export class LookupHeader {
    data: FontData,
    lookupType: u16,
    lookupFlag: LookupFlag,
    subtableCount: u16,
    markFilteringSet: u16?,
    fn read(data: FontData): !LookupHeader;
    fn len(): usize;
    fn isEmpty(): bool;
    fn hasMarkFilteringSet(): bool;
    fn subtableOffsets(): !Offset16Array;
    fn subtableData(index: usize): !FontData;
}

export class LookupList {
    data: FontData,
    count: u16,
    fn read(data: FontData): !LookupList;
    fn lookupCount(): u16;
    fn len(): usize;
    fn isEmpty(): bool;
    fn lookupOffsets(): !Offset16Array;
    fn getLookupData(index: usize): !FontData;
    fn getLookup(index: usize): !LookupHeader;
}

export class RangeRecord {
    startGlyphId: GlyphId16,
    endGlyphId: GlyphId16,
    startCoverageIndex: u16,
    fn read(data: FontData, offset: usize): !RangeRecord;
    fn contains(gid: GlyphId16): bool;
    fn coverageIndexFor(gid: GlyphId16): u16?;
    fn glyphCount(): u32;
}

export class CoverageFormat1 {
    data: FontData,
    glyphCount: u16,
    fn read(data: FontData): !CoverageFormat1;
    fn glyphArray(): !GlyphId16Array;
    fn glyphAt(index: usize): GlyphId16?;
    fn get(gid: GlyphId16): u16?;
    fn population(): usize;
}

export class CoverageFormat2 {
    data: FontData,
    rangeCount: u16,
    fn read(data: FontData): !CoverageFormat2;
    fn getRange(index: usize): RangeRecord?;
    fn get(gid: GlyphId16): u16?;
    fn population(): usize;
}

export class CoverageTable {
    data: FontData,
    format: CoverageFormat,
    count: u16,
    fn read(data: FontData): !CoverageTable;
    fn get(gid: GlyphId16): u16?;
    fn getU16(gid: u16): u16?;
    fn contains(gid: GlyphId16): bool;
    fn population(): usize;
    fn isEmpty(): bool;
    fn asFormat1(): CoverageFormat1?;
    fn asFormat2(): CoverageFormat2?;
    fn firstGlyph(): GlyphId16?;
    fn lastGlyph(): GlyphId16?;
}

export class ClassRangeRecord {
    startGlyphId: GlyphId16,
    endGlyphId: GlyphId16,
    classValue: u16,
    fn read(data: FontData, offset: usize): !ClassRangeRecord;
    fn contains(gid: GlyphId16): bool;
    fn glyphCount(): u32;
}

export class ClassDefFormat1 {
    data: FontData,
    startGlyphId: GlyphId16,
    glyphCount: u16,
    fn read(data: FontData): !ClassDefFormat1;
    fn classValueArray(): !U16Array;
    fn get(gid: GlyphId16): u16;
    fn maxClass(): u16;
}

export class ClassDefFormat2 {
    data: FontData,
    classRangeCount: u16,
    fn read(data: FontData): !ClassDefFormat2;
    fn getRange(index: usize): ClassRangeRecord?;
    fn get(gid: GlyphId16): u16;
    fn maxClass(): u16;
}

export class ClassDef {
    data: FontData,
    format: ClassDefFormat,
    fn read(data: FontData): !ClassDef;
    fn get(gid: GlyphId16): u16;
    fn getU16(gid: u16): u16;
    fn asFormat1(): ClassDefFormat1?;
    fn asFormat2(): ClassDefFormat2?;
    fn maxClass(): u16;
}

export class DeviceTable {
    data: FontData,
    startSize: u16,
    endSize: u16,
    deltaFormat: DeltaFormat,
    wordCount: usize,
    fn read(data: FontData): !DeviceTable;
    fn deltaValues(): !U16Array;
    fn deltaAt(ppemSize: u16): i8;
}

export class VariationIndex {
    deltaSetOuterIndex: u16,
    deltaSetInnerIndex: u16,
    deltaFormat: u16,
    fn read(data: FontData): !VariationIndex;
    fn outerIndex(): u16;
    fn innerIndex(): u16;
    fn toPackedU32(): u32;
}

export class DeviceOrVariationIndex {
    data: FontData,
    isVariation: bool,
    device: DeviceTable?,
    variation: VariationIndex?,
    fn read(data: FontData): !DeviceOrVariationIndex;
    fn asDevice(): DeviceTable?;
    fn asVariationIndex(): VariationIndex?;
    fn deltaAt(ppemSize: u16): i8;
}

export class SequenceLookupRecord {
    sequenceIndex: u16,
    lookupListIndex: u16,
    fn read(data: FontData, offset: usize): !SequenceLookupRecord;
}

export class SequenceLookupRecordArray {
    data: FontData,
    count: usize,
    fn new(data: FontData, offset: usize, count: usize): !SequenceLookupRecordArray;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): SequenceLookupRecord?;
}

export class ConditionFormat1 {
    axisIndex: u16,
    filterRangeMinValue: F2Dot14,
    filterRangeMaxValue: F2Dot14,
    fn read(data: FontData): !ConditionFormat1;
    fn evaluate(coords: &[]F2Dot14): bool;
}

export class ConditionFormat2 {
    varIdx: u32,
    fn read(data: FontData): !ConditionFormat2;
    fn deltaSetOuterIndex(): u16;
    fn deltaSetInnerIndex(): u16;
}

export class ConditionFormat3 {
    data: FontData,
    conditionCount: u8,
    fn read(data: FontData): !ConditionFormat3;
    fn len(): usize;
    fn getCondition(index: usize): !Condition;
}

export class ConditionFormat4 {
    data: FontData,
    conditionCount: u8,
    fn read(data: FontData): !ConditionFormat4;
    fn len(): usize;
    fn getCondition(index: usize): !Condition;
}

export class ConditionFormat5 {
    data: FontData,
    conditionOffset: u32,
    fn read(data: FontData): !ConditionFormat5;
    fn childCondition(): !Condition;
}

export class Condition {
    data: FontData,
    format: ConditionFormat,
    fn read(data: FontData): !Condition;
    fn asFormat1(): ConditionFormat1?;
    fn asFormat2(): ConditionFormat2?;
    fn asFormat3(): ConditionFormat3?;
    fn asFormat4(): ConditionFormat4?;
    fn asFormat5(): ConditionFormat5?;
    fn evaluate(coords: &[]F2Dot14): bool;
    fn evaluateWithDepth(coords: &[]F2Dot14, depth: usize): bool;
}

export class ConditionSet {
    data: FontData,
    conditionCount: u16,
    fn read(data: FontData): !ConditionSet;
    fn len(): usize;
    fn isEmpty(): bool;
    fn conditionOffsets(): !Offset32Array;
    fn getCondition(index: usize): !Condition;
    fn evaluate(coords: &[]F2Dot14): bool;
}

export class FeatureTableSubstitutionRecord {
    featureIndex: u16,
    alternateFeatureOffset: Offset32,
    fn read(data: FontData, offset: usize): !FeatureTableSubstitutionRecord;
    fn resolve(substitutionData: FontData): !Feature;
}

export class FeatureTableSubstitution {
    data: FontData,
    version: MajorMinor,
    substitutionCount: u16,
    fn read(data: FontData): !FeatureTableSubstitution;
    fn len(): usize;
    fn getRecord(index: usize): !FeatureTableSubstitutionRecord;
    fn getAlternateFeature(index: usize): !Feature;
    fn findAlternateFeature(featureIndex: u16): !Feature?;
}

export class FeatureVariationRecord {
    conditionSetOffset: Offset32,
    featureTableSubstitutionOffset: Offset32,
    fn read(data: FontData, offset: usize): !FeatureVariationRecord;
    fn resolveConditionSet(fvData: FontData): !ConditionSet?;
    fn resolveSubstitution(fvData: FontData): !FeatureTableSubstitution?;
}

export class FeatureVariations {
    data: FontData,
    version: MajorMinor,
    featureVariationRecordCount: u32,
    fn read(data: FontData): !FeatureVariations;
    fn len(): usize;
    fn isEmpty(): bool;
    fn getRecord(index: usize): !FeatureVariationRecord;
    fn getConditionSet(index: usize): !ConditionSet?;
    fn getFeatureTableSubstitution(index: usize): !FeatureTableSubstitution?;
    fn findSubstitution(coords: &[]F2Dot14): !FeatureTableSubstitution?;
}

export enum GlyphClassDef {
    Unassigned,
    Base,
    Ligature,
    Mark,
    Component
}

export fn glyphClassFromU16(raw: u16): GlyphClassDef;
export fn glyphClassToU16(cls: GlyphClassDef): u16;
export fn isBaseClass(cls: GlyphClassDef): bool;
export fn isLigatureClass(cls: GlyphClassDef): bool;
export fn isMarkClass(cls: GlyphClassDef): bool;
export fn isComponentClass(cls: GlyphClassDef): bool;
export class AttachPoint {
    data: FontData,
    pointCount: u16,
    fn read(data: FontData): !AttachPoint;
    fn len(): usize;
    fn isEmpty(): bool;
    fn pointIndices(): !U16Array;
    fn getPoint(index: usize): u16?;
    fn containsPoint(pointIndex: u16): bool;
}

export class AttachList {
    data: FontData,
    coverageOffset: Offset16,
    glyphCount: u16,
    fn read(data: FontData): !AttachList;
    fn len(): usize;
    fn isEmpty(): bool;
    fn coverage(): !CoverageTable;
    fn attachPointOffsets(): !Offset16Array;
    fn getAttachPoint(index: usize): !AttachPoint;
    fn attachPointForGlyph(gid: GlyphId16): !AttachPoint?;
}

export enum CaretValueFormat {
    Format1,
    Format2,
    Format3
}

export class CaretValueFormat1 {
    coordinate: i16,
    fn read(data: FontData): !CaretValueFormat1;
}

export class CaretValueFormat2 {
    caretValuePointIndex: u16,
    fn read(data: FontData): !CaretValueFormat2;
}

export class CaretValueFormat3 {
    data: FontData,
    coordinate: i16,
    deviceOffset: Offset16,
    fn read(data: FontData): !CaretValueFormat3;
    fn device(): !DeviceOrVariationIndex;
    fn deviceNullable(): !DeviceOrVariationIndex?;
    fn adjustedCoordinate(ppemSize: u16): i32;
}

export class CaretValue {
    data: FontData,
    format: CaretValueFormat,
    coordinateVal: i16,
    pointIndexVal: u16,
    deviceOffsetVal: Offset16,
    fn read(data: FontData): !CaretValue;
    fn asFormat1(): CaretValueFormat1?;
    fn asFormat2(): CaretValueFormat2?;
    fn asFormat3(): CaretValueFormat3?;
    fn coordinate(): i16?;
    fn pointIndex(): u16?;
    fn device(): !DeviceOrVariationIndex?;
    fn resolvedCoordinate(ppemSize: u16): i32?;
}

export class LigGlyph {
    data: FontData,
    caretCount: u16,
    fn read(data: FontData): !LigGlyph;
    fn len(): usize;
    fn isEmpty(): bool;
    fn caretValueOffsets(): !Offset16Array;
    fn getCaretValue(index: usize): !CaretValue;
}

export class LigCaretList {
    data: FontData,
    coverageOffset: Offset16,
    ligGlyphCount: u16,
    fn read(data: FontData): !LigCaretList;
    fn len(): usize;
    fn isEmpty(): bool;
    fn coverage(): !CoverageTable;
    fn ligGlyphOffsets(): !Offset16Array;
    fn getLigGlyph(index: usize): !LigGlyph;
    fn ligGlyphForGlyph(gid: GlyphId16): !LigGlyph?;
}

export class MarkGlyphSets {
    data: FontData,
    format: u16,
    markGlyphSetCount: u16,
    fn read(data: FontData): !MarkGlyphSets;
    fn len(): usize;
    fn isEmpty(): bool;
    fn coverageOffsets(): !Offset32Array;
    fn getCoverage(index: usize): !CoverageTable;
    fn contains(setIndex: u16, gid: GlyphId16): bool;
    fn getGlyphIndex(setIndex: u16, gid: GlyphId16): u16?;
}

export class GdefSummary {
    version: MajorMinor,
    hasGlyphClassDef: bool,
    hasAttachList: bool,
    hasLigCaretList: bool,
    hasMarkAttachClassDef: bool,
    hasMarkGlyphSets: bool,
    hasItemVarStore: bool,
    markGlyphSetCount: u16,
}

export class Gdef {
    data: FontData,
    version: MajorMinor,
    glyphClassDefOffset: Offset16,
    attachListOffset: Offset16,
    ligCaretListOffset: Offset16,
    markAttachClassDefOffset: Offset16,
    markGlyphSetsDefOffset: Offset16,
    itemVarStoreOffset: Offset32,
    fn read(data: FontData): !Gdef;
    fn glyphClassDef(): !ClassDef?;
    fn attachList(): !AttachList?;
    fn ligCaretList(): !LigCaretList?;
    fn markAttachClassDef(): !ClassDef?;
    fn markGlyphSetsDef(): !MarkGlyphSets?;
    fn itemVarStoreData(): !FontData?;
    fn glyphClass(gid: GlyphId16): GlyphClassDef;
    fn glyphClassU16(gid: u16): GlyphClassDef;
    fn isBase(gid: GlyphId16): bool;
    fn isLigature(gid: GlyphId16): bool;
    fn isMark(gid: GlyphId16): bool;
    fn isComponent(gid: GlyphId16): bool;
    fn markAttachmentClass(gid: GlyphId16): u16;
    fn isMarkInSet(setIndex: u16, gid: GlyphId16): bool;
    fn shouldSkipGlyph(gid: GlyphId16, flag: LookupFlag, markFilteringSet: u16?): bool;
    fn attachPointForGlyph(gid: GlyphId16): !AttachPoint?;
    fn ligGlyphForGlyph(gid: GlyphId16): !LigGlyph?;
    fn summary(): GdefSummary;
}

export enum GsubLookupType {
    Single,
    Multiple,
    Alternate,
    Ligature,
    Context,
    ChainedContext,
    Extension,
    ReverseChainSingle
}

export fn gsubLookupTypeFromU16(raw: u16): GsubLookupType?;
export fn gsubLookupTypeToU16(ty: GsubLookupType): u16;
export enum SingleSubstFormat {
    Format1,
    Format2
}

export class SingleSubstFormat1 {
    data: FontData,
    coverageOffset: Offset16,
    deltaGlyphId: i16,
    fn read(data: FontData): !SingleSubstFormat1;
    fn coverage(): !CoverageTable;
    fn substitute(gid: GlyphId16): GlyphId16?;
}

export class SingleSubstFormat2 {
    data: FontData,
    coverageOffset: Offset16,
    glyphCount: u16,
    fn read(data: FontData): !SingleSubstFormat2;
    fn coverage(): !CoverageTable;
    fn substituteGlyphIds(): !GlyphId16Array;
    fn substitute(gid: GlyphId16): GlyphId16?;
}

export class SingleSubst {
    data: FontData,
    format: SingleSubstFormat,
    fn read(data: FontData): !SingleSubst;
    fn asFormat1(): SingleSubstFormat1?;
    fn asFormat2(): SingleSubstFormat2?;
    fn coverage(): !CoverageTable;
    fn substitute(gid: GlyphId16): GlyphId16?;
}

export class Sequence {
    data: FontData,
    glyphCount: u16,
    fn read(data: FontData): !Sequence;
    fn len(): usize;
    fn isEmpty(): bool;
    fn substituteGlyphIds(): !GlyphId16Array;
    fn getGlyph(index: usize): GlyphId16?;
}

export class MultipleSubst {
    data: FontData,
    coverageOffset: Offset16,
    sequenceCount: u16,
    fn read(data: FontData): !MultipleSubst;
    fn len(): usize;
    fn coverage(): !CoverageTable;
    fn sequenceOffsets(): !Offset16Array;
    fn getSequence(index: usize): !Sequence;
    fn substituteForGlyph(gid: GlyphId16): !Sequence?;
}

export class AlternateSet {
    data: FontData,
    glyphCount: u16,
    fn read(data: FontData): !AlternateSet;
    fn len(): usize;
    fn isEmpty(): bool;
    fn alternateGlyphIds(): !GlyphId16Array;
    fn getAlternate(index: usize): GlyphId16?;
}

export class AlternateSubst {
    data: FontData,
    coverageOffset: Offset16,
    alternateSetCount: u16,
    fn read(data: FontData): !AlternateSubst;
    fn len(): usize;
    fn coverage(): !CoverageTable;
    fn alternateSetOffsets(): !Offset16Array;
    fn getAlternateSet(index: usize): !AlternateSet;
    fn alternatesForGlyph(gid: GlyphId16): !AlternateSet?;
    fn selectAlternate(gid: GlyphId16, altIndex: usize): !GlyphId16?;
}

export class Ligature {
    data: FontData,
    ligatureGlyph: GlyphId16,
    componentCount: u16,
    fn read(data: FontData): !Ligature;
    fn componentGlyphIds(): !GlyphId16Array;
    fn matchesComponents(following: &[]GlyphId16): bool;
}

export class LigatureSet {
    data: FontData,
    ligatureCount: u16,
    fn read(data: FontData): !LigatureSet;
    fn len(): usize;
    fn ligatureOffsets(): !Offset16Array;
    fn getLigature(index: usize): !Ligature;
    fn matchLigature(following: &[]GlyphId16): !Ligature?;
}

export class LigatureSubst {
    data: FontData,
    coverageOffset: Offset16,
    ligatureSetCount: u16,
    fn read(data: FontData): !LigatureSubst;
    fn len(): usize;
    fn coverage(): !CoverageTable;
    fn ligatureSetOffsets(): !Offset16Array;
    fn getLigatureSet(index: usize): !LigatureSet;
    fn ligatureSetForGlyph(firstGlyph: GlyphId16): !LigatureSet?;
    fn matchLigature(firstGlyph: GlyphId16, following: &[]GlyphId16): !Ligature?;
}

export class SubstSequenceRule {
    data: FontData,
    glyphCount: u16,
    seqLookupCount: u16,
    fn read(data: FontData): !SubstSequenceRule;
    fn inputSequence(): !GlyphId16Array;
    fn seqLookupRecords(): !SequenceLookupRecordArray;
}

export class SubstSequenceRuleSet {
    data: FontData,
    seqRuleCount: u16,
    fn read(data: FontData): !SubstSequenceRuleSet;
    fn len(): usize;
    fn getRule(index: usize): !SubstSequenceRule;
}

export class SubstClassSequenceRule {
    data: FontData,
    glyphCount: u16,
    seqLookupCount: u16,
    fn read(data: FontData): !SubstClassSequenceRule;
    fn inputSequence(): !U16Array;
    fn seqLookupRecords(): !SequenceLookupRecordArray;
}

export class SubstClassSequenceRuleSet {
    data: FontData,
    classSeqRuleCount: u16,
    fn read(data: FontData): !SubstClassSequenceRuleSet;
    fn len(): usize;
    fn getRule(index: usize): !SubstClassSequenceRule;
}

export class ContextSubstFormat1 {
    data: FontData,
    coverageOffset: Offset16,
    seqRuleSetCount: u16,
    fn read(data: FontData): !ContextSubstFormat1;
    fn coverage(): !CoverageTable;
    fn getRuleSet(index: usize): !SubstSequenceRuleSet?;
}

export class ContextSubstFormat2 {
    data: FontData,
    coverageOffset: Offset16,
    classDefOffset: Offset16,
    classSeqRuleSetCount: u16,
    fn read(data: FontData): !ContextSubstFormat2;
    fn coverage(): !CoverageTable;
    fn classDef(): !ClassDef;
    fn getClassRuleSet(index: usize): !SubstClassSequenceRuleSet?;
}

export class ContextSubstFormat3 {
    data: FontData,
    glyphCount: u16,
    seqLookupCount: u16,
    fn read(data: FontData): !ContextSubstFormat3;
    fn coverageOffsets(): !Offset16Array;
    fn getCoverage(index: usize): !CoverageTable;
    fn seqLookupRecords(): !SequenceLookupRecordArray;
}

export class ContextSubst {
    data: FontData,
    format: ContextFormat,
    fn read(data: FontData): !ContextSubst;
    fn asFormat1(): ContextSubstFormat1?;
    fn asFormat2(): ContextSubstFormat2?;
    fn asFormat3(): ContextSubstFormat3?;
}

export class ChainedSubstRule {
    data: FontData,
    backtrackGlyphCount: u16,
    inputGlyphCount: u16,
    lookaheadGlyphCount: u16,
    seqLookupCount: u16,
    inputOffset: usize,
    lookaheadOffset: usize,
    seqLookupOffset: usize,
    fn read(data: FontData): !ChainedSubstRule;
    fn backtrackSequence(): !GlyphId16Array;
    fn inputSequence(): !GlyphId16Array;
    fn lookaheadSequence(): !GlyphId16Array;
    fn seqLookupRecords(): !SequenceLookupRecordArray;
}

export class ChainedSubstRuleSet {
    data: FontData,
    ruleCount: u16,
    fn read(data: FontData): !ChainedSubstRuleSet;
    fn len(): usize;
    fn getRule(index: usize): !ChainedSubstRule;
}

export class ChainedSubstClassRule {
    data: FontData,
    backtrackGlyphCount: u16,
    inputGlyphCount: u16,
    lookaheadGlyphCount: u16,
    seqLookupCount: u16,
    inputOffset: usize,
    lookaheadOffset: usize,
    seqLookupOffset: usize,
    fn read(data: FontData): !ChainedSubstClassRule;
    fn backtrackSequence(): !U16Array;
    fn inputSequence(): !U16Array;
    fn lookaheadSequence(): !U16Array;
    fn seqLookupRecords(): !SequenceLookupRecordArray;
}

export class ChainedSubstClassRuleSet {
    data: FontData,
    ruleCount: u16,
    fn read(data: FontData): !ChainedSubstClassRuleSet;
    fn len(): usize;
    fn getRule(index: usize): !ChainedSubstClassRule;
}

export class ChainedContextSubstFormat1 {
    data: FontData,
    coverageOffset: Offset16,
    ruleSetCount: u16,
    fn read(data: FontData): !ChainedContextSubstFormat1;
    fn coverage(): !CoverageTable;
    fn getRuleSet(index: usize): !ChainedSubstRuleSet?;
}

export class ChainedContextSubstFormat2 {
    data: FontData,
    coverageOffset: Offset16,
    backtrackClassDefOffset: Offset16,
    inputClassDefOffset: Offset16,
    lookaheadClassDefOffset: Offset16,
    classRuleSetCount: u16,
    fn read(data: FontData): !ChainedContextSubstFormat2;
    fn coverage(): !CoverageTable;
    fn backtrackClassDef(): !ClassDef;
    fn inputClassDef(): !ClassDef;
    fn lookaheadClassDef(): !ClassDef;
    fn getClassRuleSet(index: usize): !ChainedSubstClassRuleSet?;
}

export class ChainedContextSubstFormat3 {
    data: FontData,
    backtrackGlyphCount: u16,
    inputGlyphCount: u16,
    lookaheadGlyphCount: u16,
    seqLookupCount: u16,
    inputCoveragesOffset: usize,
    lookaheadCoveragesOffset: usize,
    seqLookupOffset: usize,
    fn read(data: FontData): !ChainedContextSubstFormat3;
    fn getBacktrackCoverage(index: usize): !CoverageTable;
    fn getInputCoverage(index: usize): !CoverageTable;
    fn getLookaheadCoverage(index: usize): !CoverageTable;
    fn seqLookupRecords(): !SequenceLookupRecordArray;
}

export class ChainedContextSubst {
    data: FontData,
    format: ContextFormat,
    fn read(data: FontData): !ChainedContextSubst;
    fn asFormat1(): ChainedContextSubstFormat1?;
    fn asFormat2(): ChainedContextSubstFormat2?;
    fn asFormat3(): ChainedContextSubstFormat3?;
}

export class ExtensionSubst {
    data: FontData,
    extensionLookupType: u16,
    extensionOffset: Offset32,
    fn read(data: FontData): !ExtensionSubst;
    fn lookupType(): GsubLookupType?;
    fn extensionData(): !FontData;
}

export class ReverseChainSingleSubst {
    data: FontData,
    coverageOffset: Offset16,
    backtrackGlyphCount: u16,
    lookaheadGlyphCount: u16,
    glyphCount: u16,
    lookaheadCoveragesOffset: usize,
    substituteGlyphIdsOffset: usize,
    fn read(data: FontData): !ReverseChainSingleSubst;
    fn coverage(): !CoverageTable;
    fn backtrackCoverageOffsets(): !Offset16Array;
    fn lookaheadCoverageOffsets(): !Offset16Array;
    fn getBacktrackCoverage(index: usize): !CoverageTable;
    fn getLookaheadCoverage(index: usize): !CoverageTable;
    fn substituteGlyphIds(): !GlyphId16Array;
    fn substituteForGlyph(gid: GlyphId16): !GlyphId16?;
}

export class ResolvedGsubSubtable {
    lookupType: GsubLookupType,
    data: FontData,
}

export class Gsub {
    data: FontData,
    version: MajorMinor,
    scriptListOffset: Offset16,
    featureListOffset: Offset16,
    lookupListOffset: Offset16,
    featureVariationsOffset: Offset32,
    fn read(data: FontData): !Gsub;
    fn scriptList(): !ScriptList;
    fn featureList(): !FeatureList;
    fn lookupList(): !LookupList;
    fn featureVariations(): !FeatureVariations?;
    fn getLookup(lookupIndex: usize): !LookupHeader;
    fn resolveSubtable(lookup: LookupHeader, subtableIndex: usize): !ResolvedGsubSubtable;
    fn applySingleSubst(lookupIndex: usize, gid: GlyphId16): !GlyphId16?;
    fn applyLigatureSubst(lookupIndex: usize, firstGlyph: GlyphId16, following: &[]GlyphId16): !Ligature?;
    fn applyMultipleSubst(lookupIndex: usize, gid: GlyphId16): !Sequence?;
    fn applyAlternateSubst(lookupIndex: usize, gid: GlyphId16, altIndex: usize): !GlyphId16?;
}

export fn applySingleSubst(gsub: Gsub, lookupIndex: usize, gid: GlyphId16): !GlyphId16?;
export enum GposLookupType {
    Single,
    Pair,
    Cursive,
    MarkToBase,
    MarkToLigature,
    MarkToMark,
    Context,
    ChainedContext,
    Extension
}

export fn gposLookupTypeFromU16(raw: u16): GposLookupType?;
export fn gposLookupTypeToU16(ty: GposLookupType): u16;
export class ValueFormat {
    bits: u16,
    fn fromBits(bits: u16): ValueFormat;
    fn toBits(): u16;
    fn isEmpty(): bool;
    fn hasXPlacement(): bool;
    fn hasYPlacement(): bool;
    fn hasXAdvance(): bool;
    fn hasYAdvance(): bool;
    fn hasXPlacementDevice(): bool;
    fn hasYPlacementDevice(): bool;
    fn hasXAdvanceDevice(): bool;
    fn hasYAdvanceDevice(): bool;
    fn recordByteLen(): usize;
}

export class ValueRecord {
    xPlacement: i16?,
    yPlacement: i16?,
    xAdvance: i16?,
    yAdvance: i16?,
    xPlacementDeviceOffset: Offset16?,
    yPlacementDeviceOffset: Offset16?,
    xAdvanceDeviceOffset: Offset16?,
    yAdvanceDeviceOffset: Offset16?,
    fn read(data: FontData, offset: usize, format: ValueFormat): !ValueRecord;
    fn readFromCursor(cur: &mut Cursor, format: ValueFormat): !ValueRecord;
    fn xPlacementOrZero(): i16;
    fn yPlacementOrZero(): i16;
    fn xAdvanceOrZero(): i16;
    fn yAdvanceOrZero(): i16;
    fn resolveXPlacementDevice(baseData: FontData): !DeviceOrVariationIndex?;
    fn resolveYPlacementDevice(baseData: FontData): !DeviceOrVariationIndex?;
    fn resolveXAdvanceDevice(baseData: FontData): !DeviceOrVariationIndex?;
    fn resolveYAdvanceDevice(baseData: FontData): !DeviceOrVariationIndex?;
}

export enum AnchorFormat {
    Format1,
    Format2,
    Format3
}

export class AnchorFormat1 {
    xCoordinate: i16,
    yCoordinate: i16,
    fn read(data: FontData): !AnchorFormat1;
}

export class AnchorFormat2 {
    xCoordinate: i16,
    yCoordinate: i16,
    anchorPoint: u16,
    fn read(data: FontData): !AnchorFormat2;
}

export class AnchorFormat3 {
    data: FontData,
    xCoordinate: i16,
    yCoordinate: i16,
    xDeviceOffset: Offset16,
    yDeviceOffset: Offset16,
    fn read(data: FontData): !AnchorFormat3;
    fn xDevice(): !DeviceOrVariationIndex?;
    fn yDevice(): !DeviceOrVariationIndex?;
}

export class AnchorTable {
    data: FontData,
    format: AnchorFormat,
    xCoordinate: i16,
    yCoordinate: i16,
    anchorPointVal: u16?,
    xDeviceOffset: Offset16,
    yDeviceOffset: Offset16,
    fn read(data: FontData): !AnchorTable;
    fn anchorPoint(): u16?;
    fn xDevice(): !DeviceOrVariationIndex?;
    fn yDevice(): !DeviceOrVariationIndex?;
}

export class MarkRecord {
    markClass: u16,
    markAnchorOffset: Offset16,
    fn read(data: FontData, offset: usize): !MarkRecord;
    fn resolveAnchor(markArrayData: FontData): !AnchorTable;
}

export class MarkArray {
    data: FontData,
    markCount: u16,
    fn read(data: FontData): !MarkArray;
    fn len(): usize;
    fn getRecord(index: usize): !MarkRecord;
    fn getAnchor(index: usize): !AnchorTable;
}

export class BaseRecord {
    baseArrayData: FontData,
    recordOffset: usize,
    markClassCount: u16,
    fn anchorOffset(markClass: usize): !Offset16;
    fn resolveAnchor(markClass: usize): !AnchorTable?;
}

export class BaseArray {
    data: FontData,
    baseCount: u16,
    markClassCount: u16,
    fn read(data: FontData, markClassCount: u16): !BaseArray;
    fn len(): usize;
    fn getBaseRecord(index: usize): !BaseRecord;
}

export class ComponentRecord {
    ligAttachData: FontData,
    recordOffset: usize,
    markClassCount: u16,
    fn ligatureAnchorOffset(markClass: usize): !Offset16;
    fn resolveAnchor(markClass: usize): !AnchorTable?;
}

export class LigatureAttach {
    data: FontData,
    componentCount: u16,
    markClassCount: u16,
    fn read(data: FontData, markClassCount: u16): !LigatureAttach;
    fn len(): usize;
    fn getComponentRecord(componentIndex: usize): !ComponentRecord;
}

export class LigatureArray {
    data: FontData,
    ligatureCount: u16,
    markClassCount: u16,
    fn read(data: FontData, markClassCount: u16): !LigatureArray;
    fn len(): usize;
    fn getLigatureAttach(index: usize): !LigatureAttach;
}

export enum SinglePosFormat {
    Format1,
    Format2
}

export class SinglePosFormat1 {
    data: FontData,
    coverageOffset: Offset16,
    valueFormat: ValueFormat,
    fn read(data: FontData): !SinglePosFormat1;
    fn coverage(): !CoverageTable;
    fn valueRecord(): !ValueRecord;
    fn positionForGlyph(gid: GlyphId16): !ValueRecord?;
}

export class SinglePosFormat2 {
    data: FontData,
    coverageOffset: Offset16,
    valueFormat: ValueFormat,
    valueCount: u16,
    fn read(data: FontData): !SinglePosFormat2;
    fn coverage(): !CoverageTable;
    fn getValueRecord(index: usize): !ValueRecord;
    fn positionForGlyph(gid: GlyphId16): !ValueRecord?;
}

export class SinglePos {
    data: FontData,
    format: SinglePosFormat,
    fn read(data: FontData): !SinglePos;
    fn asFormat1(): SinglePosFormat1?;
    fn asFormat2(): SinglePosFormat2?;
    fn positionForGlyph(gid: GlyphId16): !ValueRecord?;
}

export enum PairPosFormat {
    Format1,
    Format2
}

export class PairAdjustment {
    value1: ValueRecord,
    value2: ValueRecord,
}

export class PairValueRecord {
    secondGlyph: GlyphId16,
    valueRecord1: ValueRecord,
    valueRecord2: ValueRecord,
    fn read(data: FontData, offset: usize, vf1: ValueFormat, vf2: ValueFormat): !PairValueRecord;
}

export class PairSet {
    data: FontData,
    pairValueCount: u16,
    valueFormat1: ValueFormat,
    valueFormat2: ValueFormat,
    recordStride: usize,
    fn read(data: FontData, vf1: ValueFormat, vf2: ValueFormat): !PairSet;
    fn len(): usize;
    fn getRecord(index: usize): !PairValueRecord;
    fn findSecondGlyph(secondGlyph: GlyphId16): !PairValueRecord?;
}

export class PairPosFormat1 {
    data: FontData,
    coverageOffset: Offset16,
    valueFormat1: ValueFormat,
    valueFormat2: ValueFormat,
    pairSetCount: u16,
    fn read(data: FontData): !PairPosFormat1;
    fn coverage(): !CoverageTable;
    fn getPairSet(index: usize): !PairSet;
    fn adjustmentForPair(first: GlyphId16, second: GlyphId16): !PairAdjustment?;
}

export class Class2Record {
    valueRecord1: ValueRecord,
    valueRecord2: ValueRecord,
}

export class Class1Record {
    data: FontData,
    rowOffset: usize,
    class2Count: u16,
    valueFormat1: ValueFormat,
    valueFormat2: ValueFormat,
    class2Stride: usize,
    fn len(): usize;
    fn getClass2Record(class2: usize): !Class2Record;
}

export class PairPosFormat2 {
    data: FontData,
    coverageOffset: Offset16,
    valueFormat1: ValueFormat,
    valueFormat2: ValueFormat,
    classDef1Offset: Offset16,
    classDef2Offset: Offset16,
    class1Count: u16,
    class2Count: u16,
    class2Stride: usize,
    class1Stride: usize,
    fn read(data: FontData): !PairPosFormat2;
    fn coverage(): !CoverageTable;
    fn classDef1(): !ClassDef;
    fn classDef2(): !ClassDef;
    fn getClass1Record(class1: usize): !Class1Record;
    fn adjustmentForPair(first: GlyphId16, second: GlyphId16): !PairAdjustment?;
}

export class PairPos {
    data: FontData,
    format: PairPosFormat,
    fn read(data: FontData): !PairPos;
    fn asFormat1(): PairPosFormat1?;
    fn asFormat2(): PairPosFormat2?;
    fn adjustmentForPair(first: GlyphId16, second: GlyphId16): !PairAdjustment?;
}

export class EntryExitRecord {
    entryAnchorOffset: Offset16,
    exitAnchorOffset: Offset16,
    fn read(data: FontData, offset: usize): !EntryExitRecord;
    fn entryAnchor(cursiveData: FontData): !AnchorTable?;
    fn exitAnchor(cursiveData: FontData): !AnchorTable?;
}

export class CursivePos {
    data: FontData,
    coverageOffset: Offset16,
    entryExitCount: u16,
    fn read(data: FontData): !CursivePos;
    fn len(): usize;
    fn coverage(): !CoverageTable;
    fn getEntryExitRecord(index: usize): !EntryExitRecord;
    fn recordForGlyph(gid: GlyphId16): !EntryExitRecord?;
}

export class MarkBasePos {
    data: FontData,
    markCoverageOffset: Offset16,
    baseCoverageOffset: Offset16,
    markClassCount: u16,
    markArrayOffset: Offset16,
    baseArrayOffset: Offset16,
    fn read(data: FontData): !MarkBasePos;
    fn markCoverage(): !CoverageTable;
    fn baseCoverage(): !CoverageTable;
    fn markArray(): !MarkArray;
    fn baseArray(): !BaseArray;
}

export class MarkLigPos {
    data: FontData,
    markCoverageOffset: Offset16,
    ligatureCoverageOffset: Offset16,
    markClassCount: u16,
    markArrayOffset: Offset16,
    ligatureArrayOffset: Offset16,
    fn read(data: FontData): !MarkLigPos;
    fn markCoverage(): !CoverageTable;
    fn ligatureCoverage(): !CoverageTable;
    fn markArray(): !MarkArray;
    fn ligatureArray(): !LigatureArray;
}

export class MarkMarkPos {
    data: FontData,
    mark1CoverageOffset: Offset16,
    mark2CoverageOffset: Offset16,
    markClassCount: u16,
    mark1ArrayOffset: Offset16,
    mark2ArrayOffset: Offset16,
    fn read(data: FontData): !MarkMarkPos;
    fn mark1Coverage(): !CoverageTable;
    fn mark2Coverage(): !CoverageTable;
    fn mark1Array(): !MarkArray;
    fn mark2Array(): !BaseArray;
}

export class PosSequenceRule {
    data: FontData,
    glyphCount: u16,
    seqLookupCount: u16,
    fn read(data: FontData): !PosSequenceRule;
    fn inputSequence(): !GlyphId16Array;
    fn seqLookupRecords(): !SequenceLookupRecordArray;
}

export class PosSequenceRuleSet {
    data: FontData,
    ruleCount: u16,
    fn read(data: FontData): !PosSequenceRuleSet;
    fn len(): usize;
    fn getRule(index: usize): !PosSequenceRule;
}

export class PosClassSequenceRule {
    data: FontData,
    glyphCount: u16,
    seqLookupCount: u16,
    fn read(data: FontData): !PosClassSequenceRule;
    fn inputSequence(): !U16Array;
    fn seqLookupRecords(): !SequenceLookupRecordArray;
}

export class PosClassSequenceRuleSet {
    data: FontData,
    ruleCount: u16,
    fn read(data: FontData): !PosClassSequenceRuleSet;
    fn len(): usize;
    fn getRule(index: usize): !PosClassSequenceRule;
}

export class ContextPosFormat1 {
    data: FontData,
    coverageOffset: Offset16,
    ruleSetCount: u16,
    fn read(data: FontData): !ContextPosFormat1;
    fn coverage(): !CoverageTable;
    fn getRuleSet(index: usize): !PosSequenceRuleSet?;
}

export class ContextPosFormat2 {
    data: FontData,
    coverageOffset: Offset16,
    classDefOffset: Offset16,
    classRuleSetCount: u16,
    fn read(data: FontData): !ContextPosFormat2;
    fn coverage(): !CoverageTable;
    fn classDef(): !ClassDef;
    fn getClassRuleSet(index: usize): !PosClassSequenceRuleSet?;
}

export class ContextPosFormat3 {
    data: FontData,
    glyphCount: u16,
    seqLookupCount: u16,
    fn read(data: FontData): !ContextPosFormat3;
    fn getCoverage(index: usize): !CoverageTable;
    fn seqLookupRecords(): !SequenceLookupRecordArray;
}

export class ContextPos {
    data: FontData,
    format: ContextFormat,
    fn read(data: FontData): !ContextPos;
    fn asFormat1(): ContextPosFormat1?;
    fn asFormat2(): ContextPosFormat2?;
    fn asFormat3(): ContextPosFormat3?;
}

export class ChainedPosRule {
    data: FontData,
    backtrackGlyphCount: u16,
    inputGlyphCount: u16,
    lookaheadGlyphCount: u16,
    seqLookupCount: u16,
    inputOffset: usize,
    lookaheadOffset: usize,
    seqLookupOffset: usize,
    fn read(data: FontData): !ChainedPosRule;
    fn backtrackSequence(): !GlyphId16Array;
    fn inputSequence(): !GlyphId16Array;
    fn lookaheadSequence(): !GlyphId16Array;
    fn seqLookupRecords(): !SequenceLookupRecordArray;
}

export class ChainedPosRuleSet {
    data: FontData,
    ruleCount: u16,
    fn read(data: FontData): !ChainedPosRuleSet;
    fn len(): usize;
    fn getRule(index: usize): !ChainedPosRule;
}

export class ChainedPosClassRule {
    data: FontData,
    backtrackGlyphCount: u16,
    inputGlyphCount: u16,
    lookaheadGlyphCount: u16,
    seqLookupCount: u16,
    inputOffset: usize,
    lookaheadOffset: usize,
    seqLookupOffset: usize,
    fn read(data: FontData): !ChainedPosClassRule;
    fn backtrackSequence(): !U16Array;
    fn inputSequence(): !U16Array;
    fn lookaheadSequence(): !U16Array;
    fn seqLookupRecords(): !SequenceLookupRecordArray;
}

export class ChainedPosClassRuleSet {
    data: FontData,
    ruleCount: u16,
    fn read(data: FontData): !ChainedPosClassRuleSet;
    fn len(): usize;
    fn getRule(index: usize): !ChainedPosClassRule;
}

export class ChainedContextPosFormat1 {
    data: FontData,
    coverageOffset: Offset16,
    ruleSetCount: u16,
    fn read(data: FontData): !ChainedContextPosFormat1;
    fn coverage(): !CoverageTable;
    fn getRuleSet(index: usize): !ChainedPosRuleSet?;
}

export class ChainedContextPosFormat2 {
    data: FontData,
    coverageOffset: Offset16,
    backtrackClassDefOffset: Offset16,
    inputClassDefOffset: Offset16,
    lookaheadClassDefOffset: Offset16,
    classRuleSetCount: u16,
    fn read(data: FontData): !ChainedContextPosFormat2;
    fn coverage(): !CoverageTable;
    fn backtrackClassDef(): !ClassDef;
    fn inputClassDef(): !ClassDef;
    fn lookaheadClassDef(): !ClassDef;
    fn getClassRuleSet(index: usize): !ChainedPosClassRuleSet?;
}

export class ChainedContextPosFormat3 {
    data: FontData,
    backtrackGlyphCount: u16,
    inputGlyphCount: u16,
    lookaheadGlyphCount: u16,
    seqLookupCount: u16,
    inputCoveragesOffset: usize,
    lookaheadCoveragesOffset: usize,
    seqLookupOffset: usize,
    fn read(data: FontData): !ChainedContextPosFormat3;
    fn getBacktrackCoverage(index: usize): !CoverageTable;
    fn getInputCoverage(index: usize): !CoverageTable;
    fn getLookaheadCoverage(index: usize): !CoverageTable;
    fn seqLookupRecords(): !SequenceLookupRecordArray;
}

export class ChainedContextPos {
    data: FontData,
    format: ContextFormat,
    fn read(data: FontData): !ChainedContextPos;
    fn asFormat1(): ChainedContextPosFormat1?;
    fn asFormat2(): ChainedContextPosFormat2?;
    fn asFormat3(): ChainedContextPosFormat3?;
}

export class ExtensionPos {
    data: FontData,
    extensionLookupType: u16,
    extensionOffset: Offset32,
    fn read(data: FontData): !ExtensionPos;
    fn lookupType(): GposLookupType?;
    fn extensionData(): !FontData;
}

export class ResolvedGposSubtable {
    lookupType: GposLookupType,
    data: FontData,
}

export class Gpos {
    data: FontData,
    version: MajorMinor,
    scriptListOffset: Offset16,
    featureListOffset: Offset16,
    lookupListOffset: Offset16,
    featureVariationsOffset: Offset32,
    fn read(data: FontData): !Gpos;
    fn scriptList(): !ScriptList;
    fn featureList(): !FeatureList;
    fn lookupList(): !LookupList;
    fn featureVariations(): !FeatureVariations?;
    fn getLookup(lookupIndex: usize): !LookupHeader;
    fn resolveSubtable(lookup: LookupHeader, subtableIndex: usize): !ResolvedGposSubtable;
    fn applySinglePos(lookupIndex: usize, gid: GlyphId16): !ValueRecord?;
    fn applyPairPos(lookupIndex: usize, first: GlyphId16, second: GlyphId16): !PairAdjustment?;
}

export enum BaseCoordFormat {
    Format1,
    Format2,
    Format3
}

export class BaseCoordFormat1 {
    coordinate: i16,
    fn read(data: FontData): !BaseCoordFormat1;
}

export class BaseCoordFormat2 {
    coordinate: i16,
    referenceGlyph: GlyphId16,
    baseCoordPoint: u16,
    fn read(data: FontData): !BaseCoordFormat2;
}

export class BaseCoordFormat3 {
    data: FontData,
    coordinate: i16,
    deviceOffset: Offset16,
    fn read(data: FontData): !BaseCoordFormat3;
    fn device(): !DeviceOrVariationIndex?;
}

export class BaseCoord {
    data: FontData,
    format: BaseCoordFormat,
    coordinate: i16,
    referenceGlyphVal: GlyphId16?,
    baseCoordPointVal: u16?,
    deviceOffsetVal: Offset16,
    fn read(data: FontData): !BaseCoord;
    fn referenceGlyph(): GlyphId16?;
    fn baseCoordPoint(): u16?;
    fn device(): !DeviceOrVariationIndex?;
}

export class FeatMinMaxRecord {
    featureTableTag: Tag,
    minCoordOffset: Offset16,
    maxCoordOffset: Offset16,
    fn read(data: FontData, offset: usize): !FeatMinMaxRecord;
    fn minCoord(minMaxData: FontData): !BaseCoord?;
    fn maxCoord(minMaxData: FontData): !BaseCoord?;
}

export class MinMax {
    data: FontData,
    minCoordOffset: Offset16,
    maxCoordOffset: Offset16,
    featMinMaxCount: u16,
    fn read(data: FontData): !MinMax;
    fn minCoord(): !BaseCoord?;
    fn maxCoord(): !BaseCoord?;
    fn getFeatRecord(index: usize): !FeatMinMaxRecord;
    fn findFeatRecord(tag: Tag): !FeatMinMaxRecord?;
}

export class BaseValues {
    data: FontData,
    defaultBaselineIndex: u16,
    baseCoordCount: u16,
    fn read(data: FontData): !BaseValues;
    fn len(): usize;
    fn getBaseCoord(index: usize): !BaseCoord;
    fn defaultBaseCoord(): !BaseCoord;
}

export class BaseLangSysRecord {
    baseLangSysTag: Tag,
    minMaxOffset: Offset16,
    fn read(data: FontData, offset: usize): !BaseLangSysRecord;
    fn resolve(baseScriptData: FontData): !MinMax;
}

export class BaseScript {
    data: FontData,
    baseValuesOffset: Offset16,
    defaultMinMaxOffset: Offset16,
    baseLangSysCount: u16,
    fn read(data: FontData): !BaseScript;
    fn baseValues(): !BaseValues?;
    fn defaultMinMax(): !MinMax?;
    fn getLangSysRecord(index: usize): !BaseLangSysRecord;
    fn findMinMax(langSysTag: Tag): !MinMax?;
}

export class BaseScriptRecord {
    baseScriptTag: Tag,
    baseScriptOffset: Offset16,
    fn read(data: FontData, offset: usize): !BaseScriptRecord;
    fn resolve(listData: FontData): !BaseScript;
}

export class BaseScriptList {
    data: FontData,
    baseScriptCount: u16,
    fn read(data: FontData): !BaseScriptList;
    fn len(): usize;
    fn getRecord(index: usize): !BaseScriptRecord;
    fn getBaseScript(index: usize): !BaseScript;
    fn findBaseScript(tag: Tag): !BaseScript?;
}

export class BaseTagList {
    data: FontData,
    baseTagCount: u16,
    fn read(data: FontData): !BaseTagList;
    fn len(): usize;
    fn baselineTags(): !TagArray;
    fn getTag(index: usize): Tag?;
    fn findTagIndex(tag: Tag): usize?;
}

export class BaseAxis {
    data: FontData,
    baseTagListOffset: Offset16,
    baseScriptListOffset: Offset16,
    fn read(data: FontData): !BaseAxis;
    fn baseTagList(): !BaseTagList?;
    fn baseScriptList(): !BaseScriptList;
}

export class Base {
    data: FontData,
    version: MajorMinor,
    horizAxisOffset: Offset16,
    vertAxisOffset: Offset16,
    itemVarStoreOffset: Offset32,
    fn read(data: FontData): !Base;
    fn horizAxis(): !BaseAxis?;
    fn vertAxis(): !BaseAxis?;
    fn itemVarStoreData(): !FontData?;
}

export class JstfModList {
    data: FontData,
    lookupCount: u16,
    fn read(data: FontData): !JstfModList;
    fn len(): usize;
    fn lookupIndices(): !U16Array;
    fn getLookupIndex(index: usize): u16?;
}

export class ExtenderGlyphList {
    data: FontData,
    glyphCount: u16,
    fn read(data: FontData): !ExtenderGlyphList;
    fn len(): usize;
    fn extenderGlyphs(): !GlyphId16Array;
    fn getGlyph(index: usize): GlyphId16?;
}

export class JstfPriority {
    data: FontData,
    shrinkageEnableGsubOffset: Offset16,
    shrinkageDisableGsubOffset: Offset16,
    shrinkageEnableGposOffset: Offset16,
    shrinkageDisableGposOffset: Offset16,
    shrinkageJstfMaxOffset: Offset16,
    extensionEnableGsubOffset: Offset16,
    extensionDisableGsubOffset: Offset16,
    extensionEnableGposOffset: Offset16,
    extensionDisableGposOffset: Offset16,
    extensionJstfMaxOffset: Offset16,
    fn read(data: FontData): !JstfPriority;
    fn shrinkageEnableGsub(): !JstfModList?;
    fn shrinkageDisableGsub(): !JstfModList?;
    fn shrinkageEnableGpos(): !JstfModList?;
    fn shrinkageDisableGpos(): !JstfModList?;
    fn shrinkageJstfMaxData(): !FontData?;
    fn extensionEnableGsub(): !JstfModList?;
    fn extensionDisableGsub(): !JstfModList?;
    fn extensionEnableGpos(): !JstfModList?;
    fn extensionDisableGpos(): !JstfModList?;
    fn extensionJstfMaxData(): !FontData?;
}

export class JstfLangSys {
    data: FontData,
    priorityCount: u16,
    fn read(data: FontData): !JstfLangSys;
    fn len(): usize;
    fn getPriority(index: usize): !JstfPriority;
}

export class JstfLangSysRecord {
    jstfLangSysTag: Tag,
    jstfLangSysOffset: Offset16,
    fn read(data: FontData, offset: usize): !JstfLangSysRecord;
    fn resolve(scriptData: FontData): !JstfLangSys;
}

export class JstfScript {
    data: FontData,
    extenderGlyphOffset: Offset16,
    defJstfLangSysOffset: Offset16,
    jstfLangSysCount: u16,
    fn read(data: FontData): !JstfScript;
    fn extenderGlyphs(): !ExtenderGlyphList?;
    fn defaultLangSys(): !JstfLangSys?;
    fn getLangSysRecord(index: usize): !JstfLangSysRecord;
    fn findLangSys(tag: Tag): !JstfLangSys?;
}

export class JstfScriptRecord {
    jstfScriptTag: Tag,
    jstfScriptOffset: Offset16,
    fn read(data: FontData, offset: usize): !JstfScriptRecord;
    fn resolve(jstfData: FontData): !JstfScript;
}

export class Jstf {
    data: FontData,
    version: MajorMinor,
    jstfScriptCount: u16,
    fn read(data: FontData): !Jstf;
    fn len(): usize;
    fn getRecord(index: usize): !JstfScriptRecord;
    fn getScript(index: usize): !JstfScript;
    fn findScript(tag: Tag): !JstfScript?;
}

export class MathValueRecord {
    value: FWord,
    deviceOffset: Offset16,
    fn read(data: FontData, offset: usize): !MathValueRecord;
    fn valueI16(): i16;
    fn resolveDevice(parentData: FontData): !DeviceOrVariationIndex?;
}

export class MathConstants {
    data: FontData,
    fn read(data: FontData): !MathConstants;
    fn scriptPercentScaleDown(): !i16;
    fn scriptScriptPercentScaleDown(): !i16;
    fn delimitedSubFormulaMinHeight(): !UfWord;
    fn displayOperatorMinHeight(): !UfWord;
    fn mathLeading(): !MathValueRecord;
    fn axisHeight(): !MathValueRecord;
    fn accentBaseHeight(): !MathValueRecord;
    fn flattenedAccentBaseHeight(): !MathValueRecord;
    fn subscriptShiftDown(): !MathValueRecord;
    fn subscriptTopMax(): !MathValueRecord;
    fn subscriptBaselineDropMin(): !MathValueRecord;
    fn superscriptShiftUp(): !MathValueRecord;
    fn superscriptShiftUpCramped(): !MathValueRecord;
    fn superscriptBottomMin(): !MathValueRecord;
    fn superscriptBaselineDropMax(): !MathValueRecord;
    fn subSuperscriptGapMin(): !MathValueRecord;
    fn superscriptBottomMaxWithSubscript(): !MathValueRecord;
    fn spaceAfterScript(): !MathValueRecord;
    fn upperLimitGapMin(): !MathValueRecord;
    fn upperLimitBaselineRiseMin(): !MathValueRecord;
    fn lowerLimitGapMin(): !MathValueRecord;
    fn lowerLimitBaselineDropMin(): !MathValueRecord;
    fn stackTopShiftUp(): !MathValueRecord;
    fn stackTopDisplayStyleShiftUp(): !MathValueRecord;
    fn stackBottomShiftDown(): !MathValueRecord;
    fn stackBottomDisplayStyleShiftDown(): !MathValueRecord;
    fn stackGapMin(): !MathValueRecord;
    fn stackDisplayStyleGapMin(): !MathValueRecord;
    fn stretchStackTopShiftUp(): !MathValueRecord;
    fn stretchStackBottomShiftDown(): !MathValueRecord;
    fn stretchStackGapAboveMin(): !MathValueRecord;
    fn stretchStackGapBelowMin(): !MathValueRecord;
    fn fractionNumeratorShiftUp(): !MathValueRecord;
    fn fractionNumeratorDisplayStyleShiftUp(): !MathValueRecord;
    fn fractionDenominatorShiftDown(): !MathValueRecord;
    fn fractionDenominatorDisplayStyleShiftDown(): !MathValueRecord;
    fn fractionNumeratorGapMin(): !MathValueRecord;
    fn fractionNumDisplayStyleGapMin(): !MathValueRecord;
    fn fractionRuleThickness(): !MathValueRecord;
    fn fractionDenominatorGapMin(): !MathValueRecord;
    fn fractionDenomDisplayStyleGapMin(): !MathValueRecord;
    fn skewedFractionHorizontalGap(): !MathValueRecord;
    fn skewedFractionVerticalGap(): !MathValueRecord;
    fn overbarVerticalGap(): !MathValueRecord;
    fn overbarRuleThickness(): !MathValueRecord;
    fn overbarExtraAscender(): !MathValueRecord;
    fn underbarVerticalGap(): !MathValueRecord;
    fn underbarRuleThickness(): !MathValueRecord;
    fn underbarExtraDescender(): !MathValueRecord;
    fn radicalVerticalGap(): !MathValueRecord;
    fn radicalDisplayStyleVerticalGap(): !MathValueRecord;
    fn radicalRuleThickness(): !MathValueRecord;
    fn radicalExtraAscender(): !MathValueRecord;
    fn radicalKernBeforeDegree(): !MathValueRecord;
    fn radicalKernAfterDegree(): !MathValueRecord;
    fn radicalDegreeBottomRaisePercent(): !i16;
}

export class MathItalicsCorrectionInfo {
    data: FontData,
    coverageOffset: Offset16,
    italicsCorrectionCount: u16,
    fn read(data: FontData): !MathItalicsCorrectionInfo;
    fn coverage(): !CoverageTable;
    fn getItalicsCorrection(index: usize): !MathValueRecord;
    fn italicsCorrectionForGlyph(gid: GlyphId16): !MathValueRecord?;
}

export class MathTopAccentAttachment {
    data: FontData,
    topAccentCoverageOffset: Offset16,
    topAccentAttachmentCount: u16,
    fn read(data: FontData): !MathTopAccentAttachment;
    fn topAccentCoverage(): !CoverageTable;
    fn getTopAccentAttachment(index: usize): !MathValueRecord;
    fn topAccentForGlyph(gid: GlyphId16): !MathValueRecord?;
}

export class MathKern {
    data: FontData,
    heightCount: u16,
    fn read(data: FontData): !MathKern;
    fn correctionHeight(index: usize): !MathValueRecord;
    fn kernValue(index: usize): !MathValueRecord;
    fn kernAtHeight(height: i16): !MathValueRecord;
}

export class MathKernInfoRecord {
    topRightMathKernOffset: Offset16,
    topLeftMathKernOffset: Offset16,
    bottomRightMathKernOffset: Offset16,
    bottomLeftMathKernOffset: Offset16,
    fn read(data: FontData, offset: usize): !MathKernInfoRecord;
    fn topRightMathKern(kernInfoData: FontData): !MathKern?;
    fn topLeftMathKern(kernInfoData: FontData): !MathKern?;
    fn bottomRightMathKern(kernInfoData: FontData): !MathKern?;
    fn bottomLeftMathKern(kernInfoData: FontData): !MathKern?;
}

export class MathKernInfo {
    data: FontData,
    mathKernCoverageOffset: Offset16,
    mathKernCount: u16,
    fn read(data: FontData): !MathKernInfo;
    fn mathKernCoverage(): !CoverageTable;
    fn getRecord(index: usize): !MathKernInfoRecord;
    fn recordForGlyph(gid: GlyphId16): !MathKernInfoRecord?;
}

export class MathGlyphInfo {
    data: FontData,
    mathItalicsCorrectionInfoOffset: Offset16,
    mathTopAccentAttachmentOffset: Offset16,
    extendedShapeCoverageOffset: Offset16,
    mathKernInfoOffset: Offset16,
    fn read(data: FontData): !MathGlyphInfo;
    fn mathItalicsCorrectionInfo(): !MathItalicsCorrectionInfo?;
    fn mathTopAccentAttachment(): !MathTopAccentAttachment?;
    fn extendedShapeCoverage(): !CoverageTable?;
    fn mathKernInfo(): !MathKernInfo?;
    fn isExtendedShape(gid: GlyphId16): bool;
}

export class GlyphVariantRecord {
    variantGlyph: GlyphId16,
    advanceMeasurement: UfWord,
    fn read(data: FontData, offset: usize): !GlyphVariantRecord;
}

export class GlyphPartRecord {
    glyphId: GlyphId16,
    startConnectorLength: UfWord,
    endConnectorLength: UfWord,
    fullAdvance: UfWord,
    partFlags: u16,
    fn read(data: FontData, offset: usize): !GlyphPartRecord;
    fn isExtender(): bool;
}

export class GlyphAssembly {
    data: FontData,
    italicsCorrection: MathValueRecord,
    partCount: u16,
    fn read(data: FontData): !GlyphAssembly;
    fn len(): usize;
    fn getPart(index: usize): !GlyphPartRecord;
}

export class MathGlyphConstruction {
    data: FontData,
    glyphAssemblyOffset: Offset16,
    variantCount: u16,
    fn read(data: FontData): !MathGlyphConstruction;
    fn len(): usize;
    fn glyphAssembly(): !GlyphAssembly?;
    fn getVariant(index: usize): !GlyphVariantRecord;
}

export class MathVariants {
    data: FontData,
    minConnectorOverlap: UfWord,
    vertGlyphCoverageOffset: Offset16,
    horizGlyphCoverageOffset: Offset16,
    vertGlyphCount: u16,
    horizGlyphCount: u16,
    fn read(data: FontData): !MathVariants;
    fn vertGlyphCoverage(): !CoverageTable?;
    fn horizGlyphCoverage(): !CoverageTable?;
    fn getVertGlyphConstruction(index: usize): !MathGlyphConstruction;
    fn getHorizGlyphConstruction(index: usize): !MathGlyphConstruction;
    fn vertConstructionForGlyph(gid: GlyphId16): !MathGlyphConstruction?;
    fn horizConstructionForGlyph(gid: GlyphId16): !MathGlyphConstruction?;
}

export class MathTable {
    data: FontData,
    version: MajorMinor,
    mathConstantsOffset: Offset16,
    mathGlyphInfoOffset: Offset16,
    mathVariantsOffset: Offset16,
    fn read(data: FontData): !MathTable;
    fn mathConstants(): !MathConstants?;
    fn mathGlyphInfo(): !MathGlyphInfo?;
    fn mathVariants(): !MathVariants?;
}

export class PaletteType {
    bits: u32,
    fn fromBits(bits: u32): PaletteType;
    fn toBits(): u32;
    fn isUsableWithLightBackground(): bool;
    fn isUsableWithDarkBackground(): bool;
    fn isEmpty(): bool;
    fn contains(mask: u32): bool;
    fn eql(other: PaletteType): bool;
}

export class ColorRecord {
    blue: u8,
    green: u8,
    red: u8,
    alpha: u8,
    fn new(red: u8, green: u8, blue: u8, alpha: u8): ColorRecord;
    fn read(data: FontData, offset: usize): !ColorRecord;
    fn toRgbaU32(): u32;
    fn toArgbU32(): u32;
    fn redF32(): f32;
    fn greenF32(): f32;
    fn blueF32(): f32;
    fn alphaF32(): f32;
    fn withMultipliedAlpha(factor: f32): ColorRecord;
    fn eql(other: ColorRecord): bool;
}

export class Cpal {
    data: FontData,
    version: u16,
    numPaletteEntries: u16,
    numPalettes: u16,
    numColorRecords: u16,
    colorRecordsArrayOffset: Offset32,
    colorRecordIndicesOffset: usize,
    paletteTypesArrayOffset: Offset32,
    paletteLabelsArrayOffset: Offset32,
    paletteEntryLabelsArrayOffset: Offset32,
    fn read(data: FontData): !Cpal;
    fn paletteEntryCount(): u16;
    fn paletteCount(): u16;
    fn colorRecordCount(): u16;
    fn colorRecordIndex(paletteIndex: u16): u16?;
    fn colorRecordIndices(): !U16Array;
    fn colorRecord(recordIndex: usize): ColorRecord?;
    fn paletteEntry(paletteIndex: u16, entryIndex: u16): ColorRecord?;
    fn paletteType(paletteIndex: u16): PaletteType?;
    fn paletteTypesArray(): !U32Array?;
    fn paletteLabel(paletteIndex: u16): NameId?;
    fn paletteLabelsArray(): !U16Array?;
    fn paletteEntryLabel(entryIndex: u16): NameId?;
    fn paletteEntryLabelsArray(): !U16Array?;
    fn findPaletteWithFlags(mask: u32): u16?;
}

export class BaseGlyphRecord {
    glyphId: GlyphId16,
    firstLayerIndex: u16,
    numLayers: u16,
    fn read(data: FontData, offset: usize): !BaseGlyphRecord;
    fn endLayerIndex(): usize;
    fn eql(other: BaseGlyphRecord): bool;
}

export class LayerRecord {
    glyphId: GlyphId16,
    paletteIndex: u16,
    fn read(data: FontData, offset: usize): !LayerRecord;
    fn usesForegroundColor(): bool;
    fn eql(other: LayerRecord): bool;
}

export class BaseGlyphPaintRecord {
    glyphId: GlyphId16,
    paintOffset: Offset32,
    fn read(data: FontData, offset: usize): !BaseGlyphPaintRecord;
}

export class BaseGlyphList {
    data: FontData,
    numBaseGlyphPaintRecords: u32,
    fn read(data: FontData): !BaseGlyphList;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): BaseGlyphPaintRecord?;
    fn paintAt(index: usize): !Paint;
    fn findRecord(glyphId: GlyphId16): BaseGlyphPaintRecord?;
    fn findPaint(glyphId: GlyphId16): !Paint?;
}

export class LayerList {
    data: FontData,
    numLayers: u32,
    fn read(data: FontData): !LayerList;
    fn len(): usize;
    fn isEmpty(): bool;
    fn paintOffset(index: usize): Offset32?;
    fn paint(index: usize): !Paint;
    fn offsets(): !Offset32Array;
}

export class Clip {
    startGlyphId: GlyphId16,
    endGlyphId: GlyphId16,
    clipBoxOffset: Offset24,
    fn read(data: FontData, offset: usize): !Clip;
    fn contains(glyphId: GlyphId16): bool;
}

export class ClipBox {
    format: u8,
    xMin: FWord,
    yMin: FWord,
    xMax: FWord,
    yMax: FWord,
    varIndexBase: u32,
    isVariable: bool,
    fn read(data: FontData): !ClipBox;
    fn width(): i32;
    fn height(): i32;
}

export class ClipList {
    data: FontData,
    format: u8,
    numClips: u32,
    fn read(data: FontData): !ClipList;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): Clip?;
    fn resolveClipBox(clip: Clip): !ClipBox;
    fn clipBoxForGlyph(glyphId: GlyphId16): !ClipBox?;
}

export enum Extend {
    Pad,
    Repeat,
    Reflect
}

export fn extendFromU8(raw: u8): !Extend;
export fn extendToU8(ext: Extend): u8;
export class ColorStop {
    stopOffset: F2Dot14,
    paletteIndex: u16,
    alpha: F2Dot14,
    fn read(data: FontData, offset: usize): !ColorStop;
    fn usesForegroundColor(): bool;
    fn stopOffsetF32(): f32;
    fn alphaF32(): f32;
}

export class VarColorStop {
    stopOffset: F2Dot14,
    paletteIndex: u16,
    alpha: F2Dot14,
    varIndexBase: u32,
    fn read(data: FontData, offset: usize): !VarColorStop;
    fn usesForegroundColor(): bool;
    fn stopOffsetF32(): f32;
    fn alphaF32(): f32;
}

export class ColorLine {
    data: FontData,
    extend: Extend,
    numStops: u16,
    fn read(data: FontData): !ColorLine;
    fn len(): usize;
    fn isEmpty(): bool;
    fn stop(index: usize): ColorStop?;
}

export class VarColorLine {
    data: FontData,
    extend: Extend,
    numStops: u16,
    fn read(data: FontData): !VarColorLine;
    fn len(): usize;
    fn isEmpty(): bool;
    fn stop(index: usize): VarColorStop?;
}

export enum CompositeMode {
    Clear,
    Src,
    Dest,
    SrcOver,
    DestOver,
    SrcIn,
    DestIn,
    SrcOut,
    DestOut,
    SrcAtop,
    DestAtop,
    Xor,
    Plus,
    Screen,
    Overlay,
    Darken,
    Lighten,
    ColorDodge,
    ColorBurn,
    HardLight,
    SoftLight,
    Difference,
    Exclusion,
    Multiply,
    HslHue,
    HslSaturation,
    HslColor,
    HslLuminosity
}

export fn compositeModeFromU8(raw: u8): !CompositeMode;
export fn compositeModeToU8(mode: CompositeMode): u8;
export class Affine2x3 {
    xx: Fixed,
    yx: Fixed,
    xy: Fixed,
    yy: Fixed,
    dx: Fixed,
    dy: Fixed,
    fn identity(): Affine2x3;
    fn read(data: FontData): !Affine2x3;
    fn toF32Array(): [6]f32;
    fn transformPoint(x: f32, y: f32): [2]f32;
    fn isIdentity(): bool;
}

export class VarAffine2x3 {
    xx: Fixed,
    yx: Fixed,
    xy: Fixed,
    yy: Fixed,
    dx: Fixed,
    dy: Fixed,
    varIndexBase: u32,
    fn read(data: FontData): !VarAffine2x3;
    fn baseAffine(): Affine2x3;
}

export enum PaintFormat {
    ColrLayers,
    Solid,
    VarSolid,
    LinearGradient,
    VarLinearGradient,
    RadialGradient,
    VarRadialGradient,
    SweepGradient,
    VarSweepGradient,
    Glyph,
    ColrGlyph,
    Transform,
    VarTransform,
    Translate,
    VarTranslate,
    Scale,
    VarScale,
    ScaleAroundCenter,
    VarScaleAroundCenter,
    ScaleUniform,
    VarScaleUniform,
    ScaleUniformAroundCenter,
    VarScaleUniformAroundCenter,
    Rotate,
    VarRotate,
    RotateAroundCenter,
    VarRotateAroundCenter,
    Skew,
    VarSkew,
    SkewAroundCenter,
    VarSkewAroundCenter,
    Composite
}

export fn paintFormatFromU8(raw: u8): !PaintFormat;
export fn paintFormatToU8(fmt: PaintFormat): u8;
export class PaintColrLayers {
    data: FontData,
    numLayers: u8,
    firstLayerIndex: u32,
    fn read(data: FontData): !PaintColrLayers;
    fn endLayerIndex(): usize;
}

export class PaintSolid {
    data: FontData,
    paletteIndex: u16,
    alpha: F2Dot14,
    fn read(data: FontData): !PaintSolid;
    fn usesForegroundColor(): bool;
    fn alphaF32(): f32;
}

export class PaintVarSolid {
    data: FontData,
    paletteIndex: u16,
    alpha: F2Dot14,
    varIndexBase: u32,
    fn read(data: FontData): !PaintVarSolid;
    fn usesForegroundColor(): bool;
    fn alphaF32(): f32;
}

export class PaintLinearGradient {
    data: FontData,
    colorLineOffset: Offset24,
    x0: FWord,
    y0: FWord,
    x1: FWord,
    y1: FWord,
    x2: FWord,
    y2: FWord,
    fn read(data: FontData): !PaintLinearGradient;
    fn colorLine(): !ColorLine;
}

export class PaintVarLinearGradient {
    data: FontData,
    colorLineOffset: Offset24,
    x0: FWord,
    y0: FWord,
    x1: FWord,
    y1: FWord,
    x2: FWord,
    y2: FWord,
    varIndexBase: u32,
    fn read(data: FontData): !PaintVarLinearGradient;
    fn colorLine(): !VarColorLine;
}

export class PaintRadialGradient {
    data: FontData,
    colorLineOffset: Offset24,
    x0: FWord,
    y0: FWord,
    radius0: UfWord,
    x1: FWord,
    y1: FWord,
    radius1: UfWord,
    fn read(data: FontData): !PaintRadialGradient;
    fn colorLine(): !ColorLine;
}

export class PaintVarRadialGradient {
    data: FontData,
    colorLineOffset: Offset24,
    x0: FWord,
    y0: FWord,
    radius0: UfWord,
    x1: FWord,
    y1: FWord,
    radius1: UfWord,
    varIndexBase: u32,
    fn read(data: FontData): !PaintVarRadialGradient;
    fn colorLine(): !VarColorLine;
}

export class PaintSweepGradient {
    data: FontData,
    colorLineOffset: Offset24,
    centerX: FWord,
    centerY: FWord,
    startAngle: F2Dot14,
    endAngle: F2Dot14,
    fn read(data: FontData): !PaintSweepGradient;
    fn colorLine(): !ColorLine;
    fn startAngleDegrees(): f32;
    fn endAngleDegrees(): f32;
}

export class PaintVarSweepGradient {
    data: FontData,
    colorLineOffset: Offset24,
    centerX: FWord,
    centerY: FWord,
    startAngle: F2Dot14,
    endAngle: F2Dot14,
    varIndexBase: u32,
    fn read(data: FontData): !PaintVarSweepGradient;
    fn colorLine(): !VarColorLine;
    fn startAngleDegrees(): f32;
    fn endAngleDegrees(): f32;
}

export class PaintGlyph {
    data: FontData,
    paintOffset: Offset24,
    glyphId: GlyphId16,
    fn read(data: FontData): !PaintGlyph;
    fn paint(): !Paint;
}

export class PaintColrGlyph {
    data: FontData,
    glyphId: GlyphId16,
    fn read(data: FontData): !PaintColrGlyph;
}

export class PaintTransform {
    data: FontData,
    paintOffset: Offset24,
    transformOffset: Offset24,
    fn read(data: FontData): !PaintTransform;
    fn paint(): !Paint;
    fn transform(): !Affine2x3;
}

export class PaintVarTransform {
    data: FontData,
    paintOffset: Offset24,
    transformOffset: Offset24,
    fn read(data: FontData): !PaintVarTransform;
    fn paint(): !Paint;
    fn transform(): !VarAffine2x3;
}

export class PaintTranslate {
    data: FontData,
    paintOffset: Offset24,
    dx: FWord,
    dy: FWord,
    fn read(data: FontData): !PaintTranslate;
    fn paint(): !Paint;
}

export class PaintVarTranslate {
    data: FontData,
    paintOffset: Offset24,
    dx: FWord,
    dy: FWord,
    varIndexBase: u32,
    fn read(data: FontData): !PaintVarTranslate;
    fn paint(): !Paint;
}

export class PaintScale {
    data: FontData,
    paintOffset: Offset24,
    scaleX: F2Dot14,
    scaleY: F2Dot14,
    fn read(data: FontData): !PaintScale;
    fn paint(): !Paint;
}

export class PaintVarScale {
    data: FontData,
    paintOffset: Offset24,
    scaleX: F2Dot14,
    scaleY: F2Dot14,
    varIndexBase: u32,
    fn read(data: FontData): !PaintVarScale;
    fn paint(): !Paint;
}

export class PaintScaleAroundCenter {
    data: FontData,
    paintOffset: Offset24,
    scaleX: F2Dot14,
    scaleY: F2Dot14,
    centerX: FWord,
    centerY: FWord,
    fn read(data: FontData): !PaintScaleAroundCenter;
    fn paint(): !Paint;
}

export class PaintVarScaleAroundCenter {
    data: FontData,
    paintOffset: Offset24,
    scaleX: F2Dot14,
    scaleY: F2Dot14,
    centerX: FWord,
    centerY: FWord,
    varIndexBase: u32,
    fn read(data: FontData): !PaintVarScaleAroundCenter;
    fn paint(): !Paint;
}

export class PaintScaleUniform {
    data: FontData,
    paintOffset: Offset24,
    scale: F2Dot14,
    fn read(data: FontData): !PaintScaleUniform;
    fn paint(): !Paint;
}

export class PaintVarScaleUniform {
    data: FontData,
    paintOffset: Offset24,
    scale: F2Dot14,
    varIndexBase: u32,
    fn read(data: FontData): !PaintVarScaleUniform;
    fn paint(): !Paint;
}

export class PaintScaleUniformAroundCenter {
    data: FontData,
    paintOffset: Offset24,
    scale: F2Dot14,
    centerX: FWord,
    centerY: FWord,
    fn read(data: FontData): !PaintScaleUniformAroundCenter;
    fn paint(): !Paint;
}

export class PaintVarScaleUniformAroundCenter {
    data: FontData,
    paintOffset: Offset24,
    scale: F2Dot14,
    centerX: FWord,
    centerY: FWord,
    varIndexBase: u32,
    fn read(data: FontData): !PaintVarScaleUniformAroundCenter;
    fn paint(): !Paint;
}

export class PaintRotate {
    data: FontData,
    paintOffset: Offset24,
    angle: F2Dot14,
    fn read(data: FontData): !PaintRotate;
    fn paint(): !Paint;
    fn angleDegrees(): f32;
}

export class PaintVarRotate {
    data: FontData,
    paintOffset: Offset24,
    angle: F2Dot14,
    varIndexBase: u32,
    fn read(data: FontData): !PaintVarRotate;
    fn paint(): !Paint;
    fn angleDegrees(): f32;
}

export class PaintRotateAroundCenter {
    data: FontData,
    paintOffset: Offset24,
    angle: F2Dot14,
    centerX: FWord,
    centerY: FWord,
    fn read(data: FontData): !PaintRotateAroundCenter;
    fn paint(): !Paint;
    fn angleDegrees(): f32;
}

export class PaintVarRotateAroundCenter {
    data: FontData,
    paintOffset: Offset24,
    angle: F2Dot14,
    centerX: FWord,
    centerY: FWord,
    varIndexBase: u32,
    fn read(data: FontData): !PaintVarRotateAroundCenter;
    fn paint(): !Paint;
    fn angleDegrees(): f32;
}

export class PaintSkew {
    data: FontData,
    paintOffset: Offset24,
    xSkewAngle: F2Dot14,
    ySkewAngle: F2Dot14,
    fn read(data: FontData): !PaintSkew;
    fn paint(): !Paint;
    fn xSkewDegrees(): f32;
    fn ySkewDegrees(): f32;
}

export class PaintVarSkew {
    data: FontData,
    paintOffset: Offset24,
    xSkewAngle: F2Dot14,
    ySkewAngle: F2Dot14,
    varIndexBase: u32,
    fn read(data: FontData): !PaintVarSkew;
    fn paint(): !Paint;
    fn xSkewDegrees(): f32;
    fn ySkewDegrees(): f32;
}

export class PaintSkewAroundCenter {
    data: FontData,
    paintOffset: Offset24,
    xSkewAngle: F2Dot14,
    ySkewAngle: F2Dot14,
    centerX: FWord,
    centerY: FWord,
    fn read(data: FontData): !PaintSkewAroundCenter;
    fn paint(): !Paint;
    fn xSkewDegrees(): f32;
    fn ySkewDegrees(): f32;
}

export class PaintVarSkewAroundCenter {
    data: FontData,
    paintOffset: Offset24,
    xSkewAngle: F2Dot14,
    ySkewAngle: F2Dot14,
    centerX: FWord,
    centerY: FWord,
    varIndexBase: u32,
    fn read(data: FontData): !PaintVarSkewAroundCenter;
    fn paint(): !Paint;
    fn xSkewDegrees(): f32;
    fn ySkewDegrees(): f32;
}

export class PaintComposite {
    data: FontData,
    sourcePaintOffset: Offset24,
    compositeMode: CompositeMode,
    backdropPaintOffset: Offset24,
    fn read(data: FontData): !PaintComposite;
    fn sourcePaint(): !Paint;
    fn backdropPaint(): !Paint;
}

export class Paint {
    format: PaintFormat,
    rawFormat: u8,
    data: FontData,
    fn read(data: FontData): !Paint;
    fn minByteLenForFormat(fmt: PaintFormat): usize;
    fn isVariable(): bool;
    fn isFill(): bool;
    fn isTransform(): bool;
    fn asColrLayers(): !PaintColrLayers;
    fn asSolid(): !PaintSolid;
    fn asVarSolid(): !PaintVarSolid;
    fn asLinearGradient(): !PaintLinearGradient;
    fn asVarLinearGradient(): !PaintVarLinearGradient;
    fn asRadialGradient(): !PaintRadialGradient;
    fn asVarRadialGradient(): !PaintVarRadialGradient;
    fn asSweepGradient(): !PaintSweepGradient;
    fn asVarSweepGradient(): !PaintVarSweepGradient;
    fn asGlyph(): !PaintGlyph;
    fn asColrGlyph(): !PaintColrGlyph;
    fn asTransform(): !PaintTransform;
    fn asVarTransform(): !PaintVarTransform;
    fn asTranslate(): !PaintTranslate;
    fn asVarTranslate(): !PaintVarTranslate;
    fn asScale(): !PaintScale;
    fn asVarScale(): !PaintVarScale;
    fn asScaleAroundCenter(): !PaintScaleAroundCenter;
    fn asVarScaleAroundCenter(): !PaintVarScaleAroundCenter;
    fn asScaleUniform(): !PaintScaleUniform;
    fn asVarScaleUniform(): !PaintVarScaleUniform;
    fn asScaleUniformAroundCenter(): !PaintScaleUniformAroundCenter;
    fn asVarScaleUniformAroundCenter(): !PaintVarScaleUniformAroundCenter;
    fn asRotate(): !PaintRotate;
    fn asVarRotate(): !PaintVarRotate;
    fn asRotateAroundCenter(): !PaintRotateAroundCenter;
    fn asVarRotateAroundCenter(): !PaintVarRotateAroundCenter;
    fn asSkew(): !PaintSkew;
    fn asVarSkew(): !PaintVarSkew;
    fn asSkewAroundCenter(): !PaintSkewAroundCenter;
    fn asVarSkewAroundCenter(): !PaintVarSkewAroundCenter;
    fn asComposite(): !PaintComposite;
    fn childPaint(): !Paint?;
}

export class PaintGraphStats {
    nodeCount: usize,
    maxDepth: usize,
    hasVariablePaints: bool,
    glyphRefs: usize,
    colrGlyphRefs: usize,
    compositeNodes: usize,
    gradientNodes: usize,
}

export class Colr {
    data: FontData,
    version: u16,
    numBaseGlyphRecords: u16,
    baseGlyphRecordsOffset: Offset32,
    layerRecordsOffset: Offset32,
    numLayerRecords: u16,
    baseGlyphListOffset: Offset32,
    layerListOffset: Offset32,
    clipListOffset: Offset32,
    varIdxMapOffset: Offset32,
    itemVariationStoreOffset: Offset32,
    fn read(data: FontData): !Colr;
    fn isV1(): bool;
    fn baseGlyphRecord(index: usize): BaseGlyphRecord?;
    fn findV0BaseGlyph(glyphId: GlyphId16): BaseGlyphRecord?;
    fn layerRecord(index: usize): LayerRecord?;
    fn v0GlyphLayer(rec: BaseGlyphRecord, layerOffset: usize): LayerRecord?;
    fn baseGlyphList(): !BaseGlyphList?;
    fn layerList(): !LayerList?;
    fn clipList(): !ClipList?;
    fn varIndexMapData(): !FontData?;
    fn itemVariationStoreData(): !FontData?;
    fn v1Paint(glyphId: GlyphId16): !Paint?;
    fn v1ClipBox(glyphId: GlyphId16): !ClipBox?;
    fn containsGlyph(glyphId: GlyphId16): bool;
    fn validatePaintGraph(glyphId: GlyphId16): !PaintGraphStats;
    fn walkPaint(paint: Paint, depth: usize, layers: LayerList?, bgl: BaseGlyphList?, stats: &mut PaintGraphStats): !void;
}

export enum GraphicType {
    Jpg,
    Png,
    Tiff,
    Mask,
    Dupe,
    Flip,
    Unknown
}

export fn graphicTypeFromTag(tag: Tag): GraphicType;
export fn graphicTypeToTag(gt: GraphicType): Tag;
export class SbixGlyph {
    originOffsetX: i16,
    originOffsetY: i16,
    graphicTypeTag: Tag,
    graphicType: GraphicType,
    data: FontData,
    fn read(data: FontData): !SbixGlyph;
    fn payloadBytes(): &[]u8;
    fn duplicateGlyphId(): GlyphId16?;
    fn hasPngSignature(): bool;
    fn hasJpegSignature(): bool;
}

export class SbixStrike {
    data: FontData,
    ppem: u16,
    ppi: u16,
    numGlyphs: u16,
    fn read(data: FontData, numGlyphs: u16): !SbixStrike;
    fn glyphDataOffsets(): !U32Array;
    fn glyphDataRange(glyphId: GlyphId16): [2]usize?;
    fn glyphDataRaw(glyphId: GlyphId16): !SbixGlyph?;
    fn glyphData(glyphId: GlyphId16): !SbixGlyph?;
    fn populatedGlyphCount(): usize;
}

export class Sbix {
    data: FontData,
    version: u16,
    flags: u16,
    numStrikes: u32,
    numGlyphs: u16,
    fn read(data: FontData, numGlyphs: u16): !Sbix;
    fn strikeCount(): usize;
    fn shouldDrawOutlines(): bool;
    fn strikeOffsets(): !Offset32Array;
    fn strike(index: usize): !SbixStrike;
    fn bestStrikeForPpem(targetPpem: u16): !SbixStrike?;
}

export class SbitLineMetrics {
    ascender: i8,
    descender: i8,
    widthMax: u8,
    caretSlopeNumerator: i8,
    caretSlopeDenominator: i8,
    caretOffset: i8,
    minOriginSb: i8,
    minAdvanceSb: i8,
    maxBeforeBl: i8,
    minAfterBl: i8,
    pad1: i8,
    pad2: i8,
    fn read(data: FontData, offset: usize): !SbitLineMetrics;
    fn lineHeight(): i16;
}

export class BigGlyphMetrics {
    height: u8,
    width: u8,
    horiBearingX: i8,
    horiBearingY: i8,
    horiAdvance: u8,
    vertBearingX: i8,
    vertBearingY: i8,
    vertAdvance: u8,
    fn zero(): BigGlyphMetrics;
    fn read(data: FontData, offset: usize): !BigGlyphMetrics;
    fn toSmallHori(): SmallGlyphMetrics;
}

export class SmallGlyphMetrics {
    height: u8,
    width: u8,
    bearingX: i8,
    bearingY: i8,
    advance: u8,
    fn zero(): SmallGlyphMetrics;
    fn read(data: FontData, offset: usize): !SmallGlyphMetrics;
    fn toBigHori(): BigGlyphMetrics;
}

export class BitmapSize {
    indexSubtableArrayOffset: u32,
    indexTablesSize: u32,
    numberOfIndexSubtables: u32,
    colorRef: u32,
    hori: SbitLineMetrics,
    vert: SbitLineMetrics,
    startGlyphIndex: GlyphId16,
    endGlyphIndex: GlyphId16,
    ppemX: u8,
    ppemY: u8,
    bitDepth: u8,
    flags: i8,
    fn read(data: FontData, offset: usize): !BitmapSize;
    fn isHorizontal(): bool;
    fn isVertical(): bool;
    fn containsGlyph(glyphId: GlyphId16): bool;
    fn subtableArray(tableData: FontData): !IndexSubtableArray;
    fn location(tableData: FontData, glyphId: GlyphId16): !BitmapLocation?;
}

export class IndexSubtableRecord {
    firstGlyphIndex: GlyphId16,
    lastGlyphIndex: GlyphId16,
    additionalOffsetToIndexSubtable: u32,
    fn read(data: FontData, offset: usize): !IndexSubtableRecord;
    fn containsGlyph(glyphId: GlyphId16): bool;
}

export class BitmapLocation {
    glyphId: GlyphId16,
    imageFormat: u16,
    dataOffset: usize,
    dataSize: usize,
    hasSharedMetrics: bool,
    sharedMetrics: BigGlyphMetrics,
    fn isEmpty(): bool;
    fn endOffset(): usize;
}

export class GlyphIdOffsetPair {
    glyphId: GlyphId16,
    sbitOffset: u16,
    fn read(data: FontData, offset: usize): !GlyphIdOffsetPair;
}

export enum IndexSubtableFormat {
    Format1,
    Format2,
    Format3,
    Format4,
    Format5
}

export fn indexSubtableFormatFromU16(raw: u16): !IndexSubtableFormat;
export class IndexSubtable {
    data: FontData,
    format: IndexSubtableFormat,
    indexFormat: u16,
    imageFormat: u16,
    imageDataOffset: u32,
    firstGlyphIndex: GlyphId16,
    lastGlyphIndex: GlyphId16,
    fn read(data: FontData, firstGlyphIndex: GlyphId16, lastGlyphIndex: GlyphId16): !IndexSubtable;
    fn rangeGlyphCount(): usize;
    fn location(glyphId: GlyphId16): !BitmapLocation?;
    fn locationFormat1(glyphId: GlyphId16, index: usize): !BitmapLocation?;
    fn locationFormat2(glyphId: GlyphId16, index: usize): !BitmapLocation?;
    fn locationFormat3(glyphId: GlyphId16, index: usize): !BitmapLocation?;
    fn locationFormat4(glyphId: GlyphId16): !BitmapLocation?;
    fn locationFormat5(glyphId: GlyphId16): !BitmapLocation?;
}

export class IndexSubtableArray {
    data: FontData,
    count: u32,
    fn read(data: FontData, count: u32): !IndexSubtableArray;
    fn len(): usize;
    fn isEmpty(): bool;
    fn record(index: usize): IndexSubtableRecord?;
    fn subtable(index: usize): !IndexSubtable;
    fn location(glyphId: GlyphId16): !BitmapLocation?;
}

export enum BitmapContentKind {
    ByteAlignedMask,
    BitAlignedMask,
    Png,
    CompositeComponents,
    RawUnknown
}

export class EbdtComponent {
    glyphId: GlyphId16,
    xOffset: i8,
    yOffset: i8,
    fn read(data: FontData, offset: usize): !EbdtComponent;
}

export class BitmapData {
    imageFormat: u16,
    contentKind: BitmapContentKind,
    hasBigMetrics: bool,
    smallMetrics: SmallGlyphMetrics,
    bigMetrics: BigGlyphMetrics,
    payload: FontData,
    componentCount: u16,
    fn extract(bitmapDataTable: FontData, loc: BitmapLocation): !BitmapData;
    fn bytes(): &[]u8;
    fn component(index: usize): EbdtComponent?;
    fn width(): u8;
    fn height(): u8;
}

export class Cblc {
    data: FontData,
    majorVersion: u16,
    minorVersion: u16,
    numSizes: u32,
    fn read(data: FontData): !Cblc;
    fn sizeCount(): usize;
    fn bitmapSize(index: usize): BitmapSize?;
    fn location(sizeIndex: usize, glyphId: GlyphId16): !BitmapLocation?;
    fn bestSizeIndexForPpem(targetPpem: u8): usize?;
}

export class Cbdt {
    data: FontData,
    majorVersion: u16,
    minorVersion: u16,
    fn read(data: FontData): !Cbdt;
    fn dataForLocation(loc: BitmapLocation): !BitmapData;
}

export class Eblc {
    data: FontData,
    majorVersion: u16,
    minorVersion: u16,
    numSizes: u32,
    fn read(data: FontData): !Eblc;
    fn sizeCount(): usize;
    fn bitmapSize(index: usize): BitmapSize?;
    fn location(sizeIndex: usize, glyphId: GlyphId16): !BitmapLocation?;
    fn bestSizeIndexForPpem(targetPpem: u8): usize?;
}

export class Ebdt {
    data: FontData,
    majorVersion: u16,
    minorVersion: u16,
    fn read(data: FontData): !Ebdt;
    fn dataForLocation(loc: BitmapLocation): !BitmapData;
}

export class SvgDocumentRecord {
    startGlyphId: GlyphId16,
    endGlyphId: GlyphId16,
    svgDocOffset: u32,
    svgDocLength: u32,
    fn read(data: FontData, offset: usize): !SvgDocumentRecord;
    fn containsGlyph(glyphId: GlyphId16): bool;
    fn glyphCount(): usize;
}

export class SvgDocumentList {
    data: FontData,
    numEntries: u16,
    fn read(data: FontData): !SvgDocumentList;
    fn len(): usize;
    fn isEmpty(): bool;
    fn record(index: usize): SvgDocumentRecord?;
    fn documentBytes(rec: SvgDocumentRecord): !&[]u8;
    fn findRecord(glyphId: GlyphId16): SvgDocumentRecord?;
    fn glyphData(glyphId: GlyphId16): !(&[]u8)?;
    fn isGzipCompressed(bytes: &[]u8): bool;
}

export class Svg {
    data: FontData,
    version: u16,
    svgDocumentListOffset: Offset32,
    reserved: u32,
    fn read(data: FontData): !Svg;
    fn documentList(): !SvgDocumentList;
    fn glyphData(glyphId: GlyphId16): !(&[]u8)?;
}

export enum MetadataKind {
    ScriptLangTags,
    Text,
    Binary
}

export class MetadataValue {
    tag: Tag,
    kind: MetadataKind,
    data: FontData,
    fn fromRecord(tag: Tag, data: FontData): MetadataValue;
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn isScriptLangTags(): bool;
    fn scriptLangTagCount(): usize;
    fn scriptLangTagAt(index: usize): (&[]u8)?;
}

export class DataMapRecord {
    tag: Tag,
    dataOffset: Offset32,
    dataLength: u32,
    fn read(data: FontData, offset: usize): !DataMapRecord;
    fn resolveValue(metaData: FontData): !MetadataValue;
}

export class Meta {
    data: FontData,
    version: u32,
    flags: u32,
    reserved: u32,
    dataMapsCount: u32,
    fn read(data: FontData): !Meta;
    fn len(): usize;
    fn isEmpty(): bool;
    fn dataMap(index: usize): DataMapRecord?;
    fn findRecord(tag: Tag): DataMapRecord?;
    fn valueForTag(tag: Tag): !MetadataValue?;
    fn designLanguages(): !MetadataValue?;
    fn supportedLanguages(): !MetadataValue?;
}

export enum AatLookupFormat {
    Format0,
    Format2,
    Format4,
    Format6,
    Format8
}

export fn aatLookupFormatFromU16(raw: u16): !AatLookupFormat;
export class BinSearchHeader {
    unitSize: u16,
    nUnits: u16,
    searchRange: u16,
    entrySelector: u16,
    rangeShift: u16,
    fn read(data: FontData, offset: usize): !BinSearchHeader;
}

export class AatLookup {
    data: FontData,
    format: AatLookupFormat,
    rawFormat: u16,
    fn read(data: FontData): !AatLookup;
    fn valueU16(glyphId: GlyphId16): u16?;
    fn valueU32(glyphId: GlyphId16): u32?;
    fn lookupFormat0U16(g: u16): u16?;
    fn lookupFormat0U32(g: u16): u32?;
    fn lookupFormat2U16(g: u16): u16?;
    fn lookupFormat2U32(g: u16): u32?;
    fn lookupFormat4U16(g: u16): u16?;
    fn lookupFormat4U32(g: u16): u32?;
    fn lookupFormat6U16(g: u16): u16?;
    fn lookupFormat6U32(g: u16): u32?;
    fn lookupFormat8U16(g: u16): u16?;
    fn lookupFormat8U32(g: u16): u32?;
}

export class StateTransition {
    newState: u16,
    flags: u16,
    payload: FontData,
}

export class StateTable {
    data: FontData,
    nClasses: u16,
    classTableOffset: Offset16,
    stateArrayOffset: Offset16,
    entryTableOffset: Offset16,
    entryPayloadSize: usize,
    fn read(data: FontData, entryPayloadSize: usize): !StateTable;
    fn classForGlyph(glyphId: GlyphId16): u8;
    fn entryIndex(state: u16, glyphClass: u8): !u8;
    fn entry(entryIdx: u8): !StateTransition;
    fn step(state: u16, glyphClass: u8): !StateTransition;
}

export class ExtendedStateTable {
    data: FontData,
    nClasses: u32,
    classTableOffset: Offset32,
    stateArrayOffset: Offset32,
    entryTableOffset: Offset32,
    entryPayloadSize: usize,
    fn read(data: FontData, entryPayloadSize: usize): !ExtendedStateTable;
    fn classTable(): !AatLookup;
    fn classForGlyph(glyphId: GlyphId16): u16;
    fn entryIndex(state: u16, glyphClass: u16): !u16;
    fn entry(entryIdx: u16): !StateTransition;
    fn step(state: u16, glyphClass: u16): !StateTransition;
}

export class KerningPair {
    left: GlyphId16,
    right: GlyphId16,
    value: FWord,
    fn read(data: FontData, offset: usize): !KerningPair;
    fn pairKey(): u32;
    fn makePairKey(left: GlyphId16, right: GlyphId16): u32;
}

export enum KernSubtableFormat {
    Format0,
    Format1,
    Format2,
    Format3
}

export class KernSubtable {
    data: FontData,
    isApple: bool,
    coverage: u16,
    tupleIndex: u16,
    format: KernSubtableFormat,
    rawFormat: u8,
    body: FontData,
    fn read(data: FontData, isApple: bool): !KernSubtable;
    fn byteLen(): usize;
    fn isHorizontal(): bool;
    fn isCrossStream(): bool;
    fn isOverride(): bool;
    fn kerning(left: GlyphId16, right: GlyphId16): i16?;
    fn format0PairCount(): usize;
    fn format0Pair(index: usize): KerningPair?;
    fn kerningFormat0(left: GlyphId16, right: GlyphId16): i16?;
    fn format1StateTable(): !StateTable;
    fn kerningFormat2(left: GlyphId16, right: GlyphId16): i16?;
    fn readFormat2Class(classTableOff: usize, glyphId: GlyphId16): u16?;
    fn kerningFormat3(left: GlyphId16, right: GlyphId16): i16?;
}

export class Kern {
    data: FontData,
    isApple: bool,
    nTables: u32,
    firstSubtableOffset: usize,
    fn read(data: FontData): !Kern;
    fn subtableCount(): usize;
    fn subtable(index: usize): !KernSubtable;
    fn horizontalKerning(left: GlyphId16, right: GlyphId16): i32;
}

export enum KerxSubtableFormat {
    Format0,
    Format1,
    Format2,
    Format4,
    Format6
}

export enum KerxFormat4ActionType {
    ControlPoint,
    AnchorPoint,
    Coordinates,
    Unknown
}

export class KerxSubtable {
    data: FontData,
    length: u32,
    coverage: u32,
    tupleCount: u32,
    format: KerxSubtableFormat,
    rawFormat: u8,
    body: FontData,
    fn read(data: FontData): !KerxSubtable;
    fn isVertical(): bool;
    fn isCrossStream(): bool;
    fn isVariation(): bool;
    fn isBackwards(): bool;
    fn kerning(left: GlyphId16, right: GlyphId16): i16?;
    fn format0PairCount(): usize;
    fn format0Pair(index: usize): KerningPair?;
    fn kerningFormat0(left: GlyphId16, right: GlyphId16): i16?;
    fn format1StateTable(): !ExtendedStateTable;
    fn format1ValueTable(): !FontData;
    fn kerningFormat2(left: GlyphId16, right: GlyphId16): i16?;
    fn format4StateTable(): !ExtendedStateTable;
    fn format4ActionType(): !KerxFormat4ActionType;
    fn format4ActionData(): !FontData;
    fn kerningFormat6(left: GlyphId16, right: GlyphId16): i16?;
}

export class Kerx {
    data: FontData,
    version: u16,
    nTables: u32,
    fn read(data: FontData): !Kerx;
    fn subtableCount(): usize;
    fn subtable(index: usize): !KerxSubtable;
}

export class AnchorPoint {
    x: i16,
    y: i16,
    fn read(data: FontData, offset: usize): !AnchorPoint;
    fn eql(other: AnchorPoint): bool;
}

export class Ankr {
    data: FontData,
    version: u16,
    flags: u16,
    lookupTableOffset: Offset32,
    glyphDataTableOffset: Offset32,
    fn read(data: FontData): !Ankr;
    fn lookupTable(): !AatLookup;
    fn anchorPointCount(glyphId: GlyphId16): !u32;
    fn anchorPoint(glyphId: GlyphId16, pointIndex: usize): !AnchorPoint?;
}

export class SettingName {
    setting: u16,
    nameIndex: NameId,
    fn read(data: FontData, offset: usize): !SettingName;
}

export class FeatureName {
    feature: u16,
    nSettings: u16,
    settingTableOffset: Offset32,
    featureFlags: u16,
    nameIndex: NameId,
    fn read(data: FontData, offset: usize): !FeatureName;
    fn isExclusive(): bool;
    fn defaultSettingIndex(): u8;
    fn setting(featData: FontData, index: usize): SettingName?;
}

export class Feat {
    data: FontData,
    version: Fixed,
    featureNameCount: u16,
    fn read(data: FontData): !Feat;
    fn len(): usize;
    fn featureName(index: usize): FeatureName?;
    fn findFeature(featureType: u16): FeatureName?;
}

export class Ltag {
    data: FontData,
    version: u32,
    flags: u32,
    numTags: u32,
    fn read(data: FontData): !Ltag;
    fn len(): usize;
    fn tagAt(index: usize): (&[]u8)?;
}

export class TrackTableEntry {
    track: Fixed,
    nameIndex: NameId,
    offset: u16,
    fn read(data: FontData, offset: usize): !TrackTableEntry;
    fn valueAt(trakData: FontData, sizeIndex: usize): i16?;
}

export class TrackData {
    trakData: FontData,
    data: FontData,
    nTracks: u16,
    nSizes: u16,
    sizeTableOffset: Offset32,
    fn read(trakData: FontData, offset: Offset16): !TrackData;
    fn trackCount(): usize;
    fn sizeCount(): usize;
    fn trackEntry(index: usize): TrackTableEntry?;
    fn sizeAt(index: usize): Fixed?;
    fn interpolateTracking(trackValue: Fixed, pointSize: f32): f32?;
}

export class Trak {
    data: FontData,
    version: Fixed,
    format: u16,
    horizOffset: Offset16,
    vertOffset: Offset16,
    fn read(data: FontData): !Trak;
    fn horiz(): !TrackData?;
    fn vert(): !TrackData?;
}

export class Mort {
    data: FontData,
    version: Fixed,
    nChains: u32,
    fn read(data: FontData): !Mort;
    fn chainCount(): usize;
}

export class MorxFeature {
    featureType: u16,
    featureSetting: u16,
    enableFlags: u32,
    disableFlags: u32,
    fn read(data: FontData, offset: usize): !MorxFeature;
    fn applyToFlags(flags: u32): u32;
}

export enum MorxSubtableKind {
    Rearrangement,
    Contextual,
    Ligature,
    NonContextual,
    Insertion
}

export class MorxSubtable {
    data: FontData,
    length: u32,
    coverage: u32,
    subFeatureFlags: u32,
    kind: MorxSubtableKind,
    rawType: u8,
    body: FontData,
    fn read(data: FontData): !MorxSubtable;
    fn isVertical(): bool;
    fn isDescending(): bool;
    fn isHorizontalAndVertical(): bool;
    fn isLogicalOrder(): bool;
    fn isActive(chainFlags: u32): bool;
    fn rearrangementStateTable(): !ExtendedStateTable;
    fn contextualStateTable(): !ExtendedStateTable;
    fn contextualSubstitutionLookup(index: usize): !AatLookup;
    fn ligatureStateTable(): !ExtendedStateTable;
    fn ligatureActionOffset(): !Offset32;
    fn ligatureComponentOffset(): !Offset32;
    fn ligatureListOffset(): !Offset32;
    fn ligatureAction(actionIndex: usize): !u32;
    fn ligatureComponent(componentIndex: usize): !u16;
    fn ligatureGlyph(ligatureIndex: usize): !GlyphId16;
    fn nonContextualLookup(): !AatLookup;
    fn substituteNonContextual(glyphId: GlyphId16): GlyphId16?;
    fn insertionStateTable(): !ExtendedStateTable;
    fn insertionGlyphs(insertIndex: usize, count: usize): !GlyphId16Array;
}

export class MorxChain {
    data: FontData,
    defaultFlags: u32,
    chainLength: u32,
    nFeatureEntries: u32,
    nSubtables: u32,
    fn read(data: FontData): !MorxChain;
    fn featureCount(): usize;
    fn subtableCount(): usize;
    fn feature(index: usize): MorxFeature?;
    fn subtable(index: usize): !MorxSubtable;
    fn computeFlags(baseFlags: u32, featureType: u16, featureSetting: u16): u32;
}

export class Morx {
    data: FontData,
    version: u16,
    nChains: u32,
    fn read(data: FontData): !Morx;
    fn chainCount(): usize;
    fn chain(index: usize): !MorxChain;
}

export class CompatibilityId {
    bytes: [16]u8,
    fn read(data: FontData, offset: usize): !CompatibilityId;
    fn eql(other: CompatibilityId): bool;
    fn isZero(): bool;
}

export enum PatchFormat {
    TableKeyedFull,
    TableKeyedPartial,
    GlyphKeyed,
    Unknown
}

export fn patchFormatFromU8(raw: u8): PatchFormat;
export fn patchFormatToU8(fmt: PatchFormat): u8;
export class EntryFormatFlags {
    bits: u8,
    fn fromBits(bits: u8): EntryFormatFlags;
    fn hasFeaturesAndDesignSpace(): bool;
    fn hasCopyIndices(): bool;
    fn hasEntryIdDelta(): bool;
    fn hasPatchFormat(): bool;
    fn isIgnored(): bool;
    fn codepointBiasMode(): u8;
}

export class IdDelta {
    delta: i32,
    isNegative: bool,
    fn fromSigned(delta: i32): IdDelta;
    fn readInt24(cur: &mut Cursor): !IdDelta;
    fn apply(baseId: u32): !u32;
}

export class DesignSpaceSegment {
    axisTag: Tag,
    start: Fixed,
    end: Fixed,
    fn read(cur: &mut Cursor): !DesignSpaceSegment;
    fn contains(coord: Fixed): bool;
}

export class PatchUrlTemplate {
    bytes: &[]u8,
    fn new(bytes: &[]u8): PatchUrlTemplate;
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn hasIdPlaceholder(): bool;
    fn placeholderCount(): usize;
}

export class GlyphMap {
    data: FontData,
    firstMappedGlyph: GlyphId16,
    entryIndexWidth: usize,
    glyphCount: usize,
    fn read(data: FontData, numGlyphs: usize, maxEntryIndex: u16): !GlyphMap;
    fn len(): usize;
    fn entryIndex(glyphId: GlyphId16): u16?;
}

export class IftFeatureRecord {
    featureTag: Tag,
    firstNewEntryIndex: u16,
    entryMapCount: u16,
    fn read(data: FontData, offset: usize, indexWidth: usize): !IftFeatureRecord;
}

export class EntryMapRecord {
    firstEntryIndex: u16,
    lastEntryIndex: u16,
    fn read(data: FontData, offset: usize, indexWidth: usize): !EntryMapRecord;
    fn contains(entryIndex: u16): bool;
}

export class FeatureMap {
    data: FontData,
    featureCount: u16,
    entryIndexWidth: usize,
    entryMapRecordsOffset: usize,
    fn read(data: FontData, maxEntryIndex: u16): !FeatureMap;
    fn len(): usize;
    fn featureRecord(index: usize): IftFeatureRecord?;
    fn findFeature(featureTag: Tag): IftFeatureRecord?;
    fn entryMapRecord(recordIndex: usize): EntryMapRecord?;
}

export class PatchMapFormat1 {
    data: FontData,
    format: u8,
    compatibilityId: CompatibilityId,
    maxEntryIndex: u16,
    maxGlyphMapEntryIndex: u16,
    glyphCount: Uint24,
    glyphMapOffset: Offset32,
    featureMapOffset: Offset32,
    appliedEntriesBitMapOffset: usize,
    appliedEntriesBitMapLen: usize,
    urlTemplateOffset: usize,
    urlTemplateLength: u16,
    patchFormat: PatchFormat,
    rawPatchFormat: u8,
    fn read(data: FontData): !PatchMapFormat1;
    fn urlTemplate(): !PatchUrlTemplate;
    fn glyphMap(): !GlyphMap;
    fn featureMap(): !FeatureMap?;
    fn isEntryApplied(entryIndex: u16): bool;
}

export class EntryData {
    formatFlags: EntryFormatFlags,
    entryId: u32,
    hasIdDelta: bool,
    idDelta: IdDelta,
    patchFormat: PatchFormat,
    rawPatchFormat: u8,
    featureTagCount: usize,
    featureTagsOffset: usize,
    designSpaceCount: usize,
    designSpaceOffset: usize,
    copyIndexCount: usize,
    copyIndicesOffset: usize,
    codepointBias: u32,
    codepointDataOffset: usize,
    codepointDataLen: usize,
    data: FontData,
    fn readNext(cur: &mut Cursor, prevEntryId: u32, defaultPatchFormat: u8, entryCount: u32): !EntryData;
    fn isIgnored(): bool;
    fn featureTagAt(tableData: FontData, index: usize): Tag?;
    fn designSpaceSegmentAt(tableData: FontData, index: usize): DesignSpaceSegment?;
}

export class MappingEntries {
    data: FontData,
    entryCount: u32,
    defaultPatchFormat: u8,
    fn new(data: FontData, entryCount: u32, defaultPatchFormat: u8): MappingEntries;
    fn len(): usize;
    fn isEmpty(): bool;
    fn entryAt(index: usize): !EntryData;
}

export class PatchMapFormat2 {
    data: FontData,
    format: u8,
    fieldFlags: u8,
    compatibilityId: CompatibilityId,
    defaultPatchFormat: PatchFormat,
    rawDefaultPatchFormat: u8,
    entryCount: Uint24,
    entriesOffset: Offset32,
    entryIdStringDataOffset: Offset32,
    urlTemplateLength: u16,
    urlTemplateOffset: usize,
    fn read(data: FontData): !PatchMapFormat2;
    fn urlTemplate(): !PatchUrlTemplate;
    fn entries(): !MappingEntries;
    fn entryIdStringData(): !FontData?;
}

export enum IftFormat {
    Format1,
    Format2
}

export class Ift {
    data: FontData,
    format: IftFormat,
    rawFormat: u8,
    fn read(data: FontData): !Ift;
    fn asFormat1(): !PatchMapFormat1;
    fn asFormat2(): !PatchMapFormat2;
    fn compatibilityId(): !CompatibilityId;
    fn urlTemplate(): !PatchUrlTemplate;
}

export fn readVarUint32(cur: &mut Cursor): !u32;
export class VarcFlags {
    bits: u32,
    fn fromBits(bits: u32): VarcFlags;
    fn contains(mask: u32): bool;
    fn resetUnspecifiedAxes(): bool;
    fn haveAxes(): bool;
    fn axisValuesHaveVariation(): bool;
    fn transformHasVariation(): bool;
    fn haveTranslateX(): bool;
    fn haveTranslateY(): bool;
    fn haveRotation(): bool;
    fn haveCondition(): bool;
    fn haveScaleX(): bool;
    fn haveScaleY(): bool;
    fn haveTCenterX(): bool;
    fn haveTCenterY(): bool;
    fn gidIs24Bit(): bool;
    fn haveSkewX(): bool;
    fn haveSkewY(): bool;
}

export class DecomposedTransform {
    translateX: f32,
    translateY: f32,
    rotation: f32,
    scaleX: f32,
    scaleY: f32,
    skewX: f32,
    skewY: f32,
    centerX: f32,
    centerY: f32,
    fn identity(): DecomposedTransform;
}

export class PackedDeltasVarc {
    data: FontData,
    fn new(data: FontData): PackedDeltasVarc;
    fn count(): !usize;
    fn get(targetIndex: usize): !i32;
    fn consumeValues(cur: &mut Cursor, numValues: usize): !PackedDeltasVarc;
}

export class VarcIndex2 {
    data: FontData,
    count: u32,
    offSize: u8,
    offsetsStart: usize,
    dataStart: usize,
    fn read(data: FontData): !VarcIndex2;
    fn len(): usize;
    fn readIndexOffset(idx: usize): !usize;
    fn get(index: usize): !FontData;
}

export class AxisIndicesList {
    index: VarcIndex2,
    fn read(data: FontData): !AxisIndicesList;
    fn len(): usize;
    fn get(idx: usize): !PackedDeltasVarc;
}

export class ConditionList {
    data: FontData,
    conditionCount: u32,
    fn read(data: FontData): !ConditionList;
    fn len(): usize;
    fn conditionOffset(index: usize): Offset32?;
    fn conditionData(index: usize): !FontData;
    fn conditionFormat(index: usize): !u16;
}

export class SparseRegionAxisCoordinates {
    axisIndex: u16,
    startCoord: F2Dot14,
    peakCoord: F2Dot14,
    endCoord: F2Dot14,
    fn read(data: FontData, offset: usize): !SparseRegionAxisCoordinates;
    fn computeScalar(coord: F2Dot14): f32;
}

export class SparseVariationRegion {
    data: FontData,
    regionAxisCount: u16,
    fn read(data: FontData): !SparseVariationRegion;
    fn len(): usize;
    fn axisCoord(index: usize): SparseRegionAxisCoordinates?;
}

export class MultiItemVariationData {
    data: FontData,
    format: u8,
    regionIndexCount: u16,
    regionIndicesOffset: usize,
    deltaSetsOffset: usize,
    fn read(data: FontData): !MultiItemVariationData;
    fn regionIndices(): !U16Array;
    fn deltaSets(): !VarcIndex2;
    fn deltaSet(innerIndex: usize): !PackedDeltasVarc;
}

export class MultiItemVariationStore {
    data: FontData,
    format: u16,
    regionListOffset: Offset32,
    variationDataCount: u16,
    fn read(data: FontData): !MultiItemVariationStore;
    fn variationDataCountUsize(): usize;
    fn variationData(index: usize): !MultiItemVariationData?;
    fn regionCount(): !u16;
    fn region(index: usize): !SparseVariationRegion;
}

export class VarcComponent {
    flags: VarcFlags,
    glyphId: GlyphId,
    conditionIndex: u32?,
    axisIndicesIndex: u32?,
    axisValues: PackedDeltasVarc?,
    axisValuesVarIndex: u32?,
    transformVarIndex: u32?,
    transform: DecomposedTransform,
    fn readNext(cur: &mut Cursor): !VarcComponent;
}

export class Varc {
    data: FontData,
    version: MajorMinor,
    coverageOffset: Offset32,
    multiVarStoreOffset: Offset32,
    conditionListOffset: Offset32,
    axisIndicesListOffset: Offset32,
    varCompositeGlyphsOffset: Offset32,
    fn read(data: FontData): !Varc;
    fn coverageData(): !FontData;
    fn multiVarStore(): !MultiItemVariationStore?;
    fn conditionList(): !ConditionList?;
    fn axisIndicesList(): !AxisIndicesList?;
    fn varCompositeGlyphs(): !VarcIndex2;
    fn coverageIndex(glyphId: GlyphId16): !usize?;
    fn glyphData(glyphId: GlyphId16): !FontData?;
}

export class ClosureLimits {
}

export error ClosureError { NestingLimitExceeded, IterationLimitExceeded, InvalidLookupIndex, OutOfMemory, InvalidTable }

export class FeatureFilter {
    scriptTags: &[]Tag,
    langSysTags: &[]Tag,
    featureTags: &[]Tag,
    includeAllFeatures: bool,
    includeRequiredFeatures: bool,
    fallbackToDefaultScript: bool,
    variationCoords: &[]F2Dot14,
    collectAllVariations: bool,
    fn all(): FeatureFilter;
    fn forFeatures(tags: &[]Tag): FeatureFilter;
    fn forInstance(scripts: &[]Tag, langs: &[]Tag, features: &[]Tag, coords: &[]F2Dot14): FeatureFilter;
    fn acceptsFeatureTag(tag: Tag): bool;
    fn acceptsScriptTag(tag: Tag): bool;
    fn acceptsLangSysTag(tag: Tag): bool;
}

export class ClosureStats {
    iterations: usize,
    lookupsVisited: usize,
    subtablesVisited: usize,
    glyphsAdded: usize,
    nestedLookupsTriggered: usize,
    maxDepthReached: usize,
    hitNestingLimit: bool,
    hitIterationLimit: bool,
    fn zero(): ClosureStats;
}

export class CoverageClosure {
    fn intersects(cov: CoverageTable, glyphs: IntSet): bool;
    fn intersectsByScanningCoverage(cov: CoverageTable, glyphs: IntSet): bool;
    fn intersectInto(cov: CoverageTable, glyphs: IntSet, allocator: std.mem.Allocator, out: &mut IntSet): !void;
    fn collectAll(cov: CoverageTable, allocator: std.mem.Allocator, out: &mut IntSet): !void;
    fn collectIndices(cov: CoverageTable, glyphs: IntSet, allocator: std.mem.Allocator, outIndices: &mut IntSet): !void;
    fn glyphAtIndex(cov: CoverageTable, targetCovIdx: u16): GlyphId16?;
    fn intersectsAll(coverages: &[]CoverageTable, glyphs: IntSet): bool;
}

export class ClassDefClosure {
    fn collectClasses(classDef: ClassDef, glyphs: IntSet, allocator: std.mem.Allocator, outClasses: &mut IntSet): !void;
    fn hasClass(classDef: ClassDef, glyphs: IntSet, targetClass: u16): bool;
    fn collectGlyphsForClass(classDef: ClassDef, targetClass: u16, universe: IntSet, allocator: std.mem.Allocator, outGlyphs: &mut IntSet): !void;
    fn sequenceClassesPresent(seq: U16Array, activeClasses: IntSet): bool;
    fn sequenceGlyphsPresent(seq: GlyphId16Array, glyphs: IntSet): bool;
}

export fn evaluateCondition(cond: Condition, coords: &[]F2Dot14, varStore: ItemVariationStore?): bool;
export fn evaluateConditionWithDepth(cond: Condition, coords: &[]F2Dot14, varStore: ItemVariationStore?, depth: usize): bool;
export fn evaluateConditionSet(condSet: ConditionSet, coords: &[]F2Dot14, varStore: ItemVariationStore?): bool;
export fn findMatchingFeatureSubstitution(fv: FeatureVariations, coords: &[]F2Dot14, varStore: ItemVariationStore?): !FeatureTableSubstitution?;
export class ClosureContext {
    allocator: std.mem.Allocator,
    glyphs: IntSet,
    outputGlyphs: IntSet,
    lookupIndices: IntSet,
    visitedLookups: IntSet,
    featureIndices: IntSet,
    featureTags: std.ArrayListUnmanaged(Tag),
    depth: usize,
    maxDepth: usize,
    maxIterations: usize,
    stats: ClosureStats,
    fn init(allocator: std.mem.Allocator): ClosureContext;
    fn initWithGlyphs(allocator: std.mem.Allocator, initialGlyphs: IntSet): !ClosureContext;
    fn deinit(_: auto);
    fn resetPassState(_: auto);
    fn addGlyph(_: auto, gid: GlyphId16): !bool;
    fn addGlyphU16(_: auto, gid: u16): !bool;
    fn addOutputGlyph(_: auto, gid: GlyphId16): !bool;
    fn addOutputGlyphU16(_: auto, gid: u16): !bool;
    fn addLookup(_: auto, lookupIdx: u16): !bool;
    fn addFeatureIndex(_: auto, featIdx: u16): !bool;
    fn addFeatureTag(_: auto, tag: Tag): !void;
    fn hasFeatureTag(tag: Tag): bool;
    fn enterNested(_: auto): bool;
    fn leaveNested(_: auto);
    fn flushOutputGlyphs(_: auto): !bool;
    fn withinVisitBudget(): bool;
    fn glyphCount(): u64?;
    fn lookupCount(): u64?;
}

export fn collectFeaturesFromLangSys(langSys: LangSys, featureList: FeatureList, filter: FeatureFilter, allocator: std.mem.Allocator, outFeatures: &mut IntSet): !void;
export fn collectFeaturesFromScript(script: Script, featureList: FeatureList, filter: FeatureFilter, allocator: std.mem.Allocator, outFeatures: &mut IntSet): !void;
export fn collectFeatures(scriptList: ScriptList, featureList: FeatureList, featureVariations: FeatureVariations?, filter: FeatureFilter, varStore: ItemVariationStore?, allocator: std.mem.Allocator, outFeatures: &mut IntSet): !void;
export fn collectFeatureLookups(feature: Feature, allocator: std.mem.Allocator, outLookups: &mut IntSet): !void;
export fn collectLookups(featureList: FeatureList, featureVariations: FeatureVariations?, featureIndices: IntSet, coords: &[]F2Dot14, varStore: ItemVariationStore?, collectAllVariations: bool, allocator: std.mem.Allocator, outLookups: &mut IntSet): !void;
export fn collectGsubFeaturesAndLookups(gsub: Gsub, filter: FeatureFilter, varStore: ItemVariationStore?, ctx: &mut ClosureContext): !void;
export fn collectGposFeaturesAndLookups(gpos: Gpos, filter: FeatureFilter, varStore: ItemVariationStore?, ctx: &mut ClosureContext): !void;
export fn closureSingleSubst(subtable: SingleSubst, ctx: &mut ClosureContext): !void;
export fn closureMultipleSubst(subtable: MultipleSubst, ctx: &mut ClosureContext): !void;
export fn closureAlternateSubst(subtable: AlternateSubst, ctx: &mut ClosureContext): !void;
export fn closureLigatureSubst(subtable: LigatureSubst, ctx: &mut ClosureContext): !void;
export fn closureContextSubstFormat1(gsub: Gsub, f1: ContextSubstFormat1, ctx: &mut ClosureContext): !void;
export fn closureContextSubstFormat2(gsub: Gsub, f2: ContextSubstFormat2, ctx: &mut ClosureContext): !void;
export fn closureContextSubstFormat3(gsub: Gsub, f3: ContextSubstFormat3, ctx: &mut ClosureContext): !void;
export fn closureContextSubst(gsub: Gsub, subtable: ContextSubst, ctx: &mut ClosureContext): !void;
export fn closureChainedContextSubstFormat1(gsub: Gsub, f1: ChainedContextSubstFormat1, ctx: &mut ClosureContext): !void;
export fn closureChainedContextSubstFormat2(gsub: Gsub, f2: ChainedContextSubstFormat2, ctx: &mut ClosureContext): !void;
export fn closureChainedContextSubstFormat3(gsub: Gsub, f3: ChainedContextSubstFormat3, ctx: &mut ClosureContext): !void;
export fn closureChainedContextSubst(gsub: Gsub, subtable: ChainedContextSubst, ctx: &mut ClosureContext): !void;
export fn closureReverseChainSingleSubst(subtable: ReverseChainSingleSubst, ctx: &mut ClosureContext): !void;
export fn closureGsubLookup(gsub: Gsub, lookupIndex: usize, ctx: &mut ClosureContext): !void;
export fn closureGsub(gsub: Gsub, ctx: &mut ClosureContext): !void;
export fn closureGsubWithFeatures(gsub: Gsub, filter: FeatureFilter, varStore: ItemVariationStore?, ctx: &mut ClosureContext): !void;
export fn closureSinglePos(subtable: SinglePos, ctx: &mut ClosureContext): !bool;
export fn closurePairPos(subtable: PairPos, ctx: &mut ClosureContext): !bool;
export fn closureCursivePos(subtable: CursivePos, ctx: &mut ClosureContext): !bool;
export fn closureMarkBasePos(subtable: MarkBasePos, ctx: &mut ClosureContext): !bool;
export fn closureMarkLigPos(subtable: MarkLigPos, ctx: &mut ClosureContext): !bool;
export fn closureMarkMarkPos(subtable: MarkMarkPos, ctx: &mut ClosureContext): !bool;
export fn closureContextPosFormat1(gpos: Gpos, f1: ContextPosFormat1, ctx: &mut ClosureContext): !void;
export fn closureContextPosFormat2(gpos: Gpos, f2: ContextPosFormat2, ctx: &mut ClosureContext): !void;
export fn closureContextPosFormat3(gpos: Gpos, f3: ContextPosFormat3, ctx: &mut ClosureContext): !void;
export fn closureContextPos(gpos: Gpos, subtable: ContextPos, ctx: &mut ClosureContext): !void;
export fn closureChainedContextPosFormat1(gpos: Gpos, f1: ChainedContextPosFormat1, ctx: &mut ClosureContext): !void;
export fn closureChainedContextPosFormat2(gpos: Gpos, f2: ChainedContextPosFormat2, ctx: &mut ClosureContext): !void;
export fn closureChainedContextPosFormat3(gpos: Gpos, f3: ChainedContextPosFormat3, ctx: &mut ClosureContext): !void;
export fn closureChainedContextPos(gpos: Gpos, subtable: ChainedContextPos, ctx: &mut ClosureContext): !void;
export fn closureGposLookup(gpos: Gpos, lookupIndex: usize, ctx: &mut ClosureContext): !void;
export fn closureGpos(gpos: Gpos, ctx: &mut ClosureContext): !void;
export fn closureGposWithFeatures(gpos: Gpos, filter: FeatureFilter, varStore: ItemVariationStore?, ctx: &mut ClosureContext): !void;
export class LayoutClosureResult {
    glyphs: IntSet,
    gsubLookups: IntSet,
    gsubFeatures: IntSet,
    gposLookups: IntSet,
    gposFeatures: IntSet,
    gposCoveredGlyphs: IntSet,
    gsubStats: ClosureStats,
    gposStats: ClosureStats,
    fn empty(): LayoutClosureResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn closureLayout(allocator: std.mem.Allocator, initialGlyphs: IntSet, gsubOpt: Gsub?, gposOpt: Gpos?, gdefOpt: Gdef?, filter: FeatureFilter): !LayoutClosureResult;
export class OutlineLimits {
}

export error OutlineLoadError { EmptyGlyph, OutOfBounds, CompositeDepthExceeded, InvalidGlyph, InvalidContour, InvalidComponent, CycleDetected, LimitExceeded, InvalidScale, OutOfMemory }

export fn mapReadError(e: ReadError): OutlineLoadError;
export class UnscaledPoint {
    x: i32,
    y: i32,
    flags: PointFlags,
    fn new(x: i32, y: i32, flags: PointFlags): UnscaledPoint;
    fn onCurve(x: i32, y: i32): UnscaledPoint;
    fn offCurveQuad(x: i32, y: i32): UnscaledPoint;
    fn offCurveCubic(x: i32, y: i32): UnscaledPoint;
    fn isOnCurve(): bool;
    fn isOffCurveQuad(): bool;
    fn isOffCurveCubic(): bool;
    fn toPointI32(): PointI32;
    fn toPointF32(): PointF32;
    fn midpoint(other: UnscaledPoint): PointF32;
    fn translate(dx: i32, dy: i32): UnscaledPoint;
    fn eql(other: UnscaledPoint): bool;
}

export class ScaledPoint {
    x: F26Dot6,
    y: F26Dot6,
    flags: PointFlags,
    fn new(x: F26Dot6, y: F26Dot6, flags: PointFlags): ScaledPoint;
    fn fromBits(xBits: i32, yBits: i32, flags: PointFlags): ScaledPoint;
    fn onCurve(x: F26Dot6, y: F26Dot6): ScaledPoint;
    fn offCurveQuad(x: F26Dot6, y: F26Dot6): ScaledPoint;
    fn isOnCurve(): bool;
    fn isOffCurveQuad(): bool;
    fn isOffCurveCubic(): bool;
    fn toPointF26Dot6(): PointF26Dot6;
    fn toPointF32(): PointF32;
    fn midpointF26Dot6(other: ScaledPoint): PointF26Dot6;
    fn midpointF32(other: ScaledPoint): PointF32;
    fn translate(dx: F26Dot6, dy: F26Dot6): ScaledPoint;
    fn eql(other: ScaledPoint): bool;
}

export enum PathCommandKind {
    MoveTo,
    LineTo,
    QuadTo,
    CurveTo,
    Close
}

export class PathCommand {
    kind: PathCommandKind,
    x0: f32,
    y0: f32,
    x1: f32,
    y1: f32,
    x2: f32,
    y2: f32,
    fn moveTo(x: f32, y: f32): PathCommand;
    fn lineTo(x: f32, y: f32): PathCommand;
    fn quadTo(cx: f32, cy: f32, x: f32, y: f32): PathCommand;
    fn curveTo(cx0: f32, cy0: f32, cx1: f32, cy1: f32, x: f32, y: f32): PathCommand;
    fn close(): PathCommand;
    fn eql(other: PathCommand): bool;
}

export class PathCommandF26Dot6 {
    kind: PathCommandKind,
    x0: F26Dot6,
    y0: F26Dot6,
    x1: F26Dot6,
    y1: F26Dot6,
    x2: F26Dot6,
    y2: F26Dot6,
    fn moveTo(x: F26Dot6, y: F26Dot6): PathCommandF26Dot6;
    fn lineTo(x: F26Dot6, y: F26Dot6): PathCommandF26Dot6;
    fn quadTo(cx: F26Dot6, cy: F26Dot6, x: F26Dot6, y: F26Dot6): PathCommandF26Dot6;
    fn curveTo(cx0: F26Dot6, cy0: F26Dot6, cx1: F26Dot6, cy1: F26Dot6, x: F26Dot6, y: F26Dot6): PathCommandF26Dot6;
    fn close(): PathCommandF26Dot6;
    fn toF32(): PathCommand;
}

export class OutlineBuffers {
    points: std.ArrayListUnmanaged(UnscaledPoint),
    scaledPoints: std.ArrayListUnmanaged(ScaledPoint),
    contours: std.ArrayListUnmanaged(u16),
    unscaledPoints: std.ArrayListUnmanaged(PointI32),
    tempFlags: std.ArrayListUnmanaged(PointFlags),
    tempContours: std.ArrayListUnmanaged(u16),
    deltas: std.ArrayListUnmanaged(PointI32),
    iupScratch: std.ArrayListUnmanaged(PointI32),
    touchedScratch: std.ArrayListUnmanaged(bool),
    commands: std.ArrayListUnmanaged(PathCommand),
    commandsF26Dot6: std.ArrayListUnmanaged(PathCommandF26Dot6),
    fn init(): OutlineBuffers;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clearRetainingCapacity(_: auto);
    fn reserveFromMaxp(_: auto, allocator: std.mem.Allocator, maxp: Maxp): !void;
}

export class GlyphOutlineResult {
    glyphId: GlyphId,
    points: &[]UnscaledPoint,
    scaledPoints: &[]ScaledPoint,
    contours: &[]u16,
    phantomPoints: [4]PointI32,
    scaledPhantomPoints: [4]PointF26Dot6,
    bbox: BoundingBoxI32,
    advanceWidth: i32,
    lsb: i32,
    scaledAdvanceWidth: F26Dot6,
    scaledLsb: F26Dot6,
    scaleFixed: Fixed,
    isEmpty: bool,
    isComposite: bool,
    hasVariations: bool,
    fn pointCount(): usize;
    fn contourCount(): usize;
    fn isScaled(): bool;
    fn scaledBboxF32(): BoundingBoxF32;
}

export fn computeScaleFixed(ppem: f32, unitsPerEm: u16): !Fixed;
export fn scaleCoordToF26Dot6(val: i32, scaleFixed: Fixed): F26Dot6;
export fn scalePointToF26Dot6(pt: UnscaledPoint, scaleFixed: Fixed): ScaledPoint;
export fn scalePointI32ToF26Dot6(pt: PointI32, scaleFixed: Fixed): PointF26Dot6;
export fn computePointsBbox(points: &[]UnscaledPoint): BoundingBoxI32;
export fn computeInitialPhantomPoints(bbox: BoundingBoxI32, advanceWidth: i32, lsb: i32): [4]PointI32;
export fn transformUnscaledPoint(pt: UnscaledPoint, xform: ComponentTransform): UnscaledPoint;
export fn computeComponentOffset(comp: Component, gvarDelta: PointI32): PointI32;
export class GlyfOutlineLoader {
    glyf: Glyf,
    loca: Loca,
    hmtx: Hmtx?,
    gvar: Gvar?,
    hvar: Hvar?,
    head: Head?,
    maxp: Maxp?,
    unitsPerEm: u16,
    numGlyphs: u16,
    fn init(glyf: Glyf, loca: Loca, hmtx: Hmtx?, gvar: Gvar?, hvar: Hvar?, head: Head?, maxp: Maxp?): GlyfOutlineLoader;
    fn initMinimal(glyf: Glyf, loca: Loca, unitsPerEm: u16): GlyfOutlineLoader;
    fn horizontalMetrics(gid: GlyphId, coords: &[]F2Dot14): [2]i32;
    fn computePhantoms(gid: GlyphId, bbox: BoundingBoxI32, coords: &[]F2Dot14): [4]PointI32;
    fn loadUnscaled(gid: GlyphId, coords: &[]F2Dot14, allocator: std.mem.Allocator, buffers: &mut OutlineBuffers): !GlyphOutlineResult;
    fn loadScaled(gid: GlyphId, ppem: f32, coords: &[]F2Dot14, allocator: std.mem.Allocator, buffers: &mut OutlineBuffers): !GlyphOutlineResult;
    fn loadAndEmitPath(gid: GlyphId, ppem: f32?, coords: &[]F2Dot14, allocator: std.mem.Allocator, buffers: &mut OutlineBuffers): !GlyphOutlineResult;
    fn loadAndEmitPathF26Dot6(gid: GlyphId, ppem: f32, coords: &[]F2Dot14, allocator: std.mem.Allocator, buffers: &mut OutlineBuffers): !GlyphOutlineResult;
    fn loadInternal(gid: GlyphId, coords: &[]F2Dot14, scaleFixedOpt: Fixed?, allocator: std.mem.Allocator, buffers: &mut OutlineBuffers): !GlyphOutlineResult;
    fn loadGlyphRecursive(gid: GlyphId, glyph: Glyph, coords: &[]F2Dot14, cachedScalars: &[]Fixed, hasActiveCoords: bool, depth: usize, allocator: std.mem.Allocator, buffers: &mut OutlineBuffers, outMetrics: &mut ResolvedMetrics): !void;
    fn loadSimpleGlyph(gid: GlyphId, simple: SimpleGlyph, coords: &[]F2Dot14, cachedScalars: &[]Fixed, hasActiveCoords: bool, allocator: std.mem.Allocator, buffers: &mut OutlineBuffers, outMetrics: &mut ResolvedMetrics): !void;
    fn loadCompositeGlyph(gid: GlyphId, comp: CompositeGlyph, coords: &[]F2Dot14, cachedScalars: &[]Fixed, hasActiveCoords: bool, depth: usize, allocator: std.mem.Allocator, buffers: &mut OutlineBuffers, outMetrics: &mut ResolvedMetrics): !void;
}

export class ContourPathEmitter {
    fn emitScaledF32(points: &[]ScaledPoint, contours: &[]u16, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(PathCommand)): !void;
    fn emitScaledF26Dot6(points: &[]ScaledPoint, contours: &[]u16, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(PathCommandF26Dot6)): !void;
    fn emitUnscaledF32(points: &[]UnscaledPoint, contours: &[]u16, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(PathCommand)): !void;
    fn emitScaledContourF32(contour: &[]ScaledPoint, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(PathCommand)): !void;
    fn emitScaledContourF26Dot6(contour: &[]ScaledPoint, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(PathCommandF26Dot6)): !void;
    fn emitUnscaledContourF32(contour: &[]UnscaledPoint, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(PathCommand)): !void;
}

export class OutlinePathStats {
    moveCount: usize,
    lineCount: usize,
    quadCount: usize,
    curveCount: usize,
    closeCount: usize,
    fn zero(): OutlinePathStats;
    fn totalCommands(): usize;
    fn totalSegments(): usize;
}

export class OutlinePathUtils {
    fn computeStats(commands: &[]PathCommand): OutlinePathStats;
    fn controlBbox(commands: &[]PathCommand): BoundingBoxF32?;
    fn transformCommands(commands: &mut []PathCommand, xx: f32, xy: f32, yx: f32, yy: f32, dx: f32, dy: f32);
    fn translateCommands(commands: &mut []PathCommand, dx: f32, dy: f32);
    fn flipY(commands: &mut []PathCommand);
    fn contourSignedArea(contour: &[]UnscaledPoint): f64;
    fn isClockwise(contour: &[]UnscaledPoint): bool;
}

export error PsError { OutOfBounds, UnexpectedEof, InvalidFormat, InvalidVersion, InvalidOffSize, InvalidIndexOffset, IndexOutOfBounds, InvalidNumber, StackOverflow, StackUnderflow, ExpectedInt, InvalidOperator, MissingBlendState, InvalidBlend, InvalidFdSelect, InvalidCharset, InvalidEncoding, SubrNestingLimit, MissingSubrs, InvalidSubrIndex, MissingCharStrings, GlyphNotFound, InvalidPfb, InvalidType1, Overflow, OutOfMemory, MalformedData }

export class CffIndexRange {
    start: usize,
    end: usize,
    fn new(start: usize, end: usize): CffIndexRange;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class Index1 {
    count: u16,
    offSize: u8,
    offsetsBytes: &[]u8,
    dataBytes: &[]u8,
    totalBytes: usize,
    fn empty(): Index1;
    fn read(data: FontData): !Index1;
    fn readFromCursor(cursor: &mut Cursor): !Index1;
    fn len(): usize;
    fn isEmpty(): bool;
    fn byteLen(): usize;
    fn getRange(index: usize): !CffIndexRange;
    fn get(index: usize): !&[]u8;
    fn getFontData(index: usize): !FontData;
    fn toCffIndex(): CffIndex;
}

export class Index2 {
    count: u32,
    offSize: u8,
    offsetsBytes: &[]u8,
    dataBytes: &[]u8,
    totalBytes: usize,
    fn empty(): Index2;
    fn read(data: FontData): !Index2;
    fn readFromCursor(cursor: &mut Cursor): !Index2;
    fn len(): usize;
    fn isEmpty(): bool;
    fn byteLen(): usize;
    fn getRange(index: usize): !CffIndexRange;
    fn get(index: usize): !&[]u8;
    fn getFontData(index: usize): !FontData;
    fn toCffIndex(): CffIndex;
}

export enum CffIndexVersion {
    Empty,
    Format1,
    Format2
}

export class CffIndex {
    version: CffIndexVersion,
    count: u32,
    offSize: u8,
    offsetsBytes: &[]u8,
    dataBytes: &[]u8,
    totalBytes: usize,
    fn empty(): CffIndex;
    fn fromIndex1(idx: Index1): CffIndex;
    fn fromIndex2(idx: Index2): CffIndex;
    fn read(data: FontData, isCff2: bool): !CffIndex;
    fn readFromCursor(cursor: &mut Cursor, isCff2: bool): !CffIndex;
    fn len(): usize;
    fn isEmpty(): bool;
    fn byteLen(): usize;
    fn dataSize(): usize;
    fn getRange(index: usize): !CffIndexRange;
    fn get(index: usize): !&[]u8;
    fn getFontData(index: usize): !FontData;
    fn iter(): CffIndexIter;
}

export class CffIndexIter {
    index: CffIndex,
    pos: usize,
    fn next(_: auto): (&[]u8)?;
}

export class StringId {
    raw: u16,
    fn new(raw: u16): StringId;
    fn fromI32(val: i32): StringId;
    fn toU16(): u16;
    fn toUsize(): usize;
    fn isStandard(): bool;
    fn customIndex(): usize?;
    fn resolveStandard(): (&[]u8)?;
    fn resolve(strings: CffIndex): (&[]u8)?;
    fn eql(other: StringId): bool;
}

export fn standardString(sid: StringId): (&[]u8)?;
export enum CharsetKind {
    IsoAdobe,
    Expert,
    ExpertSubset,
    Format0,
    Format1,
    Format2
}

export class CharsetEntry {
    glyphId: GlyphId,
    stringId: StringId,
}

export class Charset {
    kind: CharsetKind,
    numGlyphs: u32,
    rawData: &[]u8,
    fn read(cffData: FontData, charsetOffset: usize, numGlyphs: u32): !Charset;
    fn stringId(gidArg: GlyphId): StringId?;
    fn glyphId(sid: StringId): GlyphId?;
    fn iter(): CharsetIter;
}

export class CharsetIter {
    charset: Charset,
    nextGid: u32,
    fn next(_: auto): CharsetEntry?;
}

export enum PredefinedEncoding {
    Standard,
    Expert,
    IsoLatin1
}

export fn predefinedEncodingName(enc: PredefinedEncoding, code: u8): &[]u8;
export fn predefinedEncodingSid(enc: PredefinedEncoding, code: u8): StringId?;
export enum CffEncodingKind {
    Standard,
    Expert,
    Format0,
    Format1
}

export class EncodingRange1 {
    first: u8,
    nLeft: u8,
}

export class EncodingSupplement {
    code: u8,
    glyph: StringId,
}

export class CffEncoding {
    kind: CffEncodingKind,
    primaryData: &[]u8,
    primaryCount: usize,
    supplementData: &[]u8,
    supplementCount: usize,
    fn read(cffData: FontData, offset: usize): !CffEncoding;
    fn findSupplement(code: u8): StringId?;
    fn map(charset: Charset, code: u8): GlyphId?;
}

export enum FdSelectKind {
    Format0,
    Format3,
    Format4
}

export class FdSelectRange3 {
    first: u16,
    fd: u8,
}

export class FdSelectRange4 {
    first: u32,
    fd: u16,
}

export class FdSelect {
    kind: FdSelectKind,
    nRanges: u32,
    sentinel: u32,
    rawData: &[]u8,
    fn read(data: FontData): !FdSelect;
    fn fontIndex(glyphId: GlyphId): u16?;
}

export class BlendAxisTriple {
    start: F2Dot14,
    peak: F2Dot14,
    end: F2Dot14,
    fn computeScalar(coord: F2Dot14): Fixed;
}

export class BlendState {
    ivsData: &[]u8,
    coords: &[]F2Dot14,
    storeIndex: u16,
    scalarCount: usize,
    scalars: [64]Fixed,
    hasStore: bool,
    fn none(): BlendState;
    fn init(ivsData: &[]u8, coords: &[]F2Dot14, storeIndex: u16): !BlendState;
    fn fromScalars(scalarsSlice: &[]Fixed): BlendState;
    fn regionCount(): usize;
    fn activeScalars(): &[]Fixed;
    fn setStoreIndex(_: auto, vsIndex: u16): !void;
}

export enum PsNumberKind {
    I32,
    Fixed
}

export class PsNumber {
    kind: PsNumberKind,
    raw: i32,
    fn fromI32(val: i32): PsNumber;
    fn fromFixed(val: Fixed): PsNumber;
    fn isFixed(): bool;
    fn toI32(): i32;
    fn toFixed(): Fixed;
    fn toF32(): f32;
    fn toF64(): f64;
    fn eql(other: PsNumber): bool;
}

export class BcdComponents {
    mantissa: i64,
    exponent: i32,
    negative: bool,
    fn parse(cursor: &mut Cursor): !BcdComponents;
    fn toF64(): f64;
    fn toFixed(): Fixed;
}

export fn parsePsInt(cursor: &mut Cursor, b0: u8): !i32;
export class OperandStack {
    values: [513]PsNumber,
    top: usize,
    maxLen: usize,
    fn new(isCff2: bool): OperandStack;
    fn withLimit(limit: usize): OperandStack;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn push(_: auto, value: PsNumber): !void;
    fn pushI32(_: auto, value: i32): !void;
    fn pushFixed(_: auto, value: Fixed): !void;
    fn pop(_: auto): !PsNumber;
    fn popI32(_: auto): !i32;
    fn popFixed(_: auto): !Fixed;
    fn get(index: usize): !PsNumber;
    fn getI32(index: usize): !i32;
    fn getFixed(index: usize): !Fixed;
    fn slice(): &[]PsNumber;
    fn applyBlend(_: auto, blend: BlendState): !void;
    fn decodeDeltaFixed(out: &mut []Fixed): usize;
}

export enum DictOperator {
    Version,
    Notice,
    FullName,
    FamilyName,
    Weight,
    FontBbox,
    BlueValues,
    OtherBlues,
    FamilyBlues,
    FamilyOtherBlues,
    StdHw,
    StdVw,
    UniqueId,
    Xuid,
    Charset,
    Encoding,
    CharstringsOffset,
    PrivateDictRange,
    SubrsOffset,
    DefaultWidthX,
    NominalWidthX,
    VariationStoreIndex,
    Blend,
    VariationStoreOffset,
    Copyright,
    IsFixedPitch,
    ItalicAngle,
    UnderlinePosition,
    UnderlineThickness,
    PaintType,
    CharstringType,
    FontMatrix,
    StrokeWidth,
    BlueScale,
    BlueShift,
    BlueFuzz,
    StemSnapH,
    StemSnapV,
    ForceBold,
    LanguageGroup,
    ExpansionFactor,
    InitialRandomSeed,
    SyntheticBase,
    PostScript,
    BaseFontName,
    BaseFontBlend,
    Ros,
    CidFontVersion,
    CidFontRevision,
    CidFontType,
    CidCount,
    UidBase,
    FdArrayOffset,
    FdSelectOffset,
    FontName
}

export fn dictOperatorFromByte(b0: u8): DictOperator?;
export fn dictOperatorFromEscapedByte(b1: u8): DictOperator?;
export enum DictTokenKind {
    Operator,
    Operand,
    InvalidOperator,
    InvalidTwoByteOperator
}

export class DictToken {
    kind: DictTokenKind,
    operator: DictOperator,
    operand: PsNumber,
    rawOpcode: u8,
    hasBcd: bool,
    bcd: BcdComponents,
}

export class RosInfo {
    registry: StringId,
    ordering: StringId,
    supplement: i32,
}

export class BlueValuesArray {
    values: [14]Fixed,
    len: usize,
    fn empty(): BlueValuesArray;
    fn slice(): &[]Fixed;
}

export class StemSnapArray {
    values: [12]Fixed,
    len: usize,
    fn empty(): StemSnapArray;
    fn slice(): &[]Fixed;
}

export class DictEntry {
    operator: DictOperator,
    operandCount: usize,
    operands: [14]PsNumber,
    sidValue: StringId,
    intValue: i32,
    usizeValue: usize,
    rangeStart: usize,
    rangeLen: usize,
    fixedValue: Fixed,
    matrixValue: MatrixF32,
    bboxValue: BoundingBoxF32,
    rosValue: RosInfo,
    fn empty(op: DictOperator): DictEntry;
}

export class DictParser {
    cursor: Cursor,
    stack: OperandStack,
    blend: BlendState,
    isCff2: bool,
    fn new(dictBytes: &[]u8, isCff2: bool): DictParser;
    fn withBlend(dictBytes: &[]u8, isCff2: bool, blend: BlendState): DictParser;
    fn nextToken(_: auto): !DictToken?;
    fn nextEntry(_: auto): !DictEntry?;
}

export class TopDict {
    version: StringId?,
    notice: StringId?,
    copyright: StringId?,
    fullName: StringId?,
    familyName: StringId?,
    weight: StringId?,
    isFixedPitch: bool,
    italicAngle: Fixed,
    underlinePosition: Fixed,
    underlineThickness: Fixed,
    paintType: i32,
    charstringType: i32,
    fontMatrix: MatrixF32,
    hasFontMatrix: bool,
    uniqueId: i32?,
    fontBbox: BoundingBoxF32,
    strokeWidth: Fixed,
    charsetOffset: usize,
    encodingOffset: usize,
    charstringsOffset: usize?,
    privateRangeStart: usize,
    privateRangeLen: usize,
    hasPrivateRange: bool,
    syntheticBase: i32?,
    postScript: StringId?,
    baseFontName: StringId?,
    isCid: bool,
    ros: RosInfo?,
    cidFontVersion: Fixed,
    cidFontRevision: Fixed,
    cidFontType: i32,
    cidCount: u32,
    uidBase: i32?,
    fdArrayOffset: usize?,
    fdSelectOffset: usize?,
    fontName: StringId?,
    varStoreOffset: usize?,
    fn defaultDict(): TopDict;
    fn parse(dictBytes: &[]u8, isCff2: bool): !TopDict;
}

export class PrivateDict {
    blueValues: BlueValuesArray,
    otherBlues: BlueValuesArray,
    familyBlues: BlueValuesArray,
    familyOtherBlues: BlueValuesArray,
    blueScale: Fixed,
    blueShift: Fixed,
    blueFuzz: Fixed,
    stdHw: Fixed?,
    stdVw: Fixed?,
    stemSnapH: StemSnapArray,
    stemSnapV: StemSnapArray,
    forceBold: bool,
    languageGroup: i32,
    expansionFactor: Fixed,
    initialRandomSeed: i32,
    subrsOffset: usize?,
    defaultWidthX: Fixed,
    nominalWidthX: Fixed,
    variationStoreIndex: u16,
    fn defaultDict(): PrivateDict;
    fn parse(dictBytes: &[]u8, isCff2: bool, blend: BlendState): !PrivateDict;
}

export class FontDict {
    fontName: StringId?,
    fontMatrix: MatrixF32,
    hasFontMatrix: bool,
    privateRangeStart: usize,
    privateRangeLen: usize,
    hasPrivateRange: bool,
    fn defaultDict(): FontDict;
    fn parse(dictBytes: &[]u8, isCff2: bool): !FontDict;
}

export fn cffSubrBias(subrCount: usize): i32;
export fn resolveSubrIndex(subrCount: usize, biasedIndex: i32): !usize;
export class CffHeader {
    major: u8,
    minor: u8,
    hdrSize: u8,
    offSize: u8,
    offsetData: FontData,
    trailingData: &[]u8,
    fn read(data: FontData): !CffHeader;
    fn isVersion1(): bool;
}

export class Cff {
    header: CffHeader,
    names: Index1,
    topDicts: Index1,
    strings: Index1,
    globalSubrs: Index1,
    fn read(data: FontData): !Cff;
    fn offsetData(): FontData;
    fn fontCount(): usize;
    fn name(index: usize): (&[]u8)?;
    fn topDictData(index: usize): (&[]u8)?;
    fn parseTopDict(index: usize): !TopDict;
    fn string(sid: StringId): (&[]u8)?;
    fn globalSubrIndex(): CffIndex;
    fn charstrings(topDictIndex: usize): !CffIndex;
    fn charset(topDictIndex: usize): !Charset?;
    fn encoding(topDictIndex: usize): !CffEncoding?;
    fn fontRef(topDictIndex: usize): !CffFontRef;
}

export class Cff2Header {
    major: u8,
    minor: u8,
    headerSize: u8,
    topDictLength: u16,
    offsetData: FontData,
    topDictBytes: &[]u8,
    trailingData: &[]u8,
    fn read(data: FontData): !Cff2Header;
    fn isVersion2(): bool;
}

export class Cff2 {
    header: Cff2Header,
    globalSubrs: Index2,
    fn read(data: FontData): !Cff2;
    fn offsetData(): FontData;
    fn topDictData(): &[]u8;
    fn parseTopDict(): !TopDict;
    fn globalSubrIndex(): CffIndex;
    fn varStoreData(): !(&[]u8)?;
    fn fontRef(): !CffFontRef;
}

export class Subfont {
    index: u16,
    isCff2: bool,
    fontMatrix: MatrixF32,
    hasFontMatrix: bool,
    privateDict: PrivateDict,
    privateDictRangeStart: usize,
    privateDictRangeLen: usize,
    localSubrs: CffIndex,
    hasLocalSubrs: bool,
    storeIndex: u16,
    fn defaultWidthX(): Fixed;
    fn nominalWidthX(): Fixed;
    fn localSubrBias(): i32;
    fn localSubr(biasedIndex: i32): !&[]u8;
}

export class CffFontInfo {
    isCff2: bool,
    isCid: bool,
    numGlyphs: u32,
    subfontCount: u16,
    globalSubrCount: usize,
    unitsPerEm: u16,
    fontName: &[]u8,
    fullName: &[]u8,
    familyName: &[]u8,
    weight: &[]u8,
    version: &[]u8,
    notice: &[]u8,
    copyright: &[]u8,
    isFixedPitch: bool,
    italicAngle: f32,
    underlinePosition: f32,
    underlineThickness: f32,
    fontBbox: BoundingBoxF32,
    fontMatrix: MatrixF32,
}

export class CffOutlineMetrics {
    glyphId: GlyphId,
    subfontIndex: u16,
    advanceWidth: f32,
    hasExplicitWidth: bool,
    bbox: BoundingBoxF32,
    commandCount: usize,
    contourCount: usize,
}

export class CffGlyphInfo {
    glyphId: GlyphId,
    subfontIndex: u16,
    sid: StringId?,
    name: &[]u8,
    unicode: u32?,
    charstringLen: usize,
}

export class CffFontRef {
    isCff2: bool,
    offsetData: FontData,
    topDict: TopDict,
    fontName: &[]u8,
    strings: CffIndex,
    globalSubrs: CffIndex,
    charstrings: CffIndex,
    fdArray: CffIndex,
    hasFdArray: bool,
    fdSelect: FdSelect,
    hasFdSelect: bool,
    charset: Charset,
    hasCharset: bool,
    encoding: CffEncoding,
    hasEncoding: bool,
    varStoreBytes: &[]u8,
    hasVarStore: bool,
    fn fromCff(cff: Cff, topDictIndex: usize): !CffFontRef;
    fn fromCff2(cff2: Cff2): !CffFontRef;
    fn numGlyphs(): u32;
    fn subfontCount(): u16;
    fn subfontIndex(gidArg: GlyphId): u16;
    fn subfont(subfontIdx: u16, coords: &[]F2Dot14): !Subfont;
    fn charstringData(gidArg: GlyphId): !&[]u8;
    fn resolveString(sid: StringId): (&[]u8)?;
    fn glyphName(gidArg: GlyphId): (&[]u8)?;
    fn glyphInfo(gidArg: GlyphId): !CffGlyphInfo;
    fn unitsPerEm(): u16;
    fn fontInfo(): CffFontInfo;
    fn blendState(coords: &[]F2Dot14, storeIdx: u16): !BlendState;
}

export class AglVariantSplit {
    base: &[]u8,
    variant: (&[]u8)?,
}

export class AglEntry {
    name: &[]u8,
    codepoint: u32,
}

export class AglGlyphName {
    raw: &[]u8,
    fn new(name: &[]u8): AglGlyphName;
    fn splitVariant(name: &[]u8): AglVariantSplit;
    fn lookupTable(name: &[]u8): u32?;
    fn decodeUHex(name: &[]u8): u32?;
    fn decodeUniHex(name: &[]u8): u32?;
    fn nameToUnicode(name: &[]u8): u32?;
    fn nameToUnicodes(name: &[]u8, out: &mut []u32): usize;
    fn unicodeToName(codepoint: u32): (&[]u8)?;
    fn toUnicode(): u32?;
    fn baseName(): &[]u8;
    fn variantName(): (&[]u8)?;
}

export enum CharStringCommandKind {
    MoveTo,
    LineTo,
    CurveTo,
    Close
}

export class CharStringCommand {
    kind: CharStringCommandKind,
    x0: Fixed,
    y0: Fixed,
    x1: Fixed,
    y1: Fixed,
    x2: Fixed,
    y2: Fixed,
    fn moveTo(x: Fixed, y: Fixed): CharStringCommand;
    fn lineTo(x: Fixed, y: Fixed): CharStringCommand;
    fn curveTo(cx0: Fixed, cy0: Fixed, cx1: Fixed, cy1: Fixed, x: Fixed, y: Fixed): CharStringCommand;
    fn closePath(): CharStringCommand;
    fn p0(): PointF32;
    fn p1(): PointF32;
    fn p2(): PointF32;
}

export class CharStringSink {
    list: std.ArrayListUnmanaged(CharStringCommand),
    allocator: std.mem.Allocator?,
    collectCommands: bool,
    commandCount: usize,
    contourCount: usize,
    hasBounds: bool,
    xMin: f32,
    yMin: f32,
    xMax: f32,
    yMax: f32,
    fn init(allocator: std.mem.Allocator): CharStringSink;
    fn metricsOnly(): CharStringSink;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn commands(): &[]CharStringCommand;
    fn isEmpty(): bool;
    fn boundingBox(): BoundingBoxF32;
    fn includePoint(_: auto, fx: Fixed, fy: Fixed);
    fn pushCmd(_: auto, cmd: CharStringCommand): !void;
    fn moveTo(_: auto, x: Fixed, y: Fixed): !void;
    fn lineTo(_: auto, x: Fixed, y: Fixed): !void;
    fn curveTo(_: auto, cx0: Fixed, cy0: Fixed, cx1: Fixed, cy1: Fixed, x: Fixed, y: Fixed): !void;
    fn close(_: auto): !void;
}

export enum CharStringOperator {
    Hstem,
    Vstem,
    Vmoveto,
    Rlineto,
    Hlineto,
    Vlineto,
    Rrcurveto,
    Callsubr,
    Return,
    Endchar,
    Vsindex,
    Blend,
    Hstemhm,
    Hintmask,
    Cntrmask,
    Rmoveto,
    Hmoveto,
    Vstemhm,
    Rcurveline,
    Rlinecurve,
    Vvcurveto,
    Hhcurveto,
    Callgsubr,
    Vhcurveto,
    Hvcurveto,
    And,
    Or,
    Not,
    Abs,
    Add,
    Sub,
    Div,
    Neg,
    Eq,
    Drop,
    Put,
    Get,
    Ifelse,
    Random,
    Mul,
    Sqrt,
    Dup,
    Exch,
    Index,
    Roll,
    Hflex,
    Flex,
    Hflex1,
    Flex1
}

export fn charstringOpFromByte(b0: u8): CharStringOperator?;
export fn charstringOpFromEscapedByte(b1: u8): CharStringOperator?;
export class SubrFrame {
    bytes: &[]u8,
    pos: usize,
    fn empty(): SubrFrame;
    fn new(bytes: &[]u8): SubrFrame;
    fn remaining(): usize;
    fn readByte(_: auto): !u8;
    fn skip(_: auto, n: usize): !void;
}

export class EvalState {
    isCff2: bool,
    x: Fixed,
    y: Fixed,
    startX: Fixed,
    startY: Fixed,
    isOpen: bool,
    hasWidth: bool,
    width: Fixed,
    widthParsed: bool,
    stemCount: usize,
    stack: OperandStack,
    transient: [32]Fixed,
    frames: [12]SubrFrame,
    frameDepth: usize,
    blend: BlendState,
    rngState: u32,
    finished: bool,
    fn init(isCff2: bool, blend: BlendState): EvalState;
    fn pushFrame(_: auto, bytes: &[]u8): !void;
    fn popFrame(_: auto);
    fn consumeOptionalWidth(_: auto, hasExtraArg: bool): usize;
    fn closeIfOpen(_: auto, sink: &mut CharStringSink): !void;
    fn emitMoveTo(_: auto, sink: &mut CharStringSink, dx: Fixed, dy: Fixed): !void;
    fn emitLineTo(_: auto, sink: &mut CharStringSink, dx: Fixed, dy: Fixed): !void;
    fn emitCurveTo(_: auto, sink: &mut CharStringSink, dx1: Fixed, dy1: Fixed, dx2: Fixed, dy2: Fixed, dx3: Fixed, dy3: Fixed): !void;
}

export class EvalResult {
    hasWidth: bool,
    widthDelta: Fixed,
    stemCount: usize,
    commandCount: usize,
    contourCount: usize,
    bbox: BoundingBoxF32,
}

export class CharStringEvaluator {
    isCff2: bool,
    globalSubrs: CffIndex,
    localSubrs: CffIndex,
    blend: BlendState,
    fn new(isCff2: bool, globalSubrs: CffIndex, localSubrs: CffIndex, blend: BlendState): CharStringEvaluator;
    fn evaluate(charstringBytes: &[]u8, sink: &mut CharStringSink): !EvalResult;
    fn execOperator(state: &mut EvalState, op: CharStringOperator, sink: &mut CharStringSink): !void;
    fn execAlternatingCurve(state: &mut EvalState, sink: &mut CharStringSink, startHoriz: bool): !void;
}

export enum PfbSectionKind {
    Ascii,
    Binary,
    Eof
}

export class PfbSection {
    kind: PfbSectionKind,
    data: &[]u8,
    offset: usize,
}

export class PfbParser {
    bytes: &[]u8,
    pos: usize,
    reachedEof: bool,
    fn new(bytes: &[]u8): PfbParser;
    fn isPfb(bytes: &[]u8): bool;
    fn next(_: auto): !PfbSection?;
}

export class EexecDecryptor {
    state: u16,
    skipRemaining: usize,
    fn init(skipBytes: usize): EexecDecryptor;
    fn defaultInit(): EexecDecryptor;
    fn decryptByte(_: auto, cipherByte: u8): u8;
    fn isAsciiHex(input: &[]u8): bool;
    fn decryptAll(_: auto, allocator: std.mem.Allocator, input: &[]u8): ![]u8;
    fn decryptInto(_: auto, input: &[]u8, dst: &mut []u8): usize;
}

export class CharStringDecryptor {
    state: u16,
    lenIV: i32,
    fn init(lenIV: i32): CharStringDecryptor;
    fn defaultInit(): CharStringDecryptor;
    fn decryptByte(_: auto, cipherByte: u8): u8;
    fn decryptInto(_: auto, input: &[]u8, dst: &mut []u8): usize;
    fn decryptAll(_: auto, allocator: std.mem.Allocator, input: &[]u8): ![]u8;
}

export enum PsTokenKind {
    LiteralName,
    Keyword,
    Integer,
    Real,
    String,
    HexString,
    ArrayStart,
    ArrayEnd,
    ProcStart,
    ProcEnd,
    DictStart,
    DictEnd
}

export class PsToken {
    kind: PsTokenKind,
    text: &[]u8,
    intVal: i64,
    floatVal: f64,
    offset: usize,
}

export class PsTokenizer {
    bytes: &[]u8,
    pos: usize,
    fn new(bytes: &[]u8): PsTokenizer;
    fn remaining(): usize;
    fn skipWhitespaceAndComments(_: auto);
    fn readBinaryChunk(_: auto, count: usize): !&[]u8;
    fn nextToken(_: auto): PsToken?;
}

export enum Type1EncodingKind {
    Standard,
    IsoLatin1,
    Expert,
    Custom
}

export class Type1Encoding {
    kind: Type1EncodingKind,
    names: [256]&[]u8,
    fn standard(): Type1Encoding;
    fn isoLatin1(): Type1Encoding;
    fn expert(): Type1Encoding;
    fn custom(): Type1Encoding;
    fn set(_: auto, code: u8, glyphName: &[]u8);
    fn nameForCode(code: u8): &[]u8;
}

export enum Type1Operator {
    Hstem,
    Vstem,
    Vmoveto,
    Rlineto,
    Hlineto,
    Vlineto,
    Rrcurveto,
    Closepath,
    Callsubr,
    Return,
    Hsbw,
    Endchar,
    Rmoveto,
    Hmoveto,
    Vhcurveto,
    Hvcurveto,
    Dotsection,
    Vstem3,
    Hstem3,
    Seac,
    Sbw,
    Div,
    Callothersubr,
    Pop,
    Setcurrentpoint
}

export fn type1OpFromByte(b0: u8): Type1Operator?;
export fn type1OpFromEscapedByte(b1: u8): Type1Operator?;
export class Type1EvalMetrics {
    lsbX: Fixed,
    lsbY: Fixed,
    widthX: Fixed,
    widthY: Fixed,
    hasSeac: bool,
    seacBaseChar: u8,
    seacAccentChar: u8,
    seacAdx: Fixed,
    seacAdy: Fixed,
}

export class Type1CharString {
    bytes: &[]u8,
    fn new(decryptedBytes: &[]u8): Type1CharString;
    fn evaluate(subrs: &[]&[]u8, sink: &mut CharStringSink): !Type1EvalMetrics;
}

export class Type1Dict {
    fontName: &[]u8,
    fullName: &[]u8,
    familyName: &[]u8,
    weight: &[]u8,
    version: &[]u8,
    notice: &[]u8,
    isFixedPitch: bool,
    italicAngle: f32,
    underlinePosition: f32,
    underlineThickness: f32,
    paintType: i32,
    fontType: i32,
    fontMatrix: MatrixF32,
    fontBbox: BoundingBoxF32,
    uniqueId: i32?,
    strokeWidth: f32,
    lenIV: i32,
    blueValues: BlueValuesArray,
    otherBlues: BlueValuesArray,
    familyBlues: BlueValuesArray,
    familyOtherBlues: BlueValuesArray,
    blueScale: f32,
    blueShift: f32,
    blueFuzz: f32,
    stdHw: f32?,
    stdVw: f32?,
    stemSnapH: StemSnapArray,
    stemSnapV: StemSnapArray,
    forceBold: bool,
    languageGroup: i32,
    fn defaultDict(): Type1Dict;
    fn parseStream(_: auto, bytes: &[]u8);
}

export class Type1GlyphEntry {
    name: &[]u8,
    encryptedData: &[]u8,
}

export class Type1Font {
    dict: Type1Dict,
    encoding: Type1Encoding,
    asciiHeader: &[]u8,
    decryptedPrivate: []u8,
    subrs: std.ArrayListUnmanaged([]const u8),
    glyphs: std.ArrayListUnmanaged(Type1GlyphEntry),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, rawBytes: &[]u8): !Type1Font;
    fn deinit(_: auto);
    fn glyphCount(): usize;
    fn subrCount(): usize;
    fn findGlyph(glyphName: &[]u8): (&[]u8)?;
    fn decryptGlyph(allocator: std.mem.Allocator, glyphName: &[]u8): ![]u8;
}

export class CidFontDict {
    fontName: &[]u8,
    fontMatrix: MatrixF32,
    paintType: i32,
    lenIV: i32,
    subrMapOffset: usize,
    sdBytes: u8,
    subrCount: usize,
    privateDict: Type1Dict,
    fn defaultDict(): CidFontDict;
}

export class CidGlyphLocation {
    fdIndex: u16,
    charstringOffset: usize,
    charstringLen: usize,
}

export class CidFont {
    cidFontName: &[]u8,
    cidFontType: i32,
    cidFontVersion: f32,
    cidCount: u32,
    uidBase: i32?,
    fdBytes: u8,
    gdBytes: u8,
    cidMapOffset: usize,
    fontBbox: BoundingBoxF32,
    registry: &[]u8,
    ordering: &[]u8,
    supplement: i32,
    fontDicts: std.ArrayListUnmanaged(CidFontDict),
    binaryData: &[]u8,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, rawBytes: &[]u8): !CidFont;
    fn deinit(_: auto);
    fn locateCid(cid: u32): !CidGlyphLocation;
    fn encryptedCharstring(cid: u32): !&[]u8;
}

export class NormalizedCoord {
    raw: F2Dot14,
    fn fromF2Dot14(val: F2Dot14): NormalizedCoord;
    fn fromBits(bits: i16): NormalizedCoord;
    fn fromF32(val: f32): NormalizedCoord;
    fn toF2Dot14(): F2Dot14;
    fn toBits(): i16;
    fn toF32(): f32;
    fn toFixed(): Fixed;
    fn isDefault(): bool;
    fn eql(other: NormalizedCoord): bool;
}

export class Size {
    ppemOpt: f32?,
    fn unscaled(): Size;
    fn new(ppemVal: f32): Size;
    fn ppem(): f32?;
    fn isUnscaled(): bool;
    fn isScaled(): bool;
    fn linearScale(unitsPerEm: u16): f32;
    fn scale(unitsPerEm: u16): f32;
    fn fixedLinearScale(unitsPerEm: u16): Fixed;
    fn scaleF32(val: f32, unitsPerEm: u16): f32;
    fn scaleI32(val: i32, unitsPerEm: u16): f32;
    fn scaleBbox(bbox: BoundingBoxF32, unitsPerEm: u16): BoundingBoxF32;
    fn eql(other: Size): bool;
}

export class LocationRef {
    coordsSlice: &[]F2Dot14,
    fn new(coordsVal: &[]F2Dot14): LocationRef;
    fn defaultLocation(): LocationRef;
    fn coords(): &[]F2Dot14;
    fn asSlice(): &[]F2Dot14;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isDefault(): bool;
    fn getOrDefault(axisIdx: usize): F2Dot14;
    fn get(axisIdx: usize): F2Dot14?;
    fn effectiveCoords(): &[]F2Dot14;
    fn eql(other: LocationRef): bool;
}

export class Location {
    buf: [64]F2Dot14,
    count: usize,
    fn new(): Location;
    fn withAxisCount(axisCount: usize): Location;
    fn fromSlice(coords: &[]F2Dot14): Location;
    fn asSlice(): &[]F2Dot14;
    fn asMutSlice(_: auto): []F2Dot14;
    fn asRef(): LocationRef;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isDefault(): bool;
    fn get(axisIdx: usize): F2Dot14?;
    fn set(_: auto, axisIdx: usize, val: F2Dot14): bool;
    fn eql(other: Location): bool;
}

export class Stretch {
    raw: f32,
    fn new(percentageVal: f32): Stretch;
    fn fromRatio(ratioVal: f32): Stretch;
    fn fromOs2WidthClass(widthClass: u16): Stretch;
    fn percentage(): f32;
    fn toRatio(): f32;
    fn ratio(): f32;
    fn toOs2WidthClass(): u16;
    fn isNormal(): bool;
    fn isCondensed(): bool;
    fn isExpanded(): bool;
    fn name(): &[]u8;
    fn eql(other: Stretch): bool;
    fn cmp(other: Stretch): i32;
}

export enum StyleKind {
    Normal,
    Italic,
    Oblique
}

export class Style {
    kind: StyleKind,
    obliqueAngle: f32?,
    fn oblique(angleDeg: f32?): Style;
    fn fromObliqueFixed(angleVal: Fixed): Style;
    fn angleDegrees(): f32;
    fn explicitObliqueAngle(): f32?;
    fn isNormal(): bool;
    fn isItalic(): bool;
    fn isOblique(): bool;
    fn name(): &[]u8;
    fn eql(other: Style): bool;
}

export class Weight {
    raw: f32,
    fn new(val: f32): Weight;
    fn fromOs2WeightClass(weightClass: u16): Weight;
    fn value(): f32;
    fn toOs2WeightClass(): u16;
    fn isNormal(): bool;
    fn isBold(): bool;
    fn isLight(): bool;
    fn name(): &[]u8;
    fn eql(other: Weight): bool;
    fn cmp(other: Weight): i32;
}

export class FontAttributes {
    stretch: Stretch,
    style: Style,
    weight: Weight,
    fn new(stretchVal: Stretch, styleVal: Style, weightVal: Weight): FontAttributes;
    fn defaultAttributes(): FontAttributes;
    fn fromTables(os2Opt: Os2?, headOpt: Head?, postOpt: Post?, fvarOpt: Fvar?): FontAttributes;
    fn withStretch(val: Stretch): FontAttributes;
    fn withStyle(val: Style): FontAttributes;
    fn withWeight(val: Weight): FontAttributes;
    fn eql(other: FontAttributes): bool;
}

export enum CharmapSource {
    None,
    Unicode,
    Symbol,
    MacRoman
}

export class CharmapMappings {
    inner: CmapSubtableIter?,
    symbolMode: bool,
    fn empty(): CharmapMappings;
    fn next(_: auto): CmapMapping?;
}

export class Charmap {
    cmapTable: Cmap?,
    primarySubtable: CmapSubtable?,
    uvsSubtableOpt: Cmap14?,
    sourceKind: CharmapSource,
    symbolFlag: bool,
    selectedIndex: u16?,
    selectedPlatformId: u16,
    selectedEncodingId: u16,
    fn empty(): Charmap;
    fn fromCmap(cmap: Cmap): Charmap;
    fn fromSubtable(subtable: CmapSubtable, uvs: Cmap14?, src: CharmapSource): Charmap;
    fn hasMapping(): bool;
    fn isSymbol(): bool;
    fn source(): CharmapSource;
    fn hasUvs(): bool;
    fn activeSubtable(): CmapSubtable?;
    fn uvsSubtable(): Cmap14?;
    fn subtableIndex(): u16?;
    fn platformId(): u16;
    fn encodingId(): u16;
    fn map(codepoint: u32): GlyphId?;
    fn mapVariant(codepoint: u32, selector: u32): MapVariant?;
    fn resolveVariantGlyph(codepoint: u32, selector: u32): GlyphId?;
    fn mappings(): CharmapMappings;
    fn mappingsWithLimits(limits: CmapIterLimits): CharmapMappings;
}

export class DecorationMetrics {
    offset: f32,
    thickness: f32,
    fn new(offsetVal: f32, thicknessVal: f32): DecorationMetrics;
    fn scale(factor: f32): DecorationMetrics;
    fn eql(other: DecorationMetrics): bool;
}

export class Metrics {
    unitsPerEm: u16,
    glyphCount: u16,
    bounds: BoundingBoxF32?,
    averageWidth: f32?,
    capHeight: f32?,
    xHeight: f32?,
    ascent: f32,
    descent: f32,
    leading: f32,
    maxWidth: f32?,
    underlineMetrics: DecorationMetrics?,
    strikeoutMetrics: DecorationMetrics?,
    italicAngle: f32,
    isMonospace: bool,
    fn compute(head: Head, maxp: Maxp, hheaOpt: Hhea?, os2Opt: Os2?, postOpt: Post?, mvarOpt: Mvar?, size: Size, loc: LocationRef): Metrics;
    fn fromTables(head: Head, maxp: Maxp, hheaOpt: Hhea?, os2Opt: Os2?, postOpt: Post?, mvarOpt: Mvar?): Metrics;
    fn lineHeight(): f32;
    fn scaleToSize(size: Size): Metrics;
}

export class GlyphMetrics {
    unitsPerEm: u16,
    glyphCount: u16,
    scaleFactor: f32,
    isScaledSize: bool,
    loc: LocationRef,
    hmtx: Hmtx?,
    vmtx: Vmtx?,
    hvar: Hvar?,
    vvar: Vvar?,
    loca: Loca?,
    glyf: Glyf?,
    hhea: Hhea?,
    vhea: Vhea?,
    os2: Os2?,
    fn new(head: Head, maxp: Maxp, hmtxOpt: Hmtx?, vmtxOpt: Vmtx?, hvarOpt: Hvar?, vvarOpt: Vvar?, locaOpt: Loca?, glyfOpt: Glyf?, hheaOpt: Hhea?, vheaOpt: Vhea?, os2Opt: Os2?, size: Size, locRef: LocationRef): GlyphMetrics;
    fn isValidGlyph(gid: GlyphId): bool;
    fn advanceWidth(gid: GlyphId): f32?;
    fn leftSideBearing(gid: GlyphId): f32?;
    fn rightSideBearing(gid: GlyphId): f32?;
    fn advanceHeight(gid: GlyphId): f32?;
    fn topSideBearing(gid: GlyphId): f32?;
    fn bounds(gid: GlyphId): BoundingBoxF32?;
    fn hasVerticalMetrics(): bool;
    fn hasOutlineBounds(): bool;
    fn hasHorizontalVariations(): bool;
    fn hasVerticalVariations(): bool;
}

export class StringIdModel {
    id: NameId,
    fn new(rawVal: u16): StringIdModel;
    fn fromNameId(nid: NameId): StringIdModel;
    fn toNameId(): NameId;
    fn toU16(): u16;
    fn isPredefined(): bool;
    fn isFontSpecific(): bool;
    fn eql(other: StringIdModel): bool;
}

export class LangIdMapping {
    langId: u16,
    tag: &[]u8,
}

export fn windowsLcidToBcp47(lcid: u16): (&[]u8)?;
export fn macLangToBcp47(langId: u16): (&[]u8)?;
export class LocalizedString {
    nameTable: Name,
    record: NameRecord,
    strData: FontData,
    fn nameId(): NameId;
    fn platformId(): PlatformId;
    fn platformIdRaw(): u16;
    fn encodingId(): u16;
    fn languageId(): u16;
    fn encoding(): NameEncoding;
    fn usesLangTag(): bool;
    fn language(): (&[]u8)?;
    fn languageTagString(): NameString?;
    fn languageToUtf8(allocator: std.mem.Allocator): !([]u8)?;
    fn isEnglish(): bool;
    fn matchesLanguage(bcp47: &[]u8): bool;
    fn string(): NameString?;
    fn chars(): NameCharIter?;
    fn eqlAscii(expected: &[]u8): bool;
    fn toUtf8(allocator: std.mem.Allocator): ![]u8;
}

export class LocalizedStrings {
    nameTable: Name?,
    strData: FontData,
    targetId: NameId,
    cursorIndex: usize,
    fn new(nameOpt: Name?, targetId: NameId): LocalizedStrings;
    fn empty(targetId: NameId): LocalizedStrings;
    fn reset(_: auto);
    fn next(_: auto): LocalizedString?;
    fn englishOrFirst(): LocalizedString?;
    fn forLanguage(bcp47: &[]u8): LocalizedString?;
    fn countMatching(): usize;
}

export class Setting {
    selector: Tag,
    value: f32,
    fn new(selectorTag: Tag, val: f32): Setting;
    fn toUserCoordinate(): UserCoordinate;
    fn eql(other: Setting): bool;
}

export class Axis {
    index: usize,
    tag: Tag,
    nameId: NameId,
    minValue: f32,
    defaultValue: f32,
    maxValue: f32,
    isHidden: bool,
    rawRecord: VariationAxisRecord,
    fn fromRecord(axisIndex: usize, rec: VariationAxisRecord): Axis;
    fn clamp(userVal: f32): f32;
    fn normalize(userVal: f32): F2Dot14;
    fn normalizeWithAvar(userVal: f32, segMap: SegmentMaps?): F2Dot14;
    fn isDefault(userVal: f32): bool;
    fn eql(other: Axis): bool;
}

export class AxisIter {
    fvarOpt: Fvar?,
    cursor: usize,
    total: usize,
    fn next(_: auto): Axis?;
}

export class AxisCollection {
    fvarOpt: Fvar?,
    fn new(fvarOpt: Fvar?): AxisCollection;
    fn empty(): AxisCollection;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): Axis?;
    fn getByTag(tag: Tag): Axis?;
    fn indexByTag(tag: Tag): usize?;
    fn iter(): AxisIter;
}

export class NamedInstance {
    index: usize,
    subfamilyNameId: NameId,
    postScriptNameId: NameId?,
    record: InstanceRecord,
    fvar: Fvar,
    avarOpt: Avar?,
    fn axisCount(): usize;
    fn userCoord(axisIdx: usize): f32?;
    fn userCoordFixed(axisIdx: usize): Fixed?;
    fn location(): Location;
    fn writeLocation(out: &mut []F2Dot14): usize;
}

export class NamedInstanceIter {
    fvarOpt: Fvar?,
    avarOpt: Avar?,
    cursor: usize,
    total: usize,
    fn next(_: auto): NamedInstance?;
}

export class NamedInstanceCollection {
    fvarOpt: Fvar?,
    avarOpt: Avar?,
    fn new(fvarOpt: Fvar?, avarOpt: Avar?): NamedInstanceCollection;
    fn empty(): NamedInstanceCollection;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): NamedInstance?;
    fn iter(): NamedInstanceIter;
}

export class VariationSpace {
    fvarOpt: Fvar?,
    avarOpt: Avar?,
    fn new(fvarOpt: Fvar?, avarOpt: Avar?): VariationSpace;
    fn empty(): VariationSpace;
    fn isVariable(): bool;
    fn axisCount(): usize;
    fn hasAvar(): bool;
    fn isAvar2(): bool;
    fn axes(): AxisCollection;
    fn namedInstances(): NamedInstanceCollection;
    fn defaultLocation(): Location;
    fn location(settings: &[]Setting): Location;
    fn locationInto(settings: &[]Setting, out: &mut []F2Dot14): usize;
    fn locationFromCoords(userCoords: &[]UserCoordinate): Location;
    fn locationFromAxisValues(values: &[]f32): Location;
    fn normalizeAxis(axisIndex: usize, userValue: f32): F2Dot14;
}

export error ModelError { TableNotFound, OutOfBounds, InvalidFormat, InvalidCollectionIndex, InvalidOffset, InvalidVersion, InvalidMagic, InvalidGlyphId, InvalidAxisIndex, UnsupportedFormat, UnsupportedEncoding, MissingRequiredTable, InvalidMetrics, InvalidVariationData, MalformedData, BufferTooSmall, AllocationFailed }

export enum ModelErrorKind {
    TableNotFound,
    OutOfBounds,
    InvalidFormat,
    InvalidCollectionIndex,
    InvalidOffset,
    InvalidVersion,
    InvalidMagic,
    InvalidGlyphId,
    InvalidAxisIndex,
    UnsupportedFormat,
    UnsupportedEncoding,
    MissingRequiredTable,
    InvalidMetrics,
    InvalidVariationData,
    MalformedData,
    BufferTooSmall,
    AllocationFailed
}

export fn mapReadError(errVal: ReadError): ModelError;
export class ModelErrorDetail {
    kind: ModelErrorKind,
    tableTag: Tag?,
    offset: usize,
    message: &[]u8,
    fn new(kindVal: ModelErrorKind, tagOpt: Tag?, offsetVal: usize, msg: &[]u8): ModelErrorDetail;
    fn tableMissing(tagVal: Tag): ModelErrorDetail;
    fn outOfBounds(tagOpt: Tag?, offsetVal: usize): ModelErrorDetail;
    fn invalidCollectionIndex(idx: u32): ModelErrorDetail;
    fn toModelError(): ModelError;
    fn isRecoverable(): bool;
    fn summary(): &[]u8;
}

export enum FontFormat {
    TrueType,
    OpenTypeCff,
    OpenTypeCff2,
    TrueTypeCollection,
    Type1,
    Unknown
}

export fn detectFontFormat(bytes: &[]u8): FontFormat;
export fn fontFormatName(fmtVal: FontFormat): &[]u8;
export fn fontFormatExtension(fmtVal: FontFormat): &[]u8;
export fn isSfntFormat(fmtVal: FontFormat): bool;
export fn isCollectionFormat(fmtVal: FontFormat): bool;
export class TableDirectoryEntry {
    tag: Tag,
    checksum: u32,
    offset: u32,
    length: u32,
    fn endOffset(): usize;
    fn sliceFrom(bytes: &[]u8): !&[]u8;
    fn eql(other: TableDirectoryEntry): bool;
}

export class FontBlob {
    dataBytes: &[]u8,
    ownedBuf: ([]u8)?,
    allocatorOpt: std.mem.Allocator?,
    detectedFormat: FontFormat,
    collectionCount: u32,
    fn fromBorrowed(bytes: &[]u8): FontBlob;
    fn fromOwned(alloc: std.mem.Allocator, buf: []u8): FontBlob;
    fn cloneFromSlice(alloc: std.mem.Allocator, bytes: &[]u8): !FontBlob;
    fn deinit(_: auto);
    fn asBytes(): &[]u8;
    fn asFontData(): FontData;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isOwned(): bool;
    fn format(): FontFormat;
    fn isCollection(): bool;
    fn fontCount(): u32;
    fn sfntOffset(fontIndex: u32): !usize;
    fn faceFormat(fontIndex: u32): FontFormat;
    fn numTables(fontIndex: u32): !u16;
    fn tableRecord(fontIndex: u32, recordIndex: usize): !TableDirectoryEntry;
    fn findTable(fontIndex: u32, tagVal: Tag): TableDirectoryEntry?;
    fn hasTable(fontIndex: u32, tagVal: Tag): bool;
    fn tableData(fontIndex: u32, tagVal: Tag): !FontData;
    fn tableDataOpt(fontIndex: u32, tagVal: Tag): FontData?;
    fn head(fontIndex: u32): !Head;
    fn maxp(fontIndex: u32): !Maxp;
    fn hhea(fontIndex: u32): !Hhea;
    fn hmtx(fontIndex: u32): !Hmtx;
    fn vhea(fontIndex: u32): !Vhea;
    fn vmtx(fontIndex: u32): !Vmtx;
    fn os2(fontIndex: u32): !Os2;
    fn post(fontIndex: u32): !Post;
    fn name(fontIndex: u32): !Name;
    fn cmap(fontIndex: u32): !Cmap;
    fn fvar(fontIndex: u32): !Fvar;
    fn avar(fontIndex: u32): !Avar;
    fn hvar(fontIndex: u32): !Hvar;
    fn vvar(fontIndex: u32): !Vvar;
    fn mvar(fontIndex: u32): !Mvar;
    fn loca(fontIndex: u32): !Loca;
    fn glyf(fontIndex: u32): !Glyf;
    fn cff(fontIndex: u32): !Cff;
    fn attributes(fontIndex: u32): FontAttributes;
    fn charmap(fontIndex: u32): Charmap;
    fn metrics(fontIndex: u32, sizeVal: Size, locRef: LocationRef): !Metrics;
    fn glyphMetrics(fontIndex: u32, sizeVal: Size, locRef: LocationRef): !GlyphMetrics;
    fn localizedStrings(fontIndex: u32, targetId: NameId): LocalizedStrings;
    fn variationSpace(fontIndex: u32): VariationSpace;
    fn glyphNames(fontIndex: u32): GlyphNames;
    fn styleMetrics(fontIndex: u32, locRef: LocationRef): !StyleMetrics;
    fn scaledMetrics(fontIndex: u32, sizeVal: Size, locRef: LocationRef): !ScaledMetrics;
}

export enum GlyphNameSource {
    Post,
    Cff,
    Fallback
}

export class GlyphNameBuf {
    bytes: [32]u8,
    length: usize,
    fn new(): GlyphNameBuf;
    fn asSlice(): &[]u8;
}

export class GlyphNameEntry {
    gid: GlyphId,
    explicitName: (&[]u8)?,
    source: GlyphNameSource,
}

export class GlyphNamesIter {
    resolver: GlyphNames,
    current: u32,
    fn next(_: auto): GlyphNameEntry?;
}

export class GlyphNames {
    postOpt: Post?,
    cffOpt: Cff?,
    cffCharsetOpt: Charset?,
    glyphCount: u32,
    sourceKind: GlyphNameSource,
    fn fromTables(postArg: Post?, cffArg: Cff?, totalGlyphs: u32): GlyphNames;
    fn fromPost(postArg: Post, totalGlyphs: u32): GlyphNames;
    fn fromCff(cffArg: Cff, totalGlyphs: u32): GlyphNames;
    fn fallbackOnly(totalGlyphs: u32): GlyphNames;
    fn source(): GlyphNameSource;
    fn hasExplicitNames(): bool;
    fn numGlyphs(): u32;
    fn get(gid: GlyphId): (&[]u8)?;
    fn formatFallbackGid(gid: GlyphId, scratch: &mut GlyphNameBuf): &[]u8;
    fn getOrFallback(gid: GlyphId, scratch: &mut GlyphNameBuf): &[]u8;
    fn getAlloc(alloc: std.mem.Allocator, gid: GlyphId): ![]u8;
    fn glyphIdByName(targetName: &[]u8): GlyphId?;
    fn iter(): GlyphNamesIter;
}

export class ScriptMetrics {
    xSize: f32,
    ySize: f32,
    xOffset: f32,
    yOffset: f32,
    fn new(xSizeVal: f32, ySizeVal: f32, xOffsetVal: f32, yOffsetVal: f32): ScriptMetrics;
    fn scale(factor: f32): ScriptMetrics;
    fn eql(other: ScriptMetrics): bool;
}

export class CaretMetrics {
    slopeRise: f32,
    slopeRun: f32,
    offset: f32,
    fn new(riseVal: f32, runVal: f32, offsetVal: f32): CaretMetrics;
    fn upright(): CaretMetrics;
    fn isUpright(): bool;
    fn angleRadians(): f32;
    fn angleDegrees(): f32;
    fn scale(factor: f32): CaretMetrics;
    fn eql(other: CaretMetrics): bool;
}

export class StyleMetrics {
    unitsPerEm: u16,
    italicAngle: f32,
    horizontalCaret: CaretMetrics,
    verticalCaret: CaretMetrics?,
    underline: DecorationMetrics?,
    strikeout: DecorationMetrics?,
    subscript: ScriptMetrics?,
    superscript: ScriptMetrics?,
    isItalic: bool,
    isOblique: bool,
    isBold: bool,
    isMonospace: bool,
    useTypoMetrics: bool,
    fn compute(headTbl: Head, hheaOpt: Hhea?, vheaOpt: Vhea?, os2Opt: Os2?, postOpt: Post?, mvarOpt: Mvar?, locRef: LocationRef): StyleMetrics;
    fn scale(factor: f32): StyleMetrics;
    fn scaleToSize(sizeVal: Size): StyleMetrics;
}

export class ScaledGlyphMetric {
    gid: GlyphId,
    advanceWidth: f32,
    leftSideBearing: f32,
    advanceHeight: f32?,
    topSideBearing: f32?,
    bounds: BoundingBoxF32?,
}

export class ScaledMetrics {
    size: Size,
    unitsPerEm: u16,
    scaleFactor: f32,
    global: Metrics,
    glyphs: GlyphMetrics,
    style: StyleMetrics,
    fn compute(headTbl: Head, maxpTbl: Maxp, hheaOpt: Hhea?, hmtxOpt: Hmtx?, vheaOpt: Vhea?, vmtxOpt: Vmtx?, os2Opt: Os2?, postOpt: Post?, hvarOpt: Hvar?, vvarOpt: Vvar?, mvarOpt: Mvar?, locaOpt: Loca?, glyfOpt: Glyf?, sizeVal: Size, locRef: LocationRef): ScaledMetrics;
    fn scaleValue(designUnits: f32): f32;
    fn scaleI16(designUnits: i16): f32;
    fn scaleU16(designUnits: u16): f32;
    fn unscaleValue(scaledVal: f32): f32;
    fn advanceWidth(gid: GlyphId): f32?;
    fn leftSideBearing(gid: GlyphId): f32?;
    fn advanceHeight(gid: GlyphId): f32?;
    fn topSideBearing(gid: GlyphId): f32?;
    fn glyphBounds(gid: GlyphId): BoundingBoxF32?;
    fn glyphMetric(gid: GlyphId): ScaledGlyphMetric?;
    fn measureRunWidth(gids: &[]GlyphId): f32;
    fn measureRunHeight(gids: &[]GlyphId): f32;
    fn lineHeight(): f32;
    fn ascent(): f32;
    fn descent(): f32;
    fn leading(): f32;
    fn capHeight(): f32?;
    fn xHeight(): f32?;
    fn underline(): DecorationMetrics?;
    fn strikeout(): DecorationMetrics?;
}

export error DrawError { GlyphNotFound, ReadFailed, InvalidOutline, CompositeDepthExceeded, InvalidSubfont, CharStringEvalFailed, UnsupportedFormat, OutOfMemory, InvalidSize, VariationError }

export enum HintingMode {
    None,
    Full,
    Light,
    Mono
}

export class DrawSize {
    ppem: f32,
    isUnscaled: bool,
    fn unscaled(): DrawSize;
    fn new(ppemArg: f32): DrawSize;
    fn scaleFactor(unitsPerEm: u16): f32;
    fn validate(): !void;
    fn eql(other: DrawSize): bool;
}

export class DrawSettings {
    size: DrawSize,
    coords: &[]F2Dot14,
    hinting: HintingMode,
    memoryLimit: usize,
    isHarfBuzzCompatible: bool,
    fn unscaled(): DrawSettings;
    fn scaled(ppemArg: f32): DrawSettings;
    fn withCoords(newCoords: &[]F2Dot14): DrawSettings;
    fn withHinting(mode: HintingMode): DrawSettings;
    fn withMemoryLimit(limitBytes: usize): DrawSettings;
}

export class AdjustedMetrics {
    hasDropouts: bool,
    lsb: f32?,
    advanceWidth: f32?,
    bounds: BoundingBoxF32?,
    fn empty(): AdjustedMetrics;
    fn fromBounds(bboxOpt: BoundingBoxF32?): AdjustedMetrics;
    fn eql(other: AdjustedMetrics): bool;
}

export enum PathElementKind {
    MoveTo,
    LineTo,
    QuadTo,
    CurveTo,
    Close
}

export class PathElement {
    kind: PathElementKind,
    x0: f32,
    y0: f32,
    x1: f32,
    y1: f32,
    x2: f32,
    y2: f32,
    fn moveTo(x: f32, y: f32): PathElement;
    fn lineTo(x: f32, y: f32): PathElement;
    fn quadTo(cx: f32, cy: f32, x: f32, y: f32): PathElement;
    fn curveTo(cx0: f32, cy0: f32, cx1: f32, cy1: f32, x: f32, y: f32): PathElement;
    fn close(): PathElement;
    fn transform(mat: MatrixF32): PathElement;
    fn scale(factor: f32): PathElement;
    fn translate(dx: f32, dy: f32): PathElement;
    fn eql(other: PathElement): bool;
}

export class OutlinePath {
    elements: std.ArrayListUnmanaged(PathElement),
    fn init(): OutlinePath;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn items(): &[]PathElement;
    fn get(index: usize): PathElement?;
    fn moveTo(_: auto, allocator: std.mem.Allocator, x: f32, y: f32): !void;
    fn lineTo(_: auto, allocator: std.mem.Allocator, x: f32, y: f32): !void;
    fn quadTo(_: auto, allocator: std.mem.Allocator, cx: f32, cy: f32, x: f32, y: f32): !void;
    fn curveTo(_: auto, allocator: std.mem.Allocator, cx0: f32, cy0: f32, cx1: f32, cy1: f32, x: f32, y: f32): !void;
    fn close(_: auto, allocator: std.mem.Allocator): !void;
    fn contourCount(): usize;
    fn transformInPlace(_: auto, mat: MatrixF32);
    fn scaleInPlace(_: auto, factor: f32);
    fn translateInPlace(_: auto, dx: f32, dy: f32);
    fn boundingBox(): BoundingBoxF32?;
    fn toSvgPath(allocator: std.mem.Allocator): ![]u8;
    fn appendFromCharStringSink(_: auto, allocator: std.mem.Allocator, sink: CharStringSink, mat: MatrixF32): !void;
}

export enum OutlineGlyphFormat {
    Glyf,
    Cff,
    Cff2,
    Type1,
    Varc
}

export class OutlineGlyph {
    outlineFormat: OutlineGlyphFormat,
    gid: GlyphId,
    unitsPerEm: u16,
    glyfTable: Glyf?,
    locaTable: Loca?,
    cffFont: CffFontRef?,
    type1Font: (&Type1Font)?,
    type1GlyphIndex: usize,
    fn format(): OutlineGlyphFormat;
    fn glyphId(): GlyphId;
    fn isEmpty(): bool;
    fn draw(allocator: std.mem.Allocator, settings: DrawSettings, outPath: &mut OutlinePath): !AdjustedMetrics;
    fn bounds(allocator: std.mem.Allocator, settings: DrawSettings): !BoundingBoxF32?;
}

export class OutlineGlyphCollection {
    outlineFormat: OutlineGlyphFormat,
    unitsPerEmVal: u16,
    glyphCount: u32,
    glyfTable: Glyf?,
    locaTable: Loca?,
    cffFont: CffFontRef?,
    type1Font: (&Type1Font)?,
    fn fromGlyfLoca(glyfT: Glyf, locaT: Loca, upem: u16, numGlyphs: u32): OutlineGlyphCollection;
    fn fromCff(cffT: Cff, topDictIndex: usize, upem: u16): !OutlineGlyphCollection;
    fn fromCff2(cff2T: Cff2, upem: u16): !OutlineGlyphCollection;
    fn fromType1(fontPtr: &Type1Font, upem: u16): OutlineGlyphCollection;
    fn format(): OutlineGlyphFormat;
    fn len(): usize;
    fn isEmpty(): bool;
    fn unitsPerEm(): u16;
    fn get(gid: GlyphId): OutlineGlyph?;
    fn drawGlyph(allocator: std.mem.Allocator, gid: GlyphId, settings: DrawSettings, outPath: &mut OutlinePath): !AdjustedMetrics;
}

export enum ColorGlyphFormat {
    ColrV0,
    ColrV1
}

export enum ColorBrushKind {
    Solid,
    LinearGradient,
    RadialGradient,
    SweepGradient
}

export class ColorStopModel {
    offset: f32,
    paletteIndex: u16,
    alpha: f32,
    color: ColorRecord,
    usesForeground: bool,
    fn resolve(stopOffset: f32, palEntryIdx: u16, alphaVal: f32, cpalOpt: Cpal?, paletteIdx: u16, foreground: ColorRecord): ColorStopModel;
    fn eql(other: ColorStopModel): bool;
}

export class ColorBrush {
    kind: ColorBrushKind,
    paletteIndex: u16,
    alpha: f32,
    color: ColorRecord,
    usesForeground: bool,
    p0: PointF32,
    p1: PointF32,
    p2: PointF32,
    r0: f32,
    r1: f32,
    startAngleDeg: f32,
    endAngleDeg: f32,
    extend: Extend,
    stopStart: usize,
    stopCount: usize,
    fn solid(palEntryIdx: u16, alphaVal: f32, resolvedColor: ColorRecord): ColorBrush;
    fn linearGradient(pt0: PointF32, pt1: PointF32, pt2: PointF32, ext: Extend, stopStartIdx: usize, stopCnt: usize): ColorBrush;
    fn radialGradient(c0: PointF32, rad0: f32, c1: PointF32, rad1: f32, ext: Extend, stopStartIdx: usize, stopCnt: usize): ColorBrush;
    fn sweepGradient(center: PointF32, startDeg: f32, endDeg: f32, ext: Extend, stopStartIdx: usize, stopCnt: usize): ColorBrush;
}

export enum PaintCommandKind {
    PushTransform,
    PopTransform,
    PushClipGlyph,
    PushClipBox,
    PopClip,
    Fill,
    PushLayer,
    PopLayer
}

export class PaintCommand {
    kind: PaintCommandKind,
    transform: MatrixF32,
    glyphId: GlyphId,
    clipBox: BoundingBoxF32,
    brush: ColorBrush,
    compositeMode: CompositeMode,
    fn blank(k: PaintCommandKind): PaintCommand;
    fn pushTransform(mat: MatrixF32): PaintCommand;
    fn popTransform(): PaintCommand;
    fn pushClipGlyph(gid: GlyphId): PaintCommand;
    fn pushClipBox(box: BoundingBoxF32): PaintCommand;
    fn popClip(): PaintCommand;
    fn fill(brushVal: ColorBrush): PaintCommand;
    fn pushLayer(mode: CompositeMode): PaintCommand;
    fn popLayer(): PaintCommand;
}

export class ColorPainterBuffer {
    commands: std.ArrayListUnmanaged(PaintCommand),
    stops: std.ArrayListUnmanaged(ColorStopModel),
    fn init(): ColorPainterBuffer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn commandCount(): usize;
    fn stopCount(): usize;
    fn commandSlice(): &[]PaintCommand;
    fn stopSlice(): &[]ColorStopModel;
    fn stopsForBrush(brush: ColorBrush): &[]ColorStopModel;
    fn pushTransform(_: auto, allocator: std.mem.Allocator, mat: MatrixF32): !void;
    fn popTransform(_: auto, allocator: std.mem.Allocator): !void;
    fn pushClipGlyph(_: auto, allocator: std.mem.Allocator, gid: GlyphId): !void;
    fn pushClipBox(_: auto, allocator: std.mem.Allocator, box: BoundingBoxF32): !void;
    fn popClip(_: auto, allocator: std.mem.Allocator): !void;
    fn fill(_: auto, allocator: std.mem.Allocator, brush: ColorBrush): !void;
    fn pushLayer(_: auto, allocator: std.mem.Allocator, mode: CompositeMode): !void;
    fn popLayer(_: auto, allocator: std.mem.Allocator): !void;
    fn appendStop(_: auto, allocator: std.mem.Allocator, stop: ColorStopModel): !void;
}

export class CycleDetector {
    activeOffsets: [64]usize,
    depth: usize,
    totalVisits: usize,
    maxDepth: usize,
    maxVisits: usize,
    fn init(): CycleDetector;
    fn withLimits(depthLimit: usize, visitLimit: usize): CycleDetector;
    fn contains(offsetKey: usize): bool;
    fn enter(_: auto, offsetKey: usize): !void;
    fn leave(_: auto);
    fn currentDepth(): usize;
    fn visits(): usize;
}

export class ColorGlyph {
    colorFormat: ColorGlyphFormat,
    gid: GlyphId,
    colr: Colr,
    cpal: Cpal?,
    unitsPerEmVal: u16,
    v0Record: BaseGlyphRecord?,
    fn format(): ColorGlyphFormat;
    fn glyphId(): GlyphId;
    fn boundingBox(coords: &[]F2Dot14, scale: f32): BoundingBoxF32?;
    fn paint(allocator: std.mem.Allocator, coords: &[]F2Dot14, paletteIndex: u16, foreground: ColorRecord, painter: &mut ColorPainterBuffer): !void;
    fn paintScaled(allocator: std.mem.Allocator, coords: &[]F2Dot14, ppem: f32, paletteIndex: u16, foreground: ColorRecord, painter: &mut ColorPainterBuffer): !void;
}

export class ColorGlyphCollection {
    colr: Colr,
    cpal: Cpal?,
    unitsPerEmVal: u16,
    fn new(colrT: Colr, cpalOpt: Cpal?, upem: u16): ColorGlyphCollection;
    fn get(gid: GlyphId): ColorGlyph?;
    fn getWithFormat(gid: GlyphId, fmt: ColorGlyphFormat): ColorGlyph?;
    fn contains(gid: GlyphId): bool;
    fn v0Count(): usize;
    fn v1Count(): usize;
    fn paletteCount(): u16;
}

export enum BitmapFormat {
    Png,
    Jpeg,
    Tiff,
    RawGray,
    RawBgra,
    Mask
}

export enum BitmapOrigin {
    TopLeft,
    BottomLeft
}

export enum BitmapSourceKind {
    Sbix,
    Cbdt,
    Ebdt
}

export class BitmapGlyph {
    gid: GlyphId,
    bitmapFormat: BitmapFormat,
    origin: BitmapOrigin,
    sourceKind: BitmapSourceKind,
    ppemX: f32,
    ppemY: f32,
    width: u32,
    height: u32,
    bearingX: f32,
    bearingY: f32,
    advance: f32,
    bitDepth: u8,
    innerBearingX: f32,
    innerBearingY: f32,
    data: &[]u8,
    fn fromSbixGlyph(gidArg: GlyphId, ppem: u16, sg: SbixGlyph): BitmapGlyph;
    fn fromBitmapData(gidArg: GlyphId, source: BitmapSourceKind, ppemXVal: u8, ppemYVal: u8, bitDepthVal: u8, bd: BitmapData): BitmapGlyph;
    fn format(): BitmapFormat;
    fn glyphId(): GlyphId;
    fn bytes(): &[]u8;
    fn isEmpty(): bool;
    fn isColor(): bool;
    fn isEncodedImage(): bool;
    fn hasPngHeader(): bool;
    fn hasJpegHeader(): bool;
}

export class BitmapStrike {
    sourceKind: BitmapSourceKind,
    strikeIndex: usize,
    ppemX: f32,
    ppemY: f32,
    bitDepth: u8,
    sbixStrike: SbixStrike?,
    cblc: Cblc?,
    cbdt: Cbdt?,
    eblc: Eblc?,
    ebdt: Ebdt?,
    fn ppem(): f32;
    fn source(): BitmapSourceKind;
    fn get(gid: GlyphId): !BitmapGlyph?;
}

export class BitmapStrikes {
    sourceKind: BitmapSourceKind,
    sbixTable: Sbix?,
    cblcTable: Cblc?,
    cbdtTable: Cbdt?,
    eblcTable: Eblc?,
    ebdtTable: Ebdt?,
    fn fromSbix(sbixT: Sbix): BitmapStrikes;
    fn fromCblcCbdt(cblcT: Cblc, cbdtT: Cbdt): BitmapStrikes;
    fn fromEblcEbdt(eblcT: Eblc, ebdtT: Ebdt): BitmapStrikes;
    fn format(): BitmapSourceKind;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): !BitmapStrike?;
    fn bestStrikeForPpem(targetPpem: f32): !BitmapStrike?;
    fn glyphForSize(gid: GlyphId, targetPpem: f32): !BitmapGlyph?;
}

