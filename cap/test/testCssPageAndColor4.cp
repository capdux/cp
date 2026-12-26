// Comprehensive unit tests for cap:css `@page` Box Geometry Parser (lib/css/pagerule.cp)
// and CSS Color Level 4/5 Unified Parser, Converter & CSSOM Serializer (lib/css/color4.cp)
// with std.testing.allocator 0-byte leak verification.

const std = @import("std");
import { test, expect, expectError } from "cap:test";
import { OwnedBytes } from "cap:col";
import {
    CssPageBoxGeometry,
    parseAtPageGeometry,
} from "../../lib/css/pagerule.cp";
import {
    CssColor4Error,
    CssColorSpace,
    CssColor4,
} from "../../lib/css/color.cp";
import {
    isValidCssFontWeightValue,
    isValidCssFontStretchValue,
} from "../../lib/css/font.cp";

fn approxF32(a: f32, b: f32, eps: f32): bool {
    const d = if (a >= b) (a - b) else (b - a);
    return d <= eps;
}

fn approxF64(a: f64, b: f64, eps: f64): bool {
    const d = if (a >= b) (a - b) else (b - a);
    return d <= eps;
}

fn nearU8(a: u8, b: u8, tol: u8): bool {
    const d = if (a >= b) (a - b) else (b - a);
    return d <= tol;
}

// ============================================================================
// 1. `@page` Standard Paper Sizes, Orientations & Custom Lengths
// ============================================================================

test("pagerule: @page A4/A5/A3/B4/B5/JIS/Letter/Legal/Ledger and orientation combos", () => {
    const a4 = parseAtPageGeometry("@page { size: A4; }", 800.0, 600.0);
    expect(a4.has_explicit_size).toBe(true);
    expect(a4.landscape).toBe(false);
    expect(approxF32(a4.width_px, 793.7008, 0.01)).toBe(true);
    expect(approxF32(a4.height_px, 1122.5197, 0.01)).toBe(true);

    const a4_land = parseAtPageGeometry("@page { size: A4 landscape; }", 800.0, 600.0);
    expect(a4_land.has_explicit_size).toBe(true);
    expect(a4_land.landscape).toBe(true);
    expect(approxF32(a4_land.width_px, 1122.5197, 0.01)).toBe(true);
    expect(approxF32(a4_land.height_px, 793.7008, 0.01)).toBe(true);

    const land_letter = parseAtPageGeometry("@page { size: landscape letter; }", 800.0, 600.0);
    expect(land_letter.landscape).toBe(true);
    expect(approxF32(land_letter.width_px, 1056.0, 0.01)).toBe(true);
    expect(approxF32(land_letter.height_px, 816.0, 0.01)).toBe(true);

    const legal = parseAtPageGeometry("@page { size: legal; }", 800.0, 600.0);
    expect(approxF32(legal.width_px, 816.0, 0.01)).toBe(true);
    expect(approxF32(legal.height_px, 1344.0, 0.01)).toBe(true);

    const a5 = parseAtPageGeometry("@page { size: A5; }", 800.0, 600.0);
    expect(approxF32(a5.width_px, 559.3701, 0.01)).toBe(true);
    expect(approxF32(a5.height_px, 793.7008, 0.01)).toBe(true);

    const jis_b5 = parseAtPageGeometry("@page { size: JIS-B5 portrait; }", 800.0, 600.0);
    expect(jis_b5.landscape).toBe(false);
    expect(approxF32(jis_b5.width_px, 687.8740, 0.05)).toBe(true);
    expect(approxF32(jis_b5.height_px, 971.3386, 0.05)).toBe(true);

    const ledger = parseAtPageGeometry("@page { size: ledger; }", 800.0, 600.0);
    expect(approxF32(ledger.width_px, 1056.0, 0.01)).toBe(true);
    expect(approxF32(ledger.height_px, 1632.0, 0.01)).toBe(true);

    // Custom length pairs & single-length square + unit conversion (in/cm/mm/pt/pc/Q)
    const custom = parseAtPageGeometry("@page { size: 10in 720pt; }", 800.0, 600.0);
    expect(custom.has_explicit_size).toBe(true);
    expect(approxF32(custom.width_px, 960.0, 0.01)).toBe(true);
    expect(approxF32(custom.height_px, 960.0, 0.01)).toBe(true);

    const sq = parseAtPageGeometry("@page { size: 10cm; }", 800.0, 600.0);
    expect(approxF32(sq.width_px, 377.95276, 0.05)).toBe(true);
    expect(approxF32(sq.height_px, 377.95276, 0.05)).toBe(true);

    const only_land = parseAtPageGeometry("@page { size: landscape; }", 600.0, 900.0);
    expect(only_land.landscape).toBe(true);
    expect(approxF32(only_land.width_px, 900.0, 0.01)).toBe(true);
    expect(approxF32(only_land.height_px, 600.0, 0.01)).toBe(true);

    const auto_sz = parseAtPageGeometry("@page { size: A4; } @page { size: auto; }", 700.0, 900.0);
    expect(auto_sz.has_explicit_size).toBe(false);
    expect(approxF32(auto_sz.width_px, 700.0, 0.01)).toBe(true);
    expect(approxF32(auto_sz.height_px, 900.0, 0.01)).toBe(true);
});

