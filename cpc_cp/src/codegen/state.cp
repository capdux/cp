// cpc_cp/src/codegen/state.cp
// Shared `Codegen` state struct, `OutputBuffer`, flat zero-leak scope stack,
// metadata registries, source-map/indent helpers, and deterministic `~init()`.
// Source parity: `cpc/src/codegen/mod.rs` (`OutputBuffer`, `Codegen` struct & core helpers).
//
// ============================================================================
// Cross-Module Codegen Contract (for sibling modules in `cpc_cp/src/codegen/`)
// ============================================================================
//   zig_escape.cp:
//     ZIG_KEYWORDS, isZigKeyword, escapeZigIdent, appendEscapedZigIdent,
//     sanitizeIdent, appendSanitizedIdent, escapeZigString, appendEscapedZigString,
//     isAllCapsConstIdent, isZigArbitraryIntTypeName, isZigPrimitiveIdent,
//     stripRedundantComptime, lowerStructBody
//   prelude.cp:
//     ReceiverMode, ModuleFeatures { init, scan, hasTopDecl },
//     emitStdPrelude, emitEarlyPreludes
//   state.cp:
//     CgStr, CgRange, OutputBuffer, CgTryTarget, CgAnonObjEntry, CgNamedStrList,
//     CgScopeFrame, CgDiag, Codegen
//     Codegen.{ init, internStr, strSlice, emit, emitByte, emitIndent, emitLine,
//               writeln, writeToCase, indent, dedent, nextTmp, nextPc, nextLambda,
//               pushScope, popScope, setVarType, getVarType, setLocalZigType,
//               markMoved, isMoved, markOwnedRaii, isOwnedRaii, registerModuleDecls,
//               registerFuncSig, lookupFuncSig, registerImportedNsFnSig,
//               lookupImportedNsFnSig, bindLocalZigName, resolveLocalZigName,
//               currentAllocator, rtSym, isStdIdent, isAtImportStd,
//               isStdTestingExpr, isTestingAllocatorMember, recordStdOrTestingAlias,
//               parseWorkerMetaArg, initSource, currentGeneratedLine,
//               offsetToLineCol, recordSourceLocation, reportErrorAt,
//               getFuncReceiverMode, getSigReceiverMode }
//   types_meta.cp:
//     resolveTypeAliasDeep, resolveTypeAliasSym, isErrorSetName, mapErrorType,
//     isNativeErrorUnionErr, errorTypeToCpType, isExplicitPtrType, isRaiiType,
//     typeHasRelease, typeHasErrRelease, isBuiltinRaiiType, isRefcountedType,
//     isCopyType, isNumericType, isScalarOrPrimitiveType, isRawPtrOrBorrowType,
//     isErrorUnionType, isOptionalType, unwrapErrorUnion, unwrapOptional,
//     isVectorType, fixedOrVecElemType, typeFromNameStatic, extractNotNullVars,
//     extractIsNullVars, fnv1aTypeId, methodIsZeroArgDestructor,
//     methodIsZeroArgErrDestructor, currentFnReturnsErrorUnion,
//     buildDropCallSnippet, buildErrDropCallSnippet,
//     checkTypeValidityAndCollectErrors, scanStmtTypes,
//     verifyErrorTypeCompatibility, isClassField, isStaticClassField,
//     substituteGenericType, lookupMethod, resolveVarTypeName, typeToDisplayString
//   types_map.cp (re-exports `types_meta.cp`):
//     mapTypeName, mapTypeToZig, mapTypeToOwned, mapRawPtrBase, mapCallTypeSym,
//     mapGenericArgsStr, isInlineContainerTypeSym, exprToZigPure
//   types_infer_helper.cp:
//     resolveThisType, resolveOverloadedFnSig, lookupClassFieldType,
//     lookupReflectMemberType, findBreakVal
//   types_infer.cp (re-exports `resolveThisType`):
//     inferExprType, inferCpType, inferCpTypeWithMock, isVectorExpr
//   types_infer_zig.cp:
//     inferZigExprType, inferZigType
//   --- Upcoming Sibling Modules (Phase 2 Batch 2+) ---
//   decl_class.cp:
//     emitClassDecl(cg: *Codegen, cls_id: ClassId): RaiiColError!void
//     emitTraitDecl(cg: *Codegen, tr_id: TraitDeclId): RaiiColError!void
//     emitImplDecl(cg: *Codegen, imp_id: ImplDeclId): RaiiColError!void
//   decl_enum.cp:
//     emitEnumDecl(cg: *Codegen, en_id: EnumDeclId): RaiiColError!void
//     emitErrorSetDecl(cg: *Codegen, es_id: ErrorSetDeclId): RaiiColError!void
//   stmt.cp:
//     emitStmt(cg: *Codegen, stmt_id: StmtId): RaiiColError!void
//     emitBlock(cg: *Codegen, block: BlockStmt): RaiiColError!void
//     emitVarDecl(cg: *Codegen, vd_id: VarDeclId): RaiiColError!void
//   expr/*.cp:
//     emitExpr(cg: *Codegen, expr_id: ExprId, out: *OwnedBytes): RaiiColError!void
//   pattern.cp:
//     emitMatchExpr(cg: *Codegen, match_id: MatchExprId, out: *OwnedBytes): RaiiColError!void
//   borrow.cp:
//     checkBorrowOnExpr(cg: *Codegen, expr_id: ExprId): RaiiColError!void
//     emitScopeDrops(cg: *Codegen): RaiiColError!void
//   actor.cp:
//     emitAsyncStateMachine(cg: *Codegen, fn_id: FuncId): RaiiColError!void
//   runtime_emit.cp:
//     emitRuntimePreludes(cg: *Codegen, features: ModuleFeatures): RaiiColError!void
//   emit.cp:
//     generateModule(cg: *Codegen, mod: Module): RaiiColError!OwnedBytes

import std from "std";
import {
    OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError,
} from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    StrRef, IdRange, Ident, Module, ModuleItem, Decl,
    FuncId, ClassId, TraitDeclId, EnumDeclId, ErrorSetDeclId, ErrorSetDecl,
    TypeAliasDeclId, DecDefId, Function, MethodSig,
    TypeId, TypeNode, ErrorType, ExprId, Expr, Lit, BinaryOp,
    BlockStmt, StmtId, Stmt,
} from "../ast.cp";
import { AstPool } from "../ast_pool.cp";
import { ScratchString } from "../scratch.cp";
import { SourceMapEntry } from "../source_map.cp";
import { StrSlice } from "../diagnostic.cp";
import {
    escapeZigIdent, appendEscapedZigIdent, isZigPrimitiveIdent,
} from "./zig_escape.cp";
import { ReceiverMode } from "./prelude.cp";

// ============================================================================
// Interned String & Contiguous Slice Handles (Zero Per-String Heap Allocs)
// ============================================================================

pub struct CgStr {
    pub start: u32 = 0,
    pub len: u32 = 0,

    pub static fn empty(): CgStr {
        return CgStr{ start: 0, len: 0 };
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn slice(pool: []const u8): []const u8 {
        if (_.len == 0) return &.{};
        const s = _.start as usize;
        const e = s + (_.len as usize);
        if (s <= pool.len && e <= pool.len) {
            return pool[s..e];
        }
        return &.{};
    }
}

pub struct CgRange {
    pub start: u32 = 0,
    pub len: u32 = 0,

