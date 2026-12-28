// Origin: Ported from _ref/blood/pkg/ui/terminal/theme.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Terminal color palette, 16-ANSI + xterm 256-color cube + truecolor resolution,
// Dark/Light/Custom theme presets, cursor & selection styling, dynamic OSC 4/10/11/12/17/19
// palette overrides, and WCAG 2.1 luminance & minimum-contrast nudging.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import { srgbToLinear } from "cap:color";
import { Color, clamp01, isFiniteF32 } from "../gpu/abi.cp";
import {
    COLOR_TAG_ANSI, COLOR_TAG_DEFAULT, COLOR_TAG_PALETTE, COLOR_TAG_RGB, PackedColor,
} from "../tokens/index.cp";

// ============================================================================
// RGB Color Primitive & Xterm 256-Color Default Cube
// ============================================================================

/// 24-bit sRGB color used across terminal palettes, VT cells, and OSC color queries.
pub struct Rgb {
    r: u8 = 0,
    g: u8 = 0,
    b: u8 = 0,

    static fn init(r: u8, g: u8, b: u8): Rgb {
        return Rgb{ r: r, g: g, b: b };
    }

    static fn fromHex(rgb24: u32): Rgb {
        return Rgb{
            r: ((rgb24 >> 16) & 0xFF) as u8,
            g: ((rgb24 >> 8) & 0xFF) as u8,
            b: (rgb24 & 0xFF) as u8,
        };
    }

    static fn black(): Rgb { return Rgb{ r: 0, g: 0, b: 0 }; }
    static fn white(): Rgb { return Rgb{ r: 255, g: 255, b: 255 }; }

    fn toHex(): u32 {
        return ((_.r as u32) << 16) | ((_.g as u32) << 8) | (_.b as u32);
    }

    fn toPacked(): PackedColor {
        return PackedColor.rgb(_.r, _.g, _.b);
    }

    fn toUiColor(alpha: f32): Color {
        return Color.srgb(_.r, _.g, _.b, alpha);
    }

    fn eql(other: Rgb): bool {
        return _.r == other.r && _.g == other.g && _.b == other.b;
    }

    fn mix(target: Rgb, t: u8): Rgb {
        return Rgb{
            r: mixChannelU8(_.r, target.r, t),
            g: mixChannelU8(_.g, target.g, t),
            b: mixChannelU8(_.b, target.b, t),
        };
    }
}

/// Standard xterm 6x6x6 color cube channel levels (`indices 16..=231`).
const CUBE_LEVELS: [6]u8 = [0, 95, 135, 175, 215, 255];

/// Default xterm 16 ANSI colors used when resolving without a custom theme override.
const DEFAULT_XTERM_ANSI16: [16]Rgb = [
    Rgb{ r: 0, g: 0, b: 0 },
    Rgb{ r: 205, g: 0, b: 0 },
    Rgb{ r: 0, g: 205, b: 0 },
    Rgb{ r: 205, g: 205, b: 0 },
    Rgb{ r: 0, g: 0, b: 238 },
    Rgb{ r: 205, g: 0, b: 205 },
    Rgb{ r: 0, g: 205, b: 205 },
    Rgb{ r: 229, g: 229, b: 229 },
    Rgb{ r: 127, g: 127, b: 127 },
    Rgb{ r: 255, g: 0, b: 0 },
    Rgb{ r: 0, g: 255, b: 0 },
    Rgb{ r: 255, g: 255, b: 0 },
    Rgb{ r: 92, g: 92, b: 255 },
    Rgb{ r: 255, g: 0, b: 255 },
    Rgb{ r: 0, g: 255, b: 255 },
    Rgb{ r: 255, g: 255, b: 255 },
];

/// Resolves any xterm 256-color index (`0..=255`):
/// - `0..=15`: standard + bright ANSI colors
/// - `16..=231`: 6x6x6 RGB color cube
/// - `232..=255`: 24-step grayscale ramp (`8, 18, ..., 238`)
pub fn defaultPaletteRgb(idx: u8): Rgb {
    if (idx < 16) {
        return DEFAULT_XTERM_ANSI16[idx as usize];
    }
    if (idx < 232) {
        const n: usize = (idx - 16) as usize;
        const r_i: usize = n / 36;
        const g_i: usize = (n % 36) / 6;
        const b_i: usize = n % 6;
        return Rgb{
            r: CUBE_LEVELS[r_i],
            g: CUBE_LEVELS[g_i],
            b: CUBE_LEVELS[b_i],
        };
    }
    const gray: u8 = ((idx - 232) as u16 * 10 + 8) as u8;
    return Rgb{ r: gray, g: gray, b: gray };
}

