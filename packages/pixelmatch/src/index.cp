// Source: npm/pixelmatch@8.0.0 (https://github.com/mapbox/pixelmatch, ISC) | Upstream LOC: 605 -> CP LOC: 662 (109.4%)
const std = @import("std");

pub const PixelmatchError = error {
    ImageSizesMismatch,
    InvalidImageDataSize,
    InvalidIgnoreMaskSize,
    OutOfMemory,
};

/// Options controlling pixel comparison, anti-aliasing detection, diff rendering,
/// semi-transparent blending, sliding-window maximums, and ignore masks.
pub struct Options {
    /// Matching threshold (0 to 1), the maximum OKLab HyAB distance (1 is black vs white)
    /// for pixels to be considered equal; smaller is more sensitive.
    pub threshold: f64 = 0.1,
    /// Whether to count anti-aliased pixels as differences instead of detecting and ignoring them.
    pub include_aa: bool = false,
    /// Opacity of original image in diff output.
    pub alpha: f64 = 0.1,
    /// Color of anti-aliased pixels in diff output.
    pub aa_color: [3]u8 = .{ 255, 255, 0 },
    /// Color of different pixels in diff output.
    pub diff_color: [3]u8 = .{ 255, 0, 0 },
    /// Color of differing pixels that are darker in img2 than in img1.
    pub diff_color_alt: ([3]u8)? = null,
    /// Draw the diff over a transparent background (a mask).
    pub diff_mask: bool = false,
    /// Whether to blend semi-transparent pixels against a checkerboard pattern (true)
    /// or plain white (false) when comparing.
    pub checkerboard: bool = true,
    /// If non-null, return the maximum number of diff pixels found in any N x N sliding
    /// window instead of the total diff count.
    pub window_size: usize? = null,
    /// One byte per pixel (width * height); pixels with a non-zero value are skipped.
    pub ignore_mask: ([]const u8)? = null,
}

// sRGB [0..255] -> linear [0..1] lookup table (padded with a 257th entry for interpolation)
let LIN: [257]f64 = undefined;

// premultiplied LMS matrix contributions for opaque sRGB byte values
let L_R: [256]f64 = undefined;
let L_G: [256]f64 = undefined;
let L_B: [256]f64 = undefined;
let M_R: [256]f64 = undefined;
let M_G: [256]f64 = undefined;
let M_B: [256]f64 = undefined;
let S_R: [256]f64 = undefined;
let S_G: [256]f64 = undefined;
let S_B: [256]f64 = undefined;

// cube root over [0..1] via lookup table with linear interpolation
const CBRT_N: usize = 4096;
const CBRT_N_F: f64 = 4096.0;
const CBRT_EXACT: usize = 8;
let CBRT: [CBRT_N + 2]f64 = undefined;

// direct-mapped cache for opaque RGB -> cube-rooted LMS values and toe-corrected OKLab lightness
const OKLAB_CACHE_BITS: u5 = 12;
const OKLAB_CACHE_SHIFT: u5 = 20;
const OKLAB_CACHE_SIZE: usize = 4096;
let OKLAB_CACHE_KEYS: [OKLAB_CACHE_SIZE]u32 = undefined;
let OKLAB_CACHE_VALUES: [OKLAB_CACHE_SIZE * 4]f64 = undefined;

const TOE_K1: f64 = 0.206;
const TOE_K2: f64 = 0.03;
const TOE_K3: f64 = (1.0 + TOE_K1) / (1.0 + TOE_K2);

let tables_initialized: bool = false;

fn ensureTables() {
    if (tables_initialized) return;

    for (i of 0..256) {
        const c = @as(f64, @floatFromInt(i)) / 255.0;
        LIN[i] = if (c <= 0.04045) c / 12.92 else std.math.pow(f64, (c + 0.055) / 1.055, 2.4);
    }
    LIN[256] = LIN[255];

    for (i of 0..256) {
        const lr = LIN[i];
        L_R[i] = 0.4122214708 * lr;
        M_R[i] = 0.2119034982 * lr;
        S_R[i] = 0.0883024619 * lr;
        L_G[i] = 0.5363325363 * lr;
        M_G[i] = 0.6806995451 * lr;
        S_G[i] = 0.2817188376 * lr;
        L_B[i] = 0.0514459929 * lr;
        M_B[i] = 0.1073969566 * lr;
        S_B[i] = 0.6299787005 * lr;
    }

    for (i of 0..(CBRT_N + 2)) {
        CBRT[i] = std.math.cbrt(@as(f64, @floatFromInt(i)) / CBRT_N_F);
    }

    @memset(&OKLAB_CACHE_KEYS, 0);
    @memset(&OKLAB_CACHE_VALUES, 0.0);
    tables_initialized = true;
}

