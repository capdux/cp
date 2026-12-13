// Type definitions for CP

export error TransformPluginError { ReferenceError, InvalidSyntax, OutOfMemory }

export enum ValueKind {
    Undefined,
    Null,
    Bool,
    Number,
    String
}

export class ConstValue {
    kind: ValueKind,
    bool_val: bool,
    num_val: f64,
    str_val: &[]u8,
    fn undefinedVal(): ConstValue;
    fn nullVal(): ConstValue;
    fn boolVal(v: bool): ConstValue;
    fn numberVal(v: f64): ConstValue;
    fn stringVal(v: &[]u8): ConstValue;
    fn isTruthy(_: ConstValue): bool;
    fn isNullish(_: ConstValue): bool;
    fn typeofStr(_: ConstValue): &[]u8;
    fn strictEqual(_: ConstValue, other: ConstValue): bool;
    fn toNumber(_: ConstValue): f64;
}

export class EvalResult {
    confident: bool,
    value: ConstValue,
    fn unconfident(): EvalResult;
    fn ok(v: ConstValue): EvalResult;
}

export enum ExprKind {
    Identifier,
    Literal,
    Unary,
    Binary,
    Logical,
    Conditional,
    Member,
    Call,
    Object,
    Assignment,
    Raw
}

export class ObjectProp {
    key: &[]u8,
    is_string_key: bool,
    computed: bool,
    is_spread: bool,
    is_getter_or_setter: bool,
    value: &mut Expr,
}

export class Expr {
    kind: ExprKind,
    name: &[]u8,
    lit: ConstValue,
    op: &[]u8,
    left: (&mut Expr)?,
    right: (&mut Expr)?,
    test_expr: (&mut Expr)?,
    consequent: (&mut Expr)?,
    alternate: (&mut Expr)?,
    object: (&mut Expr)?,
    property: (&mut Expr)?,
    computed: bool,
    callee: (&mut Expr)?,
    args: []&mut Expr,
    props: []ObjectProp,
    raw_code: &[]u8,
    is_write_target: bool,
    side_effect_unsafe: bool,
}

export enum StmtKind {
    VarDecl,
    FuncDecl,
    IfStmt,
    ExprStmt,
    ImportDecl,
    ExportNamed,
    ExportDefault,
    ExportAll,
    RawStmt,
    Removed
}

export class ImportSpec {
    local: &[]u8,
    imported: &[]u8,
    is_default: bool,
    is_namespace: bool,
}

export class ExportSpec {
    local: &[]u8,
    exported: &[]u8,
}

export class DestructProp {
    key: &[]u8,
    local: &[]u8,
}

export class Stmt {
    kind: StmtKind,
    var_kind: &[]u8,
    id: &[]u8,
    init_expr: (&mut Expr)?,
    destruct_props: []DestructProp,
    params: []&[]u8,
    body_stmts: []&mut Stmt,
    test_expr: (&mut Expr)?,
    consequent_stmts: []&mut Stmt,
    alternate_stmts: []&mut Stmt,
    expr: (&mut Expr)?,
    source: &[]u8,
    import_specs: []ImportSpec,
    export_specs: []ExportSpec,
    is_type_only: bool,
    is_declaration: bool,
    raw_code: &[]u8,
    line: u32,
}

export class BindingInfo {
    name: &[]u8,
    kind: &[]u8,
    scope_depth: u32,
    is_flow_declared: bool,
    referenced: bool,
    constant_violations: u32,
    init_expr: (&mut Expr)?,
}

export class Scope {
    bindings: std.ArrayList(BindingInfo),
    globals: std.ArrayList([]const u8),
    labels: std.ArrayList([]const u8),
    references: std.ArrayList([]const u8),
    uids: std.ArrayList([]const u8),
    depth: u32,
    fn init(depth: u32): Scope;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addBinding(_: auto, allocator: std.mem.Allocator, info: BindingInfo): !void;
    fn getBinding(_: &Scope, name: &[]u8): BindingInfo?;
    fn hasBinding(_: &Scope, name: &[]u8): bool;
    fn listHas(items: &[]&[]u8, name: &[]u8): bool;
    fn isNameUsed(_: &Scope, name: &[]u8): bool;
    fn generateUid(_: auto, allocator: std.mem.Allocator, base: &[]u8): ![]u8;
}

export class Program {
    body: std.ArrayList(*Stmt),
    scope: Scope,
    is_wrapped_module: bool,
    define_params: std.ArrayList([]const u8),
    fn init(): Program;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn isValidIdentifier(s: &[]u8): bool;
export fn allocExpr(allocator: std.mem.Allocator, expr: Expr): !&mut Expr;
export fn allocStmt(allocator: std.mem.Allocator, stmt: Stmt): !&mut Stmt;
export fn makeIdentifier(allocator: std.mem.Allocator, name: &[]u8): !&mut Expr;
export fn makeLiteral(allocator: std.mem.Allocator, val: ConstValue): !&mut Expr;
export fn makeStringLiteral(allocator: std.mem.Allocator, s: &[]u8): !&mut Expr;
export fn makeBoolLiteral(allocator: std.mem.Allocator, b: bool): !&mut Expr;
export fn makeNumberLiteral(allocator: std.mem.Allocator, n: f64): !&mut Expr;
export fn makeMember(allocator: std.mem.Allocator, obj: &mut Expr, prop: &mut Expr, computed: bool): !&mut Expr;
export fn makeCall(allocator: std.mem.Allocator, callee: &mut Expr, args: []&mut Expr): !&mut Expr;
export fn cloneExpr(allocator: std.mem.Allocator, node: &Expr): !&mut Expr;
export fn appendQuotedString(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export fn renderExpr(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), expr: &Expr): !void;
export fn renderStmt(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), stmt: &Stmt): !void;
export fn renderProgram(allocator: std.mem.Allocator, prog: &Program): ![]u8;
export class ConstantFoldingStats {
    expressions_folded: usize,
    branches_stripped: usize,
    functions_removed: usize,
    vars_hoisted: usize,
    passes: usize,
}

