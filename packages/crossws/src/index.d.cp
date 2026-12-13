// Type definitions for CP

export enum WSErrorCode {
    NormalClosure = 1000,
    GoingAway = 1001,
    ProtocolError = 1002,
    UnsupportedData = 1003,
    NoStatusReceived = 1005,
    AbnormalClosure = 1006,
    InvalidPayload = 1007,
    PolicyViolation = 1008,
    MessageTooBig = 1009,
    MandatoryExtension = 1010,
    InternalError = 1011,
    ServiceRestart = 1012,
    TryAgainLater = 1013,
    BadGateway = 1014,
    TlsHandshake = 1015
}

export class WSError {
    message: string,
    code: u16,
    cause: string,
    recoverable: bool,
}

export fn createWSError(message: string, code: u16, cause: string): WSError;
export fn isReservedCloseCode(code: u16): bool;
export fn isValidCloseCode(code: u16): bool;
export fn remapIncomingCloseCode(code: u16): u16;
export fn normalizeOutgoingCloseCode(code: u16?): u16;
export fn truncateCloseReason(reason: string): string;
export fn closeCodeName(code: u16): string;
export fn defaultCloseCode(): u16;
export class HeaderEntry {
    name: string,
    value: string,
    active: bool,
}

export class Headers {
    entries: [MAX_HEADERS]HeaderEntry,
    len: usize,
}

export fn createHeaders(): Headers;
export fn headersGet(h: &Headers, name: string): string?;
export fn headersHas(h: &Headers, name: string): bool;
export fn headersSet(h: &mut Headers, name: string, value: string): bool;
export fn headersDelete(h: &mut Headers, name: string): bool;
export fn headersCount(h: &Headers): usize;
export fn mergeHeaders(base: Headers, extra: Headers): Headers;
export class StubRequest {
    url: string,
    method: string,
    headers: Headers,
    remoteAddress: string,
    isSecure: bool,
}

export fn createStubRequest(url: string, method: string, headers: Headers, remoteAddress: string): StubRequest;
export fn snapshotRequest(req: &StubRequest): StubRequest;
export fn requestPathname(req: &StubRequest): string;
export fn requestQuery(req: &StubRequest): string;
export class ProtocolList {
    items: [MAX_PROTOCOLS]string,
    len: usize,
}

export fn trimSpaces(s: string): string;
export fn splitProtocolHeader(header: string): ProtocolList;
export fn normalizeProtocols(raw: ProtocolList): ProtocolList;
export fn isWebSocketUpgradeRequest(req: &StubRequest): bool;
export fn computeUpgradeAcceptKey(clientKey: string, outBuf: &mut [28]u8): bool;
export enum MessageKind {
    Text,
    Binary,
    Ping,
    Pong
}

export class WSMessage {
    id: u64,
    peerId: u64,
    kind: MessageKind,
    data: [MAX_MSG_BYTES]u8,
    len: usize,
    timestampMs: i64,
}

export fn createTextMessage(id: u64, peerId: u64, text: string, timestampMs: i64): WSMessage;
export fn createBinaryMessage(id: u64, peerId: u64, bytes: &[]u8, timestampMs: i64): WSMessage;
export fn messageText(msg: &WSMessage): string;
export fn messageBytes(msg: &WSMessage): &[]u8;
export fn messageOpcode(msg: &WSMessage): Opcode;
export enum PeerReadyState {
    Connecting = 0,
    Open = 1,
    Closing = 2,
    Closed = 3
}

export class ContextEntry {
    key: string,
    value: string,
    active: bool,
}

export class OutboxFrame {
    kind: MessageKind,
    topic: string,
    compressed: bool,
    payload: [MAX_MSG_BYTES]u8,
    len: usize,
}

export class Peer {
    id: u64,
    namespace: string,
    remoteAddress: string,
    protocol: string,
    request: StubRequest,
    readyState: PeerReadyState,
    closeCode: u16,
    closeReason: string,
    topics: [MAX_PEER_TOPICS]string,
    topicCount: usize,
    context: [MAX_PEER_CTX]ContextEntry,
    contextCount: usize,
    outbox: [MAX_PEER_OUTBOX]OutboxFrame,
    outboxCount: usize,
    totalSentBytes: usize,
    totalReceivedBytes: usize,
    active: bool,
}

