// virtue/src/gen_struct_enum.cp — GenStruct, GenEnum, EnumValue, and GenerateMod code generators.
// Ported 1:1 from crates.io/virtue@0.0.19 (`src/generate/gen_struct.rs`, `src/generate/gen_enum.rs`, `src/generate/generate_mod.rs`).

import { CpVec } from "cap:col";
import { VirtueError, VirtueResult } from "./error.cp";
import { TokenArena } from "./token.cp";
import { Visibility, VisibilityKind } from "./parse_visibility.cp";
import { StreamBuilder } from "./stream_builder.cp";
import {
    Field,
    GenConst,
    FnBuilder,
    writeVisibility,
    writeAttribute,
} from "./gen_item.cp";

pub enum StructType {
    Named,
    Tuple,
    Unit,
}

pub struct GenStruct {
    name: []const u8 = "";
    vis: Visibility = Visibility{};
    struct_type: StructType = StructType.Named;
    attributes: CpVec<[]const u8> = CpVec<[]const u8>.new();
    generics: CpVec<[]const u8> = CpVec<[]const u8>.new();
    where_clauses: CpVec<[]const u8> = CpVec<[]const u8>.new();
    fields: CpVec<Field> = CpVec<Field>.new();

    pub static fn new(name: []const u8): GenStruct {
        return GenStruct{
            name: name,
            vis: Visibility.defaultVis(),
            struct_type: StructType.Named,
            attributes: CpVec<[]const u8>.new(),
            generics: CpVec<[]const u8>.new(),
            where_clauses: CpVec<[]const u8>.new(),
            fields: CpVec<Field>.new(),
        };
    }

    pub fn makePub(*_) {
        _.vis = Visibility{ kind: VisibilityKind.Pub };
    }

    pub fn makeTuple(*_) {
        _.struct_type = StructType.Tuple;
    }

    pub fn makeUnit(*_) {
        _.struct_type = StructType.Unit;
    }

    pub fn withAttribute(*_, attr_src: []const u8) {
        _.attributes.push(attr_src);
    }

    pub fn withGeneric(*_, gen_src: []const u8) {
        _.generics.push(gen_src);
    }

    pub fn withWhere(*_, clause: []const u8) {
        _.where_clauses.push(clause);
    }

    pub fn addField(*_, field: Field) {
        _.fields.push(field);
    }

    pub fn addNamedField(*_, name: []const u8, ty: []const u8, is_pub: bool) {
        let f = Field.named(name, ty);
        if (is_pub) {
            f.makePub();
        }
        _.fields.push(f);
    }

    pub fn addUnnamedField(*_, ty: []const u8, is_pub: bool) {
        let f = Field.unnamed(ty);
        if (is_pub) {
            f.makePub();
        }
        _.fields.push(f);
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
        out.ident(arena, "struct");
        out.ident(arena, _.name);

        if (_.generics.len > 0) {
            out.punct(arena, '<');
            let gi: usize = 0;
            while (gi < _.generics.len) {
                if (gi > 0) {
                    out.punct(arena, ',');
                }
                const gr = out.pushParsed(arena, _.generics.at(gi));
                if (!gr.ok) {
                    return gr;
                }
                gi += 1;
            }
            out.punct(arena, '>');
        }

        if (_.struct_type == StructType.Unit) {
            if (_.where_clauses.len > 0) {
                const wr = writeWhereStrings(arena, out, _.where_clauses.asSlice());
                if (!wr.ok) {
                    return wr;
                }
            }
            out.punct(arena, ';');
            return VirtueResult<bool>.success(true);
        }

        if (_.struct_type == StructType.Tuple) {
            let inner = StreamBuilder.new();
            let fi: usize = 0;
            while (fi < _.fields.len) {
                if (fi > 0) {
                    inner.punct(arena, ',');
                }
                const fr = _.fields.at(fi).writeTo(arena, *inner);
                if (!fr.ok) {
                    return fr;
                }
                fi += 1;
            }
            out.parenGroup(arena, inner);
            if (_.where_clauses.len > 0) {
                const wr = writeWhereStrings(arena, out, _.where_clauses.asSlice());
                if (!wr.ok) {
                    return wr;
                }
            }
            out.punct(arena, ';');
            return VirtueResult<bool>.success(true);
        }

        if (_.where_clauses.len > 0) {
            const wr = writeWhereStrings(arena, out, _.where_clauses.asSlice());
            if (!wr.ok) {
                return wr;
            }
        }
        let body = StreamBuilder.new();
        let fi: usize = 0;
        while (fi < _.fields.len) {
            const fr = _.fields.at(fi).writeTo(arena, *body);
            if (!fr.ok) {
                return fr;
            }
            body.punct(arena, ',');
            fi += 1;
        }
        out.braceGroup(arena, body);
        return VirtueResult<bool>.success(true);
    }
}

