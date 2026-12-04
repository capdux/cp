// Type definitions for CP

export fn writeByte(out: []u8, pos: usize, b: u8): usize;
export fn writeSlice(out: []u8, pos: usize, s: string): usize;
export fn writeU8Dec(out: []u8, pos: usize, val: u8): usize;
export fn writeParam(out: []u8, pos: usize, has_prev: bool, val: u8): usize;
export fn writeParamStr(out: []u8, pos: usize, has_prev: bool, val: string): usize;
export fn escapeInto(out: []u8, pos: usize, inner: string): usize;
export fn escapeInto2(out: []u8, pos: usize, a: string, b: string): usize;
export fn escapeBuf(inner: string): DisplayBuffer;
export fn escapeBuf2(a: string, b: string): DisplayBuffer;
export trait Default {
    fn defaultValue(): Self;
}

export trait Display {
    fn fmtDisplay(out: []u8): usize;
}

export trait DebugFmt {
    fn fmtDebug(out: []u8): usize;
}

export trait AnsiWrite {
    fn writeAnsi(out: []u8): usize;
}

export trait IntoColor {
    fn intoColor(): Color;
}

export trait BitOrEffects {
    fn bitorEffects(rhs: Effects): Self;
}

export trait BitOrAssignEffects {
    fn bitorAssignEffects(_: auto, rhs: Effects);
}

export trait SubEffects {
    fn subEffects(rhs: Effects): Self;
}

export trait SubAssignEffects {
    fn subAssignEffects(_: auto, rhs: Effects);
}

export trait EffectIterator {
    fn nextEffect(_: auto): Effects?;
}

export trait EffectIndexIterator {
    fn nextIndex(_: auto): usize?;
}

export class DisplayBuffer {
    buffer: [DISPLAY_BUFFER_CAPACITY]u8,
    len: usize,
    fn new(): DisplayBuffer;
    fn writeStr(part: string): DisplayBuffer;
    fn writeCode(code: u8): DisplayBuffer;
    fn byteLen(): usize;
    fn isEmpty(): bool;
    fn copyTo(out: []u8): usize;
    fn equalsStr(expected: string): bool;
    fn writeTo(out: []u8): usize;
}

export class NullFormatter {
    inner: string,
    fn new(s: string): NullFormatter;
    fn asStr(): string;
    fn byteLen(): usize;
    fn copyTo(out: []u8): usize;
}

export class Reset {
    _marker: u8,
    fn new(): Reset;
    fn render(): Reset;
    fn asStr(): string;
    fn renderInto(out: []u8): usize;
}

export enum AnsiColor {
    Black = 0,
    Red = 1,
    Green = 2,
    Yellow = 3,
    Blue = 4,
    Magenta = 5,
    Cyan = 6,
    White = 7,
    BrightBlack = 8,
    BrightRed = 9,
    BrightGreen = 10,
    BrightYellow = 11,
    BrightBlue = 12,
    BrightMagenta = 13,
    BrightCyan = 14,
    BrightWhite = 15
}

export class Ansi256Color {
    code: u8,
    fn new(code: u8): Ansi256Color;
    fn fromU8(inner: u8): Ansi256Color;
    fn fromAnsi(color: AnsiColor): Ansi256Color;
    fn on(background: Color): Style;
    fn onDefault(): Style;
    fn index(): u8;
    fn intoAnsi(): AnsiColor?;
    fn renderFg(): DisplayBuffer;
    fn asFgBuffer(): DisplayBuffer;
    fn renderBg(): DisplayBuffer;
    fn asBgBuffer(): DisplayBuffer;
    fn asUnderlineBuffer(): DisplayBuffer;
}

export class RgbColor {
    r_val: u8,
    g_val: u8,
    b_val: u8,
    fn new(red: u8, green: u8, blue: u8): RgbColor;
    fn on(background: Color): Style;
    fn onDefault(): Style;
    fn r(): u8;
    fn g(): u8;
    fn b(): u8;
    fn renderFg(): DisplayBuffer;
    fn asFgBuffer(): DisplayBuffer;
    fn renderBg(): DisplayBuffer;
    fn asBgBuffer(): DisplayBuffer;
    fn asUnderlineBuffer(): DisplayBuffer;
}

