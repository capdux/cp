// Tests for unicode-bidi-mirroring (crates.io/unicode-bidi-mirroring@0.4.0)
import { test, expect } from "cap:test";
import {
    UNICODE_VERSION,
    getMirrored,
    isMirroring,
    get_mirrored,
    is_mirroring,
} from "unicode-bidi-mirroring";

test("unicode-bidi-mirroring: version and basic mirrored pairs", () => {
    try expect.eq(UNICODE_VERSION.major, @as(u8, 16));
    try expect.eq(UNICODE_VERSION.minor, @as(u8, 0));
    try expect.eq(UNICODE_VERSION.patch, @as(u8, 0));

    try expect.eq(getMirrored('A'), @as(u21?, null));
    try expect.eq(getMirrored('('), @as(u21?, ')'));
    try expect.eq(getMirrored(')'), @as(u21?, '('));
    try expect.eq(getMirrored('<'), @as(u21?, '>'));
    try expect.eq(getMirrored('>'), @as(u21?, '<'));
    try expect.eq(getMirrored('['), @as(u21?, ']'));
    try expect.eq(getMirrored('{'), @as(u21?, '}'));

    try expect.eq(get_mirrored(0x2039), @as(u21?, 0x203A));
    try expect.eq(get_mirrored(0x203A), @as(u21?, 0x2039));
    try expect.eq(getMirrored(0xFF62), @as(u21?, 0xFF63));
    try expect.eq(getMirrored(0xFF63), @as(u21?, 0xFF62));
});

test("unicode-bidi-mirroring: isMirroring on paired, unpaired OTHER, and non-mirroring", () => {
    try expect.eq(isMirroring('A'), false);
    try expect.eq(isMirroring('('), true);
    try expect.eq(isMirroring(')'), true);
    try expect.eq(is_mirroring(0x29C4), true);
    try expect.eq(is_mirroring(0x29C5), true);
    // Unpaired Bidi_Mirrored characters (in OTHER)
    try expect.eq(isMirroring(0x2140), true);
    try expect.eq(getMirrored(0x2140), @as(u21?, null));
    try expect.eq(isMirroring(0x22FF), true);
    try expect.eq(getMirrored(0x22FF), @as(u21?, null));
    try expect.eq(isMirroring(0x1D7C3), true);
    try expect.eq(getMirrored(0x1D7C3), @as(u21?, null));
    try expect.eq(isMirroring(0x1F600), false);
});
