// OAuth 2.0 Device Authorization Grant Flow (RFC 8628 / Google OAuth2ForDevices)

const std = @import("std");
import { DeviceAuthResponse, DeviceFlowDelegate } from "./authenticator_delegate.cp";
import { HttpClient, HttpRequest } from "./client.cp";
import { OAuthError, OAuthErr } from "./error.cp";
import { FormPair, formUrlEncodePairs, joinStrings, nowUnixSec } from "./helper.cp";
import { ApplicationSecret, TokenInfo } from "./types.cp";

pub const GOOGLE_DEVICE_CODE_URL: []const u8 = "https://accounts.google.com/o/oauth2/device/code";
pub const GOOGLE_GRANT_TYPE: []const u8 = "http://oauth.net/grant_type/device/1.0";
pub const RFC8628_DEVICE_GRANT_TYPE: []const u8 = "urn:ietf:params:oauth:grant-type:device_code";
pub const SLOW_DOWN_INCREMENT_SECS: u64 = 5;

pub enum DevicePollState: u8 { Authorized, AuthorizationPending, SlowDown, ExpiredToken, AccessDenied, OtherError }

pub struct DevicePollOutcome {
    state: DevicePollState = .AuthorizationPending,
    token: TokenInfo? = null,
    next_interval_secs: u64 = 5,
    err: OAuthError? = null,

    fn isComplete(): bool { return _.state == .Authorized; }
    fn shouldContinuePolling(): bool { return _.state == .AuthorizationPending || _.state == .SlowDown; }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (t := _.token) { let tmp = t; tmp.deinit(alloc); _.token = null; }
        if (e := _.err) { let tmp = e; tmp.deinit(alloc); _.err = null; }
    }
}

/// Implements the OAuth 2.0 Device Flow: request code -> present to user -> poll state machine.
pub struct DeviceFlow {
    app_secret: ApplicationSecret = ApplicationSecret{},
    device_code_url: []u8 = [],
    grant_type: []u8 = [],
    flow_delegate: DeviceFlowDelegate = DeviceFlowDelegate.initDefault(),
    max_poll_attempts: usize = 64,

    static fn init(alloc: std.mem.Allocator, app_secret: ApplicationSecret): DeviceFlow! {
        const durl = unsafe { alloc.dupe(u8, GOOGLE_DEVICE_CODE_URL) }?;
        errdefer { unsafe { alloc.free(durl); } }
        return DeviceFlow{ app_secret: app_secret, device_code_url: durl, grant_type: unsafe { alloc.dupe(u8, GOOGLE_GRANT_TYPE) }? };
    }

    fn setDeviceCodeUrl(*_, alloc: std.mem.Allocator, url: []const u8): ! {
        if (_.device_code_url.len > 0) unsafe { alloc.free(_.device_code_url); }
        _.device_code_url = unsafe { alloc.dupe(u8, url) }?;
    }

    fn setGrantType(*_, alloc: std.mem.Allocator, grant_type: []const u8): ! {
        if (_.grant_type.len > 0) unsafe { alloc.free(_.grant_type); }
        _.grant_type = unsafe { alloc.dupe(u8, grant_type) }?;
    }

    fn buildDeviceCodeRequest(alloc: std.mem.Allocator, scopes: []const ([]const u8)): HttpRequest! {
        const scope_str = joinStrings(alloc, scopes, " ")?;
        defer { unsafe { alloc.free(scope_str); } }
        const pairs: [2]FormPair = [
            FormPair{ key: "client_id", value: _.app_secret.client_id },
            FormPair{ key: "scope", value: scope_str },
        ];
        const body = formUrlEncodePairs(alloc, &pairs)?;
        defer { unsafe { alloc.free(body); } }
        return HttpRequest.postForm(alloc, _.device_code_url, body);
    }

    fn buildPollTokenRequest(alloc: std.mem.Allocator, device_code: []const u8): HttpRequest! {
        const pairs: [4]FormPair = [
            FormPair{ key: "client_id", value: _.app_secret.client_id },
            FormPair{ key: "client_secret", value: _.app_secret.client_secret },
            FormPair{ key: "code", value: device_code },
            FormPair{ key: "grant_type", value: _.grant_type },
        ];
        const body = formUrlEncodePairs(alloc, &pairs)?;
        defer { unsafe { alloc.free(body); } }
        return HttpRequest.postForm(alloc, _.app_secret.token_uri, body);
    }

