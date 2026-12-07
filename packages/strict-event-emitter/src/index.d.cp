// Type definitions for CP

export class ListenerEntry {
    cb: ListenerFn,
    ctx: usize,
    once: bool,
}

export class MemoryLeakError {
    name: &[]u8,
    event_type: &[]u8,
    count: usize,
    fn formatMessage(buf: []u8): &[]u8;
}

export class Emitter {
    alloc: std.mem.Allocator,
    events: std.StringHashMapUnmanaged(std.ArrayListUnmanaged(ListenerEntry)),
    max_listeners: usize,
    has_warned_about_potential_memory_leak: bool,
    last_leak_warning: MemoryLeakError?,
    fn init(alloc: std.mem.Allocator): Emitter;
    fn deinit(_: auto);
    fn staticListenerCount(emitter: &Emitter, event_name: &[]u8): usize;
    fn setMaxListeners(_: auto, max_listeners: usize): &mut Emitter;
    fn getMaxListeners(): usize;
    fn eventNames(alloc: std.mem.Allocator): []&[]u8 ! EmitterError;
    fn emitInternalEvent(_: auto, internal_name: &[]u8, event_name: &[]u8);
    fn ensureList(_: auto, event_name: &[]u8): &mut std.ArrayListUnmanaged(ListenerEntry) ! EmitterError;
    fn checkMemoryLeak(_: auto, event_name: &[]u8);
    fn emit(_: auto, event_name: &[]u8, payload: &[]u8): bool;
    fn addListener(_: auto, event_name: &[]u8, cb: ListenerFn, ctx: usize): &mut Emitter ! EmitterError;
    fn on(_: auto, event_name: &[]u8, cb: ListenerFn, ctx: usize): &mut Emitter ! EmitterError;
    fn once(_: auto, event_name: &[]u8, cb: ListenerFn, ctx: usize): &mut Emitter ! EmitterError;
    fn prependListener(_: auto, event_name: &[]u8, cb: ListenerFn, ctx: usize): &mut Emitter ! EmitterError;
    fn prependOnceListener(_: auto, event_name: &[]u8, cb: ListenerFn, ctx: usize): &mut Emitter ! EmitterError;
    fn removeListener(_: auto, event_name: &[]u8, cb: ListenerFn, ctx: usize): &mut Emitter;
    fn off(_: auto, event_name: &[]u8, cb: ListenerFn, ctx: usize): &mut Emitter;
    fn removeAllListeners(_: auto, event_name: (&[]u8)?): &mut Emitter;
    fn listeners(alloc: std.mem.Allocator, event_name: &[]u8): []ListenerEntry ! EmitterError;
    fn listenerCount(event_name: &[]u8): usize;
    fn rawListeners(alloc: std.mem.Allocator, event_name: &[]u8): []ListenerEntry ! EmitterError;
}

