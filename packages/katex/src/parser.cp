// KaTeX TeX Recursive-Descent Parser
// Ported from src/Parser.ts and src/parseTree.ts
const std = @import("std");
import { Mode, StyleStr, AtomGroup, Measurement, ErrorCode } from "./types.cp";
import { Settings } from "./settings.cp";
import { SourceLocation } from "./sourceLocation.cp";
import { Token } from "./token.cp";
import { ParseErrorInfo } from "./parseError.cp";
import { MacroExpander } from "./macroExpander.cp";
import { NodePool, ParseNode, NodeType, ArrayRow, ColSpec, NO_NODE } from "./nodes.cp";
import { lookupFunction, FunctionSpec, FunctionHandler } from "./functionsRegistry.cp";
import { lookupEnvironment, EnvironmentSpec, parseColSpecString, generateDefaultCols } from "./environments.cp";
import { getSymbol } from "./symbols.cp";
import { lookupUnicodeAccentByCodepoint } from "./unicodeAccents.cp";
import { lookupUnicodeSupOrSub } from "./unicodeSupOrSub.cp";
import { lookupUnicodeSymbol } from "./unicodeSymbolsData.cp";
import { validUnit, parseMeasurement } from "./units.cp";
import { decodeUtf8At, encodeUtf8, isAsciiAlpha, isAsciiDigit, isHexDigit } from "./utils.cp";

pub const VALID_DELIMITERS: [42][]const u8 = [
    "(", ")", "[", "]", "\\{", "\\}", "|", "\\|", "\\vert", "\\Vert",
    "\\lvert", "\\rvert", "\\lVert", "\\rVert", "\\lfloor", "\\rfloor",
    "\\lceil", "\\rceil", "<", ">", "\\langle", "\\rangle", "\\lt", "\\gt",
    "/", "\\backslash", "\\uparrow", "\\downarrow", "\\updownarrow",
    "\\Uparrow", "\\Downarrow", "\\Updownarrow", ".",
    "\\lgroup", "\\rgroup", "\\lmoustache", "\\rmoustache",
    "\\lbrack", "\\rbrack", "\\lbrace", "\\rbrace", "\\ulcorner",
];

pub fn isValidDelimiter(delim: []const u8): bool {
    for (d of VALID_DELIMITERS) {
        if (std.mem.eql(u8, d, delim)) return true;
    }
    return std.mem.eql(u8, delim, "\\urcorner") ||
        std.mem.eql(u8, delim, "\\llcorner") ||
        std.mem.eql(u8, delim, "\\lrcorner");
}

pub const END_OF_EXPRESSION_TOKENS: [6][]const u8 = [
    "}",
    "\\endgroup",
    "\\end",
    "\\right",
    "&",
    "EOF",
];

pub fn isEndOfExpression(text: []const u8): bool {
    for (t of END_OF_EXPRESSION_TOKENS) {
        if (std.mem.eql(u8, t, text)) return true;
    }
    return false;
}

pub struct Parser {
    allocator: std.mem.Allocator,
    settings: Settings,
    mode: Mode,
    gullet: MacroExpander,
    pool: NodePool,
    nextToken: Token? = null,
    leftrightDepth: usize = 0,
    lastError: ParseErrorInfo? = null,

    pub static fn init(allocator: std.mem.Allocator, input: []const u8, settings: Settings): !Parser {
        return Parser{
            allocator: allocator,
            settings: settings,
            mode: .math,
            gullet: try MacroExpander.init(allocator, input, settings, .math),
            pool: NodePool.init(allocator),
            nextToken: null,
            leftrightDepth: 0,
            lastError: null,
        };
    }

    pub fn deinit(*_) {
        if (*errInfo := _.lastError) {
            errInfo.deinit(_.allocator);
        }
        _.gullet.deinit();
        _.pool.deinit();
    }

    pub fn fail(*_, code: ErrorCode, msg: []const u8, tok: Token?): anyerror {
        if (*prev := _.lastError) {
            prev.deinit(_.allocator);
        }
        _.lastError = ParseErrorInfo.fromToken(_.allocator, code, msg, tok) catch ParseErrorInfo.simple(code, msg);
        return switch (code) {
            .unexpected_token => error.UnexpectedToken,
            .expected_token => error.ExpectedToken,
            .undefined_control_sequence => error.UndefinedControlSequence,
            .extra_close_brace => error.ExtraCloseBrace,
            .missing_close_brace => error.MissingCloseBrace,
            .invalid_delimiter => error.InvalidDelimiter,
            .invalid_unit => error.InvalidUnit,
            .invalid_color => error.InvalidColor,
            .invalid_environment => error.InvalidEnvironment,
            .mismatched_environment => error.MismatchedEnvironment,
            .double_superscript => error.DoubleSuperscript,
            .double_subscript => error.DoubleSubscript,
            .max_expand_exceeded => error.TooManyExpansions,
            .strict_mode_error => error.StrictModeError,
            .untrusted_command => error.UntrustedCommand,
            else => error.ParseError,
        };
    }

    pub fn fetch(*_): !Token {
        if (_.nextToken == null) {
            _.nextToken = try _.gullet.expandNextToken();
        }
        return _.nextToken.?;
    }

    pub fn consume(*_) {
        _.nextToken = null;
    }

    pub fn switchMode(*_, newMode: Mode) {
        _.mode = newMode;
        _.gullet.switchMode(newMode);
    }

    pub fn consumeSpaces(*_): !void {
        while (true) {
            const tok = try _.fetch();
            if (tok.isSpace()) {
                _.consume();
            } else {
                break;
            }
        }
    }

    pub fn expect(*_, expected: []const u8, doConsume: bool): !void {
        const tok = try _.fetch();
        if (!tok.eqlText(expected)) {
            return _.fail(.expected_token, expected, tok);
        }
        if (doConsume) {
            _.consume();
        }
    }

