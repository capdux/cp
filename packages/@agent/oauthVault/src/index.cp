// @agent/oauthVault — Pure-CP multi-tenant OAuth 2.0 + PKCE (RFC 7636 S256)
// + Device Code Flow (RFC 8628) + ChaCha20-Poly1305 encrypted token vault
// for user-owned LLM subscriptions (OpenAI/ChatGPT, Anthropic, Google Gemini, GitHub Copilot).
// Zero external C/FFI deps, tenant-isolated HKDF-SHA256 key derivation,
// and deterministic `~init()` / `deinit()` RAII with `std.crypto.secureZero`.

const std = @import("std");

// ============================================================================
// Constants & Errors
// ============================================================================

/// Minimum RFC 7636 §4.1 code_verifier length (43 unreserved characters).
pub const PKCE_MIN_VERIFIER_LEN: usize = 43;

/// Maximum RFC 7636 §4.1 code_verifier length (128 unreserved characters).
pub const PKCE_MAX_VERIFIER_LEN: usize = 128;

/// Default random byte count for PKCE code_verifier (32 bytes -> 43 base64url chars, 256-bit entropy).
pub const PKCE_DEFAULT_VERIFIER_BYTES: usize = 32;

/// Exact length of an RFC 7636 S256 code_challenge: BASE64URL(SHA256(verifier)) without '=' padding.
pub const PKCE_S256_CHALLENGE_LEN: usize = 43;

/// Sealed vault blob format version prefix (`v1:<nonce_hex>:<ct_tag_hex>`).
pub const VAULT_BLOB_VERSION: []const u8 = "v1";

/// Derived per-tenant symmetric key length in bytes (ChaCha20-Poly1305, 256-bit).
pub const VAULT_KEY_LEN: usize = 32;

/// AEAD nonce length in bytes (ChaCha20-Poly1305 IETF 96-bit nonce).
pub const VAULT_NONCE_LEN: usize = 12;

/// Poly1305 authentication tag length in bytes (128-bit).
pub const VAULT_TAG_LEN: usize = 16;

/// Minimum allowed master key length in bytes (128-bit minimum).
pub const VAULT_MIN_MASTER_KEY_LEN: usize = 16;

const HKDF_VAULT_SALT: []const u8 = "cap.oauth-vault.hkdf.v1";
const DEVICE_CODE_GRANT_TYPE: []const u8 = "urn:ietf:params:oauth:grant-type:device_code";

pub err OAuthVaultError {
    InvalidVerifierLength,
    InvalidVerifierChar,
    InvalidParameter,
    InvalidUrl,
    InvalidJson,
    MissingRequiredField,
    OAuthRemoteError,
    InvalidMasterKey,
    InvalidTenantOrProvider,
    InvalidSealedBlob,
    DecryptionFailed,
    OutOfMemory,
}

// ============================================================================
// Internal Memory & Encoding Helpers
// ============================================================================

fn fillCsprngBytes(buf: []u8) {
    const io = std.Io.Threaded.global_single_threaded.io();
    io.random(buf);
}

fn freeOwnedSlice(alloc: std.mem.Allocator, s: []u8) {
    if (s.len > 0) {
        alloc.free(s);
    }
}

fn zeroAndFreeOwnedSlice(alloc: std.mem.Allocator, s: []u8) {
    if (s.len > 0) {
        std.crypto.secureZero(u8, s);
        alloc.free(s);
    }
}

fn dupSlice(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) {
        return "";
    }
    const buf = alloc.alloc(u8, src.len) catch return OAuthVaultError.OutOfMemory;
    std.mem.copyForwards(u8, buf, src);
    return buf;
}

fn isRfc3986Unreserved(c: u8): bool {
    return (c >= 'A' && c <= 'Z') ||
        (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9') ||
        c == '-' || c == '.' || c == '_' || c == '~';
}

fn hasControlChar(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c < 0x20 || c == 0x7f) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn upperHexDigit(nibble: u8): u8 {
    const n = nibble & 0x0f;
    if (n < 10) {
        return '0' + n;
    }
    return 'A' + (n - 10);
}

fn lowerHexDigit(nibble: u8): u8 {
    const n = nibble & 0x0f;
    if (n < 10) {
        return '0' + n;
    }
    return 'a' + (n - 10);
}

fn parseHexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn encodeHexLower(dst: []u8, src: []const u8) {
    let i: usize = 0;
    while (i < src.len) {
        const b = src[i];
        dst[i * 2] = lowerHexDigit(b >> 4);
        dst[i * 2 + 1] = lowerHexDigit(b & 0x0f);
        i += 1;
    }
}

fn decodeHexExact(dst: []u8, hex: []const u8): bool {
    if (hex.len != dst.len * 2) {
        return false;
    }
    let i: usize = 0;
    while (i < dst.len) {
        const hi = parseHexNibble(hex[i * 2]) ?? return false;
        const lo = parseHexNibble(hex[i * 2 + 1]) ?? return false;
        dst[i] = (hi << 4) | lo;
        i += 1;
    }
    return true;
}

fn appendPercentEncoded(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, input: []const u8): void! {
    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        if (isRfc3986Unreserved(c)) {
            out.append(alloc, c) catch return OAuthVaultError.OutOfMemory;
        } else {
            out.append(alloc, '%') catch return OAuthVaultError.OutOfMemory;
            out.append(alloc, upperHexDigit(c >> 4)) catch return OAuthVaultError.OutOfMemory;
            out.append(alloc, upperHexDigit(c & 0x0f)) catch return OAuthVaultError.OutOfMemory;
        }
        i += 1;
    }
}

fn appendFormParam(
    out: *std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
    first: *bool,
    key: []const u8,
    value: []const u8,
): void! {
    if (!first.*) {
        out.append(alloc, '&') catch return OAuthVaultError.OutOfMemory;
    } else {
        first.* = false;
    }
    appendPercentEncoded(out, alloc, key)?;
    out.append(alloc, '=') catch return OAuthVaultError.OutOfMemory;
    appendPercentEncoded(out, alloc, value)?;
}

/// Strict RFC 3986 §2.3 percent-encoding (uppercase `%XX` for all non-unreserved octets).
pub fn percentEncodeRfc3986(alloc: std.mem.Allocator, input: []const u8): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    appendPercentEncoded(&out, alloc, input)?;
    return out.toOwnedSlice(alloc) catch return OAuthVaultError.OutOfMemory;
}

