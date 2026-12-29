// Regression tests for CSS Values 4 math NaN propagation (445fbf8),
// CSS Color 4 non-finite <hue> preservation/resolution (fe674b8),
// and CSS Color 4 legacy rgb()/hsl()/hwb() with `none` modern serialization (4274e6d).

const std = @import("std");
import { test, expect_eq } from "cap:test";
import { OwnedBytes } from "cap:col";
import {
    CssMathRoundingStrategy,
    cssMathPow,
    cssMathLog,
    cssMathRound,
    cssMathClamp,
    cssMathHypot,
    evalCssMathExpr,
    CssColor4,
} from "cap:css";

fn approxEq(a: f64, b: f64, eps: f64): bool {
    const d = if (a >= b) a - b else b - a;
    return d <= eps;
}

fn checkSpecified(alloc: std.mem.Allocator, input: []const u8, expected: []const u8)! {
    const c = CssColor4.parse(input)?;
    const s: OwnedBytes = c.serializeSpecified(alloc)?;
    expect_eq(std.mem.eql(u8, s.asSlice(), expected), true);
}

fn checkComputed(alloc: std.mem.Allocator, input: []const u8, expected: []const u8)! {
    const c = CssColor4.parse(input)?;
    const s: OwnedBytes = c.serializeComputed(alloc)?;
    expect_eq(std.mem.eql(u8, s.asSlice(), expected), true);
}

fn checkBoth(alloc: std.mem.Allocator, input: []const u8, expected: []const u8)! {
    checkSpecified(alloc, input, expected)?;
    checkComputed(alloc, input, expected)?;
}

