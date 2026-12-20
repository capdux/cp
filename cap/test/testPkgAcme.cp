// Comprehensive zero-leak end-to-end test suite for pure-CP RFC 8555 ACME v2 package `acme`.
// Covers:
//   1. RFC 7638 P-256 JWK canonical JSON, SHA-256 thumbprint, HTTP-01 keyAuth & DNS-01 TXT value
//   2. RFC 7515 Flattened ES256 JWS signing (jwk, kid, POST-as-GET) & signature verification
//   3. RFC 2986 PKCS#10 multi-domain + wildcard SAN CSR DER/PEM & RFC 5958 PKCS#8 Private Key PEM
//   4. HTTP-01 challenge store (path-traversal guard, query strip, TTL expiration) & DNS-01 record naming
//   5. Full RFC 8555 mock ACME server flow: directory -> badNonce retry -> newAccount -> newOrder ->
//      HTTP-01 challenge -> finalize CSR -> PEM cert download (0 bytes leaked!)
//   6. 30-day renewal scheduler & capped exponential backoff

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import { EcdsaP256KeyPair } from "cap:crypto";
import {
    LETS_ENCRYPT_PROD_DIRECTORY,
    LETS_ENCRYPT_STAGING_DIRECTORY,
    AcmeError,
    AcmeChallengeType,
    AcmeHttpResponse,
    AcmeTransport,
    AcmeClient,
    RenewalPolicy,
    CertBundle,
    Http01ChallengeStore,
    base64UrlEncodeAlloc,
    buildP256JwkJson,
    computeJwkThumbprint,
    computeKeyAuthorization,
    computeDns01TxtValue,
    signFlattenedJwsWithJwk,
    signFlattenedJwsWithKid,
    verifyEs256JwsSignature,
    isValidAcmeDomain,
    buildP256CsrDer,
    encodePem,
    buildP256PrivateKeyPem,
    isSafeChallengeToken,
    extractHttp01TokenFromPath,
    formatDns01RecordName,
    extractJsonStringAlloc,
    evaluateRenewal,
} from "acme";

fn testJwkAndJwsEs256(): !void {
    let gpa = std.heap.DebugAllocator(.{}){};
    defer {
        const leak = gpa.deinit();
        expect(leak == .ok);
    }
    const alloc = gpa.allocator();

    const seed: [32]u8 = [
        0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
        0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x01,
        0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80,
        0x90, 0xa0, 0xb0, 0xc0, 0xd0, 0xe0, 0xf0, 0x02,
    ];
    const kp = EcdsaP256KeyPair.fromSeed(seed[0..]).?;

    const jwk = buildP256JwkJson(alloc, kp)?;
    defer alloc.free(jwk);
    expect(std.mem.startsWith(u8, jwk, "{\"crv\":\"P-256\",\"kty\":\"EC\",\"x\":\""));
    expect(std.mem.indexOf(u8, jwk, " ") == null);

    const thumb = computeJwkThumbprint(alloc, kp)?;
    defer alloc.free(thumb);
    // SHA-256 (32B) in unpadded Base64URL is always 43 chars
    expect_eq(usize(43), thumb.len);

    const key_auth = computeKeyAuthorization(alloc, "tok_ABC-123", kp)?;
    defer alloc.free(key_auth);
    expect(std.mem.startsWith(u8, key_auth, "tok_ABC-123."));
    expect_eq(usize(11 + 1 + 43), key_auth.len);

    const dns_txt = computeDns01TxtValue(alloc, "tok_ABC-123", kp)?;
    defer alloc.free(dns_txt);
    expect_eq(usize(43), dns_txt.len);

    // Flattened JWS with jwk (newAccount)
    const jws_jwk = signFlattenedJwsWithJwk(
        alloc,
        kp,
        "https://acme.test/new-acct",
        "nonce-001",
        "{\"termsOfServiceAgreed\":true}",
    )?;
    defer alloc.free(jws_jwk);
    const prot_opt = extractJsonStringAlloc(alloc, jws_jwk, "protected")?;
    const prot_b64 = prot_opt.?;
    defer alloc.free(prot_b64);
    const pay_opt = extractJsonStringAlloc(alloc, jws_jwk, "payload")?;
    const pay_b64 = pay_opt.?;
    defer alloc.free(pay_b64);
    const sig_opt = extractJsonStringAlloc(alloc, jws_jwk, "signature")?;
    const sig_b64 = sig_opt.?;
    defer alloc.free(sig_b64);
    // ES256 raw signature is 64B -> 86 chars in unpadded Base64URL
    expect_eq(usize(86), sig_b64.len);

    // Decode signature and verify cryptographically
    let sig_raw: [64]u8 = [0; 64];
    const decoded_len = std.base64.url_safe_no_pad.Decoder.calcSizeForSlice(sig_b64) catch unreachable;
    expect_eq(usize(64), decoded_len);
    std.base64.url_safe_no_pad.Decoder.decode(sig_raw[0..], sig_b64) catch unreachable;
    expect(verifyEs256JwsSignature(kp, prot_b64, pay_b64, sig_raw[0..]));

    // Flattened JWS POST-as-GET with kid (empty payload "")
    const jws_pag = signFlattenedJwsWithKid(
        alloc,
        kp,
        "https://acme.test/acct/42",
        "https://acme.test/order/99",
        "nonce-002",
        "",
    )?;
    defer alloc.free(jws_pag);
    expect(std.mem.indexOf(u8, jws_pag, "\"payload\":\"\"") != null);
}

