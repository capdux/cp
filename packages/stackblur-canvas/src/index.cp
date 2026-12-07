// Source: npm/stackblur-canvas@3.0.1 (https://github.com/flozz/StackBlur, MIT) | Upstream LOC: 716 -> CP LOC: 808 (112.8%)
const std = @import("std");

/// Multiplication lookup table for StackBlur radius 0..254.
pub const mulTable: [255]u64 = [
    512, 512, 456, 512, 328, 456, 335, 512, 405, 328, 271, 456, 388, 335, 292,
    512, 454, 405, 364, 328, 298, 271, 496, 456, 420, 388, 360, 335, 312, 292,
    273, 512, 482, 454, 428, 405, 383, 364, 345, 328, 312, 298, 284, 271, 259,
    496, 475, 456, 437, 420, 404, 388, 374, 360, 347, 335, 323, 312, 302, 292,
    282, 273, 265, 512, 497, 482, 468, 454, 441, 428, 417, 405, 394, 383, 373,
    364, 354, 345, 337, 328, 320, 312, 305, 298, 291, 284, 278, 271, 265, 259,
    507, 496, 485, 475, 465, 456, 446, 437, 428, 420, 412, 404, 396, 388, 381,
    374, 367, 360, 354, 347, 341, 335, 329, 323, 318, 312, 307, 302, 297, 292,
    287, 282, 278, 273, 269, 265, 261, 512, 505, 497, 489, 482, 475, 468, 461,
    454, 447, 441, 435, 428, 422, 417, 411, 405, 399, 394, 389, 383, 378, 373,
    368, 364, 359, 354, 350, 345, 341, 337, 332, 328, 324, 320, 316, 312, 309,
    305, 301, 298, 294, 291, 287, 284, 281, 278, 274, 271, 268, 265, 262, 259,
    257, 507, 501, 496, 491, 485, 480, 475, 470, 465, 460, 456, 451, 446, 442,
    437, 433, 428, 424, 420, 416, 412, 408, 404, 400, 396, 392, 388, 385, 381,
    377, 374, 370, 367, 363, 360, 357, 354, 350, 347, 344, 341, 338, 335, 332,
    329, 326, 323, 320, 318, 315, 312, 310, 307, 304, 302, 299, 297, 294, 292,
    289, 287, 285, 282, 280, 278, 275, 273, 271, 269, 267, 265, 263, 261, 259,
];

/// Right-shift lookup table for StackBlur radius 0..254.
pub const shgTable: [255]u6 = [
    9,  11, 12, 13, 13, 14, 14, 15, 15, 15, 15, 16, 16, 16, 16, 17,
    17, 17, 17, 17, 17, 17, 18, 18, 18, 18, 18, 18, 18, 18, 18, 19,
    19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 20, 20, 20,
    20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 21,
    21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21,
    21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 22, 22, 22, 22, 22, 22,
    22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22,
    22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24,
    24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24,
    24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24,
    24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24,
    24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24,
];

pub error StackBlurError {
    InvalidDimensions,
    OutOfBounds,
}

/// Circular stack node matching upstream `BlurStack`.
pub struct BlurStack {
    r: u64 = 0,
    g: u64 = 0,
    b: u64 = 0,
    a: u64 = 0,
    next: usize = 0,
}

/// RGBA pixel buffer mirroring browser `ImageData`.
pub struct ImageData {
    width: usize,
    height: usize,
    data: []u8,

    pub static fn init(alloc: std.mem.Allocator, width: usize, height: usize) -> !ImageData {
        const data = try alloc.alloc(u8, width * height * 4);
        @memset(data, 0);
        return ImageData{ width: width, height: height, data: data };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.data);
    }
}

/// Image source mirroring `HTMLImageElement` / `ImageBitmap`.
pub struct ImageSource {
    naturalWidth: usize,
    naturalHeight: usize,
    offsetWidth: usize = 0,
    offsetHeight: usize = 0,
    data: []const u8,
}

