// cpc_cp/src/ast_pool.cp
// Contiguous Indexed Arena (`AstPool`) owning all AST node pools via cap:col
// `ManagedVec<T>` and `OwnedBytes` with deterministic, idempotent `~init()` RAII cleanup.
// Includes 1:1 ports of `Expr::span`, `Stmt::span`, `has_pipe_placeholder`,
// `substitute_pipe_placeholder`, and `transform_pipeline_rhs` from `cpc/src/ast.rs`.

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "./span.cp";
import {
    StrRef, IdRange, Ident,
    ModuleItemId, ImportStmtId, ImportSpecId, ExportStmtId, ExportSpecId,
    DeclId, FuncId, ClassId, TraitDeclId, ImplDeclId, EnumDeclId, EnumVariantId,
    InterfaceId, ErrorSetDeclId, MetaDefId, MetaParamId, MetaItemId, MetaArgId,
    DecDefId, MacroDefId, TypeAliasDeclId, CfgIfDeclId, FuzzDeclId, ContainerTestId,
    GenericParamId, ParamId, FieldId, MethodSigId,
    StmtId, VarDeclId, IfStmtId, WhileStmtId, ForStmtId, TryCatchStmtId,
    PatternId, EnumPatternId, ObjectPatPropId, RangePatternId,
    TypeId, ExprId,
    MemberExprId, MatchExprId, MatchArmId, SpawnExprId, IfExprId, ArrowExprId,
    EnumInitExprId, EnumInitFieldId, ObjectFieldId, TemplateLitId,
    CatchExprId, DowncastExprId, LabeledContinueExprId, LabeledBreakExprId,
    LabeledBlockExprId, IdentId, StrId,
    ModuleItem, ExportSpecifier, ExportStmt, ImportSpecifier, ImportStmt,
    CfgIfDecl, Decl, BlockStmt, FuzzDecl, TypeAliasDecl, MacroDef, DecDef,
    MetaDef, MetaParam, MetaItem, MetaArg, GenericParam,
    TraitDecl, ImplDecl, ContainerTest, EnumDecl, EnumVariant, ErrorSetDecl,
    Interface, Class, Function, Param, Field, MethodSig,
    VarDecl, IfStmt, WhileStmt, ForStmt, TryCatchStmt, Stmt,
    RangePattern, ObjectPatProp, EnumPattern, Pattern,
    TypeNode,
    BinExpr, CallExpr, MemberExpr, MatchExpr, MatchArm, SpawnExpr,
    CatchExpr, DowncastExpr, ArrayRepeatExpr, ObjectField, IndexExpr, ArrowExpr, EnumInitField, EnumInitExpr,
    TemplateLit, BorrowExpr, BuiltinCall, RangeExpr, CastExpr, IfExpr,
    LabeledContinueExpr, LabeledBreakExpr, LabeledBlockExpr,
    Expr
} from "./ast.cp";

/// Contiguous Indexed Arena owning every AST node pool and string buffer.
pub struct AstPool {
    pub alloc: std.mem.Allocator,
    pub string_pool: OwnedBytes,
    pub extra_ids: ManagedVec<u32>,
    pub strings: ManagedVec<StrRef>,
    pub idents: ManagedVec<Ident>,
    pub items: ManagedVec<ModuleItem>,
    pub imports: ManagedVec<ImportStmt>,
    pub import_specs: ManagedVec<ImportSpecifier>,
    pub exports: ManagedVec<ExportStmt>,
    pub export_specs: ManagedVec<ExportSpecifier>,
    pub decls: ManagedVec<Decl>,
    pub funcs: ManagedVec<Function>,
    pub classes: ManagedVec<Class>,
    pub traits: ManagedVec<TraitDecl>,
    pub impls: ManagedVec<ImplDecl>,
    pub enums: ManagedVec<EnumDecl>,
    pub enum_variants: ManagedVec<EnumVariant>,
    pub interfaces: ManagedVec<Interface>,
    pub error_sets: ManagedVec<ErrorSetDecl>,
    pub meta_defs: ManagedVec<MetaDef>,
    pub meta_params: ManagedVec<MetaParam>,
    pub meta_items: ManagedVec<MetaItem>,
    pub meta_args: ManagedVec<MetaArg>,
    pub dec_defs: ManagedVec<DecDef>,
    pub macro_defs: ManagedVec<MacroDef>,
    pub type_aliases: ManagedVec<TypeAliasDecl>,
    pub cfg_ifs: ManagedVec<CfgIfDecl>,
    pub fuzz_decls: ManagedVec<FuzzDecl>,
    pub container_tests: ManagedVec<ContainerTest>,
    pub generic_params: ManagedVec<GenericParam>,
    pub params: ManagedVec<Param>,
    pub fields: ManagedVec<Field>,
    pub method_sigs: ManagedVec<MethodSig>,
    pub stmts: ManagedVec<Stmt>,
    pub var_decls: ManagedVec<VarDecl>,
    pub if_stmts: ManagedVec<IfStmt>,
    pub while_stmts: ManagedVec<WhileStmt>,
    pub for_stmts: ManagedVec<ForStmt>,
    pub try_catches: ManagedVec<TryCatchStmt>,
    pub patterns: ManagedVec<Pattern>,
    pub enum_patterns: ManagedVec<EnumPattern>,
    pub object_pat_props: ManagedVec<ObjectPatProp>,
    pub range_patterns: ManagedVec<RangePattern>,
    pub types: ManagedVec<TypeNode>,
    pub exprs: ManagedVec<Expr>,
    pub member_exprs: ManagedVec<MemberExpr>,
    pub match_exprs: ManagedVec<MatchExpr>,
    pub match_arms: ManagedVec<MatchArm>,
    pub spawn_exprs: ManagedVec<SpawnExpr>,
    pub if_exprs: ManagedVec<IfExpr>,
    pub arrow_exprs: ManagedVec<ArrowExpr>,
    pub enum_inits: ManagedVec<EnumInitExpr>,
    pub enum_init_fields: ManagedVec<EnumInitField>,
    pub object_fields: ManagedVec<ObjectField>,
    pub templates: ManagedVec<TemplateLit>,
    pub catch_exprs: ManagedVec<CatchExpr>,
    pub downcast_exprs: ManagedVec<DowncastExpr>,
    pub labeled_continues: ManagedVec<LabeledContinueExpr>,
    pub labeled_breaks: ManagedVec<LabeledBreakExpr>,
    pub labeled_blocks: ManagedVec<LabeledBlockExpr>,

