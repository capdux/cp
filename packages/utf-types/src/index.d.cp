// Type definitions for CP

export fn utf16ErrorMessage(): &[]u8;
export class TypedSurrogatePair {
    high: HighSurrogate,
    low: LowSurrogate,
}

export class Bmp {
    code_unit: u16,
    fn is(code_unit: u16): bool;
    fn newUnchecked(code_unit: u16): Bmp;
    fn tryNew(code_unit: u16): Bmp ! Utf16CodeUnitError;
    fn toU16(): u16;
    fn toChar(): u21;
    fn toU32(): u32;
    fn toArray(): [1]u16;
    fn asSlice(): &[]u16;
    fn eql(other: Bmp): bool;
    fn order(other: Bmp): std.math.Order;
}

export class Surrogate {
    code_unit: u16,
    fn min(): Surrogate;
    fn max(): Surrogate;
    fn is(code_unit: u16): bool;
    fn newUnchecked(code_unit: u16): Surrogate;
    fn tryNew(code_unit: u16): Surrogate ! Utf16CodeUnitError;
    fn toU16(): u16;
    fn eql(other: Surrogate): bool;
    fn order(other: Surrogate): std.math.Order;
}

export class HighSurrogate {
    code_unit: u16,
    fn min(): HighSurrogate;
    fn max(): HighSurrogate;
    fn is(code_unit: u16): bool;
    fn newUnchecked(code_unit: u16): HighSurrogate;
    fn tryNew(code_unit: u16): HighSurrogate ! Utf16CodeUnitError;
    fn tryNewWithSurrogate(surrogate: Surrogate): HighSurrogate ! Utf16CodeUnitError;
    fn toSurrogate(): Surrogate;
    fn toU16(): u16;
    fn eql(other: HighSurrogate): bool;
    fn order(other: HighSurrogate): std.math.Order;
}

export class LowSurrogate {
    code_unit: u16,
    fn min(): LowSurrogate;
    fn max(): LowSurrogate;
    fn is(code_unit: u16): bool;
    fn newUnchecked(code_unit: u16): LowSurrogate;
    fn tryNew(code_unit: u16): LowSurrogate ! Utf16CodeUnitError;
    fn tryNewWithSurrogate(surrogate: Surrogate): LowSurrogate ! Utf16CodeUnitError;
    fn toSurrogate(): Surrogate;
    fn toU16(): u16;
    fn eql(other: LowSurrogate): bool;
    fn order(other: LowSurrogate): std.math.Order;
}

export class SurrogatePair {
    high: HighSurrogate,
    low: LowSurrogate,
    fn new(high: HighSurrogate, low: LowSurrogate): SurrogatePair;
    fn tryNew(high_cu: u16, low_cu: u16): SurrogatePair ! Utf16CodeUnitError;
    fn toTypedCodeUnits(): TypedSurrogatePair;
    fn toChar(): u21;
    fn toU32(): u32;
    fn toCodeUnits(): [2]u16;
    fn eql(other: SurrogatePair): bool;
    fn order(other: SurrogatePair): std.math.Order;
}

export enum BmpOrSurrogate {
    Bmp,
    Surrogate
}

export enum Utf16CodeUnitSequence {
    Bmp,
    SurrogatePair
}

export class Utf16Decoder {
    units: &[]u16,
    pos: usize,
    fn init(units: &[]u16): Utf16Decoder;
    fn remaining(): &[]u16;
    fn next(_: auto): Utf16CodeUnitSequence? ! Utf16CodeUnitError;
}

