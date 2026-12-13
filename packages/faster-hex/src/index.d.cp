// Type definitions for CP

export enum ErrorKind {
    InvalidChar,
    OutputTooSmall,
    LengthMismatch,
    OddLength,
    Overflow
}

export class HexError {
    kind: ErrorKind,
    index: usize,
    byte: u8,
    required: usize,
    expected: usize,
    actual: usize,
    fn invalidChar(idx: usize, bad_byte: u8): HexError;
    fn outputTooSmall(req: usize): HexError;
    fn lengthMismatch(exp: usize, act: usize): HexError;
    fn oddLength(): HexError;
    fn overflow(): HexError;
    fn eql(other: HexError): bool;
    fn toDisplayString(allocator: std.mem.Allocator): ![]u8;
    fn formatInto(buf: []u8): ![]u8;
    fn hashCode(): u64;
}

export enum Vectorization {
    None = 0,
    SSE41 = 1,
    AVX2 = 2,
    Neon = 3,
    AVX512 = 128
}

export fn vectorizationSupport(): Vectorization;
export enum CheckCase {
    None,
    Lower,
    Upper
}

export fn initUnhexArray(check_case: CheckCase): [256]u8;
export fn initUnhex4Array(check_case: CheckCase): [256]u8;
export fn initEncodePairs(alphabet: [16]u8): [256][2]u8;
export fn unhexTableForCase(check_case: CheckCase): &[256]u8;
export fn unhex4TableForCase(check_case: CheckCase): &[256]u8;
export fn pairsTableForCase(upper_case: bool): &[256][2]u8;
export fn isHexByte(b: u8, check_case: CheckCase): bool;
export fn decodeNibble(b: u8, check_case: CheckCase): u8?;
export fn encodeNibble(nibble: u8, upper_case: bool): u8;
export class SimdAppendStatus {
    ok: bool,
    fail_offset: usize,
}

export fn simdEncodeBlock16(src: &[]u8, dst: []u8, upper_case: bool);
export fn simdEncodeBlock32(src: &[]u8, dst: []u8, upper_case: bool);
export fn simdEncodeSlice(src: &[]u8, dst: []u8, upper_case: bool);
export fn simdCheckWithCase(src: &[]u8, check_case: CheckCase): bool;
export fn simdCheckMixed(src: &[]u8): bool;
export fn simdDecodeShortChecked(src: &[]u8, dst: []u8, check_case: CheckCase): bool;
export fn simdDecodeBoundedChecked(src: &[]u8, dst: []u8, check_case: CheckCase): bool;
export fn simdDecodeBlock64(src: &[]u8, dst: []u8, check_case: CheckCase): bool;
export fn simdDecodeCheckedSlice(src: &[]u8, dst: []u8, check_case: CheckCase): bool;
export fn simdDecodeUncheckedSlice(src: &[]u8, dst: []u8);
export fn simdDecodeStreamOwned(src: &[]u8, dst: []u8, check_case: CheckCase): SimdAppendStatus;
export class EncodeSliceResult {
    ok: bool,
    text: []u8,
    err: HexError,
    fn success(written: []u8): EncodeSliceResult;
    fn failure(dst: []u8, e: HexError): EncodeSliceResult;
    fn isOk(): bool;
    fn isErr(): bool;
    fn unwrap(): []u8;
}

