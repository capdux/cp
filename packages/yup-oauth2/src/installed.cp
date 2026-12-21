// OAuth 2.0 Installed Application Flow (RFC 8252 / Google OAuth2InstalledApp)
// Supports Interactive, HTTPRedirect, HTTPPortRedirect, PKCE (RFC 7636), state CSRF check, and callback URL parsing.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { findByte, strEq } from "cap:ascii";
import { PkceMethod, PkcePair, generatePkcePair, constantTimeEql } from "cap:oauth2";
import { InstalledFlowDelegate } from "./authenticator_delegate.cp";
import { HttpClient, HttpRequest, HttpResponse } from "./client.cp";
import { OAuthErr } from "./error.cp";
import { FormPair, formUrlDecodePairs, formUrlEncodePairs, joinStrings, nowUnixSec, percentEncodeQuerySet } from "./helper.cp";
import { ApplicationSecret, TokenInfo } from "./types.cp";

pub const OOB_REDIRECT_URI: []const u8 = "urn:ietf:wg:oauth:2.0:oob";
pub const INSTALLED_FLOW_SUCCESS_HTML: []const u8 = "<html><head><title>Success</title></head><body>You may now close this window.</body></html>";

pub enum InstalledFlowReturnMethodKind: u8 { Interactive, HttpRedirect, HttpPortRedirect }

pub struct InstalledFlowReturnMethod {
    kind: InstalledFlowReturnMethodKind = .Interactive,
    port: u16 = 0,

    static fn interactive(): InstalledFlowReturnMethod { return InstalledFlowReturnMethod{ kind: .Interactive }; }
    static fn httpRedirect(): InstalledFlowReturnMethod { return InstalledFlowReturnMethod{ kind: .HttpRedirect }; }
    static fn httpPortRedirect(port: u16): InstalledFlowReturnMethod { return InstalledFlowReturnMethod{ kind: .HttpPortRedirect, port: port }; }
    fn effectivePort(): u16? { return if (_.kind == .HttpPortRedirect) _.port else null; }
    fn isInteractive(): bool { return _.kind == .Interactive; }
}

/// Parsed redirect callback result from a localhost HTTP redirect or full callback URL.
pub struct InstalledFlowCallback {
    code: ([]u8)? = null,
    state: ([]u8)? = null,
    error_code: ([]u8)? = null,
    error_description: ([]u8)? = null,

    static fn extractQuerySlice(url_or_target: []const u8): []const u8 {
        const q_pos = findByte(url_or_target, '?', 0) ?? return "";
        const after_q = url_or_target[q_pos + 1 ..];
        return if (hash_pos := findByte(after_q, '#', 0)) after_q[0..hash_pos] else after_q;
    }

    static fn parseFromUrl(alloc: std.mem.Allocator, url_or_target: []const u8): InstalledFlowCallback! {
        const pairs = formUrlDecodePairs(alloc, InstalledFlowCallback.extractQuerySlice(url_or_target))?;
        defer { for (*p of pairs) p.deinit(alloc); unsafe { alloc.free(pairs); } }

        let cb = InstalledFlowCallback{};
        errdefer cb.deinit(alloc);
        for (p of pairs) {
            if (strEq(p.key, "code") && cb.code == null) cb.code = unsafe { alloc.dupe(u8, p.value) }?;
            else if (strEq(p.key, "state") && cb.state == null) cb.state = unsafe { alloc.dupe(u8, p.value) }?;
            else if (strEq(p.key, "error") && cb.error_code == null) cb.error_code = unsafe { alloc.dupe(u8, p.value) }?;
            else if (strEq(p.key, "error_description") && cb.error_description == null) cb.error_description = unsafe { alloc.dupe(u8, p.value) }?;
        }
        return cb;
    }

    fn buildHttpResponse(alloc: std.mem.Allocator): HttpResponse! {
        if (_.error_code != null) return HttpResponse.init(alloc, 400, "Authorization error in callback URL");
        if (_.code != null) {
            let resp = HttpResponse.init(alloc, 200, INSTALLED_FLOW_SUCCESS_HTML)?;
            errdefer resp.deinit(alloc);
            resp.addHeader(alloc, "Content-Type", "text/html; charset=utf-8")?;
            return resp;
        }
        return HttpResponse.init(alloc, 400, "No `code` in URL");
    }

    fn verifyState(expected_state: []const u8): bool {
        if (expected_state.len == 0) return true;
        const actual = _.state ?? return false;
        return constantTimeEql(expected_state, actual);
    }