fn isAllowedAuthorizeEndpoint(url: []const u8): bool {
    if (url.len == 0 || hasControlChar(url)) {
        return false;
    }
    if (std.mem.startsWith(u8, url, "https://") && url.len > 8) {
        return true;
    }
    if (std.mem.startsWith(u8, url, "http://localhost") ||
        std.mem.startsWith(u8, url, "http://127.0.0.1"))
    {
        return true;
    }
    return false;
}

// ============================================================================
// 1. PKCE RFC 7636 (S256) + Authorize URL Builder + Constant-Time State Check
// ============================================================================

/// RFC 7636 PKCE verifier/challenge pair with deterministic `~init()` / `deinit()` RAII.
/// Securely zeroizes `code_verifier` via `std.crypto.secureZero` before releasing memory.
pub struct PkcePair {
    alloc: std.mem.Allocator? = null,
    code_verifier: []u8 = "",
    code_challenge: []u8 = "",
    method: []const u8 = "S256",
    alive: bool = false,

    ~init() {
        if (_.alive) {
            if (a := _.alloc) {
                zeroAndFreeOwnedSlice(a, _.code_verifier);
                freeOwnedSlice(a, _.code_challenge);
            }
            _.code_verifier = "";
            _.code_challenge = "";
            _.alloc = null;
            _.alive = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn verifier(): []const u8 {
        return _.code_verifier;
    }

    pub fn challenge(): []const u8 {
        return _.code_challenge;
    }
}

/// Validates an RFC 7636 §4.1 `code_verifier`: length 43..=128 and unreserved charset only.
pub fn isValidPkceVerifier(verifier: []const u8): bool {
    if (verifier.len < PKCE_MIN_VERIFIER_LEN || verifier.len > PKCE_MAX_VERIFIER_LEN) {
        return false;
    }
    let i: usize = 0;
    while (i < verifier.len) {
        if (!isRfc3986Unreserved(verifier[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Computes RFC 7636 §4.2 S256 challenge `BASE64URL(SHA256(code_verifier))` (no `=` padding)
/// into a caller-provided 43-byte stack buffer.
pub fn computeS256ChallengeBuf(code_verifier: []const u8, out: *[PKCE_S256_CHALLENGE_LEN]u8): void! {
    if (code_verifier.len < PKCE_MIN_VERIFIER_LEN || code_verifier.len > PKCE_MAX_VERIFIER_LEN) {
        return OAuthVaultError.InvalidVerifierLength;
    }
    let i: usize = 0;
    while (i < code_verifier.len) {
        if (!isRfc3986Unreserved(code_verifier[i])) {
            return OAuthVaultError.InvalidVerifierChar;
        }
        i += 1;
    }

    let digest: [32]u8 = undefined;
    defer std.crypto.secureZero(u8, digest[0..]);
    std.crypto.hash.sha2.Sha256.hash(code_verifier, &digest, .{});
    * = std.base64.url_safe_no_pad.Encoder.encode(out[0..], digest[0..]);
}

/// Computes RFC 7636 §4.2 S256 challenge `BASE64URL(SHA256(code_verifier))` without `=` padding.
pub fn computeS256Challenge(alloc: std.mem.Allocator, code_verifier: []const u8): []u8! {
    let stack_out: [PKCE_S256_CHALLENGE_LEN]u8 = undefined;
    computeS256ChallengeBuf(code_verifier, &stack_out)?;
    const buf = alloc.alloc(u8, PKCE_S256_CHALLENGE_LEN) catch return OAuthVaultError.OutOfMemory;
    std.mem.copyForwards(u8, buf, stack_out[0..]);
    return buf;
}

/// Generates a fresh RFC 7636 S256 `PkcePair` using `random_byte_len` CSPRNG bytes (32..=96).
/// 32 bytes -> 43 chars; 48 bytes -> 64 chars; 96 bytes -> 128 chars.
pub fn generatePkceS256WithBytes(alloc: std.mem.Allocator, random_byte_len: usize): PkcePair! {
    if (random_byte_len < 32 || random_byte_len > 96) {
        return OAuthVaultError.InvalidVerifierLength;
    }
    let raw: [96]u8 = undefined;
    defer std.crypto.secureZero(u8, raw[0..]);
    fillCsprngBytes(raw[0..random_byte_len]);

    const enc_len = std.base64.url_safe_no_pad.Encoder.calcSize(random_byte_len);
    const verifier_buf = alloc.alloc(u8, enc_len) catch return OAuthVaultError.OutOfMemory;
    errdefer zeroAndFreeOwnedSlice(alloc, verifier_buf);
    * = std.base64.url_safe_no_pad.Encoder.encode(verifier_buf, raw[0..random_byte_len]);

    const challenge_buf = computeS256Challenge(alloc, verifier_buf)?;
    return PkcePair {
        alloc: alloc,
        code_verifier: verifier_buf,
        code_challenge: challenge_buf,
        method: "S256",
        alive: true,
    };
}

/// Generates a fresh RFC 7636 S256 `PkcePair` with 256 bits of CSPRNG entropy (43-char verifier).
pub fn generatePkceS256(alloc: std.mem.Allocator): PkcePair! {
    return generatePkceS256WithBytes(alloc, PKCE_DEFAULT_VERIFIER_BYTES);
}

/// Generates a 256-bit URL-safe base64url CSRF `state` token (43 chars, no padding).
pub fn generateStateToken(alloc: std.mem.Allocator): []u8! {
    let raw: [32]u8 = undefined;
    defer std.crypto.secureZero(u8, raw[0..]);
    fillCsprngBytes(raw[0..]);
    const out = alloc.alloc(u8, 43) catch return OAuthVaultError.OutOfMemory;
    * = std.base64.url_safe_no_pad.Encoder.encode(out, raw[0..]);
    return out;
}

/// Constant-time CSRF `state` comparison. Rejects empty strings and differing lengths.
pub fn verifyStateConstantTime(expected: []const u8, received: []const u8): bool {
    if (expected.len == 0 || received.len == 0) {
        return false;
    }
    if (expected.len != received.len) {
        return false;
    }
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < expected.len) {
        diff |= expected[i] ^ received[i];
        i += 1;
    }
    return diff == 0;
}

/// Parameters for RFC 6749 §4.1.1 + RFC 7636 §4.3 authorization URL construction.
pub struct AuthorizeUrlParams {
    authorize_endpoint: []const u8 = "",
    client_id: []const u8 = "",
    redirect_uri: []const u8 = "",
    scope: []const u8 = "",
    state: []const u8 = "",
    code_challenge: []const u8 = "",
    code_challenge_method: []const u8 = "S256",
    extra_query: []const u8 = "",
}

/// Builds an RFC 6749 + PKCE authorization URL with strict RFC 3986 percent-encoding.
pub fn buildAuthorizeUrl(alloc: std.mem.Allocator, params: AuthorizeUrlParams): []u8! {
    if (!isAllowedAuthorizeEndpoint(params.authorize_endpoint)) {
        return OAuthVaultError.InvalidUrl;
    }
    if (params.client_id.len == 0 || params.redirect_uri.len == 0 ||
        params.state.len == 0 || params.code_challenge.len == 0)
    {
        return OAuthVaultError.InvalidParameter;
    }
    if (hasControlChar(params.client_id) || hasControlChar(params.redirect_uri) ||
        hasControlChar(params.scope) || hasControlChar(params.state) ||
        hasControlChar(params.code_challenge) || hasControlChar(params.extra_query))
    {
        return OAuthVaultError.InvalidParameter;
    }

    const method = if (params.code_challenge_method.len > 0) params.code_challenge_method else "S256";
    if (!std.mem.eql(u8, method, "S256")) {
        return OAuthVaultError.InvalidParameter;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, params.authorize_endpoint) catch return OAuthVaultError.OutOfMemory;
    const has_query = std.mem.indexOfScalar(u8, params.authorize_endpoint, '?') != null;
    out.append(alloc, if (has_query) '&' else '?') catch return OAuthVaultError.OutOfMemory;

    let first = true;
    appendFormParam(&out, alloc, &first, "response_type", "code")?;
    appendFormParam(&out, alloc, &first, "client_id", params.client_id)?;
    appendFormParam(&out, alloc, &first, "redirect_uri", params.redirect_uri)?;
    if (params.scope.len > 0) {
        appendFormParam(&out, alloc, &first, "scope", params.scope)?;
    }
    appendFormParam(&out, alloc, &first, "state", params.state)?;
    appendFormParam(&out, alloc, &first, "code_challenge", params.code_challenge)?;
    appendFormParam(&out, alloc, &first, "code_challenge_method", method)?;
    if (params.extra_query.len > 0) {
        out.append(alloc, '&') catch return OAuthVaultError.OutOfMemory;
        out.appendSlice(alloc, params.extra_query) catch return OAuthVaultError.OutOfMemory;
    }

    return out.toOwnedSlice(alloc) catch return OAuthVaultError.OutOfMemory;
}

// ============================================================================
// 2. OAuth 2.0 Provider Presets, Form Builders & Token Set Parser
// ============================================================================

/// Canonical OAuth 2.0 endpoint & scope metadata for a user-owned LLM subscription provider.
pub struct OAuthProviderConfig {
    preset: OAuthProviderPreset,
    id: []const u8,
    display_name: []const u8,
    authorize_endpoint: []const u8,
    token_endpoint: []const u8,
    device_authorization_endpoint: []const u8,
    default_scopes: []const u8,
    supports_pkce: bool,
    supports_device_code: bool,
}

/// Built-in OAuth 2.0 provider presets for user-owned LLM subscriptions.
pub enum OAuthProviderPreset {
    OpenAI,
    Anthropic,
    GoogleGemini,
    GitHubCopilot,

    pub fn id(): []const u8 {
        return switch (_) {
            OAuthProviderPreset.OpenAI => "openai",
            OAuthProviderPreset.Anthropic => "anthropic",
            OAuthProviderPreset.GoogleGemini => "google_gemini",
            OAuthProviderPreset.GitHubCopilot => "github_copilot",
        };
    }

    pub fn displayName(): []const u8 {
        return switch (_) {
            OAuthProviderPreset.OpenAI => "OpenAI / ChatGPT",
            OAuthProviderPreset.Anthropic => "Anthropic",
            OAuthProviderPreset.GoogleGemini => "Google Gemini",
            OAuthProviderPreset.GitHubCopilot => "GitHub Copilot",
        };
    }

    pub fn config(): OAuthProviderConfig {
        return switch (_) {
            OAuthProviderPreset.OpenAI => OAuthProviderConfig {
                preset: OAuthProviderPreset.OpenAI,
                id: "openai",
                display_name: "OpenAI / ChatGPT",
                authorize_endpoint: "https://auth.openai.com/oauth/authorize",
                token_endpoint: "https://auth.openai.com/oauth/token",
                device_authorization_endpoint: "https://auth.openai.com/oauth/device/code",
                default_scopes: "openid profile email offline_access",
                supports_pkce: true,
                supports_device_code: true,
            },
            OAuthProviderPreset.Anthropic => OAuthProviderConfig {
                preset: OAuthProviderPreset.Anthropic,
                id: "anthropic",
                display_name: "Anthropic",
                authorize_endpoint: "https://claude.ai/oauth/authorize",
                token_endpoint: "https://console.anthropic.com/v1/oauth/token",
                device_authorization_endpoint: "",
                default_scopes: "org:create_api_key user:profile user:inference",
                supports_pkce: true,
                supports_device_code: false,
            },
            OAuthProviderPreset.GoogleGemini => OAuthProviderConfig {
                preset: OAuthProviderPreset.GoogleGemini,
                id: "google_gemini",
                display_name: "Google Gemini",
                authorize_endpoint: "https://accounts.google.com/o/oauth2/v2/auth",
                token_endpoint: "https://oauth2.googleapis.com/token",
                device_authorization_endpoint: "https://oauth2.googleapis.com/device/code",
                default_scopes: "openid email profile https://www.googleapis.com/auth/cloud-platform",
                supports_pkce: true,
                supports_device_code: true,
            },
            OAuthProviderPreset.GitHubCopilot => OAuthProviderConfig {
                preset: OAuthProviderPreset.GitHubCopilot,
                id: "github_copilot",
                display_name: "GitHub Copilot",
                authorize_endpoint: "https://github.com/login/oauth/authorize",
                token_endpoint: "https://github.com/login/oauth/access_token",
                device_authorization_endpoint: "https://github.com/login/device/code",
                default_scopes: "read:user",
                supports_pkce: true,
                supports_device_code: true,
            },
        };
    }

    pub static fn fromId(id_str: []const u8): OAuthProviderPreset? {
        if (std.mem.eql(u8, id_str, "openai") || std.mem.eql(u8, id_str, "chatgpt")) {
            return OAuthProviderPreset.OpenAI;
        }
        if (std.mem.eql(u8, id_str, "anthropic") || std.mem.eql(u8, id_str, "claude")) {
            return OAuthProviderPreset.Anthropic;
        }
        if (std.mem.eql(u8, id_str, "google_gemini") || std.mem.eql(u8, id_str, "gemini")) {
            return OAuthProviderPreset.GoogleGemini;
        }
        if (std.mem.eql(u8, id_str, "github_copilot") || std.mem.eql(u8, id_str, "copilot")) {
            return OAuthProviderPreset.GitHubCopilot;
        }
        return null;
    }
}

/// Builds an RFC 6749 §4.1.3 + RFC 7636 §4.5 `authorization_code` token exchange form body.
pub fn buildTokenExchangeForm(
    alloc: std.mem.Allocator,
    client_id: []const u8,
    code: []const u8,
    redirect_uri: []const u8,
    code_verifier: []const u8,
    client_secret: []const u8,
): []u8! {
    if (client_id.len == 0 || code.len == 0 || redirect_uri.len == 0) {
        return OAuthVaultError.InvalidParameter;
    }
    if (!isValidPkceVerifier(code_verifier)) {
        return OAuthVaultError.InvalidVerifierChar;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let first = true;
    appendFormParam(&out, alloc, &first, "grant_type", "authorization_code")?;
    appendFormParam(&out, alloc, &first, "client_id", client_id)?;
    appendFormParam(&out, alloc, &first, "code", code)?;
    appendFormParam(&out, alloc, &first, "redirect_uri", redirect_uri)?;
    appendFormParam(&out, alloc, &first, "code_verifier", code_verifier)?;
    if (client_secret.len > 0) {
        appendFormParam(&out, alloc, &first, "client_secret", client_secret)?;
    }
    return out.toOwnedSlice(alloc) catch return OAuthVaultError.OutOfMemory;
}

/// Builds an RFC 6749 §6 `refresh_token` grant form body.
pub fn buildRefreshTokenForm(
    alloc: std.mem.Allocator,
    client_id: []const u8,
    refresh_token: []const u8,
    scope: []const u8,
    client_secret: []const u8,
): []u8! {
    if (client_id.len == 0 || refresh_token.len == 0) {
        return OAuthVaultError.InvalidParameter;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let first = true;
    appendFormParam(&out, alloc, &first, "grant_type", "refresh_token")?;
    appendFormParam(&out, alloc, &first, "client_id", client_id)?;
    appendFormParam(&out, alloc, &first, "refresh_token", refresh_token)?;
    if (scope.len > 0) {
        appendFormParam(&out, alloc, &first, "scope", scope)?;
    }
    if (client_secret.len > 0) {
        appendFormParam(&out, alloc, &first, "client_secret", client_secret)?;
    }
    return out.toOwnedSlice(alloc) catch return OAuthVaultError.OutOfMemory;
}

/// Builds an RFC 8628 §3.1 Device Authorization Request form body.
pub fn buildDeviceCodeForm(
    alloc: std.mem.Allocator,
    client_id: []const u8,
    scope: []const u8,
): []u8! {
    if (client_id.len == 0) {
        return OAuthVaultError.InvalidParameter;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let first = true;
    appendFormParam(&out, alloc, &first, "client_id", client_id)?;
    if (scope.len > 0) {
        appendFormParam(&out, alloc, &first, "scope", scope)?;
    }
    return out.toOwnedSlice(alloc) catch return OAuthVaultError.OutOfMemory;
}

/// Builds an RFC 8628 §3.4 Device Access Token Polling form body.
pub fn buildDevicePollForm(
    alloc: std.mem.Allocator,
    client_id: []const u8,
    device_code: []const u8,
    client_secret: []const u8,
): []u8! {
    if (client_id.len == 0 || device_code.len == 0) {
        return OAuthVaultError.InvalidParameter;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let first = true;
    appendFormParam(&out, alloc, &first, "grant_type", DEVICE_CODE_GRANT_TYPE)?;
    appendFormParam(&out, alloc, &first, "client_id", client_id)?;
    appendFormParam(&out, alloc, &first, "device_code", device_code)?;
    if (client_secret.len > 0) {
        appendFormParam(&out, alloc, &first, "client_secret", client_secret)?;
    }
    return out.toOwnedSlice(alloc) catch return OAuthVaultError.OutOfMemory;
}

// ============================================================================
// Minimal Strict JSON Scanner & Serializer (Zero External Deps)
// ============================================================================

struct JsonCursor {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn scanRawString(*_): []const u8! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return OAuthVaultError.InvalidJson;
        }
        _.pos += 1;
        const start = _.pos;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '\\') {
                _.pos += 2;
                if (_.pos > _.src.len) {
                    return OAuthVaultError.InvalidJson;
                }
                continue;
            }
            if (c == '"') {
                const raw = _.src[start.._.pos];
                _.pos += 1;
                return raw;
            }
            if (c < 0x20) {
                return OAuthVaultError.InvalidJson;
            }
            _.pos += 1;
        }
        return OAuthVaultError.InvalidJson;
    }

    fn scanInt64(*_): i64! {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return OAuthVaultError.InvalidJson;
        }
        let neg = false;
        if (_.src[_.pos] == '-') {
            neg = true;
            _.pos += 1;
        }
        if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
            return OAuthVaultError.InvalidJson;
        }
        let acc: i64 = 0;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c >= '0' && c <= '9') {
                const d: i64 = @intCast(c - '0');
                if (acc > 922337203685477580) {
                    return OAuthVaultError.InvalidJson;
                }
                acc = acc * 10 + d;
                _.pos += 1;
            } else {
                break;
            }
        }
        // Reject fractional/exponent garbage on integer fields cleanly or skip?
        // OAuth expires_in is always an integer, but if a provider returns "3600.0", skip fractional part.
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            _.pos += 1;
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        }
        return if (neg) -acc else acc;
    }

    fn skipValue(*_): void! {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return OAuthVaultError.InvalidJson;
        }
        const c = _.src[_.pos];
        if (c == '"') {
            * = _.scanRawString()?;
            return;
        }
        if (c == '{') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == '}') {
                _.pos += 1;
                return;
            }
            while (true) {
                * = _.scanRawString()?;
                _.skipWs();
                if (_.pos >= _.src.len || _.src[_.pos] != ':') {
                    return OAuthVaultError.InvalidJson;
                }
                _.pos += 1;
                _.skipValue()?;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return OAuthVaultError.InvalidJson;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == '}') {
                    _.pos += 1;
                    return;
                }
                return OAuthVaultError.InvalidJson;
            }
        }
        if (c == '[') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ']') {
                _.pos += 1;
                return;
            }
            while (true) {
                _.skipValue()?;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return OAuthVaultError.InvalidJson;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == ']') {
                    _.pos += 1;
                    return;
                }
                return OAuthVaultError.InvalidJson;
            }
        }
        // Primitive: true, false, null, or number
        const start = _.pos;
        while (_.pos < _.src.len) {
            const ch = _.src[_.pos];
            if (ch == ',' || ch == '}' || ch == ']' || ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
                break;
            }
            _.pos += 1;
        }
        if (_.pos == start) {
            return OAuthVaultError.InvalidJson;
        }
    }
}