export class Color {
    kind: u8,
    r: u8,
    g: u8,
    b: u8,
    fn none(): Color;
    fn ansi(idx: u8): Color;
    fn ansi256(idx: u8): Color;
    fn rgb(r: u8, g: u8, b: u8): Color;
    fn fromAnsiColor(c: AnsiColor): Color;
    fn fromAnsi256Color(c: Ansi256Color): Color;
    fn fromRgbColor(c: RgbColor): Color;
    fn fromU8(idx: u8): Color;
    fn isNone(): bool;
    fn isAnsi(): bool;
    fn isAnsi256(): bool;
    fn isRgb(): bool;
    fn asAnsi(): AnsiColor?;
    fn asAnsi256(): Ansi256Color?;
    fn asRgb(): RgbColor?;
    fn on(background: Color): Style;
    fn onDefault(): Style;
    fn renderFg(): DisplayBuffer;
    fn renderBg(): DisplayBuffer;
    fn renderUnderline(): DisplayBuffer;
    fn writeFgTo(out: []u8): usize;
    fn writeBgTo(out: []u8): usize;
    fn writeUnderlineTo(out: []u8): usize;
}

export class EffectMetadata {
    name: string,
    escape: string,
    bit: u16,
    param: string,
}

export class Effects {
    bits: u16,
    fn new(): Effects;
    fn plain(): Effects;
    fn bold(): Effects;
    fn dimmed(): Effects;
    fn italic(): Effects;
    fn underline(): Effects;
    fn doubleUnderline(): Effects;
    fn curlyUnderline(): Effects;
    fn dottedUnderline(): Effects;
    fn dashedUnderline(): Effects;
    fn blink(): Effects;
    fn invert(): Effects;
    fn hidden(): Effects;
    fn strikethrough(): Effects;
    fn isEmpty(): bool;
    fn isPlain(): bool;
    fn contains(other: Effects): bool;
    fn insert(other: Effects): Effects;
    fn remove(other: Effects): Effects;
    fn clear(): Effects;
    fn set(other: Effects, enable: bool): Effects;
    fn intersect(other: Effects): Effects;
    fn count(): usize;
    fn iter(): EffectIter;
    fn indexIter(): EffectIndexIter;
    fn render(): EffectsDisplay;
    fn writeTo(out: []u8): usize;
}

export class EffectsDisplay {
    effects: Effects,
    fn new(effects: Effects): EffectsDisplay;
}

export class EffectIter {
    index: usize,
    effects: Effects,
    fn remainingSlots(): usize;
}

export class EffectIndexIter {
    index: usize,
    effects: Effects,
}

export class Style {
    fg: Color,
    bg: Color,
    effects: Effects,
    underline_col: Color,
    fn new(): Style;
    fn fromEffects(effects: Effects): Style;
    fn isPlain(): bool;
    fn fgColor(c: Color): Style;
    fn fgColorOpt(fg: Color?): Style;
    fn bgColor(c: Color): Style;
    fn bgColorOpt(bg: Color?): Style;
    fn underlineColor(c: Color): Style;
    fn underlineColorOpt(c: Color?): Style;
    fn withEffects(effects: Effects): Style;
    fn bold(): Style;
    fn dimmed(): Style;
    fn italic(): Style;
    fn underline(): Style;
    fn doubleUnderline(): Style;
    fn curlyUnderline(): Style;
    fn dottedUnderline(): Style;
    fn dashedUnderline(): Style;
    fn blink(): Style;
    fn invert(): Style;
    fn hidden(): Style;
    fn strikethrough(): Style;
    fn getFgColor(): Color?;
    fn getBgColor(): Color?;
    fn getUnderlineColor(): Color?;
    fn getEffects(): Effects;
    fn eqEffects(other: Effects): bool;
    fn render(): StyleDisplay;
    fn renderResetStr(): string;
    fn fmtTo(out: []u8): usize;
    fn fmtAlternate(out: []u8, alternate: bool): usize;
    fn writeTo(out: []u8): usize;
    fn writeResetTo(out: []u8): usize;
    fn renderStart(out: []u8): usize;
    fn renderReset(out: []u8): usize;
    fn paint(text: string, out: []u8): usize;
}

export class StyleDisplay {
    style: Style,
    fn new(style: Style): StyleDisplay;
}

export fn ansi256ToRgb(color: Ansi256Color): RgbColor;
export fn rgbToAnsi256(color: RgbColor): Ansi256Color;
export fn rgbToAnsi16(color: RgbColor): AnsiColor;
export fn colorToAnsi16(color: Color): AnsiColor?;
export fn colorToAnsi256(color: Color): Ansi256Color?;
export fn colorToRgb(color: Color): RgbColor?;
export fn mergeStyles(base: Style, overlay: Style): Style;
export fn renderStyledSpan(style: Style, text: string, out: []u8): usize;
export class StyledWriter {
    written: usize,
    fn new(): StyledWriter;
    fn pushStyle(_: auto, style: Style, out: []u8): usize;
    fn pushText(_: auto, text: string, out: []u8): usize;
    fn pushStyleReset(_: auto, style: Style, out: []u8): usize;
    fn pushReset(_: auto, out: []u8): usize;
    fn pushSpan(_: auto, style: Style, text: string, out: []u8): usize;
    fn len(): usize;
    fn clear(_: auto);
}

