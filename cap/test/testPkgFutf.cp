// cap/test/testPkgFutf.cp — Comprehensive unit tests for futf package
// Ported from upstream futf 0.1.5 src/test.rs

import { test, expect } from "cap:test";
import {
    MeaningKind,
    Meaning,
    Codepoint,
    CodePoint,
    ByteKind,
    ByteClass,
    allCont,
    decode,
    classify,
} from "futf";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("futf: classify all 256 byte values", () => {
    let n: u32 = 0;
    while (n < 0x80) {
        const c = ByteClass.classify(n as u8);
        expect(c != null).toBe(true);
        if (v := c) {
            expect(v.kind == ByteKind.Ascii).toBe(true);
        }
        n += 1;
    }
    while (n < 0xC0) {
        const c = ByteClass.classify(n as u8);
        expect(c != null).toBe(true);
        if (v := c) {
            expect(v.kind == ByteKind.Cont).toBe(true);
        }
        n += 1;
    }
    while (n < 0xE0) {
        const c = ByteClass.classify(n as u8);
        expect(c != null).toBe(true);
        if (v := c) {
            expect(v.kind == ByteKind.Start && v.start_len == 2).toBe(true);
        }
        n += 1;
    }
    while (n < 0xF0) {
        const c = ByteClass.classify(n as u8);
        expect(c != null).toBe(true);
        if (v := c) {
            expect(v.kind == ByteKind.Start && v.start_len == 3).toBe(true);
        }
        n += 1;
    }
    while (n < 0xF8) {
        const c = ByteClass.classify(n as u8);
        expect(c != null).toBe(true);
        if (v := c) {
            expect(v.kind == ByteKind.Start && v.start_len == 4).toBe(true);
        }
        n += 1;
    }
    while (n <= 0xFF) {
        expect(ByteClass.classify(n as u8) == null).toBe(true);
        n += 1;
    }
});

test("futf: allCont checks continuation byte slices", () => {
    expect(allCont("")).toBe(true);
    const c1: [1]u8 = [0x80];
    const c2: [1]u8 = [0xBF];
    const c3: [4]u8 = [0x80, 0xBF, 0x80, 0xBF];
    expect(allCont(c1[0..1])).toBe(true);
    expect(allCont(c2[0..1])).toBe(true);
    expect(allCont(c3[0..4])).toBe(true);

    expect(allCont("z")).toBe(false);
    const bad1: [2]u8 = [0xC0, 0xBF];
    const bad2: [1]u8 = [0xFF];
    const bad3: [5]u8 = [0x80, 0xBF, 'z', 0x80, 0xBF];
    expect(allCont(bad1[0..2])).toBe(false);
    expect(allCont(bad2[0..1])).toBe(false);
    expect(allCont(bad3[0..5])).toBe(false);
});

test("futf: decode valid multi-byte, surrogates, overlong, and out-of-range", () => {
    // U+0151 ('ő') = [0xC5, 0x91]
    const s2: [2]u8 = [0xC5, 0x91];
    if (m := decode(s2[0..2])) {
        expect(m.eq(Meaning.whole(0x0151))).toBe(true);
    } else {
        expect(false).toBe(true);
    }

    // U+A66E = [0xEA, 0x99, 0xAE]
    const s3: [3]u8 = [0xEA, 0x99, 0xAE];
    if (m := decode(s3[0..3])) {
        expect(m.eq(Meaning.whole(0xA66E))).toBe(true);
    } else {
        expect(false).toBe(true);
    }

    // U+1F4A9 = [0xF0, 0x9F, 0x92, 0xA9]
    const s4: [4]u8 = [0xF0, 0x9F, 0x92, 0xA9];
    if (m := decode(s4[0..4])) {
        expect(m.eq(Meaning.whole(0x1F4A9))).toBe(true);
    } else {
        expect(false).toBe(true);
    }

    // U+10FFFF = [0xF4, 0x8F, 0xBF, 0xBF]
    const smax: [4]u8 = [0xF4, 0x8F, 0xBF, 0xBF];
    if (m := decode(smax[0..4])) {
        expect(m.eq(Meaning.whole(0x10FFFF))).toBe(true);
    } else {
        expect(false).toBe(true);
    }

    // Lead and trail surrogates (CESU-8 / WTF-8)
    const lead0: [3]u8 = [0xED, 0xA0, 0x80];
    const lead_max: [3]u8 = [0xED, 0xAF, 0xBF];
    const trail0: [3]u8 = [0xED, 0xB0, 0x80];
    const trail_max: [3]u8 = [0xED, 0xBF, 0xBF];
    if (m := decode(lead0[0..3])) {
        expect(m.eq(Meaning.leadSurrogate(0x0000))).toBe(true);
        expect(m.surrogateCodeUnit() == 0xD800).toBe(true);
    } else {
        expect(false).toBe(true);
    }
    if (m := decode(lead_max[0..3])) {
        expect(m.eq(Meaning.leadSurrogate(0x03FF))).toBe(true);
        expect(m.surrogateCodeUnit() == 0xDBFF).toBe(true);
    } else {
        expect(false).toBe(true);
    }
    if (m := decode(trail0[0..3])) {
        expect(m.eq(Meaning.trailSurrogate(0x0000))).toBe(true);
        expect(m.surrogateCodeUnit() == 0xDC00).toBe(true);
    } else {
        expect(false).toBe(true);
    }
    if (m := decode(trail_max[0..3])) {
        expect(m.eq(Meaning.trailSurrogate(0x03FF))).toBe(true);
        expect(m.surrogateCodeUnit() == 0xDFFF).toBe(true);
    } else {
        expect(false).toBe(true);
    }

    // Out of range: U+1FFFFF and U+110000
    const oor1: [4]u8 = [0xF7, 0xBF, 0xBF, 0xBF];
    const oor2: [4]u8 = [0xF4, 0x90, 0x80, 0x80];
    expect(decode(oor1[0..4]) == null).toBe(true);
    expect(decode(oor2[0..4]) == null).toBe(true);

    // Overlong encodings
    const ov1: [2]u8 = [0xC0, 0x80];
    const ov2: [2]u8 = [0xC1, 0xBF];
    const ov3: [3]u8 = [0xE0, 0x80, 0x80];
    const ov4: [3]u8 = [0xE0, 0x9F, 0xBF];
    const ov5: [4]u8 = [0xF0, 0x80, 0x80, 0x80];
    const ov6: [4]u8 = [0xF0, 0x8F, 0xBF, 0xBF];
    expect(decode(ov1[0..2]) == null).toBe(true);
    expect(decode(ov2[0..2]) == null).toBe(true);
    expect(decode(ov3[0..3]) == null).toBe(true);
    expect(decode(ov4[0..3]) == null).toBe(true);
    expect(decode(ov5[0..4]) == null).toBe(true);
    expect(decode(ov6[0..4]) == null).toBe(true);

    // Minimum valid non-overlong for each length
    const min2: [2]u8 = [0xC2, 0x80];
    const min3: [3]u8 = [0xE0, 0xA0, 0x80];
    const min4: [4]u8 = [0xF0, 0x90, 0x80, 0x80];
    expect(decode(min2[0..2]).?.eq(Meaning.whole(0x80))).toBe(true);
    expect(decode(min3[0..3]).?.eq(Meaning.whole(0x800))).toBe(true);
    expect(decode(min4[0..4]).?.eq(Meaning.whole(0x10000))).toBe(true);
});