    pub static fn empty(): CgRange {
        return CgRange{ start: 0, len: 0 };
    }
}

// ============================================================================
// OutputBuffer (1:1 port of `cpc/src/codegen/mod.rs::OutputBuffer`)
// ============================================================================

pub struct OutputBuffer {
    pub content: OwnedBytes,
    pub newline_count: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): OutputBuffer {
        return OutputBuffer{
            content: OwnedBytes.init(alloc),
            newline_count: 0,
        };
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): RaiiColError!OutputBuffer {
        let content = OwnedBytes.init(alloc);
        if (cap > 0) {
            content.reserve(cap)?;
        }
        return OutputBuffer{
            content: content,
            newline_count: 0,
        };
    }

    pub fn capacity(): usize {
        return _.content.capacity();
    }

    pub fn pushStr(*_, s: []const u8): RaiiColError!void {
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i] == '\n') {
                _.newline_count += 1;
            }
        }
        _.content.appendSlice(s)?;
    }

    pub fn pushByte(*_, ch: u8): RaiiColError!void {
        if (ch == '\n') {
            _.newline_count += 1;
        }
        _.content.appendByte(ch)?;
    }

    pub fn pushBuffer(*_, other: *OutputBuffer): RaiiColError!void {
        _.newline_count += other.newline_count;
        _.content.appendSlice(other.content.asSlice())?;
    }

    pub fn clear(*_) {
        _.content.clear();
        _.newline_count = 0;
    }

    pub fn isEmpty(): bool {
        return _.content.isEmpty();
    }

    pub fn length(): usize {
        return _.content.len;
    }

    pub fn asSlice(): []const u8 {
        return _.content.asSlice();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn isTypeNamespaceVar(sym: []const u8): bool {
        return _.local_type_namespace_vars.contains(sym) || _.type_namespace_vars.contains(sym);
    }

    ~init() {
        _.content.deinit();
        _.newline_count = 0;
    }
}

// ============================================================================
// Auxiliary Metadata Entries
// ============================================================================

pub struct CgFuncListNode {
    pub func_id: FuncId = NO_NODE,
    pub next: u32 = NO_NODE,
}

pub struct CgTryTarget {
    pub err_var: CgStr = CgStr.empty(),
    pub ok_var: CgStr = CgStr.empty(),
    pub blk_label: CgStr = CgStr.empty(),
    pub err_ty: ErrorType = ErrorType.DefaultError,
}

pub struct CgAnonObjEntry {
    pub name: CgStr = CgStr.empty(),
    pub body: CgStr = CgStr.empty(),
}

pub struct CgNamedStrList {
    pub name: CgStr = CgStr.empty(),
    pub items: CgRange = CgRange.empty(),
}

pub struct CgFuzzTarget {
    pub name: CgStr = CgStr.empty(),
    pub param_ty: CgStr = CgStr.empty(),
    pub body: CgStr = CgStr.empty(),
}

pub struct CgDiag {
    pub span: Span = Span.empty(),
    pub msg: CgStr = CgStr.empty(),
}

pub struct CgLineCol {
    pub line: u32 = 0,
    pub col: u32 = 0,
}

/// Undo record for lexical `pushScope()` / `popScope()` restoration.
pub enum CgScopeUndoKind {
    VarType,
    VarScopeDepth,
    LocalZigType,
    MovedVar,
    OwnedRaiiVar,
    LocalRename,
    NarrowedNull,
    ConstVar,
}

pub struct CgScopeUndoEntry {
    pub kind: CgScopeUndoKind = CgScopeUndoKind.VarType,
    pub name: CgStr = CgStr.empty(),
    pub had_prev: bool = false,
    pub prev_type: TypeId = NO_NODE,
    pub prev_str: CgStr = CgStr.empty(),
    pub prev_flag: u8 = 0,
    pub prev_depth: usize = 0,
}

pub struct CgScopeFrame {
    pub depth: u32 = 0,
    pub undo_start: u32 = 0,
}

// ============================================================================
// Core `Codegen` State Struct (1:1 with `cpc/src/codegen/mod.rs::Codegen`)
// ============================================================================

pub struct Codegen {
    pub alloc: std.mem.Allocator,
    pub source: []const u8,
    pub pool: *AstPool,
    pub str_pool: OwnedBytes,
    pub str_list_pool: ManagedVec<CgStr>,

    // Mode & configuration flags
    pub is_beam_mode: bool = false,
    pub build_profile: CgStr = CgStr.empty(),
    pub is_lib_mode: bool = false,
    pub is_brief_mode: bool = false,
    pub is_fuzz_mode: bool = false,
    pub fuzz_target_filter: CgStr = CgStr.empty(),
    pub is_parallel_runtime: bool = false,
    pub parallel_worker_count: usize = 0,
    pub cli_workers_spec: CgStr = CgStr.empty(),
    pub resolved_workers_spec: CgStr = CgStr.empty(),
    pub modular_mode: bool = false,
    pub modular_is_entry: bool = false,
    pub modular_runtime_import: CgStr = CgStr.empty(),
    pub modular_inc_hash: CgStr = CgStr.empty(),
    pub cap_hub_prelude: CgStr = CgStr.empty(),
    pub single_file_cap_submod: bool = false,
    pub has_imported_ptr: bool = false,

    // Output writer & counters
    pub output: OutputBuffer,
    pub current_case_content: OutputBuffer,
    pub scratch_buf: ScratchString,
    pub indent_level: u32 = 0,
    pub pc_counter: u32 = 0,
    pub tmp_counter: u32 = 0,
    pub lambda_counter: u32 = 0,
    pub cases: ManagedVec<CgStr>,
    pub lambda_funcs: ManagedVec<CgStr>,
    pub fuzz_targets: ManagedVec<CgFuzzTarget>,
    pub agent_classes: ManagedVec<ClassId>,

    // Active emission context flags
    pub is_comptime: bool = false,
    pub in_container_const: bool = false,
    pub in_type_expr_ctx: bool = false,
    pub is_state_machine: bool = false,
    pub current_fn_is_async: bool = false,
    pub is_class_method: bool = false,
    pub is_main: bool = false,
    pub in_try_region: bool = false,
    pub has_try_catch_target: bool = false,
    pub try_catch_target: CgTryTarget = CgTryTarget{},
    pub expected_box_trait: CgStr = CgStr.empty(),
    pub expected_array_elem_type: TypeId = NO_NODE,
    pub expected_fixed_array: bool = false,
    pub in_call_callee: bool = false,
    pub in_lvalue: bool = false,
    pub current_class_name: CgStr = CgStr.empty(),
    pub current_receiver_mode: ReceiverMode = ReceiverMode.Static,
    pub current_zig_fn_name: CgStr = CgStr.empty(),
    pub current_fn_zig_name: CgStr = CgStr.empty(),
    pub current_func_name: CgStr = CgStr.empty(),
    pub current_fn_ret_ty: TypeId = NO_NODE,
    pub current_stmt_idx: usize = 0,
    pub current_scope_depth: usize = 0,
    pub fn_nesting_depth: u32 = 0,
    pub fast_borrow_path: bool = false,
    pub force_slow_borrow_path: bool = false,
    pub fast_borrow_path_hits: usize = 0,
    pub slow_borrow_path_hits: usize = 0,
    pub current_next_callee: CgStr = CgStr.empty(),
    pub current_block_label: CgStr = CgStr.empty(),
    pub inline_closure_blk: CgStr = CgStr.empty(),
    pub current_stmt_span: Span = Span.empty(),
    pub current_fn_span: Span = Span.empty(),