export fn isSideEffectSafe(expr: &Expr): bool;
export fn evaluateExpr(allocator: std.mem.Allocator, expr: &Expr): !EvalResult;
export fn foldExpr(allocator: std.mem.Allocator, expr: &mut Expr, stats: &mut ConstantFoldingStats, stripped: &mut bool): !&mut Expr;
export fn constantFoldingPlugin(allocator: std.mem.Allocator, program: &mut Program): !ConstantFoldingStats;
export class InlinePlatformChecks {
    require_name: &[]u8,
    fn init(require_name: &[]u8): InlinePlatformChecks;
    fn isToplevelBinding(binding: BindingInfo?, is_wrapped_module: bool): bool;
    fn checkRequireArgs(args: []&mut Expr, dependency_id: &[]u8): bool;
    fn isRequireCall(_: &InlinePlatformChecks, node: &Expr, dependency_id: &[]u8): bool;
    fn mapImportName(pattern: &[]u8): &[]u8;
    fn isImport(_: &InlinePlatformChecks, node: &Expr, patterns: &[]&[]u8): bool;
    fn isImportOrGlobal(_: &InlinePlatformChecks, node: &Expr, scope: &Scope, patterns: &[]&[]u8, is_wrapped_module: bool): bool;
    fn isPlatformOS(_: &InlinePlatformChecks, node: &Expr, scope: &Scope, is_wrapped_module: bool): bool;
    fn isReactPlatformOS(_: &InlinePlatformChecks, node: &Expr, scope: &Scope, is_wrapped_module: bool): bool;
    fn isPlatformNode(_: &InlinePlatformChecks, node: &Expr, scope: &Scope, is_wrapped_module: bool): bool;
    fn isPlatformSelect(_: &InlinePlatformChecks, node: &Expr, scope: &Scope, is_wrapped_module: bool): bool;
    fn isReactPlatformSelect(_: &InlinePlatformChecks, node: &Expr, scope: &Scope, is_wrapped_module: bool): bool;
    fn isPlatformSelectNode(_: &InlinePlatformChecks, node: &Expr, scope: &Scope, is_wrapped_module: bool): bool;
}

export fn createInlinePlatformChecks(require_name: &[]u8): InlinePlatformChecks;
export class InlinePluginOptions {
    dev: bool,
    inline_platform: bool,
    is_wrapped: bool,
    platform: &[]u8,
    require_name: &[]u8,
}

export class InlinePluginStats {
    dev_inlined: usize,
    node_env_inlined: usize,
    platform_os_inlined: usize,
    platform_select_inlined: usize,
}

export fn inlinePlugin(allocator: std.mem.Allocator, program: &mut Program, opts: InlinePluginOptions): !InlinePluginStats;
export class ImportExportOptions {
    import_default: &[]u8,
    import_all: &[]u8,
    resolve: bool,
    out_is_es_module: bool,
}

export class ExportAllEntry {
    file: &[]u8,
    line: u32,
}

export class ExportNamedEntry {
    local: &[]u8,
    remote: &[]u8,
    line: u32,
}

export class ExportDefaultEntry {
    local: &[]u8,
    line: u32,
}

export class ImportExportResult {
    is_es_module: bool,
    imports_lowered: usize,
    exports_lowered: usize,
    export_all_count: usize,
    export_default_count: usize,
    export_named_count: usize,
}

export fn importExportPlugin(allocator: std.mem.Allocator, program: &mut Program, opts: ImportExportOptions): !ImportExportResult;
export class IgnoredMemberEntry {
    module_name: &[]u8,
    member_name: &[]u8,
}

export class InlineRequiresOptions {
    ignored_requires: &[]&[]u8,
    inlineable_calls: &[]&[]u8,
    non_memoized_modules: &[]&[]u8,
    ignored_member_expressions: &[]IgnoredMemberEntry,
    memoize_calls: bool,
}

export class InlineRequiresStats {
    declarations_inlined: usize,
    destructured_inlined: usize,
    member_inlined: usize,
    references_replaced: usize,
    memo_vars_created: usize,
}

export fn inlineRequiresPlugin(allocator: std.mem.Allocator, program: &mut Program, opts: InlineRequiresOptions): !InlineRequiresStats;
export enum DefineParamKind {
    Undefined,
    RawJson,
    String,
    Int,
    Bool
}

export class DefineParam {
    kind: DefineParamKind,
    str_val: &[]u8,
    int_val: i64,
    bool_val: bool,
    fn undef(): DefineParam;
    fn rawJson(json: &[]u8): DefineParam;
    fn str(s: &[]u8): DefineParam;
    fn integer(v: i64): DefineParam;
    fn boolean(v: bool): DefineParam;
}

export fn addParamsToDefineCall(allocator: std.mem.Allocator, code: &[]u8, params_to_add: &[]DefineParam): ![]u8;
export class NormalizePseudoGlobalsOptions {
    reserved_names: &[]&[]u8,
}

export fn getShortName(allocator: std.mem.Allocator, full_name: &[]u8, used_names: &mut std.ArrayList([]const u8)): ![]u8;
export fn normalizePseudoGlobals(allocator: std.mem.Allocator, program: &mut Program, options: NormalizePseudoGlobalsOptions): ![][]u8;
export fn getTransformPluginCacheKeyFiles(): &[]&[]u8;
