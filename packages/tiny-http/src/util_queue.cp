// packages/tiny-http/src/util_queue.cp — MessagesQueue, CustomStream, RefinedTcpStream, and TaskPool

const std = @import("std");
const builtin = @import("builtin");
import { TinyHttpError } from "./common.cp";
import { ByteBuffer } from "./util_readers.cp";

pub const DEFAULT_QUEUE_CAPACITY: usize = 256;

/// Thread-safe FIFO message queue supporting blocking/non-blocking pop and `unblock()`,
/// mirroring `tiny_http::util::MessagesQueue`.
pub fn MessagesQueue(comptime T: type): type {
    return struct {
        pub alloc: std.mem.Allocator;
        pub ring: []T;
        pub head: usize = 0;
        pub tail: usize = 0;
        pub count: usize = 0;
        pub closed: bool = false;
        pub lock_flag: std.atomic.Value(u32) = std.atomic.Value(u32).init(0);

        pub static fn init(alloc: std.mem.Allocator, capacity: usize): !@This() {
            const cap = if (capacity == 0) DEFAULT_QUEUE_CAPACITY else capacity;
            const buf = unsafe { alloc.alloc(T, cap) } catch return TinyHttpError.OutOfMemory;
            return @This() {
                alloc: alloc,
                ring: buf,
                head: 0,
                tail: 0,
                count: 0,
                closed: false,
            };
        }

        fn acquireLock(*_) {
            while (_.lock_flag.cmpxchgWeak(0, 1, .acquire, .monotonic) != null) {
                std.atomic.spinLoopHint();
            }
        }

        fn releaseLock(*_) {
            _.lock_flag.store(0, .release);
        }

        pub fn push(*_, item: T): !void {
            _.acquireLock();
            defer _.releaseLock();
            if (_.closed) return TinyHttpError.QueueClosed;
            if (_.count >= _.ring.len) return TinyHttpError.QueueFull;
            _.ring[_.tail] = item;
            _.tail = (_.tail + 1) % _.ring.len;
            _.count += 1;
        }

        pub fn tryPop(*_): T? {
            _.acquireLock();
            defer _.releaseLock();
            if (_.count == 0) return null;
            const item = _.ring[_.head];
            _.head = (_.head + 1) % _.ring.len;
            _.count -= 1;
            return item;
        }

        pub fn popTimeout(*_, timeout_ms: u64): T? {
            let elapsed: u64 = 0;
            while (true) {
                if (item := _.tryPop()) return item;
                if (_.isClosed() or elapsed >= timeout_ms) return null;
                const step: u64 = if (timeout_ms - elapsed < 5) (timeout_ms - elapsed) else 5;
                const ts: std.c.timespec = .{ .sec = 0, .nsec = @intCast(step * 1_000_000) };
                * = std.c.nanosleep(&ts, null);
                elapsed += step;
            }
        }

        pub fn unblock(*_) {
            _.acquireLock();
            defer _.releaseLock();
            _.closed = true;
        }

        pub fn isClosed(*_): bool {
            _.acquireLock();
            defer _.releaseLock();
            return _.closed;
        }

        pub fn len(*_): usize {
            _.acquireLock();
            defer _.releaseLock();
            return _.count;
        }

        pub fn deinit(*_) {
            if (_.ring.len > 0) {
                unsafe { _.alloc.free(_.ring); }
            }
            _.count = 0;
            _.closed = true;
        }
    };
}

/// In-memory duplex stream for testing and custom transports (mirrors `tiny_http::util::CustomStream`).
pub struct CustomStream {
    pub read_buf: ByteBuffer;
    pub read_pos: usize = 0;
    pub write_buf: ByteBuffer;
    pub closed: bool = false;

    pub static fn init(alloc: std.mem.Allocator): CustomStream {
        return CustomStream {
            read_buf: ByteBuffer.init(alloc),
            read_pos: 0,
            write_buf: ByteBuffer.init(alloc),
            closed: false,
        };
    }

    pub static fn fromIncoming(alloc: std.mem.Allocator, incoming: []const u8): !CustomStream {
        let cs = CustomStream.init(alloc);
        errdefer cs.deinit();
        try cs.read_buf.appendSlice(incoming);
        return cs;
    }