    /// Top-level entry point: parse the entire TeX input into root ParseNode IDs.
    pub fn parse(*_): ![]u32 {
        if (!_.settings.globalGroup) {
            try _.gullet.beginGroup();
        }
        const expr = try _.parseExpression(false, null);
        try _.expect("EOF", true);
        if (!_.settings.globalGroup) {
            try _.gullet.endGroup();
        }
        return expr;
    }

    /// Parse a sequence of atoms until an end-of-expression or breakToken.
    pub fn parseExpression(*_, breakOnInfix: bool, breakOnTokenText: ([]const u8)?): ![]u32 {
        let body = std.ArrayListUnmanaged(u32).empty;
        errdefer body.deinit(_.allocator);

        while (true) {
            if (_.mode == .math) {
                try _.consumeSpaces();
            }
            const lex = try _.fetch();
            if (isEndOfExpression(lex.text)) {
                break;
            }
            if (brk := breakOnTokenText) {
                if (lex.eqlText(brk)) break;
            }
            if (breakOnInfix) {
                if (spec := lookupFunction(lex.text)) {
                    if (spec.infix) break;
                }
            }

            const atomId = try _.parseAtom(breakOnTokenText);
            if (atomId == NO_NODE) break;

            const atomNode = _.pool.get(atomId);
            if (atomNode.kind == .internal) {
                continue;
            }
            try body.append(_.allocator, atomId);
        }

        if (_.mode == .text) {
            return try body.toOwnedSlice(_.allocator);
        }

        return try _.handleInfixNodes(&body);
    }

    /// Rewrite infix operators (`\over`, `\choose`, `\atop`, `\brace`, `\brack`) into `.genfrac`.
    fn handleInfixNodes(*_, body: *std.ArrayListUnmanaged(u32)): ![]u32 {
        let infixIdx: usize? = null;
        let i: usize = 0;
        while (i < body.items.len) {
            const n = _.pool.get(body.items[i]);
            if (n.kind == .infix) {
                if (infixIdx != null) {
                    return _.fail(.unexpected_token, "only one infix operator per group", null);
                }
                infixIdx = i;
            }
            i += 1;
        }

        if (idx := infixIdx) {
            const infixNode = _.pool.get(body.items[idx]);
            const cmd = infixNode.text;
            const numerSlice = body.items[0..idx];
            const denomSlice = body.items[idx + 1 ..];

            const numerId = if (numerSlice.len == 1) numerSlice[0] else try _.pool.makeOrdgroup(_.mode, numerSlice, false);
            const denomId = if (denomSlice.len == 1) denomSlice[0] else try _.pool.makeOrdgroup(_.mode, denomSlice, false);

            let hasBar = true;
            let leftD: []const u8 = "";
            let rightD: []const u8 = "";
            if (std.mem.eql(u8, cmd, "\\over")) {
                hasBar = true;
            } else if (std.mem.eql(u8, cmd, "\\atop")) {
                hasBar = false;
            } else if (std.mem.eql(u8, cmd, "\\choose")) {
                hasBar = false;
                leftD = "(";
                rightD = ")";
            } else if (std.mem.eql(u8, cmd, "\\brace")) {
                hasBar = false;
                leftD = "\\{";
                rightD = "\\}";
            } else if (std.mem.eql(u8, cmd, "\\brack")) {
                hasBar = false;
                leftD = "[";
                rightD = "]";
            }

            const fracId = try _.pool.makeGenfrac(
                _.mode,
                numerId,
                denomId,
                hasBar,
                leftD,
                rightD,
                .text,
                false,
                false,
            );
            body.clearRetainingCapacity();
            try body.append(_.allocator, fracId);
        }

        return try body.toOwnedSlice(_.allocator);
    }

    /// Parse a single atom together with any attached superscripts, subscripts, primes, or \limits.
    pub fn parseAtom(*_, breakOnTokenText: ([]const u8)?): !u32 {
        const base = try _.parseGroup("atom", breakOnTokenText);
        if (_.mode == .text) {
            return base;
        }

        let superscript: u32 = NO_NODE;
        let subscript: u32 = NO_NODE;

        while (true) {
            try _.consumeSpaces();
            const lex = try _.fetch();

            if (lex.eqlText("\\limits") || lex.eqlText("\\nolimits")) {
                if (base != NO_NODE) {
                    let bn = _.pool.getMut(base);
                    if (bn.kind == .op || bn.kind == .operatorname) {
                        bn.limits = lex.eqlText("\\limits");
                        bn.alwaysHandleSupSub = true;
                    }
                }
                _.consume();
            } else if (lex.eqlText("^")) {
                if (superscript != NO_NODE) {
                    return _.fail(.double_superscript, "Double superscript", lex);
                }
                _.consume();
                superscript = try _.parseGroup("superscript", breakOnTokenText);
            } else if (lex.eqlText("_")) {
                if (subscript != NO_NODE) {
                    return _.fail(.double_subscript, "Double subscript", lex);
                }
                _.consume();
                subscript = try _.parseGroup("subscript", breakOnTokenText);
            } else if (lex.eqlText("'")) {
                if (superscript != NO_NODE) {
                    return _.fail(.double_superscript, "Double superscript", lex);
                }
                let primeChildren = std.ArrayListUnmanaged(u32).empty;
                defer primeChildren.deinit(_.allocator);
                while (true) {
                    const pTok = try _.fetch();
                    if (!pTok.eqlText("'")) break;
                    _.consume();
                    const pNode = try _.pool.makeTextOrd(.math, "\\prime", pTok.loc);
                    try primeChildren.append(_.allocator, pNode);
                }
                // Check if immediately followed by ^
                const afterPrime = try _.fetch();
                if (afterPrime.eqlText("^")) {
                    _.consume();
                    const extraSup = try _.parseGroup("superscript", breakOnTokenText);
                    if (extraSup != NO_NODE) {
                        try primeChildren.append(_.allocator, extraSup);
                    }
                }
                superscript = try _.pool.makeOrdgroup(.math, primeChildren.items, false);
            } else if (lex.text.len > 1 && lex.text[0] >= 0x80) {
                // Check Unicode superscript/subscript characters (e.g. x², a₁)
                const decoded = decodeUtf8At(lex.text, 0);
                if (uEntry := lookupUnicodeSupOrSub(decoded.codepoint)) {
                    _.consume();
                    const ordId = try _.pool.makeMathOrd(.math, uEntry.replacement, lex.loc);
                    if (uEntry.isSub) {
                        if (subscript != NO_NODE) {
                            return _.fail(.double_subscript, "Double subscript", lex);
                        }
                        subscript = ordId;
                    } else {
                        if (superscript != NO_NODE) {
                            return _.fail(.double_superscript, "Double superscript", lex);
                        }
                        superscript = ordId;
                    }
                } else {
                    break;
                }
            } else {
                break;
            }
        }

        if (superscript != NO_NODE || subscript != NO_NODE) {
            return try _.pool.makeSupSub(_.mode, base, superscript, subscript);
        }
        return base;
    }

