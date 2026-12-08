const std = @import("std");
import { Opcode } from "cap:ws";
import { StubRequest, Headers, headersGet } from "./request";
import { normalizeOutgoingCloseCode, truncateCloseReason } from "./error";

pub const MAX_PEER_TOPICS: usize = 32;
pub const MAX_PEER_OUTBOX: usize = 64;
pub const MAX_PEER_CTX: usize = 16;
pub const MAX_MSG_BYTES: usize = 512;

pub enum MessageKind: u8 {
    Text,
    Binary,
    Ping,
    Pong,
}

pub struct WSMessage {
    id: u64 = 0,
    peerId: u64 = 0,
    kind: MessageKind = .Text,
    data: [MAX_MSG_BYTES]u8 = [0; MAX_MSG_BYTES],
    len: usize = 0,
    timestampMs: i64 = 0,
}

pub fn createTextMessage(id: u64, peerId: u64, text: string, timestampMs: i64): WSMessage {
    let m = WSMessage { id: id, peerId: peerId, kind: .Text, timestampMs: timestampMs };
    const n = if (text.len > MAX_MSG_BYTES) MAX_MSG_BYTES else text.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { m.data[i] = text[i]; }
    m.len = n;
    return m;
}

pub fn createBinaryMessage(id: u64, peerId: u64, bytes: []const u8, timestampMs: i64): WSMessage {
    let m = WSMessage { id: id, peerId: peerId, kind: .Binary, timestampMs: timestampMs };
    const n = if (bytes.len > MAX_MSG_BYTES) MAX_MSG_BYTES else bytes.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { m.data[i] = bytes[i]; }
    m.len = n;
    return m;
}

pub fn messageText(msg: *const WSMessage): string {
    return msg.data[0..msg.len];
}

pub fn messageBytes(msg: *const WSMessage): []const u8 {
    return msg.data[0..msg.len];
}

pub fn messageOpcode(msg: *const WSMessage): Opcode {
    if (msg.kind == .Binary) return .binary;
    if (msg.kind == .Ping) return .ping;
    if (msg.kind == .Pong) return .pong;
    return .text;
}

pub enum PeerReadyState: u8 {
    Connecting = 0,
    Open = 1,
    Closing = 2,
    Closed = 3,
}

pub struct ContextEntry {
    key: string = "",
    value: string = "",
    active: bool = false,
}

pub struct OutboxFrame {
    kind: MessageKind = .Text,
    topic: string = "",
    compressed: bool = false,
    payload: [MAX_MSG_BYTES]u8 = [0; MAX_MSG_BYTES],
    len: usize = 0,
}

pub struct Peer {
    id: u64 = 0,
    namespace: string = "/",
    remoteAddress: string = "127.0.0.1",
    protocol: string = "",
    request: StubRequest = StubRequest {},
    readyState: PeerReadyState = .Connecting,
    closeCode: u16 = 0,
    closeReason: string = "",
    topics: [MAX_PEER_TOPICS]string = [""; MAX_PEER_TOPICS],
    topicCount: usize = 0,
    context: [MAX_PEER_CTX]ContextEntry = [ContextEntry {}; MAX_PEER_CTX],
    contextCount: usize = 0,
    outbox: [MAX_PEER_OUTBOX]OutboxFrame = [OutboxFrame {}; MAX_PEER_OUTBOX],
    outboxCount: usize = 0,
    totalSentBytes: usize = 0,
    totalReceivedBytes: usize = 0,
    active: bool = false,
}

pub fn createPeer(id: u64, req: StubRequest, namespace: string): Peer {
    const proto = headersGet(&req.headers, "sec-websocket-protocol") orelse "";
    return Peer {
        id: id,
        namespace: if (namespace.len == 0) "/" else namespace,
        remoteAddress: req.remoteAddress,
        protocol: proto,
        request: req,
        readyState: .Open,
        active: true,
    };
}

pub fn peerSend(peer: *Peer, data: string, compress: bool): usize {
    if (peer.readyState != .Open) return 0;
    if (peer.outboxCount >= MAX_PEER_OUTBOX) return 0;
    let frame = OutboxFrame { kind: .Text, compressed: compress };
    const n = if (data.len > MAX_MSG_BYTES) MAX_MSG_BYTES else data.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { frame.payload[i] = data[i]; }
    frame.len = n;
    peer.outbox[peer.outboxCount] = frame;
    peer.outboxCount += 1;
    peer.totalSentBytes += n;
    return n;
}

