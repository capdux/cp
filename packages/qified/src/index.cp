// Source: npm/qified@0.13.3 (https://github.com/jaredwray/qified, MIT) | Upstream LOC: 661 -> CP LOC: 604 (91.4%)
const std = @import("std");

import { ManagedVec } from "cap:col";

fn nowMs(): i64 {
    let ts: std.c.timespec = undefined;
    * = std.c.clock_gettime(std.c.CLOCK.REALTIME, &ts);
    return @as(i64, @intCast(ts.sec)) * 1000 + @divTrunc(@as(i64, @intCast(ts.nsec)), 1_000_000);
}

pub struct QMessage {
    pub id: []const u8,
    pub data: []const u8,
    pub timestamp: i64 = 0,
    pub providerId: ([]const u8)? = null,
}

pub struct TopicHandler {
    pub id: []const u8,
    pub handler: *const fn (*const QMessage, (*anyopaque)?) void,
    pub ctx: (*anyopaque)? = null,
}

pub struct MemoryMessageProviderOptions {
    pub id: ([]const u8)? = null,
}

pub struct MemoryMessageProvider {
    pub allocator: std.mem.Allocator,
    pub id: []const u8,
    pub subscriptions: std.StringHashMap(std.ArrayList(TopicHandler)),

    pub static fn init(allocator: std.mem.Allocator, opts: MemoryMessageProviderOptions): MemoryMessageProvider {
        return MemoryMessageProvider {
            allocator: allocator,
            id: opts.id orelse "@qified/memory",
            subscriptions: std.StringHashMap(std.ArrayList(TopicHandler)).init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.disconnect();
        _.subscriptions.deinit();
    }

    pub fn getId(): []const u8 {
        return _.id;
    }

    pub fn setId(*_, newId: []const u8) {
        _.id = newId;
    }

    pub fn publish(*_, topic: []const u8, message: QMessage) {
        const msg = QMessage { id: message.id, data: message.data, timestamp: message.timestamp, providerId: _.id };
        if (subs := _.subscriptions.get(topic)) {
            for (sub of subs.items) {
                const fnPtr = sub.handler;
                fnPtr(&msg, sub.ctx);
            }
        }
    }

    pub fn subscribe(*_, topic: []const u8, handler: TopicHandler): !void {
        if (entry := _.subscriptions.getPtr(topic)) {
            try entry.append(_.allocator, handler);
        } else {
            let list = ManagedVec<TopicHandler>.init(_.allocator);
            try list.push(handler);
            const k = try unsafe { _.allocator.dupe(u8, topic) };
            try _.subscriptions.put(k, list);
        }
    }

    pub fn unsubscribe(*_, topic: []const u8, id: ([]const u8)?) {
        if (targetId := id) {
            if (entry := _.subscriptions.getPtr(topic)) {
                let i: usize = 0;
                while (i < entry.items.len) {
                    if (std.mem.eql(u8, entry.items[i].id, targetId)) {
                        * = entry.orderedRemove(i);
                    } else {
                        i += 1;
                    }
                }
            }
        } else {
            if (removed := _.subscriptions.fetchRemove(topic)) {
                let list = removed.value;
                list.deinit(_.allocator);
                unsafe { _.allocator.free(removed.key); }
            }
        }
    }

    pub fn disconnect(*_) {
        let it = _.subscriptions.iterator();
        while (e := it.next()) {
            e.value_ptr.deinit(_.allocator);
            unsafe { _.allocator.free(e.key_ptr.*); }
        }
        _.subscriptions.clearRetainingCapacity();
    }
}

pub struct EnqueueTask {
    pub data: []const u8,
    pub maxRetries: u32? = null,
    pub timeout: i64? = null,
}

pub struct QTask {
    pub id: []u8,
    pub data: []const u8,
    pub timestamp: i64,
    pub maxRetries: u32? = null,
    pub timeout: i64? = null,
}

pub struct TaskMetadata {
    pub attempt: u32,
    pub maxRetries: u32,
}

pub struct TaskContext {
    pub acknowledged: bool,
    pub rejected: bool,
    pub requeueRequested: bool,
    pub deadlineAt: i64,
    pub metadata: TaskMetadata,

    pub fn ack(*_) {
        if (_.acknowledged || _.rejected) return;
        _.acknowledged = true;
    }

    pub fn reject(*_, requeue: bool) {
        if (_.acknowledged || _.rejected) return;
        _.rejected = true;
        _.requeueRequested = requeue;
    }

