const std = @import("std");
import {
    Headers,
    StubRequest,
    headersSet,
    mergeHeaders,
    requestPathname,
    isWebSocketUpgradeRequest,
} from "./request";
import {
    Peer,
    WSMessage,
    createPeer,
    createTextMessage,
    createBinaryMessage,
    peerSend,
    peerSendBinary,
    peerIsSubscribed,
    peerClose,
} from "./peer";
import { WSError, createWSError } from "./error";

pub const MAX_ADAPTER_PEERS: usize = 32;

pub enum AdapterRuntime: u8 {
    Default,
    Node,
    Bun,
    Deno,
    Cloudflare,
    UWS,
    Bunny,
    Vercel,
    SSE,
}

pub struct UpgradeResponse {
    accepted: bool = true,
    status: u16 = 101,
    namespace: string = "/",
    headers: Headers = Headers {},
    rejectReason: string = "",
}

pub struct Hooks {
    onUpgrade: (*const fn (req: *const StubRequest) UpgradeResponse)? = null,
    onOpen: (*const fn (peer: *Peer) void)? = null,
    onMessage: (*const fn (peer: *Peer, msg: *const WSMessage) void)? = null,
    onClose: (*const fn (peer: *Peer, code: u16, reason: string) void)? = null,
    onError: (*const fn (peer: *Peer, err: WSError) void)? = null,
}

pub fn defineHooks(hooks: Hooks): Hooks {
    return hooks;
}

pub struct AdapterOptions {
    runtime: AdapterRuntime = .Default,
    hooks: Hooks = Hooks {},
    defaultNamespace: string = "/",
    requireUpgradeHeader: bool = false,
    maxPayloadBytes: usize = 1048576,
    perMessageDeflate: bool = false,
}

pub struct AdapterInstance {
    options: AdapterOptions = AdapterOptions {},
    peers: [MAX_ADAPTER_PEERS]Peer = [Peer {}; MAX_ADAPTER_PEERS],
    peerCount: usize = 0,
    nextPeerId: u64 = 1,
    nextMsgId: u64 = 1,
    totalUpgrades: usize = 0,
    totalMessages: usize = 0,
    totalPublished: usize = 0,
    closed: bool = false,
}

pub fn defineWebSocketAdapter(options: AdapterOptions): AdapterInstance {
    return AdapterInstance { options: options };
}

pub struct HandleUpgradeResult {
    accepted: bool = false,
    status: u16 = 400,
    peerId: u64 = 0,
    headers: Headers = Headers {},
    rejectReason: string = "",
}

pub fn adapterHandleUpgrade(adapter: *AdapterInstance, req: StubRequest): HandleUpgradeResult {
    if (adapter.closed) {
        return HandleUpgradeResult { accepted: false, status: 503, rejectReason: "adapter closed" };
    }
    if (adapter.options.requireUpgradeHeader && !isWebSocketUpgradeRequest(&req)) {
        return HandleUpgradeResult { accepted: false, status: 426, rejectReason: "upgrade required" };
    }
    let upg = UpgradeResponse {
        accepted: true,
        status: 101,
        namespace: requestPathname(&req),
    };
    if (hook := adapter.options.hooks.onUpgrade) {
        upg = hook(&req);
    }
    if (!upg.accepted) {
        return HandleUpgradeResult {
            accepted: false,
            status: if (upg.status == 101) 403 else upg.status,
            headers: upg.headers,
            rejectReason: upg.rejectReason,
        };
    }

    // Find free peer slot
    let slot: usize = MAX_ADAPTER_PEERS;
    let i: usize = 0;
    while (i < MAX_ADAPTER_PEERS) : (i += 1) {
        if (!adapter.peers[i].active) { slot = i; break; }
    }
    if (slot >= MAX_ADAPTER_PEERS) {
        return HandleUpgradeResult { accepted: false, status: 503, rejectReason: "max peers reached" };
    }

    const pid = adapter.nextPeerId;
    adapter.nextPeerId += 1;
    const ns = if (upg.namespace.len == 0) adapter.options.defaultNamespace else upg.namespace;
    adapter.peers[slot] = createPeer(pid, req, ns);
    adapter.peerCount += 1;
    adapter.totalUpgrades += 1;

    if (onOpen := adapter.options.hooks.onOpen) {
        onOpen(&adapter.peers[slot]);
    }

    let respHeaders = Headers {};
    * = headersSet(&respHeaders, "Upgrade", "websocket");
    * = headersSet(&respHeaders, "Connection", "Upgrade");
    respHeaders = mergeHeaders(respHeaders, upg.headers);

    return HandleUpgradeResult {
        accepted: true,
        status: 101,
        peerId: pid,
        headers: respHeaders,
    };
}

pub fn adapterFindPeer(adapter: *AdapterInstance, peerId: u64): (*Peer)? {
    let i: usize = 0;
    while (i < MAX_ADAPTER_PEERS) : (i += 1) {
        if (adapter.peers[i].active && adapter.peers[i].id == peerId) return &adapter.peers[i];
    }
    return null;
}

