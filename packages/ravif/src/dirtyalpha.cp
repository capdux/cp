// Dirty-alpha cleaning & bleeding pass mirroring `crates.io/ravif@0.13.0/src/dirtyalpha.rs`.
// Clears/blurs RGB components of fully-transparent and semi-transparent RGBA pixels
// to improve AV1 compression without altering visible rendered colors.

const std = @import("std");
import { Img, ImgRef, ImgVec } from "imgref";

/// 8-bit RGB pixel.
pub struct RGB8 {
    pub r: u8,
    pub g: u8,
    pub b: u8,

    pub static fn new(r: u8, g: u8, b: u8): RGB8 { return RGB8 { r: r, g: g, b: b }; }
    pub fn withAlpha(a: u8): RGBA8 { return RGBA8 { r: _.r, g: _.g, b: _.b, a: a }; }
}

/// 8-bit RGBA pixel (unassociated alpha).
pub struct RGBA8 {
    pub r: u8,
    pub g: u8,
    pub b: u8,
    pub a: u8,

    pub static fn new(r: u8, g: u8, b: u8, a: u8): RGBA8 { return RGBA8 { r: r, g: g, b: b, a: a }; }
    pub static fn zero(): RGBA8 { return RGBA8 { r: 0, g: 0, b: 0, a: 0 }; }
    pub fn rgb(): RGB8 { return RGB8 { r: _.r, g: _.g, b: _.b }; }
}

pub struct MinMax { pub low: u8, pub high: u8 }
pub struct WeighedPixel { pub weight: u16, pub r: u32, pub g: u32, pub b: u32 }

/// Computes weight and weighted RGB for a pixel (higher weight for lower alpha).
pub fn weighedPixel(px: RGBA8): WeighedPixel {
    if (px.a == 0) return WeighedPixel { weight: 0, r: 0, g: 0, b: 0 };
    const weight: u16 = 256 - @as(u16, px.a);
    const w32: u32 = @as(u32, weight);
    return WeighedPixel { weight: weight, r: @as(u32, px.r) * w32, g: @as(u32, px.g) * w32, b: @as(u32, px.b) * w32 };
}

/// Clamp `px` into `[mm.low, mm.high]`.
pub fn clampU8(px: u8, mm: MinMax): u8 {
    let v = px;
    if (v < mm.low) v = mm.low;
    if (v > mm.high) v = mm.high;
    return v;
}

/// Safe range to change `px` color given its `alpha`
/// (mostly-transparent colors tolerate more variation without changing premultiplied output).
pub fn premultipliedMinmax(px: u8, alpha: u8): MinMax {
    if (alpha == 0) return MinMax { low: 0, high: 255 };
    const a16: u16 = @as(u16, alpha);
    const rounded: u16 = (@as(u16, px) * a16 / 255) * 255;
    const low_u16: u16 = (rounded + 16) / a16;
    const hi_u16: u16 = (rounded + 239) / a16;
    const low: u8 = if (low_u16 > 255) 255 else @as(u8, @intCast(low_u16));
    const hi: u8 = if (hi_u16 > 255) 255 else @as(u8, @intCast(hi_u16));
    return MinMax {
        low: if (low < px) low else px,
        high: if (hi > px) hi else px,
    };
}

/// Fetch pixel at `(x, y)` with edge clamping (matching `loop9::loop9_img` boundary behavior).
fn sampleClamped(buf: []const RGBA8, stride: usize, width: usize, height: usize, ix: isize, iy: isize): RGBA8 {
    let cx: usize = 0;
    if (ix < 0) { cx = 0; } else if (@as(usize, @intCast(ix)) >= width) { cx = width - 1; } else { cx = @as(usize, @intCast(ix)); }
    let cy: usize = 0;
    if (iy < 0) { cy = 0; } else if (@as(usize, @intCast(iy)) >= height) { cy = height - 1; } else { cy = @as(usize, @intCast(iy)); }
    return buf[cy * stride + cx];
}

/// Copy color from opaque/semi-transparent neighbors into transparent pixels
/// so compression distortion stays away from visible edges.
pub fn bleedOpaqueColor(alloc: std.mem.Allocator, img: ImgRef<RGBA8>, bg: RGBA8): ![]RGBA8 {
    const w = img.width();
    const h = img.height();
    const stride = img.stride();
    const buf = img.buf();
    let out = try unsafe { alloc.alloc(RGBA8, w * h) };

    let y: usize = 0;
    while (y < h) {
        let x: usize = 0;
        while (x < w) {
            const curr = buf[y * stride + x];
            if (curr.a == 255) {
                out[y * w + x] = curr;
            } else {
                let weights: u32 = 0;
                let sr: u32 = 0;
                let sg: u32 = 0;
                let sb: u32 = 0;
                let dy: isize = -1;
                while (dy <= 1) {
                    let dx: isize = -1;
                    while (dx <= 1) {
                        const nb = sampleClamped(buf, stride, w, h, @as(isize, @intCast(x)) + dx, @as(isize, @intCast(y)) + dy);
                        const wp = weighedPixel(nb);
                        weights += @as(u32, wp.weight);
                        sr += wp.r;
                        sg += wp.g;
                        sb += wp.b;
                        dx += 1;
                    }
                    dy += 1;
                }
                if (weights == 0) {
                    out[y * w + x] = bg;
                } else {
                    let avg_r: u8 = @as(u8, @intCast(sr / weights));
                    let avg_g: u8 = @as(u8, @intCast(sg / weights));
                    let avg_b: u8 = @as(u8, @intCast(sb / weights));
                    if (curr.a == 0) {
                        out[y * w + x] = RGBA8.new(avg_r, avg_g, avg_b, 0);
                    } else {
                        avg_r = clampU8(avg_r, premultipliedMinmax(curr.r, curr.a));
                        avg_g = clampU8(avg_g, premultipliedMinmax(curr.g, curr.a));
                        avg_b = clampU8(avg_b, premultipliedMinmax(curr.b, curr.a));
                        out[y * w + x] = RGBA8.new(avg_r, avg_g, avg_b, curr.a);
                    }
                }
            }
            x += 1;
        }
        y += 1;
    }
    return out;
}

