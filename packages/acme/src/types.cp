// ============================================================================
// packages/acme/src/types.cp — RFC 8555 ACME v2 Protocol Types & JSON Parsers
// Pure-CP zero-FFI protocol constants, errors, enums, structs, and lightweight
// RFC 8555 JSON field extraction helpers.
// ============================================================================

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

// ----------------------------------------------------------------------------
// Standard ACME v2 Directory URLs
// ----------------------------------------------------------------------------

pub const LETS_ENCRYPT_PROD_DIRECTORY: []const u8 = "https://acme-v02.api.letsencrypt.org/directory";
pub const LETS_ENCRYPT_STAGING_DIRECTORY: []const u8 = "https://acme-staging-v02.api.letsencrypt.org/directory";
pub const ZEROSSL_PROD_DIRECTORY: []const u8 = "https://acme.zerossl.com/v2/DV90";

// ----------------------------------------------------------------------------
// Protocol Error Set
// ----------------------------------------------------------------------------

pub err AcmeError {
    OutOfMemory,
    InvalidDomain,
    InvalidToken,
    InvalidResponse,
    MissingNonce,
    BadNonceExhausted,
    ChallengeFailed,
    OrderInvalid,
    Timeout,
    TransportFailed,
    PemParseFailed,
    TooManyDomains,
}

// ----------------------------------------------------------------------------
// RFC 8555 Status & Challenge Enums
// ----------------------------------------------------------------------------

pub enum AcmeOrderStatus {
    Pending,
    Ready,
    Processing,
    Valid,
    Invalid,
}

pub fn parseOrderStatus(s: []const u8): AcmeOrderStatus? {
    if (std.mem.eql(u8, s, "pending")) return AcmeOrderStatus.Pending;
    if (std.mem.eql(u8, s, "ready")) return AcmeOrderStatus.Ready;
    if (std.mem.eql(u8, s, "processing")) return AcmeOrderStatus.Processing;
    if (std.mem.eql(u8, s, "valid")) return AcmeOrderStatus.Valid;
    if (std.mem.eql(u8, s, "invalid")) return AcmeOrderStatus.Invalid;
    return null;
}

pub fn orderStatusName(status: AcmeOrderStatus): []const u8 {
    return switch (status) {
        .Pending => "pending",
        .Ready => "ready",
        .Processing => "processing",
        .Valid => "valid",
        .Invalid => "invalid",
    };
}

pub enum AcmeAuthzStatus {
    Pending,
    Valid,
    Invalid,
    Deactivated,
    Expired,
    Revoked,
}

pub fn parseAuthzStatus(s: []const u8): AcmeAuthzStatus? {
    if (std.mem.eql(u8, s, "pending")) return AcmeAuthzStatus.Pending;
    if (std.mem.eql(u8, s, "valid")) return AcmeAuthzStatus.Valid;
    if (std.mem.eql(u8, s, "invalid")) return AcmeAuthzStatus.Invalid;
    if (std.mem.eql(u8, s, "deactivated")) return AcmeAuthzStatus.Deactivated;
    if (std.mem.eql(u8, s, "expired")) return AcmeAuthzStatus.Expired;
    if (std.mem.eql(u8, s, "revoked")) return AcmeAuthzStatus.Revoked;
    return null;
}

pub fn authzStatusName(status: AcmeAuthzStatus): []const u8 {
    return switch (status) {
        .Pending => "pending",
        .Valid => "valid",
        .Invalid => "invalid",
        .Deactivated => "deactivated",
        .Expired => "expired",
        .Revoked => "revoked",
    };
}

pub enum AcmeChallengeType {
    Http01,
    Dns01,
    TlsAlpn01,
}

pub fn challengeTypeName(kind: AcmeChallengeType): []const u8 {
    return switch (kind) {
        .Http01 => "http-01",
        .Dns01 => "dns-01",
        .TlsAlpn01 => "tls-alpn-01",
    };
}