/// In-memory 2D RGBA canvas mirroring `HTMLCanvasElement` + `CanvasRenderingContext2D`.
pub struct Canvas {
    alloc: std.mem.Allocator,
    width: usize,
    height: usize,
    styleWidth: usize = 0,
    styleHeight: usize = 0,
    data: []u8,

    pub static fn init(alloc: std.mem.Allocator, width: usize, height: usize) -> !Canvas {
        const data = try alloc.alloc(u8, width * height * 4);
        @memset(data, 0);
        return Canvas{
            alloc: alloc,
            width: width,
            height: height,
            styleWidth: width,
            styleHeight: height,
            data: data,
        };
    }

    pub fn deinit(*_) {
        _.alloc.free(_.data);
    }

    pub fn resize(*_, width: usize, height: usize, skipStyles: bool) -> !void {
        if (!skipStyles) {
            _.styleWidth = width;
            _.styleHeight = height;
        }
        if (width != _.width or height != _.height) {
            _.alloc.free(_.data);
            _.data = try _.alloc.alloc(u8, width * height * 4);
            @memset(_.data, 0);
            _.width = width;
            _.height = height;
        }
    }

    pub fn clearRect(*_, x: usize, y: usize, w: usize, h: usize) {
        const endY = @min(y + h, _.height);
        const endX = @min(x + w, _.width);
        for (row of y..endY) {
            for (col of x..endX) {
                const idx = (row * _.width + col) * 4;
                _.data[idx] = 0;
                _.data[idx + 1] = 0;
                _.data[idx + 2] = 0;
                _.data[idx + 3] = 0;
            }
        }
    }

    pub fn drawImage(*_, src: ImageSource, dstW: usize, dstH: usize) {
        if (src.naturalWidth == 0 or src.naturalHeight == 0 or dstW == 0 or dstH == 0) return;
        const maxY = @min(dstH, _.height);
        const maxX = @min(dstW, _.width);
        for (y of 0..maxY) {
            const sy = (y * src.naturalHeight) / dstH;
            for (x of 0..maxX) {
                const sx = (x * src.naturalWidth) / dstW;
                const si = (sy * src.naturalWidth + sx) * 4;
                const di = (y * _.width + x) * 4;
                if (si + 3 < src.data.len and di + 3 < _.data.len) {
                    _.data[di] = src.data[si];
                    _.data[di + 1] = src.data[si + 1];
                    _.data[di + 2] = src.data[si + 2];
                    _.data[di + 3] = src.data[si + 3];
                }
            }
        }
    }

    pub fn getImageData(topX: usize, topY: usize, width: usize, height: usize) -> !ImageData {
        if (width == 0 or height == 0) return StackBlurError.InvalidDimensions;
        if (topX + width > _.width or topY + height > _.height) return StackBlurError.OutOfBounds;
        let out = try ImageData.init(_.alloc, width, height);
        for (y of 0..height) {
            const srcStart = ((topY + y) * _.width + topX) * 4;
            const dstStart = (y * width) * 4;
            const rowBytes = width * 4;
            @memcpy(out.data[dstStart .. dstStart + rowBytes], _.data[srcStart .. srcStart + rowBytes]);
        }
        return out;
    }

    pub fn putImageData(*_, imgData: ImageData, topX: usize, topY: usize) {
        const copyH = @min(imgData.height, if (topY < _.height) _.height - topY else 0);
        const copyW = @min(imgData.width, if (topX < _.width) _.width - topX else 0);
        for (y of 0..copyH) {
            const srcStart = (y * imgData.width) * 4;
            const dstStart = ((topY + y) * _.width + topX) * 4;
            const rowBytes = copyW * 4;
            @memcpy(_.data[dstStart .. dstStart + rowBytes], imgData.data[srcStart .. srcStart + rowBytes]);
        }
    }
}

fn clampU8Int(v: u64) -> u8 {
    return if (v >= 255) 255 else @intCast(v);
}

fn clampU8Float(v: f64) -> u8 {
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return @intFromFloat(@round(v));
}

