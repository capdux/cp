// Core OAuth 2.0 token and application secret types for yup-oauth2

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase, strEq } from "cap:ascii";
import { AuthError, OAuthError, OAuthErr } from "./error.cp";
import { appendJsonEscapedString, appendInt64, jsonGetField, jsonGetString, jsonGetI64, nowUnixSec, parseJsonValue } from "./helper.cp";

/// Token expiry safety buffer: 60 seconds prior to actual expiration (matches upstream).
pub const EXPIRY_SAFETY_MARGIN_SECS: i64 = 60;

/// Default ID token lifetime when expires_in is omitted (1 hour per Google OIDC docs).
pub const DEFAULT_ID_TOKEN_LIFETIME_SECS: i64 = 3600;

/// OAuth 2.0 token type (RFC 6749 §7.1). Only Bearer tokens are supported.
pub enum TokenType: u8 {
    Bearer,
    Unknown,

    static fn fromStr(s: []const u8): TokenType {
        return if (eqIgnoreCase(s, "bearer")) .Bearer else .Unknown;
    }

    fn asStr(): []const u8 {
        return switch (_) { .Bearer => "Bearer", .Unknown => "Unknown" };
    }

    fn isSupported(): bool { return _ == .Bearer; }
}

/// Structured HTTP request error context.
pub struct RequestError {
    const Self = @This();
    status_code: u16 = 0,
    body: []u8 = [],
    auth_error: AuthError? = null,
    message: []u8 = [],

    static fn init(alloc: std.mem.Allocator, status_code: u16, body: []const u8, msg: []const u8): Self! {
        const body_copy = unsafe { alloc.dupe(u8, body) }?;
        errdefer { unsafe { alloc.free(body_copy); } }
        const msg_copy = unsafe { alloc.dupe(u8, msg) }?;
        errdefer { unsafe { alloc.free(msg_copy); } }
        return RequestError{
            status_code: status_code,
            body: body_copy,
            auth_error: AuthError.fromJson(alloc, body) catch null,
            message: msg_copy,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.body.len > 0) unsafe { alloc.free(_.body); }
        if (_.message.len > 0) unsafe { alloc.free(_.message); }
        _.body = [];
        _.message = [];
        if (ae := _.auth_error) {
            let tmp = ae;
            tmp.deinit(alloc);
            _.auth_error = null;
        }
    }
}

/// Represents a Bearer access token returned by OAuth2 servers.
pub struct AccessToken {
    access_token: ([]u8)? = null,
    expires_at: i64? = null,

    static fn init(alloc: std.mem.Allocator, token_str: ([]const u8)?, expires_at: i64?): AccessToken! {
        const tok_copy: ([]u8)? = if (t := token_str) unsafe { alloc.dupe(u8, t) }? else null;
        return AccessToken{ access_token: tok_copy, expires_at: expires_at };
    }

    static fn fromTokenInfo(alloc: std.mem.Allocator, info: TokenInfo): AccessToken! {
        let tok: ([]const u8)? = null;
        if (t := info.access_token) tok = t;
        return AccessToken.init(alloc, tok, info.expires_at);
    }

    fn token(): ([]const u8)? {
        if (t := _.access_token) return t;
        return null;
    }
    fn expirationTime(): i64? { return _.expires_at; }

    /// Reports expired 1 minute prior to expiration time so in-flight requests remain valid.
    fn isExpiredAt(now_unix_sec: i64): bool {
        if (exp := _.expires_at) return (exp - EXPIRY_SAFETY_MARGIN_SECS) <= now_unix_sec;
        return false;
    }

    fn isExpired(): bool { return _.isExpiredAt(nowUnixSec()); }
    fn clone(alloc: std.mem.Allocator): AccessToken! { return AccessToken.init(alloc, _.token(), _.expires_at); }

    fn eql(other: AccessToken): bool {
        if (_.expires_at != other.expires_at) return false;
        if (a := _.access_token) return if (b := other.access_token) strEq(a, b) else false;
        return other.access_token == null;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (t := _.access_token) unsafe { alloc.free(t); }
        _.access_token = null;
    }
}

/// Parsed TokenInfo or server AuthError outcome.
pub struct TokenParseOutcome {
    token: TokenInfo? = null,
    auth_error: AuthError? = null,
    err: OAuthError? = null,

    fn isOk(): bool { return _.token != null && _.auth_error == null && _.err == null; }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (t := _.token) { let tmp = t; tmp.deinit(alloc); _.token = null; }
        if (ae := _.auth_error) { let tmp = ae; tmp.deinit(alloc); _.auth_error = null; }
        if (e := _.err) { let tmp = e; tmp.deinit(alloc); _.err = null; }
    }
}

