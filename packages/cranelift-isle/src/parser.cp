// Parser for the ISLE language.
// Ported from `crates.io/cranelift-isle@0.138.1/src/parser.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Pos } from "./files.cp";
import { IsleError, Span } from "./error.cp";
import { Lexer, Token, TokenKind, PositionedToken } from "./lexer.cp";
import {
    Ident,
    Pragma,
    PragmaKind,
    StructField,
    StructFields,
    TupleField,
    TupleFields,
    Fields,
    FieldsKind,
    Variant,
    TypeValue,
    TypeValueKind,
    Type,
    Decl,
    AttrTarget,
    AttrTargetKind,
    AttrKind,
    AttrKindTag,
    Attr,
    Lanes,
    SpecOp,
    ModelType,
    ModelTypeKind,
    ModelField,
    SpecExpr,
    SpecExprKind,
    SpecBinding,
    Arm,
    FieldInit,
    SpecMacro,
    Modifies,
    Spec,
    ModelValue,
    ModelValueKind,
    Model,
    State,
    Signature,
    Form,
    Instantiation,
    Pattern,
    PatternKind,
    LetDef,
    Expr,
    ExprKind,
    IfLet,
    Rule,
    Extractor,
    Extern,
    ExternKind,
    Converter,
    Def,
    DefKind,
    deinitDefs,
} from "./ast.cp";

/// Result of parsing an ISLE source stream.
pub struct ParseResult {
    pub ok: bool = true;
    pub defs: ManagedVec<Def> = ManagedVec<Def>.init(std.heap.page_allocator);
    pub err: IsleError? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        deinitDefs(alloc, &_.defs);
        if (_.err != null) {
            _.err.?.deinit(alloc);
            _.err = null;
        }
    }
}

/// Internal result for `parseIfLetOrExpr`.
struct IfLetOrExpr {
    is_iflet: bool = false;
    iflet: IfLet = IfLet {},
    expr: Expr = Expr {},
}

/// Parse the top-level ISLE definitions and return their AST.
pub fn parse(alloc: std.mem.Allocator, lexer: Lexer): !ParseResult {
    let parser = Parser.new(lexer);
    defer parser.deinit(alloc);
    return parser.parseAll(alloc);
}

/// Parse without positional information (useful for structural equality testing).
pub fn parseWithoutPos(alloc: std.mem.Allocator, lexer: Lexer): !ParseResult {
    let parser = Parser.newWithoutPosTracking(lexer);
    defer parser.deinit(alloc);
    return parser.parseAll(alloc);
}

fn isAlpha(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z');
}

fn isAlnum(c: u8): bool {
    return isAlpha(c) or (c >= '0' and c <= '9');
}

fn parseSpecRadixU128(s: []const u8, radix: u8): u128? {
    if (s.len == 0) return null;
    let acc: u128 = 0;
    for (c of s) {
        let d: u8 = 0;
        if (c >= '0' and c <= '9') {
            d = c - '0';
        } else if (c >= 'a' and c <= 'f') {
            d = @as(u8, 10) + (c - 'a');
        } else if (c >= 'A' and c <= 'F') {
            d = @as(u8, 10) + (c - 'A');
        } else {
            return null;
        }
        if (d >= radix) return null;
        const mul_res = @mulWithOverflow(acc, @as(u128, radix));
        if (mul_res[1] != 0) return null;
        const add_res = @addWithOverflow(mul_res[0], @as(u128, d));
        if (add_res[1] != 0) return null;
        acc = add_res[0];
    }
    return acc;
}

/// The ISLE recursive-descent parser.
pub struct Parser {
    pub lexer: Lexer = Lexer {},
    pub disable_pos: bool = false;
    pub last_err: IsleError? = null;

    /// Construct a new parser from the given lexer.
    pub static fn new(lexer: Lexer): Parser {
        return Parser {
            lexer: lexer,
            disable_pos: false,
            last_err: null,
        };
    }

    /// Construct a new parser with positional tracking disabled.
    pub static fn newWithoutPosTracking(lexer: Lexer): Parser {
        return Parser {
            lexer: lexer,
            disable_pos: true,
            last_err: null,
        };
    }