export class OwnedHexString {
    buf: std.ArrayList(u8),
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn asStr(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
}

export fn hexEncodePairs(src: &[]u8, dst: []u8, upper_case: bool);
export fn hexEncodeCustomCaseFallback(src: &[]u8, dst: []u8, upper_case: bool);
export fn hexEncodeCustom(src: &[]u8, dst: []u8, upper_case: bool): EncodeSliceResult;
export fn hexEncode(src: &[]u8, dst: []u8): EncodeSliceResult;
export fn hexEncodeUpper(src: &[]u8, dst: []u8): EncodeSliceResult;
export fn hexString(allocator: std.mem.Allocator, src: &[]u8): OwnedHexString;
export fn hexStringUpper(allocator: std.mem.Allocator, src: &[]u8): OwnedHexString;
export fn hexStringCustomCase(allocator: std.mem.Allocator, src: &[]u8, upper_case: bool): OwnedHexString;
export fn hexAppend(allocator: std.mem.Allocator, src: &[]u8, dst: &mut std.ArrayList(u8)): []u8;
export fn hexAppendUpper(allocator: std.mem.Allocator, src: &[]u8, dst: &mut std.ArrayList(u8)): []u8;
export fn hexAppendCustom(allocator: std.mem.Allocator, src: &[]u8, dst: &mut std.ArrayList(u8), upper_case: bool): []u8;
export fn encodePrefixUninit(src: &[]u8, dst: []u8, upper_case: bool);
export fn encodePrefix(src: &[]u8, dst: []u8): EncodeSliceResult;
export fn encodePrefixOdd(src: &[]u8, dst: []u8): EncodeSliceResult;
export class DecodeSliceResult {
    ok: bool,
    bytes: []u8,
    err: HexError,
    fn isOk(): bool;
    fn isErr(): bool;
    fn unwrap(): []u8;
}

export fn DecodeArrayResult(comptime N: usize): type;
export class DecodeVecResult {
    ok: bool,
    data: std.ArrayList(u8),
    allocator: std.mem.Allocator,
    err: HexError,
    fn deinit(_: auto);
    fn isOk(): bool;
    fn isErr(): bool;
    fn asSlice(): &[]u8;
}

export class ValidateResult {
    ok: bool,
    err: HexError,
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn hexCheckFallbackWithCase(src: &[]u8, check_case: CheckCase): bool;
export fn hexCheck(src: &[]u8): bool;
export fn hexCheckWithCase(src: &[]u8, check_case: CheckCase): bool;
export fn hexDecodeFallback(src: &[]u8, dst: []u8);
export fn hexDecodeUnchecked(src: &[]u8, dst: []u8);
export fn hexDecodeShortScalar(src: &[]u8, dst: []u8, check_case: CheckCase): bool;
export fn decodeChecked(src: &[]u8, dst: []u8, check_case: CheckCase): bool;
export fn decodeDiagnosed(src: &[]u8, dst: []u8, check_case: CheckCase): HexError?;
export fn diagnoseInvalid(src: &[]u8): ValidateResult;
export fn diagnoseAppendError(src: &[]u8, dst: []u8, start_offset: usize): HexError?;
export fn hexDecode(src: &[]u8, dst: []u8): DecodeSliceResult;
export fn hexDecodeWithCase(src: &[]u8, dst: []u8, check_case: CheckCase): DecodeSliceResult;
export fn hexDecodeArray(comptime N: usize, src: &[]u8): DecodeArrayResult(N);
export fn hexDecodeArrayWithCase(comptime N: usize, src: &[]u8, check_case: CheckCase): DecodeArrayResult(N);
export fn hexDecodeVec(allocator: std.mem.Allocator, src: &[]u8): DecodeVecResult;
export fn hexDecodeVecWithCase(allocator: std.mem.Allocator, src: &[]u8, check_case: CheckCase): DecodeVecResult;
export fn hexValidate(src: &[]u8): ValidateResult;
export fn hexDecodeAppend(allocator: std.mem.Allocator, src: &[]u8, dst: &mut std.ArrayList(u8)): DecodeSliceResult;
export enum Alignment {
    Left,
    Right,
    Center
}

export class FormatOptions {
    upper: bool,
    alternate: bool,
    sign_plus: bool,
    width: usize?,
    fill: u8,
    alignment: Alignment?,
    zero_pad: bool,
    fn lower(): FormatOptions;
    fn upperHex(): FormatOptions;
    fn lowerAlt(): FormatOptions;
    fn upperAlt(): FormatOptions;
}

export class Hex {
    bytes: &[]u8,
    fn new(input_bytes: &[]u8): Hex;
    fn leadingDigits(count: usize): LeadingDigits;
    fn formatInto(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), opts: FormatOptions);
    fn formatPadded(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), opts: FormatOptions, target_width: usize);
    fn writeHex(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), upper_case: bool);
    fn toFormattedString(allocator: std.mem.Allocator, opts: FormatOptions): OwnedHexString;
    fn toString(allocator: std.mem.Allocator): OwnedHexString;
    fn toUpperString(allocator: std.mem.Allocator): OwnedHexString;
}

