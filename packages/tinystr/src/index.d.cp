// Type definitions for CP

export trait TinyStrDisplay {
    fn displayInto(out: []u8): usize;
}

export enum ParseErrorKind {
    TooLong,
    ContainsNull,
    NonAscii
}

export class ParseError {
    kind: ParseErrorKind,
    max: usize,
    len: usize,
    fn tooLong(max: usize, len: usize): ParseError;
    fn containsNull(): ParseError;
    fn nonAscii(): ParseError;
    fn fromCode(code: i64, max: usize, len: usize): ParseError;
    fn toCode(): i64;
    fn isTooLong(): bool;
    fn isContainsNull(): bool;
    fn isNonAscii(): bool;
    fn staticMessage(): string;
}

export enum UleError {
    InvalidLength,
    ParseFailed
}

export enum AsciiByte {
    B0 = 0,
    B1 = 1,
    B2 = 2,
    B3 = 3,
    B4 = 4,
    B5 = 5,
    B6 = 6,
    B7 = 7,
    B8 = 8,
    B9 = 9,
    B10 = 10,
    B11 = 11,
    B12 = 12,
    B13 = 13,
    B14 = 14,
    B15 = 15,
    B16 = 16,
    B17 = 17,
    B18 = 18,
    B19 = 19,
    B20 = 20,
    B21 = 21,
    B22 = 22,
    B23 = 23,
    B24 = 24,
    B25 = 25,
    B26 = 26,
    B27 = 27,
    B28 = 28,
    B29 = 29,
    B30 = 30,
    B31 = 31,
    B32 = 32,
    B33 = 33,
    B34 = 34,
    B35 = 35,
    B36 = 36,
    B37 = 37,
    B38 = 38,
    B39 = 39,
    B40 = 40,
    B41 = 41,
    B42 = 42,
    B43 = 43,
    B44 = 44,
    B45 = 45,
    B46 = 46,
    B47 = 47,
    B48 = 48,
    B49 = 49,
    B50 = 50,
    B51 = 51,
    B52 = 52,
    B53 = 53,
    B54 = 54,
    B55 = 55,
    B56 = 56,
    B57 = 57,
    B58 = 58,
    B59 = 59,
    B60 = 60,
    B61 = 61,
    B62 = 62,
    B63 = 63,
    B64 = 64,
    B65 = 65,
    B66 = 66,
    B67 = 67,
    B68 = 68,
    B69 = 69,
    B70 = 70,
    B71 = 71,
    B72 = 72,
    B73 = 73,
    B74 = 74,
    B75 = 75,
    B76 = 76,
    B77 = 77,
    B78 = 78,
    B79 = 79,
    B80 = 80,
    B81 = 81,
    B82 = 82,
    B83 = 83,
    B84 = 84,
    B85 = 85,
    B86 = 86,
    B87 = 87,
    B88 = 88,
    B89 = 89,
    B90 = 90,
    B91 = 91,
    B92 = 92,
    B93 = 93,
    B94 = 94,
    B95 = 95,
    B96 = 96,
    B97 = 97,
    B98 = 98,
    B99 = 99,
    B100 = 100,
    B101 = 101,
    B102 = 102,
    B103 = 103,
    B104 = 104,
    B105 = 105,
    B106 = 106,
    B107 = 107,
    B108 = 108,
    B109 = 109,
    B110 = 110,
    B111 = 111,
    B112 = 112,
    B113 = 113,
    B114 = 114,
    B115 = 115,
    B116 = 116,
    B117 = 117,
    B118 = 118,
    B119 = 119,
    B120 = 120,
    B121 = 121,
    B122 = 122,
    B123 = 123,
    B124 = 124,
    B125 = 125,
    B126 = 126,
    B127 = 127
}

