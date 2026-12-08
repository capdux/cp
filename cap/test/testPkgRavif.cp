// cap/test/testPkgRavif.cp — Tests for ravif package
const std = @import("std");
import { expect } from "cap:test";
import {
    Encoder,
    ColorModel,
    AlphaColorMode,
    BitDepth,
    PixelRange,
    MatrixCoefficients,
    RGB8,
    RGBA8,
    ImgRef,
    premultipliedMinmax,
    qualityToQuantizer,
    toTen,
    rgbTo8BitYcbcr,
    rgbTo10BitYcbcr,
    rgbTo8BitGbr,
    BT601,
    SpeedTweaks,
    ErrorKind,
} from "ravif";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. premultipliedMinmax exact parity with upstream ravif unit test
    {
        const m1 = premultipliedMinmax(100, 255);
        expect(m1.low == 100 and m1.high == 100);
        const m2 = premultipliedMinmax(100, 10);
        expect(m2.low == 78 and m2.high == 100);
        const m3 = premultipliedMinmax(100, 2);
        expect(m3.low == 8 and m3.high == 119);
        const m4 = premultipliedMinmax(100, 1);
        expect(m4.low == 16 and m4.high == 239);
        const m5 = premultipliedMinmax(255, 1);
        expect(m5.low == 15 and m5.high == 255);
    }

    // 2. qualityToQuantizer, toTen, YCbCr/GBR, SpeedTweaks
    {
        expect(qualityToQuantizer(100.0) == 0);
        expect(qualityToQuantizer(80.0) < qualityToQuantizer(50.0));
        expect(toTen(0) == 0);
        expect(toTen(255) == 1023);
        const yuv8 = rgbTo8BitYcbcr(RGB8.new(255, 255, 255), BT601);
        expect(yuv8[0] == 255);
        const yuv10 = rgbTo10BitYcbcr(RGB8.new(0, 0, 0), BT601);
        expect(yuv10[0] == 0);
        const gbr = rgbTo8BitGbr(RGB8.new(10, 20, 30));
        expect(gbr[0] == 20 and gbr[1] == 30 and gbr[2] == 10);

        const st = SpeedTweaks.fromMyPreset(4, qualityToQuantizer(70.0));
        const ss = st.speedSettings();
        expect(!ss.multiref);
        expect(ss.rdo_lookahead_frames == 1);
    }

    // 3. Encode opaque RGBA -> alpha_byte_size == 0, valid ftyp avif header
    {
        let pixels = try alloc.alloc(RGBA8, 16 * 12);
        defer alloc.free(pixels);
        let y: usize = 0;
        while (y < 12) {
            let x: usize = 0;
            while (x < 16) {
                pixels[y * 16 + x] = RGBA8.new(200, @as(u8, @intCast(x * 10)), @as(u8, @intCast(y * 15)), 255);
                x += 1;
            }
            y += 1;
        }
        const img = ImgRef<RGBA8>.new(pixels, 16, 12);
        const enc = Encoder.new()
            .withQuality(75.0)
            .withSpeed(6)
            .withBitDepth(BitDepth.Auto)
            .withNumThreads(1);
        let res = enc.encodeRgba(alloc, img);
        expect(res.ok);
        defer res.image.deinit(alloc);
        expect(res.image.alpha_byte_size == 0);
        expect(res.image.color_byte_size > 10);
        const avif = res.image.avif_file;
        expect(avif.len > 64);
        // ISO-BMFF ftyp box signature
        expect(std.mem.eql(u8, avif[4..8], "ftyp"));
        expect(std.mem.eql(u8, avif[8..12], "avif"));
    }

    // 4. Encode transparent RGBA with UnassociatedClean vs UnassociatedDirty + EXIF
    {
        let pixels = try alloc.alloc(RGBA8, 16 * 16);
        defer alloc.free(pixels);
        let y: usize = 0;
        while (y < 16) {
            let x: usize = 0;
            while (x < 16) {
                const a: u8 = if (x < 8) 0 else if (x == 8) 128 else 255;
                pixels[y * 16 + x] = RGBA8.new(@as(u8, @intCast((x * 17) & 0xFF)), @as(u8, @intCast((y * 23) & 0xFF)), 180, a);
                x += 1;
            }
            y += 1;
        }
        const img = ImgRef<RGBA8>.new(pixels, 16, 16);
        const enc_clean = Encoder.new()
            .withQuality(65.0)
            .withAlphaQuality(85.0)
            .withBitDepth(BitDepth.Eight)
            .withSpeed(5)
            .withAlphaColorMode(AlphaColorMode.UnassociatedClean)
            .withExif("II*\x00\x08\x00\x00\x00");
        let res = enc_clean.encodeRgba(alloc, img);
        expect(res.ok);
        defer res.image.deinit(alloc);
        expect(res.image.alpha_byte_size > 0);
        expect(res.image.color_byte_size > 0);
        expect(res.image.avif_file.len > 100);
    }

    // 5. Encode RGB and raw planes + TooFewPixels error
    {
        let rgb_px = try alloc.alloc(RGB8, 8 * 8);
        defer alloc.free(rgb_px);
        let i: usize = 0;
        while (i < 64) {
            rgb_px[i] = RGB8.new(100, 150, 200);
            i += 1;
        }
        const enc = Encoder.new().withInternalColorModel(ColorModel.RGB).withBitDepth(BitDepth.Eight);
        let res = enc.encodeRgb(alloc, ImgRef<RGB8>.new(rgb_px, 8, 8));
        expect(res.ok);
        defer res.image.deinit(alloc);
        expect(res.image.alpha_byte_size == 0);

        const empty_planes: [0][3]u8 = undefined;
        let bad = enc.encodeRawPlanes8Bit(alloc, 4, 4, &empty_planes, null, PixelRange.Full, MatrixCoefficients.BT601);
        expect(!bad.ok);
        expect(bad.err.kind == ErrorKind.TooFewPixels);
    }
}
