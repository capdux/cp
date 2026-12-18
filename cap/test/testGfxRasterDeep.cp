// Source: cp/cap/test/testGfxRasterDeep.cp
// Deep verification test suite for production 2D software rasterization & TrueType text layout:
//   1. Path2D (moveTo/lineTo/quadTo/cubicTo/closePath/rect/roundedRect) + FillRule (NonZero vs EvenOdd)
//   2. StrokeStyle: LineCap (Butt/Round/Square), LineJoin (Miter/Round/Bevel + miter_limit), dash_pattern + dash_offset
//   3. Brush gradients: Solid, Linear, Radial, Conic + SpreadMethod (Pad/Repeat/Reflect)
//   4. Box shadow separable 1D Gaussian blur feathering gradient
//   5. Clip stack (up to 16 nested levels) & BlendMode (Normal/Multiply/Screen/Overlay/Darken/Lighten)
//   6. TrueType Composite Glyph recursive extraction (XY offset + scale + 2x2 affine) & rasterization
//   7. TextShaper.wrapText (whitespace, hyphen, CJK+English mixed, long-word wrap, explicit newlines)

const std = @import("std");
import { test, expect_eq, expect_true } from "cap:test";
import {
    ColorRgba,
    ClipRect,
    BlendMode,
    Point2F,
    Canvas2D,
    GlyphRasterizer,
    TextShaper,
    extractTtfGlyphOutline,
    SpreadMethod,
    GradientStop,
    LinearGradient,
    RadialGradient,
    ConicGradient,
    Brush,
    fillRectWithBrush,
    Path2D,
    FillRule,
    fillPath,
    fillPathWithBrush,
    LineCap,
    LineJoin,
    StrokeStyle,
    strokePath,
    strokePathWithBrush,
    BoxShadowStyle,
    drawBoxShadow,
} from "cap:gfx";

fn writeU16BE(buf: []u8, off: usize, v: u16) {
    buf[off] = @as(u8, @intCast((v >> 8) & 0xFF));
    buf[off + 1] = @as(u8, @intCast(v & 0xFF));
}

fn writeI16BE(buf: []u8, off: usize, v: i16) {
    const raw: u16 = @bitCast(v);
    writeU16BE(buf, off, raw);
}

fn writeU32BE(buf: []u8, off: usize, v: u32) {
    buf[off] = @as(u8, @intCast((v >> 24) & 0xFF));
    buf[off + 1] = @as(u8, @intCast((v >> 16) & 0xFF));
    buf[off + 2] = @as(u8, @intCast((v >> 8) & 0xFF));
    buf[off + 3] = @as(u8, @intCast(v & 0xFF));
}

fn absDiffU8(a: u8, b: u8): u8 {
    return if (a >= b) (a - b) else (b - a);
}

