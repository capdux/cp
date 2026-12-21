// packages/nodemailer/src/smtp_pool.cp
// SMTP connection pool & PoolResource with maxConnections, maxMessages,
// rateDelta/rateLimit sliding window, idle connection management, and queue
// dispatch migrated from nodemailer@10.6.4 (`smtp-pool/`).

import { SmtpConnection, SmtpConnectionOptions, SmtpSendResult } from "./smtp_connection.cp";

const std = @import("std");

import { ManagedVec } from "cap:col";

pub const SmtpPoolOptions = struct {
    maxConnections: usize = 5,
    maxMessages: usize = 100,
    rateDelta_ms: u64 = 1000,
    rateLimit: usize = 0,
    connection: SmtpConnectionOptions = .{},
};

pub struct PoolResource {
    id: u64,
    conn: SmtpConnection,
    available: bool = true,
    closed: bool = false,
    messages_sent: usize = 0,
    max_messages: usize = 100,
    created_ms: i64 = 0,
    last_used_ms: i64 = 0,

    pub static fn init(alloc: std.mem.Allocator, id: u64, opts: SmtpConnectionOptions, max_messages: usize, now_ms: i64): PoolResource {
        return .{
            id: id,
            conn: SmtpConnection.init(alloc, opts),
            available: true,
            closed: false,
            messages_sent: 0,
            max_messages: max_messages,
            created_ms: now_ms,
            last_used_ms: now_ms,
        };
    }

    pub fn deinit(*_) {
        _.conn.deinit();
    }

    pub fn isExhausted(): bool {
        return _.max_messages > 0 and _.messages_sent >= _.max_messages;
    }

    pub fn acquire(*_, now_ms: i64): bool {
        if (!_.available or _.closed or _.isExhausted()) return false;
        _.available = false;
        _.last_used_ms = now_ms;
        return true;
    }

    pub fn release(*_, now_ms: i64) {
        _.last_used_ms = now_ms;
        _.messages_sent += 1;
        if (_.isExhausted()) {
            _.closed = true;
            _.available = false;
        } else {
            _.available = true;
        }
    }

    pub fn close(*_): !void {
        if (_.closed) return;
        _.closed = true;
        _.available = false;
        try _.conn.quit();
    }
}

pub const QueuedMailEntry = struct {
    id: u64,
    sender: []u8,
    to: std.ArrayList([]u8),
    raw_message: []u8,
    enqueued_ms: i64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.sender); }
        for (r of _.to.items) unsafe { alloc.free(r); }
        _.to.deinit(alloc);
        unsafe { alloc.free(_.raw_message); }
    }
};

pub struct PoolRateLimiter {
    rate_delta_ms: u64 = 1000,
    rate_limit: usize = 0,
    window_start_ms: i64 = 0,
    window_count: usize = 0,

    pub static fn init(rate_delta_ms: u64, rate_limit: usize): PoolRateLimiter {
        return .{
            rate_delta_ms: if (rate_delta_ms == 0) 1000 else rate_delta_ms,
            rate_limit: rate_limit,
            window_start_ms: 0,
            window_count: 0,
        };
    }

    pub fn canSend(*_, now_ms: i64): bool {
        if (_.rate_limit == 0) return true;
        if (_.window_start_ms == 0 or now_ms - _.window_start_ms >= i64(_.rate_delta_ms)) {
            _.window_start_ms = now_ms;
            _.window_count = 0;
        }
        return _.window_count < _.rate_limit;
    }

    pub fn recordSend(*_, now_ms: i64) {
        if (_.rate_limit == 0) return;
        if (_.window_start_ms == 0 or now_ms - _.window_start_ms >= i64(_.rate_delta_ms)) {
            _.window_start_ms = now_ms;
            _.window_count = 0;
        }
        _.window_count += 1;
    }

    pub fn remainingInWindow(now_ms: i64): usize {
        if (_.rate_limit == 0) return 999999;
        if (_.window_start_ms == 0 or now_ms - _.window_start_ms >= i64(_.rate_delta_ms)) {
            return _.rate_limit;
        }
        if (_.window_count >= _.rate_limit) return 0;
        return _.rate_limit - _.window_count;
    }
}

pub struct SmtpPool {
    alloc: std.mem.Allocator,
    opts: SmtpPoolOptions,
    resources: std.ArrayList(*PoolResource),
    queue: std.ArrayList(QueuedMailEntry),
    limiter: PoolRateLimiter,
    next_conn_id: u64 = 1,
    next_mail_id: u64 = 1,
    total_sent: u64 = 0,
    closed: bool = false,