fn normalizeRadius(radius: f64) -> usize? {
    if (std.math.isNan(radius) or radius < 1.0) return null;
    const truncated: i64 = @intFromFloat(@trunc(radius));
    if (truncated < 1) return null;
    const clamped: usize = @min(@as(usize, @intCast(truncated)), 254);
    return clamped;
}

fn initBlurRing(stacks: *[512]BlurStack, div: usize) {
    for (i of 0..div) {
        stacks[i] = BlurStack{
            r: 0,
            g: 0,
            b: 0,
            a: 0,
            next: if (i + 1 < div) i + 1 else 0,
        };
    }
}

/// Blurs an `ImageSource` onto a `Canvas`.
pub fn processImage(
    img: ImageSource,
    canvas: *Canvas,
    radius: f64,
    blurAlphaChannel: bool,
    useOffset: bool,
    skipStyles: bool,
) -> !void {
    if (img.naturalWidth == 0 or img.naturalHeight == 0) return;
    const w = if (useOffset and img.offsetWidth > 0) img.offsetWidth else img.naturalWidth;
    const h = if (useOffset and img.offsetHeight > 0) img.offsetHeight else img.naturalHeight;

    try canvas.resize(w, h, skipStyles);
    canvas.clearRect(0, 0, w, h);
    canvas.drawImage(img, w, h);

    if (normalizeRadius(radius) == null) return;

    if (blurAlphaChannel) {
        try processCanvasRGBA(canvas, 0, 0, w, h, radius);
    } else {
        try processCanvasRGB(canvas, 0, 0, w, h, radius);
    }
}

/// Blurs a rectangular region of a `Canvas` including its alpha channel.
pub fn processCanvasRGBA(
    canvas: *Canvas,
    topX: usize,
    topY: usize,
    width: usize,
    height: usize,
    radius: f64,
) -> !void {
    const rad = normalizeRadius(radius) orelse return;
    let imgData = try canvas.getImageData(topX, topY, width, height);
    defer imgData.deinit(canvas.alloc);

    * = processImageDataRGBA(&imgData, topX, topY, width, height, @floatFromInt(rad));
    canvas.putImageData(imgData, topX, topY);
}

