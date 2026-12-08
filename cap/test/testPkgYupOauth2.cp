// Comprehensive test suite for packages/yup-oauth2 (yup-oauth2@12.1.2 pure-CP port)

const std = @import("std");
import { strEq } from "cap:ascii";
import { exists, remove } from "cap:fs";
import { PkceMethod } from "cap:oauth2";
import {
    OAuthErr,
    AuthErrorCode,
    AuthError,
    SendError,
    SendErrorKind,
    TokenStorageError,
    TokenStorageErrorKind,
    CredentialSourceError,
    CredentialSourceErrorKind,
    OAuthError,
    ErrorKind,
    TokenType,
    AccessToken,
    TokenInfo,
    ApplicationSecret,
    ConsoleApplicationSecret,
    FormPair,
    joinStrings,
    normalizeScopes,
    formUrlEncodePairs,
    formUrlDecodePairs,
    parseApplicationSecret,
    parsePemPrivateKey,
    HttpClient,
    MockHttpClient,
    ScopeSet,
    FilterResponse,
    MemoryStorage,
    DiskStorage,
    DeviceAuthResponse,
    DeviceFlowDelegate,
    InstalledFlowDelegate,
    InstalledFlowReturnMethod,
    InstalledFlowCallback,
    authCodeFromUrl,
    buildAuthenticationRequestUrl,
    InstalledFlow,
    DeviceFlow,
    DevicePollState,
    ServiceAccountKey,
    JwtClaims,
    JwtSigner,
    ServiceAccountFlowOpts,
    ServiceAccountFlow,
    generateAccessTokenUri,
    generateIdTokenUri,
    ServiceAccountImpersonationFlow,
    AuthorizedUserSecret,
    AuthorizedUserFlow,
    ApplicationDefaultCredentialsFlowOpts,
    ApplicationDefaultCredentialsFlow,
    discoverAdcFromEnvValue,
    ExternalAccountSecret,
    ExternalAccountFlow,
    RefreshFlow,
    AccessTokenAuthenticator,
    InstalledFlowAuthenticator,
    DeviceFlowAuthenticator,
    ServiceAccountAuthenticator,
    ServiceAccountImpersonationAuthenticator,
    ApplicationDefaultCredentialsAuthenticator,
    AuthorizedUserAuthenticator,
    ExternalAccountAuthenticator,
} from "yup-oauth2";

fn assertTrue(cond: bool): ! {
    if (!cond) return error.TestFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): ! {
    if (!strEq(actual, expected)) {
        std.debug.print("ASSERT FAILED:\n  actual:   {s}\n  expected: {s}\n", .{ actual, expected });
        return error.TestFailed;
    }
}

const SAMPLE_CONSOLE_SECRET: []const u8 =
    "{\"installed\":{\"auth_uri\":\"https://accounts.google.com/o/oauth2/auth\"," ++
    "\"client_secret\":\"UqkDJd5RFwnHoiG5x5Rub8SI\",\"token_uri\":\"https://accounts.google.com/o/oauth2/token\"," ++
    "\"client_email\":\"\",\"redirect_uris\":[\"urn:ietf:wg:oauth:2.0:oob\",\"oob\"]," ++
    "\"client_x509_cert_url\":\"\",\"client_id\":\"14070749909-vgip2f1okm7bkvajhi9jugan6126io9v.apps.googleusercontent.com\"," ++
    "\"auth_provider_x509_cert_url\":\"https://www.googleapis.com/oauth2/v1/certs\"}}";

const SAMPLE_PEM_KEY: []const u8 =
    "-----BEGIN PRIVATE KEY-----\n" ++
    "MIIBVQIBADANBgkqhkiG9w0BAQEFAASCAT8wggE7AgEAAkEA0Z3VS5JJcds3xfn/\n" ++
    "ygWyF8PbnGy0AHB7Mhg3l1Z2e4f0e4f0e4f0e4f0e4f0e4f0e4f0e4f0e4f0e4f0\n" ++
    "-----END PRIVATE KEY-----\n";

