// packages/lalrpop/src/grammar_parser.cp
// Hand-written recursive-descent parser for `.lalrpop` grammar files
// (replaces the 40k-line auto-generated `src/parser/lrgrammar.rs` from `src/parser/lrgrammar.lalrpop`).
// Parses: `use` items, `grammar<'a>(params);`, `match { ... }`, `extern { ... }`,
// `#[inline]` / `#[precedence(...)]` / `#[assoc(...)]` attributes, `pub Nonterminal<Args>: Type = { ... };`,
// EBNF operators (`*`, `+`, `?`, `( ... )`, `<name:Sym>`, `@L`, `@R`), and action blocks (`=>`, `=>?`).

import { LalrpopError, Span, strEq, stripQuotes } from "./session.cp";
import { TokKind, Tok, Tokenizer } from "./tok.cp";
import {
    Visibility,
    Associativity,
    Attribute,
    RepeatOp,
    SymbolKind,
    AstSymbol,
    ActionKind,
    AstAlternative,
    AstNonterminal,
    MatchRule,
    ExternTokenRule,
    AstGrammar,
} from "./grammar_ast.cp";

pub struct GrammarParser {
    tokens: []const Tok;
    pos: usize;
    source: []const u8;

    // Growable arenas
    uses: [][]const u8;
    uses_len: usize;
    uses_cap: usize;

    params: [][]const u8;
    params_len: usize;
    params_cap: usize;

    match_rules: []MatchRule;
    match_len: usize;
    match_cap: usize;

    extern_rules: []ExternTokenRule;
    extern_len: usize;
    extern_cap: usize;

    extern_loc: []const u8;
    extern_err: []const u8;

    nts: []AstNonterminal;
    nts_len: usize;
    nts_cap: usize;

    syms: []AstSymbol;
    syms_len: usize;
    syms_cap: usize;

    pub static fn init(alloc: std.mem.Allocator, source: []const u8, tokens: []const Tok): LalrpopError!GrammarParser {
        let uses = unsafe { alloc.alloc([]const u8, 8) } catch return LalrpopError.OutOfMemory;
        let params = unsafe { alloc.alloc([]const u8, 8) } catch return LalrpopError.OutOfMemory;
        let mrules = unsafe { alloc.alloc(MatchRule, 16) } catch return LalrpopError.OutOfMemory;
        let erules = unsafe { alloc.alloc(ExternTokenRule, 16) } catch return LalrpopError.OutOfMemory;
        let nts = unsafe { alloc.alloc(AstNonterminal, 16) } catch return LalrpopError.OutOfMemory;
        let syms = unsafe { alloc.alloc(AstSymbol, 64) } catch return LalrpopError.OutOfMemory;
        return GrammarParser {
            tokens: tokens,
            pos: 0,
            source: source,
            uses: uses,
            uses_len: 0,
            uses_cap: 8,
            params: params,
            params_len: 0,
            params_cap: 8,
            match_rules: mrules,
            match_len: 0,
            match_cap: 16,
            extern_rules: erules,
            extern_len: 0,
            extern_cap: 16,
            extern_loc: "usize",
            extern_err: "&'static str",
            nts: nts,
            nts_len: 0,
            nts_cap: 16,
            syms: syms,
            syms_len: 0,
            syms_cap: 64,
        };
    }

    fn peek(offset: usize): Tok {
        if (_.pos + offset >= _.tokens.len) {
            return _.tokens[_.tokens.len - 1];
        }
        return _.tokens[_.pos + offset];
    }

    fn advance(*_): Tok {
        let t = _.peek(0);
        if (_.pos + 1 < _.tokens.len) {
            _.pos += 1;
        }
        return t;
    }

    fn check(kind: TokKind): bool {
        let k = _.peek(0).kind;
        return @intFromEnum(k) == @intFromEnum(kind);
    }

    fn matchKind(*_, kind: TokKind): bool {
        if (_.check(kind)) {
            let _t = _.advance();
            return true;
        }
        return false;
    }

    fn expectKind(*_, kind: TokKind): LalrpopError!Tok {
        if (!_.check(kind)) return LalrpopError.ParseError;
        return _.advance();
    }

    fn pushSymbol(*_, alloc: std.mem.Allocator, sym: AstSymbol): LalrpopError!usize {
        if (_.syms_len >= _.syms_cap) {
            let new_cap = _.syms_cap * 2;
            let next = unsafe { alloc.alloc(AstSymbol, new_cap) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.syms_len) {
                next[i] = _.syms[i];
                i += 1;
            }
            unsafe { alloc.free(_.syms); }
            _.syms = next;
            _.syms_cap = new_cap;
        }
        let id = _.syms_len;
        _.syms[id] = sym;
        _.syms_len += 1;
        return id;
    }