    pub fn extend(*_, ttl: i64) {
        if (_.acknowledged || _.rejected) return;
        _.deadlineAt = nowMs() + ttl;
    }
}

pub struct TaskHandler {
    pub id: []const u8,
    pub handler: *const fn (*const QTask, *TaskContext, (*anyopaque)?) bool,
    pub ctx: (*anyopaque)? = null,
}

pub struct QueuedTask {
    pub task: QTask,
    pub attempt: u32,
    pub deadlineAt: i64,
    pub processing: bool,
}

pub struct QueueStats {
    pub waiting: usize,
    pub processing: usize,
    pub deadLetter: usize,
}

pub struct MemoryTaskProviderOptions {
    pub id: ([]const u8)? = null,
    pub timeout: i64 = 30000,
    pub retries: u32 = 3,
}

pub struct MemoryTaskProvider {
    pub allocator: std.mem.Allocator,
    pub id: []const u8,
    pub timeout: i64,
    pub retries: u32,
    pub taskHandlers: std.StringHashMap(std.ArrayList(TaskHandler)),
    pub queues: std.StringHashMap(std.ArrayList(QueuedTask)),
    pub processing: std.StringHashMap(std.StringHashMap(bool)),
    pub deadLetterQueue: std.StringHashMap(std.ArrayList(QTask)),
    pub taskIdCounter: u64,
    pub active: bool,

    pub static fn init(allocator: std.mem.Allocator, opts: MemoryTaskProviderOptions): MemoryTaskProvider {
        return MemoryTaskProvider {
            allocator: allocator,
            id: opts.id orelse "@qified/memory",
            timeout: opts.timeout,
            retries: opts.retries,
            taskHandlers: std.StringHashMap(std.ArrayList(TaskHandler)).init(allocator),
            queues: std.StringHashMap(std.ArrayList(QueuedTask)).init(allocator),
            processing: std.StringHashMap(std.StringHashMap(bool)).init(allocator),
            deadLetterQueue: std.StringHashMap(std.ArrayList(QTask)).init(allocator),
            taskIdCounter: 0,
            active: true,
        };
    }

    pub fn deinit(*_) {
        _.disconnect();
        _.taskHandlers.deinit();
        _.queues.deinit();
        _.processing.deinit();
        _.deadLetterQueue.deinit();
    }

    pub fn generateTaskId(*_): ![]u8 {
        _.taskIdCounter += 1;
        return try std.fmt.allocPrint(_.allocator, "task-{d}-{d}", .{ nowMs(), _.taskIdCounter });
    }

    pub fn enqueue(*_, queue: []const u8, taskData: EnqueueTask): ![]const u8 {
        if (!_.active) return error.TaskProviderDisconnected;
        const tid = try _.generateTaskId();
        const task = QTask {
            id: tid,
            data: taskData.data,
            timestamp: nowMs(),
            maxRetries: taskData.maxRetries,
            timeout: taskData.timeout,
        };
        const qt = QueuedTask {
            task: task,
            attempt: 0,
            deadlineAt: 0,
            processing: false,
        };
        if (qlist := _.queues.getPtr(queue)) {
            try qlist.append(_.allocator, qt);
        } else {
            let list = ManagedVec<QueuedTask>.init(_.allocator);
            try list.push(qt);
            const k = try unsafe { _.allocator.dupe(u8, queue) };
            try _.queues.put(k, list);
        }
        try _.processQueue(queue);
        return tid;
    }

    pub fn dequeue(*_, queue: []const u8, handler: TaskHandler): !void {
        if (!_.active) return error.TaskProviderDisconnected;
        if (hlist := _.taskHandlers.getPtr(queue)) {
            try hlist.append(_.allocator, handler);
        } else {
            let list = ManagedVec<TaskHandler>.init(_.allocator);
            try list.push(handler);
            const k = try unsafe { _.allocator.dupe(u8, queue) };
            try _.taskHandlers.put(k, list);
        }
        try _.processQueue(queue);
    }

