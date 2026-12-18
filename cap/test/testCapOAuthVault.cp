// End-to-end test suite for @agent/oauthVault — Multi-tenant OAuth 2.0 + PKCE (RFC 7636 S256)
// + Device Code Flow (RFC 8628) + ChaCha20-Poly1305 encrypted token vault.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    PKCE_MIN_VERIFIER_LEN,
    PKCE_MAX_VERIFIER_LEN,
    PKCE_S256_CHALLENGE_LEN,
    VAULT_BLOB_VERSION,
    VAULT_KEY_LEN,
    OAuthVaultError,
    PkcePair,
    isValidPkceVerifier,
    computeS256Challenge,
    computeS256ChallengeBuf,
    generatePkceS256,
    generatePkceS256WithBytes,
    generateStateToken,
    verifyStateConstantTime,
    percentEncodeRfc3986,
    AuthorizeUrlParams,
    buildAuthorizeUrl,
    OAuthProviderPreset,
    OAuthProviderConfig,
    buildTokenExchangeForm,
    buildRefreshTokenForm,
    buildDeviceCodeForm,
    buildDevicePollForm,
    OAuthTokenSet,
    parseTokenResponseJson,
    deriveTenantKey,
    TenantTokenVault,
} from "@agent/oauthVault";

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn expectUnsealError(
    vault: *const TenantTokenVault,
    alloc: std.mem.Allocator,
    tenant_id: []const u8,
    provider: []const u8,
    blob: []const u8,
    expected: OAuthVaultError,
): bool {
    let tok = vault.unsealToken(alloc, tenant_id, provider, blob) catch |e| {
        return e == expected;
    };
    tok.deinit();
    return false;
}

fn expectParseError(
    alloc: std.mem.Allocator,
    json: []const u8,
    now_sec: i64,
    expected: OAuthVaultError,
): bool {
    let tok = parseTokenResponseJson(alloc, json, now_sec) catch |e| {
        return e == expected;
    };
    tok.deinit();
    return false;
}

test("1. @agent/oauthVault — RFC 7636 S256 test vector, generatePkceS256, buildAuthorizeUrl & constant-time state", () => {
    const alloc = std.heap.page_allocator;

    // 1a. Exact RFC 7636 Appendix B test vector
    const rfc_verifier = "dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk";
    const rfc_expected = "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM";
    expect(isValidPkceVerifier(rfc_verifier)).toBe(true);
    expect_eq(rfc_verifier.len, PKCE_MIN_VERIFIER_LEN);

    const challenge = computeS256Challenge(alloc, rfc_verifier)?;
    defer alloc.free(challenge);
    expect_eq(challenge.len, PKCE_S256_CHALLENGE_LEN);
    expect(std.mem.eql(u8, challenge, rfc_expected)).toBe(true);
    expect(!containsSubstr(challenge, "=")).toBe(true);

    let stack_ch: [PKCE_S256_CHALLENGE_LEN]u8 = undefined;
    computeS256ChallengeBuf(rfc_verifier, &stack_ch)?;
    expect(std.mem.eql(u8, stack_ch[0..], rfc_expected)).toBe(true);

    // 1b. Reject invalid verifiers (too short, too long, forbidden chars)
    expect(isValidPkceVerifier("too_short_verifier")).toBe(false);
    expect(isValidPkceVerifier("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjX+")).toBe(false);
    expect(isValidPkceVerifier("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjX=")).toBe(false);

    // 1c. CSPRNG PKCE generation (default 32B -> 43 chars, 96B -> 128 chars)
    let p1 = generatePkceS256(alloc)?;
    defer p1.deinit();
    let p2 = generatePkceS256WithBytes(alloc, 96)?;
    defer p2.deinit();

    expect(isValidPkceVerifier(p1.verifier())).toBe(true);
    expect_eq(p1.verifier().len, 43 as usize);
    expect_eq(p1.challenge().len, 43 as usize);
    expect(std.mem.eql(u8, p1.method, "S256")).toBe(true);
    expect_eq(p2.verifier().len, PKCE_MAX_VERIFIER_LEN);
    expect(!std.mem.eql(u8, p1.verifier(), p2.verifier())).toBe(true);

    // Verify p1.challenge() matches recomputed S256(p1.verifier())
    const p1_recomputed = computeS256Challenge(alloc, p1.verifier())?;
    defer alloc.free(p1_recomputed);
    expect(std.mem.eql(u8, p1.challenge(), p1_recomputed)).toBe(true);

    // 1d. Strict RFC 3986 percent-encoding & buildAuthorizeUrl
    const enc = percentEncodeRfc3986(alloc, "a b+c/d:e~f-g_h.i")?;
    defer alloc.free(enc);
    expect(std.mem.eql(u8, enc, "a%20b%2Bc%2Fd%3Ae~f-g_h.i")).toBe(true);

    const state = generateStateToken(alloc)?;
    defer alloc.free(state);
    expect_eq(state.len, 43 as usize);

    const auth_url = buildAuthorizeUrl(alloc, AuthorizeUrlParams {
        authorize_endpoint: "https://auth.openai.com/oauth/authorize",
        client_id: "app_client+123",
        redirect_uri: "http://127.0.0.1:1455/auth/callback",
        scope: "openid profile email offline_access",
        state: state,
        code_challenge: rfc_expected,
        code_challenge_method: "S256",
        extra_query: "prompt=consent",
    })?;
    defer alloc.free(auth_url);

    expect(std.mem.startsWith(u8, auth_url, "https://auth.openai.com/oauth/authorize?")).toBe(true);
    expect(containsSubstr(auth_url, "response_type=code")).toBe(true);
    expect(containsSubstr(auth_url, "client_id=app_client%2B123")).toBe(true);
    expect(containsSubstr(auth_url, "redirect_uri=http%3A%2F%2F127.0.0.1%3A1455%2Fauth%2Fcallback")).toBe(true);
    expect(containsSubstr(auth_url, "scope=openid%20profile%20email%20offline_access")).toBe(true);
    expect(containsSubstr(auth_url, "code_challenge=E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM")).toBe(true);
    expect(containsSubstr(auth_url, "code_challenge_method=S256")).toBe(true);
    expect(containsSubstr(auth_url, "&prompt=consent")).toBe(true);

    // 1e. Constant-time CSRF state verification
    expect(verifyStateConstantTime(state, state)).toBe(true);
    expect(verifyStateConstantTime("abc123", "abc123")).toBe(true);
    expect(verifyStateConstantTime("abc123", "abc124")).toBe(false);
    expect(verifyStateConstantTime("abc123", "abc12")).toBe(false);
    expect(verifyStateConstantTime("", "")).toBe(false);
});

