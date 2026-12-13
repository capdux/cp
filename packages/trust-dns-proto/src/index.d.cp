// Type definitions for CP

export error ProtoErr { BadQueryCount, Busy, Canceled, CharacterDataTooLong, LabelOverlapsWithOther, DnsKeyProtocolNot3, DomainNameTooLong, EdnsNameNotRoot, FormError, HmacInvalid, IncorrectRDataLengthRead, LabelBytesTooLong, PointerNotPriorToLabel, MaxBufferSizeExceeded, DnsMessage, NoError, NotAllRecordsWritten, RrsigsNotPresent, UnknownAlgorithmTypeValue, UnknownDnsClassStr, UnknownDnsClassValue, UnknownRecordTypeStr, UnknownRecordTypeValue, UnrecognizedLabelCode, UnrecognizedNsec3Flags, UnrecognizedCsyncFlags, Io, Poisoned, Timeout, Timer, UrlParsing, Utf8, ParseInt, DecodeError, DnsSecError, ParseError, LexerError, InvalidCharacter, InvalidEscape, InvalidName, InvalidLabel, InvalidIpAddr, NotEnoughBytes, OutOfMemory, BufferTooSmall, UnsupportedAlgorithm, InvalidSignature, InvalidKey, ExpiredSignature, NotYetValidSignature, NoMatchingKey, InvalidDigest, InvalidNsecProof, InvalidTsig, InvalidBase32, InvalidBase64, InvalidHex, Overflow, UnexpectedEof, TrailingBytes, InvalidDirective, MissingOrigin, MissingTtl, InvalidSvcParam, InvalidCaaTag, InvalidEdnsOption, CompressionLoop, InvalidBitMap }

export enum ProtoErrorKind {
    NoError = 0,
    BadQueryCount = 1,
    Busy = 2,
    Canceled = 3,
    CharacterDataTooLong = 4,
    LabelOverlapsWithOther = 5,
    DnsKeyProtocolNot3 = 6,
    DomainNameTooLong = 7,
    EdnsNameNotRoot = 8,
    FormError = 9,
    HmacInvalid = 10,
    IncorrectRDataLengthRead = 11,
    LabelBytesTooLong = 12,
    PointerNotPriorToLabel = 13,
    MaxBufferSizeExceeded = 14,
    DnsMessage = 15,
    NotAllRecordsWritten = 16,
    RrsigsNotPresent = 17,
    UnknownAlgorithmTypeValue = 18,
    UnknownDnsClassStr = 19,
    UnknownDnsClassValue = 20,
    UnknownRecordTypeStr = 21,
    UnknownRecordTypeValue = 22,
    UnrecognizedLabelCode = 23,
    UnrecognizedNsec3Flags = 24,
    UnrecognizedCsyncFlags = 25,
    Io = 26,
    Poisoned = 27,
    Timeout = 28,
    Timer = 29,
    UrlParsing = 30,
    Utf8 = 31,
    ParseInt = 32,
    DecodeError = 33,
    DnsSecError = 34,
    ParseError = 35,
    LexerError = 36,
    InvalidCharacter = 37,
    InvalidEscape = 38,
    InvalidName = 39,
    InvalidLabel = 40,
    InvalidIpAddr = 41,
    NotEnoughBytes = 42,
    OutOfMemory = 43,
    BufferTooSmall = 44,
    CompressionLoop = 45,
    InvalidBitMap = 46,
    InvalidSvcParam = 47,
    InvalidCaaTag = 48,
    InvalidEdnsOption = 49,
    TrailingBytes = 50,
    Overflow = 51
}

export enum DecodeErrorKind {
    InsufficientBytes = 1,
    UnknownDnsClassValue = 2,
    UnknownRecordTypeValue = 3,
    UnknownRecordTypeStr = 4,
    UnrecognizedLabelCode = 5,
    PointerNotPriorToLabel = 6,
    LabelBytesTooLong = 7,
    DomainNameTooLong = 8,
    IncorrectRDataLengthRead = 9,
    LabelOverlapsWithOther = 10,
    DnsKeyProtocolNot3 = 11,
    UnknownAlgorithmTypeValue = 12,
    UnrecognizedNsec3Flags = 13,
    UnrecognizedCsyncFlags = 14,
    CharacterDataTooLong = 15,
    EdnsNameNotRoot = 16,
    InvalidUtf8 = 17,
    CompressionLoop = 18,
    InvalidTypeBitMap = 19,
    InvalidSvcParamKey = 20,
    InvalidSvcParamValue = 21,
    TrailingData = 22,
    Overflow = 23,
    DnsMessage = 24
}

export enum DnsSecErrorKind {
    NoError = 0,
    AlgorithmMismatch = 1,
    UnsupportedAlgorithm = 2,
    UnsupportedDigestType = 3,
    UnsupportedNsec3Hash = 4,
    InvalidKeyLength = 5,
    InvalidKeyFormat = 6,
    InvalidKeyProtocol = 7,
    InvalidSignatureLength = 8,
    SignatureVerificationFailed = 9,
    SignatureExpired = 10,
    SignatureNotYetValid = 11,
    InvalidSignerName = 12,
    LabelCountMismatch = 13,
    KeyTagMismatch = 14,
    DigestMismatch = 15,
    NoMatchingDnsKey = 16,
    NoRrsigPresent = 17,
    TrustAnchorNotFound = 18,
    ChainOfTrustBroken = 19,
    NsecProofFailed = 20,
    Nsec3ProofFailed = 21,
    Nsec3IterationsTooHigh = 22,
    TsigBadKey = 23,
    TsigBadSig = 24,
    TsigBadTime = 25,
    TsigBadTrunc = 26,
    TsigAlgorithmMismatch = 27,
    HmacInvalid = 28,
    Base32DecodeError = 29,
    Base64DecodeError = 30,
    HexDecodeError = 31,
    CryptoFailure = 32,
    BufferTooSmall = 33,
    OutOfMemory = 34,
    DnsMessage = 35
}

export enum LexerErrorKind {
    IllegalCharacter = 1,
    IllegalState = 2,
    UnrecognizedChar = 3,
    UnrecognizedDollar = 4,
    UnrecognizedOctet = 5,
    UnclosedQuotedString = 6,
    UnclosedList = 7,
    UnmatchedClosingParen = 8,
    EscapeSequenceTooShort = 9,
    InvalidDecimalEscape = 10,
    UnexpectedEof = 11,
    TokenTooLong = 12,
    NestingTooDeep = 13
}

export enum ParseErrorKind {
    UnexpectedToken = 1,
    MissingToken = 2,
    CharToInt = 3,
    ParseTime = 4,
    ParseInt = 5,
    ParseIpAddr = 6,
    ParseName = 7,
    ParseClass = 8,
    ParseRecordType = 9,
    ParseBase64 = 10,
    ParseBase32 = 11,
    ParseHex = 12,
    ParseAlgorithm = 13,
    ParseDigestType = 14,
    MissingOrigin = 15,
    MissingTtl = 16,
    InvalidDirective = 17,
    InvalidTtl = 18,
    InvalidSoa = 19,
    InvalidMx = 20,
    InvalidSrv = 21,
    InvalidTxt = 22,
    InvalidCaa = 23,
    InvalidNaptr = 24,
    InvalidSshfp = 25,
    InvalidTlsa = 26,
    InvalidSvcb = 27,
    InvalidCsync = 28,
    InvalidDnskey = 29,
    InvalidDs = 30,
    InvalidRrsig = 31,
    InvalidNsec = 32,
    InvalidNsec3 = 33,
    InvalidNsec3Param = 34,
    InvalidHinfo = 35,
    InvalidNull = 36,
    InvalidOpenpgpkey = 37,
    LexerError = 38,
    ProtoError = 39,
    DnsMessage = 40
}

export fn fmtU64Into(dst: []u8, start_pos: usize, val: u64): usize;
export fn fmtStrInto(dst: []u8, start_pos: usize, src: &[]u8): usize;
export class ProtoError {
    kind: ProtoErrorKind,
    code: u32,
    offset: usize,
    expected: usize,
    actual: usize,
    msg_buf: [MAX_ERROR_MSG_LEN]u8,
    msg_len: usize,
    fn init(kind: ProtoErrorKind): ProtoError;
    fn withMessage(kind: ProtoErrorKind, msg: &[]u8): ProtoError;
    fn fromMessage(msg: &[]u8): ProtoError;
    fn withOffset(kind: ProtoErrorKind, offset: usize): ProtoError;
    fn withRange(kind: ProtoErrorKind, expected: usize, actual: usize): ProtoError;
    fn withCode(kind: ProtoErrorKind, code: u32): ProtoError;
    fn badQueryCount(count: usize): ProtoError;
    fn characterDataTooLong(max_len: usize, actual_len: usize): ProtoError;
    fn domainNameTooLong(actual_len: usize): ProtoError;
    fn labelBytesTooLong(actual_len: usize): ProtoError;
    fn pointerNotPriorToLabel(idx: usize, ptr: u16): ProtoError;
    fn maxBufferSizeExceeded(max_size: usize): ProtoError;
    fn incorrectRDataLengthRead(read: usize, expected: usize): ProtoError;
    fn unknownDnsClassValue(val: u16): ProtoError;
    fn unknownRecordTypeValue(val: u16): ProtoError;
    fn unknownAlgorithmTypeValue(val: u8): ProtoError;
    fn dnsKeyProtocolNot3(val: u8): ProtoError;
    fn unrecognizedLabelCode(val: u8, offset: usize): ProtoError;
    fn message(): &[]u8;
    fn kindName(): &[]u8;
    fn isTransient(): bool;
    fn isFormatError(): bool;
    fn isBufferError(): bool;
    fn toProtoErr(): ProtoErr;
    fn formatInto(dst: []u8): &[]u8;
    fn equals(other: ProtoError): bool;
}

export class DecodeError {
    kind: DecodeErrorKind,
    offset: usize,
    code: u32,
    expected: usize,
    actual: usize,
    msg_buf: [MAX_ERROR_MSG_LEN]u8,
    msg_len: usize,
    fn init(kind: DecodeErrorKind, offset: usize): DecodeError;
    fn insufficientBytes(offset: usize, needed: usize, remaining: usize): DecodeError;
    fn withMessage(kind: DecodeErrorKind, offset: usize, msg: &[]u8): DecodeError;
    fn toProtoError(): ProtoError;
    fn toProtoErr(): ProtoErr;
}

export class DnsSecError {
    kind: DnsSecErrorKind,
    algorithm: u8,
    key_tag: u16,
    msg_buf: [MAX_ERROR_MSG_LEN]u8,
    msg_len: usize,
    fn init(kind: DnsSecErrorKind): DnsSecError;
    fn withMessage(kind: DnsSecErrorKind, msg: &[]u8): DnsSecError;
    fn withKeyContext(kind: DnsSecErrorKind, algorithm: u8, key_tag: u16): DnsSecError;
    fn kindName(): &[]u8;
    fn toProtoErr(): ProtoErr;
    fn toProtoError(): ProtoError;
}

export class LexerError {
    kind: LexerErrorKind,
    line: usize,
    col: usize,
    ch: u8,
    msg_buf: [MAX_ERROR_MSG_LEN]u8,
    msg_len: usize,
    fn init(kind: LexerErrorKind, line: usize, col: usize): LexerError;
    fn withChar(kind: LexerErrorKind, line: usize, col: usize, ch: u8): LexerError;
    fn withMessage(kind: LexerErrorKind, line: usize, col: usize, msg: &[]u8): LexerError;
    fn kindName(): &[]u8;
    fn formatInto(dst: []u8): &[]u8;
    fn toProtoErr(): ProtoErr;
}

export class ParseError {
    kind: ParseErrorKind,
    line: usize,
    col: usize,
    msg_buf: [MAX_ERROR_MSG_LEN]u8,
    msg_len: usize,
    fn init(kind: ParseErrorKind, line: usize, col: usize): ParseError;
    fn withMessage(kind: ParseErrorKind, line: usize, col: usize, msg: &[]u8): ParseError;
    fn fromLexer(err: LexerError): ParseError;
    fn fromProto(err: ProtoError, line: usize, col: usize): ParseError;
    fn kindName(): &[]u8;
    fn formatInto(dst: []u8): &[]u8;
    fn toProtoErr(): ProtoErr;
}

export fn protoErrToKind(err: ProtoErr): ProtoErrorKind;
export enum EncodeMode {
    Normal = 0,
    Signing = 1
}

export class RestrictU8 {
    value: u8,
    fn init(val: u8): RestrictU8;
    fn unverified(): u8;
    fn verifyRange(min_val: u8, max_val: u8): u8 ! ProtoErr;
    fn verifyMax(max_val: u8): u8 ! ProtoErr;
    fn verifyEq(expected: u8): u8 ! ProtoErr;
    fn verifyNonZero(): u8 ! ProtoErr;
    fn asUsize(): RestrictUsize;
    fn checkedAdd(rhs: u8): RestrictU8 ! ProtoErr;
    fn checkedSub(rhs: u8): RestrictU8 ! ProtoErr;
}

export class RestrictU16 {
    value: u16,
    fn init(val: u16): RestrictU16;
    fn unverified(): u16;
    fn verifyRange(min_val: u16, max_val: u16): u16 ! ProtoErr;
    fn verifyMax(max_val: u16): u16 ! ProtoErr;
    fn verifyMin(min_val: u16): u16 ! ProtoErr;
    fn verifyEq(expected: u16): u16 ! ProtoErr;
    fn asUsize(): RestrictUsize;
    fn checkedAdd(rhs: u16): RestrictU16 ! ProtoErr;
    fn checkedSub(rhs: u16): RestrictU16 ! ProtoErr;
    fn checkedMul(rhs: u16): RestrictU16 ! ProtoErr;
}

export class RestrictU32 {
    value: u32,
    fn init(val: u32): RestrictU32;
    fn unverified(): u32;
    fn verifyRange(min_val: u32, max_val: u32): u32 ! ProtoErr;
    fn verifyMax(max_val: u32): u32 ! ProtoErr;
    fn asUsize(): RestrictUsize;
    fn checkedAdd(rhs: u32): RestrictU32 ! ProtoErr;
    fn checkedSub(rhs: u32): RestrictU32 ! ProtoErr;
}

export class RestrictUsize {
    value: usize,
    fn init(val: usize): RestrictUsize;
    fn unverified(): usize;
    fn verifyRange(min_val: usize, max_val: usize): usize ! ProtoErr;
    fn verifyMax(max_val: usize): usize ! ProtoErr;
    fn verifyEq(expected: usize): usize ! ProtoErr;
    fn checkedAdd(rhs: usize): RestrictUsize ! ProtoErr;
    fn checkedSub(rhs: usize): RestrictUsize ! ProtoErr;
    fn checkedMul(rhs: usize): RestrictUsize ! ProtoErr;
}

export class RestrictSlice {
    data: &[]u8,
    fn init(slice: &[]u8): RestrictSlice;
    fn unverified(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn verifyLen(expected: usize): &[]u8 ! ProtoErr;
    fn verifyMaxLen(max_len: usize): &[]u8 ! ProtoErr;
    fn verifyNonEmpty(): &[]u8 ! ProtoErr;
    fn verifyAscii(): &[]u8 ! ProtoErr;
}

export class Place {
    offset: usize,
    size: usize,
    fn init(offset: usize, size: usize): Place;
    fn endOffset(): usize;
}

export class NamePointerEntry {
    offset: u16,
    wire_buf: [MAX_NAME_WIRE_LEN]u8,
    wire_len: u16,
    fn init(offset: u16, wire_bytes: &[]u8): NamePointerEntry;
    fn wireSlice(): &[]u8;
}

export fn wireNameEqIgnoreCase(a: &[]u8, b: &[]u8): bool;
export class BinEncoder {
    alloc: std.mem.Allocator,
    buffer: std.ArrayListUnmanaged(u8),
    offset: usize,
    max_size: usize,
    mode: EncodeMode,
    canonical_names: bool,
    name_pointers: std.ArrayListUnmanaged(NamePointerEntry),
    fn init(alloc: std.mem.Allocator): BinEncoder;
    fn withMode(alloc: std.mem.Allocator, mode: EncodeMode): BinEncoder;
    fn withMaxSize(alloc: std.mem.Allocator, max_size: usize): BinEncoder;
    fn withOffset(alloc: std.mem.Allocator, offset: usize, mode: EncodeMode): BinEncoder ! ProtoErr;
    fn deinit(_: auto);
    fn setMaxSize(_: auto, max_size: usize);
    fn maxSize(): usize;
    fn setMode(_: auto, mode: EncodeMode);
    fn getMode(): EncodeMode;
    fn setCanonicalNames(_: auto, canonical: bool);
    fn isCanonicalNames(): bool;
    fn isSigning(): bool;
    fn getOffset(): usize;
    fn setOffset(_: auto, new_offset: usize);
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]u8;
    fn asMutSlice(_: auto): []u8;
    fn intoOwnedSlice(_: auto): []u8 ! ProtoErr;
    fn truncate(_: auto, new_len: usize);
    fn trim(_: auto);
    fn clear(_: auto);
    fn ensureWriteCapacity(_: auto, end: usize): void ! ProtoErr;
    fn emitVec(_: auto, data: &[]u8): void ! ProtoErr;
    fn writeAt(_: auto, at: usize, data: &[]u8): void ! ProtoErr;
    fn emit(_: auto, b: u8): void ! ProtoErr;
    fn emitU8(_: auto, b: u8): void ! ProtoErr;
    fn emitU16(_: auto, val: u16): void ! ProtoErr;
    fn emitU32(_: auto, val: u32): void ! ProtoErr;
    fn emitI32(_: auto, val: i32): void ! ProtoErr;
    fn emitU64(_: auto, val: u64): void ! ProtoErr;
    fn emitU48(_: auto, val: u64): void ! ProtoErr;
    fn emitCharacterData(_: auto, data: &[]u8): void ! ProtoErr;
    fn emitLabelBytes(_: auto, data: &[]u8): void ! ProtoErr;
    fn placeU16(_: auto): Place ! ProtoErr;
    fn placeU32(_: auto): Place ! ProtoErr;
    fn placeBytes(_: auto, size: usize): Place ! ProtoErr;
    fn patchU16(_: auto, place: Place, val: u16): void ! ProtoErr;
    fn patchU32(_: auto, place: Place, val: u32): void ! ProtoErr;
    fn patchLenU16(_: auto, place: Place): u16 ! ProtoErr;
    fn findNamePointer(wire_suffix: &[]u8): u16?;
    fn registerNamePointer(_: auto, offset: usize, wire_suffix: &[]u8): void ! ProtoErr;
    fn emitCompressionPointer(_: auto, target_offset: u16): void ! ProtoErr;
    fn pointerCount(): usize;
}

export class BinDecoder {
    buffer: &[]u8,
    index: usize,
    fn init(buffer: &[]u8): BinDecoder;
    fn initWithOffset(buffer: &[]u8, offset: usize): BinDecoder ! ProtoErr;
    fn cloneAt(new_index: usize): BinDecoder ! ProtoErr;
    fn getIndex(): usize;
    fn setIndex(_: auto, new_index: usize): void ! ProtoErr;
    fn len(): usize;
    fn remaining(): usize;
    fn isEmpty(): bool;
    fn fullBuffer(): &[]u8;
    fn remainingSlice(): &[]u8;
    fn sliceFrom(start: usize): &[]u8;
    fn peek(): u8?;
    fn peekU16(): u16?;
    fn peekSlice(n: usize): (&[]u8)?;
    fn advance(_: auto, n: usize): void ! ProtoErr;
    fn pop(_: auto): RestrictU8 ! ProtoErr;
    fn readU8(_: auto): RestrictU8 ! ProtoErr;
    fn readU16(_: auto): RestrictU16 ! ProtoErr;
    fn readU32(_: auto): RestrictU32 ! ProtoErr;
    fn readI32(_: auto): i32 ! ProtoErr;
    fn readU48(_: auto): u64 ! ProtoErr;
    fn readU64(_: auto): u64 ! ProtoErr;
    fn readSlice(_: auto, n: usize): RestrictSlice ! ProtoErr;
    fn readVec(_: auto, alloc: std.mem.Allocator, n: usize): []u8 ! ProtoErr;
    fn readCharacterData(_: auto): RestrictSlice ! ProtoErr;
    fn readIpv4(_: auto): [4]u8 ! ProtoErr;
    fn readIpv6(_: auto): [16]u8 ! ProtoErr;
    fn subDecoder(_: auto, n: usize): BinDecoder ! ProtoErr;
    fn readBoundedSliceDecoder(_: auto, n: usize): BinDecoder ! ProtoErr;
    fn verifyConsumed(start_index: usize, expected_len: usize): void ! ProtoErr;
}

export fn compareWireBytes(a: &[]u8, b: &[]u8): i32;
export fn dupeBytes(alloc: std.mem.Allocator, src: &[]u8): []u8 ! ProtoErr;
export fn wireBytesEq(a: &[]u8, b: &[]u8): bool;
export fn encodeHexUpperInto(dst: []u8, src: &[]u8): &[]u8 ! ProtoErr;
export fn encodeHexLowerInto(dst: []u8, src: &[]u8): &[]u8 ! ProtoErr;
export fn hexNibble(ch: u8): u8?;
export fn decodeHexInto(dst: []u8, src: &[]u8): []u8 ! ProtoErr;
export fn decodeHexAlloc(alloc: std.mem.Allocator, src: &[]u8): []u8 ! ProtoErr;
export class EncoderCheckpoint {
    offset: usize,
    buf_len: usize,
    pointer_count: usize,
    fn capture(enc: &BinEncoder): EncoderCheckpoint;
    fn restore(enc: &mut BinEncoder);
}

export class FixedBinEncoder {
    buf: []u8,
    offset: usize,
    fn init(buf: []u8): FixedBinEncoder;
    fn getOffset(): usize;
    fn remaining(): usize;
    fn asWrittenSlice(): &[]u8;
    fn reset(_: auto);
    fn emit(_: auto, b: u8): void ! ProtoErr;
    fn emitU16(_: auto, val: u16): void ! ProtoErr;
    fn emitU32(_: auto, val: u32): void ! ProtoErr;
    fn emitU64(_: auto, val: u64): void ! ProtoErr;
    fn emitVec(_: auto, data: &[]u8): void ! ProtoErr;
    fn emitCharacterData(_: auto, data: &[]u8): void ! ProtoErr;
}

export fn skipWireName(decoder: &mut BinDecoder): usize ! ProtoErr;
export fn peekDnsMessageId(packet: &[]u8): u16?;
export fn peekDnsHeaderFlags(packet: &[]u8): u16?;
export fn headerFlagsRcode(flags: u16): u8;
export fn headerFlagsOpcode(flags: u16): u8;
export fn toAsciiLower(b: u8): u8;
export fn toAsciiUpper(b: u8): u8;
export fn isAsciiAlnum(b: u8): bool;
export fn isSafeLabelChar(b: u8): bool;
export fn isAllAscii(bytes: &[]u8): bool;
export fn fnv1aIgnoreCase(bytes: &[]u8, seed: u64): u64;
export fn punycodeEncode(utf8_input: &[]u8, dst: []u8): &[]u8 ! ProtoErr;
export fn punycodeDecode(puny_input: &[]u8, dst: []u8): &[]u8 ! ProtoErr;
export class Label {
    data: [MAX_LABEL_LEN]u8,
    length: u8,
    fn fromRawBytes(bytes: &[]u8): Label ! ProtoErr;
    fn fromAscii(s: &[]u8): Label ! ProtoErr;
    fn fromUtf8(s: &[]u8): Label ! ProtoErr;
    fn fromStrWithEscapes(s: &[]u8): Label ! ProtoErr;
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isWildcard(): bool;
    fn isUnderscore(): bool;
    fn isAscii(): bool;
    fn isPunycode(): bool;
    fn toLowercase(): Label;
    fn eqExact(other: Label): bool;
    fn eqIgnoreCase(other: Label): bool;
    fn cmpCanonical(other: Label): i32;
    fn hashIgnoreCase(): u64;
    fn formatEscapedInto(dst: []u8): &[]u8 ! ProtoErr;
}

export class NameLabelIter {
    name: Name,
    index: usize,
    fn next(_: auto): Label?;
    fn remaining(): usize;
}

