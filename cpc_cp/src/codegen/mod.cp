// cpc_cp/src/codegen/mod.cp
// Top-level CP -> Zig module codegen orchestrator (`cpc/src/codegen/mod.rs` 1:1).
// Exports exact cross-module contract signature:
//   - emitModule(cg: *Codegen, module: Module): RaiiColError!OwnedBytes
// Orchestrates: prelude -> imports -> exports -> decls (`emitFunction`, `emitClassDecl`,
// `emitEnumDecl`, `emitErrorSetDecl`, `emitTraitDecl`, `emitImplDecl`, `emitTypeAlias`,
// `emitCfgIf`, `emitFuzz`, top-level `var`/`const`) -> lambdas -> reflection -> runtime/main/fuzz.

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    IdRange, Ident, Module, ModuleItem, Decl, FuncId, VarDeclId, VarDeclKind,
    Function, BlockStmt, TypeAliasDecl, CfgIfDeclId, TypeId, TypeNode,
    Expr, Lit,
} from "../ast.cp";
import { isCapHubSource } from "../resolver.cp";
import { ModuleFeatures, emitEarlyPreludes } from "./prelude.cp";
import { Codegen } from "./state.cp";
import { escapeZigIdent, isAllCapsConstIdent, lowerStructBody } from "./zig_escape.cp";
import {
    checkTypeValidityAndCollectErrors, scanStmtTypes, fixedOrVecElemType,
} from "./types_meta.cp";
import { mapTypeToOwned } from "./types_map.cp";
import { inferCpType } from "./types_infer.cp";
import { emitExprToOwned } from "./expr/mod.cp";
import { isVoidValueZigMapType, isVoidValueZigMapInit } from "./expr/call_spawn.cp";
import { isTypeExpr } from "./expr/error_flow.cp";
import { isTypeNamespaceExpr } from "./stmt_var.cp";
import { emitStmt } from "./stmt.cp";
import { isCAbiType, isBuiltinRuntimeStubFn, emitFuzzDecl } from "./actor_cps.cp";
import { emitEnumDecl, emitErrorSetDecl, emitInterfaceDecl } from "./decl_enum.cp";
import {
    emitFunction, emitClassDecl, emitTraitDecl, emitImplDecl, emitReflectionTables,
} from "./decl_class.cp";
import { emitRuntimePreludes } from "./runtime_emit.cp";
import {
    emitCStdlibBridge, emitAnonAndUnionErrorSets, emitModularRuntimeAliases,
    emitBeamNifDispatcher, emitMainEntrypoint, emitFuzzEntrypoint,
} from "./runtime_entry.cp";

// ============================================================================
// Top-Level Module Emission (`emitModule`)
// ============================================================================

