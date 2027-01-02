// cpc_cp/src/sema/state.cp
// Core semantic analyzer state, flat zero-leak scope stack, ownership/symbol tables,
// builtin prelude registration, conditional compilation (`@if`/`@cfg`), and AI-First
// semantic diagnostic emitters.
// Source parity: `cpc/src/sema/mod.rs` + scope/const-eval primitives from `safety.rs`.
//
// ============================================================================
// Cross-Module Sema Contract (for sibling modules in `cpc_cp/src/sema/`)
// ============================================================================
//   types.cp:
//     SemaTypeId, NO_SEMA_TYPE, TY_U8..TY_NEVER, SemaStr, SemaIdRange, SemaType,
//     SemaField, SemaTypePool { fromAstType, typeFromName, formatType, mk*, ... }
//   state.cp:
//     OwnershipState, VarState, FuncSig, ClassInfo, EnumInfo, TraitInfo, ImplInfo,
//     MetaDefInfo, SymbolKind, SymbolInfo, Scope, Analyzer
//     Analyzer.{ init, registerBuiltins, enterScope, exitScope, define, lookup,
//                astTypeToSemaType, evaluateCfgItems, registerImportedDecl, emitDiag }
//   diag.cp:
//     emitUndefinedSymbol, emitTypeMismatch, emitCannotMutateReadOnly,
//     emitParameterReassignment, emitMutableBorrowConflict, emitUseOfMovedValue,
//     emitConstAssignment, emitAwaitOutsideAsync, emitReservedIdent,
//     emitDuplicateVarDecl, emitMultipleRestInPattern, emitTraitBoundNotSatisfied,
//     emitManualHeapAllocation, emitUnmanagedZigContainer, emitMetaError
//   coerce.cp:
//     isIntType(az, ty), isFloatType(az, ty), isNumericType(az, ty),
//     isPrimitiveScalar(az, ty), isBuiltinTrait(name),
//     intFitsInType(az, val, target), evalConstIntExpr(az, expr_id),
//     isSafeWidening(az, target, src), isSubclass(az, derived, base),
//     resolveType(az, ty), resolveArraySize(az, fa),
//     typesEq(az, a, b), canCoerce(az, target, src, init_expr),
//     isAssignable(az, target, src, init_expr),
//     checkTraitBound(az, ty, bound_name, span),
//     formatSemaType(az, ty, out)
//   coerce_ext.cp:
//     substituteGenericType(az, ty, param_names, arg_types),
//     analyzePattern(az, pat_id, ty, kind), hoistInnerFuncs(az, stmts_range)
//   macros.cp:
//     registerMetaDef(az, m), registerDecDef(az, d_id), registerMacroDef(az, m_id),
//     isBuiltinAttribute(name), isConstExpr(pool, expr_id),
//     validateMetaItems(az, meta_range, target),
//     expandMacros(az, mod)
//   --- Upcoming Sibling Modules (Phase 2 Batch 2+) ---
//   decl.cp:
//     analyzeModule(az: *Analyzer, mod: *Module): RaiiColError!bool
//     analyzeDecl(az: *Analyzer, decl_id: DeclId): RaiiColError!bool
//     analyzeClass(az: *Analyzer, cls_id: ClassId): RaiiColError!bool
//     analyzeFunc(az: *Analyzer, fn_id: FuncId): RaiiColError!bool
//     analyzeTrait(az: *Analyzer, tr_id: TraitDeclId): RaiiColError!bool
//     analyzeImpl(az: *Analyzer, imp_id: ImplDeclId): RaiiColError!bool
//     analyzeEnum(az: *Analyzer, en_id: EnumDeclId): RaiiColError!bool
//   type_infer.cp:
//     inferExprType(az: *Analyzer, expr_id: ExprId): RaiiColError!SemaTypeId
//     inferCallType(az: *Analyzer, call: CallExpr): RaiiColError!SemaTypeId
//     inferMemberType(az: *Analyzer, mem_id: MemberExprId): RaiiColError!SemaTypeId
//     inferBinType(az: *Analyzer, bin: BinExpr): RaiiColError!SemaTypeId
//   stmt_expr.cp:
//     analyzeBlock(az: *Analyzer, block: BlockStmt): RaiiColError!bool
//     analyzeStmt(az: *Analyzer, stmt_id: StmtId): RaiiColError!bool
//     analyzeExpr(az: *Analyzer, expr_id: ExprId): RaiiColError!SemaTypeId
//   safety.cp:
//     checkBorrowRules(az: *Analyzer, expr_id: ExprId): RaiiColError!bool
//     checkStrictRaiiType(az: *Analyzer, ty_id: TypeId, span: Span): RaiiColError!void
//     checkStrictRaiiCall(az: *Analyzer, expr_id: ExprId): RaiiColError!void
//     checkAsyncIsolation(az: *Analyzer, expr_id: ExprId): RaiiColError!bool
//     checkDiscardedRaii(az: *Analyzer, ty: SemaTypeId, span: Span): RaiiColError!bool

import std from "std";
import {
    OwnedBytes, ManagedVec, ManagedStringMap, ManagedAutoMap, RaiiColError,
} from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { DiagnosticBag } from "../diagnostic.cp";
import {
    StrRef, IdRange, Ident, Module, ModuleItem, Decl, DeclId,
    FuncId, ClassId, TraitDeclId, ImplDeclId, EnumDeclId,
    DecDefId, MacroDefId, MetaItem, MetaArg,
    Function, Class, TraitDecl, ImplDecl, EnumDecl, Field,
    VarDecl, VarDeclKind, Stmt, StmtId, BlockStmt,
    Pattern, TypeId, ExprId, Expr, Lit, BinaryOp,
} from "../ast.cp";
import { AstPool } from "../ast_pool.cp";
import {
    SemaTypeId, NO_SEMA_TYPE, SemaStr, SemaIdRange, SemaField,
    SemaType, SemaTypePool,
    TY_U8, TY_I8, TY_U16, TY_I16, TY_I32, TY_U32, TY_I64, TY_U64,
    TY_I128, TY_U128, TY_ISIZE, TY_USIZE, TY_F32, TY_F64,
    TY_BOOL, TY_STRING, TY_VOID, TY_ANY, TY_UNKNOWN, TY_CSTR,
} from "./types.cp";

// ============================================================================
// Ownership, Symbol & Declaration Metadata Structures
// ============================================================================

pub enum OwnershipState {
    Owned,
    Moved,
    BorrowedShared,
    BorrowedMut,
    Uninit,
}

pub struct VarState {
    pub ty: SemaTypeId = TY_UNKNOWN,
    pub kind: VarDeclKind = VarDeclKind.Let,
    pub ownership: OwnershipState = OwnershipState.Owned,
    pub is_mut: bool = false,
    pub is_raii: bool = false,
    pub is_param: bool = false,
    pub is_local_borrow: bool = false,
    pub decl_span: Span = Span.empty(),
}

pub struct FuncSig {
    pub name: SemaStr = SemaStr.empty(),
    pub func_id: FuncId = NO_NODE,
    /// Range of SemaTypeId in `ty_pool.extra_types`
    pub params: SemaIdRange = SemaIdRange.empty(),
    /// `NO_SEMA_TYPE` if omitted
    pub ret: SemaTypeId = NO_SEMA_TYPE,
    pub is_async: bool = false,
    pub is_unsafe: bool = false,
    pub is_static: bool = false,
    pub is_pub: bool = false,
    pub span: Span = Span.empty(),
}