fn testErrorsAndTypes(alloc: std.mem.Allocator): ! {
    // AuthErrorCode roundtrip
    assertTrue(AuthErrorCode.fromString("invalid_request") == .InvalidRequest)?;
    assertTrue(AuthErrorCode.fromString("invalid_client") == .InvalidClient)?;
    assertTrue(AuthErrorCode.fromString("invalid_grant") == .InvalidGrant)?;
    assertTrue(AuthErrorCode.fromString("unauthorized_client") == .UnauthorizedClient)?;
    assertTrue(AuthErrorCode.fromString("unsupported_grant_type") == .UnsupportedGrantType)?;
    assertTrue(AuthErrorCode.fromString("invalid_scope") == .InvalidScope)?;
    assertTrue(AuthErrorCode.fromString("access_denied") == .AccessDenied)?;
    assertTrue(AuthErrorCode.fromString("expired_token") == .ExpiredToken)?;
    assertTrue(AuthErrorCode.fromString("authorization_pending") == .AuthorizationPending)?;
    assertTrue(AuthErrorCode.fromString("slow_down") == .SlowDown)?;
    assertTrue(AuthErrorCode.fromString("custom_err") == .Other)?;
    assertTrue(AuthErrorCode.AuthorizationPending.isDevicePollRetryable())?;
    assertTrue(AuthErrorCode.ExpiredToken.isTerminalDeviceError())?;

    // AuthError JSON parse & Display format
    let ae_opt = AuthError.fromJson(alloc, "{\"error\":\"invalid_grant\",\"error_description\":\"Token expired\",\"error_uri\":\"https://example.com/err\"}")?;
    assertTrue(ae_opt != null)?;
    let ae = ae_opt.?;
    defer ae.deinit(alloc);
    const ae_fmt = ae.format(alloc)?;
    defer alloc.free(ae_fmt);
    assertEqStr(ae_fmt, "invalid_grant: Token expired; See https://example.com/err for more info")?;

    let rich = OAuthError.fromAuthError(alloc, ae)?;
    defer rich.deinit(alloc);
    assertTrue(rich.isAuthErrorCode(.InvalidGrant))?;
    const rich_fmt = rich.format(alloc)?;
    defer alloc.free(rich_fmt);
    assertTrue(std.mem.indexOf(u8, rich_fmt, "Server error: invalid_grant") != null)?;

    let se = SendError.timeout();
    const se_fmt = se.format(alloc)?;
    defer alloc.free(se_fmt);
    assertEqStr(se_fmt, "Request timed out")?;

    let tse = TokenStorageError.init(alloc, .Io, "disk full")?;
    defer tse.deinit(alloc);
    const tse_fmt = tse.format(alloc)?;
    defer alloc.free(tse_fmt);
    assertEqStr(tse_fmt, "I/O error: disk full")?;

    let cse = CredentialSourceError.init(alloc, .MissingJsonField, "access_token")?;
    defer cse.deinit(alloc);
    const cse_fmt = cse.format(alloc)?;
    defer alloc.free(cse_fmt);
    assertEqStr(cse_fmt, "JSON credential source is missing field access_token")?;

    // TokenType & TokenInfo parsing
    assertTrue(TokenType.fromStr("Bearer") == .Bearer)?;
    assertTrue(TokenType.fromStr("bearer") == .Bearer)?;
    assertTrue(TokenType.fromStr("MAC") == .Unknown)?;

    // ID token only -> default 1h expiry
    let id_only = TokenInfo.fromJsonAt(alloc, "{\"id_token\":\"id_jwt_1\"}", 1000)?;
    defer id_only.deinit(alloc);
    assertEqStr(id_only.id_token.?, "id_jwt_1")?;
    assertTrue(id_only.access_token == null)?;
    assertTrue(id_only.expires_at.? == 4600)?;

    // Access + ID token without expires_in -> no default expiry
    let both = TokenInfo.fromJsonAt(alloc, "{\"access_token\":\"acc\",\"id_token\":\"id\"}", 1000)?;
    defer both.deinit(alloc);
    assertEqStr(both.access_token.?, "acc")?;
    assertEqStr(both.id_token.?, "id")?;
    assertTrue(both.expires_at == null)?;

    // AccessToken expiry 60s safety margin
    let exp_tok = TokenInfo.fromJsonAt(alloc, "{\"access_token\":\"tok\",\"token_type\":\"Bearer\",\"expires_in\":300}", 1000)?;
    defer exp_tok.deinit(alloc);
    let at = AccessToken.fromTokenInfo(alloc, exp_tok)?;
    defer at.deinit(alloc);
    assertTrue(!at.isExpiredAt(1239))?;
    assertTrue(at.isExpiredAt(1240))?;
    assertTrue(at.isExpiredAt(1300))?;

    // ConsoleApplicationSecret parsing
    let console = ConsoleApplicationSecret.fromJson(alloc, SAMPLE_CONSOLE_SECRET)?;
    assertTrue(console.installed != null && console.web == null)?;
    let secret = console.intoApplicationSecret(alloc)?;
    defer secret.deinit(alloc);
    assertEqStr(secret.client_secret, "UqkDJd5RFwnHoiG5x5Rub8SI")?;
    assertTrue(secret.redirect_uris.len == 2)?;
}

