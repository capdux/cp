// packages/chromium-bidi/src/keyboard_full_tables.cp
// Complete W3C WebDriver `USKeyboardLayout.js` + `keyUtils.js` full 105-key table,
// numpad keys, shifted character table, and CDP key-event text/code/location resolvers.

const std = @import("std");
import { KeyDefinition } from "./keyboard_us_layout.cp";

/// Full 100+ entry US keyboard layout table matching `USKeyboardLayout.js`.
pub const US_KEYBOARD_TABLE: [104]KeyDefinition = [
    // Row 0: Escape & Function keys
    KeyDefinition{ key: "Escape", code: "Escape", keyCode: 27 },
    KeyDefinition{ key: "F1", code: "F1", keyCode: 112 },
    KeyDefinition{ key: "F2", code: "F2", keyCode: 113 },
    KeyDefinition{ key: "F3", code: "F3", keyCode: 114 },
    KeyDefinition{ key: "F4", code: "F4", keyCode: 115 },
    KeyDefinition{ key: "F5", code: "F5", keyCode: 116 },
    KeyDefinition{ key: "F6", code: "F6", keyCode: 117 },
    KeyDefinition{ key: "F7", code: "F7", keyCode: 118 },
    KeyDefinition{ key: "F8", code: "F8", keyCode: 119 },
    KeyDefinition{ key: "F9", code: "F9", keyCode: 120 },
    KeyDefinition{ key: "F10", code: "F10", keyCode: 121 },
    KeyDefinition{ key: "F11", code: "F11", keyCode: 122 },
    KeyDefinition{ key: "F12", code: "F12", keyCode: 123 },
    // Row 1: Number row
    KeyDefinition{ key: "`", code: "Backquote", keyCode: 192, shiftKey: "~" },
    KeyDefinition{ key: "1", code: "Digit1", keyCode: 49, shiftKey: "!" },
    KeyDefinition{ key: "2", code: "Digit2", keyCode: 50, shiftKey: "@" },
    KeyDefinition{ key: "3", code: "Digit3", keyCode: 51, shiftKey: "#" },
    KeyDefinition{ key: "4", code: "Digit4", keyCode: 52, shiftKey: "$" },
    KeyDefinition{ key: "5", code: "Digit5", keyCode: 53, shiftKey: "%" },
    KeyDefinition{ key: "6", code: "Digit6", keyCode: 54, shiftKey: "^" },
    KeyDefinition{ key: "7", code: "Digit7", keyCode: 55, shiftKey: "&" },
    KeyDefinition{ key: "8", code: "Digit8", keyCode: 56, shiftKey: "*" },
    KeyDefinition{ key: "9", code: "Digit9", keyCode: 57, shiftKey: "(" },
    KeyDefinition{ key: "0", code: "Digit0", keyCode: 48, shiftKey: ")" },
    KeyDefinition{ key: "-", code: "Minus", keyCode: 189, shiftKey: "_" },
    KeyDefinition{ key: "=", code: "Equal", keyCode: 187, shiftKey: "+" },
    KeyDefinition{ key: "Backspace", code: "Backspace", keyCode: 8 },
    // Row 2: QWERTY top row
    KeyDefinition{ key: "Tab", code: "Tab", keyCode: 9 },
    KeyDefinition{ key: "q", code: "KeyQ", keyCode: 81, shiftKey: "Q" },
    KeyDefinition{ key: "w", code: "KeyW", keyCode: 87, shiftKey: "W" },
    KeyDefinition{ key: "e", code: "KeyE", keyCode: 69, shiftKey: "E" },
    KeyDefinition{ key: "r", code: "KeyR", keyCode: 82, shiftKey: "R" },
    KeyDefinition{ key: "t", code: "KeyT", keyCode: 84, shiftKey: "T" },
    KeyDefinition{ key: "y", code: "KeyY", keyCode: 89, shiftKey: "Y" },
    KeyDefinition{ key: "u", code: "KeyU", keyCode: 85, shiftKey: "U" },
    KeyDefinition{ key: "i", code: "KeyI", keyCode: 73, shiftKey: "I" },
    KeyDefinition{ key: "o", code: "KeyO", keyCode: 79, shiftKey: "O" },
    KeyDefinition{ key: "p", code: "KeyP", keyCode: 80, shiftKey: "P" },
    KeyDefinition{ key: "[", code: "BracketLeft", keyCode: 219, shiftKey: "{" },
    KeyDefinition{ key: "]", code: "BracketRight", keyCode: 221, shiftKey: "}" },
    KeyDefinition{ key: "\\", code: "Backslash", keyCode: 220, shiftKey: "|" },
    // Row 3: Home row
    KeyDefinition{ key: "CapsLock", code: "CapsLock", keyCode: 20 },
    KeyDefinition{ key: "a", code: "KeyA", keyCode: 65, shiftKey: "A" },
    KeyDefinition{ key: "s", code: "KeyS", keyCode: 83, shiftKey: "S" },
    KeyDefinition{ key: "d", code: "KeyD", keyCode: 68, shiftKey: "D" },
    KeyDefinition{ key: "f", code: "KeyF", keyCode: 70, shiftKey: "F" },
    KeyDefinition{ key: "g", code: "KeyG", keyCode: 71, shiftKey: "G" },
    KeyDefinition{ key: "h", code: "KeyH", keyCode: 72, shiftKey: "H" },
    KeyDefinition{ key: "j", code: "KeyJ", keyCode: 74, shiftKey: "J" },
    KeyDefinition{ key: "k", code: "KeyK", keyCode: 75, shiftKey: "K" },
    KeyDefinition{ key: "l", code: "KeyL", keyCode: 76, shiftKey: "L" },
    KeyDefinition{ key: ";", code: "Semicolon", keyCode: 186, shiftKey: ":" },
    KeyDefinition{ key: "'", code: "Quote", keyCode: 222, shiftKey: "\"" },
    KeyDefinition{ key: "Enter", code: "Enter", keyCode: 13 },
    // Row 4: Bottom alpha row
    KeyDefinition{ key: "Shift", code: "ShiftLeft", keyCode: 16, location: 1, isModifier: true },
    KeyDefinition{ key: "z", code: "KeyZ", keyCode: 90, shiftKey: "Z" },
    KeyDefinition{ key: "x", code: "KeyX", keyCode: 88, shiftKey: "X" },
    KeyDefinition{ key: "c", code: "KeyC", keyCode: 67, shiftKey: "C" },
    KeyDefinition{ key: "v", code: "KeyV", keyCode: 86, shiftKey: "V" },
    KeyDefinition{ key: "b", code: "KeyB", keyCode: 66, shiftKey: "B" },
    KeyDefinition{ key: "n", code: "KeyN", keyCode: 78, shiftKey: "N" },
    KeyDefinition{ key: "m", code: "KeyM", keyCode: 77, shiftKey: "M" },
    KeyDefinition{ key: ",", code: "Comma", keyCode: 188, shiftKey: "<" },
    KeyDefinition{ key: ".", code: "Period", keyCode: 190, shiftKey: ">" },
    KeyDefinition{ key: "/", code: "Slash", keyCode: 191, shiftKey: "?" },
    KeyDefinition{ key: "Shift", code: "ShiftRight", keyCode: 16, location: 2, isModifier: true },
    // Row 5: Modifiers & Space
    KeyDefinition{ key: "Control", code: "ControlLeft", keyCode: 17, location: 1, isModifier: true },
    KeyDefinition{ key: "Meta", code: "MetaLeft", keyCode: 91, location: 1, isModifier: true },
    KeyDefinition{ key: "Alt", code: "AltLeft", keyCode: 18, location: 1, isModifier: true },
    KeyDefinition{ key: " ", code: "Space", keyCode: 32 },
    KeyDefinition{ key: "Alt", code: "AltRight", keyCode: 18, location: 2, isModifier: true },
    KeyDefinition{ key: "Meta", code: "MetaRight", keyCode: 92, location: 2, isModifier: true },
    KeyDefinition{ key: "ContextMenu", code: "ContextMenu", keyCode: 93 },
    KeyDefinition{ key: "Control", code: "ControlRight", keyCode: 17, location: 2, isModifier: true },
    // Navigation cluster
    KeyDefinition{ key: "PrintScreen", code: "PrintScreen", keyCode: 44 },
    KeyDefinition{ key: "ScrollLock", code: "ScrollLock", keyCode: 145 },
    KeyDefinition{ key: "Pause", code: "Pause", keyCode: 19 },
    KeyDefinition{ key: "Insert", code: "Insert", keyCode: 45 },
    KeyDefinition{ key: "Home", code: "Home", keyCode: 36 },
    KeyDefinition{ key: "PageUp", code: "PageUp", keyCode: 33 },
    KeyDefinition{ key: "Delete", code: "Delete", keyCode: 46 },
    KeyDefinition{ key: "End", code: "End", keyCode: 35 },
    KeyDefinition{ key: "PageDown", code: "PageDown", keyCode: 34 },
    KeyDefinition{ key: "ArrowUp", code: "ArrowUp", keyCode: 38 },
    KeyDefinition{ key: "ArrowDown", code: "ArrowDown", keyCode: 40 },
    KeyDefinition{ key: "ArrowLeft", code: "ArrowLeft", keyCode: 37 },
    KeyDefinition{ key: "ArrowRight", code: "ArrowRight", keyCode: 39 },
    // Numpad cluster (location = 3)
    KeyDefinition{ key: "NumLock", code: "NumLock", keyCode: 144, location: 3 },
    KeyDefinition{ key: "0", code: "Numpad0", keyCode: 96, location: 3 },
    KeyDefinition{ key: "1", code: "Numpad1", keyCode: 97, location: 3 },
    KeyDefinition{ key: "2", code: "Numpad2", keyCode: 98, location: 3 },
    KeyDefinition{ key: "3", code: "Numpad3", keyCode: 99, location: 3 },
    KeyDefinition{ key: "4", code: "Numpad4", keyCode: 100, location: 3 },
    KeyDefinition{ key: "5", code: "Numpad5", keyCode: 101, location: 3 },
    KeyDefinition{ key: "6", code: "Numpad6", keyCode: 102, location: 3 },
    KeyDefinition{ key: "7", code: "Numpad7", keyCode: 103, location: 3 },
    KeyDefinition{ key: "8", code: "Numpad8", keyCode: 104, location: 3 },
    KeyDefinition{ key: "9", code: "Numpad9", keyCode: 105, location: 3 },
    KeyDefinition{ key: "*", code: "NumpadMultiply", keyCode: 106, location: 3 },
    KeyDefinition{ key: "+", code: "NumpadAdd", keyCode: 107, location: 3 },
    KeyDefinition{ key: "-", code: "NumpadSubtract", keyCode: 109, location: 3 },
    KeyDefinition{ key: ".", code: "NumpadDecimal", keyCode: 110, location: 3 },
    KeyDefinition{ key: "/", code: "NumpadDivide", keyCode: 111, location: 3 },
    KeyDefinition{ key: "Enter", code: "NumpadEnter", keyCode: 13, location: 3 },
];

