// cap/test/testPkgFlagset.cp — Comprehensive tests for flagset package
import { test, expect } from "cap:test";
import {
    InvalidBits,
    FlagDef,
    FlagSchema,
    FlagSet,
    FlagSetIter,
    BitIter,
    FlagSet8,
    FlagSet16,
    FlagSet32,
    FlagSet64,
    popcountU64,
    lowestBitU64,
} from "flagset";

test("flagset: union, intersection, difference, symmetricDifference, toggle, complement", () => {
    const foo = FlagSet.newUnchecked(0b001);
    const bar = FlagSet.newUnchecked(0b010);
    const baz = FlagSet.newUnchecked(0b100);

    const set0 = foo.unionWith(bar);
    const set1 = baz.unionWith(bar);

    expect(set0.bits() == 0b011).toBe(true);
    expect(set0.intersection(set1).equals(bar)).toBe(true);
    expect(set0.difference(set1).equals(foo)).toBe(true);
    expect(set0.symmetricDifference(set1).equals(foo.unionWith(baz))).toBe(true);
    expect(set0.toggle(foo).equals(bar)).toBe(true);

    // Complement
    const defs: [3]FlagDef = [
        FlagDef.init("Foo", 0b001),
        FlagDef.init("Bar", 0b010),
        FlagDef.init("Baz", 0b100),
    ];
    const schema = FlagSchema.init(defs[0..3]);
    const comp = foo.complement();
    expect(comp.contains(foo)).toBe(false);
    expect(comp.contains(bar)).toBe(true);
    expect(comp.contains(baz)).toBe(true);

    const masked_comp = foo.complementIn(schema);
    expect(masked_comp.equals(bar.unionWith(baz))).toBe(true);

    // isFull / isEmpty / isDisjoint / contains
    expect(FlagSet.empty().isEmpty()).toBe(true);
    expect(FlagSet.full(schema).isFull(schema)).toBe(true);
    expect(set0.isDisjoint(baz)).toBe(true);
    expect(set0.isDisjoint(bar)).toBe(false);
    expect(set0.contains(foo)).toBe(true);
    expect(set0.contains(baz)).toBe(false);
});

test("flagset: overlapping/implied flags validation (tryNew, newTruncated) and iteration", () => {
    const defs: [4]FlagDef = [
        FlagDef.init("Foo", 0b0001),
        FlagDef.init("Bar", 0b0010),
        FlagDef.init("Baz", 0b0100),
        FlagDef.init("Qux", 0b1010), // Implies Bar
    ];
    const schema = FlagSchema.init(defs[0..4]);

    // Valid: Foo | Baz = 0b0101
    const ok_res = FlagSet.tryNew(0b00101, schema);
    expect(ok_res.ok).toBe(true);
    expect(ok_res.value.bits() == 0b00101).toBe(true);

    // Invalid: bit 3 set without implied Bar (bit 1) -> 0b01101
    const inv_res = FlagSet.tryNew(0b01101, schema);
    expect(inv_res.ok).toBe(false);

    // Unknown: bit 4 is undefined -> 0b10101
    const unk_res = FlagSet.tryNew(0b10101, schema);
    expect(unk_res.ok).toBe(false);

    // newTruncated drops invalid and unknown bits -> 0b00101
    const trunc = FlagSet.newTruncated(0b11101, schema);
    expect(trunc.bits() == 0b00101).toBe(true);

    // Iteration via FlagSetIter and drain
    let s = FlagSet.newUnchecked(0b0011); // Foo | Bar
    let drained = s.drain(schema);
    expect(s.isEmpty()).toBe(true);
    let collected = drained.collect();
    defer collected.deinit();
    expect(collected.len() == 2).toBe(true);
    expect(collected.asSlice()[0].bits == 0b0001).toBe(true);
    expect(collected.asSlice()[1].bits == 0b0010).toBe(true);

    // BitIter
    let biter = FlagSet.newUnchecked(0b10101).iterBits();
    let bits_v = biter.collect();
    defer bits_v.deinit();
    expect(bits_v.len() == 3).toBe(true);
    expect(bits_v.asSlice()[0] == 1).toBe(true);
    expect(bits_v.asSlice()[1] == 4).toBe(true);
    expect(bits_v.asSlice()[2] == 16).toBe(true);

    // formatDebug
    let dbg = FlagSet.newUnchecked(0b0101).formatDebug(schema);
    defer dbg.deinit();
    expect(dbg.len() > 0).toBe(true);
});

test("flagset: fixed-width FlagSet8, FlagSet16, FlagSet32, FlagSet64", () => {
    let f8 = FlagSet8.newUnchecked(0b001);
    f8.unionAssign(FlagSet8.newUnchecked(0b100));
    expect(f8.bits() == 0b101).toBe(true);
    expect(f8.countBits() == 2).toBe(true);
    expect(FlagSet8.tryNew(0b1000, 0b0111).ok).toBe(false);

    let f16 = FlagSet16.full(0x00FF);
    expect(f16.isFull(0x00FF)).toBe(true);
    expect(f16.countBits() == 8).toBe(true);

    let f32 = FlagSet32.newUnchecked(0x0001_0001);
    f32.diffAssign(FlagSet32.newUnchecked(0x0000_0001));
    expect(f32.bits() == 0x0001_0000).toBe(true);

    let f64 = FlagSet64.newUnchecked(0xFF);
    expect(f64.intersection(FlagSet64.newUnchecked(0x0F)).bits() == 0x0F).toBe(true);
});
