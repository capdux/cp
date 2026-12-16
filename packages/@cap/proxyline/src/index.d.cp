// Type definitions for CP

export error ProxyError { HostNotAllowed, InvalidUrl, InvalidFrame, TokenPlaceholderNotFound, ConnectFormatError, OutOfMemory }

export fn asciiLower(c: u8): u8;
export fn asciiEqlIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn isAlphaNum(c: u8): bool;
export fn isValidHostnameSyntax(host: &[]u8): bool;
export fn isNumericOrIpLiteral(host: &[]u8): bool;
export class AllowlistPolicy {
    entries: [64]&[]u8,
    count: usize,
    allow_subdomains: bool,
    fn init(): AllowlistPolicy;
    fn initStrictCloud(): AllowlistPolicy;
    fn initEmpty(): AllowlistPolicy;
    fn addHost(_: auto, host: &[]u8): bool;
    fn isHostAllowed(host: &[]u8): bool;
    fn enforceHost(host: &[]u8): !void;
    fn extractAndCheckUrl(url: &[]u8): !&[]u8;
}

export fn containsHeaderBreak(s: &[]u8): bool;
export fn injectLocalSecret(alloc: std.mem.Allocator, header_value: &[]u8, placeholder: &[]u8, real_secret: &[]u8): ![]u8;
export fn appendU64(out: &mut std.ArrayList(u8), alloc: std.mem.Allocator, val: u64): !void;
export fn buildHttpConnectRequest(alloc: std.mem.Allocator, target_host: &[]u8, target_port: u16, proxy_auth_b64: &[]u8): ![]u8;
export fn parseHttpConnectResponseStatus(resp: &[]u8): !u16;
export enum RelayFrameKind {
    LlmFetch,
    SseChunk,
    FetchDone,
    FetchError,
    Heartbeat,
    RegisterEdge
}

export fn relayFrameKindToStr(kind: RelayFrameKind): &[]u8;
export fn parseRelayFrameKind(s: &[]u8): !RelayFrameKind;
export class RelayFrame {
    kind: RelayFrameKind,
    request_id: &[]u8,
    tenant_id: &[]u8,
    url: &[]u8,
    method: &[]u8,
    payload: &[]u8,
    status_code: u16,
}

export fn hexCharLower(nibble: u8): u8;
export fn appendJsonEscapedString(out: &mut std.ArrayList(u8), alloc: std.mem.Allocator, s: &[]u8): !void;
export fn encodeRelayFrameJson(alloc: std.mem.Allocator, frame: RelayFrame): ![]u8;
export fn isJsonWs(c: u8): bool;
export fn isHexDigit(c: u8): bool;
export class JsonCursor {
    src: &[]u8,
    pos: usize,
    fn skipWs(_: auto);
    fn peek(): u8?;
    fn parseStringSlice(_: auto): !&[]u8;
    fn parseU16(_: auto): !u16;
    fn skipValue(_: auto, depth: u8): !void;
}

export fn decodeRelayFrameJson(json: &[]u8): !RelayFrame;
