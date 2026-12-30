// cpc_cp/test/testPhase0AstPool.cp
// Comprehensive executable test for Phase 0 Indexed Arena AST (`ast.cp`, `ast_pool.cp`, `ast_dump.cp`).
// Verifies multi-item CP AST construction, round-trip lookups, span/pipeline helpers,
// deterministic dumpModule output, and 0-byte memory leaks via DebugAllocator.

import std from "std";
import { OwnedBytes } from "cap:col";
import { test, expect_eq } from "cap:test";
import { Span, NO_NODE } from "../src/span.cp";
import {
    StrRef, IdRange, Ident,
    Module, ModuleItem, ExportSpecifier, ExportStmt, ImportSpecifier, ImportStmt,
    CfgIfDecl, CIncludeDecl, Decl, BlockStmt, FuzzDecl, TypeAliasDecl,
    MetaItem, MetaArg, GenericTypeParam, GenericConstParam, GenericParam,
    TraitDecl, ImplDecl, EnumDecl, EnumVariant, ErrorSetDecl,
    Class, Function, Param, Field, MethodSig,
    VarDeclKind, VarDecl, ReturnStmt, IfStmt, WhileStmt, IterMode, ForStmt,
    TryCatchStmt, Stmt,
    RangeBound, RangePattern, BindingPattern, TypeMatchPattern,
    DestructureMode, ObjectPatProp, EnumPattern, Lit, Pattern,
    ErrorType, ArraySize, FixedArrayType, ResultTypeNode, BorrowTypeNode, TypeNode,
    BinaryOp, BinExpr, CallExpr, MemberExpr, SliceExpr, MatchExpr, MatchArm,
    NullCoalesceExpr, ArrayRepeatExpr, ObjectField, IndexExpr, ArrowBody, ArrowExpr,
    EnumInitField, EnumInitExpr, TemplateLit, BorrowExpr, BuiltinCall,
    RangeExpr, CastExpr, IfExpr, InlineAsmExpr, ComptimeMapExpr, Expr
} from "../src/ast.cp";
import { AstPool } from "../src/ast_pool.cp";
import { dumpModule, dumpExprTree } from "../src/ast_dump.cp";

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn runAstPoolRoundTripAndDump(alloc: std.mem.Allocator)! {
    const source = "import { Vec as MyVec } from \"cap:col\"; // zero-copy slice test";
    let pool = AstPool.init(alloc);

    // 1. Zero-copy StrRef vs interned StrRef
    const zc_vec = StrRef.fromSource(9, 3); // "Vec"
    const zc_mod = StrRef.fromSource(30, 7); // "cap:col"
    expect_eq(std.mem.eql(u8, pool.strSlice(source, zc_vec), "Vec"), true);
    expect_eq(std.mem.eql(u8, pool.strSlice(source, zc_mod), "cap:col"), true);

    const interned_alias = pool.internStr("MyVec")?;
    expect_eq(interned_alias.in_pool, true);
    expect_eq(std.mem.eql(u8, pool.strSlice(source, interned_alias), "MyVec"), true);

    // 2. ImportStmt & ExportStmt
    const imp_spec_id = pool.pushImportSpec(ImportSpecifier{
        imported: Ident.new(Span.new(9, 12), zc_vec),
        local: Ident.new(Span.new(16, 21), interned_alias),
    })?;
    const imp_specs_arr: [u32; 1] = [imp_spec_id];
    const imp_id = pool.pushImport(ImportStmt{
        span: Span.new(0, 39),
        specifiers: pool.pushIdList(&imp_specs_arr)?,
        default_specifier: null,
        source: zc_mod,
    })?;
    const item_import = pool.pushItem(ModuleItem{ Import: imp_id })?;

    const exp_spec_id = pool.pushExportSpec(ExportSpecifier{
        local: pool.makeIdent(Span.new(40, 45), "MyVec")?,
        exported: pool.makeIdent(Span.new(49, 55), "VecApi")?,
    })?;
    const exp_specs_arr: [u32; 1] = [exp_spec_id];
    const exp_id = pool.pushExport(ExportStmt{
        span: Span.new(40, 60),
        specifiers: pool.pushIdList(&exp_specs_arr)?,
        source: pool.internStr("./vec.cp")?,
    })?;
    const item_export = pool.pushItem(ModuleItem{ Export: exp_id })?;

    // 3. ErrorSetDecl: err ParseErr { UnexpectedToken, OutOfMemory }
    const err_v1 = pool.pushIdent(pool.makeIdent(Span.new(61, 76), "UnexpectedToken")?)?;
    const err_v2 = pool.pushIdent(pool.makeIdent(Span.new(78, 89), "OutOfMemory")?)?;
    const err_vars: [u32; 2] = [err_v1, err_v2];
    const err_set_id = pool.pushErrorSet(ErrorSetDecl{
        span: Span.new(60, 91),
        ident: pool.makeIdent(Span.new(64, 72), "ParseErr")?,
        variants: pool.pushIdList(&err_vars)?,
        unions: IdRange.empty(),
    })?;
    const decl_err = pool.pushDecl(Decl{ ErrorSet: err_set_id })?;
    const item_err = pool.pushItem(ModuleItem{ Decl: decl_err })?;

    // 4. Types: primitives, FixedArray, Optional, Borrow, ResultType (i32 ! ParseErr)
    const ty_i32 = pool.pushType(TypeNode.I32)?;
    const ty_usize = pool.pushType(TypeNode.USize)?;
    const ty_u8 = pool.pushType(TypeNode.U8)?;
    const ty_opt_i32 = pool.pushType(TypeNode{ Optional: ty_i32 })?;
    const ty_fixed = pool.pushType(TypeNode{
        FixedArray: FixedArrayType{
            elem: ty_u8,
            size: ArraySize{ Literal: 64 },
        },
    })?;
    const ty_mut_ref = pool.pushType(TypeNode{
        BorrowType: BorrowTypeNode{
            inner: ty_i32,
            is_mut: true,
            lifetimes: IdRange.empty(),
        },
    })?;
    const ty_result = pool.pushType(TypeNode{
        ResultType: ResultTypeNode{
            ok_ty: ty_i32,
            err_ty: ErrorType{ Named: pool.makeIdent(Span.new(100, 108), "ParseErr")? },
        },
    })?;

    // 5. TypeAliasDecl
    const alias_id = pool.pushTypeAlias(TypeAliasDecl{
        span: Span.new(92, 115),
        ident: pool.makeIdent(Span.new(101, 107), "Buf64")?,
        target_ty: ty_fixed,
        is_pub: true,
    })?;
    const item_alias = pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ TypeAlias: alias_id })? })?;

    // 6. Generic Class: pub class Bucket<T: Hash, const CAP: usize>
    const bound_hash = pool.pushIdent(pool.makeIdent(Span.new(120, 124), "Hash")?)?;
    const bounds_arr: [u32; 1] = [bound_hash];
    const gp_t = pool.pushGenericParam(GenericParam{
        Type: GenericTypeParam{
            ident: pool.makeIdent(Span.new(118, 119), "T")?,
            bounds: pool.pushIdList(&bounds_arr)?,
        },
    })?;
    const gp_cap = pool.pushGenericParam(GenericParam{
        Const: GenericConstParam{
            ident: pool.makeIdent(Span.new(132, 135), "CAP")?,
            ty: ty_usize,
        },
    })?;
    const gps_arr: [u32; 2] = [gp_t, gp_cap];

    const zero_lit = pool.pushExpr(Expr{ Lit: Lit{ Int: 0 } })?;
    const fld_count = pool.pushField(Field{
        span: Span.new(140, 155),
        ident: pool.makeIdent(Span.new(144, 149), "count")?,
        ty: ty_usize,
        meta: IdRange.empty(),
        default_expr: zero_lit,
        is_pub: true,
        is_static: false,
    })?;
    const flds_arr: [u32; 1] = [fld_count];

    const meta_inline = pool.pushMetaItem(MetaItem{
        span: Span.new(116, 122),
        name: pool.makeIdent(Span.new(117, 122), "value")?,
        args: IdRange.empty(),
    })?;
    const meta_arr: [u32; 1] = [meta_inline];

    const cls_id = pool.pushClass(Class{
        span: Span.new(116, 180),
        ident: pool.makeIdent(Span.new(126, 132), "Bucket")?,
        fields: pool.pushIdList(&flds_arr)?,
        methods: IdRange.empty(),
        implements: IdRange.empty(),
        extends: null,
        is_ref: false,
        meta: pool.pushIdList(&meta_arr)?,
        extra_zig: IdRange.empty(),
        is_pub: true,
        is_static: false,
        generic_params: pool.pushIdList(&gps_arr)?,
        is_union: false,
        nested_classes: IdRange.empty(),
        test_blocks: IdRange.empty(),
    })?;
    const item_class = pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ Class: cls_id })? })?;

    // 7. Tagged EnumDecl: pub enum Outcome { Ok: i32, Fail: ParseErr }
    const ev_ok = pool.pushEnumVariant(EnumVariant{
        span: Span.new(185, 195),
        ident: pool.makeIdent(Span.new(185, 187), "Ok")?,
        fields: null,
        value: NO_NODE,
        tuple_type: ty_i32,
        from_err: null,
        meta: IdRange.empty(),
    })?;
    const ev_fail = pool.pushEnumVariant(EnumVariant{
        span: Span.new(197, 215),
        ident: pool.makeIdent(Span.new(197, 201), "Fail")?,
        fields: null,
        value: NO_NODE,
        tuple_type: NO_NODE,
        from_err: pool.makeIdent(Span.new(207, 215), "ParseErr")?,
        meta: IdRange.empty(),
    })?;
    const evs_arr: [u32; 2] = [ev_ok, ev_fail];
    const enum_id = pool.pushEnum(EnumDecl{
        span: Span.new(181, 220),
        ident: pool.makeIdent(Span.new(190, 197), "Outcome")?,
        variants: pool.pushIdList(&evs_arr)?,
        meta: IdRange.empty(),
        methods: IdRange.empty(),
        tag_type: NO_NODE,
        extra_zig: IdRange.empty(),
        test_blocks: IdRange.empty(),
    })?;
    const item_enum = pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ Enum: enum_id })? })?;

    // 8. Function with match expression, patterns (Range, Or, Enum, Wildcard), error propagation, binary ops
    const p_val = pool.pushParam(Param{
        span: Span.new(230, 240),
        ident: pool.makeIdent(Span.new(230, 233), "val")?,
        ty: ty_opt_i32,
        is_comptime: false,
        is_noalias: false,
        is_mut: false,
        is_move: false,
        meta: IdRange.empty(),
        default_expr: NO_NODE,
    })?;
    const p_acc = pool.pushParam(Param{
        span: Span.new(242, 255),
        ident: pool.makeIdent(Span.new(242, 245), "acc")?,
        ty: ty_mut_ref,
        is_comptime: false,
        is_noalias: false,
        is_mut: true,
        is_move: false,
        meta: IdRange.empty(),
        default_expr: NO_NODE,
    })?;
    const fn_params: [u32; 2] = [p_val, p_acc];

    // let x = val ?? 10;
    const e_val = pool.pushExpr(Expr{ Ident: pool.makeIdent(Span.new(260, 263), "val")? })?;
    const e_10 = pool.pushExpr(Expr{ Lit: Lit{ Int: 10 } })?;
    const e_coal = pool.pushExpr(Expr{
        NullCoalesce: NullCoalesceExpr{ left: e_val, right: e_10 },
    })?;
    const pat_x = pool.pushPattern(Pattern{ Ident: pool.makeIdent(Span.new(256, 257), "x")? })?;
    const vd_x = pool.pushVarDecl(VarDecl{
        span: Span.new(252, 270),
        kind: VarDeclKind.Let,
        pat: pat_x,
        ty: ty_i32,
        init_expr: e_coal,
    })?;
    const st_var = pool.pushStmt(Stmt{ Var: vd_x })?;

    // match (x) { 1..=10 => return x + 1; * => return 0; }
    const e_x = pool.pushExpr(Expr{ Ident: pool.makeIdent(Span.new(275, 276), "x")? })?;
    const e_1 = pool.pushExpr(Expr{ Lit: Lit{ Int: 1 } })?;
    const e_add = pool.pushExpr(Expr{
        Bin: BinExpr{ span: Span.new(285, 290), op: BinaryOp.Add, left: e_x, right: e_1 },
    })?;
    const st_ret1 = pool.pushStmt(Stmt{ Return: ReturnStmt{ span: Span.new(278, 291), arg: e_add } })?;
    const st_ret0 = pool.pushStmt(Stmt{ Return: ReturnStmt{ span: Span.new(295, 304), arg: zero_lit } })?;

    const rng_pat_id = pool.pushRangePattern(RangePattern{
        start: RangeBound{ Int: 1 },
        end: RangeBound{ Int: 10 },
        inclusive: true,
    })?;
    const pat_rng = pool.pushPattern(Pattern{ Range: rng_pat_id })?;
    const pat_wild = pool.pushPattern(Pattern.Wildcard)?;

    const arm1 = pool.pushMatchArm(MatchArm{
        span: Span.new(278, 291),
        pat: pat_rng,
        guard: NO_NODE,
        body: st_ret1,
    })?;
    const arm2 = pool.pushMatchArm(MatchArm{
        span: Span.new(293, 304),
        pat: pat_wild,
        guard: NO_NODE,
        body: st_ret0,
    })?;
    const arms_arr: [u32; 2] = [arm1, arm2];
    const match_id = pool.pushMatchExpr(MatchExpr{
        span: Span.new(272, 306),
        disc: e_x,
        arms: pool.pushIdList(&arms_arr)?,
    })?;
    const st_match = pool.pushStmt(Stmt{ Match: match_id })?;

    const body_stmts: [u32; 2] = [st_var, st_match];
    const fn_id = pool.pushFunc(Function{
        span: Span.new(222, 310),
        ident: pool.makeIdent(Span.new(229, 236), "compute")?,
        generic_params: IdRange.empty(),
        params: pool.pushIdList(&fn_params)?,
        return_type: ty_result,
        body: BlockStmt{ span: Span.new(250, 310), body: pool.pushIdList(&body_stmts)? },
        is_async: false,
        is_static: false,
        is_unsafe: false,
        meta: IdRange.empty(),
        is_pub: true,
    })?;
    const item_fn = pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ Func: fn_id })? })?;

    // Build Module
    const mod_items: [u32; 6] = [item_import, item_export, item_err, item_alias, item_class, item_fn];
    const mod_items2: [u32; 7] = [item_import, item_export, item_err, item_alias, item_class, item_enum, item_fn];
    * = mod_items;
    const module = Module{
        span: Span.new(0, 310),
        body: pool.pushIdList(&mod_items2)?,
    };

    // Round-trip lookup assertions
    expect_eq(pool.getIdSlice(module.body).len, 7);
    expect_eq(pool.exprSpan(e_add).start, 285);
    expect_eq(pool.exprSpan(e_add).end, 290);
    expect_eq(pool.exprSpan(e_coal).start, 260);
    expect_eq(pool.stmtSpan(st_match).start, 272);
    expect_eq(pool.stmtSpan(st_var).end, 270);

    // Dump Module & verify deterministic output
    const dump1: OwnedBytes = dumpModule(alloc, &pool, source, module)?;
    const dump2: OwnedBytes = dumpModule(alloc, &pool, source, module)?;
    const txt = dump1.asSlice();
    expect_eq(std.mem.eql(u8, txt, dump2.asSlice()), true);
    expect_eq(containsSubstr(txt, "Module [0..310]"), true);
    expect_eq(containsSubstr(txt, "Import \"cap:col\" {Vec as MyVec}"), true);
    expect_eq(containsSubstr(txt, "Export {MyVec as VecApi} from \"./vec.cp\""), true);
    expect_eq(containsSubstr(txt, "ErrorSet ParseErr {UnexpectedToken, OutOfMemory}"), true);
    expect_eq(containsSubstr(txt, "pub TypeAlias Buf64 = [u8; 64]"), true);
    expect_eq(containsSubstr(txt, "pub Class Bucket<T: Hash, const CAP: usize>"), true);
    expect_eq(containsSubstr(txt, "Enum Outcome"), true);
    expect_eq(containsSubstr(txt, "pub Func compute(val: i32?, *acc: *i32): i32 ! ParseErr"), true);
    expect_eq(containsSubstr(txt, "Arm 1..=10"), true);
    expect_eq(containsSubstr(txt, "Arm *"), true);
    expect_eq(containsSubstr(txt, "Bin +"), true);
}

