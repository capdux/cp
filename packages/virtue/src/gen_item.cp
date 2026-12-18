// virtue/src/gen_item.cp — Path, StringOrIdent, Field, FieldBuilder, GenConst, FnSelfArg, FnBuilder, AttributeBuilder.
// Ported 1:1 from crates.io/virtue@0.0.19 (`src/generate/mod.rs`, `src/generate/generate_item.rs`).

import { CpVec } from "cap:col";
import { VirtueError, VirtueResult } from "./error.cp";
import { Delimiter, TokenArena } from "./token.cp";
import { Visibility, VisibilityKind } from "./parse_visibility.cp";
import { Generics, Generic, GenericKind, GenericConstraints } from "./parse_generics.cp";
import { StreamBuilder } from "./stream_builder.cp";

pub enum StringOrIdentKind {
    Str,
    IdentId,
}

pub struct StringOrIdent {
    kind: StringOrIdentKind = StringOrIdentKind.Str;
    str_val: []const u8 = "";
    ident_id: usize = 0;

    pub static fn fromStr(s: []const u8): StringOrIdent {
        return StringOrIdent{ kind: StringOrIdentKind.Str, str_val: s };
    }

    pub static fn fromIdent(id: usize): StringOrIdent {
        return StringOrIdent{ kind: StringOrIdentKind.IdentId, ident_id: id };
    }

    pub fn writeTo(arena: *TokenArena, out: *StreamBuilder) {
        if (_.kind == StringOrIdentKind.IdentId) {
            out.push(_.ident_id);
        } else {
            out.ident(arena, _.str_val);
        }
    }
}

pub struct Path {
    segments: CpVec<StringOrIdent> = CpVec<StringOrIdent>.new();
    leading_colon: bool = false;

    pub static fn new(): Path {
        return Path{ segments: CpVec<StringOrIdent>.new(), leading_colon: false };
    }

    pub static fn fromStr(seg: []const u8): Path {
        let p = Path.new();
        p.pushStr(seg);
        return p;
    }

    pub fn withLeadingColon(*_) {
        _.leading_colon = true;
    }

    pub fn pushStr(*_, seg: []const u8) {
        _.segments.push(StringOrIdent.fromStr(seg));
    }

    pub fn pushIdent(*_, id: usize) {
        _.segments.push(StringOrIdent.fromIdent(id));
    }

    pub fn len(): usize {
        return _.segments.len;
    }

    pub fn writeTo(arena: *TokenArena, out: *StreamBuilder) {
        if (_.leading_colon) {
            out.puncts(arena, "::");
        }
        let i: usize = 0;
        while (i < _.segments.len) {
            if (i > 0) {
                out.puncts(arena, "::");
            }
            _.segments.at(i).writeTo(arena, out);
            i += 1;
        }
    }
}

pub fn writeVisibility(arena: *TokenArena, out: *StreamBuilder, vis: Visibility) {
    match (vis.kind) {
        VisibilityKind.Default => {},
        VisibilityKind.Pub => out.ident(arena, "pub"),
        VisibilityKind.PubCrate => {
            out.ident(arena, "pub");
            let inner = StreamBuilder.new();
            inner.ident(arena, "crate");
            out.parenGroup(arena, inner);
        },
        VisibilityKind.PubSuper => {
            out.ident(arena, "pub");
            let inner = StreamBuilder.new();
            inner.ident(arena, "super");
            out.parenGroup(arena, inner);
        },
        VisibilityKind.PubSelf => {
            out.ident(arena, "pub");
            let inner = StreamBuilder.new();
            inner.ident(arena, "self");
            out.parenGroup(arena, inner);
        },
        VisibilityKind.PubIn => {
            out.ident(arena, "pub");
            if (gid := vis.scope_group_id) {
                out.push(gid);
            }
        },
    }
}

