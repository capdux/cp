import {
    MemoryMessageProvider,
    MemoryMessageProviderOptions,
    MemoryTaskProvider,
    MemoryTaskProviderOptions,
    Qified,
    QifiedEvents,
    QifiedHooks,
    QMessage,
    TopicHandler,
    EnqueueTask,
    QTask,
    TaskContext,
    TaskHandler
} from "qified";
const std = @import("std");

let gMsgCount: usize = 0;
let gTaskAckCount: usize = 0;
let gTaskFailCount: usize = 0;
let gHookCount: usize = 0;

fn onMsg(msg: *const QMessage, ctx: (*anyopaque)?) {
    * = ctx;
    if (std.mem.eql(u8, msg.data, "hello")) gMsgCount += 1;
}

fn onTaskOk(task: *const QTask, tctx: *TaskContext, ctx: (*anyopaque)?): bool {
    * = ctx;
    if (std.mem.eql(u8, task.data, "job-1")) {
        gTaskAckCount += 1;
        tctx.ack();
        return true;
    }
    return false;
}

fn onTaskFail(task: *const QTask, tctx: *TaskContext, ctx: (*anyopaque)?): bool {
    * = task;
    * = ctx;
    gTaskFailCount += 1;
    tctx.reject(true);
    return false;
}

fn onHookEvent(ev: []const u8, ctx: (*anyopaque)?) {
    * = ev;
    * = ctx;
    gHookCount += 1;
}

fn main(): !void {
    const allocator = std.heap.page_allocator;
    gMsgCount = 0;
    gTaskAckCount = 0;
    gTaskFailCount = 0;
    gHookCount = 0;

    let msgProv = MemoryMessageProvider.init(allocator, MemoryMessageProviderOptions { id: "mem-1" });
    defer msgProv.deinit();
    let taskProv = MemoryTaskProvider.init(allocator, MemoryTaskProviderOptions { id: "task-1", retries: 2 });
    defer taskProv.deinit();

    let q = Qified.init(allocator);
    defer q.deinit();
    try q.addMessageProvider(&msgProv);
    try q.addTaskProvider(&taskProv);
    try q.onHook(QifiedHooks.beforePublish, onHookEvent, null);
    try q.on(QifiedEvents.publish, onHookEvent, null);

    try q.subscribe("news", TopicHandler { id: "sub-1", handler: onMsg });
    q.publish("news", QMessage { id: "m1", data: "hello" });
    if (gMsgCount != 1) return error.ExpectedOneMessage;
    if (gHookCount != 2) return error.ExpectedTwoHooks;

    q.unsubscribeMessage("news", "sub-1");
    q.publish("news", QMessage { id: "m2", data: "hello" });
    if (gMsgCount != 1) return error.ExpectedUnsubscribed;

    try q.dequeue("jobs", TaskHandler { id: "w1", handler: onTaskOk });
    const ids = try q.enqueue("jobs", EnqueueTask { data: "job-1" });
    defer allocator.free(ids);
    if (ids.len != 1 || gTaskAckCount != 1) return error.ExpectedTaskProcessed;

    // Test retry -> dead-letter queue
    try q.dequeue("failq", TaskHandler { id: "w2", handler: onTaskFail });
    const fids = try q.enqueue("failq", EnqueueTask { data: "bad-job" });
    defer allocator.free(fids);
    if (gTaskFailCount != 2) return error.ExpectedTwoAttempts;
    const stats = taskProv.getQueueStats("failq");
    if (stats.deadLetter != 1) return error.ExpectedDeadLetter;

    q.disconnect();
    if (q.messageProviders.items.len != 0) return error.ExpectedDisconnected;
}
