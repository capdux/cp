// Tests for pixelmatch (npm/pixelmatch@8.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { pixelmatch, Options } from "pixelmatch";

fn fillRgba(buf: []u8, r: u8, g: u8, b: u8, a: u8) {
    let i: usize = 0;
    while (i < buf.len) {
        buf[i] = r;
        buf[i + 1] = g;
        buf[i + 2] = b;
        buf[i + 3] = a;
        i += 4;
    }
}

test("pixelmatch: identical images and diff pixel counting", () => {
    const alloc = std.testing.allocator;
    let img1: [4 * 4 * 4]u8 = undefined;
    let img2: [4 * 4 * 4]u8 = undefined;
    let out: [4 * 4 * 4]u8 = undefined;
    fillRgba(&img1, 100, 150, 200, 255);
    fillRgba(&img2, 100, 150, 200, 255);

    const d0 = try pixelmatch(alloc, &img1, &img2, &out, 4, 4, Options {});
    expect(d0 == 0).toBe(true);
    expect(out[3] == 255).toBe(true);

    // Flip 2 pixels to black in img2
    img2[0] = 0;
    img2[1] = 0;
    img2[2] = 0;
    img2[4] = 0;
    img2[5] = 0;
    img2[6] = 0;

    const d2 = try pixelmatch(alloc, &img1, &img2, &out, 4, 4, Options { include_aa: true });
    expect(d2 == 2).toBe(true);
    // Diff pixels should be colored red [255, 0, 0, 255]
    expect(out[0] == 255 && out[1] == 0 && out[2] == 0 && out[3] == 255).toBe(true);
});

test("pixelmatch: ignore_mask, window_size, and semi-transparent checkerboard", () => {
    const alloc = std.testing.allocator;
    let img1: [4 * 4 * 4]u8 = undefined;
    let img2: [4 * 4 * 4]u8 = undefined;
    fillRgba(&img1, 255, 255, 255, 255);
    fillRgba(&img2, 255, 255, 255, 255);

    // Put 3 diffs in top-left 2x2 and 1 diff in bottom-right
    img2[0] = 0; img2[1] = 0; img2[2] = 0;
    img2[4] = 0; img2[5] = 0; img2[6] = 0;
    img2[16] = 0; img2[17] = 0; img2[18] = 0;
    img2[60] = 0; img2[61] = 0; img2[62] = 0;

    const win_max = try pixelmatch(alloc, &img1, &img2, null, 4, 4, Options {
        include_aa: true,
        window_size: 2,
    });
    expect(win_max == 3).toBe(true);

    let mask: [16]u8 = undefined;
    @memset(&mask, 1);
    const ignored = try pixelmatch(alloc, &img1, &img2, null, 4, 4, Options {
        include_aa: true,
        ignore_mask: &mask,
    });
    expect(ignored == 0).toBe(true);

    // Semi-transparent pixels differing only in alpha
    let t1: [4 * 4]u8 = undefined;
    let t2: [4 * 4]u8 = undefined;
    fillRgba(&t1, 255, 255, 255, 255);
    fillRgba(&t2, 255, 255, 255, 0);
    const td = try pixelmatch(alloc, &t1, &t2, null, 2, 2, Options { include_aa: true, checkerboard: true });
    expect(td > 0).toBe(true);
});

test("pixelmatch: validation errors", () => {
    const alloc = std.testing.allocator;
    let a: [16]u8 = undefined;
    let b: [12]u8 = undefined;
    @memset(&a, 0);
    @memset(&b, 0);
    const e1 = pixelmatch(alloc, &a, &b, null, 2, 2, Options {});
    expect(e1 == error.ImageSizesMismatch).toBe(true);
    const e2 = pixelmatch(alloc, &a, &a, null, 3, 2, Options {});
    expect(e2 == error.InvalidImageDataSize).toBe(true);
});