/// Compare two equally sized RGBA images, pixel by pixel.
/// Returns the number of mismatched pixels (or the maximum per-window count when `options.window_size` is set).
pub fn pixelmatch(
    allocator: std.mem.Allocator,
    img1: []const u8,
    img2: []const u8,
    output: ([]u8)?,
    width: usize,
    height: usize,
    options: Options,
): PixelmatchError!usize {
    if (img1.len != img2.len) {
        return error.ImageSizesMismatch;
    }
    if (out := output) {
        if (out.len != img1.len) return error.ImageSizesMismatch;
    }

    const len = width * height;
    if (img1.len != len * 4) {
        return error.InvalidImageDataSize;
    }

    if (im := options.ignore_mask) {
        if (im.len != len) return error.InvalidIgnoreMaskSize;
    }

    ensureTables();

    // check if images are identical
    let identical = true;
    for (i of 0..len) {
        const pos = i * 4;
        let ignored = false;
        if (im := options.ignore_mask) { ignored = im[i] != 0; }
        if (!ignored && readU32(img1, pos) != readU32(img2, pos)) {
            identical = false;
            break;
        }
    }
    if (identical) {
        // fast path if identical
        if (out := output) {
            if (!options.diff_mask) {
                for (i of 0..len) {
                    drawGrayPixel(out, i * 4, img1, options.alpha);
                }
            }
        }
        return 0;
    }

    const aa_r = options.aa_color[0];
    const aa_g = options.aa_color[1];
    const aa_b = options.aa_color[2];
    const diff_r = options.diff_color[0];
    const diff_g = options.diff_color[1];
    const diff_b = options.diff_color[2];
    const alt_color = options.diff_color_alt orelse options.diff_color;
    const alt_r = alt_color[0];
    const alt_g = alt_color[1];
    const alt_b = alt_color[2];
    let diff: usize = 0;

    // per-pixel diff mask, only allocated when window_size is set (keeps the
    // default path allocation-free): 0 same/ignored, 1 diff, 2 excluded AA.
    // diff pixels are given odd values so the window scan can count them
    // branchlessly with `& 1`.
    let mask_opt: ([]u8)? = null;
    if (options.window_size != null) {
        let m = try unsafe { allocator.alloc(u8, len) };
        @memset(m, 0);
        mask_opt = m;
    }
    defer {
        if (m := mask_opt) unsafe { allocator.free(m); }
    }

    // first/last row containing a counted diff, to bound the windowed post-pass
    let first_diff_y: usize? = null;
    let last_diff_y: usize = 0;

    // compare each pixel of one image against the other one
    for (i of 0..len) {
        const pos = i * 4;
        let ignored = false;
        if (im := options.ignore_mask) { ignored = im[i] != 0; }
        const same_px = readU32(img1, pos) == readU32(img2, pos);
        // whether the HyAB OKLab distance exceeds the threshold: 0 if not, +-1 if yes (negative if img2 pixel is darker)
        const delta: i8 = if (same_px || ignored)
            0
        else
            colorDelta(img1, img2, pos, options.checkerboard, options.threshold);

        // the color difference is above the threshold
        if (delta != 0) {
            const x = i % width;
            const y = i / width;
            // check it's a real rendering difference or just anti-aliasing
            const is_excluded_aa = !options.include_aa &&
                (antialiased(img1, x, y, width, height, img1, img2) ||
                    antialiased(img2, x, y, width, height, img2, img1));
            if (is_excluded_aa) {
                // one of the pixels is anti-aliasing; draw as yellow and do not count as difference
                // note that we do not include such pixels in a mask
                if (out := output) {
                    if (!options.diff_mask) drawPixel(out, pos, aa_r, aa_g, aa_b);
                }
                if (mask_opt != null) {
                    mask_opt.?[i] = 2;
                }
            } else {
                // found substantial difference not caused by anti-aliasing; draw it as such
                if (out := output) {
                    if (delta < 0) {
                        drawPixel(out, pos, alt_r, alt_g, alt_b);
                    } else {
                        drawPixel(out, pos, diff_r, diff_g, diff_b);
                    }
                }
                if (mask_opt != null) {
                    mask_opt.?[i] = 1;
                    if (first_diff_y == null) first_diff_y = y;
                    last_diff_y = y;
                }
                diff += 1;
            }
        } else if (out := output) {
            if (!options.diff_mask) {
                // pixels are similar; draw background as grayscale image blended with white
                drawGrayPixel(out, pos, img1, options.alpha);
            }
        }
    }

    // return the number of different pixels (no windowed post-pass needed if there are none)
    const ws = options.window_size orelse return diff;
    const mask = mask_opt orelse return diff;
    if (diff == 0) return 0;

    return maxWindowDiff(allocator, mask, width, height, ws, first_diff_y.?, last_diff_y) catch return PixelmatchError.OutOfMemory;
}