export class Name {
    label_data: [MAX_NAME_LEN]u8,
    label_ends: [MAX_LABELS]u8,
    label_count: u8,
    data_len: u16,
    is_fqdn: bool,
    fn new(): Name;
    fn root(): Name;
    fn fromAscii(s: &[]u8): Name ! ProtoErr;
    fn fromUtf8(s: &[]u8): Name ! ProtoErr;
    fn fromStr(s: &[]u8): Name ! ProtoErr;
    fn parse(s: &[]u8, origin: Name?): Name ! ProtoErr;
    fn parseInternal(s: &[]u8, origin: Name?, allow_utf8: bool): Name ! ProtoErr;
    fn fromLabels(labels: &[]Label, fqdn: bool): Name ! ProtoErr;
    fn fromWireBytes(wire: &[]u8): Name ! ProtoErr;
    fn fromIpv4Reverse(octets: [4]u8): Name ! ProtoErr;
    fn fromIpv6Reverse(octets: [16]u8): Name ! ProtoErr;
    fn numLabels(): usize;
    fn wireLen(): usize;
    fn isEmpty(): bool;
    fn isRoot(): bool;
    fn isFqdn(): bool;
    fn setFqdn(_: auto, fqdn: bool);
    fn isWildcard(): bool;
    fn isLocalhost(): bool;
    fn labelBytesAt(idx: usize): (&[]u8)?;
    fn labelAt(idx: usize): Label?;
    fn iter(): NameLabelIter;
    fn appendLabel(_: auto, label: Label): void ! ProtoErr;
    fn appendLabelBytes(_: auto, bytes: &[]u8): void ! ProtoErr;
    fn prependLabel(_: auto, label: Label): void ! ProtoErr;
    fn appendName(_: auto, other: Name): void ! ProtoErr;
    fn appendDomain(other: Name): Name ! ProtoErr;
    fn baseName(): Name;
    fn trimTo(num_labels: usize): Name;
    fn intoWildcard(): Name ! ProtoErr;
    fn prependWildcard(): Name ! ProtoErr;
    fn zoneOf(other: Name): bool;
    fn isStrictParentOf(child: Name): bool;
    fn toLowercase(): Name;
    fn toLower(): LowerName;
    fn eqIgnoreCase(other: Name): bool;
    fn equals(other: Name): bool;
    fn eqExact(other: Name): bool;
    fn cmpCanonical(other: Name): i32;
    fn hashIgnoreCase(): u64;
    fn suffixWireInto(start_label: usize, dst: []u8, canonical: bool): &[]u8 ! ProtoErr;
    fn toWireBuf(dst: []u8, canonical: bool): &[]u8 ! ProtoErr;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn emitAsCanonical(encoder: &mut BinEncoder, canonical: bool): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder): Name ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn formatWithoutTrailingDotInto(dst: []u8): &[]u8 ! ProtoErr;
}

export class LowerName {
    name: Name,
    fn from(name: Name): LowerName;
    fn fromName(name: Name): LowerName;
    fn fromStr(s: &[]u8): LowerName ! ProtoErr;
    fn root(): LowerName;
    fn asName(): Name;
    fn numLabels(): usize;
    fn wireLen(): usize;
    fn isRoot(): bool;
    fn isWildcard(): bool;
    fn isFqdn(): bool;
    fn baseName(): LowerName;
    fn trimTo(num_labels: usize): LowerName;
    fn zoneOf(other: LowerName): bool;
    fn equals(other: LowerName): bool;
    fn cmpCanonical(other: LowerName): i32;
    fn hash(): u64;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder): LowerName ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
}

export enum DomainUsage {
    Global = 0,
    Localhost = 1,
    LocalMdns = 2,
    Invalid = 3,
    Test = 4,
    Example = 5,
    Onion = 6,
    ReverseIpv4 = 7,
    ReverseIpv6 = 8,
    PrivateArpa = 9
}

export fn isIpv4ReverseName(name: Name): bool;
export fn isIpv6ReverseName(name: Name): bool;
export fn isLocalhostDomain(name: Name): bool;
export fn isLocalMdnsDomain(name: Name): bool;
export fn isInvalidDomain(name: Name): bool;
export fn isTestDomain(name: Name): bool;
export fn isExampleDomain(name: Name): bool;
export fn isOnionDomain(name: Name): bool;
export fn isPrivateReverseZone(name: Name): bool;
export fn classifyDomainUsage(name: Name): DomainUsage;
export fn parseIpv4FromReverseName(name: Name): [4]u8?;
export fn parseIpv6FromReverseName(name: Name): [16]u8?;
export fn isValidHostnameLabel(label: Label): bool;
export fn labelToUnicodeInto(label: Label, dst: []u8): &[]u8 ! ProtoErr;
export fn nameToUnicodeInto(name: Name, dst: []u8): &[]u8 ! ProtoErr;
export enum DNSClass {
    IN,
    CH,
    HS,
    NONE,
    ANY,
    OPT,
    Unknown
}

export enum RecordType {
    A,
    AAAA,
    ANAME,
    ANY,
    AXFR,
    CAA,
    CDS,
    CDNSKEY,
    CNAME,
    CSYNC,
    DNSKEY,
    DS,
    HINFO,
    HTTPS,
    IXFR,
    KEY,
    MX,
    NAPTR,
    NS,
    NSEC,
    NSEC3,
    NSEC3PARAM,
    NULL,
    OPENPGPKEY,
    OPT,
    PTR,
    RRSIG,
    SIG,
    SOA,
    SRV,
    SSHFP,
    SVCB,
    TLSA,
    TSIG,
    TXT,
    Unknown,
    ZERO
}

export class RrKey {
    name: LowerName,
    record_type: RecordType,
    fn init(name: LowerName, record_type: RecordType): RrKey;
    fn fromName(name: Name, record_type: RecordType): RrKey;
    fn getName(): LowerName;
    fn getRecordType(): RecordType;
    fn equals(other: RrKey): bool;
    fn cmp(other: RrKey): i32;
    fn hash(): u64;
}

export class TypeBitMap {
    types: [MAX_TYPE_BITMAP_TYPES]RecordType,
    count: u16,
    fn empty(): TypeBitMap;
    fn fromSlice(slice: &[]RecordType): TypeBitMap ! ProtoErr;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]RecordType;
    fn contains(rt: RecordType): bool;
    fn insert(_: auto, rt: RecordType): void ! ProtoErr;
    fn remove(_: auto, rt: RecordType): bool;
    fn equals(other: TypeBitMap): bool;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder, rdata_len: usize): TypeBitMap ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
}

export fn recordTypeRfc(rt: RecordType): u16;
export fn recordTypeAllowsRdataCompression(rt: RecordType): bool;
export fn recordTypeNeedsAdditionalSection(rt: RecordType): bool;
export fn dnsClassIsInternet(cls: DNSClass): bool;
export fn dnsClassOptPayloadSize(cls: DNSClass): u16?;
export class TypeBitMapIter {
    map: TypeBitMap,
    idx: usize,
    fn init(map: TypeBitMap): TypeBitMapIter;
    fn next(_: auto): RecordType?;
    fn remaining(): usize;
}

export fn typeBitMapUnion(a: TypeBitMap, b: TypeBitMap): TypeBitMap ! ProtoErr;
export fn typeBitMapIntersection(a: TypeBitMap, b: TypeBitMap): TypeBitMap ! ProtoErr;
export fn typeBitMapDifference(a: TypeBitMap, b: TypeBitMap): TypeBitMap ! ProtoErr;
export fn typeBitMapIsSubset(subset: TypeBitMap, superset: TypeBitMap): bool;
export fn fmtI32Into(dst: []u8, start_pos: usize, val: i32): usize;
export fn formatCharStringInto(dst: []u8, start_pos: usize, data: &[]u8): usize ! ProtoErr;
export fn parseIpv4Bytes(text: &[]u8): [4]u8 ! ProtoErr;
export fn formatIpv4BytesInto(dst: []u8, octets: [4]u8): &[]u8 ! ProtoErr;
export fn parseIpv6Bytes(text: &[]u8): [16]u8 ! ProtoErr;
export fn formatIpv6BytesInto(dst: []u8, octets: [16]u8): &[]u8 ! ProtoErr;
export class A {
    octets: [4]u8,
    fn init(a: u8, b: u8, c: u8, d: u8): A;
    fn fromOctets(octets: [4]u8): A;
    fn fromIpv4(addr: Ipv4Addr): A;
    fn parse(text: &[]u8): A ! ProtoErr;
    fn toIpv4(): Ipv4Addr;
    fn asOctets(): [4]u8;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder): A ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: A): bool;
    fn cmp(other: A): i32;
}

export class AAAA {
    octets: [16]u8,
    fn fromOctets(octets: [16]u8): AAAA;
    fn fromSegments(segs: [8]u16): AAAA;
    fn fromIpv6(addr: Ipv6Addr): AAAA;
    fn parse(text: &[]u8): AAAA ! ProtoErr;
    fn toSegments(): [8]u16;
    fn toIpv6(): Ipv6Addr;
    fn asOctets(): [16]u8;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder): AAAA ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: AAAA): bool;
    fn cmp(other: AAAA): i32;
}

export class ANAME {
    name: Name,
    fn init(name: Name): ANAME;
    fn getName(): Name;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder): ANAME ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: ANAME): bool;
    fn cmp(other: ANAME): i32;
}

export class CNAME {
    name: Name,
    fn init(name: Name): CNAME;
    fn getName(): Name;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder): CNAME ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: CNAME): bool;
    fn cmp(other: CNAME): i32;
}

export class NS {
    name: Name,
    fn init(name: Name): NS;
    fn getName(): Name;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder): NS ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: NS): bool;
    fn cmp(other: NS): i32;
}

export class PTR {
    name: Name,
    fn init(name: Name): PTR;
    fn getName(): Name;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder): PTR ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: PTR): bool;
    fn cmp(other: PTR): i32;
}

export class MX {
    preference: u16,
    exchange: Name,
    fn init(preference: u16, exchange: Name): MX;
    fn getPreference(): u16;
    fn getExchange(): Name;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder): MX ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: MX): bool;
    fn cmp(other: MX): i32;
}

export class SOA {
    mname: Name,
    rname: Name,
    serial: u32,
    refresh: i32,
    retry: i32,
    expire: i32,
    minimum: u32,
    fn init(mname: Name, rname: Name, serial: u32, refresh: i32, retry: i32, expire: i32, minimum: u32): SOA;
    fn getMname(): Name;
    fn getRname(): Name;
    fn getSerial(): u32;
    fn getRefresh(): i32;
    fn getRetry(): i32;
    fn getExpire(): i32;
    fn getMinimum(): u32;
    fn incrementSerial(_: auto);
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder): SOA ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: SOA): bool;
    fn cmp(other: SOA): i32;
}

export class SRV {
    priority: u16,
    weight: u16,
    port: u16,
    target: Name,
    fn init(priority: u16, weight: u16, port: u16, target: Name): SRV;
    fn getPriority(): u16;
    fn getWeight(): u16;
    fn getPort(): u16;
    fn getTarget(): Name;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder): SRV ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: SRV): bool;
    fn cmp(other: SRV): i32;
}

export class TXT {
    txt_data: std.ArrayListUnmanaged([]u8),
    fn empty(): TXT;
    fn fromStrings(alloc: std.mem.Allocator, strings: &[]&[]u8): TXT ! ProtoErr;
    fn fromBytes(alloc: std.mem.Allocator, data: &[]u8): TXT ! ProtoErr;
    fn pushSegment(_: auto, alloc: std.mem.Allocator, seg: &[]u8): void ! ProtoErr;
    fn pushAutoSplit(_: auto, alloc: std.mem.Allocator, data: &[]u8): void ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): TXT ! ProtoErr;
    fn segmentCount(): usize;
    fn segmentAt(idx: usize): (&[]u8)?;
    fn concatAlloc(alloc: std.mem.Allocator): []u8 ! ProtoErr;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): TXT ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: TXT): bool;
    fn cmp(other: TXT): i32;
}

export class NULL {
    anything: []u8,
    owned: bool,
    fn empty(): NULL;
    fn init(alloc: std.mem.Allocator, data: &[]u8): NULL ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): NULL ! ProtoErr;
    fn asBytes(): &[]u8;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): NULL ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: NULL): bool;
    fn cmp(other: NULL): i32;
}

export class HINFO {
    cpu: []u8,
    os: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, cpu: &[]u8, os: &[]u8): HINFO ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): HINFO ! ProtoErr;
    fn getCpu(): &[]u8;
    fn getOs(): &[]u8;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): HINFO ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: HINFO): bool;
    fn cmp(other: HINFO): i32;
}

export class OPENPGPKEY {
    public_key: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, key_bytes: &[]u8): OPENPGPKEY ! ProtoErr;
    fn fromBase64(alloc: std.mem.Allocator, b64: &[]u8): OPENPGPKEY ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): OPENPGPKEY ! ProtoErr;
    fn asBytes(): &[]u8;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): OPENPGPKEY ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: OPENPGPKEY): bool;
    fn cmp(other: OPENPGPKEY): i32;
}

export fn ipv4IsPrivate(a: A): bool;
export fn ipv4IsLoopback(a: A): bool;
export fn ipv4IsLinkLocal(a: A): bool;
export fn ipv4IsMulticast(a: A): bool;
export fn ipv4IsDocumentation(a: A): bool;
export fn ipv6IsUniqueLocal(a: AAAA): bool;
export fn ipv6IsLinkLocal(a: AAAA): bool;
export fn ipv6IsMulticast(a: AAAA): bool;
export fn ipv6IsDocumentation(a: AAAA): bool;
export fn mxIsNullMx(mx: MX): bool;
export fn sortMxByPreference(records: []MX);
export fn sortSrvRecords(records: []SRV);
export fn selectSrvWeighted(records: &[]SRV, rand_u32: u32): SRV?;
export fn soaNegativeCacheTtl(soa: SOA, rr_ttl: u32): u32;
export fn soaTimersAreSane(soa: SOA): bool;
export class DnsSdAttr {
    key: &[]u8,
    value: (&[]u8)?,
    fn parseSegment(seg: &[]u8): DnsSdAttr?;
    fn isBooleanFlag(): bool;
}

export fn txtLookupDnsSdAttr(txt: &TXT, target_key: &[]u8): DnsSdAttr?;
export enum CaaProperty {
    Issue = 0,
    IssueWild = 1,
    Iodef = 2,
    Unknown = 3
}

export class CAA {
    issuer_critical: bool,
    tag: []u8,
    value: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, issuer_critical: bool, tag: &[]u8, value: &[]u8): CAA ! ProtoErr;
    fn newIssue(alloc: std.mem.Allocator, issuer_critical: bool, value: &[]u8): CAA ! ProtoErr;
    fn newIssueWild(alloc: std.mem.Allocator, issuer_critical: bool, value: &[]u8): CAA ! ProtoErr;
    fn newIodef(alloc: std.mem.Allocator, issuer_critical: bool, url: &[]u8): CAA ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): CAA ! ProtoErr;
    fn isIssuerCritical(): bool;
    fn getTag(): &[]u8;
    fn getValue(): &[]u8;
    fn property(): CaaProperty;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): CAA ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: CAA): bool;
    fn cmp(other: CAA): i32;
}

export class CSYNC {
    soa_serial: u32,
    immediate: bool,
    soa_minimum: bool,
    type_bit_maps: TypeBitMap,
    fn init(soa_serial: u32, immediate: bool, soa_minimum: bool, types: TypeBitMap): CSYNC;
    fn getSoaSerial(): u32;
    fn isImmediate(): bool;
    fn isSoaMinimum(): bool;
    fn getTypeBitMaps(): TypeBitMap;
    fn flags(): u16;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder, rdata_len: usize): CSYNC ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: CSYNC): bool;
    fn cmp(other: CSYNC): i32;
}

export class NAPTR {
    order: u16,
    preference: u16,
    flags: []u8,
    services: []u8,
    regexp: []u8,
    replacement: Name,
    owned: bool,
    fn init(alloc: std.mem.Allocator, order: u16, preference: u16, flags: &[]u8, services: &[]u8, regexp: &[]u8, replacement: Name): NAPTR ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): NAPTR ! ProtoErr;
    fn getOrder(): u16;
    fn getPreference(): u16;
    fn getFlags(): &[]u8;
    fn getServices(): &[]u8;
    fn getRegexp(): &[]u8;
    fn getReplacement(): Name;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): NAPTR ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: NAPTR): bool;
    fn cmp(other: NAPTR): i32;
}

export enum SshfpAlgorithm {
    RSA,
    DSA,
    ECDSA,
    Ed25519,
    Ed448,
    Unassigned
}

export enum SshfpFingerprintType {
    Sha1,
    Sha256,
    Unassigned
}

export class SSHFP {
    algorithm: SshfpAlgorithm,
    fingerprint_type: SshfpFingerprintType,
    fingerprint: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, algorithm: SshfpAlgorithm, fingerprint_type: SshfpFingerprintType, fingerprint: &[]u8): SSHFP ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): SSHFP ! ProtoErr;
    fn getAlgorithm(): SshfpAlgorithm;
    fn getFingerprintType(): SshfpFingerprintType;
    fn getFingerprint(): &[]u8;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): SSHFP ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: SSHFP): bool;
    fn cmp(other: SSHFP): i32;
}

export enum CertUsage {
    PKIXTA,
    PKIXEE,
    DANETA,
    DANEEE,
    Private,
    Unassigned
}

export enum Selector {
    Full,
    Spki,
    Private,
    Unassigned
}

export enum Matching {
    Raw,
    Sha256,
    Sha512,
    Private,
    Unassigned
}

export class TLSA {
    cert_usage: CertUsage,
    selector: Selector,
    matching: Matching,
    cert_data: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, cert_usage: CertUsage, selector: Selector, matching: Matching, cert_data: &[]u8): TLSA ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): TLSA ! ProtoErr;
    fn getCertUsage(): CertUsage;
    fn getSelector(): Selector;
    fn getMatching(): Matching;
    fn getCertData(): &[]u8;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): TLSA ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: TLSA): bool;
    fn cmp(other: TLSA): i32;
}

export enum EdnsCode {
    Zero,
    NSID,
    DAU,
    DHU,
    N3U,
    Subnet,
    Expire,
    Cookie,
    Keepalive,
    Padding,
    Chain,
    ExtendedDnsError,
    Unknown
}

export class ClientSubnet {
    family: u16,
    source_prefix: u8,
    scope_prefix: u8,
    addr: [16]u8,
    fn initV4(ipv4: [4]u8, source_prefix: u8, scope_prefix: u8): ClientSubnet ! ProtoErr;
    fn initV6(ipv6: [16]u8, source_prefix: u8, scope_prefix: u8): ClientSubnet ! ProtoErr;
    fn wireAddrLen(): usize;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder, len: usize): ClientSubnet ! ProtoErr;
}

export class EdnsOption {
    code: EdnsCode,
    data: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, code: EdnsCode, data: &[]u8): EdnsOption ! ProtoErr;
    fn fromClientSubnet(alloc: std.mem.Allocator, ecs: ClientSubnet): EdnsOption ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): EdnsOption ! ProtoErr;
    fn getCode(): EdnsCode;
    fn asBytes(): &[]u8;
    fn asClientSubnet(): ClientSubnet ! ProtoErr;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder): EdnsOption ! ProtoErr;
    fn equals(other: EdnsOption): bool;
}

export class OPT {
    options: std.ArrayListUnmanaged(EdnsOption),
    fn empty(): OPT;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): OPT ! ProtoErr;
    fn len(): usize;
    fn isEmpty(): bool;
    fn insert(_: auto, alloc: std.mem.Allocator, opt: EdnsOption): void ! ProtoErr;
    fn get(code: EdnsCode): EdnsOption?;
    fn remove(_: auto, alloc: std.mem.Allocator, code: EdnsCode): bool;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): OPT ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: OPT): bool;
}

export enum SvcParamKey {
    Mandatory,
    Alpn,
    NoDefaultAlpn,
    Port,
    Ipv4Hint,
    EchConfigList,
    Ipv6Hint,
    DohPath,
    Unknown
}

export class SvcParam {
    key: SvcParamKey,
    value: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, key: SvcParamKey, value: &[]u8): SvcParam ! ProtoErr;
    fn port(alloc: std.mem.Allocator, p: u16): SvcParam ! ProtoErr;
    fn noDefaultAlpn(): SvcParam;
    fn alpn(alloc: std.mem.Allocator, protos: &[]&[]u8): SvcParam ! ProtoErr;
    fn ipv4Hint(alloc: std.mem.Allocator, addrs: &[][4]u8): SvcParam ! ProtoErr;
    fn ipv6Hint(alloc: std.mem.Allocator, addrs: &[][16]u8): SvcParam ! ProtoErr;
    fn echConfig(alloc: std.mem.Allocator, ech_bytes: &[]u8): SvcParam ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): SvcParam ! ProtoErr;
    fn getKey(): SvcParamKey;
    fn asBytes(): &[]u8;
    fn asPort(): u16?;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: SvcParam): bool;
}

export class SVCB {
    svc_priority: u16,
    target_name: Name,
    svc_params: std.ArrayListUnmanaged(SvcParam),
    fn init(svc_priority: u16, target_name: Name): SVCB;
    fn aliasMode(target_name: Name): SVCB;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): SVCB ! ProtoErr;
    fn getSvcPriority(): u16;
    fn getTargetName(): Name;
    fn isAliasMode(): bool;
    fn isServiceMode(): bool;
    fn paramCount(): usize;
    fn addParam(_: auto, alloc: std.mem.Allocator, param: SvcParam): void ! ProtoErr;
    fn getParam(key: SvcParamKey): SvcParam?;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): SVCB ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: SVCB): bool;
}

export class HTTPS {
    inner: SVCB,
    fn init(svcb: SVCB): HTTPS;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): HTTPS ! ProtoErr;
    fn asSvcb(): SVCB;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): HTTPS ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: HTTPS): bool;
}

export class UnknownRData {
    code: u16,
    rdata: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, code: u16, data: &[]u8): UnknownRData ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): UnknownRData ! ProtoErr;
    fn getCode(): u16;
    fn asBytes(): &[]u8;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, code: u16, decoder: &mut BinDecoder, rdata_len: usize): UnknownRData ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: UnknownRData): bool;
    fn cmp(other: UnknownRData): i32;
}

export enum EdeCode {
    Other = 0,
    UnsupportedDnskeyAlgorithm = 1,
    UnsupportedDsDigestType = 2,
    StaleAnswer = 3,
    ForgedAnswer = 4,
    DnssecIndeterminate = 5,
    DnssecBogus = 6,
    SignatureExpired = 7,
    SignatureNotYetValid = 8,
    DnskeyMissing = 9,
    RrsigsMissing = 10,
    NoZoneKeyBitSet = 11,
    NsecMissing = 12,
    CachedError = 13,
    NotReady = 14,
    Blocked = 15,
    Censored = 16,
    Filtered = 17,
    Prohibited = 18,
    StaleNxdomainAnswer = 19,
    NotAuthoritative = 20,
    NotSupported = 21,
    NoReachableAuthority = 22,
    NetworkError = 23,
    InvalidData = 24,
    SignatureExpiredBeforeValid = 25,
    TooEarly = 26,
    UnsupportedNsec3IterationsValue = 27,
    UnableToConformToPolicy = 28,
    Synthesized = 29
}

export class ExtendedDnsError {
    info_code: u16,
    extra_text: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, code: EdeCode, extra_text: &[]u8): ExtendedDnsError ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getCode(): EdeCode;
    fn getExtraText(): &[]u8;
    fn toEdnsOption(alloc: std.mem.Allocator): EdnsOption ! ProtoErr;
    fn fromEdnsOption(alloc: std.mem.Allocator, opt: EdnsOption): ExtendedDnsError ! ProtoErr;
}

export class DnsCookie {
    client: [8]u8,
    server: [32]u8,
    server_len: u8,
    fn initClientOnly(client: [8]u8): DnsCookie;
    fn initWithServer(client: [8]u8, server: &[]u8): DnsCookie ! ProtoErr;
    fn clientSlice(): &[]u8;
    fn serverSlice(): &[]u8;
    fn hasServerCookie(): bool;
    fn toEdnsOption(alloc: std.mem.Allocator): EdnsOption ! ProtoErr;
    fn fromEdnsOption(opt: EdnsOption): DnsCookie ! ProtoErr;
}

export class EdnsKeepalive {
    timeout_100ms: u16?,
    fn request(): EdnsKeepalive;
    fn withTimeout(timeout_100ms: u16): EdnsKeepalive;
    fn toEdnsOption(alloc: std.mem.Allocator): EdnsOption ! ProtoErr;
    fn fromEdnsOption(opt: EdnsOption): EdnsKeepalive ! ProtoErr;
}

export enum CaaDecision {
    Allowed = 0,
    Denied = 1,
    DeniedUnknownCritical = 2
}

export fn extractCaaIssuerDomain(value: &[]u8): &[]u8;
export fn evaluateCaaPolicy(records: &[]CAA, ca_domain: &[]u8, is_wildcard: bool): CaaDecision;
export enum Algorithm {
    RSASHA1,
    RSASHA1NSEC3SHA1,
    RSASHA256,
    RSASHA512,
    ECDSAP256SHA256,
    ECDSAP384SHA384,
    ED25519,
    Unassigned
}

export enum DigestType {
    SHA1,
    SHA256,
    SHA384,
    SHA512,
    Unassigned
}

export enum Nsec3HashAlgorithm {
    SHA1,
    Unassigned
}

export class SupportedAlgorithms {
    bits: u8,
    fn empty(): SupportedAlgorithms;
    fn all(): SupportedAlgorithms;
    fn bitFor(alg: Algorithm): u8;
    fn set(_: auto, alg: Algorithm);
    fn unset(_: auto, alg: Algorithm);
    fn has(alg: Algorithm): bool;
    fn isEmpty(): bool;
    fn len(): usize;
    fn toWireBuf(dst: []u8): &[]u8 ! ProtoErr;
    fn fromWireBytes(bytes: &[]u8): SupportedAlgorithms;
}

export enum Proof {
    Secure = 0,
    Insecure = 1,
    Bogus = 2,
    Indeterminate = 3
}

export enum KeyUsage {
    Host = 0,
    Zone = 1,
    Entity = 2,
    Reserved = 3
}