// ============================================================================
// 2. `@page` Margin Shorthand, Single-Side Overrides, Percentages & Isolation
// ============================================================================

test("pagerule: @page margins, percentage resolution, cascade, @media and margin-box isolation", () => {
    const css =
        "/* @page { size: A3; margin: 999px; } */\n" ++
        "body { margin: 50px; }\n" ++
        "@media screen { @page { size: A5; margin: 88px; } }\n" ++
        "@page {\n" ++
        "  margin: 10% 5%; /* resolved against final page size */\n" ++
        "  size: 1000px 500px;\n" ++
        "  @top-center {\n" ++
        "    content: \"Header } @page { size: A3; }\";\n" ++
        "    margin: 200px;\n" ++
        "  }\n" ++
        "  margin-left: 2pc;\n" ++
        "}\n" ++
        "@media print {\n" ++
        "  @page {\n" ++
        "    margin-bottom: 40Q;\n" ++
        "  }\n" ++
        "}\n" ++
        "@page :first { margin: 123px; }\n";

    const geo = parseAtPageGeometry(css, 816.0, 1056.0);
    expect(geo.has_explicit_size).toBe(true);
    expect(geo.landscape).toBe(true);
    expect(approxF32(geo.width_px, 1000.0, 0.01)).toBe(true);
    expect(approxF32(geo.height_px, 500.0, 0.01)).toBe(true);
    // margin-top: 10% of height (500px) = 50px
    expect(approxF32(geo.margin_top_px, 50.0, 0.01)).toBe(true);
    // margin-right: 5% of width (1000px) = 50px
    expect(approxF32(geo.margin_right_px, 50.0, 0.01)).toBe(true);
    // margin-bottom: overridden in @media print to 40Q = 40 * 96 / 101.6 ≈ 37.7953px
    expect(approxF32(geo.margin_bottom_px, 37.7953, 0.05)).toBe(true);
    // margin-left: overridden to 2pc = 32px (not polluted by @top-center margin: 200px or @page :first)
    expect(approxF32(geo.margin_left_px, 32.0, 0.01)).toBe(true);
    expect(approxF32(geo.contentWidthPx(), 918.0, 0.05)).toBe(true);

    // 4-value margin shorthand + !important
    const m4 = parseAtPageGeometry("@page { size: letter; margin: 1in 0.5in 72pt 12.7mm !important; }", 800.0, 600.0);
    expect(approxF32(m4.margin_top_px, 96.0, 0.05)).toBe(true);
    expect(approxF32(m4.margin_right_px, 48.0, 0.05)).toBe(true);
    expect(approxF32(m4.margin_bottom_px, 96.0, 0.05)).toBe(true);
    expect(approxF32(m4.margin_left_px, 48.0, 0.05)).toBe(true);
});

// ============================================================================
// 3. CSS Color 4 Legacy & Modern sRGB / HSL / HWB / Hex / Named / `calc()` / `none`
// ============================================================================

