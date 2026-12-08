// KaTeX Mathematical Alphanumeric Symbols (U+1D400 .. U+1D7FF)
// Ported from src/wide-character.ts
const std = @import("std");
import { decodeUtf8At } from "./utils.cp";

pub struct WideChar {
    mathClass: []const u8,
    textClass: []const u8,
    font: []const u8,
}

const BOLD_UPRIGHT = WideChar{ mathClass: "mathbf", textClass: "textbf", font: "Main-Bold" };
const ITALIC = WideChar{ mathClass: "mathnormal", textClass: "textit", font: "Math-Italic" };
const BOLD_ITALIC = WideChar{ mathClass: "boldsymbol", textClass: "boldsymbol", font: "Main-BoldItalic" };
const SCRIPT = WideChar{ mathClass: "mathscr", textClass: "textscr", font: "Script-Regular" };
const NO_FONT = WideChar{ mathClass: "", textClass: "", font: "" };
const FRAKTUR = WideChar{ mathClass: "mathfrak", textClass: "textfrak", font: "Fraktur-Regular" };
const DOUBLE_STRUCK = WideChar{ mathClass: "mathbb", textClass: "textbb", font: "AMS-Regular" };
const BOLD_FRAKTUR = WideChar{ mathClass: "mathboldfrak", textClass: "textboldfrak", font: "Fraktur-Regular" };
const SANS_SERIF = WideChar{ mathClass: "mathsf", textClass: "textsf", font: "SansSerif-Regular" };
const BOLD_SANS_SERIF = WideChar{ mathClass: "mathboldsf", textClass: "textboldsf", font: "SansSerif-Bold" };
const ITALIC_SANS_SERIF = WideChar{ mathClass: "mathitsf", textClass: "textitsf", font: "SansSerif-Italic" };
const MONOSPACE = WideChar{ mathClass: "mathtt", textClass: "texttt", font: "Typewriter-Regular" };

const WIDE_LATIN_LETTER_DATA: [26]WideChar = [
    BOLD_UPRIGHT, BOLD_UPRIGHT,
    ITALIC, ITALIC,
    BOLD_ITALIC, BOLD_ITALIC,
    SCRIPT, NO_FONT,
    NO_FONT, NO_FONT,
    FRAKTUR, FRAKTUR,
    DOUBLE_STRUCK, DOUBLE_STRUCK,
    BOLD_FRAKTUR, BOLD_FRAKTUR,
    SANS_SERIF, SANS_SERIF,
    BOLD_SANS_SERIF, BOLD_SANS_SERIF,
    ITALIC_SANS_SERIF, ITALIC_SANS_SERIF,
    NO_FONT, NO_FONT,
    MONOSPACE, MONOSPACE,
];

const WIDE_NUMERAL_DATA: [5]WideChar = [
    BOLD_UPRIGHT,
    NO_FONT,
    SANS_SERIF,
    BOLD_SANS_SERIF,
    MONOSPACE,
];

pub fn wideCharacterFontFromCodepoint(codePoint: u32): !WideChar {
    if (codePoint >= 0x1D400 && codePoint < 0x1D6A4) {
        const idx: usize = @intCast((codePoint - 0x1D400) / 26);
        return WIDE_LATIN_LETTER_DATA[idx];
    } else if (codePoint >= 0x1D7CE && codePoint <= 0x1D7FF) {
        const idx: usize = @intCast((codePoint - 0x1D7CE) / 10);
        return WIDE_NUMERAL_DATA[idx];
    } else if (codePoint == 0x1D6A5 || codePoint == 0x1D6A6) {
        return WIDE_LATIN_LETTER_DATA[0];
    } else if (codePoint > 0x1D6A6 && codePoint < 0x1D7CE) {
        return NO_FONT;
    } else {
        return error.UnsupportedWideCharacter;
    }
}

pub fn wideCharacterFont(wideChar: []const u8): !WideChar {
    const decoded = decodeUtf8At(wideChar, 0);
    if (decoded.byteLen == 0) return error.UnsupportedWideCharacter;
    return try wideCharacterFontFromCodepoint(decoded.codepoint);
}

pub fn isWideCharacterCodepoint(codePoint: u32): bool {
    return codePoint >= 0x1D400 && codePoint <= 0x1D7FF;
}