/// Builds a synthetic TrueType binary containing:
///   gid 0: empty
///   gid 1: simple triangle (0,0) -> (200,0) -> (100,300)
///   gid 2: composite glyph combining:
///          - component A: gid 1 with 1-byte XY offset (+10, +20)
///          - component B: gid 1 with 2-byte XY offset (+300, +100) and X/Y scale (0.5, 1.5)
///   gid 3: composite glyph referencing gid 1 with 2x2 affine transform (0, -1, 1, 0) + offset (400, 100)
fn buildCompositeTestTtf(alloc: std.mem.Allocator): ([]u8) ! anyerror {
    const num_tables: usize = 5; // glyf, head, hhea, loca, maxp
    const dir_end: usize = 12 + num_tables * 16; // 92

    // glyf buffer:
    //   gid 1: [0..32) (32 bytes)
    //   gid 2: [32..64) (32 bytes)
    //   gid 3: [64..96) (32 bytes)
    let glyf: [96]u8 = [0; 96];

    // gid 1: simple 1-contour 3-point triangle: (0,0), (200,0), (100,300)
    writeI16BE(glyf[0..], 0, 1); // numberOfContours = 1
    writeI16BE(glyf[0..], 2, 0);
    writeI16BE(glyf[0..], 4, 0);
    writeI16BE(glyf[0..], 6, 200);
    writeI16BE(glyf[0..], 8, 300);
    writeU16BE(glyf[0..], 10, 2); // endPtsOfContours[0] = 2
    writeU16BE(glyf[0..], 12, 0); // instructionLength = 0
    glyf[14] = 0x01;
    glyf[15] = 0x01;
    glyf[16] = 0x01;
    // dx: 0, +200, -100
    writeI16BE(glyf[0..], 17, 0);
    writeI16BE(glyf[0..], 19, 200);
    writeI16BE(glyf[0..], 21, -100);
    // dy: 0, 0, +300
    writeI16BE(glyf[0..], 23, 0);
    writeI16BE(glyf[0..], 25, 0);
    writeI16BE(glyf[0..], 27, 300);

    // gid 2 at offset 32: composite glyph (numberOfContours = -1)
    writeI16BE(glyf[0..], 32, -1);
    writeI16BE(glyf[0..], 34, 0);
    writeI16BE(glyf[0..], 36, 0);
    writeI16BE(glyf[0..], 38, 500);
    writeI16BE(glyf[0..], 40, 600);
    // Component A at 32+10 = 42: flags = ARGS_ARE_XY_VALUES(0x02) | MORE_COMPONENTS(0x20) = 0x0022
    writeU16BE(glyf[0..], 42, 0x0022);
    writeU16BE(glyf[0..], 44, 1); // gid 1
    glyf[46] = 10; // dx = +10 (i8)
    glyf[47] = 20; // dy = +20 (i8)
    // Component B at 48: flags = ARG_1_AND_2_ARE_WORDS(0x01) | ARGS_ARE_XY_VALUES(0x02) | WE_HAVE_AN_X_AND_Y_SCALE(0x40) = 0x0043
    writeU16BE(glyf[0..], 48, 0x0043);
    writeU16BE(glyf[0..], 50, 1); // gid 1
    writeI16BE(glyf[0..], 52, 300); // dx = +300
    writeI16BE(glyf[0..], 54, 100); // dy = +100
    writeI16BE(glyf[0..], 56, 8192); // xscale = 0.5 in F2Dot14 (0.5 * 16384 = 8192)
    writeI16BE(glyf[0..], 58, 24576); // yscale = 1.5 in F2Dot14 (1.5 * 16384 = 24576)

    // gid 3 at offset 64: composite glyph with 2x2 matrix
    writeI16BE(glyf[0..], 64, -1);
    writeI16BE(glyf[0..], 66, 0);
    writeI16BE(glyf[0..], 68, 0);
    writeI16BE(glyf[0..], 70, 0); // degenerate bbox to verify auto-recompute
    writeI16BE(glyf[0..], 72, 0);
    // flags = ARG_1_AND_2_ARE_WORDS(0x01) | ARGS_ARE_XY_VALUES(0x02) | WE_HAVE_A_TWO_BY_TWO(0x80) = 0x0083
    writeU16BE(glyf[0..], 74, 0x0083);
    writeU16BE(glyf[0..], 76, 1); // gid 1
    writeI16BE(glyf[0..], 78, 400); // dx = 400
    writeI16BE(glyf[0..], 80, 100); // dy = 100
    writeI16BE(glyf[0..], 82, 0); // a = 0.0
    writeI16BE(glyf[0..], 84, 16384); // b = 1.0
    writeI16BE(glyf[0..], 86, -16384); // c = -1.0
    writeI16BE(glyf[0..], 88, 0); // d = 0.0

    // head (56 bytes padded)
    let head: [56]u8 = [0; 56];
    writeU32BE(head[0..], 0, 0x00010000);
    writeU32BE(head[0..], 12, 0x5F0F3CF5);
    writeU16BE(head[0..], 18, 1000); // unitsPerEm
    writeI16BE(head[0..], 50, 0); // indexToLocFormat = short

    // hhea (36 bytes)
    let hhea: [36]u8 = [0; 36];
    writeU32BE(hhea[0..], 0, 0x00010000);
    writeI16BE(hhea[0..], 4, 800);
    writeI16BE(hhea[0..], 6, -200);
    writeU16BE(hhea[0..], 34, 4);

    // loca (short format, numGlyphs+1 = 5 entries = 10 bytes, pad to 12)
    let loca: [12]u8 = [0; 12];
    writeU16BE(loca[0..], 0, 0); // gid 0 start
    writeU16BE(loca[0..], 2, 0); // gid 1 start (0)
    writeU16BE(loca[0..], 4, 16); // gid 2 start (32/2)
    writeU16BE(loca[0..], 6, 32); // gid 3 start (64/2)
    writeU16BE(loca[0..], 8, 48); // end (96/2)

    // maxp (8 bytes padded)
    let maxp: [8]u8 = [0; 8];
    writeU32BE(maxp[0..], 0, 0x00010000);
    writeU16BE(maxp[0..], 4, 4); // numGlyphs = 4

    const off_glyf: usize = dir_end;
    const off_head: usize = off_glyf + 96;
    const off_hhea: usize = off_head + 56;
    const off_loca: usize = off_hhea + 36;
    const off_maxp: usize = off_loca + 12;
    const total_len: usize = off_maxp + 8;

    let buf = try alloc.alloc(u8, total_len);
    @memset(buf, 0);
    writeU32BE(buf, 0, 0x00010000);
    writeU16BE(buf, 4, num_tables as u16);

    const tags: [5][]const u8 = ["glyf", "head", "hhea", "loca", "maxp"];
    const offs: [5]usize = [off_glyf, off_head, off_hhea, off_loca, off_maxp];
    const lens: [5]usize = [96, 54, 36, 10, 6];

    let ti: usize = 0;
    while (ti < 5) : (ti += 1) {
        const rec = 12 + ti * 16;
        buf[rec] = tags[ti][0];
        buf[rec + 1] = tags[ti][1];
        buf[rec + 2] = tags[ti][2];
        buf[rec + 3] = tags[ti][3];
        writeU32BE(buf, rec + 8, offs[ti] as u32);
        writeU32BE(buf, rec + 12, lens[ti] as u32);
    }

    @memcpy(buf[off_glyf .. off_glyf + 96], glyf[0..]);
    @memcpy(buf[off_head .. off_head + 56], head[0..]);
    @memcpy(buf[off_hhea .. off_hhea + 36], hhea[0..]);
    @memcpy(buf[off_loca .. off_loca + 12], loca[0..]);
    @memcpy(buf[off_maxp .. off_maxp + 8], maxp[0..]);
    return buf;
}