fn testHelpersAndStorage(alloc: std.mem.Allocator): ! {
    const raw_scopes: [4][]const u8 = [ "b", "a", "b", "c" ];
    const norm = normalizeScopes(alloc, &raw_scopes)?;
    defer alloc.free(norm);
    assertTrue(norm.len == 3)?;
    assertEqStr(norm[0], "a")?;
    assertEqStr(norm[1], "b")?;
    assertEqStr(norm[2], "c")?;

    const joined = joinStrings(alloc, norm, " ")?;
    defer alloc.free(joined);
    assertEqStr(joined, "a b c")?;

    const pairs: [2]FormPair = [
        FormPair{ key: "scope", value: "email profile" },
        FormPair{ key: "code", value: "ab/c+d" },
    ];
    const encoded = formUrlEncodePairs(alloc, &pairs)?;
    defer alloc.free(encoded);
    assertEqStr(encoded, "scope=email+profile&code=ab%2Fc%2Bd")?;

    const decoded = formUrlDecodePairs(alloc, encoded)?;
    defer {
        for (*p of decoded) p.deinit(alloc);
        alloc.free(decoded);
    }
    assertTrue(decoded.len == 2)?;
    assertEqStr(decoded[0].value, "email profile")?;
    assertEqStr(decoded[1].value, "ab/c+d")?;

    // ScopeFilter bloom filter & ScopeHash order-independence
    const s_foo: [1][]const u8 = ["foo"];
    const s_bar: [1][]const u8 = ["bar"];
    const s_fb: [2][]const u8 = [ "foo", "bar" ];
    const s_bf: [2][]const u8 = [ "bar", "foo" ];

    const set_foo = ScopeSet.fromScopes(&s_foo);
    const set_bar = ScopeSet.fromScopes(&s_bar);
    const set_fb = ScopeSet.fromScopes(&s_fb);
    const set_bf = ScopeSet.fromScopes(&s_bf);

    assertTrue(set_fb.hash.eql(set_bf.hash))?;
    assertTrue(set_foo.filter.isSubsetOf(set_fb.filter) == .Maybe)?;
    assertTrue(set_bar.filter.isSubsetOf(set_fb.filter) == .Maybe)?;
    assertTrue(set_foo.filter.isSubsetOf(set_bar.filter) == .No)?;
    assertTrue(set_fb.filter.isSubsetOf(set_foo.filter) == .No)?;

    // MemoryStorage exact + superset lookup + expiration eviction
    let mem = MemoryStorage.init();
    defer mem.deinit(alloc);
    let tok1 = TokenInfo.init(alloc, "tok_fb", "ref_fb", 2000, null)?;
    defer tok1.deinit(alloc);
    mem.set(alloc, &s_fb, tok1)?;

    // Superset match: requesting ["foo"] returns token cached for ["foo", "bar"]
    let found_sub = (mem.get(alloc, &s_foo)?) ?? return error.TestFailed;
    defer found_sub.deinit(alloc);
    assertEqStr(found_sub.access_token.?, "tok_fb")?;

    assertTrue(mem.invalidateExpired(alloc, 1900) == 0)?;
    assertTrue(mem.invalidateExpired(alloc, 1950) == 1)?;
    assertTrue(mem.len() == 0)?;

    // DiskStorage persistence roundtrip
    const cache_path = "/tmp/yup_oauth2_test_tokencache.json";
    if (exists(cache_path)) remove(cache_path);
    defer if (exists(cache_path)) remove(cache_path);
    {
        let disk1 = DiskStorage.open(alloc, cache_path)?;
        defer disk1.deinit(alloc);
        assertTrue((disk1.get(alloc, &s_foo)?) == null)?;
        disk1.set(alloc, &s_foo, tok1)?;
    }
    {
        let disk2 = DiskStorage.open(alloc, cache_path)?;
        defer disk2.deinit(alloc);
        let loaded = (disk2.get(alloc, &s_foo)?) ?? return error.TestFailed;
        defer loaded.deinit(alloc);
        assertEqStr(loaded.access_token.?, "tok_fb")?;
        assertEqStr(loaded.refresh_token.?, "ref_fb")?;
        assertTrue(loaded.expires_at.? == 2000)?;
    }
}

