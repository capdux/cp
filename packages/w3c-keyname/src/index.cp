// Source: npm/w3c-keyname@2.2.8 (https://github.com/marijnh/w3c-keyname, MIT) | Upstream LOC: 119 -> CP LOC: 130 (109.2%)

const std = @import("std");

pub struct KeyEvent {
    pub key: []const u8 = "",
    pub keyCode: u16 = 0,
    pub shiftKey: bool = false,
    pub ctrlKey: bool = false,
    pub altKey: bool = false,
    pub metaKey: bool = false,
}

pub struct PlatformFlags {
    pub mac: bool = false,
    pub ie: bool = false,
}

struct CodeEntry {
    code: u8,
    name: []const u8,
}

const DIGITS: [10][]const u8 = ["0", "1", "2", "3", "4", "5", "6", "7", "8", "9"];
const FKEYS: [24][]const u8 = [
    "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8",
    "F9", "F10", "F11", "F12", "F13", "F14", "F15", "F16",
    "F17", "F18", "F19", "F20", "F21", "F22", "F23", "F24",
];
const LOWER_ALPHA: [26][]const u8 = [
    "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m",
    "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z",
];
const UPPER_ALPHA: [26][]const u8 = [
    "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
    "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
];

const BASE_ENTRIES: [52]CodeEntry = [
    CodeEntry { code: 8, name: "Backspace" }, CodeEntry { code: 9, name: "Tab" }, CodeEntry { code: 10, name: "Enter" },
    CodeEntry { code: 12, name: "NumLock" }, CodeEntry { code: 13, name: "Enter" }, CodeEntry { code: 16, name: "Shift" },
    CodeEntry { code: 17, name: "Control" }, CodeEntry { code: 18, name: "Alt" }, CodeEntry { code: 20, name: "CapsLock" },
    CodeEntry { code: 27, name: "Escape" }, CodeEntry { code: 32, name: " " }, CodeEntry { code: 33, name: "PageUp" },
    CodeEntry { code: 34, name: "PageDown" }, CodeEntry { code: 35, name: "End" }, CodeEntry { code: 36, name: "Home" },
    CodeEntry { code: 37, name: "ArrowLeft" }, CodeEntry { code: 38, name: "ArrowUp" }, CodeEntry { code: 39, name: "ArrowRight" },
    CodeEntry { code: 40, name: "ArrowDown" }, CodeEntry { code: 44, name: "PrintScreen" }, CodeEntry { code: 45, name: "Insert" },
    CodeEntry { code: 46, name: "Delete" }, CodeEntry { code: 59, name: ";" }, CodeEntry { code: 61, name: "=" },
    CodeEntry { code: 91, name: "Meta" }, CodeEntry { code: 92, name: "Meta" }, CodeEntry { code: 106, name: "*" },
    CodeEntry { code: 107, name: "+" }, CodeEntry { code: 108, name: "," }, CodeEntry { code: 109, name: "-" },
    CodeEntry { code: 110, name: "." }, CodeEntry { code: 111, name: "/" }, CodeEntry { code: 144, name: "NumLock" },
    CodeEntry { code: 145, name: "ScrollLock" }, CodeEntry { code: 160, name: "Shift" }, CodeEntry { code: 161, name: "Shift" },
    CodeEntry { code: 162, name: "Control" }, CodeEntry { code: 163, name: "Control" }, CodeEntry { code: 164, name: "Alt" },
    CodeEntry { code: 165, name: "Alt" }, CodeEntry { code: 173, name: "-" }, CodeEntry { code: 186, name: ";" },
    CodeEntry { code: 187, name: "=" }, CodeEntry { code: 188, name: "," }, CodeEntry { code: 189, name: "-" },
    CodeEntry { code: 190, name: "." }, CodeEntry { code: 191, name: "/" }, CodeEntry { code: 192, name: "`" },
    CodeEntry { code: 219, name: "[" }, CodeEntry { code: 220, name: "\\" }, CodeEntry { code: 221, name: "]" },
    CodeEntry { code: 222, name: "'" },
];

