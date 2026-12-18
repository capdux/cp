// Tests for iterare (npm/iterare@1.2.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { iterate, range, repeat, zip, flattenSlices, SliceIter } from "iterare";

fn isEven(x: i64): bool { return @mod(x, 2) == 0; }
fn timesTen(x: i64): i64 { return x * 10; }
fn lessThanFive(x: i64): bool { return x < 5; }
fn addI64(acc: i64, x: i64): i64 { return acc + x; }
fn gt20(x: i64): bool { return x > 20; }
fn positive(x: i64): bool { return x > 0; }

test("iterare: map, filter, take, drop, slice, toArray", () => {
    const alloc = std.testing.allocator;
    const nums: [8]i64 = [1, 2, 3, 4, 5, 6, 7, 8];

    let it = iterate(i64, &nums).filter(isEven).map(i64, timesTen).drop(1).take(2);
    const out = try it.toArray(alloc);
    defer alloc.free(out);
    expect(out.len).toBe(2);
    expect(out[0]).toBe(40);
    expect(out[1]).toBe(60);

    let sl = iterate(i64, &nums).slice(2, 5);
    const slOut = try sl.toArray(alloc);
    defer alloc.free(slOut);
    expect(slOut.len).toBe(3);
    expect(slOut[0]).toBe(3);
    expect(slOut[2]).toBe(5);
});

test("iterare: takeWhile, dropWhile, reduce, find, some, every, includes", () => {
    const alloc = std.testing.allocator;
    const nums: [7]i64 = [1, 2, 3, 4, 5, 6, 7];

    let tw = iterate(i64, &nums).takeWhile(lessThanFive);
    const twArr = try tw.toArray(alloc);
    defer alloc.free(twArr);
    expect(twArr.len).toBe(4);
    expect(twArr[3]).toBe(4);

    let dw = iterate(i64, &nums).dropWhile(lessThanFive);
    expect(dw.reduce(i64, 0, addI64)).toBe(18);

    let fIt = iterate(i64, &nums).map(i64, timesTen);
    const found = fIt.find(gt20);
    expect(found.?).toBe(30);

    let sIt = iterate(i64, &nums);
    expect(sIt.some(isEven)).toBe(true);

    let eIt = iterate(i64, &nums);
    expect(eIt.every(positive)).toBe(true);

    let incIt = iterate(i64, &nums);
    expect(@TypeOf(incIt).includes(&incIt, 5)).toBe(true);
});

test("iterare: zip, enumerate, concat, flattenSlices, range, join", () => {
    const alloc = std.testing.allocator;
    const a: [3]i64 = [1, 2, 3];
    const b: [2][]const u8 = ["one", "two"];

    let z = zip(i64, []const u8, &a, &b);
    const p0 = z.next().?;
    expect(p0.first).toBe(1);
    expect(std.mem.eql(u8, p0.second, "one")).toBe(true);
    const p1 = z.next().?;
    expect(p1.first).toBe(2);
    expect(z.next() == null).toBe(true);

    let en = range(10, 13, 1).enumerate();
    const e0 = en.next().?;
    expect(e0.index).toBe(0);
    expect(e0.value).toBe(10);
    expect(en.count()).toBe(2);

    const part1: [2]i64 = [1, 2];
    const part2: [2]i64 = [3, 4];
    const nested: [2][]const i64 = [&part1, &part2];
    let fl = flattenSlices(i64, &nested);
    expect(try fl.reduceFirst(addI64)).toBe(10);

    let cc = iterate(i64, &part1).concat(&part2);
    expect(cc.last().?).toBe(4);

    let rep = repeat([]const u8, "cp", 3);
    const joined = try rep.join(alloc, "-");
    defer alloc.free(joined);
    expect(std.mem.eql(u8, joined, "cp-cp-cp")).toBe(true);
});
