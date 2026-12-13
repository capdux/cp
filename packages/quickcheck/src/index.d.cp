// Type definitions for CP

export class Gen {
    s0: u64,
    s1: u64,
    s2: u64,
    s3: u64,
    gen_size: usize,
    fn init(size_val: usize): Gen;
    fn fromSizeAndSeed(size_val: usize, seed: u64): Gen;
    fn size(): usize;
    fn withSize(new_size: usize): Gen;
    fn nextU64(_: auto): u64;
    fn nextU32(_: auto): u32;
    fn nextU16(_: auto): u16;
    fn nextU8(_: auto): u8;
    fn nextU128(_: auto): u128;
    fn nextUsize(_: auto): usize;
    fn nextI8(_: auto): i8;
    fn nextI16(_: auto): i16;
    fn nextI32(_: auto): i32;
    fn nextI64(_: auto): i64;
    fn nextI128(_: auto): i128;
    fn nextIsize(_: auto): isize;
    fn nextBool(_: auto): bool;
    fn nextUnitF64(_: auto): f64;
    fn nextUnitF32(_: auto): f32;
    fn rangeU64(_: auto, lo: u64, hi: u64): u64;
    fn rangeU64Inclusive(_: auto, lo: u64, hi: u64): u64;
    fn rangeUsize(_: auto, lo: usize, hi: usize): usize;
    fn rangeU32(_: auto, lo: u32, hi: u32): u32;
    fn rangeU8(_: auto, lo: u8, hi: u8): u8;
    fn rangeI64(_: auto, lo: i64, hi: i64): i64;
    fn chooseIndex(_: auto, len: usize): usize?;
    fn chooseU8(_: auto, slice: &[]u8): u8?;
    fn chooseU64(_: auto, slice: &[]u64): u64?;
    fn chooseI64(_: auto, slice: &[]i64): i64?;
    fn chooseU32(_: auto, slice: &[]u32): u32?;
    fn chooseF64(_: auto, slice: &[]f64): f64?;
    fn fillBytes(_: auto, buf: []u8);
    fn shuffleBytes(_: auto, slice: []u8);
    fn ratio(_: auto, num: u64, denom: u64): bool;
}

export class EmptyShrinker {
    _unused: u8,
    fn init(): EmptyShrinker<T>;
    fn next(_: auto): T?;
}

export class SingleShrinker {
    val: T?,
    fn init(value: T): SingleShrinker<T>;
    fn next(_: auto): T?;
}

export fn emptyShrinkerU64(): EmptyShrinker<u64>;
export fn singleShrinkerU64(value: u64): SingleShrinker<u64>;
export class NoShrink {
    inner: T,
    fn init(val: T): NoShrink<T>;
    fn intoInner(): T;
    fn get(): T;
    fn shrink(): EmptyShrinker<T>;
}

export class BoolShrinker {
    emitted: bool,
    val: bool,
    fn init(val: bool): BoolShrinker;
    fn next(_: auto): bool?;
}

export class UnsignedShrinker {
    x: T,
    i: T,
    yielded_zero: bool,
    fn init(x: T): UnsignedShrinker<T>;
    fn next(_: auto): T?;
}

export class SignedShrinker {
    x: T,
    i: T,
    stage: u8,
    fn init(x: T): SignedShrinker<T>;
    fn next(_: auto): T?;
}

export class FloatShrinker {
    x: T,
    cur: T,
    stage: u8,
    steps: u32,
    fn init(x: T): FloatShrinker<T>;
    fn next(_: auto): T?;
}

export fn isValidUnicodeScalar(cp: u32): bool;
export class CharShrinker {
    inner: UnsignedShrinker<u32>,
    fn init(c: u21): CharShrinker;
    fn next(_: auto): u21?;
}

export class SliceChunkShrinker {
    seed: &[]T,
    chunk_size: usize,
    offset: usize,
    done: bool,
    fn init(seed: &[]T): SliceChunkShrinker<T>;
    fn next(_: auto, alloc: std.mem.Allocator): !([]T)?;
}

export class BoolSliceShrinker {
    chunks: SliceChunkShrinker<bool>,
    elem_idx: usize,
    fn init(seed: &[]bool): BoolSliceShrinker;
    fn next(_: auto, alloc: std.mem.Allocator): !([]bool)?;
}

