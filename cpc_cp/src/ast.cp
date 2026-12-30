// cpc_cp/src/ast.cp
// 100% lossless Indexed Arena AST data model matching cpc/src/ast.rs.
// All recursive children use 4-byte u32 ID handles (NO_NODE = 0xFFFFFFFF)
// and contiguous IdRange slices into AstPool.extra_ids. ZERO heap pointers.

import { Span, NO_NODE } from "./span.cp";

// ============================================================================
// Core Handle & Slice Primitives
// ============================================================================

/// String handle referencing either the original source buffer (zero-copy)
/// or AstPool.string_pool (for unescaped/synthesized strings).
pub struct StrRef {
    pub start: u32 = 0,
    pub len: u32 = 0,
    pub in_pool: bool = false,

    pub static fn empty(): StrRef {
        return StrRef{ start: 0, len: 0, in_pool: false };
    }

    pub static fn fromSource(start: u32, len: u32): StrRef {
        return StrRef{ start: start, len: len, in_pool: false };
    }

    pub static fn fromPool(start: u32, len: u32): StrRef {
        return StrRef{ start: start, len: len, in_pool: true };
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn slice(source: []const u8, pool_bytes: []const u8): []const u8 {
        if (_.len == 0) return &.{};
        const s = _.start as usize;
        const e = s + (_.len as usize);
        if (_.in_pool) {
            if (s <= pool_bytes.len and e <= pool_bytes.len) {
                return pool_bytes[s..e];
            }
            return &.{};
        }
        if (s <= source.len and e <= source.len) {
            return source[s..e];
        }
        return &.{};
    }
}

/// Contiguous slice range inside AstPool.extra_ids (`extra_ids[start .. start + len]`).
pub struct IdRange {
    pub start: u32 = 0,
    pub len: u32 = 0,

    pub static fn empty(): IdRange {
        return IdRange{ start: 0, len: 0 };
    }

    pub static fn new(start: u32, len: u32): IdRange {
        return IdRange{ start: start, len: len };
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn count(): u32 {
        return _.len;
    }
}

/// Identifier token with source span and string handle (ast.rs: Ident).
pub struct Ident {
    pub span: Span = Span.empty(),
    pub sym: StrRef = StrRef.empty(),

    pub static fn new(span: Span, sym: StrRef): Ident {
        return Ident{ span: span, sym: sym };
    }

    pub static fn empty(): Ident {
        return Ident{ span: Span.empty(), sym: StrRef.empty() };
    }
}

// Typed u32 arena handle aliases (all use NO_NODE = 0xFFFFFFFF as null sentinel)
pub type ModuleItemId = u32;
pub type ImportStmtId = u32;
pub type ImportSpecId = u32;
pub type ExportStmtId = u32;
pub type ExportSpecId = u32;
pub type DeclId = u32;
pub type FuncId = u32;
pub type ClassId = u32;
pub type TraitDeclId = u32;
pub type ImplDeclId = u32;
pub type EnumDeclId = u32;
pub type EnumVariantId = u32;
pub type InterfaceId = u32;
pub type ErrorSetDeclId = u32;
pub type MetaDefId = u32;
pub type MetaParamId = u32;
pub type MetaItemId = u32;
pub type MetaArgId = u32;
pub type DecDefId = u32;
pub type MacroDefId = u32;
pub type TypeAliasDeclId = u32;
pub type CfgIfDeclId = u32;
pub type FuzzDeclId = u32;
pub type ContainerTestId = u32;
pub type GenericParamId = u32;
pub type ParamId = u32;
pub type FieldId = u32;
pub type MethodSigId = u32;
pub type StmtId = u32;
pub type VarDeclId = u32;
pub type IfStmtId = u32;
pub type WhileStmtId = u32;
pub type ForStmtId = u32;
pub type TryCatchStmtId = u32;
pub type PatternId = u32;
pub type EnumPatternId = u32;
pub type ObjectPatPropId = u32;
pub type RangePatternId = u32;
pub type TypeId = u32;
pub type ExprId = u32;
pub type MemberExprId = u32;
pub type MatchExprId = u32;
pub type MatchArmId = u32;
pub type SpawnExprId = u32;
pub type IfExprId = u32;
pub type ArrowExprId = u32;
pub type EnumInitExprId = u32;
pub type EnumInitFieldId = u32;
pub type ObjectFieldId = u32;
pub type TemplateLitId = u32;
pub type CatchExprId = u32;
pub type DowncastExprId = u32;
pub type LabeledContinueExprId = u32;
pub type LabeledBreakExprId = u32;
pub type LabeledBlockExprId = u32;
pub type IdentId = u32;
pub type StrId = u32;

// ============================================================================
// Module, Import & Export (ast.rs: lines 4-44)
// ============================================================================

pub struct Module {
    pub span: Span = Span.empty(),
    /// Range of ModuleItemId in AstPool.extra_ids
    pub body: IdRange = IdRange.empty(),