test("color4: hex, named, transparent, currentColor, rgb/hsl/hwb legacy & modern + calc/none", () => {
    const alloc = std.testing.allocator;

    const hex3 = CssColor4.parse("#f80")?;
    expect(hex3.space == .Srgb).toBe(true);
    expect(hex3.is_legacy_srgb).toBe(true);
    const u_hex3 = hex3.toSrgbU8();
    expect(u_hex3[0]).toBe(255);
    expect(u_hex3[1]).toBe(136);
    expect(u_hex3[2]).toBe(0);
    expect(u_hex3[3]).toBe(255);

    const hex4 = CssColor4.parse("#0f88")?;
    const u_hex4 = hex4.toSrgbU8();
    expect(u_hex4[0]).toBe(0);
    expect(u_hex4[1]).toBe(255);
    expect(u_hex4[2]).toBe(136);
    expect(u_hex4[3]).toBe(136);

    const hex8 = CssColor4.parse("#11223380")?;
    const u_hex8 = hex8.toSrgbU8();
    expect(u_hex8[0]).toBe(0x11);
    expect(u_hex8[1]).toBe(0x22);
    expect(u_hex8[2]).toBe(0x33);
    expect(u_hex8[3]).toBe(0x80);

    const named = CssColor4.parse("  RebeccaPurple  ")?;
    const u_named = named.toSrgbU8();
    expect(u_named[0]).toBe(102);
    expect(u_named[1]).toBe(51);
    expect(u_named[2]).toBe(153);

    const transp = CssColor4.parse("transparent")?;
    const s_transp = transp.serializeComputed(alloc)?;
    expect(s_transp.asSlice()).toEqual("rgba(0, 0, 0, 0)");

    const cur = CssColor4.parse("currentColor")?;
    expect(cur.space == .CurrentColor).toBe(true);
    const s_cur = cur.serializeComputed(alloc)?;
    expect(s_cur.asSlice()).toEqual("currentcolor");

    // Modern rgb + calc() + slash alpha
    const rgb_calc = CssColor4.parse("rgb(calc(100 + 28) 50% calc(20 * 3) / 50%)")?;
    const u_rc = rgb_calc.toSrgbU8();
    expect(u_rc[0]).toBe(128);
    expect(u_rc[1]).toBe(128);
    expect(u_rc[2]).toBe(60);
    expect(nearU8(u_rc[3], 128, 1)).toBe(true);
    const s_rc = rgb_calc.serializeComputed(alloc)?;
    expect(s_rc.asSlice()).toEqual("rgba(128, 128, 60, 0.5)");

    // `none` component tracking
    const rgb_none = CssColor4.parse("rgb(none 128 255 / 0.5)")?;
    expect(rgb_none.isChannelNone(0)).toBe(true);
    expect(rgb_none.isChannelNone(1)).toBe(false);
    expect(rgb_none.isChannelNone(2)).toBe(false);
    const u_rn = rgb_none.toSrgbU8();
    expect(u_rn[0]).toBe(0);
    expect(u_rn[1]).toBe(128);
    expect(u_rn[2]).toBe(255);
    const s_rn = rgb_none.serializeComputed(alloc)?;
    expect(s_rn.asSlice()).toEqual("color(srgb none 0.501961 1 / 0.5)");

    // HSL & HWB
    const hsl_c = CssColor4.parse("hsl(0.5turn 100% 50% / 25%)")?;
    const u_hsl = hsl_c.toSrgbU8();
    expect(u_hsl[0]).toBe(0);
    expect(u_hsl[1]).toBe(255);
    expect(u_hsl[2]).toBe(255);
    const s_hsl = hsl_c.serializeComputed(alloc)?;
    expect(s_hsl.asSlice()).toEqual("rgba(0, 255, 255, 0.25)");

    const hwb_c = CssColor4.parse("hwb(0deg 0% 0%)")?;
    const u_hwb = hwb_c.toSrgbU8();
    expect(u_hwb[0]).toBe(255);
    expect(u_hwb[1]).toBe(0);
    expect(u_hwb[2]).toBe(0);
});

// ============================================================================
// 4. CSS Color 4 Wide-Gamut Spaces & Accurate Gamut Conversion Matrices
// ============================================================================