// ============================================================================
// Theme Kind, Presets, Cursor & Selection Styling
// ============================================================================

/// Which terminal appearance variant is active.
pub enum ThemeKind: u8 {
    Dark = 0,
    Light = 1,

    fn isDark(): bool { return _ == ThemeKind.Dark; }
    fn isLight(): bool { return _ == ThemeKind.Light; }
    fn toggled(): ThemeKind {
        return if (_ == ThemeKind.Dark) ThemeKind.Light else ThemeKind.Dark;
    }
}

/// Visual cursor geometry controlled by DECSCUSR (`CSI Ps SP q`).
pub enum CursorShape: u8 {
    Block = 0,
    Underline = 1,
    Bar = 2,

    static fn fromDecscusr(ps: u32): CursorShape {
        if (ps == 3 || ps == 4) return CursorShape.Underline;
        if (ps == 5 || ps == 6) return CursorShape.Bar;
        return CursorShape.Block;
    }

    static fn blinkFromDecscusr(ps: u32): bool {
        if (ps == 0 || ps == 1 || ps == 3 || ps == 5) return true;
        return false;
    }
}

/// Cursor presentation styling for a terminal pane.
pub struct CursorStyle {
    shape: CursorShape = CursorShape.Block,
    blink: bool = true,
    color: Rgb = Rgb{ r: 240, g: 82, b: 95 },
    text_color: Rgb = Rgb{ r: 15, g: 17, b: 22 },
    unfocused_hollow: bool = true,
    bar_width_pt: f32 = 2.0,
    underline_height_pt: f32 = 2.0,

    static fn block(color: Rgb, text_color: Rgb): CursorStyle {
        return CursorStyle{
            shape: CursorShape.Block,
            blink: true,
            color: color,
            text_color: text_color,
        };
    }

    static fn bar(color: Rgb): CursorStyle {
        return CursorStyle{
            shape: CursorShape.Bar,
            blink: true,
            color: color,
            text_color: Rgb.black(),
        };
    }

    static fn underline(color: Rgb): CursorStyle {
        return CursorStyle{
            shape: CursorShape.Underline,
            blink: true,
            color: color,
            text_color: Rgb.black(),
        };
    }

    fn eql(other: CursorStyle): bool {
        return _.shape == other.shape && _.blink == other.blink
            && _.color.eql(other.color) && _.text_color.eql(other.text_color)
            && _.unfocused_hollow == other.unfocused_hollow
            && _.bar_width_pt == other.bar_width_pt
            && _.underline_height_pt == other.underline_height_pt;
    }
}

/// Selection highlight styling (supports optional OSC 17/19 foreground/background overrides).
pub struct SelectionStyle {
    bg: Rgb = Rgb{ r: 74, g: 78, b: 90 },
    fg: Rgb? = null,
    alpha: f32 = 0.55,
    match_bg: Rgb = Rgb{ r: 122, g: 92, b: 28 },
    active_match_bg: Rgb = Rgb{ r: 245, g: 196, b: 81 },

    fn resolvedBg(override_bg: Rgb?): Rgb {
        if (c := override_bg) return c;
        return _.bg;
    }

    fn resolvedFg(override_fg: Rgb?): Rgb? {
        if (c := override_fg) return c;
        return _.fg;
    }

    fn eql(other: SelectionStyle): bool {
        return _.bg.eql(other.bg) && optRgbEql(_.fg, other.fg) && _.alpha == other.alpha
            && _.match_bg.eql(other.match_bg) && _.active_match_bg.eql(other.active_match_bg);
    }
}

/// Named built-in terminal theme preset identifiers.
pub enum ThemePreset: u8 {
    BloodDark = 0,
    BloodLight = 1,
    SolarizedDark = 2,
    SolarizedLight = 3,
    Nord = 4,
    CatppuccinMocha = 5,
    TokyoNight = 6,
}

