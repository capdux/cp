// Tests for unic-common (crates.io/unic-common@0.9.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    PKG_NAME,
    PKG_VERSION,
    PKG_DESCRIPTION,
    Ordering,
    UnicodeVersion,
} from "unic-common";

test("unic-common: package metadata and UnicodeVersion ops", () => {
    expect(std.mem.eql(u8, PKG_NAME, "unic-common")).toBe(true);
    expect(std.mem.eql(u8, PKG_VERSION, "0.9.0")).toBe(true);
    expect(PKG_DESCRIPTION.len > 0).toBe(true);

    const def = UnicodeVersion.default();
    expect(def.major).toBe(0);
    expect(def.minor).toBe(0);
    expect(def.micro).toBe(0);

    const v10 = UnicodeVersion.init(10, 0, 0);
    const v11 = UnicodeVersion.fromU8Tuple(11, 0, 0);
    const v11_1 = UnicodeVersion.init(11, 0, 1);
    const v11_2 = UnicodeVersion.init(11, 2, 0);

    expect(v10.eql(UnicodeVersion.init(10, 0, 0))).toBe(true);
    expect(v10.eql(v11)).toBe(false);
    expect(v10.cmp(v11)).toBe(Ordering.Less);
    expect(v11.cmp(v10)).toBe(Ordering.Greater);
    expect(v11.cmp(v11)).toBe(Ordering.Equal);
    expect(v11.lt(v11_1)).toBe(true);
    expect(v11_1.lt(v11_2)).toBe(true);
    expect(v11_2.ge(v11_1)).toBe(true);
    expect(v10.le(v10)).toBe(true);
    expect(v11.gt(v10)).toBe(true);
    expect(v10.hash() == UnicodeVersion.init(10, 0, 0).hash()).toBe(true);
    expect(v10.hash() != v11.hash()).toBe(true);

    let buf: [32]u8 = undefined;
    const s = try v11_1.fmtBuf(buf[0..]);
    expect(std.mem.eql(u8, s, "11.0.1")).toBe(true);

    const alloc = std.testing.allocator;
    const owned = try v11_2.fmtAlloc(alloc);
    defer alloc.free(owned);
    expect(std.mem.eql(u8, owned, "11.2.0")).toBe(true);
});
