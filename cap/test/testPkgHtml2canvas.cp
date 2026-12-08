// cap/test/testPkgHtml2canvas.cp — Comprehensive unit tests for html2canvas@1.4.1
const std = @import("std");
import { test, expect } from "cap:test";
import {
    contains, hasFlag, setFlag, clearFlag,
    Logger, LoggerOptions,
    Features,
    Cache, ResourceOptions, CacheEntryKind, isInlineImage, isInlineBase64Image, isBlobImage, isSvg, extractOrigin,
    Context, ContextOptions,
    Tokenizer, TokenType, Parser, freeCSSValueList, parseFunctionArgs, freeFunctionArgs,
    isIdentToken, isDimensionToken, isFunctionValue,
    deg, grad, rad, turn, parseAngle,
    LengthPercentage, LengthUnit, getAbsoluteValue,
    parseTime,
    COLOR_TRANSPARENT, COLOR_BLACK, COLOR_WHITE, COLOR_RED, COLOR_BLUE,
    pack, packBytes, unpack, isTransparent, asString, parseHexColor, parseColor, lookupNamedColor,
    ListStyleType, createCounterText, CounterState,
    CSSImageType, parseImage, processColorStops, calculateGradientDirection, calculateRadius,
    DISPLAY_BLOCK, DISPLAY_INLINE, DISPLAY_FLEX, DISPLAY_NONE,
    BorderStyle, Position, TextAlign, TextTransform, Visibility, WordBreak, OverflowWrap,
    RawCSSDeclaration, CSSParsedDeclaration,
    Bounds, parseDocumentSize,
    applyTextTransform, breakText, layoutTextBounds,
    DomDocument, NO_DOM_NODE,
    parseTree, DocumentCloner, CloneOptions, IGNORE_ATTRIBUTE,
    Vector, BezierCurve, BoundCurves, calculateBorderBoxPath, calculatePaddingBoxPath,
    BorderSide, getShadedBorderColor,
    parseStackingContexts,
    Canvas2D,
    Html2CanvasOptions, html2canvas,
} from "html2canvas";

test("html2canvas core: bitwise, logger, features, cache-storage", () => {
    const alloc = std.testing.allocator;

    // Bitwise helpers
    let flags: u32 = 0;
    flags = setFlag(flags, 4);
    flags = setFlag(flags, 8);
    expect(contains(flags, 4)).toBe(true);
    expect(hasFlag(flags, 12)).toBe(true);
    flags = clearFlag(flags, 4);
    expect(contains(flags, 4)).toBe(false);
    expect(contains(flags, 8)).toBe(true);

    // Logger
    let logger = Logger.init(alloc, LoggerOptions { id: "#test", enabled: true });
    defer logger.deinit();
    logger.debug("debug msg");
    logger.info("info msg");
    logger.warn("warn msg");
    logger.errorLog("err msg");
    expect(logger.entryCount() == 4).toBe(true);
    logger.clear();
    expect(logger.entryCount() == 0).toBe(true);

    // Features
    const feat = Features.defaultFeatures();
    expect(feat.supportsForeignObject()).toBe(true);
    expect(feat.supportsCors()).toBe(true);

    // Cache & URL helpers
    expect(isInlineImage("data:image/png;base64,AAA")).toBe(true);
    expect(isInlineBase64Image("data:image/png;base64,AAA")).toBe(true);
    expect(isBlobImage("blob:https://example.com/123")).toBe(true);
    expect(isSvg("https://example.com/icon.svg")).toBe(true);
    expect(isSvg("data:image/svg+xml,<svg/>")).toBe(true);
    expect(std.mem.eql(u8, extractOrigin("https://example.com/a/b"), "https://example.com")).toBe(true);

    let cache = Cache.init(alloc, ResourceOptions { use_cors: true, proxy: "https://proxy.test/get" }, "https://example.com");
    defer cache.deinit();
    expect(cache.isSameOrigin("https://example.com/img.png")).toBe(true);
    expect(cache.isSameOrigin("https://other.com/img.png")).toBe(false);
    expect(try cache.addImage("https://example.com/logo.png")).toBe(true);
    expect(cache.has("https://example.com/logo.png")).toBe(true);

    const proxy_url = try cache.buildProxyUrl("https://other.com/x.png", alloc);
    defer alloc.free(proxy_url);
    expect(std.mem.startsWith(u8, proxy_url, "https://proxy.test/get?url=")).toBe(true);
});