pub fn emitModule(cg: *Codegen, module: Module): RaiiColError!OwnedBytes {
    cg.emitted_extern_fns.clearRetainingCapacity();
    cg.emitted_top_consts.clearRetainingCapacity();

    if (!cg.modular_inc_hash.isEmpty()) {
        let hl = OwnedBytes.init(cg.alloc);
        hl.appendFmt("// @cp_inc_hash:{s}", .{cg.strSlice(cg.modular_inc_hash)})?;
        cg.writeln(hl.asSlice())?;
    }

    let features = ModuleFeatures.scan(cg.alloc, cg.pool, cg.source, module, cg.is_lib_mode)?;
    cg.has_imported_ptr = features.has_imported_ptr;

    const item_ids = cg.pool.getIdSlice(module.body);

    // 1. Synthesize implicit `main()` for script-style top-level executable statements
    let synth_main_fid: FuncId = NO_NODE;
    let has_explicit_main = false;
    let i: usize = 0;
    while (i < item_ids.len) : (i += 1) {
        switch (cg.pool.getItem(item_ids[i])) {
            .Decl => |did| {
                switch (cg.pool.getDecl(did)) {
                    .Func => |fid| {
                        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getFunc(fid).ident), "main")) {
                            has_explicit_main = true;
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
    }

    if (!cg.is_lib_mode && !cg.is_fuzz_mode && !cg.is_beam_mode
        && (!cg.modular_mode || cg.modular_is_entry) && !has_explicit_main)
    {
        let top_exec = ManagedVec<u32>.init(cg.alloc);
        i = 0;
        while (i < item_ids.len) : (i += 1) {
            switch (cg.pool.getItem(item_ids[i])) {
                .Stmt => |sid| {
                    let is_exec = switch (cg.pool.getStmt(sid)) {
                        .Var, .ComptimeBlock, .Fuzz, .Func => false,
                        .Expr => |eid| eid != NO_NODE && switch (cg.pool.getExpr(eid)) {
                            .Zig, .Lit => false,
                            else => true,
                        },
                        else => true,
                    };
                    if (is_exec) top_exec.push(sid)?;
                },
                else => {},
            }
        }
        if (top_exec.len > 0) {
            features.needs_actors = true;
            const body_r = cg.pool.pushIdList(top_exec.asSlice())?;
            const main_id = cg.pool.makeIdent(module.span, "main")?;
            synth_main_fid = cg.pool.pushFunc(Function{
                span: module.span,
                ident: main_id,
                generic_params: IdRange.empty(),
                params: IdRange.empty(),
                return_type: NO_NODE,
                body: BlockStmt{ span: module.span, body: body_r },
                is_async: false,
                is_static: false,
                is_unsafe: false,
                meta: IdRange.empty(),
                is_pub: true,
            })?;
            cg.registerFuncSig("main", synth_main_fid)?;
            cg.globals.put("main", 1)?;
        }
    }

    // 2. Collect modular local exports and package/link headers
    if (cg.modular_mode) {
        i = 0;
        while (i < item_ids.len) : (i += 1) {
            switch (cg.pool.getItem(item_ids[i])) {
                .Export => |eid| {
                    const exp = cg.pool.getExport(eid);
                    if (exp.source == null) {
                        const specs = cg.pool.getIdSlice(exp.specifiers);
                        let si: usize = 0;
                        while (si < specs.len) : (si += 1) {
                            const sp = cg.pool.getExportSpec(specs[si]);
                            const loc = cg.astIdentText(sp.local);
                            if (std.mem.eql(u8, loc, cg.astIdentText(sp.exported))) {
                                cg.modular_local_exports.put(loc, 1)?;
                            }
                        }
                    }
                },
                else => {},
            }
        }
    }

    if (!cg.single_file_cap_submod) {
        let ui: usize = 0;
        while (ui < cg.used_packages.len) : (ui += 1) {
            let pl = OwnedBytes.init(cg.alloc);
            pl.appendFmt("// @cap-used-pkg: {s}", .{cg.strSlice(cg.used_packages.items[ui])})?;
            cg.writeln(pl.asSlice())?;
        }
    }

    // 3. Register module declarations, worker metadata, C includes, and top-level vars
    cg.registerModuleDecls(module)?;
    collectExtraModuleMetadata(cg, item_ids)?;
    validateModuleTypesAndErrors(cg, item_ids)?;

    // 4. Emit header, std import, modular runtime / early preludes
    const has_top_string = ModuleFeatures.hasTopDecl(cg.alloc, cg.pool, cg.source, module, "string")?;
    const has_top_err = ModuleFeatures.hasTopDecl(cg.alloc, cg.pool, cg.source, module, "Err")?;
    const has_top_error = ModuleFeatures.hasTopDecl(cg.alloc, cg.pool, cg.source, module, "Error")?;
    const has_user_print = moduleHasUserPrintDecl(cg, item_ids);

    cg.writeln("// Generated by CP Compiler (RFC-002 Production SDK)")?;
    cg.writeln("const std = @import(\"std\");")?;
    if (!has_top_string) cg.writeln("const string = []const u8;")?;
    if (!cg.modular_runtime_import.isEmpty()) {
        const rt_path = cg.strSlice(cg.modular_runtime_import);
        if (std.mem.eql(u8, rt_path, "__cap_hub_rt")) {
            cg.writeln("const __cp_rt = __cap_hub_rt;")?;
        } else {
            let rl = OwnedBytes.init(cg.alloc);
            rl.appendFmt("const __cp_rt = @import(\"{s}\");", .{rt_path})?;
            cg.writeln(rl.asSlice())?;
        }
    }
    if (cg.is_beam_mode) cg.writeln("const beam = @import(\"beam.zig\");")?;
    emitCStdlibBridge(cg)?;
    cg.writeln("")?;

    let emitted_top = ManagedStringMap<u8>.init(cg.alloc);
    if (!cg.modular_mode) {
        let early = OwnedBytes.init(cg.alloc);
        emitEarlyPreludes(&early, features, has_top_err, has_top_error)?;
        cg.output.pushStr(early.asSlice())?;
    } else {
        emitModularRuntimeAliases(
            cg,
            features,
            module,
            &emitted_top,
            has_top_err,
            has_top_error,
            has_user_print,
            moduleDeclaresBuiltinStub(cg, item_ids, "print"),
            moduleDeclaresBuiltinStub(cg, item_ids, "spawn"),
            moduleDeclaresBuiltinStub(cg, item_ids, "join"),
            cg.class_defs.contains("PID"),
            cg.class_defs.contains("Message"),
        )?;
    }

    // 5. Top-level Zig escapes, extern vars, and comptime blocks
    emitTopLevelZigAndExterns(cg, item_ids)?;

    if (!cg.modular_mode) {
        emitRuntimePreludes(cg, features, has_user_print)?;
        if (features.needs_actors) {
            emitted_top.put("PID", 1)?;
            emitted_top.put("Message", 1)?;
        }
        if (!cg.cap_hub_prelude.isEmpty()) {
            cg.output.pushStr(cg.strSlice(cg.cap_hub_prelude))?;
            cg.output.pushByte('\n')?;
        }
    }

    // 6. Imports & Exports
    emitExportsAndImports(cg, cg.pool.getIdSlice(module.body), &emitted_top)?;

    // 7. Declarations in dependency order: Traits -> Enums/ErrorSets -> Interfaces -> Classes -> Impls -> TypeAliases -> CfgIf -> Top Vars -> Funcs/Fuzz
    emitAllModuleDecls(cg, module.body, synth_main_fid)?;

    // 8. Hoisted lambdas, anonymous object structs, reflection tables
    let li: usize = 0;
    while (li < cg.lambda_funcs.len) : (li += 1) {
        cg.output.pushStr(cg.strSlice(cg.lambda_funcs.items[li]))?;
        cg.output.pushByte('\n')?;
    }
    let ai: usize = 0;
    while (ai < cg.anon_obj_structs.len) : (ai += 1) {
        const ao = cg.anon_obj_structs.items[ai];
        let al = OwnedBytes.init(cg.alloc);
        al.appendFmt("pub const {s} = {s};", .{ cg.strSlice(ao.name), cg.strSlice(ao.body) })?;
        cg.writeln(al.asSlice())?;
    }
    if (features.needs_reflection) {
        emitReflectionTables(cg)?;
    }

    // 9. Runtime Entrypoints (BEAM NIF vs Native Main vs libFuzzer)
    if (cg.is_beam_mode) {
        emitBeamNifDispatcher(cg)?;
    } else {
        emitMainEntrypoint(cg, features)?;
    }
    emitFuzzEntrypoint(cg)?;

    return OwnedBytes.fromSlice(cg.alloc, cg.output.asSlice());
}

// ============================================================================
// Metadata Pre-Pass, Validation & Top-Level Helpers
// ============================================================================

fn collectExtraModuleMetadata(cg: *Codegen, item_ids: []const u32): RaiiColError!void {
    let i: usize = 0;
    while (i < item_ids.len) : (i += 1) {
        switch (cg.pool.getItem(item_ids[i])) {
            .Decl => |did| {
                switch (cg.pool.getDecl(did)) {
                    .Func => |fid| {
                        const f = cg.pool.getFunc(fid);
                        if (std.mem.eql(u8, cg.astIdentText(f.ident), "main")) {
                            const metas = cg.pool.getIdSlice(f.meta);
                            let mi: usize = 0;
                            while (mi < metas.len) : (mi += 1) {
                                const m = cg.pool.getMetaItem(metas[mi]);
                                const mn = cg.astIdentText(m.name);
                                if (std.mem.eql(u8, mn, "single_thread")) {
                                    cg.is_parallel_runtime = false;
                                    cg.resolved_workers_spec = cg.internStr("0")?;
                                } else if (std.mem.eql(u8, mn, "worker") || std.mem.eql(u8, mn, "parallel")) {
                                    cg.is_parallel_runtime = true;
                                    const margs = cg.pool.getIdSlice(m.args);
                                    if (margs.len > 0) {
                                        const ae = switch (cg.pool.getMetaArg(margs[0])) {
                                            .Positional => |e| e,
                                            .Named => |na| na.val,
                                        };
                                        if (spec := cg.parseWorkerMetaArg(ae)?) {
                                            cg.resolved_workers_spec = cg.internStr(spec.asSlice())?;
                                        }
                                    }
                                }
                            }
                        }
                    },
                    .Class => |cid| {
                        const cls = cg.pool.getClass(cid);
                        const impls = cg.pool.getIdSlice(cls.implements);
                        let ii: usize = 0;
                        while (ii < impls.len) : (ii += 1) {
                            if (std.mem.eql(u8, cg.astIdentText(cg.pool.getIdent(impls[ii])), "Agent")) {
                                cg.agent_classes.push(cid)?;
                                break;
                            }
                        }
                    },
                    .CInclude => |ci| {
                        const hdr = cg.astStrText(ci.header);
                        cg.c_includes.push(cg.internStr(hdr)?)?;
                        cg.globals.put("c", 1)?;
                        cg.value_classes.put("c", 1)?;
                    },
                    .ErrorSet => |esid| {
                        const es = cg.pool.getErrorSet(esid);
                        const ename = cg.astIdentText(es.ident);
                        if (!es.unions.isEmpty() || es.variants.isEmpty()) {
                            cg.open_error_sets.put(ename, 1)?;
                        }
                    },
                    else => {},
                }
            },
            .Stmt => |sid| {
                switch (cg.pool.getStmt(sid)) {
                    .Var => |vid| {
                        const v = cg.pool.getVarDecl(vid);
                        if (v.pat != NO_NODE) {
                            switch (cg.pool.getPattern(v.pat)) {
                                .Ident => |id| {
                                    const name_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(id))?;
                                    const name = name_buf.asSlice();
                                    cg.globals.put(name, 1)?;
                                    let gty = v.ty;
                                    if (gty == NO_NODE && v.init_expr != NO_NODE) {
                                        gty = inferCpType(cg, v.init_expr)?;
                                    }
                                    if (gty != NO_NODE) {
                                        cg.var_types.put(name, gty)?;
                                        cg.global_var_types.put(name, gty)?;
                                    }
                                    if (v.kind == VarDeclKind.Const && v.init_expr != NO_NODE) {
                                        cg.recordStdOrTestingAlias(name, v.init_expr)?;
                                        cg.recordConstZigErrorSet(name, id.span, v.init_expr)?;
                                    }
                                    if (!v.is_extern && v.kind == VarDeclKind.Const) {
                                        const is_explicit_type_ty = v.ty != NO_NODE && switch (cg.pool.getType(v.ty)) {
                                            .Ref => |tid| std.mem.eql(u8, cg.astIdentText(tid), "type"),
                                            else => false,
                                        };
                                        const is_member_init = v.init_expr != NO_NODE && switch (cg.pool.getExpr(v.init_expr)) {
                                            .Member => true,
                                            else => false,
                                        };
                                        const is_type_ident_name = name.len > 0
                                            && name[0] >= 'A' && name[0] <= 'Z'
                                            && !isAllCapsConstIdent(name);
                                        if (is_explicit_type_ty
                                            || (v.ty == NO_NODE && v.init_expr != NO_NODE
                                                && (isTypeNamespaceExpr(cg, v.init_expr)
                                                    || (isTypeExpr(cg, v.init_expr)
                                                        && (!is_member_init || is_type_ident_name)))))
                                        {
                                            cg.type_namespace_vars.put(name, 1)?;
                                        }
                                    }
                                    if (!v.is_extern && v.kind == VarDeclKind.Const && name.len > 0 && name[0] >= 'A' && name[0] <= 'Z') {
                                        let all_caps = true;
                                        let ci: usize = 0;
                                        while (ci < name.len) : (ci += 1) {
                                            if (name[ci] >= 'a' && name[ci] <= 'z') {
                                                all_caps = false;
                                                break;
                                            }
                                        }
                                        let is_const_type_like = false;
                                        if (v.ty != NO_NODE) {
                                            is_const_type_like = switch (cg.pool.getType(v.ty)) {
                                                .Ref => |tid| std.mem.eql(u8, cg.astIdentText(tid), "type"),
                                                else => false,
                                            };
                                        } else if (v.init_expr != NO_NODE && !all_caps) {
                                            is_const_type_like = switch (cg.pool.getExpr(v.init_expr)) {
                                                .Lit, .Array, .ArrayRepeat, .Object, .Dict, .EnumInit,
                                                .Template, .Bin, .Borrow, .Cast, .Move, .Index, .Slice => false,
                                                else => true,
                                            };
                                        }
                                        if (is_const_type_like) {
                                            cg.value_classes.put(name, 1)?;
                                            * = cg.var_types.remove(name);
                                        }
                                    }
                                    if ((v.ty != NO_NODE && isVoidValueZigMapType(cg, v.ty)?)
                                        || (v.init_expr != NO_NODE && isVoidValueZigMapInit(cg, v.init_expr)))
                                    {
                                        cg.void_value_zig_maps.put(name, 1)?;
                                    }
                                },
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
    }
}

fn validateModuleTypesAndErrors(cg: *Codegen, item_ids: []const u32): RaiiColError!void {
    let i: usize = 0;
    while (i < item_ids.len) : (i += 1) {
        switch (cg.pool.getItem(item_ids[i])) {
            .Decl => |did| {
                switch (cg.pool.getDecl(did)) {
                    .Func => |fid| validateFuncTypes(cg, fid)?,
                    .Class => |cid| {
                        const cls = cg.pool.getClass(cid);
                        const fids = cg.pool.getIdSlice(cls.fields);
                        let fi: usize = 0;
                        while (fi < fids.len) : (fi += 1) {
                            checkTypeValidityAndCollectErrors(cg, cg.pool.getField(fids[fi]).ty)?;
                        }
                        const mids = cg.pool.getIdSlice(cls.methods);
                        let mi: usize = 0;
                        while (mi < mids.len) : (mi += 1) {
                            validateFuncTypes(cg, mids[mi])?;
                        }
                    },
                    .Trait => |tid| {
                        const mids = cg.pool.getIdSlice(cg.pool.getTrait(tid).methods);
                        let mi: usize = 0;
                        while (mi < mids.len) : (mi += 1) {
                            const m = cg.pool.getMethodSig(mids[mi]);
                            const pids = cg.pool.getIdSlice(m.params);
                            let pi: usize = 0;
                            while (pi < pids.len) : (pi += 1) {
                                checkTypeValidityAndCollectErrors(cg, cg.pool.getParam(pids[pi]).ty)?;
                            }
                            if (m.return_type != NO_NODE) checkTypeValidityAndCollectErrors(cg, m.return_type)?;
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
    }
}

fn validateFuncTypes(cg: *Codegen, fid: FuncId): RaiiColError!void {
    const f = cg.pool.getFunc(fid);
    const pids = cg.pool.getIdSlice(f.params);
    let pi: usize = 0;
    while (pi < pids.len) : (pi += 1) {
        checkTypeValidityAndCollectErrors(cg, cg.pool.getParam(pids[pi]).ty)?;
    }
    if (f.return_type != NO_NODE) checkTypeValidityAndCollectErrors(cg, f.return_type)?;
    const sids = cg.pool.getIdSlice(f.body.body);
    let si: usize = 0;
    while (si < sids.len) : (si += 1) {
        scanStmtTypes(cg, sids[si])?;
    }
}

fn moduleHasUserPrintDecl(cg: *Codegen, item_ids: []const u32): bool {
    let i: usize = 0;
    while (i < item_ids.len) : (i += 1) {
        switch (cg.pool.getItem(item_ids[i])) {
            .Decl => |did| {
                switch (cg.pool.getDecl(did)) {
                    .Func => |fid| {
                        const f = cg.pool.getFunc(fid);
                        if (std.mem.eql(u8, cg.astIdentText(f.ident), "print") && !isBuiltinRuntimeStubFn(cg, f)) {
                            return true;
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
    }
    return false;
}

fn moduleDeclaresBuiltinStub(cg: *Codegen, item_ids: []const u32, name: []const u8): bool {
    let i: usize = 0;
    while (i < item_ids.len) : (i += 1) {
        switch (cg.pool.getItem(item_ids[i])) {
            .Decl => |did| {
                switch (cg.pool.getDecl(did)) {
                    .Func => |fid| {
                        const f = cg.pool.getFunc(fid);
                        if (std.mem.eql(u8, cg.astIdentText(f.ident), name) && isBuiltinRuntimeStubFn(cg, f)) {
                            return true;
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
    }
    return false;
}

// ============================================================================
// Top-Level Zig Escapes, Externs, Imports, Exports & Declarations
// ============================================================================

fn emitTopLevelZigAndExterns(cg: *Codegen, item_ids: []const u32): RaiiColError!void {
    // 1. Top-level zig{} escapes
    let i: usize = 0;
    while (i < item_ids.len) : (i += 1) {
        switch (cg.pool.getItem(item_ids[i])) {
            .Stmt => |sid| {
                switch (cg.pool.getStmt(sid)) {
                    .Expr => |eid| {
                        if (eid != NO_NODE) {
                            switch (cg.pool.getExpr(eid)) {
                                .Zig => |z| {
                                    const lowered = lowerStructBody(cg.alloc, cg.astStrText(z.code))?;
                                    const s = lowered.asSlice();
                                    let start: usize = 0;
                                    let k: usize = 0;
                                    while (k <= s.len) : (k += 1) {
                                        if (k == s.len || s[k] == '\n') {
                                            const line = s[start..k];
                                            start = k + 1;
                                            const tr = std.mem.trim(u8, line, " \t\r");
                                            if (std.mem.eql(u8, tr, "const std = @import(\"std\");")
                                                || std.mem.eql(u8, tr, "pub const std = @import(\"std\");"))
                                            {
                                                continue;
                                            }
                                            cg.writeln(line)?;
                                        }
                                    }
                                },
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
    }

    // 2. Top-level extern vars
    i = 0;
    while (i < item_ids.len) : (i += 1) {
        switch (cg.pool.getItem(item_ids[i])) {
            .Stmt => |sid| {
                switch (cg.pool.getStmt(sid)) {
                    .Var => |vid| {
                        const v = cg.pool.getVarDecl(vid);
                        if (!v.is_extern || v.pat == NO_NODE) continue;
                        switch (cg.pool.getPattern(v.pat)) {
                            .Ident => |id| {
                                const name = cg.astIdentText(id);
                                const pub_p: []const u8 = if (v.is_pub || v.is_extern || !cg.is_lib_mode || cg.modular_local_exports.contains(name)) "pub " else "";
                                const ext_p: []const u8 = if (v.is_c) "extern \"c\"" else "extern";
                                const kw: []const u8 = if (v.kind == VarDeclKind.Const) "const" else "var";
                                let dl = OwnedBytes.init(cg.alloc);
                                if (v.ty != NO_NODE) {
                                    const mty = mapTypeToOwned(cg, v.ty)?;
                                    dl.appendFmt("{s}{s} {s} {s}: {s};", .{ pub_p, ext_p, kw, cg.astIdentText(id), mty.asSlice() })?;
                                } else {
                                    dl.appendFmt("{s}{s} {s} {s};", .{ pub_p, ext_p, kw, name })?;
                                }
                                cg.writeln(dl.asSlice())?;
                            },
                            else => {},
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
    }

    // 3. Top-level comptime blocks
    i = 0;
    while (i < item_ids.len) : (i += 1) {
        switch (cg.pool.getItem(item_ids[i])) {
            .Stmt => |sid| {
                switch (cg.pool.getStmt(sid)) {
                    .ComptimeBlock => |b| {
                        let saved_case = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
                        const saved_sm = cg.is_state_machine;
                        const saved_ct = cg.is_comptime;
                        cg.is_state_machine = false;
                        cg.is_comptime = true;
                        cg.current_case_content.clear();
                        const sids = cg.pool.getIdSlice(b.body);
                        let si: usize = 0;
                        while (si < sids.len) : (si += 1) {
                            emitStmt(cg, sids[si])?;
                        }
                        let body_copy = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
                        cg.current_case_content.clear();
                        cg.current_case_content.pushStr(saved_case.asSlice())?;
                        cg.is_state_machine = saved_sm;
                        cg.is_comptime = saved_ct;
                        let cb = OwnedBytes.init(cg.alloc);
                        cb.appendFmt("comptime {{\n{s}\n}}", .{body_copy.asSlice()})?;
                        cg.writeln(cb.asSlice())?;
                    },
                    else => {},
                }
            },
            else => {},
        }
    }
}

fn mapSourceToZigPath(cg: *Codegen, src: []const u8): RaiiColError!OwnedBytes {
    if (mapped := cg.modular_import_map.get(src)) {
        return OwnedBytes.fromSlice(cg.alloc, cg.strSlice(mapped));
    }
    if (std.mem.endsWith(u8, src, ".cp")) {
        let out = OwnedBytes.init(cg.alloc);
        out.appendSlice(src[0 .. src.len - 3])?;
        out.appendSlice(".zig")?;
        return out;
    }
    return OwnedBytes.fromSlice(cg.alloc, src);
}

fn isPascalCaseTypeName(sym: []const u8): bool {
    if (sym.len < 2) return false;
    if (!(sym[0] >= 'A' && sym[0] <= 'Z')) return false;
    let i: usize = 1;
    while (i < sym.len) : (i += 1) {
        if (sym[i] >= 'a' && sym[i] <= 'z') return true;
    }
    return false;
}

fn collectLocalTopDecls(
    cg: *Codegen,
    item_ids: []const u32,
    local_decls: *ManagedStringMap<u8>,
): RaiiColError!void {
    let i: usize = 0;
    while (i < item_ids.len) : (i += 1) {
        switch (cg.pool.getItem(item_ids[i])) {
            .Decl => |did| switch (cg.pool.getDecl(did)) {
                .Func => |fid| local_decls.put(cg.astIdentText(cg.pool.getFunc(fid).ident), 1)?,
                .Class => |cid| local_decls.put(cg.astIdentText(cg.pool.getClass(cid).ident), 1)?,
                .Enum => |eid| local_decls.put(cg.astIdentText(cg.pool.getEnum(eid).ident), 1)?,
                .Trait => |tid| local_decls.put(cg.astIdentText(cg.pool.getTrait(tid).ident), 1)?,
                .Interface => |iid| local_decls.put(cg.astIdentText(cg.pool.getInterface(iid).ident), 1)?,
                .ErrorSet => |esid| local_decls.put(cg.astIdentText(cg.pool.getErrorSet(esid).ident), 1)?,
                .TypeAlias => |taid| local_decls.put(cg.astIdentText(cg.pool.getTypeAlias(taid).ident), 1)?,
                else => {},
            },
            .Stmt => |sid| switch (cg.pool.getStmt(sid)) {
                .Var => |vid| {
                    const v = cg.pool.getVarDecl(vid);
                    if (v.pat != NO_NODE) {
                        switch (cg.pool.getPattern(v.pat)) {
                            .Ident => |id| local_decls.put(cg.astIdentText(id), 1)?,
                            else => {},
                        }
                    }
                },
                else => {},
            },
            else => {},
        }
    }
}

fn emitExportsAndImports(
    cg: *Codegen,
    item_ids: []const u32,
    emitted_top: *ManagedStringMap<u8>,
): RaiiColError!void {
    let local_decls = ManagedStringMap<u8>.init(cg.alloc);
    collectLocalTopDecls(cg, item_ids, &local_decls)?;

    // 1. Exports / Re-exports
    let i: usize = 0;
    while (i < item_ids.len) : (i += 1) {
        switch (cg.pool.getItem(item_ids[i])) {
            .Export => |eid| {
                const exp = cg.pool.getExport(eid);
                const specs = cg.pool.getIdSlice(exp.specifiers);
                if (src_ref := exp.source) {
                    const src = cg.astStrText(src_ref);
                    const zsrc = mapSourceToZigPath(cg, src)?;
                    if (specs.len == 0) {
                        if (star_r := cg.modular_star_exports.get(src)) {
                            let si: usize = 0;
                            while (si < (star_r.len as usize)) : (si += 1) {
                                const sym = cg.strSlice(cg.str_list_pool.items[(star_r.start as usize) + si]);
                                if (sym.len == 0 || emitted_top.contains(sym) || local_decls.contains(sym)) continue;
                                emitted_top.put(sym, 1)?;
                                cg.globals.put(sym, 1)?;
                                cg.modular_imported_symbols.put(sym, 1)?;
                                const esc = escapeZigIdent(cg.alloc, sym)?;
                                let l = OwnedBytes.init(cg.alloc);
                                l.appendFmt("pub const {s} = @import(\"{s}\").{s};", .{ esc.asSlice(), zsrc.asSlice(), esc.asSlice() })?;
                                cg.writeln(l.asSlice())?;
                            }
                        }
                    } else {
                        let si: usize = 0;
                        while (si < specs.len) : (si += 1) {
                            const sp = cg.pool.getExportSpec(specs[si]);
                            const ex_sym = cg.astIdentText(sp.exported);
                            const lo_sym = cg.astIdentText(sp.local);
                            if (emitted_top.contains(ex_sym)) continue;
                            emitted_top.put(ex_sym, 1)?;
                            cg.globals.put(ex_sym, 1)?;
                            const esc_ex = escapeZigIdent(cg.alloc, ex_sym)?;
                            const esc_lo = escapeZigIdent(cg.alloc, lo_sym)?;
                            let l = OwnedBytes.init(cg.alloc);
                            l.appendFmt("pub const {s} = @import(\"{s}\").{s};", .{ esc_ex.asSlice(), zsrc.asSlice(), esc_lo.asSlice() })?;
                            cg.writeln(l.asSlice())?;
                        }
                    }
                } else {
                    let si: usize = 0;
                    while (si < specs.len) : (si += 1) {
                        const sp = cg.pool.getExportSpec(specs[si]);
                        const ex_sym = cg.astIdentText(sp.exported);
                        const lo_sym = cg.astIdentText(sp.local);
                        if (std.mem.eql(u8, ex_sym, lo_sym) || emitted_top.contains(ex_sym)) continue;
                        emitted_top.put(ex_sym, 1)?;
                        cg.globals.put(ex_sym, 1)?;
                        const esc_ex = escapeZigIdent(cg.alloc, ex_sym)?;
                        const esc_lo = escapeZigIdent(cg.alloc, lo_sym)?;
                        let l = OwnedBytes.init(cg.alloc);
                        l.appendFmt("pub const {s} = {s};", .{ esc_ex.asSlice(), esc_lo.asSlice() })?;
                        cg.writeln(l.asSlice())?;
                    }
                }
            },
            else => {},
        }
    }

    // 2. Imports
    i = 0;
    while (i < item_ids.len) : (i += 1) {
        switch (cg.pool.getItem(item_ids[i])) {
            .Import => |iid| {
                const imp = cg.pool.getImport(iid);
                const src = cg.astStrText(imp.source);
                const specs = cg.pool.getIdSlice(imp.specifiers);

                if (isCapHubSource(src)) {
                    const use_inline_hub = !cg.modular_mode
                        || std.mem.eql(u8, cg.strSlice(cg.modular_runtime_import), "__cap_hub_rt");
                    let hub_expr_buf = OwnedBytes.init(cg.alloc);
                    if (use_inline_hub) {
                        hub_expr_buf.appendSlice("__cap_hub")?;
                    } else {
                        const hub_zsrc = mapSourceToZigPath(cg, src)?;
                        hub_expr_buf.appendFmt("@import(\"{s}\")", .{hub_zsrc.asSlice()})?;
                    }
                    const hub_expr = hub_expr_buf.asSlice();
                    if (def := imp.default_specifier) {
                        const dname = cg.astIdentText(def);
                        if (!emitted_top.contains(dname) && !local_decls.contains(dname)) {
                            emitted_top.put(dname, 1)?;
                            cg.globals.put(dname, 1)?;
                            cg.type_namespace_vars.put(dname, 1)?;
                            const esc = escapeZigIdent(cg.alloc, dname)?;
                            let l = OwnedBytes.init(cg.alloc);
                            l.appendFmt("pub const {s} = {s};", .{ esc.asSlice(), hub_expr })?;
                            cg.writeln(l.asSlice())?;
                        }
                    }
                    let si: usize = 0;
                    while (si < specs.len) : (si += 1) {
                        const sp = cg.pool.getImportSpec(specs[si]);
                        const lo = cg.astIdentText(sp.local);
                        const im = cg.astIdentText(sp.imported);
                        if (emitted_top.contains(lo) || local_decls.contains(lo)) continue;
                        emitted_top.put(lo, 1)?;
                        cg.globals.put(lo, 1)?;
                        if (isPascalCaseTypeName(lo)) cg.type_namespace_vars.put(lo, 1)?;
                        const esc_lo = escapeZigIdent(cg.alloc, lo)?;
                        const esc_im = escapeZigIdent(cg.alloc, im)?;
                        let l = OwnedBytes.init(cg.alloc);
                        l.appendFmt("const {s} = {s}.{s};", .{ esc_lo.asSlice(), hub_expr, esc_im.asSlice() })?;
                        cg.writeln(l.asSlice())?;
                    }
                    continue;
                }

                const zsrc = mapSourceToZigPath(cg, src)?;
                if (std.mem.eql(u8, zsrc.asSlice(), "std")) continue;

                if (def := imp.default_specifier) {
                    const dname = cg.astIdentText(def);
                    if (!std.mem.eql(u8, dname, "std") && !emitted_top.contains(dname) && !local_decls.contains(dname)) {
                        emitted_top.put(dname, 1)?;
                        cg.globals.put(dname, 1)?;
                        cg.type_namespace_vars.put(dname, 1)?;
                        const esc = escapeZigIdent(cg.alloc, dname)?;
                        let l = OwnedBytes.init(cg.alloc);
                        l.appendFmt("pub const {s} = @import(\"{s}\");", .{ esc.asSlice(), zsrc.asSlice() })?;
                        cg.writeln(l.asSlice())?;
                    }
                }
                let si: usize = 0;
                while (si < specs.len) : (si += 1) {
                    const sp = cg.pool.getImportSpec(specs[si]);
                    const lo = cg.astIdentText(sp.local);
                    const im = cg.astIdentText(sp.imported);
                    if (std.mem.eql(u8, lo, "std") || emitted_top.contains(lo) || local_decls.contains(lo)) continue;
                    emitted_top.put(lo, 1)?;
                    cg.globals.put(lo, 1)?;
                    cg.modular_imported_symbols.put(lo, 1)?;
                    if (isPascalCaseTypeName(lo)) cg.type_namespace_vars.put(lo, 1)?;
                    const esc_lo = escapeZigIdent(cg.alloc, lo)?;
                    const esc_im = escapeZigIdent(cg.alloc, im)?;
                    const pub_p: []const u8 = if (cg.modular_mode) "pub " else "";
                    let l = OwnedBytes.init(cg.alloc);
                    l.appendFmt("{s}const {s} = @import(\"{s}\").{s};", .{ pub_p, esc_lo.asSlice(), zsrc.asSlice(), esc_im.asSlice() })?;
                    cg.writeln(l.asSlice())?;
                }
            },
            else => {},
        }
    }

    // 3. Second pass (modular mode): auto-alias unimported PascalCase types from imported modules
    if (cg.modular_mode) {
        i = 0;
        while (i < item_ids.len) : (i += 1) {
            switch (cg.pool.getItem(item_ids[i])) {
                .Import => |iid| {
                    const imp = cg.pool.getImport(iid);
                    const src = cg.astStrText(imp.source);
                    if (std.mem.eql(u8, src, "std") || isCapHubSource(src)) continue;
                    const zsrc = mapSourceToZigPath(cg, src)?;
                    if (std.mem.eql(u8, zsrc.asSlice(), "std")) continue;
                    if (star_r := cg.modular_star_exports.get(src)) {
                        let si: usize = 0;
                        while (si < (star_r.len as usize)) : (si += 1) {
                            const sym = cg.strSlice(cg.str_list_pool.items[(star_r.start as usize) + si]);
                            if (!isPascalCaseTypeName(sym)) continue;
                            if (cg.modular_local_exports.contains(sym) || local_decls.contains(sym) || emitted_top.contains(sym)) continue;
                            emitted_top.put(sym, 1)?;
                            cg.globals.put(sym, 1)?;
                            if (!cg.class_defs.contains(sym) && !cg.ref_classes.contains(sym)) {
                                cg.value_classes.put(sym, 1)?;
                            }
                            const esc = escapeZigIdent(cg.alloc, sym)?;
                            let l = OwnedBytes.init(cg.alloc);
                            l.appendFmt("const {s} = @import(\"{s}\").{s};", .{ esc.asSlice(), zsrc.asSlice(), esc.asSlice() })?;
                            cg.writeln(l.asSlice())?;
                        }
                    }
                },
                else => {},
            }
        }
    }
}

fn emitAllModuleDecls(
    cg: *Codegen,
    items_range: IdRange,
    synth_main_fid: FuncId,
): RaiiColError!void {
    // 1. Traits
    let i: usize = 0;
    while (i < items_range.len) : (i += 1) {
        const it_id = cg.pool.getIdSlice(items_range)[i];
        switch (cg.pool.getItem(it_id)) {
            .Decl => |did| switch (cg.pool.getDecl(did)) {
                .Trait => |tid| emitTraitDecl(cg, tid)?,
                else => {},
            },
            else => {},
        }
    }

    // 2. Enums, ErrorSets & Synthesized Anon/Union ErrorSets
    i = 0;
    while (i < items_range.len) : (i += 1) {
        const it_id = cg.pool.getIdSlice(items_range)[i];
        switch (cg.pool.getItem(it_id)) {
            .Decl => |did| switch (cg.pool.getDecl(did)) {
                .Enum => |eid| emitEnumDecl(cg, eid)?,
                .ErrorSet => |esid| emitErrorSetDecl(cg, esid)?,
                else => {},
            },
            else => {},
        }
    }
    emitAnonAndUnionErrorSets(cg)?;

    // 3. Interfaces
    i = 0;
    while (i < items_range.len) : (i += 1) {
        const it_id = cg.pool.getIdSlice(items_range)[i];
        switch (cg.pool.getItem(it_id)) {
            .Decl => |did| switch (cg.pool.getDecl(did)) {
                .Interface => |iid| emitInterfaceDecl(cg, iid)?,
                else => {},
            },
            else => {},
        }
    }

    // 4. Classes
    i = 0;
    while (i < items_range.len) : (i += 1) {
        const it_id = cg.pool.getIdSlice(items_range)[i];
        switch (cg.pool.getItem(it_id)) {
            .Decl => |did| switch (cg.pool.getDecl(did)) {
                .Class => |cid| {
                    const cname = cg.astIdentText(cg.pool.getClass(cid).ident);
                    if (std.mem.eql(u8, cname, "PID") || std.mem.eql(u8, cname, "Message") || std.mem.eql(u8, cname, "Agent")) {
                        continue;
                    }
                    emitClassDecl(cg, cid)?;
                },
                else => {},
            },
            else => {},
        }
    }

    // 5. Impls
    i = 0;
    while (i < items_range.len) : (i += 1) {
        const it_id = cg.pool.getIdSlice(items_range)[i];
        switch (cg.pool.getItem(it_id)) {
            .Decl => |did| switch (cg.pool.getDecl(did)) {
                .Impl => |iid| emitImplDecl(cg, iid)?,
                else => {},
            },
            else => {},
        }
    }

    // 6. Type Aliases & `@if` CfgIf blocks
    i = 0;
    while (i < items_range.len) : (i += 1) {
        const it_id = cg.pool.getIdSlice(items_range)[i];
        switch (cg.pool.getItem(it_id)) {
            .Decl => |did| switch (cg.pool.getDecl(did)) {
                .TypeAlias => |taid| emitTypeAlias(cg, taid)?,
                .CfgIf => |cfid| emitCfgIf(cg, cfid)?,
                else => {},
            },
            else => {},
        }
    }

    // 7. Top-level non-extern constants & variables
    i = 0;
    while (i < items_range.len) : (i += 1) {
        const it_id = cg.pool.getIdSlice(items_range)[i];
        switch (cg.pool.getItem(it_id)) {
            .Stmt => |sid| switch (cg.pool.getStmt(sid)) {
                .Var => |vid| emitTopLevelVar(cg, vid)?,
                else => {},
            },
            else => {},
        }
    }

    // 8. Functions & Fuzz declarations
    i = 0;
    while (i < items_range.len) : (i += 1) {
        const it_id = cg.pool.getIdSlice(items_range)[i];
        switch (cg.pool.getItem(it_id)) {
            .Decl => |did| switch (cg.pool.getDecl(did)) {
                .Func => |fid| emitFunction(cg, fid, false)?,
                .Fuzz => |fzid| emitFuzzDecl(cg, fzid)?,
                else => {},
            },
            .Stmt => |sid| switch (cg.pool.getStmt(sid)) {
                .Fuzz => |fzid| emitFuzzDecl(cg, fzid)?,
                else => {},
            },
            else => {},
        }
    }
    if (synth_main_fid != NO_NODE) {
        emitFunction(cg, synth_main_fid, false)?;
    }
}

fn emitTypeAlias(cg: *Codegen, ta_id: u32): RaiiColError!void {
    const ta = cg.pool.getTypeAlias(ta_id);
    const name_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(ta.ident))?;
    const name = name_buf.asSlice();
    const pub_p: []const u8 = if (ta.is_pub || cg.modular_local_exports.contains(name)) "pub " else "";
    const mapped = mapTypeToOwned(cg, ta.target_ty)?;
    let line = OwnedBytes.init(cg.alloc);
    line.appendFmt("{s}const {s} = {s};", .{ pub_p, name, mapped.asSlice() })?;
    cg.writeln(line.asSlice())?;
}

fn emitCfgIf(cg: *Codegen, cfg_id: CfgIfDeclId): RaiiColError!void {
    const c = cg.pool.getCfgIf(cfg_id);
    const cond_code = emitExprToOwned(cg, c.cond)?;
    const take_then = !std.mem.eql(u8, cond_code.asSlice(), "false");
    const chosen = if (take_then) c.then_items else c.else_items;
    if (chosen.len > 0) {
        emitAllModuleDecls(cg, chosen, NO_NODE)?;
    }
}

fn isVarCExport(cg: *Codegen, vid: VarDeclId): bool {
    const v = cg.pool.getVarDecl(vid);
    if (!v.is_export || v.is_extern) return false;
    if (v.is_pub_export || v.is_c) return true;
    if (v.kind == VarDeclKind.Let) return v.ty == NO_NODE || isCAbiType(cg, v.ty, 0);
    if (v.ty != NO_NODE) return isCAbiType(cg, v.ty, 0);
    if (v.init_expr != NO_NODE) {
        switch (cg.pool.getExpr(v.init_expr)) {
            .Lit => |l| switch (l) { .Bool => return true, else => return false },
            .Ident => |id| {
                const s = cg.astIdentText(id);
                return std.mem.eql(u8, s, "true") || std.mem.eql(u8, s, "false");
            },
            else => return false,
        }
    }
    return false;
}

fn emitTopLevelVar(cg: *Codegen, vid: VarDeclId): RaiiColError!void {
    const v = cg.pool.getVarDecl(vid);
    if (v.is_extern || v.pat == NO_NODE) return;
    let id_opt: Ident? = null;
    switch (cg.pool.getPattern(v.pat)) {
        .Ident => |ident| { id_opt = ident; },
        else => {},
    }
    const id = id_opt ?? return;
    const name_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(id))?;
    const name = name_buf.asSlice();
    if (std.mem.eql(u8, name, "std")) return;

    let ty_str = OwnedBytes.init(cg.alloc);
    if (v.ty != NO_NODE) {
        const mty = mapTypeToOwned(cg, v.ty)?;
        ty_str.appendFmt(": {s}", .{mty.asSlice()})?;
    }

    const pub_p: []const u8 = if (v.is_pub || cg.modular_local_exports.contains(name)) "pub " else "";
    const is_cexp = isVarCExport(cg, vid);
    const exp_p: []const u8 = if (is_cexp) "export " else "";
    const kind_kw: []const u8 = if (v.is_threadlocal)
        "threadlocal var"
    else if (v.kind == VarDeclKind.Const)
        "const"
    else
        "var";

    const old_el = cg.expected_array_elem_type;
    const old_fa = cg.expected_fixed_array;
    cg.expected_fixed_array = false;
    if (v.ty != NO_NODE) {
        const fel = fixedOrVecElemType(cg, v.ty)?;
        if (fel != NO_NODE) {
            cg.expected_array_elem_type = fel;
            cg.expected_fixed_array = switch (cg.pool.getType(v.ty)) {
                .FixedArray => true,
                else => false,
            };
        }
    }

    const saved_ct = cg.is_comptime;
    const saved_cc = cg.in_container_const;
    cg.is_comptime = true;
    cg.in_container_const = true;
    let init_code = OwnedBytes.init(cg.alloc);
    if (v.init_expr != NO_NODE) {
        const raw = emitExprToOwned(cg, v.init_expr)?;
        const is_slice = std.mem.startsWith(u8, ty_str.asSlice(), ": []");
        const is_arr_lit = switch (cg.pool.getExpr(v.init_expr)) {
            .Array => true,
            else => false,
        };
        if (is_slice && !cg.expected_fixed_array && is_arr_lit && std.mem.startsWith(u8, raw.asSlice(), ".{")) {
            init_code.appendFmt("&{s}", .{raw.asSlice()})?;
        } else {
            init_code.appendSlice(raw.asSlice())?;
        }
    } else {
        init_code.appendSlice("undefined")?;
    }
    cg.is_comptime = saved_ct;
    cg.in_container_const = saved_cc;
    cg.expected_array_elem_type = old_el;
    cg.expected_fixed_array = old_fa;

    const esc_name = escapeZigIdent(cg.alloc, name)?;
    let decl_line = OwnedBytes.init(cg.alloc);
    decl_line.appendFmt(
        "{s}{s}{s} {s}{s} = {s};",
        .{ pub_p, exp_p, kind_kw, esc_name.asSlice(), ty_str.asSlice(), init_code.asSlice() },
    )?;
    cg.writeln(decl_line.asSlice())?;
}
