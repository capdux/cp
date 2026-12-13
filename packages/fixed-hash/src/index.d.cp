// Type definitions for CP

export error FixedHashError { InvalidSliceLength, InvalidHexLength, InvalidHexCharacter, BufferTooSmall, NotEnoughData, OutOfMemory }

export enum Ordering {
    Less,
    Equal,
    Greater
}

export enum ByteOrder {
    BigEndian,
    LittleEndian,
    NativeEndian
}

export fn isHostBigEndian(): bool;
export fn hexNibble(c: u8): u8?;
export fn parseHexInto(input: string, dst: []u8): !FixedHashError;
export fn readU64WithOrder(buf: [8]u8, order: ByteOrder): u64;
export fn writeU64WithOrder(val: u64, order: ByteOrder): [8]u8;
export fn compareBytes(a: &[]u8, b: &[]u8): Ordering;
export fn fnv1a64(bytes: &[]u8): u64;
export fn popCountBytes(bytes: &[]u8): usize;
export fn leadingZeroBits(bytes: &[]u8): usize;
export fn trailingZeroBits(bytes: &[]u8): usize;
export fn commonPrefixBits(a: &[]u8, b: &[]u8): usize;
export class HashRng {
    state: u64,
    fn seed(s: u64): HashRng;
    fn nextU64(_: auto): u64;
    fn nextU8(_: auto): u8;
    fn fillBytes(_: auto, dst: []u8);
}

export class Unstructured {
    data: &[]u8,
    pos: usize,
    fn init(src: &[]u8): Unstructured;
    fn remaining(): usize;
    fn fillBuffer(_: auto, dst: []u8): !FixedHashError;
}

export class FixedHash {
    bytes: [N]u8,
    fn repeatByte(byte: u8): FixedHash<N>;
    fn zero(): FixedHash<N>;
    fn default(): FixedHash<N>;
    fn lenBytes(): usize;
    fn fromBytes(arr: [N]u8): FixedHash<N>;
    fn fromSlice(src: &[]u8): FixedHash<N>;
    fn tryFromSlice(src: &[]u8): FixedHash<N> ! FixedHashError;
    fn fromStr(input: string): FixedHash<N> ! FixedHashError;
    fn fromLowU64(val: u64, order: ByteOrder): FixedHash<N>;
    fn fromLowU64Be(val: u64): FixedHash<N>;
    fn fromLowU64Le(val: u64): FixedHash<N>;
    fn fromLowU64Ne(val: u64): FixedHash<N>;
    fn random(): FixedHash<N>;
    fn randomUsing(rng: &mut HashRng): FixedHash<N>;
    fn fromUnstructured(u: &mut Unstructured): FixedHash<N> ! FixedHashError;
    fn asBytes(_: auto): &[]u8;
    fn asBytesMut(_: auto): []u8;
    fn asFixedBytes(_: auto): &[N]u8;
    fn asFixedBytesMut(_: auto): &mut [N]u8;
    fn toFixedBytes(): [N]u8;
    fn clone(): FixedHash<N>;
    fn get(idx: usize): u8;
    fn set(_: auto, idx: usize, val: u8);
    fn assignFromSlice(_: auto, src: &[]u8);
    fn tryAssignFromSlice(_: auto, src: &[]u8): !FixedHashError;
    fn leastSignificantBytes(_: auto, n: usize): &[]u8;
    fn toLowU64(order: ByteOrder): u64;
    fn toLowU64Be(): u64;
    fn toLowU64Le(): u64;
    fn toLowU64Ne(): u64;
    fn randomize(_: auto);
    fn randomizeUsing(_: auto, rng: &mut HashRng);
    fn isZero(): bool;
    fn covers(other: FixedHash<N>): bool;
    fn isAllOnes(): bool;
    fn constantTimeEql(other: FixedHash<N>): bool;
    fn reverseBytes(): FixedHash<N>;
    fn toLowU32Be(): u32;
    fn toLowU32Le(): u32;
    fn fromLowU32Be(val: u32): FixedHash<N>;
    fn fromLowU32Le(val: u32): FixedHash<N>;
    fn eql(other: FixedHash<N>): bool;
    fn cmp(other: FixedHash<N>): Ordering;
    fn lt(other: FixedHash<N>): bool;
    fn le(other: FixedHash<N>): bool;
    fn gt(other: FixedHash<N>): bool;
    fn ge(other: FixedHash<N>): bool;
    fn hashCode(): u64;
    fn bitOr(rhs: FixedHash<N>): FixedHash<N>;
    fn bitOrAssign(_: auto, rhs: FixedHash<N>);
    fn bitAnd(rhs: FixedHash<N>): FixedHash<N>;
    fn bitAndAssign(_: auto, rhs: FixedHash<N>);
    fn bitXor(rhs: FixedHash<N>): FixedHash<N>;
    fn bitXorAssign(_: auto, rhs: FixedHash<N>);
    fn bitNot(): FixedHash<N>;
    fn countOnes(): usize;
    fn leadingZeros(): usize;
    fn trailingZeros(): usize;
    fn sharedPrefixBits(other: FixedHash<N>): usize;
    fn toLowerHex(out: []u8): string ! FixedHashError;
    fn toLowerHexPrefixed(out: []u8): string ! FixedHashError;
    fn toUpperHex(out: []u8): string ! FixedHashError;
    fn toUpperHexPrefixed(out: []u8): string ! FixedHashError;
    fn formatShort(out: []u8): string ! FixedHashError;
    fn toHexAlloc(alloc: std.mem.Allocator): []u8 ! FixedHashError;
    fn formatShortAlloc(alloc: std.mem.Allocator): []u8 ! FixedHashError;
}

export fn fixedHashSize(comptime n_bytes: usize): usize;