test("html2canvas css/syntax: tokenizer & parser", () => {
    const alloc = std.testing.allocator;

    let tok = Tokenizer.init(alloc);
    defer tok.deinit();
    try tok.write("/* comment */ 12px 50% #ff00aa \"hello\" rgb(10, 20, 30)");
    let tokens = try tok.read();
    defer {
        let i: usize = 0;
        while (i < tokens.items.len) {
            tokens.items[i].deinit(alloc);
            i += 1;
        }
        tokens.deinit(alloc);
    }
    expect(tokens.items.len > 6).toBe(true);

    // Parse single function value
    let fn_val = try Parser.parseValue(alloc, "linear-gradient(45deg, red, blue 50%)");
    defer fn_val.deinit(alloc);
    expect(isFunctionValue(fn_val)).toBe(true);
    expect(std.mem.eql(u8, fn_val.name, "linear-gradient")).toBe(true);

    let args = try parseFunctionArgs(alloc, fn_val.values.items);
    defer freeFunctionArgs(alloc, &args);
    expect(args.items.len == 3).toBe(true);
    expect(isDimensionToken(args.items[0].items.items[0])).toBe(true);
    expect(isIdentToken(args.items[1].items.items[0])).toBe(true);
});

test("html2canvas css/types: color, angle, length, time", () => {
    const alloc = std.testing.allocator;

    // Named colors
    expect((lookupNamedColor("rebeccapurple") orelse 0) == 0x663399ff).toBe(true);
    expect((lookupNamedColor("RED") orelse 0) == COLOR_RED).toBe(true);
    expect(isTransparent(COLOR_TRANSPARENT)).toBe(true);
    expect(isTransparent(COLOR_WHITE)).toBe(false);

    // Hex colors (3, 4, 6, 8)
    expect((parseHexColor("f00") orelse 0) == 0xff0000ff).toBe(true);
    expect((parseHexColor("0f08") orelse 0) == 0x00ff0088).toBe(true);
    expect((parseHexColor("112233") orelse 0) == 0x112233ff).toBe(true);
    expect((parseHexColor("11223344") orelse 0) == 0x11223344).toBe(true);

    // rgb / rgba / hsl / hsla
    expect(try parseColor(alloc, "rgb(255, 128, 0)") == packBytes(255, 128, 0, 255)).toBe(true);
    expect(try parseColor(alloc, "rgba(10, 20, 30, 0.5)") == pack(10.0, 20.0, 30.0, 0.5)).toBe(true);
    const hsl_red = try parseColor(alloc, "hsl(0deg, 100%, 50%)");
    const rgba_red = unpack(hsl_red);
    expect(rgba_red.r == 255 && rgba_red.g == 0 && rgba_red.b == 0 && rgba_red.a == 255).toBe(true);

    const col_str = try asString(alloc, packBytes(12, 34, 56, 255));
    defer alloc.free(col_str);
    expect(std.mem.eql(u8, col_str, "rgb(12,34,56)")).toBe(true);

    // Angles
    expect(@abs(deg(180.0) - 3.14159265358979323846) < 0.0001).toBe(true);
    expect(@abs(grad(200.0) - deg(180.0)) < 0.0001).toBe(true);
    expect(@abs(turn(0.5) - deg(180.0)) < 0.0001).toBe(true);
    expect(@abs(rad(1.5) - 1.5) < 0.0001).toBe(true);

    let ang_val = try Parser.parseValue(alloc, "90deg");
    defer ang_val.deinit(alloc);
    expect(@abs(parseAngle(ang_val) - deg(90.0)) < 0.0001).toBe(true);

    // Length & Time
    expect(@abs(getAbsoluteValue(LengthPercentage.percent(50.0), 200.0) - 100.0) < 0.001).toBe(true);
    expect(@abs(getAbsoluteValue(LengthPercentage { number: 72.0, unit: LengthUnit.Pt }, 100.0) - 96.0) < 0.001).toBe(true);

    let t_val = try Parser.parseValue(alloc, "2.5s");
    defer t_val.deinit(alloc);
    expect(@abs(parseTime(t_val) - 2500.0) < 0.001).toBe(true);
});