export enum KeyFormat {
    Der = 0,
    Pem = 1,
    Pkcs8 = 2
}

export fn calculateKeyTagFromRData(rdata_wire: &[]u8): u16;
export fn calculateKeyTag(flags: u16, protocol: u8, algorithm: Algorithm, public_key: &[]u8): u16;
export class PublicKeyBuf {
    algorithm: Algorithm,
    key_buf: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, algorithm: Algorithm, key_bytes: &[]u8): PublicKeyBuf ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): PublicKeyBuf ! ProtoErr;
    fn getAlgorithm(): Algorithm;
    fn publicBytes(): &[]u8;
    fn keyTag(flags: u16): u16;
    fn equals(other: PublicKeyBuf): bool;
}

export class RsaPublicKey {
    exponent: &[]u8,
    modulus: &[]u8,
    fn fromWire(wire: &[]u8): RsaPublicKey ! ProtoErr;
    fn getExponent(): &[]u8;
    fn getModulus(): &[]u8;
    fn modulusBits(): usize;
    fn emitWire(encoder: &mut BinEncoder): void ! ProtoErr;
}

export class EcPublicKey {
    algorithm: Algorithm,
    x: &[]u8,
    y: &[]u8,
    fn fromWire(algorithm: Algorithm, wire: &[]u8): EcPublicKey ! ProtoErr;
    fn getAlgorithm(): Algorithm;
    fn getX(): &[]u8;
    fn getY(): &[]u8;
    fn toSec1UncompressedInto(dst: []u8): &[]u8 ! ProtoErr;
}

export class TrustAnchor {
    pkeys: std.ArrayListUnmanaged(PublicKeyBuf),
    fn empty(): TrustAnchor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insertTrustAnchor(_: auto, alloc: std.mem.Allocator, pkey: PublicKeyBuf): void ! ProtoErr;
    fn insertRaw(_: auto, alloc: std.mem.Allocator, algorithm: Algorithm, key_bytes: &[]u8): void ! ProtoErr;
    fn containsBytes(key_bytes: &[]u8): bool;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(idx: usize): PublicKeyBuf?;
}

export class KeyPair {
    algorithm: Algorithm,
    ed25519: Ed25519KeyPair?,
    ecdsa_p256: EcdsaP256KeyPair?,
    raw_public: []u8,
    raw_private: []u8,
    owned: bool,
    fn generateEd25519(): KeyPair;
    fn fromEd25519Seed(seed: [32]u8): KeyPair ! ProtoErr;
    fn generateEcdsaP256(): KeyPair;
    fn fromRaw(alloc: std.mem.Allocator, algorithm: Algorithm, pub_bytes: &[]u8, priv_bytes: &[]u8): KeyPair ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getAlgorithm(): Algorithm;
    fn toPublicKeyWireInto(dst: []u8): &[]u8 ! ProtoErr;
    fn signAlloc(alloc: std.mem.Allocator, tbs: &[]u8): []u8 ! ProtoErr;
}

export class DerReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): DerReader;
    fn remaining(): usize;
    fn isEmpty(): bool;
    fn readByte(_: auto): u8 ! ProtoErr;
    fn readLength(_: auto): usize ! ProtoErr;
    fn readTlv(_: auto, expected_tag: u8): &[]u8 ! ProtoErr;
    fn readSequence(_: auto): DerReader ! ProtoErr;
    fn readOid(_: auto): &[]u8 ! ProtoErr;
    fn readIntegerBytes(_: auto): &[]u8 ! ProtoErr;
    fn readBitString(_: auto): &[]u8 ! ProtoErr;
    fn readOctetString(_: auto): &[]u8 ! ProtoErr;
    fn readNull(_: auto): void ! ProtoErr;
}

export fn derWriteLength(alloc: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), len: usize): void ! ProtoErr;
export fn derWriteTlv(alloc: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), tag: u8, payload: &[]u8): void ! ProtoErr;
export fn derWriteUnsignedInt(alloc: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), val: &[]u8): void ! ProtoErr;
export fn derWriteBitString(alloc: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), bits: &[]u8): void ! ProtoErr;
export fn publicKeyToSpkiDerAlloc(alloc: std.mem.Allocator, algorithm: Algorithm, dnskey_wire: &[]u8): []u8 ! ProtoErr;
export fn publicKeyFromSpkiDer(alloc: std.mem.Allocator, spki_der: &[]u8, rsa_alg_hint: Algorithm): PublicKeyBuf ! ProtoErr;
export fn encodePemAlloc(alloc: std.mem.Allocator, label: &[]u8, der_bytes: &[]u8): []u8 ! ProtoErr;
export fn decodePemAlloc(alloc: std.mem.Allocator, pem_text: &[]u8): []u8 ! ProtoErr;
export class DsTrustAnchor {
    key_tag: u16,
    algorithm: Algorithm,
    digest_type: DigestType,
    digest: [48]u8,
    digest_len: u8,
    fn rootKsk2017(): DsTrustAnchor;
    fn rootKsk2024(): DsTrustAnchor;
    fn digestSlice(): &[]u8;
}

export fn formatDnssecTimestampInto(dst: []u8, unix_secs: u32): &[]u8 ! ProtoErr;
export fn parseDnssecTimestamp(s: &[]u8): u32 ! ProtoErr;
export class DNSKEY {
    zone_key: bool,
    secure_entry_point: bool,
    revoke: bool,
    protocol: u8,
    algorithm: Algorithm,
    public_key: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, zone_key: bool, secure_entry_point: bool, revoke: bool, algorithm: Algorithm, public_key: &[]u8): DNSKEY ! ProtoErr;
    fn withFlags(alloc: std.mem.Allocator, key_flags: u16, protocol: u8, algorithm: Algorithm, public_key: &[]u8): DNSKEY ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): DNSKEY ! ProtoErr;
    fn flags(): u16;
    fn isZoneKey(): bool;
    fn isSecureEntryPoint(): bool;
    fn isRevoked(): bool;
    fn getProtocol(): u8;
    fn getAlgorithm(): Algorithm;
    fn publicKey(): &[]u8;
    fn calculateKeyTag(): u16;
    fn toDigestAlloc(alloc: std.mem.Allocator, owner_name: Name, digest_type: DigestType): []u8 ! ProtoErr;
    fn toDs(alloc: std.mem.Allocator, owner_name: Name, digest_type: DigestType): DS ! ProtoErr;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): DNSKEY ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: DNSKEY): bool;
    fn cmp(other: DNSKEY): i32;
}

export class CDNSKEY {
    flags: u16,
    protocol: u8,
    algorithm: Algorithm,
    public_key: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, flags: u16, protocol: u8, algorithm: Algorithm, public_key: &[]u8): CDNSKEY ! ProtoErr;
    fn delete(alloc: std.mem.Allocator): CDNSKEY ! ProtoErr;
    fn isDelete(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): CDNSKEY ! ProtoErr;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): CDNSKEY ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: CDNSKEY): bool;
}

export class DS {
    key_tag: u16,
    algorithm: Algorithm,
    digest_type: DigestType,
    digest: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, key_tag: u16, algorithm: Algorithm, digest_type: DigestType, digest: &[]u8): DS ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): DS ! ProtoErr;
    fn getKeyTag(): u16;
    fn getAlgorithm(): Algorithm;
    fn getDigestType(): DigestType;
    fn getDigest(): &[]u8;
    fn coversDnskey(alloc: std.mem.Allocator, owner_name: Name, dnskey: DNSKEY): bool ! ProtoErr;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): DS ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: DS): bool;
    fn cmp(other: DS): i32;
}

export class CDS {
    key_tag: u16,
    algorithm: Algorithm,
    digest_type: DigestType,
    digest: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, key_tag: u16, algorithm: Algorithm, digest_type: DigestType, digest: &[]u8): CDS ! ProtoErr;
    fn delete(alloc: std.mem.Allocator): CDS ! ProtoErr;
    fn isDelete(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): CDS ! ProtoErr;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): CDS ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: CDS): bool;
}

export class KEY {
    flags: u16,
    protocol: u8,
    algorithm: Algorithm,
    public_key: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, flags: u16, protocol: u8, algorithm: Algorithm, public_key: &[]u8): KEY ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): KEY ! ProtoErr;
    fn getFlags(): u16;
    fn getProtocol(): u8;
    fn getAlgorithm(): Algorithm;
    fn publicKey(): &[]u8;
    fn calculateKeyTag(): u16;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): KEY ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: KEY): bool;
}

export class RRSIG {
    type_covered: RecordType,
    algorithm: Algorithm,
    num_labels: u8,
    original_ttl: u32,
    sig_expiration: u32,
    sig_inception: u32,
    key_tag: u16,
    signer_name: Name,
    sig: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, type_covered: RecordType, algorithm: Algorithm, num_labels: u8, original_ttl: u32, sig_expiration: u32, sig_inception: u32, key_tag: u16, signer_name: Name, sig: &[]u8): RRSIG ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): RRSIG ! ProtoErr;
    fn getTypeCovered(): RecordType;
    fn getAlgorithm(): Algorithm;
    fn getNumLabels(): u8;
    fn getOriginalTtl(): u32;
    fn getSigExpiration(): u32;
    fn getSigInception(): u32;
    fn getKeyTag(): u16;
    fn getSignerName(): Name;
    fn getSig(): &[]u8;
    fn emitPreSig(encoder: &mut BinEncoder): void ! ProtoErr;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): RRSIG ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: RRSIG): bool;
    fn cmp(other: RRSIG): i32;
}

export enum DnskeyRole {
    NonZone = 0,
    Revoked = 1,
    Ksk = 2,
    Zsk = 3
}

export fn classifyDnskeyRole(key: &DNSKEY): DnskeyRole;
export enum RrsigWindowStatus {
    Valid = 0,
    NotYetValid = 1,
    Expired = 2,
    ExpiringSoon = 3
}

export fn evaluateRrsigWindow(rrsig: &RRSIG, now_unix: u32, margin_secs: u32): RrsigWindowStatus;
export fn rrsigRemainingSecs(rrsig: &RRSIG, now_unix: u32): u32;
export fn strongestDsDigestType(ds_list: &[]DS): DigestType?;
export fn isSig0Record(sig: &SIG): bool;
export fn encodeBase32HexInto(dst: []u8, src: &[]u8): &[]u8 ! ProtoErr;
export fn decodeBase32HexInto(dst: []u8, src: &[]u8): []u8 ! ProtoErr;
export fn decodeBase32HexAlloc(alloc: std.mem.Allocator, src: &[]u8): []u8 ! ProtoErr;
export fn nsec3Hash(algorithm: Nsec3HashAlgorithm, salt: &[]u8, iterations: u16, name: Name, out_digest: &mut [20]u8): void ! ProtoErr;
export class NSEC {
    next_domain_name: Name,
    type_bit_maps: TypeBitMap,
    fn init(next_domain_name: Name, type_bit_maps: TypeBitMap): NSEC;
    fn getNextDomainName(): Name;
    fn getTypeBitMaps(): TypeBitMap;
    fn containsType(rt: RecordType): bool;
    fn coversName(owner_name: Name, target_name: Name): bool;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder, rdata_len: usize): NSEC ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: NSEC): bool;
    fn cmp(other: NSEC): i32;
}

export class NSEC3 {
    hash_algorithm: Nsec3HashAlgorithm,
    opt_out: bool,
    iterations: u16,
    salt: []u8,
    next_hashed_owner_name: []u8,
    type_bit_maps: TypeBitMap,
    owned: bool,
    fn init(alloc: std.mem.Allocator, hash_algorithm: Nsec3HashAlgorithm, opt_out: bool, iterations: u16, salt: &[]u8, next_hashed_owner_name: &[]u8, type_bit_maps: TypeBitMap): NSEC3 ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): NSEC3 ! ProtoErr;
    fn getHashAlgorithm(): Nsec3HashAlgorithm;
    fn isOptOut(): bool;
    fn flags(): u8;
    fn getIterations(): u16;
    fn getSalt(): &[]u8;
    fn getNextHashedOwnerName(): &[]u8;
    fn getTypeBitMaps(): TypeBitMap;
    fn hashName(name: Name, out_digest: &mut [20]u8): void ! ProtoErr;
    fn coversHash(owner_hash: &[]u8, target_hash: &[]u8): bool;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): NSEC3 ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: NSEC3): bool;
}

export class NSEC3PARAM {
    hash_algorithm: Nsec3HashAlgorithm,
    opt_out: bool,
    iterations: u16,
    salt: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, hash_algorithm: Nsec3HashAlgorithm, opt_out: bool, iterations: u16, salt: &[]u8): NSEC3PARAM ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): NSEC3PARAM ! ProtoErr;
    fn getHashAlgorithm(): Nsec3HashAlgorithm;
    fn isOptOut(): bool;
    fn flags(): u8;
    fn getIterations(): u16;
    fn getSalt(): &[]u8;
    fn hashName(name: Name, out_digest: &mut [20]u8): void ! ProtoErr;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): NSEC3PARAM ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: NSEC3PARAM): bool;
}

export enum TsigAlgorithm {
    HmacMd5,
    Gss,
    HmacSha1,
    HmacSha224,
    HmacSha256,
    HmacSha256_128,
    HmacSha384,
    HmacSha384_192,
    HmacSha512,
    HmacSha512_256,
    Unknown
}

export class TSIG {
    algorithm: TsigAlgorithm,
    time: u64,
    fudge: u16,
    mac: []u8,
    oid: u16,
    error_code: u16,
    other: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, algorithm: TsigAlgorithm, time: u64, fudge: u16, mac: &[]u8, oid: u16, error_code: u16, other: &[]u8): TSIG ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): TSIG ! ProtoErr;
    fn getAlgorithm(): TsigAlgorithm;
    fn getTime(): u64;
    fn getFudge(): u16;
    fn getMac(): &[]u8;
    fn getOid(): u16;
    fn getErrorCode(): u16;
    fn getOther(): &[]u8;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder, rdata_len: usize): TSIG ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: TSIG): bool;
}

export enum DnssecRData {
    DNSKEY,
    CDNSKEY,
    DS,
    CDS,
    KEY,
    NSEC,
    NSEC3,
    NSEC3PARAM,
    RRSIG,
    SIG,
    TSIG
}

export fn nsec3IsRfc9276Compliant(n3: &NSEC3): bool;
export fn parseNsec3OwnerName(owner: Name, out_hash: &mut [20]u8): Name ! ProtoErr;
export fn buildNsec3OwnerName(hash_bytes: &[]u8, zone_origin: Name): Name ! ProtoErr;
export fn tsigErrorName(error_code: u16): &[]u8;
export fn tsigExtractServerTime(tsig: &TSIG): u64?;
export enum RData {
    A,
    AAAA,
    ANAME,
    CAA,
    CDNSKEY,
    CDS,
    CNAME,
    CSYNC,
    DNSKEY,
    DS,
    HINFO,
    HTTPS,
    KEY,
    MX,
    NAPTR,
    NS,
    NSEC,
    NSEC3,
    NSEC3PARAM,
    NULL,
    OPENPGPKEY,
    OPT,
    PTR,
    RRSIG,
    SIG,
    SOA,
    SRV,
    SSHFP,
    SVCB,
    TLSA,
    TSIG,
    TXT,
    Unknown,
    ZERO
}

export fn rdataA(a: u8, b: u8, c: u8, d: u8): RData;
export fn rdataAAAA(octets: [16]u8): RData;
export fn rdataCname(target: Name): RData;
export fn rdataNs(target: Name): RData;
export fn rdataPtr(target: Name): RData;
export fn rdataAname(target: Name): RData;
export fn rdataMx(preference: u16, exchange: Name): RData;
export fn rdataSoa(mname: Name, rname: Name, serial: u32, refresh: i32, retry: i32, expire: i32, minimum: u32): RData;
export fn rdataSrv(priority: u16, weight: u16, port: u16, target: Name): RData;
export fn rdataTxt(alloc: std.mem.Allocator, text: &[]u8): RData ! ProtoErr;
export fn extractTargetName(rd: &RData): Name?;
export fn estimateRDataWireSize(rd: &RData): usize;
export fn rdataToWireAlloc(alloc: std.mem.Allocator, rd: &RData): []u8 ! ProtoErr;
export fn rdataFromWire(alloc: std.mem.Allocator, rt: RecordType, wire: &[]u8): RData ! ProtoErr;
export fn rdataCaa(caa: CAA): RData;
export fn rdataCsync(csync: CSYNC): RData;
export fn rdataNaptr(naptr: NAPTR): RData;
export fn rdataSshfp(sshfp: SSHFP): RData;
export fn rdataTlsa(tlsa: TLSA): RData;
export fn rdataOpt(opt: OPT): RData;
export fn rdataSvcb(svcb: SVCB): RData;
export fn rdataHttps(https: HTTPS): RData;
export fn rdataDnskey(dk: DNSKEY): RData;
export fn rdataDs(ds: DS): RData;
export fn rdataRrsig(rrsig: RRSIG): RData;
export fn rdataNsec(nsec: NSEC): RData;
export fn rdataNsec3(nsec3: NSEC3): RData;
export fn rdataNsec3Param(p: NSEC3PARAM): RData;
export fn rdataTsig(tsig: TSIG): RData;
export fn rdataUnknown(u: UnknownRData): RData;
export fn isDelegationRData(rd: &RData): bool;
export fn isSingletonRData(rd: &RData): bool;
export fn rdataCanonicalHash(alloc: std.mem.Allocator, rd: &RData): u64 ! ProtoErr;
export class Record {
    name_labels: Name,
    rr_type: RecordType,
    dns_class: DNSClass,
    ttl: u32,
    rdata: RData?,
    proof: Proof,
    fn new(): Record;
    fn with(name: Name, record_type: RecordType, ttl: u32): Record;
    fn fromRdata(name: Name, ttl: u32, rdata: RData): Record;
    fn update0(name: Name, ttl: u32, record_type: RecordType): Record;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): Record ! ProtoErr;
    fn getName(): Name;
    fn getRecordType(): RecordType;
    fn getDnsClass(): DNSClass;
    fn getTtl(): u32;
    fn getProof(): Proof;
    fn data(_: auto): (&RData)?;
    fn setName(_: auto, name: Name);
    fn setRecordType(_: auto, rt: RecordType);
    fn setDnsClass(_: auto, cls: DNSClass);
    fn setTtl(_: auto, ttl: u32);
    fn setProof(_: auto, proof: Proof);
    fn setData(_: auto, alloc: std.mem.Allocator, rdata: RData?);
    fn isDnssec(): bool;
    fn isEmpty(): bool;
    fn key(): RrKey;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn emitCanonicalForSigning(encoder: &mut BinEncoder, owner_override: Name, original_ttl: u32): void ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder): Record ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
    fn equals(other: Record): bool;
    fn rdataEquals(other: Record): bool;
    fn cmpCanonical(alloc: std.mem.Allocator, other: Record): i32 ! ProtoErr;
}

export class RecordSet {
    name: Name,
    record_type: RecordType,
    dns_class: DNSClass,
    ttl: u32,
    records: std.ArrayListUnmanaged(Record),
    rrsigs: std.ArrayListUnmanaged(Record),
    serial: u32,
    fn init(name: Name, record_type: RecordType, serial: u32): RecordSet;
    fn withTtl(name: Name, record_type: RecordType, ttl: u32): RecordSet;
    fn fromRecord(alloc: std.mem.Allocator, record: Record): RecordSet ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): RecordSet ! ProtoErr;
    fn getName(): Name;
    fn getRecordType(): RecordType;
    fn getDnsClass(): DNSClass;
    fn getTtl(): u32;
    fn getSerial(): u32;
    fn setDnsClass(_: auto, cls: DNSClass);
    fn setTtl(_: auto, ttl: u32);
    fn isEmpty(): bool;
    fn len(): usize;
    fn rrsigCount(): usize;
    fn recordsSlice(): &[]Record;
    fn rrsigsSlice(): &[]Record;
    fn key(): RrKey;
    fn insert(_: auto, alloc: std.mem.Allocator, record: Record, serial: u32): bool ! ProtoErr;
    fn remove(_: auto, alloc: std.mem.Allocator, target: Record): bool;
    fn insertRrsig(_: auto, alloc: std.mem.Allocator, rrsig_rec: Record): void ! ProtoErr;
    fn clearRrsigs(_: auto, alloc: std.mem.Allocator);
    fn sortCanonical(_: auto, alloc: std.mem.Allocator): void ! ProtoErr;
    fn emitAll(encoder: &mut BinEncoder, include_rrsigs: bool): void ! ProtoErr;
}

export class RrsetEntry {
    key: RrKey,
    rrset: RecordSet,
}

export class RrsetMap {
    entries: std.ArrayListUnmanaged(RrsetEntry),
    fn empty(): RrsetMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn items(): &[]RrsetEntry;
    fn getIndex(key: RrKey): usize?;
    fn get(_: auto, key: RrKey): (&RecordSet)?;
    fn getByNameAndType(_: auto, name: Name, rt: RecordType): (&RecordSet)?;
    fn insertRecord(_: auto, alloc: std.mem.Allocator, record: Record, serial: u32): bool ! ProtoErr;
    fn totalRecordCount(): usize;
}

export fn recordDecrementTtl(rec: &mut Record, elapsed_secs: u32): bool;
export fn recordMatchesQuery(rec: &Record, qname: Name, qtype: RecordType, qclass: DNSClass): bool;
export fn applyRfc2136Update(alloc: std.mem.Allocator, map: &mut RrsetMap, update_rec: Record, serial: u32): bool ! ProtoErr;
export fn checkRfc2136Prerequisite(map: &mut RrsetMap, prereq: Record): bool;
export fn hasAnyAtName(map: &RrsetMap, owner: Name): bool;
export fn removeRrsetByKey(alloc: std.mem.Allocator, map: &mut RrsetMap, key: RrKey): bool;
export fn removeAllAtName(alloc: std.mem.Allocator, map: &mut RrsetMap, owner: Name): bool;
export fn lookupWildcardRrset(map: &mut RrsetMap, zone_origin: Name, qname: Name, qtype: RecordType): (&RecordSet)?;
export fn collectGlueRecords(alloc: std.mem.Allocator, map: &mut RrsetMap, target_name: Name): std.ArrayListUnmanaged(Record) ! ProtoErr;
export fn sortedRrsetKeysAlloc(alloc: std.mem.Allocator, map: &RrsetMap): []RrKey ! ProtoErr;
export fn serialLt(a: u32, b: u32): bool;
export fn serialLe(a: u32, b: u32): bool;
export fn serialGt(a: u32, b: u32): bool;
export fn serialGe(a: u32, b: u32): bool;
export fn isRrsigTimeValid(now_unix: u32, inception: u32, expiration: u32): bool;
export class TBS {
    data: []u8,
    owned: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asBytes(): &[]u8;
    fn fromRrsigAndRecords(alloc: std.mem.Allocator, rrsig: RRSIG, owner_name: Name, dns_class: DNSClass, records: &[]Record): TBS ! ProtoErr;
    fn fromMessageForSig0(alloc: std.mem.Allocator, message_wire: &[]u8, sig: SIG): TBS ! ProtoErr;
    fn fromMessageForTsig(alloc: std.mem.Allocator, message_wire: &[]u8, key_name: Name, tsig: TSIG, request_mac: (&[]u8)?): TBS ! ProtoErr;
}

export fn verifyDnssecSignature(algorithm: Algorithm, public_key_wire: &[]u8, tbs: &[]u8, signature: &[]u8): bool ! ProtoErr;
export class DnssecVerifier {
    max_nsec3_iterations: u16,
    fn init(): DnssecVerifier;
    fn withMaxNsec3Iterations(max_iter: u16): DnssecVerifier;
    fn verifyRrsig(alloc: std.mem.Allocator, rrsig: RRSIG, dnskey: DNSKEY, owner_name: Name, dns_class: DNSClass, records: &[]Record, now_unix: u32): Proof ! ProtoErr;
    fn verifyDsChain(alloc: std.mem.Allocator, zone_name: Name, ds_list: &[]DS, dnskeys: &[]DNSKEY): bool ! ProtoErr;
    fn verifyTrustAnchor(trust_anchor: TrustAnchor, dnskeys: &[]DNSKEY): bool;
    fn verifyNsecNxdomain(zone_name: Name, query_name: Name, nsec_records: &[]Record): Proof;
    fn verifyNsecNodata(query_name: Name, query_type: RecordType, nsec_records: &[]Record): Proof;
    fn verifyNsec3Nodata(query_name: Name, query_type: RecordType, nsec3_records: &[]Record): Proof ! ProtoErr;
    fn verifyNsec3Nxdomain(zone_name: Name, query_name: Name, nsec3_records: &[]Record): Proof ! ProtoErr;
}

export class DnssecSigner {
    signer_name: Name,
    flags: u16,
    key_tag: u16,
    fn init(signer_name: Name, keypair: KeyPair, zone_key: bool, sep: bool): DnssecSigner ! ProtoErr;
    fn getKeyTag(): u16;
    fn getSignerName(): Name;
    fn toDnskeyRecord(alloc: std.mem.Allocator, keypair: KeyPair, ttl: u32): Record ! ProtoErr;
    fn signRrset(alloc: std.mem.Allocator, keypair: KeyPair, owner_name: Name, dns_class: DNSClass, type_covered: RecordType, original_ttl: u32, inception: u32, expiration: u32, records: &[]Record): RRSIG ! ProtoErr;
}

