// KaTeX Symbols Unified Lookup
// Ported from src/symbols.ts
const std = @import("std");
import { Mode } from "./types.cp";
import { SymbolFont, SymbolGroup, SymbolEntry, lookupMathSymbol } from "./symbolsDataMath.cp";
import { lookupTextSymbol } from "./symbolsDataText.cp";

pub const EXTRA_LATIN: []const u8 = "\xc3\x90\xc3\x9e\xc3\xbe";

pub struct SymbolInfo {
    name: []const u8,
    font: SymbolFont,
    group: SymbolGroup,
    replace: []const u8,

    pub fn isAtom(): bool {
        return switch (_.group) {
            .bin, .close, .inner, .open, .punct, .rel => true,
            else => false,
        };
    }

    pub fn domClass(): []const u8 {
        return switch (_.group) {
            .bin => "mbin",
            .close => "mclose",
            .inner => "minner",
            .open => "mopen",
            .punct => "mpunct",
            .rel => "mrel",
            .op_token => "mop",
            .spacing => "mspace",
            .accent_token, .mathord, .textord => "mord",
        };
    }

    pub fn displayText(): []const u8 {
        if (_.replace.len > 0) return _.replace;
        return _.name;
    }
}

pub fn getSymbol(mode: Mode, name: []const u8): SymbolInfo? {
    if (mode == .math) {
        if (entry := lookupMathSymbol(name)) {
            return SymbolInfo{
                name: entry.name,
                font: entry.font,
                group: entry.group,
                replace: entry.replace,
            };
        }
        return null;
    } else {
        if (entry := lookupTextSymbol(name)) {
            return SymbolInfo{
                name: entry.name,
                font: switch (entry.font) {
                    .main => .main,
                    .ams => .ams,
                },
                group: switch (entry.group) {
                    .accent_token => .accent_token,
                    .bin => .bin,
                    .close => .close,
                    .inner => .inner,
                    .mathord => .mathord,
                    .op_token => .op_token,
                    .open => .open,
                    .punct => .punct,
                    .rel => .rel,
                    .spacing => .spacing,
                    .textord => .textord,
                },
                replace: entry.replace,
            };
        }
        return null;
    }
}

pub fn hasSymbol(mode: Mode, name: []const u8): bool {
    return getSymbol(mode, name) != null;
}

pub fn isMathSymbol(name: []const u8): bool {
    return lookupMathSymbol(name) != null;
}

pub fn isTextSymbol(name: []const u8): bool {
    return lookupTextSymbol(name) != null;
}