fn testInstalledAndDeviceFlows(alloc: std.mem.Allocator): ! {
    // Upstream exact URL builder assertions
    const scopes: [2][]const u8 = [ "email", "profile" ];
    const url1 = buildAuthenticationRequestUrl(
        alloc,
        "https://accounts.google.com/o/oauth2/auth",
        "812741506391-test.apps.googleusercontent.com",
        &scopes,
        null,
        false,
        null,
        null,
        null,
    )?;
    defer alloc.free(url1);
    assertEqStr(
        url1,
        "https://accounts.google.com/o/oauth2/auth?scope=email%20profile&access_type=offline&redirect_uri=urn:ietf:wg:oauth:2.0:oob&response_type=code&client_id=812741506391-test.apps.googleusercontent.com",
    )?;

    const url2 = buildAuthenticationRequestUrl(
        alloc,
        "https://accounts.google.com/o/oauth2/auth?unknown=testing",
        "cid123",
        &scopes,
        "http://localhost:8080",
        true,
        "csrf_xyz",
        "challenge_abc",
        "S256",
    )?;
    defer alloc.free(url2);
    assertTrue(std.mem.indexOf(u8, url2, "?unknown=testing&scope=email%20profile") != null)?;
    assertTrue(std.mem.indexOf(u8, url2, "&prompt=select_account+consent") != null)?;
    assertTrue(std.mem.indexOf(u8, url2, "&state=csrf_xyz") != null)?;
    assertTrue(std.mem.indexOf(u8, url2, "&code_challenge=challenge_abc&code_challenge_method=S256") != null)?;

    // Callback URL parsing (matches upstream `http://example.com:1234/?code=ab/c%2Fd#`)
    const extracted = (authCodeFromUrl(alloc, "http://example.com:1234/?code=ab/c%2Fd#")?) ?? return error.TestFailed;
    defer alloc.free(extracted);
    assertEqStr(extracted, "ab/c/d")?;

    let cb = InstalledFlowCallback.parseFromUrl(alloc, "http://localhost:8080/?code=my_code&state=st42")?;
    defer cb.deinit(alloc);
    assertTrue(cb.hasCode() && cb.verifyState("st42") && !cb.verifyState("wrong"))?;
    let cb_resp = cb.buildHttpResponse(alloc)?;
    defer cb_resp.deinit(alloc);
    assertTrue(cb_resp.status == 200)?;

    // InstalledFlow end-to-end with PKCE + MockHttpClient + RefreshFlow via Authenticator
    let mock = MockHttpClient.init();
    defer mock.deinit(alloc);
    mock.enqueueResponse(alloc, "https://accounts.google.com/o/oauth2/token", 200, "{\"access_token\":\"inst_tok_1\",\"refresh_token\":\"inst_ref_1\",\"token_type\":\"Bearer\",\"expires_in\":3600}")?;
    mock.enqueueResponse(alloc, "https://accounts.google.com/o/oauth2/token", 200, "{\"access_token\":\"inst_tok_2\",\"token_type\":\"Bearer\",\"expires_in\":3600}")?;

    const secret = parseApplicationSecret(alloc, SAMPLE_CONSOLE_SECRET)?;
    let builder = InstalledFlowAuthenticator.withClient(secret, InstalledFlowReturnMethod.interactive(), HttpClient.withMock(*mock));
    defer builder.deinit(alloc);
    const dlg = InstalledFlowDelegate.withInteractiveCode(alloc, "auth_code_999")?;
    * = builder.withInstalledFlowDelegate(alloc, dlg);
    * = builder.forceAccountSelection(true);
    let auth = builder.build(alloc)?;
    defer auth.deinit(alloc);

    let t1 = auth.tokenAt(alloc, &scopes, 1000)?;
    defer t1.deinit(alloc);
    assertEqStr(t1.token().?, "inst_tok_1")?;
    assertTrue(mock.requestCount() == 1)?;

    // Cached hit (no HTTP request)
    let t1_cached = auth.tokenAt(alloc, &scopes, 1500)?;
    defer t1_cached.deinit(alloc);
    assertEqStr(t1_cached.token().?, "inst_tok_1")?;
    assertTrue(mock.requestCount() == 1)?;

    // Expired at t=4600 -> triggers RefreshFlow automatically
    let t2 = auth.tokenAt(alloc, &scopes, 4600)?;
    defer t2.deinit(alloc);
    assertEqStr(t2.token().?, "inst_tok_2")?;
    assertTrue(mock.requestCount() == 2)?;

    // DeviceFlow polling state machine: authorization_pending -> slow_down -> Authorized
    let dev_mock = MockHttpClient.init();
    defer dev_mock.deinit(alloc);
    dev_mock.enqueueResponse(alloc, "https://accounts.google.com/o/oauth2/device/code", 200, "{\"device_code\":\"dev_123\",\"user_code\":\"ABCD-EFGH\",\"verification_url\":\"https://www.google.com/device\",\"expires_in\":600,\"interval\":5}")?;
    dev_mock.enqueueResponse(alloc, "https://accounts.google.com/o/oauth2/token", 400, "{\"error\":\"authorization_pending\"}")?;
    dev_mock.enqueueResponse(alloc, "https://accounts.google.com/o/oauth2/token", 400, "{\"error\":\"slow_down\"}")?;
    dev_mock.enqueueResponse(alloc, "https://accounts.google.com/o/oauth2/token", 200, "{\"access_token\":\"dev_access_ok\",\"refresh_token\":\"dev_ref_ok\",\"token_type\":\"Bearer\",\"expires_in\":1800}")?;

    const secret2 = parseApplicationSecret(alloc, SAMPLE_CONSOLE_SECRET)?;
    let dev_builder = DeviceFlowAuthenticator.withClient(alloc, secret2, HttpClient.withMock(*dev_mock))?;
    defer dev_builder.deinit(alloc);
    let dev_auth = dev_builder.build(alloc)?;
    defer dev_auth.deinit(alloc);

    let dev_tok = dev_auth.tokenAt(alloc, &scopes, 10000)?;
    defer dev_tok.deinit(alloc);
    assertEqStr(dev_tok.token().?, "dev_access_ok")?;
    assertTrue(dev_mock.requestCount() == 4)?;
}