test("Path2D: FillRule NonZero vs EvenOdd hollow squares & Bezier curves", () => {
    const alloc = std.testing.allocator;
    let canvas = Canvas2D.init(alloc, 64, 64) catch { expect_true(false); return; };
    defer canvas.deinit();

    // Two same-direction (CW) concentric squares
    let path_same = Path2D.init();
    defer path_same.deinit(alloc);
    path_same.rect(alloc, 8.0, 8.0, 48.0, 48.0) catch { expect_true(false); return; };
    path_same.rect(alloc, 20.0, 20.0, 24.0, 24.0) catch { expect_true(false); return; };

    // 1. EvenOdd cuts out the inner square
    canvas.clear(ColorRgba.transparent());
    fillPath(&canvas, &path_same, FillRule.EvenOdd, ColorRgba.rgb(220, 40, 60)) catch { expect_true(false); return; };
    expect_eq(canvas.pixel(12, 32).a, @as(u8, 255)); // outer ring filled
    expect_eq(canvas.pixel(32, 32).a, @as(u8, 0)); // inner hole empty
    expect_eq(canvas.pixel(2, 2).a, @as(u8, 0)); // outside empty

    // 2. NonZero keeps inner square filled when both contours have the same winding
    canvas.clear(ColorRgba.transparent());
    fillPath(&canvas, &path_same, FillRule.NonZero, ColorRgba.rgb(40, 120, 240)) catch { expect_true(false); return; };
    expect_eq(canvas.pixel(12, 32).a, @as(u8, 255));
    expect_eq(canvas.pixel(32, 32).a, @as(u8, 255));

    // 3. Opposite-winding inner square (CCW) cuts a hole under NonZero
    let path_opp = Path2D.init();
    defer path_opp.deinit(alloc);
    path_opp.rect(alloc, 8.0, 8.0, 48.0, 48.0) catch { expect_true(false); return; };
    path_opp.moveTo(alloc, 20.0, 20.0) catch { expect_true(false); return; };
    path_opp.lineTo(alloc, 20.0, 44.0) catch { expect_true(false); return; };
    path_opp.lineTo(alloc, 44.0, 44.0) catch { expect_true(false); return; };
    path_opp.lineTo(alloc, 44.0, 20.0) catch { expect_true(false); return; };
    path_opp.closePath(alloc) catch { expect_true(false); return; };

    canvas.clear(ColorRgba.transparent());
    fillPath(&canvas, &path_opp, FillRule.NonZero, ColorRgba.rgb(20, 200, 100)) catch { expect_true(false); return; };
    expect_eq(canvas.pixel(12, 32).a, @as(u8, 255));
    expect_eq(canvas.pixel(32, 32).a, @as(u8, 0));

    // 4. Adaptive quadratic & cubic Bezier roundedRect produces smooth AA fringe
    let rr_path = Path2D.init();
    defer rr_path.deinit(alloc);
    rr_path.roundedRect(alloc, 8.0, 8.0, 48.0, 48.0, 14.0) catch { expect_true(false); return; };
    canvas.clear(ColorRgba.transparent());
    fillPath(&canvas, &rr_path, FillRule.NonZero, ColorRgba.white()) catch { expect_true(false); return; };
    expect_eq(canvas.pixel(32, 32).a, @as(u8, 255));
    expect_eq(canvas.pixel(8, 8).a, @as(u8, 0));
    let aa_count: usize = 0;
    let y: i32 = 8;
    while (y < 24) : (y += 1) {
        let x: i32 = 8;
        while (x < 24) : (x += 1) {
            const a = canvas.pixel(x, y).a;
            if (a > 0 && a < 255) aa_count += 1;
        }
    }
    expect_true(aa_count > 4);
});