pub fn adapterDispatchText(adapter: *AdapterInstance, peerId: u64, text: string, timestampMs: i64): bool {
    const peer = adapterFindPeer(adapter, peerId) orelse return false;
    if (text.len > adapter.options.maxPayloadBytes) {
        if (onErr := adapter.options.hooks.onError) {
            onErr(peer, createWSError("payload exceeds maxPayloadBytes", 1009, "MessageTooBig"));
        }
        return false;
    }
    const mid = adapter.nextMsgId;
    adapter.nextMsgId += 1;
    const msg = createTextMessage(mid, peerId, text, timestampMs);
    peer.totalReceivedBytes += msg.len;
    adapter.totalMessages += 1;
    if (onMsg := adapter.options.hooks.onMessage) {
        onMsg(peer, &msg);
    }
    return true;
}

pub fn adapterDispatchBinary(adapter: *AdapterInstance, peerId: u64, bytes: []const u8, timestampMs: i64): bool {
    const peer = adapterFindPeer(adapter, peerId) orelse return false;
    if (bytes.len > adapter.options.maxPayloadBytes) {
        if (onErr := adapter.options.hooks.onError) {
            onErr(peer, createWSError("payload exceeds maxPayloadBytes", 1009, "MessageTooBig"));
        }
        return false;
    }
    const mid = adapter.nextMsgId;
    adapter.nextMsgId += 1;
    const msg = createBinaryMessage(mid, peerId, bytes, timestampMs);
    peer.totalReceivedBytes += msg.len;
    adapter.totalMessages += 1;
    if (onMsg := adapter.options.hooks.onMessage) {
        onMsg(peer, &msg);
    }
    return true;
}

pub fn adapterClosePeer(adapter: *AdapterInstance, peerId: u64, code: u16?, reason: string): bool {
    const peer = adapterFindPeer(adapter, peerId) orelse return false;
    peerClose(peer, code, reason);
    if (adapter.peerCount > 0) adapter.peerCount -= 1;
    if (onClose := adapter.options.hooks.onClose) {
        onClose(peer, peer.closeCode, peer.closeReason);
    }
    return true;
}

pub fn adapterPublish(adapter: *AdapterInstance, topic: string, message: string, excludePeerId: u64?): usize {
    let delivered: usize = 0;
    let i: usize = 0;
    while (i < MAX_ADAPTER_PEERS) : (i += 1) {
        if (!adapter.peers[i].active) continue;
        if (ex := excludePeerId) {
            if (adapter.peers[i].id == ex) continue;
        }
        if (peerIsSubscribed(&adapter.peers[i], topic)) {
            if (peerSend(&adapter.peers[i], message, false) > 0) {
                delivered += 1;
            }
        }
    }
    adapter.totalPublished += delivered;
    return delivered;
}

pub fn adapterPublishBinary(adapter: *AdapterInstance, topic: string, bytes: []const u8, excludePeerId: u64?): usize {
    let delivered: usize = 0;
    let i: usize = 0;
    while (i < MAX_ADAPTER_PEERS) : (i += 1) {
        if (!adapter.peers[i].active) continue;
        if (ex := excludePeerId) {
            if (adapter.peers[i].id == ex) continue;
        }
        if (peerIsSubscribed(&adapter.peers[i], topic)) {
            if (peerSendBinary(&adapter.peers[i], bytes, false) > 0) {
                delivered += 1;
            }
        }
    }
    adapter.totalPublished += delivered;
    return delivered;
}

pub fn adapterBroadcast(adapter: *AdapterInstance, namespace: string?, message: string): usize {
    let delivered: usize = 0;
    let i: usize = 0;
    while (i < MAX_ADAPTER_PEERS) : (i += 1) {
        if (!adapter.peers[i].active) continue;
        if (ns := namespace) {
            if (!std.mem.eql(u8, adapter.peers[i].namespace, ns)) continue;
        }
        if (peerSend(&adapter.peers[i], message, false) > 0) {
            delivered += 1;
        }
    }
    return delivered;
}

pub fn adapterTopicSubscriberCount(adapter: *const AdapterInstance, topic: string): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < MAX_ADAPTER_PEERS) : (i += 1) {
        if (adapter.peers[i].active && peerIsSubscribed(&adapter.peers[i], topic)) {
            count += 1;
        }
    }
    return count;
}

pub fn adapterCloseAll(adapter: *AdapterInstance, code: u16, reason: string) {
    let i: usize = 0;
    while (i < MAX_ADAPTER_PEERS) : (i += 1) {
        if (adapter.peers[i].active) {
            peerClose(&adapter.peers[i], code, reason);
            if (onClose := adapter.options.hooks.onClose) {
                onClose(&adapter.peers[i], adapter.peers[i].closeCode, adapter.peers[i].closeReason);
            }
        }
    }
    adapter.peerCount = 0;
    adapter.closed = true;
}
