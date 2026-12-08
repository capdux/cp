// Type definitions for CP

export class Waker {
    ctx: usize,
    wake_fn: WakeFn,
    fn init(ctx: usize, wake_fn: WakeFn): Waker;
    fn noop(): Waker;
    fn wake();
    fn wakeByRef();
    fn willWake(other: Waker): bool;
    fn clone(): Waker;
}

export fn noopWake(_ctx: usize);
export class LocalWaker {
    waker: Waker?,
    fn init(): LocalWaker;
    fn default(): LocalWaker;
    fn register(_: auto, waker: Waker): bool;
    fn wake(_: auto);
    fn take(_: auto): Waker?;
    fn isRegistered(): bool;
    fn debugName(): &[]u8;
}