fn maxWindowDiff(
    allocator: std.mem.Allocator,
    mask: []const u8,
    width: usize,
    height: usize,
    window_size: usize,
    first_diff_y: usize,
    last_diff_y: usize,
): !usize {
    // windowed mode: return the maximum number of diff pixels (state 1) over all N x N sliding
    // windows, N clamped to [1, min(width, height)]
    const min_dim = @min(width, height);
    const n = @min(@max(window_size, 1), min_dim);

    // col_sum[x] counts diff pixels in column x over the last n rows; maintained incrementally (add
    // entering row, subtract leaving row), which is why the full mask has to be kept around. diff
    // pixels are odd (`& 1`), AA/same even.
    let col_sum = try unsafe { allocator.alloc(usize, width) };
    defer { unsafe { allocator.free(col_sum); } }
    @memset(col_sum, 0);

    let max_count: usize = 0;
    // running total of all column sums = diff pixels in the current n-row band;
    // an upper bound for any single window, so bands that can't beat max_count skip
    // the horizontal scan entirely (most bands are sparse or empty)
    let band_total: usize = 0;

    // only rows in [first_diff_y, last_diff_y] hold diffs, so col_sum is zero before the
    // first and drained after a leaving row passes the last — bound the scan to the
    // bands that can be nonzero
    const y_end = @min(height - 1, last_diff_y + n - 1);

    let y = first_diff_y;
    while (y <= y_end) {
        const row_start = y * width;
        // update column sums: add the entering row, subtract the leaving row
        if (y >= n) {
            const leaving_start = (y - n) * width;
            for (x of 0..width) {
                const enter: usize = mask[row_start + x] & 1;
                const leave: usize = mask[leaving_start + x] & 1;
                col_sum[x] = col_sum[x] + enter - leave;
                band_total = band_total + enter - leave;
            }
        } else {
            for (x of 0..width) {
                const e: usize = mask[row_start + x] & 1;
                col_sum[x] += e;
                band_total += e;
            }
            // only scan windows that are fully inside vertically
            if (y < n - 1) {
                y += 1;
                continue;
            }
        }

        // no window in this band can exceed the total diff count it contains
        if (band_total <= max_count) {
            y += 1;
            continue;
        }

        // horizontal running sum over col_sum yields every window sum in this band;
        // prime the first n-1 columns, then slide with no per-iteration bounds checks
        let window_sum: usize = 0;
        for (x of 0..(n - 1)) {
            window_sum += col_sum[x];
        }
        for (x of (n - 1)..width) {
            window_sum += col_sum[x];
            if (window_sum > max_count) max_count = window_sum;
            window_sum -= col_sum[x + 1 - n];
        }
        y += 1;
    }

    return max_count;
}

inline fn readU32(img: []const u8, pos: usize): u32 {
    return @as(u32, img[pos]) |
        (@as(u32, img[pos + 1]) << 8) |
        (@as(u32, img[pos + 2]) << 16) |
        (@as(u32, img[pos + 3]) << 24);
}

