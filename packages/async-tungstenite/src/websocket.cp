// async-tungstenite/src/websocket.cp
// Core async WebSocketStream, WebSocketStreamState, WebSocketSender, WebSocketReceiver,
// SendFuture, and RFC 6455 framing/reassembly/control-frame state machine (reusing cap:ws).

const std = @import("std");
import { Utf8 } from "cap:string";
import { WsError, ProtocolError, CapacityError, IoError } from "./error.cp";
import { Opcode, CloseCode, Mask, fillRandomBytes, FrameHeader, ClosePayload, Role, CloseFrame, WsMessage, WebSocketConfig } from "./protocol.cp";
import { PollStatus, PollWsUnit, ContextWaker, TaskContext, AllowStd, MemoryTransport, cvt } from "./compat.cp";

pub enum WebSocketStreamState: u8 {
    Open = 0,
    Closing = 1,
    Closed = 2,
    Faulted = 3,
    fn isActive(): bool { return _ == .Open || _ == .Closing; }
}

pub struct PollMessage {
    status: PollStatus = .Pending,
    has_item: bool = false,
    message: WsMessage? = null,
    err_val: WsError? = null,

    static fn pending(): PollMessage { return PollMessage{ status: .Pending }; }
    static fn readyEnd(): PollMessage { return PollMessage{ status: .Ready, has_item: false, message: null, err_val: null }; }
    static fn readyMessage(msg: WsMessage): PollMessage { return PollMessage{ status: .Ready, has_item: true, message: msg, err_val: null }; }
    static fn readyErr(e: WsError): PollMessage { return PollMessage{ status: .Ready, has_item: true, message: null, err_val: e }; }
    fn isPending(): bool { return _.status == .Pending; }
    fn isReady(): bool { return _.status == .Ready; }
    fn isEnd(): bool { return _.status == .Ready && !_.has_item; }
}

/// Low-level RFC 6455 WebSocket protocol driver over `AllowStd`, mirroring `tungstenite::WebSocket<AllowStd<S>>`.
pub struct WebSocketCore {
    allocator: std.mem.Allocator = undefined,
    stream: AllowStd = undefined,
    role: Role = .Client,
    config: WebSocketConfig = WebSocketConfig{},
    read_buf: std.ArrayList(u8) = .empty,
    read_pos: usize = 0,
    write_buf: std.ArrayList(u8) = .empty,
    write_pos: usize = 0,
    frag_buf: std.ArrayList(u8) = .empty,
    frag_opcode: Opcode = .Text,
    in_fragment: bool = false,
    sent_close: bool = false,
    received_close: bool = false,
    stream_state: WebSocketStreamState = .Open,

    static fn fromRawSocket(alloc: std.mem.Allocator, stream: AllowStd, role: Role, config: WebSocketConfig?): WebSocketCore {
        return WebSocketCore{
            allocator: alloc,
            stream: stream,
            role: role,
            config: config ?? WebSocketConfig.defaultConfig(),
        };
    }

    static fn fromPartiallyRead(alloc: std.mem.Allocator, stream: AllowStd, part: []const u8, role: Role, config: WebSocketConfig?): WebSocketCore! {
        let core = WebSocketCore.fromRawSocket(alloc, stream, role, config);
        if (part.len > 0) core.read_buf.appendSlice(alloc, part)?;
        return core;
    }

    fn deinit(*_) {
        _.read_buf.deinit(_.allocator);
        _.write_buf.deinit(_.allocator);
        _.frag_buf.deinit(_.allocator);
        _.stream.deinit();
    }

    fn unreadLen(): usize { return if (_.read_pos >= _.read_buf.items.len) 0 else _.read_buf.items.len - _.read_pos; }
    fn pendingWriteLen(): usize { return if (_.write_pos >= _.write_buf.items.len) 0 else _.write_buf.items.len - _.write_pos; }

    fn compactReadBuf(*_) {
        if (_.read_pos == 0) return;
        const rem = _.unreadLen();
        if (rem == 0) {
            _.read_buf.clearRetainingCapacity();
            _.read_pos = 0;
        } else if (_.read_pos >= 4096) {
            std.mem.copyForwards(u8, _.read_buf.items[0..rem], _.read_buf.items[_.read_pos..]);
            _.read_buf.items.len = rem;
            _.read_pos = 0;
        }
    }

