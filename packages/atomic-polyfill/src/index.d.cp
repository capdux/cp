// Type definitions for CP

export fn CompareExchangeResult(comptime T: type): type;
export fn fence(order: Ordering);
export fn compilerFence(order: Ordering);
export fn spinLoopHint();
export class AtomicBool {
    inner: std.atomic.Value(bool),
    fn init(v: bool): AtomicBool;
    fn load(order: Ordering): bool;
    fn store(_: auto, val: bool, order: Ordering);
    fn swap(_: auto, val: bool, order: Ordering): bool;
    fn compareExchange(_: auto, current: bool, new_val: bool, success: Ordering, failure: Ordering): CompareExchangeResult(bool);
    fn compareExchangeWeak(_: auto, current: bool, new_val: bool, success: Ordering, failure: Ordering): CompareExchangeResult(bool);
    fn fetchAnd(_: auto, val: bool, order: Ordering): bool;
    fn fetchNand(_: auto, val: bool, order: Ordering): bool;
    fn fetchOr(_: auto, val: bool, order: Ordering): bool;
    fn fetchXor(_: auto, val: bool, order: Ordering): bool;
    fn intoInner(): bool;
}

export fn AtomicInt(comptime T: type): type;
export fn AtomicPtr(comptime T: type): type;
export fn atomicBitSetU32(target: &mut AtomicU32, bit_index: u5, order: Ordering): bool;
export fn atomicBitClearU32(target: &mut AtomicU32, bit_index: u5, order: Ordering): bool;
export fn atomicBitToggleU32(target: &mut AtomicU32, bit_index: u5, order: Ordering): bool;
export fn atomicSaturatingAddU32(target: &mut AtomicU32, delta: u32): u32;
export fn atomicSaturatingSubU32(target: &mut AtomicU32, delta: u32): u32;
export fn atomicAcquireFlag(flag: &mut AtomicBool): bool;
export fn atomicReleaseFlag(flag: &mut AtomicBool);
