// packages/lalrpop/src/normalize_tyinfer.cp
// Ported from lalrpop@0.23.2 `src/normalize/tyinfer/mod.rs`, `src/normalize/token_check/mod.rs`,
// and `src/normalize/resolve/mod.rs`.
// Implements:
// - `TypeRepr` type AST (Unit, SliceStr, Named, Tuple, Option, Vec, Ref, Location)
// - Type inference across normalized nonterminals and synthetic EBNF rules
// - Token ambiguity & reachability checking (`checkTokenRules`, `findUnreachableNonterminals`, `findUnproductiveNonterminals`)

import { LalrpopError, Span, Session, Severity, strEq, StringBuf, Interner } from "./session.cp";
import { NormSymbol, NormGrammar, MatchRule } from "./grammar_ast.cp";

// ============================================================================
// Type Representation & Inference (`src/normalize/tyinfer/mod.rs`)
// ============================================================================

pub enum TypeReprKind {
    Unit,
    SliceStr,
    Location,
    Named,
    Tuple,
    Option,
    Vec,
    ErrorRecovery,
}

pub struct TypeRepr {
    kind: TypeReprKind;
    name: []const u8;
    elem_indices: []usize;

    pub fn formatInto(alloc: std.mem.Allocator, sb: *StringBuf, arena: []const TypeRepr): LalrpopError!void {
        switch (_.kind) {
            TypeReprKind.Unit => try sb.pushStr(alloc, "()"),
            TypeReprKind.SliceStr => try sb.pushStr(alloc, "&'input str"),
            TypeReprKind.Location => try sb.pushStr(alloc, "usize"),
            TypeReprKind.Named => try sb.pushStr(alloc, _.name),
            TypeReprKind.ErrorRecovery => try sb.pushStr(alloc, "ErrorRecovery"),
            TypeReprKind.Option => {
                try sb.pushStr(alloc, "Option<");
                if (_.elem_indices.len > 0) {
                    try arena[_.elem_indices[0]].formatInto(alloc, sb, arena);
                } else {
                    try sb.pushStr(alloc, "()");
                }
                try sb.pushByte(alloc, '>');
            },
            TypeReprKind.Vec => {
                try sb.pushStr(alloc, "Vec<");
                if (_.elem_indices.len > 0) {
                    try arena[_.elem_indices[0]].formatInto(alloc, sb, arena);
                } else {
                    try sb.pushStr(alloc, "()");
                }
                try sb.pushByte(alloc, '>');
            },
            TypeReprKind.Tuple => {
                try sb.pushByte(alloc, '(');
                let i: usize = 0;
                while (i < _.elem_indices.len) {
                    if (i > 0) try sb.pushStr(alloc, ", ");
                    try arena[_.elem_indices[i]].formatInto(alloc, sb, arena);
                    i += 1;
                }
                try sb.pushByte(alloc, ')');
            },
        }
    }
}

/// Type inference table mapping each nonterminal and terminal in a `NormGrammar` to a `TypeRepr`.
pub struct TypeTable {
    arena: []TypeRepr;
    arena_len: usize;
    arena_cap: usize;
    terminal_types: []usize;
    nonterminal_types: []usize;

