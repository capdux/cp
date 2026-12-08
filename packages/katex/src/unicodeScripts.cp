// KaTeX Unicode Script Families
// Ported from src/unicodeScripts.ts
const std = @import("std");

pub struct ScriptRange {
    name: []const u8,
    start: u32,
    end: u32,
}

pub const SCRIPT_RANGES: [10]ScriptRange = [
    ScriptRange{ name: "latin", start: 0x0100, end: 0x024F },
    ScriptRange{ name: "latin", start: 0x0300, end: 0x036F },
    ScriptRange{ name: "cyrillic", start: 0x0400, end: 0x04FF },
    ScriptRange{ name: "armenian", start: 0x0530, end: 0x058F },
    ScriptRange{ name: "brahmic", start: 0x0900, end: 0x109F },
    ScriptRange{ name: "georgian", start: 0x10A0, end: 0x10FF },
    ScriptRange{ name: "cjk", start: 0x3000, end: 0x30FF },
    ScriptRange{ name: "cjk", start: 0x4E00, end: 0x9FAF },
    ScriptRange{ name: "cjk", start: 0xFF00, end: 0xFF60 },
    ScriptRange{ name: "hangul", start: 0xAC00, end: 0xD7AF },
];

/// Given a Unicode codepoint, return the script family name or null.
pub fn scriptFromCodepoint(codepoint: u32): ([]const u8)? {
    for (r of SCRIPT_RANGES) {
        if (codepoint >= r.start && codepoint <= r.end) {
            return r.name;
        }
    }
    return null;
}

/// Return true if codepoint falls in a supported Unicode script block.
pub fn supportedCodepoint(codepoint: u32): bool {
    return scriptFromCodepoint(codepoint) != null;
}
