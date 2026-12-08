// Type definitions for CP

export fn nowMs(): i64;
export class QMessage {
    id: &[]u8,
    data: &[]u8,
    timestamp: i64,
    providerId: (&[]u8)?,
}

export class TopicHandler {
    id: &[]u8,
    handler: &(&QMessage, (&mut anyopaque)?) => void,
    ctx: (&mut anyopaque)?,
}

export class MemoryMessageProviderOptions {
    id: (&[]u8)?,
}

export class MemoryMessageProvider {
    allocator: std.mem.Allocator,
    id: &[]u8,
    subscriptions: std.StringHashMap(std.ArrayList(TopicHandler)),
    fn init(allocator: std.mem.Allocator, opts: MemoryMessageProviderOptions): MemoryMessageProvider;
    fn deinit(_: auto);
    fn getId(): &[]u8;
    fn setId(_: auto, newId: &[]u8);
    fn publish(_: auto, topic: &[]u8, message: QMessage);
    fn subscribe(_: auto, topic: &[]u8, handler: TopicHandler): !void;
    fn unsubscribe(_: auto, topic: &[]u8, id: (&[]u8)?);
    fn disconnect(_: auto);
}

export class EnqueueTask {
    data: &[]u8,
    maxRetries: u32?,
    timeout: i64?,
}

export class QTask {
    id: []u8,
    data: &[]u8,
    timestamp: i64,
    maxRetries: u32?,
    timeout: i64?,
}

export class TaskMetadata {
    attempt: u32,
    maxRetries: u32,
}

export class TaskContext {
    acknowledged: bool,
    rejected: bool,
    requeueRequested: bool,
    deadlineAt: i64,
    metadata: TaskMetadata,
    fn ack(_: auto);
    fn reject(_: auto, requeue: bool);
    fn extend(_: auto, ttl: i64);
}

export class TaskHandler {
    id: &[]u8,
    handler: &(&QTask, &mut TaskContext, (&mut anyopaque)?) => bool,
    ctx: (&mut anyopaque)?,
}

export class QueuedTask {
    task: QTask,
    attempt: u32,
    deadlineAt: i64,
    processing: bool,
}

export class QueueStats {
    waiting: usize,
    processing: usize,
    deadLetter: usize,
}

export class MemoryTaskProviderOptions {
    id: (&[]u8)?,
    timeout: i64,
    retries: u32,
}

export class MemoryTaskProvider {
    allocator: std.mem.Allocator,
    id: &[]u8,
    timeout: i64,
    retries: u32,
    taskHandlers: std.StringHashMap(std.ArrayList(TaskHandler)),
    queues: std.StringHashMap(std.ArrayList(QueuedTask)),
    processing: std.StringHashMap(std.StringHashMap(bool)),
    deadLetterQueue: std.StringHashMap(std.ArrayList(QTask)),
    taskIdCounter: u64,
    active: bool,
    fn init(allocator: std.mem.Allocator, opts: MemoryTaskProviderOptions): MemoryTaskProvider;
    fn deinit(_: auto);
    fn generateTaskId(_: auto): ![]u8;
    fn enqueue(_: auto, queue: &[]u8, taskData: EnqueueTask): !&[]u8;
    fn dequeue(_: auto, queue: &[]u8, handler: TaskHandler): !void;
    fn processQueue(_: auto, queue: &[]u8): !void;
    fn processTask(_: auto, queue: &[]u8, idx: usize, handler: TaskHandler): !void;
    fn removeTask(_: auto, queue: &[]u8, taskId: &[]u8);
    fn moveToDeadLetter(_: auto, queue: &[]u8, task: QTask): !void;
    fn unsubscribe(_: auto, queue: &[]u8, id: (&[]u8)?);
    fn disconnect(_: auto);
    fn getDeadLetterTasks(queue: &[]u8): &[]QTask;
    fn getQueueStats(queue: &[]u8): QueueStats;
}

export class HookEntry {
    event: &[]u8,
    callback: &(&[]u8, (&mut anyopaque)?) => void,
    ctx: (&mut anyopaque)?,
}

export class Qified {
    allocator: std.mem.Allocator,
    messageProviders: std.ArrayList(*MemoryMessageProvider),
    taskProviders: std.ArrayList(*MemoryTaskProvider),
    hooks: std.ArrayList(HookEntry),
    listeners: std.ArrayList(HookEntry),
    fn init(allocator: std.mem.Allocator): Qified;
    fn deinit(_: auto);
    fn addMessageProvider(_: auto, provider: &mut MemoryMessageProvider): !void;
    fn addTaskProvider(_: auto, provider: &mut MemoryTaskProvider): !void;
    fn onHook(_: auto, event: &[]u8, cb: &(&[]u8, (&mut anyopaque)?) => void, ctx: (&mut anyopaque)?): !void;
    fn on(_: auto, event: &[]u8, cb: &(&[]u8, (&mut anyopaque)?) => void, ctx: (&mut anyopaque)?): !void;
    fn runHook(_: auto, event: &[]u8);
    fn emit(_: auto, event: &[]u8);
    fn subscribe(_: auto, topic: &[]u8, handler: TopicHandler): !void;
    fn publish(_: auto, topic: &[]u8, message: QMessage);
    fn unsubscribeMessage(_: auto, topic: &[]u8, id: (&[]u8)?);
    fn enqueue(_: auto, queue: &[]u8, task: EnqueueTask): ![]&[]u8;
    fn dequeue(_: auto, queue: &[]u8, handler: TaskHandler): !void;
    fn unsubscribeTask(_: auto, queue: &[]u8, id: (&[]u8)?);
    fn disconnect(_: auto);
}

