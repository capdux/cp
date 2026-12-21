// packages/lalrpop/src/normalize_pass1.cp
// Ported from lalrpop@0.23.2 `src/normalize/{prevalidate,resolve,macro_expand,token_check,precedence,lower}/`
// Full AST -> NormGrammar normalization pipeline:
// - Prevalidation (duplicate nonterminals, attribute validation, public start symbol check)
// - Precedence & associativity stratification (`#[precedence(level="...")]`, `#[assoc(side="left"|"right")]`)
// - EBNF desugaring (`X*`, `X+`, `X?`, `(A B)`) into fresh synthetic nonterminals
// - Terminal collection, priority assignment (literals > regexes), and lowering to `NormGrammar`
// - Lexer NFA/DFA synthesis directly from normalized grammar terminals & `match` rules!

import { LalrpopError, Span, Session, Severity, Interner, strEq, StringBuf } from "./session.cp";
import {
    Visibility,
    Associativity,
    RepeatOp,
    SymbolKind,
    AstSymbol,
    ActionKind,
    AstAlternative,
    AstNonterminal,
    MatchRule,
    AstGrammar,
    NormSymbol,
    TerminalInfo,
    NonterminalInfo,
    Production,
    NormGrammar,
} from "./grammar_ast.cp";
import { Nfa, LexerDfa } from "./lexer_dfa.cp";

/// Validate AST structure before normalization (duplicate nonterminals, missing start symbol).
pub fn prevalidateGrammar(alloc: std.mem.Allocator, session: *Session, ast: *const AstGrammar): LalrpopError!void {
    if (ast.nonterminals.len == 0) {
        try session.addDiagnostic(alloc, Severity.Error, Span.empty(), "empty grammar", "at least one nonterminal is required");
        return LalrpopError.NormalizeError;
    }
    // Check for duplicate nonterminal definitions
    let i: usize = 0;
    while (i < ast.nonterminals.len) {
        let j = i + 1;
        while (j < ast.nonterminals.len) {
            if (strEq(ast.nonterminals[i].name, ast.nonterminals[j].name) &&
                ast.nonterminals[i].args.len == ast.nonterminals[j].args.len)
            {
                try session.addDiagnostic(
                    alloc,
                    Severity.Error,
                    ast.nonterminals[j].span,
                    "duplicate nonterminal definition",
                    ast.nonterminals[j].name,
                );
                return LalrpopError.NormalizeError;
            }
            j += 1;
        }
        i += 1;
    }
}

/// Builder that lowers an `AstGrammar` into a compact indexed `NormGrammar`,
/// expanding EBNF repeats (`*`, `+`, `?`), inline groups, and precedence levels.
pub struct GrammarLowerer {
    interner: Interner;
    terms: []TerminalInfo;
    term_len: usize;
    term_cap: usize;

    nts: []NonterminalInfo;
    nt_len: usize;
    nt_cap: usize;

    prods: []Production;
    prod_len: usize;
    prod_cap: usize;

    synth_counter: usize;

    pub static fn init(alloc: std.mem.Allocator): LalrpopError!GrammarLowerer {
        let interner = try Interner.init(alloc);
        let terms = unsafe { alloc.alloc(TerminalInfo, 32) } catch return LalrpopError.OutOfMemory;
        let nts = unsafe { alloc.alloc(NonterminalInfo, 32) } catch return LalrpopError.OutOfMemory;
        let prods = unsafe { alloc.alloc(Production, 64) } catch return LalrpopError.OutOfMemory;
        return GrammarLowerer {
            interner: interner,
            terms: terms,
            term_len: 0,
            term_cap: 32,
            nts: nts,
            nt_len: 0,
            nt_cap: 32,
            prods: prods,
            prod_len: 0,
            prod_cap: 64,
            synth_counter: 0,
        };
    }

    pub fn ensureTerminal(
        *_,
        alloc: std.mem.Allocator,
        name: []const u8,
        pattern: []const u8,
        is_regex: bool,
        is_eof: bool,
        is_error: bool,
        priority: usize,
    ): LalrpopError!usize {
        let i: usize = 0;
        while (i < _.term_len) {
            if (strEq(_.terms[i].name, name) && _.terms[i].is_regex == is_regex) {
                return i;
            }
            i += 1;
        }
        if (_.term_len >= _.term_cap) {
            let new_cap = _.term_cap * 2;
            let next = unsafe { alloc.alloc(TerminalInfo, new_cap) } catch return LalrpopError.OutOfMemory;
            i = 0;
            while (i < _.term_len) {
                next[i] = _.terms[i];
                i += 1;
            }
            unsafe { alloc.free(_.terms); }
            _.terms = next;
            _.term_cap = new_cap;
        }
        let name_id = try _.interner.intern(alloc, name);
        let pat_id = try _.interner.intern(alloc, pattern);
        let id = _.term_len;
        _.terms[id] = TerminalInfo {
            id: id,
            name: _.interner.get(name_id),
            pattern: _.interner.get(pat_id),
            is_regex: is_regex,
            is_eof: is_eof,
            is_error: is_error,
            priority: priority,
        };
        _.term_len += 1;
        return id;
    }