pub fn peerSendBinary(peer: *Peer, data: []const u8, compress: bool): usize {
    if (peer.readyState != .Open) return 0;
    if (peer.outboxCount >= MAX_PEER_OUTBOX) return 0;
    let frame = OutboxFrame { kind: .Binary, compressed: compress };
    const n = if (data.len > MAX_MSG_BYTES) MAX_MSG_BYTES else data.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { frame.payload[i] = data[i]; }
    frame.len = n;
    peer.outbox[peer.outboxCount] = frame;
    peer.outboxCount += 1;
    peer.totalSentBytes += n;
    return n;
}

pub fn peerPing(peer: *Peer, payload: string): bool {
    if (peer.readyState != .Open || peer.outboxCount >= MAX_PEER_OUTBOX) return false;
    let frame = OutboxFrame { kind: .Ping };
    const n = if (payload.len > MAX_MSG_BYTES) MAX_MSG_BYTES else payload.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { frame.payload[i] = payload[i]; }
    frame.len = n;
    peer.outbox[peer.outboxCount] = frame;
    peer.outboxCount += 1;
    return true;
}

pub fn peerSubscribe(peer: *Peer, topic: string): bool {
    if (topic.len == 0) return false;
    let i: usize = 0;
    while (i < peer.topicCount) : (i += 1) {
        if (std.mem.eql(u8, peer.topics[i], topic)) return true;
    }
    if (peer.topicCount >= MAX_PEER_TOPICS) return false;
    peer.topics[peer.topicCount] = topic;
    peer.topicCount += 1;
    return true;
}

pub fn peerUnsubscribe(peer: *Peer, topic: string): bool {
    let i: usize = 0;
    while (i < peer.topicCount) : (i += 1) {
        if (std.mem.eql(u8, peer.topics[i], topic)) {
            let j = i;
            while (j + 1 < peer.topicCount) : (j += 1) {
                peer.topics[j] = peer.topics[j + 1];
            }
            peer.topicCount -= 1;
            return true;
        }
    }
    return false;
}

pub fn peerIsSubscribed(peer: *const Peer, topic: string): bool {
    let i: usize = 0;
    while (i < peer.topicCount) : (i += 1) {
        if (std.mem.eql(u8, peer.topics[i], topic)) return true;
    }
    return false;
}

pub fn peerClose(peer: *Peer, code: u16?, reason: string) {
    if (peer.readyState == .Closed) return;
    peer.closeCode = normalizeOutgoingCloseCode(code);
    peer.closeReason = truncateCloseReason(reason);
    peer.readyState = .Closed;
    peer.active = false;
}

pub fn peerTerminate(peer: *Peer) {
    peer.closeCode = 1006;
    peer.closeReason = "terminated";
    peer.readyState = .Closed;
    peer.active = false;
}

pub fn peerContextSet(peer: *Peer, key: string, value: string): bool {
    let i: usize = 0;
    while (i < peer.contextCount) : (i += 1) {
        if (peer.context[i].active && std.mem.eql(u8, peer.context[i].key, key)) {
            peer.context[i].value = value;
            return true;
        }
    }
    if (peer.contextCount >= MAX_PEER_CTX) return false;
    peer.context[peer.contextCount] = ContextEntry { key: key, value: value, active: true };
    peer.contextCount += 1;
    return true;
}

pub fn peerContextGet(peer: *const Peer, key: string): string? {
    let i: usize = 0;
    while (i < peer.contextCount) : (i += 1) {
        if (peer.context[i].active && std.mem.eql(u8, peer.context[i].key, key)) {
            return peer.context[i].value;
        }
    }
    return null;
}

pub fn peerLastSent(peer: *const Peer): string? {
    if (peer.outboxCount == 0) return null;
    const f = &peer.outbox[peer.outboxCount - 1];
    return f.payload[0..f.len];
}

pub fn peerDrainOutbox(peer: *Peer): usize {
    const n = peer.outboxCount;
    peer.outboxCount = 0;
    return n;
}
