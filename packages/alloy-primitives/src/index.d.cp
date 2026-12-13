// Type definitions for CP

export error AlloyErr { InvalidHexCharacter, InvalidHexLength, OddLength, InvalidChecksum, InvalidAddressLength, InvalidFixedBytesLength, InvalidSignatureLength, InvalidSignatureParity, InvalidSignatureS, InvalidSignatureV, InvalidSignatureHex, Overflow, Underflow, DivisionByZero, InvalidDigit, EmptyInput, InvalidSign, InvalidUnitName, UnitOverflow, TooManyTopics, InvalidRlpHeader, UnexpectedRlpLength, RlpListExpected, RlpStringExpected, BorshUnexpectedEof, BorshInvalidLength, InvalidUtf8, InvalidTxKind, OutOfBounds, OutOfMemory }

export enum HexErrorKind {
    InvalidHexCharacter,
    OddLength,
    InvalidStringLength,
    MissingPrefix
}

export class HexError {
    kind: HexErrorKind,
    char_byte: u8,
    index: usize,
    expected_len: usize,
    actual_len: usize,
    fn invalidChar(c: u8, idx: usize): HexError;
    fn oddLength(len: usize): HexError;
    fn invalidLength(expected: usize, actual: usize): HexError;
    fn missingPrefix(): HexError;
    fn message(): string;
    fn toErr(): AlloyErr;
}

export enum AddressErrorKind {
    Hex,
    InvalidChecksum,
    InvalidLength
}

export class AddressError {
    kind: AddressErrorKind,
    hex_err: HexError?,
    expected_len: usize,
    actual_len: usize,
    fn fromHex(e: HexError): AddressError;
    fn invalidChecksum(): AddressError;
    fn invalidLength(actual: usize): AddressError;
    fn message(): string;
}

export enum ParseSignedErrorKind {
    Empty,
    InvalidDigit,
    Overflow,
    Underflow,
    InvalidPrefix
}

export class ParseSignedError {
    kind: ParseSignedErrorKind,
    index: usize,
    fn empty(): ParseSignedError;
    fn invalidDigit(idx: usize): ParseSignedError;
    fn overflow(): ParseSignedError;
    fn underflow(): ParseSignedError;
    fn invalidPrefix(): ParseSignedError;
    fn message(): string;
}

export class BigIntConversionError {
    is_negative: bool,
    bit_width: usize,
    fn negative(): BigIntConversionError;
    fn overflow(bits: usize): BigIntConversionError;
    fn message(): string;
}

export enum SignatureErrorKind {
    InvalidLength,
    InvalidParity,
    InvalidHex,
    InvalidS,
    InvalidV,
    RecoveryError
}

export class SignatureError {
    kind: SignatureErrorKind,
    actual_len: usize,
    raw_v: u64,
    fn invalidLength(len: usize): SignatureError;
    fn invalidParity(v: u64): SignatureError;
    fn invalidHex(): SignatureError;
    fn invalidS(): SignatureError;
    fn invalidV(v: u64): SignatureError;
    fn recoveryError(): SignatureError;
    fn message(): string;
}

export enum UnitsErrorKind {
    InvalidUnit,
    InvalidDecimal,
    Overflow,
    NegativeUnsigned,
    FractionalWei,
    Empty
}

export class UnitsError {
    kind: UnitsErrorKind,
    unit_name: string,
    fn invalidUnit(name: string): UnitsError;
    fn invalidDecimal(): UnitsError;
    fn overflow(): UnitsError;
    fn negativeUnsigned(): UnitsError;
    fn fractionalWei(): UnitsError;
    fn empty(): UnitsError;
    fn message(): string;
}

export enum RlpErrorKind {
    InputTooShort,
    UnexpectedLength,
    UnexpectedList,
    UnexpectedString,
    NonCanonicalSingleByte,
    NonCanonicalSize,
    LeadingZero,
    Custom
}

export class RlpError {
    kind: RlpErrorKind,
    detail: string,
    fn inputTooShort(): RlpError;
    fn unexpectedLength(): RlpError;
    fn unexpectedList(): RlpError;
    fn unexpectedString(): RlpError;
    fn nonCanonicalSingleByte(): RlpError;
    fn nonCanonicalSize(): RlpError;
    fn leadingZero(): RlpError;
    fn custom(msg: string): RlpError;
    fn message(): string;
}

export enum Ordering {
    Less,
    Equal,
    Greater
}

