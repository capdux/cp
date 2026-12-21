// GraphQL Service/Schema Document (SDL) parser.
// Mirrors crates.io/async-graphql-parser parse/service.rs.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { Name, ConstValue } from "../../async-graphql-value/src/index.cp";
import { Pos } from "./pos.cp";
import { TokenKind } from "./lexer.cp";
import { ConstDirective } from "./types_common.cp";
import {
    ServiceDocument,
    TypeSystemDefinition,
    SchemaDefinition,
    TypeDefinition,
    TypeKindTag,
    FieldDefinition,
    InputValueDefinition,
    EnumValueDefinition,
    DirectiveDefinition,
    DirectiveLocation,
} from "./types_service.cp";
import { Parser } from "./parse_common.cp";

/// Parse a GraphQL schema / service document (SDL).
pub fn parseSchema(alloc: std.mem.Allocator, input: []const u8): !ServiceDocument {
    let p = try Parser.init(alloc, input);
    let doc = ServiceDocument.init();
    errdefer doc.deinit(alloc);

    while ((try p.peekKind()) != TokenKind.Eof) {
        const def = try parseTypeSystemDefinition(&p);
        try doc.definitions.append(alloc, def);
    }

    return doc;
}

fn parseTypeSystemDefinition(p: *Parser): !TypeSystemDefinition {
    let desc = try p.parseOptDescription();
    errdefer { if (d := desc) unsafe { p.alloc.free(d); } }

    let is_extend = false;
    const tok = try p.peek();
    if (tok.kind == TokenKind.Name && std.mem.eql(u8, tok.lexeme, "extend")) {
        if (desc != null) return error.UnexpectedDescription;
        * = try p.next();
        is_extend = true;
    }

    const kw = try p.peek();
    if (kw.kind != TokenKind.Name) return error.UnexpectedToken;

    if (std.mem.eql(u8, kw.lexeme, "schema")) {
        const s = try parseSchemaDefinition(p, is_extend, desc);
        desc = null;
        return try TypeSystemDefinition.fromSchema(p.alloc, s);
    }
    if (std.mem.eql(u8, kw.lexeme, "directive")) {
        if (is_extend) return error.UnexpectedToken;
        const d = try parseDirectiveDefinition(p, desc);
        desc = null;
        return try TypeSystemDefinition.fromDirective(p.alloc, d);
    }
    const td = try parseTypeDefinition(p, is_extend, desc);
    desc = null;
    return try TypeSystemDefinition.fromType(p.alloc, td);
}

fn parseSchemaDefinition(p: *Parser, extend: bool, desc: ([]u8)?): !SchemaDefinition {
    const kw = try p.expectKeyword("schema");
    let def = SchemaDefinition {
        pos: kw.pos,
        extend: extend,
        description: desc,
        directives: .empty,
        query: null,
        mutation: null,
        subscription: null,
    };
    errdefer def.deinit(p.alloc);

    try p.parseConstDirectives(&def.directives);

    if ((try p.peekKind()) == TokenKind.LBrace) {
        * = try p.next();
        while ((try p.peekKind()) != TokenKind.RBrace) {
            const op_tok = try p.expectName();
            * = try p.expect(TokenKind.Colon);
            const ty_tok = try p.expectName();
            if (std.mem.eql(u8, op_tok.lexeme, "query")) {
                def.query = try Name.init(p.alloc, ty_tok.lexeme);
            } else if (std.mem.eql(u8, op_tok.lexeme, "mutation")) {
                def.mutation = try Name.init(p.alloc, ty_tok.lexeme);
            } else if (std.mem.eql(u8, op_tok.lexeme, "subscription")) {
                def.subscription = try Name.init(p.alloc, ty_tok.lexeme);
            } else {
                return error.ExpectedOperationType;
            }
        }
        * = try p.expect(TokenKind.RBrace);
    }
    return def;
}

