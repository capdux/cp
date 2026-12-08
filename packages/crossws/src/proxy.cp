const std = @import("std");
import {
    StubRequest,
    ProtocolList,
    headersGet,
    splitProtocolHeader,
    normalizeProtocols,
} from "./request";
import {
    Peer,
    WSMessage,
    MessageKind,
    peerSend,
    peerSendBinary,
    peerClose,
    messageText,
    messageBytes,
} from "./peer";
import { remapIncomingCloseCode, normalizeOutgoingCloseCode, truncateCloseReason } from "./error";

pub const MAX_PROXY_SESSIONS: usize = 32;
pub const MAX_BUFFERED_MSGS: usize = 32;
pub const MAX_PROXY_PAYLOAD: usize = 512;

pub enum UpstreamPhase: u8 {
    Connecting,
    Open,
    Closing,
    Closed,
}

pub struct BufferedProxyMessage {
    kind: MessageKind = .Text,
    data: [MAX_PROXY_PAYLOAD]u8 = [0; MAX_PROXY_PAYLOAD],
    len: usize = 0,
}

pub struct WebSocketProxyOptions {
    targetUrl: string = "",
    forwardProtocol: bool = true,
    connectTimeoutMs: u64 = 10000,
    idleTimeoutMs: u64 = 0,
    maxBufferedMessages: usize = 32,
}

pub struct ProxySession {
    peerId: u64 = 0,
    targetUrl: string = "",
    selectedProtocol: string = "",
    phase: UpstreamPhase = .Connecting,
    openedAtMs: u64 = 0,
    lastActivityMs: u64 = 0,
    closeCode: u16 = 0,
    closeReason: string = "",
    pendingToUpstream: [MAX_BUFFERED_MSGS]BufferedProxyMessage = [BufferedProxyMessage {}; MAX_BUFFERED_MSGS],
    pendingCount: usize = 0,
    forwardedUp: usize = 0,
    forwardedDown: usize = 0,
    active: bool = false,
}

pub struct WebSocketProxy {
    options: WebSocketProxyOptions = WebSocketProxyOptions {},
    sessions: [MAX_PROXY_SESSIONS]ProxySession = [ProxySession {}; MAX_PROXY_SESSIONS],
    activeCount: usize = 0,
    totalDialed: usize = 0,
    totalTimedOut: usize = 0,
    totalErrors: usize = 0,
}

pub fn createWebSocketProxy(options: WebSocketProxyOptions): WebSocketProxy {
    return WebSocketProxy { options: options };
}

pub fn proxyResolveTarget(proxy: *const WebSocketProxy, req: *const StubRequest): string {
    if (proxy.options.targetUrl.len > 0) return proxy.options.targetUrl;
    return req.url;
}

pub fn proxyResolveProtocols(req: *const StubRequest, forwardProtocol: bool): ProtocolList {
    if (!forwardProtocol) return ProtocolList {};
    const hdr = headersGet(&req.headers, "sec-websocket-protocol") orelse return ProtocolList {};
    return normalizeProtocols(splitProtocolHeader(hdr));
}

pub fn proxyDialUpstream(proxy: *WebSocketProxy, peer: *const Peer, nowMs: u64): !*ProxySession {
    let slot: usize = MAX_PROXY_SESSIONS;
    let i: usize = 0;
    while (i < MAX_PROXY_SESSIONS) : (i += 1) {
        if (!proxy.sessions[i].active) { slot = i; break; }
    }
    if (slot >= MAX_PROXY_SESSIONS) return error.TooManyProxySessions;

    const target = proxyResolveTarget(proxy, &peer.request);
    if (target.len == 0) return error.InvalidTargetUrl;

    const protos = proxyResolveProtocols(&peer.request, proxy.options.forwardProtocol);
    const chosen = if (protos.len > 0) protos.items[0] else "";

    proxy.sessions[slot] = ProxySession {
        peerId: peer.id,
        targetUrl: target,
        selectedProtocol: chosen,
        phase: .Connecting,
        openedAtMs: nowMs,
        lastActivityMs: nowMs,
        active: true,
    };
    proxy.activeCount += 1;
    proxy.totalDialed += 1;
    return &proxy.sessions[slot];
}

pub fn proxyFindSession(proxy: *WebSocketProxy, peerId: u64): (*ProxySession)? {
    let i: usize = 0;
    while (i < MAX_PROXY_SESSIONS) : (i += 1) {
        if (proxy.sessions[i].active && proxy.sessions[i].peerId == peerId) return &proxy.sessions[i];
    }
    return null;
}

