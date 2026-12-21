// KaTeX TeX Token Stream Analyzer, Brace/Delimiter Linter & Command Extractor
const std = @import("std");
import { Settings } from "./settings.cp";
import { Token } from "./token.cp";
import { Lexer } from "./lexer.cp";
import { isKnownFunction } from "./functionsRegistry.cp";
import { isMathSymbol, isTextSymbol } from "./symbols.cp";
import { isBuiltinMacro } from "./macros.cp";

pub struct TokenStats {
    totalTokens: usize = 0,
    controlSequences: usize = 0,
    openBraces: usize = 0,
    closeBraces: usize = 0,
    superscripts: usize = 0,
    subscripts: usize = 0,
    alignments: usize = 0,
    spaces: usize = 0,
    maxBraceDepth: usize = 0,
}

pub enum LintSeverity {
    warning,
    err,
}

pub struct LintIssue {
    severity: LintSeverity,
    message: []const u8,
    position: usize,
}

/// Tokenize an entire TeX string into a slice of Tokens (excluding EOF).
pub fn tokenizeAll(allocator: std.mem.Allocator, input: []const u8, settings: Settings): ![]Token {
    let lexer = Lexer.init(input, settings);
    let list = std.ArrayListUnmanaged(Token).empty;
    errdefer list.deinit(allocator);

    while (true) {
        const tok = try lexer.lex();
        if (tok.isEof()) break;
        try list.append(allocator, tok);
    }
    return try list.toOwnedSlice(allocator);
}

/// Compute token stream statistics for a TeX expression.
pub fn analyzeTokens(allocator: std.mem.Allocator, input: []const u8): !TokenStats {
    const tokens = try tokenizeAll(allocator, input, Settings.defaults());
    defer { unsafe { allocator.free(tokens); } }

    let stats = TokenStats{};
    let depth: usize = 0;

    for (tok of tokens) {
        stats.totalTokens += 1;
        if (tok.isControlSequence()) {
            stats.controlSequences += 1;
        } else if (tok.isOpenBrace()) {
            stats.openBraces += 1;
            depth += 1;
            if (depth > stats.maxBraceDepth) stats.maxBraceDepth = depth;
        } else if (tok.isCloseBrace()) {
            stats.closeBraces += 1;
            if (depth > 0) depth -= 1;
        } else if (tok.eqlText("^")) {
            stats.superscripts += 1;
        } else if (tok.eqlText("_")) {
            stats.subscripts += 1;
        } else if (tok.eqlText("&")) {
            stats.alignments += 1;
        } else if (tok.isSpace()) {
            stats.spaces += 1;
        }
    }

    return stats;
}

/// Lint a TeX expression for unbalanced braces, unmatched `\left`/`\right`, and unknown commands.
pub fn lintTex(allocator: std.mem.Allocator, input: []const u8): ![]LintIssue {
    const tokens = try tokenizeAll(allocator, input, Settings.defaults());
    defer { unsafe { allocator.free(tokens); } }

    let issues = std.ArrayListUnmanaged(LintIssue).empty;
    errdefer issues.deinit(allocator);

    let braceDepth: i64 = 0;
    let leftRightDepth: i64 = 0;
    let beginDepth: i64 = 0;

    for (tok of tokens) {
        const pos = if (l := tok.loc) l.start else 0;
        if (tok.isOpenBrace()) {
            braceDepth += 1;
        } else if (tok.isCloseBrace()) {
            braceDepth -= 1;
            if (braceDepth < 0) {
                try issues.append(allocator, LintIssue{
                    severity: .err,
                    message: "Extra closing brace '}'",
                    position: pos,
                });
                braceDepth = 0;
            }
        } else if (tok.eqlText("\\left")) {
            leftRightDepth += 1;
        } else if (tok.eqlText("\\right")) {
            leftRightDepth -= 1;
            if (leftRightDepth < 0) {
                try issues.append(allocator, LintIssue{
                    severity: .err,
                    message: "Unmatched \\right without \\left",
                    position: pos,
                });
                leftRightDepth = 0;
            }
        } else if (tok.eqlText("\\begin")) {
            beginDepth += 1;
        } else if (tok.eqlText("\\end")) {
            beginDepth -= 1;
            if (beginDepth < 0) {
                try issues.append(allocator, LintIssue{
                    severity: .err,
                    message: "Unmatched \\end without \\begin",
                    position: pos,
                });
                beginDepth = 0;
            }
        } else if (tok.isControlSequence()) {
            const name = tok.text;
            const known = isKnownFunction(name) ||
                isMathSymbol(name) ||
                isTextSymbol(name) ||
                isBuiltinMacro(name) ||
                std.mem.eql(u8, name, "\\limits") ||
                std.mem.eql(u8, name, "\\nolimits") ||
                std.mem.eql(u8, name, "\\hline") ||
                std.mem.eql(u8, name, "\\hdashline") ||
                std.mem.eql(u8, name, "\\begingroup") ||
                std.mem.eql(u8, name, "\\endgroup");
            if (!known) {
                try issues.append(allocator, LintIssue{
                    severity: .warning,
                    message: "Unknown control sequence",
                    position: pos,
                });
            }
        }
    }

    if (braceDepth > 0) {
        try issues.append(allocator, LintIssue{
            severity: .err,
            message: "Unclosed '{' brace",
            position: input.len,
        });
    }
    if (leftRightDepth > 0) {
        try issues.append(allocator, LintIssue{
            severity: .err,
            message: "Unclosed \\left delimiter",
            position: input.len,
        });
    }
    if (beginDepth > 0) {
        try issues.append(allocator, LintIssue{
            severity: .err,
            message: "Unclosed \\begin environment",
            position: input.len,
        });
    }

    return try issues.toOwnedSlice(allocator);
}

/// Extract all unique control sequence names used in a TeX expression.
pub fn extractControlSequences(allocator: std.mem.Allocator, input: []const u8): ![][]const u8 {
    const tokens = try tokenizeAll(allocator, input, Settings.defaults());
    defer { unsafe { allocator.free(tokens); } }

    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(allocator);

    for (tok of tokens) {
        if (!tok.isControlSequence()) continue;
        let seen = false;
        for (existing of out.items) {
            if (std.mem.eql(u8, existing, tok.text)) {
                seen = true;
                break;
            }
        }
        if (!seen) {
            try out.append(allocator, tok.text);
        }
    }

    return try out.toOwnedSlice(allocator);
}

/// Check whether braces `{...}` are strictly balanced in a TeX string.
pub fn hasBalancedBraces(allocator: std.mem.Allocator, input: []const u8): !bool {
    const tokens = try tokenizeAll(allocator, input, Settings.defaults());
    defer { unsafe { allocator.free(tokens); } }

    let depth: i64 = 0;
    for (tok of tokens) {
        if (tok.isOpenBrace()) {
            depth += 1;
        } else if (tok.isCloseBrace()) {
            depth -= 1;
            if (depth < 0) return false;
        }
    }
    return depth == 0;
}