    fn pushUse(*_, alloc: std.mem.Allocator, s: []const u8): LalrpopError!void {
        if (_.uses_len >= _.uses_cap) {
            let new_cap = _.uses_cap * 2;
            let next = unsafe { alloc.alloc([]const u8, new_cap) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.uses_len) {
                next[i] = _.uses[i];
                i += 1;
            }
            unsafe { alloc.free(_.uses); }
            _.uses = next;
            _.uses_cap = new_cap;
        }
        _.uses[_.uses_len] = s;
        _.uses_len += 1;
    }

    fn pushParam(*_, alloc: std.mem.Allocator, s: []const u8): LalrpopError!void {
        if (_.params_len >= _.params_cap) {
            let new_cap = _.params_cap * 2;
            let next = unsafe { alloc.alloc([]const u8, new_cap) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.params_len) {
                next[i] = _.params[i];
                i += 1;
            }
            unsafe { alloc.free(_.params); }
            _.params = next;
            _.params_cap = new_cap;
        }
        _.params[_.params_len] = s;
        _.params_len += 1;
    }

    fn pushMatchRule(*_, alloc: std.mem.Allocator, r: MatchRule): LalrpopError!void {
        if (_.match_len >= _.match_cap) {
            let new_cap = _.match_cap * 2;
            let next = unsafe { alloc.alloc(MatchRule, new_cap) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.match_len) {
                next[i] = _.match_rules[i];
                i += 1;
            }
            unsafe { alloc.free(_.match_rules); }
            _.match_rules = next;
            _.match_cap = new_cap;
        }
        _.match_rules[_.match_len] = r;
        _.match_len += 1;
    }

    fn pushExternRule(*_, alloc: std.mem.Allocator, r: ExternTokenRule): LalrpopError!void {
        if (_.extern_len >= _.extern_cap) {
            let new_cap = _.extern_cap * 2;
            let next = unsafe { alloc.alloc(ExternTokenRule, new_cap) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.extern_len) {
                next[i] = _.extern_rules[i];
                i += 1;
            }
            unsafe { alloc.free(_.extern_rules); }
            _.extern_rules = next;
            _.extern_cap = new_cap;
        }
        _.extern_rules[_.extern_len] = r;
        _.extern_len += 1;
    }

    fn pushNonterminal(*_, alloc: std.mem.Allocator, nt: AstNonterminal): LalrpopError!void {
        if (_.nts_len >= _.nts_cap) {
            let new_cap = _.nts_cap * 2;
            let next = unsafe { alloc.alloc(AstNonterminal, new_cap) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.nts_len) {
                next[i] = _.nts[i];
                i += 1;
            }
            unsafe { alloc.free(_.nts); }
            _.nts = next;
            _.nts_cap = new_cap;
        }
        _.nts[_.nts_len] = nt;
        _.nts_len += 1;
    }

    /// Parse `use ...;` statement, capturing raw source slice.
    fn parseUse(*_, alloc: std.mem.Allocator): LalrpopError!void {
        let start = _.peek(0).span.start;
        while (!_.check(TokKind.Eof) && !_.check(TokKind.Semi)) {
            let _t = _.advance();
        }
        let end_tok = try _.expectKind(TokKind.Semi);
        try _.pushUse(alloc, _.source[start..end_tok.span.end]);
    }

    /// Parse `grammar<'a, T>(param1: Type1, ...);` header.
    fn parseGrammarHeader(*_, alloc: std.mem.Allocator): LalrpopError!void {
        let _kw = try _.expectKind(TokKind.KwGrammar);
        // Optional generic parameters <...>
        if (_.matchKind(TokKind.LAngle)) {
            let depth: usize = 1;
            while (!_.check(TokKind.Eof) && depth > 0) {
                if (_.check(TokKind.LAngle)) depth += 1;
                else if (_.check(TokKind.RAngle)) depth -= 1;
                let _t = _.advance();
            }
        }
        // Optional parameter list (...)
        if (_.matchKind(TokKind.LParen)) {
            while (!_.check(TokKind.Eof) && !_.check(TokKind.RParen)) {
                let p_start = _.peek(0).span.start;
                let p_depth: usize = 0;
                while (!_.check(TokKind.Eof)) {
                    if (_.check(TokKind.LParen) || _.check(TokKind.LAngle)) p_depth += 1;
                    else if (_.check(TokKind.RParen) && p_depth == 0) break;
                    else if (_.check(TokKind.Comma) && p_depth == 0) break;
                    else if (_.check(TokKind.RParen) || _.check(TokKind.RAngle)) {
                        if (p_depth > 0) p_depth -= 1;
                    }
                    let _t = _.advance();
                }
                let p_end = _.peek(0).span.start;
                if (p_end > p_start) {
                    try _.pushParam(alloc, _.source[p_start..p_end]);
                }
                let _c = _.matchKind(TokKind.Comma);
            }
            let _rp = try _.expectKind(TokKind.RParen);
        }
        // Optional where clause
        if (_.matchKind(TokKind.KwWhere)) {
            while (!_.check(TokKind.Eof) && !_.check(TokKind.Semi)) {
                let _t = _.advance();
            }
        }
        let _semi = try _.expectKind(TokKind.Semi);
    }

