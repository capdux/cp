// Type definitions for CP

export fn setLoggingEnabled(enabled: bool);
export fn isLoggingEnabled(): bool;
export fn logTrace(msg: &[]u8);
export fn logTraceId(label: &[]u8, id: usize);
export class Prefix {
    prefix: &[]u8,
    name: &[]u8,
    fn init(prefix: &[]u8, name: &[]u8): Prefix;
}

export class Pos {
    file: usize,
    offset: usize,
    fn new(file: usize, offset: usize): Pos;
    fn defaultPos(): Pos;
    fn isUnknown(): bool;
    fn eql(other: Pos): bool;
    fn cmp(other: Pos): i32;
    fn prettyPrintLine(alloc: std.mem.Allocator, files: &Files): ![]u8;
}

export class LineMap {
    line_ends: std.ArrayListUnmanaged(usize),
    fn empty(): LineMap;
    fn fromStr(alloc: std.mem.Allocator, text: &[]u8): !LineMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !LineMap;
    fn line(pos: usize): usize;
    fn get(line_idx: usize): usize?;
    fn at(line_idx: usize): usize;
    fn len(): usize;
}

export class NamedSource {
    name: &[]u8,
    contents: &[]u8,
    fn init(name: &[]u8, contents: &[]u8): NamedSource;
}

export fn replacePrefixes(alloc: std.mem.Allocator, prefixes: &[]Prefix, path: &[]u8): ![]u8;
export class Files {
    file_names: std.ArrayListUnmanaged([]u8),
    file_texts: std.ArrayListUnmanaged([]u8),
    file_line_maps: std.ArrayListUnmanaged(LineMap),
    fn empty(): Files;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addFile(_: auto, alloc: std.mem.Allocator, name: &[]u8, contents: &[]u8): !usize;
    fn fromNamesAndContents(alloc: std.mem.Allocator, entries: &[]NamedSource): !Files;
    fn fromPaths(alloc: std.mem.Allocator, paths: &[]&[]u8, prefixes: &[]Prefix): !Files;
    fn len(): usize;
    fn fileName(file: usize): (&[]u8)?;
    fn fileText(file: usize): (&[]u8)?;
    fn fileLineMap(_: auto, file: usize): (&LineMap)?;
}

export class ByteRange {
    start: usize,
    end: usize,
    fn init(start: usize, end: usize): ByteRange;
}

export class Span {
    from_pos: Pos,
    to_pos: Pos,
    fn init(start_pos: Pos, end_pos: Pos): Span;
    fn newSingle(pos: Pos): Span;
    fn toRange(): ByteRange;
}

export class Label {
    file_id: usize,
    range: ByteRange,
    is_primary: bool,
    fn primary(file_id: usize, span: Span): Label;
    fn secondary(file_id: usize, span: Span): Label;
}

export class Diagnostic {
    message: ([]u8)?,
    labels: std.ArrayListUnmanaged(Label),
    notes: std.ArrayListUnmanaged([]u8),
    fn initError(): Diagnostic;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withMessage(_: auto, alloc: std.mem.Allocator, msg: &[]u8): !void;
    fn addLabel(_: auto, alloc: std.mem.Allocator, label: Label): !void;
    fn addNote(_: auto, alloc: std.mem.Allocator, note: &[]u8): !void;
}

export enum ErrorKind {
    IoError,
    ParseError,
    TypeError,
    UnreachableError,
    OverlapError,
    RecursionError,
    ShadowedError
}

export class IsleError {
    kind: ErrorKind,
    msg: ([]u8)?,
    io_detail: ([]u8)?,
    span: Span,
    spans: std.ArrayListUnmanaged(Span),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn messageText(): &[]u8;
    fn ioError(alloc: std.mem.Allocator, context: &[]u8, detail: &[]u8): !IsleError;
    fn parseError(alloc: std.mem.Allocator, msg: &[]u8, span: Span): !IsleError;
    fn typeError(alloc: std.mem.Allocator, msg: &[]u8, span: Span): !IsleError;
    fn unreachableError(alloc: std.mem.Allocator, msg: &[]u8, span: Span): !IsleError;
    fn overlapError(alloc: std.mem.Allocator, msg: &[]u8, rules: &[]Span): !IsleError;
    fn recursionError(alloc: std.mem.Allocator, msg: &[]u8, span: Span): !IsleError;
    fn shadowedError(alloc: std.mem.Allocator, shadowed: &[]Span, mask: Span): !IsleError;
}

export class Errors {
    errors: std.ArrayListUnmanaged(IsleError),
    files: (&Files)?,
    fn empty(): Errors;
    fn new(files: (&Files)?): Errors;
    fn fromIo(alloc: std.mem.Allocator, context: &[]u8, detail: &[]u8): !Errors;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, err: IsleError): !void;
    fn isEmpty(): bool;
    fn len(): usize;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export class ErrorsBuilder {
    inner: Errors,
    fn new(): ErrorsBuilder;
    fn withFiles(_: auto, files: &Files): &mut ErrorsBuilder;
    fn addError(_: auto, alloc: std.mem.Allocator, err: IsleError): !void;
    fn build(_: auto): Errors;
}

export class DisjointNode {
    parent: T,
    rank: u8,
}

