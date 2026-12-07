// Tests for beef (crates.io/beef@0.5.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Cow,
    StrCow,
    LeanCow,
    LeanStrCow,
    Wide,
    Lean,
    BeefError,
    wideCowSize,
    leanCowSize,
    supportsLean,
    serializeJsonStr,
    deserializeJsonStr,
} from "beef";

test("beef: exact 3-word Wide and 2-word Lean memory sizes", () => {
    const word = @sizeOf(usize);
    expect(wideCowSize()).toBe(3 * word);
    if (supportsLean()) {
        expect(leanCowSize()).toBe(2 * word);
    }
});

test("beef: Wide StrCow borrowed, owned, intoOwned, toMut, clone, hash", () => {
    const alloc = std.testing.allocator;

    const b = StrCow.borrowed("Hello World");
    expect(b.isBorrowed()).toBe(true);
    expect(b.isOwned()).toBe(false);
    expect(b.len()).toBe(11);
    expect(b.capacity()).toBe(0);
    expect(b.eqlSlice("Hello World")).toBe(true);
    expect(std.mem.eql(u8, try b.unwrapBorrowed(), "Hello World")).toBe(true);

    const cs = StrCow.constStr("Const Hello");
    expect(cs.isBorrowed()).toBe(true);
    expect(cs.eqlSlice("Const Hello")).toBe(true);

    let o = try StrCow.ownedCopy(alloc, "Hello World");
    defer o.deinit(alloc);
    expect(o.isOwned()).toBe(true);
    expect(o.isBorrowed()).toBe(false);
    expect(o.eql(b)).toBe(true);
    expect(o.hash()).toBe(b.hash());

    // Empty owned collapses to borrowed
    let empty_o = try StrCow.ownedCopy(alloc, "");
    defer empty_o.deinit(alloc);
    expect(empty_o.isBorrowed()).toBe(true);
    expect(empty_o.isEmpty()).toBe(true);

    // Promote borrowed to owned via pushSlice
    let mut_cow = StrCow.borrowed("Hello");
    defer mut_cow.deinit(alloc);
    try mut_cow.pushSlice(alloc, " Beef!");
    expect(mut_cow.isOwned()).toBe(true);
    expect(mut_cow.eqlSlice("Hello Beef!")).toBe(true);

    try mut_cow.shrinkToFit(alloc);
    expect(mut_cow.capacity()).toBe(11);
    expect(mut_cow.eqlSlice("Hello Beef!")).toBe(true);

    // intoOwned transfers buffer
    let c2 = try StrCow.ownedCopy(alloc, "transfer");
    let list = try c2.intoOwned(alloc);
    defer list.deinit(alloc);
    expect(std.mem.eql(u8, list.items, "transfer")).toBe(true);
});

test("beef: LeanStrCow 2-word packing & slice Cow(i32)", () => {
    const alloc = std.testing.allocator;

    const lb = LeanStrCow.borrowed("lean-borrowed");
    expect(lb.isBorrowed()).toBe(true);
    expect(lb.len()).toBe(13);
    expect(lb.eqlSlice("lean-borrowed")).toBe(true);

    let lo = try LeanStrCow.ownedCopy(alloc, "lean-owned");
    defer lo.deinit(alloc);
    expect(lo.isOwned()).toBe(true);
    expect(lo.len()).toBe(10);
    expect(lo.capacity()).toBe(10);
    try lo.push(alloc, '!');
    expect(lo.eqlSlice("lean-owned!")).toBe(true);
    lo.truncate(4);
    expect(lo.eqlSlice("lean")).toBe(true);

    const nums: [4]i32 = [1, 2, 3, 4];
    let slice_cow = LeanCow(i32).borrowed(&nums);
    defer slice_cow.deinit(alloc);
    expect(slice_cow.isBorrowed()).toBe(true);
    expect(slice_cow.len()).toBe(4);
    try slice_cow.push(alloc, 42);
    expect(slice_cow.isOwned()).toBe(true);
    expect(slice_cow.len()).toBe(5);
    expect(slice_cow.get(4).?).toBe(42);
});

test("beef: zero-copy JSON serde for Wide and Lean Cow", () => {
    const alloc = std.testing.allocator;

    // Unescaped string stays borrowed (zero-copy!)
    let c1 = try deserializeJsonStr(Wide, alloc, "\"hello world\"");
    defer c1.deinit(alloc);
    expect(c1.isBorrowed()).toBe(true);
    expect(c1.eqlSlice("hello world")).toBe(true);

    // Escaped string allocates owned buffer
    let c2 = try deserializeJsonStr(Lean, alloc, "\"line1\\nline2\\t\\u0041\"");
    defer c2.deinit(alloc);
    expect(c2.isOwned()).toBe(true);
    expect(c2.eqlSlice("line1\nline2\tA")).toBe(true);

    const enc = try serializeJsonStr(alloc, c2);
    defer alloc.free(enc);
    expect(std.mem.eql(u8, enc, "\"line1\\nline2\\tA\"")).toBe(true);
});
