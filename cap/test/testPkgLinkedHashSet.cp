// Tests for linked-hash-set (crates.io/linked_hash_set@0.1.6)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    LinkedHashSet,
    StringLinkedHashSet,
    I64LinkedHashSet,
    serializeJson,
    deserializeJsonI64,
} from "linked-hash-set";

fn isEven(x: i64): bool {
    return @mod(x, 2) == 0;
}

test("linked-hash-set: insertion order, insert move-to-back, insertIfAbsent, refresh", () => {
    const allocator = std.heap.page_allocator;
    let set = I64LinkedHashSet.init(allocator);
    defer set.deinit();

    expect(try set.insert(10)).toBe(true);
    expect(try set.insert(20)).toBe(true);
    expect(try set.insert(30)).toBe(true);
    expect(set.len()).toBe(3);
    expect(set.front().?).toBe(10);
    expect(set.back().?).toBe(30);

    // Re-inserting 10 returns false and moves it to the back -> [20, 30, 10]
    expect(try set.insert(10)).toBe(false);
    expect(set.front().?).toBe(20);
    expect(set.back().?).toBe(10);

    // insertIfAbsent does NOT move 20 -> still [20, 30, 10]
    expect(try set.insertIfAbsent(20)).toBe(false);
    expect(set.front().?).toBe(20);
    expect(try set.insertIfAbsent(40)).toBe(true);
    expect(set.back().?).toBe(40);

    // refresh(30) moves 30 to back -> [20, 10, 40, 30]
    expect(set.refresh(30)).toBe(true);
    expect(set.refresh(999)).toBe(false);
    expect(set.back().?).toBe(30);

    const slice = try set.toSlice(allocator);
    defer allocator.free(slice);
    expect(slice.len).toBe(4);
    expect(slice[0]).toBe(20);
    expect(slice[1]).toBe(10);
    expect(slice[2]).toBe(40);
    expect(slice[3]).toBe(30);
});

test("linked-hash-set: remove, popFront, popBack, double-ended iter, drain, retain", () => {
    const allocator = std.heap.page_allocator;
    const init_vals: [6]i64 = [1, 2, 3, 4, 5, 6];
    let set = try I64LinkedHashSet.fromSlice(allocator, &init_vals);
    defer set.deinit();

    expect(set.remove(3)).toBe(true);
    expect(set.remove(3)).toBe(false);
    expect(set.popFront().?).toBe(1);
    expect(set.popBack().?).toBe(6);
    // Remaining: [2, 4, 5]
    let it = set.iter();
    expect(it.len()).toBe(3);
    expect(it.next().?).toBe(2);
    expect(it.nextBack().?).toBe(5);
    expect(it.next().?).toBe(4);
    expect(it.next() == null).toBe(true);

    // retain even numbers -> [2, 4]
    set.retain(isEven);
    expect(set.len()).toBe(2);
    expect(set.contains(5)).toBe(false);

    // drain empties set in insertion order
    let dr = set.drain();
    const drained = try dr.collect(allocator);
    defer allocator.free(drained);
    expect(drained.len).toBe(2);
    expect(drained[0]).toBe(2);
    expect(drained[1]).toBe(4);
    expect(set.isEmpty()).toBe(true);
});

test("linked-hash-set: set algebra (union, intersection, difference, symmetricDifference, predicates)", () => {
    const allocator = std.heap.page_allocator;
    const a_vals: [4]i64 = [1, 2, 3, 4];
    const b_vals: [4]i64 = [3, 4, 5, 6];
    let a = try I64LinkedHashSet.fromSlice(allocator, &a_vals);
    defer a.deinit();
    let b = try I64LinkedHashSet.fromSlice(allocator, &b_vals);
    defer b.deinit();

    expect(a.isDisjoint(&b)).toBe(false);
    expect(a.isSubset(&b)).toBe(false);

    let u = try a.bitOr(&b);
    defer u.deinit();
    expect(u.len()).toBe(6);
    expect(a.isSubset(&u)).toBe(true);
    expect(u.isSuperset(&b)).toBe(true);

    let inter = try a.bitAnd(&b);
    defer inter.deinit();
    expect(inter.len()).toBe(2);
    expect(inter.front().?).toBe(3);
    expect(inter.back().?).toBe(4);

    let diff = try a.sub(&b);
    defer diff.deinit();
    expect(diff.len()).toBe(2);
    expect(diff.front().?).toBe(1);
    expect(diff.back().?).toBe(2);

    let sym = try a.bitXor(&b);
    defer sym.deinit();
    expect(sym.len()).toBe(4);
    expect(sym.contains(1)).toBe(true);
    expect(sym.contains(2)).toBe(true);
    expect(sym.contains(5)).toBe(true);
    expect(sym.contains(6)).toBe(true);
    expect(sym.isDisjoint(&inter)).toBe(true);
});

test("linked-hash-set: strings, equality, hash, and JSON serde roundtrip", () => {
    const allocator = std.heap.page_allocator;
    let s1 = StringLinkedHashSet.init(allocator);
    defer s1.deinit();
    * = try s1.insert("alpha");
    * = try s1.insert("beta");
    * = try s1.insert("gamma");

    let s2 = StringLinkedHashSet.init(allocator);
    defer s2.deinit();
    * = try s2.insert("gamma");
    * = try s2.insert("beta");
    * = try s2.insert("alpha");

    // Set equality ignores order, eqlOrdered enforces order
    expect(s1.eql(&s2)).toBe(true);
    expect(s1.eqlOrdered(&s2)).toBe(false);
    expect(s1.hashValue() != s2.hashValue()).toBe(true);

    const json_str = try serializeJson(allocator, &s1);
    defer allocator.free(json_str);
    expect(std.mem.eql(u8, json_str, "[\"alpha\",\"beta\",\"gamma\"]")).toBe(true);

    let nums = try deserializeJsonI64(I64LinkedHashSet, allocator, "[7, 2, 9, 2]");
    defer nums.deinit();
    expect(nums.len()).toBe(3);
    // Second `2` moves 2 to the back -> [7, 9, 2]
    expect(nums.front().?).toBe(7);
    expect(nums.back().?).toBe(2);
});