test("StrokeStyle: LineCap (Butt/Round/Square), LineJoin (Miter/Round/Bevel) & DashPattern", () => {
    const alloc = std.testing.allocator;
    let canvas = Canvas2D.init(alloc, 64, 64) catch { expect_true(false); return; };
    defer canvas.deinit();

    // 1. LineCap comparison on horizontal segment (20, 32) -> (44, 32), width = 10 (half_w = 5)
    let seg = Path2D.init();
    defer seg.deinit(alloc);
    seg.moveTo(alloc, 20.0, 32.0) catch { expect_true(false); return; };
    seg.lineTo(alloc, 44.0, 32.0) catch { expect_true(false); return; };

    // Butt: nothing beyond x = 20
    canvas.clear(ColorRgba.transparent());
    let s_butt = StrokeStyle{ line_width: 10.0, line_cap: LineCap.Butt };
    strokePath(&canvas, &seg, s_butt, ColorRgba.white()) catch { expect_true(false); return; };
    expect_eq(canvas.pixel(32, 32).a, @as(u8, 255));
    expect_eq(canvas.pixel(17, 32).a, @as(u8, 0));

    // Square: extends to x = 15, including square corner (15, 27) and (16, 28)
    canvas.clear(ColorRgba.transparent());
    let s_sq = StrokeStyle{ line_width: 10.0, line_cap: LineCap.Square };
    strokePath(&canvas, &seg, s_sq, ColorRgba.white()) catch { expect_true(false); return; };
    expect_eq(canvas.pixel(17, 32).a, @as(u8, 255));
    expect_eq(canvas.pixel(16, 28).a, @as(u8, 255));
    expect_eq(canvas.pixel(15, 27).a, @as(u8, 255));

    // Round: extends to x = 15 at centerline (17, 32), but corner (15, 27) is strictly outside radius 5 (closest corner dist=5.66)
    canvas.clear(ColorRgba.transparent());
    let s_rnd = StrokeStyle{ line_width: 10.0, line_cap: LineCap.Round };
    strokePath(&canvas, &seg, s_rnd, ColorRgba.white()) catch { expect_true(false); return; };
    expect_eq(canvas.pixel(17, 32).a, @as(u8, 255));
    expect_eq(canvas.pixel(15, 27).a, @as(u8, 0));

    // 2. LineJoin comparison on sharp chevron (14, 52) -> (32, 18) -> (50, 52), width = 8
    let chevron = Path2D.init();
    defer chevron.deinit(alloc);
    chevron.moveTo(alloc, 14.0, 52.0) catch { expect_true(false); return; };
    chevron.lineTo(alloc, 32.0, 18.0) catch { expect_true(false); return; };
    chevron.lineTo(alloc, 50.0, 52.0) catch { expect_true(false); return; };

    // Miter with generous limit extends sharp apex upward
    canvas.clear(ColorRgba.transparent());
    let j_miter = StrokeStyle{ line_width: 8.0, line_join: LineJoin.Miter, miter_limit: 10.0 };
    strokePath(&canvas, &chevron, j_miter, ColorRgba.white()) catch { expect_true(false); return; };
    let miter_top_ink: usize = 0;
    let y: i32 = 8;
    while (y < 20) : (y += 1) {
        let x: i32 = 24;
        while (x < 40) : (x += 1) {
            if (canvas.pixel(x, y).a > 128) miter_top_ink += 1;
        }
    }

    // Bevel clips the apex flat
    canvas.clear(ColorRgba.transparent());
    let j_bevel = StrokeStyle{ line_width: 8.0, line_join: LineJoin.Bevel };
    strokePath(&canvas, &chevron, j_bevel, ColorRgba.white()) catch { expect_true(false); return; };
    let bevel_top_ink: usize = 0;
    y = 8;
    while (y < 20) : (y += 1) {
        let x: i32 = 24;
        while (x < 40) : (x += 1) {
            if (canvas.pixel(x, y).a > 128) bevel_top_ink += 1;
        }
    }

    // Miter with tight miter_limit=1.1 falls back to Bevel
    canvas.clear(ColorRgba.transparent());
    let j_miter_clamped = StrokeStyle{ line_width: 8.0, line_join: LineJoin.Miter, miter_limit: 1.1 };
    strokePath(&canvas, &chevron, j_miter_clamped, ColorRgba.white()) catch { expect_true(false); return; };
    let clamped_top_ink: usize = 0;
    y = 8;
    while (y < 20) : (y += 1) {
        let x: i32 = 24;
        while (x < 40) : (x += 1) {
            if (canvas.pixel(x, y).a > 128) clamped_top_ink += 1;
        }
    }

    // Round join sits strictly between Bevel and sharp Miter
    canvas.clear(ColorRgba.transparent());
    let j_round = StrokeStyle{ line_width: 8.0, line_join: LineJoin.Round };
    strokePath(&canvas, &chevron, j_round, ColorRgba.white()) catch { expect_true(false); return; };
    let round_top_ink: usize = 0;
    y = 8;
    while (y < 20) : (y += 1) {
        let x: i32 = 24;
        while (x < 40) : (x += 1) {
            if (canvas.pixel(x, y).a > 128) round_top_ink += 1;
        }
    }

    expect_true(miter_top_ink > round_top_ink);
    expect_true(round_top_ink > bevel_top_ink);
    expect_eq(clamped_top_ink, bevel_top_ink);

    // 3. DashPattern + dash_offset
    let hline = Path2D.init();
    defer hline.deinit(alloc);
    hline.moveTo(alloc, 4.0, 32.0) catch { expect_true(false); return; };
    hline.lineTo(alloc, 60.0, 32.0) catch { expect_true(false); return; };

    const pat: [2]f64 = [8.0, 8.0];
    canvas.clear(ColorRgba.transparent());
    let d0 = StrokeStyle{ line_width: 4.0, dash_pattern: pat[0..], dash_offset: 0.0 };
    strokePath(&canvas, &hline, d0, ColorRgba.white()) catch { expect_true(false); return; };
    expect_eq(canvas.pixel(8, 32).a, @as(u8, 255)); // dash [4..12]
    expect_eq(canvas.pixel(16, 32).a, @as(u8, 0)); // gap [12..20]
    expect_eq(canvas.pixel(24, 32).a, @as(u8, 255)); // dash [20..28]
    expect_eq(canvas.pixel(32, 32).a, @as(u8, 0)); // gap [28..36]

    // Shift phase by 8.0 => dashes and gaps swap
    canvas.clear(ColorRgba.transparent());
    let d8 = StrokeStyle{ line_width: 4.0, dash_pattern: pat[0..], dash_offset: 8.0 };
    strokePath(&canvas, &hline, d8, ColorRgba.white()) catch { expect_true(false); return; };
    expect_eq(canvas.pixel(8, 32).a, @as(u8, 0));
    expect_eq(canvas.pixel(16, 32).a, @as(u8, 255));
    expect_eq(canvas.pixel(24, 32).a, @as(u8, 0));
    expect_eq(canvas.pixel(32, 32).a, @as(u8, 255));
});

