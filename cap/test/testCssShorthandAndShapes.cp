// cap/test/testCssShorthandAndShapes.cp
// Comprehensive unit tests for cap:css CSS Shorthand Expansion/Serialization
// (lib/css/shorthand.cp) and CSS Basic Shapes Level 1/2 Parser/Validator/Normalizer
// (lib/css/shapes.cp), verified with std.testing.allocator for 0-byte memory leaks.

const std = @import("std");
import { test, expect, expectError } from "cap:test";
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    CssLonghandPair,
    CssLonghandSlice,
    CssLonghandList,
    getCssShorthandLonghands,
    isCssShorthand,
    expandCssShorthand,
    serializeCssShorthand,
} from "../../lib/css/shorthand.cp";
import {
    BasicShapeError,
    BasicShapeKind,
    ShapeFillRule,
    BasicShapePoint,
    ParsedBasicShape,
    parseBasicShape,
    isValidBasicShape,
    normalizeBasicShape,
} from "../../lib/css/shapes.cp";

fn roundTripShorthand(alloc: std.mem.Allocator, prop: []const u8, val: []const u8): OwnedBytes?! {
    let list = CssLonghandList.init(alloc);
    const ok = expandCssShorthand(alloc, prop, val, &list)?;
    if (!ok) return null;
    let slices = list.toSlices(alloc)?;
    return serializeCssShorthand(alloc, prop, slices.items)?;
}

// ============================================================================
// 1. Box Spacing & Logical Shorthands + Metadata Lookup
// ============================================================================

test("shorthand: lookup metadata, box spacing 1-4 values and logical 1-2 values", () => {
    const alloc = std.testing.allocator;

    expect(isCssShorthand("margin")).toBe(true);
    expect(isCssShorthand("BORDER-RADIUS")).toBe(true);
    expect(isCssShorthand("grid-gap")).toBe(true);
    expect(isCssShorthand("color")).toBe(false);
    expect(getCssShorthandLonghands("color").len).toBe(0);
    expect(getCssShorthandLonghands("MARGIN").len).toBe(4);
    expect(getCssShorthandLonghands("border").len).toBe(17);

    let list = CssLonghandList.init(alloc);

    // 1 value -> 4 equal sides -> folds back to 1
    expect(expandCssShorthand(alloc, "margin", "10px", &list)?).toBe(true);
    expect(list.count()).toBe(4);
    expect(list.find("margin-top").?).toEqual("10px");
    expect(list.find("margin-left").?).toEqual("10px");
    const m1 = roundTripShorthand(alloc, "margin", "10px 10px 10px 10px")?;
    expect(m1.?.asSlice()).toEqual("10px");

    // 2 values -> folds back to 2
    expect(expandCssShorthand(alloc, "padding", "0 16px", &list)?).toBe(true);
    expect(list.find("padding-top").?).toEqual("0px");
    expect(list.find("padding-right").?).toEqual("16px");
    expect(list.find("padding-bottom").?).toEqual("0px");
    expect(list.find("padding-left").?).toEqual("16px");
    const p2 = roundTripShorthand(alloc, "padding", "0 16px 0 16px")?;
    expect(p2.?.asSlice()).toEqual("0px 16px");

    // 3 values -> folds back to 3
    const ins3 = roundTripShorthand(alloc, "inset", "1px 2px 3px 2px")?;
    expect(ins3.?.asSlice()).toEqual("1px 2px 3px");

    // 4 distinct values -> preserved
    const m4 = roundTripShorthand(alloc, "margin", "1px 2px 3px 4px")?;
    expect(m4.?.asSlice()).toEqual("1px 2px 3px 4px");

    // Logical 2-side shorthands
    expect(expandCssShorthand(alloc, "margin-block", "8px 12px", &list)?).toBe(true);
    expect(list.count()).toBe(2);
    expect(list.find("margin-block-start").?).toEqual("8px");
    expect(list.find("margin-block-end").?).toEqual("12px");

    const pi_eq = roundTripShorthand(alloc, "padding-inline", "4px 4px")?;
    expect(pi_eq.?.asSlice()).toEqual("4px");
    const ib_diff = roundTripShorthand(alloc, "inset-block", "0 10%")?;
    expect(ib_diff.?.asSlice()).toEqual("0px 10%");
    const ii_eq = roundTripShorthand(alloc, "inset-inline", "auto")?;
    expect(ii_eq.?.asSlice()).toEqual("auto");
});

