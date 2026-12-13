// Source: crates.io/cxxbridge-cmd@1.0.206 (https://github.com/dtolnay/cxx, MIT OR Apache-2.0) | Upstream LOC: 11715 -> CP LOC: 9488 (81.0%)
//
// Pure CP 1:1 port of crates.io/cxxbridge-cmd@1.0.206
// Standalone `cxxbridge` C++ code generator CLI for non-Cargo build systems.

export {
    CXX_BRIDGE_VERSION,
    Atom,
    Lang,
    Safety,
    DeriveTrait,
    IncludeKind,
    Span,
    Namespace,
    ForeignName,
    Pair,
    Doc,
    Diagnostic,
    Diagnostics,
    isValidCppIdent,
    isCppKeyword,
} from "./syntax_atom.cp";

export {
    CfgExprKind,
    CfgExpr,
    CfgEntry,
    CfgEvaluator,
    parseCfgExpr,
    ParsedAttrs,
} from "./syntax_cfg.cp";

export {
    TypeKind,
    CxxType,
    IncludeItem,
    VarItem,
    VariantItem,
    StructItem,
    EnumItem,
    ExternTypeItem,
    ReceiverItem,
    ExternFnItem,
    TypeAliasItem,
    ImplItem,
    ApiKind,
    ApiItem,
    BridgeFile,
    DiscriminantSet,
} from "./syntax_types.cp";

export {
    parseBridgeSource,
} from "./syntax_parse.cp";

export {
    CXXBRIDGE_PREFIX,
    Symbol,
    TypeCategory,
    TypeEntry,
    TypesIndex,
} from "./syntax_symbols.cp";

export {
    TypeChecker,
    typecheckBridge,
} from "./syntax_check.cp";

export {
    ImplKeyKind,
    ImplKey,
    InstantiationSet,
    AbiPassMode,
    AbiClassification,
    classifyTypeAbi,
    StructLayoutEstimate,
    estimateStructLayout,
    isTypePassableByValue,
    LifetimeSummary,
    analyzeFnLifetimes,
} from "./syntax_layout.cp";

export {
    QualifiedName,
    OrderedStringSet,
    OrderedKV,
    OrderedStringMap,
    BridgeMetrics,
    renderDiagnosticWithSourceAlloc,
    renderAllDiagnosticsAlloc,
} from "./syntax_visit.cp";

export {
    NestedNamespaceWriter,
    formatDoxygenBlockAlloc,
    formatBridgeAstAlloc,
} from "./syntax_doc_and_fmt.cp";

export {
    AttrTargetKind,
    validateAttrsForTarget,
    evalDiscriminantExpr,
    inferMinimalEnumRepr,
    BridgeApiDiff,
    diffBridgeApis,
} from "./syntax_expr_and_attrs.cp";

export {
    IncludeEntry,
    Includes,
    Pragma,
    Content,
    GuardEmitter,
    openNamespace,
    closeNamespace,
    OutFile,
} from "./bridge_out.cp";

export {
    BuiltinFlags,
    writeBuiltinsHeader,
    writeBuiltinsSource,
} from "./bridge_builtin.cp";

export {
    BuiltinSnippetId,
    emitSnippetAlloc,
    appendSnippet,
    emitSelectedBuiltinsAlloc,
} from "./bridge_builtin_cpp.cp";

export {
    writeDerivedStructOperators,
    writeStructLayoutAsserts,
    writeTemplateInstantiations,
} from "./bridge_templates.cp";

export {
    CXX_HEADER_PATH,
    RuntimeHeaderConfig,
    generateCxxRuntimeHeaderAlloc,
    generateCxxRuntimeSourceAlloc,
} from "./bridge_runtime_hdr.cp";

export {
    FullHeaderOptions,
    emitFullCxxHeaderAlloc,
} from "./bridge_cxx_header_full.cp";

export {
    RuntimeCcOptions,
    emitFullCxxRuntimeCcAlloc,
} from "./bridge_cxx_cc_full.cp";

export {
    LoweredSignature,
    lowerFunctionSignature,
    emitIndirectTrampolineAlloc,
    emitThrowWrapperHeaderAlloc,
} from "./bridge_indirect_abi.cp";

export {
    CodegenOpt,
    GeneratedCode,
    formatCppTypeAlloc,
    generateBridgeCode,
    generateFromSource,
} from "./bridge_write.cp";

export {
    AbiSymbolEntry,
    AbiManifest,
    expandRustBridgeAlloc,
} from "./bridge_rust_expand.cp";

export {
    VfsFile,
    VfsSymlink,
    VirtualFs,
    AbiFindingSeverity,
    AbiFinding,
    AbiAuditReport,
    auditBridgeAbi,
    CppCompilerKind,
    detectCompilerFromName,
    defaultWarningFlags,
} from "./bridge_fs_and_diagnostics.cp";

export {
    CXXBRIDGE_CMD_VERSION,
    OutputKind,
    OutputTarget,
    EmitKind,
    CliOptions,
    parseCliArgs,
    CliRunResult,
    formatUsageAlloc,
    formatVersionAlloc,
    runCxxbridgeCli,
    isValidCfgFlagSpec,
    DualEmitResult,
    runDualEmit,
} from "./cli_app.cp";
