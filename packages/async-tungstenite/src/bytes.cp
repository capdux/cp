// async-tungstenite/src/bytes.cp
// Zero-copy byte buffer slicing (`Bytes`, `Utf8Bytes`), Tokio-style `ReadBuf`,
// and `ByteReader` / `ByteWriter` AsyncRead/AsyncWrite adapters over `WebSocketStream`.

const std = @import("std");
import { Utf8 } from "cap:string";
import { IoError, WsError } from "./error.cp";
import { WsMessage } from "./protocol.cp";
import { PollSize, PollUnit, TaskContext } from "./compat.cp";
import { WebSocketStream, MessageSlot, sendHelper } from "./websocket.cp";

/// Owned byte buffer supporting O(1) front/back slicing (`splitTo`, `splitOff`, `advance`, `truncate`).
pub struct Bytes {
    buf: std.ArrayList(u8) = .empty,
    start: usize = 0,
    end: usize = 0,

    static fn empty(): Bytes { return Bytes{ buf: .empty, start: 0, end: 0 }; }

    static fn copyFromSlice(alloc: std.mem.Allocator, data: []const u8): Bytes! {
        let b = Bytes.empty();
        if (data.len > 0) {
            b.buf.appendSlice(alloc, data)?;
            b.end = data.len;
        }
        return b;
    }

    fn deinit(*_, alloc: std.mem.Allocator) { _.buf.deinit(alloc); _.start = 0; _.end = 0; }
    fn len(): usize { return if (_.end <= _.start) 0 else _.end - _.start; }
    fn isEmpty(): bool { return _.len() == 0; }
    fn asSlice(): []const u8 { return if (_.end <= _.start) "" else _.buf.items[_.start.._.end]; }

    fn advance(*_, cnt: usize) {
        const avail = _.len();
        _.start += if (cnt > avail) avail else cnt;
    }

    fn truncate(*_, new_len: usize) {
        if (new_len < _.len()) _.end = _.start + new_len;
    }

    fn clear(*_) { _.start = 0; _.end = 0; _.buf.clearRetainingCapacity(); }
    fn clone(alloc: std.mem.Allocator): Bytes! { return Bytes.copyFromSlice(alloc, _.asSlice()); }

    fn splitTo(*_, alloc: std.mem.Allocator, at: usize): Bytes! {
        const avail = _.len();
        const cut = if (at > avail) avail else at;
        const head = Bytes.copyFromSlice(alloc, _.buf.items[_.start .. _.start + cut])?;
        _.start += cut;
        return head;
    }

    fn splitOff(*_, alloc: std.mem.Allocator, at: usize): Bytes! {
        const avail = _.len();
        const cut = if (at > avail) avail else at;
        const tail = Bytes.copyFromSlice(alloc, _.buf.items[_.start + cut .. _.end])?;
        _.end = _.start + cut;
        return tail;
    }

    fn slice(alloc: std.mem.Allocator, start_idx: usize, end_idx: usize): Bytes! {
        const avail = _.len();
        const lo = if (start_idx > avail) avail else start_idx;
        const hi = if (end_idx > avail) avail else end_idx;
        if (hi <= lo) return Bytes.empty();
        return Bytes.copyFromSlice(alloc, _.buf.items[_.start + lo .. _.start + hi]);
    }
}

/// Validated UTF-8 byte buffer mirroring `tungstenite::Utf8Bytes`.
pub struct Utf8Bytes {
    inner: Bytes = Bytes{},

    static fn empty(): Utf8Bytes { return Utf8Bytes{ inner: Bytes.empty() }; }
    static fn fromSlice(alloc: std.mem.Allocator, s: []const u8): Utf8Bytes! {
        if (!Utf8.isValid(s)) return error.InvalidUtf8;
        return Utf8Bytes{ inner: Bytes.copyFromSlice(alloc, s)? };
    }
    static fn fromBytes(alloc: std.mem.Allocator, b: Bytes): Utf8Bytes! { return Utf8Bytes.fromSlice(alloc, b.asSlice()); }
    fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    fn asStr(): []const u8 { return _.inner.asSlice(); }
    fn asBytes(): []const u8 { return _.inner.asSlice(); }
    fn len(): usize { return _.inner.len(); }
    fn isEmpty(): bool { return _.inner.isEmpty(); }
}

/// Tokio-style read buffer (`tokio::io::ReadBuf`) tracking filled vs unfilled capacity.
pub struct ReadBuf {
    storage: []u8 = [],
    filled: usize = 0,

    static fn new(buf: []u8): ReadBuf { return ReadBuf{ storage: buf, filled: 0 }; }
    fn capacity(): usize { return _.storage.len; }
    fn remaining(): usize { return if (_.filled >= _.storage.len) 0 else _.storage.len - _.filled; }
    fn filledSlice(): []const u8 { return _.storage[0.._.filled]; }
    fn unfilledSlice(*_): []u8 { return _.storage[_.filled..]; }
    fn advance(*_, n: usize) { const r = _.remaining(); _.filled += if (n > r) r else n; }
    fn clear(*_) { _.filled = 0; }

    fn putSlice(*_, src: []const u8): usize {
        const rem = _.remaining();
        const n = if (src.len < rem) src.len else rem;
        if (n > 0) {
            @memcpy(_.storage[_.filled .. _.filled + n], src[0..n]);
            _.filled += n;
        }
        return n;
    }
}

