// Type definitions for CP

export enum Atom {
    Bool,
    Char,
    U8,
    U16,
    U32,
    U64,
    Usize,
    I8,
    I16,
    I32,
    I64,
    Isize,
    F32,
    F64,
    CxxString,
    RustString
}

export enum Lang {
    Cxx,
    CxxUnchecked,
    Rust
}

export enum Safety {
    Safe,
    Unsafe
}

export enum DeriveTrait {
    BitAnd,
    BitOr,
    BitXor,
    Clone,
    Copy,
    Debug,
    Default,
    Eq,
    ExternType,
    Hash,
    Ord,
    PartialEq,
    PartialOrd,
    Serialize,
    Deserialize
}

export enum IncludeKind {
    Quoted,
    Bracketed
}

export class Span {
    line: usize,
    col: usize,
    fn zero(): Span;
    fn at(line: usize, col: usize): Span;
}

export class Namespace {
    segments: std.ArrayList([]u8),
    fn root(): Namespace;
    fn parse(alloc: std.mem.Allocator, raw: &[]u8): !Namespace;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Namespace;
    fn isEmpty(): bool;
    fn len(): usize;
    fn eql(other: Namespace): bool;
    fn formatCppPrefixAlloc(alloc: std.mem.Allocator): ![]u8;
    fn formatJoinedAlloc(alloc: std.mem.Allocator, sep: &[]u8): ![]u8;
}

export class ForeignName {
    text: []u8,
    fn parse(alloc: std.mem.Allocator, raw: &[]u8): !ForeignName;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ForeignName;
}

export class Pair {
    namespace: Namespace,
    cxx: ForeignName,
    rust: []u8,
    fn create(alloc: std.mem.Allocator, ns: Namespace, cxx_name: &[]u8, rust_name: &[]u8): !Pair;
    fn simple(alloc: std.mem.Allocator, ns: Namespace, name: &[]u8): !Pair;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Pair;
    fn toFullyQualifiedCppAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class Doc {
    fragments: std.ArrayList([]u8),
    hidden: bool,
    fn empty(): Doc;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, line: &[]u8): !void;
    fn isEmpty(): bool;
    fn clone(alloc: std.mem.Allocator): !Doc;
}

export class Diagnostic {
    span: Span,
    message: []u8,
    fn create(alloc: std.mem.Allocator, span: Span, msg: &[]u8): !Diagnostic;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Diagnostics {
    errors: std.ArrayList(Diagnostic),
    fn init(): Diagnostics;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, span: Span, msg: &[]u8): !void;
    fn hasErrors(): bool;
    fn len(): usize;
    fn formatAllAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn isValidCppIdent(s: &[]u8): bool;
export fn isCppKeyword(ident: &[]u8): bool;
export enum CfgExprKind {
    Unconditional,
    Eq,
    All,
    Any,
    Not
}

export class CfgExpr {
    kind: CfgExprKind,
    ident: []u8,
    value: ([]u8)?,
    children: std.ArrayList(*CfgExpr),
    fn unconditional(): CfgExpr;
    fn eq(alloc: std.mem.Allocator, ident: &[]u8, value: (&[]u8)?): !CfgExpr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !CfgExpr;
    fn isUnconditional(): bool;
    fn merge(_: auto, alloc: std.mem.Allocator, other: CfgExpr): !void;
    fn eval(evaluator: CfgEvaluator): bool;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
    fn writeTo(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8)): !void;
}

export class CfgEntry {
    key: []u8,
    val: ([]u8)?,
}

export class CfgEvaluator {
    entries: std.ArrayList(CfgEntry),
    default_true_if_unknown: bool,
    fn init(): CfgEvaluator;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setFlag(_: auto, alloc: std.mem.Allocator, key: &[]u8): !void;
    fn setKeyValue(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn parseAndAddFlag(_: auto, alloc: std.mem.Allocator, spec: &[]u8): !void;
    fn matches(key: &[]u8, expected_val: (&[]u8)?): bool;
}

export fn parseCfgExpr(alloc: std.mem.Allocator, raw: &[]u8): !CfgExpr;
export class ParsedAttrs {
    doc: Doc,
    derives: std.ArrayList(DeriveTrait),
    repr: Atom?,
    namespace: Namespace?,
    cxx_name: ForeignName?,
    rust_name: ([]u8)?,
    cfg: CfgExpr,
    must_use: bool,
    self_type: ([]u8)?,
    fn empty(): ParsedAttrs;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasDerive(d: DeriveTrait): bool;
    fn parseAttrLine(_: auto, alloc: std.mem.Allocator, raw_attr: &[]u8): !void;
}

export enum TypeKind {
    Ident,
    RustBox,
    RustVec,
    UniquePtr,
    SharedPtr,
    WeakPtr,
    Ref,
    Ptr,
    Str,
    CxxVector,
    Fn,
    Void,
    SliceRef,
    Array
}

export class CxxType {
    kind: TypeKind,
    ident: []u8,
    atom: Atom?,
    inner: (&mut CxxType)?,
    mutable: bool,
    pinned: bool,
    lifetime: ([]u8)?,
    array_len: usize,
    fn_args: std.ArrayList(*CxxType),
    fn_ret: (&mut CxxType)?,
    fn_throws: bool,
    fn makeVoid(): CxxType;
    fn makeIdent(alloc: std.mem.Allocator, name: &[]u8): !CxxType;
    fn makeStr(alloc: std.mem.Allocator, lifetime: (&[]u8)?): !CxxType;
    fn makeWrapper(alloc: std.mem.Allocator, kind: TypeKind, inner_val: CxxType): !CxxType;
    fn makeRef(alloc: std.mem.Allocator, inner_val: CxxType, mutable: bool, pinned: bool): !CxxType;
    fn makePtr(alloc: std.mem.Allocator, inner_val: CxxType, mutable: bool): !CxxType;
    fn makeSliceRef(alloc: std.mem.Allocator, inner_val: CxxType, mutable: bool): !CxxType;
    fn makeArray(alloc: std.mem.Allocator, inner_val: CxxType, len: usize): !CxxType;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !CxxType;
    fn isVoid(): bool;
    fn isIndirect(): bool;
    fn formatRustAlloc(alloc: std.mem.Allocator): ![]u8;
    fn writeRust(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8)): !void;
}