/// Complete terminal palette for one appearance. Every color a terminal cell can paint comes
/// from here or from the xterm 256-color cube owned by `defaultPaletteRgb`.
pub struct TermTheme {
    fg: Rgb = Rgb{ r: 224, g: 228, b: 235 },
    bg: Rgb = Rgb{ r: 15, g: 17, b: 22 },
    cursor: Rgb = Rgb{ r: 240, g: 82, b: 95 },
    cursor_text: Rgb = Rgb{ r: 15, g: 17, b: 22 },
    selection_bg: Rgb = Rgb{ r: 74, g: 78, b: 90 },
    selection_fg: Rgb? = null,
    selection_alpha: f32 = 0.55,
    match_bg: Rgb = Rgb{ r: 122, g: 92, b: 28 },
    active_match_bg: Rgb = Rgb{ r: 245, g: 196, b: 81 },
    link_color: Rgb = Rgb{ r: 132, g: 176, b: 240 },
    ansi: [16]Rgb = [
        Rgb{ r: 44, g: 45, b: 52 },
        Rgb{ r: 244, g: 110, b: 115 },
        Rgb{ r: 125, g: 207, b: 161 },
        Rgb{ r: 237, g: 196, b: 120 },
        Rgb{ r: 132, g: 176, b: 240 },
        Rgb{ r: 211, g: 148, b: 214 },
        Rgb{ r: 133, g: 207, b: 218 },
        Rgb{ r: 198, g: 199, b: 203 },
        Rgb{ r: 128, g: 131, b: 140 },
        Rgb{ r: 252, g: 145, b: 146 },
        Rgb{ r: 151, g: 229, b: 184 },
        Rgb{ r: 250, g: 218, b: 153 },
        Rgb{ r: 162, g: 198, b: 251 },
        Rgb{ r: 228, g: 175, b: 230 },
        Rgb{ r: 165, g: 228, b: 238 },
        Rgb{ r: 241, g: 242, b: 244 },
    ],

    /// Refined modern dark terminal palette ported faithfully from Blood `Theme.dark()`.
    static fn dark(): TermTheme {
        return TermTheme{};
    }

    /// Light terminal palette ported faithfully from Blood `Theme.light()`.
    static fn light(): TermTheme {
        return TermTheme{
            fg: Rgb{ r: 31, g: 35, b: 40 },
            bg: Rgb{ r: 250, g: 251, b: 253 },
            cursor: Rgb{ r: 196, g: 30, b: 58 },
            cursor_text: Rgb{ r: 255, g: 255, b: 255 },
            selection_bg: Rgb{ r: 191, g: 195, b: 206 },
            selection_fg: null,
            selection_alpha: 0.55,
            match_bg: Rgb{ r: 253, g: 230, b: 138 },
            active_match_bg: Rgb{ r: 245, g: 185, b: 66 },
            link_color: Rgb{ r: 45, g: 96, b: 180 },
            ansi: [
                Rgb{ r: 37, g: 38, b: 42 },
                Rgb{ r: 179, g: 32, b: 53 },
                Rgb{ r: 34, g: 117, b: 73 },
                Rgb{ r: 140, g: 94, b: 26 },
                Rgb{ r: 45, g: 96, b: 180 },
                Rgb{ r: 144, g: 59, b: 143 },
                Rgb{ r: 31, g: 113, b: 131 },
                Rgb{ r: 132, g: 134, b: 140 },
                Rgb{ r: 86, g: 88, b: 94 },
                Rgb{ r: 204, g: 43, b: 64 },
                Rgb{ r: 35, g: 128, b: 80 },
                Rgb{ r: 154, g: 100, b: 24 },
                Rgb{ r: 52, g: 110, b: 205 },
                Rgb{ r: 164, g: 69, b: 163 },
                Rgb{ r: 27, g: 123, b: 143 },
                Rgb{ r: 157, g: 158, b: 163 },
            ],
        };
    }

    static fn forKind(kind: ThemeKind): TermTheme {
        return if (kind == ThemeKind.Dark) TermTheme.dark() else TermTheme.light();
    }

