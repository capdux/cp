// cap/test/testPkgUnicodeNormalizationAlignments.cp — Tests for unicode-normalization-alignments package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    IsNormalized,
    canonicalCombiningClass,
    isCombiningMark,
    compose,
    composeHangul,
    decomposeCanonical,
    decomposeCompatible,
    nfc,
    nfd,
    nfkc,
    nfkd,
    nfcAligned,
    nfdAligned,
    streamSafe,
    isNfc,
    isNfd,
    isNfkc,
    isNfkd,
    isNfcQuick,
    isNfdStreamSafeQuick,
    isNfcStreamSafeQuick,
} from "unicode-normalization-alignments";

test("unicode-normalization-alignments: compose, decompose, CCC, Hangul", () => {
    // 'A' + U+030A -> 'Å' (U+00C5)
    expect(compose('A', 0x030A).?).toBe(0x00C5);
    // Astral composition: U+11099 + U+110BA -> U+1109A
    expect(compose(0x11099, 0x110BA).?).toBe(0x1109A);
    // Hangul regression: LV syllable U+C8E0 + T_BASE U+11A7 must NOT compose
    expect(composeHangul(0xC8E0, 0x11A7) == null).toBe(true);
    // Hangul LV: U+1100 + U+1161 -> U+AC00 ('가')
    expect(compose(0x1100, 0x1161).?).toBe(0xAC00);
    // Hangul LVT: U+AC00 + U+11A8 -> U+AC01 ('각')
    expect(compose(0xAC00, 0x11A8).?).toBe(0xAC01);

    // CCC & combining mark
    expect(canonicalCombiningClass('A')).toBe(0);
    expect(canonicalCombiningClass(0x0301)).toBe(230);
    expect(isCombiningMark(0x0301)).toBe(true);
    expect(isCombiningMark('A')).toBe(false);

    // Compatibility decomposition of ligature 'ﬁ' (U+FB01) -> 'f', 'i'
    const fi = decomposeCompatible(0xFB01);
    expect(fi.slice().len).toBe(2);
    expect(fi.slice()[0]).toBe('f');
    expect(fi.slice()[1]).toBe('i');

    // Canonical decomposition of 'é' (U+00E9) -> 'e', U+0301
    const e_acute = decomposeCanonical(0x00E9);
    expect(e_acute.slice().len).toBe(2);
    expect(e_acute.slice()[0]).toBe('e');
    expect(e_acute.slice()[1]).toBe(0x0301);
});

test("unicode-normalization-alignments: NFC, NFD, NFKC, NFKD & alignments", () => {
    const alloc = std.testing.allocator;

    // Angstrom (U+212B) + Ohm (U+2126) -> Å (U+00C5) + Ω (U+03A9)
    const c1 = try nfc(alloc, "ÅΩ");
    defer alloc.free(c1);
    expect(std.mem.eql(u8, c1, "ÅΩ")).toBe(true);

    // NFD expands 'é' (U+00E9) to 'e' + U+0301 with alignment deltas (0, +1)
    const aligned_nfd = try nfdAligned(alloc, "é");
    defer alloc.free(aligned_nfd);
    expect(aligned_nfd.len).toBe(2);
    expect(aligned_nfd[0].ch).toBe('e');
    expect(aligned_nfd[0].delta).toBe(0);
    expect(aligned_nfd[1].ch).toBe(0x0301);
    expect(aligned_nfd[1].delta).toBe(1);

    // NFC merges 'e' + U+0301 -> 'é' with alignment delta -1
    const aligned_nfc = try nfcAligned(alloc, "e\u{0301}");
    defer alloc.free(aligned_nfc);
    expect(aligned_nfc.len).toBe(1);
    expect(aligned_nfc[0].ch).toBe(0x00E9);
    expect(aligned_nfc[0].delta).toBe(-1);

    // NFKC / NFKD on compatibility ligature 'ﬁ' (U+FB01)
    const kc = try nfkc(alloc, "ﬁle");
    defer alloc.free(kc);
    expect(std.mem.eql(u8, kc, "file")).toBe(true);

    const kd = try nfkd(alloc, "ﬁ");
    defer alloc.free(kd);
    expect(std.mem.eql(u8, kd, "fi")).toBe(true);

    // NFD round-trip back to NFC
    const d_str = try nfd(alloc, "ÅΩ");
    defer alloc.free(d_str);
    const c_back = try nfc(alloc, d_str);
    defer alloc.free(c_back);
    expect(std.mem.eql(u8, c_back, "ÅΩ")).toBe(true);
});

test("unicode-normalization-alignments: QuickCheck and Stream-Safe UAX15-D4", () => {
    const alloc = std.testing.allocator;

    expect(try isNfc(alloc, "ÅΩ")).toBe(true);
    expect(try isNfc(alloc, "e\u{0301}")).toBe(false);
    expect(try isNfd(alloc, "e\u{0301}")).toBe(true);
    expect(try isNfd(alloc, "é")).toBe(false);
    expect(try isNfkc(alloc, "ﬁ")).toBe(false);
    expect(try isNfkd(alloc, "file")).toBe(true);
    expect(isNfcQuick("hello")).toBe(IsNormalized.Yes);

    // 30 combining marks is stream-safe; 31 is not
    const okay = "Da\u{031b}\u{0316}\u{0317}\u{0318}\u{0319}\u{031c}\u{031d}\u{0300}\u{0301}\u{0302}\u{0303}\u{0304}\u{0305}\u{0306}\u{0307}\u{0308}\u{0309}\u{030a}\u{030b}\u{030c}\u{030d}\u{030e}\u{030f}\u{0310}\u{0311}\u{0312}\u{0313}\u{0314}\u{0315}\u{031a}ngerzone";
    expect(isNfdStreamSafeQuick(okay)).toBe(IsNormalized.Yes);

    const too_much = "Da\u{031b}\u{0316}\u{0317}\u{0318}\u{0319}\u{031c}\u{031d}\u{031e}\u{0300}\u{0301}\u{0302}\u{0303}\u{0304}\u{0305}\u{0306}\u{0307}\u{0308}\u{0309}\u{030a}\u{030b}\u{030c}\u{030d}\u{030e}\u{030f}\u{0310}\u{0311}\u{0312}\u{0313}\u{0314}\u{0315}\u{031a}ngerzone";
    expect(isNfdStreamSafeQuick(too_much)).toBe(IsNormalized.No);

    const ss_ok = try streamSafe(alloc, okay);
    defer alloc.free(ss_ok);
    expect(std.mem.eql(u8, ss_ok, okay)).toBe(true);

    const ss_fixed = try streamSafe(alloc, too_much);
    defer alloc.free(ss_fixed);
    expect(!std.mem.eql(u8, ss_fixed, too_much)).toBe(true);
    expect(isNfcStreamSafeQuick("ok")).toBe(IsNormalized.Yes);
});