export class IncludeItem {
    path: []u8,
    kind: IncludeKind,
    cfg: CfgExpr,
    span: Span,
    fn create(alloc: std.mem.Allocator, path: &[]u8, kind: IncludeKind, span: Span): !IncludeItem;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class VarItem {
    cfg: CfgExpr,
    doc: Doc,
    name: Pair,
    ty: CxxType,
    span: Span,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class VariantItem {
    cfg: CfgExpr,
    doc: Doc,
    name: Pair,
    discriminant: i128,
    explicit_discriminant: bool,
    span: Span,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StructItem {
    cfg: CfgExpr,
    doc: Doc,
    derives: std.ArrayList(DeriveTrait),
    name: Pair,
    fields: std.ArrayList(VarItem),
    span: Span,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasDerive(d: DeriveTrait): bool;
}

export class EnumItem {
    cfg: CfgExpr,
    doc: Doc,
    derives: std.ArrayList(DeriveTrait),
    name: Pair,
    variants: std.ArrayList(VariantItem),
    repr: Atom,
    explicit_repr: bool,
    span: Span,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ExternTypeItem {
    cfg: CfgExpr,
    lang: Lang,
    doc: Doc,
    name: Pair,
    bounds_send: bool,
    bounds_sync: bool,
    is_trivial: bool,
    span: Span,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ReceiverItem {
    pinned: bool,
    mutable: bool,
    ty_name: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ExternFnItem {
    cfg: CfgExpr,
    lang: Lang,
    doc: Doc,
    name: Pair,
    safety: Safety,
    is_async: bool,
    receiver: ReceiverItem?,
    self_type: ([]u8)?,
    args: std.ArrayList(VarItem),
    ret: CxxType?,
    throws: bool,
    must_use: bool,
    span: Span,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isMethod(): bool;
    fn isAssociated(): bool;
    fn ownerTypeName(): (&[]u8)?;
}

export class TypeAliasItem {
    cfg: CfgExpr,
    doc: Doc,
    name: Pair,
    target_cpp: []u8,
    span: Span,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ImplItem {
    cfg: CfgExpr,
    ty: CxxType,
    negative: bool,
    span: Span,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum ApiKind {
    Include,
    Struct,
    Enum,
    CxxType,
    CxxFunction,
    RustType,
    RustFunction,
    TypeAlias,
    Impl
}

export class ApiItem {
    kind: ApiKind,
    include_item: IncludeItem?,
    struct_item: StructItem?,
    enum_item: EnumItem?,
    extern_type: ExternTypeItem?,
    extern_fn: ExternFnItem?,
    type_alias: TypeAliasItem?,
    impl_item: ImplItem?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BridgeFile {
    module_name: []u8,
    namespace: Namespace,
    apis: std.ArrayList(ApiItem),
    fn init(alloc: std.mem.Allocator, mod_name: &[]u8, ns: Namespace): !BridgeFile;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn apiCount(): usize;
}

export class DiscriminantSet {
    repr: Atom,
    next_val: i128,
    seen: std.ArrayList(i128),
    fn init(repr: Atom): DiscriminantSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insert(_: auto, alloc: std.mem.Allocator, explicit_val: i128?): !i128;
}

export fn parseBridgeSource(alloc: std.mem.Allocator, src: &[]u8): !BridgeFile;
export class Symbol {
    mangled: []u8,
    fn fromSegments(alloc: std.mem.Allocator, segments: &[]&[]u8): !Symbol;
    fn forExternFn(alloc: std.mem.Allocator, efn: ExternFnItem): !Symbol;
    fn forUniquePtr(alloc: std.mem.Allocator, type_name: &[]u8, op: &[]u8): !Symbol;
    fn forSharedPtr(alloc: std.mem.Allocator, type_name: &[]u8, op: &[]u8): !Symbol;
    fn forCxxVector(alloc: std.mem.Allocator, elem_name: &[]u8, op: &[]u8): !Symbol;
    fn forRustVec(alloc: std.mem.Allocator, elem_name: &[]u8, op: &[]u8): !Symbol;
    fn forRustBox(alloc: std.mem.Allocator, elem_name: &[]u8, op: &[]u8): !Symbol;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum TypeCategory {
    AtomType,
    SharedStruct,
    SharedEnum,
    CxxOpaqueType,
    RustOpaqueType,
    TypeAlias,
    Unknown
}

export class TypeEntry {
    rust_name: []u8,
    cxx_qualified: []u8,
    category: TypeCategory,
    api_index: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TypesIndex {
    entries: std.ArrayList(TypeEntry),
    struct_order: std.ArrayList(usize),
    has_cxx_string: bool,
    has_rust_string: bool,
    has_rust_str: bool,
    has_rust_slice: bool,
    has_rust_vec: bool,
    has_rust_box: bool,
    has_rust_fn: bool,
    has_unique_ptr: bool,
    has_shared_ptr: bool,
    has_weak_ptr: bool,
    has_cxx_vector: bool,
    has_array: bool,
    has_exception: bool,
    has_cstdint: bool,
    has_cstddef: bool,
    fn init(): TypesIndex;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn lookup(rust_name: &[]u8): TypeCategory;
    fn lookupCppName(rust_name: &[]u8): (&[]u8)?;
    fn scanType(_: auto, ty: CxxType);
    fn collect(alloc: std.mem.Allocator, bridge: BridgeFile): !TypesIndex;
    fn toposortStructs(_: auto, alloc: std.mem.Allocator, bridge: BridgeFile): !void;
    fn dfsStruct(_: auto, alloc: std.mem.Allocator, bridge: BridgeFile, struct_apis: &[]usize, state: []u8, idx: usize): !void;
}

export class TypeChecker {
    alloc: std.mem.Allocator,
    diag: Diagnostics,
    fn init(alloc: std.mem.Allocator): TypeChecker;
    fn deinit(_: auto);
    fn checkAll(_: auto, bridge: BridgeFile, types: TypesIndex): !void;
    fn checkDuplicateNames(_: auto, bridge: BridgeFile): !void;
    fn checkStruct(_: auto, st: StructItem, types: TypesIndex): !void;
    fn checkStructFieldType(_: auto, ty: CxxType, sp: Span, types: TypesIndex): !void;
    fn checkEnum(_: auto, en: EnumItem): !void;
    fn checkExternFn(_: auto, efn: ExternFnItem, types: TypesIndex): !void;
    fn checkType(_: auto, ty: CxxType, sp: Span, types: TypesIndex): !void;
}

export fn typecheckBridge(alloc: std.mem.Allocator, bridge: BridgeFile, types: TypesIndex): !Diagnostics;
export enum ImplKeyKind {
    RustBox,
    RustVec,
    UniquePtr,
    SharedPtr,
    WeakPtr,
    CxxVector
}

export class ImplKey {
    kind: ImplKeyKind,
    inner_rust_name: []u8,
    inner_cpp_name: []u8,
    is_primitive: bool,
    is_shared_struct: bool,
    is_shared_enum: bool,
    is_cxx_opaque: bool,
    is_rust_opaque: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: ImplKey): bool;
}

export class InstantiationSet {
    keys: std.ArrayList(ImplKey),
    fn init(): InstantiationSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn contains(kind: ImplKeyKind, inner_rust: &[]u8): bool;
    fn add(_: auto, alloc: std.mem.Allocator, kind: ImplKeyKind, inner_ty: CxxType, types: TypesIndex): !void;
    fn scanType(_: auto, alloc: std.mem.Allocator, ty: CxxType, types: TypesIndex): !void;
    fn collect(alloc: std.mem.Allocator, bridge: BridgeFile, types: TypesIndex): !InstantiationSet;
}

export enum AbiPassMode {
    DirectValue,
    IndirectReturnPtr,
    IndirectArgPtr,
    FatPointer,
    Void
}

export class AbiClassification {
    is_pod: bool,
    is_trivially_relocatable: bool,
    is_improper_ctype: bool,
    pass_mode: AbiPassMode,
    estimated_size_bytes: usize,
    estimated_align_bytes: usize,
}

export fn classifyTypeAbi(ty: CxxType, types: TypesIndex): AbiClassification;
export class StructLayoutEstimate {
    struct_name: &[]u8,
    field_count: usize,
    size_bytes: usize,
    align_bytes: usize,
    is_pod: bool,
    is_relocatable: bool,
}

export fn estimateStructLayout(st: StructItem, types: TypesIndex): StructLayoutEstimate;
export fn isTypePassableByValue(ty: CxxType, types: TypesIndex): bool;
export class LifetimeSummary {
    has_input_ref: bool,
    has_output_ref: bool,
    input_ref_count: usize,
    elision_ambiguous: bool,
}

export fn analyzeFnLifetimes(efn: ExternFnItem): LifetimeSummary;
export class QualifiedName {
    leading_colon: bool,
    segments: std.ArrayList([]u8),
    fn parse(alloc: std.mem.Allocator, raw: &[]u8): !QualifiedName;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn lastSegment(): (&[]u8)?;
    fn formatCppAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class OrderedStringSet {
    items: std.ArrayList([]u8),
    fn init(): OrderedStringSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn contains(val: &[]u8): bool;
    fn insert(_: auto, alloc: std.mem.Allocator, val: &[]u8): !bool;
    fn len(): usize;
}

export class OrderedKV {
    key: []u8,
    val: []u8,
}

export class OrderedStringMap {
    entries: std.ArrayList(OrderedKV),
    fn init(): OrderedStringMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn get(key: &[]u8): (&[]u8)?;
    fn put(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn len(): usize;
}

export class BridgeMetrics {
    include_count: usize,
    struct_count: usize,
    enum_count: usize,
    cxx_type_count: usize,
    rust_type_count: usize,
    cxx_fn_count: usize,
    rust_fn_count: usize,
    type_alias_count: usize,
    impl_count: usize,
    throwing_fn_count: usize,
    method_count: usize,
    total_type_nodes: usize,
    fn compute(bridge: BridgeFile): BridgeMetrics;
}

export fn renderDiagnosticWithSourceAlloc(alloc: std.mem.Allocator, filename: &[]u8, source: &[]u8, diag: Diagnostic): ![]u8;
export fn renderAllDiagnosticsAlloc(alloc: std.mem.Allocator, filename: &[]u8, source: &[]u8, diags: Diagnostics): ![]u8;
export class IncludeEntry {
    path: []u8,
    kind: IncludeKind,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Includes {
    custom: std.ArrayList(IncludeEntry),
    algorithm: bool,
    array: bool,
    cassert: bool,
    cstddef: bool,
    cstdint: bool,
    cstring: bool,
    exception: bool,
    functional: bool,
    initializer_list: bool,
    iterator: bool,
    memory: bool,
    new_hdr: bool,
    ranges: bool,
    stdexcept: bool,
    string: bool,
    string_view: bool,
    type_traits: bool,
    utility: bool,
    vector: bool,
    fn init(): Includes;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addCustom(_: auto, alloc: std.mem.Allocator, path: &[]u8, kind: IncludeKind): !void;
    fn writeTo(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8)): !void;
}

export class Pragma {
    gnu_diagnostic_ignore_dollar_in_identifier: bool,
    clang_diagnostic_ignore_dollar_in_identifier: bool,
    msvc_warning_disable_4100: bool,
    msvc_warning_disable_4505: bool,
    fn init(): Pragma;
    fn writeHeaderPrologue(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8)): !void;
    fn writeHeaderEpilogue(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8)): !void;
}

export class Content {
    bytes: std.ArrayList(u8),
    section_started: bool,
    fn init(): Content;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn nextSection(_: auto, alloc: std.mem.Allocator): !void;
    fn write(_: auto, alloc: std.mem.Allocator, s: &[]u8): !void;
    fn writeLine(_: auto, alloc: std.mem.Allocator, s: &[]u8): !void;
    fn isEmpty(): bool;
}

export class GuardEmitter {
    macro_name: []u8,
    fn create(alloc: std.mem.Allocator, name: &[]u8): !GuardEmitter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn open(alloc: std.mem.Allocator, out: &mut Content): !void;
    fn close(alloc: std.mem.Allocator, out: &mut Content): !void;
}

export fn openNamespace(alloc: std.mem.Allocator, out: &mut Content, ns: Namespace): !void;
export fn closeNamespace(alloc: std.mem.Allocator, out: &mut Content, ns: Namespace): !void;
export class OutFile {
    is_header: bool,
    includes: Includes,
    pragma: Pragma,
    front: Content,
    body: Content,
    cxx_impl_annotations: ([]u8)?,
    fn init(is_header: bool): OutFile;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setAnnotations(_: auto, alloc: std.mem.Allocator, ann: &[]u8): !void;
    fn renderAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class BuiltinFlags {
    rust_str: bool,
    rust_string: bool,
    rust_slice: bool,
    rust_vec: bool,
    rust_box: bool,
    rust_fn: bool,
    rust_error: bool,
    rust_isize: bool,
    ptr_len: bool,
    trycatch: bool,
    relocatable: bool,
    unsafe_bitcopy: bool,
    cxx_string_helpers: bool,
    fn fromTypesIndex(types: TypesIndex): BuiltinFlags;
    fn anyEnabled(): bool;
}

export fn writeBuiltinsHeader(alloc: std.mem.Allocator, out: &mut OutFile, flags: BuiltinFlags): !void;
export fn writeBuiltinsSource(alloc: std.mem.Allocator, out: &mut OutFile, flags: BuiltinFlags): !void;
export enum BuiltinSnippetId {
    PtrLen,
    AlignOf,
    Destroy,
    DeleterIf,
    IsComplete,
    Relocatable,
    TryCatch,
    RustStrImpl,
    RustStringImpl,
    RustSliceImpl,
    RustBoxImpl,
    RustVecImpl,
    RustFnImpl,
    RustErrorImpl,
    CxxStringBridge,
    CxxVectorBridge,
    SharedPtrBridge
}

export fn emitSnippetAlloc(alloc: std.mem.Allocator, id: BuiltinSnippetId): ![]u8;
export fn appendSnippet(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), id: BuiltinSnippetId): !void;
export fn emitSelectedBuiltinsAlloc(alloc: std.mem.Allocator, flags: BuiltinFlags): ![]u8;
export fn writeDerivedStructOperators(alloc: std.mem.Allocator, out: &mut OutFile, st: StructItem): !void;
export fn writeStructLayoutAsserts(alloc: std.mem.Allocator, out: &mut OutFile, st: StructItem, types: TypesIndex): !void;
export fn writeTemplateInstantiations(alloc: std.mem.Allocator, out: &mut OutFile, insts: InstantiationSet): !void;
export class RuntimeHeaderConfig {
    include_std_string_view: bool,
    include_std_span: bool,
    enable_exceptions: bool,
    cxx_standard: u16,
    fn default(): RuntimeHeaderConfig;
}

export fn generateCxxRuntimeHeaderAlloc(alloc: std.mem.Allocator, cfg: RuntimeHeaderConfig): ![]u8;
export fn generateCxxRuntimeSourceAlloc(alloc: std.mem.Allocator): ![]u8;
export class CodegenOpt {
    extra_includes: std.ArrayList([]u8),
    cxx_impl_annotations: ([]u8)?,
    doxygen: bool,
    cfg_eval: CfgEvaluator,
    fn default(): CodegenOpt;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addInclude(_: auto, alloc: std.mem.Allocator, path: &[]u8): !void;
    fn setAnnotations(_: auto, alloc: std.mem.Allocator, ann: &[]u8): !void;
}

export class GeneratedCode {
    header: []u8,
    implementation: []u8,
    api_count: usize,
    struct_count: usize,
    enum_count: usize,
    cxx_fn_count: usize,
    rust_fn_count: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn formatCppTypeAlloc(alloc: std.mem.Allocator, ty: CxxType, types: TypesIndex): ![]u8;
export fn generateBridgeCode(alloc: std.mem.Allocator, bridge: BridgeFile, opt: CodegenOpt): !GeneratedCode;
export fn generateFromSource(alloc: std.mem.Allocator, rust_src: &[]u8, opt: CodegenOpt): !GeneratedCode;
export class AbiSymbolEntry {
    symbol_name: []u8,
    direction: &[]u8,
    item_kind: &[]u8,
    is_throwing: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AbiManifest {
    module_name: []u8,
    symbols: std.ArrayList(AbiSymbolEntry),
    fn collect(alloc: std.mem.Allocator, bridge: BridgeFile, types: TypesIndex): !AbiManifest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn containsSymbol(name: &[]u8): bool;
}

export fn expandRustBridgeAlloc(alloc: std.mem.Allocator, bridge: BridgeFile, types: TypesIndex): ![]u8;
export class VfsFile {
    path: []u8,
    content: []u8,
    write_count: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class VfsSymlink {
    link_path: []u8,
    target_path: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class VirtualFs {
    files: std.ArrayList(VfsFile),
    symlinks: std.ArrayList(VfsSymlink),
    fn init(): VirtualFs;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeIfChanged(_: auto, alloc: std.mem.Allocator, path: &[]u8, content: &[]u8): !bool;
    fn symlinkFile(_: auto, alloc: std.mem.Allocator, original: &[]u8, link: &[]u8): !void;
    fn readFile(path: &[]u8): (&[]u8)?;
    fn fileCount(): usize;
    fn symlinkCount(): usize;
}

export enum AbiFindingSeverity {
    Info,
    Warning,
    Error
}

export class AbiFinding {
    severity: AbiFindingSeverity,
    code: &[]u8,
    item_name: []u8,
    detail: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AbiAuditReport {
    findings: std.ArrayList(AbiFinding),
    checked_structs: usize,
    checked_enums: usize,
    checked_fns: usize,
    indirect_returns: usize,
    fat_pointer_args: usize,
    fn init(): AbiAuditReport;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addFinding(_: auto, alloc: std.mem.Allocator, sev: AbiFindingSeverity, code: &[]u8, item: &[]u8, detail: &[]u8): !void;
    fn errorCount(): usize;
    fn warningCount(): usize;
}

export fn auditBridgeAbi(alloc: std.mem.Allocator, bridge: BridgeFile, types: TypesIndex): !AbiAuditReport;
export enum CppCompilerKind {
    Clang,
    Gcc,
    Msvc,
    Unknown
}

export fn detectCompilerFromName(tool: &[]u8): CppCompilerKind;
export fn defaultWarningFlags(compiler: CppCompilerKind): &[]&[]u8;
export class HeaderDir {
    path: []u8,
    include_prefix: []u8,
    fn create(alloc: std.mem.Allocator, path: &[]u8, prefix: &[]u8): !HeaderDir;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HeaderLink {
    src_path: []u8,
    dst_rel_path: []u8,
    fn create(alloc: std.mem.Allocator, src: &[]u8, dst_rel: &[]u8): !HeaderLink;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BuildCfg {
    include_prefix: []u8,
    exported_header_dirs: std.ArrayList(HeaderDir),
    exported_header_prefixes: std.ArrayList([]u8),
    exported_header_links: std.ArrayList(HeaderLink),
    doxygen: bool,
    cxx_impl_annotations: ([]u8)?,
    cxx_std: []u8,
    fn init(alloc: std.mem.Allocator): !BuildCfg;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setIncludePrefix(_: auto, alloc: std.mem.Allocator, prefix: &[]u8): !void;
    fn setCxxStd(_: auto, alloc: std.mem.Allocator, std_ver: &[]u8): !void;
    fn setAnnotations(_: auto, alloc: std.mem.Allocator, ann: &[]u8): !void;
    fn addExportedHeaderDir(_: auto, alloc: std.mem.Allocator, path: &[]u8, prefix: &[]u8): !void;
    fn addExportedHeaderPrefix(_: auto, alloc: std.mem.Allocator, prefix: &[]u8): !void;
    fn addExportedHeaderLink(_: auto, alloc: std.mem.Allocator, src: &[]u8, dst_rel: &[]u8): !void;
}

export enum TargetFamily {
    Unix,
    WindowsMsvc,
    WindowsGnu,
    Wasm,
    Other
}

export class BuildTarget {
    triple: []u8,
    family: TargetFamily,
    is_apple: bool,
    fn fromTriple(alloc: std.mem.Allocator, triple: &[]u8): !BuildTarget;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn cppStdFlagAlloc(alloc: std.mem.Allocator, std_ver: &[]u8): ![]u8;
    fn includeDirFlagAlloc(alloc: std.mem.Allocator, dir: &[]u8): ![]u8;
}

export class DepHeader {
    crate_name: []u8,
    include_dir: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DependencyHeaders {
    items: std.ArrayList(DepHeader),
    fn init(): DependencyHeaders;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addFromEnvPair(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !bool;
    fn len(): usize;
}

export class StringInterner {
    pool: std.ArrayList([]u8),
    fn init(): StringInterner;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn intern(_: auto, alloc: std.mem.Allocator, s: &[]u8): !&[]u8;
    fn len(): usize;
}

export class CargoDirectives {
    lines: std.ArrayList([]u8),
    fn init(): CargoDirectives;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn rerunIfChanged(_: auto, alloc: std.mem.Allocator, path: &[]u8): !void;
    fn rerunIfEnvChanged(_: auto, alloc: std.mem.Allocator, var_name: &[]u8): !void;
    fn exportIncludeDir(_: auto, alloc: std.mem.Allocator, dir: &[]u8): !void;
    fn exportHeaderLink(_: auto, alloc: std.mem.Allocator, idx: usize, prefix: &[]u8): !void;
    fn renderAlloc(alloc: std.mem.Allocator): ![]u8;
    fn len(): usize;
}

export class OutLayout {
    out_dir: []u8,
    include_dir: []u8,
    sources_dir: []u8,
    crate_dir: []u8,
    rust_cxx_h_path: []u8,
    fn fromOutDir(alloc: std.mem.Allocator, out_dir: &[]u8, pkg_name: &[]u8): !OutLayout;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn headerPathForBridgeAlloc(alloc: std.mem.Allocator, include_prefix: &[]u8, rel_rs_path: &[]u8): ![]u8;
    fn sourcePathForBridgeAlloc(alloc: std.mem.Allocator, include_prefix: &[]u8, rel_rs_path: &[]u8): ![]u8;
}

export fn joinPathAlloc(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;
export fn normalizeRelPathAlloc(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export class GeneratedFileArtifact {
    path: []u8,
    content: []u8,
    is_header: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BridgeSourceInput {
    rel_path: &[]u8,
    rust_source: &[]u8,
}

export class CcBuildPlan {
    target: BuildTarget,
    include_dirs: std.ArrayList([]u8),
    cpp_files: std.ArrayList([]u8),
    flags: std.ArrayList([]u8),
    artifacts: std.ArrayList(GeneratedFileArtifact),
    cargo: CargoDirectives,
    total_structs: usize,
    total_enums: usize,
    total_cxx_fns: usize,
    total_rust_fns: usize,
    fn init(alloc: std.mem.Allocator, target_triple: &[]u8): !CcBuildPlan;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addIncludeDir(_: auto, alloc: std.mem.Allocator, dir: &[]u8): !void;
    fn addCppFile(_: auto, alloc: std.mem.Allocator, path: &[]u8): !void;
    fn addFlag(_: auto, alloc: std.mem.Allocator, flag: &[]u8): !void;
    fn addArtifact(_: auto, alloc: std.mem.Allocator, path: &[]u8, content: &[]u8, is_header: bool): !void;
    fn findArtifact(_: auto, path_suffix: &[]u8): (&GeneratedFileArtifact)?;
    fn formatCompilerCommandAlloc(alloc: std.mem.Allocator, compiler: &[]u8): ![]u8;
}

export fn buildBridges(alloc: std.mem.Allocator, out_dir: &[]u8, pkg_name: &[]u8, target_triple: &[]u8, cfg: BuildCfg, deps: DependencyHeaders, inputs: &[]BridgeSourceInput): !CcBuildPlan;
export fn bridge(alloc: std.mem.Allocator, out_dir: &[]u8, pkg_name: &[]u8, rel_path: &[]u8, rust_source: &[]u8): !CcBuildPlan;
export class FullHeaderOptions {
    enable_exceptions: bool,
    enable_ostream: bool,
    enable_std_hash: bool,
    enable_cpp17_string_view: bool,
    enable_cpp20_span: bool,
    include_static_asserts: bool,
    fn default(): FullHeaderOptions;
}

export fn emitFullCxxHeaderAlloc(alloc: std.mem.Allocator, opts: FullHeaderOptions): ![]u8;
export class RuntimeCcOptions {
    enable_exceptions: bool,
    enable_ostream: bool,
    enable_utf16: bool,
    include_cxx_header_path: &[]u8,
    fn default(): RuntimeCcOptions;
}

export fn emitFullCxxRuntimeCcAlloc(alloc: std.mem.Allocator, opts: RuntimeCcOptions): ![]u8;
export class LoweredSignature {
    mangled_symbol: []u8,
    uses_indirect_return: bool,
    returns_ptr_len_error: bool,
    param_count: usize,
    cpp_return_type: []u8,
    c_return_type: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn lowerFunctionSignature(alloc: std.mem.Allocator, efn: ExternFnItem, types: TypesIndex): !LoweredSignature;
export fn emitIndirectTrampolineAlloc(alloc: std.mem.Allocator, efn: ExternFnItem, types: TypesIndex, annotation: (&[]u8)?): ![]u8;
export fn emitThrowWrapperHeaderAlloc(alloc: std.mem.Allocator, efn: ExternFnItem, types: TypesIndex): ![]u8;
export class DefineMacro {
    name: []u8,
    value: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CcBuilder {
    target: BuildTarget,
    compiler_kind: CppCompilerKind,
    files: std.ArrayList([]u8),
    includes: std.ArrayList([]u8),
    defines: std.ArrayList(DefineMacro),
    flags: std.ArrayList([]u8),
    cpp_mode: bool,
    cxx_std: []u8,
    opt_level: u8,
    debug_info: bool,
    pic: bool,
    warnings: bool,
    extra_warnings: bool,
    warnings_into_errors: bool,
    static_crt: bool,
    fn init(alloc: std.mem.Allocator, triple: &[]u8, compiler_tool: &[]u8): !CcBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn file(_: auto, alloc: std.mem.Allocator, path: &[]u8): !void;
    fn include(_: auto, alloc: std.mem.Allocator, dir: &[]u8): !void;
    fn define(_: auto, alloc: std.mem.Allocator, name: &[]u8, val: (&[]u8)?): !void;
    fn flag(_: auto, alloc: std.mem.Allocator, fl: &[]u8): !void;
    fn setStd(_: auto, alloc: std.mem.Allocator, std_ver: &[]u8): !void;
    fn setOptLevel(_: auto, level: u8);
    fn setDebug(_: auto, enabled: bool);
    fn setWarningsIntoErrors(_: auto, enabled: bool);
    fn buildArgsAlloc(alloc: std.mem.Allocator, output_lib_name: &[]u8): !std.ArrayList([]u8);
}

export class CargoBuildEnv {
    out_dir: []u8,
    target: []u8,
    host: []u8,
    pkg_name: []u8,
    manifest_dir: []u8,
    opt_level: u8,
    debug: bool,
    fn synthetic(alloc: std.mem.Allocator, out_dir: &[]u8, pkg_name: &[]u8, target: &[]u8): !CargoBuildEnv;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isCrossCompiling(): bool;
}

export fn computeBuildFingerprint(parts: &[]&[]u8): u64;
export class NestedNamespaceWriter {
    current: std.ArrayList([]u8),
    fn init(): NestedNamespaceWriter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn transitionTo(_: auto, alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), target: Namespace): !void;
    fn closeAll(_: auto, alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8)): !void;
    fn depth(): usize;
}

export fn formatDoxygenBlockAlloc(alloc: std.mem.Allocator, doc: Doc, indent: &[]u8): ![]u8;
export fn formatBridgeAstAlloc(alloc: std.mem.Allocator, bridge: BridgeFile): ![]u8;
export class SymlinkAction {
    original: []u8,
    link: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HeaderExportPlan {
    symlinks: std.ArrayList(SymlinkAction),
    exported_dirs: std.ArrayList([]u8),
    cargo_lines: CargoDirectives,
    fn init(): HeaderExportPlan;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addSymlink(_: auto, alloc: std.mem.Allocator, orig: &[]u8, link: &[]u8): !void;
    fn addExportedDir(_: auto, alloc: std.mem.Allocator, dir: &[]u8): !void;
    fn applyToVfs(alloc: std.mem.Allocator, vfs: &mut VirtualFs): !usize;
}

export fn planHeaderExports(alloc: std.mem.Allocator, layout: OutLayout, cfg: BuildCfg, deps: DependencyHeaders): !HeaderExportPlan;
export class MaterializeStats {
    files_written: usize,
    files_unchanged: usize,
    symlinks_created: usize,
    total_bytes: usize,
}

export fn materializeBuildPlanToVfs(alloc: std.mem.Allocator, plan: CcBuildPlan, export_plan: HeaderExportPlan, out_dir: &[]u8, vfs: &mut VirtualFs): !MaterializeStats;
export class StaticLibArchivePlan {
    archive_name: []u8,
    object_files: std.ArrayList([]u8),
    link_directives: CargoDirectives,
    fn fromBuildPlan(alloc: std.mem.Allocator, lib_name: &[]u8, plan: CcBuildPlan): !StaticLibArchivePlan;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn objectCount(): usize;
}

export fn collectDepsFromEnvLines(alloc: std.mem.Allocator, env_lines: &[]&[]u8): !DependencyHeaders;
export enum AttrTargetKind {
    Module,
    Struct,
    Enum,
    ExternBlock,
    ExternType,
    ExternFn,
    Field,
    Variant
}

export fn validateAttrsForTarget(alloc: std.mem.Allocator, target: AttrTargetKind, attrs: ParsedAttrs, sp: Span, diag: &mut Diagnostics): !void;
export fn evalDiscriminantExpr(raw: &[]u8): !i128;
export fn inferMinimalEnumRepr(min_v: i128, max_v: i128): Atom;
export class BridgeApiDiff {
    added_items: usize,
    removed_items: usize,
    unchanged_items: usize,
    fn hasChanges(): bool;
}

export fn diffBridgeApis(old_bridge: BridgeFile, new_bridge: BridgeFile): BridgeApiDiff;
export class CxxBridgeFlagSet {
    flags: std.ArrayList([]u8),
    fn init(): CxxBridgeFlagSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn parseEnv(alloc: std.mem.Allocator, raw: &[]u8): !CxxBridgeFlagSet;
    fn len(): usize;
    fn contains(flag: &[]u8): bool;
    fn applyToPlan(alloc: std.mem.Allocator, plan: &mut CcBuildPlan): !void;
}

export class DepFileEntry {
    target_path: []u8,
    prerequisites: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, target: &[]u8): !DepFileEntry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addPrerequisite(_: auto, alloc: std.mem.Allocator, path: &[]u8): !void;
    fn renderAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class BuildSummary {
    target_triple: []u8,
    artifact_count: usize,
    header_count: usize,
    source_count: usize,
    include_dir_count: usize,
    struct_count: usize,
    enum_count: usize,
    cxx_fn_count: usize,
    rust_fn_count: usize,
    fingerprint: u64,
    fn fromBuildPlan(alloc: std.mem.Allocator, plan: CcBuildPlan): !BuildSummary;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatReportAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class IncrementalCheckResult {
    needs_rebuild: bool,
    previous_fingerprint: u64,
    current_fingerprint: u64,
}

export fn checkIncrementalRebuild(prev_fp: u64, plan: CcBuildPlan, alloc: std.mem.Allocator): !IncrementalCheckResult;
export fn verifyBuildPlanIntegrity(plan: CcBuildPlan, stats: MaterializeStats): bool;
export fn sanitizeIncludePrefixAlloc(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn isRustBridgeSourcePath(path: &[]u8): bool;
export fn makeBridgeDepFile(alloc: std.mem.Allocator, cc_path: &[]u8, rs_path: &[]u8, cxx_h_path: &[]u8): !DepFileEntry;
export fn crateLinkIdentAlloc(alloc: std.mem.Allocator, pkg_name: &[]u8): ![]u8;
export fn formatLinkSearchDirectiveAlloc(alloc: std.mem.Allocator, out_dir: &[]u8): ![]u8;
export fn formatStaticLinkLibDirectiveAlloc(alloc: std.mem.Allocator, lib_name: &[]u8): ![]u8;
export fn isSupportedCxxStd(std_ver: &[]u8): bool;
export fn defaultCppStdlibForTriple(triple: &[]u8): (&[]u8)?;
export enum CxxBuildErrorKind {
    MissingOutDir,
    IoFailure,
    ParseFailure,
    TypecheckFailure,
    MissingBridgeModule,
    InvalidIncludePrefix,
    UnsupportedCxxStd,
    CompilerNotFound
}

export class CxxBuildError {
    kind: CxxBuildErrorKind,
    path: []u8,
    detail: []u8,
    fn create(alloc: std.mem.Allocator, kind: CxxBuildErrorKind, path: &[]u8, detail: &[]u8): !CxxBuildError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn codeStr(): &[]u8;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
}