    pub static fn empty(): Module {
        return Module{ span: Span.empty(), body: IdRange.empty() };
    }
}

pub enum ModuleItem {
    Decl: DeclId,
    Stmt: StmtId,
    Import: ImportStmtId,
    Export: ExportStmtId,
}

pub struct ExportSpecifier {
    pub local: Ident = Ident.empty(),
    pub exported: Ident = Ident.empty(),
}

pub struct ExportStmt {
    pub span: Span = Span.empty(),
    /// Range of ExportSpecId
    pub specifiers: IdRange = IdRange.empty(),
    pub source: StrRef? = null,
}

pub struct ImportSpecifier {
    pub imported: Ident = Ident.empty(),
    pub local: Ident = Ident.empty(),
}

pub struct ImportStmt {
    pub span: Span = Span.empty(),
    /// Range of ImportSpecId
    pub specifiers: IdRange = IdRange.empty(),
    pub default_specifier: Ident? = null,
    pub source: StrRef = StrRef.empty(),
}

// ============================================================================
// Declarations (ast.rs: lines 46-265)
// ============================================================================

pub struct CfgIfDecl {
    pub span: Span = Span.empty(),
    pub cond: ExprId = NO_NODE,
    /// Range of ModuleItemId
    pub then_items: IdRange = IdRange.empty(),
    /// Range of ModuleItemId
    pub else_items: IdRange = IdRange.empty(),
}

pub struct CIncludeDecl {
    pub span: Span = Span.empty(),
    pub header: StrRef = StrRef.empty(),
}

pub enum Decl {
    Func: FuncId,
    Class: ClassId,
    Trait: TraitDeclId,
    Impl: ImplDeclId,
    Enum: EnumDeclId,
    Interface: InterfaceId,
    ErrorSet: ErrorSetDeclId,
    Meta: MetaDefId,
    Dec: DecDefId,
    Macro: MacroDefId,
    TypeAlias: TypeAliasDeclId,
    CfgIf: CfgIfDeclId,
    CInclude: CIncludeDecl,
    Fuzz: FuzzDeclId,
}

pub struct BlockStmt {
    pub span: Span = Span.empty(),
    /// Range of StmtId
    pub body: IdRange = IdRange.empty(),