export class LeadingDigits {
    hex: Hex,
    omit_low_nibble: bool,
    fn digitCount(): usize;
    fn encodeTo(dst: []u8): EncodeSliceResult;
    fn formatInto(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), opts: FormatOptions);
    fn formatPadded(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), opts: FormatOptions, target_width: usize);
    fn writeDigits(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), upper_case: bool);
    fn toFormattedString(allocator: std.mem.Allocator, opts: FormatOptions): OwnedHexString;
    fn toString(allocator: std.mem.Allocator): OwnedHexString;
}

export fn FixedHexString(comptime N: usize): type;
export fn FixedHexResult(comptime N: usize): type;
export fn heaplessHexStringCustom(comptime N: usize, src: &[]u8, upper_case: bool): FixedHexResult(N);
export fn heaplessHexString(comptime N: usize, src: &[]u8): FixedHexResult(N);
export fn heaplessHexStringUpper(comptime N: usize, src: &[]u8): FixedHexResult(N);
export fn FixedByteVec(comptime N: usize): type;
export fn formatHexToBuf(src: &[]u8, dst: []u8, with_prefix: bool, upper_case: bool): (&[]u8)?;
export fn formatLeadingToBuf(src: &[]u8, digit_count: usize, dst: []u8, with_prefix: bool, upper_case: bool): (&[]u8)?;
export enum SerdeErrorKind {
    InvalidPrefix,
    InvalidLength,
    ExceedsMaxBytes,
    CodecError
}

export class SerdeError {
    kind: SerdeErrorKind,
    max_bytes: usize,
    actual_bytes: usize,
    codec: HexError,
    fn invalidPrefix(): SerdeError;
    fn invalidLength(): SerdeError;
    fn exceedsMaxBytes(limit: usize, actual: usize): SerdeError;
    fn fromCodec(e: HexError): SerdeError;
    fn toDisplayString(allocator: std.mem.Allocator): ![]u8;
}

export class SerdePolicy {
    with_prefix: bool,
    case_policy: CheckCase,
}

export class SerdeBytesResult {
    ok: bool,
    data: std.ArrayList(u8),
    allocator: std.mem.Allocator,
    err: SerdeError,
    fn deinit(_: auto);
    fn isOk(): bool;
    fn asSlice(): &[]u8;
}

export class SerdeOptionBytesResult {
    ok: bool,
    has_value: bool,
    data: std.ArrayList(u8),
    allocator: std.mem.Allocator,
    err: SerdeError,
    fn deinit(_: auto);
    fn isOk(): bool;
    fn isSome(): bool;
    fn isNone(): bool;
    fn asSlice(): &[]u8;
}

export fn SerdeArrayResult(comptime N: usize): type;
export fn SerdeOptionArrayResult(comptime N: usize): type;
export fn serializeWithPolicy(allocator: std.mem.Allocator, src: &[]u8, policy: SerdePolicy): OwnedHexString;
export fn serializeOptionWithPolicy(allocator: std.mem.Allocator, maybe_src: (&[]u8)?, policy: SerdePolicy): OwnedHexString?;
export class PayloadSliceResult {
    ok: bool,
    slice: &[]u8,
    err: SerdeError,
}

