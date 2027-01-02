// cpc_cp/src/codegen/prelude.cp
// 1:1 lossless port of `cpc/src/codegen/prelude.rs` (`ReceiverMode`, `ModuleFeatures`,
// AST feature scanner) plus Zig 0.17 std prelude & core early runtime helpers
// (`cp_cast_int`, `cp_cast_float`, `cp_str_eql`, `cp_print`, `cp_panic`,
// `cp_slice_contains`, `cp_workers`, `cp_build_profile`, BEAM/Nest hooks).

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { NO_NODE } from "../span.cp";
import { tokenize } from "../lexer.cp";
import { activeLimits } from "../limits.cp";
import { DiagnosticBag } from "../diagnostic.cp";
import {
    Module, ModuleItem, Decl, DeclId, Stmt, StmtId, BlockStmt,
    Pattern, PatternId, TypeNode, TypeId, Expr, ExprId,
    Lit, BinaryOp, ArrowBody,
} from "../ast.cp";
import { AstPool } from "../ast_pool.cp";
import { Parser } from "../parser/state.cp";
import { parseModuleWithRecovery } from "../parser/decl.cp";
import { isZigArbitraryIntTypeName, appendEscapedZigString } from "./zig_escape.cp";

// ============================================================================
// ReceiverMode & ModuleFeatures (`cpc/src/codegen/prelude.rs` 1:1)
// ============================================================================

pub enum ReceiverMode {
    ReadOnly,
    Mut,
    Move,
    Static,
}

pub struct ModuleFeatures {
    pub needs_regex: bool = false,
    pub needs_collections: bool = false,
    pub needs_actors: bool = false,
    pub needs_reflection: bool = false,
    pub needs_unpack: bool = false,
    pub needs_result_error: bool = false,
    pub needs_opt_chaining: bool = false,
    pub needs_null_coalesce: bool = false,
    pub needs_fmt: bool = false,
    pub needs_math_random: bool = false,
    pub needs_equality: bool = false,
    pub needs_comparison: bool = false,
    pub needs_hash: bool = false,
    pub needs_array_helpers: bool = false,
    pub needs_iter_helpers: bool = false,
    pub needs_string_helpers: bool = false,
    pub needs_add: bool = false,
    pub needs_not: bool = false,
    pub needs_index_helpers: bool = false,
    pub needs_shift: bool = false,
    pub needs_cast_int: bool = false,
    pub needs_cast_float: bool = false,
    pub needs_sync: bool = false,
    pub needs_json: bool = false,
    pub needs_simd_math: bool = false,
    pub needs_split_at_mut: bool = false,
    pub has_imported_json: bool = false,
    pub has_imported_ptr: bool = false,
    pub needs_cap_test: bool = false,
    pub is_lib_mode: bool = false,

    pub static fn init(is_lib_mode: bool): ModuleFeatures {
        return ModuleFeatures{ is_lib_mode: is_lib_mode };
    }

    pub static fn scan(
        alloc: std.mem.Allocator,
        pool: *AstPool,
        source: []const u8,
        mod: Module,
        is_lib_mode: bool,
    ): RaiiColError!ModuleFeatures {
        let f = ModuleFeatures.init(is_lib_mode);
        const item_ids = pool.getIdSlice(mod.body);
        let i: usize = 0;
        while (i < item_ids.len) : (i += 1) {
            const item = pool.getItem(item_ids[i]);
            switch (item) {
                .Decl => |did| {
                    f.scanDecl(alloc, pool, source, did)?;
                },
                .Stmt => |sid| {
                    f.scanStmt(alloc, pool, source, sid)?;
                },
                .Import => |imp_id| {
                    const imp = pool.getImport(imp_id);
                    const src_str = pool.strSlice(source, imp.source);
                    if (std.mem.eql(u8, src_str, "cap:test")) {
                        f.needs_cap_test = true;
                        f.needs_actors = true;
                        f.needs_equality = true;
                    }
                    const specs = pool.getIdSlice(imp.specifiers);
                    let has_sync_spec = std.mem.eql(u8, src_str, "cap:sync");
                    let has_json_spec = std.mem.eql(u8, src_str, "cap:json") || std.mem.indexOf(u8, src_str, "json") != null;
                    let has_ptr_spec = std.mem.eql(u8, src_str, "cap:ptr") || std.mem.indexOf(u8, src_str, "ptr") != null;
                    let si: usize = 0;
                    while (si < specs.len) : (si += 1) {
                        const sym = pool.identText(source, pool.getImportSpec(specs[si]).imported);
                        if (isSyncSym(sym)) has_sync_spec = true;
                        if (isJsonSym(sym)) has_json_spec = true;
                        if (isPtrSpecSym(sym)) has_ptr_spec = true;
                    }
                    if (has_sync_spec) f.needs_sync = true;
                    if (has_json_spec) f.has_imported_json = true;
                    if (has_ptr_spec) f.has_imported_ptr = true;
                },
                .Export => |exp_id| {
                    const exp = pool.getExport(exp_id);
                    if (src_ref := exp.source) {
                        const src_str = pool.strSlice(source, src_ref);
                        const specs = pool.getIdSlice(exp.specifiers);
                        let has_sync_spec = std.mem.eql(u8, src_str, "cap:sync");
                        let has_json_spec = std.mem.eql(u8, src_str, "cap:json");
                        let has_ptr_spec = std.mem.eql(u8, src_str, "cap:ptr") || std.mem.indexOf(u8, src_str, "ptr") != null;
                        let si: usize = 0;
                        while (si < specs.len) : (si += 1) {
                            const sym = pool.identText(source, pool.getExportSpec(specs[si]).local);
                            if (isSyncSym(sym)) has_sync_spec = true;
                            if (std.mem.eql(u8, sym, "JSON") || std.mem.eql(u8, sym, "JsonValue")) has_json_spec = true;
                            if (isPtrSpecSym(sym)) has_ptr_spec = true;
                        }
                        if (has_sync_spec) f.needs_sync = true;
                        if (has_json_spec) f.has_imported_json = true;
                        if (has_ptr_spec) f.has_imported_ptr = true;
                    }
                },
            }
        }

        if (f.needs_regex && ModuleFeatures.hasTopDecl(alloc, pool, source, mod, "RegExp")?) {
            f.needs_regex = false;
        }
        if (f.needs_collections || f.needs_actors) {
            f.needs_string_helpers = true;
            f.needs_equality = true;
            f.needs_comparison = true;
            f.needs_add = true;
            f.needs_index_helpers = true;
            f.needs_iter_helpers = true;
            f.needs_fmt = true;
        }
        if (f.needs_index_helpers) {
            f.needs_string_helpers = true;
            f.needs_equality = true;
            f.needs_iter_helpers = true;
        }
        if (f.needs_array_helpers
            || f.needs_hash
            || f.needs_fmt
            || f.needs_null_coalesce
            || f.needs_equality
            || f.needs_comparison
            || f.needs_add
            || f.needs_not
            || f.needs_result_error)
        {
            f.needs_string_helpers = true;
        }
        return f;
    }

