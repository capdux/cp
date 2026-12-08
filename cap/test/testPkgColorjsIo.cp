import {
    Color,
    vec3,
    SpaceId,
    WhitePoint,
    CatMethod,
    HueArc,
    DeltaEMethod,
    ContrastMethod,
    GamutMethod,
    GamutOptions,
    RangeOptions,
    StepsOptions,
    SerializeFormat,
    SerializeOptions,
    DisplayOptions,
    approxEq,
    approxEqVec3,
    isNone,
    adaptXYZ,
    whitePointXYZ,
    xyzToXy,
    xyzToUv,
    lookupKeyword,
    findExactKeyword,
    findSpaceById,
    resolveCoordRef,
    meetsWcagAA,
    meetsWcagAAA,
    parse,
    tryColor,
    to,
    inGamut,
    toGamut,
    deltaE,
    contrast,
    mix,
    steps,
    lighten,
    darken,
    asSrgb,
    asOklch,
    compositeOver,
    complement,
    triad,
    selectDisplayGamut,
    prepareForDisplay,
    displayColorBuf,
} from "../../packages/colorjs.io/src/index.cp";

const std = @import("std");

fn expectClose(actual: f64, expected: f64, eps: f64): !void {
    if (!approxEq(actual, expected, eps)) {
        std.debug.print("expectClose failed: actual={d}, expected={d}, eps={d}\n", .{ actual, expected, eps });
        return error.TestExpectedEqual;
    }
}

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Parsing: hex, rgb, rgba, hsl, hwb, lab, lch, oklab, oklch, color(), named colors
    {
        const c_hex3 = try Color.parse("#f0a");
        try expectClose(c_hex3.coords[0], 1.0, 1e-6);
        try expectClose(c_hex3.coords[1], 0.0, 1e-6);
        try expectClose(c_hex3.coords[2], 170.0 / 255.0, 1e-6);
        try expectClose(c_hex3.alpha, 1.0, 1e-6);

        const c_hex4 = try Color.parse("#f0a8");
        try expectClose(c_hex4.alpha, 136.0 / 255.0, 1e-6);

        const c_hex6 = try Color.parse("#ff6347");
        try expectClose(c_hex6.coords[0], 1.0, 1e-6);
        try expectClose(c_hex6.coords[1], 99.0 / 255.0, 1e-6);
        try expectClose(c_hex6.coords[2], 71.0 / 255.0, 1e-6);

        const c_hex8 = try Color.parse("#336699cc");
        try expectClose(c_hex8.coords[0], 0.2, 1e-6);
        try expectClose(c_hex8.coords[1], 0.4, 1e-6);
        try expectClose(c_hex8.coords[2], 0.6, 1e-6);
        try expectClose(c_hex8.alpha, 0.8, 1e-6);

        const c_rgb = try Color.parse("rgb(255, 128, 0)");
        try expectClose(c_rgb.coords[0], 1.0, 1e-6);
        try expectClose(c_rgb.coords[1], 128.0 / 255.0, 1e-6);
        try expectClose(c_rgb.coords[2], 0.0, 1e-6);

        const c_rgb_mod = try Color.parse("rgb(50% 25% 75% / 50%)");
        try expectClose(c_rgb_mod.coords[0], 0.5, 1e-6);
        try expectClose(c_rgb_mod.coords[1], 0.25, 1e-6);
        try expectClose(c_rgb_mod.coords[2], 0.75, 1e-6);
        try expectClose(c_rgb_mod.alpha, 0.5, 1e-6);

        const c_hsl = try Color.parse("hsl(0.5turn 100% 50%)");
        try std.testing.expectEqual(SpaceId.Hsl, c_hsl.space);
        try expectClose(c_hsl.coords[0], 180.0, 1e-6);
        try expectClose(c_hsl.coords[1], 100.0, 1e-6);
        try expectClose(c_hsl.coords[2], 50.0, 1e-6);

        const c_hwb = try Color.parse("hwb(120deg 20% 30%)");
        try std.testing.expectEqual(SpaceId.Hwb, c_hwb.space);
        try expectClose(c_hwb.coords[0], 120.0, 1e-6);
        try expectClose(c_hwb.coords[1], 20.0, 1e-6);
        try expectClose(c_hwb.coords[2], 30.0, 1e-6);

        const c_lab = try Color.parse("lab(50% 40 -20)");
        try std.testing.expectEqual(SpaceId.Lab, c_lab.space);
        try expectClose(c_lab.coords[0], 50.0, 1e-6);
        try expectClose(c_lab.coords[1], 40.0, 1e-6);
        try expectClose(c_lab.coords[2], -20.0, 1e-6);

        const c_lch = try Color.parse("lch(60% 50 200grad)");
        try std.testing.expectEqual(SpaceId.Lch, c_lch.space);
        try expectClose(c_lch.coords[2], 180.0, 1e-6);

        const c_oklab = try Color.parse("oklab(60% 0.1 -0.1)");
        try std.testing.expectEqual(SpaceId.Oklab, c_oklab.space);
        try expectClose(c_oklab.coords[0], 0.6, 1e-6);

        const c_oklch = try Color.parse("oklch(0.7 0.15 none / 0.8)");
        try std.testing.expectEqual(SpaceId.Oklch, c_oklch.space);
        try std.testing.expect(isNone(c_oklch.coords[2]));
        try expectClose(c_oklch.alpha, 0.8, 1e-6);

        const c_p3 = try Color.parse("color(display-p3 0 1 0)");
        try std.testing.expectEqual(SpaceId.P3, c_p3.space);
        try expectClose(c_p3.coords[1], 1.0, 1e-6);

        const c_named = try Color.parse("RebeccaPurple");
        try expectClose(c_named.coords[0], 102.0 / 255.0, 1e-6);
        try expectClose(c_named.coords[1], 51.0 / 255.0, 1e-6);
        try expectClose(c_named.coords[2], 153.0 / 255.0, 1e-6);

        const c_trans = try Color.parse("transparent");
        try expectClose(c_trans.alpha, 0.0, 1e-6);

        try std.testing.expect(tryColor("not-a-color") == null);
        try std.testing.expect(lookupKeyword("tomato") != null);
        try std.testing.expectEqual(SpaceId.P3, findSpaceById("display-p3").?);
        const cr = resolveCoordRef("oklch.c", .Srgb).?;
        try std.testing.expectEqual(SpaceId.Oklch, cr.space);
        try std.testing.expectEqual(@as(usize, 1), cr.index);
    }

    // 2. Space conversions & round-trips across major spaces
    {
        const sample = try Color.parse("#e05a2b");
        const spaces: [22]SpaceId = [
            .SrgbLinear,
            .XyzD65,
            .XyzD50,
            .XyzAbsD65,
            .Lab,
            .LabD65,
            .Lch,
            .Oklab,
            .Oklch,
            .Oklrab,
            .Oklrch,
            .Okhsl,
            .Okhsv,
            .P3,
            .A98Rgb,
            .ProPhoto,
            .Rec2020,
            .Hsl,
            .Hsv,
            .Hwb,
            .Luv,
            .Hsluv,
        ];
        let i: usize = 0;
        while (i < spaces.len) : (i += 1) {
            const converted = sample.to(spaces[i]);
            const back = converted.to(.Srgb);
            try std.testing.expect(approxEqVec3(sample.coords, back.coords, 1e-4));
        }

        // HDR & CAM & Helmlab spaces round-trip
        const hdr_spaces: [9]SpaceId = [
            .Jzazbz,
            .Jzczhz,
            .Ictcp,
            .Rec2100Pq,
            .Rec2100Hlg,
            .Cam16Jmh,
            .Hct,
            .Helmlab,
            .HelmGen,
        ];
        let j: usize = 0;
        while (j < hdr_spaces.len) : (j += 1) {
            const converted = sample.to(hdr_spaces[j]);
            const back = converted.to(.Srgb);
            try std.testing.expect(approxEqVec3(sample.coords, back.coords, 2e-3));
        }

        // Known reference values: sRGB red -> Lab & Oklab
        const red = Color.fromSrgb(1.0, 0.0, 0.0);
        const red_lab = red.to(.Lab);
        try expectClose(red_lab.coords[0], 54.29, 0.1);
        try expectClose(red_lab.coords[1], 80.81, 0.2);
        try expectClose(red_lab.coords[2], 69.89, 0.2);

        const red_ok = red.to(.Oklab);
        try expectClose(red_ok.coords[0], 0.62796, 1e-3);
        try expectClose(red_ok.coords[1], 0.22486, 1e-3);
        try expectClose(red_ok.coords[2], 0.12585, 1e-3);

        // Gamut-relative space oklch-srgb
        const red_rel = red.to(.OklchSrgb);
        try expectClose(red_rel.coords[1], 1.0, 1e-2);
        const red_rel_back = red_rel.to(.Srgb);
        try std.testing.expect(approxEqVec3(red.coords, red_rel_back.coords, 2e-3));
    }

    // 3. Chromatic adaptation (Bradford, VonKries, CAT02, CAT16) & Chromaticity
    {
        const d65 = whitePointXYZ(.D65);
        const d50 = whitePointXYZ(.D50);
        const methods: [4]CatMethod = [.Bradford, .VonKries, .CAT02, .CAT16];
        let i: usize = 0;
        while (i < methods.len) : (i += 1) {
            const adapted = adaptXYZ(.D65, .D50, d65, methods[i]);
            try std.testing.expect(approxEqVec3(adapted, d50, 1e-4));
            const back = adaptXYZ(.D50, .D65, adapted, methods[i]);
            try std.testing.expect(approxEqVec3(back, d65, 1e-4));
        }

        const white = Color.fromSrgb(1.0, 1.0, 1.0);
        const w_xy = white.xy();
        try expectClose(w_xy[0], 0.3127, 1e-3);
        try expectClose(w_xy[1], 0.3290, 1e-3);
        const w_uv = white.uv();
        try expectClose(w_uv[0], 0.1978, 1e-3);
        try expectClose(w_uv[1], 0.4683, 1e-3);
        * = xyzToXy(d65);
        * = xyzToUv(d65);
    }

    // 4. All 9 Delta E metrics
    {
        const red = Color.fromSrgb(1.0, 0.0, 0.0);
        const blue = Color.fromSrgb(0.0, 0.0, 1.0);
        const all_de: [9]DeltaEMethod = [
            .DeltaE76,
            .DeltaE2000,
            .DeltaECMC,
            .DeltaEOK,
            .DeltaEOK2,
            .DeltaEITP,
            .DeltaEJz,
            .DeltaEHCT,
            .DeltaEHelmlab,
        ];
        let i: usize = 0;
        while (i < all_de.len) : (i += 1) {
            const self_de = deltaE(red, red, all_de[i]);
            try expectClose(self_de, 0.0, 1e-6);
            const diff_de = deltaE(red, blue, all_de[i]);
            try std.testing.expect(diff_de > 0.0);
        }
        // Specific reference checks
        try std.testing.expect(red.deltaE2000(blue) > 50.0);
        try std.testing.expect(red.deltaE76(blue) > 100.0);
        try std.testing.expect(red.deltaEOK(blue) > 0.4);
        try std.testing.expect(red.deltaEOK2(blue) > red.deltaEOK(blue));
    }

    // 5. All 6 Contrast algorithms & Luminance
    {
        const white = Color.fromSrgb(1.0, 1.0, 1.0);
        const black = Color.fromSrgb(0.0, 0.0, 0.0);

        try expectClose(white.luminance(), 1.0, 1e-5);
        try expectClose(black.luminance(), 0.0, 1e-5);

        const wcag = contrast(white, black, .WCAG21);
        try expectClose(wcag, 21.0, 1e-4);
        try std.testing.expect(meetsWcagAA(wcag, false));
        try std.testing.expect(meetsWcagAAA(wcag, false));

        const apca_bow = white.contrastAPCA(black);
        try std.testing.expect(apca_bow > 100.0);
        const apca_wob = black.contrastAPCA(white);
        try std.testing.expect(apca_wob < -100.0);

        const lstar = contrast(white, black, .Lstar);
        try expectClose(lstar, 100.0, 1e-3);

        const michelson = contrast(white, black, .Michelson);
        try expectClose(michelson, 1.0, 1e-5);

        const weber = contrast(white, black, .Weber);
        try expectClose(weber, 50000.0, 1e-3);

        const dphi = contrast(white, black, .DeltaPhi);
        try std.testing.expect(dphi > 95.0);
    }

    // 6. Gamut checking & Gamut mapping (Clip, CSS, Raytrace, LchChroma, OklchChroma, Hct)
    {
        const p3_green = try parse("color(display-p3 0 1 0)");
        try std.testing.expect(inGamut(p3_green, .P3));
        try std.testing.expect(!inGamut(p3_green, .Srgb));
        try std.testing.expectEqual(SpaceId.P3, selectDisplayGamut(p3_green));

        const g_methods: [6]GamutMethod = [
            .Clip,
            .Css,
            .Raytrace,
            .LchChroma,
            .OklchChroma,
            .Hct,
        ];
        let i: usize = 0;
        while (i < g_methods.len) : (i += 1) {
            const mapped = toGamut(p3_green, GamutOptions{
                target_space: .Srgb,
                method: g_methods[i],
            });
            try std.testing.expect(inGamut(mapped, .Srgb));
        }
    }

    // 7. Interpolation, mix, range, steps, variations, compositing, harmonies
    {
        const red = Color.fromSrgb(1.0, 0.0, 0.0);
        const blue = Color.fromSrgb(0.0, 0.0, 1.0);

        const mid = mix(red, blue, 0.5, RangeOptions{ space: .Oklch, hue: .Shorter });
        const mid_oklch = asOklch(mid);
        try std.testing.expect(mid_oklch.l > 0.4 && mid_oklch.l < 0.7);

        const mid_longer = mix(red, blue, 0.5, RangeOptions{ space: .Oklch, hue: .Longer });
        try std.testing.expect(@abs(mid_oklch.h - asOklch(mid_longer).h) > 90.0);

        const st = try steps(red, blue, StepsOptions{
            range: RangeOptions{ space: .Oklab },
            steps: 5,
        }, allocator);
        defer allocator.free(st);
        try std.testing.expectEqual(@as(usize, 5), st.len);
        try std.testing.expect(approxEqVec3(st[0].to(.Srgb).coords, red.coords, 1e-3));
        try std.testing.expect(approxEqVec3(st[4].to(.Srgb).coords, blue.coords, 1e-3));

        const lighter = lighten(red, 0.2);
        try std.testing.expect(asOklch(lighter).l > asOklch(red).l);
        const darker = darken(red, 0.2);
        try std.testing.expect(asOklch(darker).l < asOklch(red).l);

        const semi_red = Color.fromSrgbAlpha(1.0, 0.0, 0.0, 0.5);
        const white = Color.fromSrgb(1.0, 1.0, 1.0);
        const comp = compositeOver(semi_red, white, .Srgb);
        const comp_rgb = asSrgb(comp);
        try expectClose(comp_rgb.r, 1.0, 1e-5);
        try expectClose(comp_rgb.g, 0.5, 1e-5);
        try expectClose(comp_rgb.b, 0.5, 1e-5);

        const tri = triad(red);
        try std.testing.expectEqual(@as(usize, 3), tri.len);
        * = complement(red);
    }

    // 8. Serialization (Hex, RGB, HSL, OKLCh, color(display-p3), Keyword, Display)
    {
        let buf: [128]u8 = undefined;
        const red = Color.fromSrgb(1.0, 0.0, 0.0);
        const hex_collapsed = red.toHex(&buf);
        try std.testing.expectEqualStrings("#f00", hex_collapsed);

        const hex_full = red.toStringBuf(SerializeOptions{ format: .Hex, collapse_hex: false }, &buf);
        try std.testing.expectEqualStrings("#ff0000", hex_full);

        const kw_str = red.toStringBuf(SerializeOptions{ format: .Keyword }, &buf);
        try std.testing.expectEqualStrings("red", kw_str);
        try std.testing.expectEqualStrings("red", findExactKeyword(red.coords).?);

        const p3 = Color.initOpaque(.P3, vec3(0.0, 1.0, 0.0));
        const p3_str = p3.toStringBuf(SerializeOptions{ format: .ColorFunc, in_gamut: false }, &buf);
        try std.testing.expectEqualStrings("color(display-p3 0 1 0)", p3_str);

        const disp = prepareForDisplay(p3, DisplayOptions{ space: .Srgb });
        try std.testing.expect(disp.was_gamut_mapped);
        try std.testing.expect(inGamut(disp.color, .Srgb));
        const disp_str = displayColorBuf(p3, DisplayOptions{ space: .Srgb }, &buf);
        try std.testing.expect(disp_str.len > 0);

        const alloc_str = try to(red, .Hsl).toString(SerializeOptions{ format: .Hsl }, allocator);
        defer allocator.free(alloc_str);
        try std.testing.expect(std.mem.startsWith(u8, alloc_str, "hsl("));
    }
}
