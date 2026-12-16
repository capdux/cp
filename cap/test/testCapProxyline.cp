// End-to-end test suite for @cap/proxyline (pure-CP zero-trust LLM egress allowlist,
// edge secret placeholder injection, RFC 9110 HTTP CONNECT tunneling, and User-Edge Relay protocol)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    ProxyError,
    AllowlistPolicy,
    injectLocalSecret,
    buildHttpConnectRequest,
    parseHttpConnectResponseStatus,
    RelayFrameKind,
    RelayFrame,
    encodeRelayFrameJson,
    decodeRelayFrameJson,
} from "@cap/proxyline";

test("1. @cap/proxyline — AllowlistPolicy allows official LLM hosts and rejects SSRF/spoofed hosts", () => {
    const policy = AllowlistPolicy.init();

    // Official LLM hosts (exact + case-insensitive + dot-bounded subdomains)
    expect(policy.isHostAllowed("api.openai.com")).toBe(true);
    expect(policy.isHostAllowed("API.OPENAI.COM")).toBe(true);
    expect(policy.isHostAllowed("us.api.openai.com")).toBe(true);
    expect(policy.isHostAllowed("api.anthropic.com")).toBe(true);
    expect(policy.isHostAllowed("generativelanguage.googleapis.com")).toBe(true);
    expect(policy.isHostAllowed("api.deepseek.com")).toBe(true);
    expect(policy.isHostAllowed("openrouter.ai")).toBe(true);
    expect(policy.isHostAllowed("v1.openrouter.ai")).toBe(true);
    expect(policy.isHostAllowed("localhost")).toBe(true);
    expect(policy.isHostAllowed("127.0.0.1")).toBe(true);

    // Reject SSRF metadata IP, external domains, suffix spoofing, IP spoofing, control chars
    expect(policy.isHostAllowed("169.254.169.254")).toBe(false);
    expect(policy.isHostAllowed("evil.com")).toBe(false);
    expect(policy.isHostAllowed("api.openai.com.evil.com")).toBe(false);
    expect(policy.isHostAllowed("evilapi.openai.com")).toBe(false);
    expect(policy.isHostAllowed("sub.127.0.0.1")).toBe(false);
    expect(policy.isHostAllowed("sub.localhost")).toBe(false);
    expect(policy.isHostAllowed("user@api.openai.com")).toBe(false);
    expect(policy.isHostAllowed("api.openai.com\r\nX-Injected: 1")).toBe(false);
    expect(policy.isHostAllowed("0x7f000001")).toBe(false);
    expect(policy.isHostAllowed("")).toBe(false);
    expect(policy.isHostAllowed(".api.openai.com")).toBe(false);

    // enforceHost error check
    let denied = false;
    policy.enforceHost("169.254.169.254") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "HostNotAllowed")) {
            denied = true;
        }
    };
    expect(denied).toBe(true);

    // URL extraction & validation
    const h1 = policy.extractAndCheckUrl("https://api.openai.com/v1/chat/completions")?;
    expect(std.mem.eql(u8, h1, "api.openai.com")).toBe(true);

    const h2 = policy.extractAndCheckUrl("http://127.0.0.1:11434/api/chat")?;
    expect(std.mem.eql(u8, h2, "127.0.0.1")).toBe(true);

    let ssrf_err = false;
    let _u1 = policy.extractAndCheckUrl("http://169.254.169.254/latest/meta-data/") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "HostNotAllowed")) {
            ssrf_err = true;
        }
        ""
    };
    expect(ssrf_err).toBe(true);

    let spoof_err = false;
    let _u2 = policy.extractAndCheckUrl("https://api.openai.com@evil.com/v1") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidUrl")) {
            spoof_err = true;
        }
        ""
    };
    expect(spoof_err).toBe(true);

    // Strict cloud policy excludes localhost / 127.0.0.1
    const cloud = AllowlistPolicy.initStrictCloud();
    expect(cloud.isHostAllowed("api.anthropic.com")).toBe(true);
    expect(cloud.isHostAllowed("localhost")).toBe(false);
    expect(cloud.isHostAllowed("127.0.0.1")).toBe(false);
});

