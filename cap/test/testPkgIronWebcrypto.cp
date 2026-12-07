// Tests for iron-webcrypto (npm/iron-webcrypto@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    AlgorithmKind,
    IronError,
    KeyOptions,
    MAC_PREFIX,
    PasswordSpec,
    SealOptions,
    seal,
    unseal,
} from "iron-webcrypto";

const TEST_SECRET: []const u8 = "some_not_random_password_that_is_at_least_32_characters";

test("iron-webcrypto: AES-256-CBC seal and unseal roundtrip", () => {
    const alloc = std.testing.allocator;
    const payload = "{\"user\":\"alice\",\"role\":\"admin\"}";
    const pass = PasswordSpec.withId("k1", TEST_SECRET);
    const opts = SealOptions.defaults();
    const token = try seal(alloc, payload, pass, opts, 1700000000000);
    defer alloc.free(token);

    expect(std.mem.startsWith(u8, token, "Fe26.2*k1*")).toBe(true);
    expect(std.mem.eql(u8, MAC_PREFIX, "Fe26.2")).toBe(true);

    const plain = try unseal(alloc, token, pass, opts, 1700000001000);
    defer alloc.free(plain);
    expect(std.mem.eql(u8, plain, payload)).toBe(true);
});

test("iron-webcrypto: AES-128-CTR mode and TTL expiration check", () => {
    const alloc = std.testing.allocator;
    const pass = PasswordSpec.fromSecret(TEST_SECRET);
    let opts = SealOptions.defaults();
    opts.encryption = KeyOptions { algorithm: AlgorithmKind.Aes128Ctr };
    opts.ttl = 5000;
    opts.timestamp_skew_sec = 0;

    const token = try seal(alloc, "{\"ok\":true}", pass, opts, 1000000);
    defer alloc.free(token);

    const ok_plain = try unseal(alloc, token, pass, opts, 1004000);
    defer alloc.free(ok_plain);
    expect(std.mem.eql(u8, ok_plain, "{\"ok\":true}")).toBe(true);

    const exp_res = unseal(alloc, token, pass, opts, 1006000);
    expect(exp_res == IronError.ExpiredSeal).toBe(true);
});

test("iron-webcrypto: tamper detection rejects modified ciphertext", () => {
    const alloc = std.testing.allocator;
    const pass = PasswordSpec.fromSecret(TEST_SECRET);
    const opts = SealOptions.defaults();
    let token = try seal(alloc, "{\"n\":42}", pass, opts, 1000);
    defer alloc.free(token);

    // Flip last character of HMAC digest
    token[token.len - 1] = if (token[token.len - 1] == 'A') 'B' else 'A';
    const res = unseal(alloc, token, pass, opts, 1000);
    expect(res == IronError.BadHmac).toBe(true);
});