    pub static fn hasTopDecl(
        alloc: std.mem.Allocator,
        pool: *AstPool,
        source: []const u8,
        mod: Module,
        name: []const u8,
    ): RaiiColError!bool {
        let escaped = OwnedBytes.init(alloc);
        escaped.appendSlice("@\"")?;
        escaped.appendSlice(name)?;
        escaped.appendByte('"')?;

        let zig_eq = OwnedBytes.init(alloc);
        zig_eq.appendSlice("const ")?;
        zig_eq.appendSlice(name)?;
        zig_eq.appendSlice(" =")?;

        let zig_col = OwnedBytes.init(alloc);
        zig_col.appendSlice("const ")?;
        zig_col.appendSlice(name)?;
        zig_col.appendByte(':')?;

        const esc_s = escaped.asSlice();
        const eq_s = zig_eq.asSlice();
        const col_s = zig_col.asSlice();

        const item_ids = pool.getIdSlice(mod.body);
        let i: usize = 0;
        while (i < item_ids.len) : (i += 1) {
            const item = pool.getItem(item_ids[i]);
            switch (item) {
                .Stmt => |sid| {
                    const st = pool.getStmt(sid);
                    switch (st) {
                        .Var => |vid| {
                            const vd = pool.getVarDecl(vid);
                            if (vd.pat != NO_NODE) {
                                switch (pool.getPattern(vd.pat)) {
                                    .Ident => |id| {
                                        const sym = pool.identText(source, id);
                                        if (std.mem.eql(u8, sym, name) || std.mem.eql(u8, sym, esc_s)) {
                                            return true;
                                        }
                                    },
                                    else => {},
                                }
                            }
                        },
                        .Expr => |eid| {
                            if (eid != NO_NODE) {
                                switch (pool.getExpr(eid)) {
                                    .Zig => |z| {
                                        const code = pool.strSlice(source, z.code);
                                        if (std.mem.indexOf(u8, code, eq_s) != null
                                            || std.mem.indexOf(u8, code, col_s) != null)
                                        {
                                            return true;
                                        }
                                    },
                                    else => {},
                                }
                            }
                        },
                        else => {},
                    }
                },
                .Decl => |did| {
                    const sym_opt = declIdentName(pool, source, did);
                    if (sym := sym_opt) {
                        if (std.mem.eql(u8, sym, name) || std.mem.eql(u8, sym, esc_s)) {
                            return true;
                        }
                    }
                },
                .Import => |imp_id| {
                    const imp = pool.getImport(imp_id);
                    if (def_id := imp.default_specifier) {
                        const sym = pool.identText(source, def_id);
                        if (std.mem.eql(u8, sym, name) || std.mem.eql(u8, sym, esc_s)) {
                            return true;
                        }
                    }
                    const specs = pool.getIdSlice(imp.specifiers);
                    let si: usize = 0;
                    while (si < specs.len) : (si += 1) {
                        const sp = pool.getImportSpec(specs[si]);
                        const sym = pool.identText(source, sp.local);
                        if (std.mem.eql(u8, sym, name) || std.mem.eql(u8, sym, esc_s)) {
                            return true;
                        }
                    }
                },
                .Export => |exp_id| {
                    const exp = pool.getExport(exp_id);
                    const specs = pool.getIdSlice(exp.specifiers);
                    let si: usize = 0;
                    while (si < specs.len) : (si += 1) {
                        const sp = pool.getExportSpec(specs[si]);
                        const exp_sym = pool.identText(source, sp.exported);
                        const loc_sym = pool.identText(source, sp.local);
                        if ((exp.source != null || !std.mem.eql(u8, exp_sym, loc_sym))
                            && (std.mem.eql(u8, exp_sym, name) || std.mem.eql(u8, exp_sym, esc_s)))
                        {
                            return true;
                        }
                    }
                },
            }
        }
        return false;
    }

    fn scanDecl(*_, alloc: std.mem.Allocator, pool: *AstPool, source: []const u8, did: DeclId): RaiiColError!void {
        if (did == NO_NODE) return;
        const d = pool.getDecl(did);
        switch (d) {
            .Func => |fid| {
                _.scanFunc(alloc, pool, source, fid)?;
            },
            .Class => |cid| {
                _.scanClass(alloc, pool, source, cid)?;
            },
            .Trait => |tid| {
                const tr = pool.getTrait(tid);
                const mids = pool.getIdSlice(tr.methods);
                let i: usize = 0;
                while (i < mids.len) : (i += 1) {
                    const m = pool.getMethodSig(mids[i]);
                    if (m.return_type != NO_NODE) _.scanType(alloc, pool, source, m.return_type)?;
                    const pids = pool.getIdSlice(m.params);
                    let pi: usize = 0;
                    while (pi < pids.len) : (pi += 1) {
                        _.scanType(alloc, pool, source, pool.getParam(pids[pi]).ty)?;
                    }
                }
            },
            .Enum => |eid| {
                const en = pool.getEnum(eid);
                if (std.mem.eql(u8, pool.identText(source, en.ident), "JsonTag")) {
                    _.has_imported_json = true;
                }
                const vids = pool.getIdSlice(en.variants);
                let vi: usize = 0;
                while (vi < vids.len) : (vi += 1) {
                    const v = pool.getEnumVariant(vids[vi]);
                    if (v.value != NO_NODE) _.scanExpr(alloc, pool, source, v.value)?;
                    if (v.tuple_type != NO_NODE) _.scanType(alloc, pool, source, v.tuple_type)?;
                    if (fr := v.fields) {
                        const fids = pool.getIdSlice(fr);
                        let fi: usize = 0;
                        while (fi < fids.len) : (fi += 1) {
                            const fld = pool.getField(fids[fi]);
                            _.scanType(alloc, pool, source, fld.ty)?;
                            if (fld.default_expr != NO_NODE) _.scanExpr(alloc, pool, source, fld.default_expr)?;
                        }
                    }
                }
                const mids = pool.getIdSlice(en.methods);
                let mi: usize = 0;
                while (mi < mids.len) : (mi += 1) {
                    _.scanFunc(alloc, pool, source, mids[mi])?;
                }
                const tbids = pool.getIdSlice(en.test_blocks);
                let ti: usize = 0;
                while (ti < tbids.len) : (ti += 1) {
                    _.scanBlock(alloc, pool, source, pool.getContainerTest(tbids[ti]).body)?;
                }
                const ezids = pool.getIdSlice(en.extra_zig);
                let zi: usize = 0;
                while (zi < ezids.len) : (zi += 1) {
                    const code = pool.strSlice(source, pool.getStr(ezids[zi]));
                    _.scanExtraZig(alloc, code)?;
                }
            },
            .Impl => |iid| {
                const imp = pool.getImpl(iid);
                const mids = pool.getIdSlice(imp.methods);
                let mi: usize = 0;
                while (mi < mids.len) : (mi += 1) {
                    _.scanFunc(alloc, pool, source, mids[mi])?;
                }
            },
            .TypeAlias => |taid| {
                const ta = pool.getTypeAlias(taid);
                const sym = pool.identText(source, ta.ident);
                if (std.mem.eql(u8, sym, "JSON") || std.mem.eql(u8, sym, "JsonValue")) {
                    _.has_imported_json = true;
                }
                _.scanType(alloc, pool, source, ta.target_ty)?;
            },
            else => {},
        }
    }

    fn scanFunc(*_, alloc: std.mem.Allocator, pool: *AstPool, source: []const u8, fid: u32): RaiiColError!void {
        if (fid == NO_NODE) return;
        const func = pool.getFunc(fid);
        const sym = pool.identText(source, func.ident);
        if (std.mem.eql(u8, sym, "Shared")
            || std.mem.eql(u8, sym, "AtomicShared")
            || std.mem.eql(u8, sym, "Weak")
            || std.mem.eql(u8, sym, "AtomicWeak")
            || std.mem.eql(u8, sym, "Cow")
            || std.mem.eql(u8, sym, "CowSlice")
            || std.mem.eql(u8, sym, "Owned")
            || std.mem.eql(u8, sym, "TaggedPointer")
            || std.mem.eql(u8, sym, "RawRefCount")
            || std.mem.eql(u8, sym, "RefCount")
            || std.mem.eql(u8, sym, "RefPtr"))
        {
            _.has_imported_ptr = true;
        }
        if ((std.mem.eql(u8, sym, "main") && !_.is_lib_mode) || func.is_async) {
            _.needs_actors = true;
        }
        if (func.return_type != NO_NODE) {
            _.scanType(alloc, pool, source, func.return_type)?;
        }
        const pids = pool.getIdSlice(func.params);
        let i: usize = 0;
        while (i < pids.len) : (i += 1) {
            _.scanType(alloc, pool, source, pool.getParam(pids[i]).ty)?;
        }
        _.scanBlock(alloc, pool, source, func.body)?;
    }

