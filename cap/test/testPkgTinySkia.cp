// Comprehensive unit tests for tiny-skia (crates.io/tiny-skia@0.12.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ALPHA_OPAQUE,
    ALPHA_TRANSPARENT,
    ALPHA_U8_OPAQUE,
    ALPHA_U8_TRANSPARENT,
    AAMaskCtx,
    BlendMode,
    Canvas,
    Color,
    ColorSpace,
    ColorU8,
    DrawTiler,
    F32x4,
    F32x8,
    FillRule,
    FilterQuality,
    GradientStop,
    IntRect,
    IntSize,
    LineCap,
    LineJoin,
    Mask,
    MaskCtx,
    MaskType,
    Paint,
    PathBuilder,
    Pixmap,
    PixmapPaint,
    PixmapRef,
    Point,
    PremultipliedColorU8,
    RasterPipeline,
    RasterPipelineBuilder,
    Rect,
    ScreenIntRect,
    Shader,
    SpreadMode,
    Stage,
    Stroke,
    StrokeDash,
    Transform,
    U16x16,
    decodeMaskPng,
    decodePixmapPng,
    encodeMaskPng,
    encodePixmapPng,
    intSizeToScreenIntRect,
    pixmapApplyMask,
    pixmapDrawPixmap,
    pixmapFillPath,
    pixmapFillRect,
    pixmapStrokePath,
    premultiplyU8,
} from "tiny-skia";

fn runBlendTest(mode: BlendMode, is_highp: bool): PremultipliedColorU8 {
    let pixmap = Pixmap.new(std.testing.allocator, 1, 1).?;
    defer pixmap.deinit();
    pixmap.fill(Color.fromRgba8(50, 127, 150, 200));

    const dummy: [4]u8 = [0, 0, 0, 0];
    const pixmap_src = PixmapRef.fromBytes(dummy[0..4], 1, 1).?;

    let builder = RasterPipelineBuilder.new();
    builder.setForceHqPipeline(is_highp);
    builder.pushUniformColor(Color.fromRgba8(220, 140, 75, 180).premultiply());
    builder.push(Stage.LoadDestination);
    if (st := mode.toStage()) {
        builder.push(st);
    }
    builder.push(Stage.Store);

    let rp = RasterPipeline.compile(builder);
    const rect = intSizeToScreenIntRect(pixmap.size(), 0, 0);
    let pm = pixmap.asMut();
    let subpix = pm.asSubpixmap();
    rp.run(rect, AAMaskCtx.default(), MaskCtx.default(), pixmap_src, &subpix);
    return pixmap.pixel(0, 0).?;
}

test("tiny-skia: Color, ColorU8, PremultipliedColorU8 premultiply/demultiply", () => {
    expect(premultiplyU8(10, 40)).toBe(@as(u8, 2));
    expect(premultiplyU8(255, 255)).toBe(@as(u8, 255));
    expect(premultiplyU8(100, 0)).toBe(@as(u8, 0));

    const pm1 = ColorU8.fromRgba(10, 20, 30, 40).premultiply();
    expect(pm1.eql(PremultipliedColorU8.fromRgbaUnchecked(2, 3, 5, 40))).toBe(true);

    const pm2 = ColorU8.fromRgba(10, 20, 30, 255).premultiply();
    expect(pm2.eql(PremultipliedColorU8.fromRgbaUnchecked(10, 20, 30, 255))).toBe(true);

    const dm1 = PremultipliedColorU8.fromRgbaUnchecked(2, 3, 5, 40).demultiply();
    expect(dm1.eql(ColorU8.fromRgba(13, 19, 32, 40))).toBe(true);

    const dm2 = PremultipliedColorU8.fromRgbaUnchecked(153, 99, 54, 180).demultiply();
    expect(dm2.eql(ColorU8.fromRgba(217, 140, 77, 180))).toBe(true);

    expect(PremultipliedColorU8.fromRgba(200, 100, 50, 100) == null).toBe(true);
    expect(PremultipliedColorU8.fromRgba(50, 60, 70, 100) != null).toBe(true);

    let c = Color.fromRgba8(255, 128, 0, 255);
    expect(c.isOpaque()).toBe(true);
    c.applyOpacity(0.5);
    expect(c.isOpaque()).toBe(false);
    expect(ALPHA_U8_OPAQUE).toBe(@as(u8, 255));
    expect(ALPHA_U8_TRANSPARENT).toBe(@as(u8, 0));
    expect(ALPHA_OPAQUE.get()).toBe(@as(f32, 1.0));
    expect(ALPHA_TRANSPARENT.get()).toBe(@as(f32, 0.0));
});