fn testCsrAndPkcs8Pem(): !void {
    let gpa = std.heap.DebugAllocator(.{}){};
    defer {
        const leak = gpa.deinit();
        expect(leak == .ok);
    }
    const alloc = gpa.allocator();

    expect(isValidAcmeDomain("captun.capdux.com"));
    expect(isValidAcmeDomain("*.capdux.com"));
    expect(!isValidAcmeDomain(""));
    expect(!isValidAcmeDomain("*.*.capdux.com"));
    expect(!isValidAcmeDomain("-bad.example.com"));
    expect(!isValidAcmeDomain("bad..example.com"));

    const kp = EcdsaP256KeyPair.generate();
    const domains: [2][]const u8 = ["capdux.com", "*.capdux.com"];
    const csr_der = buildP256CsrDer(alloc, kp, domains[0..])?;
    defer alloc.free(csr_der);
    // DER SEQUENCE tag 0x30 and contains SAN DNS strings
    expect_eq(u8(0x30), csr_der[0]);
    expect(std.mem.indexOf(u8, csr_der, "capdux.com") != null);
    expect(std.mem.indexOf(u8, csr_der, "*.capdux.com") != null);

    const csr_pem = encodePem(alloc, "CERTIFICATE REQUEST", csr_der)?;
    defer alloc.free(csr_pem);
    expect(std.mem.startsWith(u8, csr_pem, "-----BEGIN CERTIFICATE REQUEST-----\n"));
    expect(std.mem.endsWith(u8, csr_pem, "-----END CERTIFICATE REQUEST-----\n"));

    const key_pem = buildP256PrivateKeyPem(alloc, kp)?;
    defer alloc.free(key_pem);
    expect(std.mem.startsWith(u8, key_pem, "-----BEGIN PRIVATE KEY-----\n"));
    expect(std.mem.endsWith(u8, key_pem, "-----END PRIVATE KEY-----\n"));
}