fn unescapeJsonStringAlloc(alloc: std.mem.Allocator, raw: []const u8): []u8! {
    if (raw.len == 0) {
        return "";
    }
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer {
        std.crypto.secureZero(u8, out.items);
        out.deinit(alloc);
    }

    let i: usize = 0;
    while (i < raw.len) {
        const c = raw[i];
        if (c == '\\') {
            if (i + 1 >= raw.len) {
                return OAuthVaultError.InvalidJson;
            }
            const esc = raw[i + 1];
            if (esc == '"') {
                out.append(alloc, '"') catch return OAuthVaultError.OutOfMemory;
                i += 2;
            } else if (esc == '\\') {
                out.append(alloc, '\\') catch return OAuthVaultError.OutOfMemory;
                i += 2;
            } else if (esc == '/') {
                out.append(alloc, '/') catch return OAuthVaultError.OutOfMemory;
                i += 2;
            } else if (esc == 'b') {
                out.append(alloc, 0x08) catch return OAuthVaultError.OutOfMemory;
                i += 2;
            } else if (esc == 'f') {
                out.append(alloc, 0x0c) catch return OAuthVaultError.OutOfMemory;
                i += 2;
            } else if (esc == 'n') {
                out.append(alloc, '\n') catch return OAuthVaultError.OutOfMemory;
                i += 2;
            } else if (esc == 'r') {
                out.append(alloc, '\r') catch return OAuthVaultError.OutOfMemory;
                i += 2;
            } else if (esc == 't') {
                out.append(alloc, '\t') catch return OAuthVaultError.OutOfMemory;
                i += 2;
            } else if (esc == 'u') {
                if (i + 6 > raw.len) {
                    return OAuthVaultError.InvalidJson;
                }
                const h0 = parseHexNibble(raw[i + 2]) ?? return OAuthVaultError.InvalidJson;
                const h1 = parseHexNibble(raw[i + 3]) ?? return OAuthVaultError.InvalidJson;
                const h2 = parseHexNibble(raw[i + 4]) ?? return OAuthVaultError.InvalidJson;
                const h3 = parseHexNibble(raw[i + 5]) ?? return OAuthVaultError.InvalidJson;
                const cp: u21 = (@as(u21, h0) << 12) | (@as(u21, h1) << 8) | (@as(u21, h2) << 4) | @as(u21, h3);
                let utf8_buf: [4]u8 = undefined;
                const n = std.unicode.utf8Encode(cp, &utf8_buf) catch return OAuthVaultError.InvalidJson;
                out.appendSlice(alloc, utf8_buf[0..n]) catch return OAuthVaultError.OutOfMemory;
                i += 6;
            } else {
                return OAuthVaultError.InvalidJson;
            }
        } else {
            out.append(alloc, c) catch return OAuthVaultError.OutOfMemory;
            i += 1;
        }
    }
    return out.toOwnedSlice(alloc) catch return OAuthVaultError.OutOfMemory;
}