    /// Free parser resources (lexer lookahead and any unconsumed error).
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.lexer.deinit(alloc);
        if (_.last_err != null) {
            _.last_err.?.deinit(alloc);
            _.last_err = null;
        }
    }

    fn setError(*_, alloc: std.mem.Allocator, p: Pos, msg: []const u8): !void {
        if (_.last_err != null) {
            _.last_err.?.deinit(alloc);
            _.last_err = null;
        }
        _.last_err = try IsleError.parseError(alloc, msg, Span.newSingle(p));
    }

    fn fail(*_, alloc: std.mem.Allocator, p: Pos, msg: []const u8): anyerror {
        try _.setError(alloc, p, msg);
        return error.ParseFailed;
    }

    fn pos(*_): Pos {
        if (!_.disable_pos) {
            if (lh := _.lexer.peek()) {
                return lh.pos;
            }
            return _.lexer.pos();
        }
        return Pos.defaultPos();
    }

    fn isKind(*_, kind: TokenKind): bool {
        if (lh := _.lexer.peek()) {
            return lh.token.kind == kind;
        }
        return false;
    }

    fn isLParen(*_): bool {
        return _.isKind(TokenKind.LParen);
    }

    fn isRParen(*_): bool {
        return _.isKind(TokenKind.RParen);
    }

    fn isAt(*_): bool {
        return _.isKind(TokenKind.At);
    }

    fn isSym(*_): bool {
        return _.isKind(TokenKind.Symbol);
    }

    fn isInt(*_): bool {
        return _.isKind(TokenKind.Int);
    }

    fn isConst(*_): bool {
        if (lh := _.lexer.peek()) {
            if (lh.token.kind == .Symbol) {
                const s = lh.token.symSlice();
                return s.len > 0 and s[0] == '$';
            }
        }
        return false;
    }

    fn isSpecBitVector(*_): bool {
        if (lh := _.lexer.peek()) {
            if (lh.token.kind == .Symbol) {
                const s = lh.token.symSlice();
                return std.mem.startsWith(u8, s, "#x") or std.mem.startsWith(u8, s, "#b");
            }
        }
        return false;
    }

    fn isSpecBool(*_): bool {
        if (lh := _.lexer.peek()) {
            if (lh.token.kind == .Symbol) {
                const s = lh.token.symSlice();
                return std.mem.eql(u8, s, "true") or std.mem.eql(u8, s, "false");
            }
        }
        return false;
    }

    fn nextTok(*_, alloc: std.mem.Allocator): !PositionedToken? {
        const res = try _.lexer.next(alloc);
        if (!res.ok) {
            if (_.last_err != null) {
                _.last_err.?.deinit(alloc);
                _.last_err = null;
            }
            _.last_err = res.err;
            return error.ParseFailed;
        }
        return res.item;
    }

    fn expectKind(*_, alloc: std.mem.Allocator, kind: TokenKind, expected_name: []const u8): !Token {
        if (lh := _.lexer.peek()) {
            if (lh.token.kind != kind) {
                const p = lh.pos;
                const msg = try std.fmt.allocPrint(alloc, "Unexpected token, expected {s}", .{expected_name});
                defer { unsafe { alloc.free(msg); } }
                return _.fail(alloc, p, msg);
            }
            const pt = (try _.nextTok(alloc)).?;
            return pt.token;
        }
        return _.fail(alloc, _.lexer.pos(), "Unexpected EOF");
    }

    fn expectLParen(*_, alloc: std.mem.Allocator): !void {
        let tok = try _.expectKind(alloc, TokenKind.LParen, "(");
        tok.deinit(alloc);
    }

    fn expectRParen(*_, alloc: std.mem.Allocator): !void {
        let tok = try _.expectKind(alloc, TokenKind.RParen, ")");
        tok.deinit(alloc);
    }

    fn expectAt(*_, alloc: std.mem.Allocator): !void {
        let tok = try _.expectKind(alloc, TokenKind.At, "@");
        tok.deinit(alloc);
    }

    fn expectSymbol(*_, alloc: std.mem.Allocator): ![]u8 {
        const tok = try _.expectKind(alloc, TokenKind.Symbol, "symbol");
        return tok.sym orelse try unsafe { alloc.dupe(u8, "") };
    }

    fn expectInt(*_, alloc: std.mem.Allocator): !i128 {
        const tok = try _.expectKind(alloc, TokenKind.Int, "integer");
        return tok.int_val;
    }

    fn eatSymStr(*_, alloc: std.mem.Allocator, target: []const u8): !bool {
        if (lh := _.lexer.peek()) {
            if (lh.token.kind == .Symbol and std.mem.eql(u8, lh.token.symSlice(), target)) {
                let pt = (try _.nextTok(alloc)).?;
                pt.deinit(alloc);
                return true;
            }
        }
        return false;
    }

    /// Parse all definitions in the token stream into a `ParseResult`.
    pub fn parseAll(*_, alloc: std.mem.Allocator): !ParseResult {
        let defs = ManagedVec<Def>.init(alloc);
        while (!_.lexer.eof()) {
            const def = _.parseDef(alloc) catch |e| {
                deinitDefs(alloc, &defs);
                if (e == error.ParseFailed) {
                    const err = _.last_err;
                    _.last_err = null;
                    return ParseResult {
                        ok: false,
                        defs: ManagedVec<Def>.init(alloc),
                        err: err,
                    };
                }
                return e;
            };
            try defs.push(def);
        }
        return ParseResult {
            ok: true,
            defs: defs,
            err: null,
        };
    }

    fn parseDef(*_, alloc: std.mem.Allocator): !Def {
        try _.expectLParen(alloc);
        const p = _.pos();
        const kw = try _.expectSymbol(alloc);
        defer { unsafe { alloc.free(kw); } }

        let def = Def {};
        if (std.mem.eql(u8, kw, "pragma")) {
            def = Def { kind: DefKind.Pragma, pragma: try _.parsePragma(alloc) };
        } else if (std.mem.eql(u8, kw, "type")) {
            def = Def { kind: DefKind.Type, ty: try _.parseType(alloc) };
        } else if (std.mem.eql(u8, kw, "decl")) {
            def = Def { kind: DefKind.Decl, decl: try _.parseDecl(alloc) };
        } else if (std.mem.eql(u8, kw, "attr")) {
            def = Def { kind: DefKind.Attr, attr: try _.parseAttr(alloc) };
        } else if (std.mem.eql(u8, kw, "spec")) {
            def = Def { kind: DefKind.Spec, spec: try _.parseSpec(alloc) };
        } else if (std.mem.eql(u8, kw, "macro")) {
            def = Def { kind: DefKind.SpecMacro, spec_macro: try _.parseSpecMacro(alloc) };
        } else if (std.mem.eql(u8, kw, "state")) {
            def = Def { kind: DefKind.State, state: try _.parseState(alloc) };
        } else if (std.mem.eql(u8, kw, "model")) {
            def = Def { kind: DefKind.Model, model: try _.parseModel(alloc) };
        } else if (std.mem.eql(u8, kw, "form")) {
            def = Def { kind: DefKind.Form, form: try _.parseForm(alloc) };
        } else if (std.mem.eql(u8, kw, "instantiate")) {
            def = Def { kind: DefKind.Instantiation, instantiation: try _.parseInstantiation(alloc) };
        } else if (std.mem.eql(u8, kw, "rule")) {
            def = Def { kind: DefKind.Rule, rule: try _.parseRule(alloc) };
        } else if (std.mem.eql(u8, kw, "extractor")) {
            def = Def { kind: DefKind.Extractor, extractor: try _.parseEtor(alloc) };
        } else if (std.mem.eql(u8, kw, "extern")) {
            def = Def { kind: DefKind.Extern, ext: try _.parseExtern(alloc) };
        } else if (std.mem.eql(u8, kw, "convert")) {
            def = Def { kind: DefKind.Converter, converter: try _.parseConverter(alloc) };
        } else {
            const msg = try std.fmt.allocPrint(alloc, "Unexpected identifier: {s}", .{kw});
            defer { unsafe { alloc.free(msg); } }
            return _.fail(alloc, p, msg);
        }

        errdefer def.deinit(alloc);
        try _.expectRParen(alloc);
        return def;
    }

    fn strToIdent(*_, alloc: std.mem.Allocator, p: Pos, s: []const u8): !Ident {
        if (s.len == 0) {
            return _.fail(alloc, p, "empty symbol");
        }
        const first = s[0];
        if (!isAlpha(first) and first != '_' and first != '$') {
            const msg = try std.fmt.allocPrint(alloc, "Identifier '{s}' does not start with letter or _ or $", .{s});
            defer { unsafe { alloc.free(msg); } }
            return _.fail(alloc, p, msg);
        }
        let i: usize = 1;
        while (i < s.len) {
            const c = s[i];
            if (!isAlnum(c) and c != '_' and c != '.' and c != '$') {
                const msg = try std.fmt.allocPrint(alloc, "Identifier '{s}' contains invalid character (not a-z, A-Z, 0-9, _, ., $)", .{s});
                defer { unsafe { alloc.free(msg); } }
                return _.fail(alloc, p, msg);
            }
            i += 1;
        }
        return Ident.init(alloc, s, p);
    }

    fn parseIdent(*_, alloc: std.mem.Allocator): !Ident {
        const p = _.pos();
        const s = try _.expectSymbol(alloc);
        defer { unsafe { alloc.free(s); } }
        return _.strToIdent(alloc, p, s);
    }

    fn parseConst(*_, alloc: std.mem.Allocator): !Ident {
        const p = _.pos();
        let ident = try _.parseIdent(alloc);
        defer ident.deinit(alloc);
        if (ident.name.len > 0 and ident.name[0] == '$') {
            return Ident.init(alloc, ident.name[1..], ident.pos);
        }
        return _.fail(alloc, p, "Not a constant identifier; must start with a '$'");
    }

    fn parsePragma(*_, alloc: std.mem.Allocator): !Pragma {
        let ident = try _.parseIdent(alloc);
        defer ident.deinit(alloc);
        const msg = try std.fmt.allocPrint(alloc, "Unknown pragma '{s}'", .{ident.name});
        defer { unsafe { alloc.free(msg); } }
        return _.fail(alloc, ident.pos, msg);
    }

    fn parseType(*_, alloc: std.mem.Allocator): !Type {
        const p = _.pos();
        let name = try _.parseIdent(alloc);
        errdefer name.deinit(alloc);

        let is_extern = false;
        let is_nodebug = false;
        while (_.isSym()) {
            const sym = try _.expectSymbol(alloc);
            defer { unsafe { alloc.free(sym); } }
            if (std.mem.eql(u8, sym, "extern")) {
                is_extern = true;
            } else if (std.mem.eql(u8, sym, "nodebug")) {
                is_nodebug = true;
            } else {
                const msg = try std.fmt.allocPrint(alloc, "unknown type declaration modifier: {s}", .{sym});
                defer { unsafe { alloc.free(msg); } }
                return _.fail(alloc, _.pos(), msg);
            }
        }

        const ty = try _.parseTypeValue(alloc);
        return Type {
            name: name,
            is_extern: is_extern,
            is_nodebug: is_nodebug,
            ty: ty,
            pos: p,
        };
    }

    fn parseTypeValue(*_, alloc: std.mem.Allocator): !TypeValue {
        const p = _.pos();
        try _.expectLParen(alloc);
        if (try _.eatSymStr(alloc, "primitive")) {
            let prim = try _.parseIdent(alloc);
            errdefer prim.deinit(alloc);
            try _.expectRParen(alloc);
            return TypeValue {
                kind: TypeValueKind.Primitive,
                primitive_ident: prim,
                pos: p,
            };
        } else if (try _.eatSymStr(alloc, "enum")) {
            let variants = ManagedVec<Variant>.init(alloc);
            errdefer {
                let i: usize = 0;
                while (i < variants.items.len) {
                    variants.items[i].deinit(alloc);
                    i += 1;
                }
                variants.deinit();
            }
            while (!_.isRParen()) {
                try variants.push(try _.parseTypeVariant(alloc));
            }
            try _.expectRParen(alloc);
            return TypeValue {
                kind: TypeValueKind.Enum,
                variants: variants,
                pos: p,
            };
        } else if (try _.eatSymStr(alloc, "struct")) {
            let fields = try _.parseFields(alloc);
            errdefer fields.deinit(alloc);
            try _.expectRParen(alloc);
            return TypeValue {
                kind: TypeValueKind.Struct,
                struct_fields: fields,
                pos: p,
            };
        }
        return _.fail(alloc, p, "Unknown type definition");
    }

    fn parseTypeVariant(*_, alloc: std.mem.Allocator): !Variant {
        if (_.isSym()) {
            const p = _.pos();
            const name = try _.parseIdent(alloc);
            return Variant {
                name: name,
                fields: Fields.unit(),
                pos: p,
            };
        }
        const p = _.pos();
        try _.expectLParen(alloc);
        let name = try _.parseIdent(alloc);
        errdefer name.deinit(alloc);
        let fields = try _.parseFields(alloc);
        errdefer fields.deinit(alloc);
        try _.expectRParen(alloc);
        return Variant {
            name: name,
            fields: fields,
            pos: p,
        };
    }

    fn parseFields(*_, alloc: std.mem.Allocator): !Fields {
        if (_.isRParen()) {
            return Fields.unit();
        } else if (_.isLParen()) {
            return Fields.fromStruct(try _.parseStructFields(alloc));
        }
        return Fields.fromTuple(try _.parseTupleFields(alloc));
    }

    fn parseStructFields(*_, alloc: std.mem.Allocator): !StructFields {
        const p = _.pos();
        let fields = ManagedVec<StructField>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < fields.items.len) {
                fields.items[i].deinit(alloc);
                i += 1;
            }
            fields.deinit();
        }
        while (!_.isRParen()) {
            try fields.push(try _.parseStructField(alloc));
        }
        return StructFields { fields: fields, pos: p };
    }

    fn parseStructField(*_, alloc: std.mem.Allocator): !StructField {
        const p = _.pos();
        try _.expectLParen(alloc);
        let name = try _.parseIdent(alloc);
        errdefer name.deinit(alloc);
        let ty = try _.parseIdent(alloc);
        errdefer ty.deinit(alloc);
        try _.expectRParen(alloc);
        return StructField { name: name, ty: ty, pos: p };
    }

    fn parseTupleFields(*_, alloc: std.mem.Allocator): !TupleFields {
        const p = _.pos();
        let fields = ManagedVec<TupleField>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < fields.items.len) {
                fields.items[i].deinit(alloc);
                i += 1;
            }
            fields.deinit();
        }
        while (!_.isRParen()) {
            const idx = fields.items.len;
            const fp = _.pos();
            const ty = try _.parseIdent(alloc);
            try fields.push(TupleField { index: idx, ty: ty, pos: fp });
        }
        return TupleFields { fields: fields, pos: p };
    }

    fn parseDecl(*_, alloc: std.mem.Allocator): !Decl {
        const p = _.pos();
        const pure = try _.eatSymStr(alloc, "pure");
        const multi = try _.eatSymStr(alloc, "multi");
        const partial = try _.eatSymStr(alloc, "partial");
        const rec = try _.eatSymStr(alloc, "rec");

        let term = try _.parseIdent(alloc);
        errdefer term.deinit(alloc);

        try _.expectLParen(alloc);
        let arg_tys = ManagedVec<Ident>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < arg_tys.items.len) {
                arg_tys.items[i].deinit(alloc);
                i += 1;
            }
            arg_tys.deinit();
        }
        while (!_.isRParen()) {
            try arg_tys.push(try _.parseIdent(alloc));
        }
        try _.expectRParen(alloc);

        const ret_ty = try _.parseIdent(alloc);
        return Decl {
            term: term,
            arg_tys: arg_tys,
            ret_ty: ret_ty,
            pure: pure,
            multi: multi,
            partial: partial,
            rec: rec,
            pos: p,
        };
    }

    fn parseAttr(*_, alloc: std.mem.Allocator): !Attr {
        const p = _.pos();
        const is_rule = try _.eatSymStr(alloc, "rule");
        let name = try _.parseIdent(alloc);
        errdefer name.deinit(alloc);
        const target = AttrTarget {
            kind: if (is_rule) AttrTargetKind.Rule else AttrTargetKind.Term,
            ident: name,
        };
        let kinds = ManagedVec<AttrKind>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < kinds.items.len) {
                kinds.items[i].deinit(alloc);
                i += 1;
            }
            kinds.deinit();
        }
        while (!_.isRParen()) {
            try kinds.push(try _.parseAttrKind(alloc));
        }
        return Attr {
            target: target,
            kinds: kinds,
            pos: p,
        };
    }

    fn parseAttrKind(*_, alloc: std.mem.Allocator): !AttrKind {
        try _.expectLParen(alloc);
        const p = _.pos();
        const kw = try _.expectSymbol(alloc);
        defer { unsafe { alloc.free(kw); } }
        let kind = AttrKind {};
        if (std.mem.eql(u8, kw, "veri")) {
            kind = try _.parseAttrKindVeri(alloc);
        } else if (std.mem.eql(u8, kw, "tag")) {
            kind = AttrKind {
                tag: AttrKindTag.Tag,
                tag_ident: try _.parseIdent(alloc),
            };
        } else {
            const msg = try std.fmt.allocPrint(alloc, "Not a valid attribute: {s}", .{kw});
            defer { unsafe { alloc.free(msg); } }
            return _.fail(alloc, p, msg);
        }
        errdefer kind.deinit(alloc);
        try _.expectRParen(alloc);
        return kind;
    }

    fn parseAttrKindVeri(*_, alloc: std.mem.Allocator): !AttrKind {
        const p = _.pos();
        const kw = try _.expectSymbol(alloc);
        defer { unsafe { alloc.free(kw); } }
        if (std.mem.eql(u8, kw, "chain")) {
            return AttrKind { tag: AttrKindTag.Chain };
        } else if (std.mem.eql(u8, kw, "priority")) {
            return AttrKind { tag: AttrKindTag.Priority };
        }
        const msg = try std.fmt.allocPrint(alloc, "Not a valid verification attribute: {s}", .{kw});
        defer { unsafe { alloc.free(msg); } }
        return _.fail(alloc, p, msg);
    }

    fn parseSpec(*_, alloc: std.mem.Allocator): !Spec {
        const p = _.pos();
        try _.expectLParen(alloc);
        let term = try _.parseIdent(alloc);
        errdefer term.deinit(alloc);

        let args = ManagedVec<Ident>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < args.items.len) {
                args.items[i].deinit(alloc);
                i += 1;
            }
            args.deinit();
        }
        while (!_.isRParen()) {
            try args.push(try _.parseIdent(alloc));
        }
        try _.expectRParen(alloc);

        let spec = Spec {
            term: term,
            args: args,
            pos: p,
        };
        errdefer spec.deinit(alloc);

        while (_.isLParen()) {
            try _.expectLParen(alloc);
            const kw = try _.expectSymbol(alloc);
            defer { unsafe { alloc.free(kw); } }
            if (std.mem.eql(u8, kw, "provide")) {
                while (!_.isRParen()) {
                    if (spec.provides.capacity() == 0) spec.provides.alloc = alloc;
                    try spec.provides.push(try _.parseSpecExpr(alloc));
                }
            } else if (std.mem.eql(u8, kw, "require")) {
                while (!_.isRParen()) {
                    if (spec.requires.capacity() == 0) spec.requires.alloc = alloc;
                    try spec.requires.push(try _.parseSpecExpr(alloc));
                }
            } else if (std.mem.eql(u8, kw, "match")) {
                while (!_.isRParen()) {
                    if (spec.matches.capacity() == 0) spec.matches.alloc = alloc;
                    try spec.matches.push(try _.parseSpecExpr(alloc));
                }
            } else if (std.mem.eql(u8, kw, "modifies")) {
                let st = try _.parseIdent(alloc);
                errdefer st.deinit(alloc);
                let cond: Ident? = null;
                if (_.isSym()) {
                    cond = try _.parseIdent(alloc);
                }
                if (spec.modifies.capacity() == 0) spec.modifies.alloc = alloc;
                try spec.modifies.push(Modifies { state: st, cond: cond });
            } else {
                const msg = try std.fmt.allocPrint(alloc, "Invalid spec: unexpected field {s}", .{kw});
                defer { unsafe { alloc.free(msg); } }
                return _.fail(alloc, p, msg);
            }
            try _.expectRParen(alloc);
        }
        return spec;
    }

    fn parseSpecMacro(*_, alloc: std.mem.Allocator): !SpecMacro {
        const p = _.pos();
        try _.expectLParen(alloc);
        let name = try _.parseIdent(alloc);
        errdefer name.deinit(alloc);
        let params = ManagedVec<Ident>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < params.items.len) {
                params.items[i].deinit(alloc);
                i += 1;
            }
            params.deinit();
        }
        while (!_.isRParen()) {
            try params.push(try _.parseIdent(alloc));
        }
        try _.expectRParen(alloc);
        const body = try _.parseSpecExpr(alloc);
        return SpecMacro {
            name: name,
            params: params,
            body: body,
            pos: p,
        };
    }

    fn parseLaneMap(*_, alloc: std.mem.Allocator, p: Pos, reduce: Lanes): !SpecExpr {
        let out = SpecExpr {
            kind: SpecExprKind.LaneMap,
            reduce: reduce,
            pos: p,
        };
        errdefer out.deinit(alloc);

        try _.expectLParen(alloc);
        while (!_.isRParen()) {
            try _.expectLParen(alloc);
            let ident = try _.parseIdent(alloc);
            errdefer ident.deinit(alloc);
            let sub = try unsafe { alloc.create(SpecExpr) };
            errdefer { unsafe { alloc.destroy(sub); } }
            sub.* = try _.parseSpecExpr(alloc);
            try _.expectRParen(alloc);
            if (out.bindings.capacity() == 0) out.bindings.alloc = alloc;
            try out.bindings.push(SpecBinding { name: ident, expr: sub });
        }
        try _.expectRParen(alloc);
        let body = try unsafe { alloc.create(SpecExpr) };
        errdefer { unsafe { alloc.destroy(body); } }
        body.* = try _.parseSpecExpr(alloc);
        out.sub_a = body;
        try _.expectRParen(alloc);
        return out;
    }

    fn parseSpecExpr(*_, alloc: std.mem.Allocator): !SpecExpr {
        const p = _.pos();
        if (_.isSpecBitVector()) {
            const s = try _.expectSymbol(alloc);
            defer { unsafe { alloc.free(s); } }
            if (std.mem.startsWith(u8, s, "#b")) {
                const digits = s[2..];
                const val = parseSpecRadixU128(digits, 2) orelse {
                    return _.fail(alloc, p, "Not a constant binary bit vector");
                };
                return SpecExpr {
                    kind: SpecExprKind.ConstBitVec,
                    bv_val: val,
                    bv_width: digits.len,
                    pos: p,
                };
            } else if (std.mem.startsWith(u8, s, "#x")) {
                const digits = s[2..];
                const val = parseSpecRadixU128(digits, 16) orelse {
                    return _.fail(alloc, p, "Not a constant hex bit vector");
                };
                return SpecExpr {
                    kind: SpecExprKind.ConstBitVec,
                    bv_val: val,
                    bv_width: digits.len * 4,
                    pos: p,
                };
            }
            return _.fail(alloc, p, "Not a constant bit vector");
        } else if (_.isInt()) {
            return SpecExpr {
                kind: SpecExprKind.ConstInt,
                int_val: try _.expectInt(alloc),
                pos: p,
            };
        } else if (_.isSpecBool()) {
            const s = try _.expectSymbol(alloc);
            defer { unsafe { alloc.free(s); } }
            return SpecExpr {
                kind: SpecExprKind.ConstBool,
                bool_val: std.mem.eql(u8, s, "true"),
                pos: p,
            };
        } else if (_.isSym()) {
            return SpecExpr {
                kind: SpecExprKind.Var,
                ident: try _.parseIdent(alloc),
                pos: p,
            };
        } else if (_.isLParen()) {
            try _.expectLParen(alloc);
            if (try _.eatSymStr(alloc, "switch")) {
                let out = SpecExpr {
                    kind: SpecExprKind.Op,
                    op: SpecOp.Switch,
                    pos: p,
                };
                errdefer out.deinit(alloc);
                if (out.args.capacity() == 0) out.args.alloc = alloc;
                try out.args.push(try _.parseSpecExpr(alloc));
                while (!_.isRParen()) {
                    try _.expectLParen(alloc);
                    const pp = _.pos();
                    let l = try unsafe { alloc.create(SpecExpr) };
                    errdefer { unsafe { alloc.destroy(l); } }
                    l.* = try _.parseSpecExpr(alloc);
                    let r = try unsafe { alloc.create(SpecExpr) };
                    errdefer {
                        l.deinit(alloc);
                        unsafe { alloc.destroy(r); }
                    }
                    r.* = try _.parseSpecExpr(alloc);
                    try _.expectRParen(alloc);
                    if (out.args.capacity() == 0) out.args.alloc = alloc;
                    try out.args.push(SpecExpr {
                        kind: SpecExprKind.Pair,
                        sub_a: l,
                        sub_b: r,
                        pos: pp,
                    });
                }
                try _.expectRParen(alloc);
                return out;
            } else if (try _.eatSymStr(alloc, "let")) {
                let out = SpecExpr { kind: SpecExprKind.Let, pos: p };
                errdefer out.deinit(alloc);
                try _.expectLParen(alloc);
                while (!_.isRParen()) {
                    try _.expectLParen(alloc);
                    let ident = try _.parseIdent(alloc);
                    errdefer ident.deinit(alloc);
                    let sub = try unsafe { alloc.create(SpecExpr) };
                    errdefer { unsafe { alloc.destroy(sub); } }
                    sub.* = try _.parseSpecExpr(alloc);
                    try _.expectRParen(alloc);
                    if (out.bindings.capacity() == 0) out.bindings.alloc = alloc;
                    try out.bindings.push(SpecBinding { name: ident, expr: sub });
                }
                try _.expectRParen(alloc);
                let body = try unsafe { alloc.create(SpecExpr) };
                errdefer { unsafe { alloc.destroy(body); } }
                body.* = try _.parseSpecExpr(alloc);
                out.sub_a = body;
                try _.expectRParen(alloc);
                return out;
            } else if (try _.eatSymStr(alloc, "lanemap")) {
                return _.parseLaneMap(alloc, p, Lanes.Map);
            } else if (try _.eatSymStr(alloc, "all_lanes")) {
                return _.parseLaneMap(alloc, p, Lanes.All);
            } else if (try _.eatSymStr(alloc, "any_lanes")) {
                return _.parseLaneMap(alloc, p, Lanes.Any);
            } else if (try _.eatSymStr(alloc, "with")) {
                let out = SpecExpr { kind: SpecExprKind.With, pos: p };
                errdefer out.deinit(alloc);
                try _.expectLParen(alloc);
                while (!_.isRParen()) {
                    if (out.idents.capacity() == 0) out.idents.alloc = alloc;
                    try out.idents.push(try _.parseIdent(alloc));
                }
                try _.expectRParen(alloc);
                let body = try unsafe { alloc.create(SpecExpr) };
                errdefer { unsafe { alloc.destroy(body); } }
                body.* = try _.parseSpecExpr(alloc);
                out.sub_a = body;
                try _.expectRParen(alloc);
                return out;
            } else if (try _.eatSymStr(alloc, "match")) {
                let out = SpecExpr { kind: SpecExprKind.Match, pos: p };
                errdefer out.deinit(alloc);
                let target = try unsafe { alloc.create(SpecExpr) };
                errdefer { unsafe { alloc.destroy(target); } }
                target.* = try _.parseSpecExpr(alloc);
                out.sub_a = target;
                while (!_.isRParen()) {
                    if (out.arms.capacity() == 0) out.arms.alloc = alloc;
                    try out.arms.push(try _.parseArm(alloc));
                }
                try _.expectRParen(alloc);
                return out;
            } else if (try _.eatSymStr(alloc, "struct")) {
                let out = SpecExpr { kind: SpecExprKind.Struct, pos: p };
                errdefer out.deinit(alloc);
                while (!_.isRParen()) {
                    if (out.fields.capacity() == 0) out.fields.alloc = alloc;
                    try out.fields.push(try _.parseFieldInit(alloc));
                }
                try _.expectRParen(alloc);
                return out;
            } else if (try _.eatSymStr(alloc, "macro")) {
                let out = SpecExpr { kind: SpecExprKind.Macro, pos: p };
                errdefer out.deinit(alloc);
                try _.expectLParen(alloc);
                while (!_.isRParen()) {
                    if (out.idents.capacity() == 0) out.idents.alloc = alloc;
                    try out.idents.push(try _.parseIdent(alloc));
                }
                try _.expectRParen(alloc);
                let body = try unsafe { alloc.create(SpecExpr) };
                errdefer { unsafe { alloc.destroy(body); } }
                body.* = try _.parseSpecExpr(alloc);
                out.sub_a = body;
                try _.expectRParen(alloc);
                return out;
            } else if (try _.eatSymStr(alloc, "as")) {
                let out = SpecExpr { kind: SpecExprKind.As, pos: p };
                errdefer out.deinit(alloc);
                let sub = try unsafe { alloc.create(SpecExpr) };
                errdefer { unsafe { alloc.destroy(sub); } }
                sub.* = try _.parseSpecExpr(alloc);
                out.sub_a = sub;
                let mt = try unsafe { alloc.create(ModelType) };
                errdefer { unsafe { alloc.destroy(mt); } }
                mt.* = try _.parseModelType(alloc);
                out.model_ty = mt;
                try _.expectRParen(alloc);
                return out;
            } else if (_.isSym() and !_.isSpecBitVector()) {
                const sym_pos = _.pos();
                const sym = try _.expectSymbol(alloc);
                defer { unsafe { alloc.free(sym); } }

                if (sym.len > 0 and sym[sym.len - 1] == '?') {
                    let variant = try _.strToIdent(alloc, sym_pos, sym[0..sym.len - 1]);
                    errdefer variant.deinit(alloc);
                    let sub = try unsafe { alloc.create(SpecExpr) };
                    errdefer { unsafe { alloc.destroy(sub); } }
                    sub.* = try _.parseSpecExpr(alloc);
                    try _.expectRParen(alloc);
                    return SpecExpr {
                        kind: SpecExprKind.Discriminator,
                        ident: variant,
                        sub_a: sub,
                        pos: p,
                    };
                } else if (sym.len > 0 and sym[sym.len - 1] == '!') {
                    let out = SpecExpr {
                        kind: SpecExprKind.Expand,
                        ident: try _.strToIdent(alloc, sym_pos, sym[0..sym.len - 1]),
                        pos: p,
                    };
                    errdefer out.deinit(alloc);
                    while (!_.isRParen()) {
                        if (out.args.capacity() == 0) out.args.alloc = alloc;
                        try out.args.push(try _.parseSpecExpr(alloc));
                    }
                    try _.expectRParen(alloc);
                    return out;
                } else if (op := lookupSpecOp(sym)) {
                    let out = SpecExpr {
                        kind: SpecExprKind.Op,
                        op: op,
                        pos: p,
                    };
                    errdefer out.deinit(alloc);
                    while (!_.isRParen()) {
                        if (out.args.capacity() == 0) out.args.alloc = alloc;
                        try out.args.push(try _.parseSpecExpr(alloc));
                    }
                    try _.expectRParen(alloc);
                    return out;
                } else if (sym.len > 0 and sym[0] == ':') {
                    let field = try _.strToIdent(alloc, sym_pos, sym[1..]);
                    errdefer field.deinit(alloc);
                    let sub = try unsafe { alloc.create(SpecExpr) };
                    errdefer { unsafe { alloc.destroy(sub); } }
                    sub.* = try _.parseSpecExpr(alloc);
                    try _.expectRParen(alloc);
                    return SpecExpr {
                        kind: SpecExprKind.Field,
                        ident: field,
                        sub_a: sub,
                        pos: p,
                    };
                } else if (dot_idx := std.mem.indexOfScalar(u8, sym, '.')) {
                    let ename = try _.strToIdent(alloc, p, sym[0..dot_idx]);
                    errdefer ename.deinit(alloc);
                    let vname = try _.strToIdent(alloc, p, sym[dot_idx + 1..]);
                    errdefer vname.deinit(alloc);
                    let out = SpecExpr {
                        kind: SpecExprKind.Enum,
                        ident: ename,
                        ident2: vname,
                        pos: p,
                    };
                    errdefer out.deinit(alloc);
                    while (!_.isRParen()) {
                        if (out.args.capacity() == 0) out.args.alloc = alloc;
                        try out.args.push(try _.parseSpecExpr(alloc));
                    }
                    try _.expectRParen(alloc);
                    return out;
                }
                return _.fail(alloc, p, "Unexpected spec expression");
            }
            return _.fail(alloc, p, "Unexpected spec expression");
        }
        return _.fail(alloc, p, "Unexpected spec expression");
    }

    fn parseArm(*_, alloc: std.mem.Allocator): !Arm {
        try _.expectLParen(alloc);
        const p = _.pos();
        try _.expectLParen(alloc);
        let variant = try _.parseIdent(alloc);
        errdefer variant.deinit(alloc);
        let args = ManagedVec<Ident>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < args.items.len) {
                args.items[i].deinit(alloc);
                i += 1;
            }
            args.deinit();
        }
        while (!_.isRParen()) {
            try args.push(try _.parseIdent(alloc));
        }
        try _.expectRParen(alloc);
        let body = try unsafe { alloc.create(SpecExpr) };
        errdefer { unsafe { alloc.destroy(body); } }
        body.* = try _.parseSpecExpr(alloc);
        try _.expectRParen(alloc);
        return Arm {
            variant: variant,
            args: args,
            body: body,
            pos: p,
        };
    }

    fn parseFieldInit(*_, alloc: std.mem.Allocator): !FieldInit {
        try _.expectLParen(alloc);
        const p = _.pos();
        let name = try _.parseIdent(alloc);
        errdefer name.deinit(alloc);
        let val = try unsafe { alloc.create(SpecExpr) };
        errdefer { unsafe { alloc.destroy(val); } }
        val.* = try _.parseSpecExpr(alloc);
        try _.expectRParen(alloc);
        return FieldInit { name: name, value: val, pos: p };
    }

    fn parseModel(*_, alloc: std.mem.Allocator): !Model {
        const p = _.pos();
        let name = try _.parseIdent(alloc);
        errdefer name.deinit(alloc);
        try _.expectLParen(alloc);
        let val = ModelValue {};
        if (try _.eatSymStr(alloc, "type")) {
            val = ModelValue {
                kind: ModelValueKind.TypeValue,
                ty: try _.parseModelType(alloc),
            };
        } else if (try _.eatSymStr(alloc, "const")) {
            val = ModelValue {
                kind: ModelValueKind.ConstValue,
                const_expr: try _.parseSpecExpr(alloc),
            };
        } else {
            return _.fail(alloc, p, "Model must be a type or const");
        }
        errdefer val.deinit(alloc);
        try _.expectRParen(alloc);
        return Model { name: name, val: val };
    }

    fn parseModelType(*_, alloc: std.mem.Allocator): !ModelType {
        const p = _.pos();
        if (try _.eatSymStr(alloc, "!")) {
            return ModelType { kind: ModelTypeKind.Unspecified };
        } else if (try _.eatSymStr(alloc, "_")) {
            return ModelType { kind: ModelTypeKind.Auto };
        } else if (try _.eatSymStr(alloc, "Bool")) {
            return ModelType { kind: ModelTypeKind.Bool };
        } else if (try _.eatSymStr(alloc, "Int")) {
            return ModelType { kind: ModelTypeKind.Int };
        } else if (try _.eatSymStr(alloc, "Unit")) {
            return ModelType { kind: ModelTypeKind.Unit };
        } else if (_.isLParen()) {
            try _.expectLParen(alloc);
            if (try _.eatSymStr(alloc, "bv")) {
                if (_.isLParen()) {
                    try _.expectLParen(alloc);
                    let widths = ManagedVec<usize>.init(alloc);
                    while (!_.isRParen()) {
                        const w = try _.expectInt(alloc);
                        if (w < 0) return _.fail(alloc, p, "Invalid BitVector width");
                        try widths.push(@intCast(w));
                    }
                    try _.expectRParen(alloc);
                    try _.expectRParen(alloc);
                    if (widths.items.len == 0) {
                        return _.fail(alloc, p, "Empty BitVector width set");
                    }
                    return ModelType {
                        kind: ModelTypeKind.BitVecOneOf,
                        bv_widths: widths,
                    };
                }
                let width: usize? = null;
                if (_.isRParen()) {
                    width = null;
                } else if (_.isInt()) {
                    const w = try _.expectInt(alloc);
                    if (w < 0) return _.fail(alloc, p, "Invalid BitVector width");
                    width = @intCast(w);
                } else {
                    return _.fail(alloc, p, "Badly formed BitVector (bv ...)");
                }
                if (lane_bits := width) {
                    if (try _.eatSymStr(alloc, "x")) {
                        const lanes_i = try _.expectInt(alloc);
                        if (lanes_i <= 0) return _.fail(alloc, p, "Invalid BitVector lane count");
                        try _.expectRParen(alloc);
                        return ModelType {
                            kind: ModelTypeKind.BitVecLanes,
                            lane_bits: lane_bits,
                            lanes: @intCast(lanes_i),
                        };
                    }
                }
                try _.expectRParen(alloc);
                return ModelType {
                    kind: ModelTypeKind.BitVec,
                    bv_width: width,
                };
            } else if (try _.eatSymStr(alloc, "struct")) {
                let fields = ManagedVec<ModelField>.init(alloc);
                errdefer {
                    let i: usize = 0;
                    while (i < fields.items.len) {
                        fields.items[i].deinit(alloc);
                        i += 1;
                    }
                    fields.deinit();
                }
                while (!_.isRParen()) {
                    try _.expectLParen(alloc);
                    let fname = try _.parseIdent(alloc);
                    errdefer fname.deinit(alloc);
                    let fty = try unsafe { alloc.create(ModelType) };
                    errdefer { unsafe { alloc.destroy(fty); } }
                    fty.* = try _.parseModelType(alloc);
                    try _.expectRParen(alloc);
                    try fields.push(ModelField { name: fname, ty: fty });
                }
                try _.expectRParen(alloc);
                return ModelType {
                    kind: ModelTypeKind.Struct,
                    struct_fields: fields,
                };
            } else if (try _.eatSymStr(alloc, "named")) {
                let name = try _.parseIdent(alloc);
                errdefer name.deinit(alloc);
                try _.expectRParen(alloc);
                return ModelType {
                    kind: ModelTypeKind.Named,
                    named: name,
                };
            }
            return _.fail(alloc, p, "Badly formed model: should be BitVector (bv ...) or Struct (struct ...)");
        }
        return _.fail(alloc, p, "Model type must be Bool, Int, Unit, BitVector (bv ...), or Struct (struct ...)");
    }

    fn parseState(*_, alloc: std.mem.Allocator): !State {
        const p = _.pos();
        let name = try _.parseIdent(alloc);
        errdefer name.deinit(alloc);
        let ty = try _.parseTaggedType(alloc, "type");
        errdefer ty.deinit(alloc);
        try _.expectLParen(alloc);
        if (!(try _.eatSymStr(alloc, "default"))) {
            return _.fail(alloc, _.pos(), "Invalid default: expected (default <expr>)");
        }
        let def_expr = try _.parseSpecExpr(alloc);
        errdefer def_expr.deinit(alloc);
        try _.expectRParen(alloc);
        return State {
            name: name,
            ty: ty,
            default_expr: def_expr,
            pos: p,
        };
    }

    fn parseForm(*_, alloc: std.mem.Allocator): !Form {
        const p = _.pos();
        let name = try _.parseIdent(alloc);
        errdefer name.deinit(alloc);
        const sigs = try _.parseSignatures(alloc);
        return Form {
            name: name,
            signatures: sigs,
            pos: p,
        };
    }

    fn parseSignatures(*_, alloc: std.mem.Allocator): !ManagedVec<Signature> {
        let sigs = ManagedVec<Signature>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < sigs.items.len) {
                sigs.items[i].deinit(alloc);
                i += 1;
            }
            sigs.deinit();
        }
        while (!_.isRParen()) {
            try sigs.push(try _.parseSignature(alloc));
        }
        return sigs;
    }

    fn parseSignature(*_, alloc: std.mem.Allocator): !Signature {
        try _.expectLParen(alloc);
        const p = _.pos();
        let args = try _.parseTaggedTypes(alloc, "args");
        errdefer {
            let i: usize = 0;
            while (i < args.items.len) {
                args.items[i].deinit(alloc);
                i += 1;
            }
            args.deinit();
        }
        let ret = try _.parseTaggedType(alloc, "ret");
        errdefer ret.deinit(alloc);
        try _.expectRParen(alloc);
        return Signature { args: args, ret: ret, pos: p };
    }

    fn parseTaggedTypes(*_, alloc: std.mem.Allocator, tag: []const u8): !ManagedVec<ModelType> {
        try _.expectLParen(alloc);
        const p = _.pos();
        if (!(try _.eatSymStr(alloc, tag))) {
            const msg = try std.fmt.allocPrint(alloc, "Invalid {s}: expected ({s} <arg> ...)", .{ tag, tag });
            defer { unsafe { alloc.free(msg); } }
            return _.fail(alloc, p, msg);
        }
        let params = ManagedVec<ModelType>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < params.items.len) {
                params.items[i].deinit(alloc);
                i += 1;
            }
            params.deinit();
        }
        while (!_.isRParen()) {
            try params.push(try _.parseModelType(alloc));
        }
        try _.expectRParen(alloc);
        return params;
    }

    fn parseTaggedType(*_, alloc: std.mem.Allocator, tag: []const u8): !ModelType {
        try _.expectLParen(alloc);
        const p = _.pos();
        if (!(try _.eatSymStr(alloc, tag))) {
            const msg = try std.fmt.allocPrint(alloc, "Invalid {s}: expected ({s} <arg>)", .{ tag, tag });
            defer { unsafe { alloc.free(msg); } }
            return _.fail(alloc, p, msg);
        }
        let ty = try _.parseModelType(alloc);
        errdefer ty.deinit(alloc);
        try _.expectRParen(alloc);
        return ty;
    }

    fn parseInstantiation(*_, alloc: std.mem.Allocator): !Instantiation {
        const p = _.pos();
        let term = try _.parseIdent(alloc);
        errdefer term.deinit(alloc);
        if (_.isLParen()) {
            const sigs = try _.parseSignatures(alloc);
            return Instantiation {
                term: term,
                form: null,
                signatures: sigs,
                pos: p,
            };
        }
        let form = try _.parseIdent(alloc);
        errdefer form.deinit(alloc);
        let tags = ManagedVec<Ident>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < tags.items.len) {
                tags.items[i].deinit(alloc);
                i += 1;
            }
            tags.deinit();
        }
        while (_.isLParen()) {
            try _.expectLParen(alloc);
            const ap = _.pos();
            const kw = try _.expectSymbol(alloc);
            defer { unsafe { alloc.free(kw); } }
            if (std.mem.eql(u8, kw, "tag")) {
                try tags.push(try _.parseIdent(alloc));
            } else {
                const msg = try std.fmt.allocPrint(alloc, "Not a valid instantiate attribute: {s}", .{kw});
                defer { unsafe { alloc.free(msg); } }
                return _.fail(alloc, ap, msg);
            }
            try _.expectRParen(alloc);
        }
        return Instantiation {
            term: term,
            form: form,
            tags: tags,
            pos: p,
        };
    }

    fn parseExtern(*_, alloc: std.mem.Allocator): !Extern {
        const p = _.pos();
        if (try _.eatSymStr(alloc, "constructor")) {
            let term = try _.parseIdent(alloc);
            errdefer term.deinit(alloc);
            const func = try _.parseIdent(alloc);
            return Extern {
                kind: ExternKind.Constructor,
                term: term,
                func: func,
                pos: p,
            };
        } else if (try _.eatSymStr(alloc, "extractor")) {
            const infallible = try _.eatSymStr(alloc, "infallible");
            let term = try _.parseIdent(alloc);
            errdefer term.deinit(alloc);
            const func = try _.parseIdent(alloc);
            return Extern {
                kind: ExternKind.Extractor,
                term: term,
                func: func,
                pos: p,
                infallible: infallible,
            };
        } else if (try _.eatSymStr(alloc, "const")) {
            const cp = _.pos();
            let name = try _.parseConst(alloc);
            errdefer name.deinit(alloc);
            const ty = try _.parseIdent(alloc);
            return Extern {
                kind: ExternKind.Const,
                term: name,
                func: ty,
                pos: cp,
            };
        }
        return _.fail(alloc, p, "Invalid extern: must be (extern constructor ...), (extern extractor ...) or (extern const ...)");
    }

    fn parseEtor(*_, alloc: std.mem.Allocator): !Extractor {
        const p = _.pos();
        try _.expectLParen(alloc);
        let term = try _.parseIdent(alloc);
        errdefer term.deinit(alloc);
        let args = ManagedVec<Ident>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < args.items.len) {
                args.items[i].deinit(alloc);
                i += 1;
            }
            args.deinit();
        }
        while (!_.isRParen()) {
            try args.push(try _.parseIdent(alloc));
        }
        try _.expectRParen(alloc);
        const template = try _.parsePattern(alloc);
        return Extractor {
            term: term,
            args: args,
            template: template,
            pos: p,
        };
    }

    fn parseRule(*_, alloc: std.mem.Allocator): !Rule {
        const p = _.pos();
        let name: Ident? = null;
        if (_.isSym()) {
            name = try _.parseIdent(alloc);
        }
        errdefer {
            if (name != null) {
                name.?.deinit(alloc);
            }
        }
        let prio: i64? = null;
        if (_.isInt()) {
            const iv = try _.expectInt(alloc);
            if (iv < std.math.minInt(i64) or iv > std.math.maxInt(i64)) {
                return _.fail(alloc, p, "Invalid rule priority");
            }
            prio = @intCast(iv);
        }

        let pattern = try _.parsePattern(alloc);
        errdefer pattern.deinit(alloc);

        let iflets = ManagedVec<IfLet>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < iflets.items.len) {
                iflets.items[i].deinit(alloc);
                i += 1;
            }
            iflets.deinit();
        }

        while (true) {
            const item = try _.parseIfLetOrExpr(alloc);
            if (item.is_iflet) {
                try iflets.push(item.iflet);
            } else {
                return Rule {
                    pattern: pattern,
                    iflets: iflets,
                    expr: item.expr,
                    pos: p,
                    prio: prio,
                    name: name,
                };
            }
        }
    }

    fn parsePattern(*_, alloc: std.mem.Allocator): !Pattern {
        const p = _.pos();
        if (_.isInt()) {
            return Pattern {
                kind: PatternKind.ConstInt,
                int_val: try _.expectInt(alloc),
                pos: p,
            };
        } else if (_.isConst()) {
            return Pattern {
                kind: PatternKind.ConstPrim,
                ident: try _.parseConst(alloc),
                pos: p,
            };
        } else if (try _.eatSymStr(alloc, "_")) {
            return Pattern { kind: PatternKind.Wildcard, pos: p };
        } else if (try _.eatSymStr(alloc, "true")) {
            return Pattern { kind: PatternKind.ConstBool, bool_val: true, pos: p };
        } else if (try _.eatSymStr(alloc, "false")) {
            return Pattern { kind: PatternKind.ConstBool, bool_val: false, pos: p };
        } else if (_.isSym()) {
            let var_ident = try _.parseIdent(alloc);
            errdefer var_ident.deinit(alloc);
            if (_.isAt()) {
                try _.expectAt(alloc);
                let sub = try unsafe { alloc.create(Pattern) };
                errdefer { unsafe { alloc.destroy(sub); } }
                sub.* = try _.parsePattern(alloc);
                return Pattern {
                    kind: PatternKind.BindPattern,
                    ident: var_ident,
                    subpat: sub,
                    pos: p,
                };
            }
            return Pattern {
                kind: PatternKind.Var,
                ident: var_ident,
                pos: p,
            };
        } else if (_.isLParen()) {
            try _.expectLParen(alloc);
            if (try _.eatSymStr(alloc, "and")) {
                let subpats = ManagedVec<Pattern>.init(alloc);
                errdefer {
                    let i: usize = 0;
                    while (i < subpats.items.len) {
                        subpats.items[i].deinit(alloc);
                        i += 1;
                    }
                    subpats.deinit();
                }
                while (!_.isRParen()) {
                    try subpats.push(try _.parsePattern(alloc));
                }
                try _.expectRParen(alloc);
                return Pattern {
                    kind: PatternKind.And,
                    args: subpats,
                    pos: p,
                };
            }
            let sym = try _.parseIdent(alloc);
            errdefer sym.deinit(alloc);
            let args = ManagedVec<Pattern>.init(alloc);
            errdefer {
                let i: usize = 0;
                while (i < args.items.len) {
                    args.items[i].deinit(alloc);
                    i += 1;
                }
                args.deinit();
            }
            while (!_.isRParen()) {
                try args.push(try _.parsePattern(alloc));
            }
            try _.expectRParen(alloc);
            return Pattern {
                kind: PatternKind.Term,
                ident: sym,
                args: args,
                pos: p,
            };
        }
        return _.fail(alloc, p, "Unexpected pattern");
    }

    fn parseIfLetOrExpr(*_, alloc: std.mem.Allocator): !IfLetOrExpr {
        const p = _.pos();
        if (_.isLParen()) {
            try _.expectLParen(alloc);
            let ret = IfLetOrExpr {};
            if (try _.eatSymStr(alloc, "if-let")) {
                ret = IfLetOrExpr {
                    is_iflet: true,
                    iflet: try _.parseIfLet(alloc),
                };
            } else if (try _.eatSymStr(alloc, "if")) {
                ret = IfLetOrExpr {
                    is_iflet: true,
                    iflet: try _.parseIfLetIf(alloc),
                };
            } else {
                ret = IfLetOrExpr {
                    is_iflet: false,
                    expr: try _.parseExprInnerParens(alloc, p),
                };
            }
            try _.expectRParen(alloc);
            return ret;
        }
        return IfLetOrExpr {
            is_iflet: false,
            expr: try _.parseExpr(alloc),
        };
    }

    fn parseIfLet(*_, alloc: std.mem.Allocator): !IfLet {
        const p = _.pos();
        let pat = try _.parsePattern(alloc);
        errdefer pat.deinit(alloc);
        const expr = try _.parseExpr(alloc);
        return IfLet { pattern: pat, expr: expr, pos: p };
    }

    fn parseIfLetIf(*_, alloc: std.mem.Allocator): !IfLet {
        const p = _.pos();
        const expr = try _.parseExpr(alloc);
        return IfLet {
            pattern: Pattern { kind: PatternKind.Wildcard, pos: p },
            expr: expr,
            pos: p,
        };
    }

    fn parseExpr(*_, alloc: std.mem.Allocator): !Expr {
        const p = _.pos();
        if (_.isLParen()) {
            try _.expectLParen(alloc);
            let ret = try _.parseExprInnerParens(alloc, p);
            errdefer ret.deinit(alloc);
            try _.expectRParen(alloc);
            return ret;
        } else if (_.isConst()) {
            return Expr {
                kind: ExprKind.ConstPrim,
                ident: try _.parseConst(alloc),
                pos: p,
            };
        } else if (try _.eatSymStr(alloc, "true")) {
            return Expr { kind: ExprKind.ConstBool, bool_val: true, pos: p };
        } else if (try _.eatSymStr(alloc, "false")) {
            return Expr { kind: ExprKind.ConstBool, bool_val: false, pos: p };
        } else if (_.isSym()) {
            return Expr {
                kind: ExprKind.Var,
                ident: try _.parseIdent(alloc),
                pos: p,
            };
        } else if (_.isInt()) {
            return Expr {
                kind: ExprKind.ConstInt,
                int_val: try _.expectInt(alloc),
                pos: p,
            };
        }
        return _.fail(alloc, p, "Invalid expression");
    }

    fn parseExprInnerParens(*_, alloc: std.mem.Allocator, p: Pos): !Expr {
        if (try _.eatSymStr(alloc, "let")) {
            try _.expectLParen(alloc);
            let defs = ManagedVec<LetDef>.init(alloc);
            errdefer {
                let i: usize = 0;
                while (i < defs.items.len) {
                    defs.items[i].deinit(alloc);
                    i += 1;
                }
                defs.deinit();
            }
            while (!_.isRParen()) {
                try defs.push(try _.parseLetDef(alloc));
            }
            try _.expectRParen(alloc);
            let body = try unsafe { alloc.create(Expr) };
            errdefer { unsafe { alloc.destroy(body); } }
            body.* = try _.parseExpr(alloc);
            return Expr {
                kind: ExprKind.Let,
                defs: defs,
                body: body,
                pos: p,
            };
        }
        let sym = try _.parseIdent(alloc);
        errdefer sym.deinit(alloc);
        let args = ManagedVec<Expr>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < args.items.len) {
                args.items[i].deinit(alloc);
                i += 1;
            }
            args.deinit();
        }
        while (!_.isRParen()) {
            try args.push(try _.parseExpr(alloc));
        }
        return Expr {
            kind: ExprKind.Term,
            ident: sym,
            args: args,
            pos: p,
        };
    }

    fn parseLetDef(*_, alloc: std.mem.Allocator): !LetDef {
        const p = _.pos();
        try _.expectLParen(alloc);
        let var_ident = try _.parseIdent(alloc);
        errdefer var_ident.deinit(alloc);
        let ty = try _.parseIdent(alloc);
        errdefer ty.deinit(alloc);
        let val = try unsafe { alloc.create(Expr) };
        errdefer { unsafe { alloc.destroy(val); } }
        val.* = try _.parseExpr(alloc);
        try _.expectRParen(alloc);
        return LetDef {
            var_ident: var_ident,
            ty: ty,
            val: val,
            pos: p,
        };
    }

    fn parseConverter(*_, alloc: std.mem.Allocator): !Converter {
        const p = _.pos();
        let inner_ty = try _.parseIdent(alloc);
        errdefer inner_ty.deinit(alloc);
        let outer_ty = try _.parseIdent(alloc);
        errdefer outer_ty.deinit(alloc);
        const term = try _.parseIdent(alloc);
        return Converter {
            term: term,
            inner_ty: inner_ty,
            outer_ty: outer_ty,
            pos: p,
        };
    }
}