test("2. @agent/oauthVault — Token exchange, refresh, Device Code RFC 8628 forms & parseTokenResponseJson", () => {
    const alloc = std.heap.page_allocator;
    const rfc_verifier = "dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk";

    // 2a. Token exchange form (authorization_code + code_verifier)
    const ex_form = buildTokenExchangeForm(
        alloc,
        "client-001",
        "auth_code/xyz+1",
        "https://app.example.com/cb",
        rfc_verifier,
        "",
    )?;
    defer alloc.free(ex_form);
    expect(std.mem.eql(
        u8,
        ex_form,
        "grant_type=authorization_code&client_id=client-001&code=auth_code%2Fxyz%2B1&redirect_uri=https%3A%2F%2Fapp.example.com%2Fcb&code_verifier=dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk",
    )).toBe(true);

    // 2b. Refresh token form
    const rf_form = buildRefreshTokenForm(
        alloc,
        "client-001",
        "rt_secret/123",
        "openid offline_access",
        "sec=ret",
    )?;
    defer alloc.free(rf_form);
    expect(std.mem.eql(
        u8,
        rf_form,
        "grant_type=refresh_token&client_id=client-001&refresh_token=rt_secret%2F123&scope=openid%20offline_access&client_secret=sec%3Dret",
    )).toBe(true);

    // 2c. RFC 8628 Device Code authorization & polling forms
    const dev_form = buildDeviceCodeForm(alloc, "gh_client_id", "read:user copilot")?;
    defer alloc.free(dev_form);
    expect(std.mem.eql(u8, dev_form, "client_id=gh_client_id&scope=read%3Auser%20copilot")).toBe(true);

    const poll_form = buildDevicePollForm(alloc, "gh_client_id", "dev_code_999", "")?;
    defer alloc.free(poll_form);
    expect(std.mem.eql(
        u8,
        poll_form,
        "grant_type=urn%3Aietf%3Aparams%3Aoauth%3Agrant-type%3Adevice_code&client_id=gh_client_id&device_code=dev_code_999",
    )).toBe(true);

    // 2d. parseTokenResponseJson + needsRefresh window
    const now_sec: i64 = 1700000000;
    const raw_json =
        "{\"access_token\":\"sk-oauth-abc\\\"123\",\"refresh_token\":\"rt-xyz-789\",\"token_type\":\"Bearer\",\"scope\":\"openid email\",\"expires_in\":3600,\"extra\":{\"nested\":[1,2,3]}}";
    let tok = parseTokenResponseJson(alloc, raw_json, now_sec)?;
    defer tok.deinit();

    expect(std.mem.eql(u8, tok.access_token, "sk-oauth-abc\"123")).toBe(true);
    expect(std.mem.eql(u8, tok.refresh_token, "rt-xyz-789")).toBe(true);
    expect(std.mem.eql(u8, tok.token_type, "Bearer")).toBe(true);
    expect(std.mem.eql(u8, tok.scope, "openid email")).toBe(true);
    expect_eq(tok.expires_at_sec, 1700003600 as i64);

    // Not yet due for refresh with 300s leeway at t = now + 3000 (600s left)
    expect(tok.needsRefresh(now_sec + 3000, 300)).toBe(false);
    // Due for refresh with 300s leeway at t = now + 3300 (300s left)
    expect(tok.needsRefresh(now_sec + 3300, 300)).toBe(true);
    // Not expired yet at t = now + 3599, expired at t = now + 3600
    expect(tok.isExpired(now_sec + 3599)).toBe(false);
    expect(tok.isExpired(now_sec + 3600)).toBe(true);

    // 2e. Error responses & missing access_token rejected cleanly
    expect(expectParseError(
        alloc,
        "{\"error\":\"authorization_pending\",\"error_description\":\"waiting\"}",
        now_sec,
        OAuthVaultError.OAuthRemoteError,
    )).toBe(true);
    expect(expectParseError(
        alloc,
        "{\"token_type\":\"Bearer\",\"expires_in\":3600}",
        now_sec,
        OAuthVaultError.MissingRequiredField,
    )).toBe(true);
});

