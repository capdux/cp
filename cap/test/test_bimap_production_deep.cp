// Source: native-cp-stdlib (Bidirectional 1-to-1 Map)
const std = @import("std");
import { BiMap, BiMapError, StringBiMap } from "cap:ds";
import cap from "cap";
import { test, expect_eq } from "cap:test";

test("BiMap(u32, u64) bidirectional O(1) insert and lookup", () => {
    const alloc = std.testing.allocator;
    let bm = BiMap(u32, u64).init(alloc);
    defer bm.deinit();

    bm.insert(1, 1001)?;
    bm.insert(2, 2002)?;
    bm.insert(3, 3003)?;

    expect_eq(bm.len(), 3 as usize);
    expect_eq(bm.containsLeft(2), true);
    expect_eq(bm.containsRight(2002), true);
    expect_eq(bm.getRight(1).?, 1001 as u64);
    expect_eq(bm.getLeft(2002).?, 2 as u32);
    expect_eq(bm.getRight(99) == null, true);
    expect_eq(bm.getLeft(9999) == null, true);

    const removed_r = bm.removeByLeft(2);
    expect_eq(removed_r.?, 2002 as u64);
    expect_eq(bm.len(), 2 as usize);
    expect_eq(bm.containsLeft(2), false);
    expect_eq(bm.containsRight(2002), false);

    const removed_l = bm.removeByRight(3003);
    expect_eq(removed_l.?, 3 as u32);
    expect_eq(bm.len(), 1 as usize);

    bm.clear();
    expect_eq(bm.len(), 0 as usize);
});

test("BiMap insert rejects DuplicateLeft and DuplicateRight", () => {
    const alloc = std.testing.allocator;
    let bm = BiMap(u32, u64).init(alloc);
    defer bm.deinit();

    bm.insert(10, 100)?;

    let got_dup_left = false;
    bm.insert(10, 200) catch |e| {
        if (e == BiMapError.DuplicateLeft) {
            got_dup_left = true;
        }
    };
    expect_eq(got_dup_left, true);

    let got_dup_right = false;
    bm.insert(20, 100) catch |e| {
        if (e == BiMapError.DuplicateRight) {
            got_dup_right = true;
        }
    };
    expect_eq(got_dup_right, true);
    expect_eq(bm.len(), 1 as usize);
    expect_eq(bm.getRight(10).?, 100 as u64);
});

test("BiMap forceInsert overwrites and cleans old bidirectional mappings", () => {
    const alloc = std.testing.allocator;
    let bm = BiMap(u32, u64).init(alloc);
    defer bm.deinit();

    bm.insert(1, 100)?;
    bm.insert(2, 200)?;

    // Force-inserting (1, 200) must remove old (1, 100) and (2, 200)
    bm.forceInsert(1, 200)?;

    expect_eq(bm.len(), 1 as usize);
    expect_eq(bm.getRight(1).?, 200 as u64);
    expect_eq(bm.getLeft(200).?, 1 as u32);
    expect_eq(bm.containsRight(100), false);
    expect_eq(bm.containsLeft(2), false);
});

test("StringBiMap deep copy management and removeByLeft/removeByRight", () => {
    const alloc = std.testing.allocator;
    let sbm = StringBiMap.init(alloc);
    defer sbm.deinit();

    let buf_l = alloc.dupe(u8, "usr_1")?;
    defer alloc.free(buf_l);
    let buf_r = alloc.dupe(u8, "alice")?;
    defer alloc.free(buf_r);
    sbm.insert(buf_l, buf_r)?;

    // Mutate stack buffers to verify StringBiMap owns independent deep copies
    buf_l[0] = 'x';
    buf_r[0] = 'z';

    expect_eq(std.mem.eql(u8, sbm.getRight("usr_1").?, "alice"), true);
    expect_eq(std.mem.eql(u8, sbm.getLeft("alice").?, "usr_1"), true);

    sbm.insert("usr_2", "bob")?;
    sbm.forceInsert("usr_1", "bob")?;

    expect_eq(sbm.len(), 1 as usize);
    expect_eq(sbm.containsRight("alice"), false);
    expect_eq(sbm.containsLeft("usr_2"), false);
    expect_eq(std.mem.eql(u8, sbm.getRight("usr_1").?, "bob"), true);

    expect_eq(sbm.removeByLeft("usr_1"), true);
    expect_eq(sbm.removeByLeft("usr_1"), false);
    expect_eq(sbm.len(), 0 as usize);

    sbm.insert("k1", "v1")?;
    expect_eq(sbm.removeByRight("v1"), true);
    expect_eq(sbm.len(), 0 as usize);

    sbm.insert("k2", "v2")?;
    sbm.clear();
    expect_eq(sbm.len(), 0 as usize);
});

test("cap.bimap dynamic mount and zero-leak verification", () => {
    const alloc = std.testing.allocator;
    let bm = cap.ds.BiMap(u32, u64).init(alloc);
    defer bm.deinit();

    bm.insert(42, 4200)?;
    expect_eq(bm.getLeft(4200).?, 42 as u32);

    let sbm = cap.ds.StringBiMap.init(alloc);
    defer sbm.deinit();

    sbm.insert("alpha", "beta")?;
    expect_eq(std.mem.eql(u8, sbm.getRight("alpha").?, "beta"), true);
    expect_eq(std.mem.eql(u8, sbm.getLeft("beta").?, "alpha"), true);
});