export fn createPeer(id: u64, req: StubRequest, namespace: string): Peer;
export fn peerSend(peer: &mut Peer, data: string, compress: bool): usize;
export fn peerSendBinary(peer: &mut Peer, data: &[]u8, compress: bool): usize;
export fn peerPing(peer: &mut Peer, payload: string): bool;
export fn peerSubscribe(peer: &mut Peer, topic: string): bool;
export fn peerUnsubscribe(peer: &mut Peer, topic: string): bool;
export fn peerIsSubscribed(peer: &Peer, topic: string): bool;
export fn peerClose(peer: &mut Peer, code: u16?, reason: string);
export fn peerTerminate(peer: &mut Peer);
export fn peerContextSet(peer: &mut Peer, key: string, value: string): bool;
export fn peerContextGet(peer: &Peer, key: string): string?;
export fn peerLastSent(peer: &Peer): string?;
export fn peerDrainOutbox(peer: &mut Peer): usize;
export enum AdapterRuntime {
    Default,
    Node,
    Bun,
    Deno,
    Cloudflare,
    UWS,
    Bunny,
    Vercel,
    SSE
}

export class UpgradeResponse {
    accepted: bool,
    status: u16,
    namespace: string,
    headers: Headers,
    rejectReason: string,
}

export class Hooks {
    onUpgrade: (&(&StubRequest) => UpgradeResponse)?,
    onOpen: (&(&mut Peer) => void)?,
    onMessage: (&(&mut Peer, &WSMessage) => void)?,
    onClose: (&(&mut Peer, u16, string) => void)?,
    onError: (&(&mut Peer, WSError) => void)?,
}

export fn defineHooks(hooks: Hooks): Hooks;
export class AdapterOptions {
    runtime: AdapterRuntime,
    hooks: Hooks,
    defaultNamespace: string,
    requireUpgradeHeader: bool,
    maxPayloadBytes: usize,
    perMessageDeflate: bool,
}

export class AdapterInstance {
    options: AdapterOptions,
    peers: [MAX_ADAPTER_PEERS]Peer,
    peerCount: usize,
    nextPeerId: u64,
    nextMsgId: u64,
    totalUpgrades: usize,
    totalMessages: usize,
    totalPublished: usize,
    closed: bool,
}

export fn defineWebSocketAdapter(options: AdapterOptions): AdapterInstance;
export class HandleUpgradeResult {
    accepted: bool,
    status: u16,
    peerId: u64,
    headers: Headers,
    rejectReason: string,
}

export fn adapterHandleUpgrade(adapter: &mut AdapterInstance, req: StubRequest): HandleUpgradeResult;
export fn adapterFindPeer(adapter: &mut AdapterInstance, peerId: u64): (&mut Peer)?;
export fn adapterDispatchText(adapter: &mut AdapterInstance, peerId: u64, text: string, timestampMs: i64): bool;
export fn adapterDispatchBinary(adapter: &mut AdapterInstance, peerId: u64, bytes: &[]u8, timestampMs: i64): bool;
export fn adapterClosePeer(adapter: &mut AdapterInstance, peerId: u64, code: u16?, reason: string): bool;
export fn adapterPublish(adapter: &mut AdapterInstance, topic: string, message: string, excludePeerId: u64?): usize;
export fn adapterPublishBinary(adapter: &mut AdapterInstance, topic: string, bytes: &[]u8, excludePeerId: u64?): usize;
export fn adapterBroadcast(adapter: &mut AdapterInstance, namespace: string?, message: string): usize;
export fn adapterTopicSubscriberCount(adapter: &AdapterInstance, topic: string): usize;
export fn adapterCloseAll(adapter: &mut AdapterInstance, code: u16, reason: string);
export enum SyncDriverKind {
    BroadcastChannel,
    Redis,
    PgSQL,
    Cluster
}

export class SyncMessage {
    topic: string,
    data: [MAX_SYNC_PAYLOAD]u8,
    len: usize,
    isBinary: bool,
    compress: bool,
}

export class SyncEnvelope {
    senderId: string,
    topic: string,
    data: [MAX_SYNC_PAYLOAD]u8,
    len: usize,
    isBinary: bool,
    compress: bool,
}

export fn createSyncMessage(topic: string, data: &[]u8, isBinary: bool, compress: bool): SyncMessage;
export fn syncMessageBytes(m: &SyncMessage): &[]u8;
export fn toBase64Payload(input: &[]u8, outBuf: &mut [MAX_SYNC_ENCODED]u8): usize;
export fn fromBase64Payload(input: &[]u8, outBuf: &mut [MAX_SYNC_PAYLOAD]u8): usize;
export fn encodeEnvelope(senderId: string, msg: &SyncMessage, outBuf: &mut [MAX_SYNC_ENCODED]u8): usize;
export fn isClusterEnvelope(raw: string): bool;
export fn decodeEnvelope(raw: string): SyncEnvelope?;
export class SyncDriver {
    kind: SyncDriverKind,
    instanceId: string,
    channel: string,
    endpoint: string,
    queue: [MAX_SYNC_QUEUE]SyncEnvelope,
    head: usize,
    tail: usize,
    count: usize,
    publishedCount: usize,
    receivedCount: usize,
    closed: bool,
}

