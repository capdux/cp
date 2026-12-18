// virtue/src/gen_impl.cp — Impl, ImplFor, and top-level Generator orchestrator.
// Ported 1:1 from crates.io/virtue@0.0.19 (`src/generate/impl.rs`, `src/generate/impl_for.rs`, `src/generate/generator.rs`).

import { CpVec } from "cap:col";
import { VirtueError, VirtueResult } from "./error.cp";
import { TokenArena, TokenStream } from "./token.cp";
import { Generics, GenericConstraints } from "./parse_generics.cp";
import { Parse } from "./parse_body.cp";
import { StreamBuilder } from "./stream_builder.cp";
import {
    GenConst,
    FnBuilder,
    writeAttribute,
    writeGenericsDecl,
    writeGenericsArgs,
    writeWhereClause,
} from "./gen_item.cp";
import { GenStruct, GenEnum, GenerateMod } from "./gen_struct_enum.cp";

pub struct Impl {
    target_name: []const u8 = "";
    generics: Generics = Generics.empty();
    constraints: GenericConstraints = GenericConstraints.empty();
    extra_where: CpVec<[]const u8> = CpVec<[]const u8>.new();
    attributes: CpVec<[]const u8> = CpVec<[]const u8>.new();
    body: StreamBuilder = StreamBuilder.new();

    pub static fn new(target_name: []const u8, generics: Generics, constraints: GenericConstraints): Impl {
        return Impl{
            target_name: target_name,
            generics: generics,
            constraints: constraints,
            extra_where: CpVec<[]const u8>.new(),
            attributes: CpVec<[]const u8>.new(),
            body: StreamBuilder.new(),
        };
    }

    pub fn withAttribute(*_, attr_src: []const u8) {
        _.attributes.push(attr_src);
    }

    pub fn modifyGenericConstraints(*_, clause: []const u8) {
        _.extra_where.push(clause);
    }

    pub fn generateConst(*_, arena: *TokenArena, c: GenConst): VirtueResult<bool> {
        return c.writeTo(arena, *_.body);
    }

    pub fn generateFn(*_, arena: *TokenArena, f: FnBuilder): VirtueResult<bool> {
        return f.writeTo(arena, *_.body);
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
        out.ident(arena, "impl");
        writeGenericsDecl(arena, out, _.generics);
        out.ident(arena, _.target_name);
        writeGenericsArgs(arena, out, _.generics);

        const has_where = !_.constraints.isEmpty() || _.extra_where.len > 0;
        if (has_where) {
            if (!_.constraints.isEmpty()) {
                writeWhereClause(arena, out, _.constraints);
                if (_.extra_where.len > 0) {
                    out.punct(arena, ',');
                }
            } else {
                out.ident(arena, "where");
            }
            let wi: usize = 0;
            while (wi < _.extra_where.len) {
                if (wi > 0) {
                    out.punct(arena, ',');
                }
                const wr = out.pushParsed(arena, _.extra_where.at(wi));
                if (!wr.ok) {
                    return wr;
                }
                wi += 1;
            }
        }
        out.braceGroup(arena, _.body);
        return VirtueResult<bool>.success(true);
    }
}

pub struct ImplFor {
    trait_name: []const u8 = "";
    target_name: []const u8 = "";
    is_unsafe: bool = false;
    generics: Generics = Generics.empty();
    constraints: GenericConstraints = GenericConstraints.empty();
    extra_lifetimes: CpVec<[]const u8> = CpVec<[]const u8>.new();
    extra_generics: CpVec<[]const u8> = CpVec<[]const u8>.new();
    trait_generics: CpVec<[]const u8> = CpVec<[]const u8>.new();
    extra_where: CpVec<[]const u8> = CpVec<[]const u8>.new();
    attributes: CpVec<[]const u8> = CpVec<[]const u8>.new();
    body: StreamBuilder = StreamBuilder.new();

    pub static fn new(
        trait_name: []const u8,
        target_name: []const u8,
        generics: Generics,
        constraints: GenericConstraints,
    ): ImplFor {
        return ImplFor{
            trait_name: trait_name,
            target_name: target_name,
            is_unsafe: false,
            generics: generics,
            constraints: constraints,
            extra_lifetimes: CpVec<[]const u8>.new(),
            extra_generics: CpVec<[]const u8>.new(),
            trait_generics: CpVec<[]const u8>.new(),
            extra_where: CpVec<[]const u8>.new(),
            attributes: CpVec<[]const u8>.new(),
            body: StreamBuilder.new(),
        };
    }

    pub fn makeUnsafe(*_) {
        _.is_unsafe = true;
    }

    pub fn withAttribute(*_, attr_src: []const u8) {
        _.attributes.push(attr_src);
    }

    pub fn withLifetimes(*_, lt_name: []const u8) {
        _.extra_lifetimes.push(lt_name);
    }

    pub fn withImplGenerics(*_, gen_src: []const u8) {
        _.extra_generics.push(gen_src);
    }

    pub fn withTraitGenerics(*_, gen_src: []const u8) {
        _.trait_generics.push(gen_src);
    }

    pub fn modifyGenericConstraints(*_, clause: []const u8) {
        _.extra_where.push(clause);
    }

    pub fn generateConst(*_, arena: *TokenArena, c: GenConst): VirtueResult<bool> {
        return c.writeTo(arena, *_.body);
    }

    pub fn generateFn(*_, arena: *TokenArena, f: FnBuilder): VirtueResult<bool> {
        return f.writeTo(arena, *_.body);
    }

