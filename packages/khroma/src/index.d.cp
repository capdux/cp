// Type definitions for CP

export class KeywordEntry {
    name: &[]u8,
    hex: &[]u8,
}

export fn lookupKeywordHex(color_name: &[]u8): (&[]u8)?;
export fn lookupHexKeyword(hex_str: &[]u8): (&[]u8)?;
export fn keywordCount(): usize;
export fn isKeyword(color_name: &[]u8): bool;
export fn clamp(val: f64, lower: f64, upper: f64): f64;
export fn round10(val: f64): f64;
export fn roundInt(val: f64): i32;
export fn roundByte(val: f64): u8;
export fn clampR(r: f64): f64;
export fn clampG(g: f64): f64;
export fn clampB(b: f64): f64;
export fn clampH(h: f64): f64;
export fn clampS(s: f64): f64;
export fn clampL(l: f64): f64;
export fn clampA(a: f64): f64;
export fn toLinear(c: f64): f64;
export fn hue2rgb(p: f64, q: f64, t_in: f64): f64;
export class RgbTriple {
    r: f64,
    g: f64,
    b: f64,
}

export class HslTriple {
    h: f64,
    s: f64,
    l: f64,
}

export fn hsl2rgbAll(h_deg: f64, s_pct: f64, l_pct: f64): RgbTriple;
export fn rgb2hslAll(r_in: f64, g_in: f64, b_in: f64): HslTriple;
export fn hexNibble(ch: u8): u8?;
export fn byteToHexPair(val: u8): [2]u8;
export fn parsePercentOrScalar(s: &[]u8, max_val: f64): f64?;
export fn parseAngleDeg(s: &[]u8): f64?;
export enum ChannelSpace {
    all,
    rgb,
    hsl
}

export enum ChannelKind {
    r,
    g,
    b,
    h,
    s,
    l,
    a
}

export class ChannelPatch {
    r: f64?,
    g: f64?,
    b: f64?,
    h: f64?,
    s: f64?,
    l: f64?,
    a: f64?,
}

export class Channels {
    r_val: f64,
    g_val: f64,
    b_val: f64,
    h_val: f64,
    s_val: f64,
    l_val: f64,
    a_val: f64,
    has_rgb: bool,
    has_hsl: bool,
    space: ChannelSpace,
    changed: bool,
    fn fromRgba(r: f64, g: f64, b: f64, a: f64): Channels;
    fn fromHsla(h: f64, s: f64, l: f64, a: f64): Channels;
    fn syncRgb(_: auto);
    fn syncHsl(_: auto);
    fn getR(): f64;
    fn getG(): f64;
    fn getB(): f64;
    fn getH(): f64;
    fn getS(): f64;
    fn getL(): f64;
    fn getA(): f64;
    fn setR(_: auto, v: f64);
    fn setG(_: auto, v: f64);
    fn setB(_: auto, v: f64);
    fn setH(_: auto, v: f64);
    fn setS(_: auto, v: f64);
    fn setL(_: auto, v: f64);
    fn setA(_: auto, v: f64);
    fn get(kind: ChannelKind): f64;
    fn set(_: auto, kind: ChannelKind, v: f64);
    fn adjust(_: auto, kind: ChannelKind, delta: f64);
    fn applyAdjust(_: auto, patch: ChannelPatch);
    fn applyChange(_: auto, patch: ChannelPatch);
    fn applyScale(_: auto, patch: ChannelPatch);
}

export enum ColorFormat {
    hex,
    rgb,
    hsl,
    keyword
}

export class ParsedColor {
    channels: Channels,
    format: ColorFormat,
}