    fn compactWriteBuf(*_) {
        if (_.write_pos == 0) return;
        const rem = _.pendingWriteLen();
        if (rem == 0) {
            _.write_buf.clearRetainingCapacity();
            _.write_pos = 0;
        } else if (_.write_pos >= 4096) {
            std.mem.copyForwards(u8, _.write_buf.items[0..rem], _.write_buf.items[_.write_pos..]);
            _.write_buf.items.len = rem;
            _.write_pos = 0;
        }
    }

    fn encodeFrameToWriteBuf(*_, opcode: Opcode, fin: bool, payload: []const u8): WsError? {
        if (_.pendingWriteLen() + payload.len + 14 > _.config.max_write_buffer_size) return WsError.writeBufferFull();
        let hdr = FrameHeader{ fin: fin, opcode: opcode, masked: _.role == .Client, payload_len: payload.len, mask_key: [0, 0, 0, 0] };
        if (hdr.masked) fillRandomBytes(hdr.mask_key[0..]);
        const hdr_size = hdr.encodedSize();
        const total = hdr_size + payload.len;
        const start = _.write_buf.items.len;
        _.write_buf.resize(_.allocator, start + total) catch return WsError.fromIo(IoError.other("out of memory"));
        const written_hdr = hdr.encode(_.write_buf.items[start .. start + hdr_size]) catch return WsError.fromProtocol(.ControlFrameTooBig);
        if (payload.len > 0) {
            @memcpy(_.write_buf.items[start + written_hdr .. start + total], payload);
            if (hdr.masked) Mask.apply(_.write_buf.items[start + written_hdr .. start + total], hdr.mask_key);
        }
        return null;
    }

    fn flush(*_): WsError? {
        while (_.pendingWriteLen() > 0) {
            const res = _.stream.write(_.write_buf.items[_.write_pos..]);
            if (!res.ok) return WsError.fromIo(res.err_val);
            if (res.value == 0) return WsError.fromIo(IoError.fromKind(.WriteZero));
            _.write_pos += res.value;
        }
        _.compactWriteBuf();
        const fl = _.stream.flush();
        if (!fl.ok) return WsError.fromIo(fl.err_val);
        if (_.sent_close && _.received_close) _.stream_state = .Closed;
        return null;
    }

    fn writeMessage(*_, msg: WsMessage): WsError? {
        if (_.stream_state == .Closed) return WsError.alreadyClosed();
        if (_.sent_close) return WsError.fromProtocol(.SendAfterClosing);
        if (msg.kind == .Close) {
            let tmp: [125]u8 = undefined;
            let payload_slice: []const u8 = "";
            if (cf := msg.close_frame) {
                const n = cf.encodePayload(tmp[0..]) catch return WsError.fromProtocol(.InvalidCloseSequence);
                payload_slice = tmp[0..n];
            }
            if (e := _.encodeFrameToWriteBuf(.Close, true, payload_slice)) return e;
            _.sent_close = true;
            _.stream_state = if (_.received_close) .Closed else .Closing;
        } else {
            if (e := _.encodeFrameToWriteBuf(msg.opcode(), msg.fin, msg.data.items)) return e;
        }
        return _.flush();
    }

    fn closeWith(*_, cf: CloseFrame?): WsError? {
        if (_.sent_close) return _.flush();
        let msg = WsMessage.close(_.allocator, cf) catch return WsError.fromIo(IoError.other("out of memory"));
        defer msg.deinit(_.allocator);
        return _.writeMessage(msg);
    }

    fn pullMoreBytes(*_): WsError? {
        let tmp: [4096]u8 = undefined;
        const res = _.stream.read(tmp[0..]);
        if (!res.ok) return WsError.fromIo(res.err_val);
        if (res.value == 0) {
            if (_.sent_close || _.received_close) {
                _.stream_state = .Closed;
                return WsError.connectionClosed();
            }
            return WsError.fromProtocol(.ResetWithoutClosingHandshake);
        }
        _.read_buf.appendSlice(_.allocator, tmp[0..res.value]) catch return WsError.fromIo(IoError.other("out of memory"));
        return null;
    }