pub fn writeAttribute(arena: *TokenArena, out: *StreamBuilder, attr_src: []const u8): VirtueResult<bool> {
    out.punctJoint(arena, '#');
    let inner = StreamBuilder.new();
    const res = inner.pushParsed(arena, attr_src);
    if (!res.ok) {
        return res;
    }
    out.bracketGroup(arena, inner);
    return VirtueResult<bool>.success(true);
}

pub fn writeGenericsDecl(arena: *TokenArena, out: *StreamBuilder, generics: Generics) {
    if (generics.isEmpty()) {
        return;
    }
    out.punct(arena, '<');
    let i: usize = 0;
    while (i < generics.len()) {
        if (i > 0) {
            out.punct(arena, ',');
        }
        const g = generics.get(i);
        match (g.kind) {
            GenericKind.Lifetime => {
                out.punctJoint(arena, '\'');
                out.push(g.lifetime.ident_id);
                if (g.lifetime.hasBounds()) {
                    out.punct(arena, ':');
                    out.extend(g.lifetime.bounds.asSlice());
                }
            },
            GenericKind.Simple => {
                out.push(g.simple.ident_id);
                if (g.simple.hasBounds()) {
                    out.punct(arena, ':');
                    out.extend(g.simple.bounds.asSlice());
                }
            },
            GenericKind.Const => {
                out.ident(arena, "const");
                out.push(g.const_gen.ident_id);
                out.punct(arena, ':');
                out.extend(g.const_gen.ty.asSlice());
            },
        }
        i += 1;
    }
    out.punct(arena, '>');
}

pub fn writeGenericsArgs(arena: *TokenArena, out: *StreamBuilder, generics: Generics) {
    if (generics.isEmpty()) {
        return;
    }
    out.punct(arena, '<');
    let i: usize = 0;
    while (i < generics.len()) {
        if (i > 0) {
            out.punct(arena, ',');
        }
        const g = generics.get(i);
        match (g.kind) {
            GenericKind.Lifetime => {
                out.punctJoint(arena, '\'');
                out.push(g.lifetime.ident_id);
            },
            GenericKind.Simple => {
                out.push(g.simple.ident_id);
            },
            GenericKind.Const => {
                out.push(g.const_gen.ident_id);
            },
        }
        i += 1;
    }
    out.punct(arena, '>');
}

pub fn writeWhereClause(arena: *TokenArena, out: *StreamBuilder, constraints: GenericConstraints) {
    if (constraints.isEmpty()) {
        return;
    }
    out.ident(arena, "where");
    let i: usize = 0;
    while (i < constraints.len()) {
        if (i > 0) {
            out.punct(arena, ',');
        }
        const p = constraints.get(i);
        out.extend(p.subject.asSlice());
        out.punct(arena, ':');
        out.extend(p.bounds.asSlice());
        i += 1;
    }
}

// ============================================================================
// Field & FieldBuilder
// ============================================================================

pub struct Field {
    name: []const u8 = "";
    ty: []const u8 = "";
    vis: Visibility = Visibility{};
    attributes: CpVec<[]const u8> = CpVec<[]const u8>.new();
    is_named: bool = true;

    pub static fn named(name: []const u8, ty: []const u8): Field {
        return Field{
            name: name,
            ty: ty,
            vis: Visibility.defaultVis(),
            attributes: CpVec<[]const u8>.new(),
            is_named: true,
        };
    }

    pub static fn unnamed(ty: []const u8): Field {
        return Field{
            name: "",
            ty: ty,
            vis: Visibility.defaultVis(),
            attributes: CpVec<[]const u8>.new(),
            is_named: false,
        };
    }

    pub fn makePub(*_) {
        _.vis = Visibility{ kind: VisibilityKind.Pub };
    }

    pub fn makePubCrate(*_) {
        _.vis = Visibility{ kind: VisibilityKind.PubCrate };
    }

    pub fn withAttribute(*_, attr_src: []const u8) {
        _.attributes.push(attr_src);
    }

