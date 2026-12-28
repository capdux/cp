// Origin: Ported from _ref/blood/pkg/ui/tokens/{spec,theme}.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Design scales (`SPACE_*`, `RADIUS_*`, `BORDER_*`), WCAG 2.1 luminance & contrast helpers
// (delegating directly to `cap:color.Wcag` & `cap:color.Rgba`), OKLCH dark/light surface & ink
// palette tables (`Tone`, `Tok`, `Ink`, `Pen16`, `ToneRow`, `InkRow`, `TokenTheme`, `TokColor`,
// `FontSlot`), harmonic OKLCH surface ladder generation, and full `SemanticTokens` resolution.

import std from "std";
import {
    Oklab, Oklch, Palette, Rgba, Wcag, darken, lighten, mixOklab, oklabToOklch, oklabToRgb,
    oklchToOklab, rgbToOklab, srgbToLinear,
} from "cap:color";
import { Color, rgbBytes } from "../gpu/abi.cp";
import { PackedColor } from "./types.cp";

// ============================================================================
// Spacing, Radius & Border Scales (from spec.blood)
// ============================================================================

pub const SPACE_XS: f32 = 4.0;
pub const SPACE_SM: f32 = 8.0;
pub const SPACE_MD: f32 = 12.0;
pub const SPACE_LG: f32 = 16.0;
pub const SPACE_XL: f32 = 24.0;
pub const SPACE_2XL: f32 = 32.0;

pub const RADIUS_NONE: f32 = 0.0;
pub const RADIUS_SM: f32 = 4.0;
pub const RADIUS_MD: f32 = 6.0;
pub const RADIUS_LG: f32 = 8.0;
pub const RADIUS_XL: f32 = 12.0;

pub const BORDER_HAIRLINE: f32 = 1.0;
pub const BORDER_FOCUS: f32 = 2.0;

// ============================================================================
// WCAG 2.1 Relative Luminance & Contrast Ratio (Reusing `cap:color.Wcag`)
// ============================================================================

/// Converts a packed `0xRRGGBB` sRGB integer to `cap:color.Rgba` (opaque).
@inline
pub fn rgb24ToRgba(rgb: u32): Rgba {
    const b = rgbBytes(rgb);
    return Rgba.rgb(b[0], b[1], b[2]);
}

/// Converts `cap:color.Rgba` back to packed `0xRRGGBB`.
@inline
pub fn rgbaToRgb24(c: Rgba): u32 {
    return ((c.r as u32) << 16) | ((c.g as u32) << 8) | (c.b as u32);
}

/// WCAG 2.1 relative luminance of a packed `0xRRGGBB` sRGB colour in `[0.0, 1.0]` (`f64`).
pub fn relativeLuminanceF64(rgb: u32): f64 {
    return Wcag.relativeLuminance(rgb24ToRgba(rgb));
}

/// WCAG 2.1 relative luminance of a packed `0xRRGGBB` sRGB colour in `[0.0, 1.0]` (`f32`).
pub fn relativeLuminance(rgb: u32): f32 {
    return @floatCast(relativeLuminanceF64(rgb));
}

/// WCAG 2.1 contrast ratio `(hi + 0.05) / (lo + 0.05)` in `[1.0, 21.0]` (`f64`).
pub fn contrastRatioF64(a: u32, b: u32): f64 {
    return Wcag.contrastRatio(rgb24ToRgba(a), rgb24ToRgba(b));
}

/// WCAG 2.1 contrast ratio in `[1.0, 21.0]` (`f32`, symmetric in `a` and `b`).
pub fn contrastRatio(a: u32, b: u32): f32 {
    return @floatCast(contrastRatioF64(a, b));
}

/// Whether `fg` and `bg` meet WCAG 2.1 AA normal-text contrast (`>= 4.5:1`).
pub fn meetsAa(fg: u32, bg: u32): bool {
    return Wcag.meetsAA(rgb24ToRgba(fg), rgb24ToRgba(bg));
}

