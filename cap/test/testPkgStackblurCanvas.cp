// Tests for stackblur-canvas (npm/stackblur-canvas@3.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { ImageData, ImageSource, Canvas, imageDataRGB, imageDataRGBA, canvasRGB, canvasRGBA, image } from "stackblur-canvas";

test("stackblur-canvas: imageDataRGB preserves solid color and blurs impulse while keeping alpha", () => {
    const alloc = std.testing.allocator;
    let solid = try ImageData.init(alloc, 5, 5);
    defer solid.deinit(alloc);
    for (i of 0..25) {
        solid.data[i * 4] = 100;
        solid.data[i * 4 + 1] = 150;
        solid.data[i * 4 + 2] = 200;
        solid.data[i * 4 + 3] = 123;
    }
    * = imageDataRGB(&solid, 0, 0, 5, 5, 2.0);
    expect(solid.data[0]).toBe(100);
    expect(solid.data[1]).toBe(150);
    expect(solid.data[2]).toBe(200);
    expect(solid.data[3]).toBe(123);

    let impulse = try ImageData.init(alloc, 5, 5);
    defer impulse.deinit(alloc);
    for (i of 0..25) impulse.data[i * 4 + 3] = 255;
    const center = (2 * 5 + 2) * 4;
    impulse.data[center] = 255;
    impulse.data[center + 1] = 255;
    impulse.data[center + 2] = 255;
    impulse.data[center + 3] = 77;

    * = imageDataRGB(&impulse, 0, 0, 5, 5, 1.0);
    expect(impulse.data[center] < 255 and impulse.data[center] > 0).toBe(true);
    expect(impulse.data[(2 * 5 + 1) * 4] > 0).toBe(true);
    expect(impulse.data[(2 * 5 + 3) * 4] == impulse.data[(2 * 5 + 1) * 4]).toBe(true);
    expect(impulse.data[center + 3]).toBe(77);
});

test("stackblur-canvas: imageDataRGBA, canvasRGBA, canvasRGB, and image", () => {
    const alloc = std.testing.allocator;
    let img = try ImageData.init(alloc, 4, 4);
    defer img.deinit(alloc);
    // Set top-left 2x2 opaque red, rest transparent
    for (y of 0..2) {
        for (x of 0..2) {
            const idx = (y * 4 + x) * 4;
            img.data[idx] = 255;
            img.data[idx + 3] = 255;
        }
    }
    * = imageDataRGBA(&img, 0, 0, 4, 4, 1.0);
    // Alpha should spread to adjacent transparent pixel (x=2, y=0)
    expect(img.data[2 * 4 + 3] > 0).toBe(true);

    // Test Canvas + processImage
    let canvas = try Canvas.init(alloc, 4, 4);
    defer canvas.deinit();
    let srcBuf: [64]u8 = undefined;
    @memset(&srcBuf, 0);
    srcBuf[0] = 240;
    srcBuf[3] = 255;
    const src = ImageSource{ naturalWidth: 4, naturalHeight: 4, data: &srcBuf };
    try image(src, &canvas, 1.0, true, false, false);
    expect(canvas.data[0] < 240 and canvas.data[0] > 0).toBe(true);
    expect(canvas.data[4 + 3] > 0).toBe(true);

    // Radius < 1 should be a no-op
    const prev = canvas.data[0];
    try canvasRGB(&canvas, 0, 0, 4, 4, 0.5);
    try canvasRGBA(&canvas, 0, 0, 4, 4, std.math.nan(f64));
    expect(canvas.data[0]).toBe(prev);
});