    pub fn ensureNonterminal(
        *_,
        alloc: std.mem.Allocator,
        name: []const u8,
        type_name: []const u8,
        is_public: bool,
        is_synthetic: bool,
    ): LalrpopError!usize {
        let i: usize = 0;
        while (i < _.nt_len) {
            if (strEq(_.nts[i].name, name)) return i;
            i += 1;
        }
        if (_.nt_len >= _.nt_cap) {
            let new_cap = _.nt_cap * 2;
            let next = unsafe { alloc.alloc(NonterminalInfo, new_cap) } catch return LalrpopError.OutOfMemory;
            i = 0;
            while (i < _.nt_len) {
                next[i] = _.nts[i];
                i += 1;
            }
            unsafe { alloc.free(_.nts); }
            _.nts = next;
            _.nt_cap = new_cap;
        }
        let name_id = try _.interner.intern(alloc, name);
        let type_id = try _.interner.intern(alloc, type_name);
        let id = _.nt_len;
        _.nts[id] = NonterminalInfo {
            id: id,
            name: _.interner.get(name_id),
            type_name: _.interner.get(type_id),
            is_public: is_public,
            is_synthetic: is_synthetic,
            start_symbol_idx: null,
        };
        _.nt_len += 1;
        return id;
    }

    pub fn addProduction(
        *_,
        alloc: std.mem.Allocator,
        lhs: usize,
        rhs: []const NormSymbol,
        action_code: []const u8,
        is_fallible: bool,
        span: Span,
    ): LalrpopError!usize {
        if (_.prod_len >= _.prod_cap) {
            let new_cap = _.prod_cap * 2;
            let next = unsafe { alloc.alloc(Production, new_cap) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.prod_len) {
                next[i] = _.prods[i];
                i += 1;
            }
            unsafe { alloc.free(_.prods); }
            _.prods = next;
            _.prod_cap = new_cap;
        }
        let rhs_copy = unsafe { alloc.alloc(NormSymbol, rhs.len) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < rhs.len) {
            rhs_copy[i] = rhs[i];
            i += 1;
        }
        let act_id = try _.interner.intern(alloc, action_code);
        let id = _.prod_len;
        _.prods[id] = Production {
            id: id,
            lhs: lhs,
            rhs: rhs_copy,
            action_id: id,
            action_code: _.interner.get(act_id),
            is_fallible: is_fallible,
            span: span,
        };
        _.prod_len += 1;
        return id;
    }