pub struct ClassInfo {
    pub name: SemaStr = SemaStr.empty(),
    pub class_id: ClassId = NO_NODE,
    pub extends: SemaStr = SemaStr.empty(),
    /// Range of SemaStr in `ty_pool.extra_strs`
    pub implements: SemaIdRange = SemaIdRange.empty(),
    /// Range of SemaField in `ty_pool.fields`
    pub fields: SemaIdRange = SemaIdRange.empty(),
    /// Range of SemaStr in `ty_pool.extra_strs`
    pub method_names: SemaIdRange = SemaIdRange.empty(),
    pub has_destructor: bool = false,
    pub dtor_kind: SemaStr = SemaStr.empty(),
    pub has_reflect: bool = false,
    pub has_json_macro: bool = false,
    pub is_static: bool = false,
    pub is_union: bool = false,
    pub is_ref: bool = false,
    pub is_pub: bool = false,
    pub is_value: bool = false,
    pub span: Span = Span.empty(),
}

pub struct EnumInfo {
    pub name: SemaStr = SemaStr.empty(),
    pub enum_id: EnumDeclId = NO_NODE,
    /// Range of SemaStr in `ty_pool.extra_strs`
    pub variant_names: SemaIdRange = SemaIdRange.empty(),
    /// Range of SemaStr in `ty_pool.extra_strs`
    pub method_names: SemaIdRange = SemaIdRange.empty(),
    pub tag_ty: SemaTypeId = NO_SEMA_TYPE,
    pub span: Span = Span.empty(),
}

pub struct TraitInfo {
    pub name: SemaStr = SemaStr.empty(),
    pub trait_id: TraitDeclId = NO_NODE,
    /// Required methods (those without a `default_body`) in `ty_pool.extra_strs`
    pub required_methods: SemaIdRange = SemaIdRange.empty(),
    /// All method names in `ty_pool.extra_strs`
    pub all_methods: SemaIdRange = SemaIdRange.empty(),
    pub span: Span = Span.empty(),
}

pub struct ImplInfo {
    pub impl_id: ImplDeclId = NO_NODE,
    pub trait_name: SemaStr = SemaStr.empty(),
    pub target_name: SemaStr = SemaStr.empty(),
    /// Range of SemaStr in `ty_pool.extra_strs`
    pub method_names: SemaIdRange = SemaIdRange.empty(),
    pub span: Span = Span.empty(),
}

pub struct MetaDefInfo {
    /// Range of SemaStr in `ty_pool.extra_strs`
    pub allowed_targets: SemaIdRange = SemaIdRange.empty(),
    pub is_once: bool = false,
}

pub struct MacroCallEntry {
    pub macro_name: SemaStr = SemaStr.empty(),
    pub target_name: SemaStr = SemaStr.empty(),
}

pub enum SymbolKind {
    Var: VarState,
    /// Index into `Analyzer.func_sigs`
    Func: u32,
    /// Index into `Analyzer.class_infos`
    Class: u32,
    /// Index into `Analyzer.trait_infos`
    Trait: u32,
    /// Index into `Analyzer.enum_infos`
    Enum: u32,
}

pub struct SymbolInfo {
    pub name: SemaStr = SemaStr.empty(),
    pub scope_depth: u32 = 0,
    pub span: Span = Span.empty(),
    pub kind: SymbolKind = SymbolKind{ Var: VarState{} },
}

/// Lexical scope frame marker into the flat zero-allocation scope stacks.
pub struct Scope {
    pub depth: u32 = 0,
    pub sym_start: u32 = 0,
    pub len_start: u32 = 0,
    pub const_int_start: u32 = 0,
}

pub struct KnownLenEntry {
    pub name: SemaStr = SemaStr.empty(),
    pub len: usize = 0,
    pub active: bool = true,
}

pub struct ConstIntEntry {
    pub name: SemaStr = SemaStr.empty(),
    pub val: i64 = 0,
}

pub fn isReservedWord(name: []const u8): bool {
    return std.mem.eql(u8, name, "in")
        || std.mem.eql(u8, name, "as")
        || std.mem.eql(u8, name, "type")
        || std.mem.eql(u8, name, "macro");
}

pub fn spanKey(span: Span): u64 {
    return ((span.start as u64) << 32) | (span.end as u64);
}

// ============================================================================
// Analyzer Core State
// ============================================================================

pub struct Analyzer {
    pub alloc: std.mem.Allocator,
    pub source: []const u8,
    pub pool: *AstPool,
    pub diags: *DiagnosticBag,
    pub ty_pool: SemaTypePool,

    // Flat, leak-free lexical scope stack (depth 0 = global, O(1) indexed)
    pub scopes: ManagedVec<Scope>,
    pub scope_entries: ManagedVec<SymbolInfo>,
    pub global_symbols: ManagedStringMap<u32>,
    pub known_lengths: ManagedVec<KnownLenEntry>,
    pub const_ints: ManagedVec<ConstIntEntry>,
    pub fn_params: ManagedVec<SemaStr>,
    pub fn_param_marks: ManagedVec<u32>,

    // Symbol & type declaration tables
    pub class_infos: ManagedVec<ClassInfo>,
    pub classes: ManagedStringMap<u32>,
    pub trait_infos: ManagedVec<TraitInfo>,
    pub traits: ManagedStringMap<u32>,
    pub enum_infos: ManagedVec<EnumInfo>,
    pub enums: ManagedStringMap<u32>,
    pub func_sigs: ManagedVec<FuncSig>,
    pub functions: ManagedStringMap<u32>,
    pub impls: ManagedVec<ImplInfo>,
    pub type_aliases: ManagedStringMap<SemaTypeId>,
    pub imported_opaque_symbols: ManagedStringMap<u8>,
    pub active_generic_bounds: ManagedStringMap<SemaIdRange>,
    pub symbol_map: ManagedAutoMap<u64, SymbolKind>,

    // Meta, decorator & macro registries
    pub meta_defs: ManagedStringMap<MetaDefInfo>,
    pub dec_defs: ManagedStringMap<DecDefId>,
    pub macro_defs: ManagedStringMap<MacroDefId>,
    pub macro_call_stack: ManagedVec<MacroCallEntry>,

    // Flow / borrow / ownership tracking sets
    pub loop_borrowed_vars: ManagedStringMap<u8>,
    pub moved_vars: ManagedStringMap<u8>,
    pub local_borrow_vars: ManagedStringMap<u8>,
    pub uninit_vars: ManagedStringMap<u8>,

    // Active analysis context flags
    pub strict_raii: bool = false,
    pub in_unsafe: bool = false,
    pub in_loop: bool = false,
    pub loop_depth: usize = 0,
    pub current_fn_is_async: bool = false,
    pub current_fn_is_unsafe: bool = false,
    pub unsafe_depth: usize = 0,
    pub try_depth: usize = 0,
    pub current_class: SemaStr = SemaStr.empty(),
    pub current_method_is_mut: bool = false,
    pub current_method_is_value_receiver: bool = false,
    pub current_return_ty: SemaTypeId = NO_SEMA_TYPE,
    pub error_count: usize = 0,

