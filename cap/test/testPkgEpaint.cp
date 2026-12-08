// Comprehensive test suite for packages/epaint (epaint@0.38.0 pure-CP port)
const std = @import("std");
import {
    Align,
    Pos2,
    pos2,
    Rect,
    Rot2,
    TSTransform,
    Vec2,
    vec2,
    Color32,
    CornerRadius,
    CornerRadiusF32,
    Margin,
    MarginF32,
    rectAddMargin,
    rectSubMargin,
    Stroke,
    StrokeKind,
    PathStroke,
    Shadow,
    RoundedRect,
    Mesh,
    Vertex,
    TextureId,
    WHITE_UV,
    ColorImage,
    FontImage,
    FontColorTransferFunction,
    TextOptions,
    TextureOptions,
    TextureAtlas,
    PreparedDisc,
    TextureManager,
    ImageData,
    TessellationOptions,
    Tessellator,
    Shape,
    CircleShape,
    RectShape,
    EllipseShape,
    PathShape,
    BandPoint,
    BandShape,
    QuadraticBezierShape,
    CubicBezierShape,
    ClippedShape,
    ClippedPrimitive,
    PaintStats,
    EPSILON,
    tessellateShapes,
    freeClippedPrimitives,
    clipMeshToRect,
    inspectMesh,
    tessellateBlurredRoundedRect,
    tessellateShadow,
    BlurShadowOptions,
    multiplyOpacity,
    LineCap,
    LineJoin,
    StyledStrokeOptions,
    ArrowOptions,
    dashedLineSegments,
    dashedLineShapes,
    dottedLineShapes,
    dashPolylinePattern,
    tessellateStyledPolyline,
    tessellateArrow,
    regularPolygonPath,
    starPolygonPath,
    arcPath,
    pieSectorPath,
    evalQuadratic,
    evalCubic,
    splitQuadraticAt,
    splitCubicAt,
    subCurveCubic,
    tightQuadraticBounds,
    tightCubicBounds,
    cubicInflectionPoints,
    cubicCurvature,
    flattenQuadraticAdaptive,
    flattenCubicAdaptive,
    buildCubicArcLut,
    closestPointOnQuadratic,
    closestPointOnCubic,
    cubicToQuadratics,
    elevateQuadraticToCubic,
    colorImageFromRgb,
    cropColorImage,
    blitColorImage,
    blitColorImageAlpha,
    flipColorImageHorizontal,
    flipColorImageVertical,
    rotateColorImage90Cw,
    rotateColorImage90Ccw,
    resizeColorImageNearest,
    resizeColorImageBilinear,
    colorImageToGrayscale,
    fillColorImageRect,
    drawColorImageLine,
    drawColorImageFilledCircle,
    computeColorImageHistogram,
    fontImageToColorImage,
    computeAtlasStats,
    FontDefinitions,
    FontFamily,
    FontId,
    Fonts,
    ViewportKey,
    LayoutJob,
    TextFormat,
    BreakKind,
    ElideMode,
    TabStopConfig,
    TextSelectionRange,
    findBreakOpportunities,
    elideTextToChars,
    computeGalleyMetrics,
    computeSelectionRects,
    generateSelectionMesh,
    generateTextDecorationMesh,
    wordRangeAt,
    moveCursorWordLeft,
    moveCursorWordRight,
    lineRangeAt,
    expandTabsToColumns,
    layoutCursorFromPos,
    caretRectFromLayoutCursor,
} from "../../packages/epaint/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertNear(a: f32, b: f32, eps: f32): !void {
    if (@abs(a - b) > eps) {
        std.debug.print("ASSERT NEAR FAILED: {d} vs {d} (eps={d})\n", .{ a, b, eps });
        return error.TestAssertionFailed;
    }
}