test("color4: lab/lch/oklab/oklch and color(...) spaces parsing, conversion and serialization", () => {
    const alloc = std.testing.allocator;

    // Oklab white & pure red check
    const ok_white = CssColor4.parse("oklab(100% 0 0)")?;
    expect(ok_white.space == .Oklab).toBe(true);
    const uw = ok_white.toSrgbU8();
    expect(uw[0]).toBe(255);
    expect(uw[1]).toBe(255);
    expect(uw[2]).toBe(255);
    const s_okw = ok_white.serializeComputed(alloc)?;
    expect(s_okw.asSlice()).toEqual("oklab(1 0 0)");

    // Oklch red (~0.627955 0.257683 29.2339deg) -> sRGB (255, 0, 0)
    const ok_red = CssColor4.parse("oklch(0.627955 0.257683 29.2339deg)")?;
    expect(ok_red.space == .Oklch).toBe(true);
    const uor = ok_red.toSrgbU8();
    expect(nearU8(uor[0], 255, 1)).toBe(true);
    expect(nearU8(uor[1], 0, 1)).toBe(true);
    expect(nearU8(uor[2], 0, 1)).toBe(true);
    const s_okr = ok_red.serializeComputed(alloc)?;
    expect(s_okr.asSlice()).toEqual("oklch(0.627955 0.257683 29.2339)");

    // CIE Lab & LCH
    const lab_c = CssColor4.parse("lab(54.2917% 80.8125 69.8851)")?;
    expect(lab_c.space == .Lab).toBe(true);
    const ulab = lab_c.toSrgbU8();
    expect(nearU8(ulab[0], 255, 2)).toBe(true);
    expect(nearU8(ulab[1], 0, 2)).toBe(true);
    expect(nearU8(ulab[2], 0, 2)).toBe(true);
    const s_lab = lab_c.serializeComputed(alloc)?;
    expect(s_lab.asSlice()).toEqual("lab(54.2917 80.8125 69.8851)");

    const lch_c = CssColor4.parse("lch(50 40 30deg / 0.75)")?;
    expect(lch_c.space == .Lch).toBe(true);
    const s_lch = lch_c.serializeComputed(alloc)?;
    expect(s_lch.asSlice()).toEqual("lch(50 40 30 / 0.75)");

    // `color(...)` spaces: display-p3, srgb-linear, a98-rgb, prophoto-rgb, rec2020, xyz, xyz-d50, xyz-d65
    const p3 = CssColor4.parse("color(display-p3 0 1 0)")?;
    expect(p3.space == .DisplayP3).toBe(true);
    const up3 = p3.toSrgbU8();
    expect(up3[0]).toBe(0);
    expect(up3[1]).toBe(255);
    expect(up3[2]).toBe(0);
    const s_p3 = p3.serializeComputed(alloc)?;
    expect(s_p3.asSlice()).toEqual("color(display-p3 0 1 0)");

    // D65 white in xyz alias normalizes to xyz-d65 and converts to sRGB (255, 255, 255)
    const xyz = CssColor4.parse("color(xyz 0.9504559 1.0 1.0890577)")?;
    expect(xyz.space == .XyzD65).toBe(true);
    const uxyz = xyz.toSrgbU8();
    expect(nearU8(uxyz[0], 255, 1)).toBe(true);
    expect(nearU8(uxyz[1], 255, 1)).toBe(true);
    expect(nearU8(uxyz[2], 255, 1)).toBe(true);
    const s_xyz = xyz.serializeComputed(alloc)?;
    expect(s_xyz.asSlice()).toEqual("color(xyz-d65 0.950456 1 1.08906)");

    // D50 white in xyz-d50 -> sRGB (255, 255, 255)
    const xyz50 = CssColor4.parse("color(xyz-d50 0.9642957 1.0 0.8251046)")?;
    expect(xyz50.space == .XyzD50).toBe(true);
    const u50 = xyz50.toSrgbU8();
    expect(nearU8(u50[0], 255, 1)).toBe(true);
    expect(nearU8(u50[1], 255, 1)).toBe(true);
    expect(nearU8(u50[2], 255, 1)).toBe(true);

    // srgb-linear, a98-rgb, prophoto-rgb, rec2020 white round-trips to (255, 255, 255)
    const slin = CssColor4.parse("color(srgb-linear 0.214041 0.214041 0.214041)")?;
    expect(slin.space == .SrgbLinear).toBe(true);
    const uslin = slin.toSrgbU8();
    expect(nearU8(uslin[0], 128, 1)).toBe(true);

    const a98 = CssColor4.parse("color(a98-rgb 1 1 1)")?;
    expect(a98.space == .A98Rgb).toBe(true);
    expect(a98.toSrgbU8()[1]).toBe(255);

    const pro = CssColor4.parse("color(prophoto-rgb 1 1 1)")?;
    expect(pro.space == .ProphotoRgb).toBe(true);
    expect(pro.toSrgbU8()[0]).toBe(255);

    const rec = CssColor4.parse("color(rec2020 1 1 1)")?;
    expect(rec.space == .Rec2020).toBe(true);
    expect(rec.toSrgbU8()[2]).toBe(255);
});