export fn broadcastChannel(channel: string, instanceId: string): SyncDriver;
export fn redisSync(endpoint: string, channel: string, instanceId: string): SyncDriver;
export fn pgsqlSync(endpoint: string, channel: string, instanceId: string): SyncDriver;
export fn clusterSync(channel: string, instanceId: string): SyncDriver;
export fn syncPublish(driver: &mut SyncDriver, msg: &SyncMessage): bool;
export fn syncReceiveRaw(driver: &mut SyncDriver, raw: string): bool;
export fn syncPoll(driver: &mut SyncDriver): SyncEnvelope?;
export fn syncClose(driver: &mut SyncDriver);
export enum UpstreamPhase {
    Connecting,
    Open,
    Closing,
    Closed
}

export class BufferedProxyMessage {
    kind: MessageKind,
    data: [MAX_PROXY_PAYLOAD]u8,
    len: usize,
}

export class WebSocketProxyOptions {
    targetUrl: string,
    forwardProtocol: bool,
    connectTimeoutMs: u64,
    idleTimeoutMs: u64,
    maxBufferedMessages: usize,
}

export class ProxySession {
    peerId: u64,
    targetUrl: string,
    selectedProtocol: string,
    phase: UpstreamPhase,
    openedAtMs: u64,
    lastActivityMs: u64,
    closeCode: u16,
    closeReason: string,
    pendingToUpstream: [MAX_BUFFERED_MSGS]BufferedProxyMessage,
    pendingCount: usize,
    forwardedUp: usize,
    forwardedDown: usize,
    active: bool,
}

export class WebSocketProxy {
    options: WebSocketProxyOptions,
    sessions: [MAX_PROXY_SESSIONS]ProxySession,
    activeCount: usize,
    totalDialed: usize,
    totalTimedOut: usize,
    totalErrors: usize,
}

export fn createWebSocketProxy(options: WebSocketProxyOptions): WebSocketProxy;
export fn proxyResolveTarget(proxy: &WebSocketProxy, req: &StubRequest): string;
export fn proxyResolveProtocols(req: &StubRequest, forwardProtocol: bool): ProtocolList;
export fn proxyDialUpstream(proxy: &mut WebSocketProxy, peer: &Peer, nowMs: u64): !&mut ProxySession;
export fn proxyFindSession(proxy: &mut WebSocketProxy, peerId: u64): (&mut ProxySession)?;
export fn proxyMarkUpstreamOpen(proxy: &mut WebSocketProxy, peerId: u64, nowMs: u64): usize;
export fn proxyForwardClientMessage(proxy: &mut WebSocketProxy, peerId: u64, msg: &WSMessage, nowMs: u64): bool;
export fn proxyForwardUpstreamMessage(proxy: &mut WebSocketProxy, peer: &mut Peer, msg: &WSMessage, nowMs: u64): bool;
export fn proxyHandleClientClose(proxy: &mut WebSocketProxy, peerId: u64, code: u16, reason: string): bool;
export fn proxyHandleUpstreamClose(proxy: &mut WebSocketProxy, peer: &mut Peer, code: u16, reason: string): bool;
export fn proxyTickTimers(proxy: &mut WebSocketProxy, nowMs: u64): usize;
export class NodeAdapterOptions {
    hooks: Hooks,
    perMessageDeflate: bool,
    maxPayloadBytes: usize,
    requireUpgradeHeader: bool,
}

export fn nodeAdapter(opts: NodeAdapterOptions): AdapterInstance;
export fn bunAdapter(hooks: Hooks, maxPayloadBytes: usize): AdapterInstance;
export fn denoAdapter(hooks: Hooks): AdapterInstance;
export class CloudflareAttachment {
    peerId: u64,
    url: string,
    remoteAddress: string,
    topicCount: usize,
    hibernated: bool,
}

export fn cloudflareAdapter(hooks: Hooks): AdapterInstance;
export fn createCloudflareAttachment(peerId: u64, req: &StubRequest): CloudflareAttachment;
export class UWSAdapterConfig {
    hooks: Hooks,
    compression: bool,
    maxBackpressure: usize,
    idleTimeoutSec: u32,
}