/// Blurs an `ImageData` buffer in-place including the alpha channel.
pub fn processImageDataRGBA(
    imageData: *ImageData,
    topX: usize,
    topY: usize,
    width: usize,
    height: usize,
    radius: f64,
) -> *ImageData {
    * = topX;
    * = topY;
    const rad = normalizeRadius(radius) orelse return imageData;
    if (width == 0 or height == 0) return imageData;

    let pixels = imageData.data;
    if (pixels.len < width * height * 4) return imageData;

    const div = (2 * rad) + 1;
    const widthMinus1 = width - 1;
    const heightMinus1 = height - 1;
    const radiusPlus1 = rad + 1;
    const sumFactor: u64 = @intCast((radiusPlus1 * (radiusPlus1 + 1)) / 2);

    let stacks: [512]BlurStack = undefined;
    initBlurRing(&stacks, div);
    const stackStart: usize = 0;
    const stackEnd: usize = radiusPlus1;

    const mulSum = mulTable[rad];
    const shgSum = shgTable[rad];

    let yw: usize = 0;
    let yi: usize = 0;

    for (y of 0..height) {
        * = y;
        let stack = stackStart;

        const pr: u64 = pixels[yi];
        const pg: u64 = pixels[yi + 1];
        const pb: u64 = pixels[yi + 2];
        const pa: u64 = pixels[yi + 3];

        for (i of 0..radiusPlus1) {
            * = i;
            stacks[stack].r = pr;
            stacks[stack].g = pg;
            stacks[stack].b = pb;
            stacks[stack].a = pa;
            stack = stacks[stack].next;
        }

        let rInSum: u64 = 0;
        let gInSum: u64 = 0;
        let bInSum: u64 = 0;
        let aInSum: u64 = 0;
        let rOutSum: u64 = @as(u64, @intCast(radiusPlus1)) * pr;
        let gOutSum: u64 = @as(u64, @intCast(radiusPlus1)) * pg;
        let bOutSum: u64 = @as(u64, @intCast(radiusPlus1)) * pb;
        let aOutSum: u64 = @as(u64, @intCast(radiusPlus1)) * pa;
        let rSum: u64 = sumFactor * pr;
        let gSum: u64 = sumFactor * pg;
        let bSum: u64 = sumFactor * pb;
        let aSum: u64 = sumFactor * pa;

        for (i of 1..radiusPlus1) {
            const p = yi + (@min(widthMinus1, i) << 2);
            const r: u64 = pixels[p];
            const g: u64 = pixels[p + 1];
            const b: u64 = pixels[p + 2];
            const a: u64 = pixels[p + 3];

            const rbs: u64 = @intCast(radiusPlus1 - i);
            stacks[stack].r = r;
            stacks[stack].g = g;
            stacks[stack].b = b;
            stacks[stack].a = a;

            rSum += r * rbs;
            gSum += g * rbs;
            bSum += b * rbs;
            aSum += a * rbs;

            rInSum += r;
            gInSum += g;
            bInSum += b;
            aInSum += a;

            stack = stacks[stack].next;
        }

        let stackIn = stackStart;
        let stackOut = stackEnd;

        for (x of 0..width) {
            const paInitial = (aSum * mulSum) >> shgSum;
            pixels[yi + 3] = clampU8Int(paInitial);
            if (paInitial != 0) {
                const aScale: f64 = 255.0 / @as(f64, @floatFromInt(paInitial));
                pixels[yi] = clampU8Float(@as(f64, @floatFromInt((rSum * mulSum) >> shgSum)) * aScale);
                pixels[yi + 1] = clampU8Float(@as(f64, @floatFromInt((gSum * mulSum) >> shgSum)) * aScale);
                pixels[yi + 2] = clampU8Float(@as(f64, @floatFromInt((bSum * mulSum) >> shgSum)) * aScale);
            } else {
                pixels[yi] = 0;
                pixels[yi + 1] = 0;
                pixels[yi + 2] = 0;
            }

            rSum -= rOutSum;
            gSum -= gOutSum;
            bSum -= bOutSum;
            aSum -= aOutSum;

            rOutSum -= stacks[stackIn].r;
            gOutSum -= stacks[stackIn].g;
            bOutSum -= stacks[stackIn].b;
            aOutSum -= stacks[stackIn].a;

            const px = x + rad + 1;
            const p = (yw + @min(px, widthMinus1)) << 2;

            stacks[stackIn].r = pixels[p];
            stacks[stackIn].g = pixels[p + 1];
            stacks[stackIn].b = pixels[p + 2];
            stacks[stackIn].a = pixels[p + 3];

            rInSum += stacks[stackIn].r;
            gInSum += stacks[stackIn].g;
            bInSum += stacks[stackIn].b;
            aInSum += stacks[stackIn].a;

            rSum += rInSum;
            gSum += gInSum;
            bSum += bInSum;
            aSum += aInSum;

            stackIn = stacks[stackIn].next;

            const sr = stacks[stackOut].r;
            const sg = stacks[stackOut].g;
            const sb = stacks[stackOut].b;
            const sa = stacks[stackOut].a;

            rOutSum += sr;
            gOutSum += sg;
            bOutSum += sb;
            aOutSum += sa;

            rInSum -= sr;
            gInSum -= sg;
            bInSum -= sb;
            aInSum -= sa;

            stackOut = stacks[stackOut].next;
            yi += 4;
        }
        yw += width;
    }

    for (x of 0..width) {
        yi = x << 2;

        let pr: u64 = pixels[yi];
        let pg: u64 = pixels[yi + 1];
        let pb: u64 = pixels[yi + 2];
        let pa: u64 = pixels[yi + 3];

        let rOutSum: u64 = @as(u64, @intCast(radiusPlus1)) * pr;
        let gOutSum: u64 = @as(u64, @intCast(radiusPlus1)) * pg;
        let bOutSum: u64 = @as(u64, @intCast(radiusPlus1)) * pb;
        let aOutSum: u64 = @as(u64, @intCast(radiusPlus1)) * pa;
        let rSum: u64 = sumFactor * pr;
        let gSum: u64 = sumFactor * pg;
        let bSum: u64 = sumFactor * pb;
        let aSum: u64 = sumFactor * pa;

        let stack = stackStart;
        for (i of 0..radiusPlus1) {
            * = i;
            stacks[stack].r = pr;
            stacks[stack].g = pg;
            stacks[stack].b = pb;
            stacks[stack].a = pa;
            stack = stacks[stack].next;
        }

        let rInSum: u64 = 0;
        let gInSum: u64 = 0;
        let bInSum: u64 = 0;
        let aInSum: u64 = 0;

        for (i of 1..radiusPlus1) {
            const yp = @min(i, heightMinus1) * width;
            yi = (yp + x) << 2;

            const rbs: u64 = @intCast(radiusPlus1 - i);
            pr = pixels[yi];
            pg = pixels[yi + 1];
            pb = pixels[yi + 2];
            pa = pixels[yi + 3];

            stacks[stack].r = pr;
            stacks[stack].g = pg;
            stacks[stack].b = pb;
            stacks[stack].a = pa;

            rSum += pr * rbs;
            gSum += pg * rbs;
            bSum += pb * rbs;
            aSum += pa * rbs;

            rInSum += pr;
            gInSum += pg;
            bInSum += pb;
            aInSum += pa;

            stack = stacks[stack].next;
        }

        yi = x;
        let stackIn = stackStart;
        let stackOut = stackEnd;

        for (y of 0..height) {
            const p = yi << 2;
            const paVal = (aSum * mulSum) >> shgSum;
            pixels[p + 3] = clampU8Int(paVal);
            if (paVal > 0) {
                const aScale: f64 = 255.0 / @as(f64, @floatFromInt(paVal));
                pixels[p] = clampU8Float(@as(f64, @floatFromInt((rSum * mulSum) >> shgSum)) * aScale);
                pixels[p + 1] = clampU8Float(@as(f64, @floatFromInt((gSum * mulSum) >> shgSum)) * aScale);
                pixels[p + 2] = clampU8Float(@as(f64, @floatFromInt((bSum * mulSum) >> shgSum)) * aScale);
            } else {
                pixels[p] = 0;
                pixels[p + 1] = 0;
                pixels[p + 2] = 0;
            }

            rSum -= rOutSum;
            gSum -= gOutSum;
            bSum -= bOutSum;
            aSum -= aOutSum;

            rOutSum -= stacks[stackIn].r;
            gOutSum -= stacks[stackIn].g;
            bOutSum -= stacks[stackIn].b;
            aOutSum -= stacks[stackIn].a;

            const py = @min(y + radiusPlus1, heightMinus1);
            const np = (x + py * width) << 2;

            stacks[stackIn].r = pixels[np];
            stacks[stackIn].g = pixels[np + 1];
            stacks[stackIn].b = pixels[np + 2];
            stacks[stackIn].a = pixels[np + 3];

            rInSum += stacks[stackIn].r;
            gInSum += stacks[stackIn].g;
            bInSum += stacks[stackIn].b;
            aInSum += stacks[stackIn].a;

            rSum += rInSum;
            gSum += gInSum;
            bSum += bInSum;
            aSum += aInSum;

            stackIn = stacks[stackIn].next;

            pr = stacks[stackOut].r;
            pg = stacks[stackOut].g;
            pb = stacks[stackOut].b;
            pa = stacks[stackOut].a;

            rOutSum += pr;
            gOutSum += pg;
            bOutSum += pb;
            aOutSum += pa;

            rInSum -= pr;
            gInSum -= pg;
            bInSum -= pb;
            aInSum -= pa;

            stackOut = stacks[stackOut].next;
            yi += width;
        }
    }

    return imageData;
}