    pub static fn init(alloc: std.mem.Allocator, opts: SmtpPoolOptions): SmtpPool {
        return .{
            alloc: alloc,
            opts: opts,
            resources: .empty,
            queue: .empty,
            limiter: PoolRateLimiter.init(opts.rateDelta_ms, opts.rateLimit),
            next_conn_id: 1,
            next_mail_id: 1,
            total_sent: 0,
            closed: false,
        };
    }

    pub fn deinit(*_) {
        for (r of _.resources.items) {
            r.deinit();
            unsafe { _.alloc.destroy(r); }
        }
        _.resources.deinit(_.alloc);
        for (*q of _.queue.items) q.deinit(_.alloc);
        _.queue.deinit(_.alloc);
    }

    pub fn isIdle(): bool {
        if (_.queue.items.len > 0) return false;
        if (_.resources.items.len < _.opts.maxConnections) return true;
        for (r of _.resources.items) {
            if (r.available and !r.closed) return true;
        }
        return false;
    }

    pub fn enqueue(*_, sender: []const u8, to: []const []const u8, raw_message: []const u8, now_ms: i64): !u64 {
        if (_.closed) return error.PoolClosed;
        const id = _.next_mail_id;
        _.next_mail_id += 1;

        let to_list = ManagedVec<[]u8>.init(_.alloc);
        errdefer {
            for (r of to_list.items) unsafe { _.alloc.free(r); }
            to_list.deinit();
        }
        for (addr of to) {
            try to_list.push(try unsafe { _.alloc.dupe(u8, addr) });
        }

        const f = try unsafe { _.alloc.dupe(u8, sender) };
        errdefer { unsafe { _.alloc.free(f); } }
        const msg = try unsafe { _.alloc.dupe(u8, raw_message) };

        try _.queue.append(_.alloc, .{
            id: id,
            sender: f,
            to: to_list,
            raw_message: msg,
            enqueued_ms: now_ms,
        });
        return id;
    }

    pub fn acquireResource(*_, now_ms: i64): !(*PoolResource)? {
        // Prune closed resources first
        let i: usize = 0;
        while (i < _.resources.items.len) {
            if (_.resources.items[i].closed) {
                const ptr = _.resources.orderedRemove(i);
                ptr.deinit();
                unsafe { _.alloc.destroy(ptr); }
                continue;
            }
            i += 1;
        }

        for (r of _.resources.items) {
            if (r.acquire(now_ms)) return r;
        }

        if (_.resources.items.len < _.opts.maxConnections) {
            let ptr = try unsafe { _.alloc.create(PoolResource) };
            errdefer { unsafe { _.alloc.destroy(ptr); } }
            const cid = _.next_conn_id;
            _.next_conn_id += 1;
            ptr.* = PoolResource.init(_.alloc, cid, _.opts.connection, _.opts.maxMessages, now_ms);
            * = ptr.acquire(now_ms);
            try _.resources.append(_.alloc, ptr);
            return ptr;
        }
        return null;
    }

    pub fn processNext(*_, now_ms: i64): !bool {
        if (_.closed or _.queue.items.len == 0) return false;
        if (!_.limiter.canSend(now_ms)) return false;

        const res_opt = try _.acquireResource(now_ms);
        const res = res_opt orelse return false;

        let entry = _.queue.orderedRemove(0);
        defer entry.deinit(_.alloc);

        // Convert [][]u8 to [][]const u8 slice for SmtpConnection
        let rcpts = try unsafe { _.alloc.alloc([]const u8, entry.to.items.len) };
        defer { unsafe { _.alloc.free(rcpts); } }
        for (i of 0..entry.to.items.len) rcpts[i] = entry.to.items[i];

        let send_res = try res.conn.sendTransaction(entry.sender, rcpts, entry.raw_message, "250 2.0.0 OK queued as pool-1");
        defer send_res.deinit(_.alloc);

        _.limiter.recordSend(now_ms);
        _.total_sent += 1;
        res.release(now_ms);
        return true;
    }

    pub fn activeConnections(): usize {
        return _.resources.items.len;
    }

    pub fn pendingQueueSize(): usize {
        return _.queue.items.len;
    }

    pub fn close(*_): !void {
        _.closed = true;
        for (r of _.resources.items) {
            try r.close();
        }
        for (*q of _.queue.items) q.deinit(_.alloc);
        _.queue.clearRetainingCapacity();
    }
}
