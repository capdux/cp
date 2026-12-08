// KaTeX Built-in Macros & Macro Definitions
// Ported from src/defineMacro.ts and src/macros.ts
const std = @import("std");
import { Token } from "./token.cp";
import { lookupBuiltinStringMacro } from "./macrosData.cp";

pub enum BuiltinSpecialMacro {
    none,
    noexpand,
    expandafter,
    firstoftwo,
    secondoftwo,
    ifnextchar,
    text_or_math,
    char_cmd,
    new_command,
    renew_command,
    provide_command,
    check_command,
    global_def,
    local_def,
    let_cmd,
    futurelet_cmd,
    global_prefix,
    long_prefix,
    relax_cmd,
    latex_logo,
    tex_logo,
    katex_logo,
    operatorname_star,
    braket,
    set_macro,
}

pub enum MacroValueKind {
    string_expansion,
    token_expansion,
    special_builtin,
    unexpandable,
}

pub struct MacroExpansion {
    tokens: []Token = &EMPTY_TOKENS,
    numArgs: usize = 0,
    unexpandable: bool = false,
    delimiters: []const []const u8 = &EMPTY_DELIMS,
}

const EMPTY_TOKENS: [0]Token = [];
const EMPTY_DELIMS: [0][]const u8 = [];

pub struct MacroDefinition {
    kind: MacroValueKind = .string_expansion,
    text: []const u8 = "",
    tokens: []const Token = &EMPTY_TOKENS,
    numArgs: usize = 0,
    special: BuiltinSpecialMacro = .none,
    unexpandable: bool = false,

    pub static fn fromString(s: []const u8): MacroDefinition {
        return MacroDefinition{
            kind: .string_expansion,
            text: s,
            numArgs: countMacroArgs(s),
        };
    }

    pub static fn fromSpecial(sp: BuiltinSpecialMacro): MacroDefinition {
        return MacroDefinition{
            kind: .special_builtin,
            special: sp,
        };
    }

    pub static fn fromTokens(toks: []const Token, numArgs: usize, unexpandable: bool): MacroDefinition {
        return MacroDefinition{
            kind: if (unexpandable) .unexpandable else .token_expansion,
            tokens: toks,
            numArgs: numArgs,
            unexpandable: unexpandable,
        };
    }
}

/// Count the highest parameter index #1..#9 appearing in a macro body string.
pub fn countMacroArgs(body: []const u8): usize {
    let maxArg: usize = 0;
    let i: usize = 0;
    while (i + 1 < body.len) {
        if (body[i] == '#') {
            const nxt = body[i + 1];
            if (nxt == '#') {
                // Escaped ##
                i += 2;
                continue;
            }
            if (nxt >= '1' && nxt <= '9') {
                const n: usize = @intCast(nxt - '0');
                if (n > maxArg) maxArg = n;
            }
        }
        i += 1;
    }
    return maxArg;
}