// ============================================================================
// 5. CSS Color 5: `color-mix()`, `light-dark()`, Relative Colors `from` & System Colors
// ============================================================================

test("color4: color-mix, light-dark, relative color from syntax and system colors", () => {
    const alloc = std.testing.allocator;

    // 1. color-mix in srgb (default 50/50 and <100% alpha multiplier)
    const mix1 = CssColor4.parse("color-mix(in srgb, red, blue)")?;
    expect(mix1.space == .Srgb).toBe(true);
    const um1 = mix1.toSrgbU8();
    expect(nearU8(um1[0], 128, 1)).toBe(true);
    expect(um1[1]).toBe(0);
    expect(nearU8(um1[2], 128, 1)).toBe(true);
    expect(um1[3]).toBe(255);
    const sm1 = mix1.serializeComputed(alloc)?;
    expect(sm1.asSlice()).toEqual("color(srgb 0.5 0 0.5)");

    // sum < 100% scales alpha (20% + 20% = 40% => alpha = 0.4, equal weights 50/50)
    const mix2 = CssColor4.parse("color-mix(in srgb, red 20%, blue 20%)")?;
    expect(approxF64(mix2.alpha, 0.4, 1e-6)).toBe(true);
    expect(approxF64(mix2.c0, 0.5, 1e-6)).toBe(true);
    expect(approxF64(mix2.c2, 0.5, 1e-6)).toBe(true);

    // Polar hue interpolation: hsl(0, 100%, 50%) & hsl(120, 100%, 50%)
    // shorter hue -> 60deg (yellow: 255, 255, 0); longer hue -> 240deg (blue: 0, 0, 255)
    const mix_short = CssColor4.parse("color-mix(in hsl shorter hue, hsl(0 100% 50%), hsl(120 100% 50%))")?;
    const ums = mix_short.toSrgbU8();
    expect(nearU8(ums[0], 255, 1)).toBe(true);
    expect(nearU8(ums[1], 255, 1)).toBe(true);
    expect(nearU8(ums[2], 0, 1)).toBe(true);

    const mix_long = CssColor4.parse("color-mix(in hsl longer hue, hsl(0 100% 50%), hsl(120 100% 50%))")?;
    const uml = mix_long.toSrgbU8();
    expect(nearU8(uml[0], 0, 1)).toBe(true);
    expect(nearU8(uml[1], 0, 1)).toBe(true);
    expect(nearU8(uml[2], 255, 1)).toBe(true);

    // color-mix in oklch
    const mix_ok = CssColor4.parse("color-mix(in oklch, white 25%, black)")?;
    expect(mix_ok.space == .Oklch).toBe(true);
    expect(approxF64(mix_ok.c0, 0.25, 1e-4)).toBe(true);

    // 2. light-dark() dual-scheme resolution + specified vs computed serialization
    const ld = CssColor4.parse("light-dark(#ffffff, #102030)")?;
    expect(ld.is_light_dark).toBe(true);
    const ld_light = ld.toSrgbU8();
    expect(ld_light[0]).toBe(255);
    expect(ld_light[1]).toBe(255);
    expect(ld_light[2]).toBe(255);
    const ld_dark = ld.toSrgbU8WithScheme(true);
    expect(ld_dark[0]).toBe(0x10);
    expect(ld_dark[1]).toBe(0x20);
    expect(ld_dark[2]).toBe(0x30);
    const ld_spec = ld.serializeSpecified(alloc)?;
    expect(ld_spec.asSlice()).toEqual("light-dark(rgb(255, 255, 255), rgb(16, 32, 48))");
    const ld_comp_l = ld.serializeComputed(alloc)?;
    expect(ld_comp_l.asSlice()).toEqual("rgb(255, 255, 255)");
    const ld_comp_d = ld.serializeComputedWithScheme(alloc, true)?;
    expect(ld_comp_d.asSlice()).toEqual("rgb(16, 32, 48)");

    // 3. Relative colors (`from <color> ...`)
    const rel_rgb = CssColor4.parse("rgb(from #ff8000 r calc(g / 2) b / calc(alpha * 0.5))")?;
    const urr = rel_rgb.toSrgbU8();
    expect(urr[0]).toBe(255);
    expect(urr[1]).toBe(64);
    expect(urr[2]).toBe(0);
    expect(nearU8(urr[3], 128, 1)).toBe(true);

    const rel_hsl = CssColor4.parse("hsl(from red calc(h + 120) s l)")?;
    const urh = rel_hsl.toSrgbU8();
    expect(nearU8(urh[0], 0, 1)).toBe(true);
    expect(nearU8(urh[1], 255, 1)).toBe(true);
    expect(nearU8(urh[2], 0, 1)).toBe(true);

    const rel_oklch = CssColor4.parse("oklch(from oklch(0.6 0.2 30) calc(l + 0.1) c calc(h + 90) / 0.8)")?;
    expect(rel_oklch.space == .Oklch).toBe(true);
    expect(approxF64(rel_oklch.c0, 0.7, 1e-6)).toBe(true);
    expect(approxF64(rel_oklch.c1, 0.2, 1e-6)).toBe(true);
    expect(approxF64(rel_oklch.c2, 120.0, 1e-6)).toBe(true);
    expect(approxF64(rel_oklch.alpha, 0.8, 1e-6)).toBe(true);

    const rel_p3 = CssColor4.parse("color(from color(display-p3 0.2 0.4 0.6) display-p3 r calc(g * 2) b)")?;
    expect(rel_p3.space == .DisplayP3).toBe(true);
    expect(approxF64(rel_p3.c0, 0.2, 1e-6)).toBe(true);
    expect(approxF64(rel_p3.c1, 0.8, 1e-6)).toBe(true);
    expect(approxF64(rel_p3.c2, 0.6, 1e-6)).toBe(true);

    // 4. System colors (Canvas, CanvasText, ButtonFace, Field)
    const sys_canvas = CssColor4.parse("Canvas")?;
    expect(sys_canvas.space == .System).toBe(true);
    expect(sys_canvas.systemColorName()).toEqual("canvas");
    const s_sys_spec = sys_canvas.serializeSpecified(alloc)?;
    expect(s_sys_spec.asSlice()).toEqual("canvas");
    const s_sys_comp_l = sys_canvas.serializeComputed(alloc)?;
    expect(s_sys_comp_l.asSlice()).toEqual("rgb(255, 255, 255)");
    const s_sys_comp_d = sys_canvas.serializeComputedWithScheme(alloc, true)?;
    expect(s_sys_comp_d.asSlice()).toEqual("rgb(18, 18, 18)");

    const sys_btn = CssColor4.parse("ButtonFace")?;
    expect(sys_btn.systemColorName()).toEqual("buttonface");
    const sys_fld = CssColor4.parse("Field")?;
    expect(sys_fld.systemColorName()).toEqual("field");
    const sys_txt = CssColor4.parse("CanvasText")?;
    expect(sys_txt.toSrgbU8()[0]).toBe(0);
    expect(sys_txt.toSrgbU8WithScheme(true)[0]).toBe(255);
});

