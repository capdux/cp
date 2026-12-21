// Automatic OpenEXR embedded RGBA8 thumbnail Preview generator.
// Downsamples HDR images using box filtering + ACES filmic tone mapping + sRGB8 quantization.

const std = @import("std");
import { ExrError, checkedMulUsize } from "../error.cp";
import { Vec2Usize, minUsize } from "../math.cp";
import { Preview } from "../meta/attribute.cp";
import { RgbaF32 } from "./recursive.cp";
import { rgbaHdrToSrgb8 } from "./color.cp";

/// Generate an OpenEXR `Preview` thumbnail of size `preview_size` from an HDR `RgbaF32` pixel grid.
pub fn generatePreviewFromRgbaF32(
    allocator: std.mem.Allocator,
    src: []const RgbaF32,
    src_size: Vec2Usize,
    preview_size: Vec2Usize,
): Preview ! ExrError {
    if (src_size.x == 0 || src_size.y == 0 || preview_size.x == 0 || preview_size.y == 0) {
        return ExrError.InvalidBounds;
    }
    if (src.len < src_size.area()) return ExrError.InvalidBounds;

    const px_count = checkedMulUsize(preview_size.x, preview_size.y) catch return ExrError.IntegerOverflow;
    const byte_count = checkedMulUsize(px_count, 4) catch return ExrError.IntegerOverflow;
    let out = unsafe { allocator.alloc(u8, byte_count) } catch return ExrError.OutOfMemory;

    const scale_x: f32 = (src_size.x as f32) / (preview_size.x as f32);
    const scale_y: f32 = (src_size.y as f32) / (preview_size.y as f32);

    let dy: usize = 0;
    while (dy < preview_size.y) : (dy += 1) {
        const sy0: usize = @intFromFloat(@floor((dy as f32) * scale_y));
        const sy1_raw: usize = @intFromFloat(@ceil(((dy + 1) as f32) * scale_y));
        const sy1 = minUsize(if (sy1_raw > sy0) sy1_raw else sy0 + 1, src_size.y);

        let dx: usize = 0;
        while (dx < preview_size.x) : (dx += 1) {
            const sx0: usize = @intFromFloat(@floor((dx as f32) * scale_x));
            const sx1_raw: usize = @intFromFloat(@ceil(((dx + 1) as f32) * scale_x));
            const sx1 = minUsize(if (sx1_raw > sx0) sx1_raw else sx0 + 1, src_size.x);

            let sr: f32 = 0.0;
            let sg: f32 = 0.0;
            let sb: f32 = 0.0;
            let sa: f32 = 0.0;
            let cnt: usize = 0;

            let sy = sy0;
            while (sy < sy1) : (sy += 1) {
                let sx = sx0;
                while (sx < sx1) : (sx += 1) {
                    const p = src[sy * src_size.x + sx];
                    sr += p.r;
                    sg += p.g;
                    sb += p.b;
                    sa += p.a;
                    cnt += 1;
                }
            }

            const inv: f32 = if (cnt > 0) 1.0 / (cnt as f32) else 0.0;
            const avg = RgbaF32.new(sr * inv, sg * inv, sb * inv, sa * inv);
            const srgb = rgbaHdrToSrgb8(avg);

            const dst_off = (dy * preview_size.x + dx) * 4;
            out[dst_off + 0] = srgb[0];
            out[dst_off + 1] = srgb[1];
            out[dst_off + 2] = srgb[2];
            out[dst_off + 3] = srgb[3];
        }
    }

    return Preview {
        size: preview_size,
        pixel_data: out,
    };
}

/// Compute aspect-preserving thumbnail dimensions fitting within `max_dim x max_dim`.
pub fn fitPreviewSize(src_size: Vec2Usize, max_dim: usize): Vec2Usize {
    if (src_size.x == 0 || src_size.y == 0 || max_dim == 0) return Vec2Usize.new(1, 1);
    if (src_size.x <= max_dim && src_size.y <= max_dim) return src_size;

    if (src_size.x >= src_size.y) {
        const h = (src_size.y * max_dim) / src_size.x;
        return Vec2Usize.new(max_dim, if (h > 0) h else 1);
    } else {
        const w = (src_size.x * max_dim) / src_size.y;
        return Vec2Usize.new(if (w > 0) w else 1, max_dim);
    }
}