    pub static fn init(alloc: std.mem.Allocator): AstPool {
        return AstPool{
            alloc: alloc,
            string_pool: OwnedBytes.init(alloc),
            extra_ids: ManagedVec<u32>.init(alloc),
            strings: ManagedVec<StrRef>.init(alloc),
            idents: ManagedVec<Ident>.init(alloc),
            items: ManagedVec<ModuleItem>.init(alloc),
            imports: ManagedVec<ImportStmt>.init(alloc),
            import_specs: ManagedVec<ImportSpecifier>.init(alloc),
            exports: ManagedVec<ExportStmt>.init(alloc),
            export_specs: ManagedVec<ExportSpecifier>.init(alloc),
            decls: ManagedVec<Decl>.init(alloc),
            funcs: ManagedVec<Function>.init(alloc),
            classes: ManagedVec<Class>.init(alloc),
            traits: ManagedVec<TraitDecl>.init(alloc),
            impls: ManagedVec<ImplDecl>.init(alloc),
            enums: ManagedVec<EnumDecl>.init(alloc),
            enum_variants: ManagedVec<EnumVariant>.init(alloc),
            interfaces: ManagedVec<Interface>.init(alloc),
            error_sets: ManagedVec<ErrorSetDecl>.init(alloc),
            meta_defs: ManagedVec<MetaDef>.init(alloc),
            meta_params: ManagedVec<MetaParam>.init(alloc),
            meta_items: ManagedVec<MetaItem>.init(alloc),
            meta_args: ManagedVec<MetaArg>.init(alloc),
            dec_defs: ManagedVec<DecDef>.init(alloc),
            macro_defs: ManagedVec<MacroDef>.init(alloc),
            type_aliases: ManagedVec<TypeAliasDecl>.init(alloc),
            cfg_ifs: ManagedVec<CfgIfDecl>.init(alloc),
            fuzz_decls: ManagedVec<FuzzDecl>.init(alloc),
            container_tests: ManagedVec<ContainerTest>.init(alloc),
            generic_params: ManagedVec<GenericParam>.init(alloc),
            params: ManagedVec<Param>.init(alloc),
            fields: ManagedVec<Field>.init(alloc),
            method_sigs: ManagedVec<MethodSig>.init(alloc),
            stmts: ManagedVec<Stmt>.init(alloc),
            var_decls: ManagedVec<VarDecl>.init(alloc),
            if_stmts: ManagedVec<IfStmt>.init(alloc),
            while_stmts: ManagedVec<WhileStmt>.init(alloc),
            for_stmts: ManagedVec<ForStmt>.init(alloc),
            try_catches: ManagedVec<TryCatchStmt>.init(alloc),
            patterns: ManagedVec<Pattern>.init(alloc),
            enum_patterns: ManagedVec<EnumPattern>.init(alloc),
            object_pat_props: ManagedVec<ObjectPatProp>.init(alloc),
            range_patterns: ManagedVec<RangePattern>.init(alloc),
            types: ManagedVec<TypeNode>.init(alloc),
            exprs: ManagedVec<Expr>.init(alloc),
            member_exprs: ManagedVec<MemberExpr>.init(alloc),
            match_exprs: ManagedVec<MatchExpr>.init(alloc),
            match_arms: ManagedVec<MatchArm>.init(alloc),
            spawn_exprs: ManagedVec<SpawnExpr>.init(alloc),
            if_exprs: ManagedVec<IfExpr>.init(alloc),
            arrow_exprs: ManagedVec<ArrowExpr>.init(alloc),
            enum_inits: ManagedVec<EnumInitExpr>.init(alloc),
            enum_init_fields: ManagedVec<EnumInitField>.init(alloc),
            object_fields: ManagedVec<ObjectField>.init(alloc),
            templates: ManagedVec<TemplateLit>.init(alloc),
            catch_exprs: ManagedVec<CatchExpr>.init(alloc),
            downcast_exprs: ManagedVec<DowncastExpr>.init(alloc),
            labeled_continues: ManagedVec<LabeledContinueExpr>.init(alloc),
            labeled_breaks: ManagedVec<LabeledBreakExpr>.init(alloc),
            labeled_blocks: ManagedVec<LabeledBlockExpr>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.string_pool.deinit();
        _.extra_ids.deinit();
        _.strings.deinit();
        _.idents.deinit();
        _.items.deinit();
        _.imports.deinit();
        _.import_specs.deinit();
        _.exports.deinit();
        _.export_specs.deinit();
        _.decls.deinit();
        _.funcs.deinit();
        _.classes.deinit();
        _.traits.deinit();
        _.impls.deinit();
        _.enums.deinit();
        _.enum_variants.deinit();
        _.interfaces.deinit();
        _.error_sets.deinit();
        _.meta_defs.deinit();
        _.meta_params.deinit();
        _.meta_items.deinit();
        _.meta_args.deinit();
        _.dec_defs.deinit();
        _.macro_defs.deinit();
        _.type_aliases.deinit();
        _.cfg_ifs.deinit();
        _.fuzz_decls.deinit();
        _.container_tests.deinit();
        _.generic_params.deinit();
        _.params.deinit();
        _.fields.deinit();
        _.method_sigs.deinit();
        _.stmts.deinit();
        _.var_decls.deinit();
        _.if_stmts.deinit();
        _.while_stmts.deinit();
        _.for_stmts.deinit();
        _.try_catches.deinit();
        _.patterns.deinit();
        _.enum_patterns.deinit();
        _.object_pat_props.deinit();
        _.range_patterns.deinit();
        _.types.deinit();
        _.exprs.deinit();
        _.member_exprs.deinit();
        _.match_exprs.deinit();
        _.match_arms.deinit();
        _.spawn_exprs.deinit();
        _.if_exprs.deinit();
        _.arrow_exprs.deinit();
        _.enum_inits.deinit();
        _.enum_init_fields.deinit();
        _.object_fields.deinit();
        _.templates.deinit();
        _.catch_exprs.deinit();
        _.downcast_exprs.deinit();
        _.labeled_continues.deinit();
        _.labeled_breaks.deinit();
        _.labeled_blocks.deinit();
    }

    // ------------------------------------------------------------------------
    // String Arena & ID Slice Helpers
    // ------------------------------------------------------------------------

    pub fn internStr(*_, s: []const u8): RaiiColError!StrRef {
        if (s.len == 0) {
            return StrRef.empty();
        }
        const start = _.string_pool.len as u32;
        _.string_pool.appendSlice(s)?;
        return StrRef.fromPool(start, s.len as u32);
    }

    pub fn makeIdent(*_, span: Span, text: []const u8): RaiiColError!Ident {
        const sref = _.internStr(text)?;
        return Ident.new(span, sref);
    }

    pub fn strSlice(&_, source: []const u8, sref: StrRef): []const u8 {
        return sref.slice(source, _.string_pool.asSlice());
    }

    pub fn identText(&_, source: []const u8, ident: Ident): []const u8 {
        return ident.sym.slice(source, _.string_pool.asSlice());
    }

    pub fn pushIdList(*_, ids: []const u32): RaiiColError!IdRange {
        if (ids.len == 0) {
            return IdRange.empty();
        }
        const start = _.extra_ids.len as u32;
        _.extra_ids.appendSlice(ids)?;
        return IdRange.new(start, ids.len as u32);
    }

    pub fn getIdSlice(&_, range: IdRange): []const u32 {
        if (range.len == 0) return &.{};
        const s = range.start as usize;
        const e = s + (range.len as usize);
        if (s > _.extra_ids.len or e > _.extra_ids.len) return &.{};
        return _.extra_ids.items[s..e];
    }

    // ------------------------------------------------------------------------
    // Arena Push & Get Accessors (one pair per node pool)
    // ------------------------------------------------------------------------

    pub fn pushStr(*_, sref: StrRef): RaiiColError!StrId {
        const id = _.strings.len as u32;
        _.strings.push(sref)?;
        return id;
    }
    pub fn getStr(&_, id: StrId): StrRef {
        return _.strings.items[id as usize];
    }

    pub fn pushIdent(*_, ident: Ident): RaiiColError!IdentId {
        const id = _.idents.len as u32;
        _.idents.push(ident)?;
        return id;
    }
    pub fn getIdent(&_, id: IdentId): Ident {
        return _.idents.items[id as usize];
    }

    pub fn pushItem(*_, node: ModuleItem): RaiiColError!ModuleItemId {
        const id = _.items.len as u32;
        _.items.push(node)?;
        return id;
    }
    pub fn getItem(&_, id: ModuleItemId): ModuleItem {
        return _.items.items[id as usize];
    }

    pub fn pushImport(*_, node: ImportStmt): RaiiColError!ImportStmtId {
        const id = _.imports.len as u32;
        _.imports.push(node)?;
        return id;
    }
    pub fn getImport(&_, id: ImportStmtId): ImportStmt {
        return _.imports.items[id as usize];
    }

    pub fn pushImportSpec(*_, node: ImportSpecifier): RaiiColError!ImportSpecId {
        const id = _.import_specs.len as u32;
        _.import_specs.push(node)?;
        return id;
    }
    pub fn getImportSpec(&_, id: ImportSpecId): ImportSpecifier {
        return _.import_specs.items[id as usize];
    }

    pub fn pushExport(*_, node: ExportStmt): RaiiColError!ExportStmtId {
        const id = _.exports.len as u32;
        _.exports.push(node)?;
        return id;
    }
    pub fn getExport(&_, id: ExportStmtId): ExportStmt {
        return _.exports.items[id as usize];
    }

    pub fn pushExportSpec(*_, node: ExportSpecifier): RaiiColError!ExportSpecId {
        const id = _.export_specs.len as u32;
        _.export_specs.push(node)?;
        return id;
    }
    pub fn getExportSpec(&_, id: ExportSpecId): ExportSpecifier {
        return _.export_specs.items[id as usize];
    }

    pub fn pushDecl(*_, node: Decl): RaiiColError!DeclId {
        const id = _.decls.len as u32;
        _.decls.push(node)?;
        return id;
    }
    pub fn getDecl(&_, id: DeclId): Decl {
        return _.decls.items[id as usize];
    }

    pub fn pushFunc(*_, node: Function): RaiiColError!FuncId {
        const id = _.funcs.len as u32;
        _.funcs.push(node)?;
        return id;
    }
    pub fn getFunc(&_, id: FuncId): Function {
        return _.funcs.items[id as usize];
    }

    pub fn pushClass(*_, node: Class): RaiiColError!ClassId {
        const id = _.classes.len as u32;
        _.classes.push(node)?;
        return id;
    }
    pub fn getClass(&_, id: ClassId): Class {
        return _.classes.items[id as usize];
    }

    pub fn pushTrait(*_, node: TraitDecl): RaiiColError!TraitDeclId {
        const id = _.traits.len as u32;
        _.traits.push(node)?;
        return id;
    }
    pub fn getTrait(&_, id: TraitDeclId): TraitDecl {
        return _.traits.items[id as usize];
    }

    pub fn pushImpl(*_, node: ImplDecl): RaiiColError!ImplDeclId {
        const id = _.impls.len as u32;
        _.impls.push(node)?;
        return id;
    }
    pub fn getImpl(&_, id: ImplDeclId): ImplDecl {
        return _.impls.items[id as usize];
    }

    pub fn pushEnum(*_, node: EnumDecl): RaiiColError!EnumDeclId {
        const id = _.enums.len as u32;
        _.enums.push(node)?;
        return id;
    }
    pub fn getEnum(&_, id: EnumDeclId): EnumDecl {
        return _.enums.items[id as usize];
    }

    pub fn pushEnumVariant(*_, node: EnumVariant): RaiiColError!EnumVariantId {
        const id = _.enum_variants.len as u32;
        _.enum_variants.push(node)?;
        return id;
    }
    pub fn getEnumVariant(&_, id: EnumVariantId): EnumVariant {
        return _.enum_variants.items[id as usize];
    }

    pub fn pushInterface(*_, node: Interface): RaiiColError!InterfaceId {
        const id = _.interfaces.len as u32;
        _.interfaces.push(node)?;
        return id;
    }
    pub fn getInterface(&_, id: InterfaceId): Interface {
        return _.interfaces.items[id as usize];
    }

    pub fn pushErrorSet(*_, node: ErrorSetDecl): RaiiColError!ErrorSetDeclId {
        const id = _.error_sets.len as u32;
        _.error_sets.push(node)?;
        return id;
    }
    pub fn getErrorSet(&_, id: ErrorSetDeclId): ErrorSetDecl {
        return _.error_sets.items[id as usize];
    }

    pub fn pushMetaDef(*_, node: MetaDef): RaiiColError!MetaDefId {
        const id = _.meta_defs.len as u32;
        _.meta_defs.push(node)?;
        return id;
    }
    pub fn getMetaDef(&_, id: MetaDefId): MetaDef {
        return _.meta_defs.items[id as usize];
    }

    pub fn pushMetaParam(*_, node: MetaParam): RaiiColError!MetaParamId {
        const id = _.meta_params.len as u32;
        _.meta_params.push(node)?;
        return id;
    }
    pub fn getMetaParam(&_, id: MetaParamId): MetaParam {
        return _.meta_params.items[id as usize];
    }

    pub fn pushMetaItem(*_, node: MetaItem): RaiiColError!MetaItemId {
        const id = _.meta_items.len as u32;
        _.meta_items.push(node)?;
        return id;
    }
    pub fn getMetaItem(&_, id: MetaItemId): MetaItem {
        return _.meta_items.items[id as usize];
    }

    pub fn pushMetaArg(*_, node: MetaArg): RaiiColError!MetaArgId {
        const id = _.meta_args.len as u32;
        _.meta_args.push(node)?;
        return id;
    }
    pub fn getMetaArg(&_, id: MetaArgId): MetaArg {
        return _.meta_args.items[id as usize];
    }

    pub fn pushDecDef(*_, node: DecDef): RaiiColError!DecDefId {
        const id = _.dec_defs.len as u32;
        _.dec_defs.push(node)?;
        return id;
    }
    pub fn getDecDef(&_, id: DecDefId): DecDef {
        return _.dec_defs.items[id as usize];
    }

    pub fn pushMacroDef(*_, node: MacroDef): RaiiColError!MacroDefId {
        const id = _.macro_defs.len as u32;
        _.macro_defs.push(node)?;
        return id;
    }
    pub fn getMacroDef(&_, id: MacroDefId): MacroDef {
        return _.macro_defs.items[id as usize];
    }

    pub fn pushTypeAlias(*_, node: TypeAliasDecl): RaiiColError!TypeAliasDeclId {
        const id = _.type_aliases.len as u32;
        _.type_aliases.push(node)?;
        return id;
    }
    pub fn getTypeAlias(&_, id: TypeAliasDeclId): TypeAliasDecl {
        return _.type_aliases.items[id as usize];
    }

    pub fn pushCfgIf(*_, node: CfgIfDecl): RaiiColError!CfgIfDeclId {
        const id = _.cfg_ifs.len as u32;
        _.cfg_ifs.push(node)?;
        return id;
    }
    pub fn getCfgIf(&_, id: CfgIfDeclId): CfgIfDecl {
        return _.cfg_ifs.items[id as usize];
    }

    pub fn pushFuzz(*_, node: FuzzDecl): RaiiColError!FuzzDeclId {
        const id = _.fuzz_decls.len as u32;
        _.fuzz_decls.push(node)?;
        return id;
    }
    pub fn getFuzz(&_, id: FuzzDeclId): FuzzDecl {
        return _.fuzz_decls.items[id as usize];
    }

    pub fn pushContainerTest(*_, node: ContainerTest): RaiiColError!ContainerTestId {
        const id = _.container_tests.len as u32;
        _.container_tests.push(node)?;
        return id;
    }
    pub fn getContainerTest(&_, id: ContainerTestId): ContainerTest {
        return _.container_tests.items[id as usize];
    }

    pub fn pushGenericParam(*_, node: GenericParam): RaiiColError!GenericParamId {
        const id = _.generic_params.len as u32;
        _.generic_params.push(node)?;
        return id;
    }
    pub fn getGenericParam(&_, id: GenericParamId): GenericParam {
        return _.generic_params.items[id as usize];
    }

    pub fn pushParam(*_, node: Param): RaiiColError!ParamId {
        const id = _.params.len as u32;
        _.params.push(node)?;
        return id;
    }
    pub fn getParam(&_, id: ParamId): Param {
        return _.params.items[id as usize];
    }

    pub fn pushField(*_, node: Field): RaiiColError!FieldId {
        const id = _.fields.len as u32;
        _.fields.push(node)?;
        return id;
    }
    pub fn getField(&_, id: FieldId): Field {
        return _.fields.items[id as usize];
    }

    pub fn pushMethodSig(*_, node: MethodSig): RaiiColError!MethodSigId {
        const id = _.method_sigs.len as u32;
        _.method_sigs.push(node)?;
        return id;
    }
    pub fn getMethodSig(&_, id: MethodSigId): MethodSig {
        return _.method_sigs.items[id as usize];
    }

    pub fn pushStmt(*_, node: Stmt): RaiiColError!StmtId {
        const id = _.stmts.len as u32;
        _.stmts.push(node)?;
        return id;
    }
    pub fn getStmt(&_, id: StmtId): Stmt {
        return _.stmts.items[id as usize];
    }

    pub fn pushVarDecl(*_, node: VarDecl): RaiiColError!VarDeclId {
        const id = _.var_decls.len as u32;
        _.var_decls.push(node)?;
        return id;
    }
    pub fn getVarDecl(&_, id: VarDeclId): VarDecl {
        return _.var_decls.items[id as usize];
    }

    pub fn pushIfStmt(*_, node: IfStmt): RaiiColError!IfStmtId {
        const id = _.if_stmts.len as u32;
        _.if_stmts.push(node)?;
        return id;
    }
    pub fn getIfStmt(&_, id: IfStmtId): IfStmt {
        return _.if_stmts.items[id as usize];
    }

    pub fn pushWhileStmt(*_, node: WhileStmt): RaiiColError!WhileStmtId {
        const id = _.while_stmts.len as u32;
        _.while_stmts.push(node)?;
        return id;
    }
    pub fn getWhileStmt(&_, id: WhileStmtId): WhileStmt {
        return _.while_stmts.items[id as usize];
    }

    pub fn pushForStmt(*_, node: ForStmt): RaiiColError!ForStmtId {
        const id = _.for_stmts.len as u32;
        _.for_stmts.push(node)?;
        return id;
    }
    pub fn getForStmt(&_, id: ForStmtId): ForStmt {
        return _.for_stmts.items[id as usize];
    }

    pub fn pushTryCatch(*_, node: TryCatchStmt): RaiiColError!TryCatchStmtId {
        const id = _.try_catches.len as u32;
        _.try_catches.push(node)?;
        return id;
    }
    pub fn getTryCatch(&_, id: TryCatchStmtId): TryCatchStmt {
        return _.try_catches.items[id as usize];
    }

    pub fn pushPattern(*_, node: Pattern): RaiiColError!PatternId {
        const id = _.patterns.len as u32;
        _.patterns.push(node)?;
        return id;
    }
    pub fn getPattern(&_, id: PatternId): Pattern {
        return _.patterns.items[id as usize];
    }

    pub fn pushEnumPattern(*_, node: EnumPattern): RaiiColError!EnumPatternId {
        const id = _.enum_patterns.len as u32;
        _.enum_patterns.push(node)?;
        return id;
    }
    pub fn getEnumPattern(&_, id: EnumPatternId): EnumPattern {
        return _.enum_patterns.items[id as usize];
    }

    pub fn pushObjectPatProp(*_, node: ObjectPatProp): RaiiColError!ObjectPatPropId {
        const id = _.object_pat_props.len as u32;
        _.object_pat_props.push(node)?;
        return id;
    }
    pub fn getObjectPatProp(&_, id: ObjectPatPropId): ObjectPatProp {
        return _.object_pat_props.items[id as usize];
    }

    pub fn pushRangePattern(*_, node: RangePattern): RaiiColError!RangePatternId {
        const id = _.range_patterns.len as u32;
        _.range_patterns.push(node)?;
        return id;
    }
    pub fn getRangePattern(&_, id: RangePatternId): RangePattern {
        return _.range_patterns.items[id as usize];
    }

    pub fn pushType(*_, node: TypeNode): RaiiColError!TypeId {
        const id = _.types.len as u32;
        _.types.push(node)?;
        return id;
    }
    pub fn getType(&_, id: TypeId): TypeNode {
        return _.types.items[id as usize];
    }

    pub fn pushExpr(*_, node: Expr): RaiiColError!ExprId {
        const id = _.exprs.len as u32;
        _.exprs.push(node)?;
        return id;
    }
    pub fn getExpr(&_, id: ExprId): Expr {
        return _.exprs.items[id as usize];
    }

    pub fn pushMemberExpr(*_, node: MemberExpr): RaiiColError!MemberExprId {
        const id = _.member_exprs.len as u32;
        _.member_exprs.push(node)?;
        return id;
    }
    pub fn getMemberExpr(&_, id: MemberExprId): MemberExpr {
        return _.member_exprs.items[id as usize];
    }

    pub fn pushMatchExpr(*_, node: MatchExpr): RaiiColError!MatchExprId {
        const id = _.match_exprs.len as u32;
        _.match_exprs.push(node)?;
        return id;
    }
    pub fn getMatchExpr(&_, id: MatchExprId): MatchExpr {
        return _.match_exprs.items[id as usize];
    }

    pub fn pushMatchArm(*_, node: MatchArm): RaiiColError!MatchArmId {
        const id = _.match_arms.len as u32;
        _.match_arms.push(node)?;
        return id;
    }
    pub fn getMatchArm(&_, id: MatchArmId): MatchArm {
        return _.match_arms.items[id as usize];
    }

    pub fn pushSpawnExpr(*_, node: SpawnExpr): RaiiColError!SpawnExprId {
        const id = _.spawn_exprs.len as u32;
        _.spawn_exprs.push(node)?;
        return id;
    }
    pub fn getSpawnExpr(&_, id: SpawnExprId): SpawnExpr {
        return _.spawn_exprs.items[id as usize];
    }

    pub fn pushIfExpr(*_, node: IfExpr): RaiiColError!IfExprId {
        const id = _.if_exprs.len as u32;
        _.if_exprs.push(node)?;
        return id;
    }
    pub fn getIfExpr(&_, id: IfExprId): IfExpr {
        return _.if_exprs.items[id as usize];
    }

    pub fn pushArrowExpr(*_, node: ArrowExpr): RaiiColError!ArrowExprId {
        const id = _.arrow_exprs.len as u32;
        _.arrow_exprs.push(node)?;
        return id;
    }
    pub fn getArrowExpr(&_, id: ArrowExprId): ArrowExpr {
        return _.arrow_exprs.items[id as usize];
    }

    pub fn pushEnumInit(*_, node: EnumInitExpr): RaiiColError!EnumInitExprId {
        const id = _.enum_inits.len as u32;
        _.enum_inits.push(node)?;
        return id;
    }
    pub fn getEnumInit(&_, id: EnumInitExprId): EnumInitExpr {
        return _.enum_inits.items[id as usize];
    }

    pub fn pushEnumInitField(*_, node: EnumInitField): RaiiColError!EnumInitFieldId {
        const id = _.enum_init_fields.len as u32;
        _.enum_init_fields.push(node)?;
        return id;
    }
    pub fn getEnumInitField(&_, id: EnumInitFieldId): EnumInitField {
        return _.enum_init_fields.items[id as usize];
    }

    pub fn pushObjectField(*_, node: ObjectField): RaiiColError!ObjectFieldId {
        const id = _.object_fields.len as u32;
        _.object_fields.push(node)?;
        return id;
    }
    pub fn getObjectField(&_, id: ObjectFieldId): ObjectField {
        return _.object_fields.items[id as usize];
    }

    pub fn pushTemplate(*_, node: TemplateLit): RaiiColError!TemplateLitId {
        const id = _.templates.len as u32;
        _.templates.push(node)?;
        return id;
    }
    pub fn getTemplate(&_, id: TemplateLitId): TemplateLit {
        return _.templates.items[id as usize];
    }

    pub fn pushCatchExpr(*_, node: CatchExpr): RaiiColError!CatchExprId {
        const id = _.catch_exprs.len as u32;
        _.catch_exprs.push(node)?;
        return id;
    }
    pub fn getCatchExpr(&_, id: CatchExprId): CatchExpr {
        return _.catch_exprs.items[id as usize];
    }

    pub fn pushDowncastExpr(*_, node: DowncastExpr): RaiiColError!DowncastExprId {
        const id = _.downcast_exprs.len as u32;
        _.downcast_exprs.push(node)?;
        return id;
    }
    pub fn getDowncastExpr(&_, id: DowncastExprId): DowncastExpr {
        return _.downcast_exprs.items[id as usize];
    }

    pub fn pushLabeledContinue(*_, node: LabeledContinueExpr): RaiiColError!LabeledContinueExprId {
        const id = _.labeled_continues.len as u32;
        _.labeled_continues.push(node)?;
        return id;
    }
    pub fn getLabeledContinue(&_, id: LabeledContinueExprId): LabeledContinueExpr {
        return _.labeled_continues.items[id as usize];
    }

    pub fn pushLabeledBreak(*_, node: LabeledBreakExpr): RaiiColError!LabeledBreakExprId {
        const id = _.labeled_breaks.len as u32;
        _.labeled_breaks.push(node)?;
        return id;
    }
    pub fn getLabeledBreak(&_, id: LabeledBreakExprId): LabeledBreakExpr {
        return _.labeled_breaks.items[id as usize];
    }

    pub fn pushLabeledBlock(*_, node: LabeledBlockExpr): RaiiColError!LabeledBlockExprId {
        const id = _.labeled_blocks.len as u32;
        _.labeled_blocks.push(node)?;
        return id;
    }
    pub fn getLabeledBlock(&_, id: LabeledBlockExprId): LabeledBlockExpr {
        return _.labeled_blocks.items[id as usize];
    }

    // ------------------------------------------------------------------------
    // Span Queries (ast.rs: Expr::span & Stmt::span)
    // ------------------------------------------------------------------------

    pub fn exprSpan(&_, expr_id: ExprId): Span {
        if (expr_id == NO_NODE) return Span.empty();
        const node = _.getExpr(expr_id);
        switch (node) {
            .Ident id => { return id.span; },
            .Lit => { return Span.empty(); },
            .Bin b => { return b.span; },
            .Call c => { return c.span; },
            .New n => { return n.span; },
            .Member mid => { return _.getMemberExpr(mid).span; },
            .OptMember mid => { return _.getMemberExpr(mid).span; },
            .OptCall c => { return c.span; },
            .Slice s => { return s.span; },
            .Match mid => { return _.getMatchExpr(mid).span; },
            .Spawn sid => { return _.getSpawnExpr(sid).span; },
            .Receive => { return Span.empty(); },
            .Zig z => { return z.span; },
            .Question q => { return _.exprSpan(q); },
            .QuestionFallback qf => { return _.exprSpan(qf.expr); },
            .NullCoalesce nc => { return _.exprSpan(nc.left); },
            .Catch cid => { return _.exprSpan(_.getCatchExpr(cid).expr); },
            .ErrWrap e => { return _.exprSpan(e); },
            .BoxNew b => { return _.exprSpan(b); },
            .Downcast did => { return _.exprSpan(_.getDowncastExpr(did).obj); },
            .Array items => {
                const ids = _.getIdSlice(items);
                if (ids.len > 0) return _.exprSpan(ids[0]);
                return Span.empty();
            },
            .ArrayRepeat ar => { return _.exprSpan(ar.val); },
            .Object => { return Span.empty(); },
            .Dict => { return Span.empty(); },
            .Index idx => { return _.exprSpan(idx.obj); },
            .Arrow aid => { return _.getArrowExpr(aid).span; },
            .EnumInit eid => { return _.getEnumInit(eid).span; },
            .Template tid => { return _.getTemplate(tid).span; },
            .Await a => { return _.exprSpan(a); },
            .Move m => { return _.exprSpan(m); },
            .Borrow b => { return _.exprSpan(b.expr); },
            .Builtin b => { return b.span; },
            .ReflectType rt => { return rt.span; },
            .TypeVal tv => { return tv.span; },
            .ReflectOf ro => { return ro.span; },
            .PipePlaceholder sp => { return sp; },
            .Range r => { return r.span; },
            .Cast c => { return c.span; },
            .Deref d => { return _.exprSpan(d); },
            .Unwrap u => { return _.exprSpan(u); },
            .BitNot b => { return _.exprSpan(b); },
            .Neg n => { return _.exprSpan(n); },
            .Unsafe blk => { return blk.span; },
            .Comptime blk => { return blk.span; },
            .ComptimeExpr e => { return _.exprSpan(e); },
            .Arena blk => { return blk.span; },
            .If iid => { return _.getIfExpr(iid).span; },
            .Continue sp => { return sp; },
            .LabeledContinue lcid => { return _.getLabeledContinue(lcid).span; },
            .Break br => { return br.span; },
            .LabeledBreak lbid => { return _.getLabeledBreak(lbid).span; },
            .LabeledBlock lkid => { return _.getLabeledBlock(lkid).block.span; },
            .While wh => { return _.getWhileStmt(wh.stmt).span; },
            .Return ret => { return ret.span; },
            .InlineAsm ia => { return ia.span; },
            .ComptimeMap cm => { return cm.span; },
        }
    }

    pub fn stmtSpan(&_, stmt_id: StmtId): Span {
        if (stmt_id == NO_NODE) return Span.empty();
        const node = _.getStmt(stmt_id);
        switch (node) {
            .Expr eid => { return _.exprSpan(eid); },
            .Var vid => { return _.getVarDecl(vid).span; },
            .Return r => { return r.span; },
            .Break => { return Span.empty(); },
            .Continue => { return Span.empty(); },
            .If iid => { return _.getIfStmt(iid).span; },
            .While wid => { return _.getWhileStmt(wid).span; },
            .For fid => { return _.getForStmt(fid).span; },
            .Match mid => { return _.getMatchExpr(mid).span; },
            .Spawn sid => { return _.getSpawnExpr(sid).span; },
            .Defer sid => { return _.stmtSpan(sid); },
            .ErrDefer sid => { return _.stmtSpan(sid); },
            .ComptimeBlock b => { return b.span; },
            .Block b => { return b.span; },
            .UnsafeBlock b => { return b.span; },
            .ArenaBlock b => { return b.span; },
            .TryCatch tcid => { return _.getTryCatch(tcid).span; },
            .Func fid => { return _.getFunc(fid).span; },
            .Fuzz fzid => { return _.getFuzz(fzid).span; },
        }
    }

    // ------------------------------------------------------------------------
    // Pipeline Placeholder Helpers (ast.rs: lines 912-1122)
    // ------------------------------------------------------------------------

    pub fn hasPipePlaceholder(&_, expr_id: ExprId): bool {
        if (expr_id == NO_NODE) return false;
        const node = _.getExpr(expr_id);
        switch (node) {
            .PipePlaceholder => { return true; },
            .Bin b => { return _.hasPipePlaceholder(b.left) or _.hasPipePlaceholder(b.right); },
            .Call c => { return _.hasPipeInCall(c); },
            .OptCall c => { return _.hasPipeInCall(c); },
            .New c => { return _.hasPipeInCall(c); },
            .Member mid => { return _.hasPipePlaceholder(_.getMemberExpr(mid).obj); },
            .OptMember mid => { return _.hasPipePlaceholder(_.getMemberExpr(mid).obj); },
            .Slice s => {
                return _.hasPipePlaceholder(s.obj)
                    or _.hasPipePlaceholder(s.start)
                    or _.hasPipePlaceholder(s.end);
            },
            .Match mid => { return _.hasPipePlaceholder(_.getMatchExpr(mid).disc); },
            .Question q => { return _.hasPipePlaceholder(q); },
            .ErrWrap q => { return _.hasPipePlaceholder(q); },
            .BoxNew q => { return _.hasPipePlaceholder(q); },
            .Await q => { return _.hasPipePlaceholder(q); },
            .Move q => { return _.hasPipePlaceholder(q); },
            .Borrow b => { return _.hasPipePlaceholder(b.expr); },
            .QuestionFallback qf => { return _.hasPipePlaceholder(qf.expr) or _.hasPipePlaceholder(qf.fallback); },
            .NullCoalesce nc => { return _.hasPipePlaceholder(nc.left) or _.hasPipePlaceholder(nc.right); },
            .Catch cid => { return _.hasPipePlaceholder(_.getCatchExpr(cid).expr); },
            .Array items => { return _.hasPipeInExprRange(items); },
            .ArrayRepeat ar => { return _.hasPipePlaceholder(ar.val) or _.hasPipePlaceholder(ar.count); },
            .Object fields => { return _.hasPipeInObjectFields(fields); },
            .Dict fields => { return _.hasPipeInObjectFields(fields); },
            .Index idx => { return _.hasPipePlaceholder(idx.obj) or _.hasPipePlaceholder(idx.index); },
            .Deref d => { return _.hasPipePlaceholder(d); },
            .BitNot d => { return _.hasPipePlaceholder(d); },
            .Neg d => { return _.hasPipePlaceholder(d); },
            .Cast c => { return _.hasPipePlaceholder(c.expr); },
            .Range r => { return _.hasPipePlaceholder(r.start) or _.hasPipePlaceholder(r.end); },
            .Builtin b => { return _.hasPipeInExprRange(b.args); },
            .LabeledBlock lbid => {
                const blk = _.getLabeledBlock(lbid).block;
                const sids = _.getIdSlice(blk.body);
                let i: usize = 0;
                while (i < sids.len) : (i += 1) {
                    const st = _.getStmt(sids[i]);
                    switch (st) {
                        .Expr eid => {
                            if (_.hasPipePlaceholder(eid)) return true;
                        },
                        else => {},
                    }
                }
                return false;
            },
            .LabeledBreak lbid => {
                const lb = _.getLabeledBreak(lbid);
                return _.hasPipePlaceholder(lb.value);
            },
            else => { return false; },
        }
    }

    fn hasPipeInCall(&_, c: CallExpr): bool {
        if (_.hasPipePlaceholder(c.callee)) return true;
        return _.hasPipeInExprRange(c.args);
    }

    fn hasPipeInExprRange(&_, range: IdRange): bool {
        const ids = _.getIdSlice(range);
        let i: usize = 0;
        while (i < ids.len) : (i += 1) {
            if (_.hasPipePlaceholder(ids[i])) return true;
        }
        return false;
    }

    fn hasPipeInObjectFields(&_, range: IdRange): bool {
        const ids = _.getIdSlice(range);
        let i: usize = 0;
        while (i < ids.len) : (i += 1) {
            const f = _.getObjectField(ids[i]);
            if (_.hasPipePlaceholder(f.val)) return true;
        }
        return false;
    }

    fn substituteExprRange(*_, range: IdRange, pipe_var: StrRef): RaiiColError!IdRange {
        const count = range.len as usize;
        if (count == 0) return IdRange.empty();
        let out_ids = ManagedVec<u32>.init(_.alloc);
        out_ids.reserve(count)?;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const orig_id = _.extra_ids.items[(range.start as usize) + i];
            const new_id = _.substitutePipePlaceholder(orig_id, pipe_var)?;
            out_ids.push(new_id)?;
        }
        return _.pushIdList(out_ids.asSlice());
    }

