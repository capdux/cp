// packages/epaint/src/image_ops.cp — Pixel manipulation, geometric transforms, resampling & atlas diagnostics for ColorImage, FontImage & TextureAtlas (epaint::image / texture_atlas)
const std = @import("std");
import { Pos2, pos2, Rect, Vec2, vec2 } from "../../emath/src/index.cp";
import { Color32 } from "../../ecolor/src/index.cp";
import { ColorImage, FontImage, FontColorTransferFunction } from "./image.cp";
import { TextureAtlas } from "./texture_atlas.cp";

/// Create a `ColorImage` from packed 24-bit RGB bytes (`3 * width * height`), setting alpha to 255.
pub fn colorImageFromRgb(alloc: std.mem.Allocator, size: [2]usize, rgb: []const u8): ColorImage! {
    const count = size[0] * size[1];
    let pixels: std.ArrayListUnmanaged(Color32) = .empty;
    errdefer pixels.deinit(alloc);
    try pixels.ensureTotalCapacity(alloc, count);
    for (i of 0..count) {
        const base = i * 3;
        if (base + 2 < rgb.len) {
            try pixels.append(alloc, Color32.fromRgb(rgb[base], rgb[base + 1], rgb[base + 2]));
        } else {
            try pixels.append(alloc, Color32.BLACK);
        }
    }
    return ColorImage{
        resolution: size,
        source_size: vec2(@as(f32, @floatFromInt(size[0])), @as(f32, @floatFromInt(size[1]))),
        pixels: pixels,
    };
}

/// Create a `ColorImage` from premultiplied 32-bit RGBA bytes (`4 * width * height`).
pub fn colorImageFromRgbaPremultiplied(alloc: std.mem.Allocator, size: [2]usize, rgba: []const u8): ColorImage! {
    const count = size[0] * size[1];
    let pixels: std.ArrayListUnmanaged(Color32) = .empty;
    errdefer pixels.deinit(alloc);
    try pixels.ensureTotalCapacity(alloc, count);
    for (i of 0..count) {
        const base = i * 4;
        if (base + 3 < rgba.len) {
            try pixels.append(alloc, Color32.fromRgbaPremultiplied(rgba[base], rgba[base + 1], rgba[base + 2], rgba[base + 3]));
        } else {
            try pixels.append(alloc, Color32.TRANSPARENT);
        }
    }
    return ColorImage{
        resolution: size,
        source_size: vec2(@as(f32, @floatFromInt(size[0])), @as(f32, @floatFromInt(size[1]))),
        pixels: pixels,
    };
}

/// Safely read a pixel from `img` at `(x, y)` with bounds clamping.
pub fn sampleColorClamped(img: *const ColorImage, x_in: isize, y_in: isize): Color32 {
    const w = img.resolution[0];
    const h = img.resolution[1];
    if (w == 0 || h == 0 || img.pixels.items.len == 0) return Color32.TRANSPARENT;
    const x: usize = usize(std.math.clamp(x_in, 0, isize(w - 1)));
    const y: usize = usize(std.math.clamp(y_in, 0, isize(h - 1)));
    const idx = y * w + x;
    if (idx >= img.pixels.items.len) return Color32.TRANSPARENT;
    return img.pixels.items[idx];
}

/// Crop a sub-rectangle `[x0, x0 + cw) x [y0, y0 + ch)` out of `src`.
pub fn cropColorImage(
    alloc: std.mem.Allocator,
    src: *const ColorImage,
    origin: [2]usize,
    crop_size: [2]usize,
): ColorImage! {
    const sw = src.resolution[0];
    const sh = src.resolution[1];
    const x0 = @min(origin[0], sw);
    const y0 = @min(origin[1], sh);
    const cw = @min(crop_size[0], sw - x0);
    const ch = @min(crop_size[1], sh - y0);

    let pixels: std.ArrayListUnmanaged(Color32) = .empty;
    errdefer pixels.deinit(alloc);
    try pixels.ensureTotalCapacity(alloc, cw * ch);

    for (y of 0..ch) {
        const row_off = (y0 + usize(y)) * sw + x0;
        for (x of 0..cw) {
            try pixels.append(alloc, src.pixels.items[row_off + usize(x)]);
        }
    }
    return ColorImage{
        resolution: [cw, ch],
        source_size: vec2(@as(f32, @floatFromInt(cw)), @as(f32, @floatFromInt(ch))),
        pixels: pixels,
    };
}