    static fn decodeHeader(buf: []const u8): FrameHeader?! {
        if (buf.len < 2) return null;
        const b0 = buf[0];
        const b1 = buf[1];
        const opcode = Opcode.fromU4(@as(u4, @truncate(b0 & 0x0F))) ?? return error.InvalidOpcode;
        const masked = (b1 & 0x80) != 0;
        let len_code: u64 = b1 & 0x7F;
        let offset: usize = 2;

        if (len_code == 126) {
            if (buf.len < offset + 2) return null;
            len_code = std.mem.readInt(u16, buf[offset .. offset + 2][0..2], .big);
            offset += 2;
        } else if (len_code == 127) {
            if (buf.len < offset + 8) return null;
            len_code = std.mem.readInt(u64, buf[offset .. offset + 8][0..8], .big);
            offset += 8;
        }

        let mask_key: [4]u8 = [0, 0, 0, 0];
        if (masked) {
            if (buf.len < offset + 4) return null;
            @memcpy(mask_key[0..4], buf[offset .. offset + 4]);
            offset += 4;
        }

        return FrameHeader{
            fin: (b0 & 0x80) != 0, rsv1: (b0 & 0x40) != 0, rsv2: (b0 & 0x20) != 0, rsv3: (b0 & 0x10) != 0,
            opcode: opcode, masked: masked, payload_len: usize(len_code), mask_key: mask_key, header_len: offset,
        };
    }

