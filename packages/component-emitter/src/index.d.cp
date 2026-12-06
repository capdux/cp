// Type definitions for CP

export class ListenerEntry {
    callback: ListenerFn,
    ctx: (&mut anyopaque)?,
    is_once: bool,
}

export class EventBucket {
    event: []u8,
    callbacks: std.ArrayListUnmanaged(ListenerEntry),
}

export class Emitter {
    allocator: std.mem.Allocator,
    buckets: std.ArrayListUnmanaged(EventBucket),
    fn init(allocator: std.mem.Allocator): Emitter;
    fn mixin(allocator: std.mem.Allocator): Emitter;
    fn deinit(_: auto);
    fn findBucketIndex(event: &[]u8): usize?;
    fn clearAll(_: auto);
    fn removeBucketAt(_: auto, idx: usize);
    fn on(_: auto, event: &[]u8, callback: ListenerFn, ctx: (&mut anyopaque)?): !&mut Emitter;
    fn once(_: auto, event: &[]u8, callback: ListenerFn, ctx: (&mut anyopaque)?): !&mut Emitter;
    fn off(_: auto, event: &[]u8?, callback: ListenerFn?): &mut Emitter;
    fn emit(_: auto, event: &[]u8, payload: &[]u8): !&mut Emitter;
    fn listeners(event: &[]u8): &[]ListenerEntry;
    fn listenerCount(event: &[]u8?): usize;
    fn hasListeners(event: &[]u8?): bool;
    fn addEventListener(_: auto, event: &[]u8, callback: ListenerFn, ctx: (&mut anyopaque)?): !&mut Emitter;
    fn removeListener(_: auto, event: &[]u8?, callback: ListenerFn?): &mut Emitter;
    fn removeEventListener(_: auto, event: &[]u8?, callback: ListenerFn?): &mut Emitter;
    fn removeAllListeners(_: auto, event: &[]u8?): &mut Emitter;
}