    fn requestCodeAt(alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8), now_unix_sec: i64): DeviceAuthResponse! {
        let req = _.buildDeviceCodeRequest(alloc, scopes)?;
        defer req.deinit(alloc);
        let resp = client.send(alloc, req)?;
        defer resp.deinit(alloc);
        return DeviceAuthResponse.fromJsonAt(alloc, resp.body, now_unix_sec);
    }

    fn stepPollAt(alloc: std.mem.Allocator, client: *HttpClient, device_code: []const u8, current_interval_secs: u64, now_unix_sec: i64): DevicePollOutcome! {
        let req = _.buildPollTokenRequest(alloc, device_code)?;
        defer req.deinit(alloc);
        let resp = client.send(alloc, req)?;
        defer resp.deinit(alloc);

        let parsed = TokenInfo.parseFromJsonAt(alloc, resp.body, now_unix_sec)?;
        if (tok := parsed.token) {
            parsed.token = null;
            parsed.deinit(alloc);
            return DevicePollOutcome{ state: .Authorized, token: tok, next_interval_secs: current_interval_secs };
        }
        if (ae := parsed.auth_error) {
            const code = ae.error_code;
            const rich_err = parsed.err;
            parsed.err = null;
            parsed.deinit(alloc);
            if (code == .AuthorizationPending) {
                if (e := rich_err) { let tmp = e; tmp.deinit(alloc); }
                return DevicePollOutcome{ state: .AuthorizationPending, next_interval_secs: current_interval_secs };
            }
            if (code == .SlowDown) {
                if (e := rich_err) { let tmp = e; tmp.deinit(alloc); }
                return DevicePollOutcome{ state: .SlowDown, next_interval_secs: current_interval_secs + SLOW_DOWN_INCREMENT_SECS };
            }
            const mapped: DevicePollState = if (code == .ExpiredToken) .ExpiredToken else if (code == .AccessDenied) .AccessDenied else .OtherError;
            return DevicePollOutcome{ state: mapped, next_interval_secs: current_interval_secs, err: rich_err };
        }
        const other_err = parsed.err;
        parsed.err = null;
        parsed.deinit(alloc);
        return DevicePollOutcome{ state: .OtherError, next_interval_secs: current_interval_secs, err: other_err };
    }

    fn waitForDeviceTokenAt(alloc: std.mem.Allocator, client: *HttpClient, device_auth_resp: DeviceAuthResponse, start_unix_sec: i64): TokenInfo! {
        let interval = device_auth_resp.interval_secs;
        let sim_now = start_unix_sec;
        let attempt: usize = 0;
        while (attempt < _.max_poll_attempts) : (attempt += 1) {
            sim_now += @as(i64, @intCast(interval));
            if (sim_now > device_auth_resp.expires_at) return OAuthErr.AuthError;
            let outcome = _.stepPollAt(alloc, client, device_auth_resp.device_code, interval, sim_now)?;
            if (outcome.state == .Authorized) {
                const tok = outcome.token.?;
                outcome.token = null;
                outcome.deinit(alloc);
                return tok;
            }
            const st = outcome.state;
            interval = outcome.next_interval_secs;
            outcome.deinit(alloc);
            if (st != .AuthorizationPending && st != .SlowDown) return OAuthErr.AuthError;
        }
        return OAuthErr.AuthError;
    }

    fn tokenAt(*_, alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8), now_unix_sec: i64): TokenInfo! {
        let auth_resp = _.requestCodeAt(alloc, client, scopes, now_unix_sec)?;
        defer auth_resp.deinit(alloc);
        _.flow_delegate.presentUserCode(alloc, auth_resp)?;
        return _.waitForDeviceTokenAt(alloc, client, auth_resp, now_unix_sec);
    }

    fn token(*_, alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8)): TokenInfo! {
        return _.tokenAt(alloc, client, scopes, nowUnixSec());
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.app_secret.deinit(alloc);
        if (_.device_code_url.len > 0) unsafe { alloc.free(_.device_code_url); }
        if (_.grant_type.len > 0) unsafe { alloc.free(_.grant_type); }
        _.device_code_url = [];
        _.grant_type = [];
        _.flow_delegate.deinit(alloc);
    }
}