    pub static fn init(
        alloc: std.mem.Allocator,
        source: []const u8,
        pool: *AstPool,
        diags: *DiagnosticBag,
    ): RaiiColError!Analyzer {
        let az = Analyzer{
            alloc: alloc,
            source: source,
            pool: pool,
            diags: diags,
            ty_pool: SemaTypePool.init(alloc),
            scopes: ManagedVec<Scope>.init(alloc),
            scope_entries: ManagedVec<SymbolInfo>.init(alloc),
            global_symbols: ManagedStringMap<u32>.init(alloc),
            known_lengths: ManagedVec<KnownLenEntry>.init(alloc),
            const_ints: ManagedVec<ConstIntEntry>.init(alloc),
            fn_params: ManagedVec<SemaStr>.init(alloc),
            fn_param_marks: ManagedVec<u32>.init(alloc),
            class_infos: ManagedVec<ClassInfo>.init(alloc),
            classes: ManagedStringMap<u32>.init(alloc),
            trait_infos: ManagedVec<TraitInfo>.init(alloc),
            traits: ManagedStringMap<u32>.init(alloc),
            enum_infos: ManagedVec<EnumInfo>.init(alloc),
            enums: ManagedStringMap<u32>.init(alloc),
            func_sigs: ManagedVec<FuncSig>.init(alloc),
            functions: ManagedStringMap<u32>.init(alloc),
            impls: ManagedVec<ImplInfo>.init(alloc),
            type_aliases: ManagedStringMap<SemaTypeId>.init(alloc),
            imported_opaque_symbols: ManagedStringMap<u8>.init(alloc),
            active_generic_bounds: ManagedStringMap<SemaIdRange>.init(alloc),
            symbol_map: ManagedAutoMap<u64, SymbolKind>.init(alloc),
            meta_defs: ManagedStringMap<MetaDefInfo>.init(alloc),
            dec_defs: ManagedStringMap<DecDefId>.init(alloc),
            macro_defs: ManagedStringMap<MacroDefId>.init(alloc),
            macro_call_stack: ManagedVec<MacroCallEntry>.init(alloc),
            loop_borrowed_vars: ManagedStringMap<u8>.init(alloc),
            moved_vars: ManagedStringMap<u8>.init(alloc),
            local_borrow_vars: ManagedStringMap<u8>.init(alloc),
            uninit_vars: ManagedStringMap<u8>.init(alloc),
        };
        // Push global root scope (depth 0)
        az.scopes.push(Scope{ depth: 0, sym_start: 0, len_start: 0, const_int_start: 0 })?;
        az.registerBuiltins()?;
        return az;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Returns `true` if `name` was imported in single-file check mode without a loaded
    /// declaration (e.g. a cross-file `pub type Alias = ...` whose definition is unavailable).
    pub fn isOpaqueImportedType(name: []const u8): bool {
        return _.imported_opaque_symbols.contains(name)
            && !_.classes.contains(name)
            && !_.enums.contains(name)
            && !_.traits.contains(name)
            && !_.type_aliases.contains(name);
    }

    ~init() {
        _.ty_pool.deinit();
        _.scopes.deinit();
        _.scope_entries.deinit();
        _.global_symbols.deinit();
        _.known_lengths.deinit();
        _.const_ints.deinit();
        _.fn_params.deinit();
        _.fn_param_marks.deinit();
        _.class_infos.deinit();
        _.classes.deinit();
        _.trait_infos.deinit();
        _.traits.deinit();
        _.enum_infos.deinit();
        _.enums.deinit();
        _.func_sigs.deinit();
        _.functions.deinit();
        _.impls.deinit();
        _.type_aliases.deinit();
        _.imported_opaque_symbols.deinit();
        _.active_generic_bounds.deinit();
        _.symbol_map.deinit();
        _.meta_defs.deinit();
        _.dec_defs.deinit();
        _.macro_defs.deinit();
        _.macro_call_stack.deinit();
        _.loop_borrowed_vars.deinit();
        _.moved_vars.deinit();
        _.local_borrow_vars.deinit();
        _.uninit_vars.deinit();
    }

    // ------------------------------------------------------------------------
    // Builtin Prelude Registration (1:1 parity with `Analyzer::new` & `analyze_module`)
    // ------------------------------------------------------------------------

    fn registerBuiltinMeta(*_, name: []const u8, targets: []const ([]const u8), is_once: bool): RaiiColError!void {
        let strs = ManagedVec<SemaStr>.init(_.alloc);
        let i: usize = 0;
        while (i < targets.len) : (i += 1) {
            strs.push(_.ty_pool.internStr(targets[i])?)?;
        }
        const range = _.ty_pool.pushStrList(strs.asSlice())?;
        _.meta_defs.put(name, MetaDefInfo{ allowed_targets: range, is_once: is_once })?;
    }

    fn registerBuiltinClass(*_, name: []const u8, is_static: bool, is_ref: bool, has_reflect: bool, is_raii: bool): RaiiColError!u32 {
        const sname = _.ty_pool.internStr(name)?;
        const dtor_s = if (is_raii) _.ty_pool.internStr("~init()")? else SemaStr.empty();
        const idx = _.class_infos.len as u32;
        _.class_infos.push(ClassInfo{
            name: sname,
            class_id: NO_NODE,
            has_destructor: is_raii,
            dtor_kind: dtor_s,
            has_reflect: has_reflect,
            is_static: is_static,
            is_ref: is_ref,
            is_pub: true,
        })?;
        _.classes.put(name, idx)?;
        _.defineGlobal(name, SymbolKind{ Class: idx }, Span.empty())?;
        return idx;
    }

    fn registerBuiltinFunc(*_, name: []const u8, ret: SemaTypeId, is_async: bool): RaiiColError!void {
        const sname = _.ty_pool.internStr(name)?;
        const idx = _.func_sigs.len as u32;
        _.func_sigs.push(FuncSig{
            name: sname,
            func_id: NO_NODE,
            params: SemaIdRange.empty(),
            ret: ret,
            is_async: is_async,
            is_unsafe: false,
            is_static: false,
            is_pub: true,
        })?;
        _.functions.put(name, idx)?;
        _.defineGlobal(name, SymbolKind{ Func: idx }, Span.empty())?;
    }

    pub fn registerBuiltins(*_): RaiiColError!void {
        // 1. Builtin meta definitions
        const meta_only: [1]([]const u8) = ["meta"];
        _.registerBuiltinMeta("target", &meta_only, true)?;
        _.registerBuiltinMeta("once", &meta_only, true)?;
        const reflect_t: [2]([]const u8) = [ "class", "struct" ];
        _.registerBuiltinMeta("reflect", &reflect_t, true)?;
        const all_meta_t: [8]([]const u8) = [
            "class", "struct", "function", "method", "field", "param", "trait", "enum",
        ];
        _.registerBuiltinMeta("meta", &all_meta_t, false)?;

        // 2. Builtin derive macro names (sentinel NO_NODE = builtin derive handler)
        const builtin_macros: [11]([]const u8) = [
            "Json", "Table", "Copy", "Clone", "ToString",
            "PartialEq", "Eq", "Comparable", "Hash", "Debug", "Default",
        ];
        let mi: usize = 0;
        while (mi < builtin_macros.len) : (mi += 1) {
            _.macro_defs.put(builtin_macros[mi], NO_NODE)?;
        }

        // 3. Builtin classes & RAII prelude types
        const plain_classes: [17]([]const u8) = [
            "RegExp", "Set", "Map", "Dict", "Box",
            "Task", "Event", "EventEmitter", "VecDeque",
            "BinaryHeap", "BTreeMap", "BTreeSet", "HashMap", "HashSet",
            "Atomic", "Shared", "Allocator",
        ];
        let ci: usize = 0;
        while (ci < plain_classes.len) : (ci += 1) {
            * = _.registerBuiltinClass(plain_classes[ci], false, false, false, false)?;
        }
        const raii_classes: [6]([]const u8) = [
            "ManagedVec", "OwnedBytes", "OwnedStr", "ManagedStringMap", "ManagedAutoMap", "CpVec",
        ];
        let ri: usize = 0;
        while (ri < raii_classes.len) : (ri += 1) {
            * = _.registerBuiltinClass(raii_classes[ri], false, false, false, true)?;
        }

        // Error / Err with fields `code: i32`, `msg: string`
        let err_fields = ManagedVec<SemaField>.init(_.alloc);
        err_fields.push(SemaField{ name: _.ty_pool.internStr("code")?, ty: TY_I32, is_pub: true })?;
        err_fields.push(SemaField{ name: _.ty_pool.internStr("msg")?, ty: TY_STRING, is_pub: true })?;
        const err_field_range = _.ty_pool.pushFieldList(err_fields.asSlice())?;
        const err_idx = _.registerBuiltinClass("Error", false, false, false, false)?;
        _.class_infos.items[err_idx as usize].fields = err_field_range;
        _.classes.put("Err", err_idx)?;
        _.defineGlobal("Err", SymbolKind{ Class: err_idx }, Span.empty())?;

        * = _.registerBuiltinClass("JSON", true, true, false, false)?;

        // Reflect info classes
        const reflect_classes: [3]([]const u8) = [ "TypeInfo", "FieldInfo", "MethodInfo" ];
        let rci: usize = 0;
        while (rci < reflect_classes.len) : (rci += 1) {
            * = _.registerBuiltinClass(reflect_classes[rci], false, false, true, false)?;
        }

        // 4. Builtin global bindings (`std`, `builtin`)
        const const_any = SymbolKind{
            Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Const, ownership: OwnershipState.Owned },
        };
        _.defineGlobal("std", const_any, Span.empty())?;
        _.defineGlobal("builtin", const_any, Span.empty())?;

        // 5. Builtin functions & compiler intrinsics
        const task_ty = _.ty_pool.mkRef("Task")?;
        _.registerBuiltinFunc("spawn", task_ty, false)?;
        _.registerBuiltinFunc("@task_spawn", task_ty, false)?;
        _.registerBuiltinFunc("@task_spawn_cpu", task_ty, false)?;
        _.registerBuiltinFunc("join", TY_ANY, true)?;
        _.registerBuiltinFunc("@task_join", TY_ANY, true)?;
        _.registerBuiltinFunc("@create_pending_task", task_ty, false)?;
        _.registerBuiltinFunc("@complete_task", TY_VOID, false)?;
        _.registerBuiltinFunc("drop", TY_VOID, false)?;
        _.registerBuiltinFunc("@print", TY_VOID, false)?;
        _.registerBuiltinFunc("@panic", TY_VOID, false)?;
    }