/// Copy `src` onto `dst` at `dst_origin` (overwriting pixels; clips cleanly to `dst` bounds).
pub fn blitColorImage(dst: *ColorImage, src: *const ColorImage, dst_origin: [2]usize) {
    const dw = dst.resolution[0];
    const dh = dst.resolution[1];
    const sw = src.resolution[0];
    const sh = src.resolution[1];
    if (dst_origin[0] >= dw || dst_origin[1] >= dh) return;

    const copy_w = @min(sw, dw - dst_origin[0]);
    const copy_h = @min(sh, dh - dst_origin[1]);
    for (y of 0..copy_h) {
        const yu = usize(y);
        const dst_row = (dst_origin[1] + yu) * dw + dst_origin[0];
        const src_row = yu * sw;
        for (x of 0..copy_w) {
            const xu = usize(x);
            dst.pixels.items[dst_row + xu] = src.pixels.items[src_row + xu];
        }
    }
}

/// Porter-Duff source-over premultiplied alpha composite of `fg` over `bg`.
pub fn blendPremultipliedOver(fg: Color32, bg: Color32): Color32 {
    const inv_a: u32 = 255 - u32(fg.a());
    const r: u32 = @min(255, u32(fg.r()) + (u32(bg.r()) * inv_a + 127) / 255);
    const g: u32 = @min(255, u32(fg.g()) + (u32(bg.g()) * inv_a + 127) / 255);
    const b: u32 = @min(255, u32(fg.b()) + (u32(bg.b()) * inv_a + 127) / 255);
    const a: u32 = @min(255, u32(fg.a()) + (u32(bg.a()) * inv_a + 127) / 255);
    return Color32.fromRgbaPremultiplied(u8(r), u8(g), u8(b), u8(a));
}

/// Alpha-blend `src` over `dst` at `dst_origin` using premultiplied Porter-Duff source-over.
pub fn blitColorImageAlpha(dst: *ColorImage, src: *const ColorImage, dst_origin: [2]usize) {
    const dw = dst.resolution[0];
    const dh = dst.resolution[1];
    const sw = src.resolution[0];
    const sh = src.resolution[1];
    if (dst_origin[0] >= dw || dst_origin[1] >= dh) return;

    const copy_w = @min(sw, dw - dst_origin[0]);
    const copy_h = @min(sh, dh - dst_origin[1]);
    for (y of 0..copy_h) {
        const yu = usize(y);
        const dst_row = (dst_origin[1] + yu) * dw + dst_origin[0];
        const src_row = yu * sw;
        for (x of 0..copy_w) {
            const xu = usize(x);
            dst.pixels.items[dst_row + xu] = blendPremultipliedOver(
                src.pixels.items[src_row + xu],
                dst.pixels.items[dst_row + xu],
            );
        }
    }
}

/// Flip a `ColorImage` horizontally (mirror left-right).
pub fn flipColorImageHorizontal(alloc: std.mem.Allocator, src: *const ColorImage): ColorImage! {
    const w = src.resolution[0];
    const h = src.resolution[1];
    let pixels: std.ArrayListUnmanaged(Color32) = .empty;
    errdefer pixels.deinit(alloc);
    try pixels.ensureTotalCapacity(alloc, w * h);

    for (y of 0..h) {
        const row_off = usize(y) * w;
        for (x of 0..w) {
            try pixels.append(alloc, src.pixels.items[row_off + (w - 1 - usize(x))]);
        }
    }
    return ColorImage{
        resolution: [w, h],
        source_size: src.source_size,
        pixels: pixels,
    };
}