export fn asciiByteFromU8(b: u8): AsciiByte?;
export fn asciiByteFromU8Unchecked(b: u8): AsciiByte;
export fn asciiByteToU8(b: AsciiByte): u8;
export fn asciiByteFromDecimalDigit(digit: u8): AsciiByte;
export fn isAsciiByteUpper(b: u8): bool;
export fn isAsciiByteLower(b: u8): bool;
export fn isAsciiByteAlphabetic(b: u8): bool;
export fn isAsciiByteDigit(b: u8): bool;
export fn isAsciiByteAlphanumeric(b: u8): bool;
export fn u8ToAsciiUppercase(b: u8): u8;
export fn u8ToAsciiLowercase(b: u8): u8;
export fn asciiByteToUppercase(b: AsciiByte): AsciiByte;
export fn asciiByteToLowercase(b: AsciiByte): AsciiByte;
export fn toAsciiByteArray4(bytes: [4]u8): [4]AsciiByte;
export fn fromAsciiByteArray4(bytes: [4]AsciiByte): [4]u8;
export fn toAsciiByteArray8(bytes: [8]u8): [8]AsciiByte;
export fn fromAsciiByteArray8(bytes: [8]AsciiByte): [8]u8;
export fn toAsciiByteArray16(bytes: [16]u8): [16]AsciiByte;
export fn fromAsciiByteArray16(bytes: [16]AsciiByte): [16]u8;
export fn isLittleEndian(): bool;
export class Aligned4 {
    word: u32,
    fn fromWord(w: u32): Aligned4;
    fn fromBytes(src: &[]u8): Aligned4;
    fn fromAsciiBytes(src: &[]AsciiByte): Aligned4;
    fn toBytes(): [4]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isAsciiAlphabetic(): bool;
    fn isAsciiAlphanumeric(): bool;
    fn isAsciiNumeric(): bool;
    fn isAsciiLowercase(): bool;
    fn isAsciiTitlecase(): bool;
    fn isAsciiUppercase(): bool;
    fn isAsciiAlphabeticLowercase(): bool;
    fn isAsciiAlphabeticTitlecase(): bool;
    fn isAsciiAlphabeticUppercase(): bool;
    fn toAsciiLowercaseBytes(): [4]u8;
    fn toAsciiLowercase(): [4]AsciiByte;
    fn toAsciiTitlecaseBytes(): [4]u8;
    fn toAsciiTitlecase(): [4]AsciiByte;
    fn toAsciiUppercaseBytes(): [4]u8;
    fn toAsciiUppercase(): [4]AsciiByte;
}

export class Aligned8 {
    word: u64,
    fn fromWord(w: u64): Aligned8;
    fn fromBytes(src: &[]u8): Aligned8;
    fn fromAsciiBytes(src: &[]AsciiByte): Aligned8;
    fn toBytes(): [8]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isAsciiAlphabetic(): bool;
    fn isAsciiAlphanumeric(): bool;
    fn isAsciiNumeric(): bool;
    fn isAsciiLowercase(): bool;
    fn isAsciiTitlecase(): bool;
    fn isAsciiUppercase(): bool;
    fn isAsciiAlphabeticLowercase(): bool;
    fn isAsciiAlphabeticTitlecase(): bool;
    fn isAsciiAlphabeticUppercase(): bool;
    fn toAsciiLowercaseBytes(): [8]u8;
    fn toAsciiLowercase(): [8]AsciiByte;
    fn toAsciiTitlecaseBytes(): [8]u8;
    fn toAsciiTitlecase(): [8]AsciiByte;
    fn toAsciiUppercaseBytes(): [8]u8;
    fn toAsciiUppercase(): [8]AsciiByte;
}

export class Aligned16 {
    bytes: [16]u8,
    fn fromBytes(b: [16]u8): Aligned16;
    fn isAllValidNonNullAscii(): bool;
    fn toAsciiLowercaseBytes(): [16]u8;
    fn toAsciiUppercaseBytes(): [16]u8;
}

export trait TinyStrOps {
    fn capacity(): usize;
    fn byteLen(): usize;
    fn isZeroLen(): bool;
    fn nicheByte(): u8;
}

export trait BakeSize {
    fn borrowsSize(): usize;
}

export trait AsUle {
    fn isValidUle(): bool;
}

export enum AsciiCheckKind {
    Alphabetic,
    Alphanumeric,
    Numeric,
    Lowercase,
    Titlecase,
    Uppercase,
    AlphabeticLowercase,
    AlphabeticTitlecase,
    AlphabeticUppercase
}

export enum AsciiCaseMode {
    Lowercase,
    Titlecase,
    Uppercase
}