fn testServiceAccountImpersonationAdcExternal(alloc: std.mem.Allocator): ! {
    // 1. Service Account JWT Claims + RS256 Signer + Flow
    const sa_json =
        "{\"type\":\"service_account\",\"project_id\":\"proj-1\",\"private_key_id\":\"kid-1\"," ++
        "\"private_key\":\"-----BEGIN PRIVATE KEY-----\\nMIIBVQIBADANBgkqhkiG9w0BAQEFAASCAT8wggE7AgEAAkEA0Z3VS5JJcds3xfn/ygWyF8PbnGy0AHB7Mhg3l1Z2e4f0\\n-----END PRIVATE KEY-----\\n\"," ++
        "\"client_email\":\"bot@proj-1.iam.gserviceaccount.com\"," ++
        "\"token_uri\":\"https://oauth2.googleapis.com/token\"}";
    let sa_key = ServiceAccountKey.fromJson(alloc, sa_json)?;
    const sa_scopes: [2][]const u8 = [ "scope1", "scope2" ];

    let claims = JwtClaims.initAt(alloc, sa_key, &sa_scopes, "user@example.com", 1700000000)?;
    defer claims.deinit(alloc);
    assertEqStr(claims.iss, "bot@proj-1.iam.gserviceaccount.com")?;
    assertEqStr(claims.scope, "scope1 scope2")?;
    assertTrue(claims.exp - claims.iat == 3595)?;

    let signer = JwtSigner.init(alloc, sa_key.private_key)?;
    defer signer.deinit(alloc);
    const jwt = signer.signClaims(alloc, claims)?;
    defer alloc.free(jwt);
    assertTrue(std.mem.startsWith(u8, jwt, "eyJhbGciOiJSUzI1NiIsInR5cCI6IkpXVCJ9."))?;

    let sa_mock = MockHttpClient.init();
    defer sa_mock.deinit(alloc);
    sa_mock.enqueueResponse(alloc, "https://oauth2.googleapis.com/token", 200, "{\"access_token\":\"sa_tok_1\",\"token_type\":\"Bearer\",\"expires_in\":3600}")?;

    let sa_builder = ServiceAccountAuthenticator.withClientAndSubject(alloc, sa_key, "user@example.com", HttpClient.withMock(*sa_mock))?;
    defer sa_builder.deinit(alloc);
    let sa_auth = sa_builder.build(alloc)?;
    defer sa_auth.deinit(alloc);
    let sa_tok = sa_auth.tokenAt(alloc, &sa_scopes, 1700000000)?;
    defer sa_tok.deinit(alloc);
    assertEqStr(sa_tok.token().?, "sa_tok_1")?;

    // 2. Service Account Impersonation (AccessToken & ID Token)
    const imp_uri = generateAccessTokenUri(alloc, "target@proj.iam.gserviceaccount.com")?;
    defer alloc.free(imp_uri);
    assertEqStr(imp_uri, "https://iamcredentials.googleapis.com/v1/projects/-/serviceAccounts/target@proj.iam.gserviceaccount.com:generateAccessToken")?;

    const au_json = "{\"client_id\":\"cid\",\"client_secret\":\"csec\",\"refresh_token\":\"rtok\",\"type\":\"authorized_user\"}";
    const au_secret = AuthorizedUserSecret.fromJson(alloc, au_json)?;
    let imp_mock = MockHttpClient.init();
    defer imp_mock.deinit(alloc);
    imp_mock.enqueueResponse(alloc, "https://accounts.google.com/o/oauth2/token", 200, "{\"access_token\":\"inner_user_tok\",\"token_type\":\"Bearer\",\"expires_in\":3600}")?;
    imp_mock.enqueueResponse(alloc, "https://iamcredentials.googleapis.com", 200, "{\"accessToken\":\"imp_access_tok\",\"expireTime\":\"2030-01-01T00:00:00Z\"}")?;

    let imp_builder = ServiceAccountImpersonationAuthenticator.withClient(alloc, au_secret, "target@proj.iam.gserviceaccount.com", HttpClient.withMock(*imp_mock))?;
    defer imp_builder.deinit(alloc);
    let imp_auth = imp_builder.build(alloc)?;
    defer imp_auth.deinit(alloc);
    let imp_tok = imp_auth.tokenAt(alloc, &sa_scopes, 1700000000)?;
    defer imp_tok.deinit(alloc);
    assertEqStr(imp_tok.token().?, "imp_access_tok")?;
    assertTrue(imp_tok.expirationTime().? > 1800000000)?;

    // 3. ADC Discovery & GCE Instance Metadata
    let disc_sa = discoverAdcFromEnvValue(alloc, "/path/to/sa.json")?;
    defer disc_sa.deinit(alloc);
    assertTrue(disc_sa.isServiceAccount())?;
    let disc_meta = discoverAdcFromEnvValue(alloc, null)?;
    defer disc_meta.deinit(alloc);
    assertTrue(disc_meta.isInstanceMetadata())?;

    let adc_mock = MockHttpClient.init();
    defer adc_mock.deinit(alloc);
    adc_mock.enqueueResponse(alloc, "http://metadata.google.internal", 200, "{\"access_token\":\"gce_tok\",\"token_type\":\"Bearer\",\"expires_in\":1800}")?;
    let adc_opts = ApplicationDefaultCredentialsFlowOpts.defaultOpts();
    let adc_builder = ApplicationDefaultCredentialsAuthenticator.withClient(alloc, adc_opts, HttpClient.withMock(*adc_mock))?;
    defer adc_builder.deinit(alloc);
    let adc_auth = adc_builder.build(alloc)?;
    defer adc_auth.deinit(alloc);
    let adc_tok = adc_auth.tokenAt(alloc, &sa_scopes, 1700000000)?;
    defer adc_tok.deinit(alloc);
    assertEqStr(adc_tok.token().?, "gce_tok")?;
    assertEqStr(adc_mock.lastRequest().?.getHeader("Metadata-Flavor").?, "Google")?;

    // 4. ExternalAccount (Workload Identity Federation: URL JSON + STS + Impersonation)
    const ext_json =
        "{\"type\":\"external_account\",\"audience\":\"//iam.googleapis.com/projects/123/locations/global/workloadIdentityPools/p/providers/pr\"," ++
        "\"subject_token_type\":\"urn:ietf:params:oauth:token-type:jwt\"," ++
        "\"token_url\":\"https://sts.googleapis.com/v1/token\"," ++
        "\"credential_source\":{\"url\":\"http://169.254.169.254/metadata/identity/oauth2/token\",\"headers\":{\"Metadata\":\"true\"},\"format\":{\"type\":\"json\",\"subject_token_field_name\":\"access_token\"}}}";
    const ext_secret = ExternalAccountSecret.fromJson(alloc, ext_json)?;
    let ext_mock = MockHttpClient.init();
    defer ext_mock.deinit(alloc);
    ext_mock.enqueueResponse(alloc, "http://169.254.169.254", 200, "{\"access_token\":\"ext_subject_jwt\"}")?;
    ext_mock.enqueueResponse(alloc, "https://sts.googleapis.com/v1/token", 200, "{\"access_token\":\"sts_federated_tok\",\"token_type\":\"Bearer\",\"expires_in\":3600}")?;

    let ext_builder = ExternalAccountAuthenticator.withClient(ext_secret, HttpClient.withMock(*ext_mock));
    defer ext_builder.deinit(alloc);
    let ext_auth = ext_builder.build(alloc)?;
    defer ext_auth.deinit(alloc);
    let ext_tok = ext_auth.tokenAt(alloc, &sa_scopes, 1700000000)?;
    defer ext_tok.deinit(alloc);
    assertEqStr(ext_tok.token().?, "sts_federated_tok")?;
    assertTrue(ext_mock.requestCount() == 2)?;

    // 5. AccessTokenAuthenticator
    let plain_builder = AccessTokenAuthenticator.builder(alloc, "static_bearer_xyz")?;
    defer plain_builder.deinit(alloc);
    let plain_auth = plain_builder.build(alloc)?;
    defer plain_auth.deinit(alloc);
    let plain_tok = plain_auth.tokenAt(alloc, &sa_scopes, 1700000000)?;
    defer plain_tok.deinit(alloc);
    assertEqStr(plain_tok.token().?, "static_bearer_xyz")?;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    testErrorsAndTypes(alloc)?;
    testHelpersAndStorage(alloc)?;
    testInstalledAndDeviceFlows(alloc)?;
    testServiceAccountImpersonationAdcExternal(alloc)?;
    std.debug.print("PASS: testPkgYupOauth2\n", .{});
}
