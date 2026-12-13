// Type definitions for CP

export class FastRng {
    state: u64,
    fn withSeed(seed_val: u64): FastRng;
    fn new(): FastRng;
    fn nextU64(_: auto): u64;
    fn usizeRange(_: auto, start: usize, end_exclusive: usize): usize;
    fn usizeInclusive(_: auto, start: usize, end_inclusive: usize): usize;
}

export fn highEntropySeed(): u64;
export fn usizeRange(start: usize, end_exclusive: usize): usize;
export fn usizeInclusive(start: usize, end_inclusive: usize): usize;
export fn nextU64(): u64;
export class DurationMs {
    millis: u64,
    fn fromMillis(ms: u64): DurationMs;
    fn asMillis(): u64;
    fn asNanos(): u64;
    fn eql(other: DurationMs): bool;
}

export class Quadratic {
    multiplier: usize,
    max_multiplier: usize,
    exponent: usize,
    randomized: bool,
    fn default(): Quadratic;
    fn defaultWithRandom(): Quadratic;
    fn withMaxMillis(max_ms: usize, randomized: bool): Quadratic;
    fn next(_: auto): DurationMs;
    fn untilNoRemaining(_: auto, budget: DurationMs): UntilNoRemaining;
}

export class UntilNoRemaining {
    inner: &mut Quadratic,
    budget_ms: u64,
    elapsed_ms: u64,
    stop_next: bool,
    fn next(_: auto): DurationMs?;
}

export class Buffers {
    src: []u8,
    dest: []u8,
    fn init(): Buffers;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn swap(_: auto);
    fn setSrc(_: auto, data: &[]u8);
    fn writeDest(_: auto, data: &[]u8);
    fn useForeignSrc(_: auto, ro: &[]u8): WithForeignSource;
}

export class SrcAndDest {
    src: &[]u8,
    dest: &mut []u8,
}

export class WithForeignSource {
    ro_src: (&[]u8)?,
    src: &mut []u8,
    dest: &mut []u8,
    fn swap(_: auto);
    fn srcAndDest(_: auto): SrcAndDest;
}

export enum ParseIntegerErrorKind {
    None,
    Empty,
    InvalidDigit,
    Overflow,
    Underflow
}

export class ParseIntegerError {
    kind: ParseIntegerErrorKind,
    fn ok(): ParseIntegerError;
    fn isOk(): bool;
    fn desc(): string;
    fn eql(other: ParseIntegerError): bool;
}