    // ------------------------------------------------------------------------
    // Context & Scope Management
    // ------------------------------------------------------------------------

    pub fn isInUnsafe(): bool {
        return _.in_unsafe || _.current_fn_is_unsafe || _.unsafe_depth > 0;
    }

    pub fn enterUnsafe(*_) {
        _.unsafe_depth += 1;
        _.in_unsafe = true;
    }

    pub fn exitUnsafe(*_) {
        if (_.unsafe_depth > 0) _.unsafe_depth -= 1;
        _.in_unsafe = _.current_fn_is_unsafe || _.unsafe_depth > 0;
    }

    pub fn enterLoop(*_) {
        _.loop_depth += 1;
        _.in_loop = true;
    }

    pub fn exitLoop(*_) {
        if (_.loop_depth > 0) _.loop_depth -= 1;
        _.in_loop = _.loop_depth > 0;
    }

    pub fn currentScopeDepth(): u32 {
        if (_.scopes.len == 0) return 0;
        return (_.scopes.len - 1) as u32;
    }

    pub fn enterScope(*_): RaiiColError!void {
        const depth = _.scopes.len as u32;
        _.scopes.push(Scope{
            depth: depth,
            sym_start: _.scope_entries.len as u32,
            len_start: _.known_lengths.len as u32,
            const_int_start: _.const_ints.len as u32,
        })?;
    }

    pub fn exitScope(*_) {
        if (_.scopes.len <= 1) return;
        if (mark := _.scopes.pop()) {
            _.scope_entries.truncate(mark.sym_start as usize);
            _.known_lengths.truncate(mark.len_start as usize);
            _.const_ints.truncate(mark.const_int_start as usize);
        }
    }

    pub fn defineGlobal(*_, name: []const u8, kind: SymbolKind, span: Span): RaiiColError!void {
        if (existing_idx := _.global_symbols.get(name)) {
            _.scope_entries.items[existing_idx as usize].kind = kind;
            _.scope_entries.items[existing_idx as usize].span = span;
            return;
        }
        const sname = _.ty_pool.internStr(name)?;
        const idx = _.scope_entries.len as u32;
        _.scope_entries.push(SymbolInfo{ name: sname, scope_depth: 0, span: span, kind: kind })?;
        _.global_symbols.put(name, idx)?;
    }

    pub fn define(*_, name: []const u8, kind: SymbolKind, span: Span): RaiiColError!void {
        const depth = _.currentScopeDepth();
        if (depth == 0) {
            _.defineGlobal(name, kind, span)?;
            return;
        }
        const frame = _.scopes.items[depth as usize];
        let i: usize = frame.sym_start as usize;
        while (i < _.scope_entries.len) : (i += 1) {
            if (std.mem.eql(u8, _.ty_pool.strSlice(_.scope_entries.items[i].name), name)) {
                _.scope_entries.items[i].kind = kind;
                _.scope_entries.items[i].span = span;
                return;
            }
        }
        const sname = _.ty_pool.internStr(name)?;
        _.scope_entries.push(SymbolInfo{ name: sname, scope_depth: depth, span: span, kind: kind })?;
    }

    pub fn isDefinedInCurrentScope(name: []const u8): bool {
        const depth = _.currentScopeDepth();
        if (depth == 0) return _.global_symbols.contains(name);
        const frame = _.scopes.items[depth as usize];
        let i: usize = frame.sym_start as usize;
        while (i < _.scope_entries.len) : (i += 1) {
            if (std.mem.eql(u8, _.ty_pool.strSlice(_.scope_entries.items[i].name), name)) {
                return true;
            }
        }
        return false;
    }

    pub fn lookup(name: []const u8): SymbolKind? {
        if (_.scopes.len > 1) {
            const local_start = _.scopes.items[1].sym_start as usize;
            let i: usize = _.scope_entries.len;
            while (i > local_start) {
                i -= 1;
                if (std.mem.eql(u8, _.ty_pool.strSlice(_.scope_entries.items[i].name), name)) {
                    return _.scope_entries.items[i].kind;
                }
            }
        }
        if (gidx := _.global_symbols.get(name)) {
            return _.scope_entries.items[gidx as usize].kind;
        }
        return null;
    }

    pub fn lookupEntryPtr(*_, name: []const u8): (*SymbolInfo)? {
        if (_.scopes.len > 1) {
            const local_start = _.scopes.items[1].sym_start as usize;
            let i: usize = _.scope_entries.len;
            while (i > local_start) {
                i -= 1;
                if (std.mem.eql(u8, _.ty_pool.strSlice(_.scope_entries.items[i].name), name)) {
                    return &_.scope_entries.items[i];
                }
            }
        }
        if (gidx := _.global_symbols.get(name)) {
            return &_.scope_entries.items[gidx as usize];
        }
        return null;
    }

    pub fn setVarOwnership(*_, name: []const u8, state: OwnershipState): bool {
        if (entry := _.lookupEntryPtr(name)) {
            switch (entry.kind) {
                .Var => |v| {
                    let updated = v;
                    updated.ownership = state;
                    entry.kind = SymbolKind{ Var: updated };
                    return true;
                },
                else => return false,
            }
        }
        return false;
    }

    pub fn getVarOwnership(name: []const u8): OwnershipState? {
        if (sym := _.lookup(name)) {
            switch (sym) {
                .Var => |v| return v.ownership,
                else => return null,
            }
        }
        return null;
    }

    pub fn collectKnownSymbols(out: *ManagedVec<[]const u8>): RaiiColError!void {
        let i: usize = 0;
        while (i < _.scope_entries.len) : (i += 1) {
            out.push(_.ty_pool.strSlice(_.scope_entries.items[i].name))?;
        }
    }

    // ------------------------------------------------------------------------
    // Known-Length, Const-Int & Function-Param Scope Stacks
    // ------------------------------------------------------------------------

    pub fn getKnownLength(name: []const u8): usize? {
        let i: usize = _.known_lengths.len;
        while (i > 0) {
            i -= 1;
            const entry = _.known_lengths.items[i];
            if (entry.active && std.mem.eql(u8, _.ty_pool.strSlice(entry.name), name)) {
                return entry.len;
            }
        }
        return null;
    }

    pub fn setKnownLength(*_, name: []const u8, len: usize): RaiiColError!void {
        const start = if (_.scopes.len > 0) (_.scopes.items[_.scopes.len - 1].len_start as usize) else 0;
        let i: usize = start;
        while (i < _.known_lengths.len) : (i += 1) {
            if (std.mem.eql(u8, _.ty_pool.strSlice(_.known_lengths.items[i].name), name)) {
                _.known_lengths.items[i].len = len;
                _.known_lengths.items[i].active = true;
                return;
            }
        }
        const s = _.ty_pool.internStr(name)?;
        _.known_lengths.push(KnownLenEntry{ name: s, len: len, active: true })?;
    }