/// Whether `fg` and `bg` meet WCAG 2.1 AA large-text / UI-component contrast (`>= 3.0:1`).
pub fn meetsAaLarge(fg: u32, bg: u32): bool {
    return Wcag.meetsAALarge(rgb24ToRgba(fg), rgb24ToRgba(bg));
}

/// Whether `fg` and `bg` meet WCAG 2.1 AAA normal-text contrast (`>= 7.0:1`).
pub fn meetsAaa(fg: u32, bg: u32): bool {
    return Wcag.meetsAAA(rgb24ToRgba(fg), rgb24ToRgba(bg));
}

/// Picks either `#000000` or `#FFFFFF` for highest WCAG contrast over `bg_rgb`.
pub fn bestTextRgb(bg_rgb: u32): u32 {
    return rgbaToRgb24(Wcag.bestTextColor(rgb24ToRgba(bg_rgb)));
}

/// Perceptually mixes two `0xRRGGBB` colors in OKLab space via `cap:color.mixOklab`.
pub fn mixRgbOklab(a: u32, b: u32, t: f64): u32 {
    return rgbaToRgb24(mixOklab(rgb24ToRgba(a), rgb24ToRgba(b), t));
}

/// Converts OKLCH `(l, c, h_deg)` into packed `0xRRGGBB` via `cap:color`.
pub fn oklchToRgb24(l: f64, c: f64, h_deg: f64): u32 {
    const lab = oklchToOklab(Oklch{ l: l, c: c, h: h_deg });
    return rgbaToRgb24(oklabToRgb(lab));
}

/// Converts packed `0xRRGGBB` into OKLCH via `cap:color`.
pub fn rgb24ToOklch(rgb: u32): Oklch {
    return oklabToOklch(rgbToOklab(rgb24ToRgba(rgb)));
}

// ============================================================================
// Surface Tones, Code Tokens, Semantic Inks & Terminal Pens (from theme.blood)
// ============================================================================

/// Surface roles, darkest to most raised in dark theme. `Inherit` paints nothing.
pub enum Tone: u8 {
    Inherit = 0,
    Sunken = 1,
    Base = 2,
    Raised = 3,
    Overlay = 4,
    Selected = 5,

    /// Row index in `DARK_TONES` / `LIGHT_TONES` (`Inherit` resolves to `Base` = 1).
    fn slot(): usize {
        switch (_) {
            .Sunken => return 0,
            .Inherit => return 1,
            .Base => return 1,
            .Raised => return 2,
            .Overlay => return 3,
            .Selected => return 4,
        }
    }

    fn name(): string {
        switch (_) {
            .Inherit => return "inherit",
            .Sunken => return "sunken",
            .Base => return "base",
            .Raised => return "raised",
            .Overlay => return "overlay",
            .Selected => return "selected",
        }
    }
}

/// Code token roles borrowing semantic ink colours.
pub enum Tok: u8 {
    Plain = 0,
    Keyword = 1,
    Type = 2,
    Literal = 3,
    Str = 4,
    Comment = 5,

    fn ink(): Ink {
        switch (_) {
            .Plain => return Ink.Text,
            .Keyword => return Ink.Link,
            .Type => return Ink.Link,
            .Literal => return Ink.Warn,
            .Str => return Ink.Ok,
            .Comment => return Ink.Quiet,
        }
    }
}

/// Text ink roles; `Title` is bold `Text`, `Code` borrows its `Tok`'s colour with bold/italic.
pub enum Ink {
    Title,
    Text,
    Quiet,
    Faint,
    Accent,
    Link,
    Ok,
    Warn,
    Danger,
    Code: Tok,

    static fn code(tok: Tok): Ink { return Ink{ .Code = tok }; }