test("futf: classify whole, prefix, suffix, out-of-bounds, and malformed", () => {
    // Whole 4-byte emoji surrounded by ASCII: "A💩B"
    const buf: [6]u8 = ['A', 0xF0, 0x9F, 0x92, 0xA9, 'B'];
    let j: usize = 0;
    while (j < 4) {
        const cp = classify(buf[0..6], 1 + j);
        expect(cp != null).toBe(true);
        if (v := cp) {
            expect(v.rewind == j).toBe(true);
            expect(v.meaning.eq(Meaning.whole(0x1F4A9))).toBe(true);
            expect(bytesEq(v.bytes, buf[1..5])).toBe(true);
        }
        j += 1;
    }

    // Prefix at end of buffer: "A" + first 2 bytes of 4-byte emoji
    const pfx: [3]u8 = ['A', 0xF0, 0x9F];
    if (cp := classify(pfx[0..3], 1)) {
        expect(cp.rewind == 0).toBe(true);
        expect(cp.meaning.eq(Meaning.prefix(2))).toBe(true);
        expect(bytesEq(cp.bytes, pfx[1..3])).toBe(true);
    } else {
        expect(false).toBe(true);
    }
    if (cp := classify(pfx[0..3], 2)) {
        expect(cp.rewind == 1).toBe(true);
        expect(cp.meaning.eq(Meaning.prefix(2))).toBe(true);
        expect(bytesEq(cp.bytes, pfx[1..3])).toBe(true);
    } else {
        expect(false).toBe(true);
    }

    // Suffix at start of buffer: trailing 2 continuation bytes + "B"
    const sfx: [3]u8 = [0x92, 0xA9, 'B'];
    if (cp := classify(sfx[0..3], 0)) {
        expect(cp.rewind == 0).toBe(true);
        expect(cp.meaning.eq(Meaning.suffix())).toBe(true);
        expect(bytesEq(cp.bytes, sfx[0..1])).toBe(true);
    } else {
        expect(false).toBe(true);
    }
    if (cp := classify(sfx[0..3], 1)) {
        expect(cp.rewind == 1).toBe(true);
        expect(cp.meaning.eq(Meaning.suffix())).toBe(true);
        expect(bytesEq(cp.bytes, sfx[0..2])).toBe(true);
    } else {
        expect(false).toBe(true);
    }

    // Out of bounds
    expect(classify("", 0) == null).toBe(true);
    expect(classify("", 7) == null).toBe(true);
    expect(classify("aaaaaaa", 7) == null).toBe(true);

    // Malformed
    const m1: [1]u8 = [0xFF];
    const m2: [2]u8 = [0xC5, 0xC5];
    const m3: [2]u8 = ['x', 0x91];
    const m4: [4]u8 = [0x91, 0x91, 0x91, 0x91];
    const m5: [3]u8 = [0xEA, 0x91, 0xFF];
    const m6: [4]u8 = [0xF0, 0x90, 0x90, 0xF0];
    expect(classify(m1[0..1], 0) == null).toBe(true);
    expect(classify(m2[0..2], 0) == null).toBe(true);
    expect(classify(m3[0..2], 1) == null).toBe(true);
    expect(classify(m4[0..4], 3) == null).toBe(true);
    expect(classify(m5[0..3], 1) == null).toBe(true);
    expect(classify(m6[0..4], 0) == null).toBe(true);
    expect(classify(m6[0..4], 1) == null).toBe(true);
    expect(classify(m6[0..4], 2) == null).toBe(true);
});
