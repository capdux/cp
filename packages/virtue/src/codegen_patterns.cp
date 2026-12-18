// virtue/src/codegen_patterns.cp — Reusable derive macro codegen patterns built on StreamBuilder.
// Provides MatchBuilder, StructInitBuilder, TuplePatternBuilder, TraitMethodCallBuilder, and EnumDispatchBuilder.

import { CpVec } from "cap:col";
import { VirtueError, VirtueResult, appendStr, appendUsize } from "./error.cp";
import { Delimiter, TokenArena } from "./token.cp";
import { Parse, BodyKind, Fields, FieldsKind, EnumBody } from "./parse_body.cp";
import { StreamBuilder } from "./stream_builder.cp";

pub struct MatchArm {
    pattern: StreamBuilder = StreamBuilder.new();
    guard: StreamBuilder = StreamBuilder.new();
    body: StreamBuilder = StreamBuilder.new();
    has_guard: bool = false;
    use_braces: bool = true;

    pub static fn new(): MatchArm {
        return MatchArm{
            pattern: StreamBuilder.new(),
            guard: StreamBuilder.new(),
            body: StreamBuilder.new(),
            has_guard: false,
            use_braces: true,
        };
    }

    pub fn withPattern(*_, arena: *TokenArena, pat_src: []const u8): VirtueResult<bool> {
        return _.pattern.pushParsed(arena, pat_src);
    }

    pub fn withPatternBuilder(*_, sb: StreamBuilder) {
        _.pattern.append(sb);
    }

    pub fn withGuard(*_, arena: *TokenArena, guard_src: []const u8): VirtueResult<bool> {
        _.has_guard = true;
        return _.guard.pushParsed(arena, guard_src);
    }

    pub fn withBody(*_, arena: *TokenArena, body_src: []const u8): VirtueResult<bool> {
        return _.body.pushParsed(arena, body_src);
    }

    pub fn withBodyBuilder(*_, sb: StreamBuilder) {
        _.body.append(sb);
    }

    pub fn setUseBraces(*_, braces: bool) {
        _.use_braces = braces;
    }

    pub fn writeTo(arena: *TokenArena, out: *StreamBuilder) {
        out.append(_.pattern);
        if (_.has_guard) {
            out.ident(arena, "if");
            out.append(_.guard);
        }
        out.puncts(arena, "=>");
        if (_.use_braces) {
            out.braceGroup(arena, _.body);
        } else {
            out.append(_.body);
            out.punct(arena, ',');
        }
    }
}

pub struct MatchBuilder {
    scrutinee: StreamBuilder = StreamBuilder.new();
    arms: CpVec<MatchArm> = CpVec<MatchArm>.new();

    pub static fn new(): MatchBuilder {
        return MatchBuilder{
            scrutinee: StreamBuilder.new(),
            arms: CpVec<MatchArm>.new(),
        };
    }

    pub fn onExpr(*_, arena: *TokenArena, expr_src: []const u8): VirtueResult<bool> {
        return _.scrutinee.pushParsed(arena, expr_src);
    }

    pub fn onSelf(*_, arena: *TokenArena) {
        _.scrutinee.ident(arena, "self");
    }

    pub fn addArm(*_, arm: MatchArm) {
        _.arms.push(arm);
    }

    pub fn addSimpleArm(*_, arena: *TokenArena, pat_src: []const u8, body_src: []const u8): VirtueResult<bool> {
        let arm = MatchArm.new();
        const r1 = arm.withPattern(arena, pat_src);
        if (!r1.ok) {
            return r1;
        }
        const r2 = arm.withBody(arena, body_src);
        if (!r2.ok) {
            return r2;
        }
        _.arms.push(arm);
        return VirtueResult<bool>.success(true);
    }

    pub fn armCount(): usize {
        return _.arms.len;
    }

    pub fn writeTo(arena: *TokenArena, out: *StreamBuilder) {
        out.ident(arena, "match");
        out.append(_.scrutinee);
        let body = StreamBuilder.new();
        let i: usize = 0;
        while (i < _.arms.len) {
            _.arms.at(i).writeTo(arena, *body);
            i += 1;
        }
        out.braceGroup(arena, body);
    }
}

pub struct StructInitField {
    name: []const u8 = "";
    expr: StreamBuilder = StreamBuilder.new();
    shorthand: bool = false;
}