export fn computeTsigMacInto(algorithm: TsigAlgorithm, key: &[]u8, tbs: &[]u8, out_buf: []u8): &[]u8 ! ProtoErr;
export class TsigSigner {
    key_name: Name,
    algorithm: TsigAlgorithm,
    key: []u8,
    fudge: u16,
    owned: bool,
    fn init(alloc: std.mem.Allocator, key_name: Name, algorithm: TsigAlgorithm, key: &[]u8, fudge: u16): TsigSigner ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getKeyName(): Name;
    fn getAlgorithm(): TsigAlgorithm;
    fn signMessage(alloc: std.mem.Allocator, message_wire: &[]u8, now_unix: u64, original_id: u16, request_mac: (&[]u8)?): TSIG ! ProtoErr;
    fn verifyMessage(alloc: std.mem.Allocator, message_wire: &[]u8, tsig_owner: Name, tsig: TSIG, now_unix: u64, request_mac: (&[]u8)?): bool ! ProtoErr;
}

export class ZoneOwnerEntry {
    owner: Name,
    types: TypeBitMap,
    fn init(owner: Name, types: TypeBitMap): ZoneOwnerEntry;
}

export fn buildNsecChain(alloc: std.mem.Allocator, entries_in: &[]ZoneOwnerEntry, ttl: u32): std.ArrayListUnmanaged(Record) ! ProtoErr;
export fn buildNsec3Chain(alloc: std.mem.Allocator, zone_origin: Name, entries_in: &[]ZoneOwnerEntry, salt: &[]u8, iterations: u16, opt_out: bool, ttl: u32): std.ArrayListUnmanaged(Record) ! ProtoErr;
export fn verifyTlsaCertMatch(tlsa: &TLSA, cert_or_spki_der: &[]u8): bool ! ProtoErr;
export class TsigContext {
    signer: TsigSigner,
    last_mac: [64]u8,
    last_mac_len: usize,
    message_index: usize,
    fn init(signer: TsigSigner): TsigContext;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn messageCount(): usize;
    fn lastMacSlice(): (&[]u8)?;
    fn signNext(_: auto, alloc: std.mem.Allocator, message_wire: &[]u8, now_unix: u64, original_id: u16): TSIG ! ProtoErr;
    fn verifyNext(_: auto, alloc: std.mem.Allocator, message_wire: &[]u8, tsig_owner: Name, tsig: TSIG, now_unix: u64): bool ! ProtoErr;
}

export enum TokenKind {
    Blank = 0,
    CharData = 1,
    QuotedString = 2,
    Include = 3,
    Origin = 4,
    Ttl = 5,
    At = 6,
    Eol = 7,
    Eof = 8
}

export class Token {
    kind: TokenKind,
    text: []u8,
    line: usize,
    col: usize,
    owned: bool,
    fn simple(kind: TokenKind, line: usize, col: usize): Token;
    fn withText(alloc: std.mem.Allocator, kind: TokenKind, data: &[]u8, line: usize, col: usize): Token ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asStr(): &[]u8;
    fn getKind(): TokenKind;
    fn getLine(): usize;
    fn getCol(): usize;
    fn isData(): bool;
    fn isEolOrEof(): bool;
}

export class Lexer {
    input: &[]u8,
    pos: usize,
    line: usize,
    col: usize,
    at_line_start: bool,
    paren_depth: usize,
    last_error: LexerError?,
    fn init(input: &[]u8): Lexer;
    fn getLine(): usize;
    fn getCol(): usize;
    fn getPosition(): usize;
    fn isAtEnd(): bool;
    fn getLastError(): LexerError?;
    fn peek(): u8?;
    fn peekAt(offset: usize): u8?;
    fn advance(_: auto): u8?;
    fn setError(_: auto, kind: LexerErrorKind, ch: u8): ProtoErr;
    fn readEscapeByte(_: auto): u8 ! ProtoErr;
    fn skipComment(_: auto);
    fn readQuotedString(_: auto, alloc: std.mem.Allocator, start_line: usize, start_col: usize): Token ! ProtoErr;
    fn readCharData(_: auto, alloc: std.mem.Allocator, start_line: usize, start_col: usize): Token ! ProtoErr;
    fn readDirective(_: auto, alloc: std.mem.Allocator, start_line: usize, start_col: usize): Token ! ProtoErr;
    fn nextToken(_: auto, alloc: std.mem.Allocator): Token ! ProtoErr;
    fn tokenizeAll(_: auto, alloc: std.mem.Allocator): TokenStream ! ProtoErr;
}

export class TokenStream {
    tokens: std.ArrayListUnmanaged(Token),
    cursor: usize,
    fn empty(): TokenStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn getCursor(): usize;
    fn setCursor(_: auto, idx: usize);
    fn remaining(): usize;
    fn peek(): Token?;
    fn peekAt(offset: usize): Token?;
    fn next(_: auto): Token?;
    fn skipEols(_: auto);
    fn consumeLineRest(_: auto): &[]Token;
}

export fn parseTtlDuration(s: &[]u8): u32 ! ProtoErr;
export fn parseU32Strict(s: &[]u8): u32 ! ProtoErr;
export fn parseU16Strict(s: &[]u8): u16 ! ProtoErr;
export fn parseU8Strict(s: &[]u8): u8 ! ProtoErr;
export fn parseI32Duration(s: &[]u8): i32 ! ProtoErr;
export fn formatTtlInto(dst: []u8, ttl: u32): &[]u8 ! ProtoErr;
export fn needsZoneQuoting(s: &[]u8): bool;
export fn escapeZoneTextInto(dst: []u8, src: &[]u8): &[]u8 ! ProtoErr;
export fn unescapeZoneTextInto(dst: []u8, src: &[]u8): &[]u8 ! ProtoErr;
export fn formatHumanDurationInto(dst: []u8, ttl_secs: u32): &[]u8 ! ProtoErr;
export fn parseA(tokens: &[]Token): A ! ProtoErr;
export fn parseAAAA(tokens: &[]Token): AAAA ! ProtoErr;
export fn parseNameToken(tokens: &[]Token, origin: Name?): Name ! ProtoErr;
export fn parseMX(tokens: &[]Token, origin: Name?): MX ! ProtoErr;
export fn parseSOA(tokens: &[]Token, origin: Name?): SOA ! ProtoErr;
export fn parseSRV(tokens: &[]Token, origin: Name?): SRV ! ProtoErr;
export fn parseTXT(alloc: std.mem.Allocator, tokens: &[]Token): TXT ! ProtoErr;
export fn parseHINFO(alloc: std.mem.Allocator, tokens: &[]Token): HINFO ! ProtoErr;
export fn parseOPENPGPKEY(alloc: std.mem.Allocator, tokens: &[]Token): OPENPGPKEY ! ProtoErr;
export fn parseCAA(alloc: std.mem.Allocator, tokens: &[]Token): CAA ! ProtoErr;
export fn parseCSYNC(tokens: &[]Token): CSYNC ! ProtoErr;
export fn parseNAPTR(alloc: std.mem.Allocator, tokens: &[]Token, origin: Name?): NAPTR ! ProtoErr;
export fn parseSSHFP(alloc: std.mem.Allocator, tokens: &[]Token): SSHFP ! ProtoErr;
export fn parseTLSA(alloc: std.mem.Allocator, tokens: &[]Token): TLSA ! ProtoErr;
export fn parseSVCB(alloc: std.mem.Allocator, tokens: &[]Token, origin: Name?): SVCB ! ProtoErr;
export fn parseHTTPS(alloc: std.mem.Allocator, tokens: &[]Token, origin: Name?): HTTPS ! ProtoErr;
export fn parseDNSKEY(alloc: std.mem.Allocator, tokens: &[]Token): DNSKEY ! ProtoErr;
export fn parseCDNSKEY(alloc: std.mem.Allocator, tokens: &[]Token): CDNSKEY ! ProtoErr;
export fn parseDS(alloc: std.mem.Allocator, tokens: &[]Token): DS ! ProtoErr;
export fn parseCDS(alloc: std.mem.Allocator, tokens: &[]Token): CDS ! ProtoErr;
export fn parseKEY(alloc: std.mem.Allocator, tokens: &[]Token): KEY ! ProtoErr;
export fn parseRRSIG(alloc: std.mem.Allocator, tokens: &[]Token, origin: Name?): RRSIG ! ProtoErr;
export fn parseNSEC(tokens: &[]Token, origin: Name?): NSEC ! ProtoErr;
export fn parseNSEC3(alloc: std.mem.Allocator, tokens: &[]Token): NSEC3 ! ProtoErr;
export fn parseNSEC3PARAM(alloc: std.mem.Allocator, tokens: &[]Token): NSEC3PARAM ! ProtoErr;
export fn parseRfc3597RData(alloc: std.mem.Allocator, record_type: RecordType, tokens: &[]Token): RData ! ProtoErr;
export fn parseRData(alloc: std.mem.Allocator, record_type: RecordType, tokens: &[]Token, origin: Name?): RData ! ProtoErr;
export fn parseRDataFromStr(alloc: std.mem.Allocator, record_type: RecordType, rdata_text: &[]u8, origin: Name?): RData ! ProtoErr;
export fn parseEdnsClientSubnet(cidr: &[]u8): ClientSubnet ! ProtoErr;
export enum DmarcPolicy {
    None = 0,
    Quarantine = 1,
    Reject = 2
}

export class ParsedDmarc {
    valid_version: bool,
    policy: DmarcPolicy,
    subdomain_policy: DmarcPolicy?,
    pct: u8,
    adkim_strict: bool,
    aspf_strict: bool,
    fn parse(txt_value: &[]u8): ParsedDmarc ! ProtoErr;
}

export enum SpfQualifier {
    Pass = 0,
    Fail = 1,
    SoftFail = 2,
    Neutral = 3
}

export class ParsedSpf {
    valid_version: bool,
    all_qualifier: SpfQualifier?,
    include_count: usize,
    ip4_count: usize,
    ip6_count: usize,
    mechanism_count: usize,
    fn parse(txt_value: &[]u8): ParsedSpf ! ProtoErr;
}

export class ParsedZone {
    origin: Name,
    default_ttl: u32?,
    records: RrsetMap,
    fn init(origin: Name): ParsedZone;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getOrigin(): Name;
    fn getDefaultTtl(): u32?;
    fn rrsetCount(): usize;
    fn totalRecordCount(): usize;
    fn getRrset(_: auto, name: Name, rt: RecordType): (&RecordSet)?;
    fn getSoa(_: auto): (&RecordSet)?;
}

export class ZoneValidationReport {
    has_soa: bool,
    has_ns: bool,
    cname_conflict_count: usize,
    out_of_bailiwick_count: usize,
    total_rrsets: usize,
    total_records: usize,
    fn isValid(): bool;
}

export class ZoneParser {
    origin: Name?,
    default_ttl: u32?,
    current_owner: Name?,
    current_class: DNSClass,
    serial: u32,
    last_error: ParseError?,
    fn init(origin: Name?): ZoneParser;
    fn withDefaultTtl(_: auto, ttl: u32);
    fn getLastError(): ParseError?;
    fn fail(_: auto, kind: ParseErrorKind, line: usize, col: usize, msg: &[]u8): ProtoErr;
    fn parse(_: auto, alloc: std.mem.Allocator, zone_text: &[]u8): ParsedZone ! ProtoErr;
    fn parseRecordLine(_: auto, alloc: std.mem.Allocator, stream: &mut TokenStream): Record ! ProtoErr;
}

export fn parseSingleRecord(alloc: std.mem.Allocator, line: &[]u8, origin: Name?, default_ttl: u32?): Record ! ProtoErr;
export fn validateZone(zone: &ParsedZone): ZoneValidationReport;
export fn serializeZoneAlloc(alloc: std.mem.Allocator, zone: &ParsedZone): []u8 ! ProtoErr;
export class ZoneDiff {
    old_serial: u32,
    new_serial: u32,
    added: std.ArrayListUnmanaged(Record),
    deleted: std.ArrayListUnmanaged(Record),
    fn empty(): ZoneDiff;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isEmpty(): bool;
    fn addedCount(): usize;
    fn deletedCount(): usize;
}

export fn diffZones(alloc: std.mem.Allocator, old_zone: &ParsedZone, new_zone: &ParsedZone): ZoneDiff ! ProtoErr;
export fn parseZone(alloc: std.mem.Allocator, zone_text: &[]u8, origin: Name?): ParsedZone ! ProtoErr;
export class IncludeEntry {
    filename: &[]u8,
    content: &[]u8,
    fn init(filename: &[]u8, content: &[]u8): IncludeEntry;
}

export class IncludeTable {
    entries: std.ArrayListUnmanaged(IncludeEntry),
    fn empty(): IncludeTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, filename: &[]u8, content: &[]u8): void ! ProtoErr;
    fn lookup(filename: &[]u8): (&[]u8)?;
}

export class ZoneStats {
    rrset_count: usize,
    record_count: usize,
    rrsig_count: usize,
    dnssec_rrset_count: usize,
    min_ttl: u32,
    max_ttl: u32,
    fn isSigned(): bool;
}

export fn computeZoneStats(zone: &ParsedZone): ZoneStats;
export fn parseZoneWithIncludes(alloc: std.mem.Allocator, zone_text: &[]u8, origin: Name?, includes: &IncludeTable, depth: usize): ParsedZone ! ProtoErr;
export enum MessageType {
    Query = 0,
    Response = 1
}

export enum OpCode {
    Query = 0,
    Status = 2,
    Notify = 4,
    Update = 5
}

export enum ResponseCode {
    NoError,
    FormErr,
    ServFail,
    NXDomain,
    NotImp,
    Refused,
    YXDomain,
    YXRRSet,
    NXRRSet,
    NotAuth,
    NotZone,
    BADVERS,
    BADSIG,
    BADKEY,
    BADTIME,
    BADMODE,
    BADNAME,
    BADALG,
    BADTRUNC,
    BADCOOKIE,
    Unknown
}

export class HeaderFlags {
    authoritative: bool,
    truncation: bool,
    recursion_desired: bool,
    recursion_available: bool,
    authentic_data: bool,
    checking_disabled: bool,
    fn empty(): HeaderFlags;
    fn fromBits(bits: u16): HeaderFlags;
    fn toBits(): u16;
    fn isAuthoritative(): bool;
    fn isTruncated(): bool;
    fn isRecursionDesired(): bool;
    fn isRecursionAvailable(): bool;
    fn isAuthenticData(): bool;
    fn isCheckingDisabled(): bool;
    fn anySet(): bool;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
}

export class HeaderCounts {
    queries: u16,
    answers: u16,
    authorities: u16,
    additionals: u16,
    fn zero(): HeaderCounts;
    fn init(queries: u16, answers: u16, authorities: u16, additionals: u16): HeaderCounts;
    fn totalRecords(): usize;
    fn totalEntries(): usize;
    fn isEmpty(): bool;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder): HeaderCounts ! ProtoErr;
}

export class Header {
    id: u16,
    message_type: MessageType,
    op_code: OpCode,
    authoritative: bool,
    truncation: bool,
    recursion_desired: bool,
    recursion_available: bool,
    authentic_data: bool,
    checking_disabled: bool,
    response_code: ResponseCode,
    query_count: u16,
    answer_count: u16,
    name_server_count: u16,
    additional_count: u16,
    fn new(): Header;
    fn init(id: u16, message_type: MessageType, op_code: OpCode): Header;
    fn newQuery(id: u16): Header;
    fn newDnssecQuery(id: u16): Header;
    fn newUpdate(id: u16): Header;
    fn responseFromRequest(request_header: Header): Header;
    fn errorResponseFromRequest(request_header: Header, rcode: ResponseCode): Header;
    fn getId(): u16;
    fn getMessageType(): MessageType;
    fn getOpCode(): OpCode;
    fn isAuthoritative(): bool;
    fn isTruncated(): bool;
    fn isRecursionDesired(): bool;
    fn isRecursionAvailable(): bool;
    fn isAuthenticData(): bool;
    fn isCheckingDisabled(): bool;
    fn getResponseCode(): ResponseCode;
    fn getQueryCount(): u16;
    fn getAnswerCount(): u16;
    fn getNameServerCount(): u16;
    fn getAdditionalCount(): u16;
    fn getZoneCount(): u16;
    fn getPrerequisiteCount(): u16;
    fn getUpdateCount(): u16;
    fn isQuery(): bool;
    fn isResponse(): bool;
    fn getFlags(): HeaderFlags;
    fn getCounts(): HeaderCounts;
    fn setId(_: auto, id: u16);
    fn setMessageType(_: auto, mt: MessageType);
    fn setOpCode(_: auto, op: OpCode);
    fn setAuthoritative(_: auto, aa: bool);
    fn setTruncated(_: auto, tc: bool);
    fn setRecursionDesired(_: auto, rd: bool);
    fn setRecursionAvailable(_: auto, ra: bool);
    fn setAuthenticData(_: auto, ad: bool);
    fn setCheckingDisabled(_: auto, cd: bool);
    fn setResponseCode(_: auto, rcode: ResponseCode);
    fn setQueryCount(_: auto, count: u16);
    fn setAnswerCount(_: auto, count: u16);
    fn setNameServerCount(_: auto, count: u16);
    fn setAdditionalCount(_: auto, count: u16);
    fn setFlags(_: auto, flags: HeaderFlags);
    fn setCounts(_: auto, counts: HeaderCounts);
    fn mergeExtendedRcode(_: auto, high_bits: u8);
    fn extendedRcodeHigh(): u8;
    fn encodeFlagsWord(): u16;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn toBytes(): [12]u8;
    fn read(decoder: &mut BinDecoder): Header ! ProtoErr;
    fn fromBytes(buf: &[]u8): Header ! ProtoErr;
    fn equals(other: Header): bool;
    fn matchesRequest(req: Header): bool;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
}

export fn peekMessageId(packet: &[]u8): u16 ! ProtoErr;
export fn patchMessageId(packet: []u8, new_id: u16): void ! ProtoErr;
export fn peekIsResponse(packet: &[]u8): bool ! ProtoErr;
export fn peekIsTruncated(packet: &[]u8): bool ! ProtoErr;
export fn peekBaseResponseCode(packet: &[]u8): ResponseCode ! ProtoErr;
export fn peekOpCode(packet: &[]u8): OpCode ! ProtoErr;
export fn patchTruncatedFlag(packet: []u8, truncated: bool): void ! ProtoErr;
export fn patchBaseResponseCode(packet: []u8, rcode: ResponseCode): void ! ProtoErr;
export fn patchHeaderCounts(packet: []u8, counts: HeaderCounts): void ! ProtoErr;
export fn peekHeaderCounts(packet: &[]u8): HeaderCounts ! ProtoErr;
export class HeaderValidationReport {
    valid: bool,
    reserved_z_nonzero: bool,
    query_has_ra: bool,
    query_has_aa: bool,
    query_has_rcode: bool,
    zero_queries_in_std_query: bool,
    multi_queries_in_std_query: bool,
    fn isStrictValid(): bool;
}

export fn inspectHeaderCompliance(packet: &[]u8): HeaderValidationReport ! ProtoErr;
export class HeaderBuilder {
    inner: Header,
    fn new(): HeaderBuilder;
    fn fromHeader(h: Header): HeaderBuilder;
    fn withId(id: u16): HeaderBuilder;
    fn withMessageType(mt: MessageType): HeaderBuilder;
    fn withOpCode(op: OpCode): HeaderBuilder;
    fn withAuthoritative(aa: bool): HeaderBuilder;
    fn withTruncated(tc: bool): HeaderBuilder;
    fn withRecursionDesired(rd: bool): HeaderBuilder;
    fn withRecursionAvailable(ra: bool): HeaderBuilder;
    fn withAuthenticData(ad: bool): HeaderBuilder;
    fn withCheckingDisabled(cd: bool): HeaderBuilder;
    fn withResponseCode(rcode: ResponseCode): HeaderBuilder;
    fn withCounts(counts: HeaderCounts): HeaderBuilder;
    fn build(): Header;
}

export enum ExtendedDnsErrorCode {
    Other = 0,
    UnsupportedDnskeyAlgorithm = 1,
    UnsupportedDsDigestType = 2,
    StaleAnswer = 3,
    ForgedAnswer = 4,
    DnssecIndeterminate = 5,
    DnssecBogus = 6,
    SignatureExpired = 7,
    SignatureNotYetValid = 8,
    DnskeyMissing = 9,
    RrsigsMissing = 10,
    NoZoneKeyBitSet = 11,
    NsecMissing = 12,
    CachedError = 13,
    NotReady = 14,
    Blocked = 15,
    Censored = 16,
    Filtered = 17,
    Prohibited = 18,
    StaleNxdomainAnswer = 19,
    NotAuthoritative = 20,
    NotSupported = 21,
    NoReachableAuthority = 22,
    NetworkError = 23,
    InvalidData = 24
}

export class TransactionIdGenerator {
    state: u64,
    fn init(seed: u64): TransactionIdGenerator;
    fn nextId(_: auto): u16;
    fn nextNonZeroId(_: auto): u16;
}

export class Query {
    name: Name,
    query_type: RecordType,
    query_class: DNSClass,
    mdns_unicast_response: bool,
    fn new(): Query;
    fn query(name: Name, query_type: RecordType): Query;
    fn init(name: Name, query_type: RecordType, query_class: DNSClass): Query;
    fn fromAscii(name_str: &[]u8, query_type: RecordType): Query ! ProtoErr;
    fn getName(): Name;
    fn getQueryType(): RecordType;
    fn getQueryClass(): DNSClass;
    fn isMdnsUnicastResponse(): bool;
    fn setName(_: auto, name: Name);
    fn setQueryType(_: auto, rt: RecordType);
    fn setQueryClass(_: auto, cls: DNSClass);
    fn setMdnsUnicastResponse(_: auto, qu: bool);
    fn toLower(): LowerQuery;
    fn wireLen(): usize;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder): Query ! ProtoErr;
    fn equals(other: Query): bool;
    fn exactEquals(other: Query): bool;
    fn hashValue(): u64;
    fn isZoneTransfer(): bool;
    fn isMdnsQuery(): bool;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
}

export class LowerQuery {
    name: LowerName,
    original: Query,
    fn fromQuery(q: Query): LowerQuery;
    fn query(q: Query): LowerQuery;
    fn getName(): LowerName;
    fn getOriginal(): Query;
    fn getQueryType(): RecordType;
    fn getQueryClass(): DNSClass;
    fn equals(other: LowerQuery): bool;
    fn hashValue(): u64;
    fn emit(encoder: &mut BinEncoder): void ! ProtoErr;
    fn read(decoder: &mut BinDecoder): LowerQuery ! ProtoErr;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
}

export class EdnsFlags {
    dnssec_ok: bool,
    compact_ok: bool,
    z_bits: u16,
    fn empty(): EdnsFlags;
    fn withDnssecOk(do_flag: bool): EdnsFlags;
    fn fromU16(raw: u16): EdnsFlags;
    fn toU16(): u16;
    fn isDnssecOk(): bool;
    fn isCompactOk(): bool;
    fn getReservedZ(): u16;
    fn setDnssecOk(_: auto, val: bool);
    fn setCompactOk(_: auto, val: bool);
}

export class EdnsExtendedError {
    info_code: u16,
    extra_text: []u8,
    owned: bool,
    fn init(alloc: std.mem.Allocator, info_code: u16, extra_text: &[]u8): EdnsExtendedError ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getInfoCode(): u16;
    fn getKnownCode(): ExtendedDnsErrorCode?;
    fn getExtraText(): &[]u8;
    fn toEdnsOption(alloc: std.mem.Allocator): EdnsOption ! ProtoErr;
    fn fromEdnsOption(alloc: std.mem.Allocator, opt: EdnsOption): EdnsExtendedError ! ProtoErr;
}

export class EdnsCookie {
    client_cookie: [8]u8,
    server_cookie: [32]u8,
    server_cookie_len: u8,
    fn initClientOnly(client: [8]u8): EdnsCookie;
    fn initWithServer(client: [8]u8, server: &[]u8): EdnsCookie ! ProtoErr;
    fn hasServerCookie(): bool;
    fn clientBytes(): [8]u8;
    fn serverBytes(_: auto): &[]u8;
    fn toEdnsOption(alloc: std.mem.Allocator): EdnsOption ! ProtoErr;
    fn fromEdnsOption(opt: EdnsOption): EdnsCookie ! ProtoErr;
}