/// Check if a pixel is likely a part of anti-aliasing;
/// based on "Anti-aliased Pixel and Intensity Slope Detector" paper by V. Vysniauskas, 2009.
fn antialiased(
    img: []const u8,
    x1: usize,
    y1: usize,
    width: usize,
    height: usize,
    a_img: []const u8,
    b_img: []const u8,
): bool {
    const x0 = if (x1 > 0) x1 - 1 else 0;
    const y0 = if (y1 > 0) y1 - 1 else 0;
    const x2 = if (x1 + 1 < width) x1 + 1 else width - 1;
    const y2 = if (y1 + 1 < height) y1 + 1 else height - 1;
    const pos4 = (y1 * width + x1) * 4;
    // cache the center pixel's RGBA once instead of re-reading it on every neighbor comparison
    const cr = img[pos4];
    const cg = img[pos4 + 1];
    const cb = img[pos4 + 2];
    const ca = img[pos4 + 3];
    let zeroes: usize = if (x1 == x0 || x1 == x2 || y1 == y0 || y1 == y2) 1 else 0;
    let min_delta: f64 = 0.0;
    let max_delta: f64 = 0.0;
    let min_x: usize = 0;
    let min_y: usize = 0;
    let max_x: usize = 0;
    let max_y: usize = 0;

    // go through 8 adjacent pixels
    const row_step = width * 4;
    let x = x0;
    while (x <= x2) {
        let m = (y0 * width + x) * 4;
        let y = y0;
        while (y <= y2) {
            if (x != x1 || y != y1) {
                // brightness delta between the center pixel and adjacent one
                const delta = brightnessDelta(img, m, cr, cg, cb, ca);

                // count the number of equal, darker and brighter adjacent pixels
                if (delta == 0.0) {
                    zeroes += 1;
                    // if found more than 2 equal siblings, it's definitely not anti-aliasing
                    if (zeroes > 2) return false;
                } else if (delta < min_delta) {
                    // remember the darkest pixel
                    min_delta = delta;
                    min_x = x;
                    min_y = y;
                } else if (delta > max_delta) {
                    // remember the brightest pixel
                    max_delta = delta;
                    max_x = x;
                    max_y = y;
                }
            }
            y += 1;
            m += row_step;
        }
        x += 1;
    }

    // if there are no both darker and brighter pixels among siblings, it's not anti-aliasing
    if (min_delta == 0.0 || max_delta == 0.0) return false;

    // if either the darkest or the brightest pixel has 3+ equal siblings in both images
    // (definitely not anti-aliased), this pixel is anti-aliased
    return (hasManySiblings(a_img, min_x, min_y, width, height) && hasManySiblings(b_img, min_x, min_y, width, height)) ||
        (hasManySiblings(a_img, max_x, max_y, width, height) && hasManySiblings(b_img, max_x, max_y, width, height));
}

/// Check if a pixel has 3+ adjacent pixels of the same color.
fn hasManySiblings(img: []const u8, x1: usize, y1: usize, width: usize, height: usize): bool {
    const pos1 = y1 * width + x1;
    const val = readU32(img, pos1 * 4);

    if (x1 > 0 && x1 + 1 < width && y1 > 0 && y1 + 1 < height) {
        let count: usize = 0;
        if (val == readU32(img, (pos1 - width - 1) * 4)) count += 1;
        if (val == readU32(img, (pos1 - 1) * 4)) count += 1;
        if (val == readU32(img, (pos1 + width - 1) * 4)) count += 1;
        if (val == readU32(img, (pos1 - width) * 4)) count += 1;
        if (val == readU32(img, (pos1 + width) * 4)) count += 1;
        if (val == readU32(img, (pos1 - width + 1) * 4)) count += 1;
        if (val == readU32(img, (pos1 + 1) * 4)) count += 1;
        if (val == readU32(img, (pos1 + width + 1) * 4)) count += 1;
        return count > 2;
    }

    const x0 = if (x1 > 0) x1 - 1 else 0;
    const y0 = if (y1 > 0) y1 - 1 else 0;
    const x2 = if (x1 + 1 < width) x1 + 1 else width - 1;
    const y2 = if (y1 + 1 < height) y1 + 1 else height - 1;
    let zeroes: usize = if (x1 == x0 || x1 == x2 || y1 == y0 || y1 == y2) 1 else 0;

    // go through 8 adjacent pixels
    let x = x0;
    while (x <= x2) {
        let pos = y0 * width + x;
        let y = y0;
        while (y <= y2) {
            if (x != x1 || y != y1) {
                if (val == readU32(img, pos * 4)) {
                    zeroes += 1;
                    if (zeroes > 2) return true;
                }
            }
            y += 1;
            pos += width;
        }
        x += 1;
    }
    return false;
}