pub fn main()! {
    test("1. CSS Values 4 (445fbf8): pow() / log() / round() / clamp() / min() / max() NaN propagation", () => {
        // pow() special cases per CSS Values 4 #exponent-infinities
        expect_eq(std.math.isNan(cssMathPow(1.0, std.math.inf(f64))), true);
        expect_eq(std.math.isNan(cssMathPow(1.0, -std.math.inf(f64))), true);
        expect_eq(std.math.isNan(cssMathPow(-1.0, std.math.inf(f64))), true);
        expect_eq(std.math.isNan(cssMathPow(-1.0, -std.math.inf(f64))), true);
        expect_eq(std.math.isNan(cssMathPow(std.math.nan(f64), 0.0)), true);
        expect_eq(std.math.isNan(cssMathPow(1.0, std.math.nan(f64))), true);
        expect_eq(std.math.isNan(cssMathPow(std.math.nan(f64), std.math.nan(f64))), true);
        expect_eq(approxEq(cssMathPow(2.0, 3.0), 8.0, 1e-9), true);
        expect_eq(std.math.isPositiveInf(cssMathPow(2.0, std.math.inf(f64))), true);
        expect_eq(approxEq(cssMathPow(2.0, -std.math.inf(f64)), 0.0, 1e-12), true);

        // log() special cases: base == 1, base <= 0, NaN, x < 0, and log(1, 0.5) == +0.0
        expect_eq(std.math.isNan(cssMathLog(2.0, 1.0) catch 0.0), true);
        expect_eq(std.math.isNan(cssMathLog(2.0, 0.0) catch 0.0), true);
        expect_eq(std.math.isNan(cssMathLog(2.0, -2.0) catch 0.0), true);
        expect_eq(std.math.isNan(cssMathLog(std.math.nan(f64), 2.0) catch 0.0), true);
        expect_eq(std.math.isNan(cssMathLog(2.0, std.math.nan(f64)) catch 0.0), true);
        expect_eq(std.math.isNan(cssMathLog(-1.0, null) catch 0.0), true);
        expect_eq(std.math.isNan(cssMathLog(-1.0, 2.0) catch 0.0), true);
        expect_eq(std.math.isNegativeInf(cssMathLog(0.0, null) catch 0.0), true);
        expect_eq(std.math.isNegativeInf(cssMathLog(0.0, 2.0) catch 0.0), true);
        expect_eq(std.math.isPositiveInf(cssMathLog(0.0, 0.5) catch 0.0), true);

        const log_1_half = cssMathLog(1.0, 0.5) catch -1.0;
        expect_eq(log_1_half == 0.0, true);
        expect_eq(std.math.signbit(log_1_half), false);
        expect_eq(std.math.isPositiveInf(evalCssMathExpr("calc(1 / log(1, 0.5))") catch 0.0), true);
        expect_eq(approxEq(evalCssMathExpr("calc(10 * log(8, 2))") catch 0.0, 30.0, 1e-9), true);
        expect_eq(approxEq(evalCssMathExpr("calc(100 * pow(2, 3))") catch 0.0, 800.0, 1e-9), true);

        // round() NaN & infinity propagation
        expect_eq(std.math.isNan(cssMathRound(.Nearest, std.math.inf(f64), std.math.nan(f64)) catch 0.0), true);
        expect_eq(std.math.isNan(cssMathRound(.Nearest, -std.math.inf(f64), std.math.nan(f64)) catch 0.0), true);
        expect_eq(std.math.isNan(cssMathRound(.Nearest, 5.0, std.math.nan(f64)) catch 0.0), true);
        expect_eq(std.math.isNan(cssMathRound(.Nearest, std.math.nan(f64), 5.0) catch 0.0), true);
        expect_eq(std.math.isNan(cssMathRound(.Nearest, std.math.inf(f64), std.math.inf(f64)) catch 0.0), true);
        expect_eq(std.math.isNan(cssMathRound(.Up, 5.0, 0.0) catch 0.0), true);
        expect_eq(std.math.isPositiveInf(cssMathRound(.Nearest, std.math.inf(f64), 5.0) catch 0.0), true);
        expect_eq(std.math.isNegativeInf(cssMathRound(.Nearest, -std.math.inf(f64), 5.0) catch 0.0), true);
        const r_neg_inf_step = cssMathRound(.Nearest, -5.0, std.math.inf(f64)) catch 1.0;
        expect_eq(r_neg_inf_step == 0.0 && std.math.signbit(r_neg_inf_step), true);
        expect_eq(std.math.isPositiveInf(cssMathRound(.Up, 5.0, std.math.inf(f64)) catch 0.0), true);
        expect_eq(std.math.isNegativeInf(cssMathRound(.Down, -5.0, std.math.inf(f64)) catch 0.0), true);
        expect_eq(approxEq(cssMathRound(.Nearest, -2.5, 1.0) catch 0.0, -2.0, 1e-9), true);
        expect_eq(approxEq(cssMathRound(.Up, 11.0, -5.0) catch 0.0, 15.0, 1e-9), true);

        // Full expression matrix from commit 445fbf8
        const nan_exprs: [14][]const u8 = [
            "pow(1, infinity)",
            "pow(-1, -infinity)",
            "pow(1, -infinity)",
            "pow(-1, infinity)",
            "pow(NaN, 0)",
            "pow(1, NaN)",
            "log(2, 1)",
            "log(2, 0)",
            "log(2, -1)",
            "round(infinity, NaN)",
            "round(5, NaN)",
            "round(up, infinity, NaN)",
            "min(50, NaN)",
            "max(50, NaN)",
        ];
        for (expr of nan_exprs) {
            const v = evalCssMathExpr(expr) catch 0.0;
            expect_eq(std.math.isNan(v), true);
        }

        // clamp() collapses to NaN if ANY argument is NaN
        expect_eq(std.math.isNan(cssMathClamp(std.math.nan(f64), 50.0, 100.0)), true);
        expect_eq(std.math.isNan(cssMathClamp(10.0, std.math.nan(f64), 100.0)), true);
        expect_eq(std.math.isNan(cssMathClamp(10.0, 50.0, std.math.nan(f64))), true);
        expect_eq(std.math.isNan(evalCssMathExpr("clamp(NaN, 50, 100)") catch 0.0), true);
        expect_eq(std.math.isNan(evalCssMathExpr("clamp(50, NaN, 100)") catch 0.0), true);
        expect_eq(std.math.isNan(evalCssMathExpr("clamp(10, 50, NaN)") catch 0.0), true);
        expect_eq(approxEq(evalCssMathExpr("clamp(10, 100, 120)") catch 0.0, 100.0, 1e-9), true);

        // hypot() NaN propagation
        const h_nan: [2]f64 = [3.0, std.math.nan(f64)];
        expect_eq(std.math.isNan(cssMathHypot(h_nan[0..]) catch 0.0), true);
    });

    test("2. CSS Color 4 (fe674b8): non-finite <hue> preserved at parse time & resolved to 0deg at computed time", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .{};
        {
            const alloc = gpa.allocator();

            // lch() / oklch() with calc(infinity), calc(-infinity), calc(0 / 0), calc(NaN)
            const hues: [4][]const u8 = [
                "calc(infinity)",
                "calc(-infinity)",
                "calc(0 / 0)",
                "calc(NaN)",
            ];
            const expected_spec_hues: [4][]const u8 = [
                "calc(infinity)",
                "calc(-infinity)",
                "calc(NaN)",
                "calc(NaN)",
            ];
            for (i of 0..hues.len) {
                let lch_buf: [64]u8 = undefined;
                const lch_in = std.fmt.bufPrint(&lch_buf, "lch(50 10 {s})", .{ hues[i] }) catch unreachable;
                let lch_spec_buf: [64]u8 = undefined;
                const lch_spec = std.fmt.bufPrint(&lch_spec_buf, "lch(50 10 {s})", .{ expected_spec_hues[i] }) catch unreachable;

                const lch_c = CssColor4.parse(lch_in) catch unreachable;
                expect_eq(!std.math.isFinite(lch_c.c2), true);
                checkSpecified(alloc, lch_in, lch_spec) catch unreachable;
                checkComputed(alloc, lch_in, "lch(50 10 0)") catch unreachable;

                let ok_buf: [64]u8 = undefined;
                const ok_in = std.fmt.bufPrint(&ok_buf, "oklch(0.5 0.1 {s})", .{ hues[i] }) catch unreachable;
                let ok_spec_buf: [64]u8 = undefined;
                const ok_spec = std.fmt.bufPrint(&ok_spec_buf, "oklch(0.5 0.1 {s})", .{ expected_spec_hues[i] }) catch unreachable;

                const ok_c = CssColor4.parse(ok_in) catch unreachable;
                expect_eq(!std.math.isFinite(ok_c.c2), true);
                checkSpecified(alloc, ok_in, ok_spec) catch unreachable;
                checkComputed(alloc, ok_in, "oklch(0.5 0.1 0)") catch unreachable;
            }

            // Finite hue still normalizes into [0, 360)
            checkBoth(alloc, "lch(50 10 calc(400deg))", "lch(50 10 40)") catch unreachable;

            // Legacy hsl() and hwb() convert to sRGB using 0deg hue
            checkBoth(alloc, "hsl(calc(infinity) 100% 50%)", "rgb(255, 0, 0)") catch unreachable;
            checkBoth(alloc, "hwb(calc(-infinity) 20% 10%)", "rgb(230, 51, 51)") catch unreachable;

            // Modern hsl() / hwb() with `none` preserves non-finite hue in specified, zeroes to 0 in computed
            checkSpecified(alloc, "hsl(calc(infinity) none 50%)", "hsl(calc(infinity) none 50%)") catch unreachable;
            checkComputed(alloc, "hsl(calc(infinity) none 50%)", "hsl(0 none 50%)") catch unreachable;
            checkSpecified(alloc, "hwb(calc(0 / 0) 20% none)", "hwb(calc(NaN) 20% none)") catch unreachable;
            checkComputed(alloc, "hwb(calc(0 / 0) 20% none)", "hwb(0 20% none)") catch unreachable;

            // Color space conversion and zeroNonFiniteHue() treat non-finite hue as 0deg
            const lch_inf = CssColor4.parse("lch(50 10 calc(infinity))") catch unreachable;
            const lch_zero = CssColor4.parse("lch(50 10 0)") catch unreachable;
            const u_inf = lch_inf.toSrgbU8();
            const u_zero = lch_zero.toSrgbU8();
            expect_eq(u_inf[0], u_zero[0]);
            expect_eq(u_inf[1], u_zero[1]);
            expect_eq(u_inf[2], u_zero[2]);

            let mut_c = lch_inf;
            mut_c.zeroNonFiniteHue();
            expect_eq(mut_c.c2 == 0.0, true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. CSS Color 4 (4274e6d): legacy rgb()/hsl()/hwb() with `none` serialize in modern form", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .{};
        {
            const alloc = gpa.allocator();

            // rgb() / rgba() with `none` -> color(srgb ...) in BOTH specified and computed
            checkBoth(alloc, "rgb(none none none)", "color(srgb none none none)") catch unreachable;
            checkBoth(alloc, "rgb(128 none none / none)", "color(srgb 0.501961 none none / none)") catch unreachable;
            checkBoth(alloc, "rgb(20% none none)", "color(srgb 0.2 none none)") catch unreachable;
            checkBoth(alloc, "rgba(none none none / 50%)", "color(srgb none none none / 0.5)") catch unreachable;

            // hsl() / hsla() with `none` -> hsl(...) with % on finite S and L (even if written as numbers!)
            checkBoth(alloc, "hsl(none none none)", "hsl(none none none)") catch unreachable;
            checkBoth(alloc, "hsl(none none none / none)", "hsl(none none none / none)") catch unreachable;
            checkBoth(alloc, "hsl(120 none none)", "hsl(120 none none)") catch unreachable;
            checkBoth(alloc, "hsl(120 80% none)", "hsl(120 80% none)") catch unreachable;
            checkBoth(alloc, "hsl(120 none 50%)", "hsl(120 none 50%)") catch unreachable;
            checkBoth(alloc, "hsl(120 100% 50% / none)", "hsl(120 100% 50% / none)") catch unreachable;
            checkBoth(alloc, "hsl(none 100% 50%)", "hsl(none 100% 50%)") catch unreachable;
            checkBoth(alloc, "hsl(120 none 50 / 0.5)", "hsl(120 none 50% / 0.5)") catch unreachable;
            checkBoth(alloc, "hsl(120 30 none)", "hsl(120 30% none)") catch unreachable;
            checkBoth(alloc, "hsla(270 50 none / 50%)", "hsl(270 50% none / 0.5)") catch unreachable;

            // hwb() with `none` -> hwb(...) with % on finite W and B
            checkBoth(alloc, "hwb(none none none)", "hwb(none none none)") catch unreachable;
            checkBoth(alloc, "hwb(120 80% none)", "hwb(120 80% none)") catch unreachable;
            checkBoth(alloc, "hwb(120 30 50 / none)", "hwb(120 30% 50% / none)") catch unreachable;
            checkBoth(alloc, "hwb(120 20 none / 0.5)", "hwb(120 20% none / 0.5)") catch unreachable;

            // Relative colors & color-mix() carrying `none`
            checkBoth(alloc, "rgb(from rgb(none none none) r g b)", "color(srgb none none none)") catch unreachable;
            checkBoth(alloc, "rgb(from rgb(20% none 60%) r g b)", "color(srgb 0.2 none 0.6)") catch unreachable;
            checkBoth(alloc, "hsl(from rebeccapurple h s none)", "hsl(270 50% none)") catch unreachable;
            checkBoth(alloc, "hwb(from hwb(120deg 20% 50%) h w none)", "hwb(120 20% none)") catch unreachable;
            checkBoth(alloc, "hsl(from hsl(none none none) h s l)", "hsl(none none none)") catch unreachable;
            checkBoth(alloc, "hsl(from hsl(120deg none 50% / .5) h s l)", "hsl(120 none 50% / 0.5)") catch unreachable;
            checkBoth(alloc, "hwb(from hwb(120deg 20% 50% / none) h w b / alpha)", "hwb(120 20% 50% / none)") catch unreachable;
            checkBoth(
                alloc,
                "color-mix(in hsl, hsl(120deg 40% 40% / none), hsl(0deg 40% 40% / none))",
                "hsl(60 40% 40% / none)",
            ) catch unreachable;

            // Legacy colors WITHOUT `none` preserve legacy rgb() form
            checkBoth(alloc, "rgb(128 0 0)", "rgb(128, 0, 0)") catch unreachable;
            checkBoth(alloc, "hsl(120deg 100% 50%)", "rgb(0, 255, 0)") catch unreachable;
            checkBoth(alloc, "hwb(120deg 20% 50%)", "rgb(51, 128, 51)") catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}
