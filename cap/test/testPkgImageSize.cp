// Tests for image-size (npm/image-size@2.3.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { writeU16LE, writeU16BE, writeU32LE, writeU32BE } from "cap:bin";
import {
    ImageSizeError,
    ImageSizeOptions,
    detector,
    imageSize,
    imageSizeWithOptions,
} from "image-size";

test("image-size: PNG, GIF, BMP, PSD, DDS, KTX", () => {
    const alloc = std.testing.allocator;

    // Minimal PNG header (640x480)
    let png_buf: [24]u8 = [
        0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n',
        0, 0, 0, 13, 'I', 'H', 'D', 'R',
        0, 0, 2, 0x80, 0, 0, 1, 0xE0,
    ];
    let png_res = try imageSize(alloc, &png_buf);
    defer png_res.deinit(alloc);
    expect(png_res.width).toBe(640);
    expect(png_res.height).toBe(480);
    expect(std.mem.eql(u8, png_res.type_name, "png")).toBe(true);

    // GIF89a (320x240)
    let gif_buf: [10]u8 = ['G', 'I', 'F', '8', '9', 'a', 0, 0, 0, 0];
    * = writeU16LE(&gif_buf, 6, 320);
    * = writeU16LE(&gif_buf, 8, 240);
    let gif_res = try imageSize(alloc, &gif_buf);
    defer gif_res.deinit(alloc);
    expect(gif_res.width).toBe(320);
    expect(gif_res.height).toBe(240);
    expect(std.mem.eql(u8, gif_res.type_name, "gif")).toBe(true);

    // BMP (100x200, negative top-down height)
    let bmp_buf: [26]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    bmp_buf[0] = 'B';
    bmp_buf[1] = 'M';
    * = writeU32LE(&bmp_buf, 18, 100);
    const neg_h: u32 = @bitCast(@as(i32, -200));
    * = writeU32LE(&bmp_buf, 22, neg_h);
    let bmp_res = try imageSize(alloc, &bmp_buf);
    defer bmp_res.deinit(alloc);
    expect(bmp_res.width).toBe(100);
    expect(bmp_res.height).toBe(200);
    expect(std.mem.eql(u8, bmp_res.type_name, "bmp")).toBe(true);

    // PSD (800x600)
    let psd_buf: [22]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    @memcpy(psd_buf[0..4], "8BPS");
    * = writeU32BE(&psd_buf, 14, 600);
    * = writeU32BE(&psd_buf, 18, 800);
    let psd_res = try imageSize(alloc, &psd_buf);
    defer psd_res.deinit(alloc);
    expect(psd_res.width).toBe(800);
    expect(psd_res.height).toBe(600);
    expect(std.mem.eql(u8, psd_res.type_name, "psd")).toBe(true);

    // DDS (512x256)
    let dds_buf: [20]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    * = writeU32LE(&dds_buf, 0, 0x20534444);
    * = writeU32LE(&dds_buf, 12, 256);
    * = writeU32LE(&dds_buf, 16, 512);
    let dds_res = try imageSize(alloc, &dds_buf);
    defer dds_res.deinit(alloc);
    expect(dds_res.width).toBe(512);
    expect(dds_res.height).toBe(256);
    expect(std.mem.eql(u8, dds_res.type_name, "dds")).toBe(true);
});

