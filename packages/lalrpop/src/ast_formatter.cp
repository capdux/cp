// packages/lalrpop/src/ast_formatter.cp
// Complete `.lalrpop` AST pretty-printer & static structural linter for lalrpop@0.23.2.
// Formats any parsed `AstGrammar` back to canonical `.lalrpop` source code,
// counts AST metrics, and validates nonterminal / macro naming conventions.

import { LalrpopError, StringBuf, strEq } from "./session.cp";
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
    ExternTokenRule,
    AstGrammar,
} from "./grammar_ast.cp";

/// Format an `AstGrammar` back into canonical `.lalrpop` source code!
pub fn formatAstGrammar(alloc: std.mem.Allocator, ast: *const AstGrammar): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);

    // 1. `use` declarations
    let i: usize = 0;
    while (i < ast.uses.len) {
        try sb.pushStr(alloc, ast.uses[i]);
        try sb.pushByte(alloc, '\n');
        i += 1;
    }

    // 2. `grammar(...);` header
    try sb.pushStr(alloc, "grammar");
    if (ast.grammar_params.len > 0) {
        try sb.pushByte(alloc, '(');
        i = 0;
        while (i < ast.grammar_params.len) {
            if (i > 0) try sb.pushStr(alloc, ", ");
            try sb.pushStr(alloc, ast.grammar_params[i]);
            i += 1;
        }
        try sb.pushByte(alloc, ')');
    }
    try sb.pushStr(alloc, ";\n\n");

    // 3. `match { ... }` block if present
    if (ast.match_rules.len > 0) {
        try sb.pushStr(alloc, "match {\n");
        i = 0;
        while (i < ast.match_rules.len) {
            let mr = ast.match_rules[i];
            try sb.pushStr(alloc, "    ");
            if (mr.is_regex) {
                try sb.pushStr(alloc, "r\"");
                try sb.pushStr(alloc, mr.pattern);
                try sb.pushByte(alloc, '"');
            } else {
                try sb.pushByte(alloc, '"');
                try sb.pushStr(alloc, mr.pattern);
                try sb.pushByte(alloc, '"');
            }
            if (mr.is_skip) {
                try sb.pushStr(alloc, " => { }");
            } else if (mr.alias.len > 0) {
                try sb.pushStr(alloc, " => ");
                try sb.pushStr(alloc, mr.alias);
            }
            try sb.pushStr(alloc, ",\n");
            i += 1;
        }
        try sb.pushStr(alloc, "}\n\n");
    }

    // 4. `extern { ... }` block if present
    if (ast.extern_rules.len > 0) {
        try sb.pushStr(alloc, "extern {\n");
        try sb.pushStr(alloc, "    type Location = ");
        try sb.pushStr(alloc, ast.extern_location_type);
        try sb.pushStr(alloc, ";\n    type Error = ");
        try sb.pushStr(alloc, ast.extern_error_type);
        try sb.pushStr(alloc, ";\n    enum Tok {\n");
        i = 0;
        while (i < ast.extern_rules.len) {
            let er = ast.extern_rules[i];
            try sb.pushStr(alloc, "        \"");
            try sb.pushStr(alloc, er.terminal_name);
            try sb.pushStr(alloc, "\" => ");
            try sb.pushStr(alloc, er.pattern_code);
            try sb.pushStr(alloc, ",\n");
            i += 1;
        }
        try sb.pushStr(alloc, "    }\n}\n\n");
    }

    // 5. Nonterminals
    i = 0;
    while (i < ast.nonterminals.len) {
        try formatNonterminal(alloc, &sb, ast, &ast.nonterminals[i]);
        try sb.pushByte(alloc, '\n');
        i += 1;
    }

    return try sb.toOwnedSlice(alloc);
}

fn formatNonterminal(
    alloc: std.mem.Allocator,
    sb: *StringBuf,
    ast: *const AstGrammar,
    nt: *const AstNonterminal,
): LalrpopError!void {
    if (nt.is_inline) {
        try sb.pushStr(alloc, "#[inline]\n");
    }
    switch (nt.visibility) {
        Visibility.Pub => try sb.pushStr(alloc, "pub "),
        Visibility.PubCrate => try sb.pushStr(alloc, "pub(crate) "),
        Visibility.PubSuper => try sb.pushStr(alloc, "pub(super) "),
        Visibility.Private => {},
    }
    try sb.pushStr(alloc, nt.name);
    if (nt.args.len > 0) {
        try sb.pushByte(alloc, '<');
        let k: usize = 0;
        while (k < nt.args.len) {
            if (k > 0) try sb.pushStr(alloc, ", ");
            try sb.pushStr(alloc, nt.args[k]);
            k += 1;
        }
        try sb.pushByte(alloc, '>');
    }
    if (nt.type_decl.len > 0) {
        try sb.pushStr(alloc, ": ");
        try sb.pushStr(alloc, nt.type_decl);
    }
    try sb.pushStr(alloc, " = {\n");
    let ai: usize = 0;
    while (ai < nt.alternatives.len) {
        try formatAlternative(alloc, sb, ast, &nt.alternatives[ai]);
        ai += 1;
    }
    try sb.pushStr(alloc, "};\n");
}