export class I64SliceShrinker {
    chunks: SliceChunkShrinker<i64>,
    elem_idx: usize,
    elem_shrinker: SignedShrinker<i64>,
    elem_started: bool,
    fn init(seed: &[]i64): I64SliceShrinker;
    fn next(_: auto, alloc: std.mem.Allocator): !([]i64)?;
}

export class StringShrinker {
    chunks: SliceChunkShrinker<u8>,
    elem_idx: usize,
    elem_shrinker: UnsignedShrinker<u8>,
    elem_started: bool,
    fn init(seed: &[]u8): StringShrinker;
    fn next(_: auto, alloc: std.mem.Allocator): !([]u8)?;
}

export class PairI64Shrinker {
    a: i64,
    b: i64,
    sa: SignedShrinker<i64>,
    sb: SignedShrinker<i64>,
    in_b: bool,
    fn init(a: i64, b: i64): PairI64Shrinker;
    fn next(_: auto): [2]i64?;
}

export fn arbitraryBool(g: &mut Gen): bool;
export fn arbitraryU8(g: &mut Gen): u8;
export fn arbitraryU16(g: &mut Gen): u16;
export fn arbitraryU32(g: &mut Gen): u32;
export fn arbitraryU64(g: &mut Gen): u64;
export fn arbitraryU128(g: &mut Gen): u128;
export fn arbitraryUsize(g: &mut Gen): usize;
export fn arbitraryI8(g: &mut Gen): i8;
export fn arbitraryI16(g: &mut Gen): i16;
export fn arbitraryI32(g: &mut Gen): i32;
export fn arbitraryI64(g: &mut Gen): i64;
export fn arbitraryI128(g: &mut Gen): i128;
export fn arbitraryIsize(g: &mut Gen): isize;
export fn arbitraryNonZeroU8(g: &mut Gen): u8;
export fn arbitraryNonZeroU16(g: &mut Gen): u16;
export fn arbitraryNonZeroU32(g: &mut Gen): u32;
export fn arbitraryNonZeroU64(g: &mut Gen): u64;
export fn arbitraryNonZeroUsize(g: &mut Gen): usize;
export fn arbitraryF64(g: &mut Gen): f64;
export fn arbitraryF32(g: &mut Gen): f32;
export fn arbitraryChar(g: &mut Gen): u21;
export fn arbitraryAsciiChar(g: &mut Gen): u8;
export fn arbitraryString(alloc: std.mem.Allocator, g: &mut Gen): ![]u8;
export fn arbitraryAsciiString(alloc: std.mem.Allocator, g: &mut Gen): ![]u8;
export fn arbitraryCString(alloc: std.mem.Allocator, g: &mut Gen): ![]u8;
export fn arbitraryBytes(alloc: std.mem.Allocator, g: &mut Gen): ![]u8;
export fn arbitraryVecBool(alloc: std.mem.Allocator, g: &mut Gen): ![]bool;
export fn arbitraryVecI64(alloc: std.mem.Allocator, g: &mut Gen): ![]i64;
export fn arbitraryVecU64(alloc: std.mem.Allocator, g: &mut Gen): ![]u64;
export fn arbitraryVecI32(alloc: std.mem.Allocator, g: &mut Gen): ![]i32;
export fn arbitraryPath(alloc: std.mem.Allocator, g: &mut Gen): ![]u8;
export class Ipv4Addr {
    octets: [4]u8,
    fn init(a: u8, b: u8, c: u8, d: u8): Ipv4Addr;
    fn arbitrary(g: &mut Gen): Ipv4Addr;
    fn eql(other: Ipv4Addr): bool;
}

export class Ipv6Addr {
    segments: [8]u16,
    fn init(segs: [8]u16): Ipv6Addr;
    fn arbitrary(g: &mut Gen): Ipv6Addr;
    fn eql(other: Ipv6Addr): bool;
}

export enum IpAddrTag {
    v4,
    v6
}

export class IpAddr {
    tag: IpAddrTag,
    v4: Ipv4Addr,
    v6: Ipv6Addr,
    fn fromV4(addr: Ipv4Addr): IpAddr;
    fn fromV6(addr: Ipv6Addr): IpAddr;
    fn arbitrary(g: &mut Gen): IpAddr;
}