    fn scanClass(*_, alloc: std.mem.Allocator, pool: *AstPool, source: []const u8, cid: u32): RaiiColError!void {
        if (cid == NO_NODE) return;
        const c = pool.getClass(cid);
        const sym = pool.identText(source, c.ident);
        if (std.mem.eql(u8, sym, "JSON")
            || std.mem.eql(u8, sym, "JsonValue")
            || std.mem.eql(u8, sym, "JsonParser")
            || std.mem.eql(u8, sym, "JsonField"))
        {
            _.has_imported_json = true;
        }
        if (std.mem.eql(u8, sym, "TaggedPointer")
            || std.mem.eql(u8, sym, "LowTagPointer")
            || std.mem.eql(u8, sym, "Shared")
            || std.mem.eql(u8, sym, "AtomicShared")
            || std.mem.eql(u8, sym, "RawRefCount")
            || std.mem.eql(u8, sym, "RefCount"))
        {
            _.has_imported_ptr = true;
        }
        const impls = pool.getIdSlice(c.implements);
        let ii: usize = 0;
        while (ii < impls.len) : (ii += 1) {
            if (std.mem.eql(u8, pool.identText(source, pool.getIdent(impls[ii])), "Agent")) {
                _.needs_actors = true;
            }
        }
        const fids = pool.getIdSlice(c.fields);
        let fi: usize = 0;
        while (fi < fids.len) : (fi += 1) {
            const fld = pool.getField(fids[fi]);
            _.scanType(alloc, pool, source, fld.ty)?;
            if (fld.default_expr != NO_NODE) _.scanExpr(alloc, pool, source, fld.default_expr)?;
        }
        const mids = pool.getIdSlice(c.methods);
        let mi: usize = 0;
        while (mi < mids.len) : (mi += 1) {
            const m = pool.getFunc(mids[mi]);
            if (m.is_async) _.needs_actors = true;
            if (m.return_type != NO_NODE) _.scanType(alloc, pool, source, m.return_type)?;
            const pids = pool.getIdSlice(m.params);
            let pi: usize = 0;
            while (pi < pids.len) : (pi += 1) {
                _.scanType(alloc, pool, source, pool.getParam(pids[pi]).ty)?;
            }
            _.scanBlock(alloc, pool, source, m.body)?;
        }
        const ncids = pool.getIdSlice(c.nested_classes);
        let ni: usize = 0;
        while (ni < ncids.len) : (ni += 1) {
            _.scanClass(alloc, pool, source, ncids[ni])?;
        }
        const tbids = pool.getIdSlice(c.test_blocks);
        let ti: usize = 0;
        while (ti < tbids.len) : (ti += 1) {
            _.scanBlock(alloc, pool, source, pool.getContainerTest(tbids[ti]).body)?;
        }
        const ezids = pool.getIdSlice(c.extra_zig);
        let zi: usize = 0;
        while (zi < ezids.len) : (zi += 1) {
            const code = pool.strSlice(source, pool.getStr(ezids[zi]));
            _.scanExtraZig(alloc, code)?;
        }
    }

    fn scanExtraZig(*_, alloc: std.mem.Allocator, code: []const u8): RaiiColError!void {
        if (std.mem.indexOf(u8, code, "<<") != null || std.mem.indexOf(u8, code, ">>") != null) {
            _.needs_shift = true;
        }
        const lex_out = tokenize(alloc, code)?;
        let sub_pool = AstPool.init(alloc);
        let sub_diags = DiagnosticBag.init(alloc);
        let parser = Parser.init(
            alloc,
            code,
            lex_out.tokens.asSlice(),
            lex_out.string_pool.asSlice(),
            &sub_pool,
            &sub_diags,
            activeLimits(),
        );
        const mod = parseModuleWithRecovery(&parser)?;
        let has_syntax_break = false;
        let di: usize = 0;
        while (di < sub_diags.items.len) : (di += 1) {
            const code_str = sub_diags.items.items[di].codeText(sub_diags.pool.asSlice());
            if (std.mem.eql(u8, code_str, "E0100")
                || std.mem.eql(u8, code_str, "E0111")
                || std.mem.eql(u8, code_str, "E0199"))
            {
                has_syntax_break = true;
                break;
            }
        }
        const body_ids = sub_pool.getIdSlice(mod.body);
        if (!has_syntax_break && body_ids.len == 1) {
            switch (sub_pool.getItem(body_ids[0])) {
                .Decl => |did| {
                    _.scanDecl(alloc, &sub_pool, code, did)?;
                },
                .Stmt => |sid| {
                    _.scanStmt(alloc, &sub_pool, code, sid)?;
                },
                else => {},
            }
        }
    }

    fn scanStmt(*_, alloc: std.mem.Allocator, pool: *AstPool, source: []const u8, sid: StmtId): RaiiColError!void {
        if (sid == NO_NODE) return;
        const s = pool.getStmt(sid);
        switch (s) {
            .Var => |vid| {
                const v = pool.getVarDecl(vid);
                if (v.ty != NO_NODE) _.scanType(alloc, pool, source, v.ty)?;
                if (v.init_expr != NO_NODE) _.scanExpr(alloc, pool, source, v.init_expr)?;
                _.scanPat(alloc, pool, source, v.pat)?;
            },
            .Expr => |eid| {
                _.scanExpr(alloc, pool, source, eid)?;
            },
            .Block => |b| {
                _.scanBlock(alloc, pool, source, b)?;
            },
            .UnsafeBlock => |b| {
                _.scanBlock(alloc, pool, source, b)?;
            },
            .ArenaBlock => |b| {
                _.scanBlock(alloc, pool, source, b)?;
            },
            .If => |iid| {
                const ifs = pool.getIfStmt(iid);
                _.scanExpr(alloc, pool, source, ifs.cond)?;
                _.scanStmt(alloc, pool, source, ifs.cons)?;
                if (ifs.alt != NO_NODE) _.scanStmt(alloc, pool, source, ifs.alt)?;
            },
            .While => |wid| {
                const ws = pool.getWhileStmt(wid);
                _.scanExpr(alloc, pool, source, ws.cond)?;
                _.scanStmt(alloc, pool, source, ws.body)?;
            },
            .For => |fid| {
                const fs = pool.getForStmt(fid);
                if (fs.expr != NO_NODE) {
                    const is_range = switch (pool.getExpr(fs.expr)) {
                        .Range => true,
                        else => false,
                    };
                    if (!is_range) {
                        let is_native_slice = false;
                        switch (pool.getExpr(fs.expr)) {
                            .Member => |mid| {
                                const m = pool.getMemberExpr(mid);
                                is_native_slice = std.mem.eql(u8, pool.identText(source, m.prop), "items");
                            },
                            .Call => |c| {
                                if (c.callee != NO_NODE) {
                                    switch (pool.getExpr(c.callee)) {
                                        .Member => |mid| {
                                            const m = pool.getMemberExpr(mid);
                                            is_native_slice = std.mem.eql(u8, pool.identText(source, m.prop), "values");
                                        },
                                        else => {},
                                    }
                                }
                            },
                            else => {},
                        }
                        if (!is_native_slice) {
                            _.needs_iter_helpers = true;
                        }
                    }
                }
                _.scanPat(alloc, pool, source, fs.pat)?;
                _.scanExpr(alloc, pool, source, fs.expr)?;
                _.scanStmt(alloc, pool, source, fs.body)?;
            },
            .Match => |mid| {
                _.needs_result_error = true;
                _.needs_string_helpers = true;
                _.needs_equality = true;
                const m = pool.getMatchExpr(mid);
                _.scanExpr(alloc, pool, source, m.disc)?;
                const aids = pool.getIdSlice(m.arms);
                let ai: usize = 0;
                while (ai < aids.len) : (ai += 1) {
                    const arm = pool.getMatchArm(aids[ai]);
                    _.scanPat(alloc, pool, source, arm.pat)?;
                    if (arm.guard != NO_NODE) _.scanExpr(alloc, pool, source, arm.guard)?;
                    _.scanStmt(alloc, pool, source, arm.body)?;
                }
            },
            .TryCatch => |tcid| {
                _.needs_result_error = true;
                const tc = pool.getTryCatch(tcid);
                _.scanBlock(alloc, pool, source, tc.try_block)?;
                if (tc.catch_body != NO_NODE) _.scanStmt(alloc, pool, source, tc.catch_body)?;
            },
            .Return => |r| {
                if (r.arg != NO_NODE) _.scanExpr(alloc, pool, source, r.arg)?;
            },
            .Func => |fid| {
                const f = pool.getFunc(fid);
                const pids = pool.getIdSlice(f.params);
                let pi: usize = 0;
                while (pi < pids.len) : (pi += 1) {
                    _.scanType(alloc, pool, source, pool.getParam(pids[pi]).ty)?;
                }
                if (f.return_type != NO_NODE) _.scanType(alloc, pool, source, f.return_type)?;
                _.scanBlock(alloc, pool, source, f.body)?;
            },
            else => {},
        }
    }