fn testPrimitivesAndStyles(): !void {
    try assertTrue(EPSILON > 0.0 && EPSILON < 1.0e-3);

    const cr = CornerRadius.same(12);
    try assertTrue(cr.nw == 12 && cr.ne == 12 && cr.sw == 12 && cr.se == 12);
    const cr_f = CornerRadiusF32.fromCornerRadius(cr);
    try assertNear(cr_f.nw, 12.0, 1.0e-5);

    const m = Margin.symmetric(10, 20);
    try assertTrue(m.left == 10 && m.right == 10 && m.top == 20 && m.bottom == 20);
    const r0 = Rect.fromMinSize(pos2(10.0, 20.0), vec2(100.0, 50.0));
    const expanded = rectAddMargin(r0, m);
    try assertNear(expanded.width(), 120.0, 1.0e-4);
    try assertNear(expanded.height(), 90.0, 1.0e-4);
    const shrunk = rectSubMargin(expanded, m);
    try assertNear(shrunk.width(), 100.0, 1.0e-4);

    const stroke = Stroke.new(2.5, Color32.fromRgb(255, 128, 0));
    try assertTrue(!stroke.isEmpty());
    try assertNear(stroke.width, 2.5, 1.0e-5);

    const sh_off: [2]i8 = [2, 4];
    const sh = Shadow{ offset: sh_off, blur: 8, spread: 1, color: Color32.fromRgbaUnmultiplied(0, 0, 0, 120) };
    const sh_shape = sh.asShape(r0, cr);
    try assertTrue(sh_shape.blur_width >= 8.0);
}

fn testShapesAndTessellation(alloc: std.mem.Allocator): !void {
    let shapes: std.ArrayListUnmanaged(ClippedShape) = .empty;
    defer {
        for (*cs of shapes.items) cs.deinit(alloc);
        shapes.deinit(alloc);
    }

    const clip = Rect.fromMinSize(pos2(0.0, 0.0), vec2(400.0, 300.0));

    // Circle
    try shapes.append(alloc, ClippedShape{
        clip_rect: clip,
        shape: Shape.circleFilled(pos2(50.0, 50.0), 20.0, Color32.RED),
    });

    // Rounded Rect with stroke & rotation
    const rshape = RectShape.filled(Rect.fromMinSize(pos2(100.0, 20.0), vec2(80.0, 40.0)), CornerRadius.same(6), Color32.BLUE)
        .withAngle(0.25);
    try shapes.append(alloc, ClippedShape{
        clip_rect: clip,
        shape: Shape{ .Rect = rshape },
    });

    // Ellipse
    const eshape = EllipseShape.filled(pos2(240.0, 80.0), vec2(30.0, 15.0), Color32.GREEN).withAngle(0.5);
    try shapes.append(alloc, ClippedShape{
        clip_rect: clip,
        shape: Shape{ .Ellipse = eshape },
    });

    // Line segment
    const seg_pts: [2]Pos2 = [pos2(10.0, 150.0), pos2(200.0, 150.0)];
    try shapes.append(alloc, ClippedShape{
        clip_rect: clip,
        shape: Shape.lineSegment(seg_pts, Stroke.new(3.0, Color32.WHITE)),
    });

    // Closed polygon PathShape
    let poly_pts: std.ArrayListUnmanaged(Pos2) = .empty;
    defer poly_pts.deinit(alloc);
    try poly_pts.append(alloc, pos2(50.0, 200.0));
    try poly_pts.append(alloc, pos2(120.0, 200.0));
    try poly_pts.append(alloc, pos2(85.0, 260.0));
    try shapes.append(alloc, ClippedShape{
        clip_rect: clip,
        shape: Shape{ .Path = try PathShape.convexPolygon(alloc, poly_pts.items, Color32.YELLOW, PathStroke.fromStroke(Stroke.new(1.5, Color32.WHITE))) },
    });

    // Opacity transform
    multiplyOpacity(&shapes.items[0].shape, 0.5);

    let stats = PaintStats.fromShapes(shapes.items);
    try assertTrue(stats.shapes.num_elements >= 5);

    const no_discs: [0]PreparedDisc = [];
    const font_sz: [2]usize = [1024, 32];
    let prims = try tessellateShapes(alloc, 1.0, TessellationOptions.default(), font_sz, &no_discs, shapes.items);
    defer freeClippedPrimitives(alloc, &prims);
    try assertTrue(prims.items.len >= 1);

    stats.withClippedPrimitives(prims.items);
    try assertTrue(stats.vertices.num_elements > 20);
    try assertTrue(stats.indices.num_elements > 30);

    // Clip mesh & inspect report
    switch (prims.items[0].primitive) {
        .Mesh m => {
            const report = inspectMesh(&m);
            try assertTrue(report.num_vertices == m.vertices.items.len);
            try assertTrue(report.num_triangles * 3 == m.indices.items.len);
            let clipped = try clipMeshToRect(alloc, &m, Rect.fromMinSize(pos2(0.0, 0.0), vec2(150.0, 150.0)));
            defer clipped.deinit(alloc);
            try assertTrue(clipped.vertices.items.len > 0);
        },
        else => return error.TestAssertionFailed,
    }

    // Blurred rounded rect & shadow tessellation
    let blur_mesh = Mesh.default();
    defer blur_mesh.deinit(alloc);
    try tessellateBlurredRoundedRect(
        alloc,
        RoundedRect.new(Rect.fromMinSize(pos2(20.0, 20.0), vec2(60.0, 40.0)), CornerRadiusF32.same(8.0)),
        10.0,
        Color32.BLACK,
        BlurShadowOptions.default(),
        &blur_mesh,
    );
    try assertTrue(blur_mesh.vertices.items.len > 0 && blur_mesh.indices.items.len > 0);

    let shadow_mesh = Mesh.default();
    defer shadow_mesh.deinit(alloc);
    const sh2_off: [2]i8 = [4, 4];
    try tessellateShadow(
        alloc,
        Shadow{ offset: sh2_off, blur: 8, spread: 2, color: Color32.fromRgbaUnmultiplied(0, 0, 0, 100) },
        Rect.fromMinSize(pos2(20.0, 20.0), vec2(60.0, 40.0)),
        CornerRadius.same(6),
        BlurShadowOptions.default(),
        &shadow_mesh,
    );
    try assertTrue(shadow_mesh.vertices.items.len > 0);
}

