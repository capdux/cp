// Tests for enum-iterator (crates.io/enum-iterator@2.3.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Ordering,
    Poll,
    Infallible,
    cardinality,
    first,
    last,
    next,
    previous,
    nextCycle,
    previousCycle,
    all,
    reverseAll,
    range,
    cycle,
    nth,
    indexOf,
    collectAll,
    collectReverseAll,
    verifyLaws,
} from "enum-iterator";

enum Day {
    Monday,
    Tuesday,
    Wednesday,
    Thursday,
    Friday,
    Saturday,
    Sunday,
}

enum SparseCode: i32 {
    Alpha = 10,
    Beta = 42,
    Gamma = 100,
}

enum Side {
    Left,
    Right,
}

enum LimbKind {
    Arm,
    Leg,
}

struct Limb {
    kind: LimbKind,
    side: Side,
}

union(enum) Action {
    Move: Side,
    Jump: void,
    Shout: bool,
}

test("enum-iterator: C-like enum Day forward, reverse, cycle, nth, indexOf", () => {
    const alloc = std.testing.allocator;
    expect(cardinality(Day)).toBe(7);
    expect(first(Day).? == .Monday).toBe(true);
    expect(last(Day).? == .Sunday).toBe(true);
    expect(next(Day, .Tuesday).? == .Wednesday).toBe(true);
    expect(next(Day, .Sunday) == null).toBe(true);
    expect(previous(Day, .Wednesday).? == .Tuesday).toBe(true);
    expect(previous(Day, .Monday) == null).toBe(true);
    expect(nextCycle(Day, .Sunday) == .Monday).toBe(true);
    expect(previousCycle(Day, .Monday) == .Sunday).toBe(true);

    const fwd = try collectAll(Day, alloc);
    defer alloc.free(fwd);
    expect(fwd.len).toBe(7);
    expect(fwd[0] == .Monday).toBe(true);
    expect(fwd[6] == .Sunday).toBe(true);

    const rev = try collectReverseAll(Day, alloc);
    defer alloc.free(rev);
    expect(rev.len).toBe(7);
    expect(rev[0] == .Sunday).toBe(true);
    expect(rev[6] == .Monday).toBe(true);

    expect(nth(Day, 3).? == .Thursday).toBe(true);
    expect(nth(Day, 7) == null).toBe(true);
    expect(indexOf(Day, .Friday).?).toBe(4);

    // Non-contiguous discriminant enum
    expect(cardinality(SparseCode)).toBe(3);
    expect(next(SparseCode, .Alpha).? == .Beta).toBe(true);
    expect(next(SparseCode, .Beta).? == .Gamma).toBe(true);
    expect(verifyLaws(Day).passed).toBe(true);
    expect(verifyLaws(SparseCode).passed).toBe(true);
});

test("enum-iterator: structs, tagged unions, arrays, optionals, primitives", () => {
    const alloc = std.testing.allocator;

    // Struct lexicographic order: Limb { kind, side }
    expect(cardinality(Limb)).toBe(4);
    const limbs = try collectAll(Limb, alloc);
    defer alloc.free(limbs);
    expect(limbs.len).toBe(4);
    expect(limbs[0].kind == .Arm && limbs[0].side == .Left).toBe(true);
    expect(limbs[1].kind == .Arm && limbs[1].side == .Right).toBe(true);
    expect(limbs[2].kind == .Leg && limbs[2].side == .Left).toBe(true);
    expect(limbs[3].kind == .Leg && limbs[3].side == .Right).toBe(true);
    expect(verifyLaws(Limb).passed).toBe(true);

    // Tagged union: Move(2) + Jump(1) + Shout(2) = 5
    expect(cardinality(Action)).toBe(5);
    expect(verifyLaws(Action).passed).toBe(true);

    // Optionals: bool? => null, false, true (cardinality 3)
    expect(cardinality(bool?)).toBe(3);
    const opts = try collectAll(bool?, alloc);
    defer alloc.free(opts);
    expect(opts.len).toBe(3);
    expect(opts[0] == null).toBe(true);
    expect(opts[1].? == false).toBe(true);
    expect(opts[2].? == true).toBe(true);
    expect(verifyLaws(bool?).passed).toBe(true);

    // Fixed arrays: [2]bool => [F,F], [F,T], [T,F], [T,T]
    expect(cardinality([2]bool)).toBe(4);
    const arrs = try collectAll([2]bool, alloc);
    defer alloc.free(arrs);
    expect(arrs.len).toBe(4);
    expect(!arrs[0][0] && !arrs[0][1]).toBe(true);
    expect(!arrs[1][0] && arrs[1][1]).toBe(true);
    expect(arrs[2][0] && !arrs[2][1]).toBe(true);
    expect(arrs[3][0] && arrs[3][1]).toBe(true);
    expect(verifyLaws([2]bool).passed).toBe(true);

    // Primitives, Ordering, Poll, Infallible
    expect(cardinality(bool)).toBe(2);
    expect(cardinality(u8)).toBe(256);
    expect(cardinality(i8)).toBe(256);
    expect(cardinality(void)).toBe(1);
    expect(cardinality(Infallible)).toBe(0);
    expect(first(Infallible) == null).toBe(true);
    expect(cardinality(Ordering)).toBe(3);
    expect(cardinality(Poll(bool))).toBe(3);
    expect(verifyLaws(Ordering).passed).toBe(true);
    expect(verifyLaws(Poll(bool)).passed).toBe(true);
    expect(verifyLaws(Infallible).passed).toBe(true);
});

test("enum-iterator: range and cycle iterators", () => {
    let r = range(Day, .Wednesday, .Friday);
    expect(r.next().? == .Wednesday).toBe(true);
    expect(r.next().? == .Thursday).toBe(true);
    expect(r.next().? == .Friday).toBe(true);
    expect(r.next() == null).toBe(true);

    let c = cycle(Side);
    expect(c.next().? == .Left).toBe(true);
    expect(c.next().? == .Right).toBe(true);
    expect(c.next().? == .Left).toBe(true);
    expect(c.previous().? == .Right).toBe(true);
});