    fn scanBlock(*_, alloc: std.mem.Allocator, pool: *AstPool, source: []const u8, b: BlockStmt): RaiiColError!void {
        const sids = pool.getIdSlice(b.body);
        let i: usize = 0;
        while (i < sids.len) : (i += 1) {
            _.scanStmt(alloc, pool, source, sids[i])?;
        }
    }

    fn scanPat(*_, alloc: std.mem.Allocator, pool: *AstPool, source: []const u8, pid: PatternId): RaiiColError!void {
        if (pid == NO_NODE) return;
        const p = pool.getPattern(pid);
        switch (p) {
            .Rest => {
                _.needs_unpack = true;
            },
            .Tuple => |items| {
                _.needs_unpack = true;
                const ids = pool.getIdSlice(items);
                let i: usize = 0;
                while (i < ids.len) : (i += 1) {
                    _.scanPat(alloc, pool, source, ids[i])?;
                }
            },
            .Enum => |epid| {
                _.needs_result_error = true;
                const ep = pool.getEnumPattern(epid);
                if (tp := ep.tuple_pats) {
                    _.needs_unpack = true;
                    const ids = pool.getIdSlice(tp);
                    let i: usize = 0;
                    while (i < ids.len) : (i += 1) {
                        _.scanPat(alloc, pool, source, ids[i])?;
                    }
                }
            },
            .Err => |inner| {
                _.scanPat(alloc, pool, source, inner)?;
            },
            .Or => |pats| {
                const ids = pool.getIdSlice(pats);
                let i: usize = 0;
                while (i < ids.len) : (i += 1) {
                    _.scanPat(alloc, pool, source, ids[i])?;
                }
            },
            .Binding => |bp| {
                _.scanPat(alloc, pool, source, bp.subpat)?;
            },
            .Expr => |eid| {
                _.needs_equality = true;
                _.scanExpr(alloc, pool, source, eid)?;
            },
            .Lit => {
                _.needs_equality = true;
            },
            else => {},
        }
    }

    fn scanType(*_, alloc: std.mem.Allocator, pool: *AstPool, source: []const u8, tid: TypeId): RaiiColError!void {
        if (tid == NO_NODE) return;
        const t = pool.getType(tid);
        switch (t) {
            .ResultType => {
                _.needs_result_error = true;
            },
            .Dict => {
                _.needs_collections = true;
            },
            .Map => {
                _.needs_collections = true;
            },
            .Set => {
                _.needs_collections = true;
            },
            .PID => {
                _.needs_actors = true;
            },
            .Conditional => |ct| {
                _.scanExpr(alloc, pool, source, ct.cond)?;
                _.scanType(alloc, pool, source, ct.then_ty)?;
                _.scanType(alloc, pool, source, ct.else_ty)?;
            },
            .Ref => |id| {
                const sym = pool.identText(source, id);
                if (std.mem.eql(u8, sym, "RegExp")) {
                    _.needs_regex = true;
                } else if (std.mem.eql(u8, sym, "Mutex")
                    || std.mem.eql(u8, sym, "RwLock")
                    || std.mem.eql(u8, sym, "Atomic")
                    || std.mem.startsWith(u8, sym, "Mutex<")
                    || std.mem.startsWith(u8, sym, "RwLock<")
                    || std.mem.startsWith(u8, sym, "Atomic<")
                    || std.mem.startsWith(u8, sym, "LockGuard")
                    || std.mem.startsWith(u8, sym, "ReadGuard")
                    || std.mem.startsWith(u8, sym, "WriteGuard")
                    || std.mem.eql(u8, sym, "CpBareMutex")
                    || std.mem.eql(u8, sym, "CpBareRwLock"))
                {
                    _.needs_sync = true;
                } else if (!_.is_lib_mode
                    && (std.mem.eql(u8, sym, "Task")
                        || std.mem.eql(u8, sym, "Message")
                        || std.mem.eql(u8, sym, "PID")
                        || std.mem.eql(u8, sym, "Agent")))
                {
                    _.needs_actors = true;
                } else if (std.mem.eql(u8, sym, "Error") || std.mem.eql(u8, sym, "CpResult")) {
                    _.needs_result_error = true;
                } else if (std.mem.eql(u8, sym, "JsonValue")
                    || std.mem.eql(u8, sym, "JsonField")
                    || std.mem.eql(u8, sym, "JsonTag"))
                {
                    _.needs_json = true;
                }
            },
            .Optional => |inner| {
                _.scanType(alloc, pool, source, inner)?;
            },
            .Array => |inner| {
                _.scanType(alloc, pool, source, inner)?;
            },
            .FixedArray => |fa| {
                _.scanType(alloc, pool, source, fa.elem)?;
            },
            .ManyRawPtr => |inner| {
                _.scanType(alloc, pool, source, inner)?;
            },
            .CPtr => |inner| {
                _.scanType(alloc, pool, source, inner)?;
            },
            .SentinelPtr => |sp| {
                _.scanType(alloc, pool, source, sp.inner)?;
            },
            .SentinelSlice => |ss| {
                _.scanType(alloc, pool, source, ss.inner)?;
            },
            .Tuple => |ts| {
                const ids = pool.getIdSlice(ts);
                let i: usize = 0;
                while (i < ids.len) : (i += 1) {
                    _.scanType(alloc, pool, source, ids[i])?;
                }
            },
            .Fn => |ft| {
                const pids = pool.getIdSlice(ft.params);
                let i: usize = 0;
                while (i < pids.len) : (i += 1) {
                    _.scanType(alloc, pool, source, pids[i])?;
                }
                _.scanType(alloc, pool, source, ft.ret)?;
            },
            else => {},
        }
    }