fn testDashedLinesAndPolygons(alloc: std.mem.Allocator): !void {
    const line: [2]Pos2 = [pos2(0.0, 0.0), pos2(100.0, 0.0)];
    let segs = try dashedLineSegments(alloc, &line, 10.0, 10.0, 0.0);
    defer segs.deinit(alloc);
    try assertTrue(segs.items.len == 5);
    try assertNear(segs.items[0].start.x, 0.0, 1.0e-4);
    try assertNear(segs.items[0].end.x, 10.0, 1.0e-4);

    let dshapes = try dashedLineShapes(alloc, &line, Stroke.new(2.0, Color32.WHITE), 10.0, 5.0, 2.0);
    defer {
        for (*s of dshapes.items) s.deinit(alloc);
        dshapes.deinit(alloc);
    }
    try assertTrue(dshapes.items.len >= 6);

    let dots = try dottedLineShapes(alloc, &line, Color32.RED, 20.0, 2.0);
    defer {
        for (*s of dots.items) s.deinit(alloc);
        dots.deinit(alloc);
    }
    try assertTrue(dots.items.len == 6);

    const pat: [4]f32 = [12.0, 4.0, 4.0, 4.0];
    let psegs = try dashPolylinePattern(alloc, &line, &pat, 0.0);
    defer psegs.deinit(alloc);
    try assertTrue(psegs.items.len >= 8);

    // Styled polyline with round caps & miter/round/bevel joins
    const bend: [3]Pos2 = [pos2(0.0, 0.0), pos2(50.0, 0.0), pos2(50.0, 50.0)];
    let styled_mesh = Mesh.default();
    defer styled_mesh.deinit(alloc);
    try tessellateStyledPolyline(
        alloc,
        &bend,
        StyledStrokeOptions.fromStroke(Stroke.new(6.0, Color32.WHITE)).withCap(.Round).withJoin(.Miter),
        &styled_mesh,
    );
    try assertTrue(styled_mesh.vertices.items.len > 16);

    // Arrowhead
    let arrow_mesh = Mesh.default();
    defer arrow_mesh.deinit(alloc);
    try tessellateArrow(alloc, pos2(10.0, 10.0), vec2(80.0, 20.0), ArrowOptions{}, &arrow_mesh);
    try assertTrue(arrow_mesh.indices.items.len == 9);

    // Geometric path builders
    let hex = try regularPolygonPath(alloc, pos2(50.0, 50.0), 25.0, 6, 0.0);
    defer hex.deinit(alloc);
    try assertTrue(hex.items.len == 6);

    let star = try starPolygonPath(alloc, pos2(50.0, 50.0), 30.0, 12.0, 5, 0.0);
    defer star.deinit(alloc);
    try assertTrue(star.items.len == 10);

    let arc = try arcPath(alloc, pos2(0.0, 0.0), 20.0, 0.0, std.math.pi, 8);
    defer arc.deinit(alloc);
    try assertTrue(arc.items.len == 9);

    let pie = try pieSectorPath(alloc, pos2(0.0, 0.0), 20.0, 0.0, std.math.pi * 0.5, 6);
    defer pie.deinit(alloc);
    try assertTrue(pie.items.len == 8);
}

