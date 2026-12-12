// Error types and diagnostic helpers for alloy-primitives (1:1 port of alloy-primitives error surfaces)
const std = @import("std");

pub err AlloyErr {
    InvalidHexCharacter,
    InvalidHexLength,
    OddLength,
    InvalidChecksum,
    InvalidAddressLength,
    InvalidFixedBytesLength,
    InvalidSignatureLength,
    InvalidSignatureParity,
    InvalidSignatureS,
    InvalidSignatureV,
    InvalidSignatureHex,
    Overflow,
    Underflow,
    DivisionByZero,
    InvalidDigit,
    EmptyInput,
    InvalidSign,
    InvalidUnitName,
    UnitOverflow,
    TooManyTopics,
    InvalidRlpHeader,
    UnexpectedRlpLength,
    RlpListExpected,
    RlpStringExpected,
    BorshUnexpectedEof,
    BorshInvalidLength,
    InvalidUtf8,
    InvalidTxKind,
    OutOfBounds,
    OutOfMemory,
}

pub enum HexErrorKind {
    InvalidHexCharacter,
    OddLength,
    InvalidStringLength,
    MissingPrefix,
}

pub struct HexError {
    pub kind: HexErrorKind;
    pub char_byte: u8 = 0;
    pub index: usize = 0;
    pub expected_len: usize = 0;
    pub actual_len: usize = 0;

    pub static fn invalidChar(c: u8, idx: usize): HexError {
        return HexError{
            kind: .InvalidHexCharacter,
            char_byte: c,
            index: idx,
        };
    }

    pub static fn oddLength(len: usize): HexError {
        return HexError{
            kind: .OddLength,
            actual_len: len,
        };
    }

    pub static fn invalidLength(expected: usize, actual: usize): HexError {
        return HexError{
            kind: .InvalidStringLength,
            expected_len: expected,
            actual_len: actual,
        };
    }

    pub static fn missingPrefix(): HexError {
        return HexError{ kind: .MissingPrefix };
    }

    pub fn message(): string {
        return switch (_.kind) {
            .InvalidHexCharacter => "invalid hex character",
            .OddLength => "odd number of hex digits",
            .InvalidStringLength => "invalid hex string length",
            .MissingPrefix => "missing 0x prefix",
        };
    }

    pub fn toErr(): AlloyErr {
        return switch (_.kind) {
            .InvalidHexCharacter => AlloyErr.InvalidHexCharacter,
            .OddLength => AlloyErr.OddLength,
            .InvalidStringLength => AlloyErr.InvalidHexLength,
            .MissingPrefix => AlloyErr.InvalidHexCharacter,
        };
    }
}

pub enum AddressErrorKind {
    Hex,
    InvalidChecksum,
    InvalidLength,
}

pub struct AddressError {
    pub kind: AddressErrorKind;
    pub hex_err: HexError? = null;
    pub expected_len: usize = 20;
    pub actual_len: usize = 0;

    pub static fn fromHex(e: HexError): AddressError {
        return AddressError{
            kind: .Hex,
            hex_err: e,
        };
    }

    pub static fn invalidChecksum(): AddressError {
        return AddressError{ kind: .InvalidChecksum };
    }

    pub static fn invalidLength(actual: usize): AddressError {
        return AddressError{
            kind: .InvalidLength,
            expected_len: 20,
            actual_len: actual,
        };
    }

    pub fn message(): string {
        return switch (_.kind) {
            .Hex => "invalid hex in address",
            .InvalidChecksum => "invalid EIP-55 address checksum",
            .InvalidLength => "address must be exactly 20 bytes",
        };
    }
}

pub enum ParseSignedErrorKind {
    Empty,
    InvalidDigit,
    Overflow,
    Underflow,
    InvalidPrefix,
}

pub struct ParseSignedError {
    pub kind: ParseSignedErrorKind;
    pub index: usize = 0;

    pub static fn empty(): ParseSignedError {
        return ParseSignedError{ kind: .Empty };
    }

    pub static fn invalidDigit(idx: usize): ParseSignedError {
        return ParseSignedError{ kind: .InvalidDigit, index: idx };
    }

    pub static fn overflow(): ParseSignedError {
        return ParseSignedError{ kind: .Overflow };
    }

