import {
    PNG,
    ImageSurface,
    ParseOptions,
    ColorSpace,
    PngJsError,
    PNG_SIGNATURE,
    decodeBuffer,
    APNG_DISPOSE_OP_NONE,
    APNG_BLEND_OP_SOURCE,
} from "../../packages/png-js/src/index.cp";
import { compressZlib, crc32 } from "cap:deflate";
const std = @import("std");

fn appendU32BE(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: u32): !void {
    try out.append(alloc, @intCast((v >> 24) & 0xFF));
    try out.append(alloc, @intCast((v >> 16) & 0xFF));
    try out.append(alloc, @intCast((v >> 8) & 0xFF));
    try out.append(alloc, @intCast(v & 0xFF));
}

fn appendChunk(alloc: std.mem.Allocator, out: *std.ArrayList(u8), tag: []const u8, payload: []const u8): !void {
    try appendU32BE(alloc, out, @intCast(payload.len));
    const crc_start = out.items.len;
    try out.appendSlice(alloc, tag);
    try out.appendSlice(alloc, payload);
    const c = crc32(out.items[crc_start..]);
    try appendU32BE(alloc, out, c);
}

fn buildTestRgbaPng(alloc: std.mem.Allocator, w: u32, h: u32, rgba: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, &PNG_SIGNATURE);

    let ihdr: [13]u8 = undefined;
    ihdr[0] = @intCast((w >> 24) & 0xFF);
    ihdr[1] = @intCast((w >> 16) & 0xFF);
    ihdr[2] = @intCast((w >> 8) & 0xFF);
    ihdr[3] = @intCast(w & 0xFF);
    ihdr[4] = @intCast((h >> 24) & 0xFF);
    ihdr[5] = @intCast((h >> 16) & 0xFF);
    ihdr[6] = @intCast((h >> 8) & 0xFF);
    ihdr[7] = @intCast(h & 0xFF);
    ihdr[8] = 8; // bit depth
    ihdr[9] = 6; // RGBA
    ihdr[10] = 0;
    ihdr[11] = 0;
    ihdr[12] = 0;
    try appendChunk(alloc, &out, "IHDR", &ihdr);
    try appendChunk(alloc, &out, "tEXt", "Author\x00CP-PNG-JS");

    // Build filtered scanlines (mix None, Sub, Up, Paeth filters across rows)
    const row_bytes = @as(usize, w) * 4;
    let raw = try alloc.alloc(u8, @as(usize, h) * (1 + row_bytes));
    defer alloc.free(raw);
    let y: usize = 0;
    while (y < @as(usize, h)) {
        const dst = y * (1 + row_bytes);
        const src = y * row_bytes;
        if (y == 0) {
            raw[dst] = 0; // None
            @memcpy(raw[dst + 1 .. dst + 1 + row_bytes], rgba[src .. src + row_bytes]);
        } else if (y == 1) {
            raw[dst] = 1; // Sub
            let x: usize = 0;
            while (x < row_bytes) {
                const left: u8 = if (x < 4) 0 else rgba[src + x - 4];
                raw[dst + 1 + x] = rgba[src + x] -% left;
                x += 1;
            }
        } else {
            raw[dst] = 2; // Up
            let x: usize = 0;
            while (x < row_bytes) {
                raw[dst + 1 + x] = rgba[src + x] -% rgba[(y - 1) * row_bytes + x];
                x += 1;
            }
        }
        y += 1;
    }

    const zdata = try compressZlib(alloc, raw);
    defer alloc.free(zdata);
    try appendChunk(alloc, &out, "IDAT", zdata);
    try appendChunk(alloc, &out, "IEND", "");
    return out.toOwnedSlice(alloc);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Build a 4x4 RGBA PNG with mixed scanline filters and tEXt chunk
    let rgba_src = try alloc.alloc(u8, 4 * 4 * 4);
    defer alloc.free(rgba_src);
    let y: usize = 0;
    while (y < 4) {
        let x: usize = 0;
        while (x < 4) {
            const idx = (y * 4 + x) * 4;
            rgba_src[idx] = @intCast(x * 60);
            rgba_src[idx + 1] = @intCast(y * 60);
            rgba_src[idx + 2] = 180;
            rgba_src[idx + 3] = 255;
            x += 1;
        }
        y += 1;
    }

    const encoded = try buildTestRgbaPng(alloc, 4, 4, rgba_src);
    defer alloc.free(encoded);

    // 2. Parse with CRC verification
    let png = try PNG.initWithOptions(alloc, encoded, ParseOptions{ .verify_crc = true });
    defer png.deinit();

    try std.testing.expectEqual(@as(u32, 4), png.width);
    try std.testing.expectEqual(@as(u32, 4), png.height);
    try std.testing.expectEqual(@as(u8, 8), png.bits);
    try std.testing.expectEqual(@as(u8, 6), png.color_type);
    try std.testing.expectEqual(@as(u8, 3), png.colors);
    try std.testing.expect(png.has_alpha_channel);
    try std.testing.expectEqual(@as(u16, 32), png.pixel_bitlength);
    try std.testing.expectEqual(ColorSpace.DeviceRGB, png.color_space);
    try std.testing.expectEqualStrings("CP-PNG-JS", png.getText("Author").?);

    // 3. Full RGBA decode round-trip across None/Sub/Up filters
    const decoded = try png.decode();
    defer alloc.free(decoded);
    try std.testing.expectEqualSlices(u8, rgba_src, decoded);

    // 4. Convenience decodeBuffer
    const decoded2 = try decodeBuffer(alloc, encoded);
    defer alloc.free(decoded2);
    try std.testing.expectEqualSlices(u8, rgba_src, decoded2);

    // 5. ImageSurface compositing test
    let surface = try ImageSurface.init(alloc, 4, 4);
    defer surface.deinit();
    surface.putImageData(decoded, 4, 4, 0, 0);
    try std.testing.expectEqualSlices(u8, rgba_src, surface.data);
    surface.clearRect(0, 0, 2, 2);
    try std.testing.expectEqual(@as(u8, 0), surface.data[0]);
    try std.testing.expectEqual(@as(u8, 180), surface.data[2 * 4 + 2]);

    // 6. Invalid signature rejected
    const bad = PNG.init(alloc, "not a png");
    try std.testing.expectError(PngJsError.InvalidSignature, bad);
    * = APNG_DISPOSE_OP_NONE;
    * = APNG_BLEND_OP_SOURCE;
}