    /// Parse a single group: braced `{...}`, `\begingroup...\endgroup`, function, or symbol.
    pub fn parseGroup(*_, name: []const u8, breakOnTokenText: ([]const u8)?): !u32 {
        * = name;
        const firstTok = try _.fetch();
        const text = firstTok.text;

        // Braced group `{ ... }` or `\begingroup ... \endgroup`
        if (firstTok.isOpenBrace() || firstTok.eqlText("\\begingroup")) {
            const isBegingroup = firstTok.eqlText("\\begingroup");
            const closeTok = if (isBegingroup) "\\endgroup" else "}";
            _.consume();
            try _.gullet.beginGroup();
            const expr = try _.parseExpression(false, closeTok);
            defer _.allocator.free(expr);
            try _.expect(closeTok, true);
            try _.gullet.endGroup();
            return try _.pool.makeOrdgroup(_.mode, expr, isBegingroup);
        }

        // Known TeX function
        if (spec := lookupFunction(text)) {
            return try _.parseFunction(firstTok, spec, breakOnTokenText);
        }

        // Otherwise, parse as a symbol
        return try _.parseSymbol();
    }

    /// Parse a single symbol token in current mode.
    pub fn parseSymbol(*_): !u32 {
        const nucleus = try _.fetch();
        const text = nucleus.text;

        if (nucleus.isEof()) {
            return NO_NODE;
        }

        // Handle ~ (non-breaking space)
        if (nucleus.eqlText("~")) {
            _.consume();
            return try _.pool.makeSpacing(_.mode, "~", nucleus.loc);
        }

        // Check symbol table
        if (sym := getSymbol(_.mode, text)) {
            _.consume();
            const outText = sym.displayText();
            return switch (sym.group) {
                .bin => try _.pool.makeAtom(_.mode, .bin, outText, nucleus.loc),
                .close => try _.pool.makeAtom(_.mode, .close, outText, nucleus.loc),
                .inner => try _.pool.makeAtom(_.mode, .inner, outText, nucleus.loc),
                .open => try _.pool.makeAtom(_.mode, .open, outText, nucleus.loc),
                .punct => try _.pool.makeAtom(_.mode, .punct, outText, nucleus.loc),
                .rel => try _.pool.makeAtom(_.mode, .rel, outText, nucleus.loc),
                .spacing => try _.pool.makeSpacing(_.mode, text, nucleus.loc),
                .mathord => try _.pool.makeMathOrd(_.mode, outText, nucleus.loc),
                .textord => try _.pool.makeTextOrd(_.mode, outText, nucleus.loc),
                .op_token => try _.pool.makeOp(_.mode, outText, false, true),
                .accent_token => try _.pool.makeTextOrd(_.mode, outText, nucleus.loc),
            };
        }

        // Check precomposed Unicode accented character (e.g. é -> e + combining acute)
        if (decomp := lookupUnicodeSymbol(text)) {
            _.consume();
            const baseDec = decodeUtf8At(decomp, 0);
            const baseSlice = decomp[0..baseDec.byteLen];
            let baseId = if (_.mode == .math)
                try _.pool.makeMathOrd(.math, baseSlice, nucleus.loc)
            else
                try _.pool.makeTextOrd(.text, baseSlice, nucleus.loc);

            let offset = baseDec.byteLen;
            while (offset < decomp.len) {
                const accDec = decodeUtf8At(decomp, offset);
                if (accEntry := lookupUnicodeAccentByCodepoint(accDec.codepoint)) {
                    const label = if (_.mode == .math) (accEntry.mathCmd orelse accEntry.textCmd) else accEntry.textCmd;
                    baseId = try _.pool.makeAccent(_.mode, label, baseId, false, true);
                }
                offset += accDec.byteLen;
            }
            return baseId;
        }

        // Unknown control sequence in math/text mode
        if (nucleus.isControlSequence()) {
            return _.fail(.undefined_control_sequence, text, nucleus);
        }

        // Raw non-ASCII / Unicode character (CJK, Cyrillic, etc.)
        _.consume();
        return try _.pool.makeTextOrd(_.mode, text, nucleus.loc);
    }