const SHIFT_ENTRIES: [24]CodeEntry = [
    CodeEntry { code: 48, name: ")" }, CodeEntry { code: 49, name: "!" }, CodeEntry { code: 50, name: "@" },
    CodeEntry { code: 51, name: "#" }, CodeEntry { code: 52, name: "$" }, CodeEntry { code: 53, name: "%" },
    CodeEntry { code: 54, name: "^" }, CodeEntry { code: 55, name: "&" }, CodeEntry { code: 56, name: "*" },
    CodeEntry { code: 57, name: "(" }, CodeEntry { code: 59, name: ":" }, CodeEntry { code: 61, name: "+" },
    CodeEntry { code: 173, name: "_" }, CodeEntry { code: 186, name: ":" }, CodeEntry { code: 187, name: "+" },
    CodeEntry { code: 188, name: "<" }, CodeEntry { code: 189, name: "_" }, CodeEntry { code: 190, name: ">" },
    CodeEntry { code: 191, name: "?" }, CodeEntry { code: 192, name: "~" }, CodeEntry { code: 219, name: "{" },
    CodeEntry { code: 220, name: "|" }, CodeEntry { code: 221, name: "}" }, CodeEntry { code: 222, name: "\"" },
];

fn buildBaseTable() -> [256]([]const u8)? {
    @setEvalBranchQuota(20000);
    let table: [256]([]const u8)? = [null; 256];
    for (e of BASE_ENTRIES) table[e.code] = e.name;
    let i: usize = 0;
    while (i < 10) : (i += 1) { table[48 + i] = DIGITS[i]; table[96 + i] = DIGITS[i]; }
    let f: usize = 0;
    while (f < 24) : (f += 1) table[112 + f] = FKEYS[f];
    let a: usize = 0;
    while (a < 26) : (a += 1) table[65 + a] = LOWER_ALPHA[a];
    return table;
}

fn buildShiftTable() -> [256]([]const u8)? {
    @setEvalBranchQuota(20000);
    let table = buildBaseTable();
    for (e of SHIFT_ENTRIES) table[e.code] = e.name;
    let a: usize = 0;
    while (a < 26) : (a += 1) table[65 + a] = UPPER_ALPHA[a];
    return table;
}

pub const base: [256]([]const u8)? = buildBaseTable();
pub const shift: [256]([]const u8)? = buildShiftTable();

pub fn baseKeyName(code: u16) -> ([]const u8)? {
    return if (code < 256) base[code as usize] else null;
}

pub fn shiftKeyName(code: u16) -> ([]const u8)? {
    return if (code < 256) shift[code as usize] else null;
}

pub fn keyNameWithPlatform(event: KeyEvent, platform: PlatformFlags) -> []const u8 {
    const ignoreKey =
        (platform.mac && event.metaKey && event.shiftKey && !event.ctrlKey && !event.altKey) ||
        (platform.ie && event.shiftKey && event.key.len == 1) ||
        std.mem.eql(u8, event.key, "Unidentified");

    let name: []const u8 = "Unidentified";
    if (!ignoreKey && event.key.len > 0) {
        name = event.key;
    } else if (found := if (event.shiftKey) shiftKeyName(event.keyCode) else baseKeyName(event.keyCode)) {
        name = found;
    } else if (event.key.len > 0) {
        name = event.key;
    }

    if (std.mem.eql(u8, name, "Esc")) return "Escape";
    if (std.mem.eql(u8, name, "Del")) return "Delete";
    if (std.mem.eql(u8, name, "Left")) return "ArrowLeft";
    if (std.mem.eql(u8, name, "Up")) return "ArrowUp";
    if (std.mem.eql(u8, name, "Right")) return "ArrowRight";
    if (std.mem.eql(u8, name, "Down")) return "ArrowDown";
    return name;
}

pub fn keyName(event: KeyEvent) -> []const u8 {
    return keyNameWithPlatform(event, PlatformFlags {});
}