    pub fn writeTo(arena: *TokenArena, out: *StreamBuilder): VirtueResult<bool> {
        let i: usize = 0;
        while (i < _.attributes.len) {
            const r = writeAttribute(arena, out, _.attributes.at(i));
            if (!r.ok) {
                return r;
            }
            i += 1;
        }
        writeVisibility(arena, out, _.vis);
        if (_.is_named) {
            out.ident(arena, _.name);
            out.punct(arena, ':');
        }
        return out.pushParsed(arena, _.ty);
    }
}

// ============================================================================
// GenConst
// ============================================================================

pub struct GenConst {
    name: []const u8 = "";
    ty: []const u8 = "";
    vis: Visibility = Visibility{};
    attributes: CpVec<[]const u8> = CpVec<[]const u8>.new();
    value_src: []const u8 = "";

    pub static fn new(name: []const u8, ty: []const u8): GenConst {
        return GenConst{
            name: name,
            ty: ty,
            vis: Visibility.defaultVis(),
            attributes: CpVec<[]const u8>.new(),
            value_src: "",
        };
    }

    pub fn makePub(*_) {
        _.vis = Visibility{ kind: VisibilityKind.Pub };
    }

    pub fn withAttribute(*_, attr_src: []const u8) {
        _.attributes.push(attr_src);
    }

    pub fn withValue(*_, val_src: []const u8) {
        _.value_src = val_src;
    }

    pub fn writeTo(arena: *TokenArena, out: *StreamBuilder): VirtueResult<bool> {
        let i: usize = 0;
        while (i < _.attributes.len) {
            const r = writeAttribute(arena, out, _.attributes.at(i));
            if (!r.ok) {
                return r;
            }
            i += 1;
        }
        writeVisibility(arena, out, _.vis);
        out.ident(arena, "const");
        out.ident(arena, _.name);
        out.punct(arena, ':');
        const ty_res = out.pushParsed(arena, _.ty);
        if (!ty_res.ok) {
            return ty_res;
        }
        out.punct(arena, '=');
        const val_res = out.pushParsed(arena, _.value_src);
        if (!val_res.ok) {
            return val_res;
        }
        out.punct(arena, ';');
        return VirtueResult<bool>.success(true);
    }
}

// ============================================================================
// FnSelfArg & FnBuilder
// ============================================================================

pub enum FnSelfArg {
    None,
    TakeSelf,
    MutTakeSelf,
    RefSelf,
    MutRefSelf,
}

pub struct FnArg {
    name: []const u8 = "";
    ty: []const u8 = "";
}

pub struct FnBuilder {
    name: []const u8 = "";
    vis: Visibility = Visibility{};
    is_async: bool = false;
    is_const: bool = false;
    is_unsafe: bool = false;
    self_arg: FnSelfArg = FnSelfArg.None;
    generics_src: CpVec<[]const u8> = CpVec<[]const u8>.new();
    args: CpVec<FnArg> = CpVec<FnArg>.new();
    return_type: []const u8 = "";
    where_clauses: CpVec<[]const u8> = CpVec<[]const u8>.new();
    attributes: CpVec<[]const u8> = CpVec<[]const u8>.new();
    body_tokens: StreamBuilder = StreamBuilder.new();

    pub static fn new(name: []const u8): FnBuilder {
        return FnBuilder{
            name: name,
            vis: Visibility.defaultVis(),
            is_async: false,
            is_const: false,
            is_unsafe: false,
            self_arg: FnSelfArg.None,
            generics_src: CpVec<[]const u8>.new(),
            args: CpVec<FnArg>.new(),
            return_type: "",
            where_clauses: CpVec<[]const u8>.new(),
            attributes: CpVec<[]const u8>.new(),
            body_tokens: StreamBuilder.new(),
        };
    }

    pub fn makePub(*_) {
        _.vis = Visibility{ kind: VisibilityKind.Pub };
    }

    pub fn makeAsync(*_) {
        _.is_async = true;
    }

    pub fn makeConst(*_) {
        _.is_const = true;
    }