    pub static fn underflow(): ParseSignedError {
        return ParseSignedError{ kind: .Underflow };
    }

    pub static fn invalidPrefix(): ParseSignedError {
        return ParseSignedError{ kind: .InvalidPrefix };
    }

    pub fn message(): string {
        return switch (_.kind) {
            .Empty => "cannot parse signed integer from empty string",
            .InvalidDigit => "invalid digit found in signed integer string",
            .Overflow => "number too large to fit in target signed integer type",
            .Underflow => "number too small to fit in target signed integer type",
            .InvalidPrefix => "invalid radix prefix in signed integer string",
        };
    }
}

pub struct BigIntConversionError {
    pub is_negative: bool = false;
    pub bit_width: usize = 256;

    pub static fn negative(): BigIntConversionError {
        return BigIntConversionError{ is_negative: true };
    }

    pub static fn overflow(bits: usize): BigIntConversionError {
        return BigIntConversionError{ is_negative: false, bit_width: bits };
    }

    pub fn message(): string {
        if (_.is_negative) {
            return "cannot convert negative signed integer to unsigned integer";
        }
        return "value exceeds destination integer bit width";
    }
}

pub enum SignatureErrorKind {
    InvalidLength,
    InvalidParity,
    InvalidHex,
    InvalidS,
    InvalidV,
    RecoveryError,
}

pub struct SignatureError {
    pub kind: SignatureErrorKind;
    pub actual_len: usize = 0;
    pub raw_v: u64 = 0;

    pub static fn invalidLength(len: usize): SignatureError {
        return SignatureError{ kind: .InvalidLength, actual_len: len };
    }

    pub static fn invalidParity(v: u64): SignatureError {
        return SignatureError{ kind: .InvalidParity, raw_v: v };
    }

    pub static fn invalidHex(): SignatureError {
        return SignatureError{ kind: .InvalidHex };
    }

    pub static fn invalidS(): SignatureError {
        return SignatureError{ kind: .InvalidS };
    }

    pub static fn invalidV(v: u64): SignatureError {
        return SignatureError{ kind: .InvalidV, raw_v: v };
    }

    pub static fn recoveryError(): SignatureError {
        return SignatureError{ kind: .RecoveryError };
    }

    pub fn message(): string {
        return switch (_.kind) {
            .InvalidLength => "signature must be 64 or 65 bytes",
            .InvalidParity => "invalid signature y-parity value",
            .InvalidHex => "invalid hex encoding in signature",
            .InvalidS => "signature s value is out of range",
            .InvalidV => "invalid signature v value",
            .RecoveryError => "failed to recover signer from signature",
        };
    }
}

pub enum UnitsErrorKind {
    InvalidUnit,
    InvalidDecimal,
    Overflow,
    NegativeUnsigned,
    FractionalWei,
    Empty,
}

pub struct UnitsError {
    pub kind: UnitsErrorKind;
    pub unit_name: string = "";

    pub static fn invalidUnit(name: string): UnitsError {
        return UnitsError{ kind: .InvalidUnit, unit_name: name };
    }

    pub static fn invalidDecimal(): UnitsError {
        return UnitsError{ kind: .InvalidDecimal };
    }

    pub static fn overflow(): UnitsError {
        return UnitsError{ kind: .Overflow };
    }

    pub static fn negativeUnsigned(): UnitsError {
        return UnitsError{ kind: .NegativeUnsigned };
    }

    pub static fn fractionalWei(): UnitsError {
        return UnitsError{ kind: .FractionalWei };
    }

    pub static fn empty(): UnitsError {
        return UnitsError{ kind: .Empty };
    }

    pub fn message(): string {
        return switch (_.kind) {
            .InvalidUnit => "unknown Ethereum unit name or exponent > 77",
            .InvalidDecimal => "invalid decimal numeric format",
            .Overflow => "numeric overflow while scaling units",
            .NegativeUnsigned => "negative value cannot be converted to U256",
            .FractionalWei => "fractional precision exceeds unit decimals",
            .Empty => "empty unit amount string",
        };
    }
}

pub enum RlpErrorKind {
    InputTooShort,
    UnexpectedLength,
    UnexpectedList,
    UnexpectedString,
    NonCanonicalSingleByte,
    NonCanonicalSize,
    LeadingZero,
    Custom,
}