test("3. @agent/oauthVault — TenantTokenVault seal/unseal, cross-tenant AAD/key isolation & tamper detection", () => {
    const alloc = std.heap.page_allocator;
    const master_a = "0123456789abcdef0123456789abcdef";
    const master_b = "fedcba9876543210fedcba9876543210";

    // 3a. Per-tenant HKDF key derivation isolation (including delimiter collision test)
    const k_t1_openai = deriveTenantKey(master_a, "tenant_alpha", "openai")?;
    const k_t2_openai = deriveTenantKey(master_a, "tenant_beta", "openai")?;
    const k_t1_anthropic = deriveTenantKey(master_a, "tenant_alpha", "anthropic")?;
    const k_delim_1 = deriveTenantKey(master_a, "a:b", "c")?;
    const k_delim_2 = deriveTenantKey(master_a, "a", "b:c")?;

    expect_eq(k_t1_openai.len, VAULT_KEY_LEN);
    expect(!std.mem.eql(u8, k_t1_openai[0..], k_t2_openai[0..])).toBe(true);
    expect(!std.mem.eql(u8, k_t1_openai[0..], k_t1_anthropic[0..])).toBe(true);
    expect(!std.mem.eql(u8, k_delim_1[0..], k_delim_2[0..])).toBe(true);

    // 3b. Seal & unseal round-trip with ChaCha20-Poly1305
    let vault = TenantTokenVault.init(alloc, master_a)?;
    defer vault.deinit();

    let orig = OAuthTokenSet.initOwned(
        alloc,
        "eyJhbGciOiJSUzI1NiJ9.tenant-alpha-secret-token",
        "rt_tenant_alpha_refresh_999",
        "Bearer",
        "openid profile offline_access",
        1799999999,
    )?;
    defer orig.deinit();

    const sealed = vault.sealToken(alloc, "tenant_alpha", "openai", &orig)?;
    defer alloc.free(sealed);

    // Verify compact `v1:<nonce_hex>:<ct_tag_hex>` format & no plaintext leakage
    expect(std.mem.startsWith(u8, sealed, "v1:")).toBe(true);
    expect(std.mem.eql(u8, VAULT_BLOB_VERSION, "v1")).toBe(true);
    expect_eq(sealed[27], ':' as u8);
    expect(!containsSubstr(sealed, "tenant-alpha-secret-token")).toBe(true);
    expect(!containsSubstr(sealed, "rt_tenant_alpha_refresh_999")).toBe(true);

    // Unseal under matching (tenant_alpha, openai) succeeds with exact fields
    let unsealed = vault.unsealToken(alloc, "tenant_alpha", "openai", sealed)?;
    defer unsealed.deinit();
    expect(std.mem.eql(u8, unsealed.access_token, orig.access_token)).toBe(true);
    expect(std.mem.eql(u8, unsealed.refresh_token, orig.refresh_token)).toBe(true);
    expect(std.mem.eql(u8, unsealed.token_type, orig.token_type)).toBe(true);
    expect(std.mem.eql(u8, unsealed.scope, orig.scope)).toBe(true);
    expect_eq(unsealed.expires_at_sec, orig.expires_at_sec);

    // 3c. Cross-tenant & cross-provider isolation: Tenant B CANNOT decrypt Tenant A's blob
    expect(expectUnsealError(&vault, alloc, "tenant_beta", "openai", sealed, OAuthVaultError.DecryptionFailed)).toBe(true);
    expect(expectUnsealError(&vault, alloc, "tenant_alpha", "anthropic", sealed, OAuthVaultError.DecryptionFailed)).toBe(true);

    // Wrong master key CANNOT decrypt either
    let vault_other = TenantTokenVault.init(alloc, master_b)?;
    defer vault_other.deinit();
    expect(expectUnsealError(&vault_other, alloc, "tenant_alpha", "openai", sealed, OAuthVaultError.DecryptionFailed)).toBe(true);

    // 3d. Tamper detection: flipping a ciphertext/tag hex char or nonce hex char fails authentication
    let tampered = alloc.alloc(u8, sealed.len) catch return error.OutOfMemory;
    defer alloc.free(tampered);
    std.mem.copyForwards(u8, tampered, sealed);
    // Flip last hex character (inside Poly1305 tag)
    tampered[tampered.len - 1] = if (tampered[tampered.len - 1] == '0') '1' else '0';
    expect(expectUnsealError(&vault, alloc, "tenant_alpha", "openai", tampered, OAuthVaultError.DecryptionFailed)).toBe(true);

    // Restore tag, flip a nonce hex character
    std.mem.copyForwards(u8, tampered, sealed);
    tampered[5] = if (tampered[5] == 'a') 'b' else 'a';
    expect(expectUnsealError(&vault, alloc, "tenant_alpha", "openai", tampered, OAuthVaultError.DecryptionFailed)).toBe(true);

    // Malformed blob format rejected
    expect(expectUnsealError(&vault, alloc, "tenant_alpha", "openai", "v2:00:11", OAuthVaultError.InvalidSealedBlob)).toBe(true);
});

