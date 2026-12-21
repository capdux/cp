// packages/lalrpop/src/grammar_ast.cp
// Ported from lalrpop@0.23.2 `src/grammar/{parse_tree,pattern,repr,consts,free_variables}.rs`
// Complete Parse Tree AST for `.lalrpop` grammars AND Normalized Grammar IR (`NormGrammar`)
// consumed by the LR(1)/LALR(1) automaton builder and code generators.

import { LalrpopError, Span, strEq, Interner } from "./session.cp";

// ============================================================================
// Parse Tree AST (`src/grammar/parse_tree.rs`)
// ============================================================================

pub enum Visibility {
    Private,
    Pub,
    PubCrate,
    PubSuper,
}

pub enum Associativity {
    None,
    Left,
    Right,
    All,
}

pub struct Attribute {
    span: Span;
    name: []const u8;
    arg_key: []const u8;
    arg_val: []const u8;
}

pub enum RepeatOp {
    Star,
    Plus,
    Question,
}

pub enum SymbolKind {
    TerminalQuoted,
    TerminalRegex,
    Nonterminal,
    MacroCall,
    Repeat,
    Choose,
    Name,
    Lookahead,
    Lookbehind,
    ErrorRecovery,
}

/// A symbol inside an alternative RHS (supports nested EBNF, macro calls, named captures).
pub struct AstSymbol {
    span: Span;
    kind: SymbolKind;
    text: []const u8;
    binding_name: []const u8;
    repeat_op: RepeatOp;
    /// Indices into `AstArena.symbols` for child symbols (macro args, repeat inner, tuple).
    children: []usize;
}

pub enum ActionKind {
    None,
    User,
    Fallible,
    Lookahead,
    Lookbehind,
}

/// A single production alternative inside a nonterminal definition.
pub struct AstAlternative {
    span: Span;
    attrs: []Attribute;
    symbols: []usize;
    action_kind: ActionKind;
    action_code: []const u8;
    precedence: i32;
    has_precedence: bool;
    assoc: Associativity;
}

/// A nonterminal or macro definition: `pub Expr<T>: i64 = { ... };`
pub struct AstNonterminal {
    span: Span;
    visibility: Visibility;
    name: []const u8;
    args: [][]const u8;
    type_decl: []const u8;
    is_inline: bool;
    alternatives: []AstAlternative;
}

/// A `match { ... }` token rule entry.
pub struct MatchRule {
    span: Span;
    is_regex: bool;
    pattern: []const u8;
    is_skip: bool;
    alias: []const u8;
    priority: usize;
}

/// An `extern { enum Tok { ... } }` mapping entry.
pub struct ExternTokenRule {
    span: Span;
    terminal_name: []const u8;
    pattern_code: []const u8;
}

/// Top-level parsed `.lalrpop` grammar AST.
pub struct AstGrammar {
    prefix: []const u8;
    uses: [][]const u8;
    grammar_params: [][]const u8;
    match_rules: []MatchRule;
    extern_rules: []ExternTokenRule;
    extern_location_type: []const u8;
    extern_error_type: []const u8;
    nonterminals: []AstNonterminal;
    /// Flat arena of `AstSymbol` nodes referenced by index.
    symbols: []AstSymbol;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.uses); }
        unsafe { alloc.free(_.grammar_params); }
        unsafe { alloc.free(_.match_rules); }
        unsafe { alloc.free(_.extern_rules); }
        let i: usize = 0;
        while (i < _.nonterminals.len) {
            unsafe { alloc.free(_.nonterminals[i].args); }
            let j: usize = 0;
            while (j < _.nonterminals[i].alternatives.len) {
                unsafe { alloc.free(_.nonterminals[i].alternatives[j].attrs); }
                unsafe { alloc.free(_.nonterminals[i].alternatives[j].symbols); }
                j += 1;
            }
            unsafe { alloc.free(_.nonterminals[i].alternatives); }
            i += 1;
        }
        unsafe { alloc.free(_.nonterminals); }
        i = 0;
        while (i < _.symbols.len) {
            unsafe { alloc.free(_.symbols[i].children); }
            i += 1;
        }
        unsafe { alloc.free(_.symbols); }
    }

    pub fn findNonterminal(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.nonterminals.len) {
            if (strEq(_.nonterminals[i].name, name)) return i;
            i += 1;
        }
        return null;
    }
}