fn testChallengeStoreAndDns01(): !void {
    let gpa = std.heap.DebugAllocator(.{}){};
    defer {
        const leak = gpa.deinit();
        expect(leak == .ok);
    }
    const alloc = gpa.allocator();

    expect(isSafeChallengeToken("abcDEF_012-345"));
    expect(!isSafeChallengeToken("../etc/passwd"));
    expect(!isSafeChallengeToken("a/b"));
    expect(!isSafeChallengeToken(""));

    const tok = extractHttp01TokenFromPath("/.well-known/acme-challenge/goodToken_123?v=1").?;
    expect(std.mem.eql(u8, tok, "goodToken_123"));
    expect(extractHttp01TokenFromPath("/.well-known/acme-challenge/../secret") == null);
    expect(extractHttp01TokenFromPath("/other/path") == null);

    let store = Http01ChallengeStore.init(alloc);
    defer store.deinit();
    store.put("tok1", "tok1.thumbprint_xyz", 2000)?;
    store.put("tok2", "tok2.thumbprint_xyz", 1500)?;
    expect_eq(usize(2), store.count());

    const ans = store.handleHttpPath("/.well-known/acme-challenge/tok1", 1000).?;
    expect(std.mem.eql(u8, ans, "tok1.thumbprint_xyz"));
    // Expired at t=1600
    expect(store.lookup("tok2", 1600) == null);
    const purged = store.purgeExpired(1600);
    expect_eq(usize(1), purged);
    expect_eq(usize(1), store.count());

    const dns_wild = formatDns01RecordName(alloc, "*.captun.capdux.com")?;
    defer alloc.free(dns_wild);
    expect(std.mem.eql(u8, dns_wild, "_acme-challenge.captun.capdux.com"));

    const dns_plain = formatDns01RecordName(alloc, "captun.capdux.com")?;
    defer alloc.free(dns_plain);
    expect(std.mem.eql(u8, dns_plain, "_acme-challenge.captun.capdux.com"));
}

// ============================================================================
// Mock RFC 8555 ACME Server for 100% deterministic E2E issuance + badNonce test
// ============================================================================

struct MockAcmeServer {
    nonce_seq: u32 = 0,
    bad_nonce_injected: bool = false,
    authz_poll_count: u32 = 0,
    saw_new_account: bool = false,
    saw_new_order: bool = false,
    saw_challenge_trigger: bool = false,
    saw_finalize: bool = false,
    saw_cert_download: bool = false,
}

fn mockMakeResp(
    alloc: std.mem.Allocator,
    status: u16,
    nonce: []const u8,
    location: []const u8,
    body: []const u8,
): AcmeError!AcmeHttpResponse {
    const n_dup = alloc.dupe(u8, nonce) catch return AcmeError.OutOfMemory;
    errdefer alloc.free(n_dup);
    const l_dup = alloc.dupe(u8, location) catch return AcmeError.OutOfMemory;
    errdefer alloc.free(l_dup);
    const b_dup = alloc.dupe(u8, body) catch return AcmeError.OutOfMemory;
    return AcmeHttpResponse{
        status_code: status,
        replay_nonce: n_dup,
        location: l_dup,
        body: b_dup,
    };
}

fn mockHead(ctx: usize, alloc: std.mem.Allocator, url: []const u8): AcmeError!AcmeHttpResponse {
    * = url;
    const srv: *MockAcmeServer = unsafe { @ptrFromInt(ctx) };
    srv.nonce_seq += 1;
    let buf: [32]u8 = undefined;
    const n = std.fmt.bufPrint(buf[0..], "nonce-head-{d}", .{srv.nonce_seq}) catch return AcmeError.OutOfMemory;
    return mockMakeResp(alloc, 200, n, "", "");
}

fn mockGet(ctx: usize, alloc: std.mem.Allocator, url: []const u8): AcmeError!AcmeHttpResponse {
    const srv: *MockAcmeServer = unsafe { @ptrFromInt(ctx) };
    srv.nonce_seq += 1;
    if (std.mem.eql(u8, url, "https://mock.acme.test/directory")) {
        const dir_json =
            "{\"newNonce\":\"https://mock.acme.test/new-nonce\"," ++
            "\"newAccount\":\"https://mock.acme.test/new-acct\"," ++
            "\"newOrder\":\"https://mock.acme.test/new-order\"," ++
            "\"revokeCert\":\"https://mock.acme.test/revoke\"," ++
            "\"keyChange\":\"https://mock.acme.test/key-change\"}";
        return mockMakeResp(alloc, 200, "nonce-dir-1", "", dir_json);
    }
    return mockMakeResp(alloc, 404, "nonce-404", "", "{}");
}