test("html2canvas css/types: counters & gradients", () => {
    const alloc = std.testing.allocator;

    // Counter formatting
    const r42 = try createCounterText(alloc, 42, ListStyleType.UpperRoman, false);
    defer alloc.free(r42);
    expect(std.mem.eql(u8, r42, "XLII")).toBe(true);

    const a27 = try createCounterText(alloc, 27, ListStyleType.LowerAlpha, false);
    defer alloc.free(a27);
    expect(std.mem.eql(u8, a27, "aa")).toBe(true);

    const lz5 = try createCounterText(alloc, 5, ListStyleType.DecimalLeadingZero, true);
    defer alloc.free(lz5);
    expect(std.mem.eql(u8, lz5, "05. ")).toBe(true);

    // CounterState
    let cs = CounterState.init(alloc);
    defer cs.deinit();
    try cs.reset("section", 1);
    try cs.increment("section", 1);
    try cs.reset("section", 3);
    const nested = try cs.formatCounters(alloc, "section", ".", ListStyleType.Decimal);
    defer alloc.free(nested);
    expect(std.mem.eql(u8, nested, "2.3")).toBe(true);
    cs.pop("section");
    expect(cs.getCounterValue("section") == 2).toBe(true);

    // Linear & Radial Gradients
    let lg_val = try Parser.parseValue(alloc, "linear-gradient(to right, #ff0000, #00ff00, #0000ff)");
    defer lg_val.deinit(alloc);
    let lg = try parseImage(alloc, lg_val);
    defer lg.deinit(alloc);
    expect(lg.kind == CSSImageType.LinearGradient).toBe(true);
    expect(lg.stops.items.len == 3).toBe(true);

    const line = calculateGradientDirection(lg.angle, 100.0, 50.0);
    expect(@abs(line.line_length - 100.0) < 0.01).toBe(true);
    let stops = try processColorStops(alloc, lg.stops.items, line.line_length);
    defer stops.deinit(alloc);
    expect(stops.items.len == 3).toBe(true);
    expect(@abs(stops.items[1].stop - 0.5) < 0.001).toBe(true);

    let rg_val = try Parser.parseValue(alloc, "radial-gradient(circle closest-side at 50% 50%, white, black)");
    defer rg_val.deinit(alloc);
    let rg = try parseImage(alloc, rg_val);
    defer rg.deinit(alloc);
    expect(rg.kind == CSSImageType.RadialGradient).toBe(true);
    const rgeom = calculateRadius(rg, 100.0, 60.0);
    expect(@abs(rgeom.rx - 30.0) < 0.01).toBe(true);
});

test("html2canvas css/declaration & layout: styles, bounds, text", () => {
    const alloc = std.testing.allocator;

    const raw = RawCSSDeclaration {
        background_color: "#336699",
        border_top_width: "2px",
        border_top_style: "solid",
        border_top_color: "red",
        border_top_left_radius: "8px",
        box_shadow: "2px 4px 6px rgba(0, 0, 0, 0.5)",
        display: "flex",
        opacity: "0.75",
        position: "relative",
        transform: "translate(10px, 20px)",
        z_index: "5",
        text_transform: "uppercase",
    };
    let parsed = try CSSParsedDeclaration.parse(alloc, raw);
    defer parsed.deinit();

    expect(parsed.background_color == 0x336699ff).toBe(true);
    expect(parsed.border_top_style == BorderStyle.Solid).toBe(true);
    expect(parsed.border_top_width == 2.0).toBe(true);
    expect(parsed.box_shadow.items.len == 1).toBe(true);
    expect(contains(parsed.display, DISPLAY_FLEX)).toBe(true);
    expect(parsed.isVisible()).toBe(true);
    expect(parsed.isPositionedWithZIndex()).toBe(true);
    expect(parsed.isTransformed()).toBe(true);
    expect(parsed.z_index.order == 5).toBe(true);

    // Bounds & Text layout
    const b1 = Bounds.init(0.0, 0.0, 100.0, 100.0);
    const b2 = Bounds.init(50.0, 50.0, 100.0, 100.0);
    const inter = b1.intersect(b2);
    expect(inter.width == 50.0 && inter.height == 50.0).toBe(true);
    expect(b1.containsPoint(25.0, 25.0)).toBe(true);

    const doc_sz = parseDocumentSize(800.0, 1024.0, 800.0, 900.0, 600.0, 1200.0, 600.0, 700.0);
    expect(doc_sz.width == 1024.0 && doc_sz.height == 1200.0).toBe(true);

    const upper = try applyTextTransform(alloc, "hello world", TextTransform.Uppercase);
    defer alloc.free(upper);
    expect(std.mem.eql(u8, upper, "HELLO WORLD")).toBe(true);

    const cap = try applyTextTransform(alloc, "hello world", TextTransform.Capitalize);
    defer alloc.free(cap);
    expect(std.mem.eql(u8, cap, "Hello World")).toBe(true);

    let tb = try layoutTextBounds(alloc, "hello world", Bounds.init(0.0, 0.0, 200.0, 50.0), 16.0, 20.0, 0.0, TextTransform.None, WordBreak.Normal, OverflowWrap.Normal);
    defer {
        let i: usize = 0;
        while (i < tb.items.len) {
            tb.items[i].deinit(alloc);
            i += 1;
        }
        tb.deinit(alloc);
    }
    expect(tb.items.len == 2).toBe(true);
});