pub fn parseChallengeType(s: []const u8): AcmeChallengeType? {
    if (std.mem.eql(u8, s, "http-01")) return AcmeChallengeType.Http01;
    if (std.mem.eql(u8, s, "dns-01")) return AcmeChallengeType.Dns01;
    if (std.mem.eql(u8, s, "tls-alpn-01")) return AcmeChallengeType.TlsAlpn01;
    return null;
}

// ----------------------------------------------------------------------------
// Internal Allocation & Lightweight JSON Scanning Helpers
// ----------------------------------------------------------------------------

fn dupeSlice(alloc: std.mem.Allocator, src: []const u8): []u8 ! AcmeError {
    if (src.len == 0) return [];
    let ob = OwnedBytes.fromSlice(alloc, src) catch return AcmeError.OutOfMemory;
    return ob.toOwnedSlice() catch return AcmeError.OutOfMemory;
}

fn freeOwnedSlice(alloc: std.mem.Allocator, buf: []u8) {
    if (buf.len > 0) {
        unsafe { alloc.free(buf); }
    }
}

fn freeStringList(alloc: std.mem.Allocator, items: [][]u8) {
    for (item of items) {
        freeOwnedSlice(alloc, item);
    }
    if (items.len > 0) {
        unsafe { alloc.free(items); }
    }
}

fn skipWs(src: []const u8, start: usize): usize {
    let i = start;
    while (i < src.len) {
        const c = src[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            i += 1;
        } else {
            break;
        }
    }
    return i;
}

fn skipJsonString(src: []const u8, start: usize): usize? {
    if (start >= src.len || src[start] != '"') return null;
    let i = start + 1;
    while (i < src.len) {
        const c = src[i];
        if (c == '\\') {
            if (i + 1 >= src.len) return null;
            i += 2;
        } else if (c == '"') {
            return i + 1;
        } else {
            i += 1;
        }
    }
    return null;
}

fn skipJsonValue(src: []const u8, start: usize): usize? {
    let i = skipWs(src, start);
    if (i >= src.len) return null;

    const first = src[i];
    if (first == '"') {
        return skipJsonString(src, i);
    }
    if (first == '{' || first == '[') {
        let depth: usize = 0;
        while (i < src.len) {
            const c = src[i];
            if (c == '"') {
                const next = skipJsonString(src, i) orelse return null;
                i = next;
                continue;
            }
            if (c == '{' || c == '[') {
                depth += 1;
            } else if (c == '}' || c == ']') {
                if (depth == 0) return null;
                depth -= 1;
                if (depth == 0) return i + 1;
            }
            i += 1;
        }
        return null;
    }

    // Primitive: number, true, false, null
    while (i < src.len) {
        const c = src[i];
        if (c == ',' || c == '}' || c == ']' || c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            break;
        }
        i += 1;
    }
    return i;
}

struct ParsedJsonString {
    value: []u8;
    next_pos: usize;
}

fn decodeJsonStringAlloc(alloc: std.mem.Allocator, src: []const u8, start: usize): ParsedJsonString ! AcmeError {
    if (start >= src.len || src[start] != '"') return AcmeError.InvalidResponse;
    let out = OwnedBytes.init(alloc);

    let i = start + 1;
    while (i < src.len) {
        const c = src[i];
        if (c == '"') {
            const owned = out.toOwnedSlice() catch return AcmeError.OutOfMemory;
            return ParsedJsonString{
                value: owned,
                next_pos: i + 1,
            };
        }
        if (c == '\\') {
            if (i + 1 >= src.len) return AcmeError.InvalidResponse;
            const esc = src[i + 1];
            const decoded: u8 = switch (esc) {
                '"' => '"',
                '\\' => '\\',
                '/' => '/',
                'b' => 0x08,
                'f' => 0x0c,
                'n' => '\n',
                'r' => '\r',
                't' => '\t',
                else => esc,
            };
            out.appendByte(decoded) catch return AcmeError.OutOfMemory;
            i += 2;
        } else {
            out.appendByte(c) catch return AcmeError.OutOfMemory;
            i += 1;
        }
    }
    return AcmeError.InvalidResponse;
}