export fn checkIsAsciiBytes(buf: &[]u8, kind: AsciiCheckKind): bool;
export fn transformAsciiCaseInPlace(buf: []u8, mode: AsciiCaseMode);
export fn tsValidateBytes(src: &[]u8, max_len: usize): i64;
export fn tsValidateUtf16(src: &[]u16, max_len: usize, allow_trailing_null: bool): i64;
export fn tsValidatePacked(buf: &[]u8): i64;
export fn tsSliceLen(buf: &[]u8): usize;
export fn tsCopyOut(src: &[]u8, n: usize, out: []u8): usize;
export fn tsSliceCmp(a: &[]u8, b: &[]u8): i32;
export fn TinyAsciiStr(comptime N: usize): type;
export class TinyAsciiStr4 {
    bytes: [4]u8,
    fn empty(): TinyAsciiStr4;
    fn fromBytes(src: &[]u8): TinyAsciiStr4Result;
    fn fromStr(s: string): TinyAsciiStr4Result;
    fn tryFromUtf8(src: &[]u8): TinyAsciiStr4Result;
    fn tryFromUtf16(src: &[]u16): TinyAsciiStr4Result;
    fn tryFromRaw(raw: [4]u8): TinyAsciiStr4Result;
    fn fromUtf8Lossy(src: &[]u8, replacement: u8): TinyAsciiStr4;
    fn fromUtf16Lossy(src: &[]u16, replacement: u8): TinyAsciiStr4;
    fn newUnsignedDecimal(number: u32): TinyAsciiStr4Result;
    fn fromUtf8Unchecked(raw: [4]u8): TinyAsciiStr4;
    fn fromPackedU32(v: u32): TinyAsciiStr4Result;
    fn toPackedU32(): u32;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asBytes(out: []u8): usize;
    fn allBytes(): [4]u8;
    fn byteAt(idx: usize): u8;
    fn resizeTo8(): TinyAsciiStr8;
    fn resizeTo16(): TinyAsciiStr16;
    fn concatTo8(other: TinyAsciiStr4): TinyAsciiStr8;
    fn eq(other: TinyAsciiStr4): bool;
    fn cmp(other: TinyAsciiStr4): i32;
    fn eqIgnoreAsciiCase(other: TinyAsciiStr4): bool;
    fn toAsciiLowercase(): TinyAsciiStr4;
    fn toAsciiUppercase(): TinyAsciiStr4;
    fn toAsciiTitlecase(): TinyAsciiStr4;
    fn isAsciiAlphabetic(): bool;
    fn isAsciiAlphanumeric(): bool;
    fn isAsciiNumeric(): bool;
    fn isAsciiLowercase(): bool;
    fn isAsciiUppercase(): bool;
    fn isAsciiLowercaseRelaxed(): bool;
    fn isAsciiTitlecase(): bool;
    fn isAsciiUppercaseRelaxed(): bool;
    fn isAsciiAlphabeticLowercase(): bool;
    fn isAsciiAlphabeticTitlecase(): bool;
    fn isAsciiAlphabeticUppercase(): bool;
}

export class TinyAsciiStr4Result {
    ok: bool,
    value: TinyAsciiStr4,
    err: i64,
}

export class TinyAsciiStr8 {
    bytes: [8]u8,
    fn empty(): TinyAsciiStr8;
    fn fromBytes(src: &[]u8): TinyAsciiStr8Result;
    fn fromStr(s: string): TinyAsciiStr8Result;
    fn tryFromUtf8(src: &[]u8): TinyAsciiStr8Result;
    fn tryFromUtf16(src: &[]u16): TinyAsciiStr8Result;
    fn tryFromRaw(raw: [8]u8): TinyAsciiStr8Result;
    fn fromUtf8Lossy(src: &[]u8, replacement: u8): TinyAsciiStr8;
    fn fromUtf16Lossy(src: &[]u16, replacement: u8): TinyAsciiStr8;
    fn newUnsignedDecimal(number: u32): TinyAsciiStr8Result;
    fn fromUtf8Unchecked(raw: [8]u8): TinyAsciiStr8;
    fn fromPackedU64(v: u64): TinyAsciiStr8Result;
    fn toPackedU64(): u64;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asBytes(out: []u8): usize;
    fn allBytes(): [8]u8;
    fn byteAt(idx: usize): u8;
    fn resizeTo4(): TinyAsciiStr4;
    fn resizeTo16(): TinyAsciiStr16;
    fn concatTo16(other: TinyAsciiStr8): TinyAsciiStr16;
    fn eq(other: TinyAsciiStr8): bool;
    fn cmp(other: TinyAsciiStr8): i32;
    fn eqIgnoreAsciiCase(other: TinyAsciiStr8): bool;
    fn toAsciiLowercase(): TinyAsciiStr8;
    fn toAsciiUppercase(): TinyAsciiStr8;
    fn toAsciiTitlecase(): TinyAsciiStr8;
    fn isAsciiAlphabetic(): bool;
    fn isAsciiAlphanumeric(): bool;
    fn isAsciiNumeric(): bool;
    fn isAsciiLowercase(): bool;
    fn isAsciiUppercase(): bool;
    fn isAsciiLowercaseRelaxed(): bool;
    fn isAsciiTitlecase(): bool;
    fn isAsciiUppercaseRelaxed(): bool;
    fn isAsciiAlphabeticLowercase(): bool;
    fn isAsciiAlphabeticTitlecase(): bool;
    fn isAsciiAlphabeticUppercase(): bool;
}

export class TinyAsciiStr8Result {
    ok: bool,
    value: TinyAsciiStr8,
    err: i64,
}

