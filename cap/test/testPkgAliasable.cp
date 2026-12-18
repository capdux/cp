// Tests for aliasable (crates.io/aliasable@0.1.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Pin,
    AliasableMut,
    UniqueBox,
    AliasableBox,
    UniqueVec,
    AliasableVec,
    UniqueString,
    AliasableString,
    isStableDeref,
    isAliasableDeref,
} from "aliasable";

test("aliasable: AliasableMut roundtrip, pin, refs, and debug", () => {
    const alloc = std.testing.allocator;
    let data: u8 = 10;
    let aliasable = AliasableMut(u8).fromUnique(&data);
    expect(aliasable.deref().*).toBe(10);
    expect(unsafe { @intFromPtr(aliasable.asRef()) == @intFromPtr(aliasable.asMut()) }).toBe(true);
    aliasable.derefMut().* = 42;
    expect(data).toBe(42);

    const dbg = try aliasable.fmtAlloc(alloc);
    defer alloc.free(dbg);
    expect(std.mem.eql(u8, dbg, "42")).toBe(true);

    const unique = AliasableMut(u8).intoUnique(aliasable);
    expect(unique.*).toBe(42);

    const pinned = Pin(*u8).newUnchecked(&data);
    const pinned_alias = AliasableMut(u8).fromUniquePin(pinned);
    expect(pinned_alias.asRef().deref().*).toBe(42);
    const back = AliasableMut(u8).intoUniquePin(pinned_alias);
    expect(back.intoInnerUnchecked().*).toBe(42);
});

test("aliasable: AliasableBox roundtrip, pin, refs, and drop", () => {
    const alloc = std.testing.allocator;

    const ubox = try UniqueBox(u32).init(alloc, 10);
    let abox = AliasableBox(u32).fromUnique(ubox);
    expect(abox.deref().*).toBe(10);
    expect(unsafe { @intFromPtr(abox.asRef()) == @intFromPtr(abox.asMut()) }).toBe(true);
    abox.derefMut().* = 99;
    let back = AliasableBox(u32).intoUnique(abox);
    defer back.deinit();
    expect(back.deref().*).toBe(99);

    const pbox = try UniqueBox(u32).pin(alloc, 77);
    const pabox = AliasableBox(u32).fromUniquePin(pbox);
    expect(pabox.asRef().deref().*).toBe(77);
    const pback = AliasableBox(u32).intoUniquePin(pabox);
    let u2 = pback.intoInnerUnchecked();
    defer u2.deinit();
    expect(u2.deref().*).toBe(77);
});

test("aliasable: AliasableVec and AliasableString roundtrip, pin, and intoBytes", () => {
    const alloc = std.testing.allocator;

    let uv = UniqueVec(u8).init(alloc);
    try uv.push(10);
    try uv.push(20);
    let av = AliasableVec(u8).fromUnique(uv);
    expect(av.len()).toBe(2);
    expect(av.deref()[0]).toBe(10);
    expect(av.deref()[1]).toBe(20);
    av.asMut()[1] = 25;
    let uv2 = AliasableVec(u8).intoUnique(av);
    defer uv2.deinit();
    expect(uv2.asSlice()[1]).toBe(25);

    const us = try UniqueString.from(alloc, "hello");
    let as_str = AliasableString.fromUnique(us);
    expect(std.mem.eql(u8, as_str.deref(), "hello")).toBe(true);
    expect(std.mem.eql(u8, as_str.asRef(), "hello")).toBe(true);

    const dbg = try as_str.fmtAlloc(alloc);
    defer alloc.free(dbg);
    expect(std.mem.eql(u8, dbg, "\"hello\"")).toBe(true);

    const pinned_s = Pin(AliasableString).newUnchecked(as_str);
    const pinned_u = AliasableString.intoUniquePin(pinned_s);
    const pinned_a2 = AliasableString.fromUniquePin(pinned_u);
    let bytes = pinned_a2.intoInnerUnchecked().intoBytes();
    defer bytes.deinit();
    expect(std.mem.eql(u8, bytes.deref(), "hello")).toBe(true);

    comptime {
        if (isStableDeref(AliasableBox(u8)) == false) @compileError("expected StableDeref");
        if (isAliasableDeref(AliasableString) == false) @compileError("expected AliasableDeref");
    }
});
