const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import {
    Headers,
    StubRequest,
    headersGet,
    headersSet,
    mergeHeaders,
    requestPathname,
} from "./request";
import {
    Hooks,
    UpgradeResponse,
    AdapterInstance,
    adapterHandleUpgrade,
    HandleUpgradeResult,
} from "./adapter";
import {
    SyncDriver,
    SyncEnvelope,
    syncReceiveRaw,
    syncPoll,
    encodeEnvelope,
    createSyncMessage,
    MAX_SYNC_ENCODED,
} from "./sync";

pub const MAX_HOOK_ROUTES: usize = 32;
pub const MAX_CLUSTER_WORKERS: usize = 16;

// ============================================================================
// Route-Based Hook Resolution (dist/_chunks/_resolve.mjs & kWebSocketHooks)
// ============================================================================

pub struct HookRoute {
    pattern: string = "/",
    isPrefix: bool = false,
    hooks: Hooks = Hooks {},
    active: bool = false,
}

pub struct HookRouter {
    routes: [MAX_HOOK_ROUTES]HookRoute = [HookRoute {}; MAX_HOOK_ROUTES],
    routeCount: usize = 0,
    fallbackHooks: Hooks = Hooks {},
    hasFallback: bool = false,
}

pub fn createHookRouter(): HookRouter {
    return HookRouter {};
}

pub fn setWebSocketHooks(router: *HookRouter, pattern: string, hooks: Hooks): bool {
    const isPrefix = pattern.len > 0 && pattern[pattern.len - 1] == '*';
    const cleanPat = if (isPrefix) pattern[0 .. pattern.len - 1] else pattern;
    let i: usize = 0;
    while (i < router.routeCount) : (i += 1) {
        if (router.routes[i].active && std.mem.eql(u8, router.routes[i].pattern, cleanPat) && router.routes[i].isPrefix == isPrefix) {
            router.routes[i].hooks = hooks;
            return true;
        }
    }
    if (router.routeCount >= MAX_HOOK_ROUTES) return false;
    router.routes[router.routeCount] = HookRoute {
        pattern: cleanPat,
        isPrefix: isPrefix,
        hooks: hooks,
        active: true,
    };
    router.routeCount += 1;
    return true;
}

pub fn setFallbackHooks(router: *HookRouter, hooks: Hooks) {
    router.fallbackHooks = hooks;
    router.hasFallback = true;
}

pub fn getWebSocketHooks(router: *const HookRouter, pathname: string): Hooks? {
    // 1. Exact match takes precedence
    let i: usize = 0;
    while (i < router.routeCount) : (i += 1) {
        if (router.routes[i].active && !router.routes[i].isPrefix && std.mem.eql(u8, router.routes[i].pattern, pathname)) {
            return router.routes[i].hooks;
        }
    }
    // 2. Longest prefix match
    let bestIdx: usize = MAX_HOOK_ROUTES;
    let bestLen: usize = 0;
    i = 0;
    while (i < router.routeCount) : (i += 1) {
        if (router.routes[i].active && router.routes[i].isPrefix) {
            if (std.mem.startsWith(u8, pathname, router.routes[i].pattern) && router.routes[i].pattern.len >= bestLen) {
                bestLen = router.routes[i].pattern.len;
                bestIdx = i;
            }
        }
    }
    if (bestIdx < MAX_HOOK_ROUTES) return router.routes[bestIdx].hooks;
    if (router.hasFallback) return router.fallbackHooks;
    return null;
}

pub fn defaultResolveHooks(router: *const HookRouter, req: *const StubRequest): Hooks? {
    const path = requestPathname(req);
    return getWebSocketHooks(router, path);
}

pub struct FetchResponseStub {
    status: u16 = 200,
    headers: Headers = Headers {},
    attachedHooks: Hooks? = null,
    body: string = "",
}

pub struct ResolvedFetchUpgrade {
    shouldUpgrade: bool = false,
    hooks: Hooks = Hooks {},
    responseHeaders: Headers = Headers {},
    rejectStatus: u16 = 200,
}

pub fn hooksFromFetchResult(res: *const FetchResponseStub, reqHooks: Hooks?): ResolvedFetchUpgrade {
    if (h := res.attachedHooks) {
        return ResolvedFetchUpgrade {
            shouldUpgrade: true,
            hooks: h,
            responseHeaders: res.headers,
            rejectStatus: 101,
        };
    }
    if (res.status == 101) {
        if (rh := reqHooks) {
            return ResolvedFetchUpgrade {
                shouldUpgrade: true,
                hooks: rh,
                responseHeaders: res.headers,
                rejectStatus: 101,
            };
        }
    }
    return ResolvedFetchUpgrade {
        shouldUpgrade: false,
        responseHeaders: res.headers,
        rejectStatus: res.status,
    };
}

pub fn routeAndUpgrade(router: *const HookRouter, adapter: *AdapterInstance, req: StubRequest): HandleUpgradeResult {
    const resolved = defaultResolveHooks(router, &req);
    if (h := resolved) {
        const prevHooks = adapter.options.hooks;
        adapter.options.hooks = h;
        const result = adapterHandleUpgrade(adapter, req);
        adapter.options.hooks = prevHooks;
        return result;
    }
    return adapterHandleUpgrade(adapter, req);
}

// ============================================================================
// Per-Message Deflate Extension Negotiation (dist/_chunks/node.mjs)
// ============================================================================

