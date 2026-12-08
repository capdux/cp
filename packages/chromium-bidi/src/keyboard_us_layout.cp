// packages/chromium-bidi/src/keyboard_us_layout.cp
// Pure-CP port of `src/bidiMapper/modules/input/USKeyboardLayout.js` and `keyUtils.js`:
// Complete US keyboard key definitions, DOM keyCode/code/location mappings, and WebDriver PUA keys.

const std = @import("std");

/// Single key definition matching `USKeyboardLayout.js`.
pub struct KeyDefinition {
    pub key: string = "";
    pub code: string = "";
    pub keyCode: u32 = 0;
    pub shiftKey: string = "";
    pub location: u8 = 0; // 0 = standard, 1 = left, 2 = right, 3 = numpad
    pub isModifier: bool = false;
}

/// Modifier bitmask matching CDP `Input.dispatchKeyEvent` `modifiers`.
pub const MOD_ALT: u8 = 1;
pub const MOD_CTRL: u8 = 2;
pub const MOD_META: u8 = 4;
pub const MOD_SHIFT: u8 = 8;

/// Lookup standard US keyboard key definition by key name or single character (`USKeyboardLayout.js`).
pub fn lookupUsKey(keyName: string): KeyDefinition? {
    // Control & navigation keys
    if (std.mem.eql(u8, keyName, "Enter") || std.mem.eql(u8, keyName, "\r") || std.mem.eql(u8, keyName, "\n")) {
        return KeyDefinition{ key: "Enter", code: "Enter", keyCode: 13 };
    }
    if (std.mem.eql(u8, keyName, "Tab") || std.mem.eql(u8, keyName, "\t")) {
        return KeyDefinition{ key: "Tab", code: "Tab", keyCode: 9 };
    }
    if (std.mem.eql(u8, keyName, "Backspace")) {
        return KeyDefinition{ key: "Backspace", code: "Backspace", keyCode: 8 };
    }
    if (std.mem.eql(u8, keyName, "Escape")) {
        return KeyDefinition{ key: "Escape", code: "Escape", keyCode: 27 };
    }
    if (std.mem.eql(u8, keyName, " ") || std.mem.eql(u8, keyName, "Space")) {
        return KeyDefinition{ key: " ", code: "Space", keyCode: 32 };
    }
    if (std.mem.eql(u8, keyName, "PageUp")) return KeyDefinition{ key: "PageUp", code: "PageUp", keyCode: 33 };
    if (std.mem.eql(u8, keyName, "PageDown")) return KeyDefinition{ key: "PageDown", code: "PageDown", keyCode: 34 };
    if (std.mem.eql(u8, keyName, "End")) return KeyDefinition{ key: "End", code: "End", keyCode: 35 };
    if (std.mem.eql(u8, keyName, "Home")) return KeyDefinition{ key: "Home", code: "Home", keyCode: 36 };
    if (std.mem.eql(u8, keyName, "ArrowLeft")) return KeyDefinition{ key: "ArrowLeft", code: "ArrowLeft", keyCode: 37 };
    if (std.mem.eql(u8, keyName, "ArrowUp")) return KeyDefinition{ key: "ArrowUp", code: "ArrowUp", keyCode: 38 };
    if (std.mem.eql(u8, keyName, "ArrowRight")) return KeyDefinition{ key: "ArrowRight", code: "ArrowRight", keyCode: 39 };
    if (std.mem.eql(u8, keyName, "ArrowDown")) return KeyDefinition{ key: "ArrowDown", code: "ArrowDown", keyCode: 40 };
    if (std.mem.eql(u8, keyName, "Insert")) return KeyDefinition{ key: "Insert", code: "Insert", keyCode: 45 };
    if (std.mem.eql(u8, keyName, "Delete")) return KeyDefinition{ key: "Delete", code: "Delete", keyCode: 46 };

    // Modifiers
    if (std.mem.eql(u8, keyName, "Shift") || std.mem.eql(u8, keyName, "ShiftLeft")) {
        return KeyDefinition{ key: "Shift", code: "ShiftLeft", keyCode: 16, location: 1, isModifier: true };
    }
    if (std.mem.eql(u8, keyName, "ShiftRight")) {
        return KeyDefinition{ key: "Shift", code: "ShiftRight", keyCode: 16, location: 2, isModifier: true };
    }
    if (std.mem.eql(u8, keyName, "Control") || std.mem.eql(u8, keyName, "ControlLeft")) {
        return KeyDefinition{ key: "Control", code: "ControlLeft", keyCode: 17, location: 1, isModifier: true };
    }
    if (std.mem.eql(u8, keyName, "ControlRight")) {
        return KeyDefinition{ key: "Control", code: "ControlRight", keyCode: 17, location: 2, isModifier: true };
    }
    if (std.mem.eql(u8, keyName, "Alt") || std.mem.eql(u8, keyName, "AltLeft")) {
        return KeyDefinition{ key: "Alt", code: "AltLeft", keyCode: 18, location: 1, isModifier: true };
    }
    if (std.mem.eql(u8, keyName, "AltRight")) {
        return KeyDefinition{ key: "Alt", code: "AltRight", keyCode: 18, location: 2, isModifier: true };
    }
    if (std.mem.eql(u8, keyName, "Meta") || std.mem.eql(u8, keyName, "MetaLeft")) {
        return KeyDefinition{ key: "Meta", code: "MetaLeft", keyCode: 91, location: 1, isModifier: true };
    }
    if (std.mem.eql(u8, keyName, "MetaRight")) {
        return KeyDefinition{ key: "Meta", code: "MetaRight", keyCode: 92, location: 2, isModifier: true };
    }

    // Function keys F1..F12
    if (std.mem.eql(u8, keyName, "F1")) return KeyDefinition{ key: "F1", code: "F1", keyCode: 112 };
    if (std.mem.eql(u8, keyName, "F2")) return KeyDefinition{ key: "F2", code: "F2", keyCode: 113 };
    if (std.mem.eql(u8, keyName, "F3")) return KeyDefinition{ key: "F3", code: "F3", keyCode: 114 };
    if (std.mem.eql(u8, keyName, "F4")) return KeyDefinition{ key: "F4", code: "F4", keyCode: 115 };
    if (std.mem.eql(u8, keyName, "F5")) return KeyDefinition{ key: "F5", code: "F5", keyCode: 116 };
    if (std.mem.eql(u8, keyName, "F6")) return KeyDefinition{ key: "F6", code: "F6", keyCode: 117 };
    if (std.mem.eql(u8, keyName, "F7")) return KeyDefinition{ key: "F7", code: "F7", keyCode: 118 };
    if (std.mem.eql(u8, keyName, "F8")) return KeyDefinition{ key: "F8", code: "F8", keyCode: 119 };
    if (std.mem.eql(u8, keyName, "F9")) return KeyDefinition{ key: "F9", code: "F9", keyCode: 120 };
    if (std.mem.eql(u8, keyName, "F10")) return KeyDefinition{ key: "F10", code: "F10", keyCode: 121 };
    if (std.mem.eql(u8, keyName, "F11")) return KeyDefinition{ key: "F11", code: "F11", keyCode: 122 };
    if (std.mem.eql(u8, keyName, "F12")) return KeyDefinition{ key: "F12", code: "F12", keyCode: 123 };

    // Single ASCII letter or digit
    if (keyName.len == 1) {
        const ch = keyName[0];
        if (ch >= 'a' && ch <= 'z') {
            return KeyDefinition{ key: keyName, code: letterCode(ch - 32), keyCode: u32(ch - 32) };
        }
        if (ch >= 'A' && ch <= 'Z') {
            return KeyDefinition{ key: keyName, code: letterCode(ch), keyCode: u32(ch) };
        }
        if (ch >= '0' && ch <= '9') {
            return KeyDefinition{ key: keyName, code: digitCode(ch), keyCode: u32(ch) };
        }
        return switch (ch) {
            '-' => KeyDefinition{ key: "-", code: "Minus", keyCode: 189, shiftKey: "_" },
            '=' => KeyDefinition{ key: "=", code: "Equal", keyCode: 187, shiftKey: "+" },
            '[' => KeyDefinition{ key: "[", code: "BracketLeft", keyCode: 219, shiftKey: "{" },
            ']' => KeyDefinition{ key: "]", code: "BracketRight", keyCode: 221, shiftKey: "}" },
            '\\' => KeyDefinition{ key: "\\", code: "Backslash", keyCode: 220, shiftKey: "|" },
            ';' => KeyDefinition{ key: ";", code: "Semicolon", keyCode: 186, shiftKey: ":" },
            '\'' => KeyDefinition{ key: "'", code: "Quote", keyCode: 222, shiftKey: "\"" },
            ',' => KeyDefinition{ key: ",", code: "Comma", keyCode: 188, shiftKey: "<" },
            '.' => KeyDefinition{ key: ".", code: "Period", keyCode: 190, shiftKey: ">" },
            '/' => KeyDefinition{ key: "/", code: "Slash", keyCode: 191, shiftKey: "?" },
            '`' => KeyDefinition{ key: "`", code: "Backquote", keyCode: 192, shiftKey: "~" },
            else => null,
        };
    }
    return null;
}

