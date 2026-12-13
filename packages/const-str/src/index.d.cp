// Type definitions for CP

export enum Ordering {
    Less,
    Equal,
    Greater
}

export fn equal(lhs: &[]u8, rhs: &[]u8): bool;
export fn compare(lhs: &[]u8, rhs: &[]u8): Ordering;
export fn eqIgnoreAsciiCase(lhs: &[]u8, rhs: &[]u8): bool;
export fn cmpIgnoreAsciiCase(lhs: &[]u8, rhs: &[]u8): Ordering;
export fn startsWith(haystack: &[]u8, prefix: &[]u8): bool;
export fn endsWith(haystack: &[]u8, suffix: &[]u8): bool;
export fn startsWithIgnoreAsciiCase(haystack: &[]u8, prefix: &[]u8): bool;
export fn endsWithIgnoreAsciiCase(haystack: &[]u8, suffix: &[]u8): bool;
export fn stripPrefix(haystack: &[]u8, prefix: &[]u8): (&[]u8)?;
export fn stripSuffix(haystack: &[]u8, suffix: &[]u8): (&[]u8)?;
export fn find(haystack: &[]u8, needle: &[]u8): usize?;
export fn rfind(haystack: &[]u8, needle: &[]u8): usize?;
export fn contains(haystack: &[]u8, needle: &[]u8): bool;
export fn countOccurrences(haystack: &[]u8, needle: &[]u8): usize;
export fn indexOfByte(haystack: &[]u8, b: u8): usize?;
export fn lastIndexOfByte(haystack: &[]u8, b: u8): usize?;
export fn indexOfAny(haystack: &[]u8, set: &[]u8): usize?;
export fn isAscii(s: &[]u8): bool;
export fn isAsciiWhitespace(b: u8): bool;
export fn isAsciiDigit(b: u8): bool;
export fn isAsciiHexdigit(b: u8): bool;
export fn isAsciiLowercase(b: u8): bool;
export fn isAsciiUppercase(b: u8): bool;
export fn isAsciiAlphabetic(b: u8): bool;
export fn isAsciiAlphanumeric(b: u8): bool;
export fn isAsciiControl(b: u8): bool;
export fn isAsciiGraphic(b: u8): bool;
export fn isAsciiPunctuation(b: u8): bool;
export fn asciiToLower(b: u8): u8;
export fn asciiToUpper(b: u8): u8;
export fn trimAsciiStart(s: &[]u8): &[]u8;
export fn trimAsciiEnd(s: &[]u8): &[]u8;
export fn trimAscii(s: &[]u8): &[]u8;
export fn trimStartMatches(s: &[]u8, chars: &[]u8): &[]u8;
export fn trimEndMatches(s: &[]u8, chars: &[]u8): &[]u8;
export fn trimMatches(s: &[]u8, chars: &[]u8): &[]u8;
export fn concatBytes(allocator: std.mem.Allocator, parts: &[]&[]u8): ![]u8;
export fn reverseBytes(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toFixedByteArray(comptime N: usize, s: &[]u8): [N]u8;
export fn commonPrefix(a: &[]u8, b: &[]u8): &[]u8;
export fn commonSuffix(a: &[]u8, b: &[]u8): &[]u8;
export enum Utf8Error {
    InvalidByte,
    UnexpectedEof,
    OverlongEncoding,
    SurrogateCodepoint,
    CodepointTooLarge
}

export class DecodedChar {
    codepoint: u21,
    byte_len: usize,
}

export fn utf8LeadByteLen(first: u8): usize;
export fn charLenUtf8(cp: u21): usize;
export fn isValidScalar(cp: u32): bool;
export fn encodeUtf8Char(cp: u21, dst: &mut [4]u8): usize ! Utf8Error;
export fn decodeUtf8Char(bytes: &[]u8): DecodedChar ! Utf8Error;
export fn validateUtf8(bytes: &[]u8): void ! Utf8Error;
export fn isValidUtf8(bytes: &[]u8): bool;
export fn fromUtf8(bytes: &[]u8): &[]u8 ! Utf8Error;
export fn fromUtf8Lossy(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn countChars(s: &[]u8): usize;
export fn isCharBoundary(s: &[]u8, idx: usize): bool;
export fn toCharArray(allocator: std.mem.Allocator, s: &[]u8): ![]u21;
export fn toByteArray(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn fromCharArray(allocator: std.mem.Allocator, chars: &[]u21): ![]u8;
export fn nthChar(s: &[]u8, n: usize): u21?;
export fn reverseChars(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn charSubstr(s: &[]u8, char_start: usize, char_len: usize): &[]u8;
export class CharIndex {
    index: usize,
    codepoint: u21,
}

export class CharIndicesIter {
    src: &[]u8,
    pos: usize,
    fn init(src: &[]u8): CharIndicesIter;
    fn next(_: auto): CharIndex?;
}

export enum Utf16Error {
    LoneLeadingSurrogate,
    LoneTrailingSurrogate,
    InvalidCodepoint,
    OutOfMemory
}

export fn isHighSurrogate(unit: u16): bool;
export fn isLowSurrogate(unit: u16): bool;
export fn charLenUtf16(cp: u21): usize;
export fn utf16Len(s: &[]u8): usize;
export fn encodeUtf16Char(cp: u21, dst: &mut [2]u16): usize;
export fn decodeSurrogatePair(high: u16, low: u16): u21 ! Utf16Error;
export fn encodeUtf16(allocator: std.mem.Allocator, s: &[]u8): ![]u16;
export fn encodeUtf16Z(allocator: std.mem.Allocator, s: &[]u8): ![]u16;
export fn decodeUtf16(allocator: std.mem.Allocator, units: &[]u16): []u8 ! Utf16Error;
export fn encodeUtf32(allocator: std.mem.Allocator, s: &[]u8): ![]u32;
export fn encodeUtf32Z(allocator: std.mem.Allocator, s: &[]u8): ![]u32;
export fn decodeUtf32(allocator: std.mem.Allocator, units: &[]u32): []u8 ! Utf16Error;
export fn encodeUtf8Z(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export enum CaseStyle {
    Lower,
    Upper,
    Camel,
    LowerCamel,
    UpperCamel,
    Pascal,
    Snake,
    ShoutySnake,
    Kebab,
    ShoutyKebab,
    Train,
    Title,
    Flat,
    UpperFlat,
    Ada,
    Cobol
}

export fn toAsciiLowercase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toAsciiUppercase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn swapAsciiCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn capitalize(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn decapitalize(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn splitCaseWords(allocator: std.mem.Allocator, s: &[]u8): ![]&[]u8;
export fn toLowerCamelCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toUpperCamelCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toPascalCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toCamelCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toSnakeCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toShoutySnakeCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toKebabCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toShoutyKebabCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toTrainCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toTitleCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toAdaCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toFlatCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toUpperFlatCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn convertCase(allocator: std.mem.Allocator, s: &[]u8, style: CaseStyle): ![]u8;
export class SplitPair {
    left: &[]u8,
    right: &[]u8,
}

export fn splitOnce(s: &[]u8, sep: &[]u8): SplitPair?;
export fn rsplitOnce(s: &[]u8, sep: &[]u8): SplitPair?;
export fn split(allocator: std.mem.Allocator, s: &[]u8, sep: &[]u8): ![]&[]u8;
export fn splitInclusive(allocator: std.mem.Allocator, s: &[]u8, sep: &[]u8): ![]&[]u8;
export fn splitTerminator(allocator: std.mem.Allocator, s: &[]u8, sep: &[]u8): ![]&[]u8;
export fn splitN(allocator: std.mem.Allocator, s: &[]u8, sep: &[]u8, max_parts: usize): ![]&[]u8;
export fn rsplit(allocator: std.mem.Allocator, s: &[]u8, sep: &[]u8): ![]&[]u8;
export fn rsplitN(allocator: std.mem.Allocator, s: &[]u8, sep: &[]u8, max_parts: usize): ![]&[]u8;
export fn splitAny(allocator: std.mem.Allocator, s: &[]u8, delims: &[]u8): ![]&[]u8;
export fn splitAsciiWhitespace(allocator: std.mem.Allocator, s: &[]u8): ![]&[]u8;
export fn splitLines(allocator: std.mem.Allocator, s: &[]u8): ![]&[]u8;
export fn countLines(s: &[]u8): usize;
export fn countWords(s: &[]u8): usize;
export fn join(allocator: std.mem.Allocator, parts: &[]&[]u8, sep: &[]u8): ![]u8;
export fn squish(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export class SplitIter {
    src: &[]u8,
    sep: &[]u8,
    pos: usize,
    done: bool,
    fn init(src: &[]u8, sep: &[]u8): SplitIter;
    fn next(_: auto): (&[]u8)?;
}

export fn replace(allocator: std.mem.Allocator, s: &[]u8, needle: &[]u8, to: &[]u8): ![]u8;
export fn replacen(allocator: std.mem.Allocator, s: &[]u8, needle: &[]u8, to: &[]u8, count: usize): ![]u8;
export fn replaceFirst(allocator: std.mem.Allocator, s: &[]u8, needle: &[]u8, to: &[]u8): ![]u8;
export fn replaceLast(allocator: std.mem.Allocator, s: &[]u8, needle: &[]u8, to: &[]u8): ![]u8;
export fn replaceByte(allocator: std.mem.Allocator, s: &[]u8, old_b: u8, new_b: u8): ![]u8;
export fn replaceRange(allocator: std.mem.Allocator, s: &[]u8, start: usize, end: usize, replacement: &[]u8): ![]u8;
export fn removeAll(allocator: std.mem.Allocator, s: &[]u8, needle: &[]u8): ![]u8;
export fn repeat(allocator: std.mem.Allocator, s: &[]u8, n: usize): ![]u8;
export fn concat(allocator: std.mem.Allocator, parts: &[]&[]u8): ![]u8;
export fn concat2(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;
export fn concat3(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8, c: &[]u8): ![]u8;
export fn ensurePrefix(allocator: std.mem.Allocator, s: &[]u8, prefix: &[]u8): ![]u8;
export fn ensureSuffix(allocator: std.mem.Allocator, s: &[]u8, suffix: &[]u8): ![]u8;
export fn insertAt(allocator: std.mem.Allocator, s: &[]u8, idx: usize, ins: &[]u8): ![]u8;
export fn padLeft(allocator: std.mem.Allocator, s: &[]u8, width: usize, pad_char: u8): ![]u8;
export fn padRight(allocator: std.mem.Allocator, s: &[]u8, width: usize, pad_char: u8): ![]u8;
export fn padCenter(allocator: std.mem.Allocator, s: &[]u8, width: usize, pad_char: u8): ![]u8;
export fn truncateWithEllipsis(allocator: std.mem.Allocator, s: &[]u8, max_len: usize, ellipsis: &[]u8): ![]u8;
export enum CodecError {
    OddLength,
    InvalidHexDigit,
    InteriorNul,
    MissingNulTerminator,
    InvalidBase64,
    InvalidPercentEscape,
    OutOfMemory
}

export fn hexNibble(c: u8): u8 ! CodecError;
export fn hexEncodeLower(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn hexEncodeUpper(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn hexDecode(allocator: std.mem.Allocator, hex_str: &[]u8): []u8 ! CodecError;
export fn hexDecodeIgnoreWhitespace(allocator: std.mem.Allocator, hex_str: &[]u8): []u8 ! CodecError;
export fn isValidHex(s: &[]u8): bool;
export fn hexFormatSpaced(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn toCStr(allocator: std.mem.Allocator, bytes: &[]u8): [:0]u8 ! CodecError;
export fn validateCStrBytes(bytes: &[]u8): &[]u8 ! CodecError;
export fn cstrLen(bytes: &[]u8): usize;
export fn base64Encode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn base64Decode(allocator: std.mem.Allocator, input: &[]u8): []u8 ! CodecError;
export fn percentEncode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn percentDecode(allocator: std.mem.Allocator, input: &[]u8): []u8 ! CodecError;
export enum ParseError {
    EmptyInput,
    InvalidDigit,
    InvalidRadix,
    Overflow,
    Underflow,
    InvalidBool,
    InvalidChar,
    InvalidFloat
}

export fn parseBool(s: &[]u8): bool ! ParseError;
export fn parseChar(s: &[]u8): u21 ! ParseError;
export fn parseU128Radix(s: &[]u8, radix: u8): u128 ! ParseError;
export fn parseI128Radix(s: &[]u8, radix: u8): i128 ! ParseError;
export fn parseU8(s: &[]u8): u8 ! ParseError;
export fn parseU16(s: &[]u8): u16 ! ParseError;
export fn parseU32(s: &[]u8): u32 ! ParseError;
export fn parseU64(s: &[]u8): u64 ! ParseError;
export fn parseU128(s: &[]u8): u128 ! ParseError;
export fn parseUsize(s: &[]u8): usize ! ParseError;
export fn parseI8(s: &[]u8): i8 ! ParseError;
export fn parseI16(s: &[]u8): i16 ! ParseError;
export fn parseI32(s: &[]u8): i32 ! ParseError;
export fn parseI64(s: &[]u8): i64 ! ParseError;
export fn parseI128(s: &[]u8): i128 ! ParseError;
export fn parseIsize(s: &[]u8): isize ! ParseError;
export fn parseHexU32(s: &[]u8): u32 ! ParseError;
export fn parseHexU64(s: &[]u8): u64 ! ParseError;
export fn parseBinU64(s: &[]u8): u64 ! ParseError;
export fn parseOctU64(s: &[]u8): u64 ! ParseError;
export fn parseF64(s: &[]u8): f64 ! ParseError;
export fn parseF32(s: &[]u8): f32 ! ParseError;
export fn boolToStr(b: bool): &[]u8;
export fn uintToStrRadix(allocator: std.mem.Allocator, val: u128, radix: u8, uppercase: bool): ![]u8;
export fn intToStrRadix(allocator: std.mem.Allocator, val: i128, radix: u8, uppercase: bool): ![]u8;
export fn intToStr(allocator: std.mem.Allocator, val: i128): ![]u8;
export fn uintToStr(allocator: std.mem.Allocator, val: u128): ![]u8;
export fn charToUtf8Str(allocator: std.mem.Allocator, cp: u21): ![]u8;
export fn floatToStr(allocator: std.mem.Allocator, val: f64): ![]u8;
export enum AddrParseError {
    EmptyInput,
    InvalidIpv4,
    InvalidIpv6,
    InvalidPort,
    InvalidSocketAddr,
    InvalidBracket,
    InvalidScopeId
}

export class Ipv4Addr {
    octets: [4]u8,
    fn init(a: u8, b: u8, c: u8, d: u8): Ipv4Addr;
    fn localhost(): Ipv4Addr;
    fn unspecified(): Ipv4Addr;
    fn broadcast(): Ipv4Addr;
    fn toU32(): u32;
    fn fromU32(ip: u32): Ipv4Addr;
    fn eql(other: Ipv4Addr): bool;
    fn isUnspecified(): bool;
    fn isLoopback(): bool;
    fn isBroadcast(): bool;
    fn isMulticast(): bool;
    fn isLinkLocal(): bool;
    fn isPrivate(): bool;
    fn isDocumentation(): bool;
    fn toIpv6Mapped(): Ipv6Addr;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export class Ipv6Addr {
    segments: [8]u16,
    fn init(a: u16, b: u16, c: u16, d: u16, e: u16, f: u16, g: u16, h: u16): Ipv6Addr;
    fn localhost(): Ipv6Addr;
    fn unspecified(): Ipv6Addr;
    fn octets(): [16]u8;
    fn toU128(): u128;
    fn eql(other: Ipv6Addr): bool;
    fn isUnspecified(): bool;
    fn isLoopback(): bool;
    fn isMulticast(): bool;
    fn isUnicastLinkLocal(): bool;
    fn isUniqueLocal(): bool;
    fn toIpv4Mapped(): Ipv4Addr?;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export union IpAddr {
    V4: Ipv4Addr,
    V6: Ipv6Addr,
    fn isIpv4(): bool;
    fn isIpv6(): bool;
    fn isLoopback(): bool;
    fn isUnspecified(): bool;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export class SocketAddrV4 {
    ip: Ipv4Addr,
    port: u16,
    fn init(ip: Ipv4Addr, port: u16): SocketAddrV4;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export class SocketAddrV6 {
    ip: Ipv6Addr,
    port: u16,
    flowinfo: u32,
    scope_id: u32,
    fn init(ip: Ipv6Addr, port: u16, flowinfo: u32, scope_id: u32): SocketAddrV6;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export union SocketAddr {
    V4: SocketAddrV4,
    V6: SocketAddrV6,
    fn port(): u16;
    fn ip(): IpAddr;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export fn parseIpv4Addr(s: &[]u8): Ipv4Addr ! AddrParseError;
export fn parseIpv6Addr(s: &[]u8): Ipv6Addr ! AddrParseError;
export fn parseIpAddr(s: &[]u8): IpAddr ! AddrParseError;
export fn parseSocketAddrV4(s: &[]u8): SocketAddrV4 ! AddrParseError;
export fn parseSocketAddrV6(s: &[]u8): SocketAddrV6 ! AddrParseError;
export fn parseSocketAddr(s: &[]u8): SocketAddr ! AddrParseError;
export enum AlignMode {
    None,
    Left,
    Center,
    Right
}

export enum FmtKind {
    Display,
    Debug,
    LowerHex,
    UpperHex,
    Binary,
    Octal
}

export class FormatSpec {
    fill: u8,
    align_mode: AlignMode,
    sign_plus: bool,
    alternate: bool,
    zero_pad: bool,
    width: usize?,
    precision: usize?,
    kind: FmtKind,
}

export union FormatArg {
    Str: &[]u8,
    Bool: bool,
    Char: u21,
    Signed: i128,
    Unsigned: u128,
    Float: f64,
}

export enum FormatError {
    UnmatchedBrace,
    InvalidFormatSpec,
    ArgumentIndexOutOfBounds,
    OutOfMemory
}

export fn parseFormatSpec(spec_str: &[]u8): FormatSpec ! FormatError;
export fn formatArgs(allocator: std.mem.Allocator, template: &[]u8, args: &[]FormatArg): []u8 ! FormatError;
export fn escapeDebug(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn quoteStr(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn escapeDebugChar(allocator: std.mem.Allocator, cp: u21): ![]u8;
export class UpperEntry {
    upper: u8,
    count: u8,
}

export fn isPrintable(cp: u21): bool;
export fn isAllPrintable(s: &[]u8): bool;
export fn sanitizePrintable(allocator: std.mem.Allocator, s: &[]u8, replacement: &[]u8): ![]u8;
export fn sortedStrings(allocator: std.mem.Allocator, items: &[]&[]u8): ![]&[]u8;
export fn sortedStringsDesc(allocator: std.mem.Allocator, items: &[]&[]u8): ![]&[]u8;
export fn sortedStringsIgnoreCase(allocator: std.mem.Allocator, items: &[]&[]u8): ![]&[]u8;
export fn sortSliceAsc(items: []&[]u8);
export fn sortSliceDesc(items: []&[]u8);
export fn isSortedStrings(items: &[]&[]u8): bool;
export fn sortedUniqueStrings(allocator: std.mem.Allocator, items: &[]&[]u8): ![]&[]u8;
export fn binarySearchStrings(sorted_items: &[]&[]u8, target: &[]u8): usize?;
export fn minString(items: &[]&[]u8): (&[]u8)?;
export fn maxString(items: &[]&[]u8): (&[]u8)?;
export fn sortedBytes(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn chainSlices(allocator: std.mem.Allocator, a: &[]&[]u8, b: &[]&[]u8): ![]&[]u8;
export fn unwrapOr(opt: (&[]u8)?, fallback: &[]u8): &[]u8;
export fn unwrapOrEmpty(opt: (&[]u8)?): &[]u8;
export enum ValidationError {
    EmptyInput,
    InvalidHeaderName,
    InvalidHeaderValue,
    InvalidHttpMethod,
    InvalidUri,
    UnbalancedParen,
    UnbalancedBracket,
    UnbalancedBrace,
    TrailingBackslash,
    EmptyQuantifierTarget
}

export fn isValidHeaderName(name: &[]u8): bool;
export fn verifiedHeaderName(name: &[]u8): &[]u8 ! ValidationError;
export fn isValidHeaderValue(val: &[]u8): bool;
export fn verifiedHeaderValue(val: &[]u8): &[]u8 ! ValidationError;
export fn isValidHttpMethod(method: &[]u8): bool;
export fn isStandardHttpMethod(method: &[]u8): bool;
export fn isValidUri(uri: &[]u8): bool;
export fn verifiedUri(uri: &[]u8): &[]u8 ! ValidationError;
export fn isRegexMeta(c: u8): bool;
export fn escapeRegex(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn validateRegexSyntax(pattern: &[]u8): void ! ValidationError;
export fn verifiedRegex(pattern: &[]u8): &[]u8 ! ValidationError;
export enum FixedBufError {
    BufferOverflow
}

export fn FixedStr(comptime CAP: usize): type;
export fn fixedConcat(comptime CAP: usize, parts: &[]&[]u8): FixedStr(CAP) ! FixedBufError;
export fn fixedRepeat(comptime CAP: usize, s: &[]u8, count: usize): FixedStr(CAP) ! FixedBufError;
export fn fixedReplace(comptime CAP: usize, s: &[]u8, needle: &[]u8, to: &[]u8): FixedStr(CAP) ! FixedBufError;
export fn fixedSquish(comptime CAP: usize, s: &[]u8): FixedStr(CAP) ! FixedBufError;
export fn fixedLowercase(comptime CAP: usize, s: &[]u8): FixedStr(CAP) ! FixedBufError;
export fn fixedUppercase(comptime CAP: usize, s: &[]u8): FixedStr(CAP) ! FixedBufError;
export fn fixedHexLower(comptime CAP: usize, bytes: &[]u8): FixedStr(CAP) ! FixedBufError;
export fn fixedIntToStr(comptime CAP: usize, val: i128): FixedStr(CAP) ! FixedBufError;
export fn fixedUintToStr(comptime CAP: usize, val: u128): FixedStr(CAP) ! FixedBufError;
export class SplitAtResult {
    head: &[]u8,
    tail: &[]u8,
}

export fn splitAt(s: &[]u8, mid: usize): SplitAtResult;
export fn splitAtChecked(s: &[]u8, mid: usize): SplitAtResult?;
export fn startsWithAny(s: &[]u8, prefixes: &[]&[]u8): bool;
export fn endsWithAny(s: &[]u8, suffixes: &[]&[]u8): bool;
export fn findIgnoreAsciiCase(haystack: &[]u8, needle: &[]u8): usize?;
export fn rfindIgnoreAsciiCase(haystack: &[]u8, needle: &[]u8): usize?;
export fn containsIgnoreAsciiCase(haystack: &[]u8, needle: &[]u8): bool;
export fn stripPrefixIgnoreAsciiCase(s: &[]u8, prefix: &[]u8): (&[]u8)?;
export fn stripSuffixIgnoreAsciiCase(s: &[]u8, suffix: &[]u8): (&[]u8)?;
export class LinesIter {
    src: &[]u8,
    pos: usize,
    fn init(src: &[]u8): LinesIter;
    fn next(_: auto): (&[]u8)?;
}

export class WordsIter {
    src: &[]u8,
    pos: usize,
    fn init(src: &[]u8): WordsIter;
    fn next(_: auto): (&[]u8)?;
}

export fn indentLines(allocator: std.mem.Allocator, s: &[]u8, prefix: &[]u8): ![]u8;
export fn dedentLines(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn fnv1aHash64(bytes: &[]u8): u64;
export fn fnv1aHash32(bytes: &[]u8): u32;
export fn djb2Hash64(bytes: &[]u8): u64;
export fn hammingDistance(a: &[]u8, b: &[]u8): usize?;
export fn levenshteinDistance(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): !usize;
export fn globMatch(pattern: &[]u8, text: &[]u8): bool;
export fn isAsciiIdentifier(s: &[]u8): bool;
export fn wrapText(allocator: std.mem.Allocator, text: &[]u8, max_width: usize): ![]u8;
export fn countByte(s: &[]u8, b: u8): usize;
export fn isAllAsciiDigits(s: &[]u8): bool;
export fn isBlank(s: &[]u8): bool;
export fn isPalindromeBytes(s: &[]u8): bool;
export fn stripSurrounding(s: &[]u8, open_c: u8, close_c: u8): &[]u8;
export fn sliceBetween(s: &[]u8, open_delim: &[]u8, close_delim: &[]u8): (&[]u8)?;
