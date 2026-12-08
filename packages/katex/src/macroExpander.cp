// KaTeX MacroExpander
// Ported from src/MacroExpander.ts
const std = @import("std");
import { Mode } from "./types.cp";
import { Settings } from "./settings.cp";
import { SourceLocation } from "./sourceLocation.cp";
import { Token } from "./token.cp";
import { Lexer } from "./lexer.cp";
import { Namespace } from "./namespace.cp";
import { MacroDefinition, BuiltinSpecialMacro, countMacroArgs } from "./macros.cp";
import { hasSymbol } from "./symbols.cp";
import { encodeUtf8, parseIntRadix } from "./utils.cp";

pub const IMPLICIT_COMMANDS: [5][]const u8 = [
    "\\relax",
    "^",
    "_",
    "\\limits",
    "\\nolimits",
];

pub struct MacroArg {
    tokens: std.ArrayListUnmanaged(Token) = std.ArrayListUnmanaged(Token).empty,
    start: Token = Token{},
    end: Token = Token{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.tokens.deinit(allocator);
    }
}

pub struct MacroExpander {
    allocator: std.mem.Allocator,
    settings: Settings,
    mode: Mode,
    lexer: Lexer,
    macros: Namespace,
    stack: std.ArrayListUnmanaged(Token) = std.ArrayListUnmanaged(Token).empty,
    expansionCount: usize = 0,
    ownedStrings: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,
    ownedTokenSlices: std.ArrayListUnmanaged([]Token) = std.ArrayListUnmanaged([]Token).empty,

    pub static fn init(allocator: std.mem.Allocator, input: []const u8, settings: Settings, mode: Mode): !MacroExpander {
        let exp = MacroExpander{
            allocator: allocator,
            settings: settings,
            mode: mode,
            lexer: Lexer.init(input, settings),
            macros: Namespace.init(allocator, true),
        };
        // Register user-provided macros from settings
        for (um of settings.macros) {
            try exp.macros.set(um.name, MacroDefinition.fromString(um.expansion), true);
        }
        return exp;
    }

    pub fn deinit(*_) {
        _.macros.deinit();
        _.stack.deinit(_.allocator);
        for (s of _.ownedStrings.items) {
            _.allocator.free(s);
        }
        _.ownedStrings.deinit(_.allocator);
        for (ts of _.ownedTokenSlices.items) {
            _.allocator.free(ts);
        }
        _.ownedTokenSlices.deinit(_.allocator);
    }

    pub fn feed(*_, input: []const u8) {
        _.lexer = Lexer.init(input, _.settings);
    }

    pub fn switchMode(*_, newMode: Mode) {
        _.mode = newMode;
    }

    pub fn beginGroup(*_): !void {
        try _.macros.beginGroup();
    }

    pub fn endGroup(*_): !void {
        try _.macros.endGroup();
    }

    pub fn endGroups(*_): !void {
        try _.macros.endGroups();
    }

    /// Returns the topmost token on the stack without consuming it.
    pub fn future(*_): !Token {
        if (_.stack.items.len == 0) {
            const tok = try _.lexer.lex();
            try _.stack.append(_.allocator, tok);
        }
        return _.stack.items[_.stack.items.len - 1];
    }

    /// Pop and return the next unexpanded token from the stack or lexer.
    pub fn popToken(*_): !Token {
        * = try _.future();
        return _.stack.pop().?;
    }

    pub fn pushToken(*_, token: Token): !void {
        try _.stack.append(_.allocator, token);
    }

    /// Push tokens in reverse order onto the stack (so index 0 is popped first).
    pub fn pushTokensForward(*_, tokens: []const Token): !void {
        let i = tokens.len;
        while (i > 0) {
            i -= 1;
            try _.stack.append(_.allocator, tokens[i]);
        }
    }

    /// Push tokens already in reversed order onto the stack.
    pub fn pushTokensReversed(*_, tokens: []const Token): !void {
        for (t of tokens) {
            try _.stack.append(_.allocator, t);
        }
    }