// ============================================================================
// 2. Border, Border-Radius (`/`), Border Sides & Outline
// ============================================================================

test("shorthand: border-radius slash expansion/collapse, border & outline", () => {
    const alloc = std.testing.allocator;
    let list = CssLonghandList.init(alloc);

    // border-radius with horizontal / vertical radii
    expect(expandCssShorthand(alloc, "border-radius", "10px 20px / 5px 15px 25px", &list)?).toBe(true);
    expect(list.count()).toBe(4);
    expect(list.find("border-top-left-radius").?).toEqual("10px 5px");
    expect(list.find("border-top-right-radius").?).toEqual("20px 15px");
    expect(list.find("border-bottom-right-radius").?).toEqual("10px 25px");
    expect(list.find("border-bottom-left-radius").?).toEqual("20px 15px");

    let br_slices = list.toSlices(alloc)?;
    const br_ser = serializeCssShorthand(alloc, "border-radius", br_slices.items)?;
    expect(br_ser.?.asSlice()).toEqual("10px 20px / 5px 15px 25px");

    // Equal horizontal and vertical radii omit redundant `/`
    const br_omit = roundTripShorthand(alloc, "border-radius", "8px 8px / 8px")?;
    expect(br_omit.?.asSlice()).toEqual("8px");

    // border-width / border-style / border-color
    const bw = roundTripShorthand(alloc, "border-width", "1px 2px 1px 2px")?;
    expect(bw.?.asSlice()).toEqual("1px 2px");
    const bs = roundTripShorthand(alloc, "border-style", "solid dashed")?;
    expect(bs.?.asSlice()).toEqual("solid dashed");
    const bc = roundTripShorthand(alloc, "border-color", "red green blue green")?;
    expect(bc.?.asSlice()).toEqual("red green blue");

    // border shorthand (17 longhands incl. border-image resets)
    expect(expandCssShorthand(alloc, "border", "2px solid red", &list)?).toBe(true);
    expect(list.count()).toBe(17);
    expect(list.find("border-top-width").?).toEqual("2px");
    expect(list.find("border-left-style").?).toEqual("solid");
    expect(list.find("border-bottom-color").?).toEqual("red");
    expect(list.find("border-image-source").?).toEqual("none");
    let b_slices = list.toSlices(alloc)?;
    const b_ser = serializeCssShorthand(alloc, "border", b_slices.items)?;
    expect(b_ser.?.asSlice()).toEqual("2px solid red");

    // Single-side border & outline
    const bt = roundTripShorthand(alloc, "border-top", "dashed blue")?;
    expect(bt.?.asSlice()).toEqual("dashed blue");
    const ol = roundTripShorthand(alloc, "outline", "3px dotted green")?;
    expect(ol.?.asSlice()).toEqual("green dotted 3px");
});

// ============================================================================
// 3. Flex, Flex-Flow, Gap, Place-* & Overflow
// ============================================================================

