// cap/test/testPkgUncased.cp — Comprehensive tests for uncased package
import { test, expect } from "cap:test";
import {
    Ordering,
    Fnv1aHasher,
    UncasedStr,
    Uncased,
    UncasedStorage,
    eq,
    toAsciiLowercaseByte,
    toAsciiUppercaseByte,
    eqBytesIgnoreAsciiCase,
    cmpBytesIgnoreAsciiCase,
    hashBytesIgnoreAsciiCase,
    serializeUncasedStr,
    deserializeUncasedStr,
    serializeUncased,
    deserializeUncased,
} from "uncased";

test("uncased: top-level eq and ASCII helpers", () => {
    expect(eq("ENV", "env")).toBe(true);
    expect(eq("bRoWN", "BROWN")).toBe(true);
    expect(eq("hi", "HI")).toBe(true);
    expect(eq("dogs are COOL!", "DOGS are cool!")).toBe(true);
    expect(eq("hello", "world")).toBe(false);
    expect(eq("hello", "hell")).toBe(false);
    expect(eq("", "")).toBe(true);

    expect(toAsciiLowercaseByte(65) == 97).toBe(true);
    expect(toAsciiLowercaseByte(90) == 122).toBe(true);
    expect(toAsciiLowercaseByte(97) == 97).toBe(true);
    expect(toAsciiUppercaseByte(97) == 65).toBe(true);
    expect(toAsciiUppercaseByte(122) == 90).toBe(true);
    expect(toAsciiUppercaseByte(65) == 65).toBe(true);
});

test("uncased: UncasedStr equality, case preservation, slicing, and startsWith", () => {
    const x = UncasedStr.init("hello!");
    const y = UncasedStr.init("HelLo!");

    expect(x.equals(y)).toBe(true);
    expect(x.eqStr("HELLO!")).toBe(true);
    expect(x.asStr().len == 6).toBe(true);
    expect(x.len() == 6).toBe(true);
    expect(x.isEmpty()).toBe(false);
    expect(UncasedStr.init("").isEmpty()).toBe(true);

    // Case preservation
    expect(x.asStr()[0] == 104).toBe(true); // 'h'
    expect(y.asStr()[0] == 72).toBe(true);  // 'H'

    // Slicing
    const x_sub = x.sliceTo(4);
    const y_sub = y.sliceTo(4);
    expect(x_sub.equals(y_sub)).toBe(true);
    expect(x_sub.eqStr("HELL")).toBe(true);

    // startsWith / endsWith
    const moo = UncasedStr.init("MoOO");
    expect(UncasedStr.startsWith(moo, "moo")).toBe(true);
    expect(UncasedStr.startsWith(moo, "MOO")).toBe(true);
    expect(UncasedStr.startsWith(moo, "MOOO")).toBe(true);
    expect(UncasedStr.startsWith(moo, "boo")).toBe(false);
    expect(UncasedStr.startsWith(moo, "moooo")).toBe(false);
    expect(UncasedStr.endsWith(moo, "ooo")).toBe(true);
    expect(UncasedStr.endsWith(moo, "OOO")).toBe(true);
    expect(UncasedStr.endsWith(moo, "moo")).toBe(false);

    // Non-ASCII preserved verbatim
    const bee = UncasedStr.init("Bèe");
    expect(UncasedStr.startsWith(bee, "Be")).toBe(false);
    expect(UncasedStr.startsWith(bee, "Bè")).toBe(true);
    expect(UncasedStr.startsWith(bee, "bèe")).toBe(true);
    expect(UncasedStr.startsWith(bee, "BèE")).toBe(true);
});

test("uncased: UncasedStr ordering and hashing", () => {
    const a = UncasedStr.init("apple");
    const b = UncasedStr.init("BANANA");
    const a2 = UncasedStr.init("ApPlE");

    expect(a.cmp(a2) == Ordering.Equal).toBe(true);
    expect(a.cmp(b) == Ordering.Less).toBe(true);
    expect(b.cmp(a) == Ordering.Greater).toBe(true);
    expect(a.lt(b)).toBe(true);
    expect(a.le(a2)).toBe(true);
    expect(b.gt(a)).toBe(true);
    expect(b.ge(a)).toBe(true);

    // Hash equality across different casings
    expect(a.hashValue() == a2.hashValue()).toBe(true);
    expect(UncasedStr.init("Content-Type").hashValue() == UncasedStr.init("content-type").hashValue()).toBe(true);

    let h1 = Fnv1aHasher.init();
    let h2 = Fnv1aHasher.init();
    a.hashWith(&h1);
    a2.hashWith(&h2);
    expect(h1.finish() == h2.finish()).toBe(true);
});

test("uncased: Uncased borrowed and owned lifecycle", () => {
    let borrowed = Uncased.fromBorrowed("Content-Type");
    defer borrowed.deinit();
    expect(borrowed.isBorrowed()).toBe(true);
    expect(borrowed.isOwned()).toBe(false);
    expect(borrowed.eqStr("content-type")).toBe(true);
    expect(borrowed.eqStr("CONTENT-Type")).toBe(true);

    let owned = Uncased.fromOwned("content-TYPE");
    defer owned.deinit();
    expect(owned.isOwned()).toBe(true);
    expect(owned.isBorrowed()).toBe(false);
    expect(borrowed.equals(owned)).toBe(true);
    expect(borrowed.hashValue() == owned.hashValue()).toBe(true);

    let converted = borrowed.intoOwned();
    defer converted.deinit();
    expect(converted.isOwned()).toBe(true);
    expect(converted.equals(borrowed)).toBe(true);

    let cloned = owned.clone();
    defer cloned.deinit();
    expect(cloned.isOwned()).toBe(true);
    expect(cloned.equals(owned)).toBe(true);

    // Serde helpers
    const s = serializeUncasedStr(UncasedStr.init("X-Custom-Header"));
    const ds = deserializeUncasedStr(s);
    expect(ds.eqStr("x-custom-header")).toBe(true);

    let u = deserializeUncased(serializeUncased(borrowed));
    defer u.deinit();
    expect(u.equals(borrowed)).toBe(true);
});