// ============================================================================
// 6. Error Rejection & Strict Zero-Leak Stress Audit
// ============================================================================

test("color4: malformed input rejection and zero-leak serialization loop", () => {
    const alloc = std.testing.allocator;

    expectError(CssColor4.parse(""), CssColor4Error.InvalidSyntax);
    expectError(CssColor4.parse("#12345"), CssColor4Error.InvalidSyntax);
    expectError(CssColor4.parse("notacolor"), CssColor4Error.InvalidSyntax);
    expectError(CssColor4.parse("rgb(255, none, 0)"), CssColor4Error.InvalidComponent);
    expectError(CssColor4.parse("color(unknown-space 1 0 0)"), CssColor4Error.InvalidColorSpace);
    expectError(CssColor4.parse("color-mix(in srgb, red 0%, blue 0%)"), CssColor4Error.InvalidComponent);
    expectError(CssColor4.parse("color-mix(in srgb longer hue, red, blue)"), CssColor4Error.InvalidColorSpace);
    expectError(CssColor4.parse("light-dark(white)"), CssColor4Error.InvalidFunction);

    // Serialize a broad matrix through std.testing.allocator to guarantee 0-byte leaks
    const samples: [8][]const u8 = [
        "#ff0088",
        "rgba(10, 20, 30, 0.5)",
        "oklch(0.7 0.15 180 / 0.9)",
        "color(display-p3 1 0.5 0)",
        "color-mix(in oklch, rebeccapurple 40%, gold)",
        "light-dark(Canvas, CanvasText)",
        "rgb(from coral r calc(g + 10) b)",
        "lab(50 none 20 / none)",
    ];
    for (sample of samples) {
        const c = CssColor4.parse(sample)?;
        const sp = c.serializeSpecified(alloc)?;
        const cp = c.serializeComputed(alloc)?;
        expect(sp.len > 0).toBe(true);
        expect(cp.len > 0).toBe(true);
    }
});

