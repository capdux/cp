// Type definitions for CP

export class AbortEvent {
    event_type: &[]u8,
    target: &mut AbortSignal,
}

export class AbortListenerEntry {
    name: &[]u8,
    handler: AbortListener,
    ctx: usize,
}

export class AbortSignal {
    aborted: bool,
    reason: (&[]u8)?,
    onabort: AbortListener?,
    onabort_ctx: usize,
    timeout_ms: u64?,
    listeners: std.ArrayListUnmanaged(AbortListenerEntry),
    fn init(): AbortSignal;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toString(): &[]u8;
    fn toStringTag(): &[]u8;
    fn addEventListener(_: auto, alloc: std.mem.Allocator, name: &[]u8, handler: AbortListener, ctx: usize): !void;
    fn removeEventListener(_: auto, name: &[]u8, handler: AbortListener);
    fn dispatchEvent(_: auto, event_type: &[]u8);
    fn throwIfAborted(): !void;
    fn createAborted(reason: (&[]u8)?): AbortSignal;
    fn timeout(ms: u64): AbortSignal;
}

export class AbortController {
    signal: AbortSignal,
    fn init(): AbortController;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toString(): &[]u8;
    fn toStringTag(): &[]u8;
    fn abort(_: auto, reason: (&[]u8)?);
}