export class TinyAsciiStr16 {
    bytes: [16]u8,
    fn empty(): TinyAsciiStr16;
    fn fromBytes(src: &[]u8): TinyAsciiStr16Result;
    fn fromStr(s: string): TinyAsciiStr16Result;
    fn tryFromUtf8(src: &[]u8): TinyAsciiStr16Result;
    fn tryFromUtf16(src: &[]u16): TinyAsciiStr16Result;
    fn tryFromRaw(raw: [16]u8): TinyAsciiStr16Result;
    fn fromUtf8Lossy(src: &[]u8, replacement: u8): TinyAsciiStr16;
    fn fromUtf16Lossy(src: &[]u16, replacement: u8): TinyAsciiStr16;
    fn newUnsignedDecimal(number: u32): TinyAsciiStr16Result;
    fn fromUtf8Unchecked(raw: [16]u8): TinyAsciiStr16;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asBytes(out: []u8): usize;
    fn allBytes(): [16]u8;
    fn byteAt(idx: usize): u8;
    fn resizeTo4(): TinyAsciiStr4;
    fn resizeTo8(): TinyAsciiStr8;
    fn eq(other: TinyAsciiStr16): bool;
    fn cmp(other: TinyAsciiStr16): i32;
    fn eqIgnoreAsciiCase(other: TinyAsciiStr16): bool;
    fn toAsciiLowercase(): TinyAsciiStr16;
    fn toAsciiUppercase(): TinyAsciiStr16;
    fn toAsciiTitlecase(): TinyAsciiStr16;
    fn isAsciiAlphabetic(): bool;
    fn isAsciiAlphanumeric(): bool;
    fn isAsciiNumeric(): bool;
    fn isAsciiLowercase(): bool;
    fn isAsciiUppercase(): bool;
    fn isAsciiLowercaseRelaxed(): bool;
    fn isAsciiTitlecase(): bool;
    fn isAsciiUppercaseRelaxed(): bool;
    fn isAsciiAlphabeticLowercase(): bool;
    fn isAsciiAlphabeticTitlecase(): bool;
    fn isAsciiAlphabeticUppercase(): bool;
}

export class TinyAsciiStr16Result {
    ok: bool,
    value: TinyAsciiStr16,
    err: i64,
}

export fn tinystr4(comptime s: string): TinyAsciiStr4;
export fn tinystr8(comptime s: string): TinyAsciiStr8;
export fn tinystr16(comptime s: string): TinyAsciiStr16;
export fn tinystr(comptime N: usize, comptime s: string): TinyAsciiStr(N);
export fn UnvalidatedTinyAsciiStr(comptime N: usize): type;
export class UnvalidatedTinyAsciiStr4 {
    bytes: [4]u8,
    fn tryIntoTinystr(): TinyAsciiStr4Result;
    fn tryFromUtf8(src: &[]u8): UnvalidatedTinyAsciiStr4?;
    fn fromUtf8Unchecked(raw: [4]u8): UnvalidatedTinyAsciiStr4;
    fn fromTinystr(s: TinyAsciiStr4): UnvalidatedTinyAsciiStr4;
    fn allBytes(): [4]u8;
    fn eq(other: UnvalidatedTinyAsciiStr4): bool;
    fn cmp(other: UnvalidatedTinyAsciiStr4): i32;
}

export class UnvalidatedTinyAsciiStr8 {
    bytes: [8]u8,
    fn tryIntoTinystr(): TinyAsciiStr8Result;
    fn tryFromUtf8(src: &[]u8): UnvalidatedTinyAsciiStr8?;
    fn fromUtf8Unchecked(raw: [8]u8): UnvalidatedTinyAsciiStr8;
    fn fromTinystr(s: TinyAsciiStr8): UnvalidatedTinyAsciiStr8;
    fn allBytes(): [8]u8;
    fn eq(other: UnvalidatedTinyAsciiStr8): bool;
    fn cmp(other: UnvalidatedTinyAsciiStr8): i32;
}

export class UnvalidatedTinyAsciiStr16 {
    bytes: [16]u8,
    fn tryIntoTinystr(): TinyAsciiStr16Result;
    fn tryFromUtf8(src: &[]u8): UnvalidatedTinyAsciiStr16?;
    fn fromUtf8Unchecked(raw: [16]u8): UnvalidatedTinyAsciiStr16;
    fn fromTinystr(s: TinyAsciiStr16): UnvalidatedTinyAsciiStr16;
    fn allBytes(): [16]u8;
    fn eq(other: UnvalidatedTinyAsciiStr16): bool;
    fn cmp(other: UnvalidatedTinyAsciiStr16): i32;
}

export fn toUnvalidated4(s: TinyAsciiStr4): UnvalidatedTinyAsciiStr4;
export fn toUnvalidated8(s: TinyAsciiStr8): UnvalidatedTinyAsciiStr8;
export fn toUnvalidated16(s: TinyAsciiStr16): UnvalidatedTinyAsciiStr16;
