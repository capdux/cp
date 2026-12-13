// Type definitions for CP

export enum TomlKind {
    StringVal,
    BoolVal,
    IntVal,
    ArrayVal,
    TableVal
}

export class TomlError {
    line: usize,
    col: usize,
    message: []u8,
    fn create(alloc: std.mem.Allocator, line: usize, col: usize, msg: &[]u8): !TomlError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class TomlEntry {
    key: []u8,
    value: &mut TomlValue,
}

export class TomlValue {
    kind: TomlKind,
    str_val: []u8,
    bool_val: bool,
    int_val: i64,
    array_items: std.ArrayList(*TomlValue),
    table_entries: std.ArrayList(TomlEntry),
    fn newString(alloc: std.mem.Allocator, s: &[]u8): !&mut TomlValue;
    fn newBool(alloc: std.mem.Allocator, b: bool): !&mut TomlValue;
    fn newInt(alloc: std.mem.Allocator, v: i64): !&mut TomlValue;
    fn newArray(alloc: std.mem.Allocator): !&mut TomlValue;
    fn newTable(alloc: std.mem.Allocator): !&mut TomlValue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn typeName(): &[]u8;
    fn asStr(): (&[]u8)?;
    fn asBool(): bool?;
    fn asInt(): i64?;
    fn isTable(): bool;
    fn isArray(): bool;
    fn get(key: &[]u8): (&mut TomlValue)?;
    fn put(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &mut TomlValue): !void;
    fn getOrCreateSubtable(_: auto, alloc: std.mem.Allocator, key: &[]u8): !&mut TomlValue;
    fn pushArrayItem(_: auto, alloc: std.mem.Allocator, item: &mut TomlValue): !void;
    fn tableLen(): usize;
    fn arrayLen(): usize;
}

export class TomlDocument {
    root: &mut TomlValue,
    alloc: std.mem.Allocator,
    fn deinit(_: auto);
    fn getPath(segments: &[]&[]u8): (&mut TomlValue)?;
}

export fn parseToml(alloc: std.mem.Allocator, src: &[]u8): !TomlDocument;
export class TargetInfo {
    triple: &[]u8,
    arch: &[]u8,
    os: &[]u8,
    env: &[]u8,
    vendor: &[]u8,
    family_unix: bool,
    family_windows: bool,
    pointer_width: &[]u8,
    endian: &[]u8,
    fn fromTriple(triple: &[]u8): TargetInfo;
    fn hostDefault(): TargetInfo;
}

export enum CfgNodeKind {
    Ident,
    KeyValue,
    All,
    Any,
    Not
}

export class CfgNode {
    kind: CfgNodeKind,
    key: []u8,
    val: []u8,
    children: std.ArrayList(*CfgNode),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !&mut CfgNode;
    fn eval(target: TargetInfo): !bool;
}

export class CfgExpression {
    raw: []u8,
    root: &mut CfgNode,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !CfgExpression;
    fn eval(target: TargetInfo): !bool;
}

export fn parseCfgExpr(alloc: std.mem.Allocator, raw: &[]u8): !CfgExpression;
export enum BuildInternal {
    Always,
    Auto,
    Never
}

export enum EnvVarKind {
    SearchNative,
    SearchFramework,
    Lib,
    LibFramework,
    NoPkgConfig,
    BuildInternal,
    Include,
    Link,
    Cfg
}

export class EnvVariable {
    kind: EnvVarKind,
    lib_name: &[]u8,
    target_env_prefix: &[]u8,
    fn newSearchNative(lib: &[]u8): EnvVariable;
    fn newSearchFramework(lib: &[]u8): EnvVariable;
    fn newLib(lib: &[]u8): EnvVariable;
    fn newLibFramework(lib: &[]u8): EnvVariable;
    fn newNoPkgConfig(lib: &[]u8): EnvVariable;
    fn newBuildInternal(lib: &[]u8): EnvVariable;
    fn newInclude(lib: &[]u8): EnvVariable;
    fn newLink(lib: &[]u8): EnvVariable;
    fn newCfg(lib: &[]u8): EnvVariable;
    fn withTarget(target: &[]u8): EnvVariable;
    fn suffix(): &[]u8;
    fn formatNameAlloc(alloc: std.mem.Allocator): ![]u8;
    fn formatGlobalNameAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class EnvEntry {
    key: []u8,
    val: []u8,
}

export class EnvVariables {
    is_mock: bool,
    entries: std.ArrayList(EnvEntry),
    fn newEnvironment(): EnvVariables;
    fn newMock(): EnvVariables;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn set(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn unset(_: auto, alloc: std.mem.Allocator, key: &[]u8);
    fn get(alloc: std.mem.Allocator, key: &[]u8): !([]u8)?;
    fn contains(alloc: std.mem.Allocator, key: &[]u8): !bool;
    fn getVar(alloc: std.mem.Allocator, v: EnvVariable): !([]u8)?;
    fn getVarWithTarget(alloc: std.mem.Allocator, v: EnvVariable, target: &[]u8): !([]u8)?;
    fn containsVar(alloc: std.mem.Allocator, v: EnvVariable): !bool;
    fn getGlobalVar(alloc: std.mem.Allocator, v: EnvVariable): !([]u8)?;
}

export enum BuildFlagKind {
    Include,
    SearchNative,
    SearchFramework,
    Lib,
    LibStatic,
    LibFramework,
    Cfg,
    CheckCfg,
    RerunIfEnvChanged,
    RerunIfChanged,
    RustcLinkArg
}

export class BuildFlag {
    kind: BuildFlagKind,
    value: []u8,
    fn create(alloc: std.mem.Allocator, kind: BuildFlagKind, val: &[]u8): !BuildFlag;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatLineAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class BuildFlags {
    flags: std.ArrayList(BuildFlag),
    fn init(): BuildFlags;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, kind: BuildFlagKind, val: &[]u8): !void;
    fn len(): usize;
    fn renderAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn splitPaths(alloc: std.mem.Allocator, value: &[]u8): !std.ArrayList([]u8);
export fn splitString(alloc: std.mem.Allocator, value: &[]u8): !std.ArrayList([]u8);
export fn featureToEnvVarAlloc(alloc: std.mem.Allocator, feature: &[]u8): ![]u8;
export fn depNameToCfgAlloc(alloc: std.mem.Allocator, dep_key: &[]u8): ![]u8;
export class VersionOverride {
    key: []u8,
    version: []u8,
    feature: ([]u8)?,
    optional: bool,
    name: ([]u8)?,
    fallback_names: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, key: &[]u8, version: &[]u8): !VersionOverride;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !VersionOverride;
}

export class Dependency {
    key: []u8,
    version: ([]u8)?,
    name: ([]u8)?,
    fallback_names: std.ArrayList([]u8),
    has_fallback_names: bool,
    feature: ([]u8)?,
    optional: bool,
    build_internal: BuildInternal?,
    cfg: CfgExpression?,
    version_overrides: std.ArrayList(VersionOverride),
    fn create(alloc: std.mem.Allocator, key: &[]u8): !Dependency;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn libName(): &[]u8;
    fn setVersion(_: auto, alloc: std.mem.Allocator, v: &[]u8): !void;
    fn setName(_: auto, alloc: std.mem.Allocator, n: &[]u8): !void;
    fn setFeature(_: auto, alloc: std.mem.Allocator, f: &[]u8): !void;
}

export enum MetadataErrorKind {
    MissingKey,
    NotATable,
    NestedCfg,
    NotStringOrTable,
    NotString,
    InvalidBuildInternal,
    CfgExprError,
    TomlError,
    UnexpectedVersionSetting,
    UnexpectedKey,
    MissingVersionField,
    InvalidVersionKey
}

export class MetadataError {
    kind: MetadataErrorKind,
    detail: []u8,
    fn create(alloc: std.mem.Allocator, kind: MetadataErrorKind, detail: &[]u8): !MetadataError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MetaData {
    deps: std.ArrayList(Dependency),
    fn init(): MetaData;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn getByKey(_: auto, key: &[]u8): (&mut Dependency)?;
    fn fromStr(alloc: std.mem.Allocator, toml_src: &[]u8): !MetaData;
}

export fn validateVersionKey(key: &[]u8): bool;
export fn validateVersion(version: &[]u8): bool;
export fn compareVersions(a: &[]u8, b: &[]u8): i32;
export fn versionSatisfies(actual: &[]u8, req: &[]u8): bool;
export class PcVariable {
    key: []u8,
    val: []u8,
}

export class DefineEntry {
    key: []u8,
    val: ([]u8)?,
}

export class PcFile {
    name: []u8,
    description: []u8,
    version: []u8,
    variables: std.ArrayList(PcVariable),
    libs: std.ArrayList([]u8),
    link_paths: std.ArrayList([]u8),
    frameworks: std.ArrayList([]u8),
    framework_paths: std.ArrayList([]u8),
    include_paths: std.ArrayList([]u8),
    defines: std.ArrayList(DefineEntry),
    link_args: std.ArrayList([]u8),
    c_args: std.ArrayList([]u8),
    requires: std.ArrayList([]u8),
    is_static: bool,
    fn init(alloc: std.mem.Allocator, pkg_name: &[]u8): !PcFile;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !PcFile;
    fn getVar(key: &[]u8): (&[]u8)?;
    fn setVar(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn expandVarsAlloc(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
    fn parseLibsFlags(_: auto, alloc: std.mem.Allocator, flags: &[]u8): !void;
    fn parseCflags(_: auto, alloc: std.mem.Allocator, flags: &[]u8): !void;
}

export fn parsePcContent(alloc: std.mem.Allocator, pkg_name: &[]u8, content: &[]u8, include_private: bool): !PcFile;
export class PcRegistryEntry {
    pkg_name: []u8,
    content: []u8,
}

export class PkgConfigRegistry {
    entries: std.ArrayList(PcRegistryEntry),
    dont_define_prefix_supported: bool,
    fn init(): PkgConfigRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerPc(_: auto, alloc: std.mem.Allocator, pkg_name: &[]u8, content: &[]u8): !void;
    fn probe(alloc: std.mem.Allocator, pkg_name: &[]u8, version_req: (&[]u8)?, static_link: bool): !PcFile;
    fn hasPackage(pkg_name: &[]u8): bool;
}

export enum Source {
    PkgConfig,
    EnvVariables,
    Internal
}

export enum LinkType {
    Dynamic,
    Static
}

export class LibEntry {
    name: []u8,
    link_type: LinkType,
    fn create(alloc: std.mem.Allocator, name: &[]u8, lt: LinkType): !LibEntry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class InternalLib {
    name: []u8,
    version: []u8,
    libs: std.ArrayList(LibEntry),
    link_paths: std.ArrayList([]u8),
    frameworks: std.ArrayList([]u8),
    framework_paths: std.ArrayList([]u8),
    include_paths: std.ArrayList([]u8),
    defines: std.ArrayList(DefineEntry),
    link_args: std.ArrayList([]u8),
    c_args: std.ArrayList([]u8),
    fn new(alloc: std.mem.Allocator, name: &[]u8, version: &[]u8): !InternalLib;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addLib(_: auto, alloc: std.mem.Allocator, lib_name: &[]u8, static_link: bool): !void;
    fn addIncludePath(_: auto, alloc: std.mem.Allocator, path: &[]u8): !void;
    fn addLinkPath(_: auto, alloc: std.mem.Allocator, path: &[]u8): !void;
}

export class Library {
    name: []u8,
    version: []u8,
    source: Source,
    libs: std.ArrayList(LibEntry),
    link_paths: std.ArrayList([]u8),
    frameworks: std.ArrayList([]u8),
    framework_paths: std.ArrayList([]u8),
    include_paths: std.ArrayList([]u8),
    defines: std.ArrayList(DefineEntry),
    link_args: std.ArrayList([]u8),
    c_args: std.ArrayList([]u8),
    statik: bool,
    fn new(alloc: std.mem.Allocator, name: &[]u8, version: &[]u8, source: Source): !Library;
    fn fromPcFile(alloc: std.mem.Allocator, pc: &PcFile): !Library;
    fn fromInternalLib(alloc: std.mem.Allocator, il: &InternalLib): !Library;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasLib(lib_name: &[]u8): bool;
    fn hasIncludePath(path: &[]u8): bool;
    fn getDefine(key: &[]u8): (&[]u8)??;
}

export class DependencyRecord {
    key: []u8,
    lib: Library,
}

export class Dependencies {
    records: std.ArrayList(DependencyRecord),
    cargo_metadata: []u8,
    fn init(): Dependencies;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insert(_: auto, alloc: std.mem.Allocator, key: &[]u8, lib: Library): !void;
    fn len(): usize;
    fn isEmpty(): bool;
    fn getByName(_: auto, name: &[]u8): (&mut Library)?;
    fn allIncludePaths(alloc: std.mem.Allocator): !std.ArrayList([]const u8);
    fn allLinkPaths(alloc: std.mem.Allocator): !std.ArrayList([]const u8);
    fn allFrameworkPaths(alloc: std.mem.Allocator): !std.ArrayList([]const u8);
    fn allLibs(alloc: std.mem.Allocator): !std.ArrayList([]const u8);
    fn allFrameworks(alloc: std.mem.Allocator): !std.ArrayList([]const u8);
    fn allLinkArgs(alloc: std.mem.Allocator): !std.ArrayList([]const u8);
    fn allCArgs(alloc: std.mem.Allocator): !std.ArrayList([]const u8);
}

export enum SystemDepsErrorKind {
    PkgConfig,
    BuildInternalClosureError,
    FailToRead,
    InvalidMetadata,
    MissingLib,
    BuildInternalInvalid,
    BuildInternalNoClosure,
    BuildInternalWrongVersion,
    UnsupportedCfg
}

export class SystemDepsError {
    kind: SystemDepsErrorKind,
    message: []u8,
    fn create(alloc: std.mem.Allocator, kind: SystemDepsErrorKind, msg: &[]u8): !SystemDepsError;
    fn missingLib(alloc: std.mem.Allocator, dep_name: &[]u8): !SystemDepsError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BuildInternalHook {
    dep_key: []u8,
    builder: BuildInternalFn,
}

export class ProbeResult {
    deps: Dependencies,
    skipped_optional: std.ArrayList([]u8),
    skipped_cfg: std.ArrayList([]u8),
    skipped_feature: std.ArrayList([]u8),
    fn init(): ProbeResult;
    fn deinitSkipped(_: auto, alloc: std.mem.Allocator);
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Config {
    env: EnvVariables,
    pkg_registry: PkgConfigRegistry,
    hooks: std.ArrayList(BuildInternalHook),
    cargo_toml_override: ([]u8)?,
    target_triple: []u8,
    emit_cargo_metadata: bool,
    fn new(alloc: std.mem.Allocator): !Config;
    fn newMock(alloc: std.mem.Allocator, target: &[]u8): !Config;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setCargoToml(_: auto, alloc: std.mem.Allocator, toml_content: &[]u8): !void;
    fn setEnv(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn enableFeature(_: auto, alloc: std.mem.Allocator, feature: &[]u8): !void;
    fn registerPc(_: auto, alloc: std.mem.Allocator, pkg_name: &[]u8, pc_content: &[]u8): !void;
    fn addBuildInternal(_: auto, alloc: std.mem.Allocator, dep_key: &[]u8, builder: BuildInternalFn): !void;
    fn findBuildInternalHook(dep_key: &[]u8): BuildInternalFn?;
    fn isFeatureEnabled(alloc: std.mem.Allocator, feature: &[]u8): !bool;
    fn resolveEffectiveVersion(alloc: std.mem.Allocator, dep: &Dependency): !([]u8)?;
    fn resolveBuildInternalMode(alloc: std.mem.Allocator, dep: &Dependency): !BuildInternal;
    fn probeViaEnv(alloc: std.mem.Allocator, dep: &Dependency, flags: &mut BuildFlags): !Library;
    fn probeViaPkgConfig(alloc: std.mem.Allocator, dep: &Dependency, version_req: (&[]u8)?, static_link: bool): !Library;
    fn probeFallbacks(alloc: std.mem.Allocator, dep: &Dependency, version_req: (&[]u8)?, static_link: bool, first_err: anyerror): !Library;
    fn probeViaBuildInternal(alloc: std.mem.Allocator, dep: &Dependency, version_req: (&[]u8)?): !Library;
    fn emitLibFlags(alloc: std.mem.Allocator, dep_key: &[]u8, lib: &Library, flags: &mut BuildFlags): !void;
    fn emitRerunEnvVars(alloc: std.mem.Allocator, dep_key: &[]u8, flags: &mut BuildFlags): !void;
    fn probeFull(alloc: std.mem.Allocator): !ProbeResult;
    fn probe(alloc: std.mem.Allocator): !Dependencies;
}

export class PcFixtureBuilder {
    name: []u8,
    description: []u8,
    version: []u8,
    prefix: []u8,
    libs: std.ArrayList([]u8),
    libs_private: std.ArrayList([]u8),
    cflags: std.ArrayList([]u8),
    requires: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, name: &[]u8, version: &[]u8): !PcFixtureBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setPrefix(_: auto, alloc: std.mem.Allocator, prefix: &[]u8): !void;
    fn setDescription(_: auto, alloc: std.mem.Allocator, desc: &[]u8): !void;
    fn addLibFlag(_: auto, alloc: std.mem.Allocator, flag: &[]u8): !void;
    fn addLibPrivateFlag(_: auto, alloc: std.mem.Allocator, flag: &[]u8): !void;
    fn addCflag(_: auto, alloc: std.mem.Allocator, flag: &[]u8): !void;
    fn addRequire(_: auto, alloc: std.mem.Allocator, req: &[]u8): !void;
    fn renderAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class CargoMetadataAssertion {
    raw: &[]u8,
    fn init(metadata: &[]u8): CargoMetadataAssertion;
    fn hasLine(expected: &[]u8): bool;
    fn hasLinkLib(lib_name: &[]u8): bool;
    fn hasStaticLinkLib(lib_name: &[]u8): bool;
    fn hasFrameworkLib(fw_name: &[]u8): bool;
    fn hasCfg(cfg_name: &[]u8): bool;
    fn hasCheckCfg(cfg_name: &[]u8): bool;
    fn hasInclude(path: &[]u8): bool;
    fn hasSearchNative(path: &[]u8): bool;
    fn hasRerunEnv(env_name: &[]u8): bool;
    fn lineCount(): usize;
}

export class ScenarioHarness {
    cfg: Config,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator, target: &[]u8): !ScenarioHarness;
    fn deinit(_: auto);
    fn withCargoToml(_: auto, toml: &[]u8): !void;
    fn withPc(_: auto, pkg_name: &[]u8, version: &[]u8, lib_flag: &[]u8): !void;
    fn withStaticPc(_: auto, pkg_name: &[]u8, version: &[]u8, lib_flag: &[]u8, priv_flag: &[]u8, define_flag: &[]u8): !void;
    fn runProbe(_: auto): !ProbeResult;
}

export class BinaryCheckSummary {
    total_deps: usize,
    probed_ok: usize,
    skipped_optional: usize,
    skipped_cfg: usize,
    skipped_feature: usize,
    from_pkg_config: usize,
    from_env: usize,
    from_internal: usize,
    fn fromProbeResult(res: ProbeResult): BinaryCheckSummary;
}

export fn probeWithToml(alloc: std.mem.Allocator, toml: &[]u8, target: &[]u8): !Dependencies;
export fn validateMetadataOnly(alloc: std.mem.Allocator, toml: &[]u8): !usize;
export fn checkVersionRange(actual: &[]u8, requirement: &[]u8): bool;
export fn compareVersionStrings(a: &[]u8, b: &[]u8): i32;
export fn formatEnvVarNameAlloc(alloc: std.mem.Allocator, lib_name: &[]u8, is_lib: bool): ![]u8;
export fn parseBuildInternalPolicy(raw: &[]u8): !BuildInternal;
export class TargetMatrixCase {
    triple: &[]u8,
    expect_count: usize,
    expect_skipped_cfg: usize,
}

export class TargetMatrixReport {
    total_cases: usize,
    passed_cases: usize,
    failed_cases: usize,
    fn allPassed(): bool;
}

export fn runTargetMatrix(alloc: std.mem.Allocator, toml: &[]u8, pc_names: &[]&[]u8, pc_versions: &[]&[]u8, cases: &[]TargetMatrixCase): !TargetMatrixReport;
export class DepDiagnosticItem {
    dep_key: []u8,
    lib_name: []u8,
    version: []u8,
    source_label: &[]u8,
    is_static: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ProbeDiagnosticReport {
    items: std.ArrayList(DepDiagnosticItem),
    fn fromDependencies(alloc: std.mem.Allocator, deps: Dependencies): !ProbeDiagnosticReport;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatSummaryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn isCanonicalSystemDepsEnv(name: &[]u8): bool;
export fn formatRerunDirectiveAlloc(alloc: std.mem.Allocator, env_var: EnvVariable): ![]u8;
