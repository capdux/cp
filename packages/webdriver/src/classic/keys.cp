// W3C WebDriver Classic Keyboard Mapping (PUA E000..E05D), Shift Table, Key Location Rules & SendKeys.
// Aligned with W3C WebDriver §15.4.2 Keyboard actions and moli-protocol-webdriver-classic/src/actions.rs.

import {
    strEq,
} from "./errors.cp";

pub const CLASSIC_MODIFIER_ALT: u8 = 1;
pub const CLASSIC_MODIFIER_CONTROL: u8 = 2;
pub const CLASSIC_MODIFIER_META: u8 = 4;
pub const CLASSIC_MODIFIER_SHIFT: u8 = 8;

/// Normalized W3C WebDriver key descriptor.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicWebDriverKey {
    pub key: string = "",
    pub location: u32 = 0,
    pub code: string = "",
    pub text: string = "",
    pub modifier_mask: u8 = 0,

    pub static fn textKey(key: string, code: string, text: string): ClassicWebDriverKey {
        return ClassicWebDriverKey{
            key: key,
            location: 0,
            code: code,
            text: text,
            modifier_mask: 0,
        };
    }

    pub static fn namedKey(key: string, code: string): ClassicWebDriverKey {
        return ClassicWebDriverKey{
            key: key,
            location: 0,
            code: code,
            text: "",
            modifier_mask: 0,
        };
    }

    pub static fn modifierKey(key: string, code: string, mask: u8): ClassicWebDriverKey {
        return ClassicWebDriverKey{
            key: key,
            location: 0,
            code: code,
            text: "",
            modifier_mask: mask,
        };
    }

    pub fn isModifier(): bool {
        return _.modifier_mask != 0;
    }

    pub fn shouldInsertText(modifiers: u8): bool {
        if (_.text.len == 0) return false;
        if (_.modifier_mask != 0) return false;
        const non_shift_mask: u8 = CLASSIC_MODIFIER_ALT | CLASSIC_MODIFIER_CONTROL | CLASSIC_MODIFIER_META;
        return (modifiers & non_shift_mask) == 0;
    }

    pub fn eventKey(modifiers: u8): string {
        if (_.modifier_mask == 0 && (modifiers & CLASSIC_MODIFIER_SHIFT) != 0) {
            const shifted = shiftedAsciiSingleChar(_.key);
            if (shifted != null) return shifted.?;
        }
        return _.key;
    }

    pub fn inputText(modifiers: u8): string {
        if (!_.shouldInsertText(modifiers)) return "";
        if ((modifiers & CLASSIC_MODIFIER_SHIFT) != 0) {
            const shifted = shiftedAsciiSingleChar(_.text);
            if (shifted != null) return shifted.?;
        }
        return _.text;
    }
}