    // Declaration metadata registries (indexed into `pool: *AstPool`)
    pub type_aliases: ManagedStringMap<TypeAliasDeclId>,
    pub enum_defs: ManagedStringMap<EnumDeclId>,
    pub class_defs: ManagedStringMap<ClassId>,
    pub ambiguous_class_names: ManagedStringMap<u8>,
    pub trait_defs: ManagedStringMap<TraitDeclId>,
    pub error_sets: ManagedStringMap<ErrorSetDeclId>,
    pub open_error_sets: ManagedStringMap<u8>,
    pub fn_sigs: ManagedStringMap<FuncId>,
    pub fn_sigs_all_heads: ManagedStringMap<u32>,
    pub fn_sigs_all_nodes: ManagedVec<CgFuncListNode>,
    pub imported_ns_fn_sigs: ManagedStringMap<FuncId>,
    pub dec_defs: ManagedStringMap<DecDefId>,
    pub raii_types: ManagedStringMap<u8>,
    pub ref_classes: ManagedStringMap<u8>,
    pub value_classes: ManagedStringMap<u8>,

    // Variable, ownership, borrow & scope tracking tables
    pub locals: ManagedStringMap<CgStr>,
    pub globals: ManagedStringMap<u8>,
    pub var_types: ManagedStringMap<TypeId>,
    pub global_var_types: ManagedStringMap<TypeId>,
    pub var_scope_depth: ManagedStringMap<usize>,
    pub moved_vars: ManagedStringMap<u8>,
    pub owned_raii_vars: ManagedStringMap<u8>,
    pub drop_flag_vars: ManagedStringMap<u8>,
    pub drop_flag_aliases: ManagedStringMap<CgStr>,
    pub uninitialized_vars: ManagedStringMap<u8>,
    pub std_aliases: ManagedStringMap<u8>,
    pub testing_aliases: ManagedStringMap<u8>,
    pub type_param_names: ManagedStringMap<u8>,
    pub mutable_fn_params: ManagedStringMap<u8>,
    pub move_fn_params: ManagedStringMap<u8>,
    pub current_fn_params: ManagedStringMap<u8>,
    pub param_shadow_renames: ManagedStringMap<CgStr>,
    pub local_renames: ManagedStringMap<CgStr>,
    pub last_use_map: ManagedStringMap<usize>,
    pub fast_used_idents: ManagedStringMap<u8>,
    pub mut_borrow_loop_vars: ManagedStringMap<u8>,
    pub loop_borrowed_containers: ManagedStringMap<u8>,
    pub var_is_ref_struct: ManagedStringMap<u8>,
    pub inline_closure_params: ManagedStringMap<u8>,
    pub block_locals: ManagedStringMap<u8>,
    pub narrowed_null_vars: ManagedStringMap<u8>,
    pub const_vars: ManagedStringMap<u8>,
    pub type_namespace_vars: ManagedStringMap<u8>,
    pub local_type_namespace_vars: ManagedStringMap<u8>,
    pub void_value_zig_maps: ManagedStringMap<u8>,
    pub local_trampolines: ManagedStringMap<u8>,
    pub emitted_extern_fns: ManagedStringMap<u8>,
    pub emitted_top_consts: ManagedStringMap<CgStr>,

    // Scope undo stack
    pub scope_frames: ManagedVec<CgScopeFrame>,
    pub scope_undo: ManagedVec<CgScopeUndoEntry>,

    // Modular / package / error set / anon object / arena / source-map tables
    pub modular_import_map: ManagedStringMap<CgStr>,
    pub modular_star_exports: ManagedStringMap<CgRange>,
    pub modular_local_exports: ManagedStringMap<u8>,
    pub modular_imported_symbols: ManagedStringMap<u8>,
    pub anon_err_sets: ManagedVec<CgNamedStrList>,
    pub union_err_sets: ManagedVec<CgNamedStrList>,
    pub anon_obj_structs: ManagedVec<CgAnonObjEntry>,
    pub anon_obj_index: ManagedStringMap<u32>,
    pub arena_allocator_stack: ManagedVec<CgStr>,
    pub c_includes: ManagedVec<CgStr>,
    pub used_packages: ManagedVec<CgStr>,
    pub source_file_name: CgStr = CgStr.empty(),
    pub line_starts: ManagedVec<usize>,
    pub source_map_entries: ManagedVec<SourceMapEntry>,
    pub source_map_pool: OwnedBytes,
    pub errors: ManagedVec<CgDiag>,

