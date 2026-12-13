// Type definitions for CP

export error ThingiesError { InvalidEmail, InvalidBase64, LockTimeout, AlreadySettled, CapacityExceeded }

export fn encode64(allocator: std.mem.Allocator, data: &[]u8): ![]u8;
export fn decode64(allocator: std.mem.Allocator, encoded: &[]u8): ![]u8;
export fn encodeUriComponent(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn dataUri(allocator: std.mem.Allocator, data: &[]u8, mime: &[]u8): ![]u8;
export fn hash(str: &[]u8): u32;
export class XorShift32 {
    state: i32,
    fn init(seed: i32): XorShift32;
    fn next(_: auto): i32;
    fn nextU32(_: auto): u32;
}

export fn makeXorShift32(seed: i32): XorShift32;
export fn randomStrWithRng(allocator: std.mem.Allocator, length: usize, alphabet: &[]u8, rng: &mut XorShift32): ![]u8;
export fn randomStr(allocator: std.mem.Allocator, length: usize, seed: i32): ![]u8;
export fn normalizeEmail(allocator: std.mem.Allocator, email: &[]u8): ![]u8;
export fn hasKeys(comptime T: type, items: &[]T): bool;
export fn OfResult(comptime T: type): type;
export fn LruCache(comptime V: type): type;
export fn LruTtlMap(comptime V: type): type;
export fn TtlCache(comptime V: type): type;
export fn TimedQueue(comptime T: type): type;
export fn TimedState(comptime S: type, comptime T: type): type;
export class Locks {
    allocator: std.mem.Allocator,
    prefix: &[]u8,
    store: std.StringHashMapUnmanaged(i64),
    fn init(allocator: std.mem.Allocator, prefix: &[]u8): Locks;
    fn deinit(_: auto);
    fn makeKey(id: &[]u8): ![]u8;
    fn acquire(_: auto, id: &[]u8, ms: i64, now: i64): !i64?;
    fn isLocked(id: &[]u8, now: i64): !bool;
    fn release(_: auto, id: &[]u8, token: i64): !bool;
}

export class ConcurrencyLimiter {
    limit: usize,
    in_flight: usize,
    fn init(limit: usize): ConcurrencyLimiter;
    fn mutex(): ConcurrencyLimiter;
    fn tryAcquire(_: auto): bool;
    fn release(_: auto);
    fn available(): usize;
}

export class ListenerEntry {
    id: u64,
    ctx: &mut anyopaque,
    cb: ListenerFn,
}

export class FanOut {
    allocator: std.mem.Allocator,
    next_id: u64,
    listeners: std.ArrayList(ListenerEntry),
    fn init(allocator: std.mem.Allocator): FanOut;
    fn deinit(_: auto);
    fn listen(_: auto, ctx: &mut anyopaque, cb: ListenerFn): !u64;
    fn unlisten(_: auto, id: u64): bool;
    fn emit();
    fn listenerCount(): usize;
}

export fn Value(comptime T: type): type;
export enum DeferState {
    Pending,
    Resolved,
    Rejected
}

export fn Defer(comptime T: type): type;
export fn OnceCell(comptime T: type): type;