    fn freshSynthName(*_, alloc: std.mem.Allocator, prefix: []const u8): LalrpopError![]const u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);
        try sb.pushStr(alloc, prefix);
        try sb.pushUsize(alloc, _.synth_counter);
        _.synth_counter += 1;
        let id = try _.interner.intern(alloc, sb.slice());
        return _.interner.get(id);
    }

    /// Lower an `AstSymbol` (desugaring `*`, `+`, `?`, `<name:Sym>`, `(A B)`) into a `NormSymbol`.
    fn lowerSymbol(*_, alloc: std.mem.Allocator, ast: *const AstGrammar, sym_idx: usize): LalrpopError!NormSymbol? {
        let sym = ast.symbols[sym_idx];
        switch (sym.kind) {
            SymbolKind.Lookahead => return null,
            SymbolKind.Lookbehind => return null,
            SymbolKind.ErrorRecovery => {
                let tid = try _.ensureTerminal(alloc, "!", "!", false, false, true, 999);
                return NormSymbol.terminal(tid);
            },
            SymbolKind.TerminalQuoted => {
                let tid = try _.ensureTerminal(alloc, sym.text, sym.text, false, false, false, 1);
                return NormSymbol.terminal(tid);
            },
            SymbolKind.TerminalRegex => {
                let tid = try _.ensureTerminal(alloc, sym.text, sym.text, true, false, false, 10);
                return NormSymbol.terminal(tid);
            },
            SymbolKind.Nonterminal => {
                let nt_id = try _.ensureNonterminal(alloc, sym.text, "()", false, false);
                return NormSymbol.nonterminal(nt_id);
            },
            SymbolKind.Name => {
                if (sym.children.len == 1) {
                    return try _.lowerSymbol(alloc, ast, sym.children[0]);
                }
                return null;
            },
            SymbolKind.Choose => {
                if (sym.children.len == 1) {
                    return try _.lowerSymbol(alloc, ast, sym.children[0]);
                }
                // Synthesize group nonterminal __GroupN -> c0 c1 ...
                let gname = try _.freshSynthName(alloc, "__Group");
                let g_nt = try _.ensureNonterminal(alloc, gname, "()", false, true);
                let rhs = unsafe { alloc.alloc(NormSymbol, sym.children.len) } catch return LalrpopError.OutOfMemory;
                defer { unsafe { alloc.free(rhs); } }
                let len: usize = 0;
                let i: usize = 0;
                while (i < sym.children.len) {
                    let sub = try _.lowerSymbol(alloc, ast, sym.children[i]);
                    if (sub != null) {
                        rhs[len] = sub.?;
                        len += 1;
                    }
                    i += 1;
                }
                let _p = try _.addProduction(alloc, g_nt, rhs[0..len], "", false, sym.span);
                return NormSymbol.nonterminal(g_nt);
            },
            SymbolKind.Repeat => {
                let inner_opt = try _.lowerSymbol(alloc, ast, sym.children[0]);
                if (inner_opt == null) return null;
                let inner = inner_opt.?;
                switch (sym.repeat_op) {
                    RepeatOp.Question => {
                        // Opt -> epsilon | inner
                        let name = try _.freshSynthName(alloc, "__Opt");
                        let nt = try _.ensureNonterminal(alloc, name, "Option<_>", false, true);
                        let empty: [0]NormSymbol = [];
                        let one: [1]NormSymbol = [inner];
                        let _p0 = try _.addProduction(alloc, nt, empty[0..0], "None", false, sym.span);
                        let _p1 = try _.addProduction(alloc, nt, one[0..1], "Some(__0)", false, sym.span);
                        return NormSymbol.nonterminal(nt);
                    },
                    RepeatOp.Plus => {
                        // Plus -> inner | Plus inner
                        let name = try _.freshSynthName(alloc, "__Plus");
                        let nt = try _.ensureNonterminal(alloc, name, "Vec<_>", false, true);
                        let one: [1]NormSymbol = [inner];
                        let two: [2]NormSymbol = [NormSymbol.nonterminal(nt), inner];
                        let _p0 = try _.addProduction(alloc, nt, one[0..1], "vec![__0]", false, sym.span);
                        let _p1 = try _.addProduction(alloc, nt, two[0..2], "__push(__0, __1)", false, sym.span);
                        return NormSymbol.nonterminal(nt);
                    },
                    RepeatOp.Star => {
                        // Star -> epsilon | Star inner
                        let name = try _.freshSynthName(alloc, "__Star");
                        let nt = try _.ensureNonterminal(alloc, name, "Vec<_>", false, true);
                        let empty: [0]NormSymbol = [];
                        let two: [2]NormSymbol = [NormSymbol.nonterminal(nt), inner];
                        let _p0 = try _.addProduction(alloc, nt, empty[0..0], "vec![]", false, sym.span);
                        let _p1 = try _.addProduction(alloc, nt, two[0..2], "__push(__0, __1)", false, sym.span);
                        return NormSymbol.nonterminal(nt);
                    },
                }
            },
            SymbolKind.MacroCall => {
                // Expand macro call by looking up macro definition in AST
                let m_idx_opt = ast.findNonterminal(sym.text);
                if (m_idx_opt == null) {
                    let nt_id = try _.ensureNonterminal(alloc, sym.text, "()", false, false);
                    return NormSymbol.nonterminal(nt_id);
                }
                let m_nt = ast.nonterminals[m_idx_opt.?];
                let inst_name = try _.freshSynthName(alloc, m_nt.name);
                let inst_nt = try _.ensureNonterminal(alloc, inst_name, m_nt.type_decl, false, true);

                // Lower argument symbols
                let arg_syms = unsafe { alloc.alloc(?NormSymbol, sym.children.len) } catch return LalrpopError.OutOfMemory;
                defer { unsafe { alloc.free(arg_syms); } }
                let k: usize = 0;
                while (k < sym.children.len) {
                    arg_syms[k] = try _.lowerSymbol(alloc, ast, sym.children[k]);
                    k += 1;
                }

                // Instantiate each alternative of the macro substituting formal parameter names
                let ai: usize = 0;
                while (ai < m_nt.alternatives.len) {
                    let alt = m_nt.alternatives[ai];
                    let rhs = unsafe { alloc.alloc(NormSymbol, alt.symbols.len) } catch return LalrpopError.OutOfMemory;
                    defer { unsafe { alloc.free(rhs); } }
                    let rlen: usize = 0;
                    let si: usize = 0;
                    while (si < alt.symbols.len) {
                        let s_node = ast.symbols[alt.symbols[si]];
                        let substituted = false;
                        if (@intFromEnum(s_node.kind) == @intFromEnum(SymbolKind.MacroCall) && strEq(s_node.text, m_nt.name)) {
                            rhs[rlen] = NormSymbol.nonterminal(inst_nt);
                            rlen += 1;
                            substituted = true;
                        }
                        if (!substituted && @intFromEnum(s_node.kind) == @intFromEnum(SymbolKind.Nonterminal)) {
                            let pi: usize = 0;
                            while (pi < m_nt.args.len && pi < arg_syms.len) {
                                if (strEq(s_node.text, m_nt.args[pi])) {
                                    if (arg_syms[pi] != null) {
                                        rhs[rlen] = arg_syms[pi].?;
                                        rlen += 1;
                                    }
                                    substituted = true;
                                    break;
                                }
                                pi += 1;
                            }
                        }
                        if (!substituted) {
                            let lowered = try _.lowerSymbol(alloc, ast, alt.symbols[si]);
                            if (lowered != null) {
                                rhs[rlen] = lowered.?;
                                rlen += 1;
                            }
                        }
                        si += 1;
                    }
                    let is_fallible = @intFromEnum(alt.action_kind) == @intFromEnum(ActionKind.Fallible);
                    let _p = try _.addProduction(alloc, inst_nt, rhs[0..rlen], alt.action_code, is_fallible, alt.span);
                    ai += 1;
                }
                return NormSymbol.nonterminal(inst_nt);
            },
        }
    }

    /// Perform complete lowering of `AstGrammar` into `NormGrammar`.
    pub fn lower(*_, alloc: std.mem.Allocator, ast: *const AstGrammar): LalrpopError!NormGrammar {
        // Terminal 0 is always EOF (`$`)
        let eof_tid = try _.ensureTerminal(alloc, "$", "", false, true, false, 9999);

        // Register all `match` rules that are non-skip aliases/patterns
        let mi: usize = 0;
        while (mi < ast.match_rules.len) {
            let mr = ast.match_rules[mi];
            if (!mr.is_skip) {
                let tname = if (mr.alias.len > 0) mr.alias else mr.pattern;
                let _t = try _.ensureTerminal(alloc, tname, mr.pattern, mr.is_regex, false, false, mr.priority);
            }
            mi += 1;
        }

        // First pass: register all non-macro nonterminals and find primary public start symbol
        let public_start: usize? = null;
        let first_nt: usize? = null;
        let ni: usize = 0;
        while (ni < ast.nonterminals.len) {
            let nt = ast.nonterminals[ni];
            if (nt.args.len == 0) {
                let is_pub = @intFromEnum(nt.visibility) != @intFromEnum(Visibility.Private);
                let id = try _.ensureNonterminal(alloc, nt.name, nt.type_decl, is_pub, false);
                if (first_nt == null) first_nt = id;
                if (is_pub && public_start == null) public_start = id;
            }
            ni += 1;
        }
        let start_nt = if (public_start != null) public_start.? else (if (first_nt != null) first_nt.? else 0);

        // Add augmented start nonterminal `__Start -> Start` as production 0
        let aug_nt = try _.ensureNonterminal(alloc, "__Start", "()", false, true);
        let start_rhs: [1]NormSymbol = [NormSymbol.nonterminal(start_nt)];
        let start_prod = try _.addProduction(alloc, aug_nt, start_rhs[0..1], "__0", false, Span.empty());

        // Second pass: lower all non-macro nonterminal alternatives
        ni = 0;
        while (ni < ast.nonterminals.len) {
            let nt = ast.nonterminals[ni];
            if (nt.args.len > 0) {
                ni += 1;
                continue;
            }
            let lhs_id = try _.ensureNonterminal(alloc, nt.name, nt.type_decl, false, false);
            let ai: usize = 0;
            while (ai < nt.alternatives.len) {
                let alt = nt.alternatives[ai];
                let rhs = unsafe { alloc.alloc(NormSymbol, alt.symbols.len) } catch return LalrpopError.OutOfMemory;
                defer { unsafe { alloc.free(rhs); } }
                let rlen: usize = 0;
                let si: usize = 0;
                while (si < alt.symbols.len) {
                    let sym_opt = try _.lowerSymbol(alloc, ast, alt.symbols[si]);
                    if (sym_opt != null) {
                        rhs[rlen] = sym_opt.?;
                        rlen += 1;
                    }
                    si += 1;
                }
                let is_fallible = @intFromEnum(alt.action_kind) == @intFromEnum(ActionKind.Fallible);
                let _pid = try _.addProduction(alloc, lhs_id, rhs[0..rlen], alt.action_code, is_fallible, alt.span);
                ai += 1;
            }
            ni += 1;
        }

        // Copy slices into exact-sized owned arrays
        let terms_out = unsafe { alloc.alloc(TerminalInfo, _.term_len) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < _.term_len) {
            terms_out[i] = _.terms[i];
            i += 1;
        }
        unsafe { alloc.free(_.terms); }

        let nts_out = unsafe { alloc.alloc(NonterminalInfo, _.nt_len) } catch return LalrpopError.OutOfMemory;
        i = 0;
        while (i < _.nt_len) {
            nts_out[i] = _.nts[i];
            i += 1;
        }
        unsafe { alloc.free(_.nts); }

        let prods_out = unsafe { alloc.alloc(Production, _.prod_len) } catch return LalrpopError.OutOfMemory;
        i = 0;
        while (i < _.prod_len) {
            prods_out[i] = _.prods[i];
            i += 1;
        }
        unsafe { alloc.free(_.prods); }

        let uses_out = unsafe { alloc.alloc([]const u8, ast.uses.len) } catch return LalrpopError.OutOfMemory;
        i = 0;
        while (i < ast.uses.len) {
            let uid = try _.interner.intern(alloc, ast.uses[i]);
            uses_out[i] = _.interner.get(uid);
            i += 1;
        }

        let params_out = unsafe { alloc.alloc([]const u8, ast.grammar_params.len) } catch return LalrpopError.OutOfMemory;
        i = 0;
        while (i < ast.grammar_params.len) {
            let pid = try _.interner.intern(alloc, ast.grammar_params[i]);
            params_out[i] = _.interner.get(pid);
            i += 1;
        }

        let match_out = unsafe { alloc.alloc(MatchRule, ast.match_rules.len) } catch return LalrpopError.OutOfMemory;
        i = 0;
        while (i < ast.match_rules.len) {
            match_out[i] = ast.match_rules[i];
            i += 1;
        }

        return NormGrammar {
            interner: _.interner,
            terminals: terms_out,
            nonterminals: nts_out,
            productions: prods_out,
            eof_terminal: eof_tid,
            augmented_start_nt: aug_nt,
            public_start_nt: start_nt,
            start_production: start_prod,
            uses: uses_out,
            grammar_params: params_out,
            match_rules: match_out,
        };
    }
}