    pub fn implType(*_, arena: *TokenArena, assoc_name: []const u8, assoc_ty: []const u8): VirtueResult<bool> {
        _.body.ident(arena, "type");
        _.body.ident(arena, assoc_name);
        _.body.punct(arena, '=');
        const r = _.body.pushParsed(arena, assoc_ty);
        if (!r.ok) {
            return r;
        }
        _.body.punct(arena, ';');
        return VirtueResult<bool>.success(true);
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
        if (_.is_unsafe) {
            out.ident(arena, "unsafe");
        }
        out.ident(arena, "impl");

        const total_impl_gens = _.extra_lifetimes.len + _.extra_generics.len + _.generics.len();
        if (total_impl_gens > 0) {
            out.punct(arena, '<');
            let first = true;
            let li: usize = 0;
            while (li < _.extra_lifetimes.len) {
                if (!first) {
                    out.punct(arena, ',');
                }
                out.lifetimeStr(arena, _.extra_lifetimes.at(li));
                first = false;
                li += 1;
            }
            let egi: usize = 0;
            while (egi < _.extra_generics.len) {
                if (!first) {
                    out.punct(arena, ',');
                }
                const er = out.pushParsed(arena, _.extra_generics.at(egi));
                if (!er.ok) {
                    return er;
                }
                first = false;
                egi += 1;
            }
            if (!_.generics.isEmpty()) {
                if (!first) {
                    out.punct(arena, ',');
                }
                // Write parsed generics without outer <>
                let tmp = StreamBuilder.new();
                writeGenericsDecl(arena, *tmp, _.generics);
                const toks = tmp.asTokens();
                if (toks.len >= 2) {
                    out.extend(toks[1 .. toks.len - 1]);
                }
            }
            out.punct(arena, '>');
        }

        const tr = out.pushParsed(arena, _.trait_name);
        if (!tr.ok) {
            return tr;
        }
        if (_.trait_generics.len > 0) {
            out.punct(arena, '<');
            let ti: usize = 0;
            while (ti < _.trait_generics.len) {
                if (ti > 0) {
                    out.punct(arena, ',');
                }
                const tgr = out.pushParsed(arena, _.trait_generics.at(ti));
                if (!tgr.ok) {
                    return tgr;
                }
                ti += 1;
            }
            out.punct(arena, '>');
        }

        out.ident(arena, "for");
        out.ident(arena, _.target_name);
        writeGenericsArgs(arena, out, _.generics);

        const has_where = !_.constraints.isEmpty() || _.extra_where.len > 0;
        if (has_where) {
            if (!_.constraints.isEmpty()) {
                writeWhereClause(arena, out, _.constraints);
                if (_.extra_where.len > 0) {
                    out.punct(arena, ',');
                }
            } else {
                out.ident(arena, "where");
            }
            let wi: usize = 0;
            while (wi < _.extra_where.len) {
                if (wi > 0) {
                    out.punct(arena, ',');
                }
                const wr = out.pushParsed(arena, _.extra_where.at(wi));
                if (!wr.ok) {
                    return wr;
                }
                wi += 1;
            }
        }

        out.braceGroup(arena, _.body);
        return VirtueResult<bool>.success(true);
    }
}

pub struct Generator {
    target_name: []const u8 = "";
    generics: Generics = Generics.empty();
    constraints: GenericConstraints = GenericConstraints.empty();
    stream: StreamBuilder = StreamBuilder.new();

    pub static fn new(target_name: []const u8, generics: Generics, constraints: GenericConstraints): Generator {
        return Generator{
            target_name: target_name,
            generics: generics,
            constraints: constraints,
            stream: StreamBuilder.new(),
        };
    }

    pub static fn fromParse(arena: TokenArena, parsed: Parse): Generator {
        return Generator.new(parsed.name(arena), parsed.generics, parsed.generic_constraints);
    }

    pub fn targetName(): []const u8 {
        return _.target_name;
    }

    pub fn newImpl(): Impl {
        return Impl.new(_.target_name, _.generics, _.constraints);
    }

    pub fn newImplFor(trait_name: []const u8): ImplFor {
        return ImplFor.new(trait_name, _.target_name, _.generics, _.constraints);
    }

    pub fn emitImpl(*_, arena: *TokenArena, imp: Impl): VirtueResult<bool> {
        return imp.writeTo(arena, *_.stream);
    }

    pub fn emitImplFor(*_, arena: *TokenArena, imp: ImplFor): VirtueResult<bool> {
        return imp.writeTo(arena, *_.stream);
    }

    pub fn emitStruct(*_, arena: *TokenArena, s: GenStruct): VirtueResult<bool> {
        return s.writeTo(arena, *_.stream);
    }

    pub fn emitEnum(*_, arena: *TokenArena, e: GenEnum): VirtueResult<bool> {
        return e.writeTo(arena, *_.stream);
    }

    pub fn emitMod(*_, arena: *TokenArena, m: GenerateMod): VirtueResult<bool> {
        return m.writeTo(arena, *_.stream);
    }

    pub fn emitConst(*_, arena: *TokenArena, c: GenConst): VirtueResult<bool> {
        return c.writeTo(arena, *_.stream);
    }

    pub fn emitFn(*_, arena: *TokenArena, f: FnBuilder): VirtueResult<bool> {
        return f.writeTo(arena, *_.stream);
    }

    pub fn finish(): TokenStream {
        return _.stream.stream;
    }

    pub fn finishString(arena: TokenArena): CpVec<u8> {
        return _.stream.toString(arena);
    }
}