fn appendJsonEscapedString(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    out.append(alloc, '"') catch return OAuthVaultError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            out.appendSlice(alloc, "\\\"") catch return OAuthVaultError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice(alloc, "\\\\") catch return OAuthVaultError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice(alloc, "\\n") catch return OAuthVaultError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice(alloc, "\\r") catch return OAuthVaultError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice(alloc, "\\t") catch return OAuthVaultError.OutOfMemory;
        } else if (c < 0x20) {
            out.appendSlice(alloc, "\\u00") catch return OAuthVaultError.OutOfMemory;
            out.append(alloc, lowerHexDigit(c >> 4)) catch return OAuthVaultError.OutOfMemory;
            out.append(alloc, lowerHexDigit(c & 0x0f)) catch return OAuthVaultError.OutOfMemory;
        } else {
            out.append(alloc, c) catch return OAuthVaultError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return OAuthVaultError.OutOfMemory;
}

fn appendInt64Decimal(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: i64): void! {
    let buf: [32]u8 = undefined;
    const formatted = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return OAuthVaultError.OutOfMemory;
    out.appendSlice(alloc, formatted) catch return OAuthVaultError.OutOfMemory;
}

/// Owned OAuth 2.0 token set with deterministic `~init()` / `deinit()` RAII.
/// Secret fields (`access_token`, `refresh_token`) are zeroized via `std.crypto.secureZero` before freeing.
pub struct OAuthTokenSet {
    alloc: std.mem.Allocator? = null,
    access_token: []u8 = "",
    refresh_token: []u8 = "",
    token_type: []u8 = "",
    scope: []u8 = "",
    expires_at_sec: i64 = 0,
    alive: bool = false,