    fn row(): usize {
        switch (_) {
            .Text => return 0,
            .Title => return 0,
            .Quiet => return 1,
            .Faint => return 2,
            .Accent => return 3,
            .Link => return 4,
            .Ok => return 5,
            .Warn => return 6,
            .Danger => return 7,
            .Code tok => return tok.ink().row(),
        }
    }

    fn eql(other: Ink): bool {
        switch (_) {
            .Title => switch (other) { .Title => return true, else => return false },
            .Text => switch (other) { .Text => return true, else => return false },
            .Quiet => switch (other) { .Quiet => return true, else => return false },
            .Faint => switch (other) { .Faint => return true, else => return false },
            .Accent => switch (other) { .Accent => return true, else => return false },
            .Link => switch (other) { .Link => return true, else => return false },
            .Ok => switch (other) { .Ok => return true, else => return false },
            .Warn => switch (other) { .Warn => return true, else => return false },
            .Danger => switch (other) { .Danger => return true, else => return false },
            .Code a => switch (other) { .Code b => return a == b, else => return false },
        }
    }
}

/// 16-colour ANSI pen specification.
pub struct AnsiPen {
    n: u8 = 0,
    bold: bool = false,
}

pub enum Pen16 {
    Default,
    Dim,
    Ansi: AnsiPen,

    static fn ansi(n: u8, bold: bool): Pen16 { return Pen16{ .Ansi = AnsiPen{ n: n, bold: bold } }; }

    fn eql(other: Pen16): bool {
        switch (_) {
            .Default => switch (other) { .Default => return true, else => return false },
            .Dim => switch (other) { .Dim => return true, else => return false },
            .Ansi a => switch (other) { .Ansi b => return a.n == b.n && a.bold == b.bold, else => return false },
        }
    }
}

/// One surface token designed in OKLCH with sRGB 24-bit and xterm-256 fallbacks.
pub struct ToneRow {
    l: f32 = 0.0,
    c: f32 = 0.0,
    h: f32 = 0.0,
    rgb: u32 = 0,
    c256: u8 = 0,

    fn toColor(alpha: f32): Color { return Color.fromRgb(_.rgb, alpha); }
    fn toRgba(): Rgba { return rgb24ToRgba(_.rgb); }
    fn toPackedColor(): PackedColor { return PackedColor.hex(_.rgb); }
    fn toOklch(): Oklch { return Oklch{ l: _.l as f64, c: _.c as f64, h: _.h as f64 }; }
    fn eql(other: ToneRow): bool { return _.rgb == other.rgb && _.c256 == other.c256; }
}

/// One ink token with OKLCH coordinates, 24-bit sRGB, xterm-256, 16-colour pen, and bold/italic.
pub struct InkRow {
    l: f32 = 0.0,
    c: f32 = 0.0,
    h: f32 = 0.0,
    rgb: u32 = 0,
    c256: u8 = 0,
    c16: Pen16 = Pen16.Default,
    bold: bool = false,
    italic: bool = false,

    fn toColor(alpha: f32): Color { return Color.fromRgb(_.rgb, alpha); }
    fn toRgba(): Rgba { return rgb24ToRgba(_.rgb); }
    fn toPackedColor(): PackedColor { return PackedColor.hex(_.rgb); }
    fn contrastOver(surface: ToneRow): f32 { return contrastRatio(_.rgb, surface.rgb); }
    fn meetsAaOver(surface: ToneRow): bool { return meetsAa(_.rgb, surface.rgb); }
    fn meetsAaaOver(surface: ToneRow): bool { return meetsAaa(_.rgb, surface.rgb); }
}

/// Canonical surface tone slot ordering (`TONE_SLOTS[t.slot()] == t`).
pub const TONE_SLOTS: [5]Tone = [Tone.Sunken, Tone.Base, Tone.Raised, Tone.Overlay, Tone.Selected];