    pub fn clearKnownLength(*_, name: []const u8) {
        let i: usize = 0;
        while (i < _.known_lengths.len) : (i += 1) {
            if (std.mem.eql(u8, _.ty_pool.strSlice(_.known_lengths.items[i].name), name)) {
                _.known_lengths.items[i].active = false;
            }
        }
    }

    pub fn getConstInt(name: []const u8): i64? {
        let i: usize = _.const_ints.len;
        while (i > 0) {
            i -= 1;
            const entry = _.const_ints.items[i];
            if (std.mem.eql(u8, _.ty_pool.strSlice(entry.name), name)) {
                return entry.val;
            }
        }
        return null;
    }

    pub fn setConstInt(*_, name: []const u8, val: i64): RaiiColError!void {
        const start = if (_.scopes.len > 0) (_.scopes.items[_.scopes.len - 1].const_int_start as usize) else 0;
        let i: usize = start;
        while (i < _.const_ints.len) : (i += 1) {
            if (std.mem.eql(u8, _.ty_pool.strSlice(_.const_ints.items[i].name), name)) {
                _.const_ints.items[i].val = val;
                return;
            }
        }
        const s = _.ty_pool.internStr(name)?;
        _.const_ints.push(ConstIntEntry{ name: s, val: val })?;
    }

    pub fn evalIntExpr(expr_id: ExprId): i64? {
        return _.evalIntExprDepth(expr_id, 0);
    }

    fn evalIntExprDepth(expr_id: ExprId, depth: u32): i64? {
        if (expr_id == NO_NODE || depth >= 64) return null;
        switch (_.pool.getExpr(expr_id)) {
            .Lit => |lit| {
                switch (lit) {
                    .Int => |n| {
                        if (n >= -9223372036854775808 && n <= 9223372036854775807) {
                            return n as i64;
                        }
                        return null;
                    },
                    else => return null,
                }
            },
            .Ident => |id| return _.getConstInt(_.pool.identText(_.source, id)),
            .Neg => |inner| {
                if (v := _.evalIntExprDepth(inner, depth + 1)) return 0 -% v;
                return null;
            },
            .Bin => |bin| {
                const is_int_op = switch (bin.op) {
                    .Add, .Sub, .Mul, .Div, .Mod, .Shl, .Shr, .BitAnd, .BitOr, .BitXor => true,
                    else => false,
                };
                if (!is_int_op) return null;
                const l = _.evalIntExprDepth(bin.left, depth + 1) orelse return null;
                const r = _.evalIntExprDepth(bin.right, depth + 1) orelse return null;
                return switch (bin.op) {
                    .Add => l +% r,
                    .Sub => l -% r,
                    .Mul => l *% r,
                    .Div => if (r != 0) @divTrunc(l, r) else null,
                    .Mod => if (r != 0) @rem(l, r) else null,
                    .Shl => if (r >= 0 && r < 64) (l << (r as u6)) else null,
                    .Shr => if (r >= 0 && r < 64) (l >> (r as u6)) else null,
                    .BitAnd => l & r,
                    .BitOr => l | r,
                    .BitXor => l ^ r,
                    else => null,
                };
            },
            else => return null,
        }
    }

    pub fn pushFnParamScope(*_): RaiiColError!void {
        _.fn_param_marks.push(_.fn_params.len as u32)?;
    }

    pub fn popFnParamScope(*_) {
        if (mark := _.fn_param_marks.pop()) {
            _.fn_params.truncate(mark as usize);
        }
    }

    pub fn addFnParam(*_, name: []const u8): RaiiColError!void {
        _.fn_params.push(_.ty_pool.internStr(name)?)?;
    }

    pub fn isReadOnlyFnParam(name: []const u8): bool {
        if (_.fn_param_marks.len == 0) return false;
        const start = _.fn_param_marks.items[_.fn_param_marks.len - 1] as usize;
        let i: usize = start;
        while (i < _.fn_params.len) : (i += 1) {
            if (std.mem.eql(u8, _.ty_pool.strSlice(_.fn_params.items[i]), name)) return true;
        }
        return false;
    }

    // ------------------------------------------------------------------------
    // AST -> SemaType & Declaration Registration Helpers
    // ------------------------------------------------------------------------

    pub fn astTypeToSemaType(*_, ast_ty: TypeId): RaiiColError!SemaTypeId {
        return _.ty_pool.fromAstType(_.pool, _.source, ast_ty);
    }

    pub fn registerClassFromAst(*_, cls_id: ClassId): RaiiColError!u32 {
        const cls = _.pool.getClass(cls_id);
        const cname = _.pool.identText(_.source, cls.ident);
        const sname = _.ty_pool.internStr(cname)?;
        let ext_s = SemaStr.empty();
        if (ext := cls.extends) {
            ext_s = _.ty_pool.internStr(_.pool.identText(_.source, ext))?;
        }

        // Implements
        const imp_ids = _.pool.getIdSlice(cls.implements);
        let imp_strs = ManagedVec<SemaStr>.init(_.alloc);
        let i: usize = 0;
        while (i < imp_ids.len) : (i += 1) {
            const id = _.pool.getIdent(imp_ids[i]);
            imp_strs.push(_.ty_pool.internStr(_.pool.identText(_.source, id))?)?;
        }
        const imp_range = _.ty_pool.pushStrList(imp_strs.asSlice())?;

        // Fields
        const fld_ids = _.pool.getIdSlice(cls.fields);
        let fld_vec = ManagedVec<SemaField>.init(_.alloc);
        let fi: usize = 0;
        while (fi < fld_ids.len) : (fi += 1) {
            const f: Field = _.pool.getField(fld_ids[fi]);
            fld_vec.push(SemaField{
                name: _.ty_pool.internStr(_.pool.identText(_.source, f.ident))?,
                ty: _.astTypeToSemaType(f.ty)?,
                is_pub: f.is_pub,
                is_static: f.is_static,
                has_default: f.default_expr != NO_NODE,
                span: f.span,
            })?;
        }
        const fld_range = _.ty_pool.pushFieldList(fld_vec.asSlice())?;

        // Methods & destructor detection
        const m_ids = _.pool.getIdSlice(cls.methods);
        let m_strs = ManagedVec<SemaStr>.init(_.alloc);
        let has_dtor = false;
        let dtor_kind = SemaStr.empty();
        let mi: usize = 0;
        while (mi < m_ids.len) : (mi += 1) {
            const fn_node = _.pool.getFunc(m_ids[mi]);
            const mname = _.pool.identText(_.source, fn_node.ident);
            m_strs.push(_.ty_pool.internStr(mname)?)?;
            if (std.mem.eql(u8, mname, "~init") || std.mem.eql(u8, mname, "deinit")) {
                has_dtor = true;
                dtor_kind = _.ty_pool.internStr(mname)?;
            }
        }
        const m_range = _.ty_pool.pushStrList(m_strs.asSlice())?;

        // Meta flags
        const meta_ids = _.pool.getIdSlice(cls.meta);
        let has_reflect = false;
        let has_json = false;
        let is_val = false;
        let ti: usize = 0;
        while (ti < meta_ids.len) : (ti += 1) {
            const m = _.pool.getMetaItem(meta_ids[ti]);
            const mname = _.pool.identText(_.source, m.name);
            if (std.mem.eql(u8, mname, "reflect")) has_reflect = true;
            if (std.mem.eql(u8, mname, "Json")) has_json = true;
            if (std.mem.eql(u8, mname, "value") || std.mem.eql(u8, mname, "packed") || std.mem.eql(u8, mname, "extern")) {
                is_val = true;
            }
        }

        const info = ClassInfo{
            name: sname,
            class_id: cls_id,
            extends: ext_s,
            implements: imp_range,
            fields: fld_range,
            method_names: m_range,
            has_destructor: has_dtor,
            dtor_kind: dtor_kind,
            has_reflect: has_reflect,
            has_json_macro: has_json,
            is_static: cls.is_static,
            is_union: cls.is_union,
            is_ref: cls.is_ref,
            is_pub: cls.is_pub,
            is_value: is_val,
            span: cls.span,
        };

        let idx: u32 = 0;
        if (existing := _.classes.get(cname)) {
            idx = existing;
            _.class_infos.items[idx as usize] = info;
        } else {
            idx = _.class_infos.len as u32;
            _.class_infos.push(info)?;
            _.classes.put(cname, idx)?;
        }
        const sym = SymbolKind{ Class: idx };
        _.define(cname, sym, cls.ident.span)?;
        _.symbol_map.put(spanKey(cls.ident.span), sym)?;
        return idx;
    }

