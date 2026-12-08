// GraphQL Executable Document (query / mutation / subscription / fragment) parser.
// Mirrors crates.io/async-graphql-parser parse/executable.rs.
const std = @import("std");
import { Name, ConstValue } from "../../async-graphql-value/src/index.cp";
import { TokenKind } from "./lexer.cp";
import { OperationType, Directive, ConstDirective, Argument } from "./types_common.cp";
import {
    ExecutableDocument,
    OperationDefinition,
    VariableDefinition,
    SelectionSet,
    Selection,
    Field,
    FragmentSpread,
    InlineFragment,
    FragmentDefinition,
} from "./types_executable.cp";
import { Parser } from "./parse_common.cp";

/// Parse a GraphQL executable query document.
pub fn parseQuery(alloc: std.mem.Allocator, input: []const u8): !ExecutableDocument {
    let p = try Parser.init(alloc, input);
    let doc = ExecutableDocument.init();
    errdefer doc.deinit(alloc);

    while ((try p.peekKind()) != TokenKind.Eof) {
        const tok = try p.peek();
        if (tok.kind == TokenKind.LBrace) {
            // Shorthand anonymous query `{ ... }`
            let ss = try parseSelectionSet(&p);
            errdefer ss.deinit(alloc);
            try doc.operations.append(alloc, OperationDefinition {
                pos: tok.pos,
                ty: OperationType.Query,
                name: null,
                variable_definitions: .empty,
                directives: .empty,
                selection_set: ss,
            });
        } else if (tok.kind == TokenKind.Name && std.mem.eql(u8, tok.lexeme, "fragment")) {
            const frag = try parseFragmentDefinition(&p);
            // Reject duplicate fragment names
            if (doc.findFragment(frag.name.asStr()) != null) {
                let mf = frag;
                mf.deinit(alloc);
                return error.DuplicateFragmentName;
            }
            try doc.fragments.append(alloc, frag);
        } else if (tok.kind == TokenKind.Name) {
            const op = try parseOperationDefinition(&p);
            try doc.operations.append(alloc, op);
        } else {
            return error.UnexpectedToken;
        }
    }

    // Validate operation name uniqueness per GraphQL spec
    if (doc.operations.items.len > 1) {
        let i: usize = 0;
        while (i < doc.operations.items.len) {
            const n1 = doc.operations.items[i].name orelse return error.MultipleOperationsWithoutName;
            let j: usize = i + 1;
            while (j < doc.operations.items.len) {
                const n2 = doc.operations.items[j].name orelse return error.MultipleOperationsWithoutName;
                if (n1.eql(n2)) return error.DuplicateOperationName;
                j += 1;
            }
            i += 1;
        }
    }

    return doc;
}

fn parseOperationDefinition(p: *Parser): !OperationDefinition {
    const kw = try p.expectName();
    const op_ty = OperationType.fromStr(kw.lexeme) orelse return error.ExpectedOperationType;

    let op_name: Name? = null;
    errdefer { if (n := op_name) { let mn = n; mn.deinit(p.alloc); } }

    if ((try p.peekKind()) == TokenKind.Name) {
        const name_tok = try p.next();
        op_name = try Name.init(p.alloc, name_tok.lexeme);
    }

    let var_defs: std.ArrayListUnmanaged(VariableDefinition) = .empty;
    errdefer {
        for (*v of var_defs.items) v.deinit(p.alloc);
        var_defs.deinit(p.alloc);
    }
    if ((try p.peekKind()) == TokenKind.LParen) {
        try parseVariableDefinitions(p, &var_defs);
    }

    let dirs: std.ArrayListUnmanaged(Directive) = .empty;
    errdefer {
        for (*d of dirs.items) d.deinit(p.alloc);
        dirs.deinit(p.alloc);
    }
    try p.parseDirectives(&dirs);

    let ss = try parseSelectionSet(p);
    errdefer ss.deinit(p.alloc);

    return OperationDefinition {
        pos: kw.pos,
        ty: op_ty,
        name: op_name,
        variable_definitions: var_defs,
        directives: dirs,
        selection_set: ss,
    };
}

fn parseVariableDefinitions(p: *Parser, out: *std.ArrayListUnmanaged(VariableDefinition)): !void {
    * = try p.expect(TokenKind.LParen);
    while ((try p.peekKind()) != TokenKind.RParen) {
        const dollar = try p.expect(TokenKind.Dollar);
        const name_tok = try p.expectName();
        * = try p.expect(TokenKind.Colon);
        let ty = try p.parseType();
        errdefer ty.deinit(p.alloc);

        let def_val: ConstValue? = null;
        errdefer { if (dv := def_val) { let mdv = dv; mdv.deinit(p.alloc); } }
        if ((try p.peekKind()) == TokenKind.Equals) {
            * = try p.next();
            def_val = try p.parseConstValue();
        }

        let dirs: std.ArrayListUnmanaged(ConstDirective) = .empty;
        errdefer {
            for (*d of dirs.items) d.deinit(p.alloc);
            dirs.deinit(p.alloc);
        }
        try p.parseConstDirectives(&dirs);

        const var_name = try Name.init(p.alloc, name_tok.lexeme);
        try out.append(p.alloc, VariableDefinition {
            pos: dollar.pos,
            name: var_name,
            var_type: ty,
            directives: dirs,
            default_value: def_val,
        });
    }
    * = try p.expect(TokenKind.RParen);
}