    pub fn processQueue(*_, queue: []const u8): !void {
        if (!_.active) return;
        const handlers = _.taskHandlers.get(queue) orelse return;
        if (handlers.items.len == 0) return;

        if (!_.processing.contains(queue)) {
            const pk = try unsafe { _.allocator.dupe(u8, queue) };
            try _.processing.put(pk, std.StringHashMap(bool).init(_.allocator));
        }

        let safety: usize = 0;
        while (safety < 256) {
            safety += 1;
            const qlistPtr = _.queues.getPtr(queue) orelse return;
            if (qlistPtr.items.len == 0) return;
            const pset = _.processing.getPtr(queue) orelse return;

            let foundIdx: usize? = null;
            for (i of 0..qlistPtr.items.len) {
                const idx = @as(usize, @intCast(i));
                const qt = &qlistPtr.items[idx];
                if (!qt.processing && !pset.contains(qt.task.id)) {
                    foundIdx = idx;
                    break;
                }
            }
            const idx = foundIdx orelse return;
            qlistPtr.items[idx].processing = true;
            try pset.put(qlistPtr.items[idx].task.id, true);

            for (h of handlers.items) {
                try _.processTask(queue, idx, h);
                break;
            }
        }
    }

    fn processTask(*_, queue: []const u8, idx: usize, handler: TaskHandler): !void {
        const qlistPtr = _.queues.getPtr(queue) orelse return;
        if (idx >= qlistPtr.items.len) return;
        let qt = &qlistPtr.items[idx];
        const maxRetries = qt.task.maxRetries orelse _.retries;
        const timeout = qt.task.timeout orelse _.timeout;
        qt.attempt += 1;
        qt.deadlineAt = nowMs() + timeout;

        let ctx = TaskContext {
            acknowledged: false,
            rejected: false,
            requeueRequested: false,
            deadlineAt: qt.deadlineAt,
            metadata: TaskMetadata { attempt: qt.attempt, maxRetries: maxRetries },
        };

        const fnPtr = handler.handler;
        const ok = fnPtr(&qt.task, &ctx, handler.ctx);
        if (!ok && !ctx.acknowledged && !ctx.rejected) {
            ctx.reject(true);
        } else if (ok && !ctx.acknowledged && !ctx.rejected) {
            ctx.ack();
        }

        const taskCopy = qt.task;
        const attemptNow = qt.attempt;
        if (ctx.acknowledged) {
            _.removeTask(queue, taskCopy.id);
        } else if (ctx.rejected) {
            if (ctx.requeueRequested && attemptNow < maxRetries) {
                qt.processing = false;
                if (pset := _.processing.getPtr(queue)) {
                    * = pset.remove(taskCopy.id);
                }
            } else {
                try _.moveToDeadLetter(queue, taskCopy);
                _.removeTask(queue, taskCopy.id);
            }
        }
    }

    pub fn removeTask(*_, queue: []const u8, taskId: []const u8) {
        if (qlist := _.queues.getPtr(queue)) {
            let i: usize = 0;
            while (i < qlist.items.len) {
                if (std.mem.eql(u8, qlist.items[i].task.id, taskId)) {
                    * = qlist.orderedRemove(i);
                    break;
                }
                i += 1;
            }
        }
        if (pset := _.processing.getPtr(queue)) {
            * = pset.remove(taskId);
        }
    }

    pub fn moveToDeadLetter(*_, queue: []const u8, task: QTask): !void {
        const dlqKey = try std.fmt.allocPrint(_.allocator, "{s}:dead-letter", .{queue});
        if (dlist := _.deadLetterQueue.getPtr(dlqKey)) {
            unsafe { _.allocator.free(dlqKey); }
            try dlist.append(_.allocator, task);
        } else {
            let list = ManagedVec<QTask>.init(_.allocator);
            try list.push(task);
            try _.deadLetterQueue.put(dlqKey, list);
        }
    }

    pub fn unsubscribe(*_, queue: []const u8, id: ([]const u8)?) {
        if (targetId := id) {
            if (hlist := _.taskHandlers.getPtr(queue)) {
                let i: usize = 0;
                while (i < hlist.items.len) {
                    if (std.mem.eql(u8, hlist.items[i].id, targetId)) {
                        * = hlist.orderedRemove(i);
                    } else {
                        i += 1;
                    }
                }
            }
        } else {
            if (removed := _.taskHandlers.fetchRemove(queue)) {
                let list = removed.value;
                list.deinit(_.allocator);
                unsafe { _.allocator.free(removed.key); }
            }
        }
    }