    fn scanExpr(*_, alloc: std.mem.Allocator, pool: *AstPool, source: []const u8, eid: ExprId): RaiiColError!void {
        if (eid == NO_NODE) return;
        const e = pool.getExpr(eid);
        switch (e) {
            .Ident => |id| {
                const sym = pool.identText(source, id);
                if (std.mem.eql(u8, sym, "RegExp")) {
                    _.needs_regex = true;
                } else if (std.mem.eql(u8, sym, "JSON")
                    || std.mem.eql(u8, sym, "JsonValue")
                    || std.mem.eql(u8, sym, "JsonParser"))
                {
                    _.needs_json = true;
                } else if (std.mem.eql(u8, sym, "Mutex")
                    || std.mem.eql(u8, sym, "RwLock")
                    || std.mem.eql(u8, sym, "Atomic"))
                {
                    _.needs_sync = true;
                } else if (!_.is_lib_mode
                    && (std.mem.eql(u8, sym, "Task")
                        || std.mem.eql(u8, sym, "Message")
                        || std.mem.eql(u8, sym, "PID")
                        || std.mem.eql(u8, sym, "Agent")))
                {
                    _.needs_actors = true;
                } else if (std.mem.eql(u8, sym, "TypeInfo")
                    || std.mem.eql(u8, sym, "FieldInfo")
                    || std.mem.eql(u8, sym, "MethodInfo"))
                {
                    _.needs_reflection = true;
                } else if (std.mem.eql(u8, sym, "Error") || std.mem.eql(u8, sym, "CpResult")) {
                    _.needs_result_error = true;
                }
            },
            .Dict => {
                _.needs_collections = true;
            },
            .Spawn => {
                _.needs_actors = true;
            },
            .Receive => {
                _.needs_actors = true;
            },
            .ReflectType => {
                _.needs_reflection = true;
            },
            .ReflectOf => {
                _.needs_reflection = true;
            },
            .If => |ifid| {
                const iexpr = pool.getIfExpr(ifid);
                _.scanExpr(alloc, pool, source, iexpr.cond)?;
                _.scanExpr(alloc, pool, source, iexpr.cons)?;
                if (iexpr.alt != NO_NODE) _.scanExpr(alloc, pool, source, iexpr.alt)?;
            },
            .QuestionFallback => |qf| {
                if (!_.is_lib_mode) _.needs_result_error = true;
                _.scanExpr(alloc, pool, source, qf.expr)?;
                _.scanExpr(alloc, pool, source, qf.fallback)?;
            },
            .NullCoalesce => |nc| {
                if (!_.is_lib_mode) _.needs_null_coalesce = true;
                _.scanExpr(alloc, pool, source, nc.left)?;
                _.scanExpr(alloc, pool, source, nc.right)?;
            },
            .Question => |q| {
                _.needs_result_error = true;
                _.scanExpr(alloc, pool, source, q)?;
            },
            .Catch => |cid| {
                _.needs_result_error = true;
                const ce = pool.getCatchExpr(cid);
                _.scanExpr(alloc, pool, source, ce.expr)?;
                _.scanStmt(alloc, pool, source, ce.body)?;
            },
            .ErrWrap => |inner| {
                _.needs_result_error = true;
                _.scanExpr(alloc, pool, source, inner)?;
            },
            .Template => |tid| {
                _.needs_fmt = true;
                const t = pool.getTemplate(tid);
                const eids = pool.getIdSlice(t.expressions);
                let i: usize = 0;
                while (i < eids.len) : (i += 1) {
                    _.scanExpr(alloc, pool, source, eids[i])?;
                }
            },
            .Bin => |b0| {
                let cur_id = eid;
                while (cur_id != NO_NODE) {
                    switch (pool.getExpr(cur_id)) {
                        .Bin => |b| {
                            switch (b.op) {
                                .Eq, .NotEq => {
                                    if (!_.is_lib_mode) {
                                        const simple_cmp = isSimpleEqOperand(pool, b.left) || isSimpleEqOperand(pool, b.right);
                                        if (!simple_cmp) _.needs_equality = true;
                                    }
                                },
                                .Add => { if (!_.is_lib_mode) _.needs_add = true; },
                                .Lt, .Gt, .LtEq, .GtEq => { if (!_.is_lib_mode) _.needs_comparison = true; },
                                .Shl, .Shr => { _.needs_shift = true; },
                                .Assign => {
                                    if (b.left != NO_NODE) {
                                        switch (pool.getExpr(b.left)) {
                                            .Index => { _.needs_cast_int = true; },
                                            else => {},
                                        }
                                    }
                                },
                                else => {},
                            }
                            _.scanExpr(alloc, pool, source, b.right)?;
                            cur_id = b.left;
                        },
                        else => {
                            _.scanExpr(alloc, pool, source, cur_id)?;
                            break;
                        },
                    }
                }
                * = b0;
            },
            .New => |c| {
                if (c.callee != NO_NODE) {
                    switch (pool.getExpr(c.callee)) {
                        .Ident => |id| {
                            const sym = pool.identText(source, id);
                            if (std.mem.eql(u8, sym, "Map")
                                || std.mem.eql(u8, sym, "Dict")
                                || std.mem.eql(u8, sym, "Set"))
                            {
                                _.needs_collections = true;
                            }
                        },
                        else => {},
                    }
                }
                _.scanExpr(alloc, pool, source, c.callee)?;
                const aids = pool.getIdSlice(c.args);
                let i: usize = 0;
                while (i < aids.len) : (i += 1) {
                    _.scanExpr(alloc, pool, source, aids[i])?;
                }
            },
            .Call => |c| {
                const aids = pool.getIdSlice(c.args);
                if (c.callee != NO_NODE) {
                    switch (pool.getExpr(c.callee)) {
                        .Ident => |id| {
                            const sym = pool.identText(source, id);
                            if (std.mem.eql(u8, sym, "test") && (aids.len == 2 || aids.len == 3)) {
                                _.needs_cap_test = true;
                                _.needs_actors = true;
                            }
                            if (std.mem.eql(u8, sym, "expect_eq") || std.mem.eql(u8, sym, "@expect_eq")) {
                                _.needs_cap_test = true;
                                _.needs_equality = true;
                            }
                            if (std.mem.eql(u8, sym, "@not") && !_.is_lib_mode) {
                                _.needs_not = true;
                            }
                            if ((std.mem.eql(u8, sym, "string") || std.mem.eql(u8, sym, "String")) && aids.len == 1) {
                                _.needs_fmt = true;
                                _.needs_string_helpers = true;
                            }
                            if (isIntCastName(sym) || isZigArbitraryIntTypeName(sym)) {
                                _.needs_cast_int = true;
                            } else if (isFloatCastName(sym)) {
                                _.needs_cast_float = true;
                            }
                        },
                        .Member => |mid| {
                            const m = pool.getMemberExpr(mid);
                            const prop = pool.identText(source, m.prop);
                            if (m.obj != NO_NODE) {
                                switch (pool.getExpr(m.obj)) {
                                    .Ident => |oid| {
                                        const osym = pool.identText(source, oid);
                                        if (std.mem.eql(u8, osym, "spawn") && std.mem.eql(u8, prop, "cpu")) {
                                            _.needs_actors = true;
                                        }
                                        if (std.mem.eql(u8, osym, "Math") && std.mem.eql(u8, prop, "random")) {
                                            _.needs_math_random = true;
                                        }
                                        if ((std.mem.eql(u8, osym, "string") || std.mem.eql(u8, osym, "String"))
                                            && std.mem.eql(u8, prop, "from"))
                                        {
                                            _.needs_fmt = true;
                                            _.needs_string_helpers = true;
                                        }
                                    },
                                    else => {},
                                }
                            }
                            if (std.mem.eql(u8, prop, "toString") && aids.len == 0) {
                                _.needs_fmt = true;
                                _.needs_string_helpers = true;
                            }
                            if (std.mem.eql(u8, prop, "push") || std.mem.eql(u8, prop, "pop")) {
                                _.needs_array_helpers = true;
                            } else if (std.mem.eql(u8, prop, "includes")) {
                                _.needs_index_helpers = true;
                            } else if ((std.mem.eql(u8, prop, "indexOf") || std.mem.eql(u8, prop, "lastIndexOf"))
                                && aids.len == 1)
                            {
                                _.needs_index_helpers = true;
                            } else if ((std.mem.eql(u8, prop, "slice") || std.mem.eql(u8, prop, "substring"))
                                && aids.len > 0)
                            {
                                _.needs_iter_helpers = true;
                            } else if (std.mem.eql(u8, prop, "split") && aids.len == 1) {
                                const is_non_int_lit = isNonIntLit(pool, aids[0]);
                                let is_static_type_recv = false;
                                if (m.obj != NO_NODE) {
                                    switch (pool.getExpr(m.obj)) {
                                        .Ident => |oid| {
                                            const osym = pool.identText(source, oid);
                                            if (osym.len > 0 && osym[0] >= 'A' && osym[0] <= 'Z') {
                                                is_static_type_recv = true;
                                            }
                                        },
                                        else => {},
                                    }
                                }
                                if (!is_non_int_lit && !is_static_type_recv) {
                                    _.needs_split_at_mut = true;
                                }
                            } else if (std.mem.eql(u8, prop, "withLock")
                                || std.mem.eql(u8, prop, "withRead")
                                || std.mem.eql(u8, prop, "withWrite"))
                            {
                                _.needs_sync = true;
                            }
                        },
                        else => {},
                    }
                }
                _.scanExpr(alloc, pool, source, c.callee)?;
                let i: usize = 0;
                while (i < aids.len) : (i += 1) {
                    _.scanExpr(alloc, pool, source, aids[i])?;
                }
            },
            .Builtin => |b| {
                const bname = pool.strSlice(source, b.name);
                if (std.mem.eql(u8, bname, "@hash")
                    || std.mem.eql(u8, bname, "@hash_raw")
                    || std.mem.eql(u8, bname, "@cp_default")
                    || std.mem.eql(u8, bname, "@cp_default_raw")
                    || std.mem.eql(u8, bname, "@cp_default_field"))
                {
                    _.needs_hash = true;
                } else if (std.mem.eql(u8, bname, "@eql") || std.mem.eql(u8, bname, "@eql_raw")) {
                    _.needs_equality = true;
                } else if (std.mem.eql(u8, bname, "@cmp") || std.mem.eql(u8, bname, "@cmp_raw")) {
                    _.needs_comparison = true;
                } else if (std.mem.eql(u8, bname, "@dot") || std.mem.eql(u8, bname, "@l2sq")) {
                    _.needs_simd_math = true;
                } else if (std.mem.eql(u8, bname, "@splitAtMut")) {
                    _.needs_split_at_mut = true;
                } else if (std.mem.eql(u8, bname, "@not") && !_.is_lib_mode) {
                    _.needs_not = true;
                } else if (isActorBuiltin(bname)) {
                    _.needs_actors = true;
                }
                const aids = pool.getIdSlice(b.args);
                let i: usize = 0;
                while (i < aids.len) : (i += 1) {
                    _.scanExpr(alloc, pool, source, aids[i])?;
                }
            },
            .OptCall => |c| {
                _.needs_opt_chaining = true;
                _.scanExpr(alloc, pool, source, c.callee)?;
                const aids = pool.getIdSlice(c.args);
                let i: usize = 0;
                while (i < aids.len) : (i += 1) {
                    _.scanExpr(alloc, pool, source, aids[i])?;
                }
            },
            .Member => |mid| {
                _.scanExpr(alloc, pool, source, pool.getMemberExpr(mid).obj)?;
            },
            .OptMember => |mid| {
                _.needs_opt_chaining = true;
                _.scanExpr(alloc, pool, source, pool.getMemberExpr(mid).obj)?;
            },
            .Slice => |s| {
                _.scanExpr(alloc, pool, source, s.obj)?;
                if (s.start != NO_NODE) _.scanExpr(alloc, pool, source, s.start)?;
                if (s.end != NO_NODE) _.scanExpr(alloc, pool, source, s.end)?;
                if (s.sentinel != NO_NODE) _.scanExpr(alloc, pool, source, s.sentinel)?;
            },
            .Index => |idx| {
                _.scanExpr(alloc, pool, source, idx.obj)?;
                _.scanExpr(alloc, pool, source, idx.index)?;
            },
            .Array => |items| {
                if (!_.is_lib_mode) _.needs_array_helpers = true;
                const ids = pool.getIdSlice(items);
                let i: usize = 0;
                while (i < ids.len) : (i += 1) {
                    _.scanExpr(alloc, pool, source, ids[i])?;
                }
            },
            .ArrayRepeat => |ar| {
                _.scanExpr(alloc, pool, source, ar.val)?;
                _.scanExpr(alloc, pool, source, ar.count)?;
            },
            .Object => |fields| {
                const fids = pool.getIdSlice(fields);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) {
                    _.scanExpr(alloc, pool, source, pool.getObjectField(fids[i]).val)?;
                }
            },
            .EnumInit => |eiid| {
                const ei = pool.getEnumInit(eiid);
                if (fr := ei.fields) {
                    const fids = pool.getIdSlice(fr);
                    let i: usize = 0;
                    while (i < fids.len) : (i += 1) {
                        _.scanExpr(alloc, pool, source, pool.getEnumInitField(fids[i]).val)?;
                    }
                }
                if (tr := ei.tuple_args) {
                    const aids = pool.getIdSlice(tr);
                    let i: usize = 0;
                    while (i < aids.len) : (i += 1) {
                        _.scanExpr(alloc, pool, source, aids[i])?;
                    }
                }
            },
            .Match => |mid| {
                _.needs_result_error = true;
                _.needs_string_helpers = true;
                _.needs_equality = true;
                const m = pool.getMatchExpr(mid);
                _.scanExpr(alloc, pool, source, m.disc)?;
                const aids = pool.getIdSlice(m.arms);
                let i: usize = 0;
                while (i < aids.len) : (i += 1) {
                    const arm = pool.getMatchArm(aids[i]);
                    _.scanPat(alloc, pool, source, arm.pat)?;
                    if (arm.guard != NO_NODE) _.scanExpr(alloc, pool, source, arm.guard)?;
                    _.scanStmt(alloc, pool, source, arm.body)?;
                }
            },
            .Cast => |ce| {
                _.needs_cast_int = true;
                _.needs_cast_float = true;
                _.scanExpr(alloc, pool, source, ce.expr)?;
                _.scanType(alloc, pool, source, ce.target_ty)?;
            },
            .Borrow => |b| {
                _.scanExpr(alloc, pool, source, b.expr)?;
            },
            .Move => |inner| {
                _.scanExpr(alloc, pool, source, inner)?;
            },
            .Await => |inner| {
                _.scanExpr(alloc, pool, source, inner)?;
            },
            .Unwrap => |inner| {
                _.scanExpr(alloc, pool, source, inner)?;
            },
            .Deref => |inner| {
                _.scanExpr(alloc, pool, source, inner)?;
            },
            .BitNot => |inner| {
                _.scanExpr(alloc, pool, source, inner)?;
            },
            .Neg => |inner| {
                _.scanExpr(alloc, pool, source, inner)?;
            },
            .ComptimeExpr => |inner| {
                _.scanExpr(alloc, pool, source, inner)?;
            },
            .BoxNew => |inner| {
                _.scanExpr(alloc, pool, source, inner)?;
            },
            .Arrow => |aid| {
                _.needs_actors = true;
                const arr = pool.getArrowExpr(aid);
                switch (arr.body) {
                    .Expr => |ex| {
                        _.scanExpr(alloc, pool, source, ex)?;
                    },
                    .Block => |b| {
                        _.scanBlock(alloc, pool, source, b)?;
                    },
                }
            },
            .Unsafe => |b| {
                _.scanBlock(alloc, pool, source, b)?;
            },
            .Comptime => |b| {
                _.scanBlock(alloc, pool, source, b)?;
            },
            .Arena => |b| {
                _.scanBlock(alloc, pool, source, b)?;
            },
            .LabeledBlock => |lbid| {
                _.scanBlock(alloc, pool, source, pool.getLabeledBlock(lbid).block)?;
            },
            .While => |we| {
                const ws = pool.getWhileStmt(we.stmt);
                _.scanExpr(alloc, pool, source, ws.cond)?;
                if (ws.continue_expr != NO_NODE) _.scanExpr(alloc, pool, source, ws.continue_expr)?;
                _.scanStmt(alloc, pool, source, ws.body)?;
                if (we.else_expr != NO_NODE) _.scanExpr(alloc, pool, source, we.else_expr)?;
            },
            .LabeledBreak => |lbid| {
                const lb = pool.getLabeledBreak(lbid);
                if (lb.value != NO_NODE) _.scanExpr(alloc, pool, source, lb.value)?;
            },
            .Zig => |z| {
                const code = pool.strSlice(source, z.code);
                _.scanAnonStructInZig(alloc, code)?;
            },
            else => {},
        }
    }

    fn scanAnonStructInZig(*_, alloc: std.mem.Allocator, code: []const u8): RaiiColError!void {
        const trimmed = std.mem.trim(u8, code, " \t\r\n");
        let layout_prefix: []const u8 = "";
        let rest = trimmed;
        if (std.mem.startsWith(u8, trimmed, "packed") && trimmed.len > 6 && isAsciiWs(trimmed[6])) {
            layout_prefix = "@packed ";
            rest = std.mem.trimStart(u8, trimmed[6..], " \t\r\n");
        } else if (std.mem.startsWith(u8, trimmed, "extern") && trimmed.len > 6 && isAsciiWs(trimmed[6])) {
            layout_prefix = "@c ";
            rest = std.mem.trimStart(u8, trimmed[6..], " \t\r\n");
        }
        const is_struct = std.mem.startsWith(u8, rest, "struct")
            && rest.len > 6
            && (isAsciiWs(rest[6]) || rest[6] == '{' || rest[6] == '(');
        const is_union = std.mem.startsWith(u8, rest, "union")
            && rest.len > 5
            && (isAsciiWs(rest[5]) || rest[5] == '{' || rest[5] == '(');
        if (!is_struct && !is_union) return;
        const brace_opt = std.mem.indexOfScalar(u8, rest, '{');
        if (brace_idx := brace_opt) {
            let wrapped = OwnedBytes.init(alloc);
            wrapped.appendSlice(layout_prefix)?;
            wrapped.appendSlice(std.mem.trimEnd(u8, rest[0..brace_idx], " \t\r\n"))?;
            wrapped.appendSlice(" __CpAnonStruct__ ")?;
            wrapped.appendSlice(rest[brace_idx..])?;
            const w_src = wrapped.asSlice();
            const lex_out = tokenize(alloc, w_src)?;
            let sub_pool = AstPool.init(alloc);
            let sub_diags = DiagnosticBag.init(alloc);
            let parser = Parser.init(
                alloc,
                w_src,
                lex_out.tokens.asSlice(),
                lex_out.string_pool.asSlice(),
                &sub_pool,
                &sub_diags,
                activeLimits(),
            );
            const mod = parseModuleWithRecovery(&parser)?;
            if (!sub_diags.hasErrors()) {
                const body_ids = sub_pool.getIdSlice(mod.body);
                if (body_ids.len > 0) {
                    switch (sub_pool.getItem(body_ids[0])) {
                        .Decl => |did| {
                            _.scanDecl(alloc, &sub_pool, w_src, did)?;
                        },
                        else => {},
                    }
                }
            }
        }
    }
}

