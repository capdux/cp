// Type definitions for CP

export error WebPushError { InvalidEndpoint, InvalidSubscription, InvalidVapidSubject, InvalidTtl, PayloadTooLarge, CryptoFailed, OutOfMemory }

export enum PushUrgency {
    VeryLow,
    Low,
    Normal,
    High
}

export class PushSubscription {
    endpoint: &[]u8,
    p256dh_b64url: &[]u8,
    auth_b64url: &[]u8,
}

export class VapidDetails {
    subject: &[]u8,
    public_key_b64url: &[]u8,
    private_key_b64url: &[]u8,
    expiration_sec: i64,
}

export fn isJsonWs(c: u8): bool;
export fn isHexDigit(c: u8): bool;
export fn isBase64UrlChar(c: u8): bool;
export fn isValidBase64Url(s: &[]u8): bool;
export fn hasControlOrCrlf(s: &[]u8): bool;
export fn isValidHttpsUrl(url: &[]u8): bool;
export fn validateVapidSubject(subject: &[]u8): bool;
export fn extractOrigin(endpoint: &[]u8): !&[]u8;
export fn validatePayloadSize(payload: &[]u8): !void;
export class JsonCursor {
    src: &[]u8,
    pos: usize,
    fn skipWs(_: auto);
    fn peek(): u8?;
    fn parseStringSlice(_: auto): !&[]u8;
    fn skipValue(_: auto, depth: usize): !void;
}

export fn parseKeysObject(cur: &mut JsonCursor, sub: &mut PushSubscription): !void;
export fn parseSubscriptionJson(json: &[]u8): !PushSubscription;
export fn base64UrlEncode(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn appendSlice(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: &[]u8): !void;
export fn appendByte(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, b: u8): !void;
export fn appendJsonEscaped(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: &[]u8): !void;
export fn appendI64(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: i64): !void;
export fn buildVapidJwtUnsigned(alloc: std.mem.Allocator, audience: &[]u8, subject: &[]u8, exp_sec: i64): ![]u8;
export fn buildVapidAuthHeader(alloc: std.mem.Allocator, jwt_signed: &[]u8, public_key_b64url: &[]u8): ![]u8;
export fn buildPushRequestHeaders(alloc: std.mem.Allocator, sub: PushSubscription, vapid_auth_header: &[]u8, ttl_sec: i64, urgency: PushUrgency, topic: &[]u8, content_encoding: &[]u8): ![]u8;