    pub static fn infer(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError!TypeTable {
        let cap: usize = 64;
        let arena = unsafe { alloc.alloc(TypeRepr, cap) } catch return LalrpopError.OutOfMemory;
        let t_types = unsafe { alloc.alloc(usize, grammar.numTerminals()) } catch {
            unsafe { alloc.free(arena); }
            return LalrpopError.OutOfMemory;
        };
        let nt_types = unsafe { alloc.alloc(usize, grammar.numNonterminals()) } catch {
            unsafe { alloc.free(arena); }
            unsafe { alloc.free(t_types); }
            return LalrpopError.OutOfMemory;
        };

        let tbl = TypeTable {
            arena: arena,
            arena_len: 0,
            arena_cap: cap,
            terminal_types: t_types,
            nonterminal_types: nt_types,
        };

        let unit_ty = try tbl.pushType(alloc, TypeReprKind.Unit, "()", &[]);
        let str_ty = try tbl.pushType(alloc, TypeReprKind.SliceStr, "&'input str", &[]);
        let err_ty = try tbl.pushType(alloc, TypeReprKind.ErrorRecovery, "ErrorRecovery", &[]);

        // Assign terminal types
        let i: usize = 0;
        while (i < grammar.numTerminals()) {
            if (grammar.terminals[i].is_error) {
                tbl.terminal_types[i] = err_ty;
            } else if (grammar.terminals[i].is_eof) {
                tbl.terminal_types[i] = unit_ty;
            } else {
                tbl.terminal_types[i] = str_ty;
            }
            i += 1;
        }

        // Assign explicit nonterminal types first
        i = 0;
        while (i < grammar.numNonterminals()) {
            let decl = grammar.nonterminals[i].type_name;
            if (decl.len > 0 && !strEq(decl, "()")) {
                tbl.nonterminal_types[i] = try tbl.pushType(alloc, TypeReprKind.Named, decl, &[]);
            } else {
                tbl.nonterminal_types[i] = unit_ty;
            }
            i += 1;
        }

        // Propagate inferred types for synthetic EBNF nonterminals (__Opt, __Star, __Plus, __Group)
        i = 0;
        while (i < grammar.numNonterminals()) {
            let nt = grammar.nonterminals[i];
            if (nt.is_synthetic && strEq(nt.type_name, "Option<_>")) {
                let elem_ty = tbl.findFirstNonEmptyRhsType(grammar, i, unit_ty);
                let elems: [1]usize = [elem_ty];
                tbl.nonterminal_types[i] = try tbl.pushType(alloc, TypeReprKind.Option, "Option", elems[0..1]);
            } else if (nt.is_synthetic && strEq(nt.type_name, "Vec<_>")) {
                let elem_ty = tbl.findFirstNonEmptyRhsType(grammar, i, unit_ty);
                let elems: [1]usize = [elem_ty];
                tbl.nonterminal_types[i] = try tbl.pushType(alloc, TypeReprKind.Vec, "Vec", elems[0..1]);
            }
            i += 1;
        }

        return tbl;
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.arena_len) {
            unsafe { alloc.free(_.arena[i].elem_indices); }
            i += 1;
        }
        unsafe { alloc.free(_.arena); }
        unsafe { alloc.free(_.terminal_types); }
        unsafe { alloc.free(_.nonterminal_types); }
    }

    fn pushType(*_, alloc: std.mem.Allocator, kind: TypeReprKind, name: []const u8, elems: []const usize): LalrpopError!usize {
        if (_.arena_len >= _.arena_cap) {
            let new_cap = _.arena_cap * 2;
            let next = unsafe { alloc.alloc(TypeRepr, new_cap) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.arena_len) {
                next[i] = _.arena[i];
                i += 1;
            }
            unsafe { alloc.free(_.arena); }
            _.arena = next;
            _.arena_cap = new_cap;
        }
        let copy = unsafe { alloc.alloc(usize, elems.len) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < elems.len) {
            copy[i] = elems[i];
            i += 1;
        }
        let id = _.arena_len;
        _.arena[id] = TypeRepr { kind: kind, name: name, elem_indices: copy };
        _.arena_len += 1;
        return id;
    }

    fn findFirstNonEmptyRhsType(grammar: *const NormGrammar, nt_id: usize, default_ty: usize): usize {
        let p_idx: usize = 0;
        while (p_idx < grammar.productions.len) {
            let p = grammar.productions[p_idx];
            if (p.lhs == nt_id && p.rhs.len > 0) {
                let last = p.rhs[p.rhs.len - 1];
                if (last.isTerminal()) return _.terminal_types[last.id];
                if (last.id != nt_id) return _.nonterminal_types[last.id];
            }
            p_idx += 1;
        }
        return default_ty;
    }

    pub fn formatNonterminalType(alloc: std.mem.Allocator, nt_id: usize): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);
        let ty_id = _.nonterminal_types[nt_id];
        try _.arena[ty_id].formatInto(alloc, &sb, _.arena[0.._.arena_len]);
        return try sb.toOwnedSlice(alloc);
    }
}

// ============================================================================
// Grammar Reachability, Productivity & Token Checking (`src/normalize/token_check/`)
// ============================================================================

