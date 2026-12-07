// Tests for ecolor (crates.io/ecolor@0.38.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Color32,
    Rgba,
    Hsva,
    HsvaGamma,
    HexColor,
    hexColor,
    color32FromHex,
    color32ToHex,
    linearF32FromGammaU8,
    gammaU8FromLinearF32,
    tintColorTowards,
    contrastRatio,
} from "ecolor";

test("ecolor: sRGB <-> linear gamma transfer roundtrip for all 256 byte values", () => {
    for (i of 0..256) {
        const b: u8 = @intCast(i);
        const l = linearF32FromGammaU8(b);
        expect(l >= 0.0 && l <= 1.0).toBe(true);
        expect(gammaU8FromLinearF32(l) == b).toBe(true);
    }
});

test("ecolor: Color32 premultiplied alpha, blending, lerp, and constants", () => {
    const semi = Color32.fromRgbaUnmultiplied(255, 0, 0, 128);
    expect(semi.a() == 128).toBe(true);
    expect(semi.r() == 128).toBe(true);
    expect(semi.g() == 0).toBe(true);

    const unmul = semi.toSrgbaUnmultiplied();
    expect(unmul[0] == 255).toBe(true);
    expect(unmul[3] == 128).toBe(true);

    const blended = Color32.BLACK.blend(Color32.fromWhiteAlpha(128));
    expect(blended.r() == 128).toBe(true);
    expect(blended.a() == 255).toBe(true);

    const mid = Color32.BLACK.lerpToGamma(Color32.WHITE, 0.5);
    expect(mid.r() == 128).toBe(true);

    const tinted = tintColorTowards(Color32.WHITE, Color32.BLACK);
    expect(tinted.r() == 127).toBe(true);

    const cr = contrastRatio(Color32.WHITE, Color32.BLACK);
    expect(cr > 20.9 && cr < 21.1).toBe(true);
});

test("ecolor: Rgba, Hsva, HsvaGamma, and HexColor parsing/formatting", () => {
    const alloc = std.testing.allocator;

    const red_lin = Color32.RED.toRgba();
    expect(red_lin.approxEql(Rgba.RED, 0.001)).toBe(true);
    expect(Color32.fromRgba(red_lin).eql(Color32.RED)).toBe(true);

    const hsva = Hsva.fromColor32(Color32.GREEN);
    expect(hsva.toColor32().eql(Color32.GREEN)).toBe(true);

    const hsvag = HsvaGamma.fromColor32(Color32.BLUE);
    expect(hsvag.toColor32().eql(Color32.BLUE)).toBe(true);

    expect((try hexColor("#ff0000")).eql(Color32.RED)).toBe(true);
    expect((try color32FromHex("#00ff00ff")).eql(Color32.GREEN)).toBe(true);
    expect((try color32FromHex("#00f")).eql(Color32.BLUE)).toBe(true);
    expect((try color32FromHex("#0000")).eql(Color32.TRANSPARENT)).toBe(true);

    const hex_str = try color32ToHex(alloc, Color32.RED);
    defer alloc.free(hex_str);
    expect(std.mem.eql(u8, hex_str, "#ff0000ff")).toBe(true);

    const hc3 = try HexColor.fromStr("#abc");
    const s3 = try hc3.toString(alloc);
    defer alloc.free(s3);
    expect(std.mem.eql(u8, s3, "#abc")).toBe(true);
});
