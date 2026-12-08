// KaTeX Strict Mode Diagnostics & Error Catalog
// Ported from src/strict.ts
const std = @import("std");
import { StrictMode } from "./types.cp";
import { Settings } from "./settings.cp";

pub enum StrictErrorCode {
    unknownSymbol,
    unicodeTextInMathMode,
    mathVsTextUnits,
    commentAtEnd,
    htmlExtension,
    newLineInDisplayMode,
    unrecognized,

    pub fn toString(): []const u8 {
        return switch (_) {
            .unknownSymbol => "unknownSymbol",
            .unicodeTextInMathMode => "unicodeTextInMathMode",
            .mathVsTextUnits => "mathVsTextUnits",
            .commentAtEnd => "commentAtEnd",
            .htmlExtension => "htmlExtension",
            .newLineInDisplayMode => "newLineInDisplayMode",
            .unrecognized => "unrecognized",
        };
    }

    pub static fn fromString(s: []const u8): StrictErrorCode {
        if (std.mem.eql(u8, s, "unknownSymbol")) return .unknownSymbol;
        if (std.mem.eql(u8, s, "unicodeTextInMathMode")) return .unicodeTextInMathMode;
        if (std.mem.eql(u8, s, "mathVsTextUnits")) return .mathVsTextUnits;
        if (std.mem.eql(u8, s, "commentAtEnd")) return .commentAtEnd;
        if (std.mem.eql(u8, s, "htmlExtension")) return .htmlExtension;
        if (std.mem.eql(u8, s, "newLineInDisplayMode")) return .newLineInDisplayMode;
        return .unrecognized;
    }

    pub fn description(): []const u8 {
        return switch (_) {
            .unknownSymbol => "Unrecognized Unicode character or symbol in current mode",
            .unicodeTextInMathMode => "Latin-1/Unicode text character used directly in math mode",
            .mathVsTextUnits => "LaTeX-incompatible unit used for math vs text spacing",
            .commentAtEnd => "% comment has no terminating newline; LaTeX would swallow closing delimiter",
            .htmlExtension => "HTML extension command used (\\htmlId, \\htmlClass, \\htmlStyle, \\htmlData)",
            .newLineInDisplayMode => "In LaTeX, \\\\ or \\newline does nothing in display mode",
            .unrecognized => "LaTeX-incompatible input detected",
        };
    }
}

pub struct StrictWarning {
    code: StrictErrorCode,
    message: []const u8,
    position: usize? = null,
}

pub struct StrictReporter {
    allocator: std.mem.Allocator,
    mode: StrictMode,
    warnings: std.ArrayListUnmanaged(StrictWarning) = std.ArrayListUnmanaged(StrictWarning).empty,

    pub static fn init(allocator: std.mem.Allocator, mode: StrictMode): StrictReporter {
        return StrictReporter{
            allocator: allocator,
            mode: mode,
        };
    }

    pub static fn fromSettings(allocator: std.mem.Allocator, settings: Settings): StrictReporter {
        return StrictReporter.init(allocator, settings.strict);
    }

    pub fn deinit(*_) {
        _.warnings.deinit(_.allocator);
    }

    pub fn report(*_, code: StrictErrorCode, message: []const u8, position: usize?): !void {
        if (_.mode == .ignore) return;
        try _.warnings.append(_.allocator, StrictWarning{
            code: code,
            message: message,
            position: position,
        });
        if (_.mode == .err) {
            return error.StrictModeError;
        }
    }

    pub fn warningCount(): usize {
        return _.warnings.items.len;
    }

    pub fn hasWarnings(): bool {
        return _.warnings.items.len > 0;
    }

    pub fn clear(*_) {
        _.warnings.clearRetainingCapacity();
    }

    pub fn formatWarnings(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        for (w of _.warnings.items) {
            try out.appendSlice(allocator, "LaTeX-incompatible input and strict mode is set to '");
            try out.appendSlice(allocator, _.mode.toString());
            try out.appendSlice(allocator, "': ");
            try out.appendSlice(allocator, w.message);
            try out.appendSlice(allocator, " [");
            try out.appendSlice(allocator, w.code.toString());
            try out.appendSlice(allocator, "]\n");
        }
        return try out.toOwnedSlice(allocator);
    }
}

/// Check if an input TeX string ends with an unterminated `%` comment (strict: `commentAtEnd`).
pub fn hasUnterminatedComment(input: []const u8): bool {
    let i: usize = 0;
    let inComment = false;
    while (i < input.len) {
        const c = input[i];
        if (inComment) {
            if (c == '\n' || c == '\r') {
                inComment = false;
            }
        } else if (c == '\\') {
            i += 1; // skip escaped char like \%
        } else if (c == '%') {
            inComment = true;
        }
        i += 1;
    }
    return inComment;
}

/// Check if a math-mode unit is strictly compatible with `\kern` vs `\mkern`.
pub fn checkUnitStrict(isMathUnitCmd: bool, unit: []const u8): StrictErrorCode? {
    const isMu = std.mem.eql(u8, unit, "mu");
    if (isMathUnitCmd && !isMu) {
        return .mathVsTextUnits;
    }
    if (!isMathUnitCmd && isMu) {
        return .mathVsTextUnits;
    }
    return null;
}
