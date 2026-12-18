// cap/test/testPkgKstring.cp — Comprehensive tests for kstring package
import { test, expect } from "cap:test";
import { CpVec } from "cap:col";
import {
    Ordering,
    BoxedStr,
    ArcStr,
    RcStr,
    StackString,
    StackString15,
    StackString22,
    StackString64,
    KString,
    KStringMaxInline,
    KStringArc,
    KStringRc,
    KStringRef,
    KStringCow,
    isCharBoundary,
    kstringRefToOwned,
} from "kstring";

const std = @import("std");

test("kstring: StackString creation, truncate, ASCII case, and boundary checks", () => {
    const s_opt = StackString.tryNew("foo");
    expect(s_opt != null).toBe(true);
    let s = s_opt.?;
    expect(s.len() == 3).toBe(true);
    expect(s.eqlStr("foo")).toBe(true);
    s.makeAsciiUppercase();
    expect(s.eqlStr("FOO")).toBe(true);
    expect(s.truncate(2)).toBe(true);
    expect(s.eqlStr("FO")).toBe(true);
    s.clear();
    expect(s.isEmpty()).toBe(true);

    // Exceeds 15-byte inline capacity
    const too_long = StackString15.tryNew("0123456789abcdef");
    expect(too_long == null).toBe(true);
    // Fits in 22-byte max_inline capacity
    const s22 = StackString22.tryNew("0123456789abcdef");
    expect(s22 != null && s22.?.len() == 16).toBe(true);

    // UTF-8 char boundary check on multi-byte char
    expect(isCharBoundary("ƒoo", 0)).toBe(true);
    expect(isCharBoundary("ƒoo", 1)).toBe(false);
    expect(isCharBoundary("ƒoo", 2)).toBe(true);
});

test("kstring: KString singleton, inline, owned, and KStringRef provenance", () => {
    let lit = KString.fromStatic("literal_key_that_is_very_long_for_inline");
    defer lit.deinit();
    expect(lit.isSingleton()).toBe(true);
    expect(lit.asRef().isStatic()).toBe(true);

    let inl = KString.fromRef("short_key");
    defer inl.deinit();
    expect(inl.isInline()).toBe(true);
    expect(inl.eqlStr("short_key")).toBe(true);

    let owned = KString.fromRef("a_much_longer_heap_allocated_map_key");
    defer owned.deinit();
    expect(owned.isOwned()).toBe(true);
    expect(KString.startsWith(owned, "a_much")).toBe(true);
    expect(KString.endsWith(owned, "map_key")).toBe(true);

    // Roundtrip KStringRef -> KString preserving singleton
    let r = KStringRef.fromStatic("field_name");
    let promoted = kstringRefToOwned(r);
    defer promoted.deinit();
    expect(promoted.isSingleton()).toBe(true);
    expect(promoted.eqlStr("field_name")).toBe(true);
});

test("kstring: KStringCow, CowStr, and backends (BoxedStr, ArcStr, RcStr)", () => {
    let cow_b = KStringCow.fromRef("borrowed_val");
    defer cow_b.deinit();
    expect(cow_b.isBorrowed()).toBe(true);
    let owned_ks = cow_b.intoOwned();
    defer owned_ks.deinit();
    expect(owned_ks.isInline()).toBe(true);
    expect(owned_ks.eqlStr("borrowed_val")).toBe(true);

    let cow_s = KStringCow.fromStatic("static_val");
    defer cow_s.deinit();
    let cs = cow_s.intoCowStr();
    defer cs.deinit();
    expect(cs.isBorrowed()).toBe(true);
    expect(std.mem.eql(u8, cs.asStr(), "static_val")).toBe(true);

    let arc = KStringArc.fromRef("01234567890123456789");
    defer arc.deinit();
    expect(std.mem.eql(u8, arc.asStr(), "01234567890123456789")).toBe(true);

    let rc = KStringRc.fromRef("hello");
    defer rc.deinit();
    expect(std.mem.eql(u8, rc.asStr(), "hello")).toBe(true);

    let b1 = BoxedStr.fromStr("alpha");
    defer b1.deinit();
    let b2 = BoxedStr.fromStr("beta");
    defer b2.deinit();
    expect(b1.cmp(b2) == Ordering.Less).toBe(true);
});