pub fn lookupSpecialMacro(name: []const u8): BuiltinSpecialMacro {
    if (std.mem.eql(u8, name, "\\noexpand")) return .noexpand;
    if (std.mem.eql(u8, name, "\\expandafter")) return .expandafter;
    if (std.mem.eql(u8, name, "\\@firstoftwo")) return .firstoftwo;
    if (std.mem.eql(u8, name, "\\@secondoftwo")) return .secondoftwo;
    if (std.mem.eql(u8, name, "\\@ifnextchar")) return .ifnextchar;
    if (std.mem.eql(u8, name, "\\TextOrMath")) return .text_or_math;
    if (std.mem.eql(u8, name, "\\char")) return .char_cmd;
    if (std.mem.eql(u8, name, "\\newcommand")) return .new_command;
    if (std.mem.eql(u8, name, "\\renewcommand")) return .renew_command;
    if (std.mem.eql(u8, name, "\\providecommand")) return .provide_command;
    if (std.mem.eql(u8, name, "\\@ifdefinable")) return .check_command;
    if (std.mem.eql(u8, name, "\\gdef")) return .global_def;
    if (std.mem.eql(u8, name, "\\def")) return .local_def;
    if (std.mem.eql(u8, name, "\\edef")) return .local_def;
    if (std.mem.eql(u8, name, "\\xdef")) return .global_def;
    if (std.mem.eql(u8, name, "\\let")) return .let_cmd;
    if (std.mem.eql(u8, name, "\\futurelet")) return .futurelet_cmd;
    if (std.mem.eql(u8, name, "\\global")) return .global_prefix;
    if (std.mem.eql(u8, name, "\\long")) return .long_prefix;
    if (std.mem.eql(u8, name, "\\LaTeX")) return .latex_logo;
    if (std.mem.eql(u8, name, "\\TeX")) return .tex_logo;
    if (std.mem.eql(u8, name, "\\KaTeX")) return .katex_logo;
    if (std.mem.eql(u8, name, "\\bra@ket")) return .braket;
    if (std.mem.eql(u8, name, "\\bra@set")) return .set_macro;
    return .none;
}

pub fn lookupBuiltinMacro(name: []const u8): MacroDefinition? {
    const sp = lookupSpecialMacro(name);
    if (sp != .none) {
        return MacroDefinition.fromSpecial(sp);
    }
    if (exp := lookupBuiltinStringMacro(name)) {
        return MacroDefinition.fromString(exp);
    }
    // Additional commonly used TeX/LaTeX macros
    if (std.mem.eql(u8, name, "\\@ifstar")) {
        return MacroDefinition.fromString("\\@ifnextchar *{\\@firstoftwo{#1}}");
    }
    if (std.mem.eql(u8, name, "\\bmod")) {
        return MacroDefinition.fromString("\\mathchoice{\\mskip1mu}{\\mskip1mu}{\\mskip5mu}{\\mskip5mu}\\mathbin{\\rm mod}\\mathchoice{\\mskip1mu}{\\mskip1mu}{\\mskip5mu}{\\mskip5mu}");
    }
    if (std.mem.eql(u8, name, "\\pod")) {
        return MacroDefinition.fromString("\\allowbreak\\mkern18mu(#1)");
    }
    if (std.mem.eql(u8, name, "\\pmod")) {
        return MacroDefinition.fromString("\\pod{{\\rm mod}\\mkern6mu#1}");
    }
    if (std.mem.eql(u8, name, "\\mod")) {
        return MacroDefinition.fromString("\\allowbreak\\mkern18mu{\\rm mod}\\,\\,#1");
    }
    if (std.mem.eql(u8, name, "\\iff")) {
        return MacroDefinition.fromString("\\;\\Longleftrightarrow\\;");
    }
    if (std.mem.eql(u8, name, "\\implies")) {
        return MacroDefinition.fromString("\\;\\Longrightarrow\\;");
    }
    if (std.mem.eql(u8, name, "\\impliedby")) {
        return MacroDefinition.fromString("\\;\\Longleftarrow\\;");
    }
    if (std.mem.eql(u8, name, "\\dots")) {
        return MacroDefinition.fromString("\\ldots");
    }
    if (std.mem.eql(u8, name, "\\dotsb")) {
        return MacroDefinition.fromString("\\cdots");
    }
    if (std.mem.eql(u8, name, "\\dotsc")) {
        return MacroDefinition.fromString("\\ldots");
    }
    if (std.mem.eql(u8, name, "\\dotsi")) {
        return MacroDefinition.fromString("\\cdots");
    }
    if (std.mem.eql(u8, name, "\\dotsm")) {
        return MacroDefinition.fromString("\\cdots");
    }
    if (std.mem.eql(u8, name, "\\dotso")) {
        return MacroDefinition.fromString("\\ldots");
    }
    return null;
}

pub fn isBuiltinMacro(name: []const u8): bool {
    return lookupBuiltinMacro(name) != null;
}
