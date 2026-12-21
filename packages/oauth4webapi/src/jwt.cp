const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase, startsWith, strEq, trim } from "cap:ascii";
import { OAuthError } from "./errors.cp";
import { AuthorizationServer, Client } from "./types.cp";
import { Jwk, JwsAlg, b64uDecode, parseJwsAlg, verifyJwtHmac } from "./crypto_utils.cp";

pub struct JwtHeader {
    pub alg: []u8,
    pub typ: ([]u8)? = null,
    pub kid: ([]u8)? = null,
    pub crit: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.alg); }
        if (t := _.typ) unsafe { allocator.free(t); }
        if (k := _.kid) unsafe { allocator.free(k); }
    }
}

pub struct JwtClaims {
    pub iss: ([]u8)? = null,
    pub sub: ([]u8)? = null,
    pub aud: std.ArrayList([]u8) = .empty,
    pub azp: ([]u8)? = null,
    pub nonce: ([]u8)? = null,
    pub jti: ([]u8)? = null,
    pub client_id: ([]u8)? = null,
    pub scope: ([]u8)? = null,
    pub at_hash: ([]u8)? = null,
    pub c_hash: ([]u8)? = null,
    pub s_hash: ([]u8)? = null,
    pub exp: i64? = null,
    pub nbf: i64? = null,
    pub iat: i64? = null,
    pub auth_time: i64? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (v := _.iss) unsafe { allocator.free(v); }
        if (v := _.sub) unsafe { allocator.free(v); }
        for (a of _.aud.items) unsafe { allocator.free(a); }
        _.aud.deinit(allocator);
        if (v := _.azp) unsafe { allocator.free(v); }
        if (v := _.nonce) unsafe { allocator.free(v); }
        if (v := _.jti) unsafe { allocator.free(v); }
        if (v := _.client_id) unsafe { allocator.free(v); }
        if (v := _.scope) unsafe { allocator.free(v); }
        if (v := _.at_hash) unsafe { allocator.free(v); }
        if (v := _.c_hash) unsafe { allocator.free(v); }
        if (v := _.s_hash) unsafe { allocator.free(v); }
    }
}

pub struct ParsedJwt {
    pub header: JwtHeader,
    pub claims: JwtClaims,
    pub signing_input: []u8,
    pub signature_b64u: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.header.deinit(allocator);
        _.claims.deinit(allocator);
        unsafe { allocator.free(_.signing_input); }
        unsafe { allocator.free(_.signature_b64u); }
    }
}

pub fn normalizeTyp(allocator: std.mem.Allocator, raw_typ: []const u8): ![]u8 {
    let s = trim(raw_typ);
    if (s.len >= 12 && eqIgnoreCase(s[0..12], "application/")) {
        s = s[12..];
    }
    let out = try unsafe { allocator.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        out[i] = if (c >= 'A' && c <= 'Z') c + 32 else c;
        i += 1;
    }
    return out;
}

// Lightweight JSON field extractors for flat JWT headers/claims objects
pub fn jsonExtractString(allocator: std.mem.Allocator, json: []const u8, field: []const u8): !([]u8)? {
    const needle = try std.fmt.allocPrint(allocator, "\"{s}\"", .{field});
    defer { unsafe { allocator.free(needle); } }
    let pos: usize = 0;
    while (pos < json.len) {
        const found = std.mem.indexOf(u8, json[pos..], needle) orelse return null;
        let scan = pos + found + needle.len;
        while (scan < json.len && (json[scan] == ' ' || json[scan] == '\t' || json[scan] == '\r' || json[scan] == '\n')) scan += 1;
        if (scan < json.len && json[scan] == ':') {
            scan += 1;
            while (scan < json.len && (json[scan] == ' ' || json[scan] == '\t' || json[scan] == '\r' || json[scan] == '\n')) scan += 1;
            if (scan < json.len && json[scan] == '"') {
                scan += 1;
                let out = OwnedBytes.init(allocator);
                while (scan < json.len && json[scan] != '"') {
                    if (json[scan] == '\\' && scan + 1 < json.len) {
                        scan += 1;
                        const esc = json[scan];
                        switch (esc) {
                            'n' => try out.appendByte('\n'),
                            'r' => try out.appendByte('\r'),
                            't' => try out.appendByte('\t'),
                            else => try out.appendByte(esc),
                        }
                    } else {
                        try out.appendByte(json[scan]);
                    }
                    scan += 1;
                }
                return try out.toOwnedSlice();
            }
            return null;
        }
        pos = pos + found + needle.len;
    }
    return null;
}

