// Tests for emojis-list (npm/emojis-list@3.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { EMOJI_COUNT, len, get, indexOf, isEmoji, countMatchingPrefix } from "emojis-list";

test("emojis-list: exact count, indexing, and lookup", () => {
    expect(EMOJI_COUNT).toBe(3075);
    expect(len()).toBe(3075);

    // First and last items from upstream emojis-list@3.0.0
    const first = get(0).?;
    expect(std.mem.eql(u8, first, "🀄️")).toBe(true);
    const second = get(1).?;
    expect(std.mem.eql(u8, second, "🃏")).toBe(true);
    expect(get(3075) == null).toBe(true);

    // Lookup across both halves
    expect(indexOf("🃏").?).toBe(1);
    expect(isEmoji("🃏")).toBe(true);
    expect(isEmoji("©️")).toBe(true);
    expect(isEmoji("not-an-emoji")).toBe(false);
    expect(indexOf("plain text") == null).toBe(true);

    // Boundary between data_a and data_b
    const mid = get(1537).?;
    expect(indexOf(mid).?).toBe(1537);
    expect(countMatchingPrefix("🇦") > 0).toBe(true);
});