    pub fn disconnect(*_) {
        _.active = false;
        let itH = _.taskHandlers.iterator();
        while (e := itH.next()) {
            e.value_ptr.deinit(_.allocator);
            unsafe { _.allocator.free(e.key_ptr.*); }
        }
        _.taskHandlers.clearRetainingCapacity();

        let itQ = _.queues.iterator();
        while (e := itQ.next()) {
            e.value_ptr.deinit(_.allocator);
            unsafe { _.allocator.free(e.key_ptr.*); }
        }
        _.queues.clearRetainingCapacity();

        let itP = _.processing.iterator();
        while (e := itP.next()) {
            e.value_ptr.deinit();
            unsafe { _.allocator.free(e.key_ptr.*); }
        }
        _.processing.clearRetainingCapacity();

        let itD = _.deadLetterQueue.iterator();
        while (e := itD.next()) {
            e.value_ptr.deinit(_.allocator);
            unsafe { _.allocator.free(e.key_ptr.*); }
        }
        _.deadLetterQueue.clearRetainingCapacity();
    }

    pub fn getDeadLetterTasks(queue: []const u8): []const QTask {
        let keyBuf: [256]u8 = undefined;
        const dlqKey = std.fmt.bufPrint(&keyBuf, "{s}:dead-letter", .{queue}) catch return &.{};
        if (dlist := _.deadLetterQueue.get(dlqKey)) {
            return dlist.items;
        }
        return &.{};
    }

    pub fn getQueueStats(queue: []const u8): QueueStats {
        let waiting: usize = 0;
        if (qlist := _.queues.get(queue)) {
            for (qt of qlist.items) {
                if (!qt.processing) waiting += 1;
            }
        }
        const procCount: usize = if (pset := _.processing.get(queue)) pset.count() else 0;
        const dlqCount: usize = _.getDeadLetterTasks(queue).len;
        return QueueStats {
            waiting: waiting,
            processing: procCount,
            deadLetter: dlqCount,
        };
    }
}

pub const QifiedEvents = struct {
    pub const err: []const u8 = "error";
    pub const info: []const u8 = "info";
    pub const warn: []const u8 = "warn";
    pub const publish: []const u8 = "publish";
    pub const subscribe: []const u8 = "subscribe";
    pub const unsubscribeMessage: []const u8 = "unsubscribeMessage";
    pub const enqueue: []const u8 = "enqueue";
    pub const dequeue: []const u8 = "dequeue";
    pub const unsubscribeTask: []const u8 = "unsubscribeTask";
    pub const disconnect: []const u8 = "disconnect";
};

pub const QifiedHooks = struct {
    pub const beforeSubscribe: []const u8 = "before:subscribe";
    pub const afterSubscribe: []const u8 = "after:subscribe";
    pub const beforePublish: []const u8 = "before:publish";
    pub const afterPublish: []const u8 = "after:publish";
    pub const beforeUnsubscribeMessage: []const u8 = "before:unsubscribeMessage";
    pub const afterUnsubscribeMessage: []const u8 = "after:unsubscribeMessage";
    pub const beforeEnqueue: []const u8 = "before:enqueue";
    pub const afterEnqueue: []const u8 = "after:enqueue";
    pub const beforeDequeue: []const u8 = "before:dequeue";
    pub const afterDequeue: []const u8 = "after:dequeue";
    pub const beforeUnsubscribeTask: []const u8 = "before:unsubscribeTask";
    pub const afterUnsubscribeTask: []const u8 = "after:unsubscribeTask";
    pub const beforeDisconnect: []const u8 = "before:disconnect";
    pub const afterDisconnect: []const u8 = "after:disconnect";
};

pub struct HookEntry {
    pub event: []const u8,
    pub callback: *const fn ([]const u8, (*anyopaque)?) void,
    pub ctx: (*anyopaque)? = null,
}

pub struct Qified {
    pub allocator: std.mem.Allocator,
    pub messageProviders: std.ArrayList(*MemoryMessageProvider),
    pub taskProviders: std.ArrayList(*MemoryTaskProvider),
    pub hooks: std.ArrayList(HookEntry),
    pub listeners: std.ArrayList(HookEntry),

    pub static fn init(allocator: std.mem.Allocator): Qified {
        return Qified {
            allocator: allocator,
            messageProviders: std.ArrayList(*MemoryMessageProvider).empty,
            taskProviders: std.ArrayList(*MemoryTaskProvider).empty,
            hooks: std.ArrayList(HookEntry).empty,
            listeners: std.ArrayList(HookEntry).empty,
        };
    }