    /// Parse `match { r"..." => ..., "lit", _ } else { ... }` lexer priority blocks.
    fn parseMatchBlock(*_, alloc: std.mem.Allocator): LalrpopError!void {
        let _kw = try _.expectKind(TokKind.KwMatch);
        let priority: usize = 0;
        while (true) {
            let _lb = try _.expectKind(TokKind.LBrace);
            while (!_.check(TokKind.Eof) && !_.check(TokKind.RBrace)) {
                let tok = _.advance();
                if (@intFromEnum(tok.kind) == @intFromEnum(TokKind.Underscore)) {
                    let _c = _.matchKind(TokKind.Comma);
                    continue;
                }
                let is_regex = @intFromEnum(tok.kind) == @intFromEnum(TokKind.RegexLiteral);
                let pat = if (is_regex) tok.text else stripQuotes(tok.text);
                let is_skip = false;
                let alias: []const u8 = "";

                if (_.check(TokKind.EqualsGreaterCode)) {
                    let act = _.advance();
                    if (strEq(act.text, "{ }") || strEq(act.text, "{}")) {
                        is_skip = true;
                    } else {
                        alias = act.text;
                    }
                }
                try _.pushMatchRule(alloc, MatchRule {
                    span: tok.span,
                    is_regex: is_regex,
                    pattern: pat,
                    is_skip: is_skip,
                    alias: alias,
                    priority: priority,
                });
                let _c = _.matchKind(TokKind.Comma);
            }
            let _rb = try _.expectKind(TokKind.RBrace);
            priority += 1;
            if (!_.matchKind(TokKind.KwElse)) break;
        }
    }

    /// Parse `extern { type Location = ...; type Error = ...; enum Tok { ... } }`.
    fn parseExternBlock(*_, alloc: std.mem.Allocator): LalrpopError!void {
        let _kw = try _.expectKind(TokKind.KwExtern);
        let _lb = try _.expectKind(TokKind.LBrace);
        while (!_.check(TokKind.Eof) && !_.check(TokKind.RBrace)) {
            if (_.matchKind(TokKind.KwType)) {
                let name_tok = _.advance();
                let _eq = _.matchKind(TokKind.Equals);
                let val_start = _.peek(0).span.start;
                while (!_.check(TokKind.Eof) && !_.check(TokKind.Semi)) {
                    let _t = _.advance();
                }
                let val_end = _.peek(0).span.start;
                let _s = _.matchKind(TokKind.Semi);
                if (strEq(name_tok.text, "Location")) {
                    _.extern_loc = _.source[val_start..val_end];
                } else if (strEq(name_tok.text, "Error")) {
                    _.extern_err = _.source[val_start..val_end];
                }
                continue;
            }
            if (_.matchKind(TokKind.KwEnum)) {
                // Skip enum type path until '{'
                while (!_.check(TokKind.Eof) && !_.check(TokKind.LBrace)) {
                    let _t = _.advance();
                }
                let _elb = try _.expectKind(TokKind.LBrace);
                while (!_.check(TokKind.Eof) && !_.check(TokKind.RBrace)) {
                    let term_tok = _.advance();
                    let pat_code: []const u8 = "";
                    if (_.check(TokKind.EqualsGreaterCode)) {
                        pat_code = _.advance().text;
                    }
                    try _.pushExternRule(alloc, ExternTokenRule {
                        span: term_tok.span,
                        terminal_name: stripQuotes(term_tok.text),
                        pattern_code: pat_code,
                    });
                    let _c = _.matchKind(TokKind.Comma);
                }
                let _erb = try _.expectKind(TokKind.RBrace);
                continue;
            }
            let _skip = _.advance();
        }
        let _rb = try _.expectKind(TokKind.RBrace);
    }

