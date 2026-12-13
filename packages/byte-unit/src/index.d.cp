// Type definitions for CP

export fn pow10U128(exp: u8): u128?;
export class Decimal {
    mantissa: u128,
    scale: u8,
    fn init(mantissa: u128, scale: u8): Decimal?;
    fn fromU128(v: u128): Decimal;
    fn fromU64(v: u64): Decimal;
    fn fromU8(v: u8): Decimal;
    fn fromF64(v: f64): Decimal?;
    fn parseStr(s: &[]u8): Decimal?;
    fn isZero(): bool;
    fn normalize(): Decimal;
    fn trunc(): Decimal;
    fn fract(): Decimal;
    fn toU128Trunc(): u128;
    fn toU128Ceil(): u128?;
    fn toF64(): f64;
    fn round(): Decimal;
    fn roundDp(dp: u8): Decimal;
    fn ceil(): Decimal?;
    fn alignScale(other: Decimal): struct { a: u128, b: u128, scale: u8 }?;
    fn checkedAdd(other: Decimal): Decimal?;
    fn checkedSub(other: Decimal): Decimal?;
    fn checkedMul(other: Decimal): Decimal?;
    fn checkedMulU128(rhs: u128): Decimal?;
    fn checkedDivU128(rhs: u128, max_dp: u8): Decimal?;
    fn cmp(other: Decimal): std.math.Order;
    fn eql(other: Decimal): bool;
    fn formatBuf(buf: []u8): &[]u8;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export fn decodeUtf8CharAt(bytes: &[]u8, pos: usize): u21;
export fn trimAsciiWhitespace(s: &[]u8): &[]u8;
export fn ceilF64(v: f64): f64;
export fn ceilF32(v: f32): f32;
export fn roundFractionalPartF64(value: f64, precision: usize): f64;
export fn isZeroRemainderDecimal(a: u128, b: u128, precision: u8): Decimal?;
export fn formatF64Buf(buf: []u8, value: f64, precision: usize?): &[]u8;
export class FormatOptions {
    alternate: bool,
    precision: usize?,
    space_before_unit: bool,
    fn default(): FormatOptions;
    fn withPrecision(precision: usize): FormatOptions;
    fn alternateDefault(): FormatOptions;
    fn alternateWithPrecision(precision: usize): FormatOptions;
}

export class ExceededBoundsError {
    fn init(): ExceededBoundsError;
    fn message(): &[]u8;
    fn eql(other: ExceededBoundsError): bool;
}

export class UnitParseError {
    character: u21,
    expected_characters: &[]u8,
    also_expect_no_character: bool,
    fn init(character: u21, expected_characters: &[]u8, also_expect_no_character: bool): UnitParseError;
    fn eql(other: UnitParseError): bool;
    fn formatBuf(buf: []u8): &[]u8;
}

export enum UnitType {
    Both,
    Decimal,
    Binary
}

export enum Unit {
    Bit,
    B,
    Kbit,
    Kibit,
    KB,
    KiB,
    Mbit,
    Mibit,
    MB,
    MiB,
    Gbit,
    Gibit,
    GB,
    GiB,
    Tbit,
    Tibit,
    TB,
    TiB,
    Pbit,
    Pibit,
    PB,
    PiB,
    Ebit,
    Eibit,
    EB,
    EiB,
    Zbit,
    Zibit,
    ZB,
    ZiB,
    Ybit,
    Yibit,
    YB,
    YiB
}

export fn readXib(first_opt: u8?, rest: &[]u8, ignore_case: bool, prefer_byte: bool): UnitParseResult;
export class ExactUnit {
    value: u128,
    unit: Unit,
    fn eql(other: ExactUnit): bool;
}

export class RecoverableUnit {
    value: Decimal,
    unit: Unit,
    fn eql(other: RecoverableUnit): bool;
}

export class Byte {
    value: u128,
    fn fromU128(size: u128): Byte?;
    fn fromU128Unchecked(size: u128): Byte;
    fn fromU64(size: u64): Byte;
    fn fromU32(size: u32): Byte;
    fn fromU16(size: u16): Byte;
    fn fromU8(size: u8): Byte;
    fn fromUsize(size: usize): Byte;
    fn fromF64(size: f64): Byte?;
    fn fromF32(size: f32): Byte?;
    fn fromI128(size: i128): Byte?;
    fn fromI64(size: i64): Byte?;
    fn fromI32(size: i32): Byte?;
    fn fromIsize(size: isize): Byte?;
    fn fromU128WithUnit(size: u128, unit: Unit): Byte?;
    fn fromU64WithUnit(size: u64, unit: Unit): Byte?;
    fn fromF64WithUnit(size: f64, unit: Unit): Byte?;
    fn fromF32WithUnit(size: f32, unit: Unit): Byte?;
    fn fromI128WithUnit(size: i128, unit: Unit): Byte?;
    fn fromI64WithUnit(size: i64, unit: Unit): Byte?;
    fn fromDecimal(size: Decimal): Byte?;
    fn fromDecimalWithUnit(size: Decimal, unit: Unit): Byte?;
    fn tryFromU128(size: u128): ByteBoundsResult;
    fn tryFromF64(size: f64): ByteBoundsResult;
    fn parseStr(s: &[]u8, ignore_case: bool): ByteParseResult;
    fn fromStr(s: &[]u8): ByteParseResult;
    fn asU128(): u128;
    fn asU64(): u64;
    fn asU64Checked(): u64?;
    fn asI128(): i128;
    fn asI64Checked(): i64?;
    fn asF64(): f64;
    fn asDecimal(): Decimal;
    fn add(rhs: Byte): Byte?;
    fn subtract(rhs: Byte): Byte?;
    fn multiply(rhs: usize): Byte?;
    fn divide(rhs: usize): Byte?;
    fn rem(rhs: Byte): Byte?;
    fn div8(): Byte;
    fn saturatingAdd(rhs: Byte): Byte;
    fn saturatingSub(rhs: Byte): Byte;
    fn cmp(other: Byte): std.math.Order;
    fn eql(other: Byte): bool;
    fn min(other: Byte): Byte;
    fn max(other: Byte): Byte;
    fn getExactUnit(allow_in_bits: bool): ExactUnit;
    fn getRecoverableUnit(allow_in_bits: bool, precision: u8): RecoverableUnit;
    fn getAdjustedUnit(unit: Unit): AdjustedByte;
    fn getAppropriateUnit(unit_type: UnitType): AdjustedByte;
    fn formatBuf(buf: []u8): &[]u8;
    fn formatWithOptions(buf: []u8, opts: FormatOptions): &[]u8;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn toStringWithOptions(allocator: std.mem.Allocator, opts: FormatOptions): ![]u8;
    fn serializeJson(allocator: std.mem.Allocator, human_readable: bool): ![]u8;
    fn deserializeJson(allocator: std.mem.Allocator, json_bytes: &[]u8): !Byte;
}

export class AdjustedByte {
    value: f64,
    unit: Unit,
    fn init(value: f64, unit: Unit): AdjustedByte;
    fn getValue(): f64;
    fn getUnit(): Unit;
    fn getByte(): Byte;
    fn getAdjustedUnit(unit: Unit): AdjustedByte;
    fn getAppropriateUnit(unit_type: UnitType): AdjustedByte;
    fn parseStr(s: &[]u8, ignore_case: bool): AdjustedByteParseResult;
    fn cmp(other: AdjustedByte): std.math.Order;
    fn eql(other: AdjustedByte): bool;
    fn formatBuf(buf: []u8): &[]u8;
    fn formatPrecisionBuf(buf: []u8, precision: usize): &[]u8;
    fn formatWithOptions(buf: []u8, opts: FormatOptions): &[]u8;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn toStringPrecision(allocator: std.mem.Allocator, precision: usize): ![]u8;
    fn serializeJson(allocator: std.mem.Allocator): ![]u8;
    fn deserializeJson(allocator: std.mem.Allocator, json_bytes: &[]u8): !AdjustedByte;
}

export class Bit {
    value: u128,
    fn fromU128(size: u128): Bit?;
    fn fromU128Unchecked(size: u128): Bit;
    fn fromU64(size: u64): Bit;
    fn fromU32(size: u32): Bit;
    fn fromU16(size: u16): Bit;
    fn fromU8(size: u8): Bit;
    fn fromUsize(size: usize): Bit;
    fn fromF64(size: f64): Bit?;
    fn fromF32(size: f32): Bit?;
    fn fromI128(size: i128): Bit?;
    fn fromI64(size: i64): Bit?;
    fn fromI32(size: i32): Bit?;
    fn fromU128WithUnit(size: u128, unit: Unit): Bit?;
    fn fromU64WithUnit(size: u64, unit: Unit): Bit?;
    fn fromF64WithUnit(size: f64, unit: Unit): Bit?;
    fn fromF32WithUnit(size: f32, unit: Unit): Bit?;
    fn fromI128WithUnit(size: i128, unit: Unit): Bit?;
    fn fromI64WithUnit(size: i64, unit: Unit): Bit?;
    fn fromDecimal(size: Decimal): Bit?;
    fn fromDecimalWithUnit(size: Decimal, unit: Unit): Bit?;
    fn tryFromU128(size: u128): BitBoundsResult;
    fn parseStr(s: &[]u8): BitParseResult;
    fn fromStr(s: &[]u8): BitParseResult;
    fn asU128(): u128;
    fn asU64(): u64;
    fn asU64Checked(): u64?;
    fn asI128(): i128;
    fn asI64Checked(): i64?;
    fn asF64(): f64;
    fn asDecimal(): Decimal;
    fn add(rhs: Bit): Bit?;
    fn subtract(rhs: Bit): Bit?;
    fn multiply(rhs: usize): Bit?;
    fn divide(rhs: usize): Bit?;
    fn rem(rhs: Bit): Bit?;
    fn mul8(): Bit?;
    fn saturatingAdd(rhs: Bit): Bit;
    fn saturatingSub(rhs: Bit): Bit;
    fn cmp(other: Bit): std.math.Order;
    fn eql(other: Bit): bool;
    fn min(other: Bit): Bit;
    fn max(other: Bit): Bit;
    fn getExactUnit(allow_in_bytes: bool): ExactUnit;
    fn getRecoverableUnit(allow_in_bytes: bool, precision: u8): RecoverableUnit;
    fn getAdjustedUnit(unit: Unit): AdjustedBit;
    fn getAppropriateUnit(unit_type: UnitType): AdjustedBit;
    fn formatBuf(buf: []u8): &[]u8;
    fn formatWithOptions(buf: []u8, opts: FormatOptions): &[]u8;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn toStringWithOptions(allocator: std.mem.Allocator, opts: FormatOptions): ![]u8;
    fn serializeJson(allocator: std.mem.Allocator, human_readable: bool): ![]u8;
    fn deserializeJson(allocator: std.mem.Allocator, json_bytes: &[]u8): !Bit;
}

export class AdjustedBit {
    value: f64,
    unit: Unit,
    fn init(value: f64, unit: Unit): AdjustedBit;
    fn getValue(): f64;
    fn getUnit(): Unit;
    fn getBit(): Bit;
    fn getAdjustedUnit(unit: Unit): AdjustedBit;
    fn getAppropriateUnit(unit_type: UnitType): AdjustedBit;
    fn parseStr(s: &[]u8): AdjustedBitParseResult;
    fn cmp(other: AdjustedBit): std.math.Order;
    fn eql(other: AdjustedBit): bool;
    fn formatBuf(buf: []u8): &[]u8;
    fn formatPrecisionBuf(buf: []u8, precision: usize): &[]u8;
    fn formatWithOptions(buf: []u8, opts: FormatOptions): &[]u8;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn toStringPrecision(allocator: std.mem.Allocator, precision: usize): ![]u8;
    fn serializeJson(allocator: std.mem.Allocator): ![]u8;
    fn deserializeJson(allocator: std.mem.Allocator, json_bytes: &[]u8): !AdjustedBit;
}

export class Byte64 {
    value: u64,
    fn fromU64(size: u64): Byte64;
    fn fromU32(size: u32): Byte64;
    fn fromU16(size: u16): Byte64;
    fn fromU8(size: u8): Byte64;
    fn fromUsize(size: usize): Byte64;
    fn fromU128(size: u128): Byte64?;
    fn fromByte(b: Byte): Byte64?;
    fn fromI64(size: i64): Byte64?;
    fn fromI128(size: i128): Byte64?;
    fn fromF64(size: f64): Byte64?;
    fn fromF32(size: f32): Byte64?;
    fn fromU64WithUnit(size: u64, unit: Unit): Byte64?;
    fn fromU128WithUnit(size: u128, unit: Unit): Byte64?;
    fn fromF64WithUnit(size: f64, unit: Unit): Byte64?;
    fn fromF32WithUnit(size: f32, unit: Unit): Byte64?;
    fn fromI64WithUnit(size: i64, unit: Unit): Byte64?;
    fn fromDecimal(size: Decimal): Byte64?;
    fn fromDecimalWithUnit(size: Decimal, unit: Unit): Byte64?;
    fn tryFromU128(size: u128): Byte64BoundsResult;
    fn parseStr(s: &[]u8, ignore_case: bool): Byte64ParseResult;
    fn fromStr(s: &[]u8): Byte64ParseResult;
    fn asU64(): u64;
    fn asU128(): u128;
    fn asF64(): f64;
    fn asByte(): Byte;
    fn asDecimal(): Decimal;
    fn asI64Checked(): i64?;
    fn add(rhs: Byte64): Byte64?;
    fn subtract(rhs: Byte64): Byte64?;
    fn multiply(rhs: usize): Byte64?;
    fn divide(rhs: usize): Byte64?;
    fn rem(rhs: Byte64): Byte64?;
    fn div8(): Byte64;
    fn saturatingAdd(rhs: Byte64): Byte64;
    fn saturatingSub(rhs: Byte64): Byte64;
    fn cmp(other: Byte64): std.math.Order;
    fn eql(other: Byte64): bool;
    fn min(other: Byte64): Byte64;
    fn max(other: Byte64): Byte64;
    fn getExactUnit(allow_in_bits: bool): ExactUnit;
    fn getRecoverableUnit(allow_in_bits: bool, precision: u8): RecoverableUnit;
    fn getAdjustedUnit(unit: Unit): AdjustedByte64;
    fn getAppropriateUnit(unit_type: UnitType): AdjustedByte64;
    fn formatBuf(buf: []u8): &[]u8;
    fn formatWithOptions(buf: []u8, opts: FormatOptions): &[]u8;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn serializeJson(allocator: std.mem.Allocator, human_readable: bool): ![]u8;
    fn deserializeJson(allocator: std.mem.Allocator, json_bytes: &[]u8): !Byte64;
}

export class AdjustedByte64 {
    value: f64,
    unit: Unit,
    fn init(value: f64, unit: Unit): AdjustedByte64;
    fn getValue(): f64;
    fn getUnit(): Unit;
    fn getByte(): Byte64;
    fn getAdjustedUnit(unit: Unit): AdjustedByte64;
    fn getAppropriateUnit(unit_type: UnitType): AdjustedByte64;
    fn parseStr(s: &[]u8, ignore_case: bool): AdjustedByte64ParseResult;
    fn cmp(other: AdjustedByte64): std.math.Order;
    fn eql(other: AdjustedByte64): bool;
    fn formatBuf(buf: []u8): &[]u8;
    fn formatPrecisionBuf(buf: []u8, precision: usize): &[]u8;
    fn formatWithOptions(buf: []u8, opts: FormatOptions): &[]u8;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export class Bit64 {
    value: u64,
    fn fromU64(size: u64): Bit64;
    fn fromU32(size: u32): Bit64;
    fn fromU16(size: u16): Bit64;
    fn fromU8(size: u8): Bit64;
    fn fromUsize(size: usize): Bit64;
    fn fromU128(size: u128): Bit64?;
    fn fromBit(b: Bit): Bit64?;
    fn fromI64(size: i64): Bit64?;
    fn fromI128(size: i128): Bit64?;
    fn fromF64(size: f64): Bit64?;
    fn fromF32(size: f32): Bit64?;
    fn fromU64WithUnit(size: u64, unit: Unit): Bit64?;
    fn fromU128WithUnit(size: u128, unit: Unit): Bit64?;
    fn fromF64WithUnit(size: f64, unit: Unit): Bit64?;
    fn fromF32WithUnit(size: f32, unit: Unit): Bit64?;
    fn fromI64WithUnit(size: i64, unit: Unit): Bit64?;
    fn fromDecimal(size: Decimal): Bit64?;
    fn fromDecimalWithUnit(size: Decimal, unit: Unit): Bit64?;
    fn tryFromU128(size: u128): Bit64BoundsResult;
    fn parseStr(s: &[]u8): Bit64ParseResult;
    fn fromStr(s: &[]u8): Bit64ParseResult;
    fn asU64(): u64;
    fn asU128(): u128;
    fn asF64(): f64;
    fn asBit(): Bit;
    fn asDecimal(): Decimal;
    fn asI64Checked(): i64?;
    fn add(rhs: Bit64): Bit64?;
    fn subtract(rhs: Bit64): Bit64?;
    fn multiply(rhs: usize): Bit64?;
    fn divide(rhs: usize): Bit64?;
    fn rem(rhs: Bit64): Bit64?;
    fn saturatingAdd(rhs: Bit64): Bit64;
    fn saturatingSub(rhs: Bit64): Bit64;
    fn cmp(other: Bit64): std.math.Order;
    fn eql(other: Bit64): bool;
    fn min(other: Bit64): Bit64;
    fn max(other: Bit64): Bit64;
    fn getExactUnit(allow_in_bytes: bool): ExactUnit;
    fn getRecoverableUnit(allow_in_bytes: bool, precision: u8): RecoverableUnit;
    fn getAdjustedUnit(unit: Unit): AdjustedBit64;
    fn getAppropriateUnit(unit_type: UnitType): AdjustedBit64;
    fn formatBuf(buf: []u8): &[]u8;
    fn formatWithOptions(buf: []u8, opts: FormatOptions): &[]u8;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn serializeJson(allocator: std.mem.Allocator, human_readable: bool): ![]u8;
    fn deserializeJson(allocator: std.mem.Allocator, json_bytes: &[]u8): !Bit64;
}

export class AdjustedBit64 {
    value: f64,
    unit: Unit,
    fn init(value: f64, unit: Unit): AdjustedBit64;
    fn getValue(): f64;
    fn getUnit(): Unit;
    fn getBit(): Bit64;
    fn getAdjustedUnit(unit: Unit): AdjustedBit64;
    fn getAppropriateUnit(unit_type: UnitType): AdjustedBit64;
    fn parseStr(s: &[]u8): AdjustedBit64ParseResult;
    fn cmp(other: AdjustedBit64): std.math.Order;
    fn eql(other: AdjustedBit64): bool;
    fn formatBuf(buf: []u8): &[]u8;
    fn formatPrecisionBuf(buf: []u8, precision: usize): &[]u8;
    fn formatWithOptions(buf: []u8, opts: FormatOptions): &[]u8;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export enum Alignment {
    Left,
    Right,
    Center
}

export class DisplaySpec {
    alternate: bool,
    precision: usize?,
    width: usize?,
    alignment: Alignment,
    fill: u8,
    space_before_unit: bool,
    fn default(): DisplaySpec;
    fn alternateSpec(precision: usize?): DisplaySpec;
    fn compact(precision: usize?): DisplaySpec;
    fn toFormatOptions(): FormatOptions;
}

export fn padToBuf(out: []u8, content: &[]u8, spec: DisplaySpec): &[]u8;
export fn formatByte(buf: []u8, b: Byte, spec: DisplaySpec): &[]u8;
export fn formatAdjustedByte(buf: []u8, ab: AdjustedByte, spec: DisplaySpec): &[]u8;
export fn formatBit(buf: []u8, b: Bit, spec: DisplaySpec): &[]u8;
export fn formatAdjustedBit(buf: []u8, ab: AdjustedBit, spec: DisplaySpec): &[]u8;
export fn formatByte64(buf: []u8, b: Byte64, spec: DisplaySpec): &[]u8;
export fn formatAdjustedByte64(buf: []u8, ab: AdjustedByte64, spec: DisplaySpec): &[]u8;
export fn formatBit64(buf: []u8, b: Bit64, spec: DisplaySpec): &[]u8;
export fn formatAdjustedBit64(buf: []u8, ab: AdjustedBit64, spec: DisplaySpec): &[]u8;
export fn formatUnit(buf: []u8, u: Unit, spec: DisplaySpec): &[]u8;
export fn allocFormatByte(allocator: std.mem.Allocator, b: Byte, spec: DisplaySpec): ![]u8;
export fn allocFormatAdjustedByte(allocator: std.mem.Allocator, ab: AdjustedByte, spec: DisplaySpec): ![]u8;
export fn allocFormatBit(allocator: std.mem.Allocator, b: Bit, spec: DisplaySpec): ![]u8;
export fn allocFormatAdjustedBit(allocator: std.mem.Allocator, ab: AdjustedBit, spec: DisplaySpec): ![]u8;
export class JsonSchemaInfo {
    schema_name: &[]u8,
    description: &[]u8,
    accepts_integer: bool,
    accepts_string: bool,
    pattern: &[]u8,
    minimum: u64,
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export fn byteJsonSchema(): JsonSchemaInfo;
export fn adjustedByteJsonSchema(): JsonSchemaInfo;
export fn bitJsonSchema(): JsonSchemaInfo;
export fn adjustedBitJsonSchema(): JsonSchemaInfo;
export fn unitJsonSchema(): JsonSchemaInfo;
export fn unitFromParam(param: &[]u8): UnitParseResult;
export fn byteFromParam(param: &[]u8): ByteParseResult;
export fn byteFromFormField(field: &[]u8): ByteParseResult;
export fn adjustedByteFromParam(param: &[]u8): AdjustedByteParseResult;
export fn bitFromParam(param: &[]u8): BitParseResult;
export fn adjustedBitFromParam(param: &[]u8): AdjustedBitParseResult;
export fn byte64FromParam(param: &[]u8): Byte64ParseResult;
export fn bit64FromParam(param: &[]u8): Bit64ParseResult;
export fn encodeByteBinary(b: Byte): [16]u8;
export fn decodeByteBinary(bytes: [16]u8): Byte?;
export fn encodeBitBinary(b: Bit): [16]u8;
export fn decodeBitBinary(bytes: [16]u8): Bit?;
export fn encodeByte64Binary(b: Byte64): [8]u8;
export fn decodeByte64Binary(bytes: [8]u8): Byte64;
export fn encodeBit64Binary(b: Bit64): [8]u8;
export fn decodeBit64Binary(bytes: [8]u8): Bit64;
export fn deserializeByteFlexible(allocator: std.mem.Allocator, input: &[]u8): !Byte;
export fn deserializeBitFlexible(allocator: std.mem.Allocator, input: &[]u8): !Bit;
export fn byteToBit(b: Byte): Bit?;
export fn bitToByteCeil(b: Bit): Byte;
export fn bitToByteFloor(b: Bit): Byte;
export fn bitToByteExact(b: Bit): Byte?;
export fn byte64ToBit64(b: Byte64): Bit64?;
export fn bit64ToByte64Ceil(b: Bit64): Byte64;
export fn bit64ToByte64Floor(b: Bit64): Byte64;
export fn bit64ToByte64Exact(b: Bit64): Byte64?;
export fn adjustedByteToBit(ab: AdjustedByte): AdjustedBit;
export fn adjustedBitToByte(ab: AdjustedBit): AdjustedByte;
export fn unitPrefix(u: Unit): &[]u8;
export fn unitTier(u: Unit): u8;
export fn unitToDecimalCounterpart(u: Unit): Unit;
export fn unitToBinaryCounterpart(u: Unit): Unit;
export fn unitToByteCounterpart(u: Unit): Unit;
export fn unitToBitCounterpart(u: Unit): Unit;
export fn unitAsByte(u: Unit): Byte?;
export fn unitAsBit(u: Unit): Bit;
export fn convertUnitValue(value: f64, from_unit: Unit, to_unit: Unit): f64;
export fn unitRatio(a: Unit, b: Unit): f64;
export fn sumBytesChecked(items: &[]Byte): Byte?;
export fn sumBytesSaturating(items: &[]Byte): Byte;
export fn sumBitsChecked(items: &[]Bit): Bit?;
export fn sumBitsSaturating(items: &[]Bit): Bit;
export fn minBytes(items: &[]Byte): Byte?;
export fn maxBytes(items: &[]Byte): Byte?;
export fn averageBytes(items: &[]Byte): Byte?;
export fn transferDurationSeconds(size: Byte, bytes_per_sec: Byte): f64?;
export fn formatByteRateBuf(buf: []u8, bytes_per_sec: Byte, unit_type: UnitType, precision: usize?): &[]u8;
export fn formatBitRateBuf(buf: []u8, bits_per_sec: Bit, unit_type: UnitType, precision: usize?): &[]u8;
