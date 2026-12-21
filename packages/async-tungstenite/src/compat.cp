// async-tungstenite/src/compat.cp
// AsyncRead/AsyncWrite <-> sync Read/Write compatibility layer:
// Poll, IoResult, ContextWaker, WakerProxy, TaskContext, AllowStd, cvt, and MemoryTransport.

const std = @import("std");
import { IoError, IoErrorKind, WsError } from "./error.cp";

pub enum PollStatus: u8 { Pending = 0, Ready = 1 }

pub struct PollSize {
    status: PollStatus = .Pending,
    value: usize = 0,
    err_val: IoError? = null,

    static fn pending(): PollSize { return PollSize{ status: .Pending }; }
    static fn readyOk(n: usize): PollSize { return PollSize{ status: .Ready, value: n, err_val: null }; }
    static fn readyErr(e: IoError): PollSize { return PollSize{ status: .Ready, value: 0, err_val: e }; }
    fn isPending(): bool { return _.status == .Pending; }
    fn isReady(): bool { return _.status == .Ready; }
    fn isOk(): bool { return _.status == .Ready && _.err_val == null; }
}

pub struct PollUnit {
    status: PollStatus = .Pending,
    err_val: IoError? = null,

    static fn pending(): PollUnit { return PollUnit{ status: .Pending }; }
    static fn readyOk(): PollUnit { return PollUnit{ status: .Ready, err_val: null }; }
    static fn readyErr(e: IoError): PollUnit { return PollUnit{ status: .Ready, err_val: e }; }
    fn isPending(): bool { return _.status == .Pending; }
    fn isReady(): bool { return _.status == .Ready; }
    fn isOk(): bool { return _.status == .Ready && _.err_val == null; }
}

pub struct PollWsUnit {
    status: PollStatus = .Pending,
    err_val: WsError? = null,

    static fn pending(): PollWsUnit { return PollWsUnit{ status: .Pending }; }
    static fn readyOk(): PollWsUnit { return PollWsUnit{ status: .Ready, err_val: null }; }
    static fn readyErr(e: WsError): PollWsUnit { return PollWsUnit{ status: .Ready, err_val: e }; }
    fn isPending(): bool { return _.status == .Pending; }
    fn isReady(): bool { return _.status == .Ready; }
    fn isOk(): bool { return _.status == .Ready && _.err_val == null; }
}

pub struct IoResult {
    ok: bool = true,
    value: usize = 0,
    err_val: IoError = IoError{},

    static fn success(n: usize): IoResult { return IoResult{ ok: true, value: n }; }
    static fn failure(e: IoError): IoResult { return IoResult{ ok: false, value: 0, err_val: e }; }
    static fn wouldBlock(): IoResult { return IoResult.failure(IoError.wouldBlock()); }
    fn isWouldBlock(): bool { return !_.ok && _.err_val.isWouldBlock(); }
}

pub enum ContextWaker: u8 { Read = 0, Write = 1 }

/// Lightweight atomic waker slot mirroring `atomic_waker::AtomicWaker`.
pub struct AtomicWakerSlot {
    waker_id: u64 = 0,
    wake_count: u64 = 0,
    registered: bool = false,

    static fn init(): AtomicWakerSlot { return AtomicWakerSlot{}; }
    fn register(*_, id: u64) { _.waker_id = id; _.registered = true; }
    fn wake(*_) { if (_.registered) _.wake_count += 1; }
    fn take(*_): u64? {
        if (!_.registered) return null;
        _.registered = false;
        return _.waker_id;
    }
    fn isRegistered(): bool { return _.registered; }
}

/// Dual-slot waker proxy allowing separate Stream (read) and Sink (write) tasks
/// to register distinct wakers on the same underlying AsyncRead/AsyncWrite transport.
pub struct WakerProxy {
    read_waker: AtomicWakerSlot = AtomicWakerSlot{},
    write_waker: AtomicWakerSlot = AtomicWakerSlot{},