    /// Parse zero or more `#[name]` or `#[name(key = "val")]` attributes.
    fn parseAttributes(*_, alloc: std.mem.Allocator): LalrpopError![]Attribute {
        let cap: usize = 4;
        let buf = unsafe { alloc.alloc(Attribute, cap) } catch return LalrpopError.OutOfMemory;
        let len: usize = 0;

        while (_.check(TokKind.Hash) && @intFromEnum(_.peek(1).kind) == @intFromEnum(TokKind.LBracket)) {
            let start = _.advance().span.start;
            let _lb = _.advance();
            let name_tok = _.advance();
            let arg_key: []const u8 = "";
            let arg_val: []const u8 = "";
            if (_.matchKind(TokKind.LParen)) {
                if (!_.check(TokKind.RParen)) {
                    arg_key = _.advance().text;
                    if (_.matchKind(TokKind.Equals)) {
                        arg_val = stripQuotes(_.advance().text);
                    }
                }
                while (!_.check(TokKind.Eof) && !_.check(TokKind.RParen)) {
                    let _t = _.advance();
                }
                let _rp = _.matchKind(TokKind.RParen);
            }
            let end_tok = try _.expectKind(TokKind.RBracket);
            if (len >= cap) {
                let next = unsafe { alloc.alloc(Attribute, cap * 2) } catch {
                    unsafe { alloc.free(buf); }
                    return LalrpopError.OutOfMemory;
                };
                let i: usize = 0;
                while (i < len) {
                    next[i] = buf[i];
                    i += 1;
                }
                unsafe { alloc.free(buf); }
                buf = next;
                cap *= 2;
            }
            buf[len] = Attribute {
                span: Span.new(start, end_tok.span.end),
                name: name_tok.text,
                arg_key: arg_key,
                arg_val: arg_val,
            };
            len += 1;
        }

        let out = unsafe { alloc.alloc(Attribute, len) } catch {
            unsafe { alloc.free(buf); }
            return LalrpopError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < len) {
            out[i] = buf[i];
            i += 1;
        }
        unsafe { alloc.free(buf); }
        return out;
    }

    /// Parse a single RHS symbol (terminal, nonterminal, macro call, `<name:Sym>`, `( ... )`, with optional `*`/`+`/`?`).
    fn parseSymbol(*_, alloc: std.mem.Allocator): LalrpopError!usize {
        let base_id = try _.parseAtomSymbol(alloc);
        // Optional postfix repeat operator: *, +, ?
        while (_.check(TokKind.Star) || _.check(TokKind.Plus) || _.check(TokKind.Question)) {
            let op_tok = _.advance();
            let op = RepeatOp.Star;
            if (@intFromEnum(op_tok.kind) == @intFromEnum(TokKind.Plus)) op = RepeatOp.Plus;
            else if (@intFromEnum(op_tok.kind) == @intFromEnum(TokKind.Question)) op = RepeatOp.Question;

            let kids = unsafe { alloc.alloc(usize, 1) } catch return LalrpopError.OutOfMemory;
            kids[0] = base_id;
            base_id = try _.pushSymbol(alloc, AstSymbol {
                span: Span.new(_.syms[base_id].span.start, op_tok.span.end),
                kind: SymbolKind.Repeat,
                text: op_tok.text,
                binding_name: "",
                repeat_op: op,
                children: kids,
            });
        }
        return base_id;
    }