    static fn solarizedDark(): TermTheme {
        return TermTheme{
            fg: Rgb.fromHex(0x839496),
            bg: Rgb.fromHex(0x002B36),
            cursor: Rgb.fromHex(0x93A1A1),
            cursor_text: Rgb.fromHex(0x002B36),
            selection_bg: Rgb.fromHex(0x073642),
            selection_fg: null,
            selection_alpha: 0.70,
            match_bg: Rgb.fromHex(0x586E75),
            active_match_bg: Rgb.fromHex(0xB58900),
            link_color: Rgb.fromHex(0x268BD2),
            ansi: [
                Rgb.fromHex(0x073642), Rgb.fromHex(0xDC322F), Rgb.fromHex(0x859900), Rgb.fromHex(0xB58900),
                Rgb.fromHex(0x268BD2), Rgb.fromHex(0xD33682), Rgb.fromHex(0x2AA198), Rgb.fromHex(0xEEE8D5),
                Rgb.fromHex(0x002B36), Rgb.fromHex(0xCB4B16), Rgb.fromHex(0x586E75), Rgb.fromHex(0x657B83),
                Rgb.fromHex(0x839496), Rgb.fromHex(0x6C71C4), Rgb.fromHex(0x93A1A1), Rgb.fromHex(0xFDF6E3),
            ],
        };
    }

    static fn solarizedLight(): TermTheme {
        return TermTheme{
            fg: Rgb.fromHex(0x657B83),
            bg: Rgb.fromHex(0xFDF6E3),
            cursor: Rgb.fromHex(0x586E75),
            cursor_text: Rgb.fromHex(0xFDF6E3),
            selection_bg: Rgb.fromHex(0xEEE8D5),
            selection_fg: null,
            selection_alpha: 0.70,
            match_bg: Rgb.fromHex(0xEEE8D5),
            active_match_bg: Rgb.fromHex(0xB58900),
            link_color: Rgb.fromHex(0x268BD2),
            ansi: [
                Rgb.fromHex(0x073642), Rgb.fromHex(0xDC322F), Rgb.fromHex(0x859900), Rgb.fromHex(0xB58900),
                Rgb.fromHex(0x268BD2), Rgb.fromHex(0xD33682), Rgb.fromHex(0x2AA198), Rgb.fromHex(0xEEE8D5),
                Rgb.fromHex(0x002B36), Rgb.fromHex(0xCB4B16), Rgb.fromHex(0x586E75), Rgb.fromHex(0x657B83),
                Rgb.fromHex(0x839496), Rgb.fromHex(0x6C71C4), Rgb.fromHex(0x93A1A1), Rgb.fromHex(0xFDF6E3),
            ],
        };
    }

    static fn nord(): TermTheme {
        return TermTheme{
            fg: Rgb.fromHex(0xD8DEE9),
            bg: Rgb.fromHex(0x2E3440),
            cursor: Rgb.fromHex(0x88C0D0),
            cursor_text: Rgb.fromHex(0x2E3440),
            selection_bg: Rgb.fromHex(0x4C566A),
            selection_fg: null,
            selection_alpha: 0.60,
            match_bg: Rgb.fromHex(0x5E81AC),
            active_match_bg: Rgb.fromHex(0xEBCB8B),
            link_color: Rgb.fromHex(0x88C0D0),
            ansi: [
                Rgb.fromHex(0x3B4252), Rgb.fromHex(0xBF616A), Rgb.fromHex(0xA3BE8C), Rgb.fromHex(0xEBCB8B),
                Rgb.fromHex(0x81A1C1), Rgb.fromHex(0xB48EAD), Rgb.fromHex(0x88C0D0), Rgb.fromHex(0xE5E9F0),
                Rgb.fromHex(0x4C566A), Rgb.fromHex(0xBF616A), Rgb.fromHex(0xA3BE8C), Rgb.fromHex(0xEBCB8B),
                Rgb.fromHex(0x81A1C1), Rgb.fromHex(0xB48EAD), Rgb.fromHex(0x8FBCBB), Rgb.fromHex(0xECEFF4),
            ],
        };
    }

    static fn catppuccinMocha(): TermTheme {
        return TermTheme{
            fg: Rgb.fromHex(0xCDD6F4),
            bg: Rgb.fromHex(0x1E1E2E),
            cursor: Rgb.fromHex(0xF5E0DC),
            cursor_text: Rgb.fromHex(0x1E1E2E),
            selection_bg: Rgb.fromHex(0x585B70),
            selection_fg: null,
            selection_alpha: 0.55,
            match_bg: Rgb.fromHex(0x45475A),
            active_match_bg: Rgb.fromHex(0xF9E2AF),
            link_color: Rgb.fromHex(0x89B4FA),
            ansi: [
                Rgb.fromHex(0x45475A), Rgb.fromHex(0xF38BA8), Rgb.fromHex(0xA6E3A1), Rgb.fromHex(0xF9E2AF),
                Rgb.fromHex(0x89B4FA), Rgb.fromHex(0xF5C2E7), Rgb.fromHex(0x94E2D5), Rgb.fromHex(0xBAC2DE),
                Rgb.fromHex(0x585B70), Rgb.fromHex(0xF38BA8), Rgb.fromHex(0xA6E3A1), Rgb.fromHex(0xF9E2AF),
                Rgb.fromHex(0x89B4FA), Rgb.fromHex(0xF5C2E7), Rgb.fromHex(0x94E2D5), Rgb.fromHex(0xA6ADC8),
            ],
        };
    }

