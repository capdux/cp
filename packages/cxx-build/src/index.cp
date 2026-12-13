// Source: crates.io/cxx-build@1.0.206 (https://github.com/dtolnay/cxx, MIT OR Apache-2.0) | Upstream LOC: 13043 -> CP LOC: 10459 (80.2%)
//
// Pure CP 1:1 port of crates.io/cxx-build@1.0.206
// Complete `#[cxx::bridge]` parser, typechecker, C++ `.h`/`.cc` code generator,
// `rust/cxx.h` runtime header emitter, template instantiator, Rust FFI expander,
// and Cargo build script / `cc::Build` integration planner.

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
    HeaderDir,
    HeaderLink,
    BuildCfg,
    TargetFamily,
    BuildTarget,
    DepHeader,
    DependencyHeaders,
    StringInterner,
} from "./build_cfg.cp";

export {
    CargoDirectives,
    OutLayout,
    joinPathAlloc,
    normalizeRelPathAlloc,
    GeneratedFileArtifact,
} from "./build_cargo.cp";

export {
    BridgeSourceInput,
    CcBuildPlan,
    buildBridges,
    bridge,
} from "./build_api.cp";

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
    DefineMacro,
    CcBuilder,
    CargoBuildEnv,
    computeBuildFingerprint,
} from "./build_cc_driver.cp";

export {
    NestedNamespaceWriter,
    formatDoxygenBlockAlloc,
    formatBridgeAstAlloc,
} from "./syntax_doc_and_fmt.cp";

export {
    SymlinkAction,
    HeaderExportPlan,
    planHeaderExports,
    MaterializeStats,
    materializeBuildPlanToVfs,
    StaticLibArchivePlan,
    collectDepsFromEnvLines,
} from "./build_linker_and_export.cp";

export {
    AttrTargetKind,
    validateAttrsForTarget,
    evalDiscriminantExpr,
    inferMinimalEnumRepr,
    BridgeApiDiff,
    diffBridgeApis,
} from "./syntax_expr_and_attrs.cp";

export {
    CxxBridgeFlagSet,
    DepFileEntry,
    BuildSummary,
    IncrementalCheckResult,
    checkIncrementalRebuild,
    verifyBuildPlanIntegrity,
    sanitizeIncludePrefixAlloc,
    isRustBridgeSourcePath,
    makeBridgeDepFile,
    crateLinkIdentAlloc,
    formatLinkSearchDirectiveAlloc,
    formatStaticLinkLibDirectiveAlloc,
    isSupportedCxxStd,
    defaultCppStdlibForTriple,
    CxxBuildErrorKind,
    CxxBuildError,
} from "./build_workspace.cp";
