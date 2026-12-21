// packages/nodemailer/src/xoauth2.cp
// XOAUTH2 token generator, caching, expiry management, and SASL / JWT
// assertion builders migrated from nodemailer@10.6.4 (`xoauth2/index.js`).

import { base64Encode } from "./encoding_codecs.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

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
    let raw = OwnedBytes.init(alloc);
    try raw.appendSlice("user=");
    try raw.appendSlice(user);
    try raw.appendByte(0x01);
    try raw.appendSlice("auth=Bearer ");
    try raw.appendSlice(access_token);
    try raw.appendByte(0x01);
    try raw.appendByte(0x01);
    return try base64Encode(alloc, raw.items);
}

pub fn base64UrlEncode(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let b64 = try base64Encode(alloc, data);
    errdefer { unsafe { alloc.free(b64); } }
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
    const exact = try unsafe { alloc.dupe(u8, b64[0..end]) };
    unsafe { alloc.free(b64); }
    return exact;
}

pub fn buildRefreshFormBody(alloc: std.mem.Allocator, opts: XOAuth2Options): ![]u8 {
    let out = OwnedBytes.init(alloc);
    try out.appendSlice("client_id=");
    try out.appendSlice(opts.clientId);
    try out.appendSlice("&client_secret=");
    try out.appendSlice(opts.clientSecret);
    try out.appendSlice("&refresh_token=");
    try out.appendSlice(opts.refreshToken);
    try out.appendSlice("&grant_type=refresh_token");
    return try out.toOwnedSlice();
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
    let out = OwnedBytes.init(alloc);
    try out.appendSlice("{\"iss\":\"");
    try out.appendSlice(iss);
    try out.appendSlice("\",\"scope\":\"");
    try out.appendSlice(scope);
    try out.appendSlice("\",\"aud\":\"");
    try out.appendSlice(aud);
    try out.appendSlice("\",\"sub\":\"");
    try out.appendSlice(sub);
    let buf: [64]u8 = undefined;
    const times = std.fmt.bufPrint(&buf, "\",\"iat\":{d},\"exp\":{d}}}", .{ iat_sec, exp_sec }) catch "\"}";
    try out.appendSlice(times);
    return try out.toOwnedSlice();
}

pub struct XOAuth2Client {
    alloc: std.mem.Allocator,
    opts: XOAuth2Options,
    access_token: ([]u8)? = null,
    expires_ms: i64 = 0,
    refresh_count: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator, opts: XOAuth2Options): !XOAuth2Client {
        const tok: ([]u8)? = if (at := opts.accessToken) try unsafe { alloc.dupe(u8, at) } else null;
        return .{
            alloc: alloc,
            opts: opts,
            access_token: tok,
            expires_ms: opts.expires_ms,
            refresh_count: 0,
        };
    }

    pub fn deinit(*_) {
        if (t := _.access_token) unsafe { _.alloc.free(t); }
    }

    pub fn hasValidToken(now_ms: i64): bool {
        if (_.access_token == null) return false;
        if (_.expires_ms == 0) return true;
        return now_ms < _.expires_ms;
    }

    pub fn updateToken(*_, new_token: []const u8, ttl_sec: u64, now_ms: i64): !void {
        if (old := _.access_token) unsafe { _.alloc.free(old); }
        _.access_token = try unsafe { _.alloc.dupe(u8, new_token) };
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
        defer { unsafe { _.alloc.free(hdr_b64); } }
        const claims = try buildJwtClaimSetJson(
            _.alloc,
            iss,
            _.opts.scope,
            _.opts.accessUrl,
            _.opts.user,
            now_sec,
            now_sec + i64(_.opts.timeout_sec),
        );
        defer { unsafe { _.alloc.free(claims); } }
        const claims_b64 = try base64UrlEncode(_.alloc, claims);
        defer { unsafe { _.alloc.free(claims_b64); } }

        let signing_input = OwnedBytes.init(_.alloc);
        try signing_input.appendSlice(hdr_b64);
        try signing_input.appendByte('.');
        try signing_input.appendSlice(claims_b64);

        let mac: [32]u8 = undefined;
        std.crypto.auth.hmac.sha2.HmacSha256.create(&mac, signing_input.items, key);
        const sig_b64 = try base64UrlEncode(_.alloc, mac[0..]);
        defer { unsafe { _.alloc.free(sig_b64); } }

        try signing_input.appendByte('.');
        try signing_input.appendSlice(sig_b64);
        return try unsafe { _.alloc.dupe(u8, signing_input.items) };
    }
}
