// Type definitions for CP

import { eqIgnoreCase } from "cap:ascii";
export enum AgentKind {
    DirectHttp,
    DirectHttps,
    HttpProxy,
    HttpsProxy,
    SocksProxy,
    PacProxy
}

export fn isValidProtocol(protocol: &[]u8): bool;
export fn resolveAgentKind(proxy_proto: &[]u8, secure_or_ws: bool): !AgentKind;
export class CachedAgent {
    cache_key: []u8,
    proxy_url: []u8,
    kind: AgentKind,
    destroyed: bool,
}

export class ConnectMeta {
    secure_endpoint: bool,
    is_websocket: bool,
    host: &[]u8,
    path: &[]u8,
}

export class ProxyAgent {
    max_cache: usize,
    cache: std.ArrayList(CachedAgent),
    get_proxy_fn: GetProxyFn?,
    cache_hits: usize,
    fn init(get_proxy_fn: GetProxyFn?): ProxyAgent;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn connect(_: auto, allocator: std.mem.Allocator, meta: ConnectMeta): !AgentKind;
    fn destroy(_: auto, allocator: std.mem.Allocator);
}