/// Flip a `ColorImage` vertically (mirror top-bottom).
pub fn flipColorImageVertical(alloc: std.mem.Allocator, src: *const ColorImage): ColorImage! {
    const w = src.resolution[0];
    const h = src.resolution[1];
    let pixels: std.ArrayListUnmanaged(Color32) = .empty;
    errdefer pixels.deinit(alloc);
    try pixels.ensureTotalCapacity(alloc, w * h);

    for (y of 0..h) {
        const src_row = (h - 1 - usize(y)) * w;
        for (x of 0..w) {
            try pixels.append(alloc, src.pixels.items[src_row + usize(x)]);
        }
    }
    return ColorImage{
        resolution: [w, h],
        source_size: src.source_size,
        pixels: pixels,
    };
}

/// Rotate a `ColorImage` 90 degrees clockwise (`[w, h]` -> `[h, w]`).
pub fn rotateColorImage90Cw(alloc: std.mem.Allocator, src: *const ColorImage): ColorImage! {
    const sw = src.resolution[0];
    const sh = src.resolution[1];
    const dw = sh;
    const dh = sw;
    let pixels: std.ArrayListUnmanaged(Color32) = .empty;
    errdefer pixels.deinit(alloc);
    try pixels.resize(alloc, dw * dh);

    for (y of 0..sh) {
        const yu = usize(y);
        for (x of 0..sw) {
            const xu = usize(x);
            const dx = sh - 1 - yu;
            const dy = xu;
            pixels.items[dy * dw + dx] = src.pixels.items[yu * sw + xu];
        }
    }
    return ColorImage{
        resolution: [dw, dh],
        source_size: vec2(@as(f32, @floatFromInt(dw)), @as(f32, @floatFromInt(dh))),
        pixels: pixels,
    };
}

/// Rotate a `ColorImage` 90 degrees counter-clockwise (`[w, h]` -> `[h, w]`).
pub fn rotateColorImage90Ccw(alloc: std.mem.Allocator, src: *const ColorImage): ColorImage! {
    const sw = src.resolution[0];
    const sh = src.resolution[1];
    const dw = sh;
    const dh = sw;
    let pixels: std.ArrayListUnmanaged(Color32) = .empty;
    errdefer pixels.deinit(alloc);
    try pixels.resize(alloc, dw * dh);

    for (y of 0..sh) {
        const yu = usize(y);
        for (x of 0..sw) {
            const xu = usize(x);
            const dx = yu;
            const dy = sw - 1 - xu;
            pixels.items[dy * dw + dx] = src.pixels.items[yu * sw + xu];
        }
    }
    return ColorImage{
        resolution: [dw, dh],
        source_size: vec2(@as(f32, @floatFromInt(dw)), @as(f32, @floatFromInt(dh))),
        pixels: pixels,
    };
}

/// Resize a `ColorImage` using nearest-neighbor sampling.
pub fn resizeColorImageNearest(alloc: std.mem.Allocator, src: *const ColorImage, new_size: [2]usize): ColorImage! {
    const dw = new_size[0];
    const dh = new_size[1];
    const sw = src.resolution[0];
    const sh = src.resolution[1];
    let pixels: std.ArrayListUnmanaged(Color32) = .empty;
    errdefer pixels.deinit(alloc);
    try pixels.ensureTotalCapacity(alloc, dw * dh);

    if (sw == 0 || sh == 0) {
        for (px_i of 0..(dw * dh)) {
            * = px_i;
            try pixels.append(alloc, Color32.TRANSPARENT);
        }
    } else {
        for (y of 0..dh) {
            const sy = (usize(y) * sh) / @max(1, dh);
            for (x of 0..dw) {
                const sx = (usize(x) * sw) / @max(1, dw);
                try pixels.append(alloc, src.pixels.items[sy * sw + sx]);
            }
        }
    }
    return ColorImage{
        resolution: [dw, dh],
        source_size: vec2(@as(f32, @floatFromInt(dw)), @as(f32, @floatFromInt(dh))),
        pixels: pixels,
    };
}

fn lerpChannel(a: u8, b: u8, t: f32): f32 {
    return f32(a) + (f32(b) - f32(a)) * t;
}