fn isSyncSym(sym: []const u8): bool {
    return std.mem.eql(u8, sym, "Mutex") || std.mem.eql(u8, sym, "RwLock") || std.mem.eql(u8, sym, "Atomic");
}

fn isJsonSym(sym: []const u8): bool {
    return std.mem.eql(u8, sym, "JSON") || std.mem.eql(u8, sym, "JsonValue")
        || std.mem.eql(u8, sym, "JsonParser") || std.mem.eql(u8, sym, "JsonTag");
}

fn isPtrSpecSym(sym: []const u8): bool {
    return std.mem.eql(u8, sym, "Shared") || std.mem.eql(u8, sym, "AtomicShared")
        || std.mem.eql(u8, sym, "Cow") || std.mem.eql(u8, sym, "CowSlice")
        || std.mem.eql(u8, sym, "Owned") || std.mem.eql(u8, sym, "TaggedPointer");
}

fn isAsciiWs(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r';
}

fn declIdentName(pool: *AstPool, source: []const u8, did: DeclId): ([]const u8)? {
    switch (pool.getDecl(did)) {
        .TypeAlias => |id| return pool.identText(source, pool.getTypeAlias(id).ident),
        .Class => |id| return pool.identText(source, pool.getClass(id).ident),
        .Enum => |id| return pool.identText(source, pool.getEnum(id).ident),
        .Trait => |id| return pool.identText(source, pool.getTrait(id).ident),
        .ErrorSet => |id| return pool.identText(source, pool.getErrorSet(id).ident),
        .Func => |id| return pool.identText(source, pool.getFunc(id).ident),
        else => return null,
    }
}