pub fn jsonExtractInt(allocator: std.mem.Allocator, json: []const u8, field: []const u8): !i64? {
    const needle = try std.fmt.allocPrint(allocator, "\"{s}\"", .{field});
    defer { unsafe { allocator.free(needle); } }
    let pos: usize = 0;
    while (pos < json.len) {
        const found = std.mem.indexOf(u8, json[pos..], needle) orelse return null;
        let scan = pos + found + needle.len;
        while (scan < json.len && (json[scan] == ' ' || json[scan] == '\t' || json[scan] == '\r' || json[scan] == '\n')) scan += 1;
        if (scan < json.len && json[scan] == ':') {
            scan += 1;
            while (scan < json.len && (json[scan] == ' ' || json[scan] == '\t' || json[scan] == '\r' || json[scan] == '\n')) scan += 1;
            const start = scan;
            if (scan < json.len && json[scan] == '-') scan += 1;
            while (scan < json.len && json[scan] >= '0' && json[scan] <= '9') scan += 1;
            if (scan > start) {
                return std.fmt.parseInt(i64, json[start..scan], 10) catch null;
            }
            return null;
        }
        pos = pos + found + needle.len;
    }
    return null;
}

pub fn jsonExtractBool(allocator: std.mem.Allocator, json: []const u8, field: []const u8): !bool? {
    const needle = try std.fmt.allocPrint(allocator, "\"{s}\"", .{field});
    defer { unsafe { allocator.free(needle); } }
    let pos: usize = 0;
    while (pos < json.len) {
        const found = std.mem.indexOf(u8, json[pos..], needle) orelse return null;
        let scan = pos + found + needle.len;
        while (scan < json.len && (json[scan] == ' ' || json[scan] == '\t' || json[scan] == '\r' || json[scan] == '\n')) scan += 1;
        if (scan < json.len && json[scan] == ':') {
            scan += 1;
            while (scan < json.len && (json[scan] == ' ' || json[scan] == '\t' || json[scan] == '\r' || json[scan] == '\n')) scan += 1;
            if (startsWith(json[scan..], "true")) return true;
            if (startsWith(json[scan..], "false")) return false;
            return null;
        }
        pos = pos + found + needle.len;
    }
    return null;
}

fn extractAudList(allocator: std.mem.Allocator, json: []const u8, out: *std.ArrayList([]u8)): !void {
    if (single := try jsonExtractString(allocator, json, "aud")) {
        try out.append(allocator, single);
        return;
    }
    const needle = "\"aud\"";
    const found = std.mem.indexOf(u8, json, needle) orelse return;
    let scan = found + needle.len;
    while (scan < json.len && json[scan] != '[' && json[scan] != '}') scan += 1;
    if (scan >= json.len || json[scan] != '[') return;
    scan += 1;
    while (scan < json.len && json[scan] != ']') {
        if (json[scan] == '"') {
            scan += 1;
            const s_start = scan;
            while (scan < json.len && json[scan] != '"') scan += 1;
            try out.append(allocator, try unsafe { allocator.dupe(u8, json[s_start..scan]) });
            if (scan < json.len) scan += 1;
        } else {
            scan += 1;
        }
    }
}