export fn cmpU8(a: u8, b: u8): Ordering;
export fn cmpU64(a: u64, b: u64): Ordering;
export fn cmpUsize(a: usize, b: usize): Ordering;
export fn cmpBytes(a: &[]u8, b: &[]u8): Ordering;
export fn eqlBytes(a: &[]u8, b: &[]u8): bool;
export fn ctEqlBytes(a: &[]u8, b: &[]u8): bool;
export fn isZeroBytes(data: &[]u8): bool;
export fn countLeadingZeroBytes(data: &[]u8): usize;
export fn countTrailingZeroBytes(data: &[]u8): usize;
export fn stripLeadingZeros(data: &[]u8): &[]u8;
export fn rlpEncodeLength(len: usize, offset: u8, out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void;
export fn rlpEncodeBytes(data: &[]u8, out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void;
export fn rlpEncodeU64(val: u64, out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void;
export class RlpHeader {
    is_list: bool,
    payload_length: usize,
    header_length: usize,
}

export fn rlpDecodeHeader(input: &[]u8): !RlpHeader;
export class RlpDecodedBytes {
    payload: &[]u8,
    consumed: usize,
}

export fn rlpDecodeBytes(input: &[]u8): !RlpDecodedBytes;
export fn hexVal(c: u8): u8?;
export fn isHexDigit(c: u8): bool;
export fn stripHexPrefix(s: string): string;
export fn hasHexPrefix(s: string): bool;
export fn hexCheck(s: string): !void;
export fn hexCheckStrict(s: string): !void;
export fn hexCheckPrefixed(s: string): !void;
export fn hexEncodeToSlice(bytes: &[]u8, out: []u8, upper: bool): ![]u8;
export fn hexEncodePrefixedToSlice(bytes: &[]u8, out: []u8, upper: bool): ![]u8;
export fn hexEncode(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn hexEncodeUpper(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn hexEncodePrefixed(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn hexEncodePrefixedUpper(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn hexDecodeToSlice(input: string, out: []u8): !usize;
export fn hexDecodeToSliceLoose(input: string, out: []u8): !usize;
export fn hexDecode(alloc: std.mem.Allocator, input: string): ![]u8;
export fn hexDecodeStrict(alloc: std.mem.Allocator, input: string): ![]u8;
export fn parseHexLiteral(alloc: std.mem.Allocator, literal: string): ![]u8;
export fn hexDecodeLeftPadded(input: string, out: []u8): !void;
export fn hexEncodeQuantity(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn hexDecodeQuantity(alloc: std.mem.Allocator, input: string): ![]u8;
export fn hexEncodeTruncated(alloc: std.mem.Allocator, bytes: &[]u8, max_bytes: usize): ![]u8;
export fn validateHexWithError(s: string, require_prefix: bool): HexError?;
export class HexBuffer {
    data: [132]u8,
    len: usize,
    fn asStr(): string;
    fn formatBytes(bytes: &[]u8, prefixed: bool, upper: bool): !HexBuffer;
}

export class Keccak256 {
    hasher: std.crypto.hash.sha3.Keccak256,
    fn init(): Keccak256;
    fn update(_: auto, data: &[]u8);
    fn updateByte(_: auto, b: u8);
    fn updateU64Be(_: auto, v: u64);
    fn updateU32Be(_: auto, v: u32);
    fn finalize(_: auto): [32]u8;
    fn finalizeInto(_: auto, out: &mut [32]u8);
    fn clone(): Keccak256;
    fn finalizeClone(): [32]u8;
}

export fn keccak256Raw(data: &[]u8): [32]u8;
export fn keccak256UncachedRaw(data: &[]u8): [32]u8;
export fn keccak256ConcatRaw(a: &[]u8, b: &[]u8): [32]u8;
export fn keccak256Concat3Raw(a: &[]u8, b: &[]u8, c: &[]u8): [32]u8;
export fn selectorRaw(signature: string): [4]u8;
export fn eip191HashMessageRaw(message: &[]u8): [32]u8;
export fn eip712HashStructRaw(domain_separator: [32]u8, struct_hash: [32]u8): [32]u8;
export fn eip191ValidatorHashRaw(validator: [20]u8, data: &[]u8): [32]u8;
export class KeccakCacheEntry {
    occupied: bool,
    key_hash: u64,
    key_len: usize,
    key: [KECCAK_CACHE_MAX_KEY_LEN]u8,
    digest: [32]u8,
}

export class KeccakCacheStats {
    hits: u64,
    misses: u64,
    bypassed: u64,
    capacity: usize,
    fn hitRate(): f64;
}

export class KeccakCache {
    alloc: std.mem.Allocator,
    entries: []KeccakCacheEntry,
    mask: usize,
    hits: u64,
    misses: u64,
    bypassed: u64,
    fn init(alloc: std.mem.Allocator, capacity_pow2: usize): !KeccakCache;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn hash(_: auto, data: &[]u8): [32]u8;
    fn stats(): KeccakCacheStats;
}

export fn fnv1a64(data: &[]u8): u64;
export class Bytes {
    data: []u8,
    alloc: std.mem.Allocator?,
    fn empty(): Bytes;
    fn fromSlice(alloc: std.mem.Allocator, src: &[]u8): !Bytes;
    fn fromOwned(alloc: std.mem.Allocator, owned: []u8): Bytes;
    fn fromByte(alloc: std.mem.Allocator, b: u8): !Bytes;
    fn repeat(alloc: std.mem.Allocator, b: u8, count: usize): !Bytes;
    fn zeroes(alloc: std.mem.Allocator, count: usize): !Bytes;
    fn fromHex(alloc: std.mem.Allocator, hex_str: string): !Bytes;
    fn fromHexStrict(alloc: std.mem.Allocator, hex_str: string): !Bytes;
    fn fromHexLiteral(alloc: std.mem.Allocator, lit: string): !Bytes;
    fn fromU64Be(alloc: std.mem.Allocator, val: u64): !Bytes;
    fn fromU64Le(alloc: std.mem.Allocator, val: u64): !Bytes;
    fn fromU32Be(alloc: std.mem.Allocator, val: u32): !Bytes;
    fn fromU32Le(alloc: std.mem.Allocator, val: u32): !Bytes;
    fn concat(alloc: std.mem.Allocator, slices: &[]&[]u8): !Bytes;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !Bytes;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isZero(): bool;
    fn asSlice(): &[]u8;
    fn asMutSlice(_: auto): []u8;
    fn get(index: usize): u8?;
    fn first(): u8?;
    fn last(): u8?;
    fn slice(alloc: std.mem.Allocator, start: usize, end: usize): !Bytes;
    fn sliceView(start: usize, end: usize): !&[]u8;
    fn startsWith(prefix: &[]u8): bool;
    fn endsWith(suffix: &[]u8): bool;
    fn contains(needle: &[]u8): bool;
    fn indexOf(needle: &[]u8): usize?;
    fn indexOfByte(b: u8): usize?;
    fn lastIndexOfByte(b: u8): usize?;
    fn eql(other: Bytes): bool;
    fn eqlSlice(other: &[]u8): bool;
    fn ctEql(other: Bytes): bool;
    fn cmp(other: Bytes): Ordering;
    fn hash64(): u64;
    fn keccak256(): [32]u8;
    fn toHex(alloc: std.mem.Allocator): ![]u8;
    fn toHexNoPrefix(alloc: std.mem.Allocator): ![]u8;
    fn toHexUpper(alloc: std.mem.Allocator): ![]u8;
    fn toHexUpperNoPrefix(alloc: std.mem.Allocator): ![]u8;
    fn toHexTruncated(alloc: std.mem.Allocator, max_bytes: usize): ![]u8;
    fn leftPad(alloc: std.mem.Allocator, target_len: usize): !Bytes;
    fn rightPad(alloc: std.mem.Allocator, target_len: usize): !Bytes;
    fn trimLeadingZeros(): &[]u8;
    fn trimTrailingZeros(): &[]u8;
    fn xorWith(alloc: std.mem.Allocator, other: Bytes): !Bytes;
    fn rlpEncode(alloc: std.mem.Allocator): ![]u8;
    fn rlpDecode(alloc: std.mem.Allocator, input: &[]u8): !Bytes;
    fn borshEncode(alloc: std.mem.Allocator): ![]u8;
    fn borshDecode(alloc: std.mem.Allocator, input: &[]u8): !Bytes;
    fn toJsonString(alloc: std.mem.Allocator): ![]u8;
    fn fromJsonString(alloc: std.mem.Allocator, json_str: string): !Bytes;
    fn toUtf8String(): !string;
    fn countByte(b: u8): usize;
    fn countOnes(): usize;
}

export class BytesMut {
    list: std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): BytesMut;
    fn withCapacity(alloc: std.mem.Allocator, cap: usize): !BytesMut;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn clear(_: auto);
    fn reserve(_: auto, additional: usize): !void;
    fn putU8(_: auto, v: u8): !void;
    fn putU16Be(_: auto, v: u16): !void;
    fn putU16Le(_: auto, v: u16): !void;
    fn putU32Be(_: auto, v: u32): !void;
    fn putU32Le(_: auto, v: u32): !void;
    fn putU64Be(_: auto, v: u64): !void;
    fn putU64Le(_: auto, v: u64): !void;
    fn putSlice(_: auto, data: &[]u8): !void;
    fn putZeros(_: auto, count: usize): !void;
    fn truncate(_: auto, new_len: usize);
    fn asSlice(): &[]u8;
    fn freeze(_: auto): !Bytes;
}

export class ByteCursor {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): ByteCursor;
    fn remaining(): usize;
    fn hasRemaining(): bool;
    fn remainingSlice(): &[]u8;
    fn advance(_: auto, n: usize): !void;
    fn readU8(_: auto): !u8;
    fn readU16Be(_: auto): !u16;
    fn readU32Be(_: auto): !u32;
    fn readU64Be(_: auto): !u64;
    fn readSlice(_: auto, n: usize): !&[]u8;
}

export fn FixedBytes(comptime N: usize): type;
export fn keccak256(data: &[]u8): B256;
export fn keccak256Concat(a: &[]u8, b: &[]u8): B256;
export fn eip191HashMessage(message: &[]u8): B256;
export fn selectorFromSignature(sig: string): Selector;
export fn concatFixed(comptime A: usize, comptime B: usize, a: FixedBytes(A), b: FixedBytes(B)): FixedBytes(A + B);
export fn flattenFixedBytes(comptime N: usize, alloc: std.mem.Allocator, items: &[]FixedBytes(N)): ![]u8;
export fn unflattenFixedBytes(comptime N: usize, alloc: std.mem.Allocator, raw: &[]u8): ![]FixedBytes(N);
export class Function {
    inner: FixedBytes(24),
    fn zero(): Function;
    fn fromAddressAndSelector(addr: [20]u8, sel: Selector): Function;
    fn fromHex(hex_str: string): !Function;
    fn addressBytes(): [20]u8;
    fn selector(): Selector;
    fn asSlice(_: auto): &[]u8;
    fn eql(other: Function): bool;
    fn toHex(alloc: std.mem.Allocator): ![]u8;
}

export fn b256FromU64(v: u64): B256;
export fn b256FromU128(v: u128): B256;
export fn b256LowU64(b: B256): u64;
export fn b256LowU128(b: B256): u128;
export class AddressChecksumBuffer {
    buf: [42]u8,
    fn asStr(_: auto): string;
    fn asHexNoPrefix(_: auto): string;
    fn eql(other: AddressChecksumBuffer): bool;
}

export class Address {
    bytes: [20]u8,
    fn zero(): Address;
    fn repeatByte(b: u8): Address;
    fn withLastByte(b: u8): Address;
    fn fromArray(arr: [20]u8): Address;
    fn fromSlice(slice: &[]u8): !Address;
    fn fromB160(b: B160): Address;
    fn fromWord(word: B256): Address;
    fn intoWord(): B256;
    fn toB160(): B160;
    fn fromHex(hex_str: string): !Address;
    fn random(): Address;
    fn toChecksumBuffer(chain_id: u64?): AddressChecksumBuffer;
    fn toChecksum(alloc: std.mem.Allocator, chain_id: u64?): ![]u8;
    fn parseChecksummed(s: string, chain_id: u64?): !Address;
    fn isValidChecksummed(s: string, chain_id: u64?): bool;
    fn create(nonce: u64): Address;
    fn create2(salt: B256, init_code_hash: B256): Address;
    fn create2FromCode(salt: B256, init_code: &[]u8): Address;
    fn fromRawPublicKey(pubkey64: [64]u8): Address;
    fn isZero(): bool;
    fn asSlice(_: auto): &[]u8;
    fn asMutSlice(_: auto): []u8;
    fn eql(other: Address): bool;
    fn ctEql(other: Address): bool;
    fn cmp(other: Address): Ordering;
    fn hash64(): u64;
    fn keccak256(): B256;
    fn toHex(alloc: std.mem.Allocator): ![]u8;
    fn toHexNoPrefix(alloc: std.mem.Allocator): ![]u8;
    fn rlpEncode(alloc: std.mem.Allocator): ![]u8;
    fn rlpDecode(input: &[]u8): !Address;
    fn borshEncode(): [20]u8;
    fn borshDecode(input: &[]u8): !Address;
    fn toJsonString(alloc: std.mem.Allocator): ![]u8;
    fn fromJsonString(json_str: string): !Address;
    fn bitAnd(other: Address): Address;
    fn bitOr(other: Address): Address;
    fn bitXor(other: Address): Address;
}

export enum BloomInputKind {
    Raw,
    Hash
}

export class BloomInput {
    kind: BloomInputKind,
    raw_bytes: &[]u8,
    hash_bytes: [32]u8,
    fn raw(data: &[]u8): BloomInput;
    fn hash(h: B256): BloomInput;
    fn hashBytes(h: [32]u8): BloomInput;
    fn digest(): [32]u8;
}

export class BloomBitPos {
    byte_idx: usize,
    bit_mask: u8,
}

export fn bloomBitPositions(hash_bytes: [32]u8): [3]BloomBitPos;
export class Bloom {
    bytes: [BLOOM_SIZE_BYTES]u8,
    fn zero(): Bloom;
    fn repeatByte(b: u8): Bloom;
    fn fromArray(arr: [BLOOM_SIZE_BYTES]u8): Bloom;
    fn fromSlice(slice: &[]u8): !Bloom;
    fn fromHex(hex_str: string): !Bloom;
    fn fromInput(input: BloomInput): Bloom;
    fn accrue(_: auto, input: BloomInput);
    fn accrueRaw(_: auto, data: &[]u8);
    fn accrueHash(_: auto, h: B256);
    fn accrueBloom(_: auto, other: Bloom);
    fn containsInput(input: BloomInput): bool;
    fn containsRaw(data: &[]u8): bool;
    fn containsHash(h: B256): bool;
    fn containsBloom(other: Bloom): bool;
    fn isEmpty(): bool;
    fn bitCount(): usize;
    fn clear(_: auto);
    fn asSlice(_: auto): &[]u8;
    fn eql(other: Bloom): bool;
    fn cmp(other: Bloom): Ordering;
    fn hash64(): u64;
    fn bitOr(other: Bloom): Bloom;
    fn bitAnd(other: Bloom): Bloom;
    fn bitXor(other: Bloom): Bloom;
    fn toB2048(): B2048;
    fn toHex(alloc: std.mem.Allocator): ![]u8;
    fn rlpEncode(alloc: std.mem.Allocator): ![]u8;
    fn rlpDecode(input: &[]u8): !Bloom;
}

export class U256Overflow {
    value: U256,
    overflow: bool,
}

export class U256DivRem {
    quotient: U256,
    remainder: U256,
}

export class U512 {
    limbs: [8]u64,
    fn zero(): U512;
    fn fromU256(v: U256): U512;
    fn lowU256(): U256;
    fn highU256(): U256;
    fn isZero(): bool;
    fn bit(idx: usize): bool;
    fn bitLen(): usize;
    fn eql(other: U512): bool;
    fn cmp(other: U512): Ordering;
    fn wrappingAdd(other: U512): U512;
    fn wrappingSub(other: U512): U512;
    fn shl1(): U512;
    fn remU256(modulus: U256): !U256;
}

export class U256 {
    limbs: [4]u64,
    fn zero(): U256;
    fn one(): U256;
    fn fromU64(v: u64): U256;
    fn fromU128(v: u128): U256;
    fn fromLimbs(limbs: [4]u64): U256;
    fn fromBeBytes(bytes: [32]u8): U256;
    fn fromLeBytes(bytes: [32]u8): U256;
    fn fromBeSlice(slice: &[]u8): !U256;
    fn fromLeSlice(slice: &[]u8): !U256;
    fn fromB256(b: B256): U256;
    fn toBeBytes(): [32]u8;
    fn toLeBytes(): [32]u8;
    fn toB256(): B256;
    fn toU64(): !u64;
    fn toU128(): !u128;
    fn lowU64(): u64;
    fn lowU128(): u128;
    fn isZero(): bool;
    fn isOne(): bool;
    fn isOdd(): bool;
    fn isEven(): bool;
    fn eql(other: U256): bool;
    fn cmp(other: U256): Ordering;
    fn lt(other: U256): bool;
    fn le(other: U256): bool;
    fn gt(other: U256): bool;
    fn ge(other: U256): bool;
    fn min(other: U256): U256;
    fn max(other: U256): U256;
    fn bit(idx: usize): bool;
    fn setBit(_: auto, idx: usize, val: bool);
    fn leadingZeros(): usize;
    fn trailingZeros(): usize;
    fn bitLen(): usize;
    fn byteLen(): usize;
    fn countOnes(): usize;
    fn bitAnd(other: U256): U256;
    fn bitOr(other: U256): U256;
    fn bitXor(other: U256): U256;
    fn bitNot(): U256;
    fn shl(shift: usize): U256;
    fn shr(shift: usize): U256;
    fn overflowingAdd(other: U256): U256Overflow;
    fn wrappingAdd(other: U256): U256;
    fn checkedAdd(other: U256): U256?;
    fn saturatingAdd(other: U256): U256;
    fn overflowingSub(other: U256): U256Overflow;
    fn wrappingSub(other: U256): U256;
    fn checkedSub(other: U256): U256?;
    fn saturatingSub(other: U256): U256;
    fn wrappingNeg(): U256;
    fn wideningMul(other: U256): U512;
    fn overflowingMul(other: U256): U256Overflow;
    fn wrappingMul(other: U256): U256;
    fn checkedMul(other: U256): U256?;
    fn saturatingMul(other: U256): U256;
    fn divRem(divisor: U256): !U256DivRem;
    fn checkedDiv(divisor: U256): U256?;
    fn checkedRem(divisor: U256): U256?;
    fn checkedPow(exp: U256): U256?;
    fn wrappingPow(exp: U256): U256;
    fn pow10(exp: u8): !U256;
    fn addMod(other: U256, modulus: U256): !U256;
    fn mulMod(other: U256, modulus: U256): !U256;
    fn sqrt(): U256;
    fn gcd(other: U256): U256;
    fn fromStrRadix(s: string, radix: u8): !U256;
    fn fromDecStr(s: string): !U256;
    fn fromHexStr(s: string): !U256;
    fn fromStr(s: string): !U256;
    fn toDecString(alloc: std.mem.Allocator): ![]u8;
    fn toHexString(alloc: std.mem.Allocator): ![]u8;
    fn toHexPaddedString(alloc: std.mem.Allocator): ![]u8;
    fn rlpEncode(alloc: std.mem.Allocator): ![]u8;
    fn rlpDecode(input: &[]u8): !U256;
}

export class U160 {
    inner: U256,
    fn fromBeBytes(bytes: [20]u8): U160;
    fn toBeBytes(): [20]u8;
    fn toU256(): U256;
    fn tryFromU256(v: U256): !U160;
    fn eql(other: U160): bool;
}

export enum Sign {
    Positive,
    Negative
}

export class I256SignAndAbs {
    sign: Sign,
    abs: U256,
}

export class I256Overflow {
    value: I256,
    overflow: bool,
}

export class I256 {
    raw: U256,
    fn zero(): I256;
    fn one(): I256;
    fn minusOne(): I256;
    fn fromRaw(raw: U256): I256;
    fn intoRaw(): U256;
    fn fromI64(v: i64): I256;
    fn fromI128(v: i128): I256;
    fn tryFromU256(v: U256): !I256;
    fn checkedFromSignAndAbs(s_sign: Sign, abs_val: U256): I256?;
    fn fromBeBytes(bytes: [32]u8): I256;
    fn fromLeBytes(bytes: [32]u8): I256;
    fn toBeBytes(): [32]u8;
    fn toLeBytes(): [32]u8;
    fn isNegative(): bool;
    fn isPositive(): bool;
    fn isZero(): bool;
    fn sign(): Sign;
    fn unsignedAbs(): U256;
    fn intoSignAndAbs(): I256SignAndAbs;
    fn tryToU256(): !U256;
    fn tryToI64(): !i64;
    fn eql(other: I256): bool;
    fn cmp(other: I256): Ordering;
    fn lt(other: I256): bool;
    fn le(other: I256): bool;
    fn gt(other: I256): bool;
    fn ge(other: I256): bool;
    fn min(other: I256): I256;
    fn max(other: I256): I256;
    fn overflowingNeg(): I256Overflow;
    fn checkedNeg(): I256?;
    fn wrappingNeg(): I256;
    fn saturatingNeg(): I256;
    fn checkedAbs(): I256?;
    fn wrappingAbs(): I256;
    fn saturatingAbs(): I256;
    fn overflowingAdd(other: I256): I256Overflow;
    fn wrappingAdd(other: I256): I256;
    fn checkedAdd(other: I256): I256?;
    fn saturatingAdd(other: I256): I256;
    fn overflowingSub(other: I256): I256Overflow;
    fn wrappingSub(other: I256): I256;
    fn checkedSub(other: I256): I256?;
    fn saturatingSub(other: I256): I256;
    fn overflowingMul(other: I256): I256Overflow;
    fn wrappingMul(other: I256): I256;
    fn checkedMul(other: I256): I256?;
    fn saturatingMul(other: I256): I256;
    fn checkedDiv(divisor: I256): I256?;
    fn checkedRem(divisor: I256): I256?;
    fn asr(shift: usize): I256;
    fn shl(shift: usize): I256;
    fn bitAnd(other: I256): I256;
    fn bitOr(other: I256): I256;
    fn bitXor(other: I256): I256;
    fn bitNot(): I256;
    fn fromDecStr(s: string): !I256;
    fn fromHexStr(s: string): !I256;
    fn fromRawHexStr(s: string): !I256;
    fn toDecString(alloc: std.mem.Allocator): ![]u8;
    fn toHexString(alloc: std.mem.Allocator): ![]u8;
}

export fn normalizeV(v: u64): bool?;
export fn toEip155V(y_parity: bool, chain_id: u64): !u64;
export fn extractChainIdFromV(v: u64): u64?;
export class Signature {
    r: U256,
    s: U256,
    y_parity: bool,
    fn init(r: U256, s: U256, y_parity: bool): Signature;
    fn fromRsAndV(r: U256, s: U256, raw_v: u64): !Signature;
    fn fromBytesAndParity(bytes64: [64]u8, parity: bool): Signature;
    fn fromRawArray(raw: [65]u8): !Signature;
    fn fromRaw(slice: &[]u8): !Signature;
    fn fromErc2098(compact: [64]u8): Signature;
    fn asErc2098(): [64]u8;
    fn asBytes(): [65]u8;
    fn asBytesRawParity(): [65]u8;
    fn fromHex(alloc: std.mem.Allocator, hex_str: string): !Signature;
    fn toHex(alloc: std.mem.Allocator): ![]u8;
    fn toHexNoPrefix(alloc: std.mem.Allocator): ![]u8;
    fn v(): bool;
    fn legacyV(): u64;
    fn eip155V(chain_id: u64): !u64;
    fn parityByte(): u8;
    fn isLowS(): bool;
    fn isValidRange(): bool;
    fn normalizeS(): Signature?;
    fn intoNormalized(): Signature;
    fn withParity(parity: bool): Signature;
    fn eql(other: Signature): bool;
    fn rBytes(): B256;
    fn sBytes(): B256;
}

export class LogData {
    topics_buf: [MAX_LOG_TOPICS]B256,
    topic_count: usize,
    data: Bytes,
    fn empty(): LogData;
    fn init(topic_list: &[]B256, data: Bytes): !LogData;
    fn initUnchecked(topic_list: &[]B256, data: Bytes): LogData;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !LogData;
    fn topics(_: auto): &[]B256;
    fn topicCount(): usize;
    fn topic0(): B256?;
    fn topic1(): B256?;
    fn topic2(): B256?;
    fn topic3(): B256?;
    fn isEmpty(): bool;
    fn eql(other: LogData): bool;
    fn pushTopic(_: auto, topic: B256): !void;
}

export class Log {
    address: Address,
    data: LogData,
    fn init(address: Address, topic_list: &[]B256, data: Bytes): !Log;
    fn fromLogData(address: Address, data: LogData): Log;
    fn empty(): Log;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !Log;
    fn topics(_: auto): &[]B256;
    fn topic0(): B256?;
    fn eql(other: Log): bool;
    fn accrueIntoBloom(_: auto, bloom: &mut Bloom);
    fn rlpEncode(alloc: std.mem.Allocator): ![]u8;
}

export fn logsBloom(logs: &[]Log): Bloom;
export fn bloomContainsLog(bloom: Bloom, log_item: Log): bool;
export enum DecimalSeparator {
    Dot,
    Comma
}

export class Unit {
    decimals: u8,
    fn fromDecimals(exp: u8): !Unit;
    fn fromName(unit_name: string): !Unit;
    fn getDecimals(): u8;
    fn wei(): U256;
    fn weiConst(): U256;
    fn name(): string;
    fn eql(other: Unit): bool;
}

export enum ParseUnitsKind {
    Unsigned,
    Signed
}

export class ParseUnits {
    kind: ParseUnitsKind,
    unsigned_val: U256,
    signed_val: I256,
    fn fromU256(v: U256): ParseUnits;
    fn fromI256(v: I256): ParseUnits;
    fn fromU64(v: u64): ParseUnits;
    fn fromI64(v: i64): ParseUnits;
    fn isSigned(): bool;
    fn toU256(): !U256;
    fn toI256(): !I256;
    fn parse(amount: string, unit: Unit): !ParseUnits;
    fn formatUnitsWith(alloc: std.mem.Allocator, unit: Unit, sep: DecimalSeparator): ![]u8;
    fn formatUnits(alloc: std.mem.Allocator, unit: Unit): ![]u8;
}

export fn parseUnits(amount: string, unit: Unit): !ParseUnits;
export fn parseUnitsByName(amount: string, unit_name: string): !ParseUnits;
export fn parseEther(eth: string): !U256;
export fn parseGwei(gwei: string): !U256;
export fn formatUnits(alloc: std.mem.Allocator, amount: U256, unit: Unit): ![]u8;
export fn formatSignedUnits(alloc: std.mem.Allocator, amount: I256, unit: Unit): ![]u8;
export fn formatEther(alloc: std.mem.Allocator, wei: U256): ![]u8;
export fn formatGwei(alloc: std.mem.Allocator, wei: U256): ![]u8;
export enum TxKindTag {
    Create,
    Call
}

export class TxKind {
    tag: TxKindTag,
    target: Address,
    fn create(): TxKind;
    fn call(addr: Address): TxKind;
    fn fromOption(addr: Address?): TxKind;
    fn isCreate(): bool;
    fn isCall(): bool;
    fn to(): Address?;
    fn eql(other: TxKind): bool;
    fn rlpEncode(alloc: std.mem.Allocator): ![]u8;
    fn rlpDecode(input: &[]u8): !TxKind;
}

export fn Sealed(comptime T: type): type;
export class FbHasher {
    state: u64,
    fn init(): FbHasher;
    fn withSeed(seed: u64): FbHasher;
    fn write(_: auto, bytes: &[]u8);
    fn finish(): u64;
}

export fn hashAddress(addr: Address): u64;
export fn hashB256(val: B256): u64;
export fn hashSelector(sel: Selector): u64;
export fn AddressMap(comptime V: type): type;
export fn B256Map(comptime V: type): type;
export fn pgEncodeByteaHex(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn pgDecodeByteaHex(alloc: std.mem.Allocator, input: string): ![]u8;
export class I256DivRem {
    quotient: I256,
    remainder: I256,
}

export fn i256DivRemEuclid(lhs: I256, rhs: I256): !I256DivRem;
export fn i256DivEuclid(lhs: I256, rhs: I256): !I256;
export fn i256RemEuclid(lhs: I256, rhs: I256): !I256;
export fn i256CheckedPow(base: I256, exp: u32): I256?;
export fn i256WrappingPow(base: I256, exp: u32): I256;
export fn i256SaturatingPow(base: I256, exp: u32): I256;
export fn i256Signum(v: I256): I256;
export fn i256Clamp(v: I256, lo: I256, hi: I256): I256;
export fn i256Midpoint(a: I256, b: I256): I256;
export fn i256AbsDiff(a: I256, b: I256): U256;
export fn i256CountOnes(v: I256): usize;
export fn i256CountZeros(v: I256): usize;
export fn i256LeadingZeros(v: I256): usize;
export fn i256TrailingZeros(v: I256): usize;
export fn i256LeadingOnes(v: I256): usize;
export fn i256TrailingOnes(v: I256): usize;
export fn i256Bit(v: I256, idx: usize): bool;
export fn i256RotateLeft(v: I256, shift: usize): I256;
export fn i256RotateRight(v: I256, shift: usize): I256;
export fn i256SwapBytes(v: I256): I256;
export fn i256ReverseBits(v: I256): I256;
export fn i256FromStrRadix(s: string, radix: u8): !I256;
export fn i256ToRadixString(alloc: std.mem.Allocator, v: I256, radix: u8): ![]u8;
export fn i256BorshEncode(v: I256): [32]u8;
export fn i256BorshDecode(input: &[]u8): !I256;
export fn i256ToJsonString(alloc: std.mem.Allocator, v: I256): ![]u8;
export fn i256FromJsonString(json_str: string): !I256;
export class I160 {
    inner: I256,
    fn tryFromI256(v: I256): !I160;
    fn fromI64(v: i64): I160;
    fn fromBeBytes(bytes: [20]u8): I160;
    fn toBeBytes(): [20]u8;
    fn isNegative(): bool;
    fn isPositive(): bool;
    fn isZero(): bool;
    fn eql(other: I160): bool;
    fn cmp(other: I160): Ordering;
    fn checkedAdd(other: I160): I160?;
    fn checkedSub(other: I160): I160?;
    fn checkedMul(other: I160): I160?;
    fn checkedDiv(other: I160): I160?;
    fn toDecString(alloc: std.mem.Allocator): ![]u8;
    fn fromDecStr(s: string): !I160;
}

export class I24 {
    value: i32,
    fn tryFromI32(v: i32): !I24;
    fn fromBeBytes(bytes: [3]u8): I24;
    fn toBeBytes(): [3]u8;
    fn checkedAdd(other: I24): I24?;
    fn checkedSub(other: I24): I24?;
    fn eql(other: I24): bool;
}

export fn i256TryToI128(v: I256): !i128;
export fn i256TryToU64(v: I256): !u64;
export fn i256TryToU128(v: I256): !u128;
export fn u256DivCeil(a: U256, b: U256): !U256;
export fn u256Midpoint(a: U256, b: U256): U256;
export fn u256AbsDiff(a: U256, b: U256): U256;
export fn u256Clamp(v: U256, lo: U256, hi: U256): U256;
export fn u256IsPowerOfTwo(v: U256): bool;
export fn u256NextPowerOfTwo(v: U256): U256?;
export fn u256Log2(v: U256): !usize;
export fn u256Log10(v: U256): !usize;
export fn u256CheckedLcm(a: U256, b: U256): U256?;
export fn u256PowMod(base: U256, exp: U256, modulus: U256): !U256;
export fn u256InvMod(a: U256, modulus: U256): U256?;
export fn u256RotateLeft(v: U256, shift: usize): U256;
export fn u256RotateRight(v: U256, shift: usize): U256;
export fn u256SwapBytes(v: U256): U256;
export fn u256ReverseBits(v: U256): U256;
export fn u256ToRadixString(alloc: std.mem.Allocator, v: U256, radix: u8): ![]u8;
export fn u256BorshEncode(v: U256): [32]u8;
export fn u256BorshDecode(input: &[]u8): !U256;
export fn u256ToJsonHex(alloc: std.mem.Allocator, v: U256): ![]u8;
export fn u256FromJson(json_str: string): !U256;
export fn u256MulDiv(a: U256, b: U256, denom: U256): !U256;
export fn u256MulDivCeil(a: U256, b: U256, denom: U256): !U256;
export fn u160CheckedAdd(a: U160, b: U160): U160?;
export fn u160CheckedSub(a: U160, b: U160): U160?;
export fn u160CheckedMul(a: U160, b: U160): U160?;
export fn u160Cmp(a: U160, b: U160): Ordering;
export fn u512ToBeBytes(v: U512): [64]u8;
export fn u512FromBeBytes(bytes: [64]u8): U512;
export fn b256HammingDistance(a: B256, b: B256): usize;
export fn b256CommonPrefixBits(a: B256, b: B256): usize;
export fn b256CommonPrefixNibbles(a: B256, b: B256): usize;
export fn b256Nibble(v: B256, nibble_idx: usize): u8;
export fn b256ToNibbles(v: B256): [64]u8;
export fn b256FromNibbles(nibbles: [64]u8): B256;
export fn b256CheckedInc(v: B256): B256?;
export fn b256CheckedDec(v: B256): B256?;
export class B256Split {
    high: B128,
    low: B128,
}

export fn b256Split(v: B256): B256Split;
export fn b256Join(high: B128, low: B128): B256;
export class B512Split {
    high: B256,
    low: B256,
}

export fn b512Split(v: B512): B512Split;
export fn b512Join(high: B256, low: B256): B512;
export fn b64FromU64Be(v: u64): B64;
export fn b64ToU64Be(v: B64): u64;
export fn b64FromU64Le(v: u64): B64;
export fn b64ToU64Le(v: B64): u64;
export fn selectorFromU32Be(v: u32): Selector;
export fn selectorToU32Be(s: Selector): u32;
export fn b256ToU64WordsBe(v: B256): [4]u64;
export fn b256FromU64WordsBe(words: [4]u64): B256;
export class ArchivedAddress {
    raw: &[]u8,
    fn fromBytes(buf: &[]u8): !ArchivedAddress;
    fn toAddress(): Address;
    fn eqlAddress(other: Address): bool;
}

export class ArchivedB256 {
    raw: &[]u8,
    fn fromBytes(buf: &[]u8): !ArchivedB256;
    fn toB256(): B256;
    fn eqlB256(other: B256): bool;
}

export class SchemaDescriptor {
    title: string,
    json_type: string,
    pattern: string,
    min_length: usize,
    max_length: usize,
}

export fn schemaForAddress(): SchemaDescriptor;
export fn schemaForB256(): SchemaDescriptor;
export fn schemaForSelector(): SchemaDescriptor;
export fn schemaForBytes(): SchemaDescriptor;
export fn schemaForBloom(): SchemaDescriptor;
export fn isAsciiPrintable(data: &[]u8): bool;
export fn bytes32FromAscii(s: string): !B256;
export fn bytes32ToAsciiSlice(b: &B256): &[]u8;
export fn pgEncodeU256Numeric(alloc: std.mem.Allocator, val: U256): ![]u8;
export fn pgDecodeU256Numeric(raw: &[]u8): !U256;
export fn pgEncodeI256Numeric(alloc: std.mem.Allocator, val: I256): ![]u8;
export fn pgDecodeI256Numeric(raw: &[]u8): !I256;
export class AddressSet {
    inner: AddressMap(bool),
    fn init(alloc: std.mem.Allocator): AddressSet;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn insert(_: auto, addr: Address): !bool;
    fn contains(addr: Address): bool;
    fn remove(_: auto, addr: Address): bool;
    fn clear(_: auto);
}

export class B256Set {
    inner: B256Map(bool),
    fn init(alloc: std.mem.Allocator): B256Set;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn insert(_: auto, h: B256): !bool;
    fn contains(h: B256): bool;
    fn remove(_: auto, h: B256): bool;
}

export fn SelectorMap(comptime V: type): type;
export fn rlpBytesEncodedLen(data: &[]u8): usize;
export fn rlpListEncodedLen(payload_len: usize): usize;
export fn rlpU64EncodedLen(val: u64): usize;
export fn rlpU128EncodedLen(val: u128): usize;
export fn rlpU256EncodedLen(val: U256): usize;
export class RlpEncoder {
    buf: std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): RlpEncoder;
    fn withCapacity(alloc: std.mem.Allocator, cap: usize): !RlpEncoder;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn asSlice(): &[]u8;
    fn toOwnedSlice(_: auto): ![]u8;
    fn toBytes(_: auto): !Bytes;
    fn encodeBool(_: auto, val: bool): !void;
    fn encodeU8(_: auto, val: u8): !void;
    fn encodeU16(_: auto, val: u16): !void;
    fn encodeU32(_: auto, val: u32): !void;
    fn encodeU64(_: auto, val: u64): !void;
    fn encodeU128(_: auto, val: u128): !void;
    fn encodeU256(_: auto, val: U256): !void;
    fn encodeU160(_: auto, val: U160): !void;
    fn encodeBytes(_: auto, data: &[]u8): !void;
    fn encodeAlloyBytes(_: auto, b: Bytes): !void;
    fn encodeString(_: auto, s: string): !void;
    fn encodeAddress(_: auto, addr: Address): !void;
    fn encodeB64(_: auto, v: B64): !void;
    fn encodeB128(_: auto, v: B128): !void;
    fn encodeB256(_: auto, v: B256): !void;
    fn encodeB512(_: auto, v: B512): !void;
    fn encodeSelector(_: auto, s: Selector): !void;
    fn encodeBloom(_: auto, b: Bloom): !void;
    fn encodeTxKind(_: auto, kind: TxKind): !void;
    fn encodeListHeader(_: auto, payload_len: usize): !void;
    fn encodeRawListPayload(_: auto, payload: &[]u8): !void;
    fn encodeEmptyList(_: auto): !void;
    fn encodeLog(_: auto, log_item: Log): !void;
    fn encodeSignature(_: auto, sig: Signature, chain_id: u64?): !void;
}

export class RlpDecoder {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): RlpDecoder;
    fn remaining(): usize;
    fn isEmpty(): bool;
    fn peekHeader(): !RlpHeader;
    fn decodeHeader(_: auto): !RlpHeader;
    fn decodeBytesSlice(_: auto): !&[]u8;
    fn decodeBytes(_: auto, alloc: std.mem.Allocator): !Bytes;
    fn decodeBool(_: auto): !bool;
    fn decodeU8(_: auto): !u8;
    fn decodeU16(_: auto): !u16;
    fn decodeU32(_: auto): !u32;
    fn decodeU64(_: auto): !u64;
    fn decodeU128(_: auto): !u128;
    fn decodeU256(_: auto): !U256;
    fn decodeAddress(_: auto): !Address;
    fn decodeB64(_: auto): !B64;
    fn decodeB128(_: auto): !B128;
    fn decodeB256(_: auto): !B256;
    fn decodeB512(_: auto): !B512;
    fn decodeBloom(_: auto): !Bloom;
    fn decodeTxKind(_: auto): !TxKind;
    fn enterList(_: auto): !RlpDecoder;
    fn decodeLog(_: auto, alloc: std.mem.Allocator): !Log;
    fn decodeSignature(_: auto): !Signature;
    fn skipItem(_: auto): !void;
    fn countItems(): !usize;
}

export fn abiPadLen(len: usize): usize;
export class AbiEncoder {
    buf: std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): AbiEncoder;
    fn withSelector(alloc: std.mem.Allocator, sel: Selector): !AbiEncoder;
    fn withSignature(alloc: std.mem.Allocator, sig: string): !AbiEncoder;
    fn deinit(_: auto);
    fn len(): usize;
    fn asSlice(): &[]u8;
    fn toOwnedSlice(_: auto): ![]u8;
    fn toBytes(_: auto): !Bytes;
    fn encodeWord(_: auto, word: [32]u8): !void;
    fn encodeB256(_: auto, v: B256): !void;
    fn encodeU256(_: auto, v: U256): !void;
    fn encodeI256(_: auto, v: I256): !void;
    fn encodeU64(_: auto, v: u64): !void;
    fn encodeU128(_: auto, v: u128): !void;
    fn encodeI64(_: auto, v: i64): !void;
    fn encodeBool(_: auto, v: bool): !void;
    fn encodeAddress(_: auto, addr: Address): !void;
    fn encodeFixedBytes(_: auto, raw: &[]u8): !void;
    fn encodeDynamicTail(_: auto, data: &[]u8): !void;
    fn encodeSingleDynamicBytes(_: auto, data: &[]u8): !void;
    fn encodeU256ArrayTail(_: auto, items: &[]U256): !void;
    fn encodeAddressArrayTail(_: auto, items: &[]Address): !void;
}

export class AbiPackedEncoder {
    buf: std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): AbiPackedEncoder;
    fn deinit(_: auto);
    fn asSlice(): &[]u8;
    fn toOwnedSlice(_: auto): ![]u8;
    fn packU8(_: auto, v: u8): !void;
    fn packBool(_: auto, v: bool): !void;
    fn packU16(_: auto, v: u16): !void;
    fn packU32(_: auto, v: u32): !void;
    fn packU64(_: auto, v: u64): !void;
    fn packU256(_: auto, v: U256): !void;
    fn packAddress(_: auto, addr: Address): !void;
    fn packB256(_: auto, v: B256): !void;
    fn packBytes(_: auto, data: &[]u8): !void;
    fn keccak256Hash(): B256;
}

export class AbiDecoder {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): AbiDecoder;
    fn remaining(): usize;
    fn readSelector(_: auto): !Selector;
    fn readWord(_: auto): ![32]u8;
    fn decodeB256(_: auto): !B256;
    fn decodeU256(_: auto): !U256;
    fn decodeI256(_: auto): !I256;
    fn decodeU64(_: auto): !u64;
    fn decodeU128(_: auto): !u128;
    fn decodeBool(_: auto): !bool;
    fn decodeAddress(_: auto): !Address;
    fn decodeDynamicBytesAt(_: auto, base_offset: usize): !&[]u8;
}

export class Eip712Domain {
    name: string?,
    version: string?,
    chain_id: u64?,
    verifying_contract: Address?,
    salt: B256?,
    fn computeTypeHash(alloc: std.mem.Allocator): !B256;
    fn separator(alloc: std.mem.Allocator): !B256;
    fn signingHash(alloc: std.mem.Allocator, struct_hash: B256): !B256;
}

export fn wadUnit(): U256;
export fn rayUnit(): U256;
export fn q96Unit(): U256;
export fn wadMulDown(a: U256, b: U256): !U256;
export fn wadMulUp(a: U256, b: U256): !U256;
export fn wadDivDown(a: U256, b: U256): !U256;
export fn wadDivUp(a: U256, b: U256): !U256;
export fn rayMulDown(a: U256, b: U256): !U256;
export fn rayDivDown(a: U256, b: U256): !U256;
export fn applyBps(amount: U256, bps: u64): !U256;
export fn calcNextBlockBaseFee(parent_gas_used: u64, parent_gas_limit: u64, parent_base_fee: u64): u64;
export fn fakeExponential(factor: U256, numerator: U256, denominator: U256): !U256;
export fn calcBlobGasPrice(excess_blob_gas: u64): !U256;
export enum BlockIdTag {
    Hash,
    Number
}

export class BlockHashOrNumber {
    tag: BlockIdTag,
    hash_val: BlockHash,
    num_val: BlockNumber,
    fn fromHash(h: BlockHash): BlockHashOrNumber;
    fn fromNumber(n: BlockNumber): BlockHashOrNumber;
    fn isHash(): bool;
    fn isNumber(): bool;
    fn asHash(): BlockHash?;
    fn asNumber(): BlockNumber?;
    fn eql(other: BlockHashOrNumber): bool;
}

export class AccessListItem {
    address: Address,
    storage_keys: &[]B256,
    fn init(address: Address, storage_keys: &[]B256): AccessListItem;
    fn keyCount(): usize;
}

export class LogFilter {
    addresses: &[]Address,
    topic0: B256?,
    topic1: B256?,
    topic2: B256?,
    topic3: B256?,
    fn empty(): LogFilter;
    fn matchesBloom(bloom: Bloom): bool;
    fn matchesLog(log_item: Log): bool;
}

export fn kzgToVersionedHash(commitment48: [48]u8): B256;
export fn isValidKzgVersionedHash(h: B256): bool;
export fn bytesToNibbles(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn nibblesToBytes(alloc: std.mem.Allocator, nibbles: &[]u8): ![]u8;
export fn hpEncode(alloc: std.mem.Allocator, nibbles: &[]u8, is_leaf: bool): ![]u8;
export class HpDecoded {
    nibbles: []u8,
    is_leaf: bool,
    alloc: std.mem.Allocator,
    fn deinit(_: auto);
}

export fn hpDecode(alloc: std.mem.Allocator, encoded: &[]u8): !HpDecoded;
export fn commonNibblePrefixLen(a: &[]u8, b: &[]u8): usize;
export fn hashPairSorted(a: B256, b: B256): B256;
export fn hashPairOrdered(left: B256, right: B256): B256;
export class MerkleTree {
    alloc: std.mem.Allocator,
    leaves: std.ArrayListUnmanaged(B256),
    sorted_pairs: bool,
    fn init(alloc: std.mem.Allocator, sorted_pairs: bool): MerkleTree;
    fn deinit(_: auto);
    fn addLeaf(_: auto, leaf: B256): !void;
    fn addRawLeaf(_: auto, data: &[]u8): !void;
    fn leafCount(): usize;
    fn computeRoot(): !B256;
    fn generateProof(alloc: std.mem.Allocator, leaf_index: usize): ![]B256;
}

export fn verifyMerkleProofSorted(root: B256, leaf: B256, proof: &[]B256): bool;
export fn verifyMerkleProofOrdered(root: B256, leaf: B256, leaf_index: usize, proof: &[]B256): bool;
export fn mappingStorageSlot(key_word: B256, base_slot: B256): B256;
export fn arrayElementSlot(base_slot: B256, index: u64): B256;
export enum TxType {
    Legacy,
    Eip2930,
    Eip1559,
    Eip4844,
    Eip7702
}

export class TxLegacy {
    chain_id: ChainId?,
    nonce: u64,
    gas_price: u128,
    gas_limit: u64,
    to: TxKind,
    value: U256,
    input: Bytes,
    fn deinit(_: auto);
    fn encodeForSigning(alloc: std.mem.Allocator): ![]u8;
    fn signatureHash(alloc: std.mem.Allocator): !B256;
    fn encodeSigned(alloc: std.mem.Allocator, sig: Signature): ![]u8;
    fn txHash(alloc: std.mem.Allocator, sig: Signature): !B256;
    fn maxCost(): U256;
}

export class TxEip1559 {
    chain_id: ChainId,
    nonce: u64,
    max_priority_fee_per_gas: u128,
    max_fee_per_gas: u128,
    gas_limit: u64,
    to: TxKind,
    value: U256,
    input: Bytes,
    access_list: &[]AccessListItem,
    fn deinit(_: auto);
    fn effectiveGasPrice(base_fee: u128): u128;
    fn encodeAccessList(alloc: std.mem.Allocator, items: &[]AccessListItem): ![]u8;
    fn encodeForSigning(alloc: std.mem.Allocator): ![]u8;
    fn signatureHash(alloc: std.mem.Allocator): !B256;
    fn encodeSigned2718(alloc: std.mem.Allocator, sig: Signature): ![]u8;
    fn txHash(alloc: std.mem.Allocator, sig: Signature): !B256;
    fn maxCost(): U256;
}

export fn calcIntrinsicGas(is_create: bool, input: &[]u8, access_list_addrs: usize, access_list_keys: usize): u64;
export fn formatQuantityU64(alloc: std.mem.Allocator, val: u64): ![]u8;
export fn parseQuantityU64(s: string): !u64;
export fn formatQuantityU128(alloc: std.mem.Allocator, val: u128): ![]u8;
export fn parseQuantityU128(s: string): !u128;
export fn formatQuantityU256(alloc: std.mem.Allocator, val: U256): ![]u8;
export fn parseQuantityU256(s: string): !U256;
export enum BlockTagKind {
    Latest,
    Finalized,
    Safe,
    Earliest,
    Pending,
    Number
}

export class BlockNumberOrTag {
    kind: BlockTagKind,
    number: BlockNumber,
    fn fromNumber(n: BlockNumber): BlockNumberOrTag;
    fn parse(s: string): !BlockNumberOrTag;
    fn format(alloc: std.mem.Allocator): ![]u8;
    fn isTag(): bool;
    fn isNumber(): bool;
    fn asNumber(): BlockNumber?;
    fn eql(other: BlockNumberOrTag): bool;
}

export class I192 {
    inner: I256,
    fn tryFromI256(v: I256): !I192;
    fn fromI64(v: i64): I192;
    fn fromI128(v: i128): I192;
    fn fromBeBytes(bytes: [24]u8): I192;
    fn fromLeBytes(bytes: [24]u8): I192;
    fn toBeBytes(): [24]u8;
    fn toLeBytes(): [24]u8;
    fn isNegative(): bool;
    fn isPositive(): bool;
    fn isZero(): bool;
    fn sign(): Sign;
    fn unsignedAbs(): U256;
    fn eql(other: I192): bool;
    fn cmp(other: I192): Ordering;
    fn lt(other: I192): bool;
    fn le(other: I192): bool;
    fn gt(other: I192): bool;
    fn ge(other: I192): bool;
    fn checkedAdd(other: I192): I192?;
    fn checkedSub(other: I192): I192?;
    fn checkedMul(other: I192): I192?;
    fn checkedDiv(other: I192): I192?;
    fn checkedRem(other: I192): I192?;
    fn checkedNeg(): I192?;
    fn checkedAbs(): I192?;
    fn saturatingAdd(other: I192): I192;
    fn saturatingSub(other: I192): I192;
    fn fromDecStr(s: string): !I192;
    fn toDecString(alloc: std.mem.Allocator): ![]u8;
}

export class I96 {
    value: i128,
    fn tryFromI128(v: i128): !I96;
    fn fromI64(v: i64): I96;
    fn fromBeBytes(bytes: [12]u8): I96;
    fn toBeBytes(): [12]u8;
    fn isNegative(): bool;
    fn isPositive(): bool;
    fn isZero(): bool;
    fn eql(other: I96): bool;
    fn checkedAdd(other: I96): I96?;
    fn checkedSub(other: I96): I96?;
    fn checkedMul(other: I96): I96?;
    fn checkedDiv(other: I96): I96?;
    fn toI256(): I256;
}

export class I48 {
    value: i64,
    fn tryFromI64(v: i64): !I48;
    fn fromBeBytes(bytes: [6]u8): I48;
    fn toBeBytes(): [6]u8;
    fn checkedAdd(other: I48): I48?;
    fn checkedSub(other: I48): I48?;
    fn eql(other: I48): bool;
}

export fn sd59x18Mul(a: I256, b: I256): !I256;
export fn sd59x18Div(a: I256, b: I256): !I256;
export fn i256AvgTrunc(a: I256, b: I256): I256;
export class U192 {
    inner: U256,
    fn tryFromU256(v: U256): !U192;
    fn fromU64(v: u64): U192;
    fn fromU128(v: u128): U192;
    fn fromBeBytes(bytes: [24]u8): U192;
    fn fromLeBytes(bytes: [24]u8): U192;
    fn toBeBytes(): [24]u8;
    fn toLeBytes(): [24]u8;
    fn toU256(): U256;
    fn isZero(): bool;
    fn eql(other: U192): bool;
    fn cmp(other: U192): Ordering;
    fn checkedAdd(other: U192): U192?;
    fn checkedSub(other: U192): U192?;
    fn checkedMul(other: U192): U192?;
    fn checkedDiv(other: U192): U192?;
    fn fromDecStr(s: string): !U192;
    fn toDecString(alloc: std.mem.Allocator): ![]u8;
}

export class U96 {
    value: u128,
    fn tryFromU128(v: u128): !U96;
    fn fromU64(v: u64): U96;
    fn fromBeBytes(bytes: [12]u8): U96;
    fn toBeBytes(): [12]u8;
    fn checkedAdd(other: U96): U96?;
    fn checkedSub(other: U96): U96?;
    fn checkedMul(other: U96): U96?;
    fn eql(other: U96): bool;
    fn toU256(): U256;
}

export class U48 {
    value: u64,
    fn tryFromU64(v: u64): !U48;
    fn fromBeBytes(bytes: [6]u8): U48;
    fn toBeBytes(): [6]u8;
    fn checkedAdd(other: U48): U48?;
    fn checkedSub(other: U48): U48?;
    fn eql(other: U48): bool;
}

export class U24 {
    value: u32,
    fn tryFromU32(v: u32): !U24;
    fn fromBeBytes(bytes: [3]u8): U24;
    fn toBeBytes(): [3]u8;
    fn checkedAdd(other: U24): U24?;
    fn checkedSub(other: U24): U24?;
    fn eql(other: U24): bool;
}

export class PackedNonce {
    key: U192,
    sequence: u64,
    fn pack(): U256;
    fn unpack(nonce: U256): PackedNonce;
}

export fn isEip7702DelegationCode(code: &[]u8): bool;
export fn parseEip7702Delegation(code: &[]u8): Address?;
export fn encodeEip7702Delegation(target: Address): [23]u8;
export class Authorization {
    chain_id: U256,
    address: Address,
    nonce: u64,
    fn init(chain_id: U256, address: Address, nonce: u64): Authorization;
    fn isCrossChain(): bool;
    fn encodeForSigning(alloc: std.mem.Allocator): ![]u8;
    fn signatureHash(alloc: std.mem.Allocator): !B256;
    fn eql(other: Authorization): bool;
}

export class SignedAuthorization {
    inner: Authorization,
    y_parity: u8,
    r: U256,
    s: U256,
    fn init(auth: Authorization, sig: Signature): SignedAuthorization;
    fn rlpEncode(alloc: std.mem.Allocator): ![]u8;
    fn rlpDecode(input: &[]u8): !SignedAuthorization;
    fn signature(): Signature;
}

export class TxEip2930 {
    chain_id: ChainId,
    nonce: u64,
    gas_price: u128,
    gas_limit: u64,
    to: TxKind,
    value: U256,
    input: Bytes,
    access_list: &[]AccessListItem,
    fn deinit(_: auto);
    fn encodeAccessList(alloc: std.mem.Allocator, items: &[]AccessListItem): ![]u8;
    fn encodeForSigning(alloc: std.mem.Allocator): ![]u8;
    fn signatureHash(alloc: std.mem.Allocator): !B256;
}

export class TxEip4844 {
    chain_id: ChainId,
    nonce: u64,
    max_priority_fee_per_gas: u128,
    max_fee_per_gas: u128,
    gas_limit: u64,
    to: Address,
    value: U256,
    input: Bytes,
    max_fee_per_blob_gas: u128,
    blob_versioned_hashes: &[]B256,
    fn deinit(_: auto);
    fn blobGasUsed(): u64;
    fn maxBlobCost(): U256;
    fn encodeForSigning(alloc: std.mem.Allocator): ![]u8;
    fn signatureHash(alloc: std.mem.Allocator): !B256;
}

export fn evmSignExtend(b: U256, x: U256): U256;
export fn evmByte(i: U256, x: U256): U256;
export fn evmSar(shift: U256, value: U256): U256;
export fn evmShl(shift: U256, value: U256): U256;
export fn evmShr(shift: U256, value: U256): U256;
export fn evmSdiv(a: U256, b: U256): U256;
export fn evmSmod(a: U256, b: U256): U256;
export fn evmAddMod(a: U256, b: U256, n: U256): U256;
export fn evmMulMod(a: U256, b: U256, n: U256): U256;
export fn evmExp(base: U256, exp: U256): U256;
export fn evmSlt(a: U256, b: U256): bool;
export fn evmSgt(a: U256, b: U256): bool;
export fn evmClz(x: U256): U256;
export class Withdrawal {
    index: u64,
    validator_index: u64,
    address: Address,
    amount_gwei: u64,
    fn init(index: u64, validator_index: u64, address: Address, amount_gwei: u64): Withdrawal;
    fn amountWei(): U256;
    fn rlpEncode(alloc: std.mem.Allocator): ![]u8;
    fn rlpDecode(input: &[]u8): !Withdrawal;
    fn eql(other: Withdrawal): bool;
}

export class BlockHeader {
    parent_hash: B256,
    ommers_hash: B256,
    beneficiary: Address,
    state_root: B256,
    transactions_root: B256,
    receipts_root: B256,
    logs_bloom: Bloom,
    difficulty: U256,
    number: u64,
    gas_limit: u64,
    gas_used: u64,
    timestamp: u64,
    extra_data: &[]u8,
    mix_hash: B256,
    nonce: B64,
    base_fee_per_gas: u64?,
    withdrawals_root: B256?,
    blob_gas_used: u64?,
    excess_blob_gas: u64?,
    parent_beacon_block_root: B256?,
    fn rlpEncode(alloc: std.mem.Allocator): ![]u8;
    fn hashSlow(alloc: std.mem.Allocator): !B256;
}

export fn ensNamehash(name: string): B256;
export fn ensLabelhash(label: string): B256;
export fn ensDnsEncode(alloc: std.mem.Allocator, name: string): ![]u8;
export fn ensDnsDecode(alloc: std.mem.Allocator, wire: &[]u8): ![]u8;
export class AccountState {
    nonce: u64,
    balance: U256,
    storage_root: B256,
    code_hash: B256,
    fn empty(): AccountState;
    fn isEmpty(): bool;
    fn isContract(): bool;
    fn rlpEncode(alloc: std.mem.Allocator): ![]u8;
    fn rlpDecode(input: &[]u8): !AccountState;
    fn eql(other: AccountState): bool;
}

export class Eip681Uri {
    target: Address,
    chain_id: u64?,
    value_wei: U256?,
    gas_limit: u64?,
    fn format(alloc: std.mem.Allocator): ![]u8;
    fn parse(uri: string): !Eip681Uri;
}

export enum SolidityPanicCode {
    Generic,
    AssertFailed,
    ArithmeticOverflow,
    DivisionByZero,
    InvalidEnumValue,
    InvalidStorageByteArray,
    EmptyArrayPop,
    ArrayOutOfBounds,
    MemoryAllocationOverflow,
    ZeroInitializedFunctionPointer,
    Unknown
}

export enum RevertReasonKind {
    Empty,
    ErrorString,
    PanicCode,
    CustomError
}

export class RevertReason {
    kind: RevertReasonKind,
    message: &[]u8,
    panic_code: u64,
    custom_selector: Selector,
    fn decode(revert_data: &[]u8): RevertReason;
    fn panicKind(): SolidityPanicCode;
}

export fn encodeErrorString(alloc: std.mem.Allocator, msg: string): ![]u8;
export fn encodePanicCode(alloc: std.mem.Allocator, code: u64): ![]u8;
export fn encodeErc20Transfer(alloc: std.mem.Allocator, to: Address, amount: U256): ![]u8;
export fn encodeErc20Approve(alloc: std.mem.Allocator, spender: Address, amount: U256): ![]u8;
export fn encodeErc20TransferFrom(alloc: std.mem.Allocator, sender: Address, to: Address, amount: U256): ![]u8;
export fn encodeErc20BalanceOf(alloc: std.mem.Allocator, owner: Address): ![]u8;
export class Erc20TransferEvent {
    token: Address,
    sender: Address,
    to: Address,
    value: U256,
    fn topic0(): B256;
    fn decodeFromLog(log_item: Log): !Erc20TransferEvent;
}

export class Erc20ApprovalEvent {
    token: Address,
    owner: Address,
    spender: Address,
    value: U256,
    fn topic0(): B256;
    fn decodeFromLog(log_item: Log): !Erc20ApprovalEvent;
}

export fn extractCalldataSelector(calldata: &[]u8): Selector?;
export fn computeErc165InterfaceId(selectors: &[]Selector): Selector;
export class Erc721TransferEvent {
    contract_addr: Address,
    sender: Address,
    to: Address,
    token_id: U256,
    fn topic0(): B256;
    fn decodeFromLog(log_item: Log): !Erc721TransferEvent;
    fn isMint(): bool;
    fn isBurn(): bool;
}

export class Erc1155TransferSingleEvent {
    contract_addr: Address,
    operator: Address,
    sender: Address,
    to: Address,
    id: U256,
    value: U256,
    fn topic0(): B256;
    fn decodeFromLog(log_item: Log): !Erc1155TransferSingleEvent;
}

export class WethDepositEvent {
    weth: Address,
    dst: Address,
    wad: U256,
    fn topic0(): B256;
    fn decodeFromLog(log_item: Log): !WethDepositEvent;
}

export class WethWithdrawalEvent {
    weth: Address,
    src: Address,
    wad: U256,
    fn topic0(): B256;
    fn decodeFromLog(log_item: Log): !WethWithdrawalEvent;
}

