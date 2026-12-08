// Source: crates.io/vergen@10.1.0 (https://github.com/rustyhorde/vergen, MIT OR Apache-2.0) | Upstream LOC: 2376 -> CP LOC: 2004 (84.3%)
//
// Generate `cargo:rustc-env` build-time instructions for Build, Cargo, Rustc, and Sysinfo metadata.
//
// Supports reproducible builds (`SOURCE_DATE_EPOCH`), `idempotent` mode, environment overrides,
// custom entries, Cargo feature & dependency filtering, `rustc -vV` parsing, and host sysinfo.

export {
    VERGEN_IDEMPOTENT_OUTPUT,
    VERGEN_IDEMPOTENT_ENV,
    VERGEN_DEFAULT_ON_ERROR_ENV,
    SOURCE_DATE_EPOCH_ENV,
    UNAVAILABLE_OUTPUT,
    BUILD_DATE_NAME,
    BUILD_TIMESTAMP_NAME,
    BUILD_TIMESTAMP_UNIX_NAME,
    CARGO_DEBUG,
    CARGO_FEATURES,
    CARGO_OPT_LEVEL,
    CARGO_TARGET_TRIPLE,
    CARGO_DEPENDENCIES,
    RUSTC_CHANNEL_NAME,
    RUSTC_COMMIT_DATE,
    RUSTC_COMMIT_HASH,
    RUSTC_HOST_TRIPLE_NAME,
    RUSTC_LLVM_VERSION,
    RUSTC_SEMVER_NAME,
    SYSINFO_NAME,
    SYSINFO_OS_VERSION,
    SYSINFO_USER,
    SYSINFO_MEMORY,
    SYSINFO_CPU_VENDOR,
    SYSINFO_CPU_CORE_COUNT,
    SYSINFO_CPU_NAME,
    SYSINFO_CPU_BRAND,
    SYSINFO_CPU_FREQUENCY,
    VergenError,
    VergenKey,
    EnvPair,
    EnvStore,
    getProcessEnv,
} from "./constants.cp";

export {
    DefaultConfig,
    RustcEnvEntry,
    CargoRustcEnvMap,
    CargoWarning,
    CargoRerunIfChanged,
    addMapEntry,
    addDefaultMapEntry,
    addUnavailableMapEntry,
    CustomEntry,
    AddCustomEntries,
    Emitter,
} from "./emitter.cp";

export {
    CivilDateTime,
    unixSecondsToCivil,
    formatIsoDate,
    formatIsoTimestamp,
    formatUnixTimestamp,
    currentUnixSeconds,
    BuildBuilder,
    Build,
} from "./build.cp";

export {
    DependencyKind,
    DependencyEntry,
    CargoBuilder,
    Cargo,
    collectCargoFeatures,
    formatDependencies,
} from "./cargo.cp";

export {
    Channel,
    VersionMeta,
    parseRustcVersionVerbose,
    RustcBuilder,
    Rustc,
} from "./rustc.cp";

export {
    CpuRefreshKind,
    MemoryRefreshKind,
    ProcessRefreshKind,
    RefreshKind,
    formatTotalMemory,
    SystemSnapshot,
    SysinfoBuilder,
    Sysinfo,
} from "./si.cp";