/// Find key definition by DOM `KeyboardEvent.code` (e.g. `"KeyA"`, `"Numpad7"`, `"ShiftRight"`).
pub fn findKeyByCode(code: string): KeyDefinition? {
    let i: usize = 0;
    while (i < US_KEYBOARD_TABLE.len) {
        if (std.mem.eql(u8, US_KEYBOARD_TABLE[i].code, code)) return US_KEYBOARD_TABLE[i];
        i += 1;
    }
    return null;
}

/// Find key definition by character or shifted character (`"!"` -> `Digit1`).
pub fn findKeyByChar(chStr: string): KeyDefinition? {
    let i: usize = 0;
    while (i < US_KEYBOARD_TABLE.len) {
        const k = US_KEYBOARD_TABLE[i];
        if (k.location != 3 && (std.mem.eql(u8, k.key, chStr) || (k.shiftKey.len > 0 && std.mem.eql(u8, k.shiftKey, chStr)))) {
            return k;
        }
        i += 1;
    }
    return null;
}

/// Check if a DOM `code` belongs to the numeric keypad (`location == 3`).
pub fn isNumpadCode(code: string): bool {
    return std.mem.startsWith(u8, code, "Numpad") || std.mem.eql(u8, code, "NumLock");
}

/// Resolve printable text emitted by pressing `def` with current `shiftActive` state.
pub fn resolveKeyText(def: KeyDefinition, shiftActive: bool): string {
    if (shiftActive && def.shiftKey.len > 0) return def.shiftKey;
    if (def.key.len == 1) return def.key;
    if (std.mem.eql(u8, def.key, "Enter")) return "\r";
    return "";
}