fn testBezierMath(alloc: std.mem.Allocator): !void {
    const q: [3]Pos2 = [pos2(0.0, 0.0), pos2(50.0, 100.0), pos2(100.0, 0.0)];
    const mid_q = evalQuadratic(q, 0.5);
    try assertNear(mid_q.x, 50.0, 1.0e-4);
    try assertNear(mid_q.y, 50.0, 1.0e-4);

    const qs = splitQuadraticAt(q, 0.5);
    try assertNear(qs.left[2].y, 50.0, 1.0e-4);
    try assertNear(qs.right[0].y, 50.0, 1.0e-4);

    const qb = tightQuadraticBounds(q);
    try assertNear(qb.min.x, 0.0, 1.0e-4);
    try assertNear(qb.max.x, 100.0, 1.0e-4);
    try assertNear(qb.max.y, 50.0, 1.0e-4);

    // S-curve cubic with inflection point at t = 0.5
    const c: [4]Pos2 = [pos2(0.0, 0.0), pos2(30.0, 100.0), pos2(70.0, -100.0), pos2(100.0, 0.0)];
    const infl = cubicInflectionPoints(c);
    try assertTrue(infl.count >= 1);
    try assertNear(infl.roots[0], 0.5, 1.0e-2);
    try assertNear(cubicCurvature(c, 0.5), 0.0, 1.0e-2);

    const cb = tightCubicBounds(c);
    try assertTrue(cb.min.y < -15.0 && cb.max.y > 15.0);

    const cs = splitCubicAt(c, 0.5);
    const sub = subCurveCubic(c, 0.25, 0.75);
    try assertNear(evalCubic(cs.left, 1.0).x, evalCubic(c, 0.5).x, 1.0e-3);
    try assertNear(sub[0].x, evalCubic(c, 0.25).x, 1.0e-3);

    let flat_q = try flattenQuadraticAdaptive(alloc, q, 0.5);
    defer flat_q.deinit(alloc);
    try assertTrue(flat_q.items.len >= 5);

    let flat_c = try flattenCubicAdaptive(alloc, c, 0.5);
    defer flat_c.deinit(alloc);
    try assertTrue(flat_c.items.len >= 9);

    let lut = try buildCubicArcLut(alloc, c, 64);
    defer lut.deinit(alloc);
    try assertTrue(lut.total_length > 100.0);
    const t_half = lut.tAtFraction(0.5);
    try assertNear(t_half, 0.5, 0.05);

    const closest_q = closestPointOnQuadratic(q, pos2(50.0, 60.0), 32);
    try assertNear(closest_q.t, 0.5, 1.0e-2);
    try assertNear(closest_q.distance, 10.0, 0.2);

    const closest_c = closestPointOnCubic(c, pos2(50.0, 0.0), 32);
    try assertNear(closest_c.t, 0.5, 0.05);

    let quads = try cubicToQuadratics(alloc, c, 0.5);
    defer quads.deinit(alloc);
    try assertTrue(quads.items.len >= 2);

    const elevated = elevateQuadraticToCubic(q);
    try assertNear(evalCubic(elevated, 0.5).y, 50.0, 1.0e-4);
}