    fn hasCode(): bool { return if (c := _.code) (c.len > 0) else false; }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (c := _.code) unsafe { alloc.free(c); }
        if (s := _.state) unsafe { alloc.free(s); }
        if (e := _.error_code) unsafe { alloc.free(e); }
        if (d := _.error_description) unsafe { alloc.free(d); }
        _.code = null; _.state = null; _.error_code = null; _.error_description = null;
    }
}

pub fn authCodeFromUrl(alloc: std.mem.Allocator, url_or_target: []const u8): (([]u8)?)! {
    let cb = InstalledFlowCallback.parseFromUrl(alloc, url_or_target)?;
    defer cb.deinit(alloc);
    return if (c := cb.code) unsafe { alloc.dupe(u8, c) }? else null;
}

/// Assembles an OAuth2 authorization request URL (matches upstream `build_authentication_request_url`).
pub fn buildAuthenticationRequestUrl(
    alloc: std.mem.Allocator,
    auth_uri: []const u8,
    client_id: []const u8,
    scopes: []const ([]const u8),
    redirect_uri: ([]const u8)?,
    force_account_selection: bool,
    state: ([]const u8)?,
    code_challenge: ([]const u8)?,
    code_challenge_method: ([]const u8)?,
): ([]u8)! {
    const scopes_joined = joinStrings(alloc, scopes, " ")?;
    defer { unsafe { alloc.free(scopes_joined); } }

    let url = OwnedBytes.init(alloc);
    url.appendSlice(auth_uri)?;
    if (findByte(auth_uri, '?', 0) == null) url.appendByte('?')?
    else if (auth_uri.len > 0 && auth_uri[auth_uri.len - 1] != '?') url.appendByte('&')?;

    const enc_scopes = percentEncodeQuerySet(alloc, scopes_joined)?;
    defer { unsafe { alloc.free(enc_scopes); } }
    const enc_redir = percentEncodeQuerySet(alloc, redirect_uri ?? OOB_REDIRECT_URI)?;
    defer { unsafe { alloc.free(enc_redir); } }
    const enc_cid = percentEncodeQuerySet(alloc, client_id)?;
    defer { unsafe { alloc.free(enc_cid); } }

    url.appendSlice("scope=")?;
    url.appendSlice(enc_scopes)?;
    url.appendSlice("&access_type=offline&redirect_uri=")?;
    url.appendSlice(enc_redir)?;
    url.appendSlice("&response_type=code&client_id=")?;
    url.appendSlice(enc_cid)?;
    if (force_account_selection) url.appendSlice("&prompt=select_account+consent")?;

    if (st := state) {
        if (st.len > 0) {
            const enc_st = percentEncodeQuerySet(alloc, st)?;
            defer { unsafe { alloc.free(enc_st); } }
            url.appendSlice("&state=")?;
            url.appendSlice(enc_st)?;
        }
    }
    if (cc := code_challenge) {
        if (cc.len > 0) {
            const enc_cc = percentEncodeQuerySet(alloc, cc)?;
            defer { unsafe { alloc.free(enc_cc); } }
            const enc_m = percentEncodeQuerySet(alloc, code_challenge_method ?? "S256")?;
            defer { unsafe { alloc.free(enc_m); } }
            url.appendSlice("&code_challenge=")?;
            url.appendSlice(enc_cc)?;
            url.appendSlice("&code_challenge_method=")?;
            url.appendSlice(enc_m)?;
        }
    }
    return url.toOwnedSlice();
}

pub fn formatLocalhostRedirectUri(alloc: std.mem.Allocator, port: u16): ([]u8)! {
    return std.fmt.allocPrint(alloc, "http://localhost:{d}", .{port});
}

/// Implements the OAuth 2.0 Installed Application Flow.
pub struct InstalledFlow {
    app_secret: ApplicationSecret = ApplicationSecret{},
    method: InstalledFlowReturnMethod = InstalledFlowReturnMethod.interactive(),
    flow_delegate: InstalledFlowDelegate = InstalledFlowDelegate.initDefault(),
    force_account_selection: bool = false,
    pkce: PkcePair? = null,
    state: ([]u8)? = null,

    static fn init(app_secret: ApplicationSecret, method: InstalledFlowReturnMethod): InstalledFlow {
        return InstalledFlow{ app_secret: app_secret, method: method };
    }

    fn enablePkce(*_, alloc: std.mem.Allocator, method: PkceMethod): ! {
        if (old := _.pkce) { let tmp = old; tmp.deinit(alloc); _.pkce = null; }
        _.pkce = generatePkcePair(alloc, method)?;
    }

    fn setState(*_, alloc: std.mem.Allocator, state_val: []const u8): ! {
        if (old := _.state) unsafe { alloc.free(old); }
        _.state = unsafe { alloc.dupe(u8, state_val) }?;
    }