/// Resize a `ColorImage` using bilinear interpolation.
pub fn resizeColorImageBilinear(alloc: std.mem.Allocator, src: *const ColorImage, new_size: [2]usize): ColorImage! {
    const dw = new_size[0];
    const dh = new_size[1];
    const sw = src.resolution[0];
    const sh = src.resolution[1];
    let pixels: std.ArrayListUnmanaged(Color32) = .empty;
    errdefer pixels.deinit(alloc);
    try pixels.ensureTotalCapacity(alloc, dw * dh);

    if (sw == 0 || sh == 0 || dw == 0 || dh == 0) {
        for (px_i of 0..(dw * dh)) {
            * = px_i;
            try pixels.append(alloc, Color32.TRANSPARENT);
        }
        return ColorImage{ resolution: [dw, dh], source_size: vec2(f32(dw), f32(dh)), pixels: pixels };
    }

    const scale_x = @as(f32, @floatFromInt(sw)) / @as(f32, @floatFromInt(dw));
    const scale_y = @as(f32, @floatFromInt(sh)) / @as(f32, @floatFromInt(dh));

    for (y of 0..dh) {
        const fy = (f32(y) + 0.5) * scale_y - 0.5;
        const y0: isize = @intFromFloat(@floor(fy));
        const ty = fy - @floor(fy);
        for (x of 0..dw) {
            const fx = (f32(x) + 0.5) * scale_x - 0.5;
            const x0: isize = @intFromFloat(@floor(fx));
            const tx = fx - @floor(fx);

            const c00 = sampleColorClamped(src, x0, y0);
            const c10 = sampleColorClamped(src, x0 + 1, y0);
            const c01 = sampleColorClamped(src, x0, y0 + 1);
            const c11 = sampleColorClamped(src, x0 + 1, y0 + 1);

            const r0 = lerpChannel(c00.r(), c10.r(), tx);
            const r1 = lerpChannel(c01.r(), c11.r(), tx);
            const r = r0 + (r1 - r0) * ty;
            const g0 = lerpChannel(c00.g(), c10.g(), tx);
            const g1 = lerpChannel(c01.g(), c11.g(), tx);
            const g = g0 + (g1 - g0) * ty;
            const b0 = lerpChannel(c00.b(), c10.b(), tx);
            const b1 = lerpChannel(c01.b(), c11.b(), tx);
            const b = b0 + (b1 - b0) * ty;
            const a0 = lerpChannel(c00.a(), c10.a(), tx);
            const a1 = lerpChannel(c01.a(), c11.a(), tx);
            const a = a0 + (a1 - a0) * ty;

            try pixels.append(alloc, Color32.fromRgbaPremultiplied(
                @as(u8, @intFromFloat(std.math.clamp(@round(r), 0.0, 255.0))),
                @as(u8, @intFromFloat(std.math.clamp(@round(g), 0.0, 255.0))),
                @as(u8, @intFromFloat(std.math.clamp(@round(b), 0.0, 255.0))),
                @as(u8, @intFromFloat(std.math.clamp(@round(a), 0.0, 255.0))),
            ));
        }
    }
    return ColorImage{
        resolution: [dw, dh],
        source_size: vec2(@as(f32, @floatFromInt(dw)), @as(f32, @floatFromInt(dh))),
        pixels: pixels,
    };
}

/// Convert a `ColorImage` to Rec.709 luminance grayscale, preserving alpha.
pub fn colorImageToGrayscale(alloc: std.mem.Allocator, src: *const ColorImage): ColorImage! {
    let pixels: std.ArrayListUnmanaged(Color32) = .empty;
    errdefer pixels.deinit(alloc);
    try pixels.ensureTotalCapacity(alloc, src.pixels.items.len);

    for (c of src.pixels.items) {
        const lum_f = 0.2126 * @as(f32, @floatFromInt(c.r())) + 0.7152 * @as(f32, @floatFromInt(c.g())) + 0.0722 * @as(f32, @floatFromInt(c.b()));
        const l: u8 = @intFromFloat(std.math.clamp(@round(lum_f), 0.0, 255.0));
        try pixels.append(alloc, Color32.fromRgbaPremultiplied(l, l, l, c.a()));
    }
    return ColorImage{
        resolution: src.resolution,
        source_size: src.source_size,
        pixels: pixels,
    };
}