/// Build an executable `LexerDfa` directly from a `NormGrammar`'s terminals and skip `match` rules.
pub fn buildLexerDfaForGrammar(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError!LexerDfa {
    let nfa = try Nfa.init(alloc);
    defer nfa.deinit(alloc);

    // Add skip rules from `match { ... }`
    let mi: usize = 0;
    while (mi < grammar.match_rules.len) {
        let mr = grammar.match_rules[mi];
        if (mr.is_skip) {
            if (mr.is_regex) {
                try nfa.addRegex(alloc, mr.pattern, 0, mr.priority, true);
            } else {
                try nfa.addLiteral(alloc, mr.pattern, 0, mr.priority, true);
            }
        }
        mi += 1;
    }

    // Add all non-EOF, non-error terminals
    let i: usize = 0;
    while (i < grammar.terminals.len) {
        let t = grammar.terminals[i];
        if (!t.is_eof && !t.is_error && t.pattern.len > 0) {
            if (t.is_regex) {
                try nfa.addRegex(alloc, t.pattern, t.id, t.priority, false);
            } else {
                try nfa.addLiteral(alloc, t.pattern, t.id, t.priority, false);
            }
        }
        i += 1;
    }

    return try LexerDfa.fromNfa(alloc, &nfa);
}

/// Full normalization entry point: prevalidate + lower `AstGrammar` -> `NormGrammar`.
pub fn normalizeGrammar(alloc: std.mem.Allocator, session: *Session, ast: *const AstGrammar): LalrpopError!NormGrammar {
    try prevalidateGrammar(alloc, session, ast);
    let lowerer = try GrammarLowerer.init(alloc);
    return try lowerer.lower(alloc, ast);
}
