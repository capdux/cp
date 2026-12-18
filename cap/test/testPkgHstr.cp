// Tests for hstr (crates.io/hstr@5.1.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    MAX_INLINE_LEN,
    TaggedValue,
    CodePoint,
    Wtf8,
    Wtf8Buf,
    AtomStore,
    Atom,
    Wtf8Atom,
    CachedAtom,
    inlineAtom,
    storeAtom,
    validateWtf8,
} from "hstr";

test("hstr: inline SSO atoms up to 7 bytes and O(1) equality", () => {
    const empty = Atom.default();
    expect(empty.isInline()).toBe(true);
    expect(empty.len() == 0).toBe(true);
    expect(empty.isEmpty()).toBe(true);
    expect(empty.eqlStr("")).toBe(true);

    const short_a = inlineAtom("hello").?;
    const short_b = inlineAtom("hello").?;
    const short_c = inlineAtom("world").?;
    expect(short_a.isInline()).toBe(true);
    expect(short_a.unsafe_data.raw == short_b.unsafe_data.raw).toBe(true);
    expect(short_a.eql(short_b)).toBe(true);
    expect(!short_a.eql(short_c)).toBe(true);
    expect(short_a.cmp(short_c) == .lt).toBe(true);

    const seven = inlineAtom("1234567").?;
    expect(seven.len() == MAX_INLINE_LEN).toBe(true);
    expect(seven.eqlStr("1234567")).toBe(true);

    expect(inlineAtom("12345678") == null).toBe(true);
});

test("hstr: AtomStore interning, O(1) pointer equality, refcount and GC", () => {
    const alloc = std.testing.allocator;
    let store = try AtomStore.init(alloc);
    defer store.deinit();

    const a1 = try storeAtom(&store, "super_long_identifier_name");
    const a2 = try storeAtom(&store, "super_long_identifier_name");
    const b1 = try storeAtom(&store, "another_long_identifier_name");

    expect(a1.isDynamic()).toBe(true);
    expect(a1.unsafe_data.raw == a2.unsafe_data.raw).toBe(true);
    expect(a1.eql(a2)).toBe(true);
    expect(!a1.eql(b1)).toBe(true);
    expect(store.len() == 2).toBe(true);
    // store (1) + a1 (1) + a2 (1) = 3
    expect(a1.strongCount() == 3).toBe(true);

    a1.deinit();
    a2.deinit();
    // Only store holds a1's entry now -> gc should reclaim 1 entry
    const freed = try store.gc();
    expect(freed == 1).toBe(true);
    expect(store.len() == 1).toBe(true);
    expect(!store.contains("super_long_identifier_name")).toBe(true);
    expect(store.contains("another_long_identifier_name")).toBe(true);

    b1.deinit();
    const freed2 = try store.gc();
    expect(freed2 == 1).toBe(true);
    expect(store.isEmpty()).toBe(true);
});

test("hstr: ASCII case conversion (stack & heap paths) and CachedAtom", () => {
    const alloc = std.testing.allocator;
    let store = try AtomStore.init(alloc);
    defer store.deinit();

    const mixed = try Atom.newIn(&store, "HelloWorld_Identifier");
    defer mixed.deinit();
    const lower = try mixed.toAsciiLowercaseIn(&store);
    defer lower.deinit();
    const upper = try mixed.toAsciiUppercaseIn(&store);
    defer upper.deinit();

    expect(lower.eqlStr("helloworld_identifier")).toBe(true);
    expect(upper.eqlStr("HELLOWORLD_IDENTIFIER")).toBe(true);
    expect(lower.eqIgnoreAsciiCase(upper)).toBe(true);

    // > 64 bytes heap path
    const long_s = "ABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789_ABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789";
    const long_a = try Atom.newIn(&store, long_s);
    defer long_a.deinit();
    const long_low = try long_a.toAsciiLowercaseIn(&store);
    defer long_low.deinit();
    let low_ibuf: [7]u8 = undefined;
    expect(std.mem.startsWith(u8, long_low.asStr(&low_ibuf), "abcdefghijklmnopqrstuvwxyz")).toBe(true);

    let cache = CachedAtom.init();
    defer cache.deinit();
    const c1 = try cache.getOrInit(&store, "cached_identifier_value");
    defer c1.deinit();
    const c2 = try cache.getOrInit(&store, "cached_identifier_value");
    defer c2.deinit();
    expect(c1.unsafe_data.raw == c2.unsafe_data.raw).toBe(true);
});

test("hstr: WTF-8 surrogate merging, validation, wide roundtrip, and Wtf8Atom", () => {
    const alloc = std.testing.allocator;
    let store = try AtomStore.init(alloc);
    defer store.deinit();

    let buf = Wtf8Buf.init(alloc);
    defer buf.deinit();
    try buf.pushStr("hi");
    // Push lead surrogate U+D83D then trail surrogate U+DE00 -> must merge into U+1F600!
    try buf.push(CodePoint.fromU32(0xD83D).?);
    try buf.push(CodePoint.fromU32(0xDE00).?);
    expect(buf.asStr() != null).toBe(true);
    expect(validateWtf8(buf.asBytes())).toBe(true);

    // Unpaired surrogate in Wtf8Buf & Wtf8Atom
    const wide_input: [3]u16 = [ 'a', 0xD800, 'b' ];
    let unpaired = try Wtf8Buf.fromWide(alloc, &wide_input);
    defer unpaired.deinit();
    expect(unpaired.asStr() == null).toBe(true);
    expect(validateWtf8(unpaired.asBytes())).toBe(true);

    const lossy = try unpaired.toStringLossy(alloc);
    defer alloc.free(lossy);
    expect(std.mem.eql(u8, lossy, "a\xEF\xBF\xBDb")).toBe(true);

    const wa = try Wtf8Atom.fromWtf8BufIn(&store, unpaired);
    defer wa.deinit();
    expect(!wa.isValidUtf8()).toBe(true);
    expect(wa.len() == 5).toBe(true);
    expect(wa.isInline()).toBe(true);
});