// ============================================================================
// 7. WPT Precision & CSS Values 4 Regression: HWB 1-ULP, LCH 6-SigFig, Font sign()/trig
// ============================================================================

test("color4 & font: WPT HWB 1-ULP rounding, LCH 6-sig-fig CSSOM serialization & font-weight sign()/trig", () => {
    const alloc = std.testing.allocator;

    // 1. HWB exact percentage-domain conversion (fixes 1-ULP 127.49999999999999 -> 127)
    const hwb_30_50 = CssColor4.parse("hwb(120 30% 50%)")?;
    const uh1 = hwb_30_50.toSrgbU8();
    expect(uh1[0]).toBe(77);
    expect(uh1[1]).toBe(128);
    expect(uh1[2]).toBe(77);
    const sh1_spec = hwb_30_50.serializeSpecified(alloc)?;
    expect(sh1_spec.asSlice()).toEqual("rgb(77, 128, 77)");
    const sh1_comp = hwb_30_50.serializeComputed(alloc)?;
    expect(sh1_comp.asSlice()).toEqual("rgb(77, 128, 77)");

    const hwb_15_35 = CssColor4.parse("hwb(240 15% 35%)")?;
    const sh2 = hwb_15_35.serializeSpecified(alloc)?;
    expect(sh2.asSlice()).toEqual("rgb(38, 38, 166)");

    const hwb_50_50 = CssColor4.parse("hwb(120 50% 50%)")?;
    const sh3 = hwb_50_50.serializeSpecified(alloc)?;
    expect(sh3.asSlice()).toEqual("rgb(128, 128, 128)");

    // 2. CSSOM 6 significant digits (lch(10 20 1.28rad) -> 73.3386, not 73.338598)
    const lch_rad = CssColor4.parse("lch(10 20 1.28rad)")?;
    const sl_spec = lch_rad.serializeSpecified(alloc)?;
    expect(sl_spec.asSlice()).toEqual("lch(10 20 73.3386)");
    const sl_comp = lch_rad.serializeComputed(alloc)?;
    expect(sl_comp.asSlice()).toEqual("lch(10 20 73.3386)");

    const oklch_rad = CssColor4.parse("oklch(0.5 0.1 1.28rad)")?;
    const sok_rad = oklch_rad.serializeComputed(alloc)?;
    expect(sok_rad.asSlice()).toEqual("oklch(0.5 0.1 73.3386)");

    // Small non-zero values preserve 6 significant digits without scientific notation
    const small_p3 = CssColor4.parse("color(display-p3 0.01234567 0.001234567 123.4567)")?;
    const s_small = small_p3.serializeComputed(alloc)?;
    expect(s_small.asSlice()).toEqual("color(display-p3 0.0123457 0.00123457 123.457)");

    // 3. font-weight & font-stretch CSS Values 4/5 unitless-returning functions
    expect(isValidCssFontWeightValue("calc(100 + (sign(20cqw - 10px) * 5))")).toBe(true);
    expect(isValidCssFontWeightValue("calc(100 + (-sign(20cqw - 10px) * 5))")).toBe(true);
    expect(isValidCssFontWeightValue("calc(400 + (sin(30deg) * 100))")).toBe(true);
    expect(isValidCssFontWeightValue("calc(400 + (cos(0.5rad) * 100))")).toBe(true);
    expect(isValidCssFontWeightValue("calc(400 + (tan(0.1turn) * 100))")).toBe(true);
    expect(isValidCssFontWeightValue("calc(400 + (sin(atan2(10px, 20px)) * 100))")).toBe(true);
    // Reject invalid dimensioned math in font-weight
    expect(isValidCssFontWeightValue("calc(100 + 20px)")).toBe(false);
    expect(isValidCssFontWeightValue("calc(100 + (abs(20px) * 5))")).toBe(false);
    expect(isValidCssFontWeightValue("calc(100 + (sin(10px) * 5))")).toBe(false);
    expect(isValidCssFontWeightValue("calc(100 + 50%)")).toBe(false);
    // font-stretch still allows percentage & unitless sign/trig
    expect(isValidCssFontStretchValue("calc(100% + (sign(20cqw - 10px) * 5%))")).toBe(true);
});
