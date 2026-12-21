// OAuth 2.0 Refresh Token Flow (RFC 6749 §6)

const std = @import("std");
import { HttpClient, HttpRequest } from "./client.cp";
import { FormPair, formUrlEncodePairs, nowUnixSec } from "./helper.cp";
import { ApplicationSecret, TokenInfo } from "./types.cp";

/// Implements the OAuth 2.0 Refresh Token Flow to exchange a refresh token for a new access token.
pub struct RefreshFlow {
    /// Builds the `application/x-www-form-urlencoded` POST request for refreshing a token.
    static fn buildRefreshRequest(
        alloc: std.mem.Allocator,
        client_secret: ApplicationSecret,
        refresh_token: []const u8,
    ): HttpRequest! {
        const pairs: [4]FormPair = [
            FormPair{ key: "client_id", value: client_secret.client_id },
            FormPair{ key: "client_secret", value: client_secret.client_secret },
            FormPair{ key: "refresh_token", value: refresh_token },
            FormPair{ key: "grant_type", value: "refresh_token" },
        ];
        const body = formUrlEncodePairs(alloc, &pairs)?;
        defer { unsafe { alloc.free(body); } }
        return HttpRequest.postForm(alloc, client_secret.token_uri, body);
    }

    /// Parses a refresh token response body, preserving the previous refresh_token if the
    /// server does not return a rotated one (matching upstream behavior).
    static fn parseRefreshResponseAt(
        alloc: std.mem.Allocator,
        body: []const u8,
        previous_refresh_token: []const u8,
        now_unix_sec: i64,
    ): TokenInfo! {
        let token = TokenInfo.fromJsonAt(alloc, body, now_unix_sec)?;
        errdefer token.deinit(alloc);
        token.setRefreshTokenIfMissing(alloc, previous_refresh_token)?;
        return token;
    }

    /// Executes the refresh token exchange at a caller-specified UTC timestamp.
    static fn refreshTokenAt(
        alloc: std.mem.Allocator,
        client: *HttpClient,
        client_secret: ApplicationSecret,
        refresh_token: []const u8,
        now_unix_sec: i64,
    ): TokenInfo! {
        let req = RefreshFlow.buildRefreshRequest(alloc, client_secret, refresh_token)?;
        defer req.deinit(alloc);
        let resp = client.send(alloc, req)?;
        defer resp.deinit(alloc);
        return RefreshFlow.parseRefreshResponseAt(alloc, resp.body, refresh_token, now_unix_sec);
    }

    /// Executes the refresh token exchange using the current wall clock.
    static fn refreshToken(
        alloc: std.mem.Allocator,
        client: *HttpClient,
        client_secret: ApplicationSecret,
        refresh_token: []const u8,
    ): TokenInfo! {
        return RefreshFlow.refreshTokenAt(alloc, client, client_secret, refresh_token, nowUnixSec());
    }
}