test("4. @agent/oauthVault — Provider presets (OpenAI, Anthropic, GoogleGemini, GitHubCopilot)", () => {
    const alloc = std.heap.page_allocator;

    const openai_cfg = OAuthProviderPreset.OpenAI.config();
    expect(std.mem.eql(u8, openai_cfg.id, "openai")).toBe(true);
    expect(std.mem.startsWith(u8, openai_cfg.authorize_endpoint, "https://auth.openai.com/")).toBe(true);
    expect(std.mem.startsWith(u8, openai_cfg.token_endpoint, "https://auth.openai.com/")).toBe(true);
    expect(openai_cfg.supports_pkce).toBe(true);
    expect(openai_cfg.supports_device_code).toBe(true);

    const anth_cfg = OAuthProviderPreset.Anthropic.config();
    expect(std.mem.eql(u8, anth_cfg.id, "anthropic")).toBe(true);
    expect(std.mem.startsWith(u8, anth_cfg.authorize_endpoint, "https://claude.ai/")).toBe(true);
    expect(std.mem.startsWith(u8, anth_cfg.token_endpoint, "https://console.anthropic.com/")).toBe(true);
    expect(anth_cfg.supports_pkce).toBe(true);
    expect(anth_cfg.supports_device_code).toBe(false);

    const gem_cfg = OAuthProviderPreset.GoogleGemini.config();
    expect(std.mem.eql(u8, gem_cfg.id, "google_gemini")).toBe(true);
    expect(std.mem.startsWith(u8, gem_cfg.authorize_endpoint, "https://accounts.google.com/")).toBe(true);
    expect(std.mem.startsWith(u8, gem_cfg.token_endpoint, "https://oauth2.googleapis.com/")).toBe(true);
    expect(gem_cfg.supports_device_code).toBe(true);

    const gh_cfg = OAuthProviderPreset.GitHubCopilot.config();
    expect(std.mem.eql(u8, gh_cfg.id, "github_copilot")).toBe(true);
    expect(std.mem.startsWith(u8, gh_cfg.device_authorization_endpoint, "https://github.com/login/device/code")).toBe(true);
    expect(gh_cfg.supports_device_code).toBe(true);

    // Preset lookup by canonical id & aliases
    expect((OAuthProviderPreset.fromId("openai") ?? OAuthProviderPreset.Anthropic) == OAuthProviderPreset.OpenAI).toBe(true);
    expect((OAuthProviderPreset.fromId("claude") ?? OAuthProviderPreset.OpenAI) == OAuthProviderPreset.Anthropic).toBe(true);
    expect((OAuthProviderPreset.fromId("gemini") ?? OAuthProviderPreset.OpenAI) == OAuthProviderPreset.GoogleGemini).toBe(true);
    expect((OAuthProviderPreset.fromId("copilot") ?? OAuthProviderPreset.OpenAI) == OAuthProviderPreset.GitHubCopilot).toBe(true);
    expect(OAuthProviderPreset.fromId("unknown_provider") == null).toBe(true);

    // Preset-scoped vault seal/unseal round-trip
    let vault = TenantTokenVault.init(alloc, "super-secret-master-key-32-bytes!")?;
    defer vault.deinit();
    let tok = OAuthTokenSet.initOwned(alloc, "gho_copilot_token_123", "", "Bearer", "read:user", 0)?;
    defer tok.deinit();
    const blob = vault.sealTokenForPreset(alloc, "org_42", OAuthProviderPreset.GitHubCopilot, &tok)?;
    defer alloc.free(blob);
    let decoded = vault.unsealTokenForPreset(alloc, "org_42", OAuthProviderPreset.GitHubCopilot, blob)?;
    defer decoded.deinit();
    expect(std.mem.eql(u8, decoded.access_token, "gho_copilot_token_123")).toBe(true);
    expect(decoded.needsRefresh(1700000000, 300)).toBe(false);
});