fn isSimpleEqOperand(pool: *AstPool, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    switch (pool.getExpr(eid)) {
        .Lit => |l| {
            switch (l) {
                .Int, .Float, .Null, .Bool => return true,
                else => return false,
            }
        },
        .EnumInit => return true,
        else => return false,
    }
}

fn isNonIntLit(pool: *AstPool, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    switch (pool.getExpr(eid)) {
        .Lit => |l| {
            switch (l) {
                .Str, .Float, .Bool, .Null => return true,
                else => return false,
            }
        },
        else => return false,
    }
}

fn isIntCastName(sym: []const u8): bool {
    const names: [12]([]const u8) = [
        "u8", "i8", "u16", "i16", "u32", "i32",
        "u64", "i64", "u128", "i128", "usize", "isize",
    ];
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        if (std.mem.eql(u8, sym, names[i])) return true;
    }
    return false;
}

fn isFloatCastName(sym: []const u8): bool {
    return std.mem.eql(u8, sym, "f16")
        || std.mem.eql(u8, sym, "f32")
        || std.mem.eql(u8, sym, "f64")
        || std.mem.eql(u8, sym, "f80")
        || std.mem.eql(u8, sym, "f128");
}

fn isActorBuiltin(bname: []const u8): bool {
    return std.mem.eql(u8, bname, "@net_listen")
        || std.mem.eql(u8, bname, "@net_accept_async")
        || std.mem.eql(u8, bname, "@net_read_async")
        || std.mem.eql(u8, bname, "@net_write_async")
        || std.mem.eql(u8, bname, "@create_pending_task")
        || std.mem.eql(u8, bname, "@complete_task")
        || std.mem.eql(u8, bname, "@task_spawn")
        || std.mem.eql(u8, bname, "@task_spawn_cpu")
        || std.mem.eql(u8, bname, "@task_join");
}

// ============================================================================
// Zig 0.17 Std Prelude & Core Early Runtime Helpers
// ============================================================================

/// Emits the Zig 0.17 module header: `std` import, `cp_build_profile`, `cp_workers`,
/// and optional BEAM/Nest runtime prelude hooks.
pub fn emitStdPrelude(
    out: *OwnedBytes,
    is_lib_mode: bool,
    is_beam_mode: bool,
    build_profile: []const u8,
    workers_spec: []const u8,
): RaiiColError!void {
    out.appendSlice("const std = @import(\"std\");\n")?;
    out.appendSlice("const builtin = @import(\"builtin\");\n")?;

    const profile_str = if (build_profile.len == 0) "full" else build_profile;
    out.appendSlice("pub const cp_build_profile: []const u8 = \"")?;
    appendEscapedZigString(out, profile_str)?;
    out.appendSlice("\";\n")?;

    const w_str = if (workers_spec.len == 0) "auto" else workers_spec;
    out.appendSlice("pub const cp_workers: []const u8 = \"")?;
    appendEscapedZigString(out, w_str)?;
    out.appendSlice("\";\n")?;

    if (is_beam_mode) {
        out.appendSlice("pub const cp_is_beam_mode: bool = true;\n")?;
        out.appendSlice("pub const cp_beam_hook = struct {\n")?;
        out.appendSlice("    pub fn yield() void {}\n")?;
        out.appendSlice("};\n")?;
    } else if (!is_lib_mode) {
        out.appendSlice("pub const cp_is_beam_mode: bool = false;\n")?;
    }
}