pub fn proxyMarkUpstreamOpen(proxy: *WebSocketProxy, peerId: u64, nowMs: u64): usize {
    let sess = proxyFindSession(proxy, peerId) orelse return 0;
    if (sess.phase != .Connecting) return 0;
    sess.phase = .Open;
    sess.lastActivityMs = nowMs;
    // Flush buffered messages to upstream
    const flushed = sess.pendingCount;
    sess.forwardedUp += flushed;
    sess.pendingCount = 0;
    return flushed;
}

pub fn proxyForwardClientMessage(proxy: *WebSocketProxy, peerId: u64, msg: *const WSMessage, nowMs: u64): bool {
    let sess = proxyFindSession(proxy, peerId) orelse return false;
    sess.lastActivityMs = nowMs;
    if (sess.phase == .Connecting) {
        const cap = if (proxy.options.maxBufferedMessages < MAX_BUFFERED_MSGS) proxy.options.maxBufferedMessages else MAX_BUFFERED_MSGS;
        if (sess.pendingCount >= cap) {
            proxy.totalErrors += 1;
            return false;
        }
        let bm = BufferedProxyMessage { kind: msg.kind };
        const n = if (msg.len > MAX_PROXY_PAYLOAD) MAX_PROXY_PAYLOAD else msg.len;
        let i: usize = 0;
        while (i < n) : (i += 1) { bm.data[i] = msg.data[i]; }
        bm.len = n;
        sess.pendingToUpstream[sess.pendingCount] = bm;
        sess.pendingCount += 1;
        return true;
    }
    if (sess.phase != .Open) return false;
    sess.forwardedUp += 1;
    return true;
}

pub fn proxyForwardUpstreamMessage(proxy: *WebSocketProxy, peer: *Peer, msg: *const WSMessage, nowMs: u64): bool {
    let sess = proxyFindSession(proxy, peer.id) orelse return false;
    if (sess.phase != .Open) return false;
    sess.lastActivityMs = nowMs;
    const sent = if (msg.kind == .Binary)
        peerSendBinary(peer, messageBytes(msg), false)
    else
        peerSend(peer, messageText(msg), false);
    if (sent == 0 && msg.len > 0) return false;
    sess.forwardedDown += 1;
    return true;
}

pub fn proxyHandleClientClose(proxy: *WebSocketProxy, peerId: u64, code: u16, reason: string): bool {
    let sess = proxyFindSession(proxy, peerId) orelse return false;
    sess.closeCode = normalizeOutgoingCloseCode(remapIncomingCloseCode(code));
    sess.closeReason = truncateCloseReason(reason);
    sess.phase = .Closed;
    sess.active = false;
    if (proxy.activeCount > 0) proxy.activeCount -= 1;
    return true;
}

pub fn proxyHandleUpstreamClose(proxy: *WebSocketProxy, peer: *Peer, code: u16, reason: string): bool {
    let sess = proxyFindSession(proxy, peer.id) orelse return false;
    const safeCode = normalizeOutgoingCloseCode(remapIncomingCloseCode(code));
    const safeReason = truncateCloseReason(reason);
    sess.closeCode = safeCode;
    sess.closeReason = safeReason;
    sess.phase = .Closed;
    sess.active = false;
    if (proxy.activeCount > 0) proxy.activeCount -= 1;
    peerClose(peer, safeCode, safeReason);
    return true;
}

pub fn proxyTickTimers(proxy: *WebSocketProxy, nowMs: u64): usize {
    let expired: usize = 0;
    let i: usize = 0;
    while (i < MAX_PROXY_SESSIONS) : (i += 1) {
        if (!proxy.sessions[i].active) continue;
        let s = &proxy.sessions[i];
        if (s.phase == .Connecting && proxy.options.connectTimeoutMs > 0 && nowMs >= s.openedAtMs + proxy.options.connectTimeoutMs) {
            s.closeCode = 1011;
            s.closeReason = "upstream connect timeout";
            s.phase = .Closed;
            s.active = false;
            if (proxy.activeCount > 0) proxy.activeCount -= 1;
            proxy.totalTimedOut += 1;
            expired += 1;
        } else if (s.phase == .Open && proxy.options.idleTimeoutMs > 0 && nowMs >= s.lastActivityMs + proxy.options.idleTimeoutMs) {
            s.closeCode = 1000;
            s.closeReason = "idle timeout";
            s.phase = .Closed;
            s.active = false;
            if (proxy.activeCount > 0) proxy.activeCount -= 1;
            proxy.totalTimedOut += 1;
            expired += 1;
        }
    }
    return expired;
}