test("shorthand: flex, flex-flow, gap, place-* and overflow", () => {
    const alloc = std.testing.allocator;
    let list = CssLonghandList.init(alloc);

    // flex: none / auto / <grow> / <grow> <shrink> / <grow> <shrink> <basis>
    expect(expandCssShorthand(alloc, "flex", "none", &list)?).toBe(true);
    expect(list.find("flex-grow").?).toEqual("0");
    expect(list.find("flex-shrink").?).toEqual("0");
    expect(list.find("flex-basis").?).toEqual("auto");
    const f_none = roundTripShorthand(alloc, "flex", "none")?;
    expect(f_none.?.asSlice()).toEqual("0 0 auto");

    const f_auto = roundTripShorthand(alloc, "flex", "auto")?;
    expect(f_auto.?.asSlice()).toEqual("1 1 auto");

    const f_grow = roundTripShorthand(alloc, "flex", "2")?;
    expect(f_grow.?.asSlice()).toEqual("2 1 0%");

    const f_full = roundTripShorthand(alloc, "flex", "1 0 200px")?;
    expect(f_full.?.asSlice()).toEqual("1 0 200px");

    // Negative grow must be rejected
    expect(expandCssShorthand(alloc, "flex", "-1", &list)?).toBe(false);

    // flex-flow
    const ff1 = roundTripShorthand(alloc, "flex-flow", "wrap row")?;
    expect(ff1.?.asSlice()).toEqual("wrap");
    const ff2 = roundTripShorthand(alloc, "flex-flow", "column wrap-reverse")?;
    expect(ff2.?.asSlice()).toEqual("column wrap-reverse");

    // gap / grid-gap
    const g1 = roundTripShorthand(alloc, "gap", "12px 12px")?;
    expect(g1.?.asSlice()).toEqual("12px");
    const g2 = roundTripShorthand(alloc, "grid-gap", "8px 16px")?;
    expect(g2.?.asSlice()).toEqual("8px 16px");

    // place-content / place-items / place-self
    expect(expandCssShorthand(alloc, "place-content", "baseline", &list)?).toBe(true);
    expect(list.find("align-content").?).toEqual("baseline");
    expect(list.find("justify-content").?).toEqual("start");

    const pi = roundTripShorthand(alloc, "place-items", "center center")?;
    expect(pi.?.asSlice()).toEqual("center");
    const ps = roundTripShorthand(alloc, "place-self", "safe center end")?;
    expect(ps.?.asSlice()).toEqual("safe center end");

    // overflow
    const ov1 = roundTripShorthand(alloc, "overflow", "hidden hidden")?;
    expect(ov1.?.asSlice()).toEqual("hidden");
    const ov2 = roundTripShorthand(alloc, "overflow", "hidden auto")?;
    expect(ov2.?.asSlice()).toEqual("hidden auto");
});

// ============================================================================
// 4. Grid, Font, Background, Mask, Text-Decoration, List-Style, Columns, Anim, Trans
// ============================================================================

test("shorthand: grid, font, background, mask, text-decoration, list-style, columns, animation, transition", () => {
    const alloc = std.testing.allocator;
    let list = CssLonghandList.init(alloc);

    // grid-column / grid-row / grid-area
    expect(expandCssShorthand(alloc, "grid-column", "1 / span 2", &list)?).toBe(true);
    expect(list.find("grid-column-start").?).toEqual("1");
    expect(list.find("grid-column-end").?).toEqual("span 2");
    const gc = roundTripShorthand(alloc, "grid-column", "1 / auto")?;
    expect(gc.?.asSlice()).toEqual("1");

    expect(expandCssShorthand(alloc, "grid-area", "header", &list)?).toBe(true);
    expect(list.find("grid-row-start").?).toEqual("header");
    expect(list.find("grid-column-start").?).toEqual("header");
    expect(list.find("grid-row-end").?).toEqual("header");
    expect(list.find("grid-column-end").?).toEqual("header");
    const ga1 = roundTripShorthand(alloc, "grid-area", "header")?;
    expect(ga1.?.asSlice()).toEqual("header");
    const ga4 = roundTripShorthand(alloc, "grid-area", "1 / 2 / 3 / 4")?;
    expect(ga4.?.asSlice()).toEqual("1 / 2 / 3 / 4");

    // grid-template & grid
    const gt = roundTripShorthand(alloc, "grid-template", "100px 1fr / 200px auto")?;
    expect(gt.?.asSlice()).toEqual("100px 1fr / 200px auto");
    const gt_area = roundTripShorthand(alloc, "grid-template", "\"a a\" 50px \"b c\" 1fr / 100px 1fr")?;
    expect(gt_area.?.asSlice()).toEqual("\"a a\" 50px \"b c\" 1fr / 100px 1fr");
    const gr_af = roundTripShorthand(alloc, "grid", "auto-flow dense 80px / 1fr 1fr")?;
    expect(gr_af.?.asSlice()).toEqual("auto-flow dense 80px / 1fr 1fr");

    // font
    expect(expandCssShorthand(alloc, "font", "italic bold 16px/1.5 Arial, sans-serif", &list)?).toBe(true);
    expect(list.find("font-style").?).toEqual("italic");
    expect(list.find("font-weight").?).toEqual("bold");
    expect(list.find("font-size").?).toEqual("16px");
    expect(list.find("line-height").?).toEqual("1.5");
    expect(list.find("font-family").?).toEqual("Arial, sans-serif");
    let f_slices = list.toSlices(alloc)?;
    const f_ser = serializeCssShorthand(alloc, "font", f_slices.items)?;
    expect(f_ser.?.asSlice()).toEqual("italic bold 16px / 1.5 Arial, sans-serif");

    // background (multi-layer + position / size + color on last layer)
    const bg = roundTripShorthand(alloc, "background", "url(a.png) center / cover no-repeat, linear-gradient(red, blue) red")?;
    expect(bg.?.asSlice()).toEqual("url(a.png) center / cover no-repeat, linear-gradient(red, blue) red");

    // mask
    const mk = roundTripShorthand(alloc, "mask", "url(m.svg) center / contain no-repeat alpha")?;
    expect(mk.?.asSlice()).toEqual("url(m.svg) center / contain no-repeat alpha");

    // text-decoration / list-style / columns
    const td = roundTripShorthand(alloc, "text-decoration", "underline wavy 2px red")?;
    expect(td.?.asSlice()).toEqual("underline wavy 2px red");
    const ls = roundTripShorthand(alloc, "list-style", "inside square")?;
    expect(ls.?.asSlice()).toEqual("inside square");
    const cols = roundTripShorthand(alloc, "columns", "12em 3")?;
    expect(cols.?.asSlice()).toEqual("12em 3");

    // animation & transition (multi-layer)
    const anim = roundTripShorthand(alloc, "animation", "300ms ease-in 100ms infinite alternate slidein")?;
    expect(anim.?.asSlice()).toEqual("300ms ease-in 100ms infinite alternate slidein");
    const trans = roundTripShorthand(alloc, "transition", "opacity 200ms ease-out, transform 300ms linear 50ms")?;
    expect(trans.?.asSlice()).toEqual("opacity 200ms ease-out, transform 300ms linear 50ms");
});

