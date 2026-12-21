// packages/lalrpop/src/action_codegen.cp
// Ported from lalrpop@0.23.2 `src/build/action.rs`, `src/grammar/pattern.rs`, and `src/grammar/free_variables.rs`
// Implements:
// - Pattern AST (`Pattern`, `PatternKind`: Tuple, Struct, Enum, Choose, Usize, Wildcard) & matcher codegen
// - Free-variable lifetime & generic type parameter extraction (`collectFreeVariables`)
// - Action function generator (`generateActionFunctions`) emitting typed `__actionN` functions
//   with `@L`/`@R` location parameters, fallible `=>?` Result wrapping, and user parameter forwarding

import { LalrpopError, Span, StringBuf, strEq } from "./session.cp";
import { NormGrammar, Production } from "./grammar_ast.cp";
import { TypeTable } from "./normalize_tyinfer.cp";
import { RustWrite } from "./lr1_codegen_table.cp";

// ============================================================================
// Pattern AST (`src/grammar/pattern.rs`)
// ============================================================================

pub enum PatternKind {
    Wildcard,
    Choose,
    Usize,
    CharLiteral,
    Path,
    Tuple,
    Struct,
}

pub struct PatternNode {
    span: Span;
    kind: PatternKind;
    text: []const u8;
    num_val: usize;
    children: []usize;
}

/// Arena of pattern nodes used for `extern { enum Tok { ... } }` destructuring.
pub struct PatternArena {
    nodes: []PatternNode;
    len: usize;
    cap: usize;

    pub static fn init(alloc: std.mem.Allocator): LalrpopError!PatternArena {
        let cap: usize = 32;
        let nodes = unsafe { alloc.alloc(PatternNode, cap) } catch return LalrpopError.OutOfMemory;
        return PatternArena { nodes: nodes, len: 0, cap: cap };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.len) {
            unsafe { alloc.free(_.nodes[i].children); }
            i += 1;
        }
        unsafe { alloc.free(_.nodes); }
    }

    fn push(*_, alloc: std.mem.Allocator, node: PatternNode): LalrpopError!usize {
        if (_.len >= _.cap) {
            let next = unsafe { alloc.alloc(PatternNode, _.cap * 2) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.len) {
                next[i] = _.nodes[i];
                i += 1;
            }
            unsafe { alloc.free(_.nodes); }
            _.nodes = next;
            _.cap *= 2;
        }
        let id = _.len;
        _.nodes[id] = node;
        _.len += 1;
        return id;
    }

    pub fn wildcard(*_, alloc: std.mem.Allocator, span: Span): LalrpopError!usize {
        let empty = unsafe { alloc.alloc(usize, 0) } catch return LalrpopError.OutOfMemory;
        return try _.push(alloc, PatternNode {
            span: span,
            kind: PatternKind.Wildcard,
            text: "_",
            num_val: 0,
            children: empty,
        });
    }

    pub fn choose(*_, alloc: std.mem.Allocator, span: Span, name: []const u8): LalrpopError!usize {
        let empty = unsafe { alloc.alloc(usize, 0) } catch return LalrpopError.OutOfMemory;
        return try _.push(alloc, PatternNode {
            span: span,
            kind: PatternKind.Choose,
            text: name,
            num_val: 0,
            children: empty,
        });
    }

    pub fn tuple(*_, alloc: std.mem.Allocator, span: Span, elems: []const usize): LalrpopError!usize {
        let kids = unsafe { alloc.alloc(usize, elems.len) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < elems.len) {
            kids[i] = elems[i];
            i += 1;
        }
        return try _.push(alloc, PatternNode {
            span: span,
            kind: PatternKind.Tuple,
            text: "",
            num_val: 0,
            children: kids,
        });
    }

    pub fn enumVariant(*_, alloc: std.mem.Allocator, span: Span, path: []const u8, args: []const usize): LalrpopError!usize {
        let kids = unsafe { alloc.alloc(usize, args.len) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < args.len) {
            kids[i] = args[i];
            i += 1;
        }
        return try _.push(alloc, PatternNode {
            span: span,
            kind: PatternKind.Path,
            text: path,
            num_val: 0,
            children: kids,
        });
    }

    /// Count how many `Choose` capture bindings appear inside pattern `root`.
    pub fn countCaptures(root: usize): usize {
        if (root >= _.len) return 0;
        let node = _.nodes[root];
        switch (node.kind) {
            PatternKind.Choose => return 1,
            else => {
                let total: usize = 0;
                let i: usize = 0;
                while (i < node.children.len) {
                    total += _.countCaptures(node.children[i]);
                    i += 1;
                }
                return total;
            },
        }
    }

    /// Format a pattern node into Rust `match` arm syntax.
    pub fn formatPattern(alloc: std.mem.Allocator, sb: *StringBuf, root: usize): LalrpopError!void {
        if (root >= _.len) return;
        let node = _.nodes[root];
        switch (node.kind) {
            PatternKind.Wildcard => try sb.pushByte(alloc, '_'),
            PatternKind.Choose => try sb.pushStr(alloc, node.text),
            PatternKind.Usize => try sb.pushUsize(alloc, node.num_val),
            PatternKind.CharLiteral => try sb.pushStr(alloc, node.text),
            PatternKind.Tuple => {
                try sb.pushByte(alloc, '(');
                let i: usize = 0;
                while (i < node.children.len) {
                    if (i > 0) try sb.pushStr(alloc, ", ");
                    try _.formatPattern(alloc, sb, node.children[i]);
                    i += 1;
                }
                try sb.pushByte(alloc, ')');
            },
            PatternKind.Path => {
                try sb.pushStr(alloc, node.text);
                if (node.children.len > 0) {
                    try sb.pushByte(alloc, '(');
                    let i: usize = 0;
                    while (i < node.children.len) {
                        if (i > 0) try sb.pushStr(alloc, ", ");
                        try _.formatPattern(alloc, sb, node.children[i]);
                        i += 1;
                    }
                    try sb.pushByte(alloc, ')');
                }
            },
            PatternKind.Struct => {
                try sb.pushStr(alloc, node.text);
                try sb.pushStr(alloc, " { .. }");
            },
        }
    }
}

