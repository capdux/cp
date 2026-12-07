// Tests for unique-string (npm unique-string@3.0.0 1:1 port)
const std = @import("std");
import { test, expect } from "cap:test";
import { uniqueString } from "../../packages/unique-string/src/index.cp";

fn isLowerHex32(s: []const u8): bool {
    if (s.len != 32) return false;
    for (c of s) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    return true;
}

test("1. unique-string — generates unique 32-char lowercase hex strings", () => {
    const s1 = uniqueString();
    const s2 = uniqueString();
    expect(s1.len).toBe(32);
    expect(s2.len).toBe(32);
    expect(isLowerHex32(s1)).toBe(true);
    expect(isLowerHex32(s2)).toBe(true);
    expect(std.mem.eql(u8, s1, s2)).toBe(false);
});