    fn readMessage(*_): PollMessage {
        if (_.stream_state == .Closed) return PollMessage.readyErr(WsError.alreadyClosed());
        if (_.pendingWriteLen() > 0) {
            if (fl_err := _.flush()) {
                if (!fl_err.isWouldBlock()) return PollMessage.readyErr(fl_err);
            }
        }

        while (true) {
            const avail = _.read_buf.items[_.read_pos..];
            const maybe_hdr = WebSocketCore.decodeHeader(avail) catch {
                _.stream_state = .Faulted;
                return PollMessage.readyErr(WsError.fromProtocol(.InvalidOpcode));
            };

            if (hdr := maybe_hdr) {
                if (hdr.rsv1 || hdr.rsv2 || hdr.rsv3) { _.stream_state = .Faulted; return PollMessage.readyErr(WsError.fromProtocol(.NonZeroReservedBits)); }
                if (_.role == .Server && !hdr.masked && !_.config.accept_unmasked_frames) { _.stream_state = .Faulted; return PollMessage.readyErr(WsError.fromProtocol(.UnmaskedFrameFromClient)); }
                if (_.role == .Client && hdr.masked) { _.stream_state = .Faulted; return PollMessage.readyErr(WsError.fromProtocol(.MaskedFrameFromServer)); }
                if (hdr.opcode.isControl()) {
                    if (!hdr.fin) { _.stream_state = .Faulted; return PollMessage.readyErr(WsError.fromProtocol(.FragmentedControlFrame)); }
                    if (hdr.payload_len > 125) { _.stream_state = .Faulted; return PollMessage.readyErr(WsError.fromProtocol(.ControlFrameTooBig)); }
                }
                if (max_f := _.config.max_frame_size) {
                    if (hdr.payload_len > max_f) { _.stream_state = .Faulted; return PollMessage.readyErr(WsError.fromCapacity(.MessageTooLong)); }
                }

                const frame_total = hdr.header_len + hdr.payload_len;
                if (avail.len < frame_total) {
                    if (e := _.pullMoreBytes()) {
                        if (e.isWouldBlock()) return PollMessage.pending();
                        return PollMessage.readyErr(e);
                    }
                    continue;
                }

                let payload = unsafe { _.allocator.alloc(u8, hdr.payload_len) } catch return PollMessage.readyErr(WsError.fromIo(IoError.other("out of memory")));
                defer { unsafe { _.allocator.free(payload); } }
                if (hdr.payload_len > 0) {
                    @memcpy(payload, avail[hdr.header_len .. frame_total]);
                    if (hdr.masked) Mask.apply(payload, hdr.mask_key);
                }
                _.read_pos += frame_total;
                _.compactReadBuf();

                switch (hdr.opcode) {
                    .Ping => {
                        * = _.encodeFrameToWriteBuf(.Pong, true, payload);
                        * = _.flush();
                        const msg = WsMessage.ping(_.allocator, payload) catch return PollMessage.readyErr(WsError.fromIo(IoError.other("out of memory")));
                        return PollMessage.readyMessage(msg);
                    },
                    .Pong => {
                        const msg = WsMessage.pong(_.allocator, payload) catch return PollMessage.readyErr(WsError.fromIo(IoError.other("out of memory")));
                        return PollMessage.readyMessage(msg);
                    },
                    .Close => {
                        _.received_close = true;
                        let cf: CloseFrame? = null;
                        if (payload.len > 0) {
                            const parsed = ClosePayload.parse(payload) catch {
                                _.stream_state = .Faulted;
                                return PollMessage.readyErr(WsError.fromProtocol(.InvalidCloseSequence));
                            };
                            cf = CloseFrame.new(parsed.code, parsed.reason);
                        }
                        if (!_.sent_close) {
                            * = _.encodeFrameToWriteBuf(.Close, true, payload);
                            _.sent_close = true;
                            * = _.flush();
                        }
                        _.stream_state = .Closed;
                        const msg = WsMessage.close(_.allocator, cf) catch return PollMessage.readyErr(WsError.fromIo(IoError.other("out of memory")));
                        return PollMessage.readyMessage(msg);
                    },
                    .Text, .Binary => {
                        if (_.in_fragment) { _.stream_state = .Faulted; return PollMessage.readyErr(WsError.fromProtocol(.ExpectedFragment)); }
                        if (hdr.fin) {
                            if (hdr.opcode == .Text && !Utf8.isValid(payload)) { _.stream_state = .Faulted; return PollMessage.readyErr(WsError.utf8()); }
                            const msg = (if (hdr.opcode == .Text) WsMessage.text(_.allocator, payload) else WsMessage.binary(_.allocator, payload)) catch return PollMessage.readyErr(WsError.fromIo(IoError.other("out of memory")));
                            return PollMessage.readyMessage(msg);
                        }
                        _.in_fragment = true;
                        _.frag_opcode = hdr.opcode;
                        _.frag_buf.clearRetainingCapacity();
                        _.frag_buf.appendSlice(_.allocator, payload) catch return PollMessage.readyErr(WsError.fromIo(IoError.other("out of memory")));
                        continue;
                    },
                    .Continue => {
                        if (!_.in_fragment) { _.stream_state = .Faulted; return PollMessage.readyErr(WsError.fromProtocol(.UnexpectedContinueFrame)); }
                        if (max_m := _.config.max_message_size) {
                            if (_.frag_buf.items.len + payload.len > max_m) { _.stream_state = .Faulted; return PollMessage.readyErr(WsError.fromCapacity(.MessageTooLong)); }
                        }
                        _.frag_buf.appendSlice(_.allocator, payload) catch return PollMessage.readyErr(WsError.fromIo(IoError.other("out of memory")));
                        if (hdr.fin) {
                            _.in_fragment = false;
                            if (_.frag_opcode == .Text && !Utf8.isValid(_.frag_buf.items)) { _.stream_state = .Faulted; return PollMessage.readyErr(WsError.utf8()); }
                            const msg = (if (_.frag_opcode == .Text) WsMessage.text(_.allocator, _.frag_buf.items) else WsMessage.binary(_.allocator, _.frag_buf.items)) catch return PollMessage.readyErr(WsError.fromIo(IoError.other("out of memory")));
                            _.frag_buf.clearRetainingCapacity();
                            return PollMessage.readyMessage(msg);
                        }
                        continue;
                    },
                }
            } else {
                if (e := _.pullMoreBytes()) {
                    if (e.isWouldBlock()) return PollMessage.pending();
                    return PollMessage.readyErr(e);
                }
            }
        }
    }
}