fn runPipelineHelpersTest(alloc: std.mem.Allocator)! {
    let pool = AstPool.init(alloc);
    const source = "";

    // Case A: add(5, *) |> substitute with "__pipe_0" -> add(5, __pipe_0)
    const fn_add = pool.pushExpr(Expr{ Ident: pool.makeIdent(Span.new(0, 3), "add")? })?;
    const lit_5 = pool.pushExpr(Expr{ Lit: Lit{ Int: 5 } })?;
    const ph = pool.pushExpr(Expr{ PipePlaceholder: Span.new(7, 8) })?;
    const args_a: [u32; 2] = [lit_5, ph];
    const call_a = pool.pushExpr(Expr{
        Call: CallExpr{
            span: Span.new(0, 9),
            callee: fn_add,
            args: pool.pushIdList(&args_a)?,
            is_comptime: false,
        },
    })?;

    expect_eq(pool.hasPipePlaceholder(call_a), true);
    expect_eq(pool.hasPipePlaceholder(lit_5), false);

    const pipe_sym = pool.internStr("__pipe_0")?;
    const subst_a = pool.transformPipelineRhs(call_a, pipe_sym)?;
    expect_eq(pool.hasPipePlaceholder(subst_a), false);

    const dump_a: OwnedBytes = dumpExprTree(alloc, &pool, source, subst_a)?;
    expect_eq(containsSubstr(dump_a.asSlice(), "Ident __pipe_0"), true);
    expect_eq(containsSubstr(dump_a.asSlice(), "Lit Int(5)"), true);

    // Case B: mul(2) (no placeholder) -> mul(__pipe_0, 2)
    const fn_mul = pool.pushExpr(Expr{ Ident: pool.makeIdent(Span.new(10, 13), "mul")? })?;
    const lit_2 = pool.pushExpr(Expr{ Lit: Lit{ Int: 2 } })?;
    const args_b: [u32; 1] = [lit_2];
    const call_b = pool.pushExpr(Expr{
        Call: CallExpr{
            span: Span.new(10, 16),
            callee: fn_mul,
            args: pool.pushIdList(&args_b)?,
            is_comptime: false,
        },
    })?;
    const subst_b = pool.transformPipelineRhs(call_b, pipe_sym)?;
    switch (pool.getExpr(subst_b)) {
        .Call c => {
            const cargs = pool.getIdSlice(c.args);
            expect_eq(cargs.len, 2);
            switch (pool.getExpr(cargs[0])) {
                .Ident id => {
                    expect_eq(std.mem.eql(u8, pool.identText(source, id), "__pipe_0"), true);
                },
                else => { expect_eq(true, false); },
            }
        },
        else => { expect_eq(true, false); },
    }
}

