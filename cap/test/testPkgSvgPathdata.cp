// Tests for svg-pathdata (npm/svg-pathdata@9.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    SVGPathData,
    SvgPathError,
    MOVE_TO,
    LINE_TO,
    CURVE_TO,
    ARC,
    CLOSE_PATH,
    createEllipse,
    createRect,
    createPolyline,
    createPolygon,
} from "svg-pathdata";

fn approx(a: f64, b: f64, eps: f64): bool {
    return @abs(a - b) <= eps;
}

test("svg-pathdata: parse, implicit L after M, compact arc flags, and encode", () => {
    const alloc = std.testing.allocator;
    let pd = try SVGPathData.parse(alloc, "M10,20 30-40 h10 v-5 a25,25 0 0150,0 Z");
    defer pd.deinit();

    const cmds = pd.slice();
    expect(cmds.len).toBe(6);
    expect(cmds[0].cmd_type).toBe(MOVE_TO);
    expect(cmds[0].x == 10.0 and cmds[0].y == 20.0).toBe(true);
    expect(cmds[1].cmd_type).toBe(LINE_TO);
    expect(cmds[1].x == 30.0 and cmds[1].y == -40.0).toBe(true);
    expect(cmds[4].cmd_type).toBe(ARC);
    expect(cmds[4].lArcFlag).toBe(0);
    expect(cmds[4].sweepFlag).toBe(1);
    expect(cmds[4].x == 50.0 and cmds[4].y == 0.0).toBe(true);
    expect(cmds[5].cmd_type).toBe(CLOSE_PATH);

    const encoded = try pd.encode();
    defer alloc.free(encoded);
    expect(std.mem.eql(u8, encoded, "M10 20L30 -40h10v-5a25 25 0 0 1 50 0z")).toBe(true);
});

test("svg-pathdata: toAbs, toRel, translate, scale, rotate, and bounds", () => {
    const alloc = std.testing.allocator;
    let pd = try SVGPathData.parse(alloc, "M0 0 l10 0 l0 20 l-10 0 Z");
    defer pd.deinit();

    * = try pd.toAbs();
    * = try pd.translate(5.0, 10.0);
    * = try pd.scale(2.0, 2.0);
    const b = try pd.getBounds();
    expect(approx(b.minX, 10.0, 1e-6)).toBe(true);
    expect(approx(b.maxX, 30.0, 1e-6)).toBe(true);
    expect(approx(b.minY, 20.0, 1e-6)).toBe(true);
    expect(approx(b.maxY, 60.0, 1e-6)).toBe(true);

    * = try pd.toRel();
    expect(pd.slice()[1].relative).toBe(true);
    expect(approx(pd.slice()[1].x, 20.0, 1e-6)).toBe(true);
});

test("svg-pathdata: normalizeST, qtToC, aToC, annotateArcs, sanitize, removeCollinear, reverse", () => {
    const alloc = std.testing.allocator;

    // Quadratic & smooth quadratic to cubic
    let qpd = try SVGPathData.parse(alloc, "M0 0 Q10 20 20 0 T40 0");
    defer qpd.deinit();
    * = try qpd.qtToC();
    expect(qpd.slice()[1].cmd_type).toBe(CURVE_TO);
    expect(qpd.slice()[2].cmd_type).toBe(CURVE_TO);

    // Elliptical arc annotation & conversion to cubic Beziers
    let apd = try SVGPathData.parse(alloc, "M0 0 A50 50 0 0 1 100 0");
    defer apd.deinit();
    * = try apd.annotateArcs();
    expect(approx(apd.slice()[1].cX.?, 50.0, 1e-6)).toBe(true);
    expect(approx(apd.slice()[1].cY.?, 0.0, 1e-6)).toBe(true);
    const ab = try apd.getBounds();
    expect(approx(ab.minX, 0.0, 1e-4)).toBe(true);
    expect(approx(ab.maxX, 100.0, 1e-4)).toBe(true);
    expect(approx(ab.minY, -50.0, 1e-4)).toBe(true);
    expect(approx(ab.maxY, 0.0, 1e-4)).toBe(true);

    * = try apd.aToC();
    expect(apd.slice().len >= 3).toBe(true);
    expect(apd.slice()[1].cmd_type).toBe(CURVE_TO);

    // Collinear point removal & sanitize
    let cpd = try SVGPathData.parse(alloc, "M0 0 L5 0 L10 0 L10 0 L10 10");
    defer cpd.deinit();
    * = try cpd.sanitize(0.0);
    * = try cpd.removeCollinear();
    expect(cpd.slice().len).toBe(3);

    // Reverse path
    * = try cpd.reverse(true);
    expect(cpd.slice()[0].cmd_type).toBe(MOVE_TO);
    expect(approx(cpd.slice()[0].x, 10.0, 1e-6)).toBe(true);
    expect(approx(cpd.slice()[0].y, 10.0, 1e-6)).toBe(true);
    expect(approx(cpd.slice()[2].x, 0.0, 1e-6)).toBe(true);
    expect(approx(cpd.slice()[2].y, 0.0, 1e-6)).toBe(true);
});

test("svg-pathdata: shapes and parser error handling", () => {
    const alloc = std.testing.allocator;

    let rect = try createRect(alloc, 10.0, 20.0, 30.0, 40.0, 0.0, 0.0);
    defer rect.deinit();
    const rb = try rect.getBounds();
    expect(approx(rb.minX, 10.0, 1e-6)).toBe(true);
    expect(approx(rb.maxX, 40.0, 1e-6)).toBe(true);
    expect(approx(rb.minY, 20.0, 1e-6)).toBe(true);
    expect(approx(rb.maxY, 60.0, 1e-6)).toBe(true);

    let rrect = try createRect(alloc, 0.0, 0.0, 100.0, 50.0, 10.0, 10.0);
    defer rrect.deinit();
    expect(rrect.slice().len).toBe(10);

    let ell = try createEllipse(alloc, 20.0, 10.0, 50.0, 50.0);
    defer ell.deinit();
    expect(ell.slice().len).toBe(4);

    const pts: [6]f64 = [0.0, 0.0, 10.0, 0.0, 10.0, 10.0];
    let poly = try createPolygon(alloc, &pts);
    defer poly.deinit();
    expect(poly.slice().len).toBe(4);

    let pl = try createPolyline(alloc, &pts);
    defer pl.deinit();
    expect(pl.slice().len).toBe(3);

    // Parser error on unterminated command
    let bad_err = false;
    * = SVGPathData.parse(alloc, "M10") catch |e| {
        bad_err = e == SvgPathError.UnterminatedCommand;
    };
    expect(bad_err).toBe(true);
});