export class Edns {
    rcode_high: u8,
    version: u8,
    flags: EdnsFlags,
    max_payload: u16,
    options: OPT,
    fn new(): Edns;
    fn withPayloadAndDnssec(max_payload: u16, dnssec_ok: bool): Edns;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): Edns ! ProtoErr;
    fn getRcodeHigh(): u8;
    fn getVersion(): u8;
    fn getFlags(): EdnsFlags;
    fn isDnssecOk(): bool;
    fn getMaxPayload(): u16;
    fn optionCount(): usize;
    fn hasOptions(): bool;
    fn optionsRef(_: auto): &OPT;
    fn optionsMut(_: auto): &mut OPT;
    fn setRcodeHigh(_: auto, rcode_high: u8);
    fn setVersion(_: auto, version: u8);
    fn setFlags(_: auto, flags: EdnsFlags);
    fn setDnssecOk(_: auto, do_flag: bool);
    fn setMaxPayload(_: auto, max_payload: u16);
    fn setOption(_: auto, alloc: std.mem.Allocator, option: EdnsOption): void ! ProtoErr;
    fn getOption(code: EdnsCode): EdnsOption?;
    fn removeOption(_: auto, alloc: std.mem.Allocator, code: EdnsCode): bool;
    fn setClientSubnet(_: auto, alloc: std.mem.Allocator, ecs: ClientSubnet): void ! ProtoErr;
    fn getClientSubnet(): ClientSubnet? ! ProtoErr;
    fn setCookie(_: auto, alloc: std.mem.Allocator, cookie: EdnsCookie): void ! ProtoErr;
    fn getCookie(): EdnsCookie? ! ProtoErr;
    fn setPadding(_: auto, alloc: std.mem.Allocator, pad_len: usize): void ! ProtoErr;
    fn setKeepalive(_: auto, alloc: std.mem.Allocator, timeout_100ms: u16?): void ! ProtoErr;
    fn getKeepalive(): EdnsKeepalive? ! ProtoErr;
    fn setExtendedError(_: auto, alloc: std.mem.Allocator, info_code: u16, extra_text: &[]u8): void ! ProtoErr;
    fn getExtendedError(alloc: std.mem.Allocator): EdnsExtendedError? ! ProtoErr;
    fn setNsid(_: auto, alloc: std.mem.Allocator, nsid_bytes: &[]u8): void ! ProtoErr;
    fn getNsid(): (&[]u8)?;
    fn packTtl(): u32;
    fn toRecord(alloc: std.mem.Allocator): Record ! ProtoErr;
    fn fromRecord(alloc: std.mem.Allocator, rec: &Record): Edns ! ProtoErr;
    fn emit(alloc: std.mem.Allocator, encoder: &mut BinEncoder): void ! ProtoErr;
    fn wireLen(): usize;
    fn computePaddingLen(current_len: usize, block_size: usize): usize;
    fn equals(other: Edns): bool;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
}

export enum EmitMessagePart {
    Header = 0,
    Queries = 1,
    Answers = 2,
    NameServers = 3,
    Additionals = 4,
    Edns = 5,
    Sig0 = 6,
    Complete = 7
}

export class EmitResult {
    bytes_written: usize,
    truncated: bool,
    last_part: EmitMessagePart,
    emitted_queries: u16,
    emitted_answers: u16,
    emitted_name_servers: u16,
    emitted_additionals: u16,
    fn isComplete(): bool;
    fn totalEmittedRecords(): usize;
}

export enum FinalizerKind {
    None = 0,
    Tsig = 1,
    Sig0 = 2
}

export class MessageFinalizer {
    kind: FinalizerKind,
    tsig_signer: TsigSigner?,
    fudge_secs: u16,
    now_unix: u64,
    request_mac: []u8,
    request_mac_owned: bool,
    fn none(): MessageFinalizer;
    fn withTsig(signer: TsigSigner, now_unix: u64, fudge_secs: u16): MessageFinalizer;
    fn setRequestMac(_: auto, alloc: std.mem.Allocator, mac: &[]u8): void ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn shouldFinalize(): bool;
    fn finalizeMessage(_: auto, alloc: std.mem.Allocator, message_bytes: &[]u8, original_id: u16): Record? ! ProtoErr;
}

export enum MessageVerifyStatus {
    Unauthenticated = 0,
    Verified = 1,
    InvalidSignature = 2,
    ExpiredOrSkewed = 3,
    UnknownKey = 4,
    MissingSignature = 5
}

export class MessageVerifier {
    tsig_signer: TsigSigner?,
    now_unix: u64,
    request_mac: []u8,
    request_mac_owned: bool,
    fn withTsig(signer: TsigSigner, now_unix: u64): MessageVerifier;
    fn setRequestMac(_: auto, alloc: std.mem.Allocator, mac: &[]u8): void ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn verifyTsigRecord(alloc: std.mem.Allocator, unsigned_message_bytes: &[]u8, tsig_record: &Record): MessageVerifyStatus ! ProtoErr;
}

export class MessageParts {
    header: Header,
    queries: std.ArrayListUnmanaged(Query),
    answers: std.ArrayListUnmanaged(Record),
    name_servers: std.ArrayListUnmanaged(Record),
    additionals: std.ArrayListUnmanaged(Record),
    sig0: std.ArrayListUnmanaged(Record),
    edns: Edns?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DnsMessage {
    header: Header,
    queries: std.ArrayListUnmanaged(Query),
    answers: std.ArrayListUnmanaged(Record),
    name_servers: std.ArrayListUnmanaged(Record),
    additionals: std.ArrayListUnmanaged(Record),
    sig0: std.ArrayListUnmanaged(Record),
    edns: Edns?,
    fn new(): DnsMessage;
    fn newQuery(alloc: std.mem.Allocator, id: u16, q: Query): DnsMessage ! ProtoErr;
    fn newDnssecQuery(alloc: std.mem.Allocator, id: u16, q: Query): DnsMessage ! ProtoErr;
    fn errorMsg(id: u16, op_code: OpCode, rcode: ResponseCode): DnsMessage;
    fn responseFromRequest(alloc: std.mem.Allocator, request: &DnsMessage): DnsMessage ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): DnsMessage ! ProtoErr;
    fn intoParts(_: auto): MessageParts;
    fn fromParts(parts: MessageParts): DnsMessage;
    fn getHeader(): Header;
    fn headerMut(_: auto): &mut Header;
    fn getId(): u16;
    fn getMessageType(): MessageType;
    fn getOpCode(): OpCode;
    fn isAuthoritative(): bool;
    fn isTruncated(): bool;
    fn isRecursionDesired(): bool;
    fn isRecursionAvailable(): bool;
    fn isAuthenticData(): bool;
    fn isCheckingDisabled(): bool;
    fn getResponseCode(): ResponseCode;
    fn setHeader(_: auto, h: Header);
    fn setId(_: auto, id: u16);
    fn setMessageType(_: auto, mt: MessageType);
    fn setOpCode(_: auto, op: OpCode);
    fn setAuthoritative(_: auto, aa: bool);
    fn setTruncated(_: auto, tc: bool);
    fn setRecursionDesired(_: auto, rd: bool);
    fn setRecursionAvailable(_: auto, ra: bool);
    fn setAuthenticData(_: auto, ad: bool);
    fn setCheckingDisabled(_: auto, cd: bool);
    fn setResponseCode(_: auto, rcode: ResponseCode);
    fn queriesSlice(): &[]Query;
    fn answersSlice(): &[]Record;
    fn nameServersSlice(): &[]Record;
    fn additionalsSlice(): &[]Record;
    fn sig0Slice(): &[]Record;
    fn queryCount(): usize;
    fn answerCount(): usize;
    fn nameServerCount(): usize;
    fn additionalCount(): usize;
    fn sig0Count(): usize;
    fn firstQuery(): Query?;
    fn extensions(_: auto): (&Edns)?;
    fn extensionsMut(_: auto): &mut Edns;
    fn hasEdns(): bool;
    fn maxPayload(): u16;
    fn addQuery(_: auto, alloc: std.mem.Allocator, q: Query): void ! ProtoErr;
    fn addAnswer(_: auto, alloc: std.mem.Allocator, record: Record): void ! ProtoErr;
    fn addAnswers(_: auto, alloc: std.mem.Allocator, records: &[]Record): void ! ProtoErr;
    fn addNameServer(_: auto, alloc: std.mem.Allocator, record: Record): void ! ProtoErr;
    fn addAdditional(_: auto, alloc: std.mem.Allocator, record: Record): void ! ProtoErr;
    fn addSig0(_: auto, alloc: std.mem.Allocator, record: Record): void ! ProtoErr;
    fn setEdns(_: auto, alloc: std.mem.Allocator, edns: Edns);
    fn clearEdns(_: auto, alloc: std.mem.Allocator);
    fn syncHeaderCounts(_: auto);
    fn containsAnswer(record_type: RecordType): bool;
    fn countAnswersOfType(record_type: RecordType): usize;
    fn minTtl(): u32?;
    fn isNegativeResponse(): bool;
    fn findAuthoritySoa(_: auto): (&Record)?;
    fn estimatedWireSize(): usize;
    fn emitWithFinalizer(alloc: std.mem.Allocator, encoder: &mut BinEncoder, finalizer: (&mut MessageFinalizer)?): EmitResult ! ProtoErr;
    fn emit(alloc: std.mem.Allocator, encoder: &mut BinEncoder): EmitResult ! ProtoErr;
    fn toBytes(alloc: std.mem.Allocator): []u8 ! ProtoErr;
    fn toBytesWithMaxSize(alloc: std.mem.Allocator, max_size: usize): []u8 ! ProtoErr;
    fn read(alloc: std.mem.Allocator, decoder: &mut BinDecoder): DnsMessage ! ProtoErr;
    fn fromBytes(alloc: std.mem.Allocator, data: &[]u8): DnsMessage ! ProtoErr;
    fn formatSummaryInto(dst: []u8): &[]u8 ! ProtoErr;
}

export class MessageBuilder {
    msg: DnsMessage,
    fn new(): MessageBuilder;
    fn query(id: u16): MessageBuilder;
    fn response(id: u16): MessageBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setAuthoritative(_: auto, aa: bool);
    fn setRecursionDesired(_: auto, rd: bool);
    fn setRecursionAvailable(_: auto, ra: bool);
    fn setAuthenticData(_: auto, ad: bool);
    fn setCheckingDisabled(_: auto, cd: bool);
    fn setResponseCode(_: auto, rcode: ResponseCode);
    fn addQuery(_: auto, alloc: std.mem.Allocator, q: Query): void ! ProtoErr;
    fn addAnswer(_: auto, alloc: std.mem.Allocator, rec: Record): void ! ProtoErr;
    fn addAuthority(_: auto, alloc: std.mem.Allocator, rec: Record): void ! ProtoErr;
    fn addAdditional(_: auto, alloc: std.mem.Allocator, rec: Record): void ! ProtoErr;
    fn withEdns(_: auto, alloc: std.mem.Allocator, max_payload: u16, dnssec_ok: bool);
    fn build(_: auto): DnsMessage;
}

export enum PrerequisiteKind {
    NameInUse = 0,
    NameNotInUse = 1,
    RrsetExists = 2,
    RrsetNotExists = 3,
    RrsetValueMatches = 4,
    Invalid = 5
}

export enum UpdateOpKind {
    AddToRrset = 0,
    DeleteRrset = 1,
    DeleteAllRrsets = 2,
    DeleteFromRrset = 3,
    Invalid = 4
}

export fn classifyPrerequisite(rec: &Record, zone_class: DNSClass): PrerequisiteKind;
export fn classifyUpdateOp(rec: &Record, zone_class: DNSClass): UpdateOpKind;
export class UpdateValidationResult {
    response_code: ResponseCode,
    failed_index: usize,
    failed_section: u8,
    fn ok(): UpdateValidationResult;
    fn fail(rcode: ResponseCode, section: u8, idx: usize): UpdateValidationResult;
    fn isOk(): bool;
    fn getResponseCode(): ResponseCode;
}

export class UpdateMessage {
    inner: DnsMessage,
    fn new(alloc: std.mem.Allocator, id: u16, zone_origin: Name): UpdateMessage ! ProtoErr;
    fn withClass(alloc: std.mem.Allocator, id: u16, zone_origin: Name, zone_class: DNSClass): UpdateMessage ! ProtoErr;
    fn fromMessage(msg: DnsMessage): UpdateMessage ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn intoMessage(_: auto): DnsMessage;
    fn asMessage(_: auto): &DnsMessage;
    fn asMessageMut(_: auto): &mut DnsMessage;
    fn zones(): &[]Query;
    fn prerequisites(): &[]Record;
    fn updates(): &[]Record;
    fn additionals(): &[]Record;
    fn zone(): Query?;
    fn getId(): u16;
    fn setId(_: auto, id: u16);
    fn addPrereqNameInUse(_: auto, alloc: std.mem.Allocator, name: Name): void ! ProtoErr;
    fn addPrereqNameNotInUse(_: auto, alloc: std.mem.Allocator, name: Name): void ! ProtoErr;
    fn addPrereqRrsetExists(_: auto, alloc: std.mem.Allocator, name: Name, rt: RecordType): void ! ProtoErr;
    fn addPrereqRrsetNotExists(_: auto, alloc: std.mem.Allocator, name: Name, rt: RecordType): void ! ProtoErr;
    fn addPrereqRrsetValueMatches(_: auto, alloc: std.mem.Allocator, record: Record): void ! ProtoErr;
    fn addUpdateRecord(_: auto, alloc: std.mem.Allocator, record: Record): void ! ProtoErr;
    fn addDeleteRrset(_: auto, alloc: std.mem.Allocator, name: Name, rt: RecordType): void ! ProtoErr;
    fn addDeleteAllRrsets(_: auto, alloc: std.mem.Allocator, name: Name): void ! ProtoErr;
    fn addDeleteFromRrset(_: auto, alloc: std.mem.Allocator, record: Record): void ! ProtoErr;
    fn create(alloc: std.mem.Allocator, id: u16, rrset: &RecordSet, zone_origin: Name, use_edns: bool): UpdateMessage ! ProtoErr;
    fn append(alloc: std.mem.Allocator, id: u16, rrset: &RecordSet, zone_origin: Name, must_exist: bool, use_edns: bool): UpdateMessage ! ProtoErr;
    fn compareAndSwap(alloc: std.mem.Allocator, id: u16, current: (&RecordSet)?, new_rrset: &RecordSet, zone_origin: Name, use_edns: bool): UpdateMessage ! ProtoErr;
    fn deleteByRdata(alloc: std.mem.Allocator, id: u16, rrset: &RecordSet, zone_origin: Name, use_edns: bool): UpdateMessage ! ProtoErr;
    fn deleteRrset(alloc: std.mem.Allocator, id: u16, name: Name, rt: RecordType, zone_origin: Name, zone_class: DNSClass, use_edns: bool): UpdateMessage ! ProtoErr;
    fn deleteAll(alloc: std.mem.Allocator, id: u16, name: Name, zone_origin: Name, zone_class: DNSClass, use_edns: bool): UpdateMessage ! ProtoErr;
    fn validate(): UpdateValidationResult;
    fn applyToZone(alloc: std.mem.Allocator, zone_map: &mut RrsetMap, serial: u32): ResponseCode ! ProtoErr;
    fn emitWithFinalizer(alloc: std.mem.Allocator, encoder: &mut BinEncoder, finalizer: (&mut MessageFinalizer)?): EmitResult ! ProtoErr;
    fn toBytes(alloc: std.mem.Allocator): []u8 ! ProtoErr;
    fn fromBytes(alloc: std.mem.Allocator, data: &[]u8): UpdateMessage ! ProtoErr;
}

export enum NotifyState {
    Pending = 0,
    Sent = 1,
    Acknowledged = 2,
    Refused = 3,
    TimedOut = 4
}

export class NotifyMessage {
    fn buildRequest(alloc: std.mem.Allocator, id: u16, zone_origin: Name, zone_class: DNSClass, soa_hint: (&Record)?): DnsMessage ! ProtoErr;
    fn buildAck(alloc: std.mem.Allocator, request: &DnsMessage, rcode: ResponseCode): DnsMessage ! ProtoErr;
    fn validateRequest(msg: &DnsMessage): Name ! ProtoErr;
    fn extractHintSerial(msg: &DnsMessage): u32?;
    fn shouldTriggerTransfer(msg: &DnsMessage, local_serial: u32): bool;
}

export class NotifyTarget {
    secondary_addr: DnsAddr,
    zone_origin: Name,
    serial: u32,
    txid: u16,
    state: NotifyState,
    attempts: u32,
    max_retries: u32,
    retry_interval_ms: u64,
    next_send_at_ms: u64,
    fn init(secondary_addr: DnsAddr, zone_origin: Name, serial: u32): NotifyTarget;
    fn isDueAt(now_ms: u64): bool;
    fn markSent(_: auto, txid: u16, now_ms: u64);
    fn handleAck(_: auto, rcode: ResponseCode);
    fn checkTimeout(_: auto, now_ms: u64): bool;
}

export class NotifyTracker {
    targets: std.ArrayListUnmanaged(NotifyTarget),
    next_txid: u16,
    fn empty(): NotifyTracker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn addTarget(_: auto, alloc: std.mem.Allocator, target: NotifyTarget): void ! ProtoErr;
    fn pollDueTargets(_: auto, alloc: std.mem.Allocator, now_ms: u64, out_indices: &mut std.ArrayListUnmanaged(usize)): usize ! ProtoErr;
    fn recordAck(_: auto, peer_addr: DnsAddr, txid: u16, rcode: ResponseCode): bool;
    fn acknowledgedCount(): usize;
}

export class TsigKeyEntry {
    key_name: LowerName,
    original_name: Name,
    algorithm: TsigAlgorithm,
    secret: []u8,
    owned: bool,
    valid_from_unix: u64,
    valid_until_unix: u64,
    fn init(alloc: std.mem.Allocator, name: Name, algorithm: TsigAlgorithm, secret: &[]u8, valid_from_unix: u64, valid_until_unix: u64): TsigKeyEntry ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isActiveAt(now_unix: u64): bool;
    fn toSigner(alloc: std.mem.Allocator): TsigSigner ! ProtoErr;
}

export class TsigKeyRing {
    keys: std.ArrayListUnmanaged(TsigKeyEntry),
    fn empty(): TsigKeyRing;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn addKey(_: auto, alloc: std.mem.Allocator, entry: TsigKeyEntry): void ! ProtoErr;
    fn findActive(_: auto, name: Name, now_unix: u64): (&TsigKeyEntry)?;
    fn pruneExpired(_: auto, alloc: std.mem.Allocator, now_unix: u64): usize;
}

export class CatalogZoneMember {
    unique_id: [64]u8,
    unique_id_len: usize,
    member_zone: Name,
    fn getUniqueId(_: auto): &[]u8;
    fn getMemberZone(): Name;
}

export class CatalogZone {
    catalog_origin: Name,
    version_valid: bool,
    members: std.ArrayListUnmanaged(CatalogZoneMember),
    fn init(catalog_origin: Name): CatalogZone;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getOrigin(): Name;
    fn isVersionValid(): bool;
    fn memberCount(): usize;
    fn membersSlice(): &[]CatalogZoneMember;
    fn computeMemberIdInto(member_zone: Name, dst: []u8): &[]u8 ! ProtoErr;
    fn parseFromRecords(_: auto, alloc: std.mem.Allocator, records: &[]Record): usize ! ProtoErr;
}

export enum Protocol {
    Udp = 0,
    Tcp = 1,
    Tls = 2,
    Https = 3,
    Quic = 4,
    Mdns = 5
}

export enum IpFamily {
    V4 = 4,
    V6 = 6
}

export class DnsAddr {
    family: IpFamily,
    octets: [16]u8,
    port: u16,
    fn initV4(a: u8, b: u8, c: u8, d: u8, port: u16): DnsAddr;
    fn fromV4Bytes(bytes: [4]u8, port: u16): DnsAddr;
    fn initV6(bytes: [16]u8, port: u16): DnsAddr;
    fn localhostV4(port: u16): DnsAddr;
    fn localhostV6(port: u16): DnsAddr;
    fn unspecifiedV4(port: u16): DnsAddr;
    fn unspecifiedV6(port: u16): DnsAddr;
    fn mdnsV4(): DnsAddr;
    fn mdnsV6(): DnsAddr;
    fn isV4(): bool;
    fn isV6(): bool;
    fn getPort(): u16;
    fn setPort(_: auto, port: u16);
    fn v4Bytes(): [4]u8;
    fn v6Bytes(): [16]u8;
    fn isMulticast(): bool;
    fn isLoopback(): bool;
    fn equals(other: DnsAddr): bool;
    fn formatInto(dst: []u8): &[]u8 ! ProtoErr;
}

export class SerialMessage {
    message: []u8,
    owned: bool,
    addr: DnsAddr,
    fn init(alloc: std.mem.Allocator, raw_bytes: &[]u8, addr: DnsAddr): SerialMessage ! ProtoErr;
    fn fromOwned(raw_bytes: []u8, addr: DnsAddr): SerialMessage;
    fn fromMessage(alloc: std.mem.Allocator, msg: &DnsMessage, addr: DnsAddr): SerialMessage ! ProtoErr;
    fn fromMessageWithMaxSize(alloc: std.mem.Allocator, msg: &DnsMessage, max_size: usize, addr: DnsAddr): SerialMessage ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): SerialMessage ! ProtoErr;
    fn bytes(): &[]u8;
    fn bytesMut(_: auto): []u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn getAddr(): DnsAddr;
    fn setAddr(_: auto, addr: DnsAddr);
    fn peekId(): u16 ! ProtoErr;
    fn setId(_: auto, new_id: u16): void ! ProtoErr;
    fn isResponse(): bool ! ProtoErr;
    fn isTruncated(): bool ! ProtoErr;
    fn peekRcode(): ResponseCode ! ProtoErr;
    fn toMessage(alloc: std.mem.Allocator): DnsMessage ! ProtoErr;
    fn intoBytes(_: auto): []u8;
    fn equals(other: SerialMessage): bool;
}

export class DnsRequestOptions {
    expects_multiple_responses: bool,
    use_edns: bool,
    edns_set_dnssec_ok: bool,
    edns_max_payload: u16,
    case_randomization: bool,
    recursion_desired: bool,
    checking_disabled: bool,
    fn defaultOptions(): DnsRequestOptions;
    fn dnssec(): DnsRequestOptions;
    fn zoneTransfer(): DnsRequestOptions;
    fn mdns(multi: bool): DnsRequestOptions;
}

export class DnsRequest {
    message: DnsMessage,
    options: DnsRequestOptions,
    original_query: Query?,
    created_at_ms: u64,
    attempt_count: u32,
    fn init(msg: DnsMessage, options: DnsRequestOptions): DnsRequest;
    fn fromQuery(alloc: std.mem.Allocator, id: u16, q: Query, options: DnsRequestOptions): DnsRequest ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): DnsRequest ! ProtoErr;
    fn getMessage(_: auto): &DnsMessage;
    fn messageMut(_: auto): &mut DnsMessage;
    fn getOptions(): DnsRequestOptions;
    fn setOptions(_: auto, opts: DnsRequestOptions);
    fn getOriginalQuery(): Query?;
    fn getId(): u16;
    fn setId(_: auto, id: u16);
    fn getCreatedAtMs(): u64;
    fn setCreatedAtMs(_: auto, ts_ms: u64);
    fn getAttemptCount(): u32;
    fn incrementAttempt(_: auto);
    fn prepareForSend(_: auto, alloc: std.mem.Allocator);
    fn toSerialMessage(_: auto, alloc: std.mem.Allocator, target_addr: DnsAddr): SerialMessage ! ProtoErr;
    fn intoMessage(_: auto): DnsMessage;
}

export class DnsResponse {
    message: DnsMessage,
    buffer: []u8,
    buffer_owned: bool,
    from_addr: DnsAddr,
    protocol: Protocol,
    rtt_ms: u64,
    fn fromMessageAndBuffer(alloc: std.mem.Allocator, msg: DnsMessage, wire_bytes: &[]u8, from_addr: DnsAddr, protocol: Protocol): DnsResponse ! ProtoErr;
    fn fromMessage(alloc: std.mem.Allocator, msg: DnsMessage, from_addr: DnsAddr, protocol: Protocol): DnsResponse ! ProtoErr;
    fn fromBuffer(alloc: std.mem.Allocator, wire_bytes: &[]u8, from_addr: DnsAddr, protocol: Protocol): DnsResponse ! ProtoErr;
    fn fromSerialMessage(alloc: std.mem.Allocator, serial: &SerialMessage, protocol: Protocol): DnsResponse ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): DnsResponse ! ProtoErr;
    fn getMessage(_: auto): &DnsMessage;
    fn messageMut(_: auto): &mut DnsMessage;
    fn asBuffer(): &[]u8;
    fn getFromAddr(): DnsAddr;
    fn getProtocol(): Protocol;
    fn getRttMs(): u64;
    fn setRttMs(_: auto, rtt_ms: u64);
    fn getHeader(): Header;
    fn getId(): u16;
    fn getResponseCode(): ResponseCode;
    fn isTruncated(): bool;
    fn isAuthoritative(): bool;
    fn isAuthenticData(): bool;
    fn isNxDomain(): bool;
    fn isNoError(): bool;
    fn isNegative(): bool;
    fn queries(): &[]Query;
    fn answers(): &[]Record;
    fn nameServers(): &[]Record;
    fn additionals(): &[]Record;
    fn answerCount(): usize;
    fn minTtl(): u32?;
    fn containsAnswer(rt: RecordType): bool;
    fn validateAgainstRequest(req: &DnsRequest): bool;
    fn intoMessage(_: auto, alloc: std.mem.Allocator): DnsMessage;
}