/// Async WebSocket stream mirroring `async_tungstenite::WebSocketStream<S>`.
pub struct WebSocketStream {
    inner: WebSocketCore = undefined,
    closing: bool = false,
    ended: bool = false,
    ready: bool = true,

    static fn new(core: WebSocketCore): WebSocketStream { return WebSocketStream{ inner: core, closing: false, ended: false, ready: true }; }

    static fn fromRawSocket(alloc: std.mem.Allocator, transport: MemoryTransport, role: Role, config: WebSocketConfig?): WebSocketStream {
        return WebSocketStream.new(WebSocketCore.fromRawSocket(alloc, AllowStd.new(transport, 1), role, config));
    }

    static fn fromPartiallyRead(alloc: std.mem.Allocator, transport: MemoryTransport, part: []const u8, role: Role, config: WebSocketConfig?): WebSocketStream! {
        return WebSocketStream.new(WebSocketCore.fromPartiallyRead(alloc, AllowStd.new(transport, 1), part, role, config)?);
    }

    fn deinit(*_) { _.inner.deinit(); }
    fn getConfig(): WebSocketConfig { return _.inner.config; }
    fn getMut(*_): *MemoryTransport { return _.inner.stream.getMut(); }
    fn intoInner(): MemoryTransport { return _.inner.stream.intoInner(); }
    fn state(): WebSocketStreamState { return _.inner.stream_state; }
    fn isTerminated(): bool { return _.ended; }
    fn isReady(): bool { return _.ready; }

    fn pollNext(*_, cx: *TaskContext): PollMessage {
        if (_.ended) return PollMessage.readyEnd();
        _.inner.stream.setWaker(.Read, cx.waker_id);
        const polled = _.inner.readMessage();
        if (polled.isPending()) return PollMessage.pending();
        if (e := polled.err_val) {
            _.ended = true;
            if (e.isClosed()) return PollMessage.readyEnd();
            return PollMessage.readyErr(e);
        }
        return polled;
    }

    fn pollReady(*_, cx: *TaskContext): PollWsUnit {
        if (_.ready) return PollWsUnit.readyOk();
        _.inner.stream.setWaker(.Write, cx.waker_id);
        const res = cvt(_.inner.flush());
        if (res.isReady()) _.ready = true;
        return res;
    }

    fn startSend(*_, item: WsMessage): WsError? {
        if (e := _.inner.writeMessage(item)) {
            if (e.isWouldBlock()) { _.ready = false; return null; }
            _.ready = true;
            return e;
        }
        _.ready = true;
        return null;
    }

    fn pollFlush(*_, cx: *TaskContext): PollWsUnit {
        _.inner.stream.setWaker(.Write, cx.waker_id);
        const res = cvt(_.inner.flush());
        if (res.isReady()) {
            _.ready = true;
            if (e := res.err_val) {
                if (e.kind == .ConnectionClosed) return PollWsUnit.readyOk();
            }
        }
        return res;
    }

    fn pollClose(*_, cx: *TaskContext): PollWsUnit {
        _.ready = true;
        _.inner.stream.setWaker(.Write, cx.waker_id);
        const maybe_err = if (_.closing) _.inner.flush() else _.inner.closeWith(null);
        if (e := maybe_err) {
            if (e.kind == .ConnectionClosed) return PollWsUnit.readyOk();
            if (e.isWouldBlock()) { _.closing = true; return PollWsUnit.pending(); }
            return PollWsUnit.readyErr(e);
        }
        return PollWsUnit.readyOk();
    }

    fn send(*_, cx: TaskContext, msg: WsMessage): PollWsUnit {
        let local_cx = TaskContext.init(cx.waker_id);
        const ready_res = _.pollReady(*local_cx);
        if (ready_res.isPending()) return PollWsUnit.pending();
        if (e := ready_res.err_val) return PollWsUnit.readyErr(e);
        if (e := _.startSend(msg)) return PollWsUnit.readyErr(e);
        return _.pollFlush(*local_cx);
    }