// ============================================================================
// 5. CSS-Wide Keywords & Serialization Safety / Rejection Guards
// ============================================================================

test("shorthand: CSS-wide keywords and invalid/incompatible longhand rejection", () => {
    const alloc = std.testing.allocator;
    let list = CssLonghandList.init(alloc);

    // CSS-wide keywords expand uniformly & serialize back
    const wide_kws: [5][]const u8 = [ "inherit", "initial", "unset", "revert", "revert-layer" ];
    let i: usize = 0;
    while (i < wide_kws.len) : (i += 1) {
        expect(expandCssShorthand(alloc, "margin", wide_kws[i], &list)?).toBe(true);
        expect(list.count()).toBe(4);
        expect(list.find("margin-top").?).toEqual(wide_kws[i]);
        expect(list.find("margin-left").?).toEqual(wide_kws[i]);
        let slices = list.toSlices(alloc)?;
        const ser = serializeCssShorthand(alloc, "margin", slices.items)?;
        expect(ser.?.asSlice()).toEqual(wide_kws[i]);
    }

    // Missing required longhand -> null
    const partial_margin: [3]CssLonghandSlice = [
        CssLonghandSlice{ prop: "margin-top", val: "10px" },
        CssLonghandSlice{ prop: "margin-right", val: "10px" },
        CssLonghandSlice{ prop: "margin-bottom", val: "10px" },
    ];
    expect(serializeCssShorthand(alloc, "margin", partial_margin[0..])? == null).toBe(true);

    // Mixed CSS-wide keyword -> null
    const mixed_wide: [4]CssLonghandSlice = [
        CssLonghandSlice{ prop: "margin-top", val: "inherit" },
        CssLonghandSlice{ prop: "margin-right", val: "10px" },
        CssLonghandSlice{ prop: "margin-bottom", val: "10px" },
        CssLonghandSlice{ prop: "margin-left", val: "10px" },
    ];
    expect(serializeCssShorthand(alloc, "margin", mixed_wide[0..])? == null).toBe(true);

    // Incompatible !important -> null
    const imp_margin: [4]CssLonghandSlice = [
        CssLonghandSlice{ prop: "margin-top", val: "10px !important" },
        CssLonghandSlice{ prop: "margin-right", val: "10px" },
        CssLonghandSlice{ prop: "margin-bottom", val: "10px" },
        CssLonghandSlice{ prop: "margin-left", val: "10px" },
    ];
    expect(serializeCssShorthand(alloc, "margin", imp_margin[0..])? == null).toBe(true);

    // Unexpandable var() -> false / null
    expect(expandCssShorthand(alloc, "margin", "var(--sp)", &list)?).toBe(false);
    expect(list.count()).toBe(0);

    // Mismatched 4 border sides -> null
    const bad_border: [12]CssLonghandSlice = [
        CssLonghandSlice{ prop: "border-top-width", val: "1px" },
        CssLonghandSlice{ prop: "border-top-style", val: "solid" },
        CssLonghandSlice{ prop: "border-top-color", val: "red" },
        CssLonghandSlice{ prop: "border-right-width", val: "2px" },
        CssLonghandSlice{ prop: "border-right-style", val: "solid" },
        CssLonghandSlice{ prop: "border-right-color", val: "red" },
        CssLonghandSlice{ prop: "border-bottom-width", val: "1px" },
        CssLonghandSlice{ prop: "border-bottom-style", val: "solid" },
        CssLonghandSlice{ prop: "border-bottom-color", val: "red" },
        CssLonghandSlice{ prop: "border-left-width", val: "1px" },
        CssLonghandSlice{ prop: "border-left-style", val: "solid" },
        CssLonghandSlice{ prop: "border-left-color", val: "red" },
    ];
    expect(serializeCssShorthand(alloc, "border", bad_border[0..])? == null).toBe(true);
});

