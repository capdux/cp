// Type definitions for CP

export class Delayed {
    id: u64,
    task: &((&mut anyopaque)?) => void,
    ctx: (&mut anyopaque)?,
}

export class BlockQueue {
    alloc: std.mem.Allocator,
    s1: std.ArrayList(*[BLOCK_SIZE]Delayed),
    s2: std.ArrayList(*[BLOCK_SIZE]Delayed),
    push_block: &mut [BLOCK_SIZE]Delayed,
    shift_block: &mut [BLOCK_SIZE]Delayed,
    push_index: usize,
    shift_index: usize,
    count: usize,
    fn init(alloc: std.mem.Allocator): !BlockQueue;
    fn deinit(_: auto);
    fn push(_: auto, value: Delayed): !void;
    fn shift(_: auto): Delayed?;
    fn len(): usize;
}

export class Throat {
    limit: usize,
    available: usize,
    active: usize,
    completed: usize,
    next_id: u64,
    queue: BlockQueue,
    fn init(alloc: std.mem.Allocator, size: usize): !Throat;
    fn deinit(_: auto);
    fn tryAcquire(_: auto): bool;
    fn submit(_: auto, task: &((&mut anyopaque)?) => void, ctx: (&mut anyopaque)?): !bool;
    fn release(_: auto): bool;
    fn activeCount(): usize;
    fn pendingCount(): usize;
    fn availableSlots(): usize;
    fn completedCount(): usize;
    fn maxConcurrency(): usize;
}

export class BoundThroat {
    inner: Throat,
    task: &((&mut anyopaque)?) => void,
    fn init(alloc: std.mem.Allocator, size: usize, task: &((&mut anyopaque)?) => void): !BoundThroat;
    fn deinit(_: auto);
    fn call(_: auto, ctx: (&mut anyopaque)?): !bool;
    fn release(_: auto): bool;
}

export fn throat(alloc: std.mem.Allocator, size: usize): !Throat;
export fn throatBound(alloc: std.mem.Allocator, size: usize, task: &((&mut anyopaque)?) => void): !BoundThroat;
