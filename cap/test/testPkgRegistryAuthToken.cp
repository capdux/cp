// Tests for registry-auth-token (npm/registry-auth-token@5.1.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    AuthOptions,
    AuthType,
    DEFAULT_REGISTRY,
    KvEntry,
    freeNpmrc,
    getRegistryAuthToken,
    getRegistryUrl,
    parseNpmrc,
} from "registry-auth-token";

test("registry-auth-token: bearer token lookup and trailing slash handling", () => {
    const alloc = std.testing.allocator;
    const rc: [1]KvEntry = [
        KvEntry { key: "//registry.npmjs.org/:_authToken", value: "npm_secret_123" },
    ];
    const tok = (try getRegistryAuthToken(alloc, "https://registry.npmjs.org/", AuthOptions { npmrc: &rc })).?;
    defer tok.deinit(alloc);
    expect(tok.kind == AuthType.Bearer).toBe(true);
    expect(std.mem.eql(u8, tok.token, "npm_secret_123")).toBe(true);
});

test("registry-auth-token: basic auth username + base64 password", () => {
    const alloc = std.testing.allocator;
    const rc: [2]KvEntry = [
        KvEntry { key: "//my.registry.local/:username", value: "alice" },
        KvEntry { key: "//my.registry.local/:_password", value: "czNjcjN0" },
    ];
    const tok = (try getRegistryAuthToken(alloc, "https://my.registry.local/", AuthOptions { npmrc: &rc })).?;
    defer tok.deinit(alloc);
    expect(tok.kind == AuthType.Basic).toBe(true);
    expect(std.mem.eql(u8, tok.username.?, "alice")).toBe(true);
    expect(std.mem.eql(u8, tok.password.?, "s3cr3t")).toBe(true);
    expect(std.mem.eql(u8, tok.token, "YWxpY2U6czNjcjN0")).toBe(true);
});

test("registry-auth-token: env var expansion, recursive path lookup, and legacy _auth", () => {
    const alloc = std.testing.allocator;
    const rc: [2]KvEntry = [
        KvEntry { key: "//artifactory.local/npm/:_authToken", value: "${NPM_TOKEN}" },
        KvEntry { key: "_auth", value: "bGVnYWN5" },
    ];
    const env: [1]KvEntry = [
        KvEntry { key: "NPM_TOKEN", value: "resolved_tok" },
    ];
    const rec = (try getRegistryAuthToken(alloc, "https://artifactory.local/npm/deep/nested/pkg", AuthOptions {
        npmrc: &rc,
        recursive: true,
        env: &env,
    })).?;
    defer rec.deinit(alloc);
    expect(rec.kind == AuthType.Bearer).toBe(true);
    expect(std.mem.eql(u8, rec.token, "resolved_tok")).toBe(true);

    const leg = (try getRegistryAuthToken(alloc, "https://other.registry.org/", AuthOptions { npmrc: &rc })).?;
    defer leg.deinit(alloc);
    expect(leg.kind == AuthType.Basic).toBe(true);
    expect(std.mem.eql(u8, leg.token, "bGVnYWN5")).toBe(true);
});

test("registry-auth-token: parseNpmrc and getRegistryUrl", () => {
    const alloc = std.testing.allocator;
    const raw = "registry=https://custom.npm.org\n@myorg:registry=https://org.npm.org/api\n";
    const entries = try parseNpmrc(alloc, raw);
    defer freeNpmrc(alloc, entries);

    const scoped = try getRegistryUrl(alloc, "@myorg", entries);
    defer alloc.free(scoped);
    expect(std.mem.eql(u8, scoped, "https://org.npm.org/api/")).toBe(true);

    const def_rc = try getRegistryUrl(alloc, "@other", entries);
    defer alloc.free(def_rc);
    expect(std.mem.eql(u8, def_rc, "https://custom.npm.org/")).toBe(true);

    const fallback = try getRegistryUrl(alloc, null, &.{});
    defer alloc.free(fallback);
    expect(std.mem.eql(u8, fallback, DEFAULT_REGISTRY)).toBe(true);
});