export class DnsResponseStream {
    items: std.ArrayListUnmanaged(DnsResponse),
    cursor: usize,
    closed: bool,
    terminal_error: ProtoErr?,
    fn empty(): DnsResponseStream;
    fn fromSingle(alloc: std.mem.Allocator, resp: DnsResponse): DnsResponseStream ! ProtoErr;
    fn fromError(err_val: ProtoErr): DnsResponseStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, resp: DnsResponse): void ! ProtoErr;
    fn setError(_: auto, err_val: ProtoErr);
    fn finish(_: auto);
    fn isClosed(): bool;
    fn remaining(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): DnsResponse? ! ProtoErr;
    fn firstAnswer(_: auto, alloc: std.mem.Allocator): DnsResponse ! ProtoErr;
}

export class FirstAnswer {
    fn resolve(alloc: std.mem.Allocator, stream: &mut DnsResponseStream): DnsResponse ! ProtoErr;
}

export class SendMetrics {
    requests_sent: u64,
    responses_received: u64,
    errors_total: u64,
    truncated_responses: u64,
    retries_total: u64,
    bytes_sent: u64,
    bytes_received: u64,
    fn zero(): SendMetrics;
    fn recordSend(_: auto, wire_len: usize);
    fn recordResponse(_: auto, wire_len: usize, truncated: bool);
    fn recordError(_: auto);
    fn recordRetry(_: auto);
}

export class DnsRequestSender {
    remote_addr: DnsAddr,
    protocol: Protocol,
    is_shutdown: bool,
    next_id: u16,
    metrics: SendMetrics,
    canned_responses: std.ArrayListUnmanaged(DnsResponse),
    sent_requests: std.ArrayListUnmanaged(SerialMessage),
    fn init(remote_addr: DnsAddr, protocol: Protocol): DnsRequestSender;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getRemoteAddr(): DnsAddr;
    fn getProtocol(): Protocol;
    fn isShutdown(): bool;
    fn getMetrics(): SendMetrics;
    fn sentCount(): usize;
    fn shutdown(_: auto);
    fn enqueueResponse(_: auto, alloc: std.mem.Allocator, resp: DnsResponse): void ! ProtoErr;
    fn sendMessage(_: auto, alloc: std.mem.Allocator, request: &mut DnsRequest): DnsResponseStream ! ProtoErr;
}

export class DnsHandle {
    sender: DnsRequestSender,
    default_options: DnsRequestOptions,
    next_query_id: u16,
    fn init(sender: DnsRequestSender): DnsHandle;
    fn withOptions(sender: DnsRequestSender, options: DnsRequestOptions): DnsHandle;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn senderMut(_: auto): &mut DnsRequestSender;
    fn isVerifyingDnssec(): bool;
    fn getDefaultOptions(): DnsRequestOptions;
    fn setDefaultOptions(_: auto, opts: DnsRequestOptions);
    fn send(_: auto, alloc: std.mem.Allocator, request: &mut DnsRequest): DnsResponseStream ! ProtoErr;
    fn lookup(_: auto, alloc: std.mem.Allocator, query: Query, options: DnsRequestOptions): DnsResponseStream ! ProtoErr;
    fn lookupFirst(_: auto, alloc: std.mem.Allocator, query: Query, options: DnsRequestOptions): DnsResponse ! ProtoErr;
}

export enum RetryDecision {
    DoNotRetry = 0,
    RetrySameTransport = 1,
    FallbackToTcp = 2,
    RetryWithCookie = 3
}

export class RetryableError {
    fn shouldRetryErr(e: ProtoErr): bool;
    fn isFatalErr(e: ProtoErr): bool;
    fn evaluateResponse(resp: &DnsResponse, policy: RetryPolicy): RetryDecision;
    fn evaluateErr(e: ProtoErr, policy: RetryPolicy): RetryDecision;
}

export class RetryPolicy {
    max_retries: usize,
    initial_backoff_ms: u64,
    max_backoff_ms: u64,
    backoff_multiplier: u64,
    retry_on_timeout: bool,
    retry_on_io: bool,
    retry_on_servfail: bool,
    retry_on_refused: bool,
    retry_on_truncated: bool,
    retry_on_badcookie: bool,
    fn defaultPolicy(): RetryPolicy;
    fn noRetry(): RetryPolicy;
    fn aggressive(max_retries: usize): RetryPolicy;
    fn backoffForAttempt(retry_index: usize): u64;
    fn totalMaxAttempts(): usize;
}

export class RetryAttemptRecord {
    attempt_number: usize,
    backoff_before_ms: u64,
    decision: RetryDecision,
    succeeded: bool,
    response_code: ResponseCode,
    had_error: bool,
}

export class RetryExecutionReport {
    attempts: std.ArrayListUnmanaged(RetryAttemptRecord),
    total_backoff_ms: u64,
    succeeded: bool,
    fn empty(): RetryExecutionReport;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn attemptCount(): usize;
    fn totalBackoffMs(): u64;
    fn didSucceed(): bool;
    fn records(): &[]RetryAttemptRecord;
}

export class IgnoreSendError {
    fn ignore(res: void ! ProtoErr): void ! ProtoErr;
    fn wasClosed(res: void ! ProtoErr): bool;
}

export enum ExchangeState {
    Connecting = 0,
    Ready = 1,
    Draining = 2,
    Closed = 3,
    Failed = 4
}

export class PendingExchangeItem {
    token: u64,
    request: DnsRequest,
    submitted_at_ms: u64,
    deadline_ms: u64,
    completed: bool,
    response_stream: DnsResponseStream?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isExpired(now_ms: u64): bool;
}

export class DnsExchangeSend {
    token: u64,
    resolved: bool,
    stream: DnsResponseStream?,
    send_error: ProtoErr?,
    fn pending(token: u64): DnsExchangeSend;
    fn ready(token: u64, stream: DnsResponseStream): DnsExchangeSend;
    fn failed(token: u64, e: ProtoErr): DnsExchangeSend;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getToken(): u64;
    fn isReady(): bool;
    fn takeStream(_: auto): DnsResponseStream ! ProtoErr;
}

export class DnsExchangeChannel {
    state: ExchangeState,
    max_queue_len: usize,
    timeout_ms: u64,
    next_token: u64,
    queue: std.ArrayListUnmanaged(PendingExchangeItem),
    total_submitted: u64,
    total_completed: u64,
    total_timed_out: u64,
    fn init(max_queue_len: usize, timeout_ms: u64): DnsExchangeChannel;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pendingCount(): usize;
    fn submit(_: auto, alloc: std.mem.Allocator, request: DnsRequest, now_ms: u64): u64 ! ProtoErr;
    fn takeResponse(_: auto, alloc: std.mem.Allocator, token: u64): DnsResponseStream? ! ProtoErr;
}

export class DnsExchange {
    channel: &mut DnsExchangeChannel,
    protocol: Protocol,
    fn init(channel: &mut DnsExchangeChannel, protocol: Protocol): DnsExchange;
    fn getProtocol(): Protocol;
    fn getState(): ExchangeState;
    fn isClosed(): bool;
    fn send(_: auto, alloc: std.mem.Allocator, request: DnsRequest, now_ms: u64): DnsExchangeSend ! ProtoErr;
    fn pollResponse(_: auto, alloc: std.mem.Allocator, handle: &mut DnsExchangeSend): bool ! ProtoErr;
    fn shutdown(_: auto);
}

export class DnsExchangeBackground {
    channel: &mut DnsExchangeChannel,
    sender: DnsRequestSender,
    fn init(channel: &mut DnsExchangeChannel, sender: DnsRequestSender): DnsExchangeBackground;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn senderMut(_: auto): &mut DnsRequestSender;
    fn driveOnce(_: auto, alloc: std.mem.Allocator, now_ms: u64): usize ! ProtoErr;
}

export class DnsExchangeConnect {
    target_addr: DnsAddr,
    protocol: Protocol,
    max_queue_len: usize,
    timeout_ms: u64,
    state: ExchangeState,
    fn init(target_addr: DnsAddr, protocol: Protocol): DnsExchangeConnect;
    fn withTimeout(_: auto, timeout_ms: u64);
    fn withMaxQueueLen(_: auto, max_len: usize);
    fn getState(): ExchangeState;
    fn finishConnect(_: auto, channel: &mut DnsExchangeChannel): DnsExchangeBackground;
}

export class RetryDnsHandle {
    primary: DnsRequestSender,
    tcp_fallback: DnsRequestSender?,
    policy: RetryPolicy,
    fn init(primary: DnsRequestSender, max_retries: usize): RetryDnsHandle;
    fn withPolicy(primary: DnsRequestSender, policy: RetryPolicy): RetryDnsHandle;
    fn setTcpFallback(_: auto, alloc: std.mem.Allocator, fallback: DnsRequestSender);
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getPolicy(): RetryPolicy;
    fn setPolicy(_: auto, policy: RetryPolicy);
    fn primaryMut(_: auto): &mut DnsRequestSender;
    fn tcpFallbackMut(_: auto): (&mut DnsRequestSender)?;
    fn sendWithReport(_: auto, alloc: std.mem.Allocator, request: &mut DnsRequest, report: &mut RetryExecutionReport): DnsResponse ! ProtoErr;
    fn send(_: auto, alloc: std.mem.Allocator, request: &mut DnsRequest): DnsResponse ! ProtoErr;
}

export class QueryIdAllocator {
    prng: TransactionIdGenerator,
    used_bits: [1024]u64,
    active_count: usize,
    collisions_avoided: u64,
    fn init(seed: u64): QueryIdAllocator;
    fn activeCount(): usize;
    fn collisionsAvoided(): u64;
    fn isUsed(id: u16): bool;
    fn markUsed(_: auto, id: u16);
    fn release(_: auto, id: u16);
    fn allocate(_: auto): u16 ! ProtoErr;
    fn clear(_: auto);
}

export enum ActiveRequestState {
    InFlight = 0,
    Completed = 1,
    TimedOut = 2,
    Canceled = 3,
    Failed = 4
}

export class ActiveRequest {
    wire_id: u16,
    original_id: u16,
    original_query: Query?,
    options: DnsRequestOptions,
    started_at_ms: u64,
    deadline_ms: u64,
    state: ActiveRequestState,
    responses_received: usize,
    response_stream: DnsResponseStream,
    fn init(wire_id: u16, original_id: u16, original_query: Query?, options: DnsRequestOptions, started_at_ms: u64, timeout_ms: u64): ActiveRequest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getWireId(): u16;
    fn getOriginalId(): u16;
    fn getState(): ActiveRequestState;
    fn getResponsesReceived(): usize;
    fn isTimedOutAt(now_ms: u64): bool;
    fn matchesResponse(resp: &DnsResponse): bool;
    fn markTimedOut(_: auto);
    fn markCanceled(_: auto);
}

export class DnsMultiplexerSerialResponse {
    wire_id: u16,
    original_id: u16,
    response: DnsResponse,
    is_final: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getWireId(): u16;
    fn getOriginalId(): u16;
    fn getResponse(_: auto): &DnsResponse;
    fn isFinal(): bool;
}

export class DnsMultiplexerStats {
    in_flight: usize,
    total_sent: u64,
    total_matched: u64,
    total_unsolicited: u64,
    total_query_mismatches: u64,
    total_timed_out: u64,
    total_verify_failures: u64,
    total_id_collisions_avoided: u64,
    fn zero(): DnsMultiplexerStats;
}

export class DnsMultiplexer {
    remote_addr: DnsAddr,
    protocol: Protocol,
    timeout_ms: u64,
    max_in_flight: usize,
    is_shutdown: bool,
    id_alloc: QueryIdAllocator,
    active: std.ArrayListUnmanaged(ActiveRequest),
    outgoing: std.ArrayListUnmanaged(SerialMessage),
    finalizer: MessageFinalizer,
    stats: DnsMultiplexerStats,
    fn init(remote_addr: DnsAddr, protocol: Protocol): DnsMultiplexer;
    fn withConfig(remote_addr: DnsAddr, protocol: Protocol, timeout_ms: u64, max_in_flight: usize, seed: u64): DnsMultiplexer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setFinalizer(_: auto, alloc: std.mem.Allocator, fin: MessageFinalizer);
    fn getRemoteAddr(): DnsAddr;
    fn getProtocol(): Protocol;
    fn getTimeoutMs(): u64;
    fn isShutdown(): bool;
    fn inFlightCount(): usize;
    fn outgoingCount(): usize;
    fn getStats(): DnsMultiplexerStats;
    fn findActiveIndex(wire_id: u16): usize?;
    fn sendRequest(_: auto, alloc: std.mem.Allocator, request: &mut DnsRequest, now_ms: u64): u16 ! ProtoErr;
    fn popOutgoing(_: auto): SerialMessage?;
    fn receiveSerialMessage(_: auto, alloc: std.mem.Allocator, serial: &SerialMessage): DnsMultiplexerSerialResponse? ! ProtoErr;
    fn expireTimeouts(_: auto, alloc: std.mem.Allocator, now_ms: u64): usize;
    fn cancelRequest(_: auto, alloc: std.mem.Allocator, wire_id: u16): bool;
    fn shutdown(_: auto, alloc: std.mem.Allocator);
}

export class DnsMultiplexerConnect {
    remote_addr: DnsAddr,
    protocol: Protocol,
    timeout_ms: u64,
    max_in_flight: usize,
    seed: u64,
    fn init(remote_addr: DnsAddr, protocol: Protocol): DnsMultiplexerConnect;
    fn withTimeout(_: auto, timeout_ms: u64);
    fn withMaxInFlight(_: auto, max_in_flight: usize);
    fn withSeed(_: auto, seed: u64);
    fn connect(): DnsMultiplexer;
}

export enum DnssecValidationState {
    Init = 0,
    FetchingDnskey = 1,
    FetchingDs = 2,
    VerifyingTrustAnchor = 3,
    VerifyingRrsig = 4,
    VerifyingNegativeProof = 5,
    ChasingCname = 6,
    Complete = 7,
    Failed = 8
}

export enum DnssecFailureReason {
    None = 0,
    MissingRrsig = 1,
    MissingDnskey = 2,
    SignatureInvalid = 3,
    SignatureExpired = 4,
    TrustAnchorMismatch = 5,
    DsChainBroken = 6,
    InvalidNsecProof = 7,
    InvalidNsec3Proof = 8,
    CnameLoopDetected = 9,
    CnameDepthExceeded = 10,
    InsecureDelegation = 11
}

export class DnssecProofSummary {
    proof: Proof,
    state: DnssecValidationState,
    failure_reason: DnssecFailureReason,
    validated_rrsets: usize,
    bogus_rrsets: usize,
    insecure_rrsets: usize,
    cname_hops: usize,
    nsec_checked: bool,
    nsec3_checked: bool,
    trust_anchor_matched: bool,
    fn indeterminate(): DnssecProofSummary;
    fn isSecure(): bool;
    fn isBogus(): bool;
    fn isInsecure(): bool;
    fn getProof(): Proof;
    fn getFailureReason(): DnssecFailureReason;
}

export class DnssecConfig {
    max_cname_depth: usize,
    max_nsec3_iterations: u16,
    allow_insecure_delegation: bool,
    reject_bogus: bool,
    edns_payload_size: u16,
    fn defaultConfig(): DnssecConfig;
    fn strict(): DnssecConfig;
}

export class CachedDnskeyZone {
    zone: LowerName,
    keys: std.ArrayListUnmanaged(DNSKEY),
    proof: Proof,
    expires_at_unix: u32,
    fn init(zone: Name, proof: Proof, expires_at_unix: u32): CachedDnskeyZone;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addKey(_: auto, alloc: std.mem.Allocator, key: DNSKEY): void ! ProtoErr;
    fn isExpired(now_unix: u32): bool;
    fn keysSlice(): &[]DNSKEY;
    fn getProof(): Proof;
}

export class DnssecKeyCache {
    zones: std.ArrayListUnmanaged(CachedDnskeyZone),
    capacity: usize,
    fn init(capacity: usize): DnssecKeyCache;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn put(_: auto, alloc: std.mem.Allocator, zone: Name, keys: &[]DNSKEY, proof: Proof, expires_at_unix: u32): void ! ProtoErr;
    fn get(_: auto, zone: Name, now_unix: u32): (&CachedDnskeyZone)?;
    fn invalidate(_: auto, alloc: std.mem.Allocator, zone: Name): bool;
}

export class CnameChaseResult {
    final_name: Name,
    hops: usize,
    loop_detected: bool,
    depth_exceeded: bool,
    fn isOk(): bool;
}

export fn chaseCnameChain(start_name: Name, answers: &[]Record, max_depth: usize): CnameChaseResult;
export fn synthesizeDnameTarget(qname: Name, dname_owner: Name, dname_target: Name): Name? ! ProtoErr;
export class DnssecDnsHandle {
    trust_anchor: TrustAnchor,
    verifier: DnssecVerifier,
    config: DnssecConfig,
    key_cache: DnssecKeyCache,
    fn init(trust_anchor: TrustAnchor): DnssecDnsHandle;
    fn withConfig(trust_anchor: TrustAnchor, config: DnssecConfig): DnssecDnsHandle;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn keyCacheMut(_: auto): &mut DnssecKeyCache;
    fn getConfig(): DnssecConfig;
    fn setConfig(_: auto, config: DnssecConfig);
    fn installZoneKeys(_: auto, alloc: std.mem.Allocator, zone: Name, dnskeys: &[]DNSKEY, parent_ds: &[]DS, expires_at_unix: u32): Proof ! ProtoErr;
    fn verifyRrsetRecords(_: auto, alloc: std.mem.Allocator, rrset_records: &[]Record, all_records: &[]Record, now_unix: u32): Proof ! ProtoErr;
    fn validateMessage(_: auto, alloc: std.mem.Allocator, msg: &mut DnsMessage, query: Query, now_unix: u32): DnssecProofSummary ! ProtoErr;
    fn sendAndValidate(_: auto, alloc: std.mem.Allocator, sender: &mut DnsRequestSender, request: &mut DnsRequest, now_unix: u32, out_summary: &mut DnssecProofSummary): DnsResponse ! ProtoErr;
}

export enum ZoneTransferMode {
    Axfr = 0,
    Ixfr = 1
}

export enum ZoneTransferState {
    AwaitingStartSoa = 0,
    ReceivingAxfrRecords = 1,
    ReceivingIxfrDeletes = 2,
    ReceivingIxfrAdds = 3,
    Complete = 4,
    Failed = 5
}

export fn extractSoaData(rec: &Record): SOA?;
export class ZoneTransferStats {
    messages_received: usize,
    records_received: usize,
    records_deleted: usize,
    records_added: usize,
    bytes_received: u64,
    start_serial: u32,
    end_serial: u32,
    fn zero(): ZoneTransferStats;
}

export class IxfrDelta {
    from_serial: u32,
    to_serial: u32,
    deletions: std.ArrayListUnmanaged(Record),
    additions: std.ArrayListUnmanaged(Record),
    fn init(from_serial: u32, to_serial: u32): IxfrDelta;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getFromSerial(): u32;
    fn getToSerial(): u32;
    fn deletionsSlice(): &[]Record;
    fn additionsSlice(): &[]Record;
    fn addDeletion(_: auto, alloc: std.mem.Allocator, rec: Record): void ! ProtoErr;
    fn addAddition(_: auto, alloc: std.mem.Allocator, rec: Record): void ! ProtoErr;
    fn applyToZone(_: auto, alloc: std.mem.Allocator, zone_map: &mut RrsetMap): void ! ProtoErr;
}

export class AxfrClient {
    zone_origin: Name,
    zone_class: DNSClass,
    state: ZoneTransferState,
    opening_soa: SOA?,
    records: std.ArrayListUnmanaged(Record),
    stats: ZoneTransferStats,
    fn init(zone_origin: Name, zone_class: DNSClass): AxfrClient;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getZoneOrigin(): Name;
    fn getState(): ZoneTransferState;
    fn getOpeningSoa(): SOA?;
    fn getStats(): ZoneTransferStats;
    fn recordsSlice(): &[]Record;
    fn isComplete(): bool;
    fn buildRequest(alloc: std.mem.Allocator, id: u16): DnsRequest ! ProtoErr;
    fn ingestMessage(_: auto, alloc: std.mem.Allocator, msg: &DnsMessage): bool ! ProtoErr;
    fn buildZoneMap(_: auto, alloc: std.mem.Allocator): RrsetMap ! ProtoErr;
}

export class AxfrServer {
    max_chunk_bytes: usize,
    fn init(): AxfrServer;
    fn withChunkLimit(max_chunk_bytes: usize): AxfrServer;
    fn buildResponseChunks(alloc: std.mem.Allocator, request: &DnsMessage, soa_record: &Record, zone_records: &[]Record, out_messages: &mut std.ArrayListUnmanaged(DnsMessage)): usize ! ProtoErr;
}

export class IxfrClient {
    zone_origin: Name,
    zone_class: DNSClass,
    client_serial: u32,
    state: ZoneTransferState,
    server_serial: u32,
    fell_back_to_axfr: bool,
    up_to_date: bool,
    deltas: std.ArrayListUnmanaged(IxfrDelta),
    axfr_records: std.ArrayListUnmanaged(Record),
    stats: ZoneTransferStats,
    fn init(zone_origin: Name, zone_class: DNSClass, client_serial: u32): IxfrClient;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getState(): ZoneTransferState;
    fn getServerSerial(): u32;
    fn didFallbackToAxfr(): bool;
    fn isUpToDate(): bool;
    fn isComplete(): bool;
    fn deltasSlice(): &[]IxfrDelta;
    fn getStats(): ZoneTransferStats;
    fn buildRequest(alloc: std.mem.Allocator, id: u16, client_soa: &Record): DnsRequest ! ProtoErr;
    fn ingestMessage(_: auto, alloc: std.mem.Allocator, msg: &DnsMessage): bool ! ProtoErr;
}

export enum CacheLookupStatus {
    Miss = 0,
    PositiveHit = 1,
    NegativeHit = 2,
    StaleHit = 3
}

export class DnsCacheConfig {
    max_entries: usize,
    min_positive_ttl_secs: u32,
    max_positive_ttl_secs: u32,
    max_negative_ttl_secs: u32,
    enable_serve_stale: bool,
    stale_grace_secs: u32,
    fn defaultConfig(): DnsCacheConfig;
    fn strictNoStale(max_entries: usize): DnsCacheConfig;
}

export class DnsCacheEntry {
    key: LowerQuery,
    is_negative: bool,
    response_code: ResponseCode,
    proof: Proof,
    inserted_at_sec: u64,
    original_ttl_secs: u32,
    expires_at_sec: u64,
    stale_until_sec: u64,
    hit_count: u64,
    records: std.ArrayListUnmanaged(Record),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isFreshAt(now_sec: u64): bool;
    fn isStaleUsableAt(now_sec: u64): bool;
    fn remainingTtlAt(now_sec: u64): u32;
    fn buildResponseMessage(alloc: std.mem.Allocator, request_id: u16, now_sec: u64, as_stale: bool): DnsMessage ! ProtoErr;
}

export class DnsCacheStats {
    lookups_total: u64,
    positive_hits: u64,
    negative_hits: u64,
    stale_hits: u64,
    misses: u64,
    insertions: u64,
    evictions: u64,
    fn zero(): DnsCacheStats;
    fn hitRatePermille(): u64;
}

export fn computeNegativeCacheTtl(msg: &DnsMessage, max_negative_ttl: u32): u32;
export class DnsResponseCache {
    config: DnsCacheConfig,
    entries: std.ArrayListUnmanaged(DnsCacheEntry),
    stats: DnsCacheStats,
    fn init(config: DnsCacheConfig): DnsResponseCache;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn getStats(): DnsCacheStats;
    fn insertMessage(_: auto, alloc: std.mem.Allocator, query: Query, msg: &DnsMessage, now_sec: u64): bool ! ProtoErr;
    fn lookup(_: auto, alloc: std.mem.Allocator, query: Query, request_id: u16, now_sec: u64, allow_stale: bool, out_status: &mut CacheLookupStatus): DnsMessage? ! ProtoErr;
    fn purgeExpired(_: auto, alloc: std.mem.Allocator, now_sec: u64): usize;
}

export class NameServerEntry {
    addr: DnsAddr,
    protocol: Protocol,
    ewma_rtt_us: u64,
    consecutive_failures: u32,
    total_queries: u64,
    total_failures: u64,
    cooldown_until_ms: u64,
    trust_negative_responses: bool,
    fn init(addr: DnsAddr, protocol: Protocol): NameServerEntry;
    fn isHealthyAt(now_ms: u64): bool;
    fn recordSuccess(_: auto, rtt_us: u64);
    fn recordFailure(_: auto, now_ms: u64);
}

export class NameServerPool {
    servers: std.ArrayListUnmanaged(NameServerEntry),
    fn empty(): NameServerPool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn addServer(_: auto, alloc: std.mem.Allocator, entry: NameServerEntry): void ! ProtoErr;
    fn selectBestIndex(now_ms: u64): usize?;
    fn serverMut(_: auto, idx: usize): (&mut NameServerEntry)?;
}

export class StubResolverConfig {
    ndots: usize,
    search_domains: std.ArrayListUnmanaged(Name),
    fn init(ndots: usize): StubResolverConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addSearchDomain(_: auto, alloc: std.mem.Allocator, domain: Name): void ! ProtoErr;
    fn countDots(host: &[]u8): usize;
    fn expandCandidates(alloc: std.mem.Allocator, raw_host: &[]u8, out_names: &mut std.ArrayListUnmanaged(Name)): usize ! ProtoErr;
}

