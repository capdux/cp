// Source: crates.io/cranelift-isle@0.138.1 (https://github.com/bytecodealliance/wasmtime/tree/main/cranelift/isle, Apache-2.0 WITH LLVM-exception) | Upstream LOC: 10442 -> CP LOC: 11764 (112.7%)
//
// ISLE (Instruction Selection and Lowering Expressions) compiler library.
// Ported faithfully from `crates.io/cranelift-isle@0.138.1`:
// - `log.cp`:          compiler-internal trace logging
// - `files.cp`:        `Prefix`, `Pos`, `LineMap`, `NamedSource`, `Files`
// - `error.cp`:        `ByteRange`, `Span`, `Label`, `Diagnostic`, `ErrorKind`, `IsleError`, `Errors`, `ErrorsBuilder`
// - `disjointsets.cp`: `DisjointSets<T>` union-find forest
// - `stablemapset.cp`: `StableSet<T>`, `StableMap<K, V>`
// - `lexer.cp`:        `TokenKind`, `Token`, `PositionedToken`, `LexResult`, `Lexer`
// - `ast.cp`:          ISLE AST (`Def`, `Type`, `Decl`, `Rule`, `Pattern`, `Expr`, `Spec`, `Model`, `Extern`, `Converter`, ...)
// - `parser.cp`:       `Parser`, `ParseResult`, `parse`, `parseWithoutPos`, `lookupSpecOp`
// - `sema_types.cp`:   `Sym`, `TypeId`, `VariantId`, `FieldId`, `TermId`, `RuleId`, `VarId`, `IntType`, `BuiltinType`, `TypeEnv`
// - `sema.cp`:         `TermFlags`, `ReturnKind`, `ExternalSig`, `Term`, `SemaPattern`, `SemaExpr`, `SemaRule`, `TermEnv`
// - `trie_again.cp`:   `Binding`, `Constraint`, `Overlap`, `TrieRule`, `RuleSet`, `TermRuleSet`, `build`
// - `overlap.cp`:      `check` (overlap & shadowed rule detection)
// - `recursion.cp`:    `check`, `termsInCycles` (recursive term cycle detection)
// - `serialize.cp`:    `Block`, `EvalStep`, `ControlFlow`, `MatchArm`, `serialize`
// - `codegen.cp`:      `CodegenOptions`, `codegen`, `rustIntLiteral`, `blockWeight`
// - `printer.cp`:      `SExpr`, `Printer`, `printDefs`, `defToSExpr`, `specOpName`
// - `compile.cp`:      `CompileResult`, `compile`, `compileSources`, `fromFiles`

export {
    setLoggingEnabled,
    isLoggingEnabled,
    logTrace,
    logTraceId,
} from "./log.cp";

export {
    Prefix,
    Pos,
    LineMap,
    NamedSource,
    replacePrefixes,
    Files,
} from "./files.cp";

export {
    ByteRange,
    Span,
    Label,
    Diagnostic,
    ErrorKind,
    IsleError,
    Errors,
    ErrorsBuilder,
} from "./error.cp";

export {
    DisjointNode,
    DisjointSets,
} from "./disjointsets.cp";

export {
    StableSet,
    StableMap,
} from "./stablemapset.cp";

export {
    TokenKind,
    Token,
    PositionedToken,
    LexResult,
    LexerInitResult,
    Lexer,
} from "./lexer.cp";

export {
    Ident,
    PragmaKind,
    Pragma,
    StructField,
    StructFields,
    TupleField,
    TupleFields,
    FieldsKind,
    Fields,
    Variant,
    TypeValueKind,
    TypeValue,
    Type,
    Decl,
    AttrTargetKind,
    AttrTarget,
    AttrKindTag,
    AttrKind,
    Attr,
    Lanes,
    SpecOp,
    ModelTypeKind,
    ModelField,
    ModelType,
    SpecExprKind,
    SpecBinding,
    Arm,
    FieldInit,
    SpecExpr,
    SpecMacro,
    Modifies,
    Spec,
    ModelValueKind,
    ModelValue,
    Model,
    State,
    Signature,
    Form,
    Instantiation,
    PatternKind,
    Pattern,
    ExprKind,
    LetDef,
    Expr,
    IfLet,
    Rule,
    Extractor,
    ExternKind,
    Extern,
    Converter,
    DefKind,
    Def,
    deinitDefs,
} from "./ast.cp";

export {
    ParseResult,
    Parser,
    parse,
    parseWithoutPos,
    lookupSpecOp,
} from "./parser.cp";

export {
    Sym,
    TypeId,
    VariantId,
    FieldId,
    TermId,
    RuleId,
    VarId,
    IntType,
    intTypeName,
    intTypeIsSigned,
    BuiltinTypeKind,
    BuiltinType,
    TYPE_ID_BOOL,
    TYPE_ID_U8,
    TYPE_ID_U16,
    TYPE_ID_U32,
    TYPE_ID_U64,
    TYPE_ID_U128,
    TYPE_ID_USIZE,
    TYPE_ID_I8,
    TYPE_ID_I16,
    TYPE_ID_I32,
    TYPE_ID_I64,
    TYPE_ID_I128,
    TYPE_ID_ISIZE,
    BUILTIN_TYPE_COUNT,
    builtinTypeAt,
    SemaStructField,
    SemaStructFields,
    SemaTupleField,
    SemaTupleFields,
    SemaFieldsKind,
    SemaFields,
    SemaVariant,
    SemaTypeKind,
    SemaType,
    TypeEnvResult,
    TypeEnv,
} from "./sema_types.cp";

export {
    TermFlags,
    ReturnKind,
    ExternalSig,
    ConstructorKindTag,
    ConstructorKind,
    ExtractorKindTag,
    ExtractorKind,
    TermKindTag,
    TermKind,
    Term,
    BoundVar,
    SemaPatternKind,
    SemaPattern,
    SemaLetBinding,
    SemaExprKind,
    SemaExpr,
    SemaIfLet,
    SemaRule,
    TypePair,
    TermEnvResult,
    TermEnv,
} from "./sema.cp";

export {
    TupleIndex,
    BindingId,
    BindingKind,
    Binding,
    ConstraintKind,
    Constraint,
    Overlap,
    TrieRule,
    RuleSet,
    TermRuleSet,
    BuildResult,
    build as buildTrie,
} from "./trie_again.cp";

export {
    check as checkOverlap,
} from "./overlap.cp";

export {
    check as checkRecursion,
    termsInCycles,
} from "./recursion.cp";

export {
    ControlFlowKind,
    MatchArm,
    ControlFlow,
    EvalStep,
    Block,
    serialize,
} from "./serialize.cp";

export {
    DEFAULT_MATCH_ARM_BODY_CLOSURE_THRESHOLD,
    CodegenOptions,
    codegen,
    rustIntLiteral,
    blockWeight,
} from "./codegen.cp";

export {
    SExprKind,
    SExpr,
    Printer,
    printDefs,
    defToSExpr,
    specOpName,
} from "./printer.cp";

export {
    CompileResult,
    compile,
    compileSources,
    fromFiles,
} from "./compile.cp";
