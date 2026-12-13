// Type definitions for CP

export enum RlpErrorKind {
    None,
    Overflow,
    LeadingZero,
    InputTooShort,
    NonCanonicalSingleByte,
    NonCanonicalSize,
    UnexpectedLength,
    UnexpectedString,
    UnexpectedList,
    ListLengthMismatch,
    Custom
}

export class RlpError {
    kind: RlpErrorKind,
    expected: usize,
    got: usize,
    detail: &[]u8,
    fn overflow(): RlpError;
    fn leadingZero(): RlpError;
    fn inputTooShort(): RlpError;
    fn nonCanonicalSingleByte(): RlpError;
    fn nonCanonicalSize(): RlpError;
    fn unexpectedLength(): RlpError;
    fn unexpectedString(): RlpError;
    fn unexpectedList(): RlpError;
    fn listLengthMismatch(expected: usize, got: usize): RlpError;
    fn custom(msg: &[]u8): RlpError;
    fn isNone(): bool;
    fn message(): &[]u8;
    fn eq(other: RlpError): bool;
}

export fn RlpResult(comptime T: type): type;
export fn lengthOfLength(payload_length: usize): usize;
export fn u64ToBeBytesTrimmed(val: u64, dst: &mut [8]u8): &[]u8;
export fn u128ToBeBytesTrimmed(val: u128, dst: &mut [16]u8): &[]u8;
export class PayloadView {
    is_list: bool,
    bytes: &[]u8,
    items: std.ArrayListUnmanaged([]const u8),
    allocator: std.mem.Allocator?,
    fn fromString(s: &[]u8): PayloadView;
    fn fromList(allocator: std.mem.Allocator, list_items: std.ArrayListUnmanaged([]const u8)): PayloadView;
    fn deinit(_: auto);
    fn itemCount(): usize;
    fn itemAt(idx: usize): (&[]u8)?;
}

export class SliceCursor {
    data: &[]u8,
    fn init(src: &[]u8): SliceCursor;
    fn remaining(): usize;
    fn isEmpty(): bool;
    fn peekByte(): u8?;
    fn advance(_: auto, cnt: usize): &[]u8;
}

export class Header {
    list: bool,
    payload_length: usize,
    fn init(is_list: bool, payload_len: usize): Header;
    fn length(): usize;
    fn lengthWithPayload(): usize;
    fn eq(other: Header): bool;
    fn encode(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): bool;
    fn decode(cursor: &mut SliceCursor): RlpResult(Header);
    fn decodeBytes(cursor: &mut SliceCursor, is_list: bool): RlpResult([]const u8);
    fn decodeStr(cursor: &mut SliceCursor): RlpResult([]const u8);
    fn decodeRaw(allocator: std.mem.Allocator, cursor: &mut SliceCursor): RlpResult(PayloadView);
}

export class RlpBuf {
    allocator: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(allocator: std.mem.Allocator): RlpBuf;
    fn initCapacity(allocator: std.mem.Allocator, cap: usize): RlpBuf;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn asSlice(): &[]u8;
    fn len(): usize;
    fn putU8(_: auto, b: u8): bool;
    fn putSlice(_: auto, data: &[]u8): bool;
    fn encodeHeader(_: auto, hdr: Header): bool;
    fn encodeBytes(_: auto, data: &[]u8): bool;
    fn encodeStr(_: auto, s: &[]u8): bool;
    fn encodeBool(_: auto, v: bool): bool;
    fn encodeU8(_: auto, x: u8): bool;
    fn encodeU16(_: auto, x: u16): bool;
    fn encodeU32(_: auto, x: u32): bool;
    fn encodeU64(_: auto, x: u64): bool;
    fn encodeUsize(_: auto, x: usize): bool;
    fn encodeU128(_: auto, x: u128): bool;
    fn encodeIpv4(_: auto, octets: [4]u8): bool;
    fn encodeIpv6(_: auto, octets: [16]u8): bool;
    fn encodeBytesList(_: auto, items: &[]&[]u8): bool;
    fn encodeU64List(_: auto, items: &[]u64): bool;
    fn encodeRawList(_: auto, raw_items: &[]&[]u8): bool;
}

export fn bytesEncodedLen(data: &[]u8): usize;
export fn boolEncodedLen(): usize;
export fn u8EncodedLen(x: u8): usize;
export fn u16EncodedLen(x: u16): usize;
export fn u32EncodedLen(x: u32): usize;
export fn u64EncodedLen(x: u64): usize;
export fn usizeEncodedLen(x: usize): usize;
export fn u128EncodedLen(x: u128): usize;
export fn maxEncodedLenBytes(n: usize): usize;
export fn bytesListLength(items: &[]&[]u8): usize;
export fn u64ListLength(items: &[]u64): usize;
export fn payloadLengthFromLength(total_len: usize): usize;
export fn encodeBytes(allocator: std.mem.Allocator, data: &[]u8): RlpBuf;
export fn encodeU64(allocator: std.mem.Allocator, x: u64): RlpBuf;
export fn encodeU128(allocator: std.mem.Allocator, x: u128): RlpBuf;
export fn encodeBytesList(allocator: std.mem.Allocator, items: &[]&[]u8): RlpBuf;
export class Rlp {
    payload_view: SliceCursor,
    fn init(payload: &[]u8): RlpResult(Rlp);
    fn isEmpty(): bool;
    fn remaining(): usize;
    fn nextBytes(_: auto): RlpResult(([]const u8)?);
    fn nextStr(_: auto): RlpResult(([]const u8)?);
    fn nextU64(_: auto): RlpResult(u64?);
    fn nextBool(_: auto): RlpResult(bool?);
}

export fn staticLeftPad(comptime N: usize, data: &[]u8): RlpResult([N]u8);
export fn decodeUint(comptime T: type, cursor: &mut SliceCursor): RlpResult(T);
export fn decodeU8(cursor: &mut SliceCursor): RlpResult(u8);
export fn decodeU16(cursor: &mut SliceCursor): RlpResult(u16);
export fn decodeU32(cursor: &mut SliceCursor): RlpResult(u32);
export fn decodeU64(cursor: &mut SliceCursor): RlpResult(u64);
export fn decodeUsize(cursor: &mut SliceCursor): RlpResult(usize);
export fn decodeU128(cursor: &mut SliceCursor): RlpResult(u128);
export fn decodeNonZeroU64(cursor: &mut SliceCursor): RlpResult(u64);
export fn decodeBool(cursor: &mut SliceCursor): RlpResult(bool);
export fn decodeBytes(cursor: &mut SliceCursor): RlpResult([]const u8);
export fn decodeStr(cursor: &mut SliceCursor): RlpResult([]const u8);
export fn decodeFixedBytes(comptime N: usize, cursor: &mut SliceCursor): RlpResult([N]u8);
export fn decodeIpv4(cursor: &mut SliceCursor): RlpResult([4]u8);
export fn decodeIpv6(cursor: &mut SliceCursor): RlpResult([16]u8);
export fn decodeAppendBytes(allocator: std.mem.Allocator, cursor: &mut SliceCursor, out: &mut std.ArrayListUnmanaged([]const u8)): RlpError;
export fn decodeAppendU64(allocator: std.mem.Allocator, cursor: &mut SliceCursor, out: &mut std.ArrayListUnmanaged(u64)): RlpError;
export fn decodeExactBytes(src: &[]u8): RlpResult([]const u8);
export fn decodeExactU64(src: &[]u8): RlpResult(u64);
export fn decodeExactU128(src: &[]u8): RlpResult(u128);
export fn decodeExactBool(src: &[]u8): RlpResult(bool);
