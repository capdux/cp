import {
    createWSError,
    isReservedCloseCode,
    isValidCloseCode,
    remapIncomingCloseCode,
    normalizeOutgoingCloseCode,
    truncateCloseReason,
    closeCodeName,
    defaultCloseCode,
    createHeaders,
    headersSet,
    headersGet,
    headersHas,
    headersDelete,
    mergeHeaders,
    createStubRequest,
    requestPathname,
    requestQuery,
    splitProtocolHeader,
    normalizeProtocols,
    isWebSocketUpgradeRequest,
    computeUpgradeAcceptKey,
    Peer,
    WSMessage,
    createTextMessage,
    messageText,
    peerSend,
    peerSubscribe,
    peerUnsubscribe,
    peerIsSubscribed,
    peerContextSet,
    peerContextGet,
    peerLastSent,
    Hooks,
    defineHooks,
    adapterHandleUpgrade,
    adapterFindPeer,
    adapterDispatchText,
    adapterClosePeer,
    adapterPublish,
    adapterBroadcast,
    adapterTopicSubscriberCount,
    adapterCloseAll,
    createSyncMessage,
    encodeEnvelope,
    decodeEnvelope,
    isClusterEnvelope,
    broadcastChannel,
    redisSync,
    pgsqlSync,
    clusterSync,
    syncPublish,
    syncPoll,
    WebSocketProxyOptions,
    createWebSocketProxy,
    proxyDialUpstream,
    proxyMarkUpstreamOpen,
    proxyForwardClientMessage,
    proxyForwardUpstreamMessage,
    proxyHandleUpstreamClose,
    proxyTickTimers,
    NodeAdapterOptions,
    nodeAdapter,
    bunAdapter,
    denoAdapter,
    cloudflareAdapter,
    createCloudflareAttachment,
    UWSAdapterConfig,
    uwsAdapter,
    bunnyAdapter,
    vercelAdapter,
    sseAdapter,
    parseUnixTarget,
    createServerConfig,
    createWebSocketSSE,
    sseOpen,
    sseClose,
    sseFormatEvent,
    sseReceiveChunk,
    sseSendPost,
    sseEventData,
    buildSSEResponseHeaders,
    createHookRouter,
    setWebSocketHooks,
    getWebSocketHooks,
    FetchResponseStub,
    hooksFromFetchResult,
    negotiatePerMessageDeflate,
    setupPrimaryCluster,
    clusterRegisterWorker,
    clusterRelayStep,
    MAX_SYNC_ENCODED,
    MAX_SSE_BUF,
} from "crossws";
const std = @import("std");

let openCount: usize = 0;
let msgCount: usize = 0;
let closeCount: usize = 0;

fn onPeerOpen(peer: *Peer) {
    openCount += 1;
    * = peerSubscribe(peer, "chat");
    * = peerContextSet(peer, "role", "member");
}

fn onPeerMessage(peer: *Peer, msg: *const WSMessage) {
    msgCount += 1;
    * = peerSend(peer, messageText(msg), false);
}

fn onPeerClose(peer: *Peer, code: u16, reason: string) {
    * = peer;
    * = code;
    * = reason;
    closeCount += 1;
}