test("html2canvas render & e2e: geometry, stacking context, CanvasRenderer & ForeignObjectRenderer", () => {
    const alloc = std.testing.allocator;

    // Bezier curve & BoundCurves
    const curve = BezierCurve.init(Vector.init(0.0, 10.0), Vector.init(0.0, 5.0), Vector.init(5.0, 0.0), Vector.init(10.0, 0.0));
    const mid = curve.eval(0.5);
    expect(mid.x > 0.0 && mid.x < 10.0 && mid.y > 0.0 && mid.y < 10.0).toBe(true);
    const rev = curve.reverse();
    expect(rev.start.eql(curve.end)).toBe(true);

    const shaded = getShadedBorderColor(packBytes(100, 100, 100, 255), BorderStyle.Inset, BorderSide.Top);
    expect(unpack(shaded).r < 100).toBe(true);

    // Build a realistic DOM document with background, borders, z-index layers, ignored element, and text
    let doc = DomDocument.init(alloc);
    defer doc.deinit();

    const html_id = try doc.createElement("html", Bounds.init(0.0, 0.0, 120.0, 80.0), RawCSSDeclaration {
        background_color: "#ffffff",
    });
    const body_id = try doc.createElement("body", Bounds.init(0.0, 0.0, 120.0, 80.0), RawCSSDeclaration {
        background_color: "#f0f0f0",
    });
    try doc.appendChild(html_id, body_id);

    const card_id = try doc.createElement("div", Bounds.init(10.0, 10.0, 100.0, 60.0), RawCSSDeclaration {
        background_color: "#ff0000",
        border_top_width: "2px",
        border_top_style: "solid",
        border_top_color: "#0000ff",
        position: "relative",
        z_index: "1",
    });
    try doc.appendChild(body_id, card_id);

    const overlay_id = try doc.createElement("div", Bounds.init(20.0, 20.0, 40.0, 30.0), RawCSSDeclaration {
        background_color: "#00ff00",
        position: "absolute",
        z_index: "10",
    });
    try doc.appendChild(body_id, overlay_id);

    const ignored_id = try doc.createElement("div", Bounds.init(0.0, 0.0, 120.0, 80.0), RawCSSDeclaration {
        background_color: "#000000",
    });
    try doc.setAttribute(ignored_id, IGNORE_ATTRIBUTE, "true");
    try doc.appendChild(body_id, ignored_id);

    const txt_id = try doc.createTextNode("Hi", Bounds.init(15.0, 15.0, 40.0, 20.0));
    try doc.appendChild(card_id, txt_id);

    // Run full html2canvas software render
    let res = try html2canvas(alloc, &doc, body_id, Html2CanvasOptions {
        width: 120.0,
        height: 80.0,
        scale: 1.0,
    });
    defer res.deinit();

    expect(res.canvas.width == 120 && res.canvas.height == 80).toBe(true);
    expect(res.ignored_nodes == 1).toBe(true);
    // Top border of card at (15, 10) should be blue
    expect(res.canvas.getPixel(15, 10) == COLOR_BLUE).toBe(true);
    // Overlay (z-index: 10) at (30, 30) should be green on top of red card
    expect(res.canvas.getPixel(30, 30) == packBytes(0, 255, 0, 255)).toBe(true);
    // Red card region outside overlay at (80, 40) should be red
    expect(res.canvas.getPixel(80, 40) == COLOR_RED).toBe(true);

    // PPM export sanity check
    const ppm = try res.canvas.toPpm(alloc);
    defer alloc.free(ppm);
    expect(std.mem.startsWith(u8, ppm, "P6\n120 80\n255\n")).toBe(true);

    // ForeignObject rendering path
    let fo_res = try html2canvas(alloc, &doc, body_id, Html2CanvasOptions {
        width: 120.0,
        height: 80.0,
        foreign_object_rendering: true,
    });
    defer fo_res.deinit();
    expect(std.mem.indexOf(u8, fo_res.svg_markup, "<foreignObject") != null).toBe(true);
    expect(std.mem.indexOf(u8, fo_res.svg_markup, "Hi") != null).toBe(true);
});