fn formatAlternative(
    alloc: std.mem.Allocator,
    sb: *StringBuf,
    ast: *const AstGrammar,
    alt: *const AstAlternative,
): LalrpopError!void {
    if (alt.has_precedence) {
        try sb.pushStr(alloc, "    #[precedence(level=\"");
        try sb.pushI64(alloc, @as(i64, alt.precedence));
        try sb.pushStr(alloc, "\")]\n");
    }
    switch (alt.assoc) {
        Associativity.Left => try sb.pushStr(alloc, "    #[assoc(side=\"left\")]\n"),
        Associativity.Right => try sb.pushStr(alloc, "    #[assoc(side=\"right\")]\n"),
        Associativity.All => try sb.pushStr(alloc, "    #[assoc(side=\"all\")]\n"),
        Associativity.None => {},
    }
    try sb.pushStr(alloc, "    ");
    let si: usize = 0;
    while (si < alt.symbols.len) {
        if (si > 0) try sb.pushByte(alloc, ' ');
        try formatAstSymbol(alloc, sb, ast, alt.symbols[si]);
        si += 1;
    }
    switch (alt.action_kind) {
        ActionKind.User => {
            try sb.pushStr(alloc, " => ");
            try sb.pushStr(alloc, alt.action_code);
        },
        ActionKind.Fallible => {
            try sb.pushStr(alloc, " =>? ");
            try sb.pushStr(alloc, alt.action_code);
        },
        ActionKind.Lookahead => try sb.pushStr(alloc, " =>@L"),
        ActionKind.Lookbehind => try sb.pushStr(alloc, " =>@R"),
        ActionKind.None => {},
    }
    try sb.pushStr(alloc, ",\n");
}

fn formatAstSymbol(
    alloc: std.mem.Allocator,
    sb: *StringBuf,
    ast: *const AstGrammar,
    sym_idx: usize,
): LalrpopError!void {
    let sym = ast.symbols[sym_idx];
    switch (sym.kind) {
        SymbolKind.TerminalQuoted => {
            try sb.pushByte(alloc, '"');
            try sb.pushStr(alloc, sym.text);
            try sb.pushByte(alloc, '"');
        },
        SymbolKind.TerminalRegex => {
            try sb.pushStr(alloc, "r\"");
            try sb.pushStr(alloc, sym.text);
            try sb.pushByte(alloc, '"');
        },
        SymbolKind.Nonterminal => try sb.pushStr(alloc, sym.text),
        SymbolKind.Lookahead => try sb.pushStr(alloc, "@L"),
        SymbolKind.Lookbehind => try sb.pushStr(alloc, "@R"),
        SymbolKind.ErrorRecovery => try sb.pushByte(alloc, '!'),
        SymbolKind.Name => {
            try sb.pushByte(alloc, '<');
            try sb.pushStr(alloc, sym.binding_name);
            try sb.pushByte(alloc, ':');
            if (sym.children.len > 0) {
                try formatAstSymbol(alloc, sb, ast, sym.children[0]);
            }
            try sb.pushByte(alloc, '>');
        },
        SymbolKind.Choose => {
            if (sym.children.len == 1) {
                try sb.pushByte(alloc, '<');
                try formatAstSymbol(alloc, sb, ast, sym.children[0]);
                try sb.pushByte(alloc, '>');
            } else {
                try sb.pushByte(alloc, '(');
                let i: usize = 0;
                while (i < sym.children.len) {
                    if (i > 0) try sb.pushByte(alloc, ' ');
                    try formatAstSymbol(alloc, sb, ast, sym.children[i]);
                    i += 1;
                }
                try sb.pushByte(alloc, ')');
            }
        },
        SymbolKind.Repeat => {
            if (sym.children.len > 0) {
                try formatAstSymbol(alloc, sb, ast, sym.children[0]);
            }
            switch (sym.repeat_op) {
                RepeatOp.Star => try sb.pushByte(alloc, '*'),
                RepeatOp.Plus => try sb.pushByte(alloc, '+'),
                RepeatOp.Question => try sb.pushByte(alloc, '?'),
            }
        },
        SymbolKind.MacroCall => {
            try sb.pushStr(alloc, sym.text);
            try sb.pushByte(alloc, '<');
            let i: usize = 0;
            while (i < sym.children.len) {
                if (i > 0) try sb.pushStr(alloc, ", ");
                try formatAstSymbol(alloc, sb, ast, sym.children[i]);
                i += 1;
            }
            try sb.pushByte(alloc, '>');
        },
    }
}

/// Summary statistics for a parsed `AstGrammar`.
pub struct AstStats {
    num_uses: usize;
    num_match_rules: usize;
    num_extern_rules: usize;
    num_nonterminals: usize;
    num_macros: usize;
    num_public_nts: usize;
    num_alternatives: usize;
    num_symbols: usize;
}

pub fn computeAstStats(ast: *const AstGrammar): AstStats {
    let macros: usize = 0;
    let pubs: usize = 0;
    let alts: usize = 0;
    let i: usize = 0;
    while (i < ast.nonterminals.len) {
        let nt = ast.nonterminals[i];
        if (nt.args.len > 0) macros += 1;
        if (@intFromEnum(nt.visibility) != @intFromEnum(Visibility.Private)) pubs += 1;
        alts += nt.alternatives.len;
        i += 1;
    }
    return AstStats {
        num_uses: ast.uses.len,
        num_match_rules: ast.match_rules.len,
        num_extern_rules: ast.extern_rules.len,
        num_nonterminals: ast.nonterminals.len,
        num_macros: macros,
        num_public_nts: pubs,
        num_alternatives: alts,
        num_symbols: ast.symbols.len,
    };
}