pub fn parseJwtCompact(allocator: std.mem.Allocator, compact: []const u8): !ParsedJwt {
    const dot1 = std.mem.indexOfScalar(u8, compact, '.') orelse return error.ParseError;
    const rest = compact[dot1 + 1 ..];
    const dot2_rel = std.mem.indexOfScalar(u8, rest, '.') orelse return error.ParseError;
    const dot2 = dot1 + 1 + dot2_rel;
    // Reject 5-part JWE or extra dots
    if (std.mem.indexOfScalar(u8, compact[dot2 + 1 ..], '.') != null) return error.ParseError;

    const header_json = try b64uDecode(allocator, compact[0..dot1]);
    defer { unsafe { allocator.free(header_json); } }
    const payload_json = try b64uDecode(allocator, compact[dot1 + 1 .. dot2]);
    defer { unsafe { allocator.free(payload_json); } }

    const alg = (try jsonExtractString(allocator, header_json, "alg")) orelse return error.InvalidResponse;
    let header = JwtHeader{
        alg: alg,
        typ: try jsonExtractString(allocator, header_json, "typ"),
        kid: try jsonExtractString(allocator, header_json, "kid"),
        crit: std.mem.indexOf(u8, header_json, "\"crit\"") != null,
    };
    errdefer header.deinit(allocator);

    let claims = JwtClaims{
        iss: try jsonExtractString(allocator, payload_json, "iss"),
        sub: try jsonExtractString(allocator, payload_json, "sub"),
        azp: try jsonExtractString(allocator, payload_json, "azp"),
        nonce: try jsonExtractString(allocator, payload_json, "nonce"),
        jti: try jsonExtractString(allocator, payload_json, "jti"),
        client_id: try jsonExtractString(allocator, payload_json, "client_id"),
        scope: try jsonExtractString(allocator, payload_json, "scope"),
        at_hash: try jsonExtractString(allocator, payload_json, "at_hash"),
        c_hash: try jsonExtractString(allocator, payload_json, "c_hash"),
        s_hash: try jsonExtractString(allocator, payload_json, "s_hash"),
        exp: try jsonExtractInt(allocator, payload_json, "exp"),
        nbf: try jsonExtractInt(allocator, payload_json, "nbf"),
        iat: try jsonExtractInt(allocator, payload_json, "iat"),
        auth_time: try jsonExtractInt(allocator, payload_json, "auth_time"),
    };
    errdefer claims.deinit(allocator);
    try extractAudList(allocator, payload_json, *claims.aud);

    return ParsedJwt{
        header: header,
        claims: claims,
        signing_input: try unsafe { allocator.dupe(u8, compact[0..dot2]) },
        signature_b64u: try unsafe { allocator.dupe(u8, compact[dot2 + 1 ..]) },
    };
}

pub fn validateJwtTimestamps(claims: JwtClaims, now_epoch: i64, clock_skew: i64, clock_tolerance: i64): !void {
    const adjusted_now = now_epoch + clock_skew;
    if (exp := claims.exp) {
        if (exp <= adjusted_now - clock_tolerance) return error.JwtTimestampCheckFailed;
    }
    if (nbf := claims.nbf) {
        if (nbf > adjusted_now + clock_tolerance) return error.JwtTimestampCheckFailed;
    }
    if (iat := claims.iat) {
        if (iat > adjusted_now + clock_tolerance) return error.JwtTimestampCheckFailed;
    }
}

pub fn validateIssuer(server: AuthorizationServer, claims: JwtClaims): !void {
    const iss = claims.iss orelse return error.JwtClaimComparisonFailed;
    if (!strEq(iss, server.issuer)) return error.JwtClaimComparisonFailed;
}

pub fn validateAudience(expected: []const u8, claims: JwtClaims): !void {
    if (claims.aud.items.len == 0) return error.JwtClaimComparisonFailed;
    for (a of claims.aud.items) {
        if (strEq(a, expected)) return;
    }
    return error.JwtClaimComparisonFailed;
}

pub fn checkJwtType(allocator: std.mem.Allocator, expected: []const u8, header: JwtHeader): !void {
    const raw_typ = header.typ orelse return error.JwtClaimComparisonFailed;
    const norm_actual = try normalizeTyp(allocator, raw_typ);
    defer { unsafe { allocator.free(norm_actual); } }
    const norm_expected = try normalizeTyp(allocator, expected);
    defer { unsafe { allocator.free(norm_expected); } }
    if (!strEq(norm_actual, norm_expected)) return error.JwtClaimComparisonFailed;
}

pub fn validateIdTokenNonce(claims: JwtClaims, expected_nonce: ([]const u8)?, expect_no_nonce: bool): !void {
    if (expect_no_nonce) {
        if (claims.nonce != null) return error.InvalidNonce;
        return;
    }
    if (exp := expected_nonce) {
        const actual = claims.nonce orelse return error.InvalidNonce;
        if (!strEq(actual, exp)) return error.InvalidNonce;
    }
}

pub fn validateIdTokenAuthorizedParty(client: Client, claims: JwtClaims): !void {
    if (claims.aud.items.len > 1) {
        const azp = claims.azp orelse return error.JwtClaimComparisonFailed;
        if (!strEq(azp, client.client_id)) return error.JwtClaimComparisonFailed;
    } else if (azp := claims.azp) {
        if (!strEq(azp, client.client_id)) return error.JwtClaimComparisonFailed;
    }
}