    fn close(*_, cx: *TaskContext, cf: CloseFrame?): PollWsUnit {
        let msg = WsMessage.close(_.inner.allocator, cf) catch return PollWsUnit.readyErr(WsError.fromIo(IoError.other("out of memory")));
        defer msg.deinit(_.inner.allocator);
        const ready_res = _.pollReady(cx);
        if (ready_res.isPending()) return PollWsUnit.pending();
        if (e := ready_res.err_val) return PollWsUnit.readyErr(e);
        if (e := _.startSend(msg)) return PollWsUnit.readyErr(e);
        return _.pollFlush(cx);
    }
}

pub struct MessageSlot {
    msg: WsMessage? = null,
}

pub fn sendHelper(ws: *WebSocketStream, slot: *MessageSlot, cx: *TaskContext): PollWsUnit {
    if (m := slot.msg) {
        const ready_res = ws.pollReady(cx);
        if (ready_res.isPending()) return PollWsUnit.pending();
        if (e := ready_res.err_val) return PollWsUnit.readyErr(e);
        slot.msg = null;
        if (e := ws.startSend(m)) return PollWsUnit.readyErr(e);
    }
    return ws.pollFlush(cx);
}

pub struct SharedWebSocket {
    stream: WebSocketStream = undefined,
    pair_id: u64 = 1,
    ref_count: usize = 2,

    static fn create(alloc: std.mem.Allocator, stream: WebSocketStream, pair_id: u64): (*SharedWebSocket!)! {
        let ptr = unsafe { alloc.create(SharedWebSocket) }?;
        unsafe { ptr.* = SharedWebSocket{ stream: stream, pair_id: pair_id, ref_count: 2 }; }
        return ptr;
    }
}

pub struct SplitPair {
    sender: WebSocketSender = undefined,
    receiver: WebSocketReceiver = undefined,
}

pub struct WebSocketSender {
    shared: *SharedWebSocket! = undefined,
    pair_id: u64 = 0,

    fn isPairOf(other: WebSocketReceiver): bool { return _.pair_id != 0 && _.pair_id == other.pair_id; }
    fn pollReady(*_, cx: *TaskContext): PollWsUnit { unsafe { return _.shared.stream.pollReady(cx); } }
    fn startSend(*_, item: WsMessage): WsError? { unsafe { return _.shared.stream.startSend(item); } }
    fn pollFlush(*_, cx: *TaskContext): PollWsUnit { unsafe { return _.shared.stream.pollFlush(cx); } }
    fn pollClose(*_, cx: *TaskContext): PollWsUnit { unsafe { return _.shared.stream.pollClose(cx); } }
    fn send(*_, cx: TaskContext, msg: WsMessage): PollWsUnit { unsafe { return _.shared.stream.send(cx, msg); } }
    fn close(*_, cx: *TaskContext, cf: CloseFrame?): PollWsUnit { unsafe { return _.shared.stream.close(cx, cf); } }
}

pub struct WebSocketReceiver {
    shared: *SharedWebSocket! = undefined,
    pair_id: u64 = 0,

    fn isPairOf(other: WebSocketSender): bool { return _.pair_id != 0 && _.pair_id == other.pair_id; }
    fn pollNext(*_, cx: *TaskContext): PollMessage { unsafe { return _.shared.stream.pollNext(cx); } }
    fn isTerminated(): bool { unsafe { return _.shared.stream.isTerminated(); } }
}

let g_next_pair_id: u64 = 1;

pub fn splitStream(alloc: std.mem.Allocator, stream: WebSocketStream): SplitPair! {
    const pid = g_next_pair_id;
    g_next_pair_id += 1;
    const shared = SharedWebSocket.create(alloc, stream, pid)?;
    return SplitPair{
        sender: WebSocketSender{ shared: shared, pair_id: pid },
        receiver: WebSocketReceiver{ shared: shared, pair_id: pid },
    };
}

pub fn reuniteStream(alloc: std.mem.Allocator, sender: WebSocketSender, receiver: WebSocketReceiver): WebSocketStream? {
    if (!sender.isPairOf(receiver)) return null;
    unsafe {
        const ws = sender.shared.stream;
        unsafe { alloc.destroy(sender.shared); }
        return ws;
    }
}