fn main(): !void {
    // 1. Error & close code validation
    if (defaultCloseCode() != 1000) return error.BadDefaultCloseCode;
    if (!isReservedCloseCode(1006) || isReservedCloseCode(1000)) return error.BadReservedCode;
    if (!isValidCloseCode(1000)) return error.BadValidCode;
    if (remapIncomingCloseCode(1006) != 1000 || remapIncomingCloseCode(4001) != 4001) return error.BadRemapCode;
    if (normalizeOutgoingCloseCode(1005) != 1000 || normalizeOutgoingCloseCode(4100) != 4100) return error.BadNormCode;
    if (!std.mem.eql(u8, closeCodeName(1000), "Normal Closure")) return error.BadCodeName;
    const errObj = createWSError("boom", 1011, "Internal");
    if (errObj.recoverable) return error.ExpectedNonRecoverable;
    if (truncateCloseReason("short").len != 5) return error.BadTruncate;

    // 2. Headers, StubRequest, protocols, RFC 6455 accept key
    let hdrs = createHeaders();
    * = headersSet(&hdrs, "Upgrade", "websocket");
    * = headersSet(&hdrs, "Sec-WebSocket-Key", "dGhlIHNhbXBsZSBub25jZQ==");
    * = headersSet(&hdrs, "Sec-WebSocket-Protocol", "graphql-ws, chat, graphql-ws");
    * = headersSet(&hdrs, "Sec-WebSocket-Extensions", "permessage-deflate; client_no_context_takeover");
    if (!headersHas(&hdrs, "upgrade")) return error.BadHeaderCaseInsensitive;
    const req = createStubRequest("wss://example.com/ws/room?token=abc", "GET", hdrs, "10.0.0.1");
    if (!isWebSocketUpgradeRequest(&req)) return error.ExpectedUpgradeReq;
    if (!std.mem.eql(u8, requestPathname(&req), "/ws/room")) return error.BadPathname;
    if (!std.mem.eql(u8, requestQuery(&req), "token=abc")) return error.BadQuery;

    let acceptBuf: [28]u8 = undefined;
    if (!computeUpgradeAcceptKey("dGhlIHNhbXBsZSBub25jZQ==", &acceptBuf)) return error.BadAcceptKey;
    if (!std.mem.eql(u8, acceptBuf[0..], "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=")) return error.BadRfcAcceptKey;

    const protos = normalizeProtocols(splitProtocolHeader("graphql-ws, chat, graphql-ws"));
    if (protos.len != 2) return error.BadProtoDedup;

    const defl = negotiatePerMessageDeflate(&req, true);
    if (!defl.enabled || !defl.clientNoContextTakeover) return error.BadDeflateNeg;

    let extra = createHeaders();
    * = headersSet(&extra, "X-Test", "1");
    let merged = mergeHeaders(hdrs, extra);
    if (!std.mem.eql(u8, headersGet(&merged, "x-test").?, "1")) return error.BadMergeHeaders;
    if (!headersDelete(&merged, "x-test") || headersHas(&merged, "x-test")) return error.BadDeleteHeader;

    // 3. Adapter lifecycle, hooks, pub/sub, broadcast
    const hooks = defineHooks(Hooks {
        onOpen: onPeerOpen,
        onMessage: onPeerMessage,
        onClose: onPeerClose,
    });
    let adapter = nodeAdapter(NodeAdapterOptions { hooks: hooks, perMessageDeflate: true, requireUpgradeHeader: true });
    const upg1 = adapterHandleUpgrade(&adapter, req);
    const upg2 = adapterHandleUpgrade(&adapter, req);
    if (!upg1.accepted || !upg2.accepted || openCount != 2) return error.BadUpgrade;
    if (adapterTopicSubscriberCount(&adapter, "chat") != 2) return error.BadTopicCount;

    if (!adapterDispatchText(&adapter, upg1.peerId, "hello", 100)) return error.BadDispatch;
    if (msgCount != 1) return error.BadMsgHook;
    const p1 = adapterFindPeer(&adapter, upg1.peerId).?;
    if (!std.mem.eql(u8, peerLastSent(p1).?, "hello")) return error.BadEcho;
    if (!std.mem.eql(u8, peerContextGet(p1, "role").?, "member")) return error.BadPeerCtx;

    if (adapterPublish(&adapter, "chat", "room-msg", upg1.peerId) != 1) return error.BadPublishExclude;
    const p2 = adapterFindPeer(&adapter, upg2.peerId).?;
    if (!std.mem.eql(u8, peerLastSent(p2).?, "room-msg")) return error.BadPubMsg;

    if (!peerUnsubscribe(p2, "chat") || peerIsSubscribed(p2, "chat")) return error.BadUnsub;
    if (adapterBroadcast(&adapter, "/ws/room", "all-msg") != 2) return error.BadBroadcast;

    if (!adapterClosePeer(&adapter, upg2.peerId, 1000, "bye") || closeCount != 1) return error.BadClosePeer;

    // 4. Sync drivers + envelope encode/decode + cluster relay
    const binData = "bin\x01\x02";
    const syncMsg = createSyncMessage("chat", binData, true, true);
    let wireBuf: [MAX_SYNC_ENCODED]u8 = [0; MAX_SYNC_ENCODED];
    const wireLen = encodeEnvelope("worker-a", &syncMsg, &wireBuf);
    if (!isClusterEnvelope(wireBuf[0..wireLen])) return error.BadEnvelopeMagic;
    const decoded = decodeEnvelope(wireBuf[0..wireLen]).?;
    if (!decoded.isBinary || !decoded.compress || !std.mem.eql(u8, decoded.data[0..decoded.len], binData)) return error.BadEnvelopeDecode;

    let w1 = clusterSync("chat", "w1");
    let w2 = clusterSync("chat", "w2");
    let hub = setupPrimaryCluster("chat");
    * = clusterRegisterWorker(&hub, &w1);
    * = clusterRegisterWorker(&hub, &w2);
    const txtMsg = createSyncMessage("chat", "cluster-hi", false, false);
    if (!syncPublish(&w1, &txtMsg)) return error.BadSyncPub;
    if (clusterRelayStep(&hub) != 1) return error.BadClusterRelay;
    const recvEnv = syncPoll(&w2).?;
    if (!std.mem.eql(u8, recvEnv.data[0..recvEnv.len], "cluster-hi")) return error.BadClusterPayload;

    * = broadcastChannel("ch", "b1");
    * = redisSync("redis://localhost:6379", "ch", "r1");
    * = pgsqlSync("postgres://localhost/db", "ch", "p1");

    // 5. WebSocketProxy (buffering before open, flush on open, forwarding, close, timeout)
    let proxy = createWebSocketProxy(WebSocketProxyOptions {
        targetUrl: "wss://upstream.internal/ws",
        connectTimeoutMs: 5000,
        idleTimeoutMs: 20000,
    });
    const sess = try proxyDialUpstream(&proxy, p1, 1000);
    if (!std.mem.eql(u8, sess.selectedProtocol, "graphql-ws")) return error.BadProxyProto;
    const cMsg = createTextMessage(1, p1.id, "queued", 1100);
    if (!proxyForwardClientMessage(&proxy, p1.id, &cMsg, 1100)) return error.BadProxyQueue;
    if (proxyMarkUpstreamOpen(&proxy, p1.id, 1200) != 1) return error.BadProxyFlush;
    const uMsg = createTextMessage(2, p1.id, "from-upstream", 1300);
    if (!proxyForwardUpstreamMessage(&proxy, p1, &uMsg, 1300)) return error.BadProxyDown;
    if (!std.mem.eql(u8, peerLastSent(p1).?, "from-upstream")) return error.BadProxyPeerRecv;
    if (proxyTickTimers(&proxy, 50000) != 1) return error.ExpectedIdleTimeout;

    // Dial second session to test upstream close propagation
    * = try proxyDialUpstream(&proxy, p1, 60000);
    if (!proxyHandleUpstreamClose(&proxy, p1, 1006, "upstream drop")) return error.BadProxyClose;
    if (p1.closeCode != 1000) return error.ExpectedRemappedCloseCode;

    // 6. Runtime adapters, Unix target, SSE, HookRouter
    const unix = parseUnixTarget("ws+unix:///var/run/app.sock:/ws");
    if (!unix.isUnix || !std.mem.eql(u8, unix.socketPath, "/var/run/app.sock")) return error.BadUnixTarget;

    const cfAtt = createCloudflareAttachment(99, &req);
    if (cfAtt.peerId != 99) return error.BadCfAttach;

    let sse = createWebSocketSSE("https://example.com/sse", "v1");
    sseOpen(&sse);
    let sseBuf: [MAX_SSE_BUF]u8 = [0; MAX_SSE_BUF];
    const sseLen = sseFormatEvent(7, "message", "sse-hello", &sseBuf);
    if (!sseReceiveChunk(&sse, sseBuf[0..sseLen])) return error.BadSseRecv;
    if (!std.mem.eql(u8, sseEventData(&sse.events[0]), "sse-hello")) return error.BadSseData;
    if (!sseSendPost(&sse, "client-out")) return error.BadSsePost;
    sseClose(&sse, 1000, "done");
    const sseHdrs = buildSSEResponseHeaders();
    if (!std.mem.eql(u8, headersGet(&sseHdrs, "content-type").?, "text/event-stream")) return error.BadSseHdr;

    let router = createHookRouter();
    * = setWebSocketHooks(&router, "/ws/*", hooks);
    if (getWebSocketHooks(&router, "/ws/room") == null) return error.BadRouterMatch;
    const fRes = hooksFromFetchResult(&FetchResponseStub { status: 101, attachedHooks: hooks }, null);
    if (!fRes.shouldUpgrade) return error.BadFetchHooks;

    * = bunAdapter(hooks, 0);
    * = denoAdapter(hooks);
    * = cloudflareAdapter(hooks);
    * = uwsAdapter(UWSAdapterConfig { hooks: hooks });
    * = bunnyAdapter(hooks);
    * = vercelAdapter(hooks);
    * = sseAdapter(hooks);
    const srvCfg = createServerConfig(.Bun, "0.0.0.0", 8080);
    if (!srvCfg.reusePort || srvCfg.port != 8080) return error.BadSrvCfg;

    adapterCloseAll(&adapter, 1001, "shutdown");
}