    /// Consume all consecutive space tokens.
    pub fn consumeSpaces(*_): !void {
        while (true) {
            const tok = try _.future();
            if (tok.isSpace()) {
                * = _.stack.pop();
            } else {
                break;
            }
        }
    }

    /// Check if `name` is defined as a macro, symbol, or implicit command.
    pub fn isDefined(name: []const u8): bool {
        if (_.macros.has(name)) return true;
        if (hasSymbol(.math, name) || hasSymbol(.text, name)) return true;
        for (cmd of IMPLICIT_COMMANDS) {
            if (std.mem.eql(u8, cmd, name)) return true;
        }
        return false;
    }

    /// Check if `name` is an expandable macro.
    pub fn isExpandable(name: []const u8): bool {
        if (def := _.macros.get(name)) {
            return !def.unexpandable;
        }
        return false;
    }

    /// Tokenize a string into a list of tokens (in forward order).
    pub fn tokenizeString(*_, text: []const u8): ![]Token {
        let subLex = Lexer.init(text, _.settings);
        let list = std.ArrayListUnmanaged(Token).empty;
        errdefer list.deinit(_.allocator);
        while (true) {
            const tok = try subLex.lex();
            if (tok.isEof()) break;
            try list.append(_.allocator, tok);
        }
        const slice = try list.toOwnedSlice(_.allocator);
        try _.ownedTokenSlices.append(_.allocator, slice);
        return slice;
    }

    /// Consume a single TeX macro argument (either a braced group `{...}` or a single token).
    pub fn consumeArg(*_): !MacroArg {
        let arg = MacroArg{};
        errdefer arg.deinit(_.allocator);

        // Skip leading spaces for undelimited arguments
        try _.consumeSpaces();
        const first = try _.popToken();
        arg.start = first;

        if (first.isEof()) {
            return error.UnexpectedEndOfInput;
        }

        if (first.isOpenBrace()) {
            let depth: usize = 1;
            let lastTok = first;
            while (depth > 0) {
                const tok = try _.popToken();
                if (tok.isEof()) {
                    return error.UnexpectedEndOfInput;
                }
                lastTok = tok;
                if (tok.isOpenBrace()) {
                    depth += 1;
                    try arg.tokens.append(_.allocator, tok);
                } else if (tok.isCloseBrace()) {
                    depth -= 1;
                    if (depth > 0) {
                        try arg.tokens.append(_.allocator, tok);
                    }
                } else {
                    try arg.tokens.append(_.allocator, tok);
                }
            }
            arg.end = lastTok;
        } else {
            try arg.tokens.append(_.allocator, first);
            arg.end = first;
        }

        return arg;
    }

    /// Expand the top token once if it is an expandable macro.
    /// Returns true if an expansion occurred, false if the top token is not expandable.
    pub fn expandOnce(*_, expandableOnly: bool): !bool {
        const topToken = try _.popToken();
        const name = topToken.text;

        if (topToken.noexpand) {
            try _.pushToken(topToken);
            return false;
        }

        const maybeDef = _.macros.get(name);
        if (maybeDef == null) {
            if (!expandableOnly) {
                try _.pushToken(topToken);
                return false;
            }
            try _.pushToken(topToken);
            return false;
        }

        const def = maybeDef.?;
        if (def.unexpandable) {
            try _.pushToken(topToken);
            return false;
        }

        _.expansionCount += 1;
        if (_.expansionCount > _.settings.maxExpand) {
            return error.TooManyExpansions;
        }

        switch (def.kind) {
            .string_expansion => {
                try _.expandStringMacro(def.text, def.numArgs);
                return true;
            },
            .token_expansion => {
                try _.expandTokenMacro(def.tokens, def.numArgs);
                return true;
            },
            .special_builtin => {
                try _.expandSpecialMacro(def.special, topToken);
                return true;
            },
            .unexpandable => {
                try _.pushToken(topToken);
                return false;
            },
        }
    }