pub fn validateIdTokenAuthTime(client: Client, claims: JwtClaims, max_age: i64?, now_epoch: i64): !void {
    const effective_max_age = max_age orelse client.default_max_age;
    if (effective_max_age != null || client.require_auth_time) {
        const auth_time = claims.auth_time orelse return error.JwtClaimComparisonFailed;
        if (ma := effective_max_age) {
            const adjusted_now = now_epoch + client.clock_skew;
            if (auth_time + ma < adjusted_now - client.clock_tolerance) {
                return error.JwtTimestampCheckFailed;
            }
        }
    }
}

pub fn validateIdTokenClaims(
    server: AuthorizationServer,
    client: Client,
    claims: JwtClaims,
    expected_nonce: ([]const u8)?,
    expect_no_nonce: bool,
    max_age: i64?,
    now_epoch: i64,
): !void {
    if (claims.sub == null || claims.exp == null || claims.iat == null) {
        return error.JwtClaimComparisonFailed;
    }
    try validateIssuer(server, claims);
    try validateAudience(client.client_id, claims);
    try validateIdTokenAuthorizedParty(client, claims);
    try validateJwtTimestamps(claims, now_epoch, client.clock_skew, client.clock_tolerance);
    try validateIdTokenNonce(claims, expected_nonce, expect_no_nonce);
    try validateIdTokenAuthTime(client, claims, max_age, now_epoch);
}

pub fn validateJwtAccessToken(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    compact_jwt: []const u8,
    expected_audience: []const u8,
    hmac_secret: ([]const u8)?,
    now_epoch: i64,
    clock_tolerance: i64,
): !ParsedJwt {
    let parsed = try parseJwtCompact(allocator, compact_jwt);
    errdefer parsed.deinit(allocator);

    try checkJwtType(allocator, "at+jwt", parsed.header);
    if (secret := hmac_secret) {
        const alg = parseJwsAlg(parsed.header.alg) orelse return error.UnsupportedOperation;
        const ok = try verifyJwtHmac(allocator, alg, parsed.signing_input, parsed.signature_b64u, secret);
        if (!ok) return error.InvalidSignature;
    }
    if (parsed.claims.sub == null || parsed.claims.client_id == null || parsed.claims.exp == null || parsed.claims.iat == null || parsed.claims.jti == null) {
        return error.JwtClaimComparisonFailed;
    }
    try validateIssuer(server, parsed.claims);
    try validateAudience(expected_audience, parsed.claims);
    try validateJwtTimestamps(parsed.claims, now_epoch, 0, clock_tolerance);
    return parsed;
}

pub struct JwksCache {
    pub keys: std.ArrayList(Jwk) = .empty,
    pub updated_at: i64 = 0,
    pub ttl_seconds: i64 = 300,

    pub static fn init(ttl_seconds: i64): JwksCache {
        return JwksCache{ ttl_seconds: ttl_seconds };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.keys.deinit(allocator);
    }

    pub fn isFresh(now_epoch: i64): bool {
        return _.keys.items.len > 0 && (now_epoch - _.updated_at) < _.ttl_seconds;
    }

    pub fn setKeys(*_, allocator: std.mem.Allocator, new_keys: []const Jwk, now_epoch: i64): !void {
        _.keys.clearRetainingCapacity();
        for (k of new_keys) try _.keys.append(allocator, k);
        _.updated_at = now_epoch;
    }

    pub fn clear(*_) {
        _.keys.clearRetainingCapacity();
        _.updated_at = 0;
    }

    pub fn selectKey(header: JwtHeader): !Jwk {
        let match_count: usize = 0;
        let matched: Jwk? = null;
        for (k of _.keys.items) {
            if (u := k.use) {
                if (!strEq(u, "sig")) continue;
            }
            if (hkid := header.kid) {
                const kkid = k.kid orelse continue;
                if (!strEq(hkid, kkid)) continue;
            }
            if (kalg := k.alg) {
                if (!strEq(kalg, header.alg)) continue;
            }
            matched = k;
            match_count += 1;
        }
        if (match_count != 1) return error.KeySelectionFailed;
        return matched.?;
    }
}