    pub static fn initOwned(
        alloc: std.mem.Allocator,
        access_token: []const u8,
        refresh_token: []const u8,
        token_type: []const u8,
        scope: []const u8,
        expires_at_sec: i64,
    ): OAuthTokenSet! {
        if (access_token.len == 0) {
            return OAuthVaultError.MissingRequiredField;
        }
        let out = OAuthTokenSet {
            alloc: alloc,
            expires_at_sec: expires_at_sec,
            alive: true,
        };
        errdefer out.deinit();

        out.access_token = dupSlice(alloc, access_token)?;
        out.refresh_token = dupSlice(alloc, refresh_token)?;
        out.token_type = dupSlice(alloc, if (token_type.len > 0) token_type else "Bearer")?;
        out.scope = dupSlice(alloc, scope)?;
        return out;
    }

    ~init() {
        if (_.alive) {
            if (a := _.alloc) {
                zeroAndFreeOwnedSlice(a, _.access_token);
                zeroAndFreeOwnedSlice(a, _.refresh_token);
                freeOwnedSlice(a, _.token_type);
                freeOwnedSlice(a, _.scope);
            }
            _.access_token = "";
            _.refresh_token = "";
            _.token_type = "";
            _.scope = "";
            _.expires_at_sec = 0;
            _.alloc = null;
            _.alive = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Returns true if the token expires at or before `now_sec + leeway_sec`.
    /// Tokens with `expires_at_sec <= 0` are treated as non-expiring (`false`).
    pub fn needsRefresh(now_sec: i64, leeway_sec: i64): bool {
        if (_.expires_at_sec <= 0) {
            return false;
        }
        const effective_leeway: i64 = if (leeway_sec > 0) leeway_sec else 0;
        const remaining = _.expires_at_sec - now_sec;
        return remaining <= effective_leeway;
    }

    /// Returns true if the token is already expired at `now_sec`.
    pub fn isExpired(now_sec: i64): bool {
        return _.needsRefresh(now_sec, 0);
    }

    /// Serializes the token set into compact canonical JSON for encrypted vault storage.
    pub fn toJsonAlloc(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer {
            std.crypto.secureZero(u8, out.items);
            out.deinit(alloc);
        }

        out.appendSlice(alloc, "{\"access_token\":") catch return OAuthVaultError.OutOfMemory;
        appendJsonEscapedString(&out, alloc, _.access_token)?;
        out.appendSlice(alloc, ",\"refresh_token\":") catch return OAuthVaultError.OutOfMemory;
        appendJsonEscapedString(&out, alloc, _.refresh_token)?;
        out.appendSlice(alloc, ",\"token_type\":") catch return OAuthVaultError.OutOfMemory;
        appendJsonEscapedString(&out, alloc, if (_.token_type.len > 0) _.token_type else "Bearer")?;
        out.appendSlice(alloc, ",\"scope\":") catch return OAuthVaultError.OutOfMemory;
        appendJsonEscapedString(&out, alloc, _.scope)?;
        out.appendSlice(alloc, ",\"expires_at_sec\":") catch return OAuthVaultError.OutOfMemory;
        appendInt64Decimal(&out, alloc, _.expires_at_sec)?;
        out.append(alloc, '}') catch return OAuthVaultError.OutOfMemory;

        return out.toOwnedSlice(alloc) catch return OAuthVaultError.OutOfMemory;
    }
}

/// Parses an RFC 6749 §5.1 / RFC 8628 §3.5 token endpoint JSON response (or vault-stored token JSON)
/// into an RAII-owned `OAuthTokenSet`.
/// Supports relative `expires_in` (converted using `now_sec`) and absolute `expires_at_sec`.
pub fn parseTokenResponseJson(alloc: std.mem.Allocator, json: []const u8, now_sec: i64): OAuthTokenSet! {
    let cur = JsonCursor { src: json };
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') {
        return OAuthVaultError.InvalidJson;
    }
    cur.pos += 1;
    cur.skipWs();

    let out = OAuthTokenSet {
        alloc: alloc,
        alive: true,
    };
    errdefer out.deinit();

    let has_access_token = false;
    let has_token_type = false;
    let has_expires_in = false;
    let expires_in_val: i64 = 0;
    let has_expires_at = false;
    let expires_at_val: i64 = 0;

    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        cur.pos += 1;
        return OAuthVaultError.MissingRequiredField;
    }