/// Represents a token as returned by OAuth2 servers and cached in TokenStorage.
pub struct TokenInfo {
    access_token: ([]u8)? = null,
    refresh_token: ([]u8)? = null,
    expires_at: i64? = null,
    id_token: ([]u8)? = null,

    static fn init(
        alloc: std.mem.Allocator,
        access_token: ([]const u8)?,
        refresh_token: ([]const u8)?,
        expires_at: i64?,
        id_token: ([]const u8)?,
    ): TokenInfo! {
        const at: ([]u8)? = if (a := access_token) unsafe { alloc.dupe(u8, a) }? else null;
        errdefer if (a := at) unsafe { alloc.free(a); }
        const rt: ([]u8)? = if (r := refresh_token) unsafe { alloc.dupe(u8, r) }? else null;
        errdefer if (r := rt) unsafe { alloc.free(r); }
        const id: ([]u8)? = if (i := id_token) unsafe { alloc.dupe(u8, i) }? else null;
        return TokenInfo{ access_token: at, refresh_token: rt, expires_at: expires_at, id_token: id };
    }

    /// Parses a JSON token response using a caller-specified UTC timestamp (seconds).
    static fn parseFromJsonAt(alloc: std.mem.Allocator, json_data: []const u8, now_unix_sec: i64): TokenParseOutcome! {
        let arena = std.heap.ArenaAllocator.init(alloc);
        defer arena.deinit();

        const root = parseJsonValue(arena.allocator(), json_data) catch {
            return TokenParseOutcome{ err: OAuthError.jsonError(alloc, "invalid JSON in token response")? };
        };
        if (root != .object) {
            return TokenParseOutcome{ err: OAuthError.jsonError(alloc, "expected JSON object in token response")? };
        }
        if (ae := AuthError.fromJsonValue(alloc, root)?) {
            return TokenParseOutcome{ auth_error: ae, err: OAuthError.fromAuthError(alloc, ae)? };
        }
        if (tt := jsonGetString(root, "token_type")) {
            if (!TokenType.fromStr(tt).isSupported()) {
                return TokenParseOutcome{ err: OAuthError.lowLevelError(alloc, "unknown token type returned; expected \"bearer\"")? };
            }
        }

        const access_str = jsonGetString(root, "access_token");
        const refresh_str = jsonGetString(root, "refresh_token");
        const id_str = jsonGetString(root, "id_token");
        let expires_at: i64? = null;
        if (sec := jsonGetI64(root, "expires_in")) {
            expires_at = now_unix_sec + sec;
        } else if (stored := jsonGetI64(root, "expires_at")) {
            expires_at = stored;
        } else if (id_str != null && access_str == null) {
            expires_at = now_unix_sec + DEFAULT_ID_TOKEN_LIFETIME_SECS;
        }

        return TokenParseOutcome{ token: TokenInfo.init(alloc, access_str, refresh_str, expires_at, id_str)? };
    }

    static fn parseFromJson(alloc: std.mem.Allocator, json_data: []const u8): TokenParseOutcome! {
        return TokenInfo.parseFromJsonAt(alloc, json_data, nowUnixSec());
    }

    static fn fromJsonAt(alloc: std.mem.Allocator, json_data: []const u8, now_unix_sec: i64): TokenInfo! {
        let outcome = TokenInfo.parseFromJsonAt(alloc, json_data, now_unix_sec)?;
        if (tok := outcome.token) {
            outcome.token = null;
            outcome.deinit(alloc);
            return tok;
        }
        const is_auth = outcome.auth_error != null;
        const is_json = if (e := outcome.err) (e.kind == .JsonError) else false;
        outcome.deinit(alloc);
        if (is_auth) return OAuthErr.AuthError;
        if (is_json) return OAuthErr.JsonError;
        return OAuthErr.LowLevelError;
    }

    static fn fromJson(alloc: std.mem.Allocator, json_data: []const u8): TokenInfo! {
        return TokenInfo.fromJsonAt(alloc, json_data, nowUnixSec());
    }

    static fn fromJsonValue(alloc: std.mem.Allocator, val: std.json.Value): TokenInfo! {
        if (val != .object) return OAuthErr.JsonError;
        return TokenInfo.init(alloc, jsonGetString(val, "access_token"), jsonGetString(val, "refresh_token"), jsonGetI64(val, "expires_at"), jsonGetString(val, "id_token"));
    }

    fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        buf.appendByte('{')?;
        let first: bool = true;
        if (at := _.access_token) {
            buf.appendSlice("\"access_token\":")?;
            appendJsonEscapedString(alloc, *buf, at)?;
            first = false;
        }
        if (rt := _.refresh_token) {
            if (!first) buf.appendByte(',')?;
            buf.appendSlice("\"refresh_token\":")?;
            appendJsonEscapedString(alloc, *buf, rt)?;
            first = false;
        }
        if (exp := _.expires_at) {
            if (!first) buf.appendByte(',')?;
            buf.appendSlice("\"expires_at\":")?;
            appendInt64(alloc, *buf, exp)?;
            first = false;
        }
        if (id := _.id_token) {
            if (!first) buf.appendByte(',')?;
            buf.appendSlice("\"id_token\":")?;
            appendJsonEscapedString(alloc, *buf, id)?;
        }
        buf.appendByte('}')?;
        return buf.toOwnedSlice();
    }

    fn isExpiredAt(now_unix_sec: i64): bool {
        if (exp := _.expires_at) return (exp - EXPIRY_SAFETY_MARGIN_SECS) <= now_unix_sec;
        return false;
    }

    fn isExpired(): bool { return _.isExpiredAt(nowUnixSec()); }
    fn hasRefreshToken(): bool {
        if (r := _.refresh_token) return r.len > 0;
        return false;
    }

    fn setRefreshTokenIfMissing(*_, alloc: std.mem.Allocator, fallback: []const u8): ! {
        if (_.refresh_token == null) _.refresh_token = unsafe { alloc.dupe(u8, fallback) }?;
    }

    fn clone(alloc: std.mem.Allocator): TokenInfo! {
        let at: ([]const u8)? = null;
        if (a := _.access_token) at = a;
        let rt: ([]const u8)? = null;
        if (r := _.refresh_token) rt = r;
        let id: ([]const u8)? = null;
        if (i := _.id_token) id = i;
        return TokenInfo.init(alloc, at, rt, _.expires_at, id);
    }

    fn eql(other: TokenInfo): bool {
        if (_.expires_at != other.expires_at) return false;
        const at_eq = if (a := _.access_token) (if (b := other.access_token) strEq(a, b) else false) else (other.access_token == null);
        const rt_eq = if (a := _.refresh_token) (if (b := other.refresh_token) strEq(a, b) else false) else (other.refresh_token == null);
        const id_eq = if (a := _.id_token) (if (b := other.id_token) strEq(a, b) else false) else (other.id_token == null);
        return at_eq && rt_eq && id_eq;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (a := _.access_token) unsafe { alloc.free(a); }
        if (r := _.refresh_token) unsafe { alloc.free(r); }
        if (i := _.id_token) unsafe { alloc.free(i); }
        _.access_token = null;
        _.refresh_token = null;
        _.id_token = null;
    }
}

/// Represents either 'installed' or 'web' application credentials in a Google Console secrets file.
pub struct ApplicationSecret {
    client_id: []u8 = [],
    client_secret: []u8 = [],
    token_uri: []u8 = [],
    auth_uri: []u8 = [],
    redirect_uris: [][]u8 = [],
    project_id: ([]u8)? = null,
    client_email: ([]u8)? = null,
    auth_provider_x509_cert_url: ([]u8)? = null,
    client_x509_cert_url: ([]u8)? = null,

    static fn fromJsonValue(alloc: std.mem.Allocator, val: std.json.Value): ApplicationSecret! {
        if (val != .object) return OAuthErr.JsonError;
        const cid = jsonGetString(val, "client_id") ?? return OAuthErr.JsonError;
        const csec = jsonGetString(val, "client_secret") ?? return OAuthErr.JsonError;
        const turi = jsonGetString(val, "token_uri") ?? return OAuthErr.JsonError;
        const auri = jsonGetString(val, "auth_uri") ?? return OAuthErr.JsonError;

        let out = ApplicationSecret{
            client_id: unsafe { alloc.dupe(u8, cid) }?,
            client_secret: unsafe { alloc.dupe(u8, csec) }?,
            token_uri: unsafe { alloc.dupe(u8, turi) }?,
            auth_uri: unsafe { alloc.dupe(u8, auri) }?,
        };
        errdefer out.deinit(alloc);

        if (arr_val := jsonGetField(val, "redirect_uris")) {
            switch (arr_val) {
                .array arr => {
                    let list = std.ArrayList([]u8).empty;
                    errdefer { for (s of list.items) unsafe { alloc.free(s); } list.deinit(alloc); }
                    for (item of arr.items) {
                        switch (item) {
                            .string s => list.append(alloc, unsafe { alloc.dupe(u8, s) }?)?,
                            else => {},
                        }
                    }
                    out.redirect_uris = list.toOwnedSlice(alloc)?;
                },
                else => {},
            }
        }
        if (v := jsonGetString(val, "project_id")) out.project_id = unsafe { alloc.dupe(u8, v) }?;
        if (v := jsonGetString(val, "client_email")) out.client_email = unsafe { alloc.dupe(u8, v) }?;
        if (v := jsonGetString(val, "auth_provider_x509_cert_url")) out.auth_provider_x509_cert_url = unsafe { alloc.dupe(u8, v) }?;
        if (v := jsonGetString(val, "client_x509_cert_url")) out.client_x509_cert_url = unsafe { alloc.dupe(u8, v) }?;
        return out;
    }

