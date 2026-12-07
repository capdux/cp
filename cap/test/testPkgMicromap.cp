// Tests for micromap (crates.io/micromap@0.3.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { Map, Set, KeyValue, MicroMapError } from "micromap";

fn keepEvenValues(_k: *const []const u8, v: *i32): bool {
    * = _k;
    return @mod(v.*, 2) == 0;
}

fn addTen(v: *i32) {
    v.* += 10;
}

fn keepGtTwo(v: *const i32): bool {
    return v.* > 2;
}

test("micromap: Map insert, get, getMut, remove, checkedInsert, retain", () => {
    let m = Map([]const u8, i32, 4).new();
    expect(m.isEmpty()).toBe(true);
    expect(m.capacity()).toBe(4);

    expect(m.insert("a", 1) == null).toBe(true);
    expect(m.insert("b", 2) == null).toBe(true);
    expect(m.insert("c", 3) == null).toBe(true);
    expect(m.insert("a", 10).?).toBe(1);
    expect(m.len()).toBe(3);

    expect(m.getVal("a").?).toBe(10);
    expect(m.containsKey("b")).toBe(true);
    expect(m.containsKey("z")).toBe(false);

    if (p := m.getMut("b")) {
        p.* = 20;
    }
    expect(m.getVal("b").?).toBe(20);

    // Fill to capacity and verify checkedInsert returns null on overflow
    expect(m.insert("d", 4) == null).toBe(true);
    expect(m.isFull()).toBe(true);
    expect(m.checkedInsert("e", 5) == null).toBe(true);
    expect(m.insertChecked("e", 5) == MicroMapError.CapacityExceeded).toBe(true);

    // Retain only even values (a=10, b=20, d=4 kept; c=3 dropped)
    m.retain(keepEvenValues);
    expect(m.len()).toBe(3);
    expect(m.containsKey("c")).toBe(false);

    // Remove
    expect(m.remove("b").?).toBe(20);
    expect(m.len()).toBe(2);
});

test("micromap: Map Entry API, getDisjointMut, iterators, drain, JSON", () => {
    const alloc = std.testing.allocator;
    let m = Map([]const u8, i32, 4).new();

    let e1 = m.entry("x");
    expect(e1.isVacant()).toBe(true);
    const px = e1.orInsert(5);
    expect(px.*).toBe(5);

    let e2 = m.entry("x");
    expect(e2.isOccupied()).toBe(true);
    * = e2.andModify(addTen);
    expect(m.getVal("x").?).toBe(15);

    * = m.insert("y", 25);

    // Disjoint mutable lookup
    const ks: [2][]const u8 = ["x", "y"];
    const ptrs = try m.getDisjointMut(2, ks);
    ptrs[0].?.* += 1;
    ptrs[1].?.* += 2;
    expect(m.getVal("x").?).toBe(16);
    expect(m.getVal("y").?).toBe(27);

    // Duplicate key rejected by getDisjointMut
    const dup_ks: [2][]const u8 = ["x", "x"];
    expect(m.getDisjointMut(2, dup_ks) == MicroMapError.DuplicateDisjointKey).toBe(true);

    // JSON formatting
    const js = try m.toJson(alloc);
    defer alloc.free(js);
    expect(std.mem.indexOf(u8, js, "\"x\":16") != null).toBe(true);
    expect(std.mem.indexOf(u8, js, "\"y\":27") != null).toBe(true);

    // Drain empties the map
    let dr = m.drain();
    expect(m.isEmpty()).toBe(true);
    expect(dr.len()).toBe(2);
    let sum: i32 = 0;
    while (pair := dr.next()) {
        sum += pair.value;
    }
    expect(sum).toBe(43);
});

test("micromap: Set operations, algebra, relations, and retain", () => {
    const alloc = std.testing.allocator;
    const a_arr: [3]i32 = [1, 2, 3];
    const b_arr: [3]i32 = [2, 3, 4];
    let a = Set(i32, 4).fromArray(3, a_arr);
    let b = Set(i32, 4).fromArray(3, b_arr);

    expect(a.len()).toBe(3);
    expect(a.contains(2)).toBe(true);
    expect(a.isDisjoint(4, &b)).toBe(false);

    const inter = a.bitAnd(4, &b);
    expect(inter.len()).toBe(2);
    expect(inter.isSubset(4, &a)).toBe(true);
    expect(a.isSuperset(4, &inter)).toBe(true);

    const diff = a.sub(4, &b);
    expect(diff.len()).toBe(1);
    expect(diff.contains(1)).toBe(true);

    const uni = a.bitOr(4, &b);
    expect(uni.len()).toBe(4);
    expect(uni.contains(1) && uni.contains(4)).toBe(true);

    const sym = a.bitXor(4, &b);
    expect(sym.len()).toBe(2);
    expect(sym.contains(1) && sym.contains(4)).toBe(true);

    const js = try diff.toJson(alloc);
    defer alloc.free(js);
    expect(std.mem.eql(u8, js, "[1]")).toBe(true);

    b.retain(keepGtTwo);
    expect(b.len()).toBe(2);
    expect(b.contains(3) && b.contains(4)).toBe(true);
    expect(b.take(3).?).toBe(3);
    expect(b.len()).toBe(1);
});
