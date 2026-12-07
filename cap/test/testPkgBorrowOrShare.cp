// Tests for borrow-or-share (crates.io/borrow-or-share@0.2.4)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    BorrowMode,
    Ref,
    OwnedString,
    CStringBuf,
    PathBuf,
    CowSlice,
    BoxedSlice,
    RcSlice,
    ArcSlice,
    bos,
    borrowOrShare,
    borrowOrShareStr,
    Text,
} from "borrow-or-share";

test("borrow-or-share: shared slice vs mutable slice and arrays", () => {
    const s: []const u8 = "hello world";
    const r1 = bos(u8, s);
    expect(r1.isShared()).toBe(true);
    expect(r1.isBorrowed()).toBe(false);
    expect(std.mem.eql(u8, r1.cast(), "hello world")).toBe(true);
    expect(r1.len()).toBe(11);
    expect(r1.isEmpty()).toBe(false);

    let arr: [4]u8 = [10, 20, 30, 40];
    const r2 = bos(u8, arr[0..]);
    expect(r2.isBorrowed()).toBe(true);
    expect(r2.len()).toBe(4);
    expect(r2.asSlice()[2]).toBe(30);

    const r3 = bos(u8, &arr);
    expect(r3.isBorrowed()).toBe(true);
    expect(r3.len()).toBe(4);

    const t_shared = Text([]const u8).init("shared-text");
    expect(t_shared.mode() == BorrowMode.Shared).toBe(true);
    expect(std.mem.eql(u8, t_shared.asStr(), "shared-text")).toBe(true);
    expect(t_shared.len()).toBe(11);
    expect(t_shared.isEmpty()).toBe(false);
});

test("borrow-or-share: OwnedString, CStringBuf, PathBuf, Cow, Box, Rc, Arc", () => {
    const alloc = std.testing.allocator;

    let owned = try OwnedString.init(alloc, "owned-str");
    defer owned.deinit();
    const t_owned = Text(OwnedString).init(owned);
    expect(t_owned.mode() == BorrowMode.Borrowed).toBe(true);
    expect(std.mem.eql(u8, t_owned.asStr(), "owned-str")).toBe(true);
    expect(std.mem.eql(u8, borrowOrShareStr(&owned), "owned-str")).toBe(true);

    let cstr = try CStringBuf.init(alloc, "c-string");
    defer cstr.deinit();
    expect(std.mem.eql(u8, borrowOrShareStr(cstr), "c-string")).toBe(true);

    let pbuf = try PathBuf.init(alloc, "/tmp/demo");
    defer pbuf.deinit();
    expect(std.mem.eql(u8, borrowOrShareStr(pbuf), "/tmp/demo")).toBe(true);

    const cow_b = CowSlice(u8).fromBorrowed("cow-b");
    expect(std.mem.eql(u8, borrowOrShare(u8, cow_b), "cow-b")).toBe(true);

    let cow_o = try CowSlice(u8).fromOwned(alloc, "cow-o");
    defer cow_o.deinit();
    expect(std.mem.eql(u8, borrowOrShare(u8, cow_o), "cow-o")).toBe(true);

    let boxed = try BoxedSlice(u8).init(alloc, "boxed");
    defer boxed.deinit();
    expect(std.mem.eql(u8, borrowOrShare(u8, boxed), "boxed")).toBe(true);

    let rc1 = try RcSlice(u8).init(alloc, "rc-data");
    let rc2 = rc1.clone();
    expect(rc1.strongCount()).toBe(2);
    expect(std.mem.eql(u8, borrowOrShare(u8, rc2), "rc-data")).toBe(true);
    rc2.deinit();
    expect(rc1.strongCount()).toBe(1);
    rc1.deinit();

    let arc1 = try ArcSlice(u8).init(alloc, "arc-data");
    let arc2 = arc1.clone();
    expect(arc1.strongCount()).toBe(2);
    expect(std.mem.eql(u8, borrowOrShare(u8, arc2), "arc-data")).toBe(true);
    arc2.deinit();
    expect(arc1.strongCount()).toBe(1);
    arc1.deinit();
});