fn testImagesAndTextures(alloc: std.mem.Allocator): !void {
    const rgb: [12]u8 = [
        255, 0, 0,   0, 255, 0,
        0, 0, 255,   255, 255, 255,
    ];
    const sz2: [2]usize = [2, 2];
    const sz4: [2]usize = [4, 4];
    const sz6: [2]usize = [6, 6];
    const sz16: [2]usize = [16, 16];
    const sz_atlas: [2]usize = [256, 64];
    const org1: [2]usize = [1, 1];
    const org2: [2]usize = [2, 2];
    const org10: [2]usize = [10, 10];
    const org12: [2]usize = [12, 12];

    let img = try colorImageFromRgb(alloc, sz2, &rgb);
    defer img.deinit(alloc);
    try assertTrue(img.pixels.items.len == 4);
    try assertTrue(img.pixels.items[0].r() == 255 && img.pixels.items[1].g() == 255);

    let flipped_h = try flipColorImageHorizontal(alloc, &img);
    defer flipped_h.deinit(alloc);
    try assertTrue(flipped_h.pixels.items[0].g() == 255);

    let flipped_v = try flipColorImageVertical(alloc, &img);
    defer flipped_v.deinit(alloc);
    try assertTrue(flipped_v.pixels.items[0].b() == 255);

    let rot_cw = try rotateColorImage90Cw(alloc, &img);
    defer rot_cw.deinit(alloc);
    let rot_back = try rotateColorImage90Ccw(alloc, &rot_cw);
    defer rot_back.deinit(alloc);
    try assertTrue(rot_back.pixels.items[0].eql(img.pixels.items[0]));

    let resized_nn = try resizeColorImageNearest(alloc, &img, sz4);
    defer resized_nn.deinit(alloc);
    try assertTrue(resized_nn.pixels.items.len == 16);

    let resized_bl = try resizeColorImageBilinear(alloc, &img, sz6);
    defer resized_bl.deinit(alloc);
    try assertTrue(resized_bl.pixels.items.len == 36);

    let cropped = try cropColorImage(alloc, &resized_nn, org1, sz2);
    defer cropped.deinit(alloc);
    try assertTrue(cropped.pixels.items.len == 4);

    let gray = try colorImageToGrayscale(alloc, &img);
    defer gray.deinit(alloc);
    try assertTrue(gray.pixels.items[3].r() == 255);

    let canvas = try ColorImage.filled(alloc, sz16, Color32.BLACK);
    defer canvas.deinit(alloc);
    fillColorImageRect(&canvas, org2, sz4, Color32.RED);
    drawColorImageLine(&canvas, 0, 0, 15, 15, Color32.WHITE);
    drawColorImageFilledCircle(&canvas, 8.0, 8.0, 3.0, Color32.BLUE);
    blitColorImage(&canvas, &img, org10);
    blitColorImageAlpha(&canvas, &img, org12);
    const hist = computeColorImageHistogram(&canvas);
    try assertTrue(hist.opaque_pixels == 256);

    let fimg = try FontImage.new(sz4, alloc);
    defer fimg.deinit(alloc);
    fimg.pixels.items[0] = 1.0;
    let tinted = try fontImageToColorImage(alloc, &fimg, Color32.WHITE, .Off);
    defer tinted.deinit(alloc);
    try assertTrue(tinted.pixels.items[0].a() == 255 && tinted.pixels.items[1].a() == 0);

    // TextureAtlas & TextureManager
    let atlas = try TextureAtlas.new(alloc, sz_atlas, TextOptions.default());
    defer atlas.deinit(alloc);
    const astats = computeAtlasStats(&atlas);
    try assertTrue(astats.width == 256 && astats.height == 64);

    let tm = TextureManager.default();
    defer tm.deinit(alloc);
    const tid = try tm.allocTexture(alloc, "test_tex", ImageData{ .Color = try img.clone(alloc) }, TextureOptions.LINEAR);
    try assertTrue(tm.meta(tid) != null);
}