    static fn tokyoNight(): TermTheme {
        return TermTheme{
            fg: Rgb.fromHex(0xC0CAF5),
            bg: Rgb.fromHex(0x1A1B26),
            cursor: Rgb.fromHex(0xC0CAF5),
            cursor_text: Rgb.fromHex(0x1A1B26),
            selection_bg: Rgb.fromHex(0x33467C),
            selection_fg: null,
            selection_alpha: 0.60,
            match_bg: Rgb.fromHex(0x3D59A1),
            active_match_bg: Rgb.fromHex(0xFF9E64),
            link_color: Rgb.fromHex(0x7AA2F7),
            ansi: [
                Rgb.fromHex(0x15161E), Rgb.fromHex(0xF7768E), Rgb.fromHex(0x9ECE6A), Rgb.fromHex(0xE0AF68),
                Rgb.fromHex(0x7AA2F7), Rgb.fromHex(0xBB9AF7), Rgb.fromHex(0x7DCFFF), Rgb.fromHex(0xA9B1D6),
                Rgb.fromHex(0x414868), Rgb.fromHex(0xF7768E), Rgb.fromHex(0x9ECE6A), Rgb.fromHex(0xE0AF68),
                Rgb.fromHex(0x7AA2F7), Rgb.fromHex(0xBB9AF7), Rgb.fromHex(0x7DCFFF), Rgb.fromHex(0xC0CAF5),
            ],
        };
    }

    static fn fromPreset(preset: ThemePreset): TermTheme {
        switch (preset) {
            .BloodDark => return TermTheme.dark(),
            .BloodLight => return TermTheme.light(),
            .SolarizedDark => return TermTheme.solarizedDark(),
            .SolarizedLight => return TermTheme.solarizedLight(),
            .Nord => return TermTheme.nord(),
            .CatppuccinMocha => return TermTheme.catppuccinMocha(),
            .TokyoNight => return TermTheme.tokyoNight(),
        }
    }

    fn withFgBg(fg: Rgb, bg: Rgb): TermTheme {
        let t = _;
        t.fg = fg;
        t.bg = bg;
        return t;
    }

    fn withCursor(cursor: Rgb, cursor_text: Rgb): TermTheme {
        let t = _;
        t.cursor = cursor;
        t.cursor_text = cursor_text;
        return t;
    }

    fn withSelection(bg: Rgb, fg: Rgb?, alpha: f32): TermTheme {
        let t = _;
        t.selection_bg = bg;
        t.selection_fg = fg;
        t.selection_alpha = clamp01(alpha);
        return t;
    }

    fn withAnsi(idx: u8, c: Rgb): TermTheme {
        let t = _;
        if (idx < 16) {
            t.ansi[idx as usize] = c;
        }
        return t;
    }

    fn cursorStyle(): CursorStyle {
        return CursorStyle.block(_.cursor, _.cursor_text);
    }

    fn selectionStyle(): SelectionStyle {
        return SelectionStyle{
            bg: _.selection_bg,
            fg: _.selection_fg,
            alpha: _.selection_alpha,
            match_bg: _.match_bg,
            active_match_bg: _.active_match_bg,
        };
    }

    fn resolveAnsi(idx: u8): Rgb {
        if (idx < 16) return _.ansi[idx as usize];
        return defaultPaletteRgb(idx);
    }

    fn eql(other: TermTheme): bool {
        if (!_.fg.eql(other.fg) || !_.bg.eql(other.bg) || !_.cursor.eql(other.cursor)
            || !_.cursor_text.eql(other.cursor_text) || !_.selection_bg.eql(other.selection_bg)
            || _.selection_alpha != other.selection_alpha || !_.match_bg.eql(other.match_bg)
            || !_.active_match_bg.eql(other.active_match_bg) || !_.link_color.eql(other.link_color)) {
            return false;
        }
        if (!optRgbEql(_.selection_fg, other.selection_fg)) return false;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (!_.ansi[i].eql(other.ansi[i])) return false;
        }
        return true;
    }
}