export fn utf8ErrorMessage(): &[]u8;
export fn utf8DataLookup(first: u8, second: u8): u8;
export enum Ascii {
    B00 = 0,
    B01 = 1,
    B02 = 2,
    B03 = 3,
    B04 = 4,
    B05 = 5,
    B06 = 6,
    B07 = 7,
    B08 = 8,
    B09 = 9,
    B0a = 10,
    B0b = 11,
    B0c = 12,
    B0d = 13,
    B0e = 14,
    B0f = 15,
    B10 = 16,
    B11 = 17,
    B12 = 18,
    B13 = 19,
    B14 = 20,
    B15 = 21,
    B16 = 22,
    B17 = 23,
    B18 = 24,
    B19 = 25,
    B1a = 26,
    B1b = 27,
    B1c = 28,
    B1d = 29,
    B1e = 30,
    B1f = 31,
    B20 = 32,
    B21 = 33,
    B22 = 34,
    B23 = 35,
    B24 = 36,
    B25 = 37,
    B26 = 38,
    B27 = 39,
    B28 = 40,
    B29 = 41,
    B2a = 42,
    B2b = 43,
    B2c = 44,
    B2d = 45,
    B2e = 46,
    B2f = 47,
    B30 = 48,
    B31 = 49,
    B32 = 50,
    B33 = 51,
    B34 = 52,
    B35 = 53,
    B36 = 54,
    B37 = 55,
    B38 = 56,
    B39 = 57,
    B3a = 58,
    B3b = 59,
    B3c = 60,
    B3d = 61,
    B3e = 62,
    B3f = 63,
    B40 = 64,
    B41 = 65,
    B42 = 66,
    B43 = 67,
    B44 = 68,
    B45 = 69,
    B46 = 70,
    B47 = 71,
    B48 = 72,
    B49 = 73,
    B4a = 74,
    B4b = 75,
    B4c = 76,
    B4d = 77,
    B4e = 78,
    B4f = 79,
    B50 = 80,
    B51 = 81,
    B52 = 82,
    B53 = 83,
    B54 = 84,
    B55 = 85,
    B56 = 86,
    B57 = 87,
    B58 = 88,
    B59 = 89,
    B5a = 90,
    B5b = 91,
    B5c = 92,
    B5d = 93,
    B5e = 94,
    B5f = 95,
    B60 = 96,
    B61 = 97,
    B62 = 98,
    B63 = 99,
    B64 = 100,
    B65 = 101,
    B66 = 102,
    B67 = 103,
    B68 = 104,
    B69 = 105,
    B6a = 106,
    B6b = 107,
    B6c = 108,
    B6d = 109,
    B6e = 110,
    B6f = 111,
    B70 = 112,
    B71 = 113,
    B72 = 114,
    B73 = 115,
    B74 = 116,
    B75 = 117,
    B76 = 118,
    B77 = 119,
    B78 = 120,
    B79 = 121,
    B7a = 122,
    B7b = 123,
    B7c = 124,
    B7d = 125,
    B7e = 126,
    B7f = 127
}

export enum NonAscii {
    B80 = 128,
    B81 = 129,
    B82 = 130,
    B83 = 131,
    B84 = 132,
    B85 = 133,
    B86 = 134,
    B87 = 135,
    B88 = 136,
    B89 = 137,
    B8a = 138,
    B8b = 139,
    B8c = 140,
    B8d = 141,
    B8e = 142,
    B8f = 143,
    B90 = 144,
    B91 = 145,
    B92 = 146,
    B93 = 147,
    B94 = 148,
    B95 = 149,
    B96 = 150,
    B97 = 151,
    B98 = 152,
    B99 = 153,
    B9a = 154,
    B9b = 155,
    B9c = 156,
    B9d = 157,
    B9e = 158,
    B9f = 159,
    Ba0 = 160,
    Ba1 = 161,
    Ba2 = 162,
    Ba3 = 163,
    Ba4 = 164,
    Ba5 = 165,
    Ba6 = 166,
    Ba7 = 167,
    Ba8 = 168,
    Ba9 = 169,
    Baa = 170,
    Bab = 171,
    Bac = 172,
    Bad = 173,
    Bae = 174,
    Baf = 175,
    Bb0 = 176,
    Bb1 = 177,
    Bb2 = 178,
    Bb3 = 179,
    Bb4 = 180,
    Bb5 = 181,
    Bb6 = 182,
    Bb7 = 183,
    Bb8 = 184,
    Bb9 = 185,
    Bba = 186,
    Bbb = 187,
    Bbc = 188,
    Bbd = 189,
    Bbe = 190,
    Bbf = 191,
    Bc0 = 192,
    Bc1 = 193,
    Bc2 = 194,
    Bc3 = 195,
    Bc4 = 196,
    Bc5 = 197,
    Bc6 = 198,
    Bc7 = 199,
    Bc8 = 200,
    Bc9 = 201,
    Bca = 202,
    Bcb = 203,
    Bcc = 204,
    Bcd = 205,
    Bce = 206,
    Bcf = 207,
    Bd0 = 208,
    Bd1 = 209,
    Bd2 = 210,
    Bd3 = 211,
    Bd4 = 212,
    Bd5 = 213,
    Bd6 = 214,
    Bd7 = 215,
    Bd8 = 216,
    Bd9 = 217,
    Bda = 218,
    Bdb = 219,
    Bdc = 220,
    Bdd = 221,
    Bde = 222,
    Bdf = 223,
    Be0 = 224,
    Be1 = 225,
    Be2 = 226,
    Be3 = 227,
    Be4 = 228,
    Be5 = 229,
    Be6 = 230,
    Be7 = 231,
    Be8 = 232,
    Be9 = 233,
    Bea = 234,
    Beb = 235,
    Bec = 236,
    Bed = 237,
    Bee = 238,
    Bef = 239,
    Bf0 = 240,
    Bf1 = 241,
    Bf2 = 242,
    Bf3 = 243,
    Bf4 = 244,
    Bf5 = 245,
    Bf6 = 246,
    Bf7 = 247,
    Bf8 = 248,
    Bf9 = 249,
    Bfa = 250,
    Bfb = 251,
    Bfc = 252,
    Bfd = 253,
    Bfe = 254,
    Bff = 255
}