fn testTextLayoutAndExtensions(alloc: std.mem.Allocator): !void {
    // Line break opportunities
    let breaks = try findBreakOpportunities(alloc, "hello-world foo\nbar");
    defer breaks.deinit(alloc);
    try assertTrue(breaks.items.len >= 3);

    // Elide modes
    const e_end = try elideTextToChars(alloc, "hello world", 8, .End, "...");
    defer alloc.free(e_end);
    try assertTrue(std.mem.eql(u8, e_end, "hello..."));

    const e_mid = try elideTextToChars(alloc, "hello world", 7, .Middle, "...");
    defer alloc.free(e_mid);
    try assertTrue(std.mem.eql(u8, e_mid, "he...ld"));

    const e_start = try elideTextToChars(alloc, "hello world", 8, .Start, "...");
    defer alloc.free(e_start);
    try assertTrue(std.mem.eql(u8, e_start, "...world"));

    // Word & line cursor navigation
    const wr = try wordRangeAt(alloc, "alpha beta_2 gamma", 7);
    try assertTrue(wr.start == 6 && wr.end == 12);
    try assertTrue((try moveCursorWordLeft(alloc, "alpha beta", 10)) == 6);
    try assertTrue((try moveCursorWordRight(alloc, "alpha beta", 0)) == 6);
    const lr = try lineRangeAt(alloc, "line1\nline2\nline3", 8);
    try assertTrue(lr.start == 6 && lr.end == 11);

    // Tab expansion
    const expanded = try expandTabsToColumns(alloc, "a\tb\tc", TabStopConfig{ tab_width: 4 });
    defer alloc.free(expanded);
    try assertTrue(std.mem.eql(u8, expanded, "a   b   c"));

    // Fonts + LayoutJob + Galley + Selection & Decoration meshes
    // Note: Fonts.new takes ownership of `defs` and frees it in `fonts.deinit(alloc)`.
    const defs = try FontDefinitions.default(alloc);
    let fonts = try Fonts.new(alloc, 1.0, 2048, TextOptions.default(), defs);
    defer fonts.deinit(alloc);

    let job = LayoutJob.default();
    try job.append(alloc, "Hello epaint\nSecond line", 0.0, TextFormat.simple(FontId.proportional(14.0), Color32.WHITE));
    const galley = try fonts.layoutJob(alloc, ViewportKey.new(1.0), job);
    try assertTrue(galley.rows.items.len == 2);

    const metrics = computeGalleyMetrics(galley);
    try assertTrue(metrics.row_count == 2 && metrics.glyph_count > 10);

    const sel = TextSelectionRange.ordered(2, 16);
    let sel_rects = try computeSelectionRects(alloc, galley, sel);
    defer sel_rects.deinit(alloc);
    try assertTrue(sel_rects.items.len >= 1);

    let sel_mesh = try generateSelectionMesh(alloc, galley, sel, Color32.fromRgbaUnmultiplied(80, 120, 255, 100));
    defer sel_mesh.deinit(alloc);
    try assertTrue(sel_mesh.vertices.items.len >= 4);

    let deco_mesh = try generateTextDecorationMesh(alloc, galley, Stroke.new(1.0, Color32.WHITE), 0.9);
    defer deco_mesh.deinit(alloc);
    try assertTrue(deco_mesh.vertices.items.len >= 8);

    const lc = layoutCursorFromPos(galley, pos2(10.0, 5.0));
    const caret = caretRectFromLayoutCursor(galley, lc, 1.5);
    try assertTrue(caret.height() > 0.0);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testPrimitivesAndStyles();
    try testShapesAndTessellation(alloc);
    try testDashedLinesAndPolygons(alloc);
    try testBezierMath(alloc);
    try testImagesAndTextures(alloc);
    try testTextLayoutAndExtensions(alloc);
    std.debug.print("PASS: testPkgEpaint\n", .{});
}