// Finds the value start offset for a top-level key inside a JSON object.
fn findTopLevelObjectField(json: []const u8, key: []const u8): usize? {
    let i = skipWs(json, 0);
    if (i >= json.len || json[i] != '{') return null;
    i += 1;

    while (i < json.len) {
        i = skipWs(json, i);
        if (i >= json.len) return null;
        if (json[i] == '}') return null;
        if (json[i] == ',') {
            i += 1;
            continue;
        }
        if (json[i] != '"') return null;

        const key_end = skipJsonString(json, i) orelse return null;
        const raw_key = json[(i + 1)..(key_end - 1)];
        i = skipWs(json, key_end);
        if (i >= json.len || json[i] != ':') return null;
        i = skipWs(json, i + 1);
        if (i >= json.len) return null;

        if (std.mem.eql(u8, raw_key, key)) {
            return i;
        }
        const val_end = skipJsonValue(json, i) orelse return null;
        i = val_end;
    }
    return null;
}

pub fn extractJsonStringAlloc(alloc: std.mem.Allocator, json: []const u8, key: []const u8): ([]u8)? ! AcmeError {
    const val_pos = findTopLevelObjectField(json, key) orelse return null;
    if (val_pos >= json.len || json[val_pos] != '"') return null;
    const parsed = decodeJsonStringAlloc(alloc, json, val_pos)?;
    return parsed.value;
}

pub fn extractJsonStringArrayAlloc(alloc: std.mem.Allocator, json: []const u8, key: []const u8): [][]u8 ! AcmeError {
    const val_pos = findTopLevelObjectField(json, key) orelse return [];
    if (val_pos >= json.len || json[val_pos] != '[') return AcmeError.InvalidResponse;

    let list = ManagedVec<[]u8>.init(alloc);
    errdefer {
        for (item of list.items) {
            freeOwnedSlice(alloc, item);
        }
    }

    let i = val_pos + 1;
    while (i < json.len) {
        i = skipWs(json, i);
        if (i >= json.len) return AcmeError.InvalidResponse;
        if (json[i] == ']') {
            if (list.length() == 0) return [];
            const owned = unsafe { alloc.alloc([]u8, list.length()) } catch return AcmeError.OutOfMemory;
            @memcpy(owned, list.items);
            return owned;
        }
        if (json[i] == ',') {
            i += 1;
            continue;
        }
        if (json[i] != '"') {
            const next = skipJsonValue(json, i) orelse return AcmeError.InvalidResponse;
            i = next;
            continue;
        }
        const parsed = decodeJsonStringAlloc(alloc, json, i)?;
        list.push(parsed.value) catch {
            freeOwnedSlice(alloc, parsed.value);
            return AcmeError.OutOfMemory;
        };
        i = parsed.next_pos;
    }
    return AcmeError.InvalidResponse;
}

pub fn isBadNonceErrorJson(json: []const u8): bool {
    return std.mem.indexOf(u8, json, "urn:ietf:params:acme:error:badNonce") != null;
}

// ----------------------------------------------------------------------------
// RFC 8555 Data Structures
// ----------------------------------------------------------------------------