    while (true) {
        const key_raw = cur.scanRawString()?;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') {
            return OAuthVaultError.InvalidJson;
        }
        cur.pos += 1;
        cur.skipWs();

        if (std.mem.eql(u8, key_raw, "error")) {
            if (cur.pos < cur.src.len && cur.src[cur.pos] == '"') {
                const err_raw = cur.scanRawString()?;
                if (err_raw.len > 0) {
                    return OAuthVaultError.OAuthRemoteError;
                }
            } else {
                cur.skipValue()?;
            }
        } else if (std.mem.eql(u8, key_raw, "access_token")) {
            const val_raw = cur.scanRawString()?;
            zeroAndFreeOwnedSlice(alloc, out.access_token);
            out.access_token = unescapeJsonStringAlloc(alloc, val_raw)?;
            has_access_token = out.access_token.len > 0;
        } else if (std.mem.eql(u8, key_raw, "refresh_token")) {
            if (cur.pos < cur.src.len && cur.src[cur.pos] == '"') {
                const val_raw = cur.scanRawString()?;
                zeroAndFreeOwnedSlice(alloc, out.refresh_token);
                out.refresh_token = unescapeJsonStringAlloc(alloc, val_raw)?;
            } else {
                cur.skipValue()?;
            }
        } else if (std.mem.eql(u8, key_raw, "token_type")) {
            if (cur.pos < cur.src.len && cur.src[cur.pos] == '"') {
                const val_raw = cur.scanRawString()?;
                freeOwnedSlice(alloc, out.token_type);
                out.token_type = unescapeJsonStringAlloc(alloc, val_raw)?;
                has_token_type = out.token_type.len > 0;
            } else {
                cur.skipValue()?;
            }
        } else if (std.mem.eql(u8, key_raw, "scope")) {
            if (cur.pos < cur.src.len && cur.src[cur.pos] == '"') {
                const val_raw = cur.scanRawString()?;
                freeOwnedSlice(alloc, out.scope);
                out.scope = unescapeJsonStringAlloc(alloc, val_raw)?;
            } else {
                cur.skipValue()?;
            }
        } else if (std.mem.eql(u8, key_raw, "expires_in")) {
            if (cur.pos < cur.src.len && cur.src[cur.pos] == '"') {
                const val_raw = cur.scanRawString()?;
                expires_in_val = std.fmt.parseInt(i64, val_raw, 10) catch return OAuthVaultError.InvalidJson;
                has_expires_in = true;
            } else if (cur.pos < cur.src.len && cur.src[cur.pos] == 'n') {
                cur.skipValue()?;
            } else {
                expires_in_val = cur.scanInt64()?;
                has_expires_in = true;
            }
        } else if (std.mem.eql(u8, key_raw, "expires_at_sec") || std.mem.eql(u8, key_raw, "expires_at")) {
            if (cur.pos < cur.src.len && cur.src[cur.pos] == 'n') {
                cur.skipValue()?;
            } else {
                expires_at_val = cur.scanInt64()?;
                has_expires_at = true;
            }
        } else {
            cur.skipValue()?;
        }

