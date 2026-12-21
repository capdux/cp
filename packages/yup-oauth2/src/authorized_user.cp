// Authorized User Credentials Flow (`gcloud auth application-default login`)

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { HttpClient, HttpRequest } from "./client.cp";
import { OAuthErr } from "./error.cp";
import { FormPair, appendJsonEscapedString, formUrlEncodePairs, jsonGetString, nowUnixSec, parseJsonValue, readFileBytes } from "./helper.cp";
import { TokenInfo } from "./types.cp";

/// Default Google OAuth2 token endpoint for authorized user credentials.
pub const AUTHORIZED_USER_TOKEN_URI: []const u8 = "https://accounts.google.com/o/oauth2/token";

/// JSON schema of an authorized user secret (`application_default_credentials.json`).
pub struct AuthorizedUserSecret {
    client_id: []u8 = [],
    client_secret: []u8 = [],
    refresh_token: []u8 = [],
    key_type: []u8 = [],

    static fn init(
        alloc: std.mem.Allocator,
        client_id: []const u8,
        client_secret: []const u8,
        refresh_token: []const u8,
        key_type: []const u8,
    ): AuthorizedUserSecret! {
        const cid = unsafe { alloc.dupe(u8, client_id) }?;
        errdefer { unsafe { alloc.free(cid); } }
        const csec = unsafe { alloc.dupe(u8, client_secret) }?;
        errdefer { unsafe { alloc.free(csec); } }
        const rt = unsafe { alloc.dupe(u8, refresh_token) }?;
        errdefer { unsafe { alloc.free(rt); } }
        const kt = unsafe { alloc.dupe(u8, key_type) }?;
        return AuthorizedUserSecret{
            client_id: cid,
            client_secret: csec,
            refresh_token: rt,
            key_type: kt,
        };
    }

    static fn fromJson(alloc: std.mem.Allocator, json_bytes: []const u8): AuthorizedUserSecret! {
        let arena = std.heap.ArenaAllocator.init(alloc);
        defer arena.deinit();
        const root = parseJsonValue(arena.allocator(), json_bytes)?;
        if (root != .object) return OAuthErr.JsonError;

        const cid = jsonGetString(root, "client_id") ?? return OAuthErr.JsonError;
        const csec = jsonGetString(root, "client_secret") ?? return OAuthErr.JsonError;
        const rt = jsonGetString(root, "refresh_token") ?? return OAuthErr.JsonError;
        const kt = jsonGetString(root, "type") ?? "authorized_user";
        return AuthorizedUserSecret.init(alloc, cid, csec, rt, kt);
    }

    fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        buf.appendSlice("{\"client_id\":")?;
        appendJsonEscapedString(alloc, *buf, _.client_id)?;
        buf.appendSlice(",\"client_secret\":")?;
        appendJsonEscapedString(alloc, *buf, _.client_secret)?;
        buf.appendSlice(",\"refresh_token\":")?;
        appendJsonEscapedString(alloc, *buf, _.refresh_token)?;
        buf.appendSlice(",\"type\":")?;
        appendJsonEscapedString(alloc, *buf, _.key_type)?;
        buf.appendByte('}')?;
        return buf.toOwnedSlice(alloc);
    }

    fn clone(alloc: std.mem.Allocator): AuthorizedUserSecret! {
        return AuthorizedUserSecret.init(alloc, _.client_id, _.client_secret, _.refresh_token, _.key_type);
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.client_id.len > 0) unsafe { alloc.free(_.client_id); }
        if (_.client_secret.len > 0) unsafe { alloc.free(_.client_secret); }
        if (_.refresh_token.len > 0) unsafe { alloc.free(_.refresh_token); }
        if (_.key_type.len > 0) unsafe { alloc.free(_.key_type); }
        _.client_id = [];
        _.client_secret = [];
        _.refresh_token = [];
        _.key_type = [];
    }
}

/// Parses an AuthorizedUserSecret from JSON bytes.
pub fn parseAuthorizedUserSecret(alloc: std.mem.Allocator, json_bytes: []const u8): AuthorizedUserSecret! {
    return AuthorizedUserSecret.fromJson(alloc, json_bytes);
}

/// Reads an AuthorizedUserSecret from a JSON file on disk.
pub fn readAuthorizedUserSecret(alloc: std.mem.Allocator, path: []const u8): AuthorizedUserSecret! {
    const data = readFileBytes(alloc, path)?;
    defer { unsafe { alloc.free(data); } }
    return AuthorizedUserSecret.fromJson(alloc, data);
}

/// AuthorizedUserFlow fetches OAuth2 tokens using an authorized user refresh token secret.
pub struct AuthorizedUserFlow {
    secret: AuthorizedUserSecret = AuthorizedUserSecret{},
    token_uri: []u8 = [],

    static fn init(alloc: std.mem.Allocator, secret: AuthorizedUserSecret): AuthorizedUserFlow! {
        return AuthorizedUserFlow{
            secret: secret,
            token_uri: unsafe { alloc.dupe(u8, AUTHORIZED_USER_TOKEN_URI) }?,
        };
    }

    fn setTokenUri(*_, alloc: std.mem.Allocator, uri: []const u8): ! {
        if (_.token_uri.len > 0) unsafe { alloc.free(_.token_uri); }
        _.token_uri = unsafe { alloc.dupe(u8, uri) }?;
    }

    fn buildTokenRequest(alloc: std.mem.Allocator): HttpRequest! {
        const pairs: [4]FormPair = [
            FormPair{ key: "client_id", value: _.secret.client_id },
            FormPair{ key: "client_secret", value: _.secret.client_secret },
            FormPair{ key: "refresh_token", value: _.secret.refresh_token },
            FormPair{ key: "grant_type", value: "refresh_token" },
        ];
        const body = formUrlEncodePairs(alloc, &pairs)?;
        defer { unsafe { alloc.free(body); } }
        const uri = if (_.token_uri.len > 0) _.token_uri else AUTHORIZED_USER_TOKEN_URI;
        return HttpRequest.postForm(alloc, uri, body);
    }

    fn tokenAt(
        alloc: std.mem.Allocator,
        client: *HttpClient,
        scopes: []const ([]const u8),
        now_unix_sec: i64,
    ): TokenInfo! {
        * = scopes;
        let req = _.buildTokenRequest(alloc)?;
        defer req.deinit(alloc);
        let resp = client.send(alloc, req)?;
        defer resp.deinit(alloc);
        return TokenInfo.fromJsonAt(alloc, resp.body, now_unix_sec);
    }

    fn token(
        alloc: std.mem.Allocator,
        client: *HttpClient,
        scopes: []const ([]const u8),
    ): TokenInfo! {
        return _.tokenAt(alloc, client, scopes, nowUnixSec());
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.secret.deinit(alloc);
        if (_.token_uri.len > 0) {
            unsafe { alloc.free(_.token_uri); }
            _.token_uri = [];
        }
    }
}