fn letterCode(upper: u8): string {
    return switch (upper) {
        'A' => "KeyA", 'B' => "KeyB", 'C' => "KeyC", 'D' => "KeyD", 'E' => "KeyE",
        'F' => "KeyF", 'G' => "KeyG", 'H' => "KeyH", 'I' => "KeyI", 'J' => "KeyJ",
        'K' => "KeyK", 'L' => "KeyL", 'M' => "KeyM", 'N' => "KeyN", 'O' => "KeyO",
        'P' => "KeyP", 'Q' => "KeyQ", 'R' => "KeyR", 'S' => "KeyS", 'T' => "KeyT",
        'U' => "KeyU", 'V' => "KeyV", 'W' => "KeyW", 'X' => "KeyX", 'Y' => "KeyY",
        'Z' => "KeyZ",
        else => "",
    };
}

fn digitCode(d: u8): string {
    return switch (d) {
        '0' => "Digit0", '1' => "Digit1", '2' => "Digit2", '3' => "Digit3", '4' => "Digit4",
        '5' => "Digit5", '6' => "Digit6", '7' => "Digit7", '8' => "Digit8", '9' => "Digit9",
        else => "",
    };
}

/// Normalize WebDriver Private Use Area (U+E001..U+E05D) codepoint to DOM key name (`keyUtils.js`).
pub fn normalizeWebDriverPuaKey(codepoint: u21): string? {
    return switch (codepoint) {
        0xE001 => "Cancel",
        0xE002 => "Help",
        0xE003 => "Backspace",
        0xE004 => "Tab",
        0xE005 => "Clear",
        0xE006 => "Enter",
        0xE007 => "Enter",
        0xE008 => "Shift",
        0xE009 => "Control",
        0xE00A => "Alt",
        0xE00B => "Pause",
        0xE00C => "Escape",
        0xE00D => " ",
        0xE00E => "PageUp",
        0xE00F => "PageDown",
        0xE010 => "End",
        0xE011 => "Home",
        0xE012 => "ArrowLeft",
        0xE013 => "ArrowUp",
        0xE014 => "ArrowRight",
        0xE015 => "ArrowDown",
        0xE016 => "Insert",
        0xE017 => "Delete",
        0xE031 => "F1",
        0xE032 => "F2",
        0xE033 => "F3",
        0xE034 => "F4",
        0xE035 => "F5",
        0xE036 => "F6",
        0xE037 => "F7",
        0xE038 => "F8",
        0xE039 => "F9",
        0xE03A => "F10",
        0xE03B => "F11",
        0xE03C => "F12",
        0xE03D => "Meta",
        else => null,
    };
}

/// Map modifier key name to CDP modifier bit (`MOD_ALT` / `MOD_CTRL` / `MOD_META` / `MOD_SHIFT`).
pub fn modifierBitForKey(keyName: string): u8 {
    if (std.mem.eql(u8, keyName, "Alt") || std.mem.eql(u8, keyName, "AltLeft") || std.mem.eql(u8, keyName, "AltRight")) return MOD_ALT;
    if (std.mem.eql(u8, keyName, "Control") || std.mem.eql(u8, keyName, "ControlLeft") || std.mem.eql(u8, keyName, "ControlRight")) return MOD_CTRL;
    if (std.mem.eql(u8, keyName, "Meta") || std.mem.eql(u8, keyName, "MetaLeft") || std.mem.eql(u8, keyName, "MetaRight")) return MOD_META;
    if (std.mem.eql(u8, keyName, "Shift") || std.mem.eql(u8, keyName, "ShiftLeft") || std.mem.eql(u8, keyName, "ShiftRight")) return MOD_SHIFT;
    return 0;
}