/// Map a specification operator symbol string to its `SpecOp` variant.
pub fn lookupSpecOp(s: []const u8): SpecOp? {
    if (std.mem.eql(u8, s, "=")) return SpecOp.Eq;
    if (std.mem.eql(u8, s, "and")) return SpecOp.And;
    if (std.mem.eql(u8, s, "not")) return SpecOp.Not;
    if (std.mem.eql(u8, s, "=>")) return SpecOp.Imp;
    if (std.mem.eql(u8, s, "or")) return SpecOp.Or;
    if (std.mem.eql(u8, s, "+")) return SpecOp.Add;
    if (std.mem.eql(u8, s, "-")) return SpecOp.Sub;
    if (std.mem.eql(u8, s, "*")) return SpecOp.Mul;
    if (std.mem.eql(u8, s, "<=")) return SpecOp.Lte;
    if (std.mem.eql(u8, s, "<")) return SpecOp.Lt;
    if (std.mem.eql(u8, s, ">=")) return SpecOp.Gte;
    if (std.mem.eql(u8, s, ">")) return SpecOp.Gt;
    if (std.mem.eql(u8, s, "bvnot")) return SpecOp.BVNot;
    if (std.mem.eql(u8, s, "bvand")) return SpecOp.BVAnd;
    if (std.mem.eql(u8, s, "bvor")) return SpecOp.BVOr;
    if (std.mem.eql(u8, s, "bvxor")) return SpecOp.BVXor;
    if (std.mem.eql(u8, s, "bvneg")) return SpecOp.BVNeg;
    if (std.mem.eql(u8, s, "bvadd")) return SpecOp.BVAdd;
    if (std.mem.eql(u8, s, "bvsub")) return SpecOp.BVSub;
    if (std.mem.eql(u8, s, "bvmul")) return SpecOp.BVMul;
    if (std.mem.eql(u8, s, "bvudiv")) return SpecOp.BVUdiv;
    if (std.mem.eql(u8, s, "bvurem")) return SpecOp.BVUrem;
    if (std.mem.eql(u8, s, "bvsdiv")) return SpecOp.BVSdiv;
    if (std.mem.eql(u8, s, "bvsrem")) return SpecOp.BVSrem;
    if (std.mem.eql(u8, s, "bvshl")) return SpecOp.BVShl;
    if (std.mem.eql(u8, s, "bvlshr")) return SpecOp.BVLshr;
    if (std.mem.eql(u8, s, "bvashr")) return SpecOp.BVAshr;
    if (std.mem.eql(u8, s, "bvsaddo")) return SpecOp.BVSaddo;
    if (std.mem.eql(u8, s, "bvule")) return SpecOp.BVUle;
    if (std.mem.eql(u8, s, "bvult")) return SpecOp.BVUlt;
    if (std.mem.eql(u8, s, "bvugt")) return SpecOp.BVUgt;
    if (std.mem.eql(u8, s, "bvuge")) return SpecOp.BVUge;
    if (std.mem.eql(u8, s, "bvslt")) return SpecOp.BVSlt;
    if (std.mem.eql(u8, s, "bvsle")) return SpecOp.BVSle;
    if (std.mem.eql(u8, s, "bvsgt")) return SpecOp.BVSgt;
    if (std.mem.eql(u8, s, "bvsge")) return SpecOp.BVSge;
    if (std.mem.eql(u8, s, "rotr")) return SpecOp.Rotr;
    if (std.mem.eql(u8, s, "rotl")) return SpecOp.Rotl;
    if (std.mem.eql(u8, s, "extract")) return SpecOp.Extract;
    if (std.mem.eql(u8, s, "zero_ext")) return SpecOp.ZeroExt;
    if (std.mem.eql(u8, s, "sign_ext")) return SpecOp.SignExt;
    if (std.mem.eql(u8, s, "concat")) return SpecOp.Concat;
    if (std.mem.eql(u8, s, "replicate")) return SpecOp.Replicate;
    if (std.mem.eql(u8, s, "conv_to")) return SpecOp.ConvTo;
    if (std.mem.eql(u8, s, "int2bv")) return SpecOp.Int2BV;
    if (std.mem.eql(u8, s, "bv2nat")) return SpecOp.BV2Nat;
    if (std.mem.eql(u8, s, "widthof")) return SpecOp.WidthOf;
    if (std.mem.eql(u8, s, "lanesof")) return SpecOp.LanesOf;
    if (std.mem.eql(u8, s, "if")) return SpecOp.If;
    if (std.mem.eql(u8, s, "switch")) return SpecOp.Switch;
    if (std.mem.eql(u8, s, "popcnt")) return SpecOp.Popcnt;
    if (std.mem.eql(u8, s, "rev")) return SpecOp.Rev;
    if (std.mem.eql(u8, s, "cls")) return SpecOp.Cls;
    if (std.mem.eql(u8, s, "clz")) return SpecOp.Clz;
    if (std.mem.eql(u8, s, "to_fp")) return SpecOp.ToFP;
    if (std.mem.eql(u8, s, "fp.to_ubv")) return SpecOp.FPToUBV;
    if (std.mem.eql(u8, s, "fp.to_sbv")) return SpecOp.FPToSBV;
    if (std.mem.eql(u8, s, "to_fp_unsigned")) return SpecOp.ToFPUnsigned;
    if (std.mem.eql(u8, s, "to_fp_from_fp")) return SpecOp.ToFPFromFP;
    if (std.mem.eql(u8, s, "fp.+oo")) return SpecOp.FPPositiveInfinity;
    if (std.mem.eql(u8, s, "fp.-oo")) return SpecOp.FPNegativeInfinity;
    if (std.mem.eql(u8, s, "fp.+zero")) return SpecOp.FPPositiveZero;
    if (std.mem.eql(u8, s, "fp.-zero")) return SpecOp.FPNegativeZero;
    if (std.mem.eql(u8, s, "fp.NaN")) return SpecOp.FPNaN;
    if (std.mem.eql(u8, s, "fp.eq")) return SpecOp.FPEq;
    if (std.mem.eql(u8, s, "fp.ne")) return SpecOp.FPNe;
    if (std.mem.eql(u8, s, "fp.lt")) return SpecOp.FPLt;
    if (std.mem.eql(u8, s, "fp.gt")) return SpecOp.FPGt;
    if (std.mem.eql(u8, s, "fp.le")) return SpecOp.FPLe;
    if (std.mem.eql(u8, s, "fp.ge")) return SpecOp.FPGe;
    if (std.mem.eql(u8, s, "fp.add")) return SpecOp.FPAdd;
    if (std.mem.eql(u8, s, "fp.sub")) return SpecOp.FPSub;
    if (std.mem.eql(u8, s, "fp.mul")) return SpecOp.FPMul;
    if (std.mem.eql(u8, s, "fp.div")) return SpecOp.FPDiv;
    if (std.mem.eql(u8, s, "fp.min")) return SpecOp.FPMin;
    if (std.mem.eql(u8, s, "fp.max")) return SpecOp.FPMax;
    if (std.mem.eql(u8, s, "fp.neg")) return SpecOp.FPNeg;
    if (std.mem.eql(u8, s, "fp.ceil")) return SpecOp.FPCeil;
    if (std.mem.eql(u8, s, "fp.floor")) return SpecOp.FPFloor;
    if (std.mem.eql(u8, s, "fp.sqrt")) return SpecOp.FPSqrt;
    if (std.mem.eql(u8, s, "fp.trunc")) return SpecOp.FPTrunc;
    if (std.mem.eql(u8, s, "fp.nearest")) return SpecOp.FPNearest;
    if (std.mem.eql(u8, s, "fp.isZero")) return SpecOp.FPIsZero;
    if (std.mem.eql(u8, s, "fp.isInfinite")) return SpecOp.FPIsInfinite;
    if (std.mem.eql(u8, s, "fp.isNaN")) return SpecOp.FPIsNaN;
    if (std.mem.eql(u8, s, "fp.isNegative")) return SpecOp.FPIsNegative;
    if (std.mem.eql(u8, s, "fp.isPositive")) return SpecOp.FPIsPositive;
    return null;
}
