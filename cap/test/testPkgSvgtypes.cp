// Tests for svgtypes (crates.io/svgtypes@0.16.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Stream,
    Number,
    NumberListParser,
    Angle,
    AngleUnit,
    Length,
    LengthUnit,
    LengthListParser,
    Align,
    AspectRatio,
    ViewBox,
    PointsParser,
    DirectionalPosition,
    Color,
    IRI,
    FuncIRI,
    Paint,
    PaintOrder,
    PaintOrderKind,
    EnableBackground,
    parseFontFamilies,
    freeFontFamilies,
    FontShorthand,
    Transform,
    TransformListParser,
    TransformOrigin,
    FilterValueListParser,
    PathParser,
    SimplifyingPathParser,
} from "svgtypes";

test("svgtypes: numbers, angles, lengths, viewBox, points", () => {
    const n = try Number.fromStr(" -1.5e2 ");
    expect(n.value == -150.0).toBe(true);

    let nlp = NumberListParser.from("10, 20 -50");
    expect((try nlp.next()).? == 10.0).toBe(true);
    expect((try nlp.next()).? == 20.0).toBe(true);
    expect((try nlp.next()).? == -50.0).toBe(true);
    expect((try nlp.next()) == null).toBe(true);

    const ang = try Angle.fromStr("0.5turn");
    expect(ang.toDegrees() == 180.0).toBe(true);

    let llp = LengthListParser.from("10px 20% 50mm");
    expect((try llp.next()).?.eql(Length.new(10.0, .Px))).toBe(true);
    expect((try llp.next()).?.eql(Length.new(20.0, .Percent))).toBe(true);
    expect((try llp.next()).?.eql(Length.new(50.0, .Mm))).toBe(true);

    const vb = try ViewBox.fromStr("-20 30 100 500");
    expect(vb.eql(ViewBox.new(-20.0, 30.0, 100.0, 500.0))).toBe(true);

    let pp = PointsParser.from("10 20 30 40 50");
    const p1 = pp.next().?;
    const p2 = pp.next().?;
    expect(p1.x == 10.0 && p1.y == 20.0).toBe(true);
    expect(p2.x == 30.0 && p2.y == 40.0).toBe(true);
    expect(pp.next() == null).toBe(true);
});

test("svgtypes: colors, paint, paint-order, aspect-ratio, IRI", () => {
    const c1 = try Color.fromStr("#ff8040");
    expect(c1.eql(Color.newRgb(255, 128, 64))).toBe(true);

    const c2 = try Color.fromStr("rgb(100%, 0%, 50%)");
    expect(c2.red == 255 && c2.green == 0 && c2.blue == 128).toBe(true);

    const c3 = try Color.fromStr("CornflowerBlue");
    expect(c3.eql(Color.newRgb(100, 149, 237))).toBe(true);

    const p = try Paint.fromStr("url(#grad) red");
    switch (p) {
        .FuncIRI fi => {
            expect(std.mem.eql(u8, fi.link, "grad")).toBe(true);
            expect(fi.fallback != null).toBe(true);
        },
        else => expect(false).toBe(true),
    }

    const po = PaintOrder.fromStr("stroke markers");
    expect(po.order[0] == .Stroke && po.order[1] == .Markers && po.order[2] == .Fill).toBe(true);

    const ar = try AspectRatio.fromStr("defer xMinYMax slice");
    expect(ar.defer_flag && ar.alignment == .XMinYMax && ar.slice).toBe(true);

    const iri = try IRI.fromStr("#my-id");
    expect(std.mem.eql(u8, iri.id, "my-id")).toBe(true);
    const firi = try FuncIRI.fromStr("url('#my-id')");
    expect(std.mem.eql(u8, firi.id, "my-id")).toBe(true);
});

test("svgtypes: transform, transform-origin, filter, font, and path", () => {
    const alloc = std.testing.allocator;

    const ts = try Transform.fromStr("scale(2) translate(10, -20)");
    expect(ts.a == 2.0 && ts.d == 2.0 && ts.e == 20.0 && ts.f == -40.0).toBe(true);

    const to = try TransformOrigin.fromStr("left top");
    expect(to.x_offset.eql(Length.new(0.0, .Percent))).toBe(true);
    expect(to.y_offset.eql(Length.new(0.0, .Percent))).toBe(true);

    let fp = FilterValueListParser.from("blur(5px) brightness(50%) url(#f1)");
    expect((try fp.next()) != null).toBe(true);
    expect((try fp.next()) != null).toBe(true);
    expect((try fp.next()) != null).toBe(true);
    expect((try fp.next()) == null).toBe(true);

    const fams = try parseFontFamilies(alloc, "'Fira Code', sans-serif");
    defer freeFontFamilies(alloc, fams);
    expect(fams.len == 2).toBe(true);

    const sh = try FontShorthand.fromStr("italic bold 14px/1.5 Arial, sans-serif");
    expect(std.mem.eql(u8, sh.font_size, "14px")).toBe(true);

    let path_p = PathParser.from("M10-20l30.1.5.1-20z");
    expect((try path_p.next()).?.command() == 'M').toBe(true);
    expect((try path_p.next()).?.command() == 'l').toBe(true);
    expect((try path_p.next()).?.command() == 'l').toBe(true);
    expect((try path_p.next()).?.command() == 'z').toBe(true);

    let sp = SimplifyingPathParser.from(alloc, "M 10 20 H 40 V 50 Z");
    defer sp.deinit();
    expect((try sp.next()) != null).toBe(true);
    expect((try sp.next()) != null).toBe(true);
    expect((try sp.next()) != null).toBe(true);
    expect((try sp.next()) != null).toBe(true);
    expect((try sp.next()) == null).toBe(true);
});