/// Shift mapping for single ASCII printable characters per W3C WebDriver Actions.
pub fn shiftedAsciiSingleChar(s: string): string? {
    if (s.len != 1) return null;
    const c = s[0];
    if (c == 'a') return "A";
    if (c == 'b') return "B";
    if (c == 'c') return "C";
    if (c == 'd') return "D";
    if (c == 'e') return "E";
    if (c == 'f') return "F";
    if (c == 'g') return "G";
    if (c == 'h') return "H";
    if (c == 'i') return "I";
    if (c == 'j') return "J";
    if (c == 'k') return "K";
    if (c == 'l') return "L";
    if (c == 'm') return "M";
    if (c == 'n') return "N";
    if (c == 'o') return "O";
    if (c == 'p') return "P";
    if (c == 'q') return "Q";
    if (c == 'r') return "R";
    if (c == 's') return "S";
    if (c == 't') return "T";
    if (c == 'u') return "U";
    if (c == 'v') return "V";
    if (c == 'w') return "W";
    if (c == 'x') return "X";
    if (c == 'y') return "Y";
    if (c == 'z') return "Z";
    if (c >= 'A' && c <= 'Z') return s;
    if (c == '0') return ")";
    if (c == '1') return "!";
    if (c == '2') return "@";
    if (c == '3') return "#";
    if (c == '4') return "$";
    if (c == '5') return "%";
    if (c == '6') return "^";
    if (c == '7') return "&";
    if (c == '8') return "*";
    if (c == '9') return "(";
    if (c == '`') return "~";
    if (c == '-') return "_";
    if (c == '=') return "+";
    if (c == '[') return "{";
    if (c == ']') return "}";
    if (c == '\\') return "|";
    if (c == ';') return ":";
    if (c == '\'') return "\"";
    if (c == ',') return "<";
    if (c == '.') return ">";
    if (c == '/') return "?";
    return null;
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DecodedUtf8Char {
    pub ok: bool,
    pub codepoint: u32,
    pub byte_len: usize,
}

/// Decode a single UTF-8 scalar value starting at `s[offset]`.
pub fn decodeUtf8At(s: string, offset: usize): DecodedUtf8Char {
    if (offset >= s.len) {
        return DecodedUtf8Char{ ok: false, codepoint: 0, byte_len: 0 };
    }
    const b0: u32 = s[offset] as u32;
    if (b0 < 0x80) {
        return DecodedUtf8Char{ ok: true, codepoint: b0, byte_len: 1 };
    }
    if ((b0 & 0xE0) == 0xC0 && offset + 1 < s.len) {
        const b1: u32 = s[offset + 1] as u32;
        const cp = ((b0 & 0x1F) << 6) | (b1 & 0x3F);
        return DecodedUtf8Char{ ok: true, codepoint: cp, byte_len: 2 };
    }
    if ((b0 & 0xF0) == 0xE0 && offset + 2 < s.len) {
        const b1: u32 = s[offset + 1] as u32;
        const b2: u32 = s[offset + 2] as u32;
        const cp = ((b0 & 0x0F) << 12) | ((b1 & 0x3F) << 6) | (b2 & 0x3F);
        return DecodedUtf8Char{ ok: true, codepoint: cp, byte_len: 3 };
    }
    if ((b0 & 0xF8) == 0xF0 && offset + 3 < s.len) {
        const b1: u32 = s[offset + 1] as u32;
        const b2: u32 = s[offset + 2] as u32;
        const b3: u32 = s[offset + 3] as u32;
        const cp = ((b0 & 0x07) << 18) | ((b1 & 0x3F) << 12) | ((b2 & 0x3F) << 6) | (b3 & 0x3F);
        return DecodedUtf8Char{ ok: true, codepoint: cp, byte_len: 4 };
    }
    return DecodedUtf8Char{ ok: false, codepoint: 0, byte_len: 1 };
}

/// Map a Unicode codepoint (and its original UTF-8 slice) to a W3C ClassicWebDriverKey,
/// including W3C PUA keys (U+E003..U+E05D) and W3C key location (0/1/2/3).
pub fn webdriverKeyForCodepoint(cp: u32, raw_slice: string): ClassicWebDriverKey {
    let k = switch (cp) {
        0x0A, 0x0D => ClassicWebDriverKey.textKey("Enter", "Enter", "\n"),
        0x09 => ClassicWebDriverKey.textKey("Tab", "Tab", "\t"),
        0xE003 => ClassicWebDriverKey.namedKey("Backspace", "Backspace"),
        0xE004 => ClassicWebDriverKey.namedKey("Tab", "Tab"),
        0xE006 => ClassicWebDriverKey.textKey("Enter", "Enter", "\r"),
        0xE007 => ClassicWebDriverKey.textKey("Enter", "NumpadEnter", "\r"),
        0xE008 => ClassicWebDriverKey.modifierKey("Shift", "ShiftLeft", CLASSIC_MODIFIER_SHIFT),
        0xE009 => ClassicWebDriverKey.modifierKey("Control", "ControlLeft", CLASSIC_MODIFIER_CONTROL),
        0xE00A => ClassicWebDriverKey.modifierKey("Alt", "AltLeft", CLASSIC_MODIFIER_ALT),
        0xE00C => ClassicWebDriverKey.namedKey("Escape", "Escape"),
        0xE00D => ClassicWebDriverKey.textKey(" ", "Space", " "),
        0xE00E => ClassicWebDriverKey.namedKey("PageUp", "PageUp"),
        0xE00F => ClassicWebDriverKey.namedKey("PageDown", "PageDown"),
        0xE010 => ClassicWebDriverKey.namedKey("End", "End"),
        0xE011 => ClassicWebDriverKey.namedKey("Home", "Home"),
        0xE012 => ClassicWebDriverKey.namedKey("ArrowLeft", "ArrowLeft"),
        0xE013 => ClassicWebDriverKey.namedKey("ArrowUp", "ArrowUp"),
        0xE014 => ClassicWebDriverKey.namedKey("ArrowRight", "ArrowRight"),
        0xE015 => ClassicWebDriverKey.namedKey("ArrowDown", "ArrowDown"),
        0xE016 => ClassicWebDriverKey.namedKey("Insert", "Insert"),
        0xE017 => ClassicWebDriverKey.namedKey("Delete", "Delete"),
        0xE018 => ClassicWebDriverKey.textKey(";", "Semicolon", ";"),
        0xE019 => ClassicWebDriverKey.textKey("=", "NumpadEqual", "="),
        0xE01A => ClassicWebDriverKey.textKey("0", "Numpad0", "0"),
        0xE01B => ClassicWebDriverKey.textKey("1", "Numpad1", "1"),
        0xE01C => ClassicWebDriverKey.textKey("2", "Numpad2", "2"),
        0xE01D => ClassicWebDriverKey.textKey("3", "Numpad3", "3"),
        0xE01E => ClassicWebDriverKey.textKey("4", "Numpad4", "4"),
        0xE01F => ClassicWebDriverKey.textKey("5", "Numpad5", "5"),
        0xE020 => ClassicWebDriverKey.textKey("6", "Numpad6", "6"),
        0xE021 => ClassicWebDriverKey.textKey("7", "Numpad7", "7"),
        0xE022 => ClassicWebDriverKey.textKey("8", "Numpad8", "8"),
        0xE023 => ClassicWebDriverKey.textKey("9", "Numpad9", "9"),
        0xE024 => ClassicWebDriverKey.textKey("*", "NumpadMultiply", "*"),
        0xE025 => ClassicWebDriverKey.textKey("+", "NumpadAdd", "+"),
        0xE026 => ClassicWebDriverKey.textKey(",", "NumpadComma", ","),
        0xE027 => ClassicWebDriverKey.textKey("-", "NumpadSubtract", "-"),
        0xE028 => ClassicWebDriverKey.textKey(".", "NumpadDecimal", "."),
        0xE029 => ClassicWebDriverKey.textKey("/", "NumpadDivide", "/"),
        0xE031 => ClassicWebDriverKey.namedKey("F1", "F1"),
        0xE032 => ClassicWebDriverKey.namedKey("F2", "F2"),
        0xE033 => ClassicWebDriverKey.namedKey("F3", "F3"),
        0xE034 => ClassicWebDriverKey.namedKey("F4", "F4"),
        0xE035 => ClassicWebDriverKey.namedKey("F5", "F5"),
        0xE036 => ClassicWebDriverKey.namedKey("F6", "F6"),
        0xE037 => ClassicWebDriverKey.namedKey("F7", "F7"),
        0xE038 => ClassicWebDriverKey.namedKey("F8", "F8"),
        0xE039 => ClassicWebDriverKey.namedKey("F9", "F9"),
        0xE03A => ClassicWebDriverKey.namedKey("F10", "F10"),
        0xE03B => ClassicWebDriverKey.namedKey("F11", "F11"),
        0xE03C => ClassicWebDriverKey.namedKey("F12", "F12"),
        0xE03D => ClassicWebDriverKey.modifierKey("Meta", "MetaLeft", CLASSIC_MODIFIER_META),
        0xE050 => ClassicWebDriverKey.modifierKey("Shift", "ShiftRight", CLASSIC_MODIFIER_SHIFT),
        0xE051 => ClassicWebDriverKey.modifierKey("Control", "ControlRight", CLASSIC_MODIFIER_CONTROL),
        0xE052 => ClassicWebDriverKey.modifierKey("Alt", "AltRight", CLASSIC_MODIFIER_ALT),
        0xE053 => ClassicWebDriverKey.modifierKey("Meta", "MetaRight", CLASSIC_MODIFIER_META),
        0xE054 => ClassicWebDriverKey.namedKey("PageUp", "Numpad9"),
        0xE055 => ClassicWebDriverKey.namedKey("PageDown", "Numpad3"),
        0xE056 => ClassicWebDriverKey.namedKey("End", "Numpad1"),
        0xE057 => ClassicWebDriverKey.namedKey("Home", "Numpad7"),
        0xE058 => ClassicWebDriverKey.namedKey("ArrowLeft", "Numpad4"),
        0xE059 => ClassicWebDriverKey.namedKey("ArrowUp", "Numpad8"),
        0xE05A => ClassicWebDriverKey.namedKey("ArrowRight", "Numpad6"),
        0xE05B => ClassicWebDriverKey.namedKey("ArrowDown", "Numpad2"),
        0xE05C => ClassicWebDriverKey.namedKey("Insert", "Numpad0"),
        0xE05D => ClassicWebDriverKey.namedKey("Delete", "NumpadDecimal"),
        else => ClassicWebDriverKey.textKey(raw_slice, "", raw_slice),
    };

    // W3C key location: https://w3c.github.io/webdriver/#dfn-key-location
    if ((cp >= 0xE007 && cp <= 0xE00A) || cp == 0xE03D) {
        k.location = 1;
    } else if (cp >= 0xE050 && cp <= 0xE053) {
        k.location = 2;
    } else if ((cp >= 0xE019 && cp <= 0xE029) || (cp >= 0xE054 && cp <= 0xE05D)) {
        k.location = 3;
    } else {
        k.location = 0;
    }

    return k;
}

/// Validate that `value` contains exactly one Unicode scalar value and return its ClassicWebDriverKey.
pub fn parseSingleWebDriverKey(value: string): ClassicWebDriverKey? {
    if (value.len == 0) return null;
    const decoded = decodeUtf8At(value, 0);
    if (!decoded.ok || decoded.byte_len != value.len) return null;
    return webdriverKeyForCodepoint(decoded.codepoint, value);
}