pub struct RlpError {
    pub kind: RlpErrorKind;
    pub detail: string = "";

    pub static fn inputTooShort(): RlpError {
        return RlpError{ kind: .InputTooShort };
    }

    pub static fn unexpectedLength(): RlpError {
        return RlpError{ kind: .UnexpectedLength };
    }

    pub static fn unexpectedList(): RlpError {
        return RlpError{ kind: .UnexpectedList };
    }

    pub static fn unexpectedString(): RlpError {
        return RlpError{ kind: .UnexpectedString };
    }

    pub static fn nonCanonicalSingleByte(): RlpError {
        return RlpError{ kind: .NonCanonicalSingleByte };
    }

    pub static fn nonCanonicalSize(): RlpError {
        return RlpError{ kind: .NonCanonicalSize };
    }

    pub static fn leadingZero(): RlpError {
        return RlpError{ kind: .LeadingZero };
    }

    pub static fn custom(msg: string): RlpError {
        return RlpError{ kind: .Custom, detail: msg };
    }

    pub fn message(): string {
        return switch (_.kind) {
            .InputTooShort => "RLP input is too short",
            .UnexpectedLength => "RLP payload length mismatch",
            .UnexpectedList => "expected RLP byte string, found list",
            .UnexpectedString => "expected RLP list, found byte string",
            .NonCanonicalSingleByte => "single byte < 0x80 must not be prefixed",
            .NonCanonicalSize => "RLP length encoding is not canonical",
            .LeadingZero => "RLP integer encoding has leading zero",
            .Custom => _.detail,
        };
    }
}

pub enum Ordering {
    Less,
    Equal,
    Greater,

    pub fn isLt(): bool {
        return _ == .Less;
    }

    pub fn isEq(): bool {
        return _ == .Equal;
    }

    pub fn isGt(): bool {
        return _ == .Greater;
    }

    pub fn isLe(): bool {
        return _ == .Less || _ == .Equal;
    }

    pub fn isGe(): bool {
        return _ == .Greater || _ == .Equal;
    }

    pub fn reverse(): Ordering {
        return switch (_) {
            .Less => .Greater,
            .Equal => .Equal,
            .Greater => .Less,
        };
    }

    pub fn then(other: Ordering): Ordering {
        if (_ == .Equal) {
            return other;
        }
        return _;
    }
}

pub fn cmpU8(a: u8, b: u8): Ordering {
    if (a < b) { return .Less; }
    if (a > b) { return .Greater; }
    return .Equal;
}

pub fn cmpU64(a: u64, b: u64): Ordering {
    if (a < b) { return .Less; }
    if (a > b) { return .Greater; }
    return .Equal;
}

pub fn cmpUsize(a: usize, b: usize): Ordering {
    if (a < b) { return .Less; }
    if (a > b) { return .Greater; }
    return .Equal;
}

pub fn cmpBytes(a: []const u8, b: []const u8): Ordering {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) { return .Less; }
        if (a[i] > b[i]) { return .Greater; }
        i += 1;
    }
    return cmpUsize(a.len, b.len);
}

pub fn eqlBytes(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

pub fn ctEqlBytes(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < a.len) {
        diff |= a[i] ^ b[i];
        i += 1;
    }
    return diff == 0;
}

pub fn isZeroBytes(data: []const u8): bool {
    let i: usize = 0;
    while (i < data.len) {
        if (data[i] != 0) {
            return false;
        }
        i += 1;
    }
    return true;
}

pub fn countLeadingZeroBytes(data: []const u8): usize {
    let i: usize = 0;
    while (i < data.len && data[i] == 0) {
        i += 1;
    }
    return i;
}

pub fn countTrailingZeroBytes(data: []const u8): usize {
    let n: usize = 0;
    let i: usize = data.len;
    while (i > 0) {
        i -= 1;
        if (data[i] != 0) {
            break;
        }
        n += 1;
    }
    return n;
}

pub fn stripLeadingZeros(data: []const u8): []const u8 {
    const lz = countLeadingZeroBytes(data);
    return data[lz..];
}