export fn extractPayload(text: &[]u8, with_prefix: bool): PayloadSliceResult;
export fn deserializeBoundedWithPolicy(allocator: std.mem.Allocator, text: &[]u8, policy: SerdePolicy, max_bytes: usize): SerdeBytesResult;
export fn deserializeWithPolicy(allocator: std.mem.Allocator, text: &[]u8, policy: SerdePolicy): SerdeBytesResult;
export fn deserializeOptionBoundedWithPolicy(allocator: std.mem.Allocator, maybe_text: (&[]u8)?, policy: SerdePolicy, max_bytes: usize): SerdeOptionBytesResult;
export fn deserializeOptionWithPolicy(allocator: std.mem.Allocator, maybe_text: (&[]u8)?, policy: SerdePolicy): SerdeOptionBytesResult;
export fn deserializeArrayWithPolicy(comptime N: usize, text: &[]u8, policy: SerdePolicy): SerdeArrayResult(N);
export fn deserializeOptionArrayWithPolicy(comptime N: usize, maybe_text: (&[]u8)?, policy: SerdePolicy): SerdeOptionArrayResult(N);
export fn serialize(allocator: std.mem.Allocator, src: &[]u8): OwnedHexString;
export fn deserialize(allocator: std.mem.Allocator, text: &[]u8): SerdeBytesResult;
export fn deserializeBounded(allocator: std.mem.Allocator, text: &[]u8, max_bytes: usize): SerdeBytesResult;
export fn deserializeArray(comptime N: usize, text: &[]u8): SerdeArrayResult(N);
export class WithPfxIgnoreCase {
    fn serialize(allocator: std.mem.Allocator, src: &[]u8): OwnedHexString;
    fn deserialize(allocator: std.mem.Allocator, text: &[]u8): SerdeBytesResult;
    fn deserializeBounded(allocator: std.mem.Allocator, text: &[]u8, max_bytes: usize): SerdeBytesResult;
    fn deserializeArray(comptime N: usize, text: &[]u8): SerdeArrayResult(N);
}

export class NoPfxIgnoreCase {
    fn serialize(allocator: std.mem.Allocator, src: &[]u8): OwnedHexString;
    fn deserialize(allocator: std.mem.Allocator, text: &[]u8): SerdeBytesResult;
    fn deserializeBounded(allocator: std.mem.Allocator, text: &[]u8, max_bytes: usize): SerdeBytesResult;
    fn deserializeArray(comptime N: usize, text: &[]u8): SerdeArrayResult(N);
}

export class WithPfxLowercase {
    fn serialize(allocator: std.mem.Allocator, src: &[]u8): OwnedHexString;
    fn deserialize(allocator: std.mem.Allocator, text: &[]u8): SerdeBytesResult;
    fn deserializeBounded(allocator: std.mem.Allocator, text: &[]u8, max_bytes: usize): SerdeBytesResult;
    fn deserializeArray(comptime N: usize, text: &[]u8): SerdeArrayResult(N);
}

export class NoPfxLowercase {
    fn serialize(allocator: std.mem.Allocator, src: &[]u8): OwnedHexString;
    fn deserialize(allocator: std.mem.Allocator, text: &[]u8): SerdeBytesResult;
    fn deserializeBounded(allocator: std.mem.Allocator, text: &[]u8, max_bytes: usize): SerdeBytesResult;
    fn deserializeArray(comptime N: usize, text: &[]u8): SerdeArrayResult(N);
}

export class WithPfxUppercase {
    fn serialize(allocator: std.mem.Allocator, src: &[]u8): OwnedHexString;
    fn deserialize(allocator: std.mem.Allocator, text: &[]u8): SerdeBytesResult;
    fn deserializeBounded(allocator: std.mem.Allocator, text: &[]u8, max_bytes: usize): SerdeBytesResult;
    fn deserializeArray(comptime N: usize, text: &[]u8): SerdeArrayResult(N);
}

export class NoPfxUppercase {
    fn serialize(allocator: std.mem.Allocator, src: &[]u8): OwnedHexString;
    fn deserialize(allocator: std.mem.Allocator, text: &[]u8): SerdeBytesResult;
    fn deserializeBounded(allocator: std.mem.Allocator, text: &[]u8, max_bytes: usize): SerdeBytesResult;
    fn deserializeArray(comptime N: usize, text: &[]u8): SerdeArrayResult(N);
}

export class OptionWithPfxIgnoreCase {
    fn serialize(allocator: std.mem.Allocator, maybe_src: (&[]u8)?): OwnedHexString?;
    fn deserialize(allocator: std.mem.Allocator, maybe_text: (&[]u8)?): SerdeOptionBytesResult;
    fn deserializeBounded(allocator: std.mem.Allocator, maybe_text: (&[]u8)?, max_bytes: usize): SerdeOptionBytesResult;
    fn deserializeArray(comptime N: usize, maybe_text: (&[]u8)?): SerdeOptionArrayResult(N);
}

