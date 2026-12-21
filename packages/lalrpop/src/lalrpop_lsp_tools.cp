// packages/lalrpop/src/lalrpop_lsp_tools.cp
// IDE & Language Server Protocol (LSP) tooling primitives for `.lalrpop` grammars:
// - Document symbol outline extraction (`extractGrammarOutline`)
// - Go-to-definition (`findSymbolDefinition`) & Find-all-references (`findSymbolReferences`)
// - Hover documentation card (`formatNonterminalHover`) showing type, visibility, FIRST/FOLLOW, and productions
// - Context-aware keyword, attribute, and nonterminal completion suggestions (`suggestCompletions`)

import { LalrpopError, Span, FileText, StringBuf, strEq, strStartsWith } from "./session.cp";
import { Visibility, SymbolKind, AstGrammar, NormGrammar } from "./grammar_ast.cp";
import { FirstSets, FollowSets } from "./lr1_first_follow.cp";

pub enum OutlineKind {
    Nonterminal,
    Macro,
    MatchBlock,
    ExternBlock,
}

pub struct GrammarOutlineItem {
    name: []const u8;
    kind: OutlineKind;
    span: Span;
    is_public: bool;
    num_alternatives: usize;
}

/// Extract editor document outline items from a parsed `AstGrammar`.
pub fn extractGrammarOutline(alloc: std.mem.Allocator, ast: *const AstGrammar): LalrpopError![]GrammarOutlineItem {
    let out = unsafe { alloc.alloc(GrammarOutlineItem, ast.nonterminals.len) } catch return LalrpopError.OutOfMemory;
    let i: usize = 0;
    while (i < ast.nonterminals.len) {
        let nt = ast.nonterminals[i];
        out[i] = GrammarOutlineItem {
            name: nt.name,
            kind: if (nt.args.len > 0) OutlineKind.Macro else OutlineKind.Nonterminal,
            span: nt.span,
            is_public: @intFromEnum(nt.visibility) != @intFromEnum(Visibility.Private),
            num_alternatives: nt.alternatives.len,
        };
        i += 1;
    }
    return out;
}

/// Go-to-definition: find the defining `Span` of a nonterminal or macro by name.
pub fn findSymbolDefinition(ast: *const AstGrammar, name: []const u8): Span? {
    let idx = ast.findNonterminal(name);
    if (idx == null) return null;
    return ast.nonterminals[idx.?].span;
}

/// Find all reference spans where nonterminal or macro `name` is used in RHS alternatives.
pub fn findSymbolReferences(alloc: std.mem.Allocator, ast: *const AstGrammar, name: []const u8): LalrpopError![]Span {
    let count: usize = 0;
    let i: usize = 0;
    while (i < ast.symbols.len) {
        let sym = ast.symbols[i];
        if ((@intFromEnum(sym.kind) == @intFromEnum(SymbolKind.Nonterminal) ||
            @intFromEnum(sym.kind) == @intFromEnum(SymbolKind.MacroCall)) && strEq(sym.text, name))
        {
            count += 1;
        }
        i += 1;
    }
    let out = unsafe { alloc.alloc(Span, count) } catch return LalrpopError.OutOfMemory;
    let pos: usize = 0;
    i = 0;
    while (i < ast.symbols.len) {
        let sym = ast.symbols[i];
        if ((@intFromEnum(sym.kind) == @intFromEnum(SymbolKind.Nonterminal) ||
            @intFromEnum(sym.kind) == @intFromEnum(SymbolKind.MacroCall)) && strEq(sym.text, name))
        {
            out[pos] = sym.span;
            pos += 1;
        }
        i += 1;
    }
    return out;
}

/// Generate a rich hover card for nonterminal `name` combining its type, nullability, FIRST, and FOLLOW sets.
pub fn formatNonterminalHover(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    firsts: *const FirstSets,
    follows: *const FollowSets,
    name: []const u8,
): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);

    let nt_opt = grammar.findNonterminal(name);
    if (nt_opt == null) {
        try sb.pushStr(alloc, "Unknown nonterminal: ");
        try sb.pushStr(alloc, name);
        return try sb.toOwnedSlice(alloc);
    }
    let nt_id = nt_opt.?;
    let info = grammar.nonterminals[nt_id];

    try sb.pushStr(alloc, if (info.is_public) "pub nonterminal " else "nonterminal ");
    try sb.pushStr(alloc, info.name);
    try sb.pushStr(alloc, ": ");
    try sb.pushStr(alloc, info.type_name);
    try sb.pushStr(alloc, "\nNullable: ");
    try sb.pushStr(alloc, if (firsts.isNullable(nt_id)) "yes" else "no");

    // Count productions for this nonterminal
    let p_cnt: usize = 0;
    let p: usize = 0;
    while (p < grammar.productions.len) {
        if (grammar.productions[p].lhs == nt_id) p_cnt += 1;
        p += 1;
    }
    try sb.pushStr(alloc, " | Productions: ");
    try sb.pushUsize(alloc, p_cnt);

    try sb.pushStr(alloc, "\nFIRST:  {");
    let sep = false;
    let tid: usize = 0;
    while (tid < grammar.numTerminals()) {
        if (firsts.first_nt[nt_id].contains(tid)) {
            if (sep) try sb.pushStr(alloc, ", ");
            try sb.pushStr(alloc, grammar.terminalName(tid));
            sep = true;
        }
        tid += 1;
    }
    try sb.pushStr(alloc, "}\nFOLLOW: {");
    sep = false;
    tid = 0;
    while (tid < grammar.numTerminals()) {
        if (follows.follow_nt[nt_id].contains(tid)) {
            if (sep) try sb.pushStr(alloc, ", ");
            try sb.pushStr(alloc, grammar.terminalName(tid));
            sep = true;
        }
        tid += 1;
    }
    try sb.pushStr(alloc, "}\n");
    return try sb.toOwnedSlice(alloc);
}

/// Context-aware completion candidate for `.lalrpop` editors.
pub struct CompletionCandidate {
    label: []const u8;
    detail: []const u8;
}

/// Suggest matching keywords, attributes, and defined nonterminals starting with `prefix`.
pub fn suggestCompletions(
    alloc: std.mem.Allocator,
    ast: *const AstGrammar,
    prefix: []const u8,
): LalrpopError![]CompletionCandidate {
    let kws: [8][]const u8 = ["grammar", "match", "else", "extern", "enum", "pub", "use", "type"];
    let cap: usize = @as(usize, 16) + ast.nonterminals.len;
    let buf = unsafe { alloc.alloc(CompletionCandidate, cap) } catch return LalrpopError.OutOfMemory;
    let len: usize = 0;

    let i: usize = 0;
    while (i < kws.len) {
        if (strStartsWith(kws[i], prefix)) {
            buf[len] = CompletionCandidate { label: kws[i], detail: "keyword" };
            len += 1;
        }
        i += 1;
    }

    i = 0;
    while (i < ast.nonterminals.len) {
        let nt = ast.nonterminals[i];
        if (strStartsWith(nt.name, prefix)) {
            buf[len] = CompletionCandidate {
                label: nt.name,
                detail: if (nt.args.len > 0) "macro" else "nonterminal",
            };
            len += 1;
        }
        i += 1;
    }

    let out = unsafe { alloc.alloc(CompletionCandidate, len) } catch {
        unsafe { alloc.free(buf); }
        return LalrpopError.OutOfMemory;
    };
    i = 0;
    while (i < len) {
        out[i] = buf[i];
        i += 1;
    }
    unsafe { alloc.free(buf); }
    return out;
}