    static fn init(): WakerProxy { return WakerProxy{ read_waker: AtomicWakerSlot.init(), write_waker: AtomicWakerSlot.init() }; }
    fn wakeByRef(*_) { _.read_waker.wake(); _.write_waker.wake(); }
    fn totalWakes(): u64 { return _.read_waker.wake_count + _.write_waker.wake_count; }
}

pub struct TaskContext {
    waker_id: u64 = 1,
    wake_invocations: u64 = 0,

    static fn init(waker_id: u64): TaskContext { return TaskContext{ waker_id: waker_id, wake_invocations: 0 }; }
    static fn defaultContext(): TaskContext { return TaskContext{ waker_id: 1, wake_invocations: 0 }; }
    fn wake(*_) { _.wake_invocations += 1; }
}

/// In-memory non-blocking duplex transport with optional simulated `WouldBlock` and chunk limits.
pub struct MemoryTransport {
    allocator: std.mem.Allocator = undefined,
    rx: std.ArrayList(u8) = .empty,
    rx_pos: usize = 0,
    tx: std.ArrayList(u8) = .empty,
    closed_read: bool = false,
    closed_write: bool = false,
    pending_reads: usize = 0,
    pending_writes: usize = 0,
    max_read_chunk: usize = 0,
    max_write_chunk: usize = 0,
    flushed_count: usize = 0,

    static fn init(alloc: std.mem.Allocator): MemoryTransport {
        return MemoryTransport{ allocator: alloc, rx: .empty, rx_pos: 0, tx: .empty };
    }

    fn deinit(*_) {
        _.rx.deinit(_.allocator);
        _.tx.deinit(_.allocator);
    }

    fn pushIncoming(*_, data: []const u8): ! {
        if (data.len > 0) _.rx.appendSlice(_.allocator, data)?;
    }

    fn takeOutgoing(*_, alloc: std.mem.Allocator): ([]u8)! {
        const out = unsafe { alloc.dupe(u8, _.tx.items) }?;
        _.tx.clearRetainingCapacity();
        return out;
    }

    fn outgoingBytes(): []const u8 { return _.tx.items; }
    fn clearOutgoing(*_) { _.tx.clearRetainingCapacity(); }
    fn incomingAvailable(): usize { return if (_.rx_pos >= _.rx.items.len) 0 else _.rx.items.len - _.rx_pos; }
    fn setPendingReads(*_, count: usize) { _.pending_reads = count; }
    fn setPendingWrites(*_, count: usize) { _.pending_writes = count; }
    fn setChunkLimits(*_, max_read: usize, max_write: usize) { _.max_read_chunk = max_read; _.max_write_chunk = max_write; }
    fn closeRead(*_) { _.closed_read = true; }
    fn closeWrite(*_) { _.closed_write = true; }

    fn pollRead(*_, cx: *TaskContext, buf: []u8): PollSize {
        * = cx;
        if (_.pending_reads > 0) { _.pending_reads -= 1; return PollSize.pending(); }
        const avail = _.incomingAvailable();
        if (avail == 0) {
            if (_.closed_read) return PollSize.readyOk(0);
            return PollSize.pending();
        }
        let n = if (avail < buf.len) avail else buf.len;
        if (_.max_read_chunk > 0 && n > _.max_read_chunk) n = _.max_read_chunk;
        @memcpy(buf[0..n], _.rx.items[_.rx_pos .. _.rx_pos + n]);
        _.rx_pos += n;
        if (_.rx_pos == _.rx.items.len) {
            _.rx.clearRetainingCapacity();
            _.rx_pos = 0;
        }
        return PollSize.readyOk(n);
    }

    fn pollWrite(*_, cx: *TaskContext, buf: []const u8): PollSize {
        * = cx;
        if (_.closed_write) return PollSize.readyErr(IoError.fromKind(.BrokenPipe));
        if (_.pending_writes > 0) { _.pending_writes -= 1; return PollSize.pending(); }
        let n = buf.len;
        if (_.max_write_chunk > 0 && n > _.max_write_chunk) n = _.max_write_chunk;
        _.tx.appendSlice(_.allocator, buf[0..n]) catch return PollSize.readyErr(IoError.other("out of memory"));
        return PollSize.readyOk(n);
    }