export class OptionNoPfxIgnoreCase {
    fn serialize(allocator: std.mem.Allocator, maybe_src: (&[]u8)?): OwnedHexString?;
    fn deserialize(allocator: std.mem.Allocator, maybe_text: (&[]u8)?): SerdeOptionBytesResult;
    fn deserializeBounded(allocator: std.mem.Allocator, maybe_text: (&[]u8)?, max_bytes: usize): SerdeOptionBytesResult;
    fn deserializeArray(comptime N: usize, maybe_text: (&[]u8)?): SerdeOptionArrayResult(N);
}

export class OptionWithPfxLowercase {
    fn serialize(allocator: std.mem.Allocator, maybe_src: (&[]u8)?): OwnedHexString?;
    fn deserialize(allocator: std.mem.Allocator, maybe_text: (&[]u8)?): SerdeOptionBytesResult;
    fn deserializeBounded(allocator: std.mem.Allocator, maybe_text: (&[]u8)?, max_bytes: usize): SerdeOptionBytesResult;
    fn deserializeArray(comptime N: usize, maybe_text: (&[]u8)?): SerdeOptionArrayResult(N);
}

export class OptionNoPfxLowercase {
    fn serialize(allocator: std.mem.Allocator, maybe_src: (&[]u8)?): OwnedHexString?;
    fn deserialize(allocator: std.mem.Allocator, maybe_text: (&[]u8)?): SerdeOptionBytesResult;
    fn deserializeBounded(allocator: std.mem.Allocator, maybe_text: (&[]u8)?, max_bytes: usize): SerdeOptionBytesResult;
    fn deserializeArray(comptime N: usize, maybe_text: (&[]u8)?): SerdeOptionArrayResult(N);
}

export class OptionWithPfxUppercase {
    fn serialize(allocator: std.mem.Allocator, maybe_src: (&[]u8)?): OwnedHexString?;
    fn deserialize(allocator: std.mem.Allocator, maybe_text: (&[]u8)?): SerdeOptionBytesResult;
    fn deserializeBounded(allocator: std.mem.Allocator, maybe_text: (&[]u8)?, max_bytes: usize): SerdeOptionBytesResult;
    fn deserializeArray(comptime N: usize, maybe_text: (&[]u8)?): SerdeOptionArrayResult(N);
}

export class OptionNoPfxUppercase {
    fn serialize(allocator: std.mem.Allocator, maybe_src: (&[]u8)?): OwnedHexString?;
    fn deserialize(allocator: std.mem.Allocator, maybe_text: (&[]u8)?): SerdeOptionBytesResult;
    fn deserializeBounded(allocator: std.mem.Allocator, maybe_text: (&[]u8)?, max_bytes: usize): SerdeOptionBytesResult;
    fn deserializeArray(comptime N: usize, maybe_text: (&[]u8)?): SerdeOptionArrayResult(N);
}

export class WithPfxIgnoreCaseArray {
    fn serialize(comptime N: usize, allocator: std.mem.Allocator, data: [N]u8): OwnedHexString;
    fn deserialize(comptime N: usize, text: &[]u8): SerdeArrayResult(N);
}

export class NoPfxIgnoreCaseArray {
    fn serialize(comptime N: usize, allocator: std.mem.Allocator, data: [N]u8): OwnedHexString;
    fn deserialize(comptime N: usize, text: &[]u8): SerdeArrayResult(N);
}

export class WithPfxLowercaseArray {
    fn serialize(comptime N: usize, allocator: std.mem.Allocator, data: [N]u8): OwnedHexString;
    fn deserialize(comptime N: usize, text: &[]u8): SerdeArrayResult(N);
}

export class NoPfxLowercaseArray {
    fn serialize(comptime N: usize, allocator: std.mem.Allocator, data: [N]u8): OwnedHexString;
    fn deserialize(comptime N: usize, text: &[]u8): SerdeArrayResult(N);
}

export class WithPfxUppercaseArray {
    fn serialize(comptime N: usize, allocator: std.mem.Allocator, data: [N]u8): OwnedHexString;
    fn deserialize(comptime N: usize, text: &[]u8): SerdeArrayResult(N);
}

export class NoPfxUppercaseArray {
    fn serialize(comptime N: usize, allocator: std.mem.Allocator, data: [N]u8): OwnedHexString;
    fn deserialize(comptime N: usize, text: &[]u8): SerdeArrayResult(N);
}

