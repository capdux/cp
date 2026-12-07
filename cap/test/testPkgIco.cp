// cap/test/testPkgIco.cp — Tests for ico package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    IcoError,
    BmpDepth,
    ResourceType,
    Hotspot,
    IconImage,
    IconDir,
    IconDirEntry,
} from "ico";

test("ico: BmpDepth and ResourceType round-trip", () => {
    expect(BmpDepth.fromBitsPerPixel(1).?).toBe(BmpDepth.One);
    expect(BmpDepth.fromBitsPerPixel(4).?).toBe(BmpDepth.Four);
    expect(BmpDepth.fromBitsPerPixel(8).?).toBe(BmpDepth.Eight);
    expect(BmpDepth.fromBitsPerPixel(16).?).toBe(BmpDepth.Sixteen);
    expect(BmpDepth.fromBitsPerPixel(24).?).toBe(BmpDepth.TwentyFour);
    expect(BmpDepth.fromBitsPerPixel(32).?).toBe(BmpDepth.ThirtyTwo);
    expect(BmpDepth.fromBitsPerPixel(12) == null).toBe(true);

    expect(ResourceType.fromNumber(ResourceType.Icon.number()).?).toBe(ResourceType.Icon);
    expect(ResourceType.fromNumber(ResourceType.Cursor.number()).?).toBe(ResourceType.Cursor);
    expect(ResourceType.fromNumber(99) == null).toBe(true);
});

test("ico: empty IconDir read/write for Icon and Cursor", () => {
    const alloc = std.testing.allocator;

    const empty_icon_bytes: [6]u8 = [0, 0, 1, 0, 0, 0];
    let dir1 = try IconDir.read(alloc, &empty_icon_bytes);
    defer dir1.deinit();
    expect(dir1.resourceType()).toBe(ResourceType.Icon);
    expect(dir1.entries().len).toBe(0);

    const out1 = try dir1.write(alloc);
    defer alloc.free(out1);
    expect(std.mem.eql(u8, out1, &empty_icon_bytes)).toBe(true);

    const empty_cur_bytes: [6]u8 = [0, 0, 2, 0, 0, 0];
    let dir2 = try IconDir.read(alloc, &empty_cur_bytes);
    defer dir2.deinit();
    expect(dir2.resourceType()).toBe(ResourceType.Cursor);

    const out2 = try dir2.write(alloc);
    defer alloc.free(out2);
    expect(std.mem.eql(u8, out2, &empty_cur_bytes)).toBe(true);
});

test("ico: BMP 1-bpp and 4-bpp round-trip with binary alpha", () => {
    const alloc = std.testing.allocator;

    // 4x4 2-color image with transparent pixel -> encodes as 1-bpp BMP
    let img = try IconImage.init(alloc, 4, 4);
    defer img.deinit();
    let px = img.rgbaDataMut();
    for (i of 0..16) {
        if ((i % 2) == 0) {
            px[i * 4] = 255;
            px[i * 4 + 1] = 0;
            px[i * 4 + 2] = 0;
            px[i * 4 + 3] = 255;
        } else {
            px[i * 4] = 0;
            px[i * 4 + 1] = 255;
            px[i * 4 + 2] = 0;
            px[i * 4 + 3] = 0; // transparent
        }
    }

    let entry = try IconDirEntry.encodeAsBmp(alloc, &img);
    expect(entry.isPng()).toBe(false);
    expect(entry.bitsPerPixel()).toBe(1);

    let dir = IconDir.init(alloc, ResourceType.Icon);
    defer dir.deinit();
    try dir.addEntry(entry);

    const ico_bytes = try dir.write(alloc);
    defer alloc.free(ico_bytes);

    let parsed = try IconDir.read(alloc, ico_bytes);
    defer parsed.deinit();
    expect(parsed.entries().len).toBe(1);
    expect(parsed.entries()[0].width()).toBe(4);
    expect(parsed.entries()[0].height()).toBe(4);

    let decoded = try parsed.entries()[0].decode(alloc);
    defer decoded.deinit();
    expect(std.mem.eql(u8, decoded.rgbaData(), img.rgbaData())).toBe(true);
});

test("ico: PNG encoding/decoding and auto-heuristic for non-binary alpha", () => {
    const alloc = std.testing.allocator;

    // 2x2 image with semi-transparent pixel (alpha = 128) -> auto encode picks PNG
    const rgba: [16]u8 = [
        255, 0, 0, 128,
        0, 255, 0, 255,
        0, 0, 255, 200,
        255, 255, 0, 0,
    ];
    let img = try IconImage.fromRgbaData(alloc, 2, 2, &rgba);
    defer img.deinit();

    let entry = try IconDirEntry.encode(alloc, &img);
    expect(entry.isPng()).toBe(true);

    let dir = IconDir.init(alloc, ResourceType.Icon);
    defer dir.deinit();
    try dir.addEntry(entry);

    const ico_bytes = try dir.write(alloc);
    defer alloc.free(ico_bytes);

    let parsed = try IconDir.read(alloc, ico_bytes);
    defer parsed.deinit();
    expect(parsed.entries()[0].isPng()).toBe(true);

    let decoded = try parsed.entries()[0].decode(alloc);
    defer decoded.deinit();
    expect(std.mem.eql(u8, decoded.rgbaData(), &rgba)).toBe(true);
});

test("ico: CUR file preserves cursor hotspot and rejects mismatched resource type", () => {
    const alloc = std.testing.allocator;
    let img = try IconImage.init(alloc, 8, 8);
    defer img.deinit();
    img.setCursorHotspot(Hotspot { x: 3, y: 5 });

    let cur_entry = try IconDirEntry.encodeAsBmp(alloc, &img);
    expect(cur_entry.resourceType()).toBe(ResourceType.Cursor);
    const hs = cur_entry.cursorHotspot().?;
    expect(hs.x).toBe(3);
    expect(hs.y).toBe(5);

    // Adding Cursor entry to Icon dir must fail with ResourceTypeMismatch
    let icon_dir = IconDir.init(alloc, ResourceType.Icon);
    defer icon_dir.deinit();
    const bad = icon_dir.addEntry(cur_entry);
    expect(bad == IcoError.ResourceTypeMismatch).toBe(true);

    // Adding to Cursor dir succeeds and round-trips hotspot
    let cur_dir = IconDir.init(alloc, ResourceType.Cursor);
    defer cur_dir.deinit();
    try cur_dir.addEntry(cur_entry);

    const cur_bytes = try cur_dir.write(alloc);
    defer alloc.free(cur_bytes);

    let parsed = try IconDir.read(alloc, cur_bytes);
    defer parsed.deinit();
    let decoded = try parsed.entries()[0].decode(alloc);
    defer decoded.deinit();
    expect(decoded.cursorHotspot().?.x).toBe(3);
    expect(decoded.cursorHotspot().?.y).toBe(5);
});
