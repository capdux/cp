// Tests for node-emoji (npm/node-emoji@2.2.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    emojify,
    find,
    get,
    has,
    random,
    replace,
    search,
    strip,
    unemojify,
    which,
} from "node-emoji";

test("node-emoji: get, has, find, which", () => {
    const alloc = std.testing.allocator;
    expect(std.mem.eql(u8, get("coffee").?, "☕")).toBe(true);
    expect(std.mem.eql(u8, get(":rocket:").?, "🚀")).toBe(true);
    expect(get("not_real") == null).toBe(true);

    expect(has("fire")).toBe(true);
    expect(has("🔥")).toBe(true);
    expect(has("nope")).toBe(false);

    const f1 = find("❤️").?;
    expect(std.mem.eql(u8, f1.key, "heart")).toBe(true);
    const f2 = find(":tada:").?;
    expect(std.mem.eql(u8, f2.emoji, "🎉")).toBe(true);

    const w1 = (try which(alloc, "👍🏽", false)).?;
    defer alloc.free(w1);
    expect(std.mem.eql(u8, w1, "+1")).toBe(true);

    const w2 = (try which(alloc, "🔥", true)).?;
    defer alloc.free(w2);
    expect(std.mem.eql(u8, w2, ":fire:")).toBe(true);
});

test("node-emoji: emojify, unemojify, strip, replace, search, random", () => {
    const alloc = std.testing.allocator;
    const e1 = try emojify(alloc, "I :heart: :coffee: and :unknown:!", null);
    defer alloc.free(e1);
    expect(std.mem.eql(u8, e1, "I ❤️ ☕ and :unknown:!")).toBe(true);

    const e2 = try emojify(alloc, "Hello :missing:!", "?");
    defer alloc.free(e2);
    expect(std.mem.eql(u8, e2, "Hello ?!")).toBe(true);

    const u1 = try unemojify(alloc, "Launch 🚀 now 🔥!");
    defer alloc.free(u1);
    expect(std.mem.eql(u8, u1, "Launch :rocket: now :fire:!")).toBe(true);

    const s1 = try strip(alloc, "🔥 hot ☕ coffee", false);
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "hot coffee")).toBe(true);

    const r1 = try replace(alloc, "Go 🚀 fast", "[X]", true);
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "Go [X] fast")).toBe(true);

    const hits = try search(alloc, "heart");
    defer alloc.free(hits);
    expect(hits.len >= 3).toBe(true);

    const rnd = random(42);
    expect(rnd.key.len > 0 && rnd.emoji.len > 0).toBe(true);
});
