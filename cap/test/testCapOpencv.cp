// End-to-end native C++ engine regression test for @cap/opencv (OpenCV v4.10.0)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    version,
    gaussianBlurU8,
    resizeU8,
    cannyU8,
} from "@cap/opencv";

test("1. @cap/opencv — version reports OpenCV 4.x", () => {
    const ver = version();
    expect(ver.len > 0).toBe(true);
    expect(std.mem.startsWith(u8, ver, "4.")).toBe(true);
});

test("2. @cap/opencv — gaussianBlurU8 preserves constant image and diffuses impulse", () => {
    // 8x8 constant image (120) stays 120 after 3x3 Gaussian blur
    let const_src: [64]u8 = undefined;
    let const_dst: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 64) {
        const_src[i] = 120;
        const_dst[i] = 0;
        i += 1;
    }
    gaussianBlurU8(const_src[0..64], const_dst[0..64], 8, 8, 3)?;
    expect_eq(const_dst[0], 120 as u8);
    expect_eq(const_dst[36], 120 as u8);
    expect_eq(const_dst[63], 120 as u8);

    // 8x8 impulse at (4, 4) diffuses to 4-neighbors while far corner stays 0
    let imp_src: [64]u8 = undefined;
    let imp_dst: [64]u8 = undefined;
    i = 0;
    while (i < 64) {
        imp_src[i] = 0;
        imp_dst[i] = 0;
        i += 1;
    }
    imp_src[4 * 8 + 4] = 255;
    gaussianBlurU8(imp_src[0..64], imp_dst[0..64], 8, 8, 3)?;

    const center = imp_dst[4 * 8 + 4];
    const neighbor = imp_dst[4 * 8 + 3];
    expect(center > 0 and center < 255).toBe(true);
    expect(neighbor > 0 and neighbor < center).toBe(true);
    expect_eq(imp_dst[0], 0 as u8);
});

test("3. @cap/opencv — resizeU8 upsamples and downsamples accurately", () => {
    // Upsample 4x4 constant (200) to 8x8
    let small_src: [16]u8 = undefined;
    let big_dst: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 16) {
        small_src[i] = 200;
        i += 1;
    }
    i = 0;
    while (i < 64) {
        big_dst[i] = 0;
        i += 1;
    }
    resizeU8(small_src[0..16], 4, 4, big_dst[0..64], 8, 8)?;
    expect_eq(big_dst[0], 200 as u8);
    expect_eq(big_dst[35], 200 as u8);
    expect_eq(big_dst[63], 200 as u8);

    // Downsample 8x8 half-black / half-bright (200) image to 4x4
    let step_src: [64]u8 = undefined;
    let step_dst: [16]u8 = undefined;
    let y: usize = 0;
    while (y < 8) {
        let x: usize = 0;
        while (x < 8) {
            step_src[y * 8 + x] = if (x < 4) 0 else 200;
            x += 1;
        }
        y += 1;
    }
    resizeU8(step_src[0..64], 8, 8, step_dst[0..16], 4, 4)?;
    expect_eq(step_dst[0], 0 as u8);
    expect_eq(step_dst[1], 0 as u8);
    expect_eq(step_dst[2], 200 as u8);
    expect_eq(step_dst[3], 200 as u8);
});

test("4. @cap/opencv — cannyU8 detects vertical step edge", () => {
    let src: [256]u8 = undefined;
    let dst: [256]u8 = undefined;
    let y: usize = 0;
    while (y < 16) {
        let x: usize = 0;
        while (x < 16) {
            src[y * 16 + x] = if (x < 8) 0 else 255;
            dst[y * 16 + x] = 0;
            x += 1;
        }
        y += 1;
    }

    cannyU8(src[0..256], dst[0..256], 16, 16, 50.0, 150.0)?;

    // Mid-row edge must be detected near x = 7..8, while far edges stay 0
    const row = 8 * 16;
    expect_eq(dst[row + 0], 0 as u8);
    expect_eq(dst[row + 15], 0 as u8);
    expect(dst[row + 7] == 255 or dst[row + 8] == 255).toBe(true);
});

test("5. @cap/opencv — invalid arguments return errors cleanly", () => {
    let buf: [16]u8 = undefined;
    let out: [16]u8 = undefined;
    let i: usize = 0;
    while (i < 16) {
        buf[i] = 10;
        out[i] = 0;
        i += 1;
    }

    // Even kernel size must fail
    let blur_failed = false;
    gaussianBlurU8(buf[0..16], out[0..16], 4, 4, 4) catch {
        blur_failed = true;
    };
    expect(blur_failed).toBe(true);

    // Zero dimension must fail
    let resize_failed = false;
    resizeU8(buf[0..16], 0, 4, out[0..16], 4, 4) catch {
        resize_failed = true;
    };
    expect(resize_failed).toBe(true);
});