fn runFullVariantCoverageTest(alloc: std.mem.Allocator)! {
    let pool = AstPool.init(alloc);
    const source = "";

    // Rich TypeNodes: Array, Map, Dict, Set, Tuple, Fn, Shared, BoxDyn, RawPtr, SentinelSlice, Aligned
    const ty_u8 = pool.pushType(TypeNode.U8)?;
    const ty_i32 = pool.pushType(TypeNode.I32)?;
    const ty_str = pool.pushType(TypeNode.String)?;
    const ty_slice = pool.pushType(TypeNode{ Array: ty_u8 })?;
    const ty_map = pool.pushType(TypeNode{ Map: { key: ty_str, val: ty_i32 } })?;
    const ty_set = pool.pushType(TypeNode{ Set: ty_i32 })?;
    const tup_arr: [u32; 2] = [ty_i32, ty_str];
    const ty_tuple = pool.pushType(TypeNode{ Tuple: pool.pushIdList(&tup_arr)? })?;
    const fn_p_arr: [u32; 1] = [ty_slice];
    const ty_fn = pool.pushType(TypeNode{ Fn: { params: pool.pushIdList(&fn_p_arr)?, ret: ty_i32 } })?;
    const ty_shared = pool.pushType(TypeNode{ Shared: ty_map })?;
    const ty_box = pool.pushType(TypeNode{ BoxDyn: pool.makeIdent(Span.empty(), "Reader")? })?;
    const ty_raw = pool.pushType(TypeNode{ RawPtr: { inner: ty_u8, depth: 2 } })?;
    const ty_sent = pool.pushType(TypeNode{ SentinelSlice: { inner: ty_u8, sentinel: pool.internStr("0")? } })?;

    // Trait & Impl & CInclude & Fuzz & CfgIf
    const ms_p = pool.pushParam(Param{
        span: Span.empty(),
        ident: pool.makeIdent(Span.empty(), "buf")?,
        ty: ty_slice,
    })?;
    const ms_ps: [u32; 1] = [ms_p];
    const ms_id = pool.pushMethodSig(MethodSig{
        span: Span.empty(),
        ident: pool.makeIdent(Span.empty(), "read")?,
        params: pool.pushIdList(&ms_ps)?,
        return_type: ty_i32,
    })?;
    const ms_arr: [u32; 1] = [ms_id];
    const tr_id = pool.pushTrait(TraitDecl{
        span: Span.new(0, 40),
        ident: pool.makeIdent(Span.empty(), "Reader")?,
        methods: pool.pushIdList(&ms_arr)?,
    })?;
    const impl_id = pool.pushImpl(ImplDecl{
        span: Span.new(41, 80),
        trait_name: pool.makeIdent(Span.empty(), "Reader")?,
        target_name: pool.makeIdent(Span.empty(), "BufReader")?,
    })?;
    const fz_id = pool.pushFuzz(FuzzDecl{
        span: Span.new(81, 100),
        name: pool.internStr("fuzz_lexer")?,
        param_name: pool.internStr("data")?,
        param_type: ty_slice,
        body: BlockStmt.empty(),
    })?;
    const e_true = pool.pushExpr(Expr{ Lit: Lit{ Bool: true } })?;
    const cfg_id = pool.pushCfgIf(CfgIfDecl{
        span: Span.new(101, 120),
        cond: e_true,
    })?;

    // Rich Stmts + Patterns + Exprs
    const pat_a = pool.pushPattern(Pattern{ Ident: pool.makeIdent(Span.empty(), "a")? })?;
    const pat_b = pool.pushPattern(Pattern{ Ident: pool.makeIdent(Span.empty(), "b")? })?;
    const pat_pair: [u32; 2] = [pat_a, pat_b];
    const pat_tup = pool.pushPattern(Pattern{ Tuple: pool.pushIdList(&pat_pair)? })?;
    const pat_or = pool.pushPattern(Pattern{ Or: pool.pushIdList(&pat_pair)? })?;
    const pat_bind = pool.pushPattern(Pattern{
        Binding: BindingPattern{ ident: pool.makeIdent(Span.empty(), "whole")?, subpat: pat_tup },
    })?;
    const pat_tm = pool.pushPattern(Pattern{
        TypeMatch: TypeMatchPattern{ ident: pool.makeIdent(Span.empty(), "r")?, ty: ty_box },
    })?;
    const prop_id = pool.pushObjectPatProp(ObjectPatProp{
        key: pool.makeIdent(Span.empty(), "x")?,
        val: pat_a,
        is_rest: false,
        mode: DestructureMode.MutBorrow,
    })?;
    const props_arr: [u32; 1] = [prop_id];
    const pat_obj = pool.pushPattern(Pattern{ Object: pool.pushIdList(&props_arr)? })?;
    * = pat_or;
    * = pat_bind;
    * = pat_tm;

    const e_arr_id = pool.pushExpr(Expr{
        ArrayRepeat: ArrayRepeatExpr{ val: e_true, count: pool.pushExpr(Expr{ Lit: Lit{ Int: 4 } })? },
    })?;
    const e_cast = pool.pushExpr(Expr{
        Cast: CastExpr{ span: Span.new(121, 130), expr: e_arr_id, target_ty: ty_fn },
    })?;
    const e_asm = pool.pushExpr(Expr{
        InlineAsm: InlineAsmExpr{ span: Span.new(131, 145), is_volatile: true, content: pool.internStr("nop")? },
    })?;
    const e_enum_init = pool.pushExpr(Expr{
        EnumInit: pool.pushEnumInit(EnumInitExpr{
            span: Span.new(146, 160),
            enum_name: pool.makeIdent(Span.empty(), "Outcome")?,
            variant_name: pool.makeIdent(Span.empty(), "Ok")?,
            fields: null,
            tuple_args: null,
        })?,
    })?;
    const e_arrow = pool.pushExpr(Expr{
        Arrow: pool.pushArrowExpr(ArrowExpr{
            span: Span.new(161, 175),
            is_async: true,
            params: IdRange.empty(),
            return_type: ty_shared,
            body: ArrowBody{ Expr: e_enum_init },
        })?,
    })?;
    const e_tpl = pool.pushExpr(Expr{
        Template: pool.pushTemplate(TemplateLit{
            span: Span.new(176, 190),
            quasis: IdRange.empty(),
            expressions: IdRange.empty(),
        })?,
    })?;
    const st_for = pool.pushStmt(Stmt{
        For: pool.pushForStmt(ForStmt{
            span: Span.new(191, 210),
            mode: IterMode.MutBorrow,
            pat: pat_obj,
            expr: e_cast,
            body: pool.pushStmt(Stmt.Continue)?,
        })?,
    })?;
    const st_tc = pool.pushStmt(Stmt{
        TryCatch: pool.pushTryCatch(TryCatchStmt{
            span: Span.new(211, 230),
            try_block: BlockStmt.empty(),
            err_ident: pool.makeIdent(Span.empty(), "e")?,
            is_err_mut: false,
            catch_body: pool.pushStmt(Stmt.Break)?,
        })?,
    })?;
    const st_defer = pool.pushStmt(Stmt{ Defer: pool.pushStmt(Stmt{ Expr: e_asm })? })?;
    const st_errdefer = pool.pushStmt(Stmt{ ErrDefer: pool.pushStmt(Stmt{ Expr: e_arrow })? })?;
    const st_tpl = pool.pushStmt(Stmt{ Expr: e_tpl })?;
    const st_types = pool.pushStmt(Stmt{
        Var: pool.pushVarDecl(VarDecl{
            span: Span.new(231, 240),
            kind: VarDeclKind.Const,
            pat: pat_tm,
            ty: ty_sent,
            init_expr: NO_NODE,
            is_comptime: true,
        })?,
    })?;
    * = ty_set;
    * = ty_tuple;
    * = ty_raw;

    const items_arr: [u32; 11] = [
        pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ Trait: tr_id })? })?,
        pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ Impl: impl_id })? })?,
        pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ CInclude: CIncludeDecl{ span: Span.empty(), header: pool.internStr("zlib.h")? } })? })?,
        pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ Fuzz: fz_id })? })?,
        pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ CfgIf: cfg_id })? })?,
        pool.pushItem(ModuleItem{ Stmt: st_for })?,
        pool.pushItem(ModuleItem{ Stmt: st_tc })?,
        pool.pushItem(ModuleItem{ Stmt: st_defer })?,
        pool.pushItem(ModuleItem{ Stmt: st_errdefer })?,
        pool.pushItem(ModuleItem{ Stmt: st_tpl })?,
        pool.pushItem(ModuleItem{ Stmt: st_types })?,
    ];
    const module = Module{ span: Span.new(0, 240), body: pool.pushIdList(&items_arr)? };
    const dump: OwnedBytes = dumpModule(alloc, &pool, source, module)?;
    const txt = dump.asSlice();
    expect_eq(containsSubstr(txt, "Trait Reader"), true);
    expect_eq(containsSubstr(txt, "Impl Reader for BufReader"), true);
    expect_eq(containsSubstr(txt, "CInclude \"zlib.h\""), true);
    expect_eq(containsSubstr(txt, "Fuzz fuzz_lexer(data: []u8)"), true);
    expect_eq(containsSubstr(txt, "InlineAsm(volatile) \"nop\""), true);
    expect_eq(containsSubstr(txt, "EnumInit Outcome.Ok"), true);
    expect_eq(containsSubstr(txt, "[:0]u8"), true);
}

fn main()! {
    test("1. AstPool multi-item AST round-trip, dumpModule & 0B leak check", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runAstPoolRoundTripAndDump(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. AstPool pipeline placeholder detection & substitution with 0B leak check", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runPipelineHelpersTest(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. Full Decl/Stmt/Expr/Type/Pattern variant coverage & 0B leak check", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runFullVariantCoverageTest(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}