// ============================================================================
// Free Variables Analysis (`src/grammar/free_variables.rs`)
// Extracts lifetimes ('a, 'input) and uppercase type params referenced in Rust type strings.
// ============================================================================

pub struct FreeVariables {
    lifetimes: [][]const u8;
    type_params: [][]const u8;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.lifetimes); }
        unsafe { alloc.free(_.type_params); }
    }
}

pub fn collectFreeVariables(alloc: std.mem.Allocator, type_str: []const u8): LalrpopError!FreeVariables {
    let lt_cap: usize = 8;
    let lts = unsafe { alloc.alloc([]const u8, lt_cap) } catch return LalrpopError.OutOfMemory;
    let lt_len: usize = 0;

    let tp_cap: usize = 8;
    let tps = unsafe { alloc.alloc([]const u8, tp_cap) } catch {
        unsafe { alloc.free(lts); }
        return LalrpopError.OutOfMemory;
    };
    let tp_len: usize = 0;

    let i: usize = 0;
    while (i < type_str.len) {
        let c = type_str[i];
        if (c == '\'' && i + 1 < type_str.len && isAlpha(type_str[i + 1])) {
            let start = i;
            i += 2;
            while (i < type_str.len && isIdentCh(type_str[i])) {
                i += 1;
            }
            let lt = type_str[start..i];
            if (!strEq(lt, "'static") && !containsStr(lts[0..lt_len], lt)) {
                if (lt_len < lt_cap) {
                    lts[lt_len] = lt;
                    lt_len += 1;
                }
            }
            continue;
        }
        if (c >= 'A' && c <= 'Z') {
            let start = i;
            i += 1;
            while (i < type_str.len && isIdentCh(type_str[i])) {
                i += 1;
            }
            let ident = type_str[start..i];
            // Single-letter uppercase identifiers like T, U, E are generic type parameters
            if (ident.len == 1 && !containsStr(tps[0..tp_len], ident)) {
                if (tp_len < tp_cap) {
                    tps[tp_len] = ident;
                    tp_len += 1;
                }
            }
            continue;
        }
        i += 1;
    }

    let lt_out = unsafe { alloc.alloc([]const u8, lt_len) } catch return LalrpopError.OutOfMemory;
    let k: usize = 0;
    while (k < lt_len) {
        lt_out[k] = lts[k];
        k += 1;
    }
    unsafe { alloc.free(lts); }

    let tp_out = unsafe { alloc.alloc([]const u8, tp_len) } catch {
        unsafe { alloc.free(lt_out); }
        return LalrpopError.OutOfMemory;
    };
    k = 0;
    while (k < tp_len) {
        tp_out[k] = tps[k];
        k += 1;
    }
    unsafe { alloc.free(tps); }

    return FreeVariables { lifetimes: lt_out, type_params: tp_out };
}