    fn parseAtomSymbol(*_, alloc: std.mem.Allocator): LalrpopError!usize {
        let tok = _.peek(0);

        // <name:Sym> or <Sym>
        if (_.matchKind(TokKind.LAngle)) {
            let start = tok.span.start;
            let binding: []const u8 = "";
            if (@intFromEnum(_.peek(0).kind) == @intFromEnum(TokKind.Id) &&
                @intFromEnum(_.peek(1).kind) == @intFromEnum(TokKind.Colon))
            {
                binding = _.advance().text;
                let _c = _.advance();
            }
            let inner_id = try _.parseSymbol(alloc);
            let end_tok = try _.expectKind(TokKind.RAngle);
            let kids = unsafe { alloc.alloc(usize, 1) } catch return LalrpopError.OutOfMemory;
            kids[0] = inner_id;
            return try _.pushSymbol(alloc, AstSymbol {
                span: Span.new(start, end_tok.span.end),
                kind: if (binding.len > 0) SymbolKind.Name else SymbolKind.Choose,
                text: binding,
                binding_name: binding,
                repeat_op: RepeatOp.Star,
                children: kids,
            });
        }

        // Grouped inline sequence ( A B C )
        if (_.matchKind(TokKind.LParen)) {
            let start = tok.span.start;
            let cap: usize = 4;
            let buf = unsafe { alloc.alloc(usize, cap) } catch return LalrpopError.OutOfMemory;
            let len: usize = 0;
            while (!_.check(TokKind.Eof) && !_.check(TokKind.RParen)) {
                let s_id = _.parseSymbol(alloc) catch {
                    unsafe { alloc.free(buf); }
                    return LalrpopError.ParseError;
                };
                if (len >= cap) {
                    let next = unsafe { alloc.alloc(usize, cap * 2) } catch {
                        unsafe { alloc.free(buf); }
                        return LalrpopError.OutOfMemory;
                    };
                    let i: usize = 0;
                    while (i < len) {
                        next[i] = buf[i];
                        i += 1;
                    }
                    unsafe { alloc.free(buf); }
                    buf = next;
                    cap *= 2;
                }
                buf[len] = s_id;
                len += 1;
            }
            let end_tok = _.expectKind(TokKind.RParen) catch {
                unsafe { alloc.free(buf); }
                return LalrpopError.ParseError;
            };
            let kids = unsafe { alloc.alloc(usize, len) } catch {
                unsafe { alloc.free(buf); }
                return LalrpopError.OutOfMemory;
            };
            let i: usize = 0;
            while (i < len) {
                kids[i] = buf[i];
                i += 1;
            }
            unsafe { alloc.free(buf); }
            return try _.pushSymbol(alloc, AstSymbol {
                span: Span.new(start, end_tok.span.end),
                kind: SymbolKind.Choose,
                text: "()",
                binding_name: "",
                repeat_op: RepeatOp.Star,
                children: kids,
            });
        }

        // @L / @R
        if (_.matchKind(TokKind.Lookahead)) {
            let empty = unsafe { alloc.alloc(usize, 0) } catch return LalrpopError.OutOfMemory;
            return try _.pushSymbol(alloc, AstSymbol {
                span: tok.span,
                kind: SymbolKind.Lookahead,
                text: "@L",
                binding_name: "",
                repeat_op: RepeatOp.Star,
                children: empty,
            });
        }
        if (_.matchKind(TokKind.Lookbehind)) {
            let empty = unsafe { alloc.alloc(usize, 0) } catch return LalrpopError.OutOfMemory;
            return try _.pushSymbol(alloc, AstSymbol {
                span: tok.span,
                kind: SymbolKind.Lookbehind,
                text: "@R",
                binding_name: "",
                repeat_op: RepeatOp.Star,
                children: empty,
            });
        }
        // Error recovery `!`
        if (_.matchKind(TokKind.Bang)) {
            let empty = unsafe { alloc.alloc(usize, 0) } catch return LalrpopError.OutOfMemory;
            return try _.pushSymbol(alloc, AstSymbol {
                span: tok.span,
                kind: SymbolKind.ErrorRecovery,
                text: "!",
                binding_name: "",
                repeat_op: RepeatOp.Star,
                children: empty,
            });
        }
        // Quoted terminal "..."
        if (_.matchKind(TokKind.StringLiteral)) {
            let empty = unsafe { alloc.alloc(usize, 0) } catch return LalrpopError.OutOfMemory;
            return try _.pushSymbol(alloc, AstSymbol {
                span: tok.span,
                kind: SymbolKind.TerminalQuoted,
                text: stripQuotes(tok.text),
                binding_name: "",
                repeat_op: RepeatOp.Star,
                children: empty,
            });
        }
        // Regex terminal r"..."
        if (_.matchKind(TokKind.RegexLiteral)) {
            let empty = unsafe { alloc.alloc(usize, 0) } catch return LalrpopError.OutOfMemory;
            return try _.pushSymbol(alloc, AstSymbol {
                span: tok.span,
                kind: SymbolKind.TerminalRegex,
                text: tok.text,
                binding_name: "",
                repeat_op: RepeatOp.Star,
                children: empty,
            });
        }
        // Nonterminal or MacroCall: Name or Name<Arg1, Arg2>
        if (_.matchKind(TokKind.Id)) {
            if (_.matchKind(TokKind.LAngle)) {
                let cap: usize = 4;
                let buf = unsafe { alloc.alloc(usize, cap) } catch return LalrpopError.OutOfMemory;
                let len: usize = 0;
                while (!_.check(TokKind.Eof) && !_.check(TokKind.RAngle)) {
                    let arg_id = _.parseSymbol(alloc) catch {
                        unsafe { alloc.free(buf); }
                        return LalrpopError.ParseError;
                    };
                    if (len >= cap) {
                        let next = unsafe { alloc.alloc(usize, cap * 2) } catch {
                            unsafe { alloc.free(buf); }
                            return LalrpopError.OutOfMemory;
                        };
                        let i: usize = 0;
                        while (i < len) {
                            next[i] = buf[i];
                            i += 1;
                        }
                        unsafe { alloc.free(buf); }
                        buf = next;
                        cap *= 2;
                    }
                    buf[len] = arg_id;
                    len += 1;
                    let _c = _.matchKind(TokKind.Comma);
                }
                let end_tok = _.expectKind(TokKind.RAngle) catch {
                    unsafe { alloc.free(buf); }
                    return LalrpopError.ParseError;
                };
                let kids = unsafe { alloc.alloc(usize, len) } catch {
                    unsafe { alloc.free(buf); }
                    return LalrpopError.OutOfMemory;
                };
                let i: usize = 0;
                while (i < len) {
                    kids[i] = buf[i];
                    i += 1;
                }
                unsafe { alloc.free(buf); }
                return try _.pushSymbol(alloc, AstSymbol {
                    span: Span.new(tok.span.start, end_tok.span.end),
                    kind: SymbolKind.MacroCall,
                    text: tok.text,
                    binding_name: "",
                    repeat_op: RepeatOp.Star,
                    children: kids,
                });
            }
            let empty = unsafe { alloc.alloc(usize, 0) } catch return LalrpopError.OutOfMemory;
            return try _.pushSymbol(alloc, AstSymbol {
                span: tok.span,
                kind: SymbolKind.Nonterminal,
                text: tok.text,
                binding_name: "",
                repeat_op: RepeatOp.Star,
                children: empty,
            });
        }
        return LalrpopError.ParseError;
    }

