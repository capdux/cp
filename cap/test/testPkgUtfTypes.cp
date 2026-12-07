// Tests for utf-types (crates.io/utf_types@1.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Utf16CodeUnitError,
    Bmp,
    Surrogate,
    HighSurrogate,
    LowSurrogate,
    SurrogatePair,
    BmpOrSurrogate,
    Utf16CodeUnitSequence,
    Utf16Decoder,
    Utf8ByteError,
    Ascii,
    NonAscii,
    UnconstrainedContinuation,
    LeadForMultiByte,
    LeadForTwoByte,
    LeadForThreeByte,
    LeadForFourByte,
    PreparedTwoBytes,
    PreparedThreeBytes,
    TwoByteSequence,
    ThreeByteSequence,
    FourByteSequence,
    Utf8ByteSequence,
    Utf8Decoder,
    validateUtf8,
} from "utf-types";

test("utf-types: UTF-16 Bmp, Surrogate, High/Low, SurrogatePair, BmpOrSurrogate", () => {
    // BMP boundaries
    const bmp0 = try Bmp.tryNew(0x0041);
    expect(bmp0.toU16() == 0x0041);
    expect(bmp0.toChar() == 'A');
    expect(Bmp.is(0xD7FF));
    expect(!Bmp.is(0xD800));
    expect(!Bmp.is(0xDFFF));
    expect(Bmp.is(0xE000));

    let bmp_err = false;
    * = Bmp.tryNew(0xD800) catch |e| {
        if (e == Utf16CodeUnitError.InvalidCodeUnit) bmp_err = true;
    };
    expect(bmp_err);

    // Surrogate classification
    expect(Surrogate.is(0xD800));
    expect(Surrogate.is(0xDFFF));
    expect(!Surrogate.is(0xD7FF));
    expect(HighSurrogate.is(0xD83D));
    expect(!HighSurrogate.is(0xDC00));
    expect(LowSurrogate.is(0xDE00));
    expect(!LowSurrogate.is(0xDBFF));

    // U+1F600 GRINNING FACE = 0xD83D 0xDE00
    const s_hi = try Surrogate.tryNew(0xD83D);
    const hi = try HighSurrogate.tryNewWithSurrogate(s_hi);
    const s_lo = try Surrogate.tryNew(0xDE00);
    const lo = try LowSurrogate.tryNewWithSurrogate(s_lo);
    const pair = SurrogatePair.new(hi, lo);
    expect(pair.toChar() == 0x1F600);
    const cus = pair.toCodeUnits();
    expect(cus[0] == 0xD83D and cus[1] == 0xDE00);

    // BmpOrSurrogate
    const b_or_s1 = BmpOrSurrogate.new(0x4E2D);
    expect(b_or_s1.isBmp());
    const b_or_s2 = BmpOrSurrogate.new(0xD83D);
    expect(b_or_s2.isSurrogate());

    // Utf16CodeUnitSequence roundtrip & Utf16Decoder
    const enc = try Utf16CodeUnitSequence.fromScalar(0x1F600);
    expect(enc.codeUnitLen() == 2);
    expect(enc.toChar() == 0x1F600);

    const units: [3]u16 = [0x0041, 0xD83D, 0xDE00];
    let decoder = Utf16Decoder.init(&units);
    const d0 = (try decoder.next()).?;
    expect(d0.toChar() == 'A');
    const d1 = (try decoder.next()).?;
    expect(d1.toChar() == 0x1F600);
    expect((try decoder.next()) == null);
});

test("utf-types: UTF-8 byte enums and payload bit extractors", () => {
    const a = try Ascii.tryNew('Z');
    expect(a.toU8() == 'Z');
    expect(a.toChar() == 'Z');
    expect(!Ascii.is(0x80));

    expect(NonAscii.is(0x80) and NonAscii.is(0xFF) and !NonAscii.is(0x7F));
    const cont = try UnconstrainedContinuation.tryNew(0xBF);
    expect(cont.lowSix() == 0x3F);
    expect(cont.toNonAscii().toU8() == 0xBF);

    expect(!LeadForMultiByte.is(0xC0));
    expect(!LeadForMultiByte.is(0xC1));
    expect(LeadForMultiByte.is(0xC2));
    expect(LeadForMultiByte.is(0xF4));
    expect(!LeadForMultiByte.is(0xF5));

    const l2 = try LeadForTwoByte.tryNew(0xC3);
    expect(l2.lowFive() == 0x03);
    const l3 = try LeadForThreeByte.tryNew(0xE4);
    expect(l3.lowFour() == 0x04);
    const l4 = try LeadForFourByte.tryNew(0xF0);
    expect(l4.lowThree() == 0x00);
});

