// Service Account Impersonation Flow (Google IAM Credentials API: generateAccessToken & generateIdToken)

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { AuthorizedUserFlow, AuthorizedUserSecret } from "./authorized_user.cp";
import { HttpClient, HttpRequest } from "./client.cp";
import { OAuthErr } from "./error.cp";
import { appendJsonEscapedString, jsonGetString, nowUnixSec, parseJsonValue, parseRfc3339UnixSec } from "./helper.cp";
import { DEFAULT_ID_TOKEN_LIFETIME_SECS, TokenInfo } from "./types.cp";

pub const IAM_CREDENTIALS_ENDPOINT: []const u8 = "https://iamcredentials.googleapis.com";
pub const DEFAULT_IMPERSONATION_LIFETIME: []const u8 = "3600s";

pub fn generateAccessTokenUri(alloc: std.mem.Allocator, email: []const u8): ([]u8)! {
    return std.fmt.allocPrint(alloc, "{s}/v1/projects/-/serviceAccounts/{s}:generateAccessToken", .{ IAM_CREDENTIALS_ENDPOINT, email });
}

pub fn generateIdTokenUri(alloc: std.mem.Allocator, email: []const u8): ([]u8)! {
    return std.fmt.allocPrint(alloc, "{s}/v1/projects/-/serviceAccounts/{s}:generateIdToken", .{ IAM_CREDENTIALS_ENDPOINT, email });
}

pub struct ImpersonationTokenResponse {
    access_token: []u8 = [],
    expire_time: []u8 = [],

    static fn fromJson(alloc: std.mem.Allocator, json_bytes: []const u8): ImpersonationTokenResponse! {
        let arena = std.heap.ArenaAllocator.init(alloc);
        defer arena.deinit();
        const root = parseJsonValue(arena.allocator(), json_bytes)?;
        if (root != .object) return OAuthErr.JsonError;
        const at = jsonGetString(root, "accessToken") ?? return OAuthErr.JsonError;
        const et = jsonGetString(root, "expireTime") ?? return OAuthErr.JsonError;
        const at_copy = unsafe { alloc.dupe(u8, at) }?;
        errdefer { unsafe { alloc.free(at_copy); } }
        return ImpersonationTokenResponse{ access_token: at_copy, expire_time: unsafe { alloc.dupe(u8, et) }? };
    }

    fn toTokenInfo(alloc: std.mem.Allocator): TokenInfo! {
        const expires_at: i64? = parseRfc3339UnixSec(_.expire_time);
        return TokenInfo.init(alloc, _.access_token, null, expires_at, null);
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.access_token.len > 0) unsafe { alloc.free(_.access_token); }
        if (_.expire_time.len > 0) unsafe { alloc.free(_.expire_time); }
        _.access_token = [];
        _.expire_time = [];
    }
}

pub struct ImpersonationIdTokenResponse {
    token: []u8 = [],

    static fn fromJson(alloc: std.mem.Allocator, json_bytes: []const u8): ImpersonationIdTokenResponse! {
        let arena = std.heap.ArenaAllocator.init(alloc);
        defer arena.deinit();
        const root = parseJsonValue(arena.allocator(), json_bytes)?;
        if (root != .object) return OAuthErr.JsonError;
        const tok = jsonGetString(root, "token") ?? return OAuthErr.JsonError;
        return ImpersonationIdTokenResponse{ token: unsafe { alloc.dupe(u8, tok) }? };
    }

    fn toTokenInfoAt(alloc: std.mem.Allocator, now_unix_sec: i64): TokenInfo! {
        return TokenInfo.init(alloc, null, null, now_unix_sec + DEFAULT_ID_TOKEN_LIFETIME_SECS, _.token);
    }

    fn deinit(*_, alloc: std.mem.Allocator) { if (_.token.len > 0) unsafe { alloc.free(_.token); } _.token = []; }
}

