const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";
import { OAuthError } from "./errors.cp";
import { AuthorizationServer, Client, HttpRequest, ParamList, formUrlEncode } from "./types.cp";
import { Jwk, JwsAlg, b64uEncode, generateRandomToken, jwsAlgName, sha256Digest, signJwtHmac } from "./crypto_utils.cp";

pub const CLIENT_ASSERTION_TYPE_JWT_BEARER: []const u8 = "urn:ietf:params:oauth:client-assertion-type:jwt-bearer";

pub enum ClientAuthMethod {
    client_secret_basic,
    client_secret_post,
    client_secret_jwt,
    private_key_jwt,
    tls_client_auth,
    none,
}

pub struct ClientAuth {
    pub method: ClientAuthMethod,
    pub client_secret: ([]const u8)? = null,
    pub jwt_alg: JwsAlg = .HS256,
    pub kid: ([]const u8)? = null,
}

pub fn ClientSecretBasic(client_secret: []const u8): ClientAuth {
    return ClientAuth{ method: .client_secret_basic, client_secret: client_secret };
}

pub fn ClientSecretPost(client_secret: []const u8): ClientAuth {
    return ClientAuth{ method: .client_secret_post, client_secret: client_secret };
}

pub fn ClientSecretJwt(client_secret: []const u8, alg: JwsAlg): ClientAuth {
    return ClientAuth{ method: .client_secret_jwt, client_secret: client_secret, jwt_alg: alg };
}

pub fn PrivateKeyJwt(secret_or_key: []const u8, alg: JwsAlg, kid: ([]const u8)?): ClientAuth {
    return ClientAuth{ method: .private_key_jwt, client_secret: secret_or_key, jwt_alg: alg, kid: kid };
}

pub fn TlsClientAuth(): ClientAuth {
    return ClientAuth{ method: .tls_client_auth };
}

pub fn None(): ClientAuth {
    return ClientAuth{ method: .none };
}

pub fn encodeBasicCredentials(allocator: std.mem.Allocator, client_id: []const u8, client_secret: []const u8): ![]u8 {
    // RFC 6749 Section 2.3.1: form-url-encode id and secret before joining with ':' and Base64
    const enc_id = try formUrlEncode(allocator, client_id);
    defer { unsafe { allocator.free(enc_id); } }
    const enc_sec = try formUrlEncode(allocator, client_secret);
    defer { unsafe { allocator.free(enc_sec); } }
    const pair = try std.fmt.allocPrint(allocator, "{s}:{s}", .{ enc_id, enc_sec });
    defer { unsafe { allocator.free(pair); } }
    const enc = std.base64.standard.Encoder;
    const b64 = try unsafe { allocator.alloc(u8, enc.calcSize(pair.len)) };
    defer { unsafe { allocator.free(b64); } }
    * = enc.encode(b64, pair);
    return try std.fmt.allocPrint(allocator, "Basic {s}", .{b64});
}

pub fn buildClientAssertionJwt(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    alg: JwsAlg,
    secret: []const u8,
    now_epoch: i64,
): ![]u8 {
    const jti = try generateRandomToken(allocator, 16);
    defer { unsafe { allocator.free(jti); } }
    const iat = now_epoch + client.clock_skew;
    const exp = iat + 60;
    const header = try std.fmt.allocPrint(allocator, "{{\"alg\":\"{s}\",\"typ\":\"JWT\"}}", .{jwsAlgName(alg)});
    defer { unsafe { allocator.free(header); } }
    const payload = try std.fmt.allocPrint(
        allocator,
        "{{\"iss\":\"{s}\",\"sub\":\"{s}\",\"aud\":\"{s}\",\"jti\":\"{s}\",\"iat\":{d},\"exp\":{d}}}",
        .{ client.client_id, client.client_id, server.issuer, jti, iat, exp },
    );
    defer { unsafe { allocator.free(payload); } }
    return try signJwtHmac(allocator, alg, header, payload, secret);
}

pub fn applyClientAuth(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    auth: ClientAuth,
    req: *HttpRequest,
    body_params: *ParamList,
    now_epoch: i64,
): !void {
    switch (auth.method) {
        .client_secret_basic => {
            const secret = auth.client_secret orelse (client.client_secret orelse return error.InvalidRequest);
            const hdr = try encodeBasicCredentials(allocator, client.client_id, secret);
            defer { unsafe { allocator.free(hdr); } }
            try req.setHeader(allocator, "authorization", hdr);
        },
        .client_secret_post => {
            const secret = auth.client_secret orelse (client.client_secret orelse return error.InvalidRequest);
            try body_params.set(allocator, "client_id", client.client_id);
            try body_params.set(allocator, "client_secret", secret);
        },
        .client_secret_jwt, .private_key_jwt => {
            const secret = auth.client_secret orelse (client.client_secret orelse return error.InvalidRequest);
            const jwt = try buildClientAssertionJwt(allocator, server, client, auth.jwt_alg, secret, now_epoch);
            defer { unsafe { allocator.free(jwt); } }
            try body_params.set(allocator, "client_assertion_type", CLIENT_ASSERTION_TYPE_JWT_BEARER);
            try body_params.set(allocator, "client_assertion", jwt);
        },
        .tls_client_auth, .none => {
            try body_params.set(allocator, "client_id", client.client_id);
        },
    }
}