    pub static fn empty(): BlockStmt {
        return BlockStmt{ span: Span.empty(), body: IdRange.empty() };
    }
}

pub struct FuzzDecl {
    pub span: Span = Span.empty(),
    pub name: StrRef = StrRef.empty(),
    pub param_name: StrRef = StrRef.empty(),
    pub param_type: TypeId = NO_NODE,
    pub body: BlockStmt = BlockStmt.empty(),
}

pub struct TypeAliasDecl {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    pub target_ty: TypeId = NO_NODE,
    pub is_pub: bool = false,
}

pub struct MacroDef {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    /// Range of ParamId
    pub params: IdRange = IdRange.empty(),
    pub return_type: TypeId = NO_NODE,
    pub body: BlockStmt = BlockStmt.empty(),
    /// Range of FuncId
    pub methods: IdRange = IdRange.empty(),
    /// Range of MetaItemId
    pub meta: IdRange = IdRange.empty(),
}

pub struct DecDef {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    /// Range of ParamId
    pub params: IdRange = IdRange.empty(),
    pub return_type: TypeId = NO_NODE,
    pub body: BlockStmt = BlockStmt.empty(),
    /// Range of MetaItemId
    pub meta: IdRange = IdRange.empty(),
}

pub struct MetaDef {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    /// Range of MetaParamId
    pub params: IdRange = IdRange.empty(),
    /// Range of MetaItemId
    pub meta: IdRange = IdRange.empty(),
}

pub struct MetaParam {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    pub ty: TypeId = NO_NODE,
    pub default_expr: ExprId = NO_NODE,
}

pub struct MetaItem {
    pub span: Span = Span.empty(),
    pub name: Ident = Ident.empty(),
    /// Range of MetaArgId
    pub args: IdRange = IdRange.empty(),
}

pub struct NamedMetaArg {
    pub name: Ident = Ident.empty(),
    pub val: ExprId = NO_NODE,
}

pub enum MetaArg {
    Positional: ExprId,
    Named: NamedMetaArg,
}

pub struct GenericTypeParam {
    pub ident: Ident = Ident.empty(),
    /// Range of IdentId (trait bounds)
    pub bounds: IdRange = IdRange.empty(),
}

pub struct GenericConstParam {
    pub ident: Ident = Ident.empty(),
    pub ty: TypeId = NO_NODE,
}

pub enum GenericParam {
    Type: GenericTypeParam,
    Const: GenericConstParam,
}

pub struct TraitDecl {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    /// Range of GenericParamId
    pub generic_params: IdRange = IdRange.empty(),
    /// Range of MethodSigId
    pub methods: IdRange = IdRange.empty(),
    /// Range of MetaItemId
    pub meta: IdRange = IdRange.empty(),
}

pub struct ImplDecl {
    pub span: Span = Span.empty(),
    /// Range of GenericParamId
    pub generic_params: IdRange = IdRange.empty(),
    pub trait_name: Ident = Ident.empty(),
    /// Range of TypeId
    pub trait_type_args: IdRange = IdRange.empty(),
    pub target_name: Ident = Ident.empty(),
    /// Range of FuncId
    pub methods: IdRange = IdRange.empty(),
    /// Range of MetaItemId
    pub meta: IdRange = IdRange.empty(),
}

pub struct ContainerTest {
    pub span: Span = Span.empty(),
    pub header: StrRef = StrRef.empty(),
    pub body: BlockStmt = BlockStmt.empty(),
}

pub struct EnumDecl {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    /// Range of EnumVariantId
    pub variants: IdRange = IdRange.empty(),
    /// Range of MetaItemId
    pub meta: IdRange = IdRange.empty(),
    /// Range of FuncId
    pub methods: IdRange = IdRange.empty(),
    pub tag_type: TypeId = NO_NODE,
    /// Range of StrId
    pub extra_zig: IdRange = IdRange.empty(),
    /// Range of ContainerTestId
    pub test_blocks: IdRange = IdRange.empty(),
}

pub struct EnumVariant {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    /// Optional range of FieldId (`null` = None, `IdRange` = Some)
    pub fields: IdRange? = null,
    pub value: ExprId = NO_NODE,
    pub tuple_type: TypeId = NO_NODE,
    pub from_err: Ident? = null,
    /// Range of MetaItemId
    pub meta: IdRange = IdRange.empty(),
}

pub struct ErrorSetDecl {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    /// Range of IdentId
    pub variants: IdRange = IdRange.empty(),
    /// Range of StrId
    pub unions: IdRange = IdRange.empty(),
}

pub struct Interface {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    /// Range of MethodSigId
    pub methods: IdRange = IdRange.empty(),
}

pub struct Class {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    /// Range of FieldId
    pub fields: IdRange = IdRange.empty(),
    /// Range of FuncId
    pub methods: IdRange = IdRange.empty(),
    /// Range of IdentId
    pub implements: IdRange = IdRange.empty(),
    pub extends: Ident? = null,
    pub is_ref: bool = false,
    /// Range of MetaItemId
    pub meta: IdRange = IdRange.empty(),
    /// Range of StrId
    pub extra_zig: IdRange = IdRange.empty(),
    pub is_pub: bool = false,
    pub is_static: bool = false,
    /// Range of GenericParamId
    pub generic_params: IdRange = IdRange.empty(),
    pub is_union: bool = false,
    /// Range of ClassId
    pub nested_classes: IdRange = IdRange.empty(),
    /// Range of ContainerTestId
    pub test_blocks: IdRange = IdRange.empty(),
}

pub struct Function {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    /// Range of GenericParamId
    pub generic_params: IdRange = IdRange.empty(),
    /// Range of ParamId
    pub params: IdRange = IdRange.empty(),
    pub return_type: TypeId = NO_NODE,
    pub body: BlockStmt = BlockStmt.empty(),
    pub is_async: bool = false,
    pub is_static: bool = false,
    pub is_unsafe: bool = false,
    /// Range of MetaItemId
    pub meta: IdRange = IdRange.empty(),
    pub is_pub: bool = false,
}

pub struct Param {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    pub ty: TypeId = NO_NODE,
    pub is_comptime: bool = false,
    pub is_noalias: bool = false,
    pub is_mut: bool = false,
    pub is_move: bool = false,
    /// Range of MetaItemId
    pub meta: IdRange = IdRange.empty(),
    pub default_expr: ExprId = NO_NODE,
}

pub struct Field {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    pub ty: TypeId = NO_NODE,
    /// Range of MetaItemId
    pub meta: IdRange = IdRange.empty(),
    pub default_expr: ExprId = NO_NODE,
    pub is_pub: bool = false,
    pub is_static: bool = false,
}

pub struct MethodSig {
    pub span: Span = Span.empty(),
    pub ident: Ident = Ident.empty(),
    /// Range of GenericParamId
    pub generic_params: IdRange = IdRange.empty(),
    /// Range of ParamId
    pub params: IdRange = IdRange.empty(),
    pub return_type: TypeId = NO_NODE,
    pub default_body: BlockStmt? = null,
    pub is_unsafe: bool = false,
    pub is_static: bool = false,
}

// ============================================================================
// Statements (ast.rs: lines 267-471)
// ============================================================================

pub enum VarDeclKind {
    Let,
    Const,
}

pub struct VarDecl {
    pub span: Span = Span.empty(),
    pub kind: VarDeclKind = VarDeclKind.Let,
    pub pat: PatternId = NO_NODE,
    pub ty: TypeId = NO_NODE,
    pub init_expr: ExprId = NO_NODE,
    pub is_threadlocal: bool = false,
    pub is_pub: bool = false,
    pub is_export: bool = false,
    pub is_pub_export: bool = false,
    pub is_comptime: bool = false,
    pub is_extern: bool = false,
    pub is_c: bool = false,
}

pub struct ReturnStmt {
    pub span: Span = Span.empty(),
    pub arg: ExprId = NO_NODE,
}

pub struct IfStmt {
    pub span: Span = Span.empty(),
    /// Condition expression (ast.rs: IfStmt.test)
    pub cond: ExprId = NO_NODE,
    pub cons: StmtId = NO_NODE,
    pub alt: StmtId = NO_NODE,
    pub is_comptime: bool = false,
    pub capture: Ident? = null,
    pub is_ptr_capture: bool = false,
}

pub struct WhileStmt {
    pub span: Span = Span.empty(),
    /// Condition expression (ast.rs: WhileStmt.test)
    pub cond: ExprId = NO_NODE,
    pub body: StmtId = NO_NODE,
    pub capture: Ident? = null,
    pub is_ptr_capture: bool = false,
    pub label: Ident? = null,
    pub continue_expr: ExprId = NO_NODE,
    pub is_inline: bool = false,
}

pub enum IterMode {
    Borrow,
    MutBorrow,
    Move,
}

pub struct ForStmt {
    pub span: Span = Span.empty(),
    pub mode: IterMode = IterMode.Borrow,
    pub pat: PatternId = NO_NODE,
    pub expr: ExprId = NO_NODE,
    pub body: StmtId = NO_NODE,
    pub is_comptime: bool = false,
    pub label: Ident? = null,
    pub raw_header: StrRef? = null,
}

pub struct TryCatchStmt {
    pub span: Span = Span.empty(),
    pub try_block: BlockStmt = BlockStmt.empty(),
    pub err_ident: Ident? = null,
    pub is_err_mut: bool = false,
    pub catch_body: StmtId = NO_NODE,
}

pub enum Stmt {
    Expr: ExprId,
    Var: VarDeclId,
    Return: ReturnStmt,
    Break,
    Continue,
    If: IfStmtId,
    While: WhileStmtId,
    For: ForStmtId,
    Match: MatchExprId,
    Spawn: SpawnExprId,
    Defer: StmtId,
    ErrDefer: StmtId,
    ComptimeBlock: BlockStmt,
    Block: BlockStmt,
    UnsafeBlock: BlockStmt,
    ArenaBlock: BlockStmt,
    TryCatch: TryCatchStmtId,
    Func: FuncId,
    Fuzz: FuzzDeclId,
}

// ============================================================================
// Patterns (ast.rs: lines 340-414)
// ============================================================================

pub enum RangeBound {
    Int: i128,
    Ident: Ident,
    NegIdent: Ident,
}

pub struct RangePattern {
    pub start: RangeBound = RangeBound{ Int: 0 },
    pub end: RangeBound = RangeBound{ Int: 0 },
    pub inclusive: bool = false,
}

pub struct BindingPattern {
    pub ident: Ident = Ident.empty(),
    pub subpat: PatternId = NO_NODE,
}

pub struct TypeMatchPattern {
    pub ident: Ident = Ident.empty(),
    pub ty: TypeId = NO_NODE,
}

pub enum DestructureMode {
    ReadOnly,
    MutBorrow,
    Move,
}

pub struct ObjectPatProp {
    pub key: Ident = Ident.empty(),
    pub val: PatternId = NO_NODE,
    pub is_rest: bool = false,
    pub mode: DestructureMode = DestructureMode.ReadOnly,
}

pub struct EnumPattern {
    pub span: Span = Span.empty(),
    pub enum_name: Ident = Ident.empty(),
    pub variant_name: Ident = Ident.empty(),
    /// Optional range of ObjectPatPropId
    pub fields: IdRange? = null,
    /// Optional range of PatternId
    pub tuple_pats: IdRange? = null,
}

pub enum Lit {
    Int: i128,
    Float: f64,
    Str: StrRef,
    Bool: bool,
    Null,
    Undefined,
}

pub enum Pattern {
    Ident: Ident,
    /// Range of PatternId
    Array: IdRange,
    /// Range of PatternId
    Tuple: IdRange,
    /// Range of ObjectPatPropId
    Object: IdRange,
    Enum: EnumPatternId,
    Lit: Lit,
    Rest: PatternId,
    Wildcard,
    Null,
    Err: PatternId,
    Range: RangePatternId,
    /// Range of PatternId
    Or: IdRange,
    Binding: BindingPattern,
    TypeMatch: TypeMatchPattern,
    Type: TypeId,
    Expr: ExprId,
}

// ============================================================================
// Types (ast.rs: lines 773-873)
// ============================================================================

pub enum ErrorType {
    Named: Ident,
    /// Range of IdentId
    Union: IdRange,
    /// Range of IdentId
    AnonSet: IdRange,
    BoxDyn: Ident,
    DefaultError,
    AnyErr,
}

pub enum ArraySize {
    Literal: usize,
    Ident: Ident,
    Expr: StrRef,
}

pub struct FixedArrayType {
    pub elem: TypeId = NO_NODE,
    pub size: ArraySize = ArraySize{ Literal: 0 },
}

pub struct TypePair {
    pub key: TypeId = NO_NODE,
    pub val: TypeId = NO_NODE,
}

pub struct FnType {
    /// Range of TypeId
    pub params: IdRange = IdRange.empty(),
    pub ret: TypeId = NO_NODE,
}

pub struct ResultTypeNode {
    pub ok_ty: TypeId = NO_NODE,
    pub err_ty: ErrorType = ErrorType.DefaultError,
}

pub struct BorrowTypeNode {
    pub inner: TypeId = NO_NODE,
    pub is_mut: bool = false,
    /// Range of StrId
    pub lifetimes: IdRange = IdRange.empty(),
}

pub struct RawPtrType {
    pub inner: TypeId = NO_NODE,
    pub depth: usize = 1,
}

pub struct SentinelType {
    pub inner: TypeId = NO_NODE,
    pub sentinel: StrRef = StrRef.empty(),
}

pub struct AlignedType {
    pub qual: StrRef = StrRef.empty(),
    pub inner: TypeId = NO_NODE,
}

pub struct ConditionalType {
    pub cond: ExprId = NO_NODE,
    pub then_ty: TypeId = NO_NODE,
    pub else_ty: TypeId = NO_NODE,
}

/// Complete 46-variant type AST matching `cpc/src/ast.rs::Type`.
pub enum TypeNode {
    U8,
    I8,
    U16,
    I16,
    I32,
    U32,
    I64,
    U64,
    I128,
    U128,
    ISize,
    USize,
    F32,
    F64,
    Bool,
    String,
    Void,
    Any,
    Array: TypeId,
    FixedArray: FixedArrayType,
    Map: TypePair,
    Dict: TypePair,
    Set: TypeId,
    /// Range of TypeId
    Tuple: IdRange,
    /// Range of FieldId
    Object: IdRange,
    Ref: Ident,
    Fn: FnType,
    PID,
    Unknown,
    ErrorUnion: TypeId,
    ResultType: ResultTypeNode,
    Optional: TypeId,
    BorrowType: BorrowTypeNode,
    Shared: TypeId,
    BoxDyn: Ident,
    BareDyn: Ident,
    RawPtr: RawPtrType,
    ManyRawPtr: TypeId,
    CPtr: TypeId,
    SentinelPtr: SentinelType,
    SentinelSlice: SentinelType,
    CStr,
    CFn: FnType,
    Auto,
    Aligned: AlignedType,
    Conditional: ConditionalType,
}

// ============================================================================
// Expressions & Operators (ast.rs: lines 473-771)
// ============================================================================

pub enum BinaryOp {
    Assign,
    Add,
    Sub,
    Mul,
    Div,
    Mod,
    BitAnd,
    BitOr,
    BitXor,
    Shl,
    Shr,
    LogicalAnd,
    LogicalOr,
    Eq,
    NotEq,
    Lt,
    Gt,
    LtEq,
    GtEq,
    Pipe,
    WrappingAdd,
    WrappingSub,
    WrappingMul,
    SaturatingAdd,
    SaturatingSub,
    SaturatingMul,
    SaturatingShl,
    Concat,
    Repeat,
}

pub fn binaryOpSymbol(op: BinaryOp): []const u8 {
    return match (op) {
        BinaryOp.Assign => "=",
        BinaryOp.Add => "+",
        BinaryOp.Sub => "-",
        BinaryOp.Mul => "*",
        BinaryOp.Div => "/",
        BinaryOp.Mod => "%",
        BinaryOp.BitAnd => "&",
        BinaryOp.BitOr => "|",
        BinaryOp.BitXor => "^",
        BinaryOp.Shl => "<<",
        BinaryOp.Shr => ">>",
        BinaryOp.LogicalAnd => "&&",
        BinaryOp.LogicalOr => "||",
        BinaryOp.Eq => "==",
        BinaryOp.NotEq => "!=",
        BinaryOp.Lt => "<",
        BinaryOp.Gt => ">",
        BinaryOp.LtEq => "<=",
        BinaryOp.GtEq => ">=",
        BinaryOp.Pipe => "|>",
        BinaryOp.WrappingAdd => "+%",
        BinaryOp.WrappingSub => "-%",
        BinaryOp.WrappingMul => "*%",
        BinaryOp.SaturatingAdd => "+|",
        BinaryOp.SaturatingSub => "-|",
        BinaryOp.SaturatingMul => "*|",
        BinaryOp.SaturatingShl => "<<|",
        BinaryOp.Concat => "++",
        BinaryOp.Repeat => "**",
    };
}

pub struct BinExpr {
    pub span: Span = Span.empty(),
    pub op: BinaryOp = BinaryOp.Add,
    pub left: ExprId = NO_NODE,
    pub right: ExprId = NO_NODE,
}

pub struct CallExpr {
    pub span: Span = Span.empty(),
    pub callee: ExprId = NO_NODE,
    /// Range of ExprId
    pub args: IdRange = IdRange.empty(),
    pub is_comptime: bool = false,
}

pub struct MemberExpr {
    pub span: Span = Span.empty(),
    pub obj: ExprId = NO_NODE,
    pub prop: Ident = Ident.empty(),
}

pub struct SliceExpr {
    pub span: Span = Span.empty(),
    pub obj: ExprId = NO_NODE,
    pub start: ExprId = NO_NODE,
    pub end: ExprId = NO_NODE,
    pub sentinel: ExprId = NO_NODE,
}

pub struct MatchExpr {
    pub span: Span = Span.empty(),
    pub disc: ExprId = NO_NODE,
    /// Range of MatchArmId
    pub arms: IdRange = IdRange.empty(),
}

pub struct MatchArm {
    pub span: Span = Span.empty(),
    pub pat: PatternId = NO_NODE,
    pub guard: ExprId = NO_NODE,
    pub body: StmtId = NO_NODE,
    pub is_inline: bool = false,
    pub capture: Ident? = null,
    pub is_capture_ptr: bool = false,
}

pub struct SpawnExpr {
    pub span: Span = Span.empty(),
    pub callee: ExprId = NO_NODE,
    /// Range of ExprId
    pub args: IdRange = IdRange.empty(),
}

pub struct ZigEscapeExpr {
    pub span: Span = Span.empty(),
    pub code: StrRef = StrRef.empty(),
}

pub struct QuestionFallbackExpr {
    pub expr: ExprId = NO_NODE,
    pub fallback: ExprId = NO_NODE,
    pub is_return_fallback: bool = false,
}

pub struct NullCoalesceExpr {
    pub left: ExprId = NO_NODE,
    pub right: ExprId = NO_NODE,
}

pub struct CatchExpr {
    pub expr: ExprId = NO_NODE,
    pub err_ident: Ident? = null,
    pub is_err_mut: bool = false,
    pub body: StmtId = NO_NODE,
}

pub struct DowncastExpr {
    pub obj: ExprId = NO_NODE,
    pub target_ty: Ident = Ident.empty(),
    pub is_mut: bool = false,
}

pub struct ArrayRepeatExpr {
    pub val: ExprId = NO_NODE,
    pub count: ExprId = NO_NODE,
}

pub struct ObjectField {
    pub key: Ident? = null,
    pub val: ExprId = NO_NODE,
    pub is_spread: bool = false,
}

pub struct IndexExpr {
    pub obj: ExprId = NO_NODE,
    pub index: ExprId = NO_NODE,
}

pub enum ArrowBody {
    Expr: ExprId,
    Block: BlockStmt,
}

pub struct ArrowExpr {
    pub span: Span = Span.empty(),
    pub is_async: bool = false,
    /// Range of PatternId
    pub params: IdRange = IdRange.empty(),
    pub return_type: TypeId = NO_NODE,
    pub body: ArrowBody = ArrowBody{ Expr: NO_NODE },
}

pub struct EnumInitField {
    pub key: Ident = Ident.empty(),
    pub val: ExprId = NO_NODE,
}

pub struct EnumInitExpr {
    pub span: Span = Span.empty(),
    pub enum_name: Ident = Ident.empty(),
    pub variant_name: Ident = Ident.empty(),
    /// Optional range of EnumInitFieldId
    pub fields: IdRange? = null,
    /// Optional range of ExprId
    pub tuple_args: IdRange? = null,
}

pub struct TemplateLit {
    pub span: Span = Span.empty(),
    /// Range of StrId
    pub quasis: IdRange = IdRange.empty(),
    /// Range of ExprId
    pub expressions: IdRange = IdRange.empty(),
}

pub struct BorrowExpr {
    pub expr: ExprId = NO_NODE,
    pub is_mut: bool = false,
}

pub struct BuiltinCall {
    pub span: Span = Span.empty(),
    pub name: StrRef = StrRef.empty(),
    /// Range of ExprId
    pub args: IdRange = IdRange.empty(),
}

pub struct TypeSpanExpr {
    pub span: Span = Span.empty(),
    pub target_ty: TypeId = NO_NODE,
}

pub struct ExprSpanExpr {
    pub span: Span = Span.empty(),
    pub expr: ExprId = NO_NODE,
}

pub struct RangeExpr {
    pub span: Span = Span.empty(),
    pub start: ExprId = NO_NODE,
    pub end: ExprId = NO_NODE,
    pub inclusive: bool = false,
}

pub struct CastExpr {
    pub span: Span = Span.empty(),
    pub expr: ExprId = NO_NODE,
    pub target_ty: TypeId = NO_NODE,
}

pub struct IfExpr {
    pub span: Span = Span.empty(),
    /// Condition expression (ast.rs: IfExpr.test)
    pub cond: ExprId = NO_NODE,
    pub cons: ExprId = NO_NODE,
    pub alt: ExprId = NO_NODE,
    pub is_comptime: bool = false,
    pub capture: Ident? = null,
    pub is_ptr_capture: bool = false,
}

pub struct LabeledContinueExpr {
    pub span: Span = Span.empty(),
    pub label: Ident = Ident.empty(),
}

pub struct SpanOptExpr {
    pub span: Span = Span.empty(),
    pub value: ExprId = NO_NODE,
}

pub struct LabeledBreakExpr {
    pub span: Span = Span.empty(),
    pub label: Ident = Ident.empty(),
    pub value: ExprId = NO_NODE,
}

pub struct LabeledBlockExpr {
    pub label: Ident? = null,
    pub block: BlockStmt = BlockStmt.empty(),
}

pub struct WhileExpr {
    pub stmt: WhileStmtId = NO_NODE,
    pub else_expr: ExprId = NO_NODE,
}

pub struct InlineAsmExpr {
    pub span: Span = Span.empty(),
    pub is_volatile: bool = false,
    pub content: StrRef = StrRef.empty(),
}

pub struct ComptimeMapExpr {
    pub span: Span = Span.empty(),
    pub target_ty: TypeId = NO_NODE,
    /// Range of ObjectFieldId
    pub entries: IdRange = IdRange.empty(),
}

/// Complete 56-variant expression AST matching `cpc/src/ast.rs::Expr`.
pub enum Expr {
    Ident: Ident,
    Lit: Lit,
    Bin: BinExpr,
    Call: CallExpr,
    New: CallExpr,
    Member: MemberExprId,
    OptMember: MemberExprId,
    OptCall: CallExpr,
    Slice: SliceExpr,
    Match: MatchExprId,
    Spawn: SpawnExprId,
    /// NO_NODE when None
    Receive: TypeId,
    Zig: ZigEscapeExpr,
    Question: ExprId,
    QuestionFallback: QuestionFallbackExpr,
    NullCoalesce: NullCoalesceExpr,
    Catch: CatchExprId,
    ErrWrap: ExprId,
    BoxNew: ExprId,
    Downcast: DowncastExprId,
    /// Range of ExprId
    Array: IdRange,
    ArrayRepeat: ArrayRepeatExpr,
    /// Range of ObjectFieldId
    Object: IdRange,
    /// Range of ObjectFieldId
    Dict: IdRange,
    Index: IndexExpr,
    Arrow: ArrowExprId,
    EnumInit: EnumInitExprId,
    Template: TemplateLitId,
    Await: ExprId,
    Move: ExprId,
    Borrow: BorrowExpr,
    Builtin: BuiltinCall,
    ReflectType: TypeSpanExpr,
    TypeVal: TypeSpanExpr,
    ReflectOf: ExprSpanExpr,
    PipePlaceholder: Span,
    Range: RangeExpr,
    Cast: CastExpr,
    Deref: ExprId,
    Unwrap: ExprId,
    BitNot: ExprId,
    Neg: ExprId,
    Unsafe: BlockStmt,
    Comptime: BlockStmt,
    ComptimeExpr: ExprId,
    Arena: BlockStmt,
    If: IfExprId,
    Continue: Span,
    LabeledContinue: LabeledContinueExprId,
    Break: SpanOptExpr,
    LabeledBreak: LabeledBreakExprId,
    LabeledBlock: LabeledBlockExprId,
    While: WhileExpr,
    Return: SpanOptExpr,
    InlineAsm: InlineAsmExpr,
    ComptimeMap: ComptimeMapExpr,
}