// sRGB->linear for a fractional [0..255] channel value via linear interpolation of LIN
fn linLUT(x: f64): f64 {
    const i: usize = @intFromFloat(x);
    return LIN[i] + (LIN[i + 1] - LIN[i]) * (x - @as(f64, @floatFromInt(i)));
}

fn cbrtLUT(x: f64): f64 {
    const t = x * CBRT_N_F;
    const i: usize = @intFromFloat(t);
    // cbrt curves hardest right above zero, where linear interpolation between samples is off by
    // up to 50%; that lands on near-black pixels, whose differences it then wildly over-weights
    if (i < CBRT_EXACT) return std.math.cbrt(x);
    return CBRT[i] + (CBRT[i + 1] - CBRT[i]) * (t - @as(f64, @floatFromInt(i)));
}

/// Calculate the perceptual color difference between two pixels using the OKLab color space
/// with the HyAB metric and toe-corrected OKLab lightness.
/// Returns 0 if below the threshold, otherwise +-1 (negative if the img2 pixel is darker).
fn colorDelta(img1: []const u8, img2: []const u8, k: usize, checkerboard: bool, max_delta: f64): i8 {
    const r1 = img1[k];
    const g1 = img1[k + 1];
    const b1 = img1[k + 2];
    const a1 = img1[k + 3];
    const r2 = img2[k];
    const g2 = img2[k + 1];
    const b2 = img2[k + 2];
    const a2 = img2[k + 3];

    if (a1 == 255 && a2 == 255) {
        // fast path for opaque colors
        return colorDeltaOpaque(r1, g1, b1, r2, g2, b2, max_delta);
    }

    return colorDeltaTransparent(r1, g1, b1, a1, r2, g2, b2, a2, k, checkerboard, max_delta);
}

fn colorDeltaOpaque(r1: u8, g1: u8, b1: u8, r2: u8, g2: u8, b2: u8, max_delta: f64): i8 {
    const key1: u32 = (@as(u32, r1) << 16) | (@as(u32, g1) << 8) | @as(u32, b1);
    const slot1: usize = @intCast((key1 *% 0x9e3779b1) >> OKLAB_CACHE_SHIFT);
    const stored1 = key1 + 1;
    const offset1 = slot1 * 4;
    let l1: f64 = undefined;
    let m1: f64 = undefined;
    let s1: f64 = undefined;
    let lr1: f64 = undefined;
    if (OKLAB_CACHE_KEYS[slot1] == stored1) {
        l1 = OKLAB_CACHE_VALUES[offset1];
        m1 = OKLAB_CACHE_VALUES[offset1 + 1];
        s1 = OKLAB_CACHE_VALUES[offset1 + 2];
        lr1 = OKLAB_CACHE_VALUES[offset1 + 3];
    } else {
        l1 = cbrtLUT(L_R[r1] + L_G[g1] + L_B[b1]);
        m1 = cbrtLUT(M_R[r1] + M_G[g1] + M_B[b1]);
        s1 = cbrtLUT(S_R[r1] + S_G[g1] + S_B[b1]);
        lr1 = lightness(l1, m1, s1);
        OKLAB_CACHE_KEYS[slot1] = stored1;
        OKLAB_CACHE_VALUES[offset1] = l1;
        OKLAB_CACHE_VALUES[offset1 + 1] = m1;
        OKLAB_CACHE_VALUES[offset1 + 2] = s1;
        OKLAB_CACHE_VALUES[offset1 + 3] = lr1;
    }

    const key2: u32 = (@as(u32, r2) << 16) | (@as(u32, g2) << 8) | @as(u32, b2);
    const slot2: usize = @intCast((key2 *% 0x9e3779b1) >> OKLAB_CACHE_SHIFT);
    const stored2 = key2 + 1;
    const offset2 = slot2 * 4;
    let l2: f64 = undefined;
    let m2: f64 = undefined;
    let s2: f64 = undefined;
    let lr2: f64 = undefined;
    if (OKLAB_CACHE_KEYS[slot2] == stored2) {
        l2 = OKLAB_CACHE_VALUES[offset2];
        m2 = OKLAB_CACHE_VALUES[offset2 + 1];
        s2 = OKLAB_CACHE_VALUES[offset2 + 2];
        lr2 = OKLAB_CACHE_VALUES[offset2 + 3];
    } else {
        l2 = cbrtLUT(L_R[r2] + L_G[g2] + L_B[b2]);
        m2 = cbrtLUT(M_R[r2] + M_G[g2] + M_B[b2]);
        s2 = cbrtLUT(S_R[r2] + S_G[g2] + S_B[b2]);
        lr2 = lightness(l2, m2, s2);
        OKLAB_CACHE_KEYS[slot2] = stored2;
        OKLAB_CACHE_VALUES[offset2] = l2;
        OKLAB_CACHE_VALUES[offset2 + 1] = m2;
        OKLAB_CACHE_VALUES[offset2 + 2] = s2;
        OKLAB_CACHE_VALUES[offset2 + 3] = lr2;
    }

    return oklabHyabDelta(lr1 - lr2, l1 - l2, m1 - m2, s1 - s2, max_delta);
}