pub struct DPoPConfig {
    pub alg: JwsAlg = .HS256,
    pub jwk: Jwk,
    pub signing_key: []const u8,
    pub nonce: ([]const u8)? = null,
}

// RFC 9449 DPoP Proof JWT (typ="dpop+jwt")
pub fn createDPoPProof(
    allocator: std.mem.Allocator,
    cfg: DPoPConfig,
    http_method: []const u8,
    http_uri: []const u8,
    access_token: ([]const u8)?,
    now_epoch: i64,
): ![]u8 {
    // Strip query and fragment from htu per RFC 9449 Section 4.2
    let htu_end = http_uri.len;
    for (c of http_uri) {
        if (c == '?' || c == '#') break;
    }
    let idx: usize = 0;
    while (idx < http_uri.len) {
        if (http_uri[idx] == '?' || http_uri[idx] == '#') {
            htu_end = idx;
            break;
        }
        idx += 1;
    }
    const htu = http_uri[0..htu_end];

    const jti = try generateRandomToken(allocator, 16);
    defer { unsafe { allocator.free(jti); } }

    const header = try std.fmt.allocPrint(
        allocator,
        "{{\"typ\":\"dpop+jwt\",\"alg\":\"{s}\",\"jwk\":{{\"kty\":\"{s}\"}}}}",
        .{ jwsAlgName(cfg.alg), cfg.jwk.kty },
    );
    defer { unsafe { allocator.free(header); } }

    let payload = OwnedBytes.init(allocator);
    const base_p = try std.fmt.allocPrint(
        allocator,
        "{{\"jti\":\"{s}\",\"htm\":\"{s}\",\"htu\":\"{s}\",\"iat\":{d}",
        .{ jti, http_method, htu, now_epoch },
    );
    defer { unsafe { allocator.free(base_p); } }
    try payload.appendSlice(base_p);

    if (at := access_token) {
        const digest = sha256Digest(at);
        const ath = try b64uEncode(allocator, &digest);
        defer { unsafe { allocator.free(ath); } }
        try payload.appendSlice(",\"ath\":\"");
        try payload.appendSlice(ath);
        try payload.appendByte('"');
    }
    if (nonce := cfg.nonce) {
        try payload.appendSlice(",\"nonce\":\"");
        try payload.appendSlice(nonce);
        try payload.appendByte('"');
    }
    try payload.appendByte('}');

    return try signJwtHmac(allocator, cfg.alg, header, payload.items, cfg.signing_key);
}

// RFC 9101 JAR Request Object JWT (typ="oauth-authz-req+jwt")
pub fn issueRequestObject(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    params: ParamList,
    alg: JwsAlg,
    signing_key: []const u8,
    now_epoch: i64,
): ![]u8 {
    const jti = try generateRandomToken(allocator, 16);
    defer { unsafe { allocator.free(jti); } }
    const iat = now_epoch + client.clock_skew;
    const exp = iat + 300;
    const header = try std.fmt.allocPrint(
        allocator,
        "{{\"alg\":\"{s}\",\"typ\":\"oauth-authz-req+jwt\"}}",
        .{jwsAlgName(alg)},
    );
    defer { unsafe { allocator.free(header); } }

    let payload: std.ArrayList(u8) = .empty;
    defer payload.deinit(allocator);
    const base = try std.fmt.allocPrint(
        allocator,
        "{{\"iss\":\"{s}\",\"aud\":\"{s}\",\"client_id\":\"{s}\",\"jti\":\"{s}\",\"iat\":{d},\"nbf\":{d},\"exp\":{d}",
        .{ client.client_id, server.issuer, client.client_id, jti, iat, iat, exp },
    );
    defer { unsafe { allocator.free(base); } }
    try payload.appendSlice(allocator, base);

    for (p of params.items.items) {
        if (strEq(p.key, "iss") || strEq(p.key, "aud") || strEq(p.key, "iat") || strEq(p.key, "exp") || strEq(p.key, "nbf") || strEq(p.key, "jti") || strEq(p.key, "client_id")) {
            continue;
        }
        try payload.appendSlice(allocator, ",\"");
        try payload.appendSlice(allocator, p.key);
        try payload.appendSlice(allocator, "\":\"");
        try payload.appendSlice(allocator, p.value);
        try payload.append(allocator, '"');
    }
    try payload.append(allocator, '}');
    return try signJwtHmac(allocator, alg, header, payload.items, signing_key);
}
