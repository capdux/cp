const std = @import("std");
import {
    Headers,
    StubRequest,
    headersGet,
    headersSet,
    snapshotRequest,
} from "./request";
import {
    Hooks,
    AdapterRuntime,
    AdapterOptions,
    AdapterInstance,
    UpgradeResponse,
    defineWebSocketAdapter,
} from "./adapter";
import { PeerReadyState } from "./peer";

// ============================================================================
// Runtime Adapters (Node, Bun, Deno, Cloudflare, uWS, Bunny, Vercel, SSE)
// ============================================================================

pub struct NodeAdapterOptions {
    hooks: Hooks = Hooks {},
    perMessageDeflate: bool = false,
    maxPayloadBytes: usize = 1048576,
    requireUpgradeHeader: bool = true,
}

pub fn nodeAdapter(opts: NodeAdapterOptions): AdapterInstance {
    return defineWebSocketAdapter(AdapterOptions {
        runtime: .Node,
        hooks: opts.hooks,
        requireUpgradeHeader: opts.requireUpgradeHeader,
        maxPayloadBytes: opts.maxPayloadBytes,
        perMessageDeflate: opts.perMessageDeflate,
    });
}

pub fn bunAdapter(hooks: Hooks, maxPayloadBytes: usize): AdapterInstance {
    return defineWebSocketAdapter(AdapterOptions {
        runtime: .Bun,
        hooks: hooks,
        requireUpgradeHeader: false,
        maxPayloadBytes: if (maxPayloadBytes == 0) 16777216 else maxPayloadBytes,
        perMessageDeflate: true,
    });
}

pub fn denoAdapter(hooks: Hooks): AdapterInstance {
    return defineWebSocketAdapter(AdapterOptions {
        runtime: .Deno,
        hooks: hooks,
        requireUpgradeHeader: true,
        maxPayloadBytes: 1048576,
    });
}

pub struct CloudflareAttachment {
    peerId: u64 = 0,
    url: string = "/",
    remoteAddress: string = "127.0.0.1",
    topicCount: usize = 0,
    hibernated: bool = false,
}

pub fn cloudflareAdapter(hooks: Hooks): AdapterInstance {
    return defineWebSocketAdapter(AdapterOptions {
        runtime: .Cloudflare,
        hooks: hooks,
        requireUpgradeHeader: true,
        maxPayloadBytes: 1048576,
    });
}

pub fn createCloudflareAttachment(peerId: u64, req: *const StubRequest): CloudflareAttachment {
    const snap = snapshotRequest(req);
    return CloudflareAttachment {
        peerId: peerId,
        url: snap.url,
        remoteAddress: snap.remoteAddress,
        hibernated: false,
    };
}

pub struct UWSAdapterConfig {
    hooks: Hooks = Hooks {},
    compression: bool = false,
    maxBackpressure: usize = 1048576,
    idleTimeoutSec: u32 = 120,
}

pub fn uwsAdapter(cfg: UWSAdapterConfig): AdapterInstance {
    return defineWebSocketAdapter(AdapterOptions {
        runtime: .UWS,
        hooks: cfg.hooks,
        requireUpgradeHeader: true,
        maxPayloadBytes: cfg.maxBackpressure,
        perMessageDeflate: cfg.compression,
    });
}

pub fn bunnyAdapter(hooks: Hooks): AdapterInstance {
    return defineWebSocketAdapter(AdapterOptions {
        runtime: .Bunny,
        hooks: hooks,
        requireUpgradeHeader: true,
    });
}

pub fn vercelAdapter(hooks: Hooks): AdapterInstance {
    return defineWebSocketAdapter(AdapterOptions {
        runtime: .Vercel,
        hooks: hooks,
        requireUpgradeHeader: false,
    });
}

pub fn sseAdapter(hooks: Hooks): AdapterInstance {
    return defineWebSocketAdapter(AdapterOptions {
        runtime: .SSE,
        hooks: hooks,
        requireUpgradeHeader: false,
    });
}

// ============================================================================
// Deno Unix Socket Target Parser (dist/websocket/deno.mjs)
// ============================================================================

pub struct UnixSocketTarget {
    isUnix: bool = false,
    socketPath: string = "",
    requestPath: string = "/",
}

pub fn parseUnixTarget(href: string): UnixSocketTarget {
    const prefix = "ws+unix://";
    if (!std.mem.startsWith(u8, href, prefix)) {
        return UnixSocketTarget { isUnix: false, requestPath: href };
    }
    const rest = href[prefix.len..];
    if (colon := std.mem.indexOfScalar(u8, rest, ':')) {
        return UnixSocketTarget {
            isUnix: true,
            socketPath: rest[0..colon],
            requestPath: if (colon + 1 < rest.len) rest[colon + 1 ..] else "/",
        };
    }
    return UnixSocketTarget { isUnix: true, socketPath: rest, requestPath: "/" };
}

// ============================================================================
// Server Factory Config (dist/server/*.mjs)
// ============================================================================

pub struct ServerConfig {
    runtime: AdapterRuntime = .Default,
    hostname: string = "127.0.0.1",
    port: u16 = 3000,
    reusePort: bool = false,
    tls: bool = false,
}