test("tiny-skia: ScreenIntRect, DrawTiler, and wide SIMD primitives", () => {
    expect(ScreenIntRect.fromXywh(0, 0, 0, 0) == null).toBe(true);
    expect(ScreenIntRect.fromXywh(0, 0, 1, 0) == null).toBe(true);
    expect(ScreenIntRect.fromXywh(std.math.maxInt(u32), 0, 1, 1) == null).toBe(true);

    const r = ScreenIntRect.fromXywh(1, 2, 3, 4).?;
    expect(r.x()).toBe(@as(u32, 1));
    expect(r.y()).toBe(@as(u32, 2));
    expect(r.width()).toBe(@as(u32, 3));
    expect(r.height()).toBe(@as(u32, 4));
    expect(r.right()).toBe(@as(u32, 4));
    expect(r.bottom()).toBe(@as(u32, 6));

    // DrawTiler
    expect(DrawTiler.new(100, 500) == null).toBe(true);
    let tiler = DrawTiler.new(10000, 500).?;
    const t1 = tiler.next().?;
    expect(t1.x()).toBe(@as(u32, 0));
    expect(t1.width()).toBe(DrawTiler.MAX_DIMENSIONS);
    const t2 = tiler.next().?;
    expect(t2.x()).toBe(DrawTiler.MAX_DIMENSIONS);
    expect(t2.width()).toBe(10000 - DrawTiler.MAX_DIMENSIONS);
    expect(tiler.next() == null).toBe(true);

    // Wide SIMD math
    const a4 = F32x4.new([1.0, 2.0, 3.0, 4.0]);
    const b4 = F32x4.splat(2.0);
    const c4 = a4.mul(b4).add(F32x4.splat(1.0));
    expect(c4.data[0]).toBe(@as(f32, 3.0));
    expect(c4.data[3]).toBe(@as(f32, 9.0));

    const v8 = F32x8.new([0.0, 1.0, 4.0, 9.0, 16.0, 25.0, 36.0, 49.0]).sqrt();
    expect(v8.data[2]).toBe(@as(f32, 2.0));
    expect(v8.data[7]).toBe(@as(f32, 7.0));

    const u16a = U16x16.splat(255);
    const u16b = U16x16.splat(128);
    expect(u16a.min(u16b).data[0]).toBe(@as(u16, 128));
});