pub enum ByteWriterState: u8 { Open = 0, Closing = 1, Closed = 2 }

/// Treats a `WebSocketStream` as an `AsyncWrite` byte sink: every write sends a binary message.
pub struct ByteWriter {
    allocator: std.mem.Allocator = undefined,
    stream: *WebSocketStream = undefined,
    state: ByteWriterState = .Open,
    pending_close: MessageSlot = MessageSlot{},

    static fn new(alloc: std.mem.Allocator, stream: *WebSocketStream): ByteWriter {
        return ByteWriter{ allocator: alloc, stream: stream, state: .Open, pending_close: MessageSlot{} };
    }

    fn deinit(*_) {
        if (*m := _.pending_close.msg) m.deinit(_.allocator);
        _.pending_close.msg = null;
    }

    fn pollWrite(*_, cx: *TaskContext, buf: []const u8): PollSize {
        const ready = _.stream.pollReady(cx);
        if (ready.isPending()) return PollSize.pending();
        if (e := ready.err_val) return PollSize.readyErr(convertWsError(e));
        let msg = WsMessage.binary(_.allocator, buf) catch return PollSize.readyErr(IoError.other("out of memory"));
        defer msg.deinit(_.allocator);
        if (e := _.stream.startSend(msg)) return PollSize.readyErr(convertWsError(e));
        return PollSize.readyOk(buf.len);
    }

    fn pollFlush(*_, cx: *TaskContext): PollUnit {
        const res = _.stream.pollFlush(cx);
        if (res.isPending()) return PollUnit.pending();
        if (e := res.err_val) return PollUnit.readyErr(convertWsError(e));
        return PollUnit.readyOk();
    }

    fn pollClose(*_, cx: *TaskContext): PollUnit {
        if (_.state == .Open) {
            _.state = .Closing;
            _.pending_close.msg = WsMessage.close(_.allocator, null) catch return PollUnit.readyErr(IoError.other("out of memory"));
        }
        const res = sendHelper(_.stream, *_.pending_close, cx);
        if (res.isPending()) return PollUnit.pending();
        if (e := res.err_val) return PollUnit.readyErr(convertWsError(e));
        _.state = .Closed;
        return PollUnit.readyOk();
    }

    fn pollShutdown(*_, cx: *TaskContext): PollUnit { return _.pollClose(cx); }
}

/// Treats a `WebSocketStream` as an `AsyncRead` byte source, buffering partial messages via `Bytes.splitTo`.
pub struct ByteReader {
    allocator: std.mem.Allocator = undefined,
    stream: *WebSocketStream = undefined,
    buffered: Bytes? = null,

    static fn new(alloc: std.mem.Allocator, stream: *WebSocketStream): ByteReader {
        return ByteReader{ allocator: alloc, stream: stream, buffered: null };
    }

    fn deinit(*_) {
        if (*b := _.buffered) b.deinit(_.allocator);
        _.buffered = null;
    }

    fn hasBuffered(): bool {
        if (b := _.buffered) return !b.isEmpty();
        return false;
    }

    fn pollRead(*_, cx: *TaskContext, out_buf: []u8): PollSize {
        if (out_buf.len == 0) return PollSize.readyOk(0);

        if (*b := _.buffered) {
            if (b.len() > out_buf.len) {
                let chunk = b.splitTo(_.allocator, out_buf.len) catch return PollSize.readyErr(IoError.other("out of memory"));
                defer chunk.deinit(_.allocator);
                const slice = chunk.asSlice();
                @memcpy(out_buf[0..slice.len], slice);
                return PollSize.readyOk(slice.len);
            }
            const slice = b.asSlice();
            const n = slice.len;
            if (n > 0) @memcpy(out_buf[0..n], slice);
            b.deinit(_.allocator);
            _.buffered = null;
            return PollSize.readyOk(n);
        }

        const polled = _.stream.pollNext(cx);
        if (polled.isPending()) return PollSize.pending();
        if (polled.isEnd()) return PollSize.readyOk(0);
        if (e := polled.err_val) return PollSize.readyErr(convertWsError(e));

        if (m_val := polled.message) {
            let msg = m_val;
            defer msg.deinit(_.allocator);
            const raw = msg.intoData(_.allocator) catch return PollSize.readyErr(IoError.other("out of memory"));
            defer { unsafe { _.allocator.free(raw); } }
            if (raw.len <= out_buf.len) {
                if (raw.len > 0) @memcpy(out_buf[0..raw.len], raw);
                return PollSize.readyOk(raw.len);
            }
            @memcpy(out_buf, raw[0..out_buf.len]);
            _.buffered = Bytes.copyFromSlice(_.allocator, raw[out_buf.len..]) catch return PollSize.readyErr(IoError.other("out of memory"));
            return PollSize.readyOk(out_buf.len);
        }
        return PollSize.readyOk(0);
    }

    fn pollReadBuf(*_, cx: *TaskContext, read_buf: *ReadBuf): PollUnit {
        const res = _.pollRead(cx, read_buf.unfilledSlice());
        if (res.isPending()) return PollUnit.pending();
        if (e := res.err_val) return PollUnit.readyErr(e);
        read_buf.advance(res.value);
        return PollUnit.readyOk();
    }
}

pub fn convertWsError(e: WsError): IoError { return e.toIoError(); }