pub struct AcmeDirectory {
    pub new_nonce: []u8 = [];
    pub new_account: []u8 = [];
    pub new_order: []u8 = [];
    pub revoke_cert: []u8 = [];
    pub key_change: []u8 = [];

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeOwnedSlice(alloc, _.new_nonce);
        freeOwnedSlice(alloc, _.new_account);
        freeOwnedSlice(alloc, _.new_order);
        freeOwnedSlice(alloc, _.revoke_cert);
        freeOwnedSlice(alloc, _.key_change);
        _.new_nonce = [];
        _.new_account = [];
        _.new_order = [];
        _.revoke_cert = [];
        _.key_change = [];
    }

    pub static fn parseDirectoryJson(alloc: std.mem.Allocator, json: []const u8): AcmeDirectory ! AcmeError {
        let dir = AcmeDirectory{};
        errdefer dir.deinit(alloc);

        const new_nonce_opt = extractJsonStringAlloc(alloc, json, "newNonce")?;
        dir.new_nonce = new_nonce_opt ?? return AcmeError.InvalidResponse;

        const new_account_opt = extractJsonStringAlloc(alloc, json, "newAccount")?;
        dir.new_account = new_account_opt ?? return AcmeError.InvalidResponse;

        const new_order_opt = extractJsonStringAlloc(alloc, json, "newOrder")?;
        dir.new_order = new_order_opt ?? return AcmeError.InvalidResponse;

        const revoke_opt = extractJsonStringAlloc(alloc, json, "revokeCert")?;
        if (revoke_cert := revoke_opt) {
            dir.revoke_cert = revoke_cert;
        }
        const key_change_opt = extractJsonStringAlloc(alloc, json, "keyChange")?;
        if (key_change := key_change_opt) {
            dir.key_change = key_change;
        }

        if (dir.new_nonce.len == 0 || dir.new_account.len == 0 || dir.new_order.len == 0) {
            return AcmeError.InvalidResponse;
        }
        return dir;
    }
}

pub fn parseDirectoryJson(alloc: std.mem.Allocator, json: []const u8): AcmeDirectory ! AcmeError {
    return AcmeDirectory.parseDirectoryJson(alloc, json);
}

pub struct AcmeChallengeSpec {
    pub kind: AcmeChallengeType = AcmeChallengeType.Http01;
    pub url: []u8 = [];
    pub token: []u8 = [];
    pub status: AcmeAuthzStatus = AcmeAuthzStatus.Pending;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeOwnedSlice(alloc, _.url);
        freeOwnedSlice(alloc, _.token);
        _.url = [];
        _.token = [];
    }
}

pub struct AcmeOrderResponse {
    pub status: AcmeOrderStatus = AcmeOrderStatus.Pending;
    pub order_url: []u8 = [];
    pub finalize_url: []u8 = [];
    pub certificate_url: []u8 = [];
    pub authz_urls: [][]u8 = [];

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeOwnedSlice(alloc, _.order_url);
        freeOwnedSlice(alloc, _.finalize_url);
        freeOwnedSlice(alloc, _.certificate_url);
        freeStringList(alloc, _.authz_urls);
        _.order_url = [];
        _.finalize_url = [];
        _.certificate_url = [];
        _.authz_urls = [];
    }

    pub static fn parseJson(
        alloc: std.mem.Allocator,
        json: []const u8,
        order_url: []const u8,
    ): AcmeOrderResponse ! AcmeError {
        let resp = AcmeOrderResponse{};
        errdefer resp.deinit(alloc);

        const status_opt = extractJsonStringAlloc(alloc, json, "status")?;
        const status_str = status_opt ?? return AcmeError.InvalidResponse;
        defer freeOwnedSlice(alloc, status_str);

        resp.status = parseOrderStatus(status_str) ?? return AcmeError.InvalidResponse;
        resp.order_url = dupeSlice(alloc, order_url)?;

        const finalize_opt = extractJsonStringAlloc(alloc, json, "finalize")?;
        if (finalize_url := finalize_opt) {
            resp.finalize_url = finalize_url;
        }
        const cert_opt = extractJsonStringAlloc(alloc, json, "certificate")?;
        if (cert_url := cert_opt) {
            resp.certificate_url = cert_url;
        }
        resp.authz_urls = extractJsonStringArrayAlloc(alloc, json, "authorizations")?;
        return resp;
    }
}

pub fn parseOrderResponseJson(
    alloc: std.mem.Allocator,
    json: []const u8,
    order_url: []const u8,
): AcmeOrderResponse ! AcmeError {
    return AcmeOrderResponse.parseJson(alloc, json, order_url);
}

