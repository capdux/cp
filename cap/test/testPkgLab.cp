// Tests for lab (crates.io/lab@0.11.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Lab,
    LCh,
    rgbsToLabs,
    rgbBytesToLabs,
    labsToRgbs,
    labsToRgbBytes,
    scalarRgbsToLabs,
    scalarLabsToRgbs,
} from "lab";

test("lab: single RGB <-> Lab and RGBA conversions", () => {
    const pink = Lab.fromRgb([253, 120, 138]);
    expect(pink.approxEql(Lab.init(66.639084, 52.251457, 14.860654), 1e-2)).toBe(true);

    const c = Lab.fromRgba([240, 33, 95, 255]);
    expect(c.approxEql(Lab.init(52.334686, 75.55157, 19.995684), 1e-2)).toBe(true);

    const back = c.toRgb();
    expect(back[0]).toBe(240);
    expect(back[1]).toBe(33);
    expect(back[2]).toBe(95);

    // Black and white endpoints
    const black = Lab.fromRgb([0, 0, 0]);
    expect(black.approxEql(Lab.init(0.0, 0.0, 0.0), 1e-3)).toBe(true);
    const white = Lab.fromRgb([255, 255, 255]);
    expect(white.approxEql(Lab.init(100.0, 0.0, 0.0), 1e-2)).toBe(true);
});

test("lab: squaredDistance and LCh <-> Lab <-> RGB roundtrip", () => {
    const pink = Lab.init(66.6348, 52.260696, 14.850557);
    const websafe_pink = Lab.init(64.2116, 62.519463, 2.8871894);
    expect(@abs(pink.squaredDistance(websafe_pink) - 254.23636) < 0.01).toBe(true);

    const lch = LCh.fromRgb([240, 33, 95]);
    expect(lch.approxEql(LCh.init(52.334686, 78.15284, 0.25873056), 1e-2)).toBe(true);
    const rgb_back = lch.toRgb();
    expect(rgb_back[0]).toBe(240);
    expect(rgb_back[1]).toBe(33);
    expect(rgb_back[2]).toBe(95);
});

test("lab: SIMD batch rgbsToLabs / labsToRgbs / flat byte slices match scalar", () => {
    const alloc = std.testing.allocator;
    const rgbs: [11][3]u8 = [
        [0xFF, 0x69, 0xB6],
        [0xE7, 0x00, 0x00],
        [0xFF, 0x8C, 0x00],
        [0xFF, 0xEF, 0x00],
        [0x00, 0x81, 0x1F],
        [0x00, 0xC1, 0xC1],
        [0x00, 0x44, 0xFF],
        [0x76, 0x00, 0x89],
        [255, 0, 0],
        [255, 0, 255],
        [0, 255, 255],
    ];

    const simd_labs = try rgbsToLabs(alloc, &rgbs);
    defer alloc.free(simd_labs);
    const scalar_labs = try scalarRgbsToLabs(alloc, &rgbs);
    defer alloc.free(scalar_labs);

    expect(simd_labs.len).toBe(11);
    for (i of 0..11) {
        expect(simd_labs[i].approxEql(scalar_labs[i], 0.02)).toBe(true);
    }

    const simd_rgbs = try labsToRgbs(alloc, simd_labs);
    defer alloc.free(simd_rgbs);
    const scalar_rgbs = try scalarLabsToRgbs(alloc, scalar_labs);
    defer alloc.free(scalar_rgbs);

    for (i of 0..11) {
        expect(simd_rgbs[i][0]).toBe(rgbs[i][0]);
        expect(simd_rgbs[i][1]).toBe(rgbs[i][1]);
        expect(simd_rgbs[i][2]).toBe(rgbs[i][2]);
        expect(scalar_rgbs[i][0]).toBe(rgbs[i][0]);
    }

    // Flat byte API
    const flat_in: [9]u8 = [255, 0, 0, 255, 0, 255, 0, 255, 255];
    const flat_labs = try rgbBytesToLabs(alloc, &flat_in);
    defer alloc.free(flat_labs);
    expect(flat_labs.len).toBe(3);

    const flat_out = try labsToRgbBytes(alloc, flat_labs);
    defer alloc.free(flat_out);
    expect(flat_out.len).toBe(9);
    for (i of 0..9) {
        expect(flat_out[i]).toBe(flat_in[i]);
    }
});
