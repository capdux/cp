// openid-client/src/auth.cp — Client authentication strategies, PKCE/random helpers, ClientError & DPoPHandle
const std = @import("std");
import { strEq } from "cap:ascii";
import {
    WWW_AUTHENTICATE_CHALLENGE,
    OAuthErrorDetail,
    AuthorizationServer,
    Client,
    ClientAuth,
    ClientAuthMethod as OAuthClientAuthMethod,
    ClientSecretBasic as OAuthClientSecretBasic,
    ClientSecretPost as OAuthClientSecretPost,
    ClientSecretJwt as OAuthClientSecretJwt,
    PrivateKeyJwt as OAuthPrivateKeyJwt,
    TlsClientAuth as OAuthTlsClientAuth,
    None as OAuthNone,
    HttpRequest,
    HttpResponse,
    ParamList,
    Jwk,
    JwsAlg,
    DPoPConfig,
    generateRandomCodeVerifier,
    generateRandomNonce,
    generateRandomState,
    calculatePKCECodeChallenge as oauthCalculatePKCECodeChallenge,
    verifyPKCECodeChallenge as oauthVerifyPKCECodeChallenge,
    createDPoPProof,
    isDPoPNonceError,
    parseWwwAuthenticateChallenges,
} from "../../oauth4webapi/src/index.cp";

pub const skipStateCheck: []const u8 = "__OPENID_CLIENT_SKIP_STATE_CHECK__";
pub const skipSubjectCheck: []const u8 = "__OPENID_CLIENT_SKIP_SUBJECT_CHECK__";

pub err OpenIdClientError {
    InvalidConfiguration,
    InvalidClientAuth,
    InvalidResponse,
    InvalidState,
    InvalidNonce,
    InvalidSubject,
    InvalidIssuer,
    MissingEndpoint,
    MissingIdToken,
    MissingAccessToken,
    InsecureRequestForbidden,
    UnsupportedResponseMode,
    UnsupportedGrantType,
    DeviceAuthorizationPending,
    DeviceSlowDown,
    OutOfMemory,
}

pub struct ClientError {
    pub code: []const u8,
    pub message: []const u8,
    pub status: u16 = 0,
    pub oauth_error: ([]const u8)? = null,
    pub error_description: ([]const u8)? = null,
    pub cause_detail: ([]const u8)? = null,

    pub static fn init(code: []const u8, message: []const u8): ClientError {
        return ClientError{ code: code, message: message };
    }

    pub static fn fromOAuthDetail(detail: OAuthErrorDetail): ClientError {
        return ClientError{
            code: detail.code,
            message: detail.message,
            status: detail.status,
            oauth_error: detail.oauth_error,
            error_description: detail.error_description,
        };
    }

    pub fn isOAuthResponseError(): bool { return _.oauth_error != null; }
    pub fn isServerError(): bool { return _.status >= 500 && _.status < 600; }
}

pub enum ClientAuthKind {
    ClientSecretBasic,
    ClientSecretPost,
    ClientSecretJwt,
    PrivateKeyJwt,
    TlsClientAuth,
    None,
}

pub struct ClientAuthMethod {
    pub kind: ClientAuthKind,
    pub client_secret: ([]const u8)? = null,
    pub jwt_alg: JwsAlg = .HS256,
    pub kid: ([]const u8)? = null,
    pub private_key_material: ([]const u8)? = null,

    pub fn methodName(): []const u8 {
        return switch (_.kind) {
            .ClientSecretBasic => "client_secret_basic",
            .ClientSecretPost => "client_secret_post",
            .ClientSecretJwt => "client_secret_jwt",
            .PrivateKeyJwt => "private_key_jwt",
            .TlsClientAuth => "tls_client_auth",
            .None => "none",
        };
    }

    pub fn toOAuthClientAuth(client: Client): !ClientAuth {
        return switch (_.kind) {
            .ClientSecretBasic => OAuthClientSecretBasic(_.client_secret orelse (client.client_secret orelse return error.InvalidClientAuth)),
            .ClientSecretPost => OAuthClientSecretPost(_.client_secret orelse (client.client_secret orelse return error.InvalidClientAuth)),
            .ClientSecretJwt => OAuthClientSecretJwt(_.client_secret orelse (client.client_secret orelse return error.InvalidClientAuth), _.jwt_alg),
            .PrivateKeyJwt => OAuthPrivateKeyJwt(_.private_key_material orelse return error.InvalidClientAuth, _.jwt_alg, _.kid),
            .TlsClientAuth => OAuthTlsClientAuth(),
            .None => OAuthNone(),
        };
    }
}