pub struct DeflateNegotiation {
    enabled: bool = false,
    serverNoContextTakeover: bool = false,
    clientNoContextTakeover: bool = false,
    serverMaxWindowBits: u8 = 15,
    clientMaxWindowBits: u8 = 15,
    headerValue: string = "",
}

pub fn negotiatePerMessageDeflate(req: *const StubRequest, allowDeflate: bool): DeflateNegotiation {
    if (!allowDeflate) return DeflateNegotiation { enabled: false };
    const ext = headersGet(&req.headers, "sec-websocket-extensions") orelse return DeflateNegotiation { enabled: false };
    if (std.mem.indexOf(u8, ext, "permessage-deflate") == null) {
        return DeflateNegotiation { enabled: false };
    }
    const srvNoCtx = std.mem.indexOf(u8, ext, "server_no_context_takeover") != null;
    const cliNoCtx = std.mem.indexOf(u8, ext, "client_no_context_takeover") != null;
    const hdr = if (srvNoCtx && cliNoCtx)
        "permessage-deflate; server_no_context_takeover; client_no_context_takeover"
    else if (srvNoCtx)
        "permessage-deflate; server_no_context_takeover"
    else if (cliNoCtx)
        "permessage-deflate; client_no_context_takeover"
    else
        "permessage-deflate";

    return DeflateNegotiation {
        enabled: true,
        serverNoContextTakeover: srvNoCtx,
        clientNoContextTakeover: cliNoCtx,
        serverMaxWindowBits: 15,
        clientMaxWindowBits: 15,
        headerValue: hdr,
    };
}

pub fn applyDeflateHeader(headers: Headers, neg: DeflateNegotiation): Headers {
    if (!neg.enabled || neg.headerValue.len == 0) return headers;
    let extra = Headers {};
    * = headersSet(&extra, "Sec-WebSocket-Extensions", neg.headerValue);
    return mergeHeaders(headers, extra);
}

// ============================================================================
// Node Upgrade Handler Bridge (fromNodeUpgradeHandler)
// ============================================================================

pub struct NodeUpgradeBridge {
    handledCount: usize = 0,
    lastUrl: string = "",
    lastProtocol: string = "",
}

pub fn createNodeUpgradeBridge(): NodeUpgradeBridge {
    return NodeUpgradeBridge {};
}

pub fn bridgeHandleNodeUpgrade(bridge: *NodeUpgradeBridge, req: *const StubRequest): UpgradeResponse {
    bridge.handledCount += 1;
    bridge.lastUrl = req.url;
    bridge.lastProtocol = headersGet(&req.headers, "sec-websocket-protocol") orelse "";
    let hdrs = Headers {};
    if (bridge.lastProtocol.len > 0) {
        * = headersSet(&hdrs, "Sec-WebSocket-Protocol", bridge.lastProtocol);
    }
    return UpgradeResponse {
        accepted: true,
        status: 101,
        namespace: requestPathname(req),
        headers: hdrs,
    };
}

// ============================================================================
// Primary Cluster Relay Hub (setupPrimaryCluster in dist/sync.mjs)
// ============================================================================

pub struct ClusterPrimaryHub {
    channel: string = "crossws:cluster",
    workers: [MAX_CLUSTER_WORKERS](*SyncDriver)? = [null; MAX_CLUSTER_WORKERS],
    workerCount: usize = 0,
    relayedMessages: usize = 0,
}

pub fn setupPrimaryCluster(channel: string): ClusterPrimaryHub {
    return ClusterPrimaryHub {
        channel: if (channel.len == 0) "crossws:cluster" else channel,
    };
}

pub fn clusterRegisterWorker(hub: *ClusterPrimaryHub, worker: *SyncDriver): bool {
    if (hub.workerCount >= MAX_CLUSTER_WORKERS) return false;
    hub.workers[hub.workerCount] = worker;
    hub.workerCount += 1;
    return true;
}

pub fn clusterRelayStep(hub: *ClusterPrimaryHub): usize {
    let counts: [MAX_CLUSTER_WORKERS]usize = [0; MAX_CLUSTER_WORKERS];
    let i: usize = 0;
    while (i < hub.workerCount) : (i += 1) {
        if (src := hub.workers[i]) { counts[i] = src.count; }
    }
    let relayed: usize = 0;
    i = 0;
    while (i < hub.workerCount) : (i += 1) {
        if (src := hub.workers[i]) {
            let n = counts[i];
            while (n > 0) : (n -= 1) {
                const env = syncPoll(src) orelse break;
                const msg = createSyncMessage(env.topic, env.data[0..env.len], env.isBinary, env.compress);
                let wire: [MAX_SYNC_ENCODED]u8 = [0; MAX_SYNC_ENCODED];
                const wLen = encodeEnvelope(env.senderId, &msg, &wire);
                let j: usize = 0;
                while (j < hub.workerCount) : (j += 1) {
                    if (j == i) continue;
                    if (dst := hub.workers[j]) {
                        if (syncReceiveRaw(dst, wire[0..wLen])) {
                            relayed += 1;
                        }
                    }
                }
            }
        }
    }
    hub.relayedMessages += relayed;
    return relayed;
}

pub fn isUpgradeMethodAllowed(method: string): bool {
    return eqIgnoreCase(method, "GET");
}