    fn clone(alloc: std.mem.Allocator): ApplicationSecret! {
        let out = ApplicationSecret{
            client_id: unsafe { alloc.dupe(u8, _.client_id) }?,
            client_secret: unsafe { alloc.dupe(u8, _.client_secret) }?,
            token_uri: unsafe { alloc.dupe(u8, _.token_uri) }?,
            auth_uri: unsafe { alloc.dupe(u8, _.auth_uri) }?,
        };
        errdefer out.deinit(alloc);
        if (_.redirect_uris.len > 0) {
            let list = std.ArrayList([]u8).empty;
            errdefer { for (s of list.items) unsafe { alloc.free(s); } list.deinit(alloc); }
            for (u of _.redirect_uris) list.append(alloc, unsafe { alloc.dupe(u8, u) }?)?;
            out.redirect_uris = list.toOwnedSlice(alloc)?;
        }
        if (v := _.project_id) out.project_id = unsafe { alloc.dupe(u8, v) }?;
        if (v := _.client_email) out.client_email = unsafe { alloc.dupe(u8, v) }?;
        if (v := _.auth_provider_x509_cert_url) out.auth_provider_x509_cert_url = unsafe { alloc.dupe(u8, v) }?;
        if (v := _.client_x509_cert_url) out.client_x509_cert_url = unsafe { alloc.dupe(u8, v) }?;
        return out;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.client_id.len > 0) unsafe { alloc.free(_.client_id); }
        if (_.client_secret.len > 0) unsafe { alloc.free(_.client_secret); }
        if (_.token_uri.len > 0) unsafe { alloc.free(_.token_uri); }
        if (_.auth_uri.len > 0) unsafe { alloc.free(_.auth_uri); }
        for (u of _.redirect_uris) unsafe { alloc.free(u); }
        if (_.redirect_uris.len > 0) unsafe { alloc.free(_.redirect_uris); }
        if (v := _.project_id) unsafe { alloc.free(v); }
        if (v := _.client_email) unsafe { alloc.free(v); }
        if (v := _.auth_provider_x509_cert_url) unsafe { alloc.free(v); }
        if (v := _.client_x509_cert_url) unsafe { alloc.free(v); }
        _.client_id = [];
        _.client_secret = [];
        _.token_uri = [];
        _.auth_uri = [];
        _.redirect_uris = [];
        _.project_id = null;
        _.client_email = null;
        _.auth_provider_x509_cert_url = null;
        _.client_x509_cert_url = null;
    }
}

/// Top-level JSON secret file structure as returned by the Google Developer Console.
pub struct ConsoleApplicationSecret {
    web: ApplicationSecret? = null,
    installed: ApplicationSecret? = null,

    static fn fromJson(alloc: std.mem.Allocator, json_bytes: []const u8): ConsoleApplicationSecret! {
        let arena = std.heap.ArenaAllocator.init(alloc);
        defer arena.deinit();
        const root = parseJsonValue(arena.allocator(), json_bytes)?;
        if (root != .object) return OAuthErr.JsonError;

        let out = ConsoleApplicationSecret{};
        errdefer out.deinit(alloc);
        if (w := jsonGetField(root, "web")) {
            if (w == .object) out.web = ApplicationSecret.fromJsonValue(alloc, w)?;
        }
        if (inst := jsonGetField(root, "installed")) {
            if (inst == .object) out.installed = ApplicationSecret.fromJsonValue(alloc, inst)?;
        }
        return out;
    }

    fn intoApplicationSecret(*_, alloc: std.mem.Allocator): ApplicationSecret! {
        if (w := _.web) { _.web = null; _.deinit(alloc); return w; }
        if (inst := _.installed) { _.installed = null; _.deinit(alloc); return inst; }
        _.deinit(alloc);
        return OAuthErr.JsonError;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (w := _.web) { let tmp = w; tmp.deinit(alloc); _.web = null; }
        if (inst := _.installed) { let tmp = inst; tmp.deinit(alloc); _.installed = null; }
    }
}
