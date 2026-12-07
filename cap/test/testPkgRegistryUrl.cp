// Tests for registry-url (npm/registry-url@7.2.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { DEFAULT_URL, registryUrl } from "registry-url";

test("registry-url: default fallback and env precedence", () => {
    const alloc = std.testing.allocator;
    const u1 = try registryUrl(alloc, null, null, null, null);
    defer alloc.free(u1);
    expect(std.mem.eql(u8, u1, DEFAULT_URL)).toBe(true);

    const u2 = try registryUrl(alloc, null, null, "https://lower.example.com", "https://upper.example.com");
    defer alloc.free(u2);
    expect(std.mem.eql(u8, u2, "https://lower.example.com/")).toBe(true);

    const u3 = try registryUrl(alloc, null, null, null, "https://upper.example.com/");
    defer alloc.free(u3);
    expect(std.mem.eql(u8, u3, "https://upper.example.com/")).toBe(true);
});

test("registry-url: scoped and unscoped .npmrc resolution with env override", () => {
    const alloc = std.testing.allocator;
    const rc = "registry=https://custom.npmjs.org\n@myorg:registry=https://npm.myorg.dev/pkg\n";

    const scoped = try registryUrl(alloc, "@myorg", rc, "https://env.example.com", null);
    defer alloc.free(scoped);
    expect(std.mem.eql(u8, scoped, "https://npm.myorg.dev/pkg/")).toBe(true);

    const other_with_env = try registryUrl(alloc, "@other", rc, "https://env.example.com", null);
    defer alloc.free(other_with_env);
    expect(std.mem.eql(u8, other_with_env, "https://env.example.com/")).toBe(true);

    const other_no_env = try registryUrl(alloc, "@other", rc, null, null);
    defer alloc.free(other_no_env);
    expect(std.mem.eql(u8, other_no_env, "https://custom.npmjs.org/")).toBe(true);
});