pub fn createServerConfig(runtime: AdapterRuntime, hostname: string, port: u16): ServerConfig {
    return ServerConfig {
        runtime: runtime,
        hostname: if (hostname.len == 0) "127.0.0.1" else hostname,
        port: if (port == 0) 3000 else port,
        reusePort: runtime == .Bun || runtime == .Deno || runtime == .UWS,
        tls: false,
    };
}

// ============================================================================
// WebSocketSSE Transport Emulation (dist/websocket/sse.mjs & adapters/sse.mjs)
// ============================================================================

pub const MAX_SSE_EVENTS: usize = 32;
pub const MAX_SSE_BUF: usize = 512;

pub struct SSEEvent {
    id: u64 = 0,
    eventType: string = "message",
    data: [MAX_SSE_BUF]u8 = [0; MAX_SSE_BUF],
    len: usize = 0,
}

pub struct WebSocketSSE {
    url: string = "",
    protocol: string = "",
    readyState: PeerReadyState = .Connecting,
    retryMs: u32 = 3000,
    lastEventId: u64 = 0,
    closeCode: u16 = 0,
    closeReason: string = "",
    events: [MAX_SSE_EVENTS]SSEEvent = [SSEEvent {}; MAX_SSE_EVENTS],
    eventCount: usize = 0,
    outboundCount: usize = 0,
}

pub fn createWebSocketSSE(url: string, protocol: string): WebSocketSSE {
    return WebSocketSSE {
        url: url,
        protocol: protocol,
        readyState: .Connecting,
    };
}

pub fn sseOpen(client: *WebSocketSSE) {
    if (client.readyState == .Connecting) {
        client.readyState = .Open;
    }
}

pub fn sseClose(client: *WebSocketSSE, code: u16, reason: string) {
    client.readyState = .Closed;
    client.closeCode = code;
    client.closeReason = reason;
}

pub fn sseFormatEvent(id: u64, eventType: string, payload: string, outBuf: *[MAX_SSE_BUF]u8): usize {
    let pos: usize = 0;
    if (eventType.len > 0 && !std.mem.eql(u8, eventType, "message")) {
        pos = sseAppend(outBuf, pos, "event: ");
        pos = sseAppend(outBuf, pos, eventType);
        pos = sseAppend(outBuf, pos, "\n");
    }
    if (id > 0) {
        let numBuf: [24]u8 = undefined;
        const idStr = std.fmt.bufPrint(&numBuf, "{d}", .{id}) catch "0";
        pos = sseAppend(outBuf, pos, "id: ");
        pos = sseAppend(outBuf, pos, idStr);
        pos = sseAppend(outBuf, pos, "\n");
    }
    pos = sseAppend(outBuf, pos, "data: ");
    pos = sseAppend(outBuf, pos, payload);
    pos = sseAppend(outBuf, pos, "\n\n");
    return pos;
}

fn sseAppend(buf: *[MAX_SSE_BUF]u8, start: usize, src: string): usize {
    let pos = start;
    let i: usize = 0;
    while (i < src.len && pos < MAX_SSE_BUF) : (i += 1) {
        buf[pos] = src[i];
        pos += 1;
    }
    return pos;
}

pub fn sseReceiveChunk(client: *WebSocketSSE, chunk: string): bool {
    if (client.readyState != .Open || client.eventCount >= MAX_SSE_EVENTS) return false;
    const prefix = "data: ";
    const idx = std.mem.indexOf(u8, chunk, prefix) orelse return false;
    const after = chunk[idx + prefix.len ..];
    const endIdx = std.mem.indexOfScalar(u8, after, '\n') orelse after.len;
    const dataSlice = after[0..endIdx];

    client.lastEventId += 1;
    let ev = SSEEvent { id: client.lastEventId, eventType: "message" };
    const n = if (dataSlice.len > MAX_SSE_BUF) MAX_SSE_BUF else dataSlice.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { ev.data[i] = dataSlice[i]; }
    ev.len = n;
    client.events[client.eventCount] = ev;
    client.eventCount += 1;
    return true;
}

pub fn sseSendPost(client: *WebSocketSSE, payload: string): bool {
    if (client.readyState != .Open || payload.len == 0) return false;
    client.outboundCount += 1;
    return true;
}

pub fn sseEventData(ev: *const SSEEvent): string {
    return ev.data[0..ev.len];
}

pub fn buildSSEResponseHeaders(): Headers {
    let h = Headers {};
    * = headersSet(&h, "Content-Type", "text/event-stream");
    * = headersSet(&h, "Cache-Control", "no-cache");
    * = headersSet(&h, "Connection", "keep-alive");
    return h;
}

pub fn defaultUpgradeResolver(req: *const StubRequest): UpgradeResponse {
    const proto = headersGet(&req.headers, "sec-websocket-protocol");
    let hdrs = Headers {};
    if (p := proto) {
        * = headersSet(&hdrs, "Sec-WebSocket-Protocol", p);
    }
    return UpgradeResponse {
        accepted: true,
        status: 101,
        headers: hdrs,
    };
}
