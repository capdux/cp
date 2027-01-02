// packages/chromium-bidi/src/websocket_bidi_framing.cp
// WebDriver BiDi WebSocket endpoint URL routing (`/session`, `/session/<id>`),
// multi-client WebSocket connection registry, and keepalive ping/pong tracker.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { trim } from "cap:ascii";

/// Parsed WebDriver BiDi WebSocket path (`/session` or `/session/<sessionId>`).
pub struct BidiWsRoute {
    pub isSessionEndpoint: bool = false;
    pub sessionId: string = "";
}

/// Parse a WebDriver BiDi WebSocket request path.
pub fn parseBidiWsPath(rawPath: string): BidiWsRoute {
    let p = trim(rawPath);
    if (q := std.mem.indexOfScalar(u8, p, '?')) p = p[0..q];
    if (std.mem.eql(u8, p, "/session") || std.mem.eql(u8, p, "/session/")) {
        return BidiWsRoute{ isSessionEndpoint: true, sessionId: "" };
    }
    if (std.mem.startsWith(u8, p, "/session/")) {
        const sid = p["/session/".len..];
        if (sid.len > 0 && std.mem.indexOfScalar(u8, sid, '/') == null) {
            return BidiWsRoute{ isSessionEndpoint: true, sessionId: sid };
        }
    }
    return BidiWsRoute{};
}

/// Format a WebDriver BiDi `webSocketUrl` capability string (`ws://host:port/session/<id>`).
pub fn formatBidiWebSocketUrl(alloc: std.mem.Allocator, host: string, port: u16, sessionId: string): []u8! {
    return std.fmt.allocPrint(alloc, "ws://{s}:{d}/session/{s}", .{ host, port, sessionId });
}

/// Connected WebDriver BiDi WebSocket client entry.
pub struct BidiWsClient {
    pub clientId: u64 = 0;
    pub sessionId: string = "";
    pub connected: bool = true;
    pub lastPingMs: u64 = 0;
    pub lastPongMs: u64 = 0;
    pub messagesSent: u64 = 0;
    pub messagesRecv: u64 = 0;
}

/// Multi-client WebDriver BiDi WebSocket connection manager.
pub struct BidiWsClientHub {
    pub clients: ManagedVec<BidiWsClient>;
    pub nextClientId: u64;

    pub static fn init(): BidiWsClientHub {
        return BidiWsClientHub{
            clients: ManagedVec<BidiWsClient>.init(std.heap.page_allocator),
            nextClientId: 1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.clients.deinit();
    }

    pub fn connect(*_, alloc: std.mem.Allocator, sessionId: string, nowMs: u64): u64! {
        const cid = _.nextClientId;
        _.nextClientId += 1;
        if (_.clients.capacity() == 0) _.clients.alloc = alloc;
        try _.clients.push(BidiWsClient{
            clientId: cid,
            sessionId: sessionId,
            connected: true,
            lastPingMs: nowMs,
            lastPongMs: nowMs,
        });
        return cid;
    }

    pub fn disconnect(*_, clientId: u64): bool {
        let i: usize = 0;
        while (i < _.clients.items.len) {
            if (_.clients.items[i].clientId == clientId) {
                _.clients.items[i].connected = false;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn recordPong(*_, clientId: u64, nowMs: u64): bool {
        let i: usize = 0;
        while (i < _.clients.items.len) {
            if (_.clients.items[i].clientId == clientId && _.clients.items[i].connected) {
                _.clients.items[i].lastPongMs = nowMs;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn activeClientsForSession(sessionId: string): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.clients.items.len) {
            if (_.clients.items[i].connected && std.mem.eql(u8, _.clients.items[i].sessionId, sessionId)) {
                cnt += 1;
            }
            i += 1;
        }
        return cnt;
    }
}