    fn expandStringMacro(*_, body: []const u8, numArgs: usize): !void {
        // Consume arguments #1..#numArgs
        let args = std.ArrayListUnmanaged(MacroArg).empty;
        defer {
            for (*a of args.items) {
                a.deinit(_.allocator);
            }
            args.deinit(_.allocator);
        }
        let i: usize = 0;
        while (i < numArgs) {
            const a = try _.consumeArg();
            try args.append(_.allocator, a);
            i += 1;
        }

        // Tokenize body and substitute #1..#9
        const bodyTokens = try _.tokenizeString(body);
        let expanded = std.ArrayListUnmanaged(Token).empty;
        defer expanded.deinit(_.allocator);

        let idx: usize = 0;
        while (idx < bodyTokens.len) {
            const tok = bodyTokens[idx];
            if (tok.eqlText("#") && idx + 1 < bodyTokens.len) {
                const nxt = bodyTokens[idx + 1];
                if (nxt.eqlText("#")) {
                    try expanded.append(_.allocator, tok);
                    idx += 2;
                    continue;
                }
                if (nxt.text.len == 1 && nxt.text[0] >= '1' && nxt.text[0] <= '9') {
                    const argIdx: usize = @intCast(nxt.text[0] - '1');
                    if (argIdx < args.items.len) {
                        for (at of args.items[argIdx].tokens.items) {
                            try expanded.append(_.allocator, at);
                        }
                    }
                    idx += 2;
                    continue;
                }
            }
            try expanded.append(_.allocator, tok);
            idx += 1;
        }

        try _.pushTokensForward(expanded.items);
    }

    fn expandTokenMacro(*_, bodyTokens: []const Token, numArgs: usize): !void {
        let args = std.ArrayListUnmanaged(MacroArg).empty;
        defer {
            for (*a of args.items) {
                a.deinit(_.allocator);
            }
            args.deinit(_.allocator);
        }
        let i: usize = 0;
        while (i < numArgs) {
            const a = try _.consumeArg();
            try args.append(_.allocator, a);
            i += 1;
        }

        let expanded = std.ArrayListUnmanaged(Token).empty;
        defer expanded.deinit(_.allocator);

        let idx: usize = 0;
        while (idx < bodyTokens.len) {
            const tok = bodyTokens[idx];
            if (tok.eqlText("#") && idx + 1 < bodyTokens.len) {
                const nxt = bodyTokens[idx + 1];
                if (nxt.eqlText("#")) {
                    try expanded.append(_.allocator, tok);
                    idx += 2;
                    continue;
                }
                if (nxt.text.len == 1 && nxt.text[0] >= '1' && nxt.text[0] <= '9') {
                    const argIdx: usize = @intCast(nxt.text[0] - '1');
                    if (argIdx < args.items.len) {
                        for (at of args.items[argIdx].tokens.items) {
                            try expanded.append(_.allocator, at);
                        }
                    }
                    idx += 2;
                    continue;
                }
            }
            try expanded.append(_.allocator, tok);
            idx += 1;
        }

        try _.pushTokensForward(expanded.items);
    }