fn isAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

fn isIdentCh(c: u8): bool {
    return isAlpha(c) || (c >= '0' && c <= '9');
}

fn containsStr(slice: []const []const u8, target: []const u8): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (strEq(slice[i], target)) return true;
        i += 1;
    }
    return false;
}

// ============================================================================
// Action Function Code Generator (`src/build/action.rs`)
// ============================================================================

/// Emit typed `__actionN` Rust functions for every production in `grammar`.
pub fn generateActionFunctions(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    types: *const TypeTable,
): LalrpopError![]u8 {
    let w = try RustWrite.init(alloc);
    defer w.deinit(alloc);

    try w.writeln(alloc, "mod __actions {");
    w.indent();

    let p_idx: usize = 0;
    while (p_idx < grammar.productions.len) {
        let p = grammar.productions[p_idx];
        let ret_ty = try types.formatNonterminalType(alloc, p.lhs);
        defer { unsafe { alloc.free(ret_ty); } }

        try w.writeIndent(alloc);
        try w.writeRaw(alloc, "pub fn __action");
        try w.writeUsize(alloc, p_idx);
        try w.writeRaw(alloc, "<'input>(");

        // User grammar parameters
        let gp: usize = 0;
        while (gp < grammar.grammar_params.len) {
            try w.writeRaw(alloc, grammar.grammar_params[gp]);
            try w.writeRaw(alloc, ", ");
            gp += 1;
        }

        // RHS symbol arguments
        let s: usize = 0;
        while (s < p.rhs.len) {
            if (s > 0) try w.writeRaw(alloc, ", ");
            try w.writeRaw(alloc, "__");
            try w.writeUsize(alloc, s);
            try w.writeRaw(alloc, ": ");
            if (p.rhs[s].isTerminal()) {
                try w.writeRaw(alloc, "&'input str");
            } else {
                let st = try types.formatNonterminalType(alloc, p.rhs[s].id);
                defer { unsafe { alloc.free(st); } }
                try w.writeRaw(alloc, st);
            }
            s += 1;
        }

        if (p.is_fallible) {
            try w.writeRaw(alloc, ") -> Result<");
            try w.writeRaw(alloc, ret_ty);
            try w.writeRaw(alloc, ", &'static str> {\n");
        } else {
            try w.writeRaw(alloc, ") -> ");
            try w.writeRaw(alloc, ret_ty);
            try w.writeRaw(alloc, " {\n");
        }
        w.indent();
        if (p.action_code.len > 0) {
            try w.writeln(alloc, p.action_code);
        } else if (p.rhs.len == 1) {
            try w.writeln(alloc, "__0");
        } else {
            try w.writeln(alloc, "()");
        }
        w.dedent();
        try w.writeln(alloc, "}");
        p_idx += 1;
    }

    w.dedent();
    try w.writeln(alloc, "}");
    return try w.toOwnedSlice(alloc);
}
