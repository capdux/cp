// virtue/src/parse_generics.cp — Generics, Lifetime, SimpleGeneric, ConstGeneric, and GenericConstraints (where clauses).
// Ported 1:1 from crates.io/virtue@0.0.19 (`src/parse/generics.rs`).

import { CpVec } from "cap:col";
import { VirtueError, VirtueResult } from "./error.cp";
import {
    Delimiter,
    TokenArena,
    TokenCursor,
} from "./token.cp";
import {
    identEq,
    consumeIdent,
    consumeIdentIf,
    consumePunctIf,
    readTokensUntilPunct,
} from "./parse_utils.cp";

pub struct Lifetime {
    ident_id: usize = 0;
    bounds: CpVec<usize> = CpVec<usize>.new();

    pub fn name(arena: TokenArena): []const u8 {
        return arena.tokenText(_.ident_id);
    }

    pub fn hasBounds(): bool {
        return _.bounds.len > 0;
    }

    pub static fn take(arena: TokenArena, cursor: *TokenCursor): VirtueResult<Lifetime> {
        const id_opt = consumeIdent(arena, cursor);
        if (ident_id := id_opt) {
            let bounds = CpVec<usize>.new();
            if (consumePunctIf(arena, cursor, ':') != null) {
                const b_res = readTokensUntilPunct(arena, cursor, ",>");
                if (!b_res.ok) {
                    return VirtueResult<Lifetime>.fail(b_res.err);
                }
                bounds = b_res.value;
            }
            return VirtueResult<Lifetime>.success(Lifetime{
                ident_id: ident_id,
                bounds: bounds,
            });
        }
        return VirtueResult<Lifetime>.fail(VirtueError.expectedIdent("lifetime identifier"));
    }
}

pub struct SimpleGeneric {
    ident_id: usize = 0;
    bounds: CpVec<usize> = CpVec<usize>.new();
    default_type: CpVec<usize> = CpVec<usize>.new();

    pub fn name(arena: TokenArena): []const u8 {
        return arena.tokenText(_.ident_id);
    }

    pub fn hasBounds(): bool {
        return _.bounds.len > 0;
    }

    pub fn hasDefault(): bool {
        return _.default_type.len > 0;
    }

    pub static fn take(arena: TokenArena, cursor: *TokenCursor, ident_id: usize): VirtueResult<SimpleGeneric> {
        let bounds = CpVec<usize>.new();
        let default_ty = CpVec<usize>.new();

        if (consumePunctIf(arena, cursor, ':') != null) {
            const b_res = readTokensUntilPunct(arena, cursor, ",=>");
            if (!b_res.ok) {
                return VirtueResult<SimpleGeneric>.fail(b_res.err);
            }
            bounds = b_res.value;
        }
        if (consumePunctIf(arena, cursor, '=') != null) {
            const d_res = readTokensUntilPunct(arena, cursor, ",>");
            if (!d_res.ok) {
                return VirtueResult<SimpleGeneric>.fail(d_res.err);
            }
            default_ty = d_res.value;
        }
        return VirtueResult<SimpleGeneric>.success(SimpleGeneric{
            ident_id: ident_id,
            bounds: bounds,
            default_type: default_ty,
        });
    }
}

pub struct ConstGeneric {
    ident_id: usize = 0;
    ty: CpVec<usize> = CpVec<usize>.new();
    default_val: CpVec<usize> = CpVec<usize>.new();

    pub fn name(arena: TokenArena): []const u8 {
        return arena.tokenText(_.ident_id);
    }

    pub fn hasDefault(): bool {
        return _.default_val.len > 0;
    }

    pub static fn take(arena: TokenArena, cursor: *TokenCursor): VirtueResult<ConstGeneric> {
        const id_opt = consumeIdent(arena, cursor);
        if (ident_id := id_opt) {
            if (consumePunctIf(arena, cursor, ':') == null) {
                return VirtueResult<ConstGeneric>.fail(VirtueError.expectedPunct(":", "const generic"));
            }
            const ty_res = readTokensUntilPunct(arena, cursor, ",=>");
            if (!ty_res.ok) {
                return VirtueResult<ConstGeneric>.fail(ty_res.err);
            }
            let def_val = CpVec<usize>.new();
            if (consumePunctIf(arena, cursor, '=') != null) {
                const d_res = readTokensUntilPunct(arena, cursor, ",>");
                if (!d_res.ok) {
                    return VirtueResult<ConstGeneric>.fail(d_res.err);
                }
                def_val = d_res.value;
            }
            return VirtueResult<ConstGeneric>.success(ConstGeneric{
                ident_id: ident_id,
                ty: ty_res.value,
                default_val: def_val,
            });
        }
        return VirtueResult<ConstGeneric>.fail(VirtueError.expectedIdent("const generic name"));
    }
}

pub enum GenericKind {
    Lifetime,
    Simple,
    Const,
}

pub struct Generic {
    kind: GenericKind = GenericKind.Simple;
    lifetime: Lifetime = Lifetime{};
    simple: SimpleGeneric = SimpleGeneric{};
    const_gen: ConstGeneric = ConstGeneric{};

    pub static fn fromLifetime(lt: Lifetime): Generic {
        return Generic{ kind: GenericKind.Lifetime, lifetime: lt };
    }

    pub static fn fromSimple(sg: SimpleGeneric): Generic {
        return Generic{ kind: GenericKind.Simple, simple: sg };
    }

    pub static fn fromConst(cg: ConstGeneric): Generic {
        return Generic{ kind: GenericKind.Const, const_gen: cg };
    }