pub fn rlpEncodeLength(len: usize, offset: u8, out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
    if (len < 56) {
        out.append(alloc, offset + (len as u8))?;
        return;
    }
    let len_bytes: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    let tmp = len;
    let count: usize = 0;
    while (tmp > 0) {
        len_bytes[7 - count] = (tmp & 0xff) as u8;
        tmp >>= 8;
        count += 1;
    }
    out.append(alloc, offset + 55 + (count as u8))?;
    out.appendSlice(alloc, len_bytes[(8 - count)..8])?;
}

pub fn rlpEncodeBytes(data: []const u8, out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
    if (data.len == 1 && data[0] < 0x80) {
        out.append(alloc, data[0])?;
        return;
    }
    rlpEncodeLength(data.len, 0x80, out, alloc)?;
    out.appendSlice(alloc, data)?;
}

pub fn rlpEncodeU64(val: u64, out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
    if (val == 0) {
        out.append(alloc, 0x80)?;
        return;
    }
    if (val < 0x80) {
        out.append(alloc, val as u8)?;
        return;
    }
    let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    let tmp = val;
    let count: usize = 0;
    while (tmp > 0) {
        buf[7 - count] = (tmp & 0xff) as u8;
        tmp >>= 8;
        count += 1;
    }
    out.append(alloc, 0x80 + (count as u8))?;
    out.appendSlice(alloc, buf[(8 - count)..8])?;
}

pub struct RlpHeader {
    pub is_list: bool;
    pub payload_length: usize;
    pub header_length: usize;
}

pub fn rlpDecodeHeader(input: []const u8): !RlpHeader {
    if (input.len == 0) {
        return AlloyErr.InvalidRlpHeader;
    }
    const prefix = input[0];
    if (prefix < 0x80) {
        return RlpHeader{ is_list: false, payload_length: 1, header_length: 0 };
    }
    if (prefix <= 0xb7) {
        const len = (prefix - 0x80) as usize;
        if (input.len < 1 + len) {
            return AlloyErr.UnexpectedRlpLength;
        }
        if (len == 1 && input[1] < 0x80) {
            return AlloyErr.InvalidRlpHeader;
        }
        return RlpHeader{ is_list: false, payload_length: len, header_length: 1 };
    }
    if (prefix <= 0xbf) {
        const len_of_len = (prefix - 0xb7) as usize;
        if (input.len < 1 + len_of_len || len_of_len > 8) {
            return AlloyErr.UnexpectedRlpLength;
        }
        if (input[1] == 0) {
            return AlloyErr.InvalidRlpHeader;
        }
        let payload_len: usize = 0;
        let i: usize = 0;
        while (i < len_of_len) {
            payload_len = (payload_len << 8) | (input[1 + i] as usize);
            i += 1;
        }
        if (payload_len < 56 || input.len < 1 + len_of_len + payload_len) {
            return AlloyErr.UnexpectedRlpLength;
        }
        return RlpHeader{ is_list: false, payload_length: payload_len, header_length: 1 + len_of_len };
    }
    if (prefix <= 0xf7) {
        const len = (prefix - 0xc0) as usize;
        if (input.len < 1 + len) {
            return AlloyErr.UnexpectedRlpLength;
        }
        return RlpHeader{ is_list: true, payload_length: len, header_length: 1 };
    }
    const len_of_len = (prefix - 0xf7) as usize;
    if (input.len < 1 + len_of_len || len_of_len > 8) {
        return AlloyErr.UnexpectedRlpLength;
    }
    if (input[1] == 0) {
        return AlloyErr.InvalidRlpHeader;
    }
    let payload_len: usize = 0;
    let i: usize = 0;
    while (i < len_of_len) {
        payload_len = (payload_len << 8) | (input[1 + i] as usize);
        i += 1;
    }
    if (payload_len < 56 || input.len < 1 + len_of_len + payload_len) {
        return AlloyErr.UnexpectedRlpLength;
    }
    return RlpHeader{ is_list: true, payload_length: payload_len, header_length: 1 + len_of_len };
}

pub struct RlpDecodedBytes {
    pub payload: []const u8;
    pub consumed: usize;
}

pub fn rlpDecodeBytes(input: []const u8): !RlpDecodedBytes {
    const hdr = rlpDecodeHeader(input)?;
    if (hdr.is_list) {
        return AlloyErr.RlpStringExpected;
    }
    const total = hdr.header_length + hdr.payload_length;
    return RlpDecodedBytes{
        payload: input[hdr.header_length..total],
        consumed: total,
    };
}