export class WireSectionOffsets {
    header_start: usize,
    question_start: usize,
    answer_start: usize,
    authority_start: usize,
    additional_start: usize,
    end_offset: usize,
    has_trailing_bytes: bool,
    trailing_byte_count: usize,
    fn questionBytes(): usize;
    fn answerBytes(): usize;
    fn authorityBytes(): usize;
    fn additionalBytes(): usize;
}

export class WirePacketDissector {
    fn skipWireName(decoder: &mut BinDecoder): void ! ProtoErr;
    fn skipWireRecord(decoder: &mut BinDecoder): void ! ProtoErr;
    fn dissect(packet: &[]u8): WireSectionOffsets ! ProtoErr;
}

export class DigFormatOptions {
    include_header: bool,
    include_question: bool,
    include_answers: bool,
    include_authority: bool,
    include_additional: bool,
    include_edns: bool,
    fn full(): DigFormatOptions;
    fn shortAnswersOnly(): DigFormatOptions;
}

export fn formatMessageDig(alloc: std.mem.Allocator, msg: &DnsMessage, opts: DigFormatOptions): []u8 ! ProtoErr;
export class EndpointCandidate {
    addr: DnsAddr,
    protocol: Protocol,
    preference: u16,
    failed: bool,
    fn init(addr: DnsAddr, protocol: Protocol, preference: u16): EndpointCandidate;
    fn isV6(): bool;
    fn isEncrypted(): bool;
}

export class HappyEyeballsSelector {
    prefer_ipv6: bool,
    connection_attempt_delay_ms: u64,
    fn init(prefer_ipv6: bool): HappyEyeballsSelector;
    fn interleave(alloc: std.mem.Allocator, input: &[]EndpointCandidate, out_ordered: &mut std.ArrayListUnmanaged(EndpointCandidate)): usize ! ProtoErr;
}

export class TransportFallbackChain {
    protocols: [6]Protocol,
    count: usize,
    cursor: usize,
    fn encryptedFirst(): TransportFallbackChain;
    fn classicUdpThenTcp(): TransportFallbackChain;
    fn current(): Protocol?;
    fn advance(_: auto): Protocol?;
    fn reset(_: auto);
    fn remaining(): usize;
}

export class LatencyHistogram {
    buckets: [10]u64,
    count: u64,
    sum_ms: u64,
    min_ms: u64,
    max_ms: u64,
    fn init(): LatencyHistogram;
    fn observe(_: auto, latency_ms: u64);
    fn totalCount(): u64;
    fn meanMs(): u64;
    fn minMs(): u64;
    fn maxMs(): u64;
    fn percentileUpperBoundMs(pct: u64): u64;
}

export class BufDnsStreamHandle {
    remote_addr: DnsAddr,
    max_capacity: usize,
    closed: bool,
    queue: std.ArrayListUnmanaged(SerialMessage),
    total_enqueued: u64,
    total_dropped: u64,
    fn init(remote_addr: DnsAddr): BufDnsStreamHandle;
    fn withCapacity(remote_addr: DnsAddr, capacity: usize): BufDnsStreamHandle;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getRemoteAddr(): DnsAddr;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isClosed(): bool;
    fn totalEnqueued(): u64;
    fn totalDropped(): u64;
    fn close(_: auto);
    fn send(_: auto, alloc: std.mem.Allocator, msg: SerialMessage): void ! ProtoErr;
    fn tryRecv(_: auto): SerialMessage?;
}

export class EphemeralPortRange {
    min_port: u16,
    max_port: u16,
    fn iana(): EphemeralPortRange;
    fn extended(): EphemeralPortRange;
    fn custom(min_p: u16, max_p: u16): EphemeralPortRange ! ProtoErr;
    fn span(): u32;
    fn contains(port: u16): bool;
}

export fn isAvoidedSourcePort(port: u16): bool;
export class NextRandomUdpSocket {
    bind_ip: DnsAddr,
    port_range: EphemeralPortRange,
    prng: TransactionIdGenerator,
    avoid_ports: [16]u16,
    avoid_count: usize,
    allocations_total: u64,
    retries_total: u64,
    fn init(bind_ip: DnsAddr, seed: u64): NextRandomUdpSocket;
    fn withRange(bind_ip: DnsAddr, port_range: EphemeralPortRange, seed: u64): NextRandomUdpSocket;
    fn addAvoidPort(_: auto, port: u16): bool;
    fn isCustomAvoided(port: u16): bool;
    fn nextBindAddr(_: auto): DnsAddr ! ProtoErr;
    fn getAllocationsTotal(): u64;
    fn getRetriesTotal(): u64;
}

export class UdpSocketConfig {
    bind_addr: DnsAddr,
    max_payload_size: usize,
    timeout_ms: u64,
    randomize_source_port: bool,
    strict_source_addr_check: bool,
    strict_query_echo_check: bool,
    avoid_local_udp_ports: bool,
    fn defaultConfig(): UdpSocketConfig;
    fn withTimeout(timeout_ms: u64): UdpSocketConfig;
    fn withMaxPayload(max_payload: usize): UdpSocketConfig;
}

export enum UdpValidationStatus {
    Valid = 0,
    TooShort = 1,
    SourceAddrMismatch = 2,
    NotAResponse = 3,
    TransactionIdMismatch = 4,
    QuestionMismatch = 5,
    Truncated = 6,
    DecodeFailed = 7
}

export fn validateUdpResponsePacket(alloc: std.mem.Allocator, serial: &SerialMessage, expected_peer: DnsAddr, expected_id: u16, expected_query: Query?, strict_source_check: bool, strict_query_check: bool): UdpValidationStatus;
export class UdpResponse {
    response: DnsResponse,
    local_bind_addr: DnsAddr,
    validation_status: UdpValidationStatus,
    truncated_fallback_recommended: bool,
    fn init(response: DnsResponse, local_bind_addr: DnsAddr, validation_status: UdpValidationStatus): UdpResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getResponse(_: auto): &DnsResponse;
    fn responseMut(_: auto): &mut DnsResponse;
    fn getLocalBindAddr(): DnsAddr;
    fn getValidationStatus(): UdpValidationStatus;
    fn shouldFallbackToTcp(): bool;
}

export class UdpStreamStats {
    datagrams_sent: u64,
    datagrams_received: u64,
    bytes_sent: u64,
    bytes_received: u64,
    truncated_received: u64,
    validation_rejections: u64,
    timeouts: u64,
    oversize_drops: u64,
    fn zero(): UdpStreamStats;
}

export class UdpStream {
    local_addr: DnsAddr,
    remote_addr: DnsAddr,
    max_datagram_size: usize,
    outbound: BufDnsStreamHandle,
    inbound: std.ArrayListUnmanaged(SerialMessage),
    closed: bool,
    stats: UdpStreamStats,
    fn init(local_addr: DnsAddr, remote_addr: DnsAddr): UdpStream;
    fn withMaxSize(local_addr: DnsAddr, remote_addr: DnsAddr, max_datagram_size: usize): UdpStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getLocalAddr(): DnsAddr;
    fn getRemoteAddr(): DnsAddr;
    fn getStats(): UdpStreamStats;
    fn isClosed(): bool;
    fn outboundPending(): usize;
    fn inboundPending(): usize;
    fn close(_: auto);
    fn enqueueSend(_: auto, alloc: std.mem.Allocator, msg: SerialMessage): void ! ProtoErr;
    fn pollOutbound(_: auto): SerialMessage?;
    fn feedInbound(_: auto, alloc: std.mem.Allocator, msg: SerialMessage): void ! ProtoErr;
    fn pollInbound(_: auto): SerialMessage?;
}

export class PendingUdpTransaction {
    txid: u16,
    local_addr: DnsAddr,
    remote_addr: DnsAddr,
    original_query: Query?,
    started_at_ms: u64,
    deadline_ms: u64,
    completed: bool,
    fn isTimedOut(now_ms: u64): bool;
}

export class UdpClientStream {
    name_server: DnsAddr,
    config: UdpSocketConfig,
    port_randomizer: NextRandomUdpSocket,
    txid_gen: TransactionIdGenerator,
    pending: std.ArrayListUnmanaged(PendingUdpTransaction),
    outgoing_packets: std.ArrayListUnmanaged(SerialMessage),
    stats: UdpStreamStats,
    is_shutdown: bool,
    fn init(name_server: DnsAddr): UdpClientStream;
    fn withConfig(name_server: DnsAddr, config: UdpSocketConfig, seed: u64): UdpClientStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getNameServer(): DnsAddr;
    fn getConfig(): UdpSocketConfig;
    fn getStats(): UdpStreamStats;
    fn pendingCount(): usize;
    fn outgoingCount(): usize;
    fn isShutdown(): bool;
    fn shutdown(_: auto);
    fn sendMessage(_: auto, alloc: std.mem.Allocator, request: &mut DnsRequest, now_ms: u64): u16 ! ProtoErr;
    fn popOutgoing(_: auto): SerialMessage?;
    fn receiveDatagram(_: auto, alloc: std.mem.Allocator, serial: &SerialMessage): UdpResponse? ! ProtoErr;
    fn expireTimeouts(_: auto, now_ms: u64): usize;
}

export fn negotiateUdpResponseLimit(request_msg: &DnsMessage, server_max_payload: usize): usize;
export fn encodeUdpServerResponse(alloc: std.mem.Allocator, request_msg: &DnsMessage, response_msg: &DnsMessage, client_addr: DnsAddr, server_max_payload: usize): SerialMessage ! ProtoErr;
export class RrlBucket {
    prefix_key: u32,
    tokens: i32,
    last_refill_sec: u64,
    slip_counter: u32,
}

export enum RrlAction {
    Allow = 0,
    SlipTruncated = 1,
    Drop = 2
}

export class UdpRateLimiter {
    responses_per_sec: i32,
    window_max_tokens: i32,
    slip_ratio: u32,
    buckets: [64]RrlBucket,
    fn init(responses_per_sec: i32, slip_ratio: u32): UdpRateLimiter;
    fn prefixKey(addr: DnsAddr): u32;
    fn evaluate(_: auto, client_addr: DnsAddr, now_sec: u64): RrlAction;
}

export fn encodeTcpFrame(alloc: std.mem.Allocator, dns_payload: &[]u8): []u8 ! ProtoErr;
export class DecodedTcpFrame {
    payload: &[]u8,
    consumed: usize,
}

export fn decodeTcpFrame(buf: &[]u8): DecodedTcpFrame? ! ProtoErr;
export enum TcpStreamState {
    Connecting = 0,
    Open = 1,
    ReadingLength = 2,
    ReadingBody = 3,
    Writing = 4,
    HalfClosed = 5,
    Closed = 6,
    Failed = 7
}

export class TcpKeepaliveConfig {
    idle_timeout_ms: u64,
    connect_timeout_ms: u64,
    max_pipelined_requests: usize,
    enable_edns_keepalive: bool,
    nodelay: bool,
    fn defaultConfig(): TcpKeepaliveConfig;
    fn toEdnsKeepaliveUnits(): u16;
    fn applyServerKeepalive(_: auto, timeout_100ms: u16);
}

export class TcpFrameReader {
    peer_addr: DnsAddr,
    len_buf: [2]u8,
    len_filled: usize,
    expected_body_len: usize,
    body_buf: std.ArrayListUnmanaged(u8),
    frames_decoded: u64,
    bytes_ingested: u64,
    fn init(peer_addr: DnsAddr): TcpFrameReader;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isMidFrame(): bool;
    fn getFramesDecoded(): u64;
    fn getBytesIngested(): u64;
    fn reset(_: auto);
    fn feedBytes(_: auto, alloc: std.mem.Allocator, chunk: &[]u8, out_messages: &mut std.ArrayListUnmanaged(SerialMessage)): usize ! ProtoErr;
}

export class TcpFrameWriter {
    buffer: std.ArrayListUnmanaged(u8),
    write_offset: usize,
    max_buffered_bytes: usize,
    frames_queued: u64,
    bytes_flushed: u64,
    fn init(): TcpFrameWriter;
    fn withLimit(max_buffered_bytes: usize): TcpFrameWriter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pendingBytes(): usize;
    fn isEmpty(): bool;
    fn getFramesQueued(): u64;
    fn getBytesFlushed(): u64;
    fn enqueuePayload(_: auto, alloc: std.mem.Allocator, payload: &[]u8): void ! ProtoErr;
    fn pendingSlice(): &[]u8;
    fn consumeWritten(_: auto, n: usize);
    fn drainInto(_: auto, dst: []u8): usize;
}

export class TcpStreamStats {
    frames_sent: u64,
    frames_received: u64,
    bytes_sent: u64,
    bytes_received: u64,
    partial_reads: u64,
    partial_writes: u64,
    keepalive_resets: u64,
    fn zero(): TcpStreamStats;
}

export class TcpStream {
    peer_addr: DnsAddr,
    state: TcpStreamState,
    keepalive: TcpKeepaliveConfig,
    reader: TcpFrameReader,
    writer: TcpFrameWriter,
    inbound_queue: std.ArrayListUnmanaged(SerialMessage),
    last_activity_ms: u64,
    stats: TcpStreamStats,
    fn init(peer_addr: DnsAddr, now_ms: u64): TcpStream;
    fn withConfig(peer_addr: DnsAddr, keepalive: TcpKeepaliveConfig, now_ms: u64): TcpStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getPeerAddr(): DnsAddr;
    fn getState(): TcpStreamState;
    fn getStats(): TcpStreamStats;
    fn isUsable(): bool;
    fn pendingWriteBytes(): usize;
    fn inboundCount(): usize;
    fn isIdleExpired(now_ms: u64): bool;
    fn sendSerial(_: auto, alloc: std.mem.Allocator, msg: &SerialMessage, now_ms: u64): void ! ProtoErr;
    fn pollWriteBytes(_: auto, dst: []u8, now_ms: u64): usize;
    fn feedReadBytes(_: auto, alloc: std.mem.Allocator, chunk: &[]u8, now_ms: u64): usize ! ProtoErr;
    fn popInbound(_: auto): SerialMessage?;
    fn close(_: auto);
}

export class TcpClientStream {
    stream: TcpStream,
    mux: DnsMultiplexer,
    fn init(peer_addr: DnsAddr, now_ms: u64): TcpClientStream;
    fn withConfig(peer_addr: DnsAddr, keepalive: TcpKeepaliveConfig, timeout_ms: u64, seed: u64, now_ms: u64): TcpClientStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getPeerAddr(): DnsAddr;
    fn getState(): TcpStreamState;
    fn inFlightCount(): usize;
    fn isIdleExpired(now_ms: u64): bool;
    fn sendRequest(_: auto, alloc: std.mem.Allocator, request: &mut DnsRequest, now_ms: u64): u16 ! ProtoErr;
    fn pollWriteBytes(_: auto, dst: []u8, now_ms: u64): usize;
    fn receiveBytes(_: auto, alloc: std.mem.Allocator, chunk: &[]u8, now_ms: u64, out_responses: &mut std.ArrayListUnmanaged(DnsMultiplexerSerialResponse)): usize ! ProtoErr;
    fn tick(_: auto, alloc: std.mem.Allocator, now_ms: u64): usize;
    fn shutdown(_: auto, alloc: std.mem.Allocator);
}

export class TcpConnectionPool {
    max_connections: usize,
    keepalive: TcpKeepaliveConfig,
    connections: std.ArrayListUnmanaged(TcpClientStream),
    fn init(max_connections: usize, keepalive: TcpKeepaliveConfig): TcpConnectionPool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn acquire(_: auto, alloc: std.mem.Allocator, peer_addr: DnsAddr, now_ms: u64): &mut TcpClientStream ! ProtoErr;
    fn evictIdle(_: auto, alloc: std.mem.Allocator, now_ms: u64): usize;
}

export enum TlsBackend {
    Rustls = 0,
    Openssl = 1,
    NativeTls = 2
}

export enum TlsVersion {
    Tls12 = 771,
    Tls13 = 772
}

export enum TlsVerifyMode {
    Strict = 0,
    SpkiPinned = 1,
    Opportunistic = 2
}

export enum TlsHandshakeState {
    Initial = 0,
    ClientHelloSent = 1,
    ServerHelloReceived = 2,
    CertificateVerified = 3,
    Established = 4,
    Closing = 5,
    Closed = 6,
    Failed = 7
}

export fn validateSniHostname(host: &[]u8): bool;
export fn computeSpkiSha256Pin(spki_der: &[]u8): [32]u8;
export fn verifySpkiPin(spki_der: &[]u8, pins: &[][32]u8): bool;
export class TlsConfig {
    sni_name: [256]u8,
    sni_len: usize,
    alpn: [32]u8,
    alpn_len: usize,
    min_version: TlsVersion,
    max_version: TlsVersion,
    verify_mode: TlsVerifyMode,
    enable_session_resumption: bool,
    enable_early_data: bool,
    enable_edns_padding: bool,
    spki_pins: std.ArrayListUnmanaged([32]u8),
    keepalive: TcpKeepaliveConfig,
    fn init(sni_name: &[]u8): TlsConfig ! ProtoErr;
    fn opportunistic(): TlsConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setAlpn(_: auto, proto: &[]u8): void ! ProtoErr;
    fn getSniName(_: auto): &[]u8;
    fn getAlpn(_: auto): &[]u8;
    fn getMinVersion(): TlsVersion;
    fn getMaxVersion(): TlsVersion;
    fn getVerifyMode(): TlsVerifyMode;
    fn isEdnsPaddingEnabled(): bool;
    fn setMinVersion(_: auto, v: TlsVersion);
    fn setVerifyMode(_: auto, m: TlsVerifyMode);
    fn setEarlyData(_: auto, enabled: bool);
    fn setEdnsPadding(_: auto, enabled: bool);
    fn addSpkiPin(_: auto, alloc: std.mem.Allocator, pin_sha256: [32]u8): void ! ProtoErr;
    fn spkiPinsSlice(): &[][32]u8;
    fn isAlpnMatch(offered: &[]u8): bool;
}

export class TlsSessionInfo {
    backend: TlsBackend,
    negotiated_version: TlsVersion,
    alpn_matched: bool,
    session_resumed: bool,
    peer_cert_sha256: [32]u8,
    has_peer_cert: bool,
    fn init(backend: TlsBackend, ver: TlsVersion, alpn_ok: bool): TlsSessionInfo;
}

export fn applyRfc8467QueryPadding(alloc: std.mem.Allocator, request: &mut DnsRequest): void ! ProtoErr;
export class TlsStream {
    tcp: TcpStream,
    config: TlsConfig,
    handshake_state: TlsHandshakeState,
    session: TlsSessionInfo,
    fn init(peer_addr: DnsAddr, config: TlsConfig, now_ms: u64): TlsStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getPeerAddr(): DnsAddr;
    fn getHandshakeState(): TlsHandshakeState;
    fn getSessionInfo(): TlsSessionInfo;
    fn isEstablished(): bool;
    fn completeHandshake(_: auto, negotiated_version: TlsVersion, negotiated_alpn: &[]u8, peer_spki_der: (&[]u8)?, resumed: bool): void ! ProtoErr;
    fn sendSerial(_: auto, alloc: std.mem.Allocator, msg: &SerialMessage, now_ms: u64): void ! ProtoErr;
    fn pollWriteBytes(_: auto, dst: []u8, now_ms: u64): usize;
    fn feedReadBytes(_: auto, alloc: std.mem.Allocator, chunk: &[]u8, now_ms: u64): usize ! ProtoErr;
    fn popInbound(_: auto): SerialMessage?;
    fn close(_: auto);
}

export class TlsClientStream {
    tls: TlsStream,
    mux: DnsMultiplexer,
    fn init(peer_addr: DnsAddr, config: TlsConfig, seed: u64, now_ms: u64): TlsClientStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn tlsMut(_: auto): &mut TlsStream;
    fn isEstablished(): bool;
    fn inFlightCount(): usize;
    fn sendRequest(_: auto, alloc: std.mem.Allocator, request: &mut DnsRequest, now_ms: u64): u16 ! ProtoErr;
    fn pollWriteBytes(_: auto, dst: []u8, now_ms: u64): usize;
    fn receiveBytes(_: auto, alloc: std.mem.Allocator, chunk: &[]u8, now_ms: u64, out_responses: &mut std.ArrayListUnmanaged(DnsMultiplexerSerialResponse)): usize ! ProtoErr;
    fn shutdown(_: auto, alloc: std.mem.Allocator);
}

export class TlsServer {
    bind_addr: DnsAddr,
    cert_der: []u8,
    key_der: []u8,
    owned: bool,
    alpn: &[]u8,
    min_version: TlsVersion,
    active_sessions: usize,
    total_accepted: u64,
    fn init(alloc: std.mem.Allocator, bind_addr: DnsAddr, cert_der: &[]u8, key_der: &[]u8): TlsServer ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getBindAddr(): DnsAddr;
    fn getAlpn(): &[]u8;
    fn hasCredentials(): bool;
    fn getTotalAccepted(): u64;
    fn acceptConnection(_: auto, peer_addr: DnsAddr, now_ms: u64): TlsStream ! ProtoErr;
}

export class OpensslTlsStream {
    inner: TlsStream,
    cipher_list: [128]u8,
    cipher_list_len: usize,
    fn init(peer_addr: DnsAddr, config: TlsConfig, now_ms: u64): OpensslTlsStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setCipherList(_: auto, ciphers: &[]u8): void ! ProtoErr;
    fn getCipherList(_: auto): &[]u8;
    fn isEstablished(): bool;
    fn completeHandshake(_: auto, ver: TlsVersion, alpn: &[]u8, spki: (&[]u8)?): void ! ProtoErr;
    fn sendSerial(_: auto, alloc: std.mem.Allocator, msg: &SerialMessage, now_ms: u64): void ! ProtoErr;
    fn pollWriteBytes(_: auto, dst: []u8, now_ms: u64): usize;
    fn feedReadBytes(_: auto, alloc: std.mem.Allocator, chunk: &[]u8, now_ms: u64): usize ! ProtoErr;
    fn popInbound(_: auto): SerialMessage?;
}

export class OpensslTlsClientStream {
    inner: TlsClientStream,
    fn init(peer_addr: DnsAddr, config: TlsConfig, seed: u64, now_ms: u64): OpensslTlsClientStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isEstablished(): bool;
    fn tlsMut(_: auto): &mut TlsStream;
    fn sendRequest(_: auto, alloc: std.mem.Allocator, req: &mut DnsRequest, now_ms: u64): u16 ! ProtoErr;
    fn pollWriteBytes(_: auto, dst: []u8, now_ms: u64): usize;
    fn receiveBytes(_: auto, alloc: std.mem.Allocator, chunk: &[]u8, now_ms: u64, out_responses: &mut std.ArrayListUnmanaged(DnsMultiplexerSerialResponse)): usize ! ProtoErr;
}

export class OpensslTlsServer {
    inner: TlsServer,
    pkcs12_loaded: bool,
    fn init(alloc: std.mem.Allocator, bind_addr: DnsAddr, cert_der: &[]u8, key_der: &[]u8): OpensslTlsServer ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasCredentials(): bool;
    fn acceptConnection(_: auto, peer_addr: DnsAddr, now_ms: u64): TlsStream ! ProtoErr;
}

export class NativeTlsStream {
    inner: TlsStream,
    use_system_roots: bool,
    fn init(peer_addr: DnsAddr, config: TlsConfig, now_ms: u64): NativeTlsStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isEstablished(): bool;
    fn usesSystemRoots(): bool;
    fn completeHandshake(_: auto, ver: TlsVersion, alpn: &[]u8, spki: (&[]u8)?): void ! ProtoErr;
    fn sendSerial(_: auto, alloc: std.mem.Allocator, msg: &SerialMessage, now_ms: u64): void ! ProtoErr;
    fn pollWriteBytes(_: auto, dst: []u8, now_ms: u64): usize;
    fn feedReadBytes(_: auto, alloc: std.mem.Allocator, chunk: &[]u8, now_ms: u64): usize ! ProtoErr;
    fn popInbound(_: auto): SerialMessage?;
}

export class NativeTlsClientStream {
    inner: TlsClientStream,
    fn init(peer_addr: DnsAddr, config: TlsConfig, seed: u64, now_ms: u64): NativeTlsClientStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isEstablished(): bool;
    fn tlsMut(_: auto): &mut TlsStream;
    fn sendRequest(_: auto, alloc: std.mem.Allocator, req: &mut DnsRequest, now_ms: u64): u16 ! ProtoErr;
    fn pollWriteBytes(_: auto, dst: []u8, now_ms: u64): usize;
    fn receiveBytes(_: auto, alloc: std.mem.Allocator, chunk: &[]u8, now_ms: u64, out_responses: &mut std.ArrayListUnmanaged(DnsMultiplexerSerialResponse)): usize ! ProtoErr;
}

export enum HttpsErrorKind {
    None = 0,
    InvalidMethod = 1,
    InvalidMediaType = 2,
    InvalidAcceptHeader = 3,
    InvalidStatus = 4,
    MissingDnsQueryParam = 5,
    InvalidBase64Url = 6,
    PayloadTooLarge = 7,
    PayloadTooShort = 8,
    InvalidHostHeader = 9,
    StreamClosed = 10,
    DnsDecodeError = 11
}

