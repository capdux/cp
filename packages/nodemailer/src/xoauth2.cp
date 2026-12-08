// packages/nodemailer/src/xoauth2.cp
// XOAUTH2 token generator, caching, expiry management, and SASL / JWT
// assertion builders migrated from nodemailer@10.6.4 (`xoauth2/index.js`).

import { base64Encode } from "./encoding_codecs.cp";

const std = @import("std");

pub const XOAuth2Options = struct {
    user: []const u8 = "",
    clientId: []const u8 = "",
    clientSecret: []const u8 = "",
    refreshToken: []const u8 = "",
    accessToken: ([]const u8)? = null,
    accessUrl: []const u8 = "https://accounts.google.com/o/oauth2/token",
    expires_ms: i64 = 0,
    timeout_sec: u64 = 3600,
    serviceClient: ([]const u8)? = null,
    privateKey: ([]const u8)? = null,
    scope: []const u8 = "https://mail.google.com/",
};

pub fn buildSaslXOAuth2Token(alloc: std.mem.Allocator, user: []const u8, access_token: []const u8): ![]u8 {
    let raw: std.ArrayList(u8) = .empty;
    defer raw.deinit(alloc);
    try raw.appendSlice(alloc, "user=");
    try raw.appendSlice(alloc, user);
    try raw.append(alloc, 0x01);
    try raw.appendSlice(alloc, "auth=Bearer ");
    try raw.appendSlice(alloc, access_token);
    try raw.append(alloc, 0x01);
    try raw.append(alloc, 0x01);
    return try base64Encode(alloc, raw.items);
}

pub fn base64UrlEncode(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let b64 = try base64Encode(alloc, data);
    errdefer alloc.free(b64);
    let end = b64.len;
    while (end > 0 and b64[end - 1] == '=') end -= 1;
    for (i of 0..end) {
        if (b64[i] == '+') {
            b64[i] = '-';
        } else if (b64[i] == '/') {
            b64[i] = '_';
        }
    }
    if (end == b64.len) return b64;
    const exact = try alloc.dupe(u8, b64[0..end]);
    alloc.free(b64);
    return exact;
}

pub fn buildRefreshFormBody(alloc: std.mem.Allocator, opts: XOAuth2Options): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "client_id=");
    try out.appendSlice(alloc, opts.clientId);
    try out.appendSlice(alloc, "&client_secret=");
    try out.appendSlice(alloc, opts.clientSecret);
    try out.appendSlice(alloc, "&refresh_token=");
    try out.appendSlice(alloc, opts.refreshToken);
    try out.appendSlice(alloc, "&grant_type=refresh_token");
    return try out.toOwnedSlice(alloc);
}

pub fn buildJwtClaimSetJson(
    alloc: std.mem.Allocator,
    iss: []const u8,
    scope: []const u8,
    aud: []const u8,
    sub: []const u8,
    iat_sec: i64,
    exp_sec: i64,
): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"iss\":\"");
    try out.appendSlice(alloc, iss);
    try out.appendSlice(alloc, "\",\"scope\":\"");
    try out.appendSlice(alloc, scope);
    try out.appendSlice(alloc, "\",\"aud\":\"");
    try out.appendSlice(alloc, aud);
    try out.appendSlice(alloc, "\",\"sub\":\"");
    try out.appendSlice(alloc, sub);
    let buf: [64]u8 = undefined;
    const times = std.fmt.bufPrint(&buf, "\",\"iat\":{d},\"exp\":{d}}}", .{ iat_sec, exp_sec }) catch "\"}";
    try out.appendSlice(alloc, times);
    return try out.toOwnedSlice(alloc);
}

pub struct XOAuth2Client {
    alloc: std.mem.Allocator,
    opts: XOAuth2Options,
    access_token: ([]u8)? = null,
    expires_ms: i64 = 0,
    refresh_count: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator, opts: XOAuth2Options): !XOAuth2Client {
        const tok: ([]u8)? = if (at := opts.accessToken) try alloc.dupe(u8, at) else null;
        return .{
            alloc: alloc,
            opts: opts,
            access_token: tok,
            expires_ms: opts.expires_ms,
            refresh_count: 0,
        };
    }

    pub fn deinit(*_) {
        if (t := _.access_token) _.alloc.free(t);
    }

    pub fn hasValidToken(now_ms: i64): bool {
        if (_.access_token == null) return false;
        if (_.expires_ms == 0) return true;
        return now_ms < _.expires_ms;
    }

    pub fn updateToken(*_, new_token: []const u8, ttl_sec: u64, now_ms: i64): !void {
        if (old := _.access_token) _.alloc.free(old);
        _.access_token = try _.alloc.dupe(u8, new_token);
        _.expires_ms = now_ms + i64(ttl_sec * 1000);
        _.refresh_count += 1;
    }

    pub fn getSaslToken(now_ms: i64): ![]u8 {
        if (!_.hasValidToken(now_ms)) return error.TokenExpired;
        const tok = _.access_token orelse return error.MissingAccessToken;
        return try buildSaslXOAuth2Token(_.alloc, _.opts.user, tok);
    }

    pub fn buildJwtAssertion(now_sec: i64): ![]u8 {
        const iss = _.opts.serviceClient orelse return error.MissingServiceClient;
        const key = _.opts.privateKey orelse return error.MissingPrivateKey;
        const hdr_b64 = try base64UrlEncode(_.alloc, "{\"alg\":\"HS256\",\"typ\":\"JWT\"}");
        defer _.alloc.free(hdr_b64);
        const claims = try buildJwtClaimSetJson(
            _.alloc,
            iss,
            _.opts.scope,
            _.opts.accessUrl,
            _.opts.user,
            now_sec,
            now_sec + i64(_.opts.timeout_sec),
        );
        defer _.alloc.free(claims);
        const claims_b64 = try base64UrlEncode(_.alloc, claims);
        defer _.alloc.free(claims_b64);

        let signing_input: std.ArrayList(u8) = .empty;
        defer signing_input.deinit(_.alloc);
        try signing_input.appendSlice(_.alloc, hdr_b64);
        try signing_input.append(_.alloc, '.');
        try signing_input.appendSlice(_.alloc, claims_b64);

        let mac: [32]u8 = undefined;
        std.crypto.auth.hmac.sha2.HmacSha256.create(&mac, signing_input.items, key);
        const sig_b64 = try base64UrlEncode(_.alloc, mac[0..]);
        defer _.alloc.free(sig_b64);

        try signing_input.append(_.alloc, '.');
        try signing_input.appendSlice(_.alloc, sig_b64);
        return try _.alloc.dupe(u8, signing_input.items);
    }
}