export class DisjointSets {
    parent: std.AutoHashMapUnmanaged(T, T),
    ranks: std.AutoHashMapUnmanaged(T, u8),
    fn empty(): DisjointSets<T>;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !DisjointSets<T>;
    fn findMut(_: auto, x_in: T): T?;
    fn find(x_in: T): T?;
    fn merge(_: auto, alloc: std.mem.Allocator, x_in: T, y_in: T): !void;
    fn inSameSet(x: T, y: T): bool;
    fn removeSetOf(_: auto, alloc: std.mem.Allocator, x: T): !std.ArrayListUnmanaged(T);
    fn isEmpty(): bool;
    fn len(): usize;
}

export class StableSet {
    inner: std.AutoHashMapUnmanaged(T, void),
    fn new(): StableSet<T>;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !StableSet<T>;
    fn insert(_: auto, alloc: std.mem.Allocator, val: T): !bool;
    fn contains(val: T): bool;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class StableMap {
    inner: std.AutoHashMapUnmanaged(K, V),
    fn new(): StableMap<K, V>;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !StableMap<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn insert(_: auto, alloc: std.mem.Allocator, k: K, v: V): !V?;
    fn containsKey(k: K): bool;
    fn get(k: K): V?;
    fn getPtr(_: auto, k: K): (&mut V)?;
    fn getOrPut(_: auto, alloc: std.mem.Allocator, k: K): !std.AutoHashMapUnmanaged(K, V).GetOrPutResult;
}

export enum TokenKind {
    LParen,
    RParen,
    Symbol,
    Int,
    At
}

export class Token {
    kind: TokenKind,
    sym: ([]u8)?,
    int_val: i128,
    fn lparen(): Token;
    fn rparen(): Token;
    fn at(): Token;
    fn symbol(alloc: std.mem.Allocator, text: &[]u8): !Token;
    fn intTok(val: i128): Token;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Token;
    fn isInt(): bool;
    fn isSym(): bool;
    fn symSlice(): &[]u8;
    fn eql(other: Token): bool;
}

export class PositionedToken {
    pos: Pos,
    token: Token,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class LexResult {
    ok: bool,
    item: PositionedToken?,
    err: IsleError?,
    fn some(pos: Pos, tok: Token): LexResult;
    fn none(): LexResult;
    fn fail(err: IsleError): LexResult;
}

export class LexerInitResult {
    ok: bool,
    lexer: Lexer?,
    err: IsleError?,
}

export class Lexer {
    src: &[]u8,
    cur_pos: Pos,
    lookahead: PositionedToken?,
    fn init(alloc: std.mem.Allocator, file: usize, src: &[]u8): !LexerInitResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pos(): Pos;
    fn advancePos(_: auto);
    fn advanceBy(_: auto, n: usize);
    fn peekByte(): u8?;
    fn lookaheadByte(n: usize): u8?;
    fn makeError(alloc: std.mem.Allocator, p: Pos, msg: &[]u8): !IsleError;
    fn nextToken(_: auto, alloc: std.mem.Allocator): !LexResult;
    fn reload(_: auto, alloc: std.mem.Allocator): !IsleError?;
    fn next(_: auto, alloc: std.mem.Allocator): !LexResult;
    fn peek(_: auto): (&PositionedToken)?;
    fn eof(): bool;
}

export class Ident {
    name: []u8,
    pos: Pos,
    fn init(alloc: std.mem.Allocator, name: &[]u8, pos: Pos): !Ident;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Ident;
    fn eql(other: Ident): bool;
    fn eqlName(other: &[]u8): bool;
}

export enum PragmaKind {
    None
}

export class Pragma {
    kind: PragmaKind,
}

export class StructField {
    name: Ident,
    ty: Ident,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StructFields {
    fields: std.ArrayListUnmanaged(StructField),
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TupleField {
    index: usize,
    ty: Ident,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TupleFields {
    fields: std.ArrayListUnmanaged(TupleField),
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum FieldsKind {
    Unit,
    Struct,
    Tuple
}

export class Fields {
    kind: FieldsKind,
    struct_fields: StructFields,
    tuple_fields: TupleFields,
    fn unit(): Fields;
    fn fromStruct(sf: StructFields): Fields;
    fn fromTuple(tf: TupleFields): Fields;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Variant {
    name: Ident,
    fields: Fields,
    pos: Pos,
    fn fullName(alloc: std.mem.Allocator, enum_name: Ident, variant_name: Ident): !Ident;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum TypeValueKind {
    Primitive,
    Enum,
    Struct
}

export class TypeValue {
    kind: TypeValueKind,
    primitive_ident: Ident,
    variants: std.ArrayListUnmanaged(Variant),
    struct_fields: Fields,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Type {
    name: Ident,
    is_extern: bool,
    is_nodebug: bool,
    ty: TypeValue,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Decl {
    term: Ident,
    arg_tys: std.ArrayListUnmanaged(Ident),
    ret_ty: Ident,
    pure: bool,
    multi: bool,
    partial: bool,
    rec: bool,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum AttrTargetKind {
    Term,
    Rule
}

export class AttrTarget {
    kind: AttrTargetKind,
    ident: Ident,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum AttrKindTag {
    Chain,
    Priority,
    Tag
}

export class AttrKind {
    tag: AttrKindTag,
    tag_ident: Ident,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Attr {
    target: AttrTarget,
    kinds: std.ArrayListUnmanaged(AttrKind),
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum Lanes {
    Map,
    All,
    Any
}

export enum SpecOp {
    Eq,
    And,
    Or,
    Not,
    Imp,
    Add,
    Sub,
    Mul,
    Lt,
    Lte,
    Gt,
    Gte,
    BVNot,
    BVAnd,
    BVOr,
    BVXor,
    BVNeg,
    BVAdd,
    BVSub,
    BVMul,
    BVUdiv,
    BVUrem,
    BVSdiv,
    BVSrem,
    BVShl,
    BVLshr,
    BVAshr,
    BVUle,
    BVUlt,
    BVUgt,
    BVUge,
    BVSlt,
    BVSle,
    BVSgt,
    BVSge,
    BVSaddo,
    Rotr,
    Rotl,
    Extract,
    ZeroExt,
    SignExt,
    Concat,
    Replicate,
    FPEq,
    FPNe,
    FPLt,
    FPGt,
    FPLe,
    FPGe,
    FPPositiveInfinity,
    FPNegativeInfinity,
    FPPositiveZero,
    FPNegativeZero,
    FPNaN,
    FPAdd,
    FPSub,
    FPMul,
    FPDiv,
    FPMin,
    FPMax,
    FPNeg,
    FPCeil,
    FPFloor,
    FPSqrt,
    FPTrunc,
    FPNearest,
    FPIsZero,
    FPIsInfinite,
    FPIsNaN,
    FPIsNegative,
    FPIsPositive,
    Popcnt,
    Clz,
    Cls,
    Rev,
    ConvTo,
    Int2BV,
    BV2Nat,
    ToFP,
    ToFPUnsigned,
    ToFPFromFP,
    FPToUBV,
    FPToSBV,
    WidthOf,
    LanesOf,
    If,
    Switch
}

export enum ModelTypeKind {
    Unspecified,
    Auto,
    Int,
    Bool,
    Unit,
    BitVec,
    BitVecOneOf,
    BitVecLanes,
    Struct,
    Named
}

export class ModelField {
    name: Ident,
    ty: (&mut ModelType)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ModelType {
    kind: ModelTypeKind,
    bv_width: usize?,
    bv_widths: std.ArrayListUnmanaged(usize),
    lane_bits: usize,
    lanes: usize,
    struct_fields: std.ArrayListUnmanaged(ModelField),
    named: Ident,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum SpecExprKind {
    ConstInt,
    ConstBitVec,
    ConstBool,
    Var,
    As,
    Field,
    Discriminator,
    Op,
    Match,
    Let,
    With,
    LaneMap,
    Macro,
    Expand,
    Pair,
    Enum,
    Struct
}

export class SpecBinding {
    name: Ident,
    expr: (&mut SpecExpr)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Arm {
    variant: Ident,
    args: std.ArrayListUnmanaged(Ident),
    body: (&mut SpecExpr)?,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FieldInit {
    name: Ident,
    value: (&mut SpecExpr)?,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SpecExpr {
    kind: SpecExprKind,
    pos: Pos,
    int_val: i128,
    bv_val: u128,
    bv_width: usize,
    bool_val: bool,
    ident: Ident,
    ident2: Ident,
    op: SpecOp,
    reduce: Lanes,
    sub_a: (&mut SpecExpr)?,
    sub_b: (&mut SpecExpr)?,
    model_ty: (&mut ModelType)?,
    args: std.ArrayListUnmanaged(SpecExpr),
    arms: std.ArrayListUnmanaged(Arm),
    bindings: std.ArrayListUnmanaged(SpecBinding),
    idents: std.ArrayListUnmanaged(Ident),
    fields: std.ArrayListUnmanaged(FieldInit),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SpecMacro {
    name: Ident,
    params: std.ArrayListUnmanaged(Ident),
    body: SpecExpr,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Modifies {
    state: Ident,
    cond: Ident?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Spec {
    term: Ident,
    args: std.ArrayListUnmanaged(Ident),
    provides: std.ArrayListUnmanaged(SpecExpr),
    requires: std.ArrayListUnmanaged(SpecExpr),
    matches: std.ArrayListUnmanaged(SpecExpr),
    modifies: std.ArrayListUnmanaged(Modifies),
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum ModelValueKind {
    TypeValue,
    ConstValue
}

export class ModelValue {
    kind: ModelValueKind,
    ty: ModelType,
    const_expr: SpecExpr,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Model {
    name: Ident,
    val: ModelValue,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class State {
    name: Ident,
    ty: ModelType,
    default_expr: SpecExpr,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Signature {
    args: std.ArrayListUnmanaged(ModelType),
    ret: ModelType,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Form {
    name: Ident,
    signatures: std.ArrayListUnmanaged(Signature),
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Instantiation {
    term: Ident,
    form: Ident?,
    signatures: std.ArrayListUnmanaged(Signature),
    tags: std.ArrayListUnmanaged(Ident),
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum PatternKind {
    Var,
    BindPattern,
    ConstBool,
    ConstInt,
    ConstPrim,
    Term,
    Wildcard,
    And,
    MacroArg
}

export class Pattern {
    kind: PatternKind,
    pos: Pos,
    ident: Ident,
    bool_val: bool,
    int_val: i128,
    macro_index: usize,
    subpat: (&mut Pattern)?,
    args: std.ArrayListUnmanaged(Pattern),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Pattern;
    fn rootTerm(_: auto): (&Ident)?;
    fn makeMacroTemplate(alloc: std.mem.Allocator, macro_args: &[]Ident): !Pattern;
    fn substMacroArgs(alloc: std.mem.Allocator, macro_args: &[]Pattern): !Pattern?;
}

export enum ExprKind {
    Term,
    Var,
    ConstBool,
    ConstInt,
    ConstPrim,
    Let
}

export class LetDef {
    var_ident: Ident,
    ty: Ident,
    val: (&mut Expr)?,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !LetDef;
}

export class Expr {
    kind: ExprKind,
    pos: Pos,
    ident: Ident,
    bool_val: bool,
    int_val: i128,
    args: std.ArrayListUnmanaged(Expr),
    defs: std.ArrayListUnmanaged(LetDef),
    body: (&mut Expr)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Expr;
}

export class IfLet {
    pattern: Pattern,
    expr: Expr,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Rule {
    pattern: Pattern,
    iflets: std.ArrayListUnmanaged(IfLet),
    expr: Expr,
    pos: Pos,
    prio: i64?,
    name: Ident?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Extractor {
    term: Ident,
    args: std.ArrayListUnmanaged(Ident),
    template: Pattern,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum ExternKind {
    Extractor,
    Constructor,
    Const
}

export class Extern {
    kind: ExternKind,
    term: Ident,
    func: Ident,
    pos: Pos,
    infallible: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Converter {
    term: Ident,
    inner_ty: Ident,
    outer_ty: Ident,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum DefKind {
    Pragma,
    Type,
    Rule,
    Extractor,
    Decl,
    Attr,
    Spec,
    SpecMacro,
    Model,
    State,
    Form,
    Instantiation,
    Extern,
    Converter
}

export class Def {
    kind: DefKind,
    pragma: Pragma,
    ty: Type,
    rule: Rule,
    extractor: Extractor,
    decl: Decl,
    attr: Attr,
    spec: Spec,
    spec_macro: SpecMacro,
    model: Model,
    state: State,
    form: Form,
    instantiation: Instantiation,
    ext: Extern,
    converter: Converter,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn deinitDefs(alloc: std.mem.Allocator, defs: &mut std.ArrayListUnmanaged(Def));
export class ParseResult {
    ok: bool,
    defs: std.ArrayListUnmanaged(Def),
    err: IsleError?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn parse(alloc: std.mem.Allocator, lexer: Lexer): !ParseResult;
export fn parseWithoutPos(alloc: std.mem.Allocator, lexer: Lexer): !ParseResult;
export class Parser {
    lexer: Lexer,
    disable_pos: bool,
    last_err: IsleError?,
    fn new(lexer: Lexer): Parser;
    fn newWithoutPosTracking(lexer: Lexer): Parser;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setError(_: auto, alloc: std.mem.Allocator, p: Pos, msg: &[]u8): !void;
    fn fail(_: auto, alloc: std.mem.Allocator, p: Pos, msg: &[]u8): anyerror;
    fn pos(_: auto): Pos;
    fn isKind(_: auto, kind: TokenKind): bool;
    fn isLParen(_: auto): bool;
    fn isRParen(_: auto): bool;
    fn isAt(_: auto): bool;
    fn isSym(_: auto): bool;
    fn isInt(_: auto): bool;
    fn isConst(_: auto): bool;
    fn isSpecBitVector(_: auto): bool;
    fn isSpecBool(_: auto): bool;
    fn nextTok(_: auto, alloc: std.mem.Allocator): !PositionedToken?;
    fn expectKind(_: auto, alloc: std.mem.Allocator, kind: TokenKind, expected_name: &[]u8): !Token;
    fn expectLParen(_: auto, alloc: std.mem.Allocator): !void;
    fn expectRParen(_: auto, alloc: std.mem.Allocator): !void;
    fn expectAt(_: auto, alloc: std.mem.Allocator): !void;
    fn expectSymbol(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn expectInt(_: auto, alloc: std.mem.Allocator): !i128;
    fn eatSymStr(_: auto, alloc: std.mem.Allocator, target: &[]u8): !bool;
    fn parseAll(_: auto, alloc: std.mem.Allocator): !ParseResult;
    fn parseDef(_: auto, alloc: std.mem.Allocator): !Def;
    fn strToIdent(_: auto, alloc: std.mem.Allocator, p: Pos, s: &[]u8): !Ident;
    fn parseIdent(_: auto, alloc: std.mem.Allocator): !Ident;
    fn parseConst(_: auto, alloc: std.mem.Allocator): !Ident;
    fn parsePragma(_: auto, alloc: std.mem.Allocator): !Pragma;
    fn parseType(_: auto, alloc: std.mem.Allocator): !Type;
    fn parseTypeValue(_: auto, alloc: std.mem.Allocator): !TypeValue;
    fn parseTypeVariant(_: auto, alloc: std.mem.Allocator): !Variant;
    fn parseFields(_: auto, alloc: std.mem.Allocator): !Fields;
    fn parseStructFields(_: auto, alloc: std.mem.Allocator): !StructFields;
    fn parseStructField(_: auto, alloc: std.mem.Allocator): !StructField;
    fn parseTupleFields(_: auto, alloc: std.mem.Allocator): !TupleFields;
    fn parseDecl(_: auto, alloc: std.mem.Allocator): !Decl;
    fn parseAttr(_: auto, alloc: std.mem.Allocator): !Attr;
    fn parseAttrKind(_: auto, alloc: std.mem.Allocator): !AttrKind;
    fn parseAttrKindVeri(_: auto, alloc: std.mem.Allocator): !AttrKind;
    fn parseSpec(_: auto, alloc: std.mem.Allocator): !Spec;
    fn parseSpecMacro(_: auto, alloc: std.mem.Allocator): !SpecMacro;
    fn parseLaneMap(_: auto, alloc: std.mem.Allocator, p: Pos, reduce: Lanes): !SpecExpr;
    fn parseSpecExpr(_: auto, alloc: std.mem.Allocator): !SpecExpr;
    fn parseArm(_: auto, alloc: std.mem.Allocator): !Arm;
    fn parseFieldInit(_: auto, alloc: std.mem.Allocator): !FieldInit;
    fn parseModel(_: auto, alloc: std.mem.Allocator): !Model;
    fn parseModelType(_: auto, alloc: std.mem.Allocator): !ModelType;
    fn parseState(_: auto, alloc: std.mem.Allocator): !State;
    fn parseForm(_: auto, alloc: std.mem.Allocator): !Form;
    fn parseSignatures(_: auto, alloc: std.mem.Allocator): !std.ArrayListUnmanaged(Signature);
    fn parseSignature(_: auto, alloc: std.mem.Allocator): !Signature;
    fn parseTaggedTypes(_: auto, alloc: std.mem.Allocator, tag: &[]u8): !std.ArrayListUnmanaged(ModelType);
    fn parseTaggedType(_: auto, alloc: std.mem.Allocator, tag: &[]u8): !ModelType;
    fn parseInstantiation(_: auto, alloc: std.mem.Allocator): !Instantiation;
    fn parseExtern(_: auto, alloc: std.mem.Allocator): !Extern;
    fn parseEtor(_: auto, alloc: std.mem.Allocator): !Extractor;
    fn parseRule(_: auto, alloc: std.mem.Allocator): !Rule;
    fn parsePattern(_: auto, alloc: std.mem.Allocator): !Pattern;
    fn parseIfLetOrExpr(_: auto, alloc: std.mem.Allocator): !IfLetOrExpr;
    fn parseIfLet(_: auto, alloc: std.mem.Allocator): !IfLet;
    fn parseIfLetIf(_: auto, alloc: std.mem.Allocator): !IfLet;
    fn parseExpr(_: auto, alloc: std.mem.Allocator): !Expr;
    fn parseExprInnerParens(_: auto, alloc: std.mem.Allocator, p: Pos): !Expr;
    fn parseLetDef(_: auto, alloc: std.mem.Allocator): !LetDef;
    fn parseConverter(_: auto, alloc: std.mem.Allocator): !Converter;
}

export fn lookupSpecOp(s: &[]u8): SpecOp?;
export enum IntType {
    U8,
    U16,
    U32,
    U64,
    U128,
    USize,
    I8,
    I16,
    I32,
    I64,
    I128,
    ISize
}

export fn intTypeName(it: IntType): &[]u8;
export fn intTypeIsSigned(it: IntType): bool;
export enum BuiltinTypeKind {
    Bool,
    Int
}

export class BuiltinType {
    kind: BuiltinTypeKind,
    int_ty: IntType,
    fn boolTy(): BuiltinType;
    fn intTy(it: IntType): BuiltinType;
    fn name(): &[]u8;
    fn toUsize(): usize;
    fn eql(other: BuiltinType): bool;
}

export fn builtinTypeAt(idx: usize): BuiltinType;
export class SemaStructField {
    name: Sym,
    id: FieldId,
    ty: TypeId,
}

export class SemaStructFields {
    fields: std.ArrayListUnmanaged(SemaStructField),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !SemaStructFields;
}

export class SemaTupleField {
    id: FieldId,
    ty: TypeId,
}

export class SemaTupleFields {
    fields: std.ArrayListUnmanaged(SemaTupleField),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !SemaTupleFields;
}

export enum SemaFieldsKind {
    Unit,
    Struct,
    Tuple
}

export class SemaFields {
    kind: SemaFieldsKind,
    struct_fields: SemaStructFields,
    tuple_fields: SemaTupleFields,
    fn unit(): SemaFields;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn types(alloc: std.mem.Allocator): !std.ArrayListUnmanaged(TypeId);
    fn len(): usize;
}

export class SemaVariant {
    name: Sym,
    fullname: Sym,
    id: VariantId,
    fields: SemaFields,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum SemaTypeKind {
    Builtin,
    Primitive,
    Enum,
    Struct
}

export class SemaType {
    kind: SemaTypeKind,
    id: TypeId,
    name_sym: Sym,
    builtin: BuiltinType,
    is_extern: bool,
    is_nodebug: bool,
    variants: std.ArrayListUnmanaged(SemaVariant),
    fields: SemaFields,
    pos: Pos,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn name(tyenv: &TypeEnv): &[]u8;
    fn declPos(): Pos?;
    fn isPrim(): bool;
    fn isInt(): bool;
    fn isBool(): bool;
}

export class TypeEnvResult {
    ok: bool,
    tyenv: TypeEnv,
    errors: std.ArrayListUnmanaged(IsleError),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TypeEnv {
    syms: std.ArrayListUnmanaged([]u8),
    sym_map: std.StringHashMapUnmanaged(Sym),
    types: std.ArrayListUnmanaged(SemaType),
    type_map: std.AutoHashMapUnmanaged(Sym, TypeId),
    const_types: std.AutoHashMapUnmanaged(Sym, TypeId),
    errors: std.ArrayListUnmanaged(IsleError),
    fn initDefault(alloc: std.mem.Allocator): !TypeEnv;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn symName(sym: Sym): &[]u8;
    fn internStr(_: auto, alloc: std.mem.Allocator, name: &[]u8): !Sym;
    fn internMut(_: auto, alloc: std.mem.Allocator, ident: Ident): !Sym;
    fn lookupSym(name: &[]u8): Sym?;
    fn intern(ident: Ident): Sym?;
    fn getTypeByName(ident: Ident): TypeId?;
    fn getTypeByStr(name: &[]u8): TypeId?;
    fn reportError(_: auto, alloc: std.mem.Allocator, pos: Pos, msg: &[]u8): !void;
    fn takeErrors(_: auto): std.ArrayListUnmanaged(IsleError);
    fn fromAst(alloc: std.mem.Allocator, defs: &[]Def): !TypeEnvResult;
    fn typeFromAst(_: auto, alloc: std.mem.Allocator, tid: TypeId, ty: &AstType): !SemaType?;
    fn fieldsFromAst(_: auto, alloc: std.mem.Allocator, fields: &AstFields, variant_name: (&[]u8)?): !SemaFields?;
    fn structFieldsFromAst(_: auto, alloc: std.mem.Allocator, fields: &AstStructFields, variant_name: (&[]u8)?): !SemaStructFields?;
    fn tupleFieldsFromAst(_: auto, alloc: std.mem.Allocator, fields: &AstTupleFields, variant_name: (&[]u8)?): !SemaTupleFields?;
}

export class TermFlags {
    pure: bool,
    multi: bool,
    partial: bool,
    rec: bool,
    fn onLhs(): TermFlags;
}

export enum ReturnKind {
    Plain,
    Option,
    Iterator
}

export class ExternalSig {
    func_name: []u8,
    full_name: []u8,
    param_tys: std.ArrayListUnmanaged(TypeId),
    ret_tys: std.ArrayListUnmanaged(TypeId),
    ret_kind: ReturnKind,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum ConstructorKindTag {
    None,
    InternalConstructor,
    ExternalConstructor
}

export class ConstructorKind {
    tag: ConstructorKindTag,
    ext_name: Sym,
    fn none(): ConstructorKind;
    fn internal(): ConstructorKind;
    fn external(name: Sym): ConstructorKind;
    fn isSome(): bool;
}

export enum ExtractorKindTag {
    None,
    InternalExtractor,
    ExternalExtractor
}

export class ExtractorKind {
    tag: ExtractorKindTag,
    template: AstPattern,
    ext_name: Sym,
    infallible: bool,
    pos: Pos,
    fn none(): ExtractorKind;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isSome(): bool;
}

export enum TermKindTag {
    EnumVariant,
    Struct,
    Decl
}

export class TermKind {
    tag: TermKindTag,
    variant: VariantId,
    flags: TermFlags,
    constructor_kind: ConstructorKind,
    extractor_kind: ExtractorKind,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Term {
    id: TermId,
    decl_pos: Pos,
    name: Sym,
    arg_tys: std.ArrayListUnmanaged(TypeId),
    ret_ty: TypeId,
    kind: TermKind,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn ty(): TypeId;
    fn isEnumVariant(): bool;
    fn isStruct(): bool;
    fn isPartial(): bool;
    fn isRecursive(): bool;
    fn isMulti(): bool;
    fn isPure(): bool;
    fn hasConstructor(): bool;
    fn hasExtractor(): bool;
    fn hasExternalExtractor(): bool;
    fn hasExternalConstructor(): bool;
    fn hasInternalConstructor(): bool;
    fn extractorSig(alloc: std.mem.Allocator, tyenv: &TypeEnv): !ExternalSig?;
    fn constructorSig(alloc: std.mem.Allocator, tyenv: &TypeEnv): !ExternalSig?;
}

export class BoundVar {
    id: VarId,
    name: Sym,
    ty: TypeId,
    scope: usize,
}

export enum SemaPatternKind {
    BindPattern,
    Var,
    ConstBool,
    ConstInt,
    ConstPrim,
    Term,
    Wildcard,
    And
}

export class SemaPattern {
    kind: SemaPatternKind,
    ty: TypeId,
    var_id: VarId,
    bool_val: bool,
    int_val: i128,
    prim_sym: Sym,
    term_id: TermId,
    subpat: (&mut SemaPattern)?,
    args: std.ArrayListUnmanaged(SemaPattern),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SemaLetBinding {
    var_id: VarId,
    ty: TypeId,
    expr: (&mut SemaExpr)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum SemaExprKind {
    Term,
    Var,
    ConstBool,
    ConstInt,
    ConstPrim,
    Let
}

export class SemaExpr {
    kind: SemaExprKind,
    ty: TypeId,
    term_id: TermId,
    var_id: VarId,
    bool_val: bool,
    int_val: i128,
    prim_sym: Sym,
    args: std.ArrayListUnmanaged(SemaExpr),
    bindings: std.ArrayListUnmanaged(SemaLetBinding),
    body: (&mut SemaExpr)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SemaIfLet {
    lhs: SemaPattern,
    rhs: SemaExpr,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SemaRule {
    id: RuleId,
    root_term: TermId,
    args: std.ArrayListUnmanaged(SemaPattern),
    iflets: std.ArrayListUnmanaged(SemaIfLet),
    rhs: SemaExpr,
    vars: std.ArrayListUnmanaged(BoundVar),
    prio: i64,
    pos: Pos,
    name: Sym?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn identifier(alloc: std.mem.Allocator, tyenv: &TypeEnv, files: &Files): ![]u8;
}

export class TypePair {
    inner_ty: TypeId,
    outer_ty: TypeId,
}

export class TermEnvResult {
    ok: bool,
    termenv: TermEnv,
    errors: std.ArrayListUnmanaged(IsleError),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TermEnv {
    terms: std.ArrayListUnmanaged(Term),
    term_map: std.AutoHashMapUnmanaged(Sym, TermId),
    rules: std.ArrayListUnmanaged(SemaRule),
    rule_map: std.AutoHashMapUnmanaged(Sym, RuleId),
    converters: std.AutoHashMapUnmanaged(TypePair, TermId),
    expand_internal_extractors: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getTermByName(tyenv: &TypeEnv, ident: Ident): TermId?;
    fn getTermByStr(tyenv: &TypeEnv, name: &[]u8): TermId?;
    fn getRuleByName(tyenv: &TypeEnv, ident: Ident): RuleId?;
    fn getVariantTerm(tyenv: &TypeEnv, ty: TypeId, variant: VariantId): TermId;
    fn fromAst(alloc: std.mem.Allocator, tyenv: &mut TypeEnv, defs: &[]Def, expand_internal_extractors: bool): !TermEnvResult;
    fn collectTermSigs(_: auto, alloc: std.mem.Allocator, tyenv: &mut TypeEnv, defs: &[]Def): !void;
    fn collectEnumVariantTerms(_: auto, alloc: std.mem.Allocator, tyenv: &mut TypeEnv): !void;
    fn collectConstructors(_: auto, alloc: std.mem.Allocator, tyenv: &mut TypeEnv, defs: &[]Def): !void;
    fn collectPatternTermRefs(_: auto, alloc: std.mem.Allocator, tyenv: &mut TypeEnv, ext_name: &[]u8, pat: &AstPattern, callees: &mut std.ArrayListUnmanaged(TermId)): !void;
    fn collectExtractorTemplates(_: auto, alloc: std.mem.Allocator, tyenv: &mut TypeEnv, defs: &[]Def): !void;
    fn collectConverters(_: auto, alloc: std.mem.Allocator, tyenv: &mut TypeEnv, defs: &[]Def): !void;
    fn collectExterns(_: auto, alloc: std.mem.Allocator, tyenv: &mut TypeEnv, defs: &[]Def): !void;
    fn collectRules(_: auto, alloc: std.mem.Allocator, tyenv: &mut TypeEnv, defs: &[]Def): !void;
    fn checkForUndefinedDecls(_: auto, alloc: std.mem.Allocator, tyenv: &mut TypeEnv, defs: &[]Def): !void;
    fn checkExprTermsHaveConstructors(_: auto, alloc: std.mem.Allocator, tyenv: &mut TypeEnv, expr: &AstExpr): !void;
    fn checkForExprTermsWithoutConstructors(_: auto, alloc: std.mem.Allocator, tyenv: &mut TypeEnv, defs: &[]Def): !void;
    fn maybeImplicitConvertPattern(alloc: std.mem.Allocator, tyenv: &TypeEnv, pat: &AstPattern, inner_ty: TypeId, outer_ty: TypeId): !AstPattern?;
    fn translatePattern(alloc: std.mem.Allocator, tyenv: &mut TypeEnv, pat: &AstPattern, expected_ty: TypeId, bindings: &mut Bindings): !SemaPattern?;
    fn translateArgs(alloc: std.mem.Allocator, args: &[]AstPattern, arg_tys: &[]TypeId, tyenv: &mut TypeEnv, bindings: &mut Bindings): !std.ArrayListUnmanaged(SemaPattern);
    fn maybeImplicitConvertExpr(alloc: std.mem.Allocator, tyenv: &TypeEnv, expr: &AstExpr, inner_ty: TypeId, outer_ty: TypeId): !AstExpr?;
    fn translateExpr(alloc: std.mem.Allocator, tyenv: &mut TypeEnv, expr: &AstExpr, expected_ty: TypeId?, bindings: &mut Bindings, root_flags: TermFlags): !SemaExpr?;
    fn translateIfLet(alloc: std.mem.Allocator, tyenv: &mut TypeEnv, iflet: &AstIfLet, bindings: &mut Bindings, root_flags: TermFlags): !SemaIfLet?;
}

export enum BindingKind {
    ConstBool,
    ConstInt,
    ConstPrim,
    Argument,
    Extractor,
    Constructor,
    Iterator,
    MakeVariant,
    MatchVariant,
    MakeStruct,
    ExtractStruct,
    MakeSome,
    MatchSome,
    MatchTuple
}

export class Binding {
    kind: BindingKind,
    bool_val: bool,
    int_val: i128,
    sym_val: Sym,
    ty: TypeId,
    term: TermId,
    variant: VariantId,
    index: TupleIndex,
    source: BindingId,
    instance: u32,
    params: std.ArrayListUnmanaged(BindingId),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Binding;
    fn eql(other: Binding): bool;
    fn hash64(): u64;
    fn collectSources(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(BindingId)): !void;
    fn referencedTerm(tyenv: &TypeEnv, termenv: &TermEnv): TermId?;
}

export enum ConstraintKind {
    Variant,
    Struct,
    ConstBool,
    ConstInt,
    ConstPrim,
    Some
}

export class Constraint {
    kind: ConstraintKind,
    ty: TypeId,
    variant: VariantId,
    fields: TupleIndex,
    bool_val: bool,
    int_val: i128,
    prim_val: Sym,
    fn eql(other: Constraint): bool;
    fn cmp(other: Constraint): i32;
    fn bindingsFor(alloc: std.mem.Allocator, source: BindingId): !std.ArrayListUnmanaged(Binding);
    fn compatible(binding: &Binding): bool;
}

export class Overlap {
    overlaps: bool,
    subset: bool,
    fn no(): Overlap;
    fn yes(subset: bool): Overlap;
}

export class TrieRule {
    id: RuleId,
    pos: Pos,
    constraints: std.AutoHashMapUnmanaged(BindingId, Constraint),
    equals: DisjointSets<BindingId>,
    iterators: StableSet<BindingId>,
    prio: i64,
    name: Sym?,
    impure: std.ArrayListUnmanaged(BindingId),
    result: BindingId,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn totalConstraints(): usize;
    fn getConstraint(source: BindingId): Constraint?;
    fn mayOverlap(other: &TrieRule): Overlap;
    fn setConstraint(_: auto, alloc: std.mem.Allocator, source: BindingId, constraint: Constraint): !UnreachableDetail?;
}

export class RuleSet {
    rules: std.ArrayListUnmanaged(TrieRule),
    bindings: std.ArrayListUnmanaged(Binding),
    binding_buckets: std.AutoHashMapUnmanaged(u64, std.ArrayListUnmanaged(BindingId)),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findBinding(binding: &Binding): BindingId?;
    fn dedupBinding(_: auto, alloc: std.mem.Allocator, binding: Binding): !BindingId;
}

export class TermRuleSet {
    term_id: TermId,
    ruleset: RuleSet,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BuildResult {
    terms: std.ArrayListUnmanaged(TermRuleSet),
    errors: std.ArrayListUnmanaged(IsleError),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn build(alloc: std.mem.Allocator, termenv: &TermEnv): !BuildResult;
export fn check(alloc: std.mem.Allocator, termenv: &TermEnv): !BuildResult;
export fn check(alloc: std.mem.Allocator, terms: &[]TermRuleSet, termenv: &TermEnv): !std.ArrayListUnmanaged(IsleError);
export fn termsInCycles(alloc: std.mem.Allocator, terms: &[]TermRuleSet): !std.AutoHashMapUnmanaged(TermId, void);
export enum ControlFlowKind {
    Match,
    Equal,
    Loop,
    Return
}

export class MatchArm {
    constraint: Constraint,
    bindings: std.ArrayListUnmanaged(BindingId?),
    body: Block,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ControlFlow {
    kind: ControlFlowKind,
    primary_id: BindingId,
    secondary_id: BindingId,
    pos: Pos,
    arms: std.ArrayListUnmanaged(MatchArm),
    body: Block,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EvalStep {
    bind_order: std.ArrayListUnmanaged(BindingId),
    check: ControlFlow,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Block {
    steps: std.ArrayListUnmanaged(EvalStep),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn serialize(alloc: std.mem.Allocator, rules: &RuleSet): !Block;
export class CodegenOptions {
    exclude_global_allow_pragmas: bool,
    prefixes: &[]Prefix,
    emit_logging: bool,
    split_match_arms: bool,
    match_arm_split_threshold: usize?,
    fn defaultOptions(): CodegenOptions;
}

export fn codegen(alloc: std.mem.Allocator, files: &Files, typeenv: &TypeEnv, termenv: &TermEnv, terms: &[]TermRuleSet, options: &CodegenOptions): ![]u8;
export fn rustIntLiteral(alloc: std.mem.Allocator, ty: IntType, val: i128): ![]u8;
export fn blockWeight(block: &Block): usize;
export enum SExprKind {
    Atom,
    Binding,
    List
}

export class SExpr {
    kind: SExprKind,
    text: []u8,
    inner: (&mut SExpr)?,
    items: std.ArrayListUnmanaged(SExpr),
    fn atom(alloc: std.mem.Allocator, s: &[]u8): !SExpr;
    fn atomInt(alloc: std.mem.Allocator, val: i128): !SExpr;
    fn atomUsize(alloc: std.mem.Allocator, val: usize): !SExpr;
    fn binding(alloc: std.mem.Allocator, name: &[]u8, sub: SExpr): !SExpr;
    fn list(items: std.ArrayListUnmanaged(SExpr)): SExpr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Printer {
    out: std.ArrayListUnmanaged(u8),
    col: usize,
    indent: usize,
    width: usize,
    fn new(width: usize): Printer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn print(_: auto, alloc: std.mem.Allocator, sexpr: &SExpr): !void;
    fn printWrapped(_: auto, alloc: std.mem.Allocator, sexpr: &SExpr, wrapping: Wrapping): !void;
    fn fits(alloc: std.mem.Allocator, sexpr: &SExpr): !bool;
    fn put(_: auto, alloc: std.mem.Allocator, s: &[]u8): !void;
    fn nl(_: auto, alloc: std.mem.Allocator): !void;
}

export fn printDefs(alloc: std.mem.Allocator, defs: &[]Def, width: usize): ![]u8;
export fn defToSExpr(alloc: std.mem.Allocator, def: &Def): !SExpr;
export fn specOpName(op: SpecOp): &[]u8;
export class CompileResult {
    ok: bool,
    code: ([]u8)?,
    errors: Errors,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn codeSlice(): &[]u8;
}

export fn compile(alloc: std.mem.Allocator, files: &Files, defs: &[]Def, options: &CodegenOptions): !CompileResult;
export fn compileSources(alloc: std.mem.Allocator, sources: &[]NamedSource, options: &CodegenOptions): !CompileResult;
export fn fromFiles(alloc: std.mem.Allocator, paths: &[]&[]u8, options: &CodegenOptions): !CompileResult;