/// Dark theme neutral surface ladder (hue 255 deg, delta-L ~0.032, xterm greys 232..236).
pub const DARK_TONES: [5]ToneRow = [
    ToneRow{ l: 0.148, c: 0.010, h: 255.0, rgb: 0x080B0F, c256: 232 },
    ToneRow{ l: 0.180, c: 0.010, h: 255.0, rgb: 0x0F1216, c256: 233 },
    ToneRow{ l: 0.212, c: 0.011, h: 255.0, rgb: 0x15191E, c256: 234 },
    ToneRow{ l: 0.245, c: 0.012, h: 255.0, rgb: 0x1D2126, c256: 235 },
    ToneRow{ l: 0.278, c: 0.016, h: 255.0, rgb: 0x232930, c256: 236 },
];

/// Dark theme inks: Text, Quiet, Faint, Accent (Blood red), Link, Ok, Warn, Danger.
pub const DARK_INKS: [8]InkRow = [
    InkRow{ l: 0.910, c: 0.008, h: 255.0, rgb: 0xDEE2E7, c256: 254, c16: Pen16.Default },
    InkRow{ l: 0.700, c: 0.012, h: 255.0, rgb: 0x9A9FA6, c256: 247, c16: Pen16.Dim },
    InkRow{ l: 0.570, c: 0.012, h: 255.0, rgb: 0x73787F, c256: 244, c16: Pen16.Dim },
    InkRow{ l: 0.660, c: 0.170, h: 25.0, rgb: 0xE8605B, c256: 167, c16: Pen16{ .Ansi = AnsiPen{ n: 1, bold: false } } },
    InkRow{ l: 0.780, c: 0.085, h: 255.0, rgb: 0x93BAED, c256: 110, c16: Pen16{ .Ansi = AnsiPen{ n: 4, bold: false } } },
    InkRow{ l: 0.780, c: 0.120, h: 150.0, rgb: 0x7CCD8E, c256: 114, c16: Pen16{ .Ansi = AnsiPen{ n: 2, bold: true } } },
    InkRow{ l: 0.780, c: 0.120, h: 80.0, rgb: 0xE0AE57, c256: 179, c16: Pen16{ .Ansi = AnsiPen{ n: 3, bold: true } } },
    InkRow{ l: 0.780, c: 0.120, h: 25.0, rgb: 0xFB9890, c256: 210, c16: Pen16{ .Ansi = AnsiPen{ n: 1, bold: true } } },
];

/// Light theme surface ladder mirrored from dark (sunken is lightest `#FFFFFF`).
pub const LIGHT_TONES: [5]ToneRow = [
    ToneRow{ l: 1.000, c: 0.000, h: 255.0, rgb: 0xFFFFFF, c256: 231 },
    ToneRow{ l: 0.975, c: 0.006, h: 255.0, rgb: 0xF4F7FB, c256: 255 },
    ToneRow{ l: 0.950, c: 0.008, h: 255.0, rgb: 0xEBEFF4, c256: 254 },
    ToneRow{ l: 0.925, c: 0.010, h: 255.0, rgb: 0xE2E7ED, c256: 253 },
    ToneRow{ l: 0.890, c: 0.016, h: 255.0, rgb: 0xD4DBE5, c256: 252 },
];

/// Light theme inks (amber chroma 0.10 to stay in sRGB gamut at L=0.47).
pub const LIGHT_INKS: [8]InkRow = [
    InkRow{ l: 0.250, c: 0.012, h: 255.0, rgb: 0x1E2227, c256: 235, c16: Pen16.Default },
    InkRow{ l: 0.440, c: 0.012, h: 255.0, rgb: 0x4E5359, c256: 239, c16: Pen16.Dim },
    InkRow{ l: 0.570, c: 0.012, h: 255.0, rgb: 0x73787F, c256: 242, c16: Pen16.Dim },
    InkRow{ l: 0.540, c: 0.190, h: 25.0, rgb: 0xC52B30, c256: 160, c16: Pen16{ .Ansi = AnsiPen{ n: 1, bold: false } } },
    InkRow{ l: 0.480, c: 0.130, h: 255.0, rgb: 0x215DA5, c256: 24, c16: Pen16{ .Ansi = AnsiPen{ n: 4, bold: false } } },
    InkRow{ l: 0.470, c: 0.110, h: 150.0, rgb: 0x206B38, c256: 22, c16: Pen16{ .Ansi = AnsiPen{ n: 2, bold: true } } },
    InkRow{ l: 0.470, c: 0.100, h: 70.0, rgb: 0x7E4F04, c256: 58, c16: Pen16{ .Ansi = AnsiPen{ n: 3, bold: true } } },
    InkRow{ l: 0.470, c: 0.110, h: 25.0, rgb: 0x8E3E3A, c256: 124, c16: Pen16{ .Ansi = AnsiPen{ n: 1, bold: true } } },
];