export class SocketAddrV4 {
    ip: Ipv4Addr,
    port: u16,
    fn init(ip: Ipv4Addr, port: u16): SocketAddrV4;
    fn arbitrary(g: &mut Gen): SocketAddrV4;
}

export class SocketAddrV6 {
    ip: Ipv6Addr,
    port: u16,
    flowinfo: u32,
    scope_id: u32,
    fn init(ip: Ipv6Addr, port: u16, flowinfo: u32, scope_id: u32): SocketAddrV6;
    fn arbitrary(g: &mut Gen): SocketAddrV6;
}

export class SocketAddr {
    ip: IpAddr,
    port: u16,
    fn arbitrary(g: &mut Gen): SocketAddr;
}

export class QcDuration {
    secs: u64,
    nanos: u32,
    fn init(secs: u64, nanos: u32): QcDuration;
    fn arbitrary(g: &mut Gen): QcDuration;
    fn isZero(): bool;
    fn asMillis(): u128;
}

export class QcSystemTime {
    unix_secs: i64,
    nanos: u32,
    fn unixEpoch(): QcSystemTime;
    fn arbitrary(g: &mut Gen): QcSystemTime;
}

export enum BoundKind {
    included,
    excluded,
    unbounded
}

export class BoundI64 {
    kind: BoundKind,
    value: i64,
    fn arbitrary(g: &mut Gen): BoundI64;
}

export class RangeI64 {
    start: i64,
    end: i64,
    fn arbitrary(g: &mut Gen): RangeI64;
    fn isEmpty(): bool;
    fn contains(x: i64): bool;
}

export class RangeInclusiveI64 {
    start: i64,
    end: i64,
    fn arbitrary(g: &mut Gen): RangeInclusiveI64;
    fn isEmpty(): bool;
    fn contains(x: i64): bool;
}

export class RangeFull {
}

export enum Status {
    pass,
    fail,
    discard
}

export class TestResult {
    status: Status,
    arguments: (&[]u8)?,
    err_msg: (&[]u8)?,
    owns_arguments: bool,
    owns_err: bool,
    fn passed(): TestResult;
    fn failed(): TestResult;
    fn fromError(msg: &[]u8): TestResult;
    fn discard(): TestResult;
    fn fromBool(b: bool): TestResult;
    fn isFailure(): bool;
    fn isPass(): bool;
    fn isDiscard(): bool;
    fn isError(): bool;
    fn failedMsg(alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class QuickCheckOutcome {
    passed: u64,
    discarded: u64,
    failure: TestResult?,
    fn isOk(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class QuickCheck {
    n_tests: u64,
    n_max_tests: u64,
    n_min_tests_passed: u64,
    gen: Gen,
    fn init(): QuickCheck;
    fn default(): QuickCheck;
    fn withRng(rng_val: Gen): QuickCheck;
    fn withTests(count: u64): QuickCheck;
    fn withMaxTests(count: u64): QuickCheck;
    fn withMinTestsPassed(count: u64): QuickCheck;
    fn quicktestI64(_: auto, alloc: std.mem.Allocator, prop: PropI64Fn): !QuickCheckOutcome;
    fn quicktestU64(_: auto, alloc: std.mem.Allocator, prop: PropU64Fn): !QuickCheckOutcome;
    fn quicktestBool(_: auto, alloc: std.mem.Allocator, prop: PropBoolFn): !QuickCheckOutcome;
    fn quicktestF64(_: auto, alloc: std.mem.Allocator, prop: PropF64Fn): !QuickCheckOutcome;
    fn quicktestPairI64(_: auto, alloc: std.mem.Allocator, prop: PropPairI64Fn): !QuickCheckOutcome;
    fn quicktestVecBool(_: auto, alloc: std.mem.Allocator, prop: PropVecBoolFn): !QuickCheckOutcome;
    fn quicktestVecI64(_: auto, alloc: std.mem.Allocator, prop: PropVecI64Fn): !QuickCheckOutcome;
    fn quicktestString(_: auto, alloc: std.mem.Allocator, prop: PropStringFn): !QuickCheckOutcome;
    fn checkOutcome(outcome: QuickCheckOutcome): !u64;
}

export fn quickcheckI64(alloc: std.mem.Allocator, prop: PropI64Fn): !u64;
export fn quickcheckVecI64(alloc: std.mem.Allocator, prop: PropVecI64Fn): !u64;