pub fn extractAuthzStatusFromJson(alloc: std.mem.Allocator, json: []const u8): AcmeAuthzStatus ! AcmeError {
    const status_opt = extractJsonStringAlloc(alloc, json, "status")?;
    const status_str = status_opt ?? return AcmeError.InvalidResponse;
    defer freeOwnedSlice(alloc, status_str);
    return parseAuthzStatus(status_str) ?? return AcmeError.InvalidResponse;
}

pub fn extractChallengeFromAuthzJson(
    alloc: std.mem.Allocator,
    json: []const u8,
    wanted_kind: AcmeChallengeType,
): AcmeChallengeSpec ! AcmeError {
    const arr_pos = findTopLevelObjectField(json, "challenges") ?? return AcmeError.InvalidResponse;
    if (arr_pos >= json.len || json[arr_pos] != '[') return AcmeError.InvalidResponse;

    const wanted_name = challengeTypeName(wanted_kind);
    let i = arr_pos + 1;
    while (i < json.len) {
        i = skipWs(json, i);
        if (i >= json.len) return AcmeError.InvalidResponse;
        if (json[i] == ']') break;
        if (json[i] == ',') {
            i += 1;
            continue;
        }
        if (json[i] != '{') {
            const next = skipJsonValue(json, i) ?? return AcmeError.InvalidResponse;
            i = next;
            continue;
        }

        const obj_end = skipJsonValue(json, i) ?? return AcmeError.InvalidResponse;
        const obj_slice = json[i..obj_end];
        i = obj_end;

        const kind_opt = extractJsonStringAlloc(alloc, obj_slice, "type")?;
        const kind_str = kind_opt ?? continue;
        defer freeOwnedSlice(alloc, kind_str);
        if (!std.mem.eql(u8, kind_str, wanted_name)) continue;

        let spec = AcmeChallengeSpec{ kind: wanted_kind };
        errdefer spec.deinit(alloc);

        const url_opt = extractJsonStringAlloc(alloc, obj_slice, "url")?;
        spec.url = url_opt ?? return AcmeError.InvalidResponse;

        const token_opt = extractJsonStringAlloc(alloc, obj_slice, "token")?;
        spec.token = token_opt ?? return AcmeError.InvalidResponse;

        const st_opt = extractJsonStringAlloc(alloc, obj_slice, "status")?;
        if (st_str := st_opt) {
            defer freeOwnedSlice(alloc, st_str);
            spec.status = parseAuthzStatus(st_str) ?? AcmeAuthzStatus.Pending;
        }
        return spec;
    }
    return AcmeError.ChallengeFailed;
}

pub struct CertBundle {
    pub domain: []u8 = [];
    pub cert_pem: []u8 = [];
    pub key_pem: []u8 = [];
    pub issued_at_unix: u64 = 0;
    pub not_after_unix: u64 = 0;
    pub serial_hex: []u8 = [];

    pub fn isDueForRenewal(now_unix: u64, renew_before_secs: u64): bool {
        if (_.not_after_unix == 0 || now_unix >= _.not_after_unix) {
            return true;
        }
        return (_.not_after_unix - now_unix) <= renew_before_secs;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeOwnedSlice(alloc, _.domain);
        freeOwnedSlice(alloc, _.cert_pem);
        freeOwnedSlice(alloc, _.key_pem);
        freeOwnedSlice(alloc, _.serial_hex);
        _.domain = [];
        _.cert_pem = [];
        _.key_pem = [];
        _.serial_hex = [];
    }
}

pub struct RenewalPolicy {
    pub renew_before_secs: u64 = 30 * 86400;
    pub max_retries: u32 = 5;
    pub initial_backoff_ms: u64 = 1000;
    pub max_backoff_ms: u64 = 300000;
    pub bad_nonce_max_retries: u32 = 3;
}