    /// Parse a color argument `{red}` or `{#ff0000}`.
    pub fn parseColorGroup(*_): ![]const u8 {
        const s = try _.parseStringGroup();
        const trimmed = std.mem.trim(u8, s, " \t\r\n");
        if (trimmed.len == 0) {
            return _.fail(.invalid_color, "Invalid color", null);
        }
        // If 3 or 6 hex digits without '#', prepend '#'
        if (trimmed.len == 3 || trimmed.len == 6) {
            let allHex = true;
            for (c of trimmed) {
                if (!isHexDigit(c)) {
                    allHex = false;
                    break;
                }
            }
            if (allHex) {
                let buf = try _.allocator.alloc(u8, trimmed.len + 1);
                buf[0] = '#';
                @memcpy(buf[1..], trimmed);
                const duped = try _.pool.dupeString(buf);
                _.allocator.free(buf);
                return duped;
            }
        }
        return trimmed;
    }

    /// Parse a size/measurement argument like `{1.5em}` or `0.5pt`.
    pub fn parseSizeGroup(*_): !Measurement {
        try _.consumeSpaces();
        const tok = try _.fetch();
        if (tok.isOpenBrace()) {
            const raw = try _.parseStringGroup();
            if (m := parseMeasurement(raw)) {
                return m;
            }
            return _.fail(.invalid_unit, raw, tok);
        }
        // Unbraced TeX dimension: optional sign, digits/dot, 2-char unit
        let buf = std.ArrayListUnmanaged(u8).empty;
        defer buf.deinit(_.allocator);
        while (true) {
            const t = try _.fetch();
            if (t.isEof() || t.isSpace() || t.isOpenBrace() || t.isCloseBrace() || t.isControlSequence()) {
                break;
            }
            try buf.appendSlice(_.allocator, t.text);
            _.consume();
            // Stop once we have a valid measurement (number + 2-char unit)
            if (buf.items.len >= 3) {
                if (m := parseMeasurement(buf.items)) {
                    return m;
                }
            }
            if (buf.items.len > 24) break;
        }
        if (m := parseMeasurement(buf.items)) {
            return m;
        }
        return _.fail(.invalid_unit, "Invalid size", tok);
    }

    /// Parse a braced string group `{...}` or single token as raw text.
    pub fn parseStringGroup(*_): ![]const u8 {
        try _.consumeSpaces();
        const tok = try _.fetch();
        if (tok.isOpenBrace()) {
            _.consume();
            let buf = std.ArrayListUnmanaged(u8).empty;
            defer buf.deinit(_.allocator);
            let depth: usize = 1;
            while (depth > 0) {
                const t = try _.fetch();
                if (t.isEof()) {
                    return _.fail(.missing_close_brace, "Expected '}'", t);
                }
                _.consume();
                if (t.isOpenBrace()) {
                    depth += 1;
                    try buf.appendSlice(_.allocator, t.text);
                } else if (t.isCloseBrace()) {
                    depth -= 1;
                    if (depth > 0) {
                        try buf.appendSlice(_.allocator, t.text);
                    }
                } else {
                    try buf.appendSlice(_.allocator, t.text);
                }
            }
            return try _.pool.dupeString(buf.items);
        } else {
            _.consume();
            return tok.text;
        }
    }

    /// Parse an optional `[...]` argument; returns NO_NODE if not present.
    pub fn parseOptionalGroup(*_, mode: Mode): !u32 {
        try _.consumeSpaces();
        const tok = try _.fetch();
        if (!tok.eqlText("[")) {
            return NO_NODE;
        }
        _.consume();
        const savedMode = _.mode;
        _.switchMode(mode);
        const expr = try _.parseExpression(false, "]");
        defer _.allocator.free(expr);
        try _.expect("]", true);
        _.switchMode(savedMode);
        return try _.pool.makeOrdgroup(mode, expr, false);
    }

    /// Parse an optional `[...]` raw string argument; returns null if not present.
    pub fn parseOptionalStringGroup(*_): !([]const u8)? {
        try _.consumeSpaces();
        const tok = try _.fetch();
        if (!tok.eqlText("[")) {
            return null;
        }
        _.consume();
        let buf = std.ArrayListUnmanaged(u8).empty;
        defer buf.deinit(_.allocator);
        while (true) {
            const t = try _.fetch();
            if (t.isEof() || t.eqlText("]")) {
                if (t.eqlText("]")) _.consume();
                break;
            }
            _.consume();
            try buf.appendSlice(_.allocator, t.text);
        }
        return try _.pool.dupeString(buf.items);
    }

    /// Parse a single delimiter token (for `\left`, `\right`, `\big`, `\genfrac`).
    pub fn parseDelimiter(*_): ![]const u8 {
        try _.consumeSpaces();
        const tok = try _.fetch();
        if (tok.isEof()) {
            return _.fail(.invalid_delimiter, "Unexpected end of input expecting delimiter", tok);
        }
        _.consume();
        if (isValidDelimiter(tok.text)) {
            return tok.text;
        }
        return _.fail(.invalid_delimiter, tok.text, tok);
    }