// ============================================================================
// Dynamic Runtime Terminal Palette (OSC 4 / 10 / 11 / 12 / 17 / 19 / 104..119)
// ============================================================================

/// Runtime palette combining a base `TermTheme` with dynamic OSC 4/10/11/12/17/19 overrides.
/// Uses a fixed 256-entry override mask + table for O(1) zero-allocation color resolution.
pub struct TermPalette {
    base_ansi: [16]Rgb = TermTheme.dark().ansi,
    base_fg: Rgb = TermTheme.dark().fg,
    base_bg: Rgb = TermTheme.dark().bg,
    base_cursor: Rgb = TermTheme.dark().cursor,
    override_rgb: [256]Rgb = [Rgb{}; 256],
    override_set: [256]bool = [false; 256],
    fg_override: Rgb? = null,
    bg_override: Rgb? = null,
    cursor_override: Rgb? = null,
    sel_bg_override: Rgb? = null,
    sel_fg_override: Rgb? = null,

    static fn fromTheme(theme: TermTheme): TermPalette {
        return TermPalette{
            base_ansi: theme.ansi,
            base_fg: theme.fg,
            base_bg: theme.bg,
            base_cursor: theme.cursor,
        };
    }

    static fn dark(): TermPalette {
        return TermPalette.fromTheme(TermTheme.dark());
    }

    static fn light(): TermPalette {
        return TermPalette.fromTheme(TermTheme.light());
    }

    fn applyThemeBase(*_, theme: TermTheme) {
        _.base_ansi = theme.ansi;
        _.base_fg = theme.fg;
        _.base_bg = theme.bg;
        _.base_cursor = theme.cursor;
    }

    fn fg(): Rgb {
        if (c := _.fg_override) return c;
        return _.base_fg;
    }

    fn bg(): Rgb {
        if (c := _.bg_override) return c;
        return _.base_bg;
    }

    fn cursor(): Rgb {
        if (c := _.cursor_override) return c;
        return _.base_cursor;
    }

    fn setColor(*_, idx: u8, c: Rgb) {
        _.override_rgb[idx as usize] = c;
        _.override_set[idx as usize] = true;
    }

    fn resetColor(*_, idx: u8) {
        _.override_set[idx as usize] = false;
    }

    fn resetAllColors(*_) {
        let i: usize = 0;
        while (i < 256) : (i += 1) {
            _.override_set[i] = false;
        }
    }

    fn resolveIndex(idx: u8): Rgb {
        if (_.override_set[idx as usize]) {
            return _.override_rgb[idx as usize];
        }
        if (idx < 16) {
            return _.base_ansi[idx as usize];
        }
        return defaultPaletteRgb(idx);
    }

    /// Resolves a `PackedColor` (default, 16-ANSI, 256-palette, or 24-bit RGB) to `Rgb`.
    fn resolvePacked(packed: PackedColor, fallback: Rgb): Rgb {
        const tag = packed.tag();
        if (tag == COLOR_TAG_DEFAULT) return fallback;
        if (tag == COLOR_TAG_ANSI) {
            const idx: u8 = (packed.raw & 0x0F) as u8;
            return _.resolveIndex(idx);
        }
        if (tag == COLOR_TAG_PALETTE) {
            const idx: u8 = (packed.raw & 0xFF) as u8;
            return _.resolveIndex(idx);
        }
        if (tag == COLOR_TAG_RGB) {
            return Rgb{
                r: ((packed.raw >> 16) & 0xFF) as u8,
                g: ((packed.raw >> 8) & 0xFF) as u8,
                b: (packed.raw & 0xFF) as u8,
            };
        }
        return fallback;
    }

    fn resolveFg(packed: PackedColor): Rgb {
        return _.resolvePacked(packed, _.fg());
    }

    fn resolveBg(packed: PackedColor): Rgb {
        return _.resolvePacked(packed, _.bg());
    }