fn colorDeltaTransparent(
    r1_u: u8,
    g1_u: u8,
    b1_u: u8,
    a1_u: u8,
    r2_u: u8,
    g2_u: u8,
    b2_u: u8,
    a2_u: u8,
    k: usize,
    checkerboard: bool,
    max_delta: f64,
): i8 {
    // blend pixels with background
    let rb: f64 = 255.0;
    let gb: f64 = 255.0;
    let bb: f64 = 255.0;
    if (checkerboard) {
        // pick one of 8 dark/light background colors per pixel from the top 3 bits of a Fibonacci
        // hash of its index (uniform and independent per channel)
        const pix_idx: u32 = @truncate(k >> 2);
        const h: u32 = pix_idx *% 0x9e3779b1;
        rb = @as(f64, @floatFromInt(48 + 159 * (h >> 31)));
        gb = @as(f64, @floatFromInt(48 + 159 * ((h >> 30) & 1)));
        bb = @as(f64, @floatFromInt(48 + 159 * ((h >> 29) & 1)));
    }
    const a1: f64 = @floatFromInt(a1_u);
    const a2: f64 = @floatFromInt(a2_u);
    // blended channel values are fractional, so interpolate the sRGB->linear LUT
    const r1 = (@as(f64, @floatFromInt(r1_u)) * a1 + rb * (255.0 - a1)) / 255.0;
    const g1 = (@as(f64, @floatFromInt(g1_u)) * a1 + gb * (255.0 - a1)) / 255.0;
    const b1 = (@as(f64, @floatFromInt(b1_u)) * a1 + bb * (255.0 - a1)) / 255.0;
    const r2 = (@as(f64, @floatFromInt(r2_u)) * a2 + rb * (255.0 - a2)) / 255.0;
    const g2 = (@as(f64, @floatFromInt(g2_u)) * a2 + gb * (255.0 - a2)) / 255.0;
    const b2 = (@as(f64, @floatFromInt(b2_u)) * a2 + bb * (255.0 - a2)) / 255.0;

    const lr1 = linLUT(r1);
    const lg1 = linLUT(g1);
    const lb1 = linLUT(b1);
    const lr2 = linLUT(r2);
    const lg2 = linLUT(g2);
    const lb2 = linLUT(b2);

    const l1 = cbrtLUT(0.4122214708 * lr1 + 0.5363325363 * lg1 + 0.0514459929 * lb1);
    const m1 = cbrtLUT(0.2119034982 * lr1 + 0.6806995451 * lg1 + 0.1073969566 * lb1);
    const s1 = cbrtLUT(0.0883024619 * lr1 + 0.2817188376 * lg1 + 0.6299787005 * lb1);
    const l2 = cbrtLUT(0.4122214708 * lr2 + 0.5363325363 * lg2 + 0.0514459929 * lb2);
    const m2 = cbrtLUT(0.2119034982 * lr2 + 0.6806995451 * lg2 + 0.1073969566 * lb2);
    const s2 = cbrtLUT(0.0883024619 * lr2 + 0.2817188376 * lg2 + 0.6299787005 * lb2);
    const Lr1 = lightness(l1, m1, s1);
    const Lr2 = lightness(l2, m2, s2);

    return oklabHyabDelta(Lr1 - Lr2, l1 - l2, m1 - m2, s1 - s2, max_delta);
}