export class OptionWithPfxIgnoreCaseArray {
    fn serialize(comptime N: usize, allocator: std.mem.Allocator, maybe_data: [N]u8?): OwnedHexString?;
    fn deserialize(comptime N: usize, maybe_text: (&[]u8)?): SerdeOptionArrayResult(N);
}

export class OptionNoPfxIgnoreCaseArray {
    fn serialize(comptime N: usize, allocator: std.mem.Allocator, maybe_data: [N]u8?): OwnedHexString?;
    fn deserialize(comptime N: usize, maybe_text: (&[]u8)?): SerdeOptionArrayResult(N);
}

export class OptionWithPfxLowercaseArray {
    fn serialize(comptime N: usize, allocator: std.mem.Allocator, maybe_data: [N]u8?): OwnedHexString?;
    fn deserialize(comptime N: usize, maybe_text: (&[]u8)?): SerdeOptionArrayResult(N);
}

export class OptionNoPfxLowercaseArray {
    fn serialize(comptime N: usize, allocator: std.mem.Allocator, maybe_data: [N]u8?): OwnedHexString?;
    fn deserialize(comptime N: usize, maybe_text: (&[]u8)?): SerdeOptionArrayResult(N);
}

export class OptionWithPfxUppercaseArray {
    fn serialize(comptime N: usize, allocator: std.mem.Allocator, maybe_data: [N]u8?): OwnedHexString?;
    fn deserialize(comptime N: usize, maybe_text: (&[]u8)?): SerdeOptionArrayResult(N);
}

export class OptionNoPfxUppercaseArray {
    fn serialize(comptime N: usize, allocator: std.mem.Allocator, maybe_data: [N]u8?): OwnedHexString?;
    fn deserialize(comptime N: usize, maybe_text: (&[]u8)?): SerdeOptionArrayResult(N);
}

export fn simdEncodeBlock8(src: &[]u8, dst: []u8, upper_case: bool);
export fn simdEncodeWide32(src: &[]u8, dst: []u8, upper_case: bool);
export fn simdEncodeBatch64(src: &[]u8, dst: []u8, upper_case: bool);
export fn simdEncodeWideSlice(src: &[]u8, dst: []u8, upper_case: bool);
export fn simdValidVec64(v: @Vector(64, u8), check_case: CheckCase): bool;
export fn simdCheckWide64WithCase(src: &[]u8, check_case: CheckCase): bool;
export fn simdCheckMixedWide(src: &[]u8): bool;
export fn simdDecodeBlock32(src: &[]u8, dst: []u8, check_case: CheckCase): bool;
export fn simdDecodeWide64(src: &[]u8, dst: []u8, check_case: CheckCase): bool;
export fn simdDecodeWide128(src: &[]u8, dst: []u8, check_case: CheckCase): bool;
export fn simdDecodeWide32Checked(src: &[]u8, dst: []u8, check_case: CheckCase): bool;
export fn simdDecodeWide128Owned(src: &[]u8, dst: []u8, check_case: CheckCase): SimdAppendStatus;
export enum HexBackend {
    Scalar,
    Simd16,
    Simd32,
    Simd64
}

export fn encodeWithBackend(backend: HexBackend, src: &[]u8, dst: []u8, upper_case: bool): EncodeSliceResult;
export fn checkWithBackend(backend: HexBackend, src: &[]u8, check_case: CheckCase): bool;
export fn checkMixedWithBackend(backend: HexBackend, src: &[]u8): bool;
export fn decodeWithBackend(backend: HexBackend, src: &[]u8, dst: []u8, check_case: CheckCase): DecodeSliceResult;
export fn decodeOwnedWithBackend(backend: HexBackend, src: &[]u8, dst: []u8, check_case: CheckCase): DecodeSliceResult;
export class ParityReport {
    all_match: bool,
    backends_checked: usize,
}

export fn verifyAllBackendsEncode(allocator: std.mem.Allocator, src: &[]u8, upper_case: bool): ParityReport;
export fn verifyAllBackendsDecode(allocator: std.mem.Allocator, src: &[]u8, check_case: CheckCase): ParityReport;
