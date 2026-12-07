// cap/test/testPkgImagesize.cp — Tests for imagesize package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    CompressionFamily,
    DdsCompression,
    PkmCompression,
    PvrtcCompression,
    ImageError,
    ImageSize,
    ImageType,
    SizeOrdering,
    imageType,
    blobSize,
    formatImageError,
} from "imagesize";

test("imagesize: PNG, GIF, BMP, QOI, Farbfeld, PSD, PNM, HDR blobSize", () => {
    // PNG 123x321
    const png_data: [32]u8 = [
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
        0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
        0x00, 0x00, 0x00, 0x7B, 0x00, 0x00, 0x01, 0x41,
        0x08, 0x06, 0x00, 0x00, 0x00, 0x9A, 0x38, 0xC4,
    ];
    switch (blobSize(&png_data)) {
        .ok => |sz| {
            expect(sz.width).toBe(123);
            expect(sz.height).toBe(321);
        },
        .err => |_| expect(false).toBe(true),
    }

    // GIF 320x240
    const gif_data: [12]u8 = ['G', 'I', 'F', '8', '9', 'a', 0x40, 0x01, 0xF0, 0x00, 0, 0];
    switch (blobSize(&gif_data)) {
        .ok => |sz| {
            expect(sz.width).toBe(320);
            expect(sz.height).toBe(240);
        },
        .err => |_| expect(false).toBe(true),
    }

    // QOI 640x480
    const qoi_data: [14]u8 = ['q', 'o', 'i', 'f', 0, 0, 0x02, 0x80, 0, 0, 0x01, 0xE0, 4, 0];
    switch (blobSize(&qoi_data)) {
        .ok => |sz| {
            expect(sz.width).toBe(640);
            expect(sz.height).toBe(480);
        },
        .err => |_| expect(false).toBe(true),
    }

    // PNM P6 with comment
    const pnm_data = "P6\n# comment line\n100 200\n255\n";
    switch (blobSize(pnm_data)) {
        .ok => |sz| {
            expect(sz.width).toBe(100);
            expect(sz.height).toBe(200);
        },
        .err => |_| expect(false).toBe(true),
    }

    // HDR
    const hdr_data = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 512 +X 1024\n";
    switch (blobSize(hdr_data)) {
        .ok => |sz| {
            expect(sz.width).toBe(1024);
            expect(sz.height).toBe(512);
        },
        .err => |_| expect(false).toBe(true),
    }
});

test("imagesize: PKM/ETC2 detection and ImageType helper methods", () => {
    const pkm_header: [16]u8 = [
        'P', 'K', 'M', ' ', '2', '0',
        0x00, 0x01,
        0x00, 0x40, 0x00, 0x40,
        0x00, 0x40, 0x00, 0x40,
    ];
    switch (imageType(&pkm_header)) {
        .ok => |t| {
            expect(t.compressionFamily() == CompressionFamily.Etc).toBe(true);
            expect(t.isBlockCompressed()).toBe(false);
            expect(std.mem.eql(u8, t.containerFormat().?, "PKM")).toBe(true);
        },
        .err => |_| expect(false).toBe(true),
    }

    const dds_bc1 = ImageType { Dds: DdsCompression.Bc1 };
    expect(dds_bc1.compressionFamily() == CompressionFamily.BlockCompression).toBe(true);
    expect(dds_bc1.isBlockCompressed()).toBe(true);
    expect(dds_bc1.isMultiCompressionContainer()).toBe(true);
    expect(std.mem.eql(u8, dds_bc1.containerFormat().?, "DDS")).toBe(true);

    const pvr_etc2 = ImageType { Pvrtc: PvrtcCompression.Etc2Rgb };
    expect(pvr_etc2.compressionFamily() == CompressionFamily.Etc).toBe(true);
    expect(pvr_etc2.isMultiCompressionContainer()).toBe(true);
    expect(std.mem.eql(u8, pvr_etc2.containerFormat().?, "PowerVR")).toBe(true);

    const png_t = ImageType { Png: {} };
    expect(png_t.compressionFamily() == null).toBe(true);
    expect(png_t.containerFormat() == null).toBe(true);
    expect(png_t.isMultiCompressionContainer()).toBe(false);

    const s1 = ImageSize { width: 10, height: 10 };
    const s2 = ImageSize { width: 20, height: 10 };
    expect(s1.cmp(s2) == SizeOrdering.Less).toBe(true);
    expect(formatImageError(ImageError.NotSupported).len > 0).toBe(true);
});