/// Color token identifier used by `TextStyle.color`.
pub struct TokColor {
    ix: u16 = 5,

    static fn init(ix: u16): TokColor { return TokColor{ ix: ix }; }
    fn eql(other: TokColor): bool { return _.ix == other.ix; }
}

/// Canonical surface & ink color tokens (`0..4` surfaces, `5..12` inks).
pub const TOK_TONE_SUNKEN: TokColor = TokColor{ ix: 0 };
pub const TOK_TONE_BASE: TokColor = TokColor{ ix: 1 };
pub const TOK_TONE_RAISED: TokColor = TokColor{ ix: 2 };
pub const TOK_TONE_OVERLAY: TokColor = TokColor{ ix: 3 };
pub const TOK_TONE_SELECTED: TokColor = TokColor{ ix: 4 };

pub const TOK_INK_TEXT: TokColor = TokColor{ ix: 5 };
pub const TOK_INK_QUIET: TokColor = TokColor{ ix: 6 };
pub const TOK_INK_FAINT: TokColor = TokColor{ ix: 7 };
pub const TOK_INK_ACCENT: TokColor = TokColor{ ix: 8 };
pub const TOK_INK_LINK: TokColor = TokColor{ ix: 9 };
pub const TOK_INK_OK: TokColor = TokColor{ ix: 10 };
pub const TOK_INK_WARN: TokColor = TokColor{ ix: 11 };
pub const TOK_INK_DANGER: TokColor = TokColor{ ix: 12 };

/// Semantic font slot for styled rich-text runs.
pub enum FontSlot {
    Ui,
    Display,
    Mono,
    Numeric,
    Serif,
    App: u8,

    static fn app(slot: u8): FontSlot { return FontSlot{ .App = slot }; }

    fn eql(other: FontSlot): bool {
        switch (_) {
            .Ui => switch (other) { .Ui => return true, else => return false },
            .Display => switch (other) { .Display => return true, else => return false },
            .Mono => switch (other) { .Mono => return true, else => return false },
            .Numeric => switch (other) { .Numeric => return true, else => return false },
            .Serif => switch (other) { .Serif => return true, else => return false },
            .App a => switch (other) { .App b => return a == b, else => return false },
        }
    }
}

/// Contrast audit summary returned by `TokenTheme.auditContrast`.
pub struct ThemeContrastReport {
    min_primary_ratio: f32 = 0.0,
    min_quiet_ratio: f32 = 0.0,
    min_accent_ratio: f32 = 0.0,
    all_primary_aaa: bool = false,
    all_semantic_aa: bool = false,
}

fn treatedInk(th: TokenTheme, base: Ink, bold: bool, italic: bool): InkRow {
    const row = base.row();
    let r = if (th == TokenTheme.Dark) DARK_INKS[row] else LIGHT_INKS[row];
    r.bold = bold;
    r.italic = italic;
    return r;
}

/// Token design theme (`Dark` / `Light`) resolving OKLCH tones, inks, and `TokColor` slots.
pub enum TokenTheme: u8 {
    Dark = 0,
    Light = 1,

    fn tone(t: Tone): ToneRow {
        const row = t.slot();
        return if (_ == TokenTheme.Dark) DARK_TONES[row] else LIGHT_TONES[row];
    }