pub enum ValueType {
    Unit,
    Tuple,
    Struct,
}

pub struct EnumValue {
    name: []const u8 = "";
    value_type: ValueType = ValueType.Unit;
    attributes: CpVec<[]const u8> = CpVec<[]const u8>.new();
    fields: CpVec<Field> = CpVec<Field>.new();
    discriminant: []const u8 = "";

    pub static fn unit(name: []const u8): EnumValue {
        return EnumValue{
            name: name,
            value_type: ValueType.Unit,
            attributes: CpVec<[]const u8>.new(),
            fields: CpVec<Field>.new(),
            discriminant: "",
        };
    }

    pub static fn tuple(name: []const u8): EnumValue {
        return EnumValue{
            name: name,
            value_type: ValueType.Tuple,
            attributes: CpVec<[]const u8>.new(),
            fields: CpVec<Field>.new(),
            discriminant: "",
        };
    }

    pub static fn named(name: []const u8): EnumValue {
        return EnumValue{
            name: name,
            value_type: ValueType.Struct,
            attributes: CpVec<[]const u8>.new(),
            fields: CpVec<Field>.new(),
            discriminant: "",
        };
    }

    pub fn withAttribute(*_, attr_src: []const u8) {
        _.attributes.push(attr_src);
    }

    pub fn withDiscriminant(*_, expr: []const u8) {
        _.discriminant = expr;
    }

    pub fn addField(*_, field: Field) {
        _.fields.push(field);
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
        out.ident(arena, _.name);
        if (_.value_type == ValueType.Tuple) {
            let inner = StreamBuilder.new();
            let fi: usize = 0;
            while (fi < _.fields.len) {
                if (fi > 0) {
                    inner.punct(arena, ',');
                }
                const fr = _.fields.at(fi).writeTo(arena, *inner);
                if (!fr.ok) {
                    return fr;
                }
                fi += 1;
            }
            out.parenGroup(arena, inner);
        } else if (_.value_type == ValueType.Struct) {
            let inner = StreamBuilder.new();
            let fi: usize = 0;
            while (fi < _.fields.len) {
                const fr = _.fields.at(fi).writeTo(arena, *inner);
                if (!fr.ok) {
                    return fr;
                }
                inner.punct(arena, ',');
                fi += 1;
            }
            out.braceGroup(arena, inner);
        }
        if (_.discriminant.len > 0) {
            out.punct(arena, '=');
            const dr = out.pushParsed(arena, _.discriminant);
            if (!dr.ok) {
                return dr;
            }
        }
        return VirtueResult<bool>.success(true);
    }
}

pub struct GenEnum {
    name: []const u8 = "";
    vis: Visibility = Visibility{};
    attributes: CpVec<[]const u8> = CpVec<[]const u8>.new();
    generics: CpVec<[]const u8> = CpVec<[]const u8>.new();
    where_clauses: CpVec<[]const u8> = CpVec<[]const u8>.new();
    variants: CpVec<EnumValue> = CpVec<EnumValue>.new();