    /// Dispatch and parse a registered KaTeX function.
    fn parseFunction(*_, funcTok: Token, spec: FunctionSpec, breakOnTokenText: ([]const u8)?): !u32 {
        if (_.mode == .text && !spec.allowedInText) {
            return _.fail(.unexpected_token, "Can't use function in text mode", funcTok);
        }
        if (_.mode == .math && !spec.allowedInMath) {
            return _.fail(.unexpected_token, "Can't use function in math mode", funcTok);
        }

        _.consume();

        switch (spec.handler) {
            .genfrac => {
                const numer = try _.parseGroup("numer", null);
                const denom = try _.parseGroup("denom", null);
                let styleStr: StyleStr = .text;
                let hasExplicit = false;
                if (std.mem.eql(u8, spec.param, "display")) {
                    styleStr = .display;
                    hasExplicit = true;
                } else if (std.mem.eql(u8, spec.param, "text")) {
                    styleStr = .text;
                    hasExplicit = true;
                }
                const isBinom = std.mem.eql(u8, spec.param2, "()");
                const isContinued = std.mem.eql(u8, spec.param2, "continued");
                return try _.pool.makeGenfrac(
                    _.mode,
                    numer,
                    denom,
                    spec.flag,
                    if (isBinom) "(" else "",
                    if (isBinom) ")" else "",
                    styleStr,
                    hasExplicit,
                    isContinued,
                );
            },
            .genfrac_full => {
                // \genfrac{left}{right}{barSize}{style}{numer}{denom}
                const leftD = try _.parseStringGroup();
                const rightD = try _.parseStringGroup();
                const barStr = try _.parseStringGroup();
                const styleNumStr = try _.parseStringGroup();
                const numer = try _.parseGroup("numer", null);
                const denom = try _.parseGroup("denom", null);

                let hasBar = true;
                let barSz: Measurement? = null;
                if (barStr.len > 0) {
                    if (m := parseMeasurement(barStr)) {
                        barSz = m;
                        hasBar = m.number != 0.0;
                    }
                }
                let st: StyleStr = .text;
                let hasSt = false;
                if (std.mem.eql(u8, styleNumStr, "0")) {
                    st = .display;
                    hasSt = true;
                } else if (std.mem.eql(u8, styleNumStr, "1")) {
                    st = .text;
                    hasSt = true;
                } else if (std.mem.eql(u8, styleNumStr, "2")) {
                    st = .script;
                    hasSt = true;
                } else if (std.mem.eql(u8, styleNumStr, "3")) {
                    st = .scriptscript;
                    hasSt = true;
                }

                let node = ParseNode{
                    kind: .genfrac,
                    mode: _.mode,
                    numer: numer,
                    denom: denom,
                    hasBarLine: hasBar,
                    barSize: barSz,
                    delim: leftD,
                    rightDelim: rightD,
                    styleStr: st,
                    hasExplicitStyle: hasSt,
                };
                return try _.pool.allocNode(node);
            },
            .infix_genfrac => {
                return try _.pool.allocNode(ParseNode{
                    kind: .infix,
                    mode: _.mode,
                    text: funcTok.text,
                    loc: funcTok.loc,
                });
            },
            .sqrt => {
                const indexId = try _.parseOptionalGroup(.math);
                const bodyId = try _.parseGroup("sqrt", null);
                return try _.pool.makeSqrt(_.mode, bodyId, indexId);
            },
            .accent => {
                const baseId = try _.parseGroup("accent", null);
                return try _.pool.makeAccent(_.mode, spec.param, baseId, spec.flag, !spec.flag);
            },
            .accent_under => {
                const baseId = try _.parseGroup("accentUnder", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .accentUnder,
                    mode: _.mode,
                    label: spec.param,
                    base: baseId,
                });
            },
            .op_symbol => {
                return try _.pool.makeOp(_.mode, spec.param, spec.flag, true);
            },
            .op_name => {
                return try _.pool.makeOp(_.mode, spec.param, spec.flag, false);
            },
            .operatorname => {
                let isStar = false;
                const peek = try _.fetch();
                if (peek.eqlText("*")) {
                    isStar = true;
                    _.consume();
                }
                const bodyId = try _.parseGroup("operatorname", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .operatorname,
                    mode: _.mode,
                    bodyNode: bodyId,
                    limits: isStar,
                    alwaysHandleSupSub: isStar,
                });
            },
            .delimsizing_m => {
                const delim = try _.parseDelimiter();
                const sz: u8 = if (spec.param2.len > 0) spec.param2[0] - '0' else 1;
                return try _.pool.allocNode(ParseNode{
                    kind: .delimsizing,
                    mode: _.mode,
                    delim: delim,
                    mclass: spec.param,
                    delimSize: sz,
                });
            },
            .delimsizing_left => {
                const leftDelim = try _.parseDelimiter();
                _.leftrightDepth += 1;
                const body = try _.parseExpression(false, "\\right");
                defer _.allocator.free(body);
                _.leftrightDepth -= 1;
                try _.expect("\\right", true);
                const rightDelim = try _.parseDelimiter();
                let node = ParseNode{
                    kind: .leftright,
                    mode: _.mode,
                    delim: leftDelim,
                    rightDelim: rightDelim,
                };
                for (cid of body) {
                    try node.children.append(_.allocator, cid);
                }
                return try _.pool.allocNode(node);
            },
            .delimsizing_right => {
                return _.fail(.unexpected_token, "Extra \\right", funcTok);
            },
            .delimsizing_middle => {
                const delim = try _.parseDelimiter();
                return try _.pool.allocNode(ParseNode{
                    kind: .middle,
                    mode: _.mode,
                    delim: delim,
                });
            },
            .textcolor => {
                const color = try _.parseColorGroup();
                const bodyId = try _.parseGroup("textcolor", null);
                const items: [1]u32 = [bodyId];
                return try _.pool.makeColor(_.mode, color, &items);
            },
            .color_switch => {
                const color = try _.parseColorGroup();
                const body = try _.parseExpression(false, breakOnTokenText);
                defer _.allocator.free(body);
                return try _.pool.makeColor(_.mode, color, body);
            },
            .colorbox => {
                const bg = try _.parseColorGroup();
                const saved = _.mode;
                _.switchMode(.text);
                const bodyId = try _.parseGroup("colorbox", null);
                _.switchMode(saved);
                return try _.pool.allocNode(ParseNode{
                    kind: .enclose,
                    mode: _.mode,
                    label: "\\colorbox",
                    bgColor: bg,
                    bodyNode: bodyId,
                });
            },
            .fcolorbox => {
                const borderColor = try _.parseColorGroup();
                const bgColor = try _.parseColorGroup();
                const saved = _.mode;
                _.switchMode(.text);
                const bodyId = try _.parseGroup("fcolorbox", null);
                _.switchMode(saved);
                return try _.pool.allocNode(ParseNode{
                    kind: .enclose,
                    mode: _.mode,
                    label: "\\fcolorbox",
                    color: borderColor,
                    bgColor: bgColor,
                    bodyNode: bodyId,
                });
            },
            .font_arg => {
                const bodyId = try _.parseGroup("font", null);
                return try _.pool.makeFont(_.mode, spec.param, bodyId);
            },
            .font_switch => {
                const body = try _.parseExpression(false, breakOnTokenText);
                defer _.allocator.free(body);
                const grp = try _.pool.makeOrdgroup(_.mode, body, false);
                return try _.pool.makeFont(_.mode, spec.param, grp);
            },
            .text_font => {
                const saved = _.mode;
                _.switchMode(.text);
                const bodyId = try _.parseGroup("text", null);
                _.switchMode(saved);
                return try _.pool.allocNode(ParseNode{
                    kind: .text,
                    mode: _.mode,
                    font: spec.param,
                    bodyNode: bodyId,
                });
            },
            .sizing => {
                const sz: u8 = std.fmt.parseInt(u8, spec.param, 10) catch 6;
                const body = try _.parseExpression(false, breakOnTokenText);
                defer _.allocator.free(body);
                let node = ParseNode{
                    kind: .sizing,
                    mode: _.mode,
                    sizeIndex: sz,
                };
                for (cid of body) {
                    try node.children.append(_.allocator, cid);
                }
                return try _.pool.allocNode(node);
            },
            .styling => {
                const st = StyleStr.fromString(spec.param) orelse .text;
                const body = try _.parseExpression(false, breakOnTokenText);
                defer _.allocator.free(body);
                let node = ParseNode{
                    kind: .styling,
                    mode: _.mode,
                    styleStr: st,
                };
                for (cid of body) {
                    try node.children.append(_.allocator, cid);
                }
                return try _.pool.allocNode(node);
            },
            .overline => {
                const bodyId = try _.parseGroup("overline", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .overline,
                    mode: _.mode,
                    bodyNode: bodyId,
                });
            },
            .underline => {
                const bodyId = try _.parseGroup("underline", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .underline,
                    mode: _.mode,
                    bodyNode: bodyId,
                });
            },
            .horiz_brace => {
                const baseId = try _.parseGroup("horizBrace", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .horizBrace,
                    mode: _.mode,
                    label: spec.param,
                    isOver: spec.flag,
                    base: baseId,
                });
            },
            .x_arrow => {
                const belowId = try _.parseOptionalGroup(.math);
                const aboveId = try _.parseGroup("xArrow", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .xArrow,
                    mode: _.mode,
                    label: spec.param,
                    bodyNode: aboveId,
                    below: belowId,
                });
            },
            .enclose => {
                const bodyId = try _.parseGroup("enclose", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .enclose,
                    mode: _.mode,
                    label: spec.param,
                    bodyNode: bodyId,
                });
            },
            .fbox => {
                const saved = _.mode;
                if (std.mem.eql(u8, spec.param, "\\fbox")) {
                    _.switchMode(.text);
                }
                const bodyId = try _.parseGroup("fbox", null);
                _.switchMode(saved);
                return try _.pool.allocNode(ParseNode{
                    kind: .enclose,
                    mode: _.mode,
                    label: spec.param,
                    bodyNode: bodyId,
                });
            },
            .phantom => {
                const bodyId = try _.parseGroup("phantom", null);
                return try _.pool.allocNode(ParseNode{ kind: .phantom, mode: _.mode, bodyNode: bodyId });
            },
            .hphantom => {
                const bodyId = try _.parseGroup("hphantom", null);
                return try _.pool.allocNode(ParseNode{ kind: .hphantom, mode: _.mode, bodyNode: bodyId });
            },
            .vphantom => {
                const bodyId = try _.parseGroup("vphantom", null);
                return try _.pool.allocNode(ParseNode{ kind: .vphantom, mode: _.mode, bodyNode: bodyId });
            },
            .smash => {
                let smashH = true;
                let smashD = true;
                if (opt := try _.parseOptionalStringGroup()) {
                    smashH = std.mem.indexOfScalar(u8, opt, 't') != null;
                    smashD = std.mem.indexOfScalar(u8, opt, 'b') != null;
                }
                const bodyId = try _.parseGroup("smash", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .smash,
                    mode: _.mode,
                    bodyNode: bodyId,
                    smashHeight: smashH,
                    smashDepth: smashD,
                });
            },
            .lap => {
                const bodyId = try _.parseGroup("lap", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .lap,
                    mode: _.mode,
                    alignment: spec.param,
                    bodyNode: bodyId,
                });
            },
            .rule => {
                let shift = Measurement{ number: 0.0, unit: "em" };
                let hasShift = false;
                if (opt := try _.parseOptionalStringGroup()) {
                    if (m := parseMeasurement(opt)) {
                        shift = m;
                        hasShift = true;
                    }
                }
                const width = try _.parseSizeGroup();
                const height = try _.parseSizeGroup();
                return try _.pool.allocNode(ParseNode{
                    kind: .rule,
                    mode: _.mode,
                    measurement: width,
                    measurement2: height,
                    measurement3: shift,
                    hasMeasurement: true,
                    hasMeasurement2: true,
                    hasMeasurement3: hasShift,
                });
            },
            .kern => {
                const dim = try _.parseSizeGroup();
                return try _.pool.makeKern(_.mode, dim);
            },
            .raisebox => {
                const dy = try _.parseSizeGroup();
                const saved = _.mode;
                _.switchMode(.text);
                const bodyId = try _.parseGroup("raisebox", null);
                _.switchMode(saved);
                return try _.pool.allocNode(ParseNode{
                    kind: .raisebox,
                    mode: _.mode,
                    measurement: dy,
                    hasMeasurement: true,
                    bodyNode: bodyId,
                });
            },
            .vcenter => {
                const bodyId = try _.parseGroup("vcenter", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .vcenter,
                    mode: _.mode,
                    bodyNode: bodyId,
                });
            },
            .reflectbox => {
                const saved = _.mode;
                _.switchMode(.text);
                const bodyId = try _.parseGroup("reflectbox", null);
                _.switchMode(saved);
                return try _.pool.allocNode(ParseNode{
                    kind: .reflectbox,
                    mode: _.mode,
                    bodyNode: bodyId,
                });
            },
            .pmb => {
                const bodyId = try _.parseGroup("pmb", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .pmb,
                    mode: _.mode,
                    bodyNode: bodyId,
                });
            },
            .href => {
                const hrefUrl = try _.parseStringGroup();
                const bodyId = try _.parseGroup("href", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .href,
                    mode: _.mode,
                    text: hrefUrl,
                    bodyNode: bodyId,
                });
            },
            .url => {
                const rawUrl = try _.parseStringGroup();
                const textId = try _.pool.makeTextOrd(.text, rawUrl, funcTok.loc);
                return try _.pool.allocNode(ParseNode{
                    kind: .href,
                    mode: _.mode,
                    text: rawUrl,
                    bodyNode: textId,
                });
            },
            .html_attr => {
                const attrVal = try _.parseStringGroup();
                const bodyId = try _.parseGroup("html", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .html,
                    mode: _.mode,
                    label: spec.param,
                    text: attrVal,
                    bodyNode: bodyId,
                });
            },
            .includegraphics => {
                const opt = try _.parseOptionalStringGroup();
                const src = try _.parseStringGroup();
                return try _.pool.allocNode(ParseNode{
                    kind: .includegraphics,
                    mode: _.mode,
                    text: src,
                    label: opt orelse "",
                });
            },
            .verb => {
                let isStar = false;
                const peek = try _.fetch();
                if (peek.eqlText("*")) {
                    isStar = true;
                    _.consume();
                }
                const verbTok = try _.gullet.lexer.lexVerb();
                return try _.pool.allocNode(ParseNode{
                    kind: .verb,
                    mode: _.mode,
                    text: verbTok.text,
                    star: isStar,
                });
            },
            .hbox => {
                const saved = _.mode;
                _.switchMode(.text);
                const bodyId = try _.parseGroup("hbox", null);
                _.switchMode(saved);
                return try _.pool.allocNode(ParseNode{
                    kind: .hbox,
                    mode: _.mode,
                    bodyNode: bodyId,
                });
            },
            .math_switch => {
                const closeTok = if (funcTok.eqlText("$")) "$" else "\\)";
                const saved = _.mode;
                _.switchMode(.math);
                const expr = try _.parseExpression(false, closeTok);
                defer _.allocator.free(expr);
                try _.expect(closeTok, true);
                _.switchMode(saved);
                return try _.pool.makeOrdgroup(.math, expr, false);
            },
            .mclass => {
                const bodyId = try _.parseGroup("mclass", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .mclass,
                    mode: _.mode,
                    mclass: spec.param,
                    bodyNode: bodyId,
                });
            },
            .mathchoice => {
                const d = try _.parseGroup("display", null);
                const t = try _.parseGroup("text", null);
                const s = try _.parseGroup("script", null);
                const ss = try _.parseGroup("scriptscript", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .mathchoice,
                    mode: _.mode,
                    displayNode: d,
                    textNode: t,
                    scriptNode: s,
                    scriptscriptNode: ss,
                });
            },
            .cr_cmd => {
                let sizeOpt: Measurement? = null;
                if (opt := try _.parseOptionalStringGroup()) {
                    sizeOpt = parseMeasurement(opt);
                }
                return try _.pool.allocNode(ParseNode{
                    kind: .cr,
                    mode: _.mode,
                    newLine: true,
                    measurement: sizeOpt orelse Measurement{},
                    hasMeasurement: sizeOpt != null,
                });
            },
            .tag_cmd => {
                let isStar = false;
                const peek = try _.fetch();
                if (peek.eqlText("*")) {
                    isStar = true;
                    _.consume();
                }
                const tagBody = try _.parseGroup("tag", null);
                return try _.pool.allocNode(ParseNode{
                    kind: .tag,
                    mode: _.mode,
                    bodyNode: tagBody,
                    star: isStar,
                });
            },
            .relax_cmd => {
                return try _.pool.allocNode(ParseNode{
                    kind: .internal,
                    mode: _.mode,
                });
            },
            .not_cmd => {
                const next = try _.parseGroup("not", null);
                const slash = try _.pool.makeAtom(.math, .rel, "\xe2\xa7\xb8", funcTok.loc);
                const lapNode = try _.pool.allocNode(ParseNode{
                    kind: .lap,
                    mode: .math,
                    alignment: "rlap",
                    bodyNode: slash,
                });
                const items: [2]u32 = [lapNode, next];
                return try _.pool.makeOrdgroup(.math, &items, false);
            },
            .char_at => {
                const codeStr = try _.parseStringGroup();
                const code = std.fmt.parseInt(u32, codeStr, 10) catch 0;
                let buf: [4]u8 = undefined;
                const n = encodeUtf8(code, &buf);
                const duped = try _.pool.dupeString(buf[0..n]);
                return try _.pool.makeTextOrd(_.mode, duped, funcTok.loc);
            },
            .env_begin => {
                const envName = try _.parseStringGroup();
                return try _.parseEnvironment(envName, funcTok);
            },
            .env_end => {
                return _.fail(.unexpected_token, "Unexpected \\end", funcTok);
            },
            .none => {
                return try _.pool.allocNode(ParseNode{ kind: .internal, mode: _.mode });
            },
        }
    }

    /// Parse a `\begin{env} ... \end{env}` environment into an `.array` (or wrapped `.leftright`) node.
    fn parseEnvironment(*_, envName: []const u8, startTok: Token): !u32 {
        const maybeEnv = lookupEnvironment(envName);
        if (maybeEnv == null) {
            return _.fail(.invalid_environment, envName, startTok);
        }
        const env = maybeEnv.?;

        try _.gullet.beginGroup();

        let cols = std.ArrayListUnmanaged(ColSpec).empty;
        errdefer cols.deinit(_.allocator);

        // Optional alignment arg for matrix* or array
        if (env.kind == .array_env || env.kind == .subarray_env) {
            const colStr = try _.parseStringGroup();
            try parseColSpecString(_.allocator, colStr, &cols);
        } else if (env.numArgs == 1) {
            // alignedat / alignat takes number of column pairs
            * = try _.parseStringGroup();
        } else if (std.mem.endsWith(u8, envName, "*")) {
            if (opt := try _.parseOptionalStringGroup()) {
                try parseColSpecString(_.allocator, opt, &cols);
            }
        }

        let rows = std.ArrayListUnmanaged(ArrayRow).empty;
        errdefer {
            for (*r of rows.items) r.deinit(_.allocator);
            rows.deinit(_.allocator);
        }
        let hlines = std.ArrayListUnmanaged(u8).empty;
        errdefer hlines.deinit(_.allocator);

        let curRow = ArrayRow{};
        let maxCols: usize = 0;

        // Parse rows & cells separated by `&` and `\\` / `\cr` until `\end{envName}`
        while (true) {
            try _.consumeSpaces();
            const peek = try _.fetch();

            // Check for \hline / \hdashline
            if (peek.eqlText("\\hline") || peek.eqlText("\\hdashline")) {
                const kindByte: u8 = if (peek.eqlText("\\hline")) 1 else 2;
                _.consume();
                if (hlines.items.len <= rows.items.len) {
                    while (hlines.items.len < rows.items.len) {
                        try hlines.append(_.allocator, 0);
                    }
                    try hlines.append(_.allocator, kindByte);
                }
                continue;
            }

            if (peek.eqlText("\\end") || peek.isEof()) {
                if (curRow.cells.items.len > 0) {
                    if (curRow.cells.items.len > maxCols) maxCols = curRow.cells.items.len;
                    try rows.append(_.allocator, curRow);
                    curRow = ArrayRow{};
                }
                break;
            }

            // Parse one cell expression up to `&`, `\\`, `\cr`, or `\end`
            let cellNodes = std.ArrayListUnmanaged(u32).empty;
            defer cellNodes.deinit(_.allocator);

            while (true) {
                try _.consumeSpaces();
                const t = try _.fetch();
                if (t.isEof() || t.eqlText("&") || t.eqlText("\\end") || t.eqlText("\\\\") || t.eqlText("\\cr")) {
                    break;
                }
                const atomId = try _.parseAtom(null);
                if (atomId == NO_NODE) break;
                const an = _.pool.get(atomId);
                if (an.kind == .internal) continue;
                try cellNodes.append(_.allocator, atomId);
            }

            const cellGroup = try _.pool.makeOrdgroup(.math, cellNodes.items, false);
            try curRow.cells.append(_.allocator, cellGroup);

            const sep = try _.fetch();
            if (sep.eqlText("&")) {
                _.consume();
            } else if (sep.eqlText("\\\\") || sep.eqlText("\\cr")) {
                _.consume();
                if (opt := try _.parseOptionalStringGroup()) {
                    curRow.rowGap = parseMeasurement(opt);
                }
                if (curRow.cells.items.len > maxCols) maxCols = curRow.cells.items.len;
                try rows.append(_.allocator, curRow);
                curRow = ArrayRow{};
            } else if (sep.eqlText("\\end") || sep.isEof()) {
                if (curRow.cells.items.len > maxCols) maxCols = curRow.cells.items.len;
                try rows.append(_.allocator, curRow);
                curRow = ArrayRow{};
                break;
            }
        }

        curRow.deinit(_.allocator);

        // Consume `\end{envName}`
        try _.expect("\\end", true);
        const endName = try _.parseStringGroup();
        if (!std.mem.eql(u8, endName, envName)) {
            return _.fail(.mismatched_environment, endName, startTok);
        }

        try _.gullet.endGroup();

        if (cols.items.len == 0 && maxCols > 0) {
            try generateDefaultCols(_.allocator, env, maxCols, &cols);
        }

        let arrNode = ParseNode{
            kind: .array,
            mode: .math,
            label: envName,
            addJot: env.addJot,
            hskipBeforeAndAfter: env.hskipBeforeAndAfter,
            arraystretch: env.arraystretch,
            colSeparationType: env.colSeparationType,
            isCD: env.kind == .cd_env,
            rows: rows,
            cols: cols,
            hlinesBeforeRow: hlines,
        };
        const arrId = try _.pool.allocNode(arrNode);

        // Wrap with left/right delimiters for pmatrix, bmatrix, cases, etc.
        if (env.leftDelim.len > 0 || env.rightDelim.len > 0) {
            let lr = ParseNode{
                kind: .leftright,
                mode: .math,
                delim: if (env.leftDelim.len > 0) env.leftDelim else ".",
                rightDelim: if (env.rightDelim.len > 0) env.rightDelim else ".",
            };
            try lr.children.append(_.allocator, arrId);
            return try _.pool.allocNode(lr);
        }

        return arrId;
    }
}