    fn ink(i: Ink): InkRow {
        switch (i) {
            .Title => return treatedInk(_, Ink.Text, true, false),
            .Code tok => return treatedInk(_, tok.ink(), tok == Tok.Keyword, tok == Tok.Comment),
            else => return treatedInk(_, i, false, false),
        }
    }

    /// Resolves a `TokColor` index (`0..4` surface tones, `5..12` semantic inks) to `0xRRGGBB`.
    fn resolveTokRgb(tc: TokColor): u32 {
        if (tc.ix < 5) {
            return if (_ == TokenTheme.Dark) DARK_TONES[tc.ix as usize].rgb else LIGHT_TONES[tc.ix as usize].rgb;
        }
        const ink_ix: usize = (tc.ix - 5) as usize;
        if (ink_ix < 8) {
            return if (_ == TokenTheme.Dark) DARK_INKS[ink_ix].rgb else LIGHT_INKS[ink_ix].rgb;
        }
        return if (_ == TokenTheme.Dark) DARK_INKS[0].rgb else LIGHT_INKS[0].rgb;
    }

    fn resolveTokColor(tc: TokColor, alpha: f32): Color {
        return Color.fromRgb(_.resolveTokRgb(tc), alpha);
    }

    fn resolveTokPacked(tc: TokColor): PackedColor {
        return PackedColor.hex(_.resolveTokRgb(tc));
    }

    /// Audits WCAG 2.1 contrast of primary, quiet, and semantic inks against `Base` and `Raised`.
    fn auditContrast(): ThemeContrastReport {
        const base = _.tone(Tone.Base);
        const raised = _.tone(Tone.Raised);
        const text_r = _.ink(Ink.Text);
        const quiet_r = _.ink(Ink.Quiet);
        const accent_r = _.ink(Ink.Accent);
        const link_r = _.ink(Ink.Link);
        const ok_r = _.ink(Ink.Ok);
        const warn_r = _.ink(Ink.Warn);
        const danger_r = _.ink(Ink.Danger);

        const p0 = text_r.contrastOver(base);
        const p1 = text_r.contrastOver(raised);
        const min_p = if (p0 < p1) p0 else p1;

        const q0 = quiet_r.contrastOver(base);
        const q1 = quiet_r.contrastOver(raised);
        const min_q = if (q0 < q1) q0 else q1;

        const a0 = accent_r.contrastOver(base);
        const a1 = accent_r.contrastOver(raised);
        const min_a = if (a0 < a1) a0 else a1;

        const sem_aa = text_r.meetsAaOver(base)
            && quiet_r.meetsAaOver(base)
            && accent_r.meetsAaOver(base)
            && link_r.meetsAaOver(base)
            && ok_r.meetsAaOver(base)
            && warn_r.meetsAaOver(base)
            && danger_r.meetsAaOver(base);
        return ThemeContrastReport{
            min_primary_ratio: min_p,
            min_quiet_ratio: min_q,
            min_accent_ratio: min_a,
            all_primary_aaa: text_r.meetsAaaOver(base) && text_r.meetsAaaOver(raised),
            all_semantic_aa: sem_aa,
        };
    }
}

// ============================================================================
// Resolved Semantic Design Token Sheet & OKLCH Ladder Generator
// ============================================================================