test("utf-types: PreparedTwoBytes, PreparedThreeBytes, 2/3/4-byte sequences, overlong/surrogate rejection", () => {
    // 2-byte: 'é' = U+00E9 = C3 A9
    const p2 = PreparedTwoBytes.new(0xC3, 0xA9);
    expect(p2.sequencePrefix());
    expect(TwoByteSequence.isWithPrepared(p2));
    const seq2 = try TwoByteSequence.tryNewWithPrepared(p2);
    expect(seq2.toChar() == 0x00E9);

    // Overlong 2-byte C0 80 rejected
    expect(!PreparedTwoBytes.new(0xC0, 0x80).sequencePrefix());
    expect(!TwoByteSequence.is(0xC1, 0xBF));

    // 3-byte: '中' = U+4E2D = E4 B8 AD
    const p3 = PreparedThreeBytes.new(0xE4, 0xB8, 0xAD);
    expect(ThreeByteSequence.isWithPrepared(p3));
    const seq3 = try ThreeByteSequence.tryNewWithPrepared(p3);
    expect(seq3.toChar() == 0x4E2D);

    // Overlong 3-byte E0 9F BF rejected; valid E0 A0 80 = U+0800 accepted
    expect(!ThreeByteSequence.is(0xE0, 0x9F, 0xBF));
    expect((try ThreeByteSequence.tryNew(0xE0, 0xA0, 0x80)).toChar() == 0x0800);

    // UTF-8 surrogate ED A0 80 (U+D800) rejected; ED 9F BF (U+D7FF) accepted
    expect(!ThreeByteSequence.is(0xED, 0xA0, 0x80));
    expect((try ThreeByteSequence.tryNew(0xED, 0x9F, 0xBF)).toChar() == 0xD7FF);

    // 4-byte: U+1F600 = F0 9F 98 80
    const p4 = PreparedThreeBytes.new(0xF0, 0x9F, 0x98);
    expect(p4.prefixOfFourByte());
    expect(FourByteSequence.isWithPrepared(p4, 0x80));
    const seq4 = try FourByteSequence.tryNewWithPrepared(p4, 0x80);
    expect(seq4.toChar() == 0x1F600);

    // Overlong 4-byte F0 8F BF BF and > U+10FFFF (F4 90 80 80) rejected
    expect(!FourByteSequence.is(0xF0, 0x8F, 0xBF, 0xBF));
    expect(!FourByteSequence.is(0xF4, 0x90, 0x80, 0x80));
    expect((try FourByteSequence.tryNew(0xF4, 0x8F, 0xBF, 0xBF)).toChar() == 0x10FFFF);

    // Full UTF-8 string validation & decoding
    const sample = "Aé中😀";
    expect(validateUtf8(sample));
    expect(!validateUtf8("\xED\xA0\x80"));
    expect(!validateUtf8("\xF4\x90\x80\x80"));

    let udec = Utf8Decoder.init(sample);
    expect((try udec.next()).?.toChar() == 'A');
    expect((try udec.next()).?.toChar() == 0x00E9);
    expect((try udec.next()).?.toChar() == 0x4E2D);
    expect((try udec.next()).?.toChar() == 0x1F600);
    expect((try udec.next()) == null);

    // Roundtrip encode -> decode
    let tmp: [4]u8 = undefined;
    const enc4 = try Utf8ByteSequence.fromScalar(0x1F600);
    const written = enc4.writeBytes(&tmp);
    expect(written.len == 4 and std.mem.eql(u8, written, "😀"));
});