fn mockPost(
    ctx: usize,
    alloc: std.mem.Allocator,
    url: []const u8,
    body: []const u8,
    content_type: []const u8,
): AcmeError!AcmeHttpResponse {
    * = content_type;
    const srv: *MockAcmeServer = unsafe { @ptrFromInt(ctx) };
    srv.nonce_seq += 1;

    // Inject one RFC 8555 badNonce error on first newAccount call to verify automatic retry!
    if (std.mem.eql(u8, url, "https://mock.acme.test/new-acct") && !srv.bad_nonce_injected) {
        srv.bad_nonce_injected = true;
        return mockMakeResp(
            alloc,
            400,
            "nonce-fresh-retry",
            "",
            "{\"type\":\"urn:ietf:params:acme:error:badNonce\",\"detail\":\"stale nonce\"}",
        );
    }

    if (std.mem.eql(u8, url, "https://mock.acme.test/new-acct")) {
        srv.saw_new_account = true;
        return mockMakeResp(alloc, 201, "nonce-acct-ok", "https://mock.acme.test/acct/77", "{\"status\":\"valid\"}");
    }

    if (std.mem.eql(u8, url, "https://mock.acme.test/new-order")) {
        srv.saw_new_order = true;
        const order_json =
            "{\"status\":\"pending\"," ++
            "\"authorizations\":[\"https://mock.acme.test/authz/1\"]," ++
            "\"finalize\":\"https://mock.acme.test/order/1/finalize\"}";
        return mockMakeResp(alloc, 201, "nonce-ord-1", "https://mock.acme.test/order/1", order_json);
    }

    if (std.mem.eql(u8, url, "https://mock.acme.test/authz/1")) {
        srv.authz_poll_count += 1;
        if (srv.authz_poll_count == 1) {
            const authz_pending =
                "{\"status\":\"pending\",\"challenges\":[" ++
                "{\"type\":\"http-01\",\"url\":\"https://mock.acme.test/chall/1\",\"token\":\"mockToken_98765\",\"status\":\"pending\"}" ++
                "]}";
            return mockMakeResp(alloc, 200, "nonce-authz-1", "", authz_pending);
        }
        const authz_valid =
            "{\"status\":\"valid\",\"challenges\":[" ++
            "{\"type\":\"http-01\",\"url\":\"https://mock.acme.test/chall/1\",\"token\":\"mockToken_98765\",\"status\":\"valid\"}" ++
            "]}";
        return mockMakeResp(alloc, 200, "nonce-authz-2", "", authz_valid);
    }

    if (std.mem.eql(u8, url, "https://mock.acme.test/chall/1")) {
        srv.saw_challenge_trigger = true;
        return mockMakeResp(alloc, 200, "nonce-chall-1", "", "{\"status\":\"processing\"}");
    }

    if (std.mem.eql(u8, url, "https://mock.acme.test/order/1/finalize")) {
        srv.saw_finalize = true;
        expect(std.mem.indexOf(u8, body, "\"protected\"") != null);
        const fin_json =
            "{\"status\":\"valid\"," ++
            "\"finalize\":\"https://mock.acme.test/order/1/finalize\"," ++
            "\"certificate\":\"https://mock.acme.test/cert/1\"}";
        return mockMakeResp(alloc, 200, "nonce-fin-1", "", fin_json);
    }

    if (std.mem.eql(u8, url, "https://mock.acme.test/cert/1")) {
        srv.saw_cert_download = true;
        const fake_pem =
            "-----BEGIN CERTIFICATE-----\n" ++
            "MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEAtestcertpayload==\n" ++
            "-----END CERTIFICATE-----\n";
        return mockMakeResp(alloc, 200, "nonce-cert-1", "", fake_pem);
    }

    return mockMakeResp(alloc, 404, "nonce-err", "", "{}");
}