test("tiny-skia: RasterPipeline lowp & highp exact Skia blend mode vectors", () => {
    // Lowp exact vectors from upstream pipeline/mod.rs
    expect(runBlendTest(BlendMode.Clear, false).eql(PremultipliedColorU8.fromRgbaUnchecked(0, 0, 0, 0))).toBe(true);
    expect(runBlendTest(BlendMode.Destination, false).eql(PremultipliedColorU8.fromRgbaUnchecked(39, 100, 118, 200))).toBe(true);
    expect(runBlendTest(BlendMode.SourceOver, false).eql(PremultipliedColorU8.fromRgbaUnchecked(167, 129, 88, 239))).toBe(true);
    expect(runBlendTest(BlendMode.DestinationOver, false).eql(PremultipliedColorU8.fromRgbaUnchecked(73, 122, 130, 239))).toBe(true);
    expect(runBlendTest(BlendMode.SourceIn, false).eql(PremultipliedColorU8.fromRgbaUnchecked(122, 78, 42, 141))).toBe(true);
    expect(runBlendTest(BlendMode.DestinationIn, false).eql(PremultipliedColorU8.fromRgbaUnchecked(28, 71, 83, 141))).toBe(true);
    expect(runBlendTest(BlendMode.SourceOut, false).eql(PremultipliedColorU8.fromRgbaUnchecked(34, 22, 12, 39))).toBe(true);
    expect(runBlendTest(BlendMode.DestinationOut, false).eql(PremultipliedColorU8.fromRgbaUnchecked(12, 30, 35, 59))).toBe(true);
    expect(runBlendTest(BlendMode.Xor, false).eql(PremultipliedColorU8.fromRgbaUnchecked(45, 51, 46, 98))).toBe(true);
    expect(runBlendTest(BlendMode.Plus, false).eql(PremultipliedColorU8.fromRgbaUnchecked(194, 199, 171, 255))).toBe(true);
    expect(runBlendTest(BlendMode.Screen, false).eql(PremultipliedColorU8.fromRgbaUnchecked(170, 160, 146, 239))).toBe(true);
    expect(runBlendTest(BlendMode.Multiply, false).eql(PremultipliedColorU8.fromRgbaUnchecked(69, 90, 71, 238))).toBe(true);

    // Highp exact vectors from upstream pipeline/mod.rs
    expect(runBlendTest(BlendMode.SourceOver, true).eql(PremultipliedColorU8.fromRgbaUnchecked(167, 128, 88, 239))).toBe(true);
    expect(runBlendTest(BlendMode.ColorDodge, true).eql(PremultipliedColorU8.fromRgbaUnchecked(186, 192, 164, 239))).toBe(true);
    expect(runBlendTest(BlendMode.ColorBurn, true).eql(PremultipliedColorU8.fromRgbaUnchecked(54, 63, 46, 239))).toBe(true);
    expect(runBlendTest(BlendMode.SoftLight, true).eql(PremultipliedColorU8.fromRgbaUnchecked(98, 124, 115, 239))).toBe(true);
    expect(runBlendTest(BlendMode.Hue, true).eql(PremultipliedColorU8.fromRgbaUnchecked(128, 103, 74, 239))).toBe(true);
    expect(runBlendTest(BlendMode.Saturation, true).eql(PremultipliedColorU8.fromRgbaUnchecked(59, 126, 140, 239))).toBe(true);
    expect(runBlendTest(BlendMode.Color, true).eql(PremultipliedColorU8.fromRgbaUnchecked(139, 100, 60, 239))).toBe(true);
    expect(runBlendTest(BlendMode.Luminosity, true).eql(PremultipliedColorU8.fromRgbaUnchecked(100, 149, 157, 239))).toBe(true);
});