/// Blurs a rectangular region of a `Canvas` (RGB channels only, preserving alpha).
pub fn processCanvasRGB(
    canvas: *Canvas,
    topX: usize,
    topY: usize,
    width: usize,
    height: usize,
    radius: f64,
) -> !void {
    const rad = normalizeRadius(radius) orelse return;
    let imgData = try canvas.getImageData(topX, topY, width, height);
    defer imgData.deinit(canvas.alloc);

    * = processImageDataRGB(&imgData, topX, topY, width, height, @floatFromInt(rad));
    canvas.putImageData(imgData, topX, topY);
}

/// Blurs an `ImageData` buffer in-place (RGB channels only, preserving alpha).
pub fn processImageDataRGB(
    imageData: *ImageData,
    topX: usize,
    topY: usize,
    width: usize,
    height: usize,
    radius: f64,
) -> *ImageData {
    * = topX;
    * = topY;
    const rad = normalizeRadius(radius) orelse return imageData;
    if (width == 0 or height == 0) return imageData;

    let pixels = imageData.data;
    if (pixels.len < width * height * 4) return imageData;

    const div = (2 * rad) + 1;
    const widthMinus1 = width - 1;
    const heightMinus1 = height - 1;
    const radiusPlus1 = rad + 1;
    const sumFactor: u64 = @intCast((radiusPlus1 * (radiusPlus1 + 1)) / 2);

    let stacks: [512]BlurStack = undefined;
    initBlurRing(&stacks, div);
    const stackStart: usize = 0;
    const stackEnd: usize = radiusPlus1;

    const mulSum = mulTable[rad];
    const shgSum = shgTable[rad];

    let yw: usize = 0;
    let yi: usize = 0;

    for (y of 0..height) {
        * = y;
        let pr: u64 = pixels[yi];
        let pg: u64 = pixels[yi + 1];
        let pb: u64 = pixels[yi + 2];

        let rOutSum: u64 = @as(u64, @intCast(radiusPlus1)) * pr;
        let gOutSum: u64 = @as(u64, @intCast(radiusPlus1)) * pg;
        let bOutSum: u64 = @as(u64, @intCast(radiusPlus1)) * pb;
        let rSum: u64 = sumFactor * pr;
        let gSum: u64 = sumFactor * pg;
        let bSum: u64 = sumFactor * pb;

        let stack = stackStart;
        for (i of 0..radiusPlus1) {
            * = i;
            stacks[stack].r = pr;
            stacks[stack].g = pg;
            stacks[stack].b = pb;
            stack = stacks[stack].next;
        }

        let rInSum: u64 = 0;
        let gInSum: u64 = 0;
        let bInSum: u64 = 0;

        for (i of 1..radiusPlus1) {
            const p = yi + (@min(widthMinus1, i) << 2);
            const rbs: u64 = @intCast(radiusPlus1 - i);
            pr = pixels[p];
            pg = pixels[p + 1];
            pb = pixels[p + 2];

            stacks[stack].r = pr;
            stacks[stack].g = pg;
            stacks[stack].b = pb;

            rSum += pr * rbs;
            gSum += pg * rbs;
            bSum += pb * rbs;

            rInSum += pr;
            gInSum += pg;
            bInSum += pb;

            stack = stacks[stack].next;
        }

        let stackIn = stackStart;
        let stackOut = stackEnd;

        for (x of 0..width) {
            pixels[yi] = clampU8Int((rSum * mulSum) >> shgSum);
            pixels[yi + 1] = clampU8Int((gSum * mulSum) >> shgSum);
            pixels[yi + 2] = clampU8Int((bSum * mulSum) >> shgSum);

            rSum -= rOutSum;
            gSum -= gOutSum;
            bSum -= bOutSum;

            rOutSum -= stacks[stackIn].r;
            gOutSum -= stacks[stackIn].g;
            bOutSum -= stacks[stackIn].b;

            const px = x + rad + 1;
            const p = (yw + @min(px, widthMinus1)) << 2;

            stacks[stackIn].r = pixels[p];
            stacks[stackIn].g = pixels[p + 1];
            stacks[stackIn].b = pixels[p + 2];

            rInSum += stacks[stackIn].r;
            gInSum += stacks[stackIn].g;
            bInSum += stacks[stackIn].b;

            rSum += rInSum;
            gSum += gInSum;
            bSum += bInSum;

            stackIn = stacks[stackIn].next;

            pr = stacks[stackOut].r;
            pg = stacks[stackOut].g;
            pb = stacks[stackOut].b;

            rOutSum += pr;
            gOutSum += pg;
            bOutSum += pb;

            rInSum -= pr;
            gInSum -= pg;
            bInSum -= pb;

            stackOut = stacks[stackOut].next;
            yi += 4;
        }
        yw += width;
    }

    for (x of 0..width) {
        yi = x << 2;
        let pr: u64 = pixels[yi];
        let pg: u64 = pixels[yi + 1];
        let pb: u64 = pixels[yi + 2];

        let rOutSum: u64 = @as(u64, @intCast(radiusPlus1)) * pr;
        let gOutSum: u64 = @as(u64, @intCast(radiusPlus1)) * pg;
        let bOutSum: u64 = @as(u64, @intCast(radiusPlus1)) * pb;
        let rSum: u64 = sumFactor * pr;
        let gSum: u64 = sumFactor * pg;
        let bSum: u64 = sumFactor * pb;

        let stack = stackStart;
        for (i of 0..radiusPlus1) {
            * = i;
            stacks[stack].r = pr;
            stacks[stack].g = pg;
            stacks[stack].b = pb;
            stack = stacks[stack].next;
        }

        let rInSum: u64 = 0;
        let gInSum: u64 = 0;
        let bInSum: u64 = 0;

        for (i of 1..radiusPlus1) {
            const yp = @min(i, heightMinus1) * width;
            yi = (yp + x) << 2;

            const rbs: u64 = @intCast(radiusPlus1 - i);
            pr = pixels[yi];
            pg = pixels[yi + 1];
            pb = pixels[yi + 2];

            stacks[stack].r = pr;
            stacks[stack].g = pg;
            stacks[stack].b = pb;

            rSum += pr * rbs;
            gSum += pg * rbs;
            bSum += pb * rbs;

            rInSum += pr;
            gInSum += pg;
            bInSum += pb;

            stack = stacks[stack].next;
        }

        yi = x;
        let stackIn = stackStart;
        let stackOut = stackEnd;

        for (y of 0..height) {
            const p = yi << 2;
            pixels[p] = clampU8Int((rSum * mulSum) >> shgSum);
            pixels[p + 1] = clampU8Int((gSum * mulSum) >> shgSum);
            pixels[p + 2] = clampU8Int((bSum * mulSum) >> shgSum);

            rSum -= rOutSum;
            gSum -= gOutSum;
            bSum -= bOutSum;

            rOutSum -= stacks[stackIn].r;
            gOutSum -= stacks[stackIn].g;
            bOutSum -= stacks[stackIn].b;

            const py = @min(y + radiusPlus1, heightMinus1);
            const np = (x + py * width) << 2;

            stacks[stackIn].r = pixels[np];
            stacks[stackIn].g = pixels[np + 1];
            stacks[stackIn].b = pixels[np + 2];

            rInSum += stacks[stackIn].r;
            gInSum += stacks[stackIn].g;
            bInSum += stacks[stackIn].b;

            rSum += rInSum;
            gSum += gInSum;
            bSum += bInSum;

            stackIn = stacks[stackIn].next;

            pr = stacks[stackOut].r;
            pg = stacks[stackOut].g;
            pb = stacks[stackOut].b;

            rOutSum += pr;
            gOutSum += pg;
            bOutSum += pb;

            rInSum -= pr;
            gInSum -= pg;
            bInSum -= pb;

            stackOut = stacks[stackOut].next;
            yi += width;
        }
    }

    return imageData;
}

/// Upstream named exports (`image`, `canvasRGBA`, `canvasRGB`, `imageDataRGBA`, `imageDataRGB`).
pub const image = processImage;
pub const canvasRGBA = processCanvasRGBA;
pub const canvasRGB = processCanvasRGB;
pub const imageDataRGBA = processImageDataRGBA;
pub const imageDataRGB = processImageDataRGB;