    pub static fn init(
        alloc: std.mem.Allocator,
        source: []const u8,
        pool: *AstPool,
    ): RaiiColError!Codegen {
        let out_buf = OutputBuffer.withCapacity(alloc, 4096)?;
        let case_buf = OutputBuffer.withCapacity(alloc, 512)?;
        let scratch = ScratchString.withCapacity(alloc, 512)?;
        let cg = Codegen{
            alloc: alloc,
            source: source,
            pool: pool,
            str_pool: OwnedBytes.init(alloc),
            str_list_pool: ManagedVec<CgStr>.init(alloc),
            output: out_buf,
            current_case_content: case_buf,
            scratch_buf: scratch,
            cases: ManagedVec<CgStr>.init(alloc),
            lambda_funcs: ManagedVec<CgStr>.init(alloc),
            fuzz_targets: ManagedVec<CgFuzzTarget>.init(alloc),
            agent_classes: ManagedVec<ClassId>.init(alloc),
            type_aliases: ManagedStringMap<TypeAliasDeclId>.init(alloc),
            enum_defs: ManagedStringMap<EnumDeclId>.init(alloc),
            class_defs: ManagedStringMap<ClassId>.init(alloc),
            ambiguous_class_names: ManagedStringMap<u8>.init(alloc),
            trait_defs: ManagedStringMap<TraitDeclId>.init(alloc),
            error_sets: ManagedStringMap<ErrorSetDeclId>.init(alloc),
            open_error_sets: ManagedStringMap<u8>.init(alloc),
            fn_sigs: ManagedStringMap<FuncId>.init(alloc),
            fn_sigs_all_heads: ManagedStringMap<u32>.init(alloc),
            fn_sigs_all_nodes: ManagedVec<CgFuncListNode>.init(alloc),
            imported_ns_fn_sigs: ManagedStringMap<FuncId>.init(alloc),
            dec_defs: ManagedStringMap<DecDefId>.init(alloc),
            raii_types: ManagedStringMap<u8>.init(alloc),
            ref_classes: ManagedStringMap<u8>.init(alloc),
            value_classes: ManagedStringMap<u8>.init(alloc),
            locals: ManagedStringMap<CgStr>.init(alloc),
            globals: ManagedStringMap<u8>.init(alloc),
            var_types: ManagedStringMap<TypeId>.init(alloc),
            global_var_types: ManagedStringMap<TypeId>.init(alloc),
            var_scope_depth: ManagedStringMap<usize>.init(alloc),
            moved_vars: ManagedStringMap<u8>.init(alloc),
            owned_raii_vars: ManagedStringMap<u8>.init(alloc),
            drop_flag_vars: ManagedStringMap<u8>.init(alloc),
            drop_flag_aliases: ManagedStringMap<CgStr>.init(alloc),
            uninitialized_vars: ManagedStringMap<u8>.init(alloc),
            std_aliases: ManagedStringMap<u8>.init(alloc),
            testing_aliases: ManagedStringMap<u8>.init(alloc),
            type_param_names: ManagedStringMap<u8>.init(alloc),
            mutable_fn_params: ManagedStringMap<u8>.init(alloc),
            move_fn_params: ManagedStringMap<u8>.init(alloc),
            current_fn_params: ManagedStringMap<u8>.init(alloc),
            param_shadow_renames: ManagedStringMap<CgStr>.init(alloc),
            local_renames: ManagedStringMap<CgStr>.init(alloc),
            last_use_map: ManagedStringMap<usize>.init(alloc),
            fast_used_idents: ManagedStringMap<u8>.init(alloc),
            mut_borrow_loop_vars: ManagedStringMap<u8>.init(alloc),
            loop_borrowed_containers: ManagedStringMap<u8>.init(alloc),
            var_is_ref_struct: ManagedStringMap<u8>.init(alloc),
            inline_closure_params: ManagedStringMap<u8>.init(alloc),
            block_locals: ManagedStringMap<u8>.init(alloc),
            narrowed_null_vars: ManagedStringMap<u8>.init(alloc),
            const_vars: ManagedStringMap<u8>.init(alloc),
            type_namespace_vars: ManagedStringMap<u8>.init(alloc),
            local_type_namespace_vars: ManagedStringMap<u8>.init(alloc),
            void_value_zig_maps: ManagedStringMap<u8>.init(alloc),
            local_trampolines: ManagedStringMap<u8>.init(alloc),
            emitted_extern_fns: ManagedStringMap<u8>.init(alloc),
            emitted_top_consts: ManagedStringMap<CgStr>.init(alloc),
            scope_frames: ManagedVec<CgScopeFrame>.init(alloc),
            scope_undo: ManagedVec<CgScopeUndoEntry>.init(alloc),
            modular_import_map: ManagedStringMap<CgStr>.init(alloc),
            modular_star_exports: ManagedStringMap<CgRange>.init(alloc),
            modular_local_exports: ManagedStringMap<u8>.init(alloc),
            modular_imported_symbols: ManagedStringMap<u8>.init(alloc),
            anon_err_sets: ManagedVec<CgNamedStrList>.init(alloc),
            union_err_sets: ManagedVec<CgNamedStrList>.init(alloc),
            anon_obj_structs: ManagedVec<CgAnonObjEntry>.init(alloc),
            anon_obj_index: ManagedStringMap<u32>.init(alloc),
            arena_allocator_stack: ManagedVec<CgStr>.init(alloc),
            c_includes: ManagedVec<CgStr>.init(alloc),
            used_packages: ManagedVec<CgStr>.init(alloc),
            line_starts: ManagedVec<usize>.init(alloc),
            source_map_entries: ManagedVec<SourceMapEntry>.init(alloc),
            source_map_pool: OwnedBytes.init(alloc),
            errors: ManagedVec<CgDiag>.init(alloc),
        };
        cg.build_profile = cg.internStr("full")?;
        cg.resolved_workers_spec = cg.internStr("auto")?;
        return cg;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn isTypeNamespaceVar(sym: []const u8): bool {
        return _.local_type_namespace_vars.contains(sym) || _.type_namespace_vars.contains(sym);
    }

    ~init() {
        _.str_pool.deinit();
        _.str_list_pool.deinit();
        _.output.deinit();
        _.current_case_content.deinit();
        _.scratch_buf.~init();
        _.cases.deinit();
        _.lambda_funcs.deinit();
        _.fuzz_targets.deinit();
        _.agent_classes.deinit();
        _.type_aliases.deinit();
        _.enum_defs.deinit();
        _.class_defs.deinit();
        _.ambiguous_class_names.deinit();
        _.trait_defs.deinit();
        _.error_sets.deinit();
        _.open_error_sets.deinit();
        _.fn_sigs.deinit();
        _.fn_sigs_all_heads.deinit();
        _.fn_sigs_all_nodes.deinit();
        _.imported_ns_fn_sigs.deinit();
        _.dec_defs.deinit();
        _.raii_types.deinit();
        _.ref_classes.deinit();
        _.value_classes.deinit();
        _.locals.deinit();
        _.globals.deinit();
        _.var_types.deinit();
        _.global_var_types.deinit();
        _.var_scope_depth.deinit();
        _.moved_vars.deinit();
        _.owned_raii_vars.deinit();
        _.drop_flag_vars.deinit();
        _.drop_flag_aliases.deinit();
        _.uninitialized_vars.deinit();
        _.std_aliases.deinit();
        _.testing_aliases.deinit();
        _.type_param_names.deinit();
        _.mutable_fn_params.deinit();
        _.move_fn_params.deinit();
        _.current_fn_params.deinit();
        _.param_shadow_renames.deinit();
        _.local_renames.deinit();
        _.last_use_map.deinit();
        _.fast_used_idents.deinit();
        _.mut_borrow_loop_vars.deinit();
        _.loop_borrowed_containers.deinit();
        _.var_is_ref_struct.deinit();
        _.inline_closure_params.deinit();
        _.block_locals.deinit();
        _.narrowed_null_vars.deinit();
        _.const_vars.deinit();
        _.type_namespace_vars.deinit();
        _.local_type_namespace_vars.deinit();
        _.void_value_zig_maps.deinit();
        _.local_trampolines.deinit();
        _.emitted_extern_fns.deinit();
        _.emitted_top_consts.deinit();
        _.scope_frames.deinit();
        _.scope_undo.deinit();
        _.modular_import_map.deinit();
        _.modular_star_exports.deinit();
        _.modular_local_exports.deinit();
        _.modular_imported_symbols.deinit();
        _.anon_err_sets.deinit();
        _.union_err_sets.deinit();
        _.anon_obj_structs.deinit();
        _.anon_obj_index.deinit();
        _.arena_allocator_stack.deinit();
        _.c_includes.deinit();
        _.used_packages.deinit();
        _.line_starts.deinit();
        _.source_map_entries.deinit();
        _.source_map_pool.deinit();
        _.errors.deinit();
    }

    // ------------------------------------------------------------------------
    // String Interning & AST Text Accessors
    // ------------------------------------------------------------------------

    pub fn internStr(*_, s: []const u8): RaiiColError!CgStr {
        if (s.len == 0) return CgStr.empty();
        const start = _.str_pool.len as u32;
        _.str_pool.appendSlice(s)?;
        return CgStr{ start: start, len: s.len as u32 };
    }

    pub fn strSlice(s: CgStr): []const u8 {
        return s.slice(_.str_pool.asSlice());
    }

    pub fn astIdentText(ident: Ident): []const u8 {
        return _.pool.identText(_.source, ident);
    }

    pub fn astStrText(sref: StrRef): []const u8 {
        return _.pool.strSlice(_.source, sref);
    }

    // ------------------------------------------------------------------------
    // Output Writer & Indentation Helpers
    // ------------------------------------------------------------------------

    pub fn indent(*_) {
        _.indent_level += 1;
    }

    pub fn dedent(*_) {
        if (_.indent_level > 0) {
            _.indent_level -= 1;
        }
    }

    pub fn emitIndent(*_): RaiiColError!void {
        let i: u32 = 0;
        while (i < _.indent_level) : (i += 1) {
            _.output.pushStr("    ")?;
        }
    }

    pub fn emit(*_, s: []const u8): RaiiColError!void {
        _.output.pushStr(s)?;
    }

    pub fn emitByte(*_, b: u8): RaiiColError!void {
        _.output.pushByte(b)?;
    }

    pub fn emitLine(*_, s: []const u8): RaiiColError!void {
        _.emitIndent()?;
        _.output.pushStr(s)?;
        _.output.pushByte('\n')?;
    }

    pub fn writeln(*_, s: []const u8): RaiiColError!void {
        _.emitLine(s)?;
    }

    pub fn writeToCase(*_, s: []const u8): RaiiColError!void {
        let i: u32 = 0;
        while (i <= _.indent_level) : (i += 1) {
            _.current_case_content.pushStr("    ")?;
        }
        _.current_case_content.pushStr(s)?;
        _.current_case_content.pushByte('\n')?;
    }

    pub fn nextTmp(*_): u32 {
        const id = _.tmp_counter;
        _.tmp_counter += 1;
        return id;
    }

    pub fn nextPc(*_): u32 {
        const id = _.pc_counter;
        _.pc_counter += 1;
        return id;
    }

    pub fn nextLambda(*_): u32 {
        const id = _.lambda_counter;
        _.lambda_counter += 1;
        return id;
    }

    // ------------------------------------------------------------------------
    // Lexical Scope Stack (`pushScope` / `popScope` with Undo Log)
    // ------------------------------------------------------------------------

    pub fn pushScope(*_): RaiiColError!void {
        const prev_depth = _.current_scope_depth as u32;
        _.scope_frames.push(CgScopeFrame{
            depth: prev_depth,
            undo_start: _.scope_undo.len as u32,
        })?;
        _.current_scope_depth += 1;
    }

    pub fn popScope(*_) {
        if (_.scope_frames.len == 0) return;
        const frame_idx = _.scope_frames.len - 1;
        const frame = _.scope_frames.items[frame_idx];
        _.scope_frames.len -= 1;

        while (_.scope_undo.len > (frame.undo_start as usize)) {
            const idx = _.scope_undo.len - 1;
            const entry = _.scope_undo.items[idx];
            _.scope_undo.len -= 1;
            const key = entry.name.slice(_.str_pool.asSlice());
            switch (entry.kind) {
                .VarType => {
                    if (entry.had_prev) {
                        _.var_types.put(key, entry.prev_type) catch {};
                    } else {
                        * = _.var_types.remove(key);
                    }
                },
                .VarScopeDepth => {
                    if (entry.had_prev) {
                        _.var_scope_depth.put(key, entry.prev_depth) catch {};
                    } else {
                        * = _.var_scope_depth.remove(key);
                    }
                },
                .LocalZigType => {
                    if (entry.had_prev) {
                        _.locals.put(key, entry.prev_str) catch {};
                    } else {
                        * = _.locals.remove(key);
                    }
                },
                .MovedVar => {
                    if (entry.had_prev) {
                        _.moved_vars.put(key, entry.prev_flag) catch {};
                    } else {
                        * = _.moved_vars.remove(key);
                    }
                },
                .OwnedRaiiVar => {
                    if (entry.had_prev) {
                        _.owned_raii_vars.put(key, entry.prev_flag) catch {};
                    } else {
                        * = _.owned_raii_vars.remove(key);
                    }
                },
                .LocalRename => {
                    if (entry.had_prev) {
                        _.local_renames.put(key, entry.prev_str) catch {};
                    } else {
                        * = _.local_renames.remove(key);
                    }
                },
                .NarrowedNull => {
                    if (entry.had_prev) {
                        _.narrowed_null_vars.put(key, entry.prev_flag) catch {};
                    } else {
                        * = _.narrowed_null_vars.remove(key);
                    }
                },
                .ConstVar => {
                    if (entry.had_prev) {
                        _.const_vars.put(key, entry.prev_flag) catch {};
                    } else {
                        * = _.const_vars.remove(key);
                    }
                },
            }
        }
        _.current_scope_depth = frame.depth as usize;
    }

    pub fn setVarType(*_, name: []const u8, ty_id: TypeId): RaiiColError!void {
        if (_.scope_frames.len > 0) {
            const prev = _.var_types.get(name);
            const name_s = _.internStr(name)?;
            _.scope_undo.push(CgScopeUndoEntry{
                kind: CgScopeUndoKind.VarType,
                name: name_s,
                had_prev: prev != null,
                prev_type: prev orelse NO_NODE,
            })?;
            const prev_d = _.var_scope_depth.get(name);
            _.scope_undo.push(CgScopeUndoEntry{
                kind: CgScopeUndoKind.VarScopeDepth,
                name: name_s,
                had_prev: prev_d != null,
                prev_depth: prev_d orelse 0,
            })?;
        }
        _.var_types.put(name, ty_id)?;
        _.var_scope_depth.put(name, _.current_scope_depth)?;
    }

    pub fn getVarType(name: []const u8): TypeId {
        if (tid := _.var_types.get(name)) {
            return tid;
        }
        if (gtid := _.global_var_types.get(name)) {
            return gtid;
        }
        return NO_NODE;
    }

    pub fn setLocalZigType(*_, name: []const u8, zig_ty: []const u8): RaiiColError!void {
        const ty_s = _.internStr(zig_ty)?;
        if (_.scope_frames.len > 0) {
            const prev = _.locals.get(name);
            const name_s = _.internStr(name)?;
            _.scope_undo.push(CgScopeUndoEntry{
                kind: CgScopeUndoKind.LocalZigType,
                name: name_s,
                had_prev: prev != null,
                prev_str: prev orelse CgStr.empty(),
            })?;
        }
        _.locals.put(name, ty_s)?;
    }

    pub fn getLocalZigType(name: []const u8): ([]const u8)? {
        if (s := _.locals.get(name)) {
            return s.slice(_.str_pool.asSlice());
        }
        return null;
    }

    pub fn markMoved(*_, name: []const u8): RaiiColError!void {
        if (_.scope_frames.len > 0) {
            const prev = _.moved_vars.get(name);
            const name_s = _.internStr(name)?;
            _.scope_undo.push(CgScopeUndoEntry{
                kind: CgScopeUndoKind.MovedVar,
                name: name_s,
                had_prev: prev != null,
                prev_flag: prev orelse 0,
            })?;
        }
        _.moved_vars.put(name, 1)?;
    }

    pub fn isMoved(name: []const u8): bool {
        return _.moved_vars.contains(name);
    }

    pub fn markOwnedRaii(*_, name: []const u8): RaiiColError!void {
        if (_.scope_frames.len > 0) {
            const prev = _.owned_raii_vars.get(name);
            const name_s = _.internStr(name)?;
            _.scope_undo.push(CgScopeUndoEntry{
                kind: CgScopeUndoKind.OwnedRaiiVar,
                name: name_s,
                had_prev: prev != null,
                prev_flag: prev orelse 0,
            })?;
        }
        _.owned_raii_vars.put(name, 1)?;
    }

    pub fn isOwnedRaii(name: []const u8): bool {
        return _.owned_raii_vars.contains(name);
    }

    pub fn markConstVar(*_, name: []const u8): RaiiColError!void {
        if (_.scope_frames.len > 0) {
            const prev = _.const_vars.get(name);
            const name_s = _.internStr(name)?;
            _.scope_undo.push(CgScopeUndoEntry{
                kind: CgScopeUndoKind.ConstVar,
                name: name_s,
                had_prev: prev != null,
                prev_flag: prev orelse 0,
            })?;
        }
        _.const_vars.put(name, 1)?;
    }

    pub fn clearConstVar(*_, name: []const u8): RaiiColError!void {
        if (_.scope_frames.len > 0) {
            const prev = _.const_vars.get(name);
            const name_s = _.internStr(name)?;
            _.scope_undo.push(CgScopeUndoEntry{
                kind: CgScopeUndoKind.ConstVar,
                name: name_s,
                had_prev: prev != null,
                prev_flag: prev orelse 0,
            })?;
        }
        * = _.const_vars.remove(name);
    }

    pub fn markNarrowedNull(*_, name: []const u8): RaiiColError!void {
        if (_.scope_frames.len > 0) {
            const prev = _.narrowed_null_vars.get(name);
            const name_s = _.internStr(name)?;
            _.scope_undo.push(CgScopeUndoEntry{
                kind: CgScopeUndoKind.NarrowedNull,
                name: name_s,
                had_prev: prev != null,
                prev_flag: prev orelse 0,
            })?;
        }
        _.narrowed_null_vars.put(name, 1)?;
    }

    // ------------------------------------------------------------------------
    // Declaration Registration Helpers
    // ------------------------------------------------------------------------

    pub fn registerFuncSig(*_, name: []const u8, fid: FuncId): RaiiColError!void {
        _.fn_sigs.put(name, fid)?;
        const prev_head = _.fn_sigs_all_heads.get(name) orelse NO_NODE;
        const node_idx = _.fn_sigs_all_nodes.len as u32;
        _.fn_sigs_all_nodes.push(CgFuncListNode{ func_id: fid, next: prev_head })?;
        _.fn_sigs_all_heads.put(name, node_idx)?;
    }

    pub fn registerImportedNsFnSig(*_, ns: []const u8, fn_name: []const u8, fid: FuncId): RaiiColError!void {
        let key = OwnedBytes.init(_.alloc);
        key.appendSlice(ns)?;
        key.appendByte(0x1F)?;
        key.appendSlice(fn_name)?;
        _.imported_ns_fn_sigs.put(key.asSlice(), fid)?;
    }

    pub fn lookupImportedNsFnSig(ns: []const u8, fn_name: []const u8): FuncId {
        let key = OwnedBytes.init(_.alloc);
        key.appendSlice(ns) catch return NO_NODE;
        key.appendByte(0x1F) catch return NO_NODE;
        key.appendSlice(fn_name) catch return NO_NODE;
        return _.imported_ns_fn_sigs.get(key.asSlice()) orelse NO_NODE;
    }

    /// Scans top-level declarations in `mod` and populates `class_defs`, `enum_defs`,
    /// `error_sets`, `type_aliases`, `trait_defs`, `fn_sigs`, `dec_defs`, `raii_types`,
    /// `value_classes`, and `ref_classes`.
    pub fn registerModuleDecls(*_, mod: Module): RaiiColError!void {
        const item_ids = _.pool.getIdSlice(mod.body);
        let i: usize = 0;
        while (i < item_ids.len) : (i += 1) {
            const item = _.pool.getItem(item_ids[i]);
            switch (item) {
                .Decl => |did| {
                    _.registerSingleDecl(did)?;
                },
                else => {},
            }
        }
    }

    fn registerSingleDecl(*_, did: u32): RaiiColError!void {
        if (did == NO_NODE) return;
        switch (_.pool.getDecl(did)) {
            .Class => |cid| {
                const cls = _.pool.getClass(cid);
                const cname = _.astIdentText(cls.ident);
                if (_.class_defs.contains(cname)) {
                    _.ambiguous_class_names.put(cname, 1)?;
                }
                _.class_defs.put(cname, cid)?;
                _.globals.put(cname, 1)?;
                // Check if struct/value class (marked via @value or struct semantics) or @ref
                let is_value_cls = cls.is_union || cls.is_static;
                let has_ref_meta = false;
                const metas = _.pool.getIdSlice(cls.meta);
                let mi: usize = 0;
                while (mi < metas.len) : (mi += 1) {
                    const m = _.pool.getMetaItem(metas[mi]);
                    const mname = _.astIdentText(m.name);
                    if (std.mem.eql(u8, mname, "ref")) {
                        has_ref_meta = true;
                    }
                    if (std.mem.eql(u8, mname, "value")
                        || std.mem.eql(u8, mname, "struct")
                        || std.mem.eql(u8, mname, "c")
                        || std.mem.eql(u8, mname, "extern")
                        || std.mem.eql(u8, mname, "fix")
                        || std.mem.eql(u8, mname, "opaque")
                        || std.mem.eql(u8, mname, "packed"))
                    {
                        is_value_cls = true;
                    }
                }
                if ((cls.is_ref || has_ref_meta) && !is_value_cls) {
                    _.ref_classes.put(cname, 1)?;
                    * = _.value_classes.remove(cname);
                } else {
                    * = _.ref_classes.remove(cname);
                }
                if (is_value_cls) {
                    _.value_classes.put(cname, 1)?;
                }
                const mids = _.pool.getIdSlice(cls.methods);
                let k: usize = 0;
                while (k < mids.len) : (k += 1) {
                    const m = _.pool.getFunc(mids[k]);
                    const mname = _.astIdentText(m.ident);
                    if (!m.is_static && std.mem.eql(u8, mname, "__cp_deinit")) {
                        _.raii_types.put(cname, 1)?;
                    }
                }
            },
            .Enum => |eid| {
                const en = _.pool.getEnum(eid);
                const ename = _.astIdentText(en.ident);
                _.enum_defs.put(ename, eid)?;
                _.globals.put(ename, 1)?;
            },
            .Trait => |tid| {
                const tr = _.pool.getTrait(tid);
                const tname = _.astIdentText(tr.ident);
                _.trait_defs.put(tname, tid)?;
                _.globals.put(tname, 1)?;
            },
            .ErrorSet => |esid| {
                const es = _.pool.getErrorSet(esid);
                const esname = _.astIdentText(es.ident);
                _.error_sets.put(esname, esid)?;
                _.globals.put(esname, 1)?;
            },
            .TypeAlias => |taid| {
                const ta = _.pool.getTypeAlias(taid);
                const taname = _.astIdentText(ta.ident);
                _.type_aliases.put(taname, taid)?;
                _.globals.put(taname, 1)?;
            },
            .Func => |fid| {
                const f = _.pool.getFunc(fid);
                const fname = _.astIdentText(f.ident);
                _.registerFuncSig(fname, fid)?;
                _.globals.put(fname, 1)?;
            },
            .Dec => |dec_id| {
                const d = _.pool.getDecDef(dec_id);
                _.dec_defs.put(_.astIdentText(d.ident), dec_id)?;
            },
            else => {},
        }
    }

    // ------------------------------------------------------------------------
    // Naming, Allocator, Std-Alias, Worker-Spec & Source-Map Helpers
    // ------------------------------------------------------------------------

    pub fn bindLocalZigName(*_, cp_name: []const u8): RaiiColError!OwnedBytes {
        if (isZigPrimitiveIdent(cp_name)) {
            let renamed = OwnedBytes.init(_.alloc);
            renamed.appendSlice("__cp_v_")?;
            renamed.appendSlice(cp_name)?;
            const rn_s = _.internStr(renamed.asSlice())?;
            if (_.scope_frames.len > 0) {
                const prev = _.local_renames.get(cp_name);
                const key_s = _.internStr(cp_name)?;
                _.scope_undo.push(CgScopeUndoEntry{
                    kind: CgScopeUndoKind.LocalRename,
                    name: key_s,
                    had_prev: prev != null,
                    prev_str: prev orelse CgStr.empty(),
                })?;
            }
            _.local_renames.put(cp_name, rn_s)?;
            return renamed;
        }
        * = _.local_renames.remove(cp_name);
        return escapeZigIdent(_.alloc, cp_name);
    }

    pub fn resolveLocalZigName(cp_name: []const u8): RaiiColError!OwnedBytes {
        if (rn := _.local_renames.get(cp_name)) {
            return OwnedBytes.fromSlice(_.alloc, rn.slice(_.str_pool.asSlice()));
        }
        return escapeZigIdent(_.alloc, cp_name);
    }

    pub fn currentAllocator(): []const u8 {
        if (_.arena_allocator_stack.len > 0) {
            return _.arena_allocator_stack.items[_.arena_allocator_stack.len - 1].slice(_.str_pool.asSlice());
        }
        if (_.is_state_machine) {
            return "ctx.arena.?.allocator()";
        }
        return "std.heap.page_allocator";
    }

    pub fn rtSym(name: []const u8): RaiiColError!OwnedBytes {
        let out = OwnedBytes.init(_.alloc);
        if (_.modular_mode) {
            out.appendSlice("__cp_rt.")?;
        }
        out.appendSlice(name)?;
        return out;
    }

    pub fn resolveDropFlagVar(sym: []const u8): ([]const u8)? {
        if (_.drop_flag_vars.contains(sym)) return sym;
        let cur = sym;
        let hops: usize = 0;
        while (hops < 8) : (hops += 1) {
            if (next := _.drop_flag_aliases.get(cur)) {
                cur = next.slice(_.str_pool.asSlice());
                if (_.drop_flag_vars.contains(cur)) return cur;
            } else break;
        }
        return null;
    }

    pub fn isStdIdent(name: []const u8): bool {
        return std.mem.eql(u8, name, "std") || _.std_aliases.contains(name);
    }

    pub fn isAtImportStd(expr_id: ExprId): bool {
        if (expr_id == NO_NODE) return false;
        switch (_.pool.getExpr(expr_id)) {
            .Builtin => |call| {
                const bname = _.astStrText(call.name);
                const aids = _.pool.getIdSlice(call.args);
                if (std.mem.eql(u8, bname, "@import") && aids.len == 1) {
                    switch (_.pool.getExpr(aids[0])) {
                        .Lit => |l| {
                            switch (l) {
                                .Str => |sr| return std.mem.eql(u8, _.astStrText(sr), "std"),
                                else => return false,
                            }
                        },
                        else => return false,
                    }
                }
                return false;
            },
            else => return false,
        }
    }

    pub fn isStdTestingExpr(expr_id: ExprId): bool {
        if (expr_id == NO_NODE) return false;
        switch (_.pool.getExpr(expr_id)) {
            .Ident => |id| return _.testing_aliases.contains(_.astIdentText(id)),
            .Member => |mid| {
                const mem = _.pool.getMemberExpr(mid);
                if (!std.mem.eql(u8, _.astIdentText(mem.prop), "testing")) return false;
                if (mem.obj != NO_NODE) {
                    switch (_.pool.getExpr(mem.obj)) {
                        .Ident => |oid| return _.isStdIdent(_.astIdentText(oid)),
                        else => return _.isAtImportStd(mem.obj),
                    }
                }
                return false;
            },
            else => return false,
        }
    }

    pub fn isTestingAllocatorMember(mid: u32): bool {
        const mem = _.pool.getMemberExpr(mid);
        return std.mem.eql(u8, _.astIdentText(mem.prop), "allocator") && _.isStdTestingExpr(mem.obj);
    }

    pub fn recordStdOrTestingAlias(*_, name: []const u8, init_expr: ExprId): RaiiColError!void {
        if (_.isAtImportStd(init_expr)) {
            _.std_aliases.put(name, 1)?;
            * = _.testing_aliases.remove(name);
            return;
        }
        if (init_expr != NO_NODE) {
            switch (_.pool.getExpr(init_expr)) {
                .Ident => |id| {
                    const sym = _.astIdentText(id);
                    if (_.isStdIdent(sym)) {
                        _.std_aliases.put(name, 1)?;
                        * = _.testing_aliases.remove(name);
                        return;
                    }
                    if (_.testing_aliases.contains(sym)) {
                        _.testing_aliases.put(name, 1)?;
                        * = _.std_aliases.remove(name);
                        return;
                    }
                },
                else => {},
            }
        }
        if (_.isStdTestingExpr(init_expr)) {
            _.testing_aliases.put(name, 1)?;
            * = _.std_aliases.remove(name);
            return;
        }
        * = _.std_aliases.remove(name);
        * = _.testing_aliases.remove(name);
    }

    pub fn recordConstZigErrorSet(*_, name: []const u8, span: Span, init_expr: ExprId): RaiiColError!void {
        if (init_expr == NO_NODE) return;
        switch (_.pool.getExpr(init_expr)) {
            .Zig => |z| {
                const trimmed = std.mem.trimStart(u8, _.astStrText(z.code), " \t\r\n");
                if (std.mem.startsWith(u8, trimmed, "error")) {
                    const rest = trimmed[5..];
                    if (rest.len > 0 && (rest[0] == '{' || rest[0] == ' ' || rest[0] == '\t' || rest[0] == '\n' || rest[0] == '\r')) {
                        const eid = _.pool.makeIdent(span, name)?;
                        const esid = _.pool.pushErrorSet(ErrorSetDecl{
                            span: span,
                            ident: eid,
                            variants: IdRange.empty(),
                            unions: IdRange.empty(),
                        })?;
                        _.error_sets.put(name, esid)?;
                        _.open_error_sets.put(name, 1)?;
                    }
                }
            },
            else => {},
        }
    }

    pub fn parseWorkerMetaArg(expr_id: ExprId): RaiiColError!(OwnedBytes?) {
        if (expr_id == NO_NODE) return null;
        switch (_.pool.getExpr(expr_id)) {
            .Lit => |l| {
                switch (l) {
                    .Int => |n| {
                        let out = OwnedBytes.init(_.alloc);
                        out.appendFmt("{d}", .{n})?;
                        return out;
                    },
                    .Str => |sr| {
                        const t = std.mem.trim(u8, _.astStrText(sr), " \t\r\n");
                        if (t.len == 0) return OwnedBytes.fromSlice(_.alloc, "auto")?;
                        return OwnedBytes.fromSlice(_.alloc, t)?;
                    },
                    else => return null,
                }
            },
            .Neg => |inner| {
                if (inner != NO_NODE) {
                    switch (_.pool.getExpr(inner)) {
                        .Lit => |l| {
                            switch (l) {
                                .Int => |k| {
                                    let out = OwnedBytes.init(_.alloc);
                                    if (k == 0) {
                                        out.appendByte('0')?;
                                    } else {
                                        out.appendFmt("-{d}", .{k})?;
                                    }
                                    return out;
                                },
                                else => return null,
                            }
                        },
                        else => return null,
                    }
                }
                return null;
            },
            .Bin => |b| {
                if (b.op == BinaryOp.Div && b.left != NO_NODE && b.right != NO_NODE) {
                    let a_val: i128 = -1;
                    let b_val: i128 = -1;
                    switch (_.pool.getExpr(b.left)) {
                        .Lit => |l| {
                            switch (l) {
                                .Int => |n| { a_val = n; },
                                else => {},
                            }
                        },
                        else => {},
                    }
                    switch (_.pool.getExpr(b.right)) {
                        .Lit => |l| {
                            switch (l) {
                                .Int => |n| { b_val = n; },
                                else => {},
                            }
                        },
                        else => {},
                    }
                    if (a_val >= 0 && b_val > 0) {
                        let out = OwnedBytes.init(_.alloc);
                        out.appendFmt("{d}/{d}", .{ a_val, b_val })?;
                        return out;
                    }
                }
                return null;
            },
            .Ident => |id| {
                const sym = _.astIdentText(id);
                if (std.mem.eql(u8, sym, "auto") || std.mem.eql(u8, sym, "max")) {
                    return OwnedBytes.fromSlice(_.alloc, sym)?;
                }
                return null;
            },
            else => return null,
        }
    }

    pub fn initSource(*_, file_name: []const u8, code: []const u8): RaiiColError!void {
        if (file_name.len > 0) {
            _.source_file_name = _.internStr(file_name)?;
        }
        _.line_starts.clear();
        _.line_starts.push(0)?;
        let i: usize = 0;
        while (i < code.len) : (i += 1) {
            if (code[i] == '\n') {
                _.line_starts.push(i + 1)?;
            }
        }
    }

    pub fn currentGeneratedLine(): u32 {
        return (_.output.newline_count + _.current_case_content.newline_count + 1) as u32;
    }

    pub fn offsetToLineCol(offset: usize): CgLineCol {
        if (_.line_starts.len == 0) return CgLineCol{ line: 0, col: 0 };
        let lo: usize = 0;
        let hi: usize = _.line_starts.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const v = _.line_starts.items[mid];
            if (v == offset) {
                return CgLineCol{ line: (mid + 1) as u32, col: 1 };
            } else if (v < offset) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        const line_idx = if (lo > 0) lo - 1 else 0;
        const start_off = _.line_starts.items[line_idx];
        const col = if (offset >= start_off) (offset - start_off + 1) else 1;
        return CgLineCol{ line: (line_idx + 1) as u32, col: col as u32 };
    }

    pub fn recordSourceLocation(*_, span: Span): RaiiColError!void {
        if (span.start == 0 && span.end == 0) return;
        if (_.source_file_name.isEmpty()) return;
        const lc = _.offsetToLineCol(span.start as usize);
        if (lc.line == 0) return;
        const zig_line = _.currentGeneratedLine();
        if (_.source_map_entries.len > 0) {
            const last = _.source_map_entries.items[_.source_map_entries.len - 1];
            if (last.zig_line == zig_line && last.cp_line == lc.line) return;
        }
        const file_txt = _.strSlice(_.source_file_name);
        const f_start = _.source_map_pool.len as u32;
        _.source_map_pool.appendSlice(file_txt)?;
        const f_slice = StrSlice{ start: f_start, len: file_txt.len as u32 };

        let has_sym = false;
        let sym_slice = StrSlice{};
        if (!_.current_func_name.isEmpty()) {
            has_sym = true;
            const s_txt = _.strSlice(_.current_func_name);
            const s_start = _.source_map_pool.len as u32;
            _.source_map_pool.appendSlice(s_txt)?;
            sym_slice = StrSlice{ start: s_start, len: s_txt.len as u32 };
        }
        _.source_map_entries.push(SourceMapEntry{
            zig_line: zig_line,
            zig_col: 1,
            cp_file: f_slice,
            cp_line: lc.line,
            cp_col: lc.col,
            has_symbol: has_sym,
            symbol: sym_slice,
        })?;
    }

    pub fn reportErrorAt(*_, span: Span, msg: []const u8): RaiiColError!void {
        const eff = if (span.start != 0 || span.end != 0)
            span
        else if (_.current_stmt_span.start != 0 || _.current_stmt_span.end != 0)
            _.current_stmt_span
        else
            _.current_fn_span;
        const m_s = _.internStr(msg)?;
        _.errors.push(CgDiag{ span: eff, msg: m_s })?;
    }

    pub fn getFuncReceiverMode(func: Function): ReceiverMode {
        let is_extern_fn = false;
        let is_c_fn = false;
        const metas = _.pool.getIdSlice(func.meta);
        let mi: usize = 0;
        while (mi < metas.len) : (mi += 1) {
            const mn = _.astIdentText(_.pool.getMetaItem(metas[mi]).name);
            if (std.mem.eql(u8, mn, "extern")) is_extern_fn = true;
            if (std.mem.eql(u8, mn, "c") || std.mem.eql(u8, mn, "callconv")) is_c_fn = true;
        }
        const pids = _.pool.getIdSlice(func.params);
        let has_explicit_c_receiver = false;
        if (pids.len > 0) {
            const p0 = _.pool.getParam(pids[0]);
            const p0_name = _.astIdentText(p0.ident);
            if (std.mem.eql(u8, p0_name, "this") || std.mem.eql(u8, p0_name, "self")) {
                has_explicit_c_receiver = true;
            } else if (std.mem.eql(u8, p0_name, "_") && p0.ty != NO_NODE) {
                switch (_.pool.getType(p0.ty)) {
                    .Auto, .Any => { has_explicit_c_receiver = true; },
                    else => {},
                }
            }
        }
        if (func.is_static || is_extern_fn || (is_c_fn && !has_explicit_c_receiver)) {
            return ReceiverMode.Static;
        }
        const fn_name = _.astIdentText(func.ident);
        const is_lifecycle = std.mem.eql(u8, fn_name, "init")
            || std.mem.eql(u8, fn_name, "release")
            || std.mem.eql(u8, fn_name, "__super_init")
            || std.mem.eql(u8, fn_name, "__super_release");
        if (pids.len > 0) {
            const p0 = _.pool.getParam(pids[0]);
            const p0_name = _.astIdentText(p0.ident);
            let is_scalar_underscore = false;
            if (std.mem.eql(u8, p0_name, "_") && p0.ty != NO_NODE) {
                switch (_.pool.getType(p0.ty)) {
                    .Void, .F32, .F64, .U8, .I32, .U32, .U64, .I64, .USize => {
                        is_scalar_underscore = true;
                    },
                    else => {},
                }
            }
            const is_recv_name = std.mem.eql(u8, p0_name, "this")
                || std.mem.eql(u8, p0_name, "self")
                || (std.mem.eql(u8, p0_name, "_") && !is_scalar_underscore);
            let is_this_ty = false;
            if (p0.ty != NO_NODE) {
                switch (_.pool.getType(p0.ty)) {
                    .Ref => |rid| {
                        const rsym = _.astIdentText(rid);
                        is_this_ty = std.mem.eql(u8, rsym, "@This()")
                            || std.mem.eql(u8, rsym, "This")
                            || std.mem.eql(u8, rsym, "Self");
                    },
                    else => {},
                }
            }
            if (is_recv_name || is_this_ty) {
                if (p0.is_move) return ReceiverMode.Move;
                if (p0.is_mut) return ReceiverMode.Mut;
                if (is_lifecycle) return ReceiverMode.Mut;
                return ReceiverMode.ReadOnly;
            }
        }
        if (is_lifecycle) {
            if (func.return_type != NO_NODE) {
                const is_void = switch (_.pool.getType(func.return_type)) {
                    .Void => true,
                    else => false,
                };
                if (!is_void) return ReceiverMode.Static;
            }
            return ReceiverMode.Mut;
        }
        return ReceiverMode.ReadOnly;
    }

    pub fn getSigReceiverMode(sig: MethodSig): ReceiverMode {
        const pids = _.pool.getIdSlice(sig.params);
        if (pids.len > 0) {
            const p0 = _.pool.getParam(pids[0]);
            const p0_name = _.astIdentText(p0.ident);
            let is_this_ty = false;
            if (p0.ty != NO_NODE) {
                switch (_.pool.getType(p0.ty)) {
                    .Ref => |rid| {
                        const rsym = _.astIdentText(rid);
                        is_this_ty = std.mem.eql(u8, rsym, "@This()")
                            || std.mem.eql(u8, rsym, "This")
                            || std.mem.eql(u8, rsym, "Self");
                    },
                    else => {},
                }
            }
            if (std.mem.eql(u8, p0_name, "this")
                || std.mem.eql(u8, p0_name, "_")
                || std.mem.eql(u8, p0_name, "self")
                || is_this_ty)
            {
                if (p0.is_move) return ReceiverMode.Move;
                if (p0.is_mut) return ReceiverMode.Mut;
                return ReceiverMode.ReadOnly;
            }
        }
        return ReceiverMode.ReadOnly;
    }
}