test("Brush: Linear, Radial, Conic gradients & SpreadMethod (Pad/Repeat/Reflect)", () => {
    const alloc = std.testing.allocator;
    let canvas = Canvas2D.init(alloc, 64, 64) catch { expect_true(false); return; };
    defer canvas.deinit();

    const rb_stops: [2]GradientStop = [
        GradientStop.init(0.0, ColorRgba.rgb(255, 0, 0)),
        GradientStop.init(1.0, ColorRgba.rgb(0, 0, 255)),
    ];

    // 1. Linear gradient Pad vs Repeat vs Reflect
    const lin_pad = Brush.linearGradient(LinearGradient.init(16.0, 0.0, 32.0, 0.0, rb_stops[0..], SpreadMethod.Pad));
    canvas.clear(ColorRgba.transparent());
    fillRectWithBrush(&canvas, 0.0, 0.0, 64.0, 64.0, &lin_pad);
    expect_eq(canvas.pixel(4, 10).r, @as(u8, 255)); // padded before start
    expect_true(absDiffU8(canvas.pixel(24, 10).r, 128) <= 8); // midpoint purple
    expect_true(absDiffU8(canvas.pixel(24, 10).b, 128) <= 8);
    expect_eq(canvas.pixel(50, 10).b, @as(u8, 255)); // padded after end

    // Repeat: t = 1.25 at x = 36 => wraps to 0.25 (mostly red)
    const lin_rep = Brush.linearGradient(LinearGradient.init(16.0, 0.0, 32.0, 0.0, rb_stops[0..], SpreadMethod.Repeat));
    const c_rep = lin_rep.sample(36.0, 0.0);
    expect_true(c_rep.r > 180 && c_rep.b < 80);

    // Reflect: t = 1.25 at x = 36 => reflects to 0.75 (mostly blue)
    const lin_ref = Brush.linearGradient(LinearGradient.init(16.0, 0.0, 32.0, 0.0, rb_stops[0..], SpreadMethod.Reflect));
    const c_ref = lin_ref.sample(36.0, 0.0);
    expect_true(c_ref.b > 180 && c_ref.r < 80);

    // 2. Radial gradient on Path2D
    const rad_stops: [2]GradientStop = [
        GradientStop.init(0.0, ColorRgba.white()),
        GradientStop.init(1.0, ColorRgba.black()),
    ];
    const rad_brush = Brush.radialGradient(RadialGradient.init(32.0, 32.0, 20.0, rad_stops[0..], SpreadMethod.Pad));
    let p_rr = Path2D.init();
    defer p_rr.deinit(alloc);
    p_rr.roundedRect(alloc, 8.0, 8.0, 48.0, 48.0, 8.0) catch { expect_true(false); return; };
    canvas.clear(ColorRgba.transparent());
    fillPathWithBrush(&canvas, &p_rr, FillRule.NonZero, &rad_brush) catch { expect_true(false); return; };
    expect_true(canvas.pixel(32, 32).r > 240); // center white
    expect_true(canvas.pixel(42, 32).r > 100 && canvas.pixel(42, 32).r < 160); // mid-radius gray
    expect_true(canvas.pixel(54, 32).r < 15 && canvas.pixel(54, 32).a == 255); // outer black inside path
    expect_eq(canvas.pixel(8, 8).a, @as(u8, 0)); // outside rounded corner

    // 3. Conic gradient (0 -> Red, 0.5 -> Green, 1.0 -> Blue)
    const conic_stops: [3]GradientStop = [
        GradientStop.init(0.0, ColorRgba.rgb(255, 0, 0)),
        GradientStop.init(0.5, ColorRgba.rgb(0, 255, 0)),
        GradientStop.init(1.0, ColorRgba.rgb(0, 0, 255)),
    ];
    const conic_brush = Brush.conicGradient(ConicGradient.init(32.0, 32.0, 0.0, conic_stops[0..], SpreadMethod.Pad));
    const c_right = conic_brush.sample(50.0, 32.0); // angle = 0 => Red
    const c_left = conic_brush.sample(14.0, 32.0); // angle = PI => t = 0.5 => Green
    expect_true(c_right.r > 240 && c_right.g < 15);
    expect_true(c_left.g > 240 && c_left.r < 15);
});