export class HttpsError {
    kind: HttpsErrorKind,
    http_status: u16,
    fn fromKind(kind: HttpsErrorKind): HttpsError;
    fn invalidStatus(status: u16): HttpsError;
    fn getKind(): HttpsErrorKind;
    fn getHttpStatus(): u16;
    fn isError(): bool;
}

export enum HttpsMethod {
    Get = 0,
    Post = 1
}

export fn isDnsMediaType(content_type: &[]u8): bool;
export fn extractDnsQueryParam(query_string: &[]u8): (&[]u8)?;
export class HttpsRequest {
    method: HttpsMethod,
    scheme: [8]u8,
    scheme_len: usize,
    host: [256]u8,
    host_len: usize,
    path: [512]u8,
    path_len: usize,
    accept: [64]u8,
    accept_len: usize,
    content_type: [64]u8,
    content_type_len: usize,
    query_str: []u8,
    query_str_owned: bool,
    body: []u8,
    body_owned: bool,
    fn setFixed(dst: []u8, src: &[]u8): usize ! ProtoErr;
    fn buildPost(alloc: std.mem.Allocator, host: &[]u8, path: &[]u8, dns_wire: &[]u8): HttpsRequest ! ProtoErr;
    fn buildGet(alloc: std.mem.Allocator, host: &[]u8, path: &[]u8, dns_wire: &[]u8): HttpsRequest ! ProtoErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getMethod(): HttpsMethod;
    fn getHost(_: auto): &[]u8;
    fn getPath(_: auto): &[]u8;
    fn getAccept(_: auto): &[]u8;
    fn getContentType(_: auto): &[]u8;
    fn getQueryString(): &[]u8;
    fn getBody(): &[]u8;
    fn validate(): HttpsError;
    fn extractDnsWire(alloc: std.mem.Allocator): []u8 ! ProtoErr;
    fn toHttp1Bytes(_: auto, alloc: std.mem.Allocator): []u8 ! ProtoErr;
}

export class HttpsResponse {
    status_code: u16,
    content_type: [64]u8,
    content_type_len: usize,
    cache_max_age_secs: u32?,
    body: []u8,
    body_owned: bool,
    fn ok(alloc: std.mem.Allocator, dns_wire: &[]u8, cache_max_age_secs: u32?): HttpsResponse ! ProtoErr;
    fn fromDnsMessage(alloc: std.mem.Allocator, msg: &DnsMessage): HttpsResponse ! ProtoErr;
    fn fromError(err_val: HttpsError): HttpsResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getStatusCode(): u16;
    fn getContentType(_: auto): &[]u8;
    fn getCacheMaxAge(): u32?;
    fn getBody(): &[]u8;
    fn isSuccess(): bool;
    fn validate(): HttpsError;
    fn toDnsResponse(alloc: std.mem.Allocator, peer_addr: DnsAddr): DnsResponse ! ProtoErr;
    fn formatCacheControlInto(dst: []u8): &[]u8 ! ProtoErr;
}

export class HttpsStreamStats {
    requests_sent: u64,
    responses_received: u64,
    get_requests: u64,
    post_requests: u64,
    http_errors: u64,
    bytes_sent: u64,
    bytes_received: u64,
    fn zero(): HttpsStreamStats;
}

export class HttpsClientStream {
    remote_addr: DnsAddr,
    host: [256]u8,
    host_len: usize,
    path: [512]u8,
    path_len: usize,
    default_method: HttpsMethod,
    next_h2_stream_id: u32,
    closed: bool,
    stats: HttpsStreamStats,
    fn init(remote_addr: DnsAddr, host: &[]u8, path: &[]u8): HttpsClientStream ! ProtoErr;
    fn setMethod(_: auto, method: HttpsMethod);
    fn getMethod(): HttpsMethod;
    fn getRemoteAddr(): DnsAddr;
    fn getStats(): HttpsStreamStats;
    fn isClosed(): bool;
    fn close(_: auto);
    fn nextStreamId(_: auto): u32;
    fn buildRequest(_: auto, alloc: std.mem.Allocator, request: &mut DnsRequest): HttpsRequest ! ProtoErr;
    fn handleResponse(_: auto, alloc: std.mem.Allocator, http_resp: &HttpsResponse, original_id: u16): DnsResponse ! ProtoErr;
}

export class HttpsServer {
    bind_addr: DnsAddr,
    expected_path: [256]u8,
    expected_path_len: usize,
    stats: HttpsStreamStats,
    fn init(bind_addr: DnsAddr, path: &[]u8): HttpsServer ! ProtoErr;
    fn getBindAddr(): DnsAddr;
    fn getStats(): HttpsStreamStats;
    fn decodeRequest(_: auto, alloc: std.mem.Allocator, req: &HttpsRequest): DnsMessage ! ProtoErr;
    fn encodeResponse(_: auto, alloc: std.mem.Allocator, msg: &DnsMessage): HttpsResponse ! ProtoErr;
}

export enum H2DoHFrameType {
    Data = 0,
    Headers = 1,
    Priority = 2,
    RstStream = 3,
    Settings = 4,
    PushPromise = 5,
    Ping = 6,
    GoAway = 7,
    WindowUpdate = 8,
    Continuation = 9
}

export enum H2DoHErrorCode {
    NoError = 0,
    ProtocolError = 1,
    InternalError = 2,
    FlowControlError = 3,
    SettingsTimeout = 4,
    StreamClosed = 5,
    FrameSizeError = 6,
    RefusedStream = 7,
    Cancel = 8,
    CompressionError = 9,
    ConnectError = 10,
    EnhanceYourCalm = 11,
    InadequateSecurity = 12,
    Http11Required = 13
}

export class H2DoHFrameHeader {
    length: u32,
    frame_type: H2DoHFrameType,
    flags: u8,
    stream_id: u32,
    fn init(length: u32, frame_type: H2DoHFrameType, flags: u8, stream_id: u32): H2DoHFrameHeader ! ProtoErr;
    fn toBytes(): [9]u8;
    fn fromBytes(buf: &[]u8): H2DoHFrameHeader ! ProtoErr;
    fn hasEndStream(): bool;
    fn hasEndHeaders(): bool;
    fn isAck(): bool;
}

export class H2DoHSettings {
    header_table_size: u32,
    enable_push: bool,
    max_concurrent_streams: u32,
    initial_window_size: u32,
    max_frame_size: u32,
    max_header_list_size: u32,
    fn defaultDoh(): H2DoHSettings;
    fn encodeSettingsFrame(alloc: std.mem.Allocator): []u8 ! ProtoErr;
    fn applyPayload(_: auto, payload: &[]u8): void ! ProtoErr;
}

export enum H2StreamState {
    Idle = 0,
    Open = 1,
    HalfClosedLocal = 2,
    HalfClosedRemote = 3,
    Closed = 4
}

export class H2DoHStream {
    stream_id: u32,
    state: H2StreamState,
    send_window: i64,
    recv_window: i64,
    response_status: u16,
    original_dns_id: u16,
    recv_body: std.ArrayListUnmanaged(u8),
    reset_error: H2DoHErrorCode,
    fn init(stream_id: u32, original_dns_id: u16, initial_window: u32): H2DoHStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getStreamId(): u32;
    fn getState(): H2StreamState;
    fn getSendWindow(): i64;
    fn getRecvWindow(): i64;
    fn getResponseStatus(): u16;
    fn getOriginalDnsId(): u16;
    fn recvBodySlice(): &[]u8;
    fn markEndStreamLocal(_: auto);
    fn markEndStreamRemote(_: auto);
    fn consumeSendWindow(_: auto, bytes: usize): void ! ProtoErr;
    fn updateSendWindow(_: auto, increment: u32): void ! ProtoErr;
    fn feedData(_: auto, alloc: std.mem.Allocator, data: &[]u8, end_stream: bool): void ! ProtoErr;
    fn reset(_: auto, code: H2DoHErrorCode);
}

export class H2DoHStats {
    streams_opened: u64,
    streams_completed: u64,
    streams_reset: u64,
    data_frames_sent: u64,
    data_frames_received: u64,
    pings_sent: u64,
    pings_acked: u64,
    goaway_received: bool,
    fn zero(): H2DoHStats;
}

export class H2DoHConnection {
    peer_addr: DnsAddr,
    local_settings: H2DoHSettings,
    remote_settings: H2DoHSettings,
    conn_send_window: i64,
    conn_recv_window: i64,
    next_stream_id: u32,
    last_goaway_stream_id: u32,
    draining: bool,
    preface_sent: bool,
    streams: std.ArrayListUnmanaged(H2DoHStream),
    out_frames: std.ArrayListUnmanaged(u8),
    stats: H2DoHStats,
    fn init(peer_addr: DnsAddr): H2DoHConnection;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isDraining(): bool;
    fn activeStreamCount(): usize;
    fn getStats(): H2DoHStats;
    fn outBufferSlice(): &[]u8;
    fn initiateHandshake(_: auto, alloc: std.mem.Allocator): void ! ProtoErr;
    fn openPostStream(_: auto, alloc: std.mem.Allocator, original_dns_id: u16, dns_payload: &[]u8): u32 ! ProtoErr;
    fn sendPing(_: auto, alloc: std.mem.Allocator, opaque_data: [8]u8, is_ack: bool): void ! ProtoErr;
    fn sendGoAway(_: auto, alloc: std.mem.Allocator, last_stream_id: u32, error_code: H2DoHErrorCode): void ! ProtoErr;
    fn sendWindowUpdate(_: auto, alloc: std.mem.Allocator, stream_id: u32, increment: u32): void ! ProtoErr;
    fn processIncomingFrame(_: auto, alloc: std.mem.Allocator, hdr: H2DoHFrameHeader, payload: &[]u8): DnsResponse? ! ProtoErr;
    fn drainOutFrames(_: auto, alloc: std.mem.Allocator): []u8 ! ProtoErr;
}

export enum DoqErrorCode {
    NoError = 0,
    InternalError = 1,
    ProtocolError = 2,
    RequestCancelled = 3,
    ExcessiveLoad = 4,
    UnspecifiedError = 5,
    MalformedFrame = 256,
    ErrorReserved = 3499682398
}

export class QuicConfig {
    sni_name: [256]u8,
    sni_len: usize,
    alpn: [16]u8,
    alpn_len: usize,
    idle_timeout_ms: u64,
    max_concurrent_bidi_streams: u64,
    max_udp_payload_size: u16,
    enable_0rtt: bool,
    strict_zero_message_id: bool,
    fn init(sni_name: &[]u8): QuicConfig ! ProtoErr;
    fn getSniName(_: auto): &[]u8;
    fn getAlpn(_: auto): &[]u8;
    fn getIdleTimeoutMs(): u64;
    fn getMaxBidiStreams(): u64;
    fn is0RttEnabled(): bool;
    fn isStrictZeroId(): bool;
    fn setIdleTimeoutMs(_: auto, ms: u64);
    fn setMaxBidiStreams(_: auto, n: u64);
    fn setEnable0Rtt(_: auto, enabled: bool);
    fn setStrictZeroId(_: auto, strict: bool);
}

export fn isSafeForDoq0Rtt(request: &DnsRequest): bool;
export enum QuicStreamState {
    Open = 0,
    SendFin = 1,
    RecvFin = 2,
    Closed = 3,
    Reset = 4
}

export class QuicStream {
    stream_id: u64,
    state: QuicStreamState,
    error_code: DoqErrorCode,
    send_buf: std.ArrayListUnmanaged(u8),
    recv_buf: std.ArrayListUnmanaged(u8),
    send_fin: bool,
    recv_fin: bool,
    fn init(stream_id: u64): QuicStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getStreamId(): u64;
    fn getState(): QuicStreamState;
    fn getErrorCode(): DoqErrorCode;
    fn isClientInitiatedBidi(): bool;
    fn isSendFin(): bool;
    fn isRecvFin(): bool;
    fn sendBytes(): &[]u8;
    fn writeDnsMessage(_: auto, alloc: std.mem.Allocator, dns_wire: &[]u8): void ! ProtoErr;
    fn finishSend(_: auto);
    fn feedRecvBytes(_: auto, alloc: std.mem.Allocator, chunk: &[]u8, fin: bool): void ! ProtoErr;
    fn readDnsMessage(_: auto, alloc: std.mem.Allocator, strict_zero_id: bool): ([]u8)? ! ProtoErr;
    fn reset(_: auto, code: DoqErrorCode);
}

export class QuicStreamStats {
    streams_opened: u64,
    streams_closed: u64,
    streams_reset: u64,
    queries_sent: u64,
    responses_received: u64,
    early_data_queries: u64,
    protocol_errors: u64,
    fn zero(): QuicStreamStats;
}

export class ActiveDoqStream {
    stream: QuicStream,
    original_id: u16,
    used_0rtt: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class QuicClientStream {
    remote_addr: DnsAddr,
    config: QuicConfig,
    next_stream_id: u64,
    active: std.ArrayListUnmanaged(ActiveDoqStream),
    closed: bool,
    close_error: DoqErrorCode,
    stats: QuicStreamStats,
    fn init(remote_addr: DnsAddr, config: QuicConfig): QuicClientStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getRemoteAddr(): DnsAddr;
    fn getStats(): QuicStreamStats;
    fn activeStreamCount(): usize;
    fn isClosed(): bool;
    fn sendRequest(_: auto, alloc: std.mem.Allocator, request: &mut DnsRequest): u64 ! ProtoErr;
    fn getStreamSendBytes(_: auto, stream_id: u64): (&[]u8)?;
    fn receiveStreamBytes(_: auto, alloc: std.mem.Allocator, stream_id: u64, chunk: &[]u8, fin: bool): DnsResponse? ! ProtoErr;
    fn closeWithError(_: auto, alloc: std.mem.Allocator, code: DoqErrorCode);
}

export class QuicServer {
    bind_addr: DnsAddr,
    strict_zero_id: bool,
    stats: QuicStreamStats,
    fn init(bind_addr: DnsAddr): QuicServer;
    fn getBindAddr(): DnsAddr;
    fn getStats(): QuicStreamStats;
    fn decodeQueryStream(_: auto, alloc: std.mem.Allocator, stream_id: u64, stream_bytes: &[]u8): DnsMessage ! ProtoErr;
    fn encodeResponseStream(_: auto, alloc: std.mem.Allocator, stream_id: u64, msg: &DnsMessage): []u8 ! ProtoErr;
}

export fn mdnsIpv4Addr(): DnsAddr;
export fn mdnsIpv6Addr(): DnsAddr;
export enum MdnsQueryType {
    OneShot = 0,
    OneShotJoin = 1,
    OneShotRefresh = 2,
    Continuous = 3
}

export fn isMdnsLocalDomain(name: Name): bool;
export fn isMdnsLinkLocalReverse(name: Name): bool;
export fn isValidMdnsName(name: Name): bool;
export fn hasCacheFlushBit(raw_rrclass: u16): bool;
export fn withCacheFlushBit(raw_rrclass: u16): u16;
export fn stripCacheFlushBit(raw_rrclass: u16): u16;
export class MdnsHeaderCompliance {
    valid: bool,
    nonzero_opcode: bool,
    nonzero_rcode: bool,
    response_missing_aa: bool,
    query_has_rd: bool,
    fn isCompliant(): bool;
}

export fn checkMdnsHeaderCompliance(h: Header): MdnsHeaderCompliance;
export class MdnsKnownAnswer {
    name: LowerName,
    record_type: RecordType,
    remaining_ttl: u32,
    fn fromRecord(rec: &Record): MdnsKnownAnswer;
    fn shouldSuppress(auth_rec: &Record): bool;
}

export fn countUnsuppressedAnswers(auth_records: &[]Record, known_answers: &[]MdnsKnownAnswer): usize;
export class MdnsStreamStats {
    queries_sent: u64,
    responses_received: u64,
    unicast_queries: u64,
    multicast_queries: u64,
    invalid_packets_dropped: u64,
    known_answers_attached: u64,
    fn zero(): MdnsStreamStats;
}

export class MdnsStream {
    multicast_addr: DnsAddr,
    query_type: MdnsQueryType,
    hop_limit: u8,
    joined: bool,
    outbound: std.ArrayListUnmanaged(SerialMessage),
    inbound: std.ArrayListUnmanaged(SerialMessage),
    stats: MdnsStreamStats,
    fn init(multicast_addr: DnsAddr, query_type: MdnsQueryType): MdnsStream ! ProtoErr;
    fn newIpv4(query_type: MdnsQueryType): MdnsStream;
    fn newIpv6(query_type: MdnsQueryType): MdnsStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getMulticastAddr(): DnsAddr;
    fn getQueryType(): MdnsQueryType;
    fn isJoined(): bool;
    fn getHopLimit(): u8;
    fn getStats(): MdnsStreamStats;
    fn outboundCount(): usize;
    fn inboundCount(): usize;
    fn sendPacket(_: auto, alloc: std.mem.Allocator, msg: SerialMessage): void ! ProtoErr;
    fn popOutbound(_: auto): SerialMessage?;
    fn feedInbound(_: auto, alloc: std.mem.Allocator, msg: SerialMessage): void ! ProtoErr;
    fn popInbound(_: auto): SerialMessage?;
}

export class MdnsClientStream {
    stream: MdnsStream,
    strict_local_domain: bool,
    known_answers: std.ArrayListUnmanaged(Record),
    fn init(multicast_addr: DnsAddr, query_type: MdnsQueryType): MdnsClientStream ! ProtoErr;
    fn newIpv4(query_type: MdnsQueryType): MdnsClientStream;
    fn newIpv6(query_type: MdnsQueryType): MdnsClientStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setStrictLocalDomain(_: auto, strict: bool);
    fn getStats(): MdnsStreamStats;
    fn getMulticastAddr(): DnsAddr;
    fn addKnownAnswer(_: auto, alloc: std.mem.Allocator, rec: Record): void ! ProtoErr;
    fn sendQuery(_: auto, alloc: std.mem.Allocator, q: Query): void ! ProtoErr;
    fn popOutgoing(_: auto): SerialMessage?;
    fn receivePacket(_: auto, alloc: std.mem.Allocator, serial: &SerialMessage): DnsResponse? ! ProtoErr;
}

export class MdnsServiceDescriptor {
    service_type: Name,
    instance_name: Name,
    host_target: Name,
    port: u16,
    priority: u16,
    weight: u16,
    fn init(service_type_ascii: &[]u8, instance_ascii: &[]u8, host_ascii: &[]u8, port: u16): MdnsServiceDescriptor ! ProtoErr;
    fn buildAnnouncementMessage(alloc: std.mem.Allocator): DnsMessage ! ProtoErr;
}

export enum AclAction {
    Allow = 0,
    Deny = 1,
    AllowUpdate = 2,
    AllowAxfr = 3
}

export class CidrRule {
    is_v6: bool,
    network: [16]u8,
    prefix_len: u8,
    action: AclAction,
    fn initV4(net: [4]u8, prefix_len: u8, action: AclAction): CidrRule ! ProtoErr;
    fn initV6(net: [16]u8, prefix_len: u8, action: AclAction): CidrRule ! ProtoErr;
    fn matches(addr: DnsAddr): bool;
}

export class AccessControlList {
    rules: std.ArrayListUnmanaged(CidrRule),
    default_allow_query: bool,
    default_allow_update: bool,
    default_allow_axfr: bool,
    fn init(): AccessControlList;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addRule(_: auto, alloc: std.mem.Allocator, rule: CidrRule): void ! ProtoErr;
    fn canQuery(addr: DnsAddr): bool;
    fn canUpdate(addr: DnsAddr): bool;
    fn canAxfr(addr: DnsAddr): bool;
}

export class ZoneAuthority {
    origin: Name,
    lower_origin: LowerName,
    dns_class: DNSClass,
    serial: u32,
    allow_dynamic_update: bool,
    records: RrsetMap,
    fn init(origin: Name, dns_class: DNSClass, serial: u32): ZoneAuthority;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getOrigin(): Name;
    fn getSerial(): u32;
    fn setAllowDynamicUpdate(_: auto, allow: bool);
    fn allowsDynamicUpdate(): bool;
    fn recordCount(): usize;
    fn upsertRecord(_: auto, alloc: std.mem.Allocator, rec: Record): bool ! ProtoErr;
    fn resolveQuery(_: auto, alloc: std.mem.Allocator, request: &DnsMessage, q: Query): DnsMessage ! ProtoErr;
}

export class ZoneAuthorityStore {
    zones: std.ArrayListUnmanaged(ZoneAuthority),
    fn empty(): ZoneAuthorityStore;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn addZone(_: auto, alloc: std.mem.Allocator, zone: ZoneAuthority): void ! ProtoErr;
    fn findBestZoneMut(_: auto, qname: Name): (&mut ZoneAuthority)?;
}

export class DnsRequestContext {
    client_addr: DnsAddr,
    protocol: Protocol,
    received_at_sec: u64,
    wire_len: usize,
    tls_authenticated: bool,
    fn init(client_addr: DnsAddr, protocol: Protocol, now_sec: u64, wire_len: usize): DnsRequestContext;
}

export class QueryAuditEntry {
    timestamp_sec: u64,
    client_addr: DnsAddr,
    protocol: Protocol,
    op_code: OpCode,
    response_code: ResponseCode,
    answer_count: u16,
    truncated: bool,
    rate_limited: bool,
}

export class QueryAuditLog {
    entries: [64]QueryAuditEntry,
    write_pos: usize,
    total_recorded: u64,
    fn init(): QueryAuditLog;
    fn record(_: auto, entry: QueryAuditEntry);
    fn totalRecorded(): u64;
    fn latest(): QueryAuditEntry?;
}

export class DnsServerStats {
    queries_handled: u64,
    updates_handled: u64,
    refused_by_acl: u64,
    rate_limited_dropped: u64,
    rate_limited_slipped: u64,
    form_errors: u64,
    fn zero(): DnsServerStats;
}

export class DnsServerRouter {
    store: ZoneAuthorityStore,
    acl: AccessControlList,
    rrl: UdpRateLimiter,
    audit: QueryAuditLog,
    enable_udp_rrl: bool,
    server_max_udp_payload: usize,
    stats: DnsServerStats,
    fn init(): DnsServerRouter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn storeMut(_: auto): &mut ZoneAuthorityStore;
    fn aclMut(_: auto): &mut AccessControlList;
    fn getStats(): DnsServerStats;
    fn getAuditLog(_: auto): &QueryAuditLog;
    fn setEnableUdpRrl(_: auto, enabled: bool);
    fn handleMessage(_: auto, alloc: std.mem.Allocator, request: &DnsMessage, ctx: DnsRequestContext): DnsMessage? ! ProtoErr;
}

export class DecodedVarInt {
    value: u64,
    consumed: usize,
}

export fn quicVarIntEncodedLen(val: u64): usize ! ProtoErr;
export fn encodeQuicVarIntInto(dst: []u8, val: u64): usize ! ProtoErr;
export fn decodeQuicVarInt(src: &[]u8): DecodedVarInt ! ProtoErr;
export enum H3DoHFrameType {
    Data = 0,
    Headers = 1,
    CancelPush = 3,
    Settings = 4,
    PushPromise = 5,
    GoAway = 7,
    MaxPushId = 13
}

export class DecodedH3Frame {
    frame_type: H3DoHFrameType,
    payload: &[]u8,
    consumed: usize,
}

export fn encodeH3Frame(alloc: std.mem.Allocator, frame_type: H3DoHFrameType, payload: &[]u8): []u8 ! ProtoErr;
export fn decodeH3Frame(buf: &[]u8): DecodedH3Frame? ! ProtoErr;
export class H3DoHClient {
    remote_addr: DnsAddr,
    next_stream_id: u64,
    queries_encoded: u64,
    responses_decoded: u64,
    fn init(remote_addr: DnsAddr): H3DoHClient;
    fn nextStreamId(_: auto): u64;
    fn encodeQueryFrames(_: auto, alloc: std.mem.Allocator, request: &mut DnsRequest): []u8 ! ProtoErr;
    fn decodeResponseFrames(_: auto, alloc: std.mem.Allocator, stream_bytes: &[]u8, original_id: u16): DnsResponse ! ProtoErr;
}

export class Query0x20Randomizer {
    prng: TransactionIdGenerator,
    fn init(seed: u64): Query0x20Randomizer;
    fn randomizeName(_: auto, original: Name): Name ! ProtoErr;
    fn verifyEchoedCase(sent_randomized: Name, response_msg: &DnsMessage): bool;
}

export class ForwarderRule {
    domain_suffix: Name,
    upstream_addr: DnsAddr,
    protocol: Protocol,
    strip_client_subnet: bool,
    priority: u16,
    fn init(domain_suffix: Name, upstream_addr: DnsAddr, protocol: Protocol): ForwarderRule;
}

export class ConditionalForwarder {
    rules: std.ArrayListUnmanaged(ForwarderRule),
    default_upstream: DnsAddr,
    default_protocol: Protocol,
    fn init(default_upstream: DnsAddr, default_protocol: Protocol): ConditionalForwarder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addRule(_: auto, alloc: std.mem.Allocator, rule: ForwarderRule): void ! ProtoErr;
    fn routeQuery(qname: Name): ForwarderRule;
    fn sanitizePrivacyOptions(alloc: std.mem.Allocator, msg: &mut DnsMessage): usize;
}