export enum UnconstrainedContinuation {
    B80 = 128,
    B81 = 129,
    B82 = 130,
    B83 = 131,
    B84 = 132,
    B85 = 133,
    B86 = 134,
    B87 = 135,
    B88 = 136,
    B89 = 137,
    B8a = 138,
    B8b = 139,
    B8c = 140,
    B8d = 141,
    B8e = 142,
    B8f = 143,
    B90 = 144,
    B91 = 145,
    B92 = 146,
    B93 = 147,
    B94 = 148,
    B95 = 149,
    B96 = 150,
    B97 = 151,
    B98 = 152,
    B99 = 153,
    B9a = 154,
    B9b = 155,
    B9c = 156,
    B9d = 157,
    B9e = 158,
    B9f = 159,
    Ba0 = 160,
    Ba1 = 161,
    Ba2 = 162,
    Ba3 = 163,
    Ba4 = 164,
    Ba5 = 165,
    Ba6 = 166,
    Ba7 = 167,
    Ba8 = 168,
    Ba9 = 169,
    Baa = 170,
    Bab = 171,
    Bac = 172,
    Bad = 173,
    Bae = 174,
    Baf = 175,
    Bb0 = 176,
    Bb1 = 177,
    Bb2 = 178,
    Bb3 = 179,
    Bb4 = 180,
    Bb5 = 181,
    Bb6 = 182,
    Bb7 = 183,
    Bb8 = 184,
    Bb9 = 185,
    Bba = 186,
    Bbb = 187,
    Bbc = 188,
    Bbd = 189,
    Bbe = 190,
    Bbf = 191
}

export enum LeadForMultiByte {
    Bc2 = 194,
    Bc3 = 195,
    Bc4 = 196,
    Bc5 = 197,
    Bc6 = 198,
    Bc7 = 199,
    Bc8 = 200,
    Bc9 = 201,
    Bca = 202,
    Bcb = 203,
    Bcc = 204,
    Bcd = 205,
    Bce = 206,
    Bcf = 207,
    Bd0 = 208,
    Bd1 = 209,
    Bd2 = 210,
    Bd3 = 211,
    Bd4 = 212,
    Bd5 = 213,
    Bd6 = 214,
    Bd7 = 215,
    Bd8 = 216,
    Bd9 = 217,
    Bda = 218,
    Bdb = 219,
    Bdc = 220,
    Bdd = 221,
    Bde = 222,
    Bdf = 223,
    Be0 = 224,
    Be1 = 225,
    Be2 = 226,
    Be3 = 227,
    Be4 = 228,
    Be5 = 229,
    Be6 = 230,
    Be7 = 231,
    Be8 = 232,
    Be9 = 233,
    Bea = 234,
    Beb = 235,
    Bec = 236,
    Bed = 237,
    Bee = 238,
    Bef = 239,
    Bf0 = 240,
    Bf1 = 241,
    Bf2 = 242,
    Bf3 = 243,
    Bf4 = 244
}

export enum LeadForTwoByte {
    Bc2 = 194,
    Bc3 = 195,
    Bc4 = 196,
    Bc5 = 197,
    Bc6 = 198,
    Bc7 = 199,
    Bc8 = 200,
    Bc9 = 201,
    Bca = 202,
    Bcb = 203,
    Bcc = 204,
    Bcd = 205,
    Bce = 206,
    Bcf = 207,
    Bd0 = 208,
    Bd1 = 209,
    Bd2 = 210,
    Bd3 = 211,
    Bd4 = 212,
    Bd5 = 213,
    Bd6 = 214,
    Bd7 = 215,
    Bd8 = 216,
    Bd9 = 217,
    Bda = 218,
    Bdb = 219,
    Bdc = 220,
    Bdd = 221,
    Bde = 222,
    Bdf = 223
}

export enum LeadForThreeByte {
    Be0 = 224,
    Be1 = 225,
    Be2 = 226,
    Be3 = 227,
    Be4 = 228,
    Be5 = 229,
    Be6 = 230,
    Be7 = 231,
    Be8 = 232,
    Be9 = 233,
    Bea = 234,
    Beb = 235,
    Bec = 236,
    Bed = 237,
    Bee = 238,
    Bef = 239
}

