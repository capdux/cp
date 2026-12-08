// openid-client/src/passport.cp — Passport.js-compatible OIDC Strategy with PKCE, state/nonce & proxy host resolution
const std = @import("std");
import { strEq, trim } from "cap:ascii";
import { ParamList } from "../../oauth4webapi/src/index.cp";
import {
    calculatePKCECodeChallenge,
    randomPKCECodeVerifier,
    randomNonce,
    randomState,
    DPoPHandle,
} from "./auth.cp";
import { Configuration } from "./config.cp";
import { AuthUrlParam, AuthCodeChecks, buildAuthorizationUrl } from "./grants.cp";

pub struct PassportRequest {
    pub protocol: []const u8 = "https",
    pub host_header: ([]const u8)? = null,
    pub x_forwarded_host: ([]const u8)? = null,
    pub trust_proxy: bool = false,
    pub original_url: []const u8 = "/callback",
}

pub fn resolveRequestHost(req: *const PassportRequest): ([]const u8)? {
    if (req.trust_proxy) {
        if (xfh := req.x_forwarded_host) {
            if (xfh.len > 0) {
                if (comma := std.mem.indexOfScalar(u8, xfh, ',')) {
                    const first = trim(xfh[0..comma]);
                    if (first.len > 0) return first;
                } else {
                    const trimmed = trim(xfh);
                    if (trimmed.len > 0) return trimmed;
                }
            }
        }
    }
    if (h := req.host_header) {
        if (h.len > 0) return h;
    }
    return null;
}

pub struct PassportAuthOptions {
    pub scope: ([]const u8)? = null,
    pub prompt: ([]const u8)? = null,
    pub login_hint: ([]const u8)? = null,
    pub id_token_hint: ([]const u8)? = null,
    pub callback_url: ([]const u8)? = null,
    pub resource: ([]const u8)? = null,
    pub state: ([]const u8)? = null,
}

pub struct PassportSessionState {
    pub code_verifier: []u8,
    pub state: ([]u8)? = null,
    pub nonce: ([]u8)? = null,
    pub max_age: i64? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.code_verifier);
        if (s := _.state) allocator.free(s);
        if (n := _.nonce) allocator.free(n);
    }

    pub fn toAuthCodeChecks(): AuthCodeChecks {
        return AuthCodeChecks{
            pkce_code_verifier: _.code_verifier,
            expected_state: _.state,
            expected_nonce: _.nonce,
            id_token_expected: true,
            max_age: _.max_age,
        };
    }
}

pub struct PassportAuthorizationRedirect {
    pub redirect_url: []u8,
    pub session_state: PassportSessionState,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.redirect_url);
        _.session_state.deinit(allocator);
    }
}

pub struct PassportStrategyOptions {
    pub config: *const Configuration,
    pub name: ([]const u8)? = null,
    pub session_key: ([]const u8)? = null,
    pub callback_url: ([]const u8)? = null,
    pub scope: ([]const u8)? = null,
    pub resource: ([]const u8)? = null,
    pub use_par: bool = false,
    pub use_jar: bool = false,
    pub pass_req_to_callback: bool = false,
}

pub struct PassportStrategy {
    pub name: []const u8,
    pub session_key: []const u8,
    pub config: *const Configuration,
    pub callback_url: ([]const u8)?,
    pub scope: ([]const u8)?,
    pub resource: ([]const u8)?,
    pub use_par: bool,
    pub use_jar: bool,
    pub pass_req_to_callback: bool,

    pub static fn init(options: PassportStrategyOptions): !PassportStrategy {
        const uri = std.Uri.parse(options.config.server.issuer) catch return error.InvalidConfiguration;
        const host_comp = uri.host orelse return error.InvalidConfiguration;
        const issuer_host = switch (host_comp) {
            .raw => |s| s,
            .percent_encoded => |s| s,
        };
        return PassportStrategy{
            name: options.name orelse issuer_host,
            session_key: options.session_key orelse issuer_host,
            config: options.config,
            callback_url: options.callback_url,
            scope: options.scope,
            resource: options.resource,
            use_par: options.use_par,
            use_jar: options.use_jar,
            pass_req_to_callback: options.pass_req_to_callback,
        };
    }

    pub fn currentUrl(allocator: std.mem.Allocator, req: *const PassportRequest): ![]u8 {
        const h = resolveRequestHost(req) orelse return error.InvalidConfiguration;
        return try std.fmt.allocPrint(allocator, "{s}://{s}{s}", .{ req.protocol, h, req.original_url });
    }

    pub fn buildAuthorizationRedirect(
        allocator: std.mem.Allocator,
        options: PassportAuthOptions,
    ): !PassportAuthorizationRedirect {
        let params: std.ArrayList(AuthUrlParam) = .empty;
        defer params.deinit(allocator);

        const scope_val = options.scope orelse (_.scope orelse "openid");
        try params.append(allocator, AuthUrlParam{ key: "scope", value: scope_val });
        if (p := options.prompt) try params.append(allocator, AuthUrlParam{ key: "prompt", value: p });
        if (lh := options.login_hint) try params.append(allocator, AuthUrlParam{ key: "login_hint", value: lh });
        if (ith := options.id_token_hint) try params.append(allocator, AuthUrlParam{ key: "id_token_hint", value: ith });
        if (res := options.resource orelse _.resource) try params.append(allocator, AuthUrlParam{ key: "resource", value: res });
        if (cb := options.callback_url orelse _.callback_url) try params.append(allocator, AuthUrlParam{ key: "redirect_uri", value: cb });

        const verifier = try randomPKCECodeVerifier(allocator);
        errdefer allocator.free(verifier);
        const challenge = try calculatePKCECodeChallenge(allocator, verifier);
        defer allocator.free(challenge);
        try params.append(allocator, AuthUrlParam{ key: "code_challenge", value: challenge });
        try params.append(allocator, AuthUrlParam{ key: "code_challenge_method", value: "S256" });

        let state_val: []u8 = undefined;
        if (s := options.state) {
            state_val = try allocator.dupe(u8, s);
        } else {
            state_val = try randomState(allocator);
        }
        errdefer allocator.free(state_val);
        try params.append(allocator, AuthUrlParam{ key: "state", value: state_val });

        let nonce_val: ([]u8)? = null;
        errdefer if (n := nonce_val) allocator.free(n);
        if (std.mem.indexOf(u8, _.config.defaultResponseType(), "id_token") != null) {
            nonce_val = try randomNonce(allocator);
            try params.append(allocator, AuthUrlParam{ key: "nonce", value: nonce_val.? });
        }

        const redirect_url = try buildAuthorizationUrl(allocator, _.config, params.items);
        return PassportAuthorizationRedirect{
            redirect_url: redirect_url,
            session_state: PassportSessionState{
                code_verifier: verifier,
                state: state_val,
                nonce: nonce_val,
            },
        };
    }

    pub fn isCallbackRequest(url: []const u8): bool {
        return std.mem.indexOf(u8, url, "code=") != null ||
            std.mem.indexOf(u8, url, "error=") != null ||
            std.mem.indexOf(u8, url, "response=") != null;
    }
}