    fn eql(other: TermPalette): bool {
        if (!_.base_fg.eql(other.base_fg) || !_.base_bg.eql(other.base_bg) || !_.base_cursor.eql(other.base_cursor)) {
            return false;
        }
        if (!optRgbEql(_.fg_override, other.fg_override)
            || !optRgbEql(_.bg_override, other.bg_override)
            || !optRgbEql(_.cursor_override, other.cursor_override)
            || !optRgbEql(_.sel_bg_override, other.sel_bg_override)
            || !optRgbEql(_.sel_fg_override, other.sel_fg_override)) {
            return false;
        }
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (!_.base_ansi[i].eql(other.base_ansi[i])) return false;
        }
        let j: usize = 0;
        while (j < 256) : (j += 1) {
            if (_.override_set[j] != other.override_set[j]) return false;
            if (_.override_set[j] && !_.override_rgb[j].eql(other.override_rgb[j])) return false;
        }
        return true;
    }
}

pub fn optRgbEql(a: Rgb?, b: Rgb?): bool {
    if (va := a) {
        if (vb := b) return va.eql(vb);
        return false;
    }
    return b == null;
}

// ============================================================================
// Color Math: sRGB->UI, Dimming, WCAG 2.1 Luminance & Minimum Contrast
// ============================================================================

/// Convert an sRGB color and alpha to a GPU `ui.Color`.
pub fn srgbToUi(c: Rgb, alpha: f32): Color {
    return Color.srgb(c.r, c.g, c.b, alpha);
}

/// Resolves a `PackedColor` against `palette` with an explicit fallback.
pub fn resolvePackedColor(palette: TermPalette, packed: PackedColor, fallback: Rgb): Rgb {
    return palette.resolvePacked(packed, fallback);
}

fn dimChannelU8(c: u8): u8 {
    const scaled: u32 = (c as u32) * 65 + 50;
    return (scaled / 100) as u8;
}

/// Scale a color toward black for SGR dim/faint text (~65% brightness).
pub fn srgbDim(c: Rgb): Rgb {
    return Rgb{
        r: dimChannelU8(c.r),
        g: dimChannelU8(c.g),
        b: dimChannelU8(c.b),
    };
}

fn dimBlendChannelU8(fg: u8, bg: u8): u8 {
    const num: u32 = (fg as u32) * 62 + (bg as u32) * 38 + 50;
    return (num / 100) as u8;
}

/// Blend `fg` toward `bg` for SGR dim/faint text (62% foreground, 38% background)
/// so dim text stays softer on both dark and light grounds.
pub fn srgbDimToward(fg: Rgb, bg: Rgb): Rgb {
    return Rgb{
        r: dimBlendChannelU8(fg.r, bg.r),
        g: dimBlendChannelU8(fg.g, bg.g),
        b: dimBlendChannelU8(fg.b, bg.b),
    };
}

fn mixChannelU8(start_c: u8, end_c: u8, t: u8): u8 {
    const k: u32 = t as u32;
    const inv: u32 = 255 - k;
    const num: u32 = (start_c as u32) * inv + (end_c as u32) * k + 127;
    return (num / 255) as u8;
}

/// WCAG 2.1 relative luminance reusing `cap:color.srgbToLinear`.
pub fn srgbLuminance(c: Rgb): f32 {
    const lr = srgbToLinear(c.r);
    const lg = srgbToLinear(c.g);
    const lb = srgbToLinear(c.b);
    return (0.2126 * lr + 0.7152 * lg + 0.0722 * lb) as f32;
}

fn contrastFromLum(la: f32, lb: f32): f32 {
    const hi: f32 = if (la >= lb) la else lb;
    const lo: f32 = if (la >= lb) lb else la;
    return (hi + 0.05) / (lo + 0.05);
}

/// WCAG 2.1 contrast ratio between two opaque colors (always >= 1.0).
pub fn srgbContrastRatio(a: Rgb, b: Rgb): f32 {
    return contrastFromLum(srgbLuminance(a), srgbLuminance(b));
}

/// Nudge foreground `fg` toward white or black (whichever reaches farther against `bg`)
/// until it meets `min_ratio`. Ratios <= 1.0 or non-finite leave `fg` untouched.
pub fn ensureMinContrast(fg: Rgb, bg: Rgb, min_ratio: f32): Rgb {
    if (!isFiniteF32(min_ratio) || !(min_ratio > 1.0)) {
        return fg;
    }
    const bg_lum = srgbLuminance(bg);
    if (contrastFromLum(srgbLuminance(fg), bg_lum) >= min_ratio) {
        return fg;
    }
    const white = Rgb.white();
    const black = Rgb.black();
    const toward_white = contrastFromLum(srgbLuminance(white), bg_lum);
    const toward_black = contrastFromLum(srgbLuminance(black), bg_lum);
    const target = if (toward_white >= toward_black) white else black;
    let step: u32 = 1;
    while (step <= 255) : (step += 1) {
        const k: u8 = step as u8;
        const cand = Rgb{
            r: mixChannelU8(fg.r, target.r, k),
            g: mixChannelU8(fg.g, target.g, k),
            b: mixChannelU8(fg.b, target.b, k),
        };
        if (contrastFromLum(srgbLuminance(cand), bg_lum) >= min_ratio) {
            return cand;
        }
    }
    return target;
}

