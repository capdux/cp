// Tests for enumset (crates.io/enumset@1.1.15)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    EnumSet,
    MixedEnumSet,
    ArrayRepr4,
    ArrayRepr2,
    ArrayRepr16,
    parseEnumSet,
    toJsonArray,
    fromJsonArray,
    toHex,
    fromHex,
    toBinaryStr,
    fromBinaryStr,
    hammingDistance,
    jaccardSimilarity,
    enumSet2,
    enumSet3,
    enumSetRange,
    SubsetIter64,
    variantRank,
} from "enumset";

enum Perm {
    Read,
    Write,
    Execute,
    Delete,
    Admin,
}

test("enumset: EnumSet<Perm> insert/remove/union/intersection/difference/complement/iter", () => {
    let a = enumSet2(Perm, .Read, .Write);
    let b = enumSet2(Perm, .Write, .Execute);

    expect(a.len()).toBe(2);
    expect(a.contains(.Read)).toBe(true);
    expect(a.contains(.Execute)).toBe(false);

    // Set algebra
    const u = a.unionWith(b);
    expect(u.len()).toBe(3);
    expect(u.contains(.Read) and u.contains(.Write) and u.contains(.Execute)).toBe(true);

    const inter = a.intersection(b);
    expect(inter.len()).toBe(1);
    expect(inter.contains(.Write)).toBe(true);

    const diff = a.difference(b);
    expect(diff.len()).toBe(1);
    expect(diff.contains(.Read)).toBe(true);

    const sym = a.symmetricDifference(b);
    expect(sym.len()).toBe(2);
    expect(sym.contains(.Read) and sym.contains(.Execute)).toBe(true);

    const comp = u.complement();
    expect(comp.len()).toBe(2);
    expect(comp.contains(.Delete) and comp.contains(.Admin)).toBe(true);
    expect(u.unionWith(comp).isAll()).toBe(true);
    expect(u.isDisjoint(comp)).toBe(true);

    // Forward and reverse double-ended iteration
    let it = u.iter();
    expect(it.next().? == Perm.Read).toBe(true);
    expect(it.nextBack().? == Perm.Execute).toBe(true);
    expect(it.next().? == Perm.Write).toBe(true);
    expect(it.next() == null).toBe(true);

    // Format & parse
    let buf: [64]u8 = undefined;
    const formatted = try u.format(&buf);
    expect(std.mem.eql(u8, formatted, "EnumSet(Read | Write | Execute)")).toBe(true);

    const parsed = parseEnumSet(Perm, "Read | Execute | Admin", '|').?;
    expect(parsed.len()).toBe(3);
    expect(parsed.contains(.Admin)).toBe(true);
    expect(variantRank(Perm, parsed, .Execute).?).toBe(1);
});

test("enumset: MixedEnumSet preserves unknown bits & ArrayRepr4 256-bit operations", () => {
    // Perm has 5 variants (bits 0..4), so bits 5, 6, 7 are unknown bits in u8 repr
    let mixed = MixedEnumSet(Perm).fromU64Truncated(0b1010_0101);
    expect(mixed.hasUnknownBits()).toBe(true);
    expect(mixed.unknownCount()).toBe(2); // bits 5 and 7
    expect(mixed.known().len()).toBe(2);  // Read (0) and Execute (2)
    expect(mixed.tryIntoEnumSet() == null).toBe(true);

    mixed.clearUnknownBits();
    expect(mixed.hasUnknownBits()).toBe(false);
    const known = mixed.tryIntoEnumSet().?;
    expect(known.eql(enumSet2(Perm, .Read, .Execute))).toBe(true);

    // 256-bit ArrayRepr4 test
    let big = ArrayRepr4.empty();
    big.addBit(3);
    big.addBit(130);
    big.addBit(255);
    expect(big.countOnes()).toBe(3);
    expect(big.firstBit().?).toBe(3);
    expect(big.lastBit().?).toBe(255);

    let bit_it = big.iter();
    expect(bit_it.next().?).toBe(3);
    expect(bit_it.nextBack().?).toBe(255);
    expect(bit_it.next().?).toBe(130);
    expect(bit_it.next() == null).toBe(true);

    // Combinatorics: SubsetIter64 & hamming/jaccard & range
    const rng = enumSetRange(Perm, .Write, .Delete);
    expect(rng.eql(enumSet3(Perm, .Write, .Execute, .Delete))).toBe(true);
    expect(hammingDistance(Perm, rng, enumSet2(Perm, .Read, .Write))).toBe(3);
    expect(jaccardSimilarity(Perm, rng, rng) == 1.0).toBe(true);

    let sub_it = SubsetIter64.init(0b101); // 4 subsets: 0, 1, 4, 5
    let sub_count: usize = 0;
    while (m := sub_it.next()) {
        * = m;
        sub_count += 1;
    }
    expect(sub_count).toBe(4);
});

test("enumset: serde JSON/hex/binary codecs & ArrayRepr2/16", () => {
    const s = enumSet3(Perm, .Read, .Execute, .Admin);
    let buf: [128]u8 = undefined;

    const json = try toJsonArray(Perm, s, &buf);
    expect(std.mem.eql(u8, json, "[\"Read\",\"Execute\",\"Admin\"]")).toBe(true);
    const s_from_json = try fromJsonArray(Perm, json);
    expect(s_from_json.eql(s)).toBe(true);

    const hex = try toHex(Perm, s, &buf);
    expect(std.mem.eql(u8, hex, "0x15")).toBe(true);
    const s_from_hex = try fromHex(Perm, hex, true);
    expect(s_from_hex.eql(s)).toBe(true);

    const bin = try toBinaryStr(Perm, s, &buf);
    expect(std.mem.eql(u8, bin, "0b10101")).toBe(true);
    const s_from_bin = try fromBinaryStr(Perm, bin, true);
    expect(s_from_bin.eql(s)).toBe(true);

    let r16 = ArrayRepr16.empty();
    r16.addBit(1000);
    r16.addBit(7);
    expect(r16.countOnes()).toBe(2);
    expect(r16.hasBit(1000)).toBe(true);
    let r2 = ArrayRepr2.fromU128(0x1234_5678_9ABC_DEF0);
    expect(r2.toU128()).toBe(0x1234_5678_9ABC_DEF0);
});