/// Emits early Zig runtime helpers controlled by `ModuleFeatures`:
/// `CpResult`, `__CpErr`, `CpOptType`/`cp_opt_*`, `cp_cast_int`, `cp_cast_float`,
/// `cp_str_eql`, `cp_print`, `cp_panic`, and `cp_slice_contains`.
pub fn emitEarlyPreludes(
    out: *OwnedBytes,
    features: ModuleFeatures,
    has_top_err_decl: bool,
    has_top_error_decl: bool,
): RaiiColError!void {
    out.appendSlice(
        "fn cp_drop(__cp_v: anytype) void { const __T = @TypeOf(__cp_v); if (comptime @typeInfo(__T) == .optional) { if (__cp_v) |__cp_ov| { const __OT = @TypeOf(__cp_ov); if (comptime @typeInfo(__OT) == .pointer and @typeInfo(__OT).pointer.size == .one and !@typeInfo(__OT).pointer.is_const) { const __OC = @typeInfo(__OT).pointer.child; if (comptime @typeInfo(__OC) == .@\"struct\" and @hasDecl(__OC, \"__cp_deinit\")) __cp_ov.__cp_deinit(); } else if (comptime @typeInfo(__OT) == .@\"struct\" and @hasDecl(__OT, \"__cp_deinit\")) { var __dv = __cp_ov; __dv.__cp_deinit(); } } } else if (comptime @typeInfo(__T) == .pointer and @typeInfo(__T).pointer.size == .one and !@typeInfo(__T).pointer.is_const) { const __CpC = @typeInfo(__T).pointer.child; if (comptime @typeInfo(__CpC) == .@\"struct\" and @hasDecl(__CpC, \"__cp_deinit\")) __cp_v.__cp_deinit(); } else if (comptime @typeInfo(__T) == .@\"struct\" and @hasDecl(__T, \"__cp_deinit\")) { var __dv = __cp_v; __dv.__cp_deinit(); } }\n" ++
        "fn cp_errdrop(__cp_v: anytype) void { const __T = @TypeOf(__cp_v); if (comptime @typeInfo(__T) == .optional) { if (__cp_v) |__cp_ov| { const __OT = @TypeOf(__cp_ov); if (comptime @typeInfo(__OT) == .pointer and @typeInfo(__OT).pointer.size == .one and !@typeInfo(__OT).pointer.is_const) { const __OC = @typeInfo(__OT).pointer.child; if (comptime @typeInfo(__OC) == .@\"struct\" and @hasDecl(__OC, \"__cp_errdeinit\")) __cp_ov.__cp_errdeinit(); } else if (comptime @typeInfo(__OT) == .@\"struct\" and @hasDecl(__OT, \"__cp_errdeinit\")) { var __dv = __cp_ov; __dv.__cp_errdeinit(); } } } else if (comptime @typeInfo(__T) == .pointer and @typeInfo(__T).pointer.size == .one and !@typeInfo(__T).pointer.is_const) { const __CpC = @typeInfo(__T).pointer.child; if (comptime @typeInfo(__CpC) == .@\"struct\" and @hasDecl(__CpC, \"__cp_errdeinit\")) __cp_v.__cp_errdeinit(); } else if (comptime @typeInfo(__T) == .@\"struct\" and @hasDecl(__T, \"__cp_errdeinit\")) { var __dv = __cp_v; __dv.__cp_errdeinit(); } }\n"
    )?;
    if (features.needs_result_error) {
        out.appendSlice(
            "pub fn CpResult(comptime __T: type, comptime __E: type) type {\n" ++
            "    return union(enum) { ok: __T, err: __E, pub const __IS_CP_RESULT = true; };\n" ++
            "}\n" ++
            "const __CpErr = struct {\n" ++
            "    code: i32 = 0,\n" ++
            "    msg: []const u8 = \"\",\n" ++
            "    cause: ?*const anyopaque = null,\n" ++
            "    cause_type_id: u64 = 0,\n" ++
            "    pub const __TYPE_ID: u64 = 0xEE00_0000_0000_0001;\n" ++
            "    pub fn init(__cp_code: i32, __cp_msg: []const u8) __CpErr { return __CpErr{ .code = __cp_code, .msg = __cp_msg }; }\n" ++
            "};\n"
        )?;
        if (!has_top_err_decl) {
            out.appendSlice("pub const Err = __CpErr;\n")?;
        }
        if (!has_top_error_decl) {
            out.appendSlice("pub const Error = __CpErr;\n")?;
        }
        out.appendSlice(
            "fn is_cp_result(comptime __T: type) bool {\n" ++
            "    return @typeInfo(__T) == .@\"union\" and @hasDecl(__T, \"__IS_CP_RESULT\");\n" ++
            "}\n"
        )?;
    }

    if (features.needs_opt_chaining) {
        out.appendSlice(
            "fn CpOptType(comptime __T: type) type { if (@typeInfo(__T) == .optional) return __T; return ?__T; }\n" ++
            "fn CpUnwrapOpt(comptime __T: type) type { if (@typeInfo(__T) == .optional) return @typeInfo(__T).optional.child; return __T; }\n" ++
            "fn cp_opt_is_null(v: anytype) bool { const __T = @TypeOf(v); if (comptime @typeInfo(__T) == .optional) return v == null; return false; }\n" ++
            "fn cp_opt_unwrap(v: anytype) CpUnwrapOpt(@TypeOf(v)) { const __T = @TypeOf(v); if (comptime @typeInfo(__T) == .optional) { return v.?; } else { return v; } }\n"
        )?;
    }

    if (features.needs_cast_int) {
        out.appendSlice(
            "fn cp_cast_int(comptime Dest: type, val: anytype) Dest { " ++
            "const Src = @TypeOf(val); " ++
            "if (comptime Src == Dest) return val; " ++
            "if (comptime Src == comptime_int) { " ++
            "if (comptime @typeInfo(Dest).int.signedness == .unsigned and val < 0) " ++
            "return @as(Dest, @truncate(@as(u128, @bitCast(@as(i128, val))))) " ++
            "else return @as(Dest, @truncate(val)); } " ++
            "if (comptime @typeInfo(Src) == .float or @typeInfo(Src) == .comptime_float) " ++
            "return @as(Dest, @intFromFloat(val)); " ++
            "if (comptime @typeInfo(Src) == .@\"enum\") return cp_cast_int(Dest, @intFromEnum(val)); " ++
            "if (comptime @typeInfo(Src) == .pointer and @typeInfo(Src).pointer.size != .slice) return cp_cast_int(Dest, @intFromPtr(val)); " ++
            "if (comptime Src == bool) return @as(Dest, @intFromBool(val)); " ++
            "const src_bits = @typeInfo(Src).int.bits; " ++
            "const dest_bits = @typeInfo(Dest).int.bits; " ++
            "if (comptime @typeInfo(Src).int.signedness == @typeInfo(Dest).int.signedness) { " ++
            "if (comptime dest_bits >= src_bits) return @as(Dest, val) else return @truncate(val); } " ++
            "if (comptime @typeInfo(Src).int.signedness == .signed) { " ++
            "const s: i128 = if (comptime 128 >= src_bits) @as(i128, val) else @truncate(val); " ++
            "const u: u128 = @bitCast(s); " ++
            "if (comptime dest_bits >= 128) return @as(Dest, u) else return @truncate(u); } " ++
            "else { " ++
            "const u: u128 = if (comptime 128 >= src_bits) @as(u128, val) else @truncate(val); " ++
            "const s: i128 = @bitCast(u); " ++
            "if (comptime dest_bits >= 128) return @as(Dest, s) else return @truncate(s); } }\n"
        )?;
    }

    if (features.needs_cast_float) {
        out.appendSlice(
            "fn cp_cast_float(comptime Dest: type, val: anytype) Dest { " ++
            "const Src = @TypeOf(val); " ++
            "if (comptime Src == Dest) return val; " ++
            "return switch (comptime @typeInfo(Src)) { " ++
            ".int, .comptime_int => @as(Dest, @floatFromInt(val)), " ++
            ".float, .comptime_float => @as(Dest, @floatCast(val)), " ++
            "else => @as(Dest, @floatCast(val)) }; }\n"
        )?;
    }

    if (features.needs_string_helpers || features.needs_equality) {
        out.appendSlice(
            "fn cp_str_eql(a: []const u8, b: []const u8) bool { return std.mem.eql(u8, a, b); }\n"
        )?;
    }

    if (features.needs_index_helpers) {
        out.appendSlice(
            "fn cp_slice_contains(comptime T: type, slice: []const T, needle: T) bool {\n" ++
            "    for (slice) |item| {\n" ++
            "        if (comptime T == []const u8) {\n" ++
            "            if (std.mem.eql(u8, item, needle)) return true;\n" ++
            "        } else {\n" ++
            "            if (item == needle) return true;\n" ++
            "        }\n" ++
            "    }\n" ++
            "    return false;\n" ++
            "}\n"
        )?;
    }

    if (!features.is_lib_mode) {
        out.appendSlice(
            "fn cp_print(comptime fmt: []const u8, args: anytype) void { std.debug.print(fmt, args); }\n" ++
            "fn cp_panic(msg: []const u8) noreturn { @panic(msg); }\n"
        )?;
    }
}