export fn uwsAdapter(cfg: UWSAdapterConfig): AdapterInstance;
export fn bunnyAdapter(hooks: Hooks): AdapterInstance;
export fn vercelAdapter(hooks: Hooks): AdapterInstance;
export fn sseAdapter(hooks: Hooks): AdapterInstance;
export class UnixSocketTarget {
    isUnix: bool,
    socketPath: string,
    requestPath: string,
}

export fn parseUnixTarget(href: string): UnixSocketTarget;
export class ServerConfig {
    runtime: AdapterRuntime,
    hostname: string,
    port: u16,
    reusePort: bool,
    tls: bool,
}

export fn createServerConfig(runtime: AdapterRuntime, hostname: string, port: u16): ServerConfig;
export class SSEEvent {
    id: u64,
    eventType: string,
    data: [MAX_SSE_BUF]u8,
    len: usize,
}

export class WebSocketSSE {
    url: string,
    protocol: string,
    readyState: PeerReadyState,
    retryMs: u32,
    lastEventId: u64,
    closeCode: u16,
    closeReason: string,
    events: [MAX_SSE_EVENTS]SSEEvent,
    eventCount: usize,
    outboundCount: usize,
}

export fn createWebSocketSSE(url: string, protocol: string): WebSocketSSE;
export fn sseOpen(client: &mut WebSocketSSE);
export fn sseClose(client: &mut WebSocketSSE, code: u16, reason: string);
export fn sseFormatEvent(id: u64, eventType: string, payload: string, outBuf: &mut [MAX_SSE_BUF]u8): usize;
export fn sseReceiveChunk(client: &mut WebSocketSSE, chunk: string): bool;
export fn sseSendPost(client: &mut WebSocketSSE, payload: string): bool;
export fn sseEventData(ev: &SSEEvent): string;
export fn buildSSEResponseHeaders(): Headers;
export fn defaultUpgradeResolver(req: &StubRequest): UpgradeResponse;
export class HookRoute {
    pattern: string,
    isPrefix: bool,
    hooks: Hooks,
    active: bool,
}

export class HookRouter {
    routes: [MAX_HOOK_ROUTES]HookRoute,
    routeCount: usize,
    fallbackHooks: Hooks,
    hasFallback: bool,
}

export fn createHookRouter(): HookRouter;
export fn setWebSocketHooks(router: &mut HookRouter, pattern: string, hooks: Hooks): bool;
export fn setFallbackHooks(router: &mut HookRouter, hooks: Hooks);
export fn getWebSocketHooks(router: &HookRouter, pathname: string): Hooks?;
export fn defaultResolveHooks(router: &HookRouter, req: &StubRequest): Hooks?;
export class FetchResponseStub {
    status: u16,
    headers: Headers,
    attachedHooks: Hooks?,
    body: string,
}

export class ResolvedFetchUpgrade {
    shouldUpgrade: bool,
    hooks: Hooks,
    responseHeaders: Headers,
    rejectStatus: u16,
}

export fn hooksFromFetchResult(res: &FetchResponseStub, reqHooks: Hooks?): ResolvedFetchUpgrade;
export fn routeAndUpgrade(router: &HookRouter, adapter: &mut AdapterInstance, req: StubRequest): HandleUpgradeResult;
export class DeflateNegotiation {
    enabled: bool,
    serverNoContextTakeover: bool,
    clientNoContextTakeover: bool,
    serverMaxWindowBits: u8,
    clientMaxWindowBits: u8,
    headerValue: string,
}

export fn negotiatePerMessageDeflate(req: &StubRequest, allowDeflate: bool): DeflateNegotiation;
export fn applyDeflateHeader(headers: Headers, neg: DeflateNegotiation): Headers;
export class NodeUpgradeBridge {
    handledCount: usize,
    lastUrl: string,
    lastProtocol: string,
}

export fn createNodeUpgradeBridge(): NodeUpgradeBridge;
export fn bridgeHandleNodeUpgrade(bridge: &mut NodeUpgradeBridge, req: &StubRequest): UpgradeResponse;
export class ClusterPrimaryHub {
    channel: string,
    workers: [MAX_CLUSTER_WORKERS](&mut SyncDriver)?,
    workerCount: usize,
    relayedMessages: usize,
}

export fn setupPrimaryCluster(channel: string): ClusterPrimaryHub;
export fn clusterRegisterWorker(hub: &mut ClusterPrimaryHub, worker: &mut SyncDriver): bool;
export fn clusterRelayStep(hub: &mut ClusterPrimaryHub): usize;
export fn isUpgradeMethodAllowed(method: string): bool;