/// Ensure there are no sharp edges created by cleared transparent pixels via 3x3 box blur.
pub fn blurTransparentPixels(alloc: std.mem.Allocator, buf: []const RGBA8, w: usize, h: usize): ![]RGBA8 {
    let out = try unsafe { alloc.alloc(RGBA8, w * h) };
    let y: usize = 0;
    while (y < h) {
        let x: usize = 0;
        while (x < w) {
            const curr = buf[y * w + x];
            if (curr.a == 255) {
                out[y * w + x] = curr;
            } else {
                let sr: u16 = 0;
                let sg: u16 = 0;
                let sb: u16 = 0;
                let dy: isize = -1;
                while (dy <= 1) {
                    let dx: isize = -1;
                    while (dx <= 1) {
                        const nb = sampleClamped(buf, w, w, h, @as(isize, @intCast(x)) + dx, @as(isize, @intCast(y)) + dy);
                        sr += @as(u16, nb.r);
                        sg += @as(u16, nb.g);
                        sb += @as(u16, nb.b);
                        dx += 1;
                    }
                    dy += 1;
                }
                let avg_r: u8 = @as(u8, @intCast(sr / 9));
                let avg_g: u8 = @as(u8, @intCast(sg / 9));
                let avg_b: u8 = @as(u8, @intCast(sb / 9));
                if (curr.a == 0) {
                    out[y * w + x] = RGBA8.new(avg_r, avg_g, avg_b, 0);
                } else {
                    avg_r = clampU8(avg_r, premultipliedMinmax(curr.r, curr.a));
                    avg_g = clampU8(avg_g, premultipliedMinmax(curr.g, curr.a));
                    avg_b = clampU8(avg_b, premultipliedMinmax(curr.b, curr.a));
                    out[y * w + x] = RGBA8.new(avg_r, avg_g, avg_b, curr.a);
                }
            }
            x += 1;
        }
        y += 1;
    }
    return out;
}

/// Clear/change RGB components of fully-transparent RGBA pixels to make them cheaper to encode with AV1.
/// Returns `null` if the image has no semi-transparent boundary pixels around transparent regions.
pub fn blurredDirtyAlpha(alloc: std.mem.Allocator, img: ImgRef<RGBA8>): !([]RGBA8)? {
    const w = img.width();
    const h = img.height();
    if (w == 0 or h == 0) return null;
    const stride = img.stride();
    const buf = img.buf();

    let sum_r: u64 = 0;
    let sum_g: u64 = 0;
    let sum_b: u64 = 0;
    let weights: u64 = 0;

    let y: usize = 0;
    while (y < h) {
        let x: usize = 0;
        while (x < w) {
            const curr = buf[y * stride + x];
            if (curr.a != 255 and curr.a != 0) {
                let has_zero = false;
                let dy: isize = -1;
                while (dy <= 1 and !has_zero) {
                    let dx: isize = -1;
                    while (dx <= 1) {
                        const nb = sampleClamped(buf, stride, w, h, @as(isize, @intCast(x)) + dx, @as(isize, @intCast(y)) + dy);
                        if (nb.a == 0) { has_zero = true; break; }
                        dx += 1;
                    }
                    dy += 1;
                }
                if (has_zero) {
                    const wp = weighedPixel(curr);
                    weights += @as(u64, wp.weight);
                    sum_r += @as(u64, wp.r);
                    sum_g += @as(u64, wp.g);
                    sum_b += @as(u64, wp.b);
                }
            }
            x += 1;
        }
        y += 1;
    }

    if (weights == 0) return null;

    const neutral_alpha = RGBA8.new(
        @as(u8, @intCast(sum_r / weights)),
        @as(u8, @intCast(sum_g / weights)),
        @as(u8, @intCast(sum_b / weights)),
        0,
    );
    const bled = try bleedOpaqueColor(alloc, img, neutral_alpha);
    defer { unsafe { alloc.free(bled); } }
    return try blurTransparentPixels(alloc, bled, w, h);
}