// ============================================================================
// 6. Basic Shapes Level 1: inset(), circle(), ellipse(), polygon()
// ============================================================================

test("shapes: inset, circle, ellipse, polygon parsing and WPT normalization", () => {
    const alloc = std.testing.allocator;

    // inset() with symmetric fold + round slash & zero-round omission
    const ins = parseBasicShape(alloc, "inset(10px 20px 10px 20px round 5px 10px / 5px 10px)")?;
    expect(ins.kind == .Inset).toBe(true);
    expect(ins.trbl[0].asSlice()).toEqual("10px");
    expect(ins.trbl[1].asSlice()).toEqual("20px");
    expect(ins.round_radii.asSlice()).toEqual("5px 10px");
    const ins_n = normalizeBasicShape(alloc, "inset(10px 20px 10px 20px round 5px 10px / 5px 10px)")?;
    expect(ins_n.asSlice()).toEqual("inset(10px 20px round 5px 10px)");

    const ins_zero_r = normalizeBasicShape(alloc, "inset(0 0 0 0 round 0px)")?;
    expect(ins_zero_r.asSlice()).toEqual("inset(0px)");

    // circle() default closest-side omitted, position keywords normalized
    const cir = parseBasicShape(alloc, "circle(closest-side at top left)")?;
    expect(cir.kind == .Circle).toBe(true);
    expect(cir.radius_x.asSlice()).toEqual("closest-side");
    expect(cir.has_position).toBe(true);
    expect(cir.center_x.asSlice()).toEqual("0%");
    expect(cir.center_y.asSlice()).toEqual("0%");
    const cir_n = normalizeBasicShape(alloc, "circle(closest-side at top left)")?;
    expect(cir_n.asSlice()).toEqual("circle(at 0% 0%)");

    const cir2 = normalizeBasicShape(alloc, "circle(50px at right 10px bottom 20px)")?;
    expect(cir2.asSlice()).toEqual("circle(50px at right 10px bottom 20px)");

    // ellipse()
    const ell = parseBasicShape(alloc, "ellipse(40% 25px at center)")?;
    expect(ell.kind == .Ellipse).toBe(true);
    expect(ell.radius_x.asSlice()).toEqual("40%");
    expect(ell.radius_y.asSlice()).toEqual("25px");
    const ell_n = normalizeBasicShape(alloc, "ellipse(40% 25px at center)")?;
    expect(ell_n.asSlice()).toEqual("ellipse(40% 25px at 50% 50%)");
    const ell_def = normalizeBasicShape(alloc, "ellipse(closest-side closest-side)")?;
    expect(ell_def.asSlice()).toEqual("ellipse()");

    // polygon() omits default nonzero, preserves evenodd
    const poly_nz = parseBasicShape(alloc, "polygon(nonzero, 0 0, 100% 0%, 50% 100%)")?;
    expect(poly_nz.kind == .Polygon).toBe(true);
    expect(poly_nz.fill_rule == .NonZero).toBe(true);
    expect(poly_nz.has_explicit_fill_rule).toBe(true);
    expect(poly_nz.points.len).toBe(3);
    expect(poly_nz.points.items[0].x.asSlice()).toEqual("0px");
    const poly_nz_n = normalizeBasicShape(alloc, "polygon(nonzero, 0 0, 100% 0%, 50% 100%)")?;
    expect(poly_nz_n.asSlice()).toEqual("polygon(0px 0px, 100% 0%, 50% 100%)");

    const poly_eo_n = normalizeBasicShape(alloc, "polygon(evenodd, 10px 20px, 30px 40px, 50px 10px)")?;
    expect(poly_eo_n.asSlice()).toEqual("polygon(evenodd, 10px 20px, 30px 40px, 50px 10px)");
});