test("2. @cap/proxyline — injectLocalSecret zero-trust placeholder substitution", () => {
    const alloc = std.heap.page_allocator;

    const auth = injectLocalSecret(
        alloc,
        "Bearer {{LOCAL_OAUTH_TOKEN}}",
        "{{LOCAL_OAUTH_TOKEN}}",
        "eyJhbGciOiJSUzI1NiJ9.edge-secret",
    )?;
    defer alloc.free(auth);
    expect(std.mem.eql(u8, auth, "Bearer eyJhbGciOiJSUzI1NiJ9.edge-secret")).toBe(true);

    const api_hdr = injectLocalSecret(
        alloc,
        "sk-prefix-{{LOCAL_API_KEY}}-tail",
        "{{LOCAL_API_KEY}}",
        "live_987654",
    )?;
    defer alloc.free(api_hdr);
    expect(std.mem.eql(u8, api_hdr, "sk-prefix-live_987654-tail")).toBe(true);

    // Missing placeholder returns TokenPlaceholderNotFound
    let missing_err = false;
    let _m1 = injectLocalSecret(alloc, "Bearer plain-token", "{{LOCAL_OAUTH_TOKEN}}", "secret") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "TokenPlaceholderNotFound")) {
            missing_err = true;
        }
        ""
    };
    expect(missing_err).toBe(true);

    // Header-break characters in secret are rejected
    let crlf_err = false;
    let _m2 = injectLocalSecret(alloc, "Bearer {{LOCAL_API_KEY}}", "{{LOCAL_API_KEY}}", "tok\r\nX-Evil: 1") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "ConnectFormatError")) {
            crlf_err = true;
        }
        ""
    };
    expect(crlf_err).toBe(true);
});

test("3. @cap/proxyline — buildHttpConnectRequest & parseHttpConnectResponseStatus (RFC 9110)", () => {
    const alloc = std.heap.page_allocator;

    // Without proxy auth
    const req_no_auth = buildHttpConnectRequest(alloc, "api.openai.com", 443, "")?;
    defer alloc.free(req_no_auth);
    expect(std.mem.eql(
        u8,
        req_no_auth,
        "CONNECT api.openai.com:443 HTTP/1.1\r\nHost: api.openai.com:443\r\nProxy-Connection: Keep-Alive\r\n\r\n",
    )).toBe(true);

    // With Basic proxy auth
    const req_auth = buildHttpConnectRequest(alloc, "api.anthropic.com", 443, "dXNlcjpwYXNz")?;
    defer alloc.free(req_auth);
    expect(std.mem.eql(
        u8,
        req_auth,
        "CONNECT api.anthropic.com:443 HTTP/1.1\r\nHost: api.anthropic.com:443\r\nProxy-Connection: Keep-Alive\r\nProxy-Authorization: Basic dXNlcjpwYXNz\r\n\r\n",
    )).toBe(true);

    // Rejects CRLF injection in auth or port 0
    let bad_req = false;
    let _r1 = buildHttpConnectRequest(alloc, "api.openai.com", 443, "abc\r\nInjected: 1") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "ConnectFormatError")) {
            bad_req = true;
        }
        ""
    };
    expect(bad_req).toBe(true);

    // Response status parsing: 200 vs 407 vs malformed
    const s200 = parseHttpConnectResponseStatus("HTTP/1.1 200 Connection Established\r\n\r\n")?;
    expect_eq(s200, 200 as u16);

    const s407 = parseHttpConnectResponseStatus("HTTP/1.1 407 Proxy Authentication Required\r\nProxy-Authenticate: Basic realm=\"edge\"\r\n\r\n")?;
    expect_eq(s407, 407 as u16);

    const s502 = parseHttpConnectResponseStatus("HTTP/1.0 502 Bad Gateway\r\n\r\n")?;
    expect_eq(s502, 502 as u16);

    let bad_resp = false;
    let _s0 = parseHttpConnectResponseStatus("INVALID 200 OK\r\n\r\n") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "ConnectFormatError")) {
            bad_resp = true;
        }
        0 as u16
    };
    expect(bad_resp).toBe(true);
});