fn testFullRfc8555IssuanceAndBadNonceRetry(): !void {
    let gpa = std.heap.DebugAllocator(.{}){};
    defer {
        const leak = gpa.deinit();
        expect(leak == .ok);
    }
    const alloc = gpa.allocator();

    let srv = MockAcmeServer{};
    const transport = AcmeTransport{
        ctx: unsafe { @intFromPtr(&srv) },
        head_fn: mockHead,
        get_fn: mockGet,
        post_fn: mockPost,
    };

    const acct_kp = EcdsaP256KeyPair.generate();
    const cert_kp = EcdsaP256KeyPair.generate();
    let client = AcmeClient.init(
        alloc,
        "https://mock.acme.test/directory",
        acct_kp,
        RenewalPolicy{},
    )?;
    defer client.deinit();

    client.fetchDirectory(transport)?;
    const kid = client.registerAccount(transport, "ops@capdux.com")?;
    expect(std.mem.eql(u8, kid, "https://mock.acme.test/acct/77"));
    expect(srv.bad_nonce_injected);
    expect(srv.saw_new_account);

    const domains: [2][]const u8 = ["captun.capdux.com", "edge.capdux.com"];
    let bundle = client.issueCertificate(transport, domains[0..], cert_kp, AcmeChallengeType.Http01, 1700000000)?;
    defer bundle.deinit(alloc);

    expect(srv.saw_new_order);
    expect(srv.saw_challenge_trigger);
    expect(srv.saw_finalize);
    expect(srv.saw_cert_download);
    expect(std.mem.eql(u8, bundle.domain, "captun.capdux.com"));
    expect(std.mem.startsWith(u8, bundle.cert_pem, "-----BEGIN CERTIFICATE-----"));
    expect(std.mem.startsWith(u8, bundle.key_pem, "-----BEGIN PRIVATE KEY-----"));
    // Challenge token must be cleaned up after issuance
    expect_eq(usize(0), client.http01_store.count());
}

fn testRenewalSchedulerAndBackoff(): !void {
    let gpa = std.heap.DebugAllocator(.{}){};
    defer {
        const leak = gpa.deinit();
        expect(leak == .ok);
    }
    const alloc = gpa.allocator();
    const policy = RenewalPolicy{};
    let bundle = CertBundle{
        domain: alloc.dupe(u8, "capdux.com") catch return AcmeError.OutOfMemory,
        cert_pem: alloc.dupe(u8, "") catch return AcmeError.OutOfMemory,
        key_pem: alloc.dupe(u8, "") catch return AcmeError.OutOfMemory,
        issued_at_unix: 1000000,
        not_after_unix: 1000000 + 90 * 86400,
        serial_hex: alloc.dupe(u8, "") catch return AcmeError.OutOfMemory,
    };
    defer bundle.deinit(alloc);

    // Day 10: 80 days left -> no renewal needed
    const d_early = evaluateRenewal(bundle, policy, 1000000 + 10 * 86400, 0);
    expect(!d_early.should_renew);
    expect_eq(u64(80 * 86400), d_early.remaining_secs);

    // Day 65: 25 days left (< 30 days) -> must renew (0 failures => immediate 0ms backoff)
    const d_due = evaluateRenewal(bundle, policy, 1000000 + 65 * 86400, 0);
    expect(d_due.should_renew);
    expect_eq(u64(0), d_due.next_retry_backoff_ms);

    // Exponential backoff grows (1->1000ms, 4->8000ms) and caps at max_backoff_ms (300_000 ms)
    const d_fail1 = evaluateRenewal(bundle, policy, 1000000 + 65 * 86400, 1);
    expect_eq(u64(1000), d_fail1.next_retry_backoff_ms);
    const d_fail4 = evaluateRenewal(bundle, policy, 1000000 + 65 * 86400, 4);
    expect_eq(u64(8000), d_fail4.next_retry_backoff_ms);
    const d_fail20 = evaluateRenewal(bundle, policy, 1000000 + 65 * 86400, 20);
    expect_eq(u64(300000), d_fail20.next_retry_backoff_ms);

    expect(std.mem.startsWith(u8, LETS_ENCRYPT_PROD_DIRECTORY, "https://"));
    expect(std.mem.startsWith(u8, LETS_ENCRYPT_STAGING_DIRECTORY, "https://"));
}

pub fn main() {
    test("1. acme — RFC 7638 P-256 JWK, thumbprint & RFC 7515 ES256 JWS", testJwkAndJwsEs256);
    test("2. acme — RFC 2986 PKCS#10 SAN CSR DER/PEM & PKCS#8 Private Key PEM", testCsrAndPkcs8Pem);
    test("3. acme — HTTP-01 challenge store (traversal/TTL) & DNS-01 record name", testChallengeStoreAndDns01);
    test("4. acme — Full RFC 8555 issuance flow + badNonce auto-retry (0B leak)", testFullRfc8555IssuanceAndBadNonceRetry);
    test("5. acme — 30-day renewal scheduler & capped exponential backoff", testRenewalSchedulerAndBackoff);
}