/// Complete resolved token sheet combining spacing/radius/border scales with OKLCH palette.
pub struct SemanticTokens {
    theme: TokenTheme = TokenTheme.Dark,
    sunken: Color = Color{},
    base: Color = Color{},
    raised: Color = Color{},
    overlay: Color = Color{},
    selected: Color = Color{},
    text: Color = Color{},
    quiet: Color = Color{},
    faint: Color = Color{},
    accent: Color = Color{},
    link: Color = Color{},
    ok: Color = Color{},
    warn: Color = Color{},
    danger: Color = Color{},
    border_subtle: Color = Color{},
    border_focus: Color = Color{},
    space_xs: f32 = SPACE_XS,
    space_sm: f32 = SPACE_SM,
    space_md: f32 = SPACE_MD,
    space_lg: f32 = SPACE_LG,
    space_xl: f32 = SPACE_XL,
    space_2xl: f32 = SPACE_2XL,
    radius_sm: f32 = RADIUS_SM,
    radius_md: f32 = RADIUS_MD,
    radius_lg: f32 = RADIUS_LG,
    radius_xl: f32 = RADIUS_XL,
    border_hairline: f32 = BORDER_HAIRLINE,
    border_focus_w: f32 = BORDER_FOCUS,

    static fn forTheme(th: TokenTheme): SemanticTokens {
        const base_row = th.tone(Tone.Base);
        const raised_row = th.tone(Tone.Raised);
        const accent_row = th.ink(Ink.Accent);
        const border_rgb = mixRgbOklab(base_row.rgb, th.ink(Ink.Faint).rgb, 0.28);
        return SemanticTokens{
            theme: th,
            sunken: th.tone(Tone.Sunken).toColor(1.0),
            base: base_row.toColor(1.0),
            raised: raised_row.toColor(1.0),
            overlay: th.tone(Tone.Overlay).toColor(1.0),
            selected: th.tone(Tone.Selected).toColor(1.0),
            text: th.ink(Ink.Text).toColor(1.0),
            quiet: th.ink(Ink.Quiet).toColor(1.0),
            faint: th.ink(Ink.Faint).toColor(1.0),
            accent: accent_row.toColor(1.0),
            link: th.ink(Ink.Link).toColor(1.0),
            ok: th.ink(Ink.Ok).toColor(1.0),
            warn: th.ink(Ink.Warn).toColor(1.0),
            danger: th.ink(Ink.Danger).toColor(1.0),
            border_subtle: Color.fromRgb(border_rgb, 1.0),
            border_focus: accent_row.toColor(0.85),
        };
    }

    static fn dark(): SemanticTokens { return SemanticTokens.forTheme(TokenTheme.Dark); }
    static fn light(): SemanticTokens { return SemanticTokens.forTheme(TokenTheme.Light); }

    /// Derives a hover surface tint in OKLab space for `t`.
    fn hoverSurface(t: Tone): Color {
        const cur_rgb = _.theme.tone(t).rgb;
        const target_rgba = if (_.theme == TokenTheme.Dark) lighten(rgb24ToRgba(cur_rgb), 0.04) else darken(rgb24ToRgba(cur_rgb), 0.04);
        return Color.fromRgb(rgbaToRgb24(target_rgba), 1.0);
    }

    /// Generates a 5-step OKLCH surface ramp around `hue_deg` for custom brand themes.
    static fn generateOklchSurfaceRamp(hue_deg: f64, dark_mode: bool): [5]u32 {
        const dark_l: [5]f64 = [0.148, 0.180, 0.212, 0.245, 0.278];
        const light_l: [5]f64 = [1.000, 0.975, 0.950, 0.925, 0.890];
        const chromas: [5]f64 = [0.008, 0.010, 0.011, 0.013, 0.016];
        let out: [5]u32 = [0; 5];
        let i: usize = 0;
        while (i < 5) : (i += 1) {
            const l = if (dark_mode) dark_l[i] else light_l[i];
            const c = if (!dark_mode && i == 0) 0.0 else chromas[i];
            out[i] = oklchToRgb24(l, c, hue_deg);
        }
        return out;
    }

    /// Computes a harmonic triadic accent palette via `cap:color.Palette.triadic`.
    static fn triadicAccents(seed_rgb: u32): [3]u32 {
        const tri = Palette.triadic(rgb24ToRgba(seed_rgb));
        return [rgbaToRgb24(tri[0]), rgbaToRgb24(tri[1]), rgbaToRgb24(tri[2])];
    }
}