test("4. @cap/proxyline — encodeRelayFrameJson / decodeRelayFrameJson round-trip", () => {
    const alloc = std.heap.page_allocator;

    // 4a. LlmFetch
    const f_fetch = RelayFrame {
        kind: RelayFrameKind.LlmFetch,
        request_id: "req_1001",
        tenant_id: "tenant_alpha",
        url: "https://api.openai.com/v1/chat/completions",
        method: "POST",
        payload: "model=gpt-4o&stream=true",
        status_code: 0,
    };
    const j_fetch = encodeRelayFrameJson(alloc, f_fetch)?;
    defer alloc.free(j_fetch);
    const d_fetch = decodeRelayFrameJson(j_fetch)?;
    expect(d_fetch.kind == RelayFrameKind.LlmFetch).toBe(true);
    expect(std.mem.eql(u8, d_fetch.request_id, "req_1001")).toBe(true);
    expect(std.mem.eql(u8, d_fetch.tenant_id, "tenant_alpha")).toBe(true);
    expect(std.mem.eql(u8, d_fetch.url, "https://api.openai.com/v1/chat/completions")).toBe(true);
    expect(std.mem.eql(u8, d_fetch.method, "POST")).toBe(true);
    expect(std.mem.eql(u8, d_fetch.payload, "model=gpt-4o&stream=true")).toBe(true);
    expect_eq(d_fetch.status_code, 0 as u16);

    // 4b. SseChunk
    const f_chunk = RelayFrame {
        kind: RelayFrameKind.SseChunk,
        request_id: "req_1001",
        tenant_id: "tenant_alpha",
        payload: "data: hello-world",
        status_code: 200,
    };
    const j_chunk = encodeRelayFrameJson(alloc, f_chunk)?;
    defer alloc.free(j_chunk);
    const d_chunk = decodeRelayFrameJson(j_chunk)?;
    expect(d_chunk.kind == RelayFrameKind.SseChunk).toBe(true);
    expect(std.mem.eql(u8, d_chunk.request_id, "req_1001")).toBe(true);
    expect(std.mem.eql(u8, d_chunk.tenant_id, "tenant_alpha")).toBe(true);
    expect(std.mem.eql(u8, d_chunk.payload, "data: hello-world")).toBe(true);
    expect_eq(d_chunk.status_code, 200 as u16);

    // 4c. FetchDone
    const f_done = RelayFrame {
        kind: RelayFrameKind.FetchDone,
        request_id: "req_1001",
        tenant_id: "tenant_alpha",
        status_code: 200,
    };
    const j_done = encodeRelayFrameJson(alloc, f_done)?;
    defer alloc.free(j_done);
    const d_done = decodeRelayFrameJson(j_done)?;
    expect(d_done.kind == RelayFrameKind.FetchDone).toBe(true);
    expect(std.mem.eql(u8, d_done.request_id, "req_1001")).toBe(true);
    expect_eq(d_done.status_code, 200 as u16);

    // 4d. RegisterEdge
    const f_reg = RelayFrame {
        kind: RelayFrameKind.RegisterEdge,
        tenant_id: "tenant_alpha",
        payload: "edge-macbook-pro-v1",
    };
    const j_reg = encodeRelayFrameJson(alloc, f_reg)?;
    defer alloc.free(j_reg);
    const d_reg = decodeRelayFrameJson(j_reg)?;
    expect(d_reg.kind == RelayFrameKind.RegisterEdge).toBe(true);
    expect(std.mem.eql(u8, d_reg.tenant_id, "tenant_alpha")).toBe(true);
    expect(std.mem.eql(u8, d_reg.payload, "edge-macbook-pro-v1")).toBe(true);

    // 4e. Invalid frames rejected
    let inv1 = false;
    let _f1 = decodeRelayFrameJson("{\"request_id\":\"missing-kind\"}") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidFrame")) {
            inv1 = true;
        }
        RelayFrame {}
    };
    expect(inv1).toBe(true);

    let inv2 = false;
    let _f2 = decodeRelayFrameJson("{\"kind\":\"unknown_op\"}") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidFrame")) {
            inv2 = true;
        }
        RelayFrame {}
    };
    expect(inv2).toBe(true);

    let inv3 = false;
    let _f3 = decodeRelayFrameJson("{\"kind\":\"heartbeat\"} trailing") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidFrame")) {
            inv3 = true;
        }
        RelayFrame {}
    };
    expect(inv3).toBe(true);
});
