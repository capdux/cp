// cap/test/testSecurityRedact.cp
// Unit tests for cap:security redact.cp (EnvSecretRedactor, LeaderLeaseStore, OIDC classifier).

const std = @import("std");
import { test, expect_eq } from "cap:test";
import {
    MIN_SECRET_LENGTH,
    EnvSecretRedactor,
    LeaderLeaseStore,
    OidcCallbackStatus,
    evaluateOidcCallback,
    isOidcRefreshRejected,
} from "cap:security";

test("1. cap:security EnvSecretRedactor — longest-match-first & min-length filter", () => {
    const alloc = std.testing.allocator;
    let redactor = EnvSecretRedactor.init(alloc);
    defer redactor.deinit();

    expect_eq(redactor.isActive(), false);
    // Shorter than MIN_SECRET_LENGTH (6) should be ignored
    try redactor.registerSecret("SHORT", "12345");
    expect_eq(redactor.isActive(), false);

    // Register shorter prefix first, then longer secret containing it
    try redactor.registerSecret("BASE_TOKEN", "sk-live-1234");
    try redactor.registerSecret("FULL_TOKEN", "sk-live-1234-abcdef9999");
    // Duplicate secret value should be ignored
    try redactor.registerSecret("DUP_TOKEN", "sk-live-1234-abcdef9999");

    expect_eq(redactor.isActive(), true);
    expect_eq(redactor.max_needle_len, 23);

    let out = try redactor.redactText("auth=sk-live-1234-abcdef9999&fallback=sk-live-1234&ok=12345");
    defer out.deinit();

    expect_eq(
        std.mem.eql(
            u8,
            out.asSlice(),
            "auth=[REDACTED:FULL_TOKEN]&fallback=[REDACTED:BASE_TOKEN]&ok=12345",
        ),
        true,
    );
});

test("2. cap:security EnvSecretRedactor — streaming chunk-boundary redactWindow", () => {
    const alloc = std.testing.allocator;
    let redactor = EnvSecretRedactor.init(alloc);
    defer redactor.deinit();

    const secret = "ghp_SuperSecretToken987654";
    try redactor.registerSecret("GH_TOKEN", secret);

    // Simulate stream split right in the middle of the secret:
    // chunk1 = "token=ghp_Super"
    // chunk2 = "SecretToken987654;done"
    const chunk1 = "token=ghp_Super";
    const chunk2 = "SecretToken987654;done";

    // Window for chunk1 (with suffix from chunk2): match starts inside chunk1 -> emit replacement
    let w1 = try redactor.redactWindow("", chunk1, chunk2, false);
    defer w1.deinit();
    expect_eq(std.mem.eql(u8, w1.asSlice(), "token=[REDACTED:GH_TOKEN]"), true);

    // Window for chunk2 (with prefix from chunk1): match started in prefix, emit_leading=false -> suppress duplicate
    let w2 = try redactor.redactWindow(chunk1, chunk2, "", false);
    defer w2.deinit();
    expect_eq(std.mem.eql(u8, w2.asSlice(), ";done"), true);

    // Same window with emit_leading=true -> emits replacement for the straddling match
    let w2_emit = try redactor.redactWindow(chunk1, chunk2, "", true);
    defer w2_emit.deinit();
    expect_eq(std.mem.eql(u8, w2_emit.asSlice(), "[REDACTED:GH_TOKEN];done"), true);
});

test("3. cap:security LeaderLeaseStore — claim, renew, contention, expiry, release", () => {
    const alloc = std.testing.allocator;
    let store = LeaderLeaseStore.init(alloc);
    defer store.deinit();

    // Node A claims lease for 5000ms at t=1000
    expect_eq(try store.claim("scheduler:main", "node-a", 5000, 1000), true);
    // Node B cannot steal active lease at t=3000
    expect_eq(try store.claim("scheduler:main", "node-b", 5000, 3000), false);
    // Node A can renew at t=4000 -> valid until 9000
    expect_eq(try store.claim("scheduler:main", "node-a", 5000, 4000), true);
    // Node B still blocked at t=8999
    expect_eq(try store.claim("scheduler:main", "node-b", 5000, 8999), false);
    // Node B cannot release Node A's lease
    expect_eq(store.release("scheduler:main", "node-b"), false);
    // At t=9000 lease is expired -> Node B takes over
    expect_eq(try store.claim("scheduler:main", "node-b", 5000, 9000), true);
    // Node B releases cleanly -> Node A can immediately re-claim at t=9500
    expect_eq(store.release("scheduler:main", "node-b"), true);
    expect_eq(try store.claim("scheduler:main", "node-a", 5000, 9500), true);
    // Non-existent key release returns false
    expect_eq(store.release("unknown:key", "node-a"), false);
});

test("4. cap:security OIDC callback & refresh classifier", () => {
    expect_eq(
        evaluateOidcCallback("state-1", "", "", ""),
        OidcCallbackStatus.MissingParams,
    );
    expect_eq(
        evaluateOidcCallback("state-1", "state-bad", "code-123", ""),
        OidcCallbackStatus.StateMismatch,
    );
    expect_eq(
        evaluateOidcCallback("state-1", "state-1", "", "access_denied"),
        OidcCallbackStatus.AccessDenied,
    );
    expect_eq(
        evaluateOidcCallback("state-1", "state-1", "", "server_error"),
        OidcCallbackStatus.ProviderError,
    );
    expect_eq(
        evaluateOidcCallback("state-1", "state-1", "", ""),
        OidcCallbackStatus.MissingCode,
    );
    expect_eq(
        evaluateOidcCallback("state-1", "state-1", "auth-code-xyz", ""),
        OidcCallbackStatus.ValidCode,
    );

    expect_eq(isOidcRefreshRejected("invalid_grant"), true);
    expect_eq(isOidcRefreshRejected("invalid_client"), true);
    expect_eq(isOidcRefreshRejected("unauthorized_client"), true);
    expect_eq(isOidcRefreshRejected("temporarily_unavailable"), false);
    expect_eq(isOidcRefreshRejected(""), false);
    expect_eq(MIN_SECRET_LENGTH, 6);
});