    pub fn substitutePipePlaceholder(*_, expr_id: ExprId, pipe_var: StrRef): RaiiColError!ExprId {
        if (expr_id == NO_NODE) return NO_NODE;
        const node = _.getExpr(expr_id);
        switch (node) {
            .PipePlaceholder sp => {
                return _.pushExpr(Expr{ Ident: Ident.new(sp, pipe_var) });
            },
            .Bin b => {
                const l = _.substitutePipePlaceholder(b.left, pipe_var)?;
                const r = _.substitutePipePlaceholder(b.right, pipe_var)?;
                return _.pushExpr(Expr{ Bin: BinExpr{ span: b.span, op: b.op, left: l, right: r } });
            },
            .Call c => {
                const callee = _.substitutePipePlaceholder(c.callee, pipe_var)?;
                const args = _.substituteExprRange(c.args, pipe_var)?;
                return _.pushExpr(Expr{ Call: CallExpr{ span: c.span, callee: callee, args: args, is_comptime: c.is_comptime } });
            },
            .OptCall c => {
                const callee = _.substitutePipePlaceholder(c.callee, pipe_var)?;
                const args = _.substituteExprRange(c.args, pipe_var)?;
                return _.pushExpr(Expr{ OptCall: CallExpr{ span: c.span, callee: callee, args: args, is_comptime: c.is_comptime } });
            },
            .New c => {
                const callee = _.substitutePipePlaceholder(c.callee, pipe_var)?;
                const args = _.substituteExprRange(c.args, pipe_var)?;
                return _.pushExpr(Expr{ New: CallExpr{ span: c.span, callee: callee, args: args, is_comptime: c.is_comptime } });
            },
            .Member mid => {
                const m = _.getMemberExpr(mid);
                const obj = _.substitutePipePlaceholder(m.obj, pipe_var)?;
                const new_mid = _.pushMemberExpr(MemberExpr{ span: m.span, obj: obj, prop: m.prop })?;
                return _.pushExpr(Expr{ Member: new_mid });
            },
            .OptMember mid => {
                const m = _.getMemberExpr(mid);
                const obj = _.substitutePipePlaceholder(m.obj, pipe_var)?;
                const new_mid = _.pushMemberExpr(MemberExpr{ span: m.span, obj: obj, prop: m.prop })?;
                return _.pushExpr(Expr{ OptMember: new_mid });
            },
            .Question q => {
                const inner = _.substitutePipePlaceholder(q, pipe_var)?;
                return _.pushExpr(Expr{ Question: inner });
            },
            .Await a => {
                const inner = _.substitutePipePlaceholder(a, pipe_var)?;
                return _.pushExpr(Expr{ Await: inner });
            },
            .Move m => {
                const inner = _.substitutePipePlaceholder(m, pipe_var)?;
                return _.pushExpr(Expr{ Move: inner });
            },
            .Borrow b => {
                const inner = _.substitutePipePlaceholder(b.expr, pipe_var)?;
                return _.pushExpr(Expr{ Borrow: BorrowExpr{ expr: inner, is_mut: b.is_mut } });
            },
            .Index idx => {
                const obj = _.substitutePipePlaceholder(idx.obj, pipe_var)?;
                const index = _.substitutePipePlaceholder(idx.index, pipe_var)?;
                return _.pushExpr(Expr{ Index: IndexExpr{ obj: obj, index: index } });
            },
            .Array items => {
                const new_items = _.substituteExprRange(items, pipe_var)?;
                return _.pushExpr(Expr{ Array: new_items });
            },
            .ArrayRepeat ar => {
                const v = _.substitutePipePlaceholder(ar.val, pipe_var)?;
                const c = _.substitutePipePlaceholder(ar.count, pipe_var)?;
                return _.pushExpr(Expr{ ArrayRepeat: ArrayRepeatExpr{ val: v, count: c } });
            },
            .Builtin b => {
                const new_args = _.substituteExprRange(b.args, pipe_var)?;
                return _.pushExpr(Expr{ Builtin: BuiltinCall{ span: b.span, name: b.name, args: new_args } });
            },
            .Deref d => {
                const inner = _.substitutePipePlaceholder(d, pipe_var)?;
                return _.pushExpr(Expr{ Deref: inner });
            },
            .BitNot d => {
                const inner = _.substitutePipePlaceholder(d, pipe_var)?;
                return _.pushExpr(Expr{ BitNot: inner });
            },
            .Neg d => {
                const inner = _.substitutePipePlaceholder(d, pipe_var)?;
                return _.pushExpr(Expr{ Neg: inner });
            },
            .Cast c => {
                const inner = _.substitutePipePlaceholder(c.expr, pipe_var)?;
                return _.pushExpr(Expr{ Cast: CastExpr{ span: c.span, expr: inner, target_ty: c.target_ty } });
            },
            .Range r => {
                const s = _.substitutePipePlaceholder(r.start, pipe_var)?;
                const e = _.substitutePipePlaceholder(r.end, pipe_var)?;
                return _.pushExpr(Expr{ Range: RangeExpr{ span: r.span, start: s, end: e, inclusive: r.inclusive } });
            },
            else => { return expr_id; },
        }
    }