        cur.skipWs();
        if (cur.pos >= cur.src.len) {
            return OAuthVaultError.InvalidJson;
        }
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return OAuthVaultError.InvalidJson;
    }

    cur.skipWs();
    if (cur.pos != cur.src.len) {
        return OAuthVaultError.InvalidJson;
    }

    if (!has_access_token) {
        return OAuthVaultError.MissingRequiredField;
    }
    if (!has_token_type) {
        out.token_type = dupSlice(alloc, "Bearer")?;
    }
    if (has_expires_in) {
        out.expires_at_sec = if (expires_in_val > 0) now_sec + expires_in_val else 0;
    } else if (has_expires_at) {
        out.expires_at_sec = expires_at_val;
    } else {
        out.expires_at_sec = 0;
    }

    return out;
}

// ============================================================================
// 3. Tenant-Isolated Encrypted Token Vault (HKDF-SHA256 + ChaCha20-Poly1305)
// ============================================================================

fn buildTenantAad(alloc: std.mem.Allocator, tenant_id: []const u8, provider: []const u8): []u8! {
    const total = tenant_id.len + 1 + provider.len;
    let buf = alloc.alloc(u8, total) catch return OAuthVaultError.OutOfMemory;
    std.mem.copyForwards(u8, buf[0..tenant_id.len], tenant_id);
    buf[tenant_id.len] = ':';
    std.mem.copyForwards(u8, buf[tenant_id.len + 1 .. total], provider);
    return buf;
}

/// Derives a cryptographically isolated 32-byte per-tenant, per-provider encryption key
/// via RFC 5869 HKDF-SHA256 using length-delimited domain separation.
/// Guarantees that Tenant A and Tenant B always derive completely independent keys
/// even under the same `master_key` and even if IDs contain delimiters.
pub fn deriveTenantKey(master_key: []const u8, tenant_id: []const u8, provider: []const u8): [VAULT_KEY_LEN]u8! {
    if (master_key.len < VAULT_MIN_MASTER_KEY_LEN) {
        return OAuthVaultError.InvalidMasterKey;
    }
    if (tenant_id.len == 0 || provider.len == 0 ||
        hasControlChar(tenant_id) || hasControlChar(provider))
    {
        return OAuthVaultError.InvalidTenantOrProvider;
    }

    // Step 1: HKDF-Extract(salt, master_key) -> PRK (32 bytes)
    let prk: [32]u8 = std.crypto.kdf.hkdf.HkdfSha256.extract(HKDF_VAULT_SALT, master_key);
    defer std.crypto.secureZero(u8, prk[0..]);

    // Step 2: Hash length-delimited context into a fixed 32-byte context digest
    // so arbitrarily long tenant_id/provider values never overflow stack buffers
    // and never collide across delimiter boundaries (e.g. "a:b"+"c" vs "a"+"b:c").
    let ctx_hasher = std.crypto.hash.sha2.Sha256.init(.{});
    ctx_hasher.update("cap:oauth-vault:v1:tenant-key|");
    let len_buf: [32]u8 = undefined;
    const t_len_str = std.fmt.bufPrint(&len_buf, "{d}:", .{tenant_id.len}) catch return OAuthVaultError.OutOfMemory;
    ctx_hasher.update(t_len_str);
    ctx_hasher.update(tenant_id);
    ctx_hasher.update("|");
    const p_len_str = std.fmt.bufPrint(&len_buf, "{d}:", .{provider.len}) catch return OAuthVaultError.OutOfMemory;
    ctx_hasher.update(p_len_str);
    ctx_hasher.update(provider);

    let ctx_digest: [32]u8 = undefined;
    defer std.crypto.secureZero(u8, ctx_digest[0..]);
    ctx_hasher.final(&ctx_digest);

    // Step 3: HKDF-Expand(PRK, info = ctx_digest, L = 32) -> derived key
    let derived: [VAULT_KEY_LEN]u8 = undefined;
    std.crypto.kdf.hkdf.HkdfSha256.expand(derived[0..], ctx_digest[0..], prk);
    return derived;
}

/// Multi-tenant ChaCha20-Poly1305 encrypted token vault with deterministic `~init()` / `deinit()` RAII.
/// Holds an owned copy of `master_key` which is zeroized via `std.crypto.secureZero` on destruction.
/// All derived per-tenant keys and intermediate plaintext token JSON buffers are zeroized immediately after use.
pub struct TenantTokenVault {
    alloc: std.mem.Allocator? = null,
    master_key: []u8 = "",
    alive: bool = false,

    /// Initializes a `TenantTokenVault` with a master key (minimum 16 bytes, recommended 32 bytes).
    pub static fn init(alloc: std.mem.Allocator, master_key: []const u8): TenantTokenVault! {
        if (master_key.len < VAULT_MIN_MASTER_KEY_LEN) {
            return OAuthVaultError.InvalidMasterKey;
        }
        const key_copy = dupSlice(alloc, master_key)?;
        return TenantTokenVault {
            alloc: alloc,
            master_key: key_copy,
            alive: true,
        };
    }