test("BoxShadow Gaussian blur, Clip stack (16 levels) & BlendMode pixel math", () => {
    const alloc = std.testing.allocator;
    let canvas = Canvas2D.init(alloc, 80, 80) catch { expect_true(false); return; };
    defer canvas.deinit();

    // 1. Box shadow separable 1D Gaussian blur feathering gradient
    canvas.clear(ColorRgba.transparent());
    const shadow = BoxShadowStyle{
        offset_x: 4.0,
        offset_y: 4.0,
        blur_radius: 10.0,
        spread_radius: 2.0,
        border_radius: 4.0,
        color: ColorRgba.rgba(0, 0, 0, 220),
    };
    drawBoxShadow(&canvas, 20.0, 20.0, 30.0, 30.0, shadow) catch { expect_true(false); return; };
    // Shadow box is centered around (39, 39), spanning [22..56] before blur
    const a_core = canvas.pixel(39, 39).a;
    const a_edge = canvas.pixel(56, 39).a;
    const a_feather = canvas.pixel(62, 39).a;
    const a_far = canvas.pixel(78, 39).a;
    expect_true(a_core > 200);
    expect_true(a_edge > 60 && a_edge < a_core);
    expect_true(a_feather > 5 && a_feather < a_edge);
    expect_eq(a_far, @as(u8, 0));

    // 2. Clip stack nested intersections & 16-level capacity
    canvas.clear(ColorRgba.black());
    expect_eq(canvas.clipDepth(), @as(usize, 0));
    expect_true(canvas.pushClip(ClipRect.init(10, 10, 40, 40))); // [10..50)
    expect_true(canvas.pushClip(ClipRect.init(20, 20, 40, 40))); // intersection [20..50)
    expect_eq(canvas.clipDepth(), @as(usize, 2));
    canvas.fillRect(0.0, 0.0, 80.0, 80.0, ColorRgba.white());
    expect_eq(canvas.pixel(15, 15).r, @as(u8, 0)); // outside inner clip
    expect_eq(canvas.pixel(25, 25).r, @as(u8, 255)); // inside intersection
    expect_eq(canvas.pixel(52, 25).r, @as(u8, 0)); // outside outer clip

    expect_true(canvas.popClip()); // restores [10..50)
    canvas.fillRect(10.0, 10.0, 10.0, 10.0, ColorRgba.rgb(0, 255, 0));
    expect_eq(canvas.pixel(15, 15).g, @as(u8, 255));
    expect_true(canvas.popClip()); // restores full canvas
    expect_eq(canvas.clipDepth(), @as(usize, 0));
    expect_true(!canvas.popClip()); // underflow safely returns false

    // Push 16 levels succeeds, 17th safely returns false
    let lvl: usize = 0;
    while (lvl < 16) : (lvl += 1) {
        expect_true(canvas.pushClip(ClipRect.init(0, 0, 80, 80)));
    }
    expect_eq(canvas.clipDepth(), @as(usize, 16));
    expect_true(!canvas.pushClip(ClipRect.init(0, 0, 80, 80)));
    canvas.resetClip();
    expect_eq(canvas.clipDepth(), @as(usize, 0));

    // 3. BlendModes (Multiply, Screen, Overlay, Darken, Lighten)
    const dst = ColorRgba.rgb(200, 100, 50);
    const src = ColorRgba.rgb(128, 200, 100);

    // Multiply: (200*128/255=100, 100*200/255=78, 50*100/255=20)
    canvas.clear(dst);
    canvas.setBlendMode(BlendMode.Multiply);
    canvas.fillRect(0.0, 0.0, 8.0, 8.0, src);
    const p_mul = canvas.pixel(4, 4);
    expect_true(absDiffU8(p_mul.r, 100) <= 2);
    expect_true(absDiffU8(p_mul.g, 78) <= 2);
    expect_true(absDiffU8(p_mul.b, 20) <= 2);

    // Screen: 1 - (1-cb)*(1-cs) => (228, 222, 130)
    canvas.clear(dst);
    canvas.setBlendMode(BlendMode.Screen);
    canvas.fillRect(0.0, 0.0, 8.0, 8.0, src);
    const p_scr = canvas.pixel(4, 4);
    expect_true(absDiffU8(p_scr.r, 228) <= 2);
    expect_true(absDiffU8(p_scr.g, 222) <= 2);
    expect_true(absDiffU8(p_scr.b, 130) <= 2);

    // Darken: min(dst, src) => (128, 100, 50)
    canvas.clear(dst);
    canvas.setBlendMode(BlendMode.Darken);
    canvas.fillRect(0.0, 0.0, 8.0, 8.0, src);
    const p_drk = canvas.pixel(4, 4);
    expect_eq(p_drk.r, @as(u8, 128));
    expect_eq(p_drk.g, @as(u8, 100));
    expect_eq(p_drk.b, @as(u8, 50));

    // Lighten: max(dst, src) => (200, 200, 100)
    canvas.clear(dst);
    canvas.setBlendMode(BlendMode.Lighten);
    canvas.fillRect(0.0, 0.0, 8.0, 8.0, src);
    const p_lgt = canvas.pixel(4, 4);
    expect_eq(p_lgt.r, @as(u8, 200));
    expect_eq(p_lgt.g, @as(u8, 200));
    expect_eq(p_lgt.b, @as(u8, 100));

    // Overlay: cb=200/255>0.5 => 1-2*(1-0.784)*(1-0.502)=0.785=>200; cb=100/255<=0.5 => 2*0.392*0.784=0.615=>157
    canvas.clear(dst);
    canvas.setBlendMode(BlendMode.Overlay);
    canvas.fillRect(0.0, 0.0, 8.0, 8.0, src);
    const p_ovr = canvas.pixel(4, 4);
    expect_true(absDiffU8(p_ovr.r, 200) <= 3);
    expect_true(absDiffU8(p_ovr.g, 157) <= 3);
    expect_true(absDiffU8(p_ovr.b, 39) <= 3);
    canvas.setBlendMode(BlendMode.Normal);
});