    pub fn read(*_, out: []u8): !usize {
        if (_.closed or _.read_pos >= _.read_buf.len or out.len == 0) return 0;
        const avail = _.read_buf.len - _.read_pos;
        const n = if (out.len < avail) out.len else avail;
        @memcpy(out[0..n], _.read_buf.asSlice()[_.read_pos..(_.read_pos + n)]);
        _.read_pos += n;
        return n;
    }

    pub fn writeAll(*_, data: []const u8): !void {
        if (_.closed) return TinyHttpError.SocketError;
        try _.write_buf.appendSlice(data);
    }

    pub fn writtenBytes(): []const u8 {
        return _.write_buf.asSlice();
    }

    pub fn close(*_) {
        _.closed = true;
    }

    pub fn deinit(*_) {
        _.read_buf.deinit();
        _.write_buf.deinit();
        _.closed = true;
    }
}

/// POSIX TCP stream wrapper supporting read/write/shutdown and non-blocking poll,
/// mirroring `tiny_http::util::RefinedTcpStream`.
pub struct RefinedTcpStream {
    pub fd: c_int = -1;
    pub read_closed: bool = false;
    pub write_closed: bool = false;

    pub static fn fromFd(fd: c_int): RefinedTcpStream {
        return RefinedTcpStream { fd: fd, read_closed: false, write_closed: false };
    }

    pub fn isOpen(): bool {
        return _.fd >= 0;
    }

    pub fn read(*_, out: []u8): !usize {
        if (_.fd < 0 or _.read_closed or out.len == 0) return 0;
        const rc = std.c.read(_.fd, out.ptr, out.len);
        if (rc < 0) return TinyHttpError.SocketError;
        return @intCast(rc);
    }

    pub fn write(*_, data: []const u8): !usize {
        if (_.fd < 0 or _.write_closed or data.len == 0) return 0;
        const rc = std.c.write(_.fd, data.ptr, data.len);
        if (rc < 0) return TinyHttpError.SocketError;
        return @intCast(rc);
    }

    pub fn writeAll(*_, data: []const u8): !void {
        let off: usize = 0;
        while (off < data.len) {
            const n = try _.write(data[off..]);
            if (n == 0) return TinyHttpError.SocketError;
            off += n;
        }
    }

    pub fn shutdownRead(*_) {
        if (_.fd >= 0 and !_.read_closed) {
            * = std.c.shutdown(_.fd, std.c.SHUT.RD);
            _.read_closed = true;
        }
    }

    pub fn shutdownWrite(*_) {
        if (_.fd >= 0 and !_.write_closed) {
            * = std.c.shutdown(_.fd, std.c.SHUT.WR);
            _.write_closed = true;
        }
    }

    pub fn close(*_) {
        if (_.fd >= 0) {
            * = std.c.close(_.fd);
            _.fd = -1;
            _.read_closed = true;
            _.write_closed = true;
        }
    }
}

/// Callback type for `TaskPool` work items.
pub type TaskFn = fn (usize) void;

pub struct TaskItem {
    pub func: TaskFn;
    pub ctx: usize;
}

/// Lightweight task pool mirroring `tiny_http::util::TaskPool`.
/// Executes queued tasks synchronously or via worker dispatch while tracking active/completed counts.
pub struct TaskPool {
    pub queue: MessagesQueue(TaskItem);
    pub completed: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);
    pub active: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);

    pub static fn init(alloc: std.mem.Allocator, capacity: usize): !TaskPool {
        const q = try MessagesQueue(TaskItem).init(alloc, capacity);
        return TaskPool { queue: q };
    }

    pub fn spawn(*_, func: TaskFn, ctx: usize): !void {
        try _.queue.push(TaskItem { func: func, ctx: ctx });
    }

    /// Execute one pending task from the pool queue, returning true if a task was executed.
    pub fn runOne(*_): bool {
        if (item := _.queue.tryPop()) {
            * = _.active.fetchAdd(1, .seq_cst);
            item.func(item.ctx);
            * = _.active.fetchSub(1, .seq_cst);
            * = _.completed.fetchAdd(1, .seq_cst);
            return true;
        }
        return false;
    }

    /// Drain and execute all currently queued tasks.
    pub fn drainAll(*_): usize {
        let ran: usize = 0;
        while (_.runOne()) {
            ran += 1;
        }
        return ran;
    }

    pub fn completedCount(): usize {
        return _.completed.load(.seq_cst);
    }

    pub fn pendingCount(*_): usize {
        return _.queue.len();
    }

    pub fn deinit(*_) {
        _.queue.unblock();
        _.queue.deinit();
    }
}
