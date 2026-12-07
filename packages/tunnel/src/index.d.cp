// Type definitions for CP

import { encodeAlloc, Base64Variant } from "cap:base64";
import { eqIgnoreCase } from "cap:ascii";
export enum TunnelMode {
    http_over_http,
    https_over_http,
    http_over_https,
    https_over_https
}

export class HeaderPair {
    name: &[]u8,
    value: &[]u8,
}

export class ProxyOptions {
    host: &[]u8,
    port: u16,
    local_address: (&[]u8)?,
    proxy_auth: (&[]u8)?,
    headers: &[]HeaderPair,
}

export class TunnelOptions {
    proxy: ProxyOptions,
    max_sockets: usize,
    servername: (&[]u8)?,
    reject_unauthorized: bool,
}

export class RequestTarget {
    host: &[]u8,
    port: u16,
    local_address: (&[]u8)?,
    host_header: (&[]u8)?,
    request_id: u64,
}

export class ConnectRequest {
    method: &[]u8,
    path: []u8,
    host_header: []u8,
    proxy_authorization: ([]u8)?,
    local_address: (&[]u8)?,
    use_https_proxy: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatHttp(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export class ProxyConnectResponse {
    status_code: u16,
    head: &[]u8,
    cause: (&[]u8)?,
}

export class TunnelSocket {
    id: u64,
    host: &[]u8,
    port: u16,
    is_secure: bool,
    servername: &[]u8,
    assigned_request_id: u64,
    active: bool,
    destroyed: bool,
    reuse_count: usize,
}

export fn stripPort(host_header: &[]u8): &[]u8;
export fn toOptions(host: &[]u8, port: u16, local_address: (&[]u8)?): RequestTarget;
export fn mergeProxyOptions(base: ProxyOptions, overrides: ProxyOptions): ProxyOptions;
export fn isDebugEnabled(env_val: (&[]u8)?): bool;
export class TunnelingAgent {
    alloc: std.mem.Allocator,
    mode: TunnelMode,
    options: TunnelOptions,
    proxy_options: ProxyOptions,
    max_sockets: usize,
    default_port: u16,
    sockets: std.ArrayListUnmanaged(TunnelSocket),
    requests: std.ArrayListUnmanaged(RequestTarget),
    next_socket_id: u64,
    last_error: (&[]u8)?,
    fn init(alloc: std.mem.Allocator, mode: TunnelMode, opts: TunnelOptions): TunnelingAgent;
    fn deinit(_: auto);
    fn usesHttpsProxy(_: auto): bool;
    fn usesSecureSocket(_: auto): bool;
    fn buildConnectRequest(_: auto, target: RequestTarget): !ConnectRequest;
    fn addRequest(_: auto, target: RequestTarget, proxy_res: ProxyConnectResponse): !u64;
    fn createSocket(_: auto, target: RequestTarget, proxy_res: ProxyConnectResponse): !u64;
    fn onFree(_: auto, socket_id: u64): bool;
    fn removeSocket(_: auto, socket_id: u64, next_res: ProxyConnectResponse): u64;
    fn findSocket(_: auto, socket_id: u64): (&mut TunnelSocket)?;
}

export fn httpOverHttp(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;
export fn httpsOverHttp(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;
export fn httpOverHttps(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;
export fn httpsOverHttps(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;
