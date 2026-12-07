// cap/test/testPkgNonempty.cp — Comprehensive tests for nonempty package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Ordering,
    NonZeroUsize,
    BinarySearchResult,
    SerializeError,
    NonEmpty,
    NonZeroNonEmpty,
    flattenNonEmpty,
    nonempty1,
    nonempty2,
    nonempty3,
    nonempty4,
    nonempty5,
    nonemptyFrom,
} from "nonempty";

fn squareI32(x: i32): i32 {
    return x * x;
}

fn tryDoublePositive(x: i32): i32! {
    if (x < 0) {
        return error.Negative;
    }
    return x * 2;
}

fn expandPair(alloc: std.mem.Allocator, x: i32): NonEmpty<i32> {
    return nonempty2(i32, alloc, x + 5, x + 6);
}

fn negKey(p: *const i32): i32 {
    return -p.*;
}

test("nonempty: construction, first/last, push/pop, insert, truncate, indexing", () => {
    const alloc = std.testing.allocator;

    let ne = nonempty3(i32, alloc, 1, 2, 3);
    defer ne.deinit();

    expect(!ne.isEmpty()).toBe(true);
    expect(ne.len() == 3).toBe(true);
    expect(ne.lenNonzero().get() == 3).toBe(true);
    expect(ne.first().* == 1).toBe(true);
    expect(ne.last().* == 3).toBe(true);
    expect(ne.at(0).* == 1).toBe(true);
    expect(ne.at(1).* == 2).toBe(true);
    expect(ne.at(2).* == 3).toBe(true);
    expect(ne.contains(2)).toBe(true);
    expect(!ne.contains(99)).toBe(true);

    ne.firstMut().* = 10;
    expect(ne.first().* == 10).toBe(true);

    ne.push(4);
    expect(ne.len() == 4).toBe(true);
    expect(ne.last().* == 4).toBe(true);

    const popped = ne.pop();
    expect(popped != null && popped.? == 4).toBe(true);
    expect(ne.len() == 3).toBe(true);

    ne.insert(0, 42);
    expect(ne.first().* == 42).toBe(true);
    expect(ne.at(1).* == 10).toBe(true);

    ne.truncate(2);
    expect(ne.len() == 2).toBe(true);
    expect(ne.last().* == 10).toBe(true);
});

test("nonempty: fromSlice, fromVec, tryFromVec, splitFirst, split, iter, iterMut", () => {
    const alloc = std.testing.allocator;

    const empty_slice: [0]i32 = [];
    expect(NonEmpty<i32>.fromSlice(alloc, &empty_slice) == null).toBe(true);

    const nums: [5]i32 = [1, 2, 3, 4, 5];
    let ne = NonEmpty<i32>.fromSlice(alloc, &nums).?;
    defer ne.deinit();

    const sf = ne.splitFirst();
    expect(sf.head.* == 1 && sf.tail.len == 4).toBe(true);

    const sp = ne.split();
    expect(sp.first.* == 1 && sp.middle.len == 3 && sp.last != null && sp.last.?.* == 5).toBe(true);

    // Double-ended iterator
    let it = ne.iter();
    expect(it.len() == 5).toBe(true);
    expect(it.next().?.* == 1).toBe(true);
    expect(it.nextBack().?.* == 5).toBe(true);
    expect(it.len() == 3).toBe(true);

    // Mutable iterator
    let itm = ne.iterMut();
    while (ptr := itm.next()) {
        ptr.* *= 10;
    }
    expect(ne.first().* == 10 && ne.last().* == 50).toBe(true);

    // tryFromVec on empty returns error.Empty
    let empty_vec: std.ArrayList(i32) = .empty;
    defer empty_vec.deinit(alloc);
    const err_res = NonEmpty<i32>.tryFromVec(alloc, &empty_vec) catch null;
    expect(err_res == null).toBe(true);
    expect(std.mem.eql(
        u8,
        SerializeError.Empty.display(),
        "the vector provided was empty, NonEmpty needs at least one element",
    )).toBe(true);
});

test("nonempty: map, tryMap, flatMap, flattenNonEmpty", () => {
    const alloc = std.testing.allocator;

    let ne = nonempty5(i32, alloc, 1, 2, 3, 4, 5);
    defer ne.deinit();

    let squares = ne.map(i32, squareI32);
    defer squares.deinit();
    expect(squares.head == 1 && squares.at(4).* == 25).toBe(true);

    let doubled = ne.tryMap(i32, tryDoublePositive) catch unreachable;
    defer doubled.deinit();
    expect(doubled.head == 2 && doubled.at(4).* == 10).toBe(true);

    let flat = ne.flatMap(i32, expandPair);
    defer flat.deinit();
    expect(flat.len() == 10).toBe(true);
    expect(flat.head == 6 && flat.last().* == 11).toBe(true);

    // Nested flatten
    let inner1 = nonempty2(i32, alloc, 1, 2);
    let inner2 = nonempty2(i32, alloc, 3, 4);
    let outer = NonEmpty<NonEmpty<i32> >.singleton(alloc, inner1);
    outer.push(inner2);
    let flattened = flattenNonEmpty(i32, alloc, &outer);
    defer flattened.deinit();
    expect(flattened.len() == 4).toBe(true);
    expect(flattened.head == 1 && flattened.last().* == 4).toBe(true);
});

test("nonempty: binarySearch, min/max, sort, and NonZeroNonEmpty", () => {
    const alloc = std.testing.allocator;

    const fib_tail: [12]i32 = [1, 1, 1, 1, 2, 3, 5, 8, 13, 21, 34, 55];
    let sorted = nonemptyFrom(i32, alloc, 0, &fib_tail);
    defer sorted.deinit();

    expect(sorted.binarySearch(0).eql(BinarySearchResult.ok(0))).toBe(true);
    expect(sorted.binarySearch(13).eql(BinarySearchResult.ok(9))).toBe(true);
    expect(sorted.binarySearch(4).eql(BinarySearchResult.err(7))).toBe(true);
    expect(sorted.binarySearch(100).eql(BinarySearchResult.err(13))).toBe(true);

    expect(sorted.maximum().* == 55).toBe(true);
    expect(sorted.minimum().* == 0).toBe(true);
    expect(sorted.maximumByKey(i32, negKey).* == 0).toBe(true);
    expect(sorted.minimumByKey(i32, negKey).* == 55).toBe(true);

    let unsorted = nonempty5(i32, alloc, 4, -5, 1, -3, 2);
    defer unsorted.deinit();
    unsorted.sort();
    expect(unsorted.head == -5).toBe(true);
    expect(unsorted.at(1).* == -3).toBe(true);
    expect(unsorted.at(2).* == 1).toBe(true);
    expect(unsorted.at(3).* == 2).toBe(true);
    expect(unsorted.at(4).* == 4).toBe(true);

    // NonZeroNonEmpty wrapper
    let nz = NonZeroNonEmpty<i32>.fromNonEmpty(nonempty4(i32, alloc, 0, 1, 2, 3));
    defer nz.deinit();
    expect(nz.len().get() == 4).toBe(true);
    expect(nz.capacity().get() >= 4).toBe(true);
    nz.truncate(NonZeroUsize.new(2).?);
    expect(nz.len().get() == 2).toBe(true);
});
