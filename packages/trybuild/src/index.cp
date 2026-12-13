// Source: crates.io/trybuild@1.0.127 (https://github.com/dtolnay/trybuild, MIT OR Apache-2.0) | Upstream LOC: 3559 -> CP LOC: 2931 (82.4%)
//
// Pure-CP port of `trybuild` (crates.io/trybuild@1.0.127):
// UI test harness for compiler diagnostics featuring TestCases registration,
// glob expansion, Cargo manifest & rustflags generation, advisory file locking,
// progressive stderr diagnostic normalization, line-by-line diffing, and ANSI reporting.

export {
    TrybuildErrorKind,
    errorKindDefaultMessage,
    errorKindCode,
    TrybuildError,
    ErrorList,
} from "./error.cp";

export {
    UpdateMode,
    parseUpdateEnv,
    updateModeName,
    StrBuf,
    strStartsWith,
    strEndsWith,
    strFind,
    strContains,
    strEquals,
    CanonicalPath,
    Directory,
    withExtensionInto,
} from "./env_path.cp";

export {
    DiffOp,
    RenderMode,
    DiffLine,
    splitLines,
    LineDiff,
} from "./diff.cp";

export {
    TermColor,
    MessageLevel,
    Term,
    MessageWriter,
} from "./term_message.cp";

export {
    Edition,
    editionToString,
    parseEdition,
    EditionOrInherit,
    Dependency,
    BinTarget,
    PatchEntry,
    BuildManifest,
    buildRustflagsToml,
    isRelativePath,
    resolveDependencyPath,
} from "./manifest.cp";

export {
    LockKind,
    FileLock,
    isLowerHexDigit,
    isValidArtifactHash,
    extractFeaturesFromFingerprint,
    ArtifactNameParts,
} from "./flock_features.cp";

export {
    Expected,
    expectedLabel,
    TestSpec,
    ExpandedTest,
    hasGlobMeta,
    globMatch,
    formatBinNameInto,
    expandTestSpecs,
    filterExpandedTests,
} from "./expand.cp";

export {
    NormalizeContext,
    NormalizationLevel,
    IndentedLineKind,
    trimStderr,
    isBlankLine,
    isAsciiLowercaseHex,
    asciiToLower,
    replaceCaseInsensitive,
    replaceAll,
    hideLeadingNumbers,
    hideTrailingNumbers,
    normalizeCargoRegistry,
    classifyIndentedLine,
    countLeadingSpaces,
    unindentDiagnostics,
    isBoilerplateFooterLine,
    normalizeDiagnostics,
    matchesAnyVariation,
} from "./normalize.cp";

export {
    BuildTarget,
    PackageMetadata,
    CargoMetadata,
    CargoCommand,
    buildTestCommand,
    buildAllTestsCommand,
    runTestCommand,
    CargoMessageReason,
    ParsedCargoMessage,
    extractJsonStringField,
    parseCargoJsonLine,
} from "./cargo.cp";

export {
    Outcome,
    outcomeIsSuccess,
    PathDependency,
    Project,
    TestReport,
    CompileResult,
    evaluateTestCase,
    TargetDiagnostics,
    TestCases,
} from "./run.cp";