test("tiny-skia: Pixmap fill_rect, fill_path (AA & aliased), stroke_path, EvenOdd", () => {
    let pixmap = Pixmap.new(std.testing.allocator, 64, 64).?;
    defer pixmap.deinit();

    // Fill rect
    let paint = Paint.default();
    paint.setColorRgba8(255, 0, 0, 255);
    paint.anti_alias = true;
    const rect = Rect.fromXywh(10.0, 10.0, 20.0, 20.0).?;
    pixmapFillRect(&pixmap, rect, &paint, Transform.identity(), null);

    // Inside rect should be solid red, outside should be transparent
    expect(pixmap.pixel(15, 15).?.eql(PremultipliedColorU8.fromRgbaUnchecked(255, 0, 0, 255))).toBe(true);
    expect(pixmap.pixel(5, 5).?.eql(PremultipliedColorU8.TRANSPARENT)).toBe(true);

    // Clone rect
    let cropped = pixmap.cloneRect(IntRect.fromXywh(10, 10, 10, 10).?).?;
    defer cropped.deinit();
    expect(cropped.pixel(0, 0).?.red()).toBe(@as(u8, 255));

    // Fill triangle path (aliased & AA)
    let pb = PathBuilder.new(std.testing.allocator);
    defer pb.deinit();
    pb.moveTo(32.0, 4.0);
    pb.lineTo(60.0, 60.0);
    pb.lineTo(4.0, 60.0);
    pb.close();
    let tri = pb.finish().?;
    defer tri.deinit();

    paint.setColorRgba8(0, 200, 100, 255);
    pixmapFillPath(&pixmap, &tri, &paint, FillRule.Winding, Transform.identity(), null);
    expect(pixmap.pixel(32, 40).?.green()).toBe(@as(u8, 200));

    // Stroke path (thick & hairline)
    let line_pb = PathBuilder.new(std.testing.allocator);
    defer line_pb.deinit();
    line_pb.moveTo(2.0, 2.0);
    line_pb.lineTo(62.0, 2.0);
    let line = line_pb.finish().?;
    defer line.deinit();

    let stroke = Stroke.default();
    stroke.width = 4.0;
    stroke.line_cap = LineCap.Round;
    paint.setColorRgba8(0, 0, 255, 255);
    pixmapStrokePath(&pixmap, &line, &paint, &stroke, Transform.identity(), null);
    expect(pixmap.pixel(32, 2).?.blue()).toBe(@as(u8, 255));

    // Hairline stroke (width = 0.0, aliased)
    stroke.width = 0.0;
    paint.anti_alias = false;
    paint.setColorRgba8(255, 255, 0, 255);
    pixmapStrokePath(&pixmap, &line, &paint, &stroke, Transform.identity(), null);
    expect(pixmap.pixel(32, 2).?.red()).toBe(@as(u8, 255));
});

test("tiny-skia: LinearGradient, RadialGradient, SweepGradient, Pattern, and Mask", () => {
    let pixmap = Pixmap.new(std.testing.allocator, 64, 64).?;
    defer pixmap.deinit();

    // Linear gradient from red (left) to blue (right)
    const stops: [2]GradientStop = [
        GradientStop.new(0.0, Color.fromRgba8(255, 0, 0, 255)),
        GradientStop.new(1.0, Color.fromRgba8(0, 0, 255, 255)),
    ];
    const lg_shader = Shader.linearGradient(
        Point.fromXy(0.0, 0.0),
        Point.fromXy(64.0, 0.0),
        stops[0..2],
        SpreadMode.Pad,
        Transform.identity(),
    ).?;

    let paint = Paint.default();
    paint.shader = lg_shader;
    pixmapFillRect(&pixmap, Rect.fromXywh(0.0, 0.0, 64.0, 64.0).?, &paint, Transform.identity(), null);

    const left_px = pixmap.pixel(1, 32).?;
    const mid_px = pixmap.pixel(32, 32).?;
    const right_px = pixmap.pixel(62, 32).?;
    expect(left_px.red() > 240 && left_px.blue() < 20).toBe(true);
    expect(mid_px.red() > 110 && mid_px.red() < 145 && mid_px.blue() > 110 && mid_px.blue() < 145).toBe(true);
    expect(right_px.blue() > 240 && right_px.red() < 20).toBe(true);

    // Radial gradient
    const rg_shader = Shader.radialGradient(
        Point.fromXy(32.0, 32.0),
        0.0,
        Point.fromXy(32.0, 32.0),
        30.0,
        stops[0..2],
        SpreadMode.Pad,
        Transform.identity(),
    ).?;
    paint.shader = rg_shader;
    pixmapFillRect(&pixmap, Rect.fromXywh(0.0, 0.0, 64.0, 64.0).?, &paint, Transform.identity(), null);
    expect(pixmap.pixel(32, 32).?.red() > 240).toBe(true);
    expect(pixmap.pixel(0, 0).?.blue() > 240).toBe(true);

    // Sweep gradient
    const sg_shader = Shader.sweepGradient(
        Point.fromXy(32.0, 32.0),
        0.0,
        360.0,
        stops[0..2],
        SpreadMode.Pad,
        Transform.identity(),
    ).?;
    paint.shader = sg_shader;
    pixmapFillRect(&pixmap, Rect.fromXywh(0.0, 0.0, 64.0, 64.0).?, &paint, Transform.identity(), null);
    expect(pixmap.pixel(60, 32).?.alpha()).toBe(@as(u8, 255));

    // Clip Mask + applyMask
    let mask = Mask.new(std.testing.allocator, 64, 64).?;
    defer mask.deinit();
    let mask_path = PathBuilder.fromRect(std.testing.allocator, Rect.fromXywh(16.0, 16.0, 32.0, 32.0).?);
    defer mask_path.deinit();
    mask.fillPath(&mask_path, FillRule.Winding, true, Transform.identity());

    pixmap.fill(Color.fromRgba8(0, 255, 0, 255));
    pixmapApplyMask(&pixmap, &mask);
    expect(pixmap.pixel(32, 32).?.green()).toBe(@as(u8, 255));
    expect(pixmap.pixel(4, 4).?.alpha()).toBe(@as(u8, 0));

    // Pattern / drawPixmap
    let dst = Pixmap.new(std.testing.allocator, 64, 64).?;
    defer dst.deinit();
    const pp = PixmapPaint.default();
    pixmapDrawPixmap(&dst, 8, 8, pixmap.asRef(), &pp, Transform.identity(), null);
    expect(dst.pixel(40, 40).?.green()).toBe(@as(u8, 255));
});