    pub fn registerEnumFromAst(*_, en_id: EnumDeclId): RaiiColError!u32 {
        const en = _.pool.getEnum(en_id);
        const ename = _.pool.identText(_.source, en.ident);
        const sname = _.ty_pool.internStr(ename)?;

        const v_ids = _.pool.getIdSlice(en.variants);
        let v_strs = ManagedVec<SemaStr>.init(_.alloc);
        let vi: usize = 0;
        while (vi < v_ids.len) : (vi += 1) {
            const v = _.pool.getEnumVariant(v_ids[vi]);
            v_strs.push(_.ty_pool.internStr(_.pool.identText(_.source, v.ident))?)?;
        }
        const v_range = _.ty_pool.pushStrList(v_strs.asSlice())?;

        const m_ids = _.pool.getIdSlice(en.methods);
        let m_strs = ManagedVec<SemaStr>.init(_.alloc);
        let mi: usize = 0;
        while (mi < m_ids.len) : (mi += 1) {
            const f = _.pool.getFunc(m_ids[mi]);
            m_strs.push(_.ty_pool.internStr(_.pool.identText(_.source, f.ident))?)?;
        }
        const m_range = _.ty_pool.pushStrList(m_strs.asSlice())?;

        const tag_ty = if (en.tag_type != NO_NODE) _.astTypeToSemaType(en.tag_type)? else NO_SEMA_TYPE;
        const info = EnumInfo{
            name: sname,
            enum_id: en_id,
            variant_names: v_range,
            method_names: m_range,
            tag_ty: tag_ty,
            span: en.span,
        };
        let idx: u32 = 0;
        if (existing := _.enums.get(ename)) {
            idx = existing;
            _.enum_infos.items[idx as usize] = info;
        } else {
            idx = _.enum_infos.len as u32;
            _.enum_infos.push(info)?;
            _.enums.put(ename, idx)?;
        }
        const sym = SymbolKind{ Enum: idx };
        _.define(ename, sym, en.ident.span)?;
        _.symbol_map.put(spanKey(en.ident.span), sym)?;
        return idx;
    }

    pub fn registerTraitFromAst(*_, tr_id: TraitDeclId): RaiiColError!u32 {
        const tr = _.pool.getTrait(tr_id);
        const tname = _.pool.identText(_.source, tr.ident);
        const sname = _.ty_pool.internStr(tname)?;

        const m_ids = _.pool.getIdSlice(tr.methods);
        let req_strs = ManagedVec<SemaStr>.init(_.alloc);
        let all_strs = ManagedVec<SemaStr>.init(_.alloc);
        let i: usize = 0;
        while (i < m_ids.len) : (i += 1) {
            const ms = _.pool.getMethodSig(m_ids[i]);
            const ms_name = _.ty_pool.internStr(_.pool.identText(_.source, ms.ident))?;
            all_strs.push(ms_name)?;
            if (ms.default_body == null) {
                req_strs.push(ms_name)?;
            }
        }
        const info = TraitInfo{
            name: sname,
            trait_id: tr_id,
            required_methods: _.ty_pool.pushStrList(req_strs.asSlice())?,
            all_methods: _.ty_pool.pushStrList(all_strs.asSlice())?,
            span: tr.span,
        };
        let idx: u32 = 0;
        if (existing := _.traits.get(tname)) {
            idx = existing;
            _.trait_infos.items[idx as usize] = info;
        } else {
            idx = _.trait_infos.len as u32;
            _.trait_infos.push(info)?;
            _.traits.put(tname, idx)?;
        }
        const sym = SymbolKind{ Trait: idx };
        _.define(tname, sym, tr.ident.span)?;
        _.symbol_map.put(spanKey(tr.ident.span), sym)?;
        return idx;
    }

    pub fn registerImplFromAst(*_, imp_id: ImplDeclId): RaiiColError!void {
        const imp = _.pool.getImpl(imp_id);
        const m_ids = _.pool.getIdSlice(imp.methods);
        let m_strs = ManagedVec<SemaStr>.init(_.alloc);
        let i: usize = 0;
        while (i < m_ids.len) : (i += 1) {
            const f = _.pool.getFunc(m_ids[i]);
            m_strs.push(_.ty_pool.internStr(_.pool.identText(_.source, f.ident))?)?;
        }
        _.impls.push(ImplInfo{
            impl_id: imp_id,
            trait_name: _.ty_pool.internStr(_.pool.identText(_.source, imp.trait_name))?,
            target_name: _.ty_pool.internStr(_.pool.identText(_.source, imp.target_name))?,
            method_names: _.ty_pool.pushStrList(m_strs.asSlice())?,
            span: imp.span,
        })?;
    }

    pub fn registerFuncFromAst(*_, fn_id: FuncId): RaiiColError!u32 {
        const f = _.pool.getFunc(fn_id);
        const fname = _.pool.identText(_.source, f.ident);
        const sname = _.ty_pool.internStr(fname)?;
        const p_ids = _.pool.getIdSlice(f.params);
        let p_tys = ManagedVec<SemaTypeId>.init(_.alloc);
        let i: usize = 0;
        while (i < p_ids.len) : (i += 1) {
            const p = _.pool.getParam(p_ids[i]);
            p_tys.push(_.astTypeToSemaType(p.ty)?)?;
        }
        const ret_ty = if (f.return_type != NO_NODE) _.astTypeToSemaType(f.return_type)? else NO_SEMA_TYPE;
        const sig = FuncSig{
            name: sname,
            func_id: fn_id,
            params: _.ty_pool.pushTypeList(p_tys.asSlice())?,
            ret: ret_ty,
            is_async: f.is_async,
            is_unsafe: f.is_unsafe,
            is_static: f.is_static,
            is_pub: f.is_pub,
            span: f.span,
        };
        let idx: u32 = 0;
        if (existing := _.functions.get(fname)) {
            idx = existing;
            _.func_sigs.items[idx as usize] = sig;
        } else {
            idx = _.func_sigs.len as u32;
            _.func_sigs.push(sig)?;
            _.functions.put(fname, idx)?;
        }
        const sym = SymbolKind{ Func: idx };
        _.define(fname, sym, f.ident.span)?;
        _.symbol_map.put(spanKey(f.ident.span), sym)?;
        return idx;
    }