fn parseTypeDefinition(p: *Parser, extend: bool, desc: ([]u8)?): !TypeDefinition {
    const kw = try p.expectName();
    const kind: TypeKindTag = if (std.mem.eql(u8, kw.lexeme, "scalar"))
        TypeKindTag.Scalar
    else if (std.mem.eql(u8, kw.lexeme, "type"))
        TypeKindTag.Object
    else if (std.mem.eql(u8, kw.lexeme, "interface"))
        TypeKindTag.Interface
    else if (std.mem.eql(u8, kw.lexeme, "union"))
        TypeKindTag.Union
    else if (std.mem.eql(u8, kw.lexeme, "enum"))
        TypeKindTag.Enum
    else if (std.mem.eql(u8, kw.lexeme, "input"))
        TypeKindTag.InputObject
    else
        return error.UnexpectedKeyword;

    const name_tok = try p.expectName();
    let td = try TypeDefinition.init(p.alloc, kw.pos, extend, name_tok.lexeme, kind);
    td.description = desc;
    errdefer td.deinit(p.alloc);

    // Optional `implements &? A & B` for Object and Interface
    if ((kind == TypeKindTag.Object || kind == TypeKindTag.Interface) && (try p.peekIsKeyword("implements"))) {
        * = try p.next();
        if ((try p.peekKind()) == TokenKind.Amp) * = try p.next();
        const first_iface = try p.expectName();
        try td.implements.append(p.alloc, try Name.init(p.alloc, first_iface.lexeme));
        while ((try p.peekKind()) == TokenKind.Amp) {
            * = try p.next();
            const next_iface = try p.expectName();
            try td.implements.append(p.alloc, try Name.init(p.alloc, next_iface.lexeme));
        }
    }

    try p.parseConstDirectives(&td.directives);

    switch (kind) {
        TypeKindTag.Scalar => {},
        TypeKindTag.Object, TypeKindTag.Interface => {
            if ((try p.peekKind()) == TokenKind.LBrace) {
                * = try p.next();
                while ((try p.peekKind()) != TokenKind.RBrace) {
                    const f = try parseFieldDefinition(p);
                    try td.fields.append(p.alloc, f);
                }
                * = try p.expect(TokenKind.RBrace);
            }
        },
        TypeKindTag.Union => {
            if ((try p.peekKind()) == TokenKind.Equals) {
                * = try p.next();
                if ((try p.peekKind()) == TokenKind.Pipe) * = try p.next();
                const first_m = try p.expectName();
                try td.members.append(p.alloc, try Name.init(p.alloc, first_m.lexeme));
                while ((try p.peekKind()) == TokenKind.Pipe) {
                    * = try p.next();
                    const next_m = try p.expectName();
                    try td.members.append(p.alloc, try Name.init(p.alloc, next_m.lexeme));
                }
            }
        },
        TypeKindTag.Enum => {
            if ((try p.peekKind()) == TokenKind.LBrace) {
                * = try p.next();
                while ((try p.peekKind()) != TokenKind.RBrace) {
                    let ev_desc = try p.parseOptDescription();
                    errdefer { if (d := ev_desc) unsafe { p.alloc.free(d); } }
                    const val_tok = try p.expectName();
                    let ev_dirs: std.ArrayListUnmanaged(ConstDirective) = .empty;
                    errdefer {
                        for (*d of ev_dirs.items) d.deinit(p.alloc);
                        ev_dirs.deinit(p.alloc);
                    }
                    try p.parseConstDirectives(&ev_dirs);
                    const ev_name = try Name.init(p.alloc, val_tok.lexeme);
                    const owned_desc = ev_desc;
                    ev_desc = null;
                    try td.enum_values.append(p.alloc, EnumValueDefinition {
                        pos: val_tok.pos,
                        description: owned_desc,
                        value: ev_name,
                        directives: ev_dirs,
                    });
                }
                * = try p.expect(TokenKind.RBrace);
            }
        },
        TypeKindTag.InputObject => {
            if ((try p.peekKind()) == TokenKind.LBrace) {
                * = try p.next();
                while ((try p.peekKind()) != TokenKind.RBrace) {
                    const inp = try parseInputValueDefinition(p);
                    try td.input_fields.append(p.alloc, inp);
                }
                * = try p.expect(TokenKind.RBrace);
            }
        },
    }

    return td;
}