// ============================================================================
// XParseColor / OSC Color Specification Parser (#RGB, #RRGGBB, rgb:RR/GG/BB)
// ============================================================================

fn parseHexNibble(b: u8): u8? {
    if (b >= 48 && b <= 57) return b - 48;
    if (b >= 65 && b <= 70) return (b - 65) + 10;
    if (b >= 97 && b <= 102) return (b - 97) + 10;
    return null;
}

fn parseHexComponentToU8(s: []const u8): u8? {
    if (s.len == 0 || s.len > 4) return null;
    let val: u32 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const nib = parseHexNibble(s[i]) ?? return null;
        val = (val << 4) | (nib as u32);
    }
    if (s.len == 1) return ((val << 4) | val) as u8;
    if (s.len == 2) return val as u8;
    if (s.len == 3) return ((val >> 4) & 0xFF) as u8;
    return ((val >> 8) & 0xFF) as u8;
}

/// Parses an X11/xterm OSC color specification (`#RGB`, `#RRGGBB`, `#RRRRGGGGBBBB`,
/// or `rgb:R/G/B` with 1..4 hex digits per channel).
pub fn parseOscColorSpec(spec: []const u8): Rgb? {
    if (spec.len == 0) return null;
    if (spec[0] == 35) {
        const hex = spec[1..];
        if (hex.len == 3) {
            const r = parseHexComponentToU8(hex[0..1]) ?? return null;
            const g = parseHexComponentToU8(hex[1..2]) ?? return null;
            const b = parseHexComponentToU8(hex[2..3]) ?? return null;
            return Rgb.init(r, g, b);
        }
        if (hex.len == 6) {
            const r = parseHexComponentToU8(hex[0..2]) ?? return null;
            const g = parseHexComponentToU8(hex[2..4]) ?? return null;
            const b = parseHexComponentToU8(hex[4..6]) ?? return null;
            return Rgb.init(r, g, b);
        }
        if (hex.len == 9) {
            const r = parseHexComponentToU8(hex[0..3]) ?? return null;
            const g = parseHexComponentToU8(hex[3..6]) ?? return null;
            const b = parseHexComponentToU8(hex[6..9]) ?? return null;
            return Rgb.init(r, g, b);
        }
        if (hex.len == 12) {
            const r = parseHexComponentToU8(hex[0..4]) ?? return null;
            const g = parseHexComponentToU8(hex[4..8]) ?? return null;
            const b = parseHexComponentToU8(hex[8..12]) ?? return null;
            return Rgb.init(r, g, b);
        }
        return null;
    }
    if (spec.len >= 9 && (spec[0] == 114 || spec[0] == 82)
        && (spec[1] == 103 || spec[1] == 71)
        && (spec[2] == 98 || spec[2] == 66)
        && spec[3] == 58) {
        const rest = spec[4..];
        let s1: usize = rest.len;
        let s2: usize = rest.len;
        let i: usize = 0;
        while (i < rest.len) : (i += 1) {
            if (rest[i] == 47) {
                if (s1 == rest.len) s1 = i
                else if (s2 == rest.len) s2 = i
                else return null;
            }
        }
        if (s1 == rest.len || s2 == rest.len || s2 <= s1 + 1) return null;
        const r = parseHexComponentToU8(rest[0..s1]) ?? return null;
        const g = parseHexComponentToU8(rest[s1 + 1..s2]) ?? return null;
        const b = parseHexComponentToU8(rest[s2 + 1..]) ?? return null;
        return Rgb.init(r, g, b);
    }
    return null;
}

/// Builds a 256-entry resolved RGB lookup table from `palette` into `out`.
pub fn materializePalette256(palette: TermPalette, out: *ManagedVec<Rgb>): void ! RaiiColError {
    out.clearRetainingCapacity();
    out.reserve(256)?;
    let idx: usize = 0;
    while (idx < 256) : (idx += 1) {
        out.push(palette.resolveIndex(idx as u8))?;
    }
}