    pub fn registerImportedDecl(*_, decl_id: DeclId): RaiiColError!void {
        if (decl_id == NO_NODE) return;
        switch (_.pool.getDecl(decl_id)) {
            .Class => |cid| { * = _.registerClassFromAst(cid)?; },
            .Trait => |tid| { * = _.registerTraitFromAst(tid)?; },
            .Enum => |eid| { * = _.registerEnumFromAst(eid)?; },
            .Func => |fid| { * = _.registerFuncFromAst(fid)?; },
            .TypeAlias => |ta_id| {
                const ta = _.pool.getTypeAlias(ta_id);
                const tname = _.pool.identText(_.source, ta.ident);
                const target = _.astTypeToSemaType(ta.target_ty)?;
                _.type_aliases.put(tname, target)?;
                if (!_.global_symbols.contains(tname)) {
                    _.defineGlobal(tname, SymbolKind{
                        Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Const },
                    }, ta.ident.span)?;
                }
            },
            .Dec => |did| {
                const d = _.pool.getDecDef(did);
                const dname = _.pool.identText(_.source, d.ident);
                _.dec_defs.put(dname, did)?;
                const p_ids = _.pool.getIdSlice(d.params);
                let p_tys = ManagedVec<SemaTypeId>.init(_.alloc);
                let i: usize = 0;
                while (i < p_ids.len) : (i += 1) {
                    p_tys.push(_.astTypeToSemaType(_.pool.getParam(p_ids[i]).ty)?)?;
                }
                const ret_ty = if (d.return_type != NO_NODE) _.astTypeToSemaType(d.return_type)? else NO_SEMA_TYPE;
                const idx = _.func_sigs.len as u32;
                _.func_sigs.push(FuncSig{
                    name: _.ty_pool.internStr(dname)?,
                    params: _.ty_pool.pushTypeList(p_tys.asSlice())?,
                    ret: ret_ty,
                    span: d.span,
                })?;
                _.defineGlobal(dname, SymbolKind{ Func: idx }, d.ident.span)?;
            },
            .Macro => |mid| {
                const m = _.pool.getMacroDef(mid);
                _.macro_defs.put(_.pool.identText(_.source, m.ident), mid)?;
            },
            else => {},
        }
    }

    pub fn registerImportedVar(*_, v: VarDecl): RaiiColError!void {
        if (v.pat == NO_NODE) return;
        switch (_.pool.getPattern(v.pat)) {
            .Ident => |id| {
                const vname = _.pool.identText(_.source, id);
                if (v.kind == VarDeclKind.Const && v.ty == NO_NODE && v.init_expr != NO_NODE) {
                    if (alias_ty := _.extractConstTypeAlias(v.init_expr)?) {
                        _.type_aliases.put(vname, alias_ty)?;
                    }
                }
                const ty = if (v.ty != NO_NODE) _.astTypeToSemaType(v.ty)? else TY_ANY;
                _.defineGlobal(vname, SymbolKind{
                    Var: VarState{ ty: ty, kind: v.kind, is_mut: v.kind == VarDeclKind.Let, decl_span: id.span },
                }, id.span)?;
            },
            else => {},
        }
    }

    pub fn extractConstTypeAlias(*_, init_expr: ExprId): RaiiColError!SemaTypeId? {
        if (init_expr == NO_NODE) return null;
        switch (_.pool.getExpr(init_expr)) {
            .TypeVal => |tv| return _.astTypeToSemaType(tv.target_ty)?,
            .Ident => |id| {
                const name = _.pool.identText(_.source, id);
                if (std.mem.eql(u8, name, "u8")) return TY_U8;
                if (std.mem.eql(u8, name, "i8")) return TY_I8;
                if (std.mem.eql(u8, name, "u16")) return TY_U16;
                if (std.mem.eql(u8, name, "i16")) return TY_I16;
                if (std.mem.eql(u8, name, "u32")) return TY_U32;
                if (std.mem.eql(u8, name, "i32")) return TY_I32;
                if (std.mem.eql(u8, name, "u64")) return TY_U64;
                if (std.mem.eql(u8, name, "i64")) return TY_I64;
                if (std.mem.eql(u8, name, "u128")) return TY_U128;
                if (std.mem.eql(u8, name, "i128")) return TY_I128;
                if (std.mem.eql(u8, name, "usize")) return TY_USIZE;
                if (std.mem.eql(u8, name, "isize")) return TY_ISIZE;
                if (std.mem.eql(u8, name, "f32")) return TY_F32;
                if (std.mem.eql(u8, name, "f64")) return TY_F64;
                if (std.mem.eql(u8, name, "bool")) return TY_BOOL;
                if (std.mem.eql(u8, name, "string")) return TY_STRING;
                if (std.mem.eql(u8, name, "void")) return TY_VOID;
                if (std.mem.eql(u8, name, "cstr")) return TY_CSTR;
                if (existing := _.type_aliases.get(name)) return existing;
                if (_.classes.contains(name)) return _.ty_pool.mkRef(name)?;
                return null;
            },
            else => return null,
        }
    }

    pub fn extractZigCodeSymbols(*_, stmt_id: StmtId): RaiiColError!void {
        if (stmt_id == NO_NODE) return;
        switch (_.pool.getStmt(stmt_id)) {
            .Expr => |eid| {
                if (eid != NO_NODE) {
                    switch (_.pool.getExpr(eid)) {
                        .Zig => |z| _.registerZigBlockSymbols(_.pool.strSlice(_.source, z.code))?,
                        else => {},
                    }
                }
            },
            .Block => |b| {
                const sids = _.pool.getIdSlice(b.body);
                let i: usize = 0;
                while (i < sids.len) : (i += 1) { _.extractZigCodeSymbols(sids[i])?; }
            },
            .UnsafeBlock => |b| {
                const sids = _.pool.getIdSlice(b.body);
                let i: usize = 0;
                while (i < sids.len) : (i += 1) { _.extractZigCodeSymbols(sids[i])?; }
            },
            else => {},
        }
    }

    pub fn registerZigBlockSymbols(*_, code: []const u8): RaiiColError!void {
        let pos: usize = 0;
        while (pos < code.len) {
            let end = pos;
            while (end < code.len && code[end] != '\n') : (end += 1) {}
            const raw = code[pos..end];
            pos = if (end < code.len) (end + 1) else code.len;
            const trimmed = std.mem.trim(u8, raw, " \t\r");
            const stripped = if (std.mem.startsWith(u8, trimmed, "pub "))
                std.mem.trimStart(u8, trimmed[4..], " \t")
            else
                trimmed;
            let rest: []const u8 = &.{};
            let is_var = false;
            if (std.mem.startsWith(u8, stripped, "const ")) {
                rest = stripped[6..];
            } else if (std.mem.startsWith(u8, stripped, "var ")) {
                rest = stripped[4..];
                is_var = true;
            } else if (std.mem.startsWith(u8, stripped, "fn ")) {
                rest = stripped[3..];
            } else if (std.mem.startsWith(u8, stripped, "extern fn ")) {
                rest = stripped[10..];
            } else if (std.mem.startsWith(u8, stripped, "extern \"c\" fn ")) {
                rest = stripped[14..];
            } else {
                continue;
            }
            let id_end: usize = 0;
            while (id_end < rest.len) : (id_end += 1) {
                const c = rest[id_end];
                const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
                if (!ok) break;
            }
            if (id_end > 0) {
                const ident = rest[0..id_end];
                _.defineGlobal(ident, SymbolKind{
                    Var: VarState{
                        ty: TY_ANY,
                        kind: if (is_var) VarDeclKind.Let else VarDeclKind.Const,
                        is_mut: is_var,
                    },
                }, Span.empty())?;
            }
        }
    }

    // ------------------------------------------------------------------------
    // Conditional Compilation (`@if (COND)` & `@cfg(...)`) — 1:1 with `mod.rs`
    // ------------------------------------------------------------------------

    pub fn evalCfgExpr(expr_id: ExprId, bool_consts: *ManagedStringMap<bool>): bool {
        if (expr_id == NO_NODE) return true;
        switch (_.pool.getExpr(expr_id)) {
            .Lit => |lit| {
                switch (lit) {
                    .Bool => |b| return b,
                    else => return true,
                }
            },
            .Ident => |id| {
                const name = _.pool.identText(_.source, id);
                if (std.mem.eql(u8, name, "true")) return true;
                if (std.mem.eql(u8, name, "false")) return false;
                if (v := bool_consts.get(name)) return v;
                return false;
            },
            .Builtin => |b| {
                const bname = _.pool.strSlice(_.source, b.name);
                const args = _.pool.getIdSlice(b.args);
                if (std.mem.eql(u8, bname, "@not") && args.len == 1) {
                    return !_.evalCfgExpr(args[0], bool_consts);
                }
                return true;
            },
            .Bin => |bin| {
                return switch (bin.op) {
                    .LogicalAnd => _.evalCfgExpr(bin.left, bool_consts) && _.evalCfgExpr(bin.right, bool_consts),
                    .LogicalOr => _.evalCfgExpr(bin.left, bool_consts) || _.evalCfgExpr(bin.right, bool_consts),
                    .Eq => _.evalCfgExpr(bin.left, bool_consts) == _.evalCfgExpr(bin.right, bool_consts),
                    .NotEq => _.evalCfgExpr(bin.left, bool_consts) != _.evalCfgExpr(bin.right, bool_consts),
                    else => true,
                };
            },
            .Call => |call| {
                if (call.callee == NO_NODE) return true;
                switch (_.pool.getExpr(call.callee)) {
                    .Ident => |callee_id| {
                        const cname = _.pool.identText(_.source, callee_id);
                        const args = _.pool.getIdSlice(call.args);
                        if (std.mem.eql(u8, cname, "not") && args.len == 1) {
                            return !_.evalCfgExpr(args[0], bool_consts);
                        }
                        if (std.mem.eql(u8, cname, "all")) {
                            let i: usize = 0;
                            while (i < args.len) : (i += 1) {
                                if (!_.evalCfgExpr(args[i], bool_consts)) return false;
                            }
                            return true;
                        }
                        if (std.mem.eql(u8, cname, "any")) {
                            let i: usize = 0;
                            while (i < args.len) : (i += 1) {
                                if (_.evalCfgExpr(args[i], bool_consts)) return true;
                            }
                            return false;
                        }
                        if (std.mem.eql(u8, cname, "os") && args.len == 1) {
                            switch (_.pool.getExpr(args[0])) {
                                .Lit => |lit| {
                                    switch (lit) {
                                        .Str => |sref| {
                                            return std.ascii.eqlIgnoreCase(_.pool.strSlice(_.source, sref), "linux");
                                        },
                                        else => {},
                                    }
                                },
                                else => {},
                            }
                        }
                        return true;
                    },
                    else => return true,
                }
            },
            else => return true,
        }
    }

    pub fn metaCfgEnabled(meta_range: IdRange, bool_consts: *ManagedStringMap<bool>): bool {
        const m_ids = _.pool.getIdSlice(meta_range);
        let i: usize = 0;
        while (i < m_ids.len) : (i += 1) {
            const m = _.pool.getMetaItem(m_ids[i]);
            if (std.mem.eql(u8, _.pool.identText(_.source, m.name), "cfg")) {
                const a_ids = _.pool.getIdSlice(m.args);
                let j: usize = 0;
                while (j < a_ids.len) : (j += 1) {
                    const enabled = switch (_.pool.getMetaArg(a_ids[j])) {
                        .Positional => |eid| _.evalCfgExpr(eid, bool_consts),
                        .Named => |na| _.evalCfgExpr(na.val, bool_consts),
                    };
                    if (!enabled) return false;
                }
            }
        }
        return true;
    }

    pub fn evaluateCfgItems(*_, mod: *Module): RaiiColError!void {
        let bool_consts = ManagedStringMap<bool>.init(_.alloc);
        const raw_items = _.pool.getIdSlice(mod.body);
        let i: usize = 0;
        while (i < raw_items.len) : (i += 1) {
            switch (_.pool.getItem(raw_items[i])) {
                .Stmt => |sid| {
                    switch (_.pool.getStmt(sid)) {
                        .Var => |vid| {
                            const v = _.pool.getVarDecl(vid);
                            if (v.kind == VarDeclKind.Const && v.pat != NO_NODE && v.init_expr != NO_NODE) {
                                switch (_.pool.getPattern(v.pat)) {
                                    .Ident => |id| {
                                        const is_bool_ty = v.ty != NO_NODE && _.pool.getType(v.ty) == .Bool;
                                        let is_bool_lit = false;
                                        switch (_.pool.getExpr(v.init_expr)) {
                                            .Lit => |lit| { is_bool_lit = lit == .Bool; },
                                            .Ident => |iid| {
                                                const txt = _.pool.identText(_.source, iid);
                                                is_bool_lit = std.mem.eql(u8, txt, "true") || std.mem.eql(u8, txt, "false");
                                            },
                                            else => {},
                                        }
                                        if (is_bool_ty || is_bool_lit) {
                                            const bval = _.evalCfgExpr(v.init_expr, &bool_consts);
                                            bool_consts.put(_.pool.identText(_.source, id), bval)?;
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
        let filtered = ManagedVec<u32>.init(_.alloc);
        _.filterCfgRange(mod.body, &bool_consts, &filtered)?;
        mod.body = _.pool.pushIdList(filtered.asSlice())?;
    }

    fn filterCfgRange(*_, range: IdRange, bool_consts: *ManagedStringMap<bool>, out: *ManagedVec<u32>): RaiiColError!void {
        const items = _.pool.getIdSlice(range);
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            const item_id = items[i];
            switch (_.pool.getItem(item_id)) {
                .Decl => |did| {
                    switch (_.pool.getDecl(did)) {
                        .CfgIf => |cid| {
                            const cfg = _.pool.getCfgIf(cid);
                            const branch = if (_.evalCfgExpr(cfg.cond, bool_consts)) cfg.then_items else cfg.else_items;
                            _.filterCfgRange(branch, bool_consts, out)?;
                        },
                        .Class => |cid| {
                            const cls = _.pool.getClass(cid);
                            if (_.metaCfgEnabled(cls.meta, bool_consts)) out.push(item_id)?;
                        },
                        .Enum => |eid| {
                            const en = _.pool.getEnum(eid);
                            if (_.metaCfgEnabled(en.meta, bool_consts)) out.push(item_id)?;
                        },
                        .Func => |fid| {
                            const f = _.pool.getFunc(fid);
                            if (_.metaCfgEnabled(f.meta, bool_consts)) out.push(item_id)?;
                        },
                        .Trait => |tid| {
                            const t = _.pool.getTrait(tid);
                            if (_.metaCfgEnabled(t.meta, bool_consts)) out.push(item_id)?;
                        },
                        .Impl => |iid| {
                            const imp = _.pool.getImpl(iid);
                            if (_.metaCfgEnabled(imp.meta, bool_consts)) out.push(item_id)?;
                        },
                        else => out.push(item_id)?,
                    }
                },
                else => out.push(item_id)?,
            }
        }
    }

    // ------------------------------------------------------------------------
    // AI-First 3-Part Semantic Diagnostic Emitters (1:1 with `SemaError::to_diagnostic`)
    // ------------------------------------------------------------------------

    pub fn emitDiag(
        *_,
        code: []const u8,
        msg: []const u8,
        span: Span,
        cause: []const u8,
        help: []const u8,
        suggestion: []const u8,
    ): RaiiColError!u32 {
        const idx = _.diags.add(code, msg)?;
        _.diags.setSpan(idx, span);
        if (cause.len > 0) _.diags.setCause(idx, cause)?;
        if (help.len > 0) _.diags.setHelp(idx, help)?;
        if (suggestion.len > 0) _.diags.setSuggestion(idx, suggestion)?;
        _.error_count += 1;
        return idx;
    }

    pub fn emitWarningDiag(
        *_,
        code: []const u8,
        msg: []const u8,
        span: Span,
        cause: []const u8,
        help: []const u8,
        suggestion: []const u8,
    ): RaiiColError!u32 {
        const idx = _.diags.addWarning(code, msg)?;
        _.diags.setSpan(idx, span);
        if (cause.len > 0) _.diags.setCause(idx, cause)?;
        if (help.len > 0) _.diags.setHelp(idx, help)?;
        if (suggestion.len > 0) _.diags.setSuggestion(idx, suggestion)?;
        return idx;
    }
}