    fn parseAlternative(*_, alloc: std.mem.Allocator): LalrpopError!AstAlternative {
        let attrs = try _.parseAttributes(alloc);
        let start = _.peek(0).span.start;

        let prec: i32 = 0;
        let has_prec = false;
        let assoc = Associativity.None;
        let ai: usize = 0;
        while (ai < attrs.len) {
            if (strEq(attrs[ai].name, "precedence")) {
                has_prec = true;
                prec = parseSmallI32(attrs[ai].arg_val);
            } else if (strEq(attrs[ai].name, "assoc")) {
                if (strEq(attrs[ai].arg_val, "left")) assoc = Associativity.Left;
                else if (strEq(attrs[ai].arg_val, "right")) assoc = Associativity.Right;
                else if (strEq(attrs[ai].arg_val, "all")) assoc = Associativity.All;
            }
            ai += 1;
        }

        let cap: usize = 8;
        let syms = unsafe { alloc.alloc(usize, cap) } catch {
            unsafe { alloc.free(attrs); }
            return LalrpopError.OutOfMemory;
        };
        let len: usize = 0;

        while (!_.check(TokKind.Eof) &&
            !_.check(TokKind.Comma) &&
            !_.check(TokKind.Semi) &&
            !_.check(TokKind.RBrace) &&
            !_.check(TokKind.EqualsGreaterCode) &&
            !_.check(TokKind.EqualsGreaterQuestionCode) &&
            !_.check(TokKind.EqualsGreaterLookahead) &&
            !_.check(TokKind.EqualsGreaterLookbehind))
        {
            let s_id = _.parseSymbol(alloc) catch {
                unsafe { alloc.free(syms); }
                unsafe { alloc.free(attrs); }
                return LalrpopError.ParseError;
            };
            if (len >= cap) {
                let next = unsafe { alloc.alloc(usize, cap * 2) } catch {
                    unsafe { alloc.free(syms); }
                    unsafe { alloc.free(attrs); }
                    return LalrpopError.OutOfMemory;
                };
                let i: usize = 0;
                while (i < len) {
                    next[i] = syms[i];
                    i += 1;
                }
                unsafe { alloc.free(syms); }
                syms = next;
                cap *= 2;
            }
            syms[len] = s_id;
            len += 1;
        }

        let act_kind = ActionKind.None;
        let act_code: []const u8 = "";
        let end_pos = _.peek(0).span.start;
        if (_.check(TokKind.EqualsGreaterCode)) {
            let t = _.advance();
            act_kind = ActionKind.User;
            act_code = t.text;
            end_pos = t.span.end;
        } else if (_.check(TokKind.EqualsGreaterQuestionCode)) {
            let t = _.advance();
            act_kind = ActionKind.Fallible;
            act_code = t.text;
            end_pos = t.span.end;
        } else if (_.check(TokKind.EqualsGreaterLookahead)) {
            let t = _.advance();
            act_kind = ActionKind.Lookahead;
            end_pos = t.span.end;
        } else if (_.check(TokKind.EqualsGreaterLookbehind)) {
            let t = _.advance();
            act_kind = ActionKind.Lookbehind;
            end_pos = t.span.end;
        }

        let out_syms = unsafe { alloc.alloc(usize, len) } catch {
            unsafe { alloc.free(syms); }
            unsafe { alloc.free(attrs); }
            return LalrpopError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < len) {
            out_syms[i] = syms[i];
            i += 1;
        }
        unsafe { alloc.free(syms); }
        return AstAlternative {
            span: Span.new(start, end_pos),
            attrs: attrs,
            symbols: out_syms,
            action_kind: act_kind,
            action_code: act_code,
            precedence: prec,
            has_precedence: has_prec,
            assoc: assoc,
        };
    }