    fn expandSpecialMacro(*_, special: BuiltinSpecialMacro, cmdToken: Token): !void {
        switch (special) {
            .noexpand => {
                let t = try _.popToken();
                if (_.isExpandable(t.text)) {
                    t.noexpand = true;
                    t.treatAsRelax = true;
                }
                try _.pushToken(t);
            },
            .expandafter => {
                const t = try _.popToken();
                * = try _.expandOnce(true);
                try _.pushToken(t);
            },
            .firstoftwo => {
                let a1 = try _.consumeArg();
                defer a1.deinit(_.allocator);
                let a2 = try _.consumeArg();
                defer a2.deinit(_.allocator);
                try _.pushTokensForward(a1.tokens.items);
            },
            .secondoftwo => {
                let a1 = try _.consumeArg();
                defer a1.deinit(_.allocator);
                let a2 = try _.consumeArg();
                defer a2.deinit(_.allocator);
                try _.pushTokensForward(a2.tokens.items);
            },
            .ifnextchar => {
                let sym = try _.consumeArg();
                defer sym.deinit(_.allocator);
                let ifBranch = try _.consumeArg();
                defer ifBranch.deinit(_.allocator);
                let elseBranch = try _.consumeArg();
                defer elseBranch.deinit(_.allocator);
                try _.consumeSpaces();
                const nextTok = try _.future();
                if (sym.tokens.items.len == 1 && std.mem.eql(u8, sym.tokens.items[0].text, nextTok.text)) {
                    try _.pushTokensForward(ifBranch.tokens.items);
                } else {
                    try _.pushTokensForward(elseBranch.tokens.items);
                }
            },
            .text_or_math => {
                let textArg = try _.consumeArg();
                defer textArg.deinit(_.allocator);
                let mathArg = try _.consumeArg();
                defer mathArg.deinit(_.allocator);
                if (_.mode == .text) {
                    try _.pushTokensForward(textArg.tokens.items);
                } else {
                    try _.pushTokensForward(mathArg.tokens.items);
                }
            },
            .char_cmd => {
                try _.consumeSpaces();
                let tok = try _.popToken();
                let radix: u8 = 10;
                let numBuf = std.ArrayListUnmanaged(u8).empty;
                defer numBuf.deinit(_.allocator);

                if (tok.eqlText("'")) {
                    radix = 8;
                    tok = try _.popToken();
                } else if (tok.eqlText("\"")) {
                    radix = 16;
                    tok = try _.popToken();
                } else if (tok.eqlText("`")) {
                    const chTok = try _.popToken();
                    try _.pushToken(Token.init(chTok.text, chTok.loc));
                    return;
                }

                while (tok.text.len == 1) {
                    const c = tok.text[0];
                    const valid = (radix == 8 && c >= '0' && c <= '7') ||
                        (radix == 10 && c >= '0' && c <= '9') ||
                        (radix == 16 && ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')));
                    if (!valid) {
                        try _.pushToken(tok);
                        break;
                    }
                    try numBuf.append(_.allocator, c);
                    tok = try _.popToken();
                }

                if (val := parseIntRadix(numBuf.items, radix)) {
                    if (val >= 0 && val <= 0x10FFFF) {
                        let utf8Buf: [4]u8 = undefined;
                        const n = encodeUtf8(@intCast(val), &utf8Buf);
                        const duped = try _.allocator.dupe(u8, utf8Buf[0..n]);
                        try _.ownedStrings.append(_.allocator, duped);
                        try _.pushToken(Token.init(duped, cmdToken.loc));
                    }
                }
            },
            .new_command, .renew_command, .provide_command => {
                // Parse \newcommand{\name}[nargs]{body}
                let nameArg = try _.consumeArg();
                defer nameArg.deinit(_.allocator);
                if (nameArg.tokens.items.len == 0) return;
                const macroName = nameArg.tokens.items[0].text;

                // Optional [nargs]
                let numArgs: usize = 0;
                try _.consumeSpaces();
                const peek = try _.future();
                if (peek.eqlText("[")) {
                    * = try _.popToken();
                    let nBuf = std.ArrayListUnmanaged(u8).empty;
                    defer nBuf.deinit(_.allocator);
                    while (true) {
                        const t = try _.popToken();
                        if (t.isEof() || t.eqlText("]")) break;
                        try nBuf.appendSlice(_.allocator, t.text);
                    }
                    if (parsed := parseIntRadix(nBuf.items, 10)) {
                        if (parsed >= 0 && parsed <= 9) {
                            numArgs = @intCast(parsed);
                        }
                    }
                }

                let bodyArg = try _.consumeArg();
                defer bodyArg.deinit(_.allocator);

                if (special == .provide_command && _.macros.has(macroName)) {
                    return;
                }

                const ownedBody = try _.allocator.dupe(Token, bodyArg.tokens.items);
                try _.ownedTokenSlices.append(_.allocator, ownedBody);
                try _.macros.set(
                    macroName,
                    MacroDefinition.fromTokens(ownedBody, numArgs, false),
                    _.settings.globalGroup,
                );
            },
            .local_def, .global_def => {
                const isGlobal = (special == .global_def) || _.settings.globalGroup;
                const nameTok = try _.popToken();
                let numArgs: usize = 0;
                // Scan parameter tokens (#1#2...) up to '{'
                while (true) {
                    const t = try _.future();
                    if (t.isEof() || t.isOpenBrace()) break;
                    * = try _.popToken();
                    if (t.eqlText("#")) {
                        const d = try _.popToken();
                        if (d.text.len == 1 && d.text[0] >= '1' && d.text[0] <= '9') {
                            const n: usize = @intCast(d.text[0] - '0');
                            if (n > numArgs) numArgs = n;
                        }
                    }
                }
                let bodyArg = try _.consumeArg();
                defer bodyArg.deinit(_.allocator);
                const ownedBody = try _.allocator.dupe(Token, bodyArg.tokens.items);
                try _.ownedTokenSlices.append(_.allocator, ownedBody);
                try _.macros.set(
                    nameTok.text,
                    MacroDefinition.fromTokens(ownedBody, numArgs, false),
                    isGlobal,
                );
            },
            .let_cmd => {
                const nameTok = try _.popToken();
                try _.consumeSpaces();
                const maybeEq = try _.future();
                if (maybeEq.eqlText("=")) {
                    * = try _.popToken();
                    try _.consumeSpaces();
                }
                const targetTok = try _.popToken();
                if (existing := _.macros.get(targetTok.text)) {
                    try _.macros.set(nameTok.text, existing, _.settings.globalGroup);
                } else {
                    let oneTok = try _.allocator.alloc(Token, 1);
                    oneTok[0] = targetTok;
                    oneTok[0].noexpand = true;
                    try _.ownedTokenSlices.append(_.allocator, oneTok);
                    try _.macros.set(
                        nameTok.text,
                        MacroDefinition.fromTokens(oneTok, 0, true),
                        _.settings.globalGroup,
                    );
                }
            },
            .global_prefix, .long_prefix => {
                // Consume prefix and expand next command
                * = try _.expandOnce(false);
            },
            .latex_logo => {
                const toks = try _.tokenizeString("\\text{L\\kern-.36em\\raisebox{.21em}{\\scriptsize A}\\kern-.15em T\\kern-.1667em\\raisebox{-.215em}{E}\\kern-.125em X}");
                try _.pushTokensForward(toks);
            },
            .tex_logo => {
                const toks = try _.tokenizeString("\\text{T\\kern-.1667em\\raisebox{-.215em}{E}\\kern-.125em X}");
                try _.pushTokensForward(toks);
            },
            .katex_logo => {
                const toks = try _.tokenizeString("\\text{K\\kern-.17em\\raisebox{.21em}{\\scriptsize A}\\kern-.15em T\\kern-.1667em\\raisebox{-.215em}{E}\\kern-.125em X}");
                try _.pushTokensForward(toks);
            },
            else => {
                // Fallback: no-op
            },
        }
    }

    /// Repeatedly expand the top token until an unexpandable token is on top, then pop it.
    pub fn expandNextToken(*_): !Token {
        while (true) {
            const expanded = try _.expandOnce(false);
            if (!expanded) {
                let tok = try _.popToken();
                if (tok.treatAsRelax) {
                    tok.text = "\\relax";
                }
                return tok;
            }
        }
    }

    /// Expand until an unexpandable token is on top, keeping it on the stack.
    pub fn expandAfterFuture(*_): !Token {
        while (true) {
            const expanded = try _.expandOnce(false);
            if (!expanded) {
                return try _.future();
            }
        }
    }

    /// Expand a macro and concatenate all resulting tokens into a plain string.
    pub fn expandMacroAsText(*_, name: []const u8): !([]u8)? {
        if (!_.isExpandable(name)) return null;
        try _.pushToken(Token.init(name, null));
        * = try _.expandOnce(false);
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(_.allocator);
        while (_.stack.items.len > 0) {
            const t = try _.expandNextToken();
            if (t.isEof()) break;
            try out.appendSlice(_.allocator, t.text);
        }
        return try out.toOwnedSlice(_.allocator);
    }
}