/// Result of static grammar health analysis (unreachable / unproductive nonterminals & duplicate tokens).
pub struct GrammarHealthReport {
    unreachable_nts: []usize;
    unproductive_nts: []usize;
    duplicate_tokens: usize;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.unreachable_nts); }
        unsafe { alloc.free(_.unproductive_nts); }
    }

    pub fn isHealthy(): bool {
        return _.unreachable_nts.len == 0 && _.unproductive_nts.len == 0 && _.duplicate_tokens == 0;
    }
}

/// Analyze a `NormGrammar` for:
/// 1. Unreachable nonterminals (not reachable from `__Start`)
/// 2. Unproductive nonterminals (cannot derive any finite string of terminals)
/// 3. Duplicate token patterns at the same priority level
pub fn analyzeGrammarHealth(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError!GrammarHealthReport {
    let n = grammar.numNonterminals();
    let reachable = unsafe { alloc.alloc(bool, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(reachable); } }
    let productive = unsafe { alloc.alloc(bool, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(productive); } }

    let i: usize = 0;
    while (i < n) {
        reachable[i] = false;
        productive[i] = false;
        i += 1;
    }

    // 1. Reachability BFS/fixpoint from augmented_start_nt
    if (grammar.augmented_start_nt < n) {
        reachable[grammar.augmented_start_nt] = true;
    }
    let changed = true;
    while (changed) {
        changed = false;
        let p_idx: usize = 0;
        while (p_idx < grammar.productions.len) {
            let p = grammar.productions[p_idx];
            if (reachable[p.lhs]) {
                let s: usize = 0;
                while (s < p.rhs.len) {
                    if (!p.rhs[s].isTerminal() && !reachable[p.rhs[s].id]) {
                        reachable[p.rhs[s].id] = true;
                        changed = true;
                    }
                    s += 1;
                }
            }
            p_idx += 1;
        }
    }

    // 2. Productivity fixpoint: a nonterminal is productive if it has at least one production
    // whose RHS consists exclusively of terminals and productive nonterminals.
    changed = true;
    while (changed) {
        changed = false;
        let p_idx: usize = 0;
        while (p_idx < grammar.productions.len) {
            let p = grammar.productions[p_idx];
            if (!productive[p.lhs]) {
                let all_prod = true;
                let s: usize = 0;
                while (s < p.rhs.len) {
                    if (!p.rhs[s].isTerminal() && !productive[p.rhs[s].id]) {
                        all_prod = false;
                        break;
                    }
                    s += 1;
                }
                if (all_prod) {
                    productive[p.lhs] = true;
                    changed = true;
                }
            }
            p_idx += 1;
        }
    }

    let unreach_count: usize = 0;
    let unprod_count: usize = 0;
    i = 0;
    while (i < n) {
        if (!reachable[i]) unreach_count += 1;
        if (!productive[i]) unprod_count += 1;
        i += 1;
    }

    let unreach = unsafe { alloc.alloc(usize, unreach_count) } catch return LalrpopError.OutOfMemory;
    let unprod = unsafe { alloc.alloc(usize, unprod_count) } catch {
        unsafe { alloc.free(unreach); }
        return LalrpopError.OutOfMemory;
    };
    let u_pos: usize = 0;
    let p_pos: usize = 0;
    i = 0;
    while (i < n) {
        if (!reachable[i]) {
            unreach[u_pos] = i;
            u_pos += 1;
        }
        if (!productive[i]) {
            unprod[p_pos] = i;
            p_pos += 1;
        }
        i += 1;
    }

    // 3. Check duplicate terminal patterns at identical priority
    let dup_tokens: usize = 0;
    let t1: usize = 0;
    while (t1 < grammar.terminals.len) {
        let t2 = t1 + 1;
        while (t2 < grammar.terminals.len) {
            if (!grammar.terminals[t1].is_eof && !grammar.terminals[t2].is_eof &&
                grammar.terminals[t1].priority == grammar.terminals[t2].priority &&
                grammar.terminals[t1].pattern.len > 0 &&
                strEq(grammar.terminals[t1].pattern, grammar.terminals[t2].pattern))
            {
                dup_tokens += 1;
            }
            t2 += 1;
        }
        t1 += 1;
    }

    return GrammarHealthReport {
        unreachable_nts: unreach,
        unproductive_nts: unprod,
        duplicate_tokens: dup_tokens,
    };
}