fn parseFieldDefinition(p: *Parser): !FieldDefinition {
    let desc = try p.parseOptDescription();
    errdefer { if (d := desc) unsafe { p.alloc.free(d); } }

    const name_tok = try p.expectName();
    let args = ManagedVec<InputValueDefinition>.init(p.alloc);
    errdefer {
        for (*a of args.items) a.deinit(p.alloc);
        args.deinit();
    }
    if ((try p.peekKind()) == TokenKind.LParen) {
        * = try p.next();
        while ((try p.peekKind()) != TokenKind.RParen) {
            try args.push(try parseInputValueDefinition(p));
        }
        * = try p.expect(TokenKind.RParen);
    }

    * = try p.expect(TokenKind.Colon);
    let ty = try p.parseType();
    errdefer ty.deinit(p.alloc);

    let dirs: std.ArrayListUnmanaged(ConstDirective) = .empty;
    errdefer {
        for (*d of dirs.items) d.deinit(p.alloc);
        dirs.deinit(p.alloc);
    }
    try p.parseConstDirectives(&dirs);

    const name = try Name.init(p.alloc, name_tok.lexeme);
    const owned_desc = desc;
    desc = null;
    return FieldDefinition {
        pos: name_tok.pos,
        description: owned_desc,
        name: name,
        arguments: args,
        ty: ty,
        directives: dirs,
    };
}

fn parseInputValueDefinition(p: *Parser): !InputValueDefinition {
    let desc = try p.parseOptDescription();
    errdefer { if (d := desc) unsafe { p.alloc.free(d); } }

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

    const name = try Name.init(p.alloc, name_tok.lexeme);
    const owned_desc = desc;
    desc = null;
    return InputValueDefinition {
        pos: name_tok.pos,
        description: owned_desc,
        name: name,
        ty: ty,
        default_value: def_val,
        directives: dirs,
    };
}

fn parseDirectiveDefinition(p: *Parser, desc: ([]u8)?): !DirectiveDefinition {
    const kw = try p.expectKeyword("directive");
    * = try p.expect(TokenKind.At);
    const name_tok = try p.expectName();

    let def = DirectiveDefinition {
        pos: kw.pos,
        description: desc,
        name: try Name.init(p.alloc, name_tok.lexeme),
        arguments: .empty,
        is_repeatable: false,
        locations: .empty,
    };
    errdefer def.deinit(p.alloc);

    if ((try p.peekKind()) == TokenKind.LParen) {
        * = try p.next();
        while ((try p.peekKind()) != TokenKind.RParen) {
            try def.arguments.append(p.alloc, try parseInputValueDefinition(p));
        }
        * = try p.expect(TokenKind.RParen);
    }

    if (try p.peekIsKeyword("repeatable")) {
        * = try p.next();
        def.is_repeatable = true;
    }

    * = try p.expectKeyword("on");
    if ((try p.peekKind()) == TokenKind.Pipe) * = try p.next();

    const loc1_tok = try p.expectName();
    const loc1 = DirectiveLocation.fromStr(loc1_tok.lexeme) orelse return error.InvalidDirectiveLocation;
    try def.locations.append(p.alloc, loc1);

    while ((try p.peekKind()) == TokenKind.Pipe) {
        * = try p.next();
        const loc_tok = try p.expectName();
        const loc = DirectiveLocation.fromStr(loc_tok.lexeme) orelse return error.InvalidDirectiveLocation;
        try def.locations.append(p.alloc, loc);
    }

    return def;
}