    pub fn makeUnsafe(*_) {
        _.is_unsafe = true;
    }

    pub fn withSelfArg(*_, sa: FnSelfArg) {
        _.self_arg = sa;
    }

    pub fn withGeneric(*_, gen_src: []const u8) {
        _.generics_src.push(gen_src);
    }

    pub fn withArg(*_, name: []const u8, ty: []const u8) {
        _.args.push(FnArg{ name: name, ty: ty });
    }

    pub fn withReturnType(*_, ret_ty: []const u8) {
        _.return_type = ret_ty;
    }

    pub fn withWhere(*_, clause: []const u8) {
        _.where_clauses.push(clause);
    }

    pub fn withAttribute(*_, attr_src: []const u8) {
        _.attributes.push(attr_src);
    }

    pub fn body(*_, arena: *TokenArena, body_src: []const u8): VirtueResult<bool> {
        return _.body_tokens.pushParsed(arena, body_src);
    }

    pub fn bodyBuilder(*_, sb: StreamBuilder) {
        _.body_tokens.append(sb);
    }

    pub fn writeTo(arena: *TokenArena, out: *StreamBuilder): VirtueResult<bool> {
        let i: usize = 0;
        while (i < _.attributes.len) {
            const r = writeAttribute(arena, out, _.attributes.at(i));
            if (!r.ok) {
                return r;
            }
            i += 1;
        }
        writeVisibility(arena, out, _.vis);
        if (_.is_const) {
            out.ident(arena, "const");
        }
        if (_.is_async) {
            out.ident(arena, "async");
        }
        if (_.is_unsafe) {
            out.ident(arena, "unsafe");
        }
        out.ident(arena, "fn");
        out.ident(arena, _.name);

        if (_.generics_src.len > 0) {
            out.punct(arena, '<');
            let gi: usize = 0;
            while (gi < _.generics_src.len) {
                if (gi > 0) {
                    out.punct(arena, ',');
                }
                const gr = out.pushParsed(arena, _.generics_src.at(gi));
                if (!gr.ok) {
                    return gr;
                }
                gi += 1;
            }
            out.punct(arena, '>');
        }

        let params = StreamBuilder.new();
        let has_prev = false;
        match (_.self_arg) {
            FnSelfArg.None => {},
            FnSelfArg.TakeSelf => {
                params.ident(arena, "self");
                has_prev = true;
            },
            FnSelfArg.MutTakeSelf => {
                params.ident(arena, "mut");
                params.ident(arena, "self");
                has_prev = true;
            },
            FnSelfArg.RefSelf => {
                params.punctJoint(arena, '&');
                params.ident(arena, "self");
                has_prev = true;
            },
            FnSelfArg.MutRefSelf => {
                params.punctJoint(arena, '&');
                params.ident(arena, "mut");
                params.ident(arena, "self");
                has_prev = true;
            },
        }
        let ai: usize = 0;
        while (ai < _.args.len) {
            if (has_prev) {
                params.punct(arena, ',');
            }
            const a = _.args.at(ai);
            params.ident(arena, a.name);
            params.punct(arena, ':');
            const ar = params.pushParsed(arena, a.ty);
            if (!ar.ok) {
                return ar;
            }
            has_prev = true;
            ai += 1;
        }
        out.parenGroup(arena, params);

        if (_.return_type.len > 0) {
            out.puncts(arena, "->");
            const rr = out.pushParsed(arena, _.return_type);
            if (!rr.ok) {
                return rr;
            }
        }

        if (_.where_clauses.len > 0) {
            out.ident(arena, "where");
            let wi: usize = 0;
            while (wi < _.where_clauses.len) {
                if (wi > 0) {
                    out.punct(arena, ',');
                }
                const wr = out.pushParsed(arena, _.where_clauses.at(wi));
                if (!wr.ok) {
                    return wr;
                }
                wi += 1;
            }
        }

        out.braceGroup(arena, _.body_tokens);
        return VirtueResult<bool>.success(true);
    }
}
