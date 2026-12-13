// Source: crates.io/system-deps@10.0.0 (https://github.com/gdesmott/system-deps, MIT OR Apache-2.0) | Upstream LOC: 4988 -> CP LOC: 4116 (82.5%)
//
// Pure CP 1:1 port of crates.io/system-deps@10.0.0
// Discovers and configures system dependencies declared in `[package.metadata.system-deps]`
// via pkg-config `.pc` probing, `SYSTEM_DEPS_*` environment overrides, cfg() predicates,
// Cargo feature gates, version overrides, fallback names, and build-internal closures.

export {
    TomlKind,
    TomlError,
    TomlEntry,
    TomlValue,
    TomlDocument,
    parseToml,
} from "./toml_lite.cp";

export {
    TargetInfo,
    CfgNodeKind,
    CfgNode,
    CfgExpression,
    parseCfgExpr,
} from "./cfg_eval.cp";

export {
    BuildInternal,
    EnvVarKind,
    EnvVariable,
    EnvEntry,
    EnvVariables,
    BuildFlagKind,
    BuildFlag,
    BuildFlags,
    splitPaths,
    splitString,
    featureToEnvVarAlloc,
    depNameToCfgAlloc,
} from "./env.cp";

export {
    VersionOverride,
    Dependency,
    MetadataErrorKind,
    MetadataError,
    MetaData,
    validateVersionKey,
    validateVersion,
    compareVersions,
    versionSatisfies,
} from "./metadata.cp";

export {
    PcVariable,
    DefineEntry,
    PcFile,
    PcRegistryEntry,
    PkgConfigRegistry,
    parsePcContent,
} from "./pkg_probe.cp";

export {
    Source,
    LinkType,
    LibEntry,
    InternalLib,
    Library,
    DependencyRecord,
    Dependencies,
    SystemDepsErrorKind,
    SystemDepsError,
} from "./library.cp";

export {
    BuildInternalFn,
    BuildInternalHook,
    ProbeResult,
    Config,
} from "./config.cp";

export {
    PcFixtureBuilder,
    CargoMetadataAssertion,
    ScenarioHarness,
    BinaryCheckSummary,
    probeWithToml,
    validateMetadataOnly,
    checkVersionRange,
    compareVersionStrings,
    formatEnvVarNameAlloc,
    parseBuildInternalPolicy,
    TargetMatrixCase,
    TargetMatrixReport,
    runTargetMatrix,
    DepDiagnosticItem,
    ProbeDiagnosticReport,
    isCanonicalSystemDepsEnv,
    formatRerunDirectiveAlloc,
} from "./test_harness.cp";