    pub fn isLifetime(): bool {
        return _.kind == GenericKind.Lifetime;
    }

    pub fn isSimple(): bool {
        return _.kind == GenericKind.Simple;
    }

    pub fn isConst(): bool {
        return _.kind == GenericKind.Const;
    }

    pub fn identId(): usize {
        match (_.kind) {
            GenericKind.Lifetime => return _.lifetime.ident_id,
            GenericKind.Simple => return _.simple.ident_id,
            GenericKind.Const => return _.const_gen.ident_id,
        }
    }

    pub fn name(arena: TokenArena): []const u8 {
        return arena.tokenText(_.identId());
    }
}

pub struct Generics {
    items: CpVec<Generic> = CpVec<Generic>.new();

    pub static fn empty(): Generics {
        return Generics{ items: CpVec<Generic>.new() };
    }

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.len == 0;
    }

    pub fn get(idx: usize): Generic {
        return _.items.at(idx);
    }

    pub fn lifetimeCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.items.len) {
            if (_.items.at(i).isLifetime()) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    pub fn typeParamCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.items.len) {
            if (_.items.at(i).isSimple()) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    pub fn constParamCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.items.len) {
            if (_.items.at(i).isConst()) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    pub static fn tryTake(arena: TokenArena, cursor: *TokenCursor): VirtueResult<Generics> {
        let list = CpVec<Generic>.new();
        if (consumePunctIf(arena, cursor, '<') == null) {
            return VirtueResult<Generics>.success(Generics{ items: list });
        }

        while (true) {
            if (consumePunctIf(arena, cursor, '>') != null) {
                break;
            }
            if (cursor.isEof()) {
                return VirtueResult<Generics>.fail(VirtueError.unexpectedEof("'>' closing generics"));
            }
            if (consumePunctIf(arena, cursor, '\'') != null) {
                const lt_res = Lifetime.take(arena, cursor);
                if (!lt_res.ok) {
                    return VirtueResult<Generics>.fail(lt_res.err);
                }
                list.push(Generic.fromLifetime(lt_res.value));
            } else if (consumeIdentIf(arena, cursor, "const") != null) {
                const cg_res = ConstGeneric.take(arena, cursor);
                if (!cg_res.ok) {
                    return VirtueResult<Generics>.fail(cg_res.err);
                }
                list.push(Generic.fromConst(cg_res.value));
            } else {
                const id_opt = consumeIdent(arena, cursor);
                if (ident_id := id_opt) {
                    const sg_res = SimpleGeneric.take(arena, cursor, ident_id);
                    if (!sg_res.ok) {
                        return VirtueResult<Generics>.fail(sg_res.err);
                    }
                    list.push(Generic.fromSimple(sg_res.value));
                } else {
                    return VirtueResult<Generics>.fail(VirtueError.expectedIdent("generic parameter"));
                }
            }
            if (consumePunctIf(arena, cursor, ',') != null) {
                continue;
            }
            if (consumePunctIf(arena, cursor, '>') != null) {
                break;
            }
            return VirtueResult<Generics>.fail(VirtueError.expectedPunct(", or >", "generics"));
        }
        return VirtueResult<Generics>.success(Generics{ items: list });
    }
}

pub struct WherePredicate {
    subject: CpVec<usize> = CpVec<usize>.new();
    bounds: CpVec<usize> = CpVec<usize>.new();
}

pub struct GenericConstraints {
    predicates: CpVec<WherePredicate> = CpVec<WherePredicate>.new();

    pub static fn empty(): GenericConstraints {
        return GenericConstraints{ predicates: CpVec<WherePredicate>.new() };
    }

    pub fn isEmpty(): bool {
        return _.predicates.len == 0;
    }

    pub fn len(): usize {
        return _.predicates.len;
    }

    pub fn get(idx: usize): WherePredicate {
        return _.predicates.at(idx);
    }

    pub fn pushConstraint(*_, subject: CpVec<usize>, bounds: CpVec<usize>) {
        _.predicates.push(WherePredicate{
            subject: subject,
            bounds: bounds,
        });
    }

    pub static fn tryTake(arena: TokenArena, cursor: *TokenCursor): VirtueResult<GenericConstraints> {
        let preds = CpVec<WherePredicate>.new();
        if (consumeIdentIf(arena, cursor, "where") == null) {
            return VirtueResult<GenericConstraints>.success(GenericConstraints{ predicates: preds });
        }

        while (true) {
            const peek_opt = cursor.peek();
            if (tok_id := peek_opt) {
                const tok = arena.getToken(tok_id);
                if (tok.isDelim(Delimiter.Brace) || tok.isPunctChar(';')) {
                    break;
                }
            } else {
                break;
            }

            const subj_res = readTokensUntilPunct(arena, cursor, ":");
            if (!subj_res.ok) {
                return VirtueResult<GenericConstraints>.fail(subj_res.err);
            }
            if (consumePunctIf(arena, cursor, ':') == null) {
                return VirtueResult<GenericConstraints>.fail(VirtueError.expectedPunct(":", "where clause"));
            }
            const bnd_res = readTokensUntilPunct(arena, cursor, ",;{");
            if (!bnd_res.ok) {
                return VirtueResult<GenericConstraints>.fail(bnd_res.err);
            }
            preds.push(WherePredicate{
                subject: subj_res.value,
                bounds: bnd_res.value,
            });
            if (consumePunctIf(arena, cursor, ',') != null) {
                continue;
            }
            break;
        }
        return VirtueResult<GenericConstraints>.success(GenericConstraints{ predicates: preds });
    }
}