/// Fill an axis-aligned rectangle `[x0, x0+rw) x [y0, y0+rh)` inside `img` with `color`.
pub fn fillColorImageRect(img: *ColorImage, origin: [2]usize, size: [2]usize, color: Color32) {
    const w = img.resolution[0];
    const h = img.resolution[1];
    if (origin[0] >= w || origin[1] >= h) return;
    const x_end = @min(w, origin[0] + size[0]);
    const y_end = @min(h, origin[1] + size[1]);
    let y = origin[1];
    while (y < y_end) {
        const row_off = y * w;
        let x = origin[0];
        while (x < x_end) {
            img.pixels.items[row_off + x] = color;
            x += 1;
        }
        y += 1;
    }
}

/// Rasterize an integer Bresenham line segment from `(x0, y0)` to `(x1, y1)` onto `img`.
pub fn drawColorImageLine(img: *ColorImage, x0_in: isize, y0_in: isize, x1: isize, y1: isize, color: Color32) {
    const w = isize(img.resolution[0]);
    const h = isize(img.resolution[1]);
    if (w == 0 || h == 0) return;

    let x0 = x0_in;
    let y0 = y0_in;
    const dx: isize = @intCast(@abs(x1 - x0));
    const dy: isize = -@as(isize, @intCast(@abs(y1 - y0)));
    const sx: isize = if (x0 < x1) 1 else -1;
    const sy: isize = if (y0 < y1) 1 else -1;
    let err = dx + dy;

    while (true) {
        if (x0 >= 0 && x0 < w && y0 >= 0 && y0 < h) {
            img.pixels.items[usize(y0) * usize(w) + usize(x0)] = color;
        }
        if (x0 == x1 && y0 == y1) break;
        const e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

/// Rasterize a filled circle centered at `(cx, cy)` with `radius` onto `img`.
pub fn drawColorImageFilledCircle(img: *ColorImage, cx: f32, cy: f32, radius: f32, color: Color32) {
    const w = img.resolution[0];
    const h = img.resolution[1];
    if (w == 0 || h == 0 || radius <= 0.0) return;
    const r2 = radius * radius;
    const x_min = usize(std.math.clamp(@as(isize, @intFromFloat(@floor(cx - radius))), 0, isize(w)));
    const x_max = usize(std.math.clamp(@as(isize, @intFromFloat(@ceil(cx + radius))), 0, isize(w)));
    const y_min = usize(std.math.clamp(@as(isize, @intFromFloat(@floor(cy - radius))), 0, isize(h)));
    const y_max = usize(std.math.clamp(@as(isize, @intFromFloat(@ceil(cy + radius))), 0, isize(h)));

    let y = y_min;
    while (y < y_max) {
        const dy = (@as(f32, @floatFromInt(y)) + 0.5) - cy;
        const row_off = y * w;
        let x = x_min;
        while (x < x_max) {
            const dx = (@as(f32, @floatFromInt(x)) + 0.5) - cx;
            if (dx * dx + dy * dy <= r2) {
                img.pixels.items[row_off + x] = color;
            }
            x += 1;
        }
        y += 1;
    }
}

/// 16-bin luminance histogram and alpha coverage statistics for a `ColorImage`.
pub struct ImageHistogram {
    bins: [16]usize = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    opaque_pixels: usize = 0,
    transparent_pixels: usize = 0,
    translucent_pixels: usize = 0,
}

/// Compute luminance histogram and alpha classification over `img`.
pub fn computeColorImageHistogram(img: *const ColorImage): ImageHistogram {
    let hist = ImageHistogram{};
    for (c of img.pixels.items) {
        const a = c.a();
        if (a == 0) hist.transparent_pixels += 1
        else if (a == 255) hist.opaque_pixels += 1
        else hist.translucent_pixels += 1;

        const lum = (u32(c.r()) * 54 + u32(c.g()) * 183 + u32(c.b()) * 19) >> 8;
        const bin: usize = @min(15, usize(lum >> 4));
        hist.bins[bin] += 1;
    }
    return hist;
}

/// Convert a single-channel `FontImage` (coverage values in `[0, 1]`) to an RGBA `ColorImage` using `transfer`.
pub fn fontImageToColorImage(
    alloc: std.mem.Allocator,
    font_img: *const FontImage,
    tint: Color32,
    transfer: FontColorTransferFunction,
): ColorImage! {
    const w = font_img.size[0];
    const h = font_img.size[1];
    let pixels: std.ArrayListUnmanaged(Color32) = .empty;
    errdefer pixels.deinit(alloc);
    try pixels.ensureTotalCapacity(alloc, w * h);

    for (cov of font_img.pixels.items) {
        const cov_c = transfer.colorFromCoverage(std.math.clamp(cov, 0.0, 1.0));
        const a_f = @as(f32, @floatFromInt(cov_c.a())) / 255.0;
        const r: u8 = @intFromFloat(std.math.clamp(@round(@as(f32, @floatFromInt(tint.r())) * a_f), 0.0, 255.0));
        const g: u8 = @intFromFloat(std.math.clamp(@round(@as(f32, @floatFromInt(tint.g())) * a_f), 0.0, 255.0));
        const b: u8 = @intFromFloat(std.math.clamp(@round(@as(f32, @floatFromInt(tint.b())) * a_f), 0.0, 255.0));
        const a: u8 = @intFromFloat(std.math.clamp(@round(@as(f32, @floatFromInt(tint.a())) * a_f), 0.0, 255.0));
        try pixels.append(alloc, Color32.fromRgbaPremultiplied(r, g, b, a));
    }
    return ColorImage{
        resolution: [w, h],
        source_size: vec2(@as(f32, @floatFromInt(w)), @as(f32, @floatFromInt(h))),
        pixels: pixels,
    };
}

/// Blit a `FontImage` sub-region into a destination `FontImage` at `dst_origin`.
pub fn blitFontImage(dst: *FontImage, src: *const FontImage, dst_origin: [2]usize) {
    const dw = dst.size[0];
    const dh = dst.size[1];
    const sw = src.size[0];
    const sh = src.size[1];
    if (dst_origin[0] >= dw || dst_origin[1] >= dh) return;

    const copy_w = @min(sw, dw - dst_origin[0]);
    const copy_h = @min(sh, dh - dst_origin[1]);
    for (y of 0..copy_h) {
        const yu = usize(y);
        const dst_row = (dst_origin[1] + yu) * dw + dst_origin[0];
        const src_row = yu * sw;
        for (x of 0..copy_w) {
            const xu = usize(x);
            dst.pixels.items[dst_row + xu] = src.pixels.items[src_row + xu];
        }
    }
}

/// Diagnostic metrics for a `TextureAtlas`.
pub struct AtlasStats {
    width: usize = 0,
    height: usize = 0,
    total_texels: usize = 0,
    used_rows: usize = 0,
    fill_ratio: f32 = 0.0,
    prepared_disc_count: usize = 0,
}

/// Compute occupancy & geometry diagnostics for a `TextureAtlas`.
pub fn computeAtlasStats(atlas: *const TextureAtlas): AtlasStats {
    const sz = atlas.resolution();
    const w = sz[0];
    const h = sz[1];
    const total = w * h;
    let non_zero: usize = 0;
    for (c of atlas.image.pixels.items) {
        if (c.a() > 0) non_zero += 1;
    }
    const fill = if (total > 0) @as(f32, @floatFromInt(non_zero)) / @as(f32, @floatFromInt(total)) else 0.0;
    return AtlasStats{
        width: w,
        height: h,
        total_texels: total,
        used_rows: atlas.cursor_y + atlas.row_height,
        fill_ratio: fill,
        prepared_disc_count: atlas.discs.items.len,
    };
}
