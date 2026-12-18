// Type definitions for CP

export error OAuthVaultError { InvalidVerifierLength, InvalidVerifierChar, InvalidParameter, InvalidUrl, InvalidJson, MissingRequiredField, OAuthRemoteError, InvalidMasterKey, InvalidTenantOrProvider, InvalidSealedBlob, DecryptionFailed, OutOfMemory }

export fn fillCsprngBytes(buf: []u8);
export fn freeOwnedSlice(alloc: std.mem.Allocator, s: []u8);
export fn zeroAndFreeOwnedSlice(alloc: std.mem.Allocator, s: []u8);
export fn dupSlice(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn isRfc3986Unreserved(c: u8): bool;
export fn hasControlChar(s: &[]u8): bool;
export fn upperHexDigit(nibble: u8): u8;
export fn lowerHexDigit(nibble: u8): u8;
export fn parseHexNibble(c: u8): u8?;
export fn encodeHexLower(dst: []u8, src: &[]u8);
export fn decodeHexExact(dst: []u8, hex: &[]u8): bool;
export fn appendPercentEncoded(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, input: &[]u8): !void;
export fn appendFormParam(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, first: &mut bool, key: &[]u8, value: &[]u8): !void;
export fn percentEncodeRfc3986(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn isAllowedAuthorizeEndpoint(url: &[]u8): bool;
export class PkcePair {
    alloc: std.mem.Allocator?,
    code_verifier: []u8,
    code_challenge: []u8,
    method: &[]u8,
    alive: bool,
    fn __cp_deinit(_: &mut PkcePair);
    fn deinit(_: auto);
    fn verifier(): &[]u8;
    fn challenge(): &[]u8;
}

export fn isValidPkceVerifier(verifier: &[]u8): bool;
export fn computeS256ChallengeBuf(code_verifier: &[]u8, out: &mut [PKCE_S256_CHALLENGE_LEN]u8): !void;
export fn computeS256Challenge(alloc: std.mem.Allocator, code_verifier: &[]u8): ![]u8;
export fn generatePkceS256WithBytes(alloc: std.mem.Allocator, random_byte_len: usize): !PkcePair;
export fn generatePkceS256(alloc: std.mem.Allocator): !PkcePair;
export fn generateStateToken(alloc: std.mem.Allocator): ![]u8;
export fn verifyStateConstantTime(expected: &[]u8, received: &[]u8): bool;
export class AuthorizeUrlParams {
    authorize_endpoint: &[]u8,
    client_id: &[]u8,
    redirect_uri: &[]u8,
    scope: &[]u8,
    state: &[]u8,
    code_challenge: &[]u8,
    code_challenge_method: &[]u8,
    extra_query: &[]u8,
}

export fn buildAuthorizeUrl(alloc: std.mem.Allocator, params: AuthorizeUrlParams): ![]u8;
export class OAuthProviderConfig {
    preset: OAuthProviderPreset,
    id: &[]u8,
    display_name: &[]u8,
    authorize_endpoint: &[]u8,
    token_endpoint: &[]u8,
    device_authorization_endpoint: &[]u8,
    default_scopes: &[]u8,
    supports_pkce: bool,
    supports_device_code: bool,
}

export enum OAuthProviderPreset {
    OpenAI,
    Anthropic,
    GoogleGemini,
    GitHubCopilot
}

export fn buildTokenExchangeForm(alloc: std.mem.Allocator, client_id: &[]u8, code: &[]u8, redirect_uri: &[]u8, code_verifier: &[]u8, client_secret: &[]u8): ![]u8;
export fn buildRefreshTokenForm(alloc: std.mem.Allocator, client_id: &[]u8, refresh_token: &[]u8, scope: &[]u8, client_secret: &[]u8): ![]u8;
export fn buildDeviceCodeForm(alloc: std.mem.Allocator, client_id: &[]u8, scope: &[]u8): ![]u8;
export fn buildDevicePollForm(alloc: std.mem.Allocator, client_id: &[]u8, device_code: &[]u8, client_secret: &[]u8): ![]u8;
export class JsonCursor {
    src: &[]u8,
    pos: usize,
    fn skipWs(_: auto);
    fn scanRawString(_: auto): !&[]u8;
    fn scanInt64(_: auto): !i64;
    fn skipValue(_: auto): !void;
}

export fn unescapeJsonStringAlloc(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn appendJsonEscapedString(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: &[]u8): !void;
export fn appendInt64Decimal(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: i64): !void;
export class OAuthTokenSet {
    alloc: std.mem.Allocator?,
    access_token: []u8,
    refresh_token: []u8,
    token_type: []u8,
    scope: []u8,
    expires_at_sec: i64,
    alive: bool,
    fn initOwned(alloc: std.mem.Allocator, access_token: &[]u8, refresh_token: &[]u8, token_type: &[]u8, scope: &[]u8, expires_at_sec: i64): !OAuthTokenSet;
    fn __cp_deinit(_: &mut OAuthTokenSet);
    fn deinit(_: auto);
    fn needsRefresh(now_sec: i64, leeway_sec: i64): bool;
    fn isExpired(now_sec: i64): bool;
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn parseTokenResponseJson(alloc: std.mem.Allocator, json: &[]u8, now_sec: i64): !OAuthTokenSet;
export fn buildTenantAad(alloc: std.mem.Allocator, tenant_id: &[]u8, provider: &[]u8): ![]u8;
export fn deriveTenantKey(master_key: &[]u8, tenant_id: &[]u8, provider: &[]u8): ![VAULT_KEY_LEN]u8;
export class TenantTokenVault {
    alloc: std.mem.Allocator?,
    master_key: []u8,
    alive: bool,
    fn init(alloc: std.mem.Allocator, master_key: &[]u8): !TenantTokenVault;
    fn __cp_deinit(_: &mut TenantTokenVault);
    fn deinit(_: auto);
    fn sealTokenWithNonce(alloc: std.mem.Allocator, tenant_id: &[]u8, provider: &[]u8, token: &OAuthTokenSet, nonce: [VAULT_NONCE_LEN]u8): ![]u8;
    fn sealToken(alloc: std.mem.Allocator, tenant_id: &[]u8, provider: &[]u8, token: &OAuthTokenSet): ![]u8;
    fn unsealToken(alloc: std.mem.Allocator, tenant_id: &[]u8, provider: &[]u8, sealed_blob: &[]u8): !OAuthTokenSet;
    fn sealTokenForPreset(alloc: std.mem.Allocator, tenant_id: &[]u8, preset: OAuthProviderPreset, token: &OAuthTokenSet): ![]u8;
    fn unsealTokenForPreset(alloc: std.mem.Allocator, tenant_id: &[]u8, preset: OAuthProviderPreset, sealed_blob: &[]u8): !OAuthTokenSet;
}