fn parseSelectionSet(p: *Parser): !SelectionSet {
    if (p.depth > 128) return error.RecursionLimit;
    p.depth += 1;
    defer p.depth -= 1;

    const lb = try p.expect(TokenKind.LBrace);
    let ss = SelectionSet.init(lb.pos);
    errdefer ss.deinit(p.alloc);

    while ((try p.peekKind()) != TokenKind.RBrace) {
        const sel = try parseSelection(p);
        try ss.items.append(p.alloc, sel);
    }
    * = try p.expect(TokenKind.RBrace);
    return ss;
}

fn parseSelection(p: *Parser): !Selection {
    const tok = try p.peek();
    if (tok.kind == TokenKind.Spread) {
        const sp = try p.next();
        const next_tok = try p.peek();
        // Inline fragment if `... on Type`, `... @dir`, or `... {`
        if (next_tok.kind == TokenKind.LBrace ||
            next_tok.kind == TokenKind.At ||
            (next_tok.kind == TokenKind.Name && std.mem.eql(u8, next_tok.lexeme, "on")))
        {
            let type_cond: Name? = null;
            errdefer { if (tc := type_cond) { let mtc = tc; mtc.deinit(p.alloc); } }
            if (next_tok.kind == TokenKind.Name && std.mem.eql(u8, next_tok.lexeme, "on")) {
                * = try p.next();
                const tn = try p.expectName();
                type_cond = try Name.init(p.alloc, tn.lexeme);
            }
            let dirs: std.ArrayListUnmanaged(Directive) = .empty;
            errdefer {
                for (*d of dirs.items) d.deinit(p.alloc);
                dirs.deinit(p.alloc);
            }
            try p.parseDirectives(&dirs);
            let ss = try parseSelectionSet(p);
            errdefer ss.deinit(p.alloc);
            return try Selection.fromInlineFragment(p.alloc, InlineFragment {
                pos: sp.pos,
                type_condition: type_cond,
                directives: dirs,
                selection_set: ss,
            });
        }
        // Fragment spread `...FragName`
        const fn_tok = try p.expectName();
        let dirs: std.ArrayListUnmanaged(Directive) = .empty;
        errdefer {
            for (*d of dirs.items) d.deinit(p.alloc);
            dirs.deinit(p.alloc);
        }
        try p.parseDirectives(&dirs);
        const frag_name = try Name.init(p.alloc, fn_tok.lexeme);
        return try Selection.fromFragmentSpread(p.alloc, FragmentSpread {
            pos: sp.pos,
            fragment_name: frag_name,
            directives: dirs,
        });
    }

    // Field (with optional alias `alias: name`)
    const first_tok = try p.expectName();
    let alias: Name? = null;
    errdefer { if (a := alias) { let ma = a; ma.deinit(p.alloc); } }
    let name_lexeme = first_tok.lexeme;

    if ((try p.peekKind()) == TokenKind.Colon) {
        * = try p.next();
        alias = try Name.init(p.alloc, first_tok.lexeme);
        const real_tok = try p.expectName();
        name_lexeme = real_tok.lexeme;
    }

    let args: std.ArrayListUnmanaged(Argument) = .empty;
    errdefer {
        for (*a of args.items) a.deinit(p.alloc);
        args.deinit(p.alloc);
    }
    try p.parseArguments(&args);

    let dirs: std.ArrayListUnmanaged(Directive) = .empty;
    errdefer {
        for (*d of dirs.items) d.deinit(p.alloc);
        dirs.deinit(p.alloc);
    }
    try p.parseDirectives(&dirs);

    let ss = SelectionSet.init(first_tok.pos);
    errdefer ss.deinit(p.alloc);
    if ((try p.peekKind()) == TokenKind.LBrace) {
        ss = try parseSelectionSet(p);
    }

    const field_name = try Name.init(p.alloc, name_lexeme);
    return try Selection.fromField(p.alloc, Field {
        pos: first_tok.pos,
        alias: alias,
        name: field_name,
        arguments: args,
        directives: dirs,
        selection_set: ss,
    });
}

fn parseFragmentDefinition(p: *Parser): !FragmentDefinition {
    const kw = try p.expectKeyword("fragment");
    const name_tok = try p.expectName();
    if (std.mem.eql(u8, name_tok.lexeme, "on")) return error.InvalidFragmentName;
    * = try p.expectKeyword("on");
    const tc_tok = try p.expectName();

    let dirs: std.ArrayListUnmanaged(Directive) = .empty;
    errdefer {
        for (*d of dirs.items) d.deinit(p.alloc);
        dirs.deinit(p.alloc);
    }
    try p.parseDirectives(&dirs);

    let ss = try parseSelectionSet(p);
    errdefer ss.deinit(p.alloc);

    let name = try Name.init(p.alloc, name_tok.lexeme);
    errdefer name.deinit(p.alloc);
    const tc = try Name.init(p.alloc, tc_tok.lexeme);

    return FragmentDefinition {
        pos: kw.pos,
        name: name,
        type_condition: tc,
        directives: dirs,
        selection_set: ss,
    };
}