    fn parseNonterminal(*_, alloc: std.mem.Allocator): LalrpopError!void {
        let attrs = try _.parseAttributes(alloc);
        let is_inline = false;
        let i: usize = 0;
        while (i < attrs.len) {
            if (strEq(attrs[i].name, "inline")) is_inline = true;
            i += 1;
        }
        unsafe { alloc.free(attrs); }

        let start = _.peek(0).span.start;
        let vis = Visibility.Private;
        if (_.matchKind(TokKind.KwPub)) {
            vis = Visibility.Pub;
            if (_.matchKind(TokKind.LParen)) {
                if (_.matchKind(TokKind.KwCrate)) vis = Visibility.PubCrate;
                else if (_.matchKind(TokKind.KwSuper)) vis = Visibility.PubSuper;
                while (!_.check(TokKind.Eof) && !_.check(TokKind.RParen)) {
                    let _t = _.advance();
                }
                let _rp = _.matchKind(TokKind.RParen);
            }
        }

        let name_tok = try _.expectKind(TokKind.Id);

        // Optional macro parameters <T, U>
        let arg_cap: usize = 4;
        let arg_buf = unsafe { alloc.alloc([]const u8, arg_cap) } catch return LalrpopError.OutOfMemory;
        let arg_len: usize = 0;
        if (_.matchKind(TokKind.LAngle)) {
            while (!_.check(TokKind.Eof) && !_.check(TokKind.RAngle)) {
                let atok = _.advance();
                if (arg_len >= arg_cap) {
                    let next = unsafe { alloc.alloc([]const u8, arg_cap * 2) } catch {
                        unsafe { alloc.free(arg_buf); }
                        return LalrpopError.OutOfMemory;
                    };
                    let k: usize = 0;
                    while (k < arg_len) {
                        next[k] = arg_buf[k];
                        k += 1;
                    }
                    unsafe { alloc.free(arg_buf); }
                    arg_buf = next;
                    arg_cap *= 2;
                }
                arg_buf[arg_len] = atok.text;
                arg_len += 1;
                let _c = _.matchKind(TokKind.Comma);
            }
            let _ra = _.expectKind(TokKind.RAngle) catch {
                unsafe { alloc.free(arg_buf); }
                return LalrpopError.ParseError;
            };
        }
        let args = unsafe { alloc.alloc([]const u8, arg_len) } catch {
            unsafe { alloc.free(arg_buf); }
            return LalrpopError.OutOfMemory;
        };
        i = 0;
        while (i < arg_len) {
            args[i] = arg_buf[i];
            i += 1;
        }
        unsafe { alloc.free(arg_buf); }

        // Optional `: ReturnType`
        let type_decl: []const u8 = "()";
        if (_.matchKind(TokKind.Colon)) {
            let t_start = _.peek(0).span.start;
            while (!_.check(TokKind.Eof) && !_.check(TokKind.Equals)) {
                let _t = _.advance();
            }
            let t_end = _.peek(0).span.start;
            type_decl = _.source[t_start..t_end];
        }

        let _eq = _.expectKind(TokKind.Equals) catch {
            unsafe { alloc.free(args); }
            return LalrpopError.ParseError;
        };

        // Either `{ alt1, alt2, ... }` or single `alt;`
        let alt_cap: usize = 8;
        let alt_buf = unsafe { alloc.alloc(AstAlternative, alt_cap) } catch {
            unsafe { alloc.free(args); }
            return LalrpopError.OutOfMemory;
        };
        let alt_len: usize = 0;

        if (_.matchKind(TokKind.LBrace)) {
            while (!_.check(TokKind.Eof) && !_.check(TokKind.RBrace)) {
                let alt = _.parseAlternative(alloc) catch {
                    unsafe { alloc.free(alt_buf); }
                    unsafe { alloc.free(args); }
                    return LalrpopError.ParseError;
                };
                if (alt_len >= alt_cap) {
                    let next = unsafe { alloc.alloc(AstAlternative, alt_cap * 2) } catch {
                        unsafe { alloc.free(alt_buf); }
                        unsafe { alloc.free(args); }
                        return LalrpopError.OutOfMemory;
                    };
                    let k: usize = 0;
                    while (k < alt_len) {
                        next[k] = alt_buf[k];
                        k += 1;
                    }
                    unsafe { alloc.free(alt_buf); }
                    alt_buf = next;
                    alt_cap *= 2;
                }
                alt_buf[alt_len] = alt;
                alt_len += 1;
                let _c = _.matchKind(TokKind.Comma);
            }
            let _rb = _.expectKind(TokKind.RBrace) catch {
                unsafe { alloc.free(alt_buf); }
                unsafe { alloc.free(args); }
                return LalrpopError.ParseError;
            };
            let _semi = _.matchKind(TokKind.Semi);
        } else {
            let alt = _.parseAlternative(alloc) catch {
                unsafe { alloc.free(alt_buf); }
                unsafe { alloc.free(args); }
                return LalrpopError.ParseError;
            };
            alt_buf[0] = alt;
            alt_len = 1;
            let _semi = _.matchKind(TokKind.Semi);
        }

        let alts = unsafe { alloc.alloc(AstAlternative, alt_len) } catch {
            unsafe { alloc.free(alt_buf); }
            unsafe { alloc.free(args); }
            return LalrpopError.OutOfMemory;
        };
        i = 0;
        while (i < alt_len) {
            alts[i] = alt_buf[i];
            i += 1;
        }
        unsafe { alloc.free(alt_buf); }

        let end_pos = _.peek(0).span.start;
        try _.pushNonterminal(alloc, AstNonterminal {
            span: Span.new(start, end_pos),
            visibility: vis,
            name: name_tok.text,
            args: args,
            type_decl: type_decl,
            is_inline: is_inline,
            alternatives: alts,
        });
    }