fn oklabHyabDelta(dLr: f64, dl: f64, dm: f64, ds: f64, max_delta: f64): i8 {
    // HyAB distance = |dLr| + sqrt(da^2 + db^2); compare against max_delta without the sqrt:
    // it stays below the threshold iff |dLr| <= max_delta and da^2 + db^2 <= (max_delta - |dLr|)^2
    const rest = max_delta - @abs(dLr);
    if (rest >= 0.0) {
        const da = 1.9779984951 * dl - 2.4285922050 * dm + 0.4505937099 * ds;
        const db = 0.0259040371 * dl + 0.7827717662 * dm - 0.8086757660 * ds;
        if (da * da + db * db <= rest * rest) return 0;
    }

    // encode whether the pixel lightens or darkens in the sign
    return if (dLr > 0.0) -1 else 1;
}

/// Toe-corrected OKLab lightness (Lr) from cube-rooted LMS values.
fn lightness(l: f64, m: f64, s: f64): f64 {
    const L = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s;
    const x = TOE_K3 * L - TOE_K1;
    return 0.5 * (x + @sqrt(x * x + 4.0 * TOE_K2 * TOE_K3 * L));
}

/// Specialized brightness-only color delta for the anti-aliasing detector,
/// with the center pixel's RGBA hoisted out of the neighbor loop.
fn brightnessDelta(img: []const u8, m: usize, r1_u: u8, g1_u: u8, b1_u: u8, a1_u: u8): f64 {
    const r2_u = img[m];
    const g2_u = img[m + 1];
    const b2_u = img[m + 2];
    const a2_u = img[m + 3];

    if (r1_u == r2_u && g1_u == g2_u && b1_u == b2_u && a1_u == a2_u) return 0.0;

    const r1: f64 = @floatFromInt(r1_u);
    const g1: f64 = @floatFromInt(g1_u);
    const b1: f64 = @floatFromInt(b1_u);
    const a1: f64 = @floatFromInt(a1_u);
    const r2: f64 = @floatFromInt(r2_u);
    const g2: f64 = @floatFromInt(g2_u);
    const b2: f64 = @floatFromInt(b2_u);
    const a2: f64 = @floatFromInt(a2_u);
    const da = a1 - a2;

    if (a1_u < 255 || a2_u < 255) {
        const dr = (r1 * a1 - r2 * a2 - 255.0 * da) / 255.0;
        const dg = (g1 * a1 - g2 * a2 - 255.0 * da) / 255.0;
        const db = (b1 * a1 - b2 * a2 - 255.0 * da) / 255.0;
        const d = dr * 0.29889531 + dg * 0.58662247 + db * 0.11448223;
        return if (d == 0.0 && da != 0.0) da / 2.0 else d;
    }

    return (r1 - r2) * 0.29889531 + (g1 - g2) * 0.58662247 + (b1 - b2) * 0.11448223;
}

fn drawPixel(output: []u8, pos: usize, r: u8, g: u8, b: u8) {
    output[pos] = r;
    output[pos + 1] = g;
    output[pos + 2] = b;
    output[pos + 3] = 255;
}

fn drawGrayPixel(output: []u8, i: usize, img: []const u8, alpha: f64) {
    const r: f64 = @floatFromInt(img[i]);
    const g: f64 = @floatFromInt(img[i + 1]);
    const b: f64 = @floatFromInt(img[i + 2]);
    const a: f64 = @floatFromInt(img[i + 3]);
    const raw = 255.0 + (r * 0.29889531 + g * 0.58662247 + b * 0.11448223 - 255.0) * alpha * a / 255.0;
    const clamped = @max(0.0, @min(255.0, raw));
    const val: u8 = @intFromFloat(clamped);
    drawPixel(output, i, val, val, val);
}
