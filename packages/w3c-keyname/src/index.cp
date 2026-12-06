// Source: npm/w3c-keyname@2.2.8 (https://github.com/marijnh/w3c-keyname, MIT) | Upstream LOC: 119 -> CP LOC: 241 (202.5%)

/// Keyboard event input matching DOM `KeyboardEvent` fields used by `w3c-keyname`.
pub struct KeyEvent {
    pub key: []const u8 = "",
    pub keyCode: u16 = 0,
    pub shiftKey: bool = false,
    pub ctrlKey: bool = false,
    pub altKey: bool = false,
    pub metaKey: bool = false,
}

/// Platform environment flags mirroring browser detection (`mac` and `ie`) in upstream `w3c-keyname`.
pub struct PlatformFlags {
    pub mac: bool = false,
    pub ie: bool = false,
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

fn buildBaseTable() -> [256]([]const u8)? {
    @setEvalBranchQuota(20000);
    let table: [256]([]const u8)? = [null; 256];

    table[8] = "Backspace";
    table[9] = "Tab";
    table[10] = "Enter";
    table[12] = "NumLock";
    table[13] = "Enter";
    table[16] = "Shift";
    table[17] = "Control";
    table[18] = "Alt";
    table[20] = "CapsLock";
    table[27] = "Escape";
    table[32] = " ";
    table[33] = "PageUp";
    table[34] = "PageDown";
    table[35] = "End";
    table[36] = "Home";
    table[37] = "ArrowLeft";
    table[38] = "ArrowUp";
    table[39] = "ArrowRight";
    table[40] = "ArrowDown";
    table[44] = "PrintScreen";
    table[45] = "Insert";
    table[46] = "Delete";
    table[59] = ";";
    table[61] = "=";
    table[91] = "Meta";
    table[92] = "Meta";
    table[106] = "*";
    table[107] = "+";
    table[108] = ",";
    table[109] = "-";
    table[110] = ".";
    table[111] = "/";
    table[144] = "NumLock";
    table[145] = "ScrollLock";
    table[160] = "Shift";
    table[161] = "Shift";
    table[162] = "Control";
    table[163] = "Control";
    table[164] = "Alt";
    table[165] = "Alt";
    table[173] = "-";
    table[186] = ";";
    table[187] = "=";
    table[188] = ",";
    table[189] = "-";
    table[190] = ".";
    table[191] = "/";
    table[192] = "`";
    table[219] = "[";
    table[220] = "\\";
    table[221] = "]";
    table[222] = "'";

    // Fill in the digit keys (top row 48..57 and numpad 96..105)
    let i: usize = 0;
    while (i < 10) {
        table[48 + i] = DIGITS[i];
        table[96 + i] = DIGITS[i];
        i += 1;
    }

    // The function keys (F1..F24 at 112..135)
    let f: usize = 0;
    while (f < 24) {
        table[112 + f] = FKEYS[f];
        f += 1;
    }

    // Alphabetic keys (65..90 => 'a'..'z')
    let a: usize = 0;
    while (a < 26) {
        table[65 + a] = LOWER_ALPHA[a];
        a += 1;
    }

    return table;
}

fn buildShiftTable() -> [256]([]const u8)? {
    @setEvalBranchQuota(20000);
    let table: [256]([]const u8)? = buildBaseTable();

    table[48] = ")";
    table[49] = "!";
    table[50] = "@";
    table[51] = "#";
    table[52] = "$";
    table[53] = "%";
    table[54] = "^";
    table[55] = "&";
    table[56] = "*";
    table[57] = "(";
    table[59] = ":";
    table[61] = "+";
    table[173] = "_";
    table[186] = ":";
    table[187] = "+";
    table[188] = "<";
    table[189] = "_";
    table[190] = ">";
    table[191] = "?";
    table[192] = "~";
    table[219] = "{";
    table[220] = "|";
    table[221] = "}";
    table[222] = "\"";

    // Alphabetic keys (65..90 => 'A'..'Z')
    let a: usize = 0;
    while (a < 26) {
        table[65 + a] = UPPER_ALPHA[a];
        a += 1;
    }

    return table;
}

/// Mapping from legacy `keyCode` values to W3C `KeyboardEvent.key` names without Shift held.
pub const base: [256]([]const u8)? = buildBaseTable();

/// Mapping from legacy `keyCode` values to W3C `KeyboardEvent.key` names with Shift held.
pub const shift: [256]([]const u8)? = buildShiftTable();

fn strEq(a: []const u8, b: []const u8) -> bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Looks up the unshifted W3C key name for a legacy `keyCode`, or `null` if unknown.
pub fn baseKeyName(code: u16) -> ([]const u8)? {
    if (code >= 256) {
        return null;
    }
    return base[code as usize];
}

/// Looks up the shifted W3C key name for a legacy `keyCode`, or `null` if unknown.
pub fn shiftKeyName(code: u16) -> ([]const u8)? {
    if (code >= 256) {
        return null;
    }
    return shift[code as usize];
}

/// Resolves a normalized W3C `KeyboardEvent.key` string from `event` using explicit `platform` flags.
///
/// Mirrors `w3c-keyname@2.2.8` including macOS Cmd+Shift handling, IE Shift handling,
/// and Microsoft Edge legacy key name normalization (`Esc`, `Del`, `Left`, `Up`, `Right`, `Down`).
pub fn keyNameWithPlatform(event: KeyEvent, platform: PlatformFlags) -> []const u8 {
    // On macOS, keys held with Shift and Cmd don't reflect the effect of Shift in `.key`.
    // On IE, shift effect is never included in `.key`.
    const ignoreKey =
        (platform.mac && event.metaKey && event.shiftKey && !event.ctrlKey && !event.altKey) ||
        (platform.ie && event.shiftKey && event.key.len == 1) ||
        strEq(event.key, "Unidentified");

    let name: []const u8 = "Unidentified";
    if (!ignoreKey && event.key.len > 0) {
        name = event.key;
    } else {
        const mapped = if (event.shiftKey) shiftKeyName(event.keyCode) else baseKeyName(event.keyCode);
        if (found := mapped) {
            name = found;
        } else if (event.key.len > 0) {
            name = event.key;
        }
    }

    // Edge sometimes produces wrong names (Issue #3)
    if (strEq(name, "Esc")) {
        return "Escape";
    }
    if (strEq(name, "Del")) {
        return "Delete";
    }
    // https://developer.microsoft.com/en-us/microsoft-edge/platform/issues/8860571/
    if (strEq(name, "Left")) {
        return "ArrowLeft";
    }
    if (strEq(name, "Up")) {
        return "ArrowUp";
    }
    if (strEq(name, "Right")) {
        return "ArrowRight";
    }
    if (strEq(name, "Down")) {
        return "ArrowDown";
    }
    return name;
}

/// Resolves a normalized W3C `KeyboardEvent.key` string from `event` using default platform flags.
pub fn keyName(event: KeyEvent) -> []const u8 {
    return keyNameWithPlatform(event, PlatformFlags {});
}