// ============================================================================
// Normalized Grammar IR (`src/grammar/repr.rs`)
// Compact integer-indexed representation used by LR(1)/LALR(1) & Codegen.
// ============================================================================

/// Distinguishes a terminal token from a nonterminal symbol in a normalized production RHS.
pub enum NormSymbolKind {
    Terminal,
    Nonterminal,
}

pub struct NormSymbol {
    kind: NormSymbolKind;
    id: usize;

    pub static fn terminal(id: usize): NormSymbol {
        return NormSymbol { kind: NormSymbolKind.Terminal, id: id };
    }

    pub static fn nonterminal(id: usize): NormSymbol {
        return NormSymbol { kind: NormSymbolKind.Nonterminal, id: id };
    }

    pub fn isTerminal(): bool {
        switch (_.kind) {
            NormSymbolKind.Terminal => return true,
            NormSymbolKind.Nonterminal => return false,
        }
    }

    pub fn eq(other: NormSymbol): bool {
        return _.isTerminal() == other.isTerminal() && _.id == other.id;
    }
}

/// Terminal descriptor in normalized grammar.
pub struct TerminalInfo {
    id: usize;
    name: []const u8;
    pattern: []const u8;
    is_regex: bool;
    is_eof: bool;
    is_error: bool;
    priority: usize;
}

/// Nonterminal descriptor in normalized grammar.
pub struct NonterminalInfo {
    id: usize;
    name: []const u8;
    type_name: []const u8;
    is_public: bool;
    is_synthetic: bool;
    start_symbol_idx: usize?;
}

/// Normalized production: `lhs -> rhs[0] rhs[1] ... rhs[k-1]` with action & span.
pub struct Production {
    id: usize;
    lhs: usize;
    rhs: []NormSymbol;
    action_id: usize;
    action_code: []const u8;
    is_fallible: bool;
    span: Span;

    pub fn rhsLen(): usize {
        return _.rhs.len;
    }
}

/// Complete normalized grammar ready for FIRST/FOLLOW, LR(1)/LALR(1), and codegen.
pub struct NormGrammar {
    interner: Interner;
    terminals: []TerminalInfo;
    nonterminals: []NonterminalInfo;
    productions: []Production;
    /// Index of the special EOF terminal (`$`).
    eof_terminal: usize;
    /// Index of the augmented start nonterminal (`__Start -> Start`).
    augmented_start_nt: usize;
    /// Index of the primary public nonterminal (`Start`).
    public_start_nt: usize;
    /// Index of the augmented start production (`__Start -> Start`).
    start_production: usize;
    uses: [][]const u8;
    grammar_params: [][]const u8;
    match_rules: []MatchRule;

    pub fn deinit(alloc: std.mem.Allocator) {
        _.interner.deinit(alloc);
        unsafe { alloc.free(_.terminals); }
        unsafe { alloc.free(_.nonterminals); }
        let i: usize = 0;
        while (i < _.productions.len) {
            unsafe { alloc.free(_.productions[i].rhs); }
            i += 1;
        }
        unsafe { alloc.free(_.productions); }
        unsafe { alloc.free(_.uses); }
        unsafe { alloc.free(_.grammar_params); }
        unsafe { alloc.free(_.match_rules); }
    }

    pub fn numTerminals(): usize {
        return _.terminals.len;
    }

    pub fn numNonterminals(): usize {
        return _.nonterminals.len;
    }

    pub fn numProductions(): usize {
        return _.productions.len;
    }

    pub fn terminalName(id: usize): []const u8 {
        if (id >= _.terminals.len) return "<invalid-term>";
        return _.terminals[id].name;
    }

    pub fn nonterminalName(id: usize): []const u8 {
        if (id >= _.nonterminals.len) return "<invalid-nt>";
        return _.nonterminals[id].name;
    }

    pub fn symbolName(sym: NormSymbol): []const u8 {
        if (sym.isTerminal()) return _.terminalName(sym.id);
        return _.nonterminalName(sym.id);
    }

    pub fn findTerminal(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.terminals.len) {
            if (strEq(_.terminals[i].name, name)) return i;
            i += 1;
        }
        return null;
    }

    pub fn findNonterminal(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.nonterminals.len) {
            if (strEq(_.nonterminals[i].name, name)) return i;
            i += 1;
        }
        return null;
    }
}