export class ParseResult {
    value: I,
    err: ParseIntegerError,
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn toUnsignedWithRadix(comptime I: type, bytes: &[]u8, radix: u32): ParseResult<I>;
export fn toUnsigned(comptime I: type, bytes: &[]u8): ParseResult<I>;
export fn toSignedWithRadix(comptime I: type, bytes: &[]u8, radix: u32): ParseResult<I>;
export fn toSigned(comptime I: type, bytes: &[]u8): ParseResult<I>;
export fn toU8(bytes: &[]u8): ParseResult<u8>;
export fn toU64(bytes: &[]u8): ParseResult<u64>;
export fn toUsize(bytes: &[]u8): ParseResult<usize>;
export fn toI32(bytes: &[]u8): ParseResult<i32>;
export fn toI64(bytes: &[]u8): ParseResult<i64>;
export class BStrView {
    bytes: &[]u8,
    fn fromSlice(data: &[]u8): BStrView;
    fn fromString(s: string): BStrView;
    fn fromVec(v: &[]u8): BStrView;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asBytes(): &[]u8;
    fn eql(other: &[]u8): bool;
}

export fn asBStr(data: &[]u8): BStrView;
export fn asBStrOpt(data: (&[]u8)?): BStrView?;
export class CacheDebug {
    owner: string,
    hits: usize,
    puts: usize,
    misses: usize,
    fn new(owner: string): CacheDebug;
    fn put(_: auto);
    fn hit(_: auto);
    fn miss(_: auto);
    fn hitRatio(): f32;
    fn formatReport(alloc: std.mem.Allocator): string;
}

export class CacheDebugNoop {
    fn new(_owner: string): CacheDebugNoop;
    fn put(_: auto);
    fn hit(_: auto);
    fn miss(_: auto);
}

export enum Leb64ErrorKind {
    None,
    UnexpectedEof,
    Overflow
}

export class Leb64Result {
    value: u64,
    bytes_read: usize,
    err: Leb64ErrorKind,
    fn isOk(): bool;
}

export fn leb64FromSlice(input: &[]u8): Leb64Result;
export class AtomicFlag {
    raw: std.atomic.Value<bool>,
    fn init(initial: bool): AtomicFlag;
    fn load(): bool;
    fn store(_: auto, val: bool);
    fn trigger(_: auto);
    fn reset(_: auto);
}

export class InterruptSliceIter {
    items: &[]T,
    index: usize,
    should_interrupt: &AtomicFlag,
    fn new(items: &[]T, flag: &AtomicFlag): InterruptSliceIter<T>;
    fn next(_: auto): T?;
}

export class InterruptIoResult {
    count: usize,
    interrupted: bool,
    fn isOk(): bool;
}

export class InterruptReader {
    data: &[]u8,
    pos: usize,
    should_interrupt: &AtomicFlag,
    fn new(data: &[]u8, flag: &AtomicFlag): InterruptReader;
    fn read(_: auto, out: []u8): InterruptIoResult;
    fn fillBuf(): &[]u8;
    fn consume(_: auto, amt: usize);
}

export class InterruptWriter {
    out: &mut []u8,
    should_interrupt: &AtomicFlag,
    fn new(out: &mut []u8, flag: &AtomicFlag): InterruptWriter;
    fn write(_: auto, buf: &[]u8): InterruptIoResult;
    fn flush(_: auto): bool;
}

export class PipeChannel {
    alloc: std.mem.Allocator,
    buf: []u8,
    read_pos: usize,
    closed: bool,
    max_in_flight: usize,
    fn init(alloc: std.mem.Allocator, in_flight_writes: usize): PipeChannel;
    fn deinit(_: auto);
    fn close(_: auto);
    fn available(): usize;
}

export class PipeWriter {
    channel: &mut PipeChannel,
    fn write(_: auto, data: &[]u8): usize?;
    fn flush(_: auto): bool;
    fn close(_: auto);
}

export class PipeReader {
    channel: &mut PipeChannel,
    fn fillBuf(): &[]u8;
    fn consume(_: auto, amt: usize);
    fn read(_: auto, out: []u8): usize;
}

export class PipeEnds {
    writer: PipeWriter,
    reader: PipeReader,
}

export fn unidirectionalPipe(channel: &mut PipeChannel): PipeEnds;
export class Chunks {
    items: &[]T,
    size: usize,
    pos: usize,
    fn new(items: &[]T, chunk_size: usize): Chunks<T>;
    fn next(_: auto): (&[]T)?;
    fn reset(_: auto);
}

export class ByteSize {
    bytes: u64,
    fn new(n: u64): ByteSize;
    fn format(alloc: std.mem.Allocator): string;
}

export class ProgressUnit {
    label: string,
    decimals: usize,
    show_throughput: bool,
    show_percentage: bool,
    is_range: bool,
}

export fn bytesUnit(): ProgressUnit;
export fn countUnit(name: string): ProgressUnit;
export fn countUnitWithDecimals(name: string, decimals: usize): ProgressUnit;
export fn stepsUnit(): ProgressUnit;
export class ProgressCounter {
    name: string,
    step: usize,
    max: usize?,
    unit: ProgressUnit?,
    fn new(name: string): ProgressCounter;
    fn init(_: auto, max_val: usize?, unit_val: ProgressUnit?);
    fn incBy(_: auto, delta: usize);
    fn inc(_: auto);
    fn set(_: auto, value: usize);
}

export class ProgressReader {
    data: &[]u8,
    pos: usize,
    progress: &mut ProgressCounter,
    fn new(data: &[]u8, progress: &mut ProgressCounter): ProgressReader;
    fn read(_: auto, out: []u8): usize;
}

export class ProgressWriter {
    out: &mut []u8,
    progress: &mut ProgressCounter,
    fn new(out: &mut []u8, progress: &mut ProgressCounter): ProgressWriter;
    fn write(_: auto, buf: &[]u8): usize;
}

export class CowStr {
    text: string,
    owned: bool,
    alloc: std.mem.Allocator,
    fn borrowed(s: string): CowStr;
    fn fromOwned(alloc: std.mem.Allocator, s: string): CowStr;
    fn deinit(_: auto);
}

export fn precompose(alloc: std.mem.Allocator, s: string): CowStr;
export fn decompose(alloc: std.mem.Allocator, s: string): CowStr;
export fn precomposePath(alloc: std.mem.Allocator, path: string): CowStr;
export fn gitIsSpace(byte: u8): bool;