test("5. @agent/oauthVault — Zero-leak std.heap.DebugAllocator RAII (~init & deinit) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 5a. Automatic scope-exit `~init()` on PkcePair (no explicit deinit)
        let auto_pkce = generatePkceS256(alloc)?;
        expect_eq(auto_pkce.challenge().len, PKCE_S256_CHALLENGE_LEN);

        // 5b. Explicit `deinit()` + scope-exit `~init()` idempotency on PkcePair
        let manual_pkce = generatePkceS256WithBytes(alloc, 48)?;
        defer manual_pkce.deinit();
        const state = generateStateToken(alloc)?;
        defer alloc.free(state);

        const cfg = OAuthProviderPreset.OpenAI.config();
        const url = buildAuthorizeUrl(alloc, AuthorizeUrlParams {
            authorize_endpoint: cfg.authorize_endpoint,
            client_id: "cid_raii",
            redirect_uri: "http://127.0.0.1:8080/cb",
            scope: cfg.default_scopes,
            state: state,
            code_challenge: manual_pkce.challenge(),
        })?;
        alloc.free(url);

        const ex = buildTokenExchangeForm(alloc, "cid_raii", "code123", "http://127.0.0.1:8080/cb", manual_pkce.verifier(), "")?;
        alloc.free(ex);

        // 5c. Automatic scope-exit `~init()` on OAuthTokenSet parsed from JSON
        let auto_tok = parseTokenResponseJson(
            alloc,
            "{\"access_token\":\"at_raii_1\",\"refresh_token\":\"rt_raii_1\",\"expires_in\":1800,\"scope\":\"openid\"}",
            1700000000,
        )?;

        // 5d. Automatic scope-exit `~init()` on TenantTokenVault + seal/unseal round-trip
        let auto_vault = TenantTokenVault.init(alloc, "raii-master-key-with-enough-entropy")?;
        const sealed = auto_vault.sealTokenForPreset(alloc, "tenant_raii", OAuthProviderPreset.Anthropic, &auto_tok)?;
        defer alloc.free(sealed);

        // Explicit deinit + scope-exit idempotency on unsealed token
        let unsealed = auto_vault.unsealTokenForPreset(alloc, "tenant_raii", OAuthProviderPreset.Anthropic, sealed)?;
        defer unsealed.deinit();
        expect(std.mem.eql(u8, unsealed.access_token, "at_raii_1")).toBe(true);
        expect(std.mem.eql(u8, unsealed.refresh_token, "rt_raii_1")).toBe(true);

        // Verify error paths also free & zeroize cleanly with zero leaks
        expect(expectUnsealError(&auto_vault, alloc, "tenant_other", "anthropic", sealed, OAuthVaultError.DecryptionFailed)).toBe(true);
        expect(expectParseError(alloc, "{\"access_token\":\"partial\",\"bad", 0, OAuthVaultError.InvalidJson)).toBe(true);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