export enum LeadForFourByte {
    Bf0 = 240,
    Bf1 = 241,
    Bf2 = 242,
    Bf3 = 243,
    Bf4 = 244
}

export class TypedTwoBytes {
    first: LeadForTwoByte,
    second: UnconstrainedContinuation,
}

export class TypedThreeBytes {
    first: LeadForThreeByte,
    second: UnconstrainedContinuation,
    third: UnconstrainedContinuation,
}

export class TypedFourBytes {
    first: LeadForFourByte,
    second: UnconstrainedContinuation,
    third: UnconstrainedContinuation,
    fourth: UnconstrainedContinuation,
}

export class PreparedTwoBytes {
    first: u8,
    second: u8,
    check: u8,
    fn new(first: u8, second: u8): PreparedTwoBytes;
    fn sequencePrefix(): bool;
    fn eql(other: PreparedTwoBytes): bool;
}

export class PreparedThreeBytes {
    first: u8,
    second: u8,
    third: u8,
    check: u8,
    fn new(first: u8, second: u8, third: u8): PreparedThreeBytes;
    fn newWithPrepared(prepared: PreparedTwoBytes, third: u8): PreparedThreeBytes;
    fn prefixOfFourByte(): bool;
    fn eql(other: PreparedThreeBytes): bool;
}

export class TwoByteSequence {
    first: LeadForTwoByte,
    second: UnconstrainedContinuation,
    fn isWithPrepared(prepared: PreparedTwoBytes): bool;
    fn is(first: u8, second: u8): bool;
    fn new(first: LeadForTwoByte, second: UnconstrainedContinuation): TwoByteSequence;
    fn newUnchecked(first: u8, second: u8): TwoByteSequence;
    fn tryNew(first: u8, second: u8): TwoByteSequence ! Utf8ByteError;
    fn tryNewWithPrepared(prepared: PreparedTwoBytes): TwoByteSequence ! Utf8ByteError;
    fn toTypedBytes(): TypedTwoBytes;
    fn toChar(): u21;
    fn toU32(): u32;
    fn toBytes(): [2]u8;
    fn eql(other: TwoByteSequence): bool;
    fn order(other: TwoByteSequence): std.math.Order;
}

export class ThreeByteSequence {
    first: LeadForThreeByte,
    second: UnconstrainedContinuation,
    third: UnconstrainedContinuation,
    fn isWithPrepared(prepared: PreparedThreeBytes): bool;
    fn is(first: u8, second: u8, third: u8): bool;
    fn newUnchecked(first: u8, second: u8, third: u8): ThreeByteSequence;
    fn tryNew(first: u8, second: u8, third: u8): ThreeByteSequence ! Utf8ByteError;
    fn tryNewWithPrepared(prepared: PreparedThreeBytes): ThreeByteSequence ! Utf8ByteError;
    fn toTypedBytes(): TypedThreeBytes;
    fn toChar(): u21;
    fn toU32(): u32;
    fn toBytes(): [3]u8;
    fn eql(other: ThreeByteSequence): bool;
    fn order(other: ThreeByteSequence): std.math.Order;
}

export class FourByteSequence {
    first: LeadForFourByte,
    second: UnconstrainedContinuation,
    third: UnconstrainedContinuation,
    fourth: UnconstrainedContinuation,
    fn isWithPrepared(prepared: PreparedThreeBytes, fourth: u8): bool;
    fn is(first: u8, second: u8, third: u8, fourth: u8): bool;
    fn newUnchecked(first: u8, second: u8, third: u8, fourth: u8): FourByteSequence;
    fn tryNew(first: u8, second: u8, third: u8, fourth: u8): FourByteSequence ! Utf8ByteError;
    fn tryNewWithPrepared(prepared: PreparedThreeBytes, fourth: u8): FourByteSequence ! Utf8ByteError;
    fn toTypedBytes(): TypedFourBytes;
    fn toChar(): u21;
    fn toU32(): u32;
    fn toBytes(): [4]u8;
    fn eql(other: FourByteSequence): bool;
    fn order(other: FourByteSequence): std.math.Order;
}

export enum Utf8ByteSequence {
    One,
    Two,
    Three,
    Four
}

export class Utf8Decoder {
    bytes: &[]u8,
    pos: usize,
    fn init(bytes: &[]u8): Utf8Decoder;
    fn remaining(): &[]u8;
    fn next(_: auto): Utf8ByteSequence? ! Utf8ByteError;
}

export fn validateUtf8(bytes: &[]u8): bool;