    pub static fn new(name: []const u8): GenEnum {
        return GenEnum{
            name: name,
            vis: Visibility.defaultVis(),
            attributes: CpVec<[]const u8>.new(),
            generics: CpVec<[]const u8>.new(),
            where_clauses: CpVec<[]const u8>.new(),
            variants: CpVec<EnumValue>.new(),
        };
    }

    pub fn makePub(*_) {
        _.vis = Visibility{ kind: VisibilityKind.Pub };
    }

    pub fn withAttribute(*_, attr_src: []const u8) {
        _.attributes.push(attr_src);
    }

    pub fn withGeneric(*_, gen_src: []const u8) {
        _.generics.push(gen_src);
    }

    pub fn withWhere(*_, clause: []const u8) {
        _.where_clauses.push(clause);
    }

    pub fn addValue(*_, val: EnumValue) {
        _.variants.push(val);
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
        out.ident(arena, "enum");
        out.ident(arena, _.name);

        if (_.generics.len > 0) {
            out.punct(arena, '<');
            let gi: usize = 0;
            while (gi < _.generics.len) {
                if (gi > 0) {
                    out.punct(arena, ',');
                }
                const gr = out.pushParsed(arena, _.generics.at(gi));
                if (!gr.ok) {
                    return gr;
                }
                gi += 1;
            }
            out.punct(arena, '>');
        }

        if (_.where_clauses.len > 0) {
            const wr = writeWhereStrings(arena, out, _.where_clauses.asSlice());
            if (!wr.ok) {
                return wr;
            }
        }

        let body = StreamBuilder.new();
        let vi: usize = 0;
        while (vi < _.variants.len) {
            const vr = _.variants.at(vi).writeTo(arena, *body);
            if (!vr.ok) {
                return vr;
            }
            body.punct(arena, ',');
            vi += 1;
        }
        out.braceGroup(arena, body);
        return VirtueResult<bool>.success(true);
    }
}

pub struct GenerateMod {
    name: []const u8 = "";
    vis: Visibility = Visibility{};
    attributes: CpVec<[]const u8> = CpVec<[]const u8>.new();
    body: StreamBuilder = StreamBuilder.new();

    pub static fn new(name: []const u8): GenerateMod {
        return GenerateMod{
            name: name,
            vis: Visibility.defaultVis(),
            attributes: CpVec<[]const u8>.new(),
            body: StreamBuilder.new(),
        };
    }

    pub fn makePub(*_) {
        _.vis = Visibility{ kind: VisibilityKind.Pub };
    }

    pub fn withAttribute(*_, attr_src: []const u8) {
        _.attributes.push(attr_src);
    }

    pub fn addConst(*_, arena: *TokenArena, c: GenConst): VirtueResult<bool> {
        return c.writeTo(arena, *_.body);
    }

    pub fn addFn(*_, arena: *TokenArena, f: FnBuilder): VirtueResult<bool> {
        return f.writeTo(arena, *_.body);
    }

    pub fn addStruct(*_, arena: *TokenArena, s: GenStruct): VirtueResult<bool> {
        return s.writeTo(arena, *_.body);
    }

    pub fn addEnum(*_, arena: *TokenArena, e: GenEnum): VirtueResult<bool> {
        return e.writeTo(arena, *_.body);
    }

    pub fn addRaw(*_, arena: *TokenArena, src: []const u8): VirtueResult<bool> {
        return _.body.pushParsed(arena, src);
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
        out.ident(arena, "mod");
        out.ident(arena, _.name);
        out.braceGroup(arena, _.body);
        return VirtueResult<bool>.success(true);
    }
}

fn writeWhereStrings(arena: *TokenArena, out: *StreamBuilder, clauses: []const []const u8): VirtueResult<bool> {
    out.ident(arena, "where");
    let i: usize = 0;
    while (i < clauses.len) {
        if (i > 0) {
            out.punct(arena, ',');
        }
        const r = out.pushParsed(arena, clauses[i]);
        if (!r.ok) {
            return r;
        }
        i += 1;
    }
    return VirtueResult<bool>.success(true);
}