    fn pollFlush(*_, cx: *TaskContext): PollUnit {
        * = cx;
        if (_.pending_writes > 0) { _.pending_writes -= 1; return PollUnit.pending(); }
        _.flushed_count += 1;
        return PollUnit.readyOk();
    }

    fn pollClose(*_, cx: *TaskContext): PollUnit {
        * = cx;
        _.closed_write = true;
        return PollUnit.readyOk();
    }

    static fn pipeOutgoingTo(src: *MemoryTransport, dst: *MemoryTransport): usize! {
        const n = src.tx.items.len;
        if (n > 0) {
            dst.pushIncoming(src.tx.items)?;
            src.tx.clearRetainingCapacity();
        }
        return n;
    }
}

/// Wraps an async transport to expose sync `read`/`write`/`flush` returning `WouldBlock` on `Pending`.
pub struct AllowStd {
    inner: MemoryTransport = undefined,
    read_waker_proxy: WakerProxy = WakerProxy{},
    write_waker_proxy: WakerProxy = WakerProxy{},

    static fn new(inner: MemoryTransport, waker_id: u64): AllowStd {
        let res = AllowStd{
            inner: inner,
            read_waker_proxy: WakerProxy.init(),
            write_waker_proxy: WakerProxy.init(),
        };
        res.write_waker_proxy.read_waker.register(waker_id);
        res.read_waker_proxy.read_waker.register(waker_id);
        return res;
    }

    fn deinit(*_) { _.inner.deinit(); }

    fn setWaker(*_, kind: ContextWaker, waker_id: u64) {
        switch (kind) {
            .Read => {
                _.write_waker_proxy.read_waker.register(waker_id);
                _.read_waker_proxy.read_waker.register(waker_id);
            },
            .Write => {
                _.write_waker_proxy.write_waker.register(waker_id);
                _.read_waker_proxy.write_waker.register(waker_id);
            },
        }
    }

    fn setHandshakeWaker(*_, waker_id: u64) { _.setWaker(.Read, waker_id); }
    fn getRef(*_): *const MemoryTransport! { return &_.inner; }
    fn getMut(*_): *MemoryTransport { return *_.inner; }
    fn intoInner(): MemoryTransport { return _.inner; }
    fn wakeReadProxy(*_) { _.read_waker_proxy.wakeByRef(); }
    fn wakeWriteProxy(*_) { _.write_waker_proxy.wakeByRef(); }

    fn read(*_, buf: []u8): IoResult {
        let cx = TaskContext.init(_.read_waker_proxy.read_waker.waker_id);
        const polled = _.inner.pollRead(*cx, buf);
        if (polled.isPending()) return IoResult.wouldBlock();
        if (e := polled.err_val) return IoResult.failure(e);
        return IoResult.success(polled.value);
    }

    fn write(*_, buf: []const u8): IoResult {
        let cx = TaskContext.init(_.write_waker_proxy.write_waker.waker_id);
        const polled = _.inner.pollWrite(*cx, buf);
        if (polled.isPending()) return IoResult.wouldBlock();
        if (e := polled.err_val) return IoResult.failure(e);
        return IoResult.success(polled.value);
    }

    fn flush(*_): IoResult {
        let cx = TaskContext.init(_.write_waker_proxy.write_waker.waker_id);
        const polled = _.inner.pollFlush(*cx);
        if (polled.isPending()) return IoResult.wouldBlock();
        if (e := polled.err_val) return IoResult.failure(e);
        return IoResult.success(0);
    }
}

/// Converts a `WsError?` into `PollWsUnit`, translating `WouldBlock` to `Pending`.
pub fn cvt(maybe_err: WsError?): PollWsUnit {
    if (e := maybe_err) {
        if (e.isWouldBlock()) return PollWsUnit.pending();
        return PollWsUnit.readyErr(e);
    }
    return PollWsUnit.readyOk();
}