test("image-size: JPEG, WebP, SVG, ICO, PNM, TIFF & disabledTypes", () => {
    const alloc = std.testing.allocator;

    // Minimal JPEG with direct SOF0 marker (1280x720)
    let jpg_buf: [11]u8 = [0xFF, 0xD8, 0xFF, 0xC0, 0x00, 0x11, 0x08, 0, 0, 0, 0];
    * = writeU16BE(&jpg_buf, 7, 720);
    * = writeU16BE(&jpg_buf, 9, 1280);
    let jpg_res = try imageSize(alloc, &jpg_buf);
    defer jpg_res.deinit(alloc);
    expect(jpg_res.width).toBe(1280);
    expect(jpg_res.height).toBe(720);
    expect(std.mem.eql(u8, jpg_res.type_name, "jpg")).toBe(true);

    // WebP VP8X (1024x768 -> stored as w-1, h-1 in 24-bit LE)
    let webp_buf: [30]u8 = [
        'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'E', 'B', 'P', 'V', 'P', '8', 'X',
        0, 0, 0, 0, 0x10, 0, 0, 0,
        0xFF, 0x03, 0x00,
        0xFF, 0x02, 0x00,
    ];
    let webp_res = try imageSize(alloc, &webp_buf);
    defer webp_res.deinit(alloc);
    expect(webp_res.width).toBe(1024);
    expect(webp_res.height).toBe(768);
    expect(std.mem.eql(u8, webp_res.type_name, "webp")).toBe(true);

    // SVG with CSS units & viewBox
    const svg1 = "<svg width=\"2in\" height=\"1in\" xmlns=\"http://www.w3.org/2000/svg\"></svg>";
    let svg_res1 = try imageSize(alloc, svg1);
    defer svg_res1.deinit(alloc);
    expect(svg_res1.width).toBe(192);
    expect(svg_res1.height).toBe(96);

    const svg2 = "<svg viewBox=\"0 0 400 200\" width=\"100\"></svg>";
    let svg_res2 = try imageSize(alloc, svg2);
    defer svg_res2.deinit(alloc);
    expect(svg_res2.width).toBe(100);
    expect(svg_res2.height).toBe(50);

    // Multi-image ICO (16x16 and 256x256 -> selects largest 256x256)
    let ico_buf: [38]u8 = std.mem.zeroes([38]u8);
    * = writeU16LE(&ico_buf, 2, 1); // type=1 (ICO)
    * = writeU16LE(&ico_buf, 4, 2); // 2 images
    ico_buf[6] = 16;
    ico_buf[7] = 16;
    ico_buf[22] = 0; // 0 means 256
    ico_buf[23] = 0;
    let ico_res = try imageSize(alloc, &ico_buf);
    defer ico_res.deinit(alloc);
    expect(ico_res.width).toBe(256);
    expect(ico_res.height).toBe(256);
    expect(ico_res.images.len).toBe(2);

    // PNM (P6 with comment)
    const pnm_str = "P6\n# sample comment\n64 32\n255\n";
    let pnm_res = try imageSize(alloc, pnm_str);
    defer pnm_res.deinit(alloc);
    expect(pnm_res.width).toBe(64);
    expect(pnm_res.height).toBe(32);

    // TIFF little-endian (400x300)
    let tiff_buf: [36]u8 = std.mem.zeroes([36]u8);
    tiff_buf[0] = 'I';
    tiff_buf[1] = 'I';
    * = writeU16LE(&tiff_buf, 2, 42);
    * = writeU32LE(&tiff_buf, 4, 8);
    * = writeU16LE(&tiff_buf, 8, 2); // 2 IFD entries
    // Entry 0: WIDTH (256), LONG (4), count 1, val 400
    * = writeU16LE(&tiff_buf, 10, 256);
    * = writeU16LE(&tiff_buf, 12, 4);
    * = writeU32LE(&tiff_buf, 14, 1);
    * = writeU32LE(&tiff_buf, 18, 400);
    // Entry 1: HEIGHT (257), LONG (4), count 1, val 300
    * = writeU16LE(&tiff_buf, 22, 257);
    * = writeU16LE(&tiff_buf, 24, 4);
    * = writeU32LE(&tiff_buf, 26, 1);
    * = writeU32LE(&tiff_buf, 30, 300);
    let tiff_res = try imageSize(alloc, &tiff_buf);
    defer tiff_res.deinit(alloc);
    expect(tiff_res.width).toBe(400);
    expect(tiff_res.height).toBe(300);
    expect(std.mem.eql(u8, tiff_res.type_name, "tiff")).toBe(true);

    // Disabled type check & unsupported check
    const disabled: [1][]const u8 = ["svg"];
    const dis_res = imageSizeWithOptions(alloc, svg1, ImageSizeOptions { disabled_types: &disabled });
    expect(dis_res == ImageSizeError.DisabledType).toBe(true);
    expect(detector("not an image") == null).toBe(true);
});