    fn resolveRedirectUri(alloc: std.mem.Allocator, bound_port: u16?): ([]u8)! {
        if (custom := _.flow_delegate.redirectUri()) return unsafe { alloc.dupe(u8, custom) };
        if (p := bound_port) return formatLocalhostRedirectUri(alloc, p);
        return unsafe { alloc.dupe(u8, OOB_REDIRECT_URI) };
    }

    fn buildAuthUrl(alloc: std.mem.Allocator, scopes: []const ([]const u8), bound_port: u16?): ([]u8)! {
        const redir = _.resolveRedirectUri(alloc, bound_port)?;
        defer { unsafe { alloc.free(redir); } }
        let challenge: ([]const u8)? = null;
        let ch_method: ([]const u8)? = null;
        if (p := _.pkce) {
            challenge = p.code_challenge;
            ch_method = p.method.asString();
        }
        let st_slice: ([]const u8)? = null;
        if (s := _.state) st_slice = s;
        return buildAuthenticationRequestUrl(alloc, _.app_secret.auth_uri, _.app_secret.client_id, scopes, redir, _.force_account_selection, st_slice, challenge, ch_method);
    }

    fn buildTokenExchangeRequest(alloc: std.mem.Allocator, auth_code: []const u8, bound_port: u16?): HttpRequest! {
        const redir = _.resolveRedirectUri(alloc, bound_port)?;
        defer { unsafe { alloc.free(redir); } }
        let pairs = ManagedVec<FormPair>.init(alloc);
        pairs.push(FormPair{ key: "code", value: auth_code })?;
        pairs.push(FormPair{ key: "client_id", value: _.app_secret.client_id })?;
        pairs.push(FormPair{ key: "client_secret", value: _.app_secret.client_secret })?;
        pairs.push(FormPair{ key: "redirect_uri", value: redir })?;
        pairs.push(FormPair{ key: "grant_type", value: "authorization_code" })?;
        if (p := _.pkce) pairs.push(FormPair{ key: "code_verifier", value: p.code_verifier })?;

        const body = formUrlEncodePairs(alloc, pairs.items)?;
        defer { unsafe { alloc.free(body); } }
        return HttpRequest.postForm(alloc, _.app_secret.token_uri, body);
    }

    fn exchangeAuthCodeAt(alloc: std.mem.Allocator, client: *HttpClient, auth_code: []const u8, bound_port: u16?, now_unix_sec: i64): TokenInfo! {
        let req = _.buildTokenExchangeRequest(alloc, auth_code, bound_port)?;
        defer req.deinit(alloc);
        let resp = client.send(alloc, req)?;
        defer resp.deinit(alloc);
        return TokenInfo.fromJsonAt(alloc, resp.body, now_unix_sec);
    }

    fn tokenAt(*_, alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8), now_unix_sec: i64): TokenInfo! {
        const port: u16? = _.method.effectivePort();
        const url = _.buildAuthUrl(alloc, scopes, port)?;
        defer { unsafe { alloc.free(url); } }
        const auth_code = _.flow_delegate.presentUserUrl(alloc, url, _.method.isInteractive())?;
        defer { unsafe { alloc.free(auth_code); } }
        if (auth_code.len == 0) return OAuthErr.UserError;
        return _.exchangeAuthCodeAt(alloc, client, auth_code, port, now_unix_sec);
    }

    fn tokenFromRedirectCallbackAt(*_, alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8), callback_url: []const u8, bound_port: u16?, now_unix_sec: i64): TokenInfo! {
        const url = _.buildAuthUrl(alloc, scopes, bound_port)?;
        defer { unsafe { alloc.free(url); } }
        const ignored = _.flow_delegate.presentUserUrl(alloc, url, false)?;
        unsafe { alloc.free(ignored); }

        let cb = InstalledFlowCallback.parseFromUrl(alloc, callback_url)?;
        defer cb.deinit(alloc);
        if (cb.error_code != null) return OAuthErr.AuthError;
        if (expected := _.state) {
            if (!cb.verifyState(expected)) return OAuthErr.UserError;
        }
        const code = cb.code ?? return OAuthErr.UserError;
        return _.exchangeAuthCodeAt(alloc, client, code, bound_port, now_unix_sec);
    }

    fn token(*_, alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8)): TokenInfo! {
        return _.tokenAt(alloc, client, scopes, nowUnixSec());
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.app_secret.deinit(alloc);
        _.flow_delegate.deinit(alloc);
        if (p := _.pkce) { let tmp = p; tmp.deinit(alloc); _.pkce = null; }
        if (s := _.state) { unsafe { alloc.free(s); } _.state = null; }
    }
}