pub struct StructInitBuilder {
    type_path: StreamBuilder = StreamBuilder.new();
    fields: CpVec<StructInitField> = CpVec<StructInitField>.new();
    spread_expr: StreamBuilder = StreamBuilder.new();
    has_spread: bool = false;

    pub static fn new(): StructInitBuilder {
        return StructInitBuilder{
            type_path: StreamBuilder.new(),
            fields: CpVec<StructInitField>.new(),
            spread_expr: StreamBuilder.new(),
            has_spread: false,
        };
    }

    pub fn forType(*_, arena: *TokenArena, path_src: []const u8): VirtueResult<bool> {
        return _.type_path.pushParsed(arena, path_src);
    }

    pub fn field(*_, arena: *TokenArena, name: []const u8, expr_src: []const u8): VirtueResult<bool> {
        let sb = StreamBuilder.new();
        const r = sb.pushParsed(arena, expr_src);
        if (!r.ok) {
            return r;
        }
        _.fields.push(StructInitField{
            name: name,
            expr: sb,
            shorthand: false,
        });
        return VirtueResult<bool>.success(true);
    }

    pub fn fieldBuilder(*_, name: []const u8, expr_sb: StreamBuilder) {
        _.fields.push(StructInitField{
            name: name,
            expr: expr_sb,
            shorthand: false,
        });
    }

    pub fn shorthandField(*_, name: []const u8) {
        _.fields.push(StructInitField{
            name: name,
            expr: StreamBuilder.new(),
            shorthand: true,
        });
    }

    pub fn withDefaultSpread(*_, arena: *TokenArena, spread_src: []const u8): VirtueResult<bool> {
        _.has_spread = true;
        return _.spread_expr.pushParsed(arena, spread_src);
    }

    pub fn writeTo(arena: *TokenArena, out: *StreamBuilder) {
        out.append(_.type_path);
        let body = StreamBuilder.new();
        let i: usize = 0;
        while (i < _.fields.len) {
            const f = _.fields.at(i);
            body.ident(arena, f.name);
            if (!f.shorthand) {
                body.punct(arena, ':');
                body.append(f.expr);
            }
            body.punct(arena, ',');
            i += 1;
        }
        if (_.has_spread) {
            body.puncts(arena, "..");
            body.append(_.spread_expr);
        }
        out.braceGroup(arena, body);
    }
}

pub struct TupleCallBuilder {
    callee: StreamBuilder = StreamBuilder.new();
    args: CpVec<StreamBuilder> = CpVec<StreamBuilder>.new();

    pub static fn new(): TupleCallBuilder {
        return TupleCallBuilder{
            callee: StreamBuilder.new(),
            args: CpVec<StreamBuilder>.new(),
        };
    }

    pub fn setCallee(*_, arena: *TokenArena, callee_src: []const u8): VirtueResult<bool> {
        return _.callee.pushParsed(arena, callee_src);
    }

    pub fn arg(*_, arena: *TokenArena, arg_src: []const u8): VirtueResult<bool> {
        let sb = StreamBuilder.new();
        const r = sb.pushParsed(arena, arg_src);
        if (!r.ok) {
            return r;
        }
        _.args.push(sb);
        return VirtueResult<bool>.success(true);
    }

    pub fn argBuilder(*_, sb: StreamBuilder) {
        _.args.push(sb);
    }

    pub fn writeTo(arena: *TokenArena, out: *StreamBuilder) {
        out.append(_.callee);
        let inner = StreamBuilder.new();
        let i: usize = 0;
        while (i < _.args.len) {
            if (i > 0) {
                inner.punct(arena, ',');
            }
            inner.append(_.args.at(i));
            i += 1;
        }
        out.parenGroup(arena, inner);
    }
}

// ============================================================================
// High-Level Derive Pattern Generators
// ============================================================================