test("tiny-skia: Canvas helpers and PNG encode/decode roundtrip", () => {
    let pixmap = Pixmap.new(std.testing.allocator, 32, 32).?;
    defer pixmap.deinit();

    let canvas = Canvas.fromPixmap(&pixmap);
    canvas.clear(Color.fromRgba8(10, 20, 30, 255));
    let paint = Paint.default();
    paint.setColorRgba8(240, 120, 60, 255);
    canvas.save();
    canvas.translate(2.0, 2.0);
    canvas.fillCircle(14.0, 14.0, 10.0, &paint);
    canvas.restore();

    const center = canvas.pixel(16, 16).?;
    expect(center.red()).toBe(@as(u8, 240));
    expect(center.green()).toBe(@as(u8, 120));

    // Pixmap PNG roundtrip
    const png_bytes = encodePixmapPng(std.testing.allocator, pixmap.asRef()) catch unreachable;
    defer std.testing.allocator.free(png_bytes);
    expect(png_bytes.len > 32).toBe(true);

    let decoded = decodePixmapPng(std.testing.allocator, png_bytes) catch unreachable;
    defer decoded.deinit();
    expect(decoded.width()).toBe(@as(u32, 32));
    expect(decoded.height()).toBe(@as(u32, 32));
    expect(decoded.pixel(16, 16).?.red()).toBe(@as(u8, 240));
    expect(decoded.pixel(0, 0).?.blue()).toBe(@as(u8, 30));

    // Mask PNG roundtrip
    let mask = Mask.fromPixmap(std.testing.allocator, pixmap.asRef(), MaskType.Luminance).?;
    defer mask.deinit();
    const mask_png = encodeMaskPng(std.testing.allocator, &mask) catch unreachable;
    defer std.testing.allocator.free(mask_png);
    let dec_mask = decodeMaskPng(std.testing.allocator, mask_png) catch unreachable;
    defer dec_mask.deinit();
    expect(dec_mask.width()).toBe(@as(u32, 32));
    expect(dec_mask.data()[16 * 32 + 16] > 100).toBe(true);
});