// ============================================================================
// 7. Basic Shapes Level 2 & Motion Path: path(), rect(), xywh(), shape(), ray() + geometry-box
// ============================================================================

test("shapes: path, rect, xywh, shape, ray and geometry-box support", () => {
    const alloc = std.testing.allocator;

    // path()
    const pth = parseBasicShape(alloc, "path(evenodd, 'M0,0 L10,20 H30 z')")?;
    expect(pth.kind == .Path).toBe(true);
    expect(pth.fill_rule == .EvenOdd).toBe(true);
    expect(pth.path_data.asSlice()).toEqual("M 0 0 L 10 20 H 30 Z");
    const pth_n = normalizeBasicShape(alloc, "path(nonzero, \"M 0 0 L 10 10 Z\")")?;
    expect(pth_n.asSlice()).toEqual("path(\"M 0 0 L 10 10 Z\")");

    // rect() with auto + round
    const rct = parseBasicShape(alloc, "rect(10px auto 50% 0 round 4px)")?;
    expect(rct.kind == .Rect).toBe(true);
    expect(rct.trbl[1].asSlice()).toEqual("auto");
    expect(rct.trbl[3].asSlice()).toEqual("0px");
    const rct_n = normalizeBasicShape(alloc, "rect(10px auto 50% 0 round 4px)")?;
    expect(rct_n.asSlice()).toEqual("rect(10px auto 50% 0px round 4px)");

    // xywh()
    const xw = parseBasicShape(alloc, "xywh(10px 20px 100px 50% round 8px / 4px)")?;
    expect(xw.kind == .Xywh).toBe(true);
    expect(xw.trbl[2].asSlice()).toEqual("100px");
    const xw_n = normalizeBasicShape(alloc, "xywh(10px 20px 100px 50% round 8px / 4px)")?;
    expect(xw_n.asSlice()).toEqual("xywh(10px 20px 100px 50% round 8px / 4px)");

    // shape()
    const shp = parseBasicShape(
        alloc,
        "shape(evenodd from 10px 20px, line to 50% 50%, hline by 20px, curve to 100% 100% with 30px 40px / 60px 80px, arc by 10px 10px of 20px cw large rotate 0deg, close)",
    )?;
    expect(shp.kind == .Shape).toBe(true);
    expect(shp.fill_rule == .EvenOdd).toBe(true);
    expect(shp.center_x.asSlice()).toEqual("10px");
    expect(shp.center_y.asSlice()).toEqual("20px");
    const shp_n = normalizeBasicShape(
        alloc,
        "shape(nonzero from left top, line to 50% 50%, arc by 10px 10px of 20px ccw small rotate 0deg, close)",
    )?;
    expect(shp_n.asSlice()).toEqual("shape(from 0% 0%, line to 50% 50%, arc by 10px 10px of 20px, close)");

    // ray()
    const ry = parseBasicShape(alloc, "ray(45deg farthest-corner contain at 25% 75%)")?;
    expect(ry.kind == .Ray).toBe(true);
    expect(ry.ray_angle.asSlice()).toEqual("45deg");
    expect(ry.ray_size.asSlice()).toEqual("farthest-corner");
    expect(ry.ray_contain).toBe(true);
    expect(ry.has_position).toBe(true);
    expect(ry.center_x.asSlice()).toEqual("25%");
    expect(ry.center_y.asSlice()).toEqual("75%");
    const ry_n = normalizeBasicShape(alloc, "ray(contain closest-side 90deg at center)")?;
    expect(ry_n.asSlice()).toEqual("ray(90deg contain at 50% 50%)");

    // <geometry-box> both leading and trailing
    const gb1 = parseBasicShape(alloc, "border-box circle(30px)")?;
    expect(gb1.reference_box.asSlice()).toEqual("border-box");
    const gb1_n = normalizeBasicShape(alloc, "padding-box inset(10px)")?;
    expect(gb1_n.asSlice()).toEqual("inset(10px) padding-box");
    const gb2_n = normalizeBasicShape(alloc, "circle(20%) view-box")?;
    expect(gb2_n.asSlice()).toEqual("circle(20%) view-box");
});