export fn parseHex(color: &[]u8): Channels?;
export fn stringifyHex(alloc: std.mem.Allocator, ch_in: Channels): ![]u8;
export fn parseRgb(color: &[]u8): Channels?;
export fn stringifyRgba(alloc: std.mem.Allocator, ch_in: Channels): ![]u8;
export fn parseHsl(color: &[]u8): Channels?;
export fn stringifyHsla(alloc: std.mem.Allocator, ch_in: Channels): ![]u8;
export fn parseKeyword(color: &[]u8): Channels?;
export fn stringifyKeyword(alloc: std.mem.Allocator, ch_in: Channels): !([]u8)?;
export fn parseColorWithFormat(color: &[]u8): ParsedColor?;
export fn parseColor(color: &[]u8): !Channels;
export fn stringifyByFormat(alloc: std.mem.Allocator, ch: Channels, format: ColorFormat): ![]u8;
export fn isValidColor(color: &[]u8): bool;
export fn rgba(alloc: std.mem.Allocator, r: f64, g: f64, b: f64, a: f64): ![]u8;
export fn rgb(alloc: std.mem.Allocator, r: f64, g: f64, b: f64): ![]u8;
export fn hex(alloc: std.mem.Allocator, r: f64, g: f64, b: f64, a: f64): ![]u8;
export fn hsla(alloc: std.mem.Allocator, h: f64, s: f64, l: f64, a: f64): ![]u8;
export fn hsl(alloc: std.mem.Allocator, h: f64, s: f64, l: f64): ![]u8;
export fn toHex(alloc: std.mem.Allocator, color: &[]u8): ![]u8;
export fn toRgba(alloc: std.mem.Allocator, color: &[]u8): ![]u8;
export fn toHsla(alloc: std.mem.Allocator, color: &[]u8): ![]u8;
export fn toKeyword(alloc: std.mem.Allocator, color: &[]u8): !([]u8)?;
export fn channel(color: &[]u8, kind: ChannelKind): !f64;
export fn red(color: &[]u8): !f64;
export fn green(color: &[]u8): !f64;
export fn blue(color: &[]u8): !f64;
export fn hue(color: &[]u8): !f64;
export fn saturation(color: &[]u8): !f64;
export fn lightness(color: &[]u8): !f64;
export fn alpha(color: &[]u8): !f64;
export fn opacity(color: &[]u8): !f64;
export fn luminance(color: &[]u8): !f64;
export fn contrast(color1: &[]u8, color2: &[]u8): !f64;
export fn wcagContrast(color1: &[]u8, color2: &[]u8): !f64;
export fn isLight(color: &[]u8): !bool;
export fn isDark(color: &[]u8): !bool;
export fn isTransparent(color: &[]u8): !bool;
export fn isValid(color: &[]u8): bool;
export fn adjustChannel(alloc: std.mem.Allocator, color: &[]u8, kind: ChannelKind, amount: f64): ![]u8;
export fn saturate(alloc: std.mem.Allocator, color: &[]u8, amount: f64): ![]u8;
export fn desaturate(alloc: std.mem.Allocator, color: &[]u8, amount: f64): ![]u8;
export fn lighten(alloc: std.mem.Allocator, color: &[]u8, amount: f64): ![]u8;
export fn darken(alloc: std.mem.Allocator, color: &[]u8, amount: f64): ![]u8;
export fn opacify(alloc: std.mem.Allocator, color: &[]u8, amount: f64): ![]u8;
export fn fadeIn(alloc: std.mem.Allocator, color: &[]u8, amount: f64): ![]u8;
export fn transparentize(alloc: std.mem.Allocator, color: &[]u8, amount: f64): ![]u8;
export fn fadeOut(alloc: std.mem.Allocator, color: &[]u8, amount: f64): ![]u8;
export fn fade(alloc: std.mem.Allocator, color: &[]u8, amount: f64): ![]u8;
export fn complement(alloc: std.mem.Allocator, color: &[]u8): ![]u8;
export fn grayscale(alloc: std.mem.Allocator, color: &[]u8): ![]u8;
export fn adjust(alloc: std.mem.Allocator, color: &[]u8, patch: ChannelPatch): ![]u8;
export fn change(alloc: std.mem.Allocator, color: &[]u8, patch: ChannelPatch): ![]u8;
export fn scale(alloc: std.mem.Allocator, color: &[]u8, patch: ChannelPatch): ![]u8;
export fn mixChannels(ch1_in: Channels, ch2_in: Channels, weight: f64): Channels;
export fn mix(alloc: std.mem.Allocator, color1: &[]u8, color2: &[]u8, weight: f64): ![]u8;
export fn invert(alloc: std.mem.Allocator, color: &[]u8, weight: f64): ![]u8;
export class Color {
    channels: Channels,
    fn parse(input: &[]u8): !Color;
    fn fromRgba(r_v: f64, g_v: f64, b_v: f64, a_v: f64): Color;
    fn fromHsla(h_v: f64, s_v: f64, l_v: f64, a_v: f64): Color;
    fn getR(): f64;
    fn getG(): f64;
    fn getB(): f64;
    fn getH(): f64;
    fn getS(): f64;
    fn getL(): f64;
    fn getA(): f64;
    fn formatHex(alloc: std.mem.Allocator): ![]u8;
    fn formatRgba(alloc: std.mem.Allocator): ![]u8;
    fn formatHsla(alloc: std.mem.Allocator): ![]u8;
    fn formatKeyword(alloc: std.mem.Allocator): !([]u8)?;
    fn calcLuminance(): f64;
    fn calcContrast(other: Color): f64;
    fn checkLight(): bool;
    fn checkDark(): bool;
    fn checkTransparent(): bool;
    fn withLighten(amount: f64): Color;
    fn withDarken(amount: f64): Color;
    fn withSaturate(amount: f64): Color;
    fn withDesaturate(amount: f64): Color;
    fn withAlpha(new_a: f64): Color;
    fn withComplement(): Color;
    fn withGrayscale(): Color;
    fn withMix(other: Color, weight: f64): Color;
    fn withInvert(weight: f64): Color;
}