    /// Parse the entire `.lalrpop` token stream into an `AstGrammar`.
    pub fn parseGrammar(*_, alloc: std.mem.Allocator): LalrpopError!AstGrammar {
        while (!_.check(TokKind.Eof)) {
            if (_.check(TokKind.KwUse)) {
                try _.parseUse(alloc);
            } else if (_.check(TokKind.KwGrammar)) {
                try _.parseGrammarHeader(alloc);
            } else if (_.check(TokKind.KwMatch)) {
                try _.parseMatchBlock(alloc);
            } else if (_.check(TokKind.KwExtern)) {
                try _.parseExternBlock(alloc);
            } else {
                try _.parseNonterminal(alloc);
            }
        }

        // Shrink-wrap arenas into exact slices
        let uses_out = unsafe { alloc.alloc([]const u8, _.uses_len) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < _.uses_len) {
            uses_out[i] = _.uses[i];
            i += 1;
        }
        unsafe { alloc.free(_.uses); }

        let params_out = unsafe { alloc.alloc([]const u8, _.params_len) } catch return LalrpopError.OutOfMemory;
        i = 0;
        while (i < _.params_len) {
            params_out[i] = _.params[i];
            i += 1;
        }
        unsafe { alloc.free(_.params); }

        let match_out = unsafe { alloc.alloc(MatchRule, _.match_len) } catch return LalrpopError.OutOfMemory;
        i = 0;
        while (i < _.match_len) {
            match_out[i] = _.match_rules[i];
            i += 1;
        }
        unsafe { alloc.free(_.match_rules); }

        let extern_out = unsafe { alloc.alloc(ExternTokenRule, _.extern_len) } catch return LalrpopError.OutOfMemory;
        i = 0;
        while (i < _.extern_len) {
            extern_out[i] = _.extern_rules[i];
            i += 1;
        }
        unsafe { alloc.free(_.extern_rules); }

        let nts_out = unsafe { alloc.alloc(AstNonterminal, _.nts_len) } catch return LalrpopError.OutOfMemory;
        i = 0;
        while (i < _.nts_len) {
            nts_out[i] = _.nts[i];
            i += 1;
        }
        unsafe { alloc.free(_.nts); }

        let syms_out = unsafe { alloc.alloc(AstSymbol, _.syms_len) } catch return LalrpopError.OutOfMemory;
        i = 0;
        while (i < _.syms_len) {
            syms_out[i] = _.syms[i];
            i += 1;
        }
        unsafe { alloc.free(_.syms); }

        return AstGrammar {
            prefix: "__",
            uses: uses_out,
            grammar_params: params_out,
            match_rules: match_out,
            extern_rules: extern_out,
            extern_location_type: _.extern_loc,
            extern_error_type: _.extern_err,
            nonterminals: nts_out,
            symbols: syms_out,
        };
    }
}

fn parseSmallI32(s: []const u8): i32 {
    let acc: i32 = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] >= '0' && s[i] <= '9') {
            acc = acc * 10 + @as(i32, @intCast(s[i] - '0'));
        }
        i += 1;
    }
    return acc;
}

/// Top-level convenience function: tokenize and parse a `.lalrpop` grammar source string.
pub fn parseLalrpopGrammar(alloc: std.mem.Allocator, source: []const u8): LalrpopError!AstGrammar {
    let tokens = try Tokenizer.tokenizeAll(alloc, source);
    defer { unsafe { alloc.free(tokens); } }
    let parser = try GrammarParser.init(alloc, source, tokens);
    return try parser.parseGrammar(alloc);
}
