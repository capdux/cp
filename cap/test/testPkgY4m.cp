// Tests for y4m (crates.io/y4m@0.8.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Colorspace,
    Ratio,
    Limits,
    Frame,
    Decoder,
    EncoderBuilder,
    VendorExtensionString,
    Error,
    decode,
    encode,
} from "y4m";

test("y4m: encode and decode roundtrip with C420, aspect ratio, vendor ext, frame params", () => {
    const alloc = std.testing.allocator;

    let builder = encode(alloc, 4, 2, Ratio.new(30, 1));
    * = builder.withColorspace(Colorspace.C420);
    * = builder.withPixelAspect(Ratio.new(4, 3));
    const ext = try VendorExtensionString.new(alloc, "COLORRANGE=FULL");
    * = try builder.appendVendorExtension(ext);

    let enc = try builder.writeHeader();
    defer enc.deinit();

    const y1: [8]u8 = [10, 20, 30, 40, 50, 60, 70, 80];
    const u1: [2]u8 = [128, 129];
    const v1: [2]u8 = [130, 131];
    const planes1: [3][]const u8 = [&y1, &u1, &v1];
    const f1 = Frame.new(planes1, "XFRAME=1");
    try enc.writeFrame(&f1);

    const y2: [8]u8 = [1, 2, 3, 4, 5, 6, 7, 8];
    const u2: [2]u8 = [64, 65];
    const v2: [2]u8 = [66, 67];
    const planes2: [3][]const u8 = [&y2, &u2, &v2];
    const f2 = Frame.new(planes2, null);
    try enc.writeFrame(&f2);

    let decoder = try decode(alloc, enc.bytes());
    defer decoder.deinit();

    expect(decoder.getWidth() == 4).toBe(true);
    expect(decoder.getHeight() == 2).toBe(true);
    expect(decoder.getFramerate().eql(Ratio.new(30, 1))).toBe(true);
    expect(decoder.getPixelAspect().eql(Ratio.new(4, 3))).toBe(true);
    expect(decoder.getColorspace() == Colorspace.C420).toBe(true);
    expect(decoder.getBitDepth() == 8).toBe(true);
    expect(decoder.getBytesPerSample() == 1).toBe(true);
    expect(std.mem.indexOf(u8, decoder.getRawParams(), "XCOLORRANGE=FULL") != null).toBe(true);

    let rf1 = try decoder.readFrame();
    defer rf1.deinit();
    expect(std.mem.eql(u8, rf1.getYPlane(), &y1)).toBe(true);
    expect(std.mem.eql(u8, rf1.getUPlane(), &u1)).toBe(true);
    expect(std.mem.eql(u8, rf1.getVPlane(), &v1)).toBe(true);
    expect(std.mem.eql(u8, rf1.getRawParams().?, "XFRAME=1")).toBe(true);

    let rf2 = try decoder.readFrame();
    defer rf2.deinit();
    expect(std.mem.eql(u8, rf2.getYPlane(), &y2)).toBe(true);
    expect(rf2.getRawParams() == null).toBe(true);

    // Third read returns EOF
    let hit_eof = false;
    if (f3 := decoder.readFrame() catch null) {
        let mut_f3 = f3;
        mut_f3.deinit();
    } else {
        hit_eof = true;
    }
    expect(hit_eof).toBe(true);
});

test("y4m: 10-bit C444p10 with Frame.fromU16 and limits check", () => {
    const alloc = std.testing.allocator;

    let builder = encode(alloc, 2, 2, Ratio.new(24000, 1001));
    * = builder.withColorspace(Colorspace.C444p10);
    let enc = try builder.writeHeader();
    defer enc.deinit();

    const y16: [4]u16 = [100, 200, 300, 400];
    const u16p: [4]u16 = [512, 512, 512, 512];
    const v16p: [4]u16 = [512, 512, 512, 512];
    const p16: [3][]const u16 = [&y16, &u16p, &v16p];
    const frame = Frame.fromU16(p16, null);
    try enc.writeFrame(&frame);

    // Strict limit too small -> OutOfMemory
    let too_small = false;
    if (d := Decoder.newWithLimits(alloc, enc.bytes(), Limits { bytes: 8 }) catch null) {
        let mut_d = d;
        mut_d.deinit();
    } else {
        too_small = true;
    }
    expect(too_small).toBe(true);

    // Normal decode
    let decoder = try decode(alloc, enc.bytes());
    defer decoder.deinit();
    expect(decoder.getBitDepth() == 10).toBe(true);
    expect(decoder.getBytesPerSample() == 2).toBe(true);
    let rf = try decoder.readFrame();
    defer rf.deinit();
    expect(rf.getYPlane().len == 8).toBe(true);
    expect(rf.getUPlane().len == 8).toBe(true);
    expect(rf.getVPlane().len == 8).toBe(true);
});

test("y4m: VendorExtensionString rejects spaces", () => {
    const alloc = std.testing.allocator;
    let rejected = false;
    if (v := VendorExtensionString.new(alloc, "BAD SPACE") catch null) {
        let mut_v = v;
        mut_v.deinit();
    } else {
        rejected = true;
    }
    expect(rejected).toBe(true);
});