    ~init() {
        if (_.alive) {
            if (a := _.alloc) {
                zeroAndFreeOwnedSlice(a, _.master_key);
            }
            _.master_key = "";
            _.alloc = null;
            _.alive = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Seals an `OAuthTokenSet` for `(tenant_id, provider)` with a caller-supplied 12-byte nonce.
    /// Produces compact blob format: `v1:<24-char-nonce-hex>:<ct_and_16B_tag_hex>`.
    pub fn sealTokenWithNonce(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        provider: []const u8,
        token: *const OAuthTokenSet,
        nonce: [VAULT_NONCE_LEN]u8,
    ): []u8! {
        if (!_.alive || _.master_key.len < VAULT_MIN_MASTER_KEY_LEN) {
            return OAuthVaultError.InvalidMasterKey;
        }
        if (token.access_token.len == 0) {
            return OAuthVaultError.MissingRequiredField;
        }

        let key = deriveTenantKey(_.master_key, tenant_id, provider)?;
        defer std.crypto.secureZero(u8, key[0..]);

        const aad = buildTenantAad(alloc, tenant_id, provider)?;
        defer alloc.free(aad);

        const pt = token.toJsonAlloc(alloc)?;
        defer zeroAndFreeOwnedSlice(alloc, pt);

        const ct = alloc.alloc(u8, pt.len) catch return OAuthVaultError.OutOfMemory;
        defer alloc.free(ct);

        let tag: [VAULT_TAG_LEN]u8 = undefined;
        defer std.crypto.secureZero(u8, tag[0..]);

        std.crypto.aead.chacha_poly.ChaCha20Poly1305.encrypt(ct, &tag, pt, aad, nonce, key);

        // Format: "v1:" (3) + nonce_hex (24) + ":" (1) + ct_hex (pt.len * 2) + tag_hex (32)
        const total_len = 3 + (VAULT_NONCE_LEN * 2) + 1 + (ct.len * 2) + (VAULT_TAG_LEN * 2);
        let blob = alloc.alloc(u8, total_len) catch return OAuthVaultError.OutOfMemory;

        blob[0] = 'v';
        blob[1] = '1';
        blob[2] = ':';
        encodeHexLower(blob[3 .. 3 + 24], nonce[0..]);
        blob[27] = ':';
        const ct_hex_start: usize = 28;
        const ct_hex_end: usize = ct_hex_start + (ct.len * 2);
        encodeHexLower(blob[ct_hex_start..ct_hex_end], ct);
        encodeHexLower(blob[ct_hex_end..total_len], tag[0..]);

        return blob;
    }

    /// Seals an `OAuthTokenSet` for `(tenant_id, provider)` with a fresh OS CSPRNG 96-bit nonce.
    pub fn sealToken(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        provider: []const u8,
        token: *const OAuthTokenSet,
    ): []u8! {
        let nonce: [VAULT_NONCE_LEN]u8 = undefined;
        fillCsprngBytes(nonce[0..]);
        return _.sealTokenWithNonce(alloc, tenant_id, provider, token, nonce);
    }

    /// Unseals and authenticates a `v1:<nonce_hex>:<ct_tag_hex>` blob for `(tenant_id, provider)`.
    /// Fails with `DecryptionFailed` on wrong tenant, wrong provider, wrong master key, or any bit flip.
    pub fn unsealToken(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        provider: []const u8,
        sealed_blob: []const u8,
    ): OAuthTokenSet! {
        if (!_.alive || _.master_key.len < VAULT_MIN_MASTER_KEY_LEN) {
            return OAuthVaultError.InvalidMasterKey;
        }
        // Minimum length: "v1:" (3) + nonce_hex (24) + ":" (1) + tag_hex (32) = 60
        if (sealed_blob.len < 60) {
            return OAuthVaultError.InvalidSealedBlob;
        }
        if (sealed_blob[0] != 'v' || sealed_blob[1] != '1' || sealed_blob[2] != ':' || sealed_blob[27] != ':') {
            return OAuthVaultError.InvalidSealedBlob;
        }

        let nonce: [VAULT_NONCE_LEN]u8 = undefined;
        if (!decodeHexExact(nonce[0..], sealed_blob[3..27])) {
            return OAuthVaultError.InvalidSealedBlob;
        }

        const payload_hex = sealed_blob[28..];
        if ((payload_hex.len & 1) != 0 || payload_hex.len < VAULT_TAG_LEN * 2) {
            return OAuthVaultError.InvalidSealedBlob;
        }

        const raw_len = payload_hex.len / 2;
        const ct_len = raw_len - VAULT_TAG_LEN;

        const raw_buf = alloc.alloc(u8, raw_len) catch return OAuthVaultError.OutOfMemory;
        defer alloc.free(raw_buf);

        if (!decodeHexExact(raw_buf, payload_hex)) {
            return OAuthVaultError.InvalidSealedBlob;
        }

        let tag: [VAULT_TAG_LEN]u8 = undefined;
        std.mem.copyForwards(u8, tag[0..], raw_buf[ct_len..raw_len]);

        let key = deriveTenantKey(_.master_key, tenant_id, provider)?;
        defer std.crypto.secureZero(u8, key[0..]);

        const aad = buildTenantAad(alloc, tenant_id, provider)?;
        defer alloc.free(aad);

        const pt = alloc.alloc(u8, ct_len) catch return OAuthVaultError.OutOfMemory;
        defer zeroAndFreeOwnedSlice(alloc, pt);

        std.crypto.aead.chacha_poly.ChaCha20Poly1305.decrypt(
            pt,
            raw_buf[0..ct_len],
            tag,
            aad,
            nonce,
            key,
        ) catch return OAuthVaultError.DecryptionFailed;

        return parseTokenResponseJson(alloc, pt, 0);
    }

    /// Convenience wrapper sealing a token using a canonical `OAuthProviderPreset`.
    pub fn sealTokenForPreset(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        preset: OAuthProviderPreset,
        token: *const OAuthTokenSet,
    ): []u8! {
        return _.sealToken(alloc, tenant_id, preset.id(), token);
    }

    /// Convenience wrapper unsealing a token using a canonical `OAuthProviderPreset`.
    pub fn unsealTokenForPreset(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        preset: OAuthProviderPreset,
        sealed_blob: []const u8,
    ): OAuthTokenSet! {
        return _.unsealToken(alloc, tenant_id, preset.id(), sealed_blob);
    }
}