// ============================================================================
// 8. Basic Shapes Strict Rejection Matrix & Zero-Alloc Validation
// ============================================================================

test("shapes: strict invalid syntax rejection and isValidBasicShape zero-alloc check", () => {
    const alloc = std.testing.allocator;

    const valid_cases: [10][]const u8 = [
        "inset(10px)",
        "inset(10px 20px round 5px / 10px)",
        "circle()",
        "ellipse(50% 25% at 10px 20px)",
        "polygon(0 0, 100% 0, 100% 100%)",
        "path(\"M 0 0 L 10 10 Z\")",
        "rect(auto 10px 20px auto)",
        "xywh(0 0 100px 50px)",
        "shape(from 0px 0px, line to 10px 10px, close)",
        "ray(45deg sides contain at center) content-box",
    ];
    let vi: usize = 0;
    while (vi < valid_cases.len) : (vi += 1) {
        expect(isValidBasicShape(valid_cases[vi])).toBe(true);
    }

    const invalid_cases: [18][]const u8 = [
        "",
        "unknown(10px)",
        "circle(10px",
        "circle(-5px)",
        "ellipse(10px)",
        "ellipse(10px -2px)",
        "circle(at top 20px)",
        "circle(at left right)",
        "inset()",
        "inset(1px 2px 3px 4px 5px)",
        "rect(10px 20px 30px)",
        "xywh(0 0 -10px 20px)",
        "polygon(evenodd)",
        "polygon(10px 20px, 30px)",
        "path(\"M 10\")",
        "path(\"not-a-path\")",
        "shape(line to 10px 10px)",
        "ray(closest-side)",
    ];
    let ii: usize = 0;
    while (ii < invalid_cases.len) : (ii += 1) {
        expect(isValidBasicShape(invalid_cases[ii])).toBe(false);
        const parsed_opt = parseBasicShape(alloc, invalid_cases[ii]) catch null;
        expect(parsed_opt == null).toBe(true);
    }

    // Specific typed error checks
    expectError(parseBasicShape(alloc, ""), BasicShapeError.EmptyInput);
    expectError(parseBasicShape(alloc, "unknown(10px)"), BasicShapeError.InvalidFunction);
    expectError(parseBasicShape(alloc, "circle(10px"), BasicShapeError.UnclosedParen);
    expectError(parseBasicShape(alloc, "circle(-5px)"), BasicShapeError.NegativeRadius);
    expectError(parseBasicShape(alloc, "ellipse(10px)"), BasicShapeError.InvalidArgumentCount);
    expectError(parseBasicShape(alloc, "circle(at top 20px)"), BasicShapeError.InvalidPosition);
    expectError(parseBasicShape(alloc, "xywh(0 0 -10px 20px)"), BasicShapeError.NegativeRadius);
    expectError(parseBasicShape(alloc, "polygon(evenodd)"), BasicShapeError.InvalidPolygonPoints);
    expectError(parseBasicShape(alloc, "path(\"M 10\")"), BasicShapeError.InvalidPathData);
    expectError(parseBasicShape(alloc, "shape(line to 10px 10px)"), BasicShapeError.InvalidShapeCommand);
    expectError(parseBasicShape(alloc, "ray(closest-side)"), BasicShapeError.InvalidRaySyntax);

    // Invalid reference box & trailing tokens
    expect(isValidBasicShape("circle(10px) invalid-box")).toBe(false);
    expect(isValidBasicShape("circle(10px) border-box extra")).toBe(false);
    expectError(parseBasicShape(alloc, "circle(10px) invalid-box"), BasicShapeError.InvalidReferenceBox);
    expectError(parseBasicShape(alloc, "circle(10px) border-box extra"), BasicShapeError.TrailingTokens);
});
