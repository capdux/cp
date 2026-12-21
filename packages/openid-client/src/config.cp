// openid-client/src/config.cp — Configuration, Discovery, Dynamic Client Registration & Config modifiers
const std = @import("std");
import { strEq } from "cap:ascii";
import {
    AuthorizationServer,
    Client,
    HttpRequest,
    HttpResponse,
    RequestOptions,
    JwksCache,
    DiscoveryAlgorithm,
    buildDiscoveryUrl,
    processDiscoveryResponse,
    dynamicClientRegistrationRequest,
    processDynamicClientRegistrationResponse,
} from "../../oauth4webapi/src/index.cp";
import { ClientAuthMethod, ClientSecretBasic, None, DPoPKeyPair, DPoPHandle } from "./auth.cp";

pub struct Configuration {
    pub server: AuthorizationServer,
    pub client: Client,
    pub client_auth: ClientAuthMethod,
    pub jwks_cache: JwksCache = .{},
    pub allow_insecure_requests: bool = false,
    pub timeout_ms: u32 = 30000,
    pub use_jwt_response_mode: bool = false,
    pub use_code_id_token_response_type: bool = false,
    pub use_id_token_response_type: bool = false,
    pub non_repudiation_checks: bool = false,
    pub detached_signature_checks: bool = false,
    pub decrypting_responses_enabled: bool = false,
    pub content_encryption_algs: []const []const u8 = &.{},

    pub static fn init(
        server: AuthorizationServer,
        client_id: []const u8,
        client_secret: ([]const u8)?,
        client_auth: ClientAuthMethod?,
    ): Configuration {
        let client = Client{
            client_id: client_id,
            client_secret: client_secret,
        };
        let resolved_auth = None();
        if (a := client_auth) {
            resolved_auth = a;
        } else if (s := client_secret) {
            resolved_auth = ClientSecretBasic(s);
        }
        client.token_endpoint_auth_method = resolved_auth.methodName();
        return Configuration{
            server: server,
            client: client,
            client_auth: resolved_auth,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.jwks_cache.deinit(allocator);
    }

    pub fn serverMetadata(*_): *const AuthorizationServer {
        return &_.server;
    }

    pub fn clientMetadata(*_): *const Client {
        return &_.client;
    }

    pub fn validateUrlSecurity(url: []const u8): !void {
        if (_.allow_insecure_requests) return;
        if (url.len >= 8 && strEq(url[0..8], "https://")) return;
        return error.InsecureRequestForbidden;
    }

    pub fn defaultResponseType(): []const u8 {
        if (_.use_id_token_response_type) return "id_token";
        if (_.use_code_id_token_response_type) return "code id_token";
        return "code";
    }

    pub fn defaultResponseMode(): ([]const u8)? {
        if (_.use_jwt_response_mode) return "jwt";
        if (_.use_id_token_response_type || _.use_code_id_token_response_type) return "form_post";
        return null;
    }
}

pub fn allowInsecureRequests(config: *Configuration) {
    config.allow_insecure_requests = true;
}

pub fn setJwksCache(config: *Configuration, cache: JwksCache) {
    config.jwks_cache = cache;
}

pub fn getJwksCache(config: *const Configuration): *const JwksCache {
    return &config.jwks_cache;
}

pub fn enableNonRepudiationChecks(config: *Configuration) {
    config.non_repudiation_checks = true;
}

pub fn useJwtResponseMode(config: *Configuration) {
    config.use_jwt_response_mode = true;
}

pub fn enableDetachedSignatureResponseChecks(config: *Configuration) {
    config.detached_signature_checks = true;
}

pub fn useCodeIdTokenResponseType(config: *Configuration) {
    config.use_code_id_token_response_type = true;
    config.use_id_token_response_type = false;
}

pub fn useIdTokenResponseType(config: *Configuration) {
    config.use_id_token_response_type = true;
    config.use_code_id_token_response_type = false;
}

pub fn enableDecryptingResponses(config: *Configuration, content_encryption_algs: []const []const u8) {
    config.decrypting_responses_enabled = true;
    config.content_encryption_algs = content_encryption_algs;
}

pub fn getDPoPHandle(_: *const Configuration, key_pair: DPoPKeyPair): DPoPHandle {
    return DPoPHandle.init(key_pair);
}

pub struct DiscoveryOptions {
    pub algorithm: DiscoveryAlgorithm = DiscoveryAlgorithm.oidc,
    pub allow_insecure: bool = false,
    pub timeout_ms: u32 = 30000,
}

pub fn buildDiscoveryRequest(
    allocator: std.mem.Allocator,
    issuer: []const u8,
    options: DiscoveryOptions,
): !HttpRequest {
    if (!options.allow_insecure) {
        if (issuer.len < 8 || !strEq(issuer[0..8], "https://")) {
            return error.InsecureRequestForbidden;
        }
    }
    const url = try buildDiscoveryUrl(allocator, issuer, options.algorithm, options.allow_insecure);
    errdefer { unsafe { allocator.free(url); } }
    let req = HttpRequest{ method: "GET", url: url };
    errdefer req.deinit(allocator);
    try req.setHeader(allocator, "Accept", "application/json");
    return req;
}

pub fn discoveryFromResponse(
    allocator: std.mem.Allocator,
    expected_issuer: []const u8,
    response: *const HttpResponse,
    client_id: []const u8,
    client_secret: ([]const u8)?,
    client_auth: ClientAuthMethod?,
    options: DiscoveryOptions,
): !Configuration {
    const auth_server = try processDiscoveryResponse(allocator, expected_issuer, response.*);
    let cfg = Configuration.init(auth_server, client_id, client_secret, client_auth);
    cfg.allow_insecure_requests = options.allow_insecure;
    cfg.timeout_ms = options.timeout_ms;
    return cfg;
}

pub fn buildDynamicClientRegistrationRequest(
    allocator: std.mem.Allocator,
    auth_server: *const AuthorizationServer,
    metadata_json: []const u8,
    initial_access_token: ([]const u8)?,
    allow_insecure: bool,
): !HttpRequest {
    return try dynamicClientRegistrationRequest(
        allocator,
        auth_server.*,
        metadata_json,
        initial_access_token,
        RequestOptions{ allow_insecure_requests: allow_insecure },
    );
}

pub fn dynamicClientRegistrationFromResponse(
    allocator: std.mem.Allocator,
    auth_server: AuthorizationServer,
    response: *const HttpResponse,
    client_auth: ClientAuthMethod?,
): !Configuration {
    const cid = try processDynamicClientRegistrationResponse(allocator, response.*);
    return Configuration.init(auth_server, cid, null, client_auth);
}