pub fn ClientSecretPost(client_secret: ([]const u8)?): ClientAuthMethod {
    return ClientAuthMethod{ kind: .ClientSecretPost, client_secret: client_secret };
}

pub fn ClientSecretBasic(client_secret: ([]const u8)?): ClientAuthMethod {
    return ClientAuthMethod{ kind: .ClientSecretBasic, client_secret: client_secret };
}

pub fn ClientSecretJwt(client_secret: ([]const u8)?, alg: JwsAlg): ClientAuthMethod {
    return ClientAuthMethod{ kind: .ClientSecretJwt, client_secret: client_secret, jwt_alg: alg };
}

pub fn PrivateKeyJwt(private_key_material: []const u8, kid: ([]const u8)?): ClientAuthMethod {
    return ClientAuthMethod{ kind: .PrivateKeyJwt, private_key_material: private_key_material, kid: kid, jwt_alg: .HS256 };
}

pub fn TlsClientAuth(): ClientAuthMethod {
    return ClientAuthMethod{ kind: .TlsClientAuth };
}

pub fn None(): ClientAuthMethod {
    return ClientAuthMethod{ kind: .None };
}

pub fn calculatePKCECodeChallenge(allocator: std.mem.Allocator, code_verifier: []const u8): ![]u8 {
    return try oauthCalculatePKCECodeChallenge(allocator, code_verifier);
}

pub fn verifyPKCECodeChallenge(allocator: std.mem.Allocator, code_verifier: []const u8, expected: []const u8): !bool {
    return try oauthVerifyPKCECodeChallenge(allocator, code_verifier, expected);
}

pub fn randomPKCECodeVerifier(allocator: std.mem.Allocator): ![]u8 {
    return try generateRandomCodeVerifier(allocator);
}

pub fn randomNonce(allocator: std.mem.Allocator): ![]u8 {
    return try generateRandomNonce(allocator);
}

pub fn randomState(allocator: std.mem.Allocator): ![]u8 {
    return try generateRandomState(allocator);
}

pub struct DPoPKeyPair {
    pub public_jwk: Jwk,
    pub private_secret: []const u8,
    pub alg: JwsAlg = .HS256,
}

pub struct DPoPHandle {
    pub key_pair: DPoPKeyPair,
    pub cached_nonce: ([]u8)? = null,
    pub nonce_updates: usize = 0,

    pub static fn init(key_pair: DPoPKeyPair): DPoPHandle {
        return DPoPHandle{ key_pair: key_pair };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (n := _.cached_nonce) {
            unsafe { allocator.free(n); }
            _.cached_nonce = null;
        }
    }

    pub fn updateNonceFromResponse(*_, allocator: std.mem.Allocator, resp: *const HttpResponse): !bool {
        if (new_nonce := resp.dpop_nonce) {
            if (old := _.cached_nonce) unsafe { allocator.free(old); }
            _.cached_nonce = try unsafe { allocator.dupe(u8, new_nonce) };
            _.nonce_updates += 1;
            return true;
        }
        return false;
    }

    pub fn shouldRetryWithNonce(*_, allocator: std.mem.Allocator, resp: *const HttpResponse): !bool {
        const updated = try _.updateNonceFromResponse(allocator, resp);
        if (!updated) return false;
        if (www := resp.www_authenticate) {
            const challenges = try parseWwwAuthenticateChallenges(allocator, www);
            defer {
                let ci: usize = 0;
                while (ci < challenges.len) {
                    challenges[ci].deinit(allocator);
                    ci += 1;
                }
                unsafe { allocator.free(challenges); }
            }
            return isDPoPNonceError(
                OAuthErrorDetail{ code: WWW_AUTHENTICATE_CHALLENGE, message: "challenge" },
                challenges,
            );
        }
        return resp.status == 400 || resp.status == 401;
    }

    pub fn buildProof(
        allocator: std.mem.Allocator,
        method: []const u8,
        url: []const u8,
        access_token: ([]const u8)?,
        now_sec: i64,
    ): ![]u8 {
        const cfg = DPoPConfig{
            alg: _.key_pair.alg,
            jwk: _.key_pair.public_jwk,
            signing_key: _.key_pair.private_secret,
            nonce: _.cached_nonce,
        };
        return try createDPoPProof(allocator, cfg, method, url, access_token, now_sec);
    }

    pub fn attachProof(
        allocator: std.mem.Allocator,
        req: *HttpRequest,
        access_token: ([]const u8)?,
        now_sec: i64,
    ): !void {
        const proof = try _.buildProof(allocator, req.method, req.url, access_token, now_sec);
        defer { unsafe { allocator.free(proof); } }
        try req.setHeader(allocator, "dpop", proof);
    }
}