test("TrueType Composite Glyph extraction & rasterization + TextShaper.wrapText", () => {
    const alloc = std.testing.allocator;

    // 1. Synthetic TrueType Composite Glyphs (gid 2: 2 components w/ XY offset + XY scale; gid 3: 2x2 affine)
    const ttf_bytes = buildCompositeTestTtf(alloc) catch { expect_true(false); return; };
    defer alloc.free(ttf_bytes);

    let comp2 = extractTtfGlyphOutline(alloc, ttf_bytes, 2) catch { expect_true(false); return; };
    defer comp2.deinit(alloc);
    // 2 triangle components => 6 quadratic segments
    expect_eq(comp2.segments.items.len, @as(usize, 6));
    // Component A vertex 0: (0+10, 0+20) = (10, 20)
    expect_true(comp2.segments.items[0].x0 > 9.9 && comp2.segments.items[0].x0 < 10.1);
    expect_true(comp2.segments.items[0].y0 > 19.9 && comp2.segments.items[0].y0 < 20.1);
    // Component B vertex 1: (200*0.5 + 300, 0*1.5 + 100) = (400, 100)
    expect_true(comp2.segments.items[3].x1 > 399.9 && comp2.segments.items[3].x1 < 400.1);
    expect_true(comp2.segments.items[3].y1 > 99.9 && comp2.segments.items[3].y1 < 100.1);
    // Component B vertex 2: (100*0.5 + 300, 300*1.5 + 100) = (350, 550)
    expect_true(comp2.segments.items[4].x1 > 349.9 && comp2.segments.items[4].x1 < 350.1);
    expect_true(comp2.segments.items[4].y1 > 549.9 && comp2.segments.items[4].y1 < 550.1);

    // gid 3: 2x2 rotation (0, 1, -1, 0) + (400, 100): (100, 300) -> (400 - 300, 100 + 100) = (100, 200)
    let comp3 = extractTtfGlyphOutline(alloc, ttf_bytes, 3) catch { expect_true(false); return; };
    defer comp3.deinit(alloc);
    expect_eq(comp3.segments.items.len, @as(usize, 3));
    expect_true(comp3.x_max > comp3.x_min);
    expect_true(comp3.segments.items[1].x1 > 99.9 && comp3.segments.items[1].x1 < 100.1);
    expect_true(comp3.segments.items[1].y1 > 199.9 && comp3.segments.items[1].y1 < 200.1);

    // Rasterize composite glyph gid 2
    const rast = GlyphRasterizer.init();
    let cbmp = rast.rasterizeTtfGlyph(alloc, ttf_bytes, 2, 24.0) catch { expect_true(false); return; };
    defer cbmp.deinit(alloc);
    expect_true(cbmp.width > 0 && cbmp.height > 0);
    let ink: usize = 0;
    for (p of cbmp.pixels) {
        if (p > 0) ink += 1;
    }
    expect_true(ink > 10);

    // 2. TextShaper.wrapText: English whitespace, hyphen, CJK+English mixed, long word, explicit newline
    let shaper = TextShaper.init(alloc);
    defer shaper.deinit();

    // 2a. English word wrap
    const eng = "Hello world from CP graphics";
    let w_eng = shaper.wrapText(alloc, eng, 75.0, 12.0) catch { expect_true(false); return; };
    defer w_eng.deinit(alloc);
    expect_true(w_eng.lines.items.len >= 3);
    expect_true(w_eng.max_line_width <= 75.01);
    expect_true(w_eng.total_height > 0.0);

    // 2b. Hyphen break keeps hyphen at end of line
    const hyph = "ultra-fast-renderer";
    let w_hyph = shaper.wrapText(alloc, hyph, 60.0, 12.0) catch { expect_true(false); return; };
    defer w_hyph.deinit(alloc);
    expect_true(w_hyph.lines.items.len >= 2);
    const first_slice = w_hyph.lines.items[0].slice(hyph);
    expect_true(first_slice.len > 0 && first_slice[first_slice.len - 1] == '-');

    // 2c. CJK + English mixed wrap
    const cjk = "你好世界CP图形渲染引擎测试";
    let w_cjk = shaper.wrapText(alloc, cjk, 52.0, 12.0) catch { expect_true(false); return; };
    defer w_cjk.deinit(alloc);
    expect_true(w_cjk.lines.items.len >= 3);
    expect_true(w_cjk.max_line_width <= 52.01);

    // 2d. Long unbreakable word wraps by character without infinite loop
    const long_word = "Supercalifragilisticexpialidocious";
    let w_long = shaper.wrapText(alloc, long_word, 60.0, 12.0) catch { expect_true(false); return; };
    defer w_long.deinit(alloc);
    expect_true(w_long.lines.items.len >= 4);
    expect_true(w_long.max_line_width <= 60.01);

    // 2e. Explicit newline creates separate lines
    const multi = "Line1\nLine2\nLine3";
    let w_multi = shaper.wrapText(alloc, multi, 500.0, 12.0) catch { expect_true(false); return; };
    defer w_multi.deinit(alloc);
    expect_eq(w_multi.lines.items.len, @as(usize, 3));
    expect_true(std.mem.eql(u8, w_multi.lines.items[0].slice(multi), "Line1"));
    expect_true(std.mem.eql(u8, w_multi.lines.items[1].slice(multi), "Line2"));
    expect_true(std.mem.eql(u8, w_multi.lines.items[2].slice(multi), "Line3"));
});