pub fn generateFieldNamesConst(arena: *TokenArena, parsed: Parse, const_name: []const u8): StreamBuilder {
    let out = StreamBuilder.new();
    out.ident(arena, "pub");
    out.ident(arena, "const");
    out.ident(arena, const_name);
    out.punct(arena, ':');
    out.punctJoint(arena, '&');
    let slice_ty = StreamBuilder.new();
    slice_ty.punctJoint(arena, '&');
    slice_ty.lifetimeStr(arena, "static");
    slice_ty.ident(arena, "str");
    out.bracketGroup(arena, slice_ty);
    out.punct(arena, '=');
    out.punctJoint(arena, '&');

    let arr = StreamBuilder.new();
    if (parsed.body.isStruct()) {
        const fields = parsed.body.struct_body.fields;
        if (fields.isStruct()) {
            let i: usize = 0;
            while (i < fields.struct_fields.len) {
                if (i > 0) {
                    arr.punct(arena, ',');
                }
                const nf = fields.struct_fields.at(i);
                arr.litStr(arena, nf.name(arena.*));
                i += 1;
            }
        } else if (fields.isTuple()) {
            let i: usize = 0;
            while (i < fields.tuple_fields.len) {
                if (i > 0) {
                    arr.punct(arena, ',');
                }
                let nbuf = CpVec<u8>.new();
                appendUsize(*nbuf, i);
                arr.litStr(arena, nbuf.asSlice());
                i += 1;
            }
        }
    } else if (parsed.body.isEnum()) {
        const eb = parsed.body.enum_body;
        let i: usize = 0;
        while (i < eb.variantCount()) {
            if (i > 0) {
                arr.punct(arena, ',');
            }
            arr.litStr(arena, eb.getVariant(i).name(arena.*));
            i += 1;
        }
    }
    out.bracketGroup(arena, arr);
    out.punct(arena, ';');
    return out;
}

pub fn generateDefaultBody(arena: *TokenArena, parsed: Parse): VirtueResult<StreamBuilder> {
    let out = StreamBuilder.new();
    if (!parsed.body.isStruct()) {
        return VirtueResult<StreamBuilder>.fail(VirtueError.unsupported("Default auto-body only supports structs"));
    }
    const fields = parsed.body.struct_body.fields;
    if (fields.isUnit()) {
        out.ident(arena, "Self");
        return VirtueResult<StreamBuilder>.success(out);
    }
    if (fields.isTuple()) {
        let tc = TupleCallBuilder.new();
        * = tc.setCallee(arena, "Self");
        let i: usize = 0;
        while (i < fields.tuple_fields.len) {
            * = tc.arg(arena, "core::default::Default::default()");
            i += 1;
        }
        tc.writeTo(arena, *out);
        return VirtueResult<StreamBuilder>.success(out);
    }
    let si = StructInitBuilder.new();
    * = si.forType(arena, "Self");
    let i: usize = 0;
    while (i < fields.struct_fields.len) {
        const nf = fields.struct_fields.at(i);
        * = si.field(arena, nf.name(arena.*), "core::default::Default::default()");
        i += 1;
    }
    si.writeTo(arena, *out);
    return VirtueResult<StreamBuilder>.success(out);
}

pub fn generateVariantNameMatch(arena: *TokenArena, parsed: Parse): VirtueResult<StreamBuilder> {
    if (!parsed.body.isEnum()) {
        return VirtueResult<StreamBuilder>.fail(VirtueError.unsupported("Variant name match requires an enum"));
    }
    let mb = MatchBuilder.new();
    mb.onSelf(arena);
    const eb = parsed.body.enum_body;
    let i: usize = 0;
    while (i < eb.variantCount()) {
        const v = eb.getVariant(i);
        const vname = v.name(arena.*);
        let pat = StreamBuilder.new();
        pat.ident(arena, "Self");
        pat.puncts(arena, "::");
        pat.ident(arena, vname);
        if (v.fields.isTuple()) {
            let inner = StreamBuilder.new();
            inner.puncts(arena, "..");
            pat.parenGroup(arena, inner);
        } else if (v.fields.isStruct()) {
            let inner = StreamBuilder.new();
            inner.puncts(arena, "..");
            pat.braceGroup(arena, inner);
        }

        let body = StreamBuilder.new();
        body.litStr(arena, vname);

        let arm = MatchArm.new();
        arm.withPatternBuilder(pat);
        arm.withBodyBuilder(body);
        arm.setUseBraces(false);
        mb.addArm(arm);
        i += 1;
    }
    let out = StreamBuilder.new();
    mb.writeTo(arena, *out);
    return VirtueResult<StreamBuilder>.success(out);
}