    pub fn deinit(*_) {
        _.messageProviders.deinit(_.allocator);
        _.taskProviders.deinit(_.allocator);
        _.hooks.deinit(_.allocator);
        _.listeners.deinit(_.allocator);
    }

    pub fn addMessageProvider(*_, provider: *MemoryMessageProvider): !void {
        try _.messageProviders.append(_.allocator, provider);
    }

    pub fn addTaskProvider(*_, provider: *MemoryTaskProvider): !void {
        try _.taskProviders.append(_.allocator, provider);
    }

    pub fn onHook(*_, event: []const u8, cb: *const fn ([]const u8, (*anyopaque)?) void, ctx: (*anyopaque)?): !void {
        try _.hooks.append(_.allocator, HookEntry { event: event, callback: cb, ctx: ctx });
    }

    pub fn on(*_, event: []const u8, cb: *const fn ([]const u8, (*anyopaque)?) void, ctx: (*anyopaque)?): !void {
        try _.listeners.append(_.allocator, HookEntry { event: event, callback: cb, ctx: ctx });
    }

    fn runHook(*_, event: []const u8) {
        for (h of _.hooks.items) {
            if (std.mem.eql(u8, h.event, event)) {
                const fnPtr = h.callback;
                fnPtr(event, h.ctx);
            }
        }
    }

    fn emit(*_, event: []const u8) {
        for (l of _.listeners.items) {
            if (std.mem.eql(u8, l.event, event)) {
                const fnPtr = l.callback;
                fnPtr(event, l.ctx);
            }
        }
    }

    pub fn subscribe(*_, topic: []const u8, handler: TopicHandler): !void {
        _.runHook(QifiedHooks.beforeSubscribe);
        for (p of _.messageProviders.items) {
            try p.subscribe(topic, handler);
        }
        _.runHook(QifiedHooks.afterSubscribe);
        _.emit(QifiedEvents.subscribe);
    }

    pub fn publish(*_, topic: []const u8, message: QMessage) {
        _.runHook(QifiedHooks.beforePublish);
        for (p of _.messageProviders.items) {
            p.publish(topic, message);
        }
        _.runHook(QifiedHooks.afterPublish);
        _.emit(QifiedEvents.publish);
    }

    pub fn unsubscribeMessage(*_, topic: []const u8, id: ([]const u8)?) {
        _.runHook(QifiedHooks.beforeUnsubscribeMessage);
        for (p of _.messageProviders.items) {
            p.unsubscribe(topic, id);
        }
        _.runHook(QifiedHooks.afterUnsubscribeMessage);
        _.emit(QifiedEvents.unsubscribeMessage);
    }

    pub fn enqueue(*_, queue: []const u8, task: EnqueueTask): ![][]const u8 {
        _.runHook(QifiedHooks.beforeEnqueue);
        let ids = std.ArrayList([]const u8).empty;
        errdefer ids.deinit(_.allocator);
        for (p of _.taskProviders.items) {
            const id = try p.enqueue(queue, task);
            try ids.append(_.allocator, id);
        }
        _.runHook(QifiedHooks.afterEnqueue);
        _.emit(QifiedEvents.enqueue);
        return try ids.toOwnedSlice(_.allocator);
    }

    pub fn dequeue(*_, queue: []const u8, handler: TaskHandler): !void {
        _.runHook(QifiedHooks.beforeDequeue);
        for (p of _.taskProviders.items) {
            try p.dequeue(queue, handler);
        }
        _.runHook(QifiedHooks.afterDequeue);
        _.emit(QifiedEvents.dequeue);
    }

    pub fn unsubscribeTask(*_, queue: []const u8, id: ([]const u8)?) {
        _.runHook(QifiedHooks.beforeUnsubscribeTask);
        for (p of _.taskProviders.items) {
            p.unsubscribe(queue, id);
        }
        _.runHook(QifiedHooks.afterUnsubscribeTask);
        _.emit(QifiedEvents.unsubscribeTask);
    }

    pub fn disconnect(*_) {
        _.runHook(QifiedHooks.beforeDisconnect);
        for (p of _.messageProviders.items) {
            p.disconnect();
        }
        for (p of _.taskProviders.items) {
            p.disconnect();
        }
        _.messageProviders.clearRetainingCapacity();
        _.taskProviders.clearRetainingCapacity();
        _.runHook(QifiedHooks.afterDisconnect);
        _.emit(QifiedEvents.disconnect);
    }
}