pub fn buildImpersonationAccessRequest(alloc: std.mem.Allocator, uri: []const u8, inner_token: []const u8, scopes: []const ([]const u8), lifetime: []const u8): HttpRequest! {
    let body = OwnedBytes.init(alloc);
    body.appendSlice("{\"scope\":[")?;
    for (i of 0..scopes.len) {
        if (i > 0) body.appendByte(',')?;
        appendJsonEscapedString(alloc, *body, scopes[i])?;
    }
    body.appendSlice("],\"lifetime\":")?;
    appendJsonEscapedString(alloc, *body, lifetime)?;
    body.appendByte('}')?;

    let req = HttpRequest.postJson(alloc, uri, body.items)?;
    errdefer req.deinit(alloc);
    req.withBearerAuth(alloc, inner_token)?;
    return req;
}

pub fn buildImpersonationIdRequest(alloc: std.mem.Allocator, uri: []const u8, inner_token: []const u8, scopes: []const ([]const u8), include_email: bool): HttpRequest! {
    const audience: []const u8 = if (scopes.len > 0) scopes[0] else "";
    let body = OwnedBytes.init(alloc);
    body.appendSlice("{\"audience\":")?;
    appendJsonEscapedString(alloc, *body, audience)?;
    body.appendSlice(",\"includeEmail\":")?;
    body.appendSlice(if (include_email) "true" else "false")?;
    body.appendByte('}')?;

    let req = HttpRequest.postJson(alloc, uri, body.items)?;
    errdefer req.deinit(alloc);
    req.withBearerAuth(alloc, inner_token)?;
    return req;
}

pub fn executeImpersonationTokenAt(alloc: std.mem.Allocator, client: *HttpClient, uri: []const u8, access_token_mode: bool, inner_token: []const u8, scopes: []const ([]const u8), now_unix_sec: i64): TokenInfo! {
    let req = if (access_token_mode)
        buildImpersonationAccessRequest(alloc, uri, inner_token, scopes, DEFAULT_IMPERSONATION_LIFETIME)?
    else
        buildImpersonationIdRequest(alloc, uri, inner_token, scopes, true)?;
    defer req.deinit(alloc);

    let resp = client.send(alloc, req)?;
    defer resp.deinit(alloc);

    if (access_token_mode) {
        let parsed = ImpersonationTokenResponse.fromJson(alloc, resp.body)?;
        defer parsed.deinit(alloc);
        return parsed.toTokenInfo(alloc);
    }
    let parsed = ImpersonationIdTokenResponse.fromJson(alloc, resp.body)?;
    defer parsed.deinit(alloc);
    return parsed.toTokenInfoAt(alloc, now_unix_sec);
}

pub struct ServiceAccountImpersonationFlow {
    access_token_mode: bool = true,
    inner_flow: AuthorizedUserFlow = AuthorizedUserFlow{},
    service_account_email: []u8 = [],

    static fn init(alloc: std.mem.Allocator, user_secret: AuthorizedUserSecret, service_account_email: []const u8): ServiceAccountImpersonationFlow! {
        let inner = AuthorizedUserFlow.init(alloc, user_secret)?;
        errdefer inner.deinit(alloc);
        return ServiceAccountImpersonationFlow{
            access_token_mode: true,
            inner_flow: inner,
            service_account_email: unsafe { alloc.dupe(u8, service_account_email) }?,
        };
    }

    fn setRequestIdToken(*_) { _.access_token_mode = false; }

    fn tokenAt(alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8), now_unix_sec: i64): TokenInfo! {
        let inner_tok = _.inner_flow.tokenAt(alloc, client, scopes, now_unix_sec)?;
        defer inner_tok.deinit(alloc);
        const bearer = inner_tok.access_token ?? return OAuthErr.MissingAccessToken;
        const target_uri = if (_.access_token_mode) generateAccessTokenUri(alloc, _.service_account_email)? else generateIdTokenUri(alloc, _.service_account_email)?;
        defer { unsafe { alloc.free(target_uri); } }
        return executeImpersonationTokenAt(alloc, client, target_uri, _.access_token_mode, bearer, scopes, now_unix_sec);
    }

    fn token(alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8)): TokenInfo! {
        return _.tokenAt(alloc, client, scopes, nowUnixSec());
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner_flow.deinit(alloc);
        if (_.service_account_email.len > 0) unsafe { alloc.free(_.service_account_email); }
        _.service_account_email = [];
    }
}