    pub fn transformPipelineRhs(*_, right_id: ExprId, pipe_var: StrRef): RaiiColError!ExprId {
        if (right_id == NO_NODE) return NO_NODE;
        if (_.hasPipePlaceholder(right_id)) {
            return _.substitutePipePlaceholder(right_id, pipe_var);
        }
        const pipe_ident = _.pushExpr(Expr{ Ident: Ident.new(Span.empty(), pipe_var) })?;
        const right = _.getExpr(right_id);
        switch (right) {
            .Ident id => {
                const single: [u32; 1] = [pipe_ident];
                const args = _.pushIdList(&single)?;
                return _.pushExpr(Expr{ Call: CallExpr{ span: id.span, callee: right_id, args: args, is_comptime: false } });
            },
            .Call c => {
                let new_args = ManagedVec<u32>.init(_.alloc);
                new_args.reserve((c.args.len as usize) + 1)?;
                new_args.push(pipe_ident)?;
                let i: usize = 0;
                while (i < (c.args.len as usize)) : (i += 1) {
                    new_args.push(_.extra_ids.items[(c.args.start as usize) + i])?;
                }
                const args_range = _.pushIdList(new_args.asSlice())?;
                return _.pushExpr(Expr{ Call: CallExpr{ span: c.span, callee: c.callee, args: args_range, is_comptime: c.is_comptime } });
            },
            .OptCall c => {
                let new_args = ManagedVec<u32>.init(_.alloc);
                new_args.reserve((c.args.len as usize) + 1)?;
                new_args.push(pipe_ident)?;
                let i: usize = 0;
                while (i < (c.args.len as usize)) : (i += 1) {
                    new_args.push(_.extra_ids.items[(c.args.start as usize) + i])?;
                }
                const args_range = _.pushIdList(new_args.asSlice())?;
                return _.pushExpr(Expr{ OptCall: CallExpr{ span: c.span, callee: c.callee, args: args_range, is_comptime: c.is_comptime } });
            },
            .Member mid => {
                const m = _.getMemberExpr(mid);
                const single: [u32; 1] = [pipe_ident];
                const args = _.pushIdList(&single)?;
                return _.pushExpr(Expr{ Call: CallExpr{ span: m.span, callee: right_id, args: args, is_comptime: false } });
            },
            .Await inner => {
                const transformed = _.transformPipelineRhs(inner, pipe_var)?;
                return _.pushExpr(Expr{ Await: transformed });
            },
            .Question inner => {
                const transformed = _.transformPipelineRhs(inner, pipe_var)?;
                return _.pushExpr(Expr{ Question: transformed });
            },
            else => { return right_id; },
        }
    }
}
