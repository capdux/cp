// Type definitions for CP

export error CargoTomlError { Parse, Io, Workspace, InheritedUnknownValue, WorkspaceIntegrity, InvalidUtf8, InvalidField, NotFound, Unsupported, OutOfMemory, Other }

export enum ErrorKind {
    Parse,
    Io,
    Workspace,
    InheritedUnknownValue,
    WorkspaceIntegrity,
    Other
}

export class Error {
    kind: ErrorKind,
    message: &[]u8,
    path: (&[]u8)?,
    owned_message: bool,
    owned_path: bool,
    fn parse(msg: &[]u8): Error;
    fn parseOwned(alloc: std.mem.Allocator, msg: &[]u8): !Error;
    fn io(msg: &[]u8): Error;
    fn workspace(alloc: std.mem.Allocator, msg: &[]u8, ws_path: (&[]u8)?): !Error;
    fn inheritedUnknownValue(): Error;
    fn workspaceIntegrity(msg: &[]u8): Error;
    fn other(msg: &[]u8): Error;
    fn toErrorCode(): CargoTomlError;
    fn formatTo(alloc: std.mem.Allocator): ![]u8;
    fn clone(alloc: std.mem.Allocator): !Error;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum InheritableState {
    Set,
    Inherited
}

export class Inheritable {
    state: InheritableState,
    value: T?,
    fn setVal(val: T): Inheritable<T>;
    fn inherited(): Inheritable<T>;
    fn fromOption(opt: T?): Inheritable<T>;
    fn isSet(): bool;
    fn isInherited(): bool;
    fn get(): !T;
    fn getPtr(_: auto): !&mut T;
    fn asOption(): T?;
    fn set(_: auto, val: T);
    fn inherit(_: auto, other: T);
    fn unwrap(): T;
}

export fn checkWorkspaceInheritedTable(val: TomlValue): !bool;
export fn inheritOwnedString(alloc: std.mem.Allocator, target: &mut Inheritable<[]const u8>, ws_val: (&[]u8)?): !void;
export fn maybeInheritOwnedString(alloc: std.mem.Allocator, target_opt: &mut Inheritable<[]const u8>?, ws_val: (&[]u8)?): !void;
export class StringList {
    items: std.ArrayList([]const u8),
    fn init(): StringList;
    fn len(): usize;
    fn isEmpty(): bool;
    fn slice(): &[]&[]u8;
    fn get(idx: usize): (&[]u8)?;
    fn contains(needle: &[]u8): bool;
    fn push(_: auto, alloc: std.mem.Allocator, s: &[]u8): !void;
    fn pushUnique(_: auto, alloc: std.mem.Allocator, s: &[]u8): !bool;
    fn remove(_: auto, alloc: std.mem.Allocator, needle: &[]u8): bool;
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn appendFrom(_: auto, alloc: std.mem.Allocator, other: StringList): !void;
    fn appendUniqueFrom(_: auto, alloc: std.mem.Allocator, other: StringList): !void;
    fn sortLex(_: auto);
    fn clone(alloc: std.mem.Allocator): !StringList;
    fn eql(other: StringList): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MapEntry {
    key: &[]u8,
    value: V,
}

export class OrderedMap {
    entries: std.ArrayList(MapEntry<V>),
    fn init(): OrderedMap<V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn contains(key: &[]u8): bool;
    fn get(key: &[]u8): V?;
    fn getPtr(_: auto, key: &[]u8): (&mut V)?;
    fn put(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: V): !void;
    fn clone(alloc: std.mem.Allocator): !OrderedMap<V>;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum RawValueKind {
    Null,
    String,
    Integer,
    Float,
    Boolean,
    Array,
    Table
}

export class RawValue {
    kind: RawValueKind,
    str_val: &[]u8,
    int_val: i64,
    float_val: f64,
    bool_val: bool,
    fn initNull(): RawValue;
    fn fromInt(v: i64): RawValue;
    fn fromFloat(v: f64): RawValue;
    fn fromBool(v: bool): RawValue;
    fn fromStr(alloc: std.mem.Allocator, s: &[]u8): !RawValue;
    fn fromTomlValue(alloc: std.mem.Allocator, tv: TomlValue): !RawValue;
    fn asStr(): (&[]u8)?;
    fn asInt(): i64?;
    fn asBool(): bool?;
    fn clone(alloc: std.mem.Allocator): !RawValue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum Edition {
    E2015 = 2015,
    E2018 = 2018,
    E2021 = 2021,
    E2024 = 2024
}

export enum Resolver {
    V1 = 1,
    V2 = 2,
    V3 = 3
}

export enum PublishKind {
    Flag,
    Registry
}

export class Publish {
    kind: PublishKind,
    flag: bool,
    registries: StringList,
    fn defaultVal(): Publish;
    fn fromFlag(val: bool): Publish;
    fn fromRegistries(regs: StringList): Publish;
    fn isDefault(): bool;
    fn eqlBool(b: bool): bool;
    fn clone(alloc: std.mem.Allocator): !Publish;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum OptionalFileKind {
    Flag,
    Path
}

export class OptionalFile {
    kind: OptionalFileKind,
    flag: bool,
    path: &[]u8,
    fn defaultVal(): OptionalFile;
    fn fromFlag(val: bool): OptionalFile;
    fn fromPath(alloc: std.mem.Allocator, p: &[]u8): !OptionalFile;
    fn display(): &[]u8;
    fn isDefault(): bool;
    fn asPath(): (&[]u8)?;
    fn isSome(): bool;
    fn clone(alloc: std.mem.Allocator): !OptionalFile;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum DebugSetting {
    None = 0,
    Lines = 1,
    Full = 2
}

export enum StripSetting {
    None,
    Debuginfo,
    Symbols
}

export enum LtoSetting {
    None,
    ThinLocal,
    Thin,
    Fat
}

export enum PanicStrategy {
    Unwind,
    Abort
}

export class Profile {
    opt_level: RawValue?,
    debug: DebugSetting?,
    split_debuginfo: (&[]u8)?,
    rpath: bool?,
    lto: LtoSetting?,
    debug_assertions: bool?,
    codegen_units: u16?,
    panic: (&[]u8)?,
    incremental: bool?,
    overflow_checks: bool?,
    strip: StripSetting?,
    package: RawValueMap,
    build_override: RawValue?,
    inherits: (&[]u8)?,
    fn init(): Profile;
    fn panicStrategy(): PanicStrategy?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Profiles {
    release: Profile?,
    dev: Profile?,
    test_profile: Profile?,
    bench: Profile?,
    doc: Profile?,
    custom: OrderedMap<Profile>,
    fn init(): Profiles;
    fn shouldSkipSerializing(): bool;
    fn getCustom(name: &[]u8): Profile?;
    fn putCustom(_: auto, alloc: std.mem.Allocator, name: &[]u8, prof: Profile): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum MaintenanceStatus {
    None,
    ActivelyDeveloped,
    PassivelyMaintained,
    AsIs,
    Experimental,
    LookingForMaintainer,
    Deprecated
}

export class Maintenance {
    status: MaintenanceStatus,
}

export class Badge {
    repository: &[]u8,
    branch: &[]u8,
    owned_branch: bool,
    service: (&[]u8)?,
    id: (&[]u8)?,
    project_name: (&[]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Badges {
    appveyor: Badge?,
    circle_ci: Badge?,
    gitlab: Badge?,
    travis_ci: Badge?,
    codecov: Badge?,
    coveralls: Badge?,
    is_it_maintained_issue_resolution: Badge?,
    is_it_maintained_open_issues: Badge?,
    maintenance: Maintenance,
    fn init(): Badges;
    fn shouldSkipSerializing(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum LintLevel {
    Allow,
    Warn,
    ForceWarn,
    Deny,
    Forbid
}

export class Lint {
    level: LintLevel,
    priority: i8,
    config: RawValueMap,
    fn simple(lvl: LintLevel): Lint;
    fn clone(alloc: std.mem.Allocator): !Lint;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Product {
    path: (&[]u8)?,
    name: (&[]u8)?,
    test_enabled: bool,
    doctest: bool,
    bench: bool,
    doc: bool,
    plugin: bool,
    proc_macro: bool,
    harness: bool,
    edition: Edition?,
    crate_type: StringList,
    required_features: StringList,
    fn initDefault(): Product;
    fn clone(alloc: std.mem.Allocator): !Product;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class InheritedDependencyDetail {
    features: StringList,
    optional: bool,
    workspace: bool,
    default_features: bool?,
    fn init(): InheritedDependencyDetail;
    fn clone(alloc: std.mem.Allocator): !InheritedDependencyDetail;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DependencyDetail {
    version: (&[]u8)?,
    package: (&[]u8)?,
    registry: (&[]u8)?,
    registry_index: (&[]u8)?,
    path: (&[]u8)?,
    inherited: bool,
    git: (&[]u8)?,
    branch: (&[]u8)?,
    tag: (&[]u8)?,
    rev: (&[]u8)?,
    features: StringList,
    optional: bool,
    default_features: bool,
    unstable: RawValueMap,
    fn initDefault(): DependencyDetail;
    fn clone(alloc: std.mem.Allocator): !DependencyDetail;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum DependencyKind {
    Simple,
    Inherited,
    Detailed
}

export class Dependency {
    kind: DependencyKind,
    simple_version: &[]u8,
    inherited_detail: InheritedDependencyDetail,
    detailed: DependencyDetail,
    fn fromSimple(alloc: std.mem.Allocator, ver: &[]u8): !Dependency;
    fn fromInherited(inh: InheritedDependencyDetail): Dependency;
    fn fromDetailed(det: DependencyDetail): Dependency;
    fn detail(): DependencyDetail?;
    fn tryDetailMut(_: auto, alloc: std.mem.Allocator): !&mut DependencyDetail;
    fn tryReq(): !&[]u8;
    fn req(): &[]u8;
    fn reqFeatures(): &[]&[]u8;
    fn optional(): bool;
    fn package(): (&[]u8)?;
    fn git(): (&[]u8)?;
    fn gitRev(): (&[]u8)?;
    fn isCratesIo(): !bool;
    fn clone(alloc: std.mem.Allocator): !Dependency;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn depsSetHasInherited(deps: DepsSet): bool;
export class Target {
    dependencies: DepsSet,
    dev_dependencies: DepsSet,
    build_dependencies: DepsSet,
    fn init(): Target;
    fn hasInherited(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PackageTemplate {
    authors: StringList?,
    categories: StringList?,
    description: (&[]u8)?,
    documentation: (&[]u8)?,
    edition: Edition?,
    exclude: StringList?,
    homepage: (&[]u8)?,
    include: StringList?,
    keywords: StringList?,
    license: (&[]u8)?,
    license_file: (&[]u8)?,
    publish: Publish,
    readme: OptionalFile,
    repository: (&[]u8)?,
    rust_version: (&[]u8)?,
    version: (&[]u8)?,
    fn init(): PackageTemplate;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Workspace {
    members: StringList,
    default_members: StringList,
    package: PackageTemplate?,
    exclude: StringList,
    metadata: RawValueMap?,
    resolver: Resolver?,
    dependencies: DepsSet,
    lints: LintGroups,
    fn init(): Workspace;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Package {
    name: &[]u8,
    version: Inheritable<[]const u8>,
    edition: Inheritable<Edition>,
    rust_version: Inheritable<[]const u8>?,
    build: OptionalFile?,
    workspace: (&[]u8)?,
    authors: Inheritable<StringList>,
    links: (&[]u8)?,
    description: Inheritable<[]const u8>?,
    homepage: Inheritable<[]const u8>?,
    documentation: Inheritable<[]const u8>?,
    readme: Inheritable<OptionalFile>,
    keywords: Inheritable<StringList>,
    categories: Inheritable<StringList>,
    exclude: Inheritable<StringList>,
    include: Inheritable<StringList>,
    license: Inheritable<[]const u8>?,
    license_file: Inheritable<[]const u8>?,
    repository: Inheritable<[]const u8>?,
    default_run: (&[]u8)?,
    autolib: bool,
    autobins: bool,
    autoexamples: bool,
    autotests: bool,
    autobenches: bool,
    publish: Inheritable<Publish>,
    resolver: Resolver?,
    metadata: RawValueMap?,
    fn init(alloc: std.mem.Allocator, pkg_name: &[]u8, pkg_version: &[]u8): !Package;
    fn getName(): &[]u8;
    fn getVersion(): !&[]u8;
    fn getEdition(): !Edition;
    fn getAuthors(): !&[]&[]u8;
    fn getCategories(): !&[]&[]u8;
    fn getKeywords(): !&[]&[]u8;
    fn getExclude(): !&[]&[]u8;
    fn getInclude(): !&[]&[]u8;
    fn getDescription(): !(&[]u8)?;
    fn getDocumentation(): !(&[]u8)?;
    fn getHomepage(): !(&[]u8)?;
    fn getLicense(): !(&[]u8)?;
    fn getLicenseFile(): !(&[]u8)?;
    fn getRepository(): !(&[]u8)?;
    fn getRustVersion(): !(&[]u8)?;
    fn getPublish(): !Publish;
    fn getReadme(): !OptionalFile;
    fn getLinks(): (&[]u8)?;
    fn needsWorkspaceInheritance(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Manifest {
    package: Package?,
    workspace: Workspace?,
    dependencies: DepsSet,
    dev_dependencies: DepsSet,
    build_dependencies: DepsSet,
    target: TargetDepsSet,
    features: FeatureSet,
    replace: DepsSet,
    patch: PatchSet,
    lib: Product?,
    profile: Profiles,
    badges: Badges,
    bin: std.ArrayList(Product),
    bench: std.ArrayList(Product),
    test_products: std.ArrayList(Product),
    example: std.ArrayList(Product),
    lints: Inheritable<LintGroups>,
    fn init(): Manifest;
    fn needsWorkspaceInheritance(): bool;
    fn anyDepInherited(): bool;
    fn getPackage(): Package;
    fn getLints(): !LintGroups;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn trimRelPath(p: &[]u8): &[]u8;
export fn joinPath(alloc: std.mem.Allocator, base: &[]u8, rel: &[]u8): ![]u8;
export fn parentPath(p: &[]u8): (&[]u8)?;
export fn fileNameOf(p: &[]u8): (&[]u8)?;
export class WorkspaceRawResult {
    content: []u8,
    base_path: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FileNameSet {
    names: StringList,
    fn init(): FileNameSet;
    fn len(): usize;
    fn isEmpty(): bool;
    fn slice(): &[]&[]u8;
    fn insert(_: auto, alloc: std.mem.Allocator, name: &[]u8): !void;
    fn contains(name: &[]u8): bool;
    fn get(name: &[]u8): (&[]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FsFilesystem {
    root_path: &[]u8,
    fn init(root: &[]u8): FsFilesystem;
    fn fileNamesIn(alloc: std.mem.Allocator, rel_path: &[]u8): !FileNameSet;
    fn readFile(alloc: std.mem.Allocator, file_path: &[]u8): ![]u8;
    fn readRootWorkspaceRaw(alloc: std.mem.Allocator, rel_path_hint: (&[]u8)?): !WorkspaceRawResult;
}

export class MemoryFileEntry {
    path: &[]u8,
    content: &[]u8,
}

export class MemoryFilesystem {
    files: std.ArrayList(MemoryFileEntry),
    workspace_toml: (&[]u8)?,
    workspace_base_path: &[]u8,
    fn init(): MemoryFilesystem;
    fn addFile(_: auto, alloc: std.mem.Allocator, rel_path: &[]u8, content: &[]u8): !void;
    fn addEmptyFile(_: auto, alloc: std.mem.Allocator, rel_path: &[]u8): !void;
    fn setRootWorkspace(_: auto, alloc: std.mem.Allocator, base_path: &[]u8, content: &[]u8): !void;
    fn fileNamesIn(alloc: std.mem.Allocator, rel_path: &[]u8): !FileNameSet;
    fn readRootWorkspaceRaw(alloc: std.mem.Allocator, rel_path_hint: (&[]u8)?): !WorkspaceRawResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum AbstractFilesystemKind {
    Os,
    Memory
}

export class AbstractFilesystem {
    kind: AbstractFilesystemKind,
    os_fs: FsFilesystem,
    mem_fs: (&MemoryFilesystem)?,
    fn fromOs(fs: FsFilesystem): AbstractFilesystem;
    fn fromMemory(fs: &MemoryFilesystem): AbstractFilesystem;
    fn fileNamesIn(alloc: std.mem.Allocator, rel_path: &[]u8): !FileNameSet;
    fn readRootWorkspaceRaw(alloc: std.mem.Allocator, rel_path_hint: (&[]u8)?): !WorkspaceRawResult;
}

export fn parseManifest(alloc: std.mem.Allocator, content: &[]u8): !Manifest;
export fn fromStr(alloc: std.mem.Allocator, content: &[]u8): !Manifest;
export fn fromSlice(alloc: std.mem.Allocator, bytes: &[]u8): !Manifest;
export fn fromPath(alloc: std.mem.Allocator, cargo_toml_path: &[]u8): !Manifest;
export fn fromPathWithMetadata(alloc: std.mem.Allocator, cargo_toml_path: &[]u8): !Manifest;
export fn inheritWorkspace(alloc: std.mem.Allocator, manifest: &mut Manifest, ws_opt: Workspace?, workspace_base_path_in: &[]u8): !void;
export fn completeFromAbstractFilesystem(alloc: std.mem.Allocator, manifest: &mut Manifest, fs: AbstractFilesystem, ws_manifest_opt: (&Manifest)?, ws_path_opt: (&[]u8)?): !void;
export fn completeFromPath(alloc: std.mem.Allocator, manifest: &mut Manifest, cargo_toml_path: &[]u8): !void;
export fn completeFromPathAndWorkspace(alloc: std.mem.Allocator, manifest: &mut Manifest, cargo_toml_path: &[]u8, ws_manifest_opt: (&Manifest)?, ws_path_opt: (&[]u8)?): !void;
export enum DepKind {
    Normal = 0,
    Build = 1,
    Dev = 2
}

export class TargetKey {
    kind: DepKind,
    target: (&[]u8)?,
    fn eql(other: TargetKey): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DepFeature {
    dep_key: &[]u8,
    feature_name: (&[]u8)?,
    is_conditional: bool,
    is_dep_only: bool,
    fn parseToken(action: &[]u8): DepFeature;
}

export class DepAction {
    dep_key: &[]u8,
    is_conditional: bool,
    is_dep_only: bool,
    dep_features: StringList,
    fn init(alloc: std.mem.Allocator, key: &[]u8, is_cond: bool, is_dep: bool): !DepAction;
    fn clone(alloc: std.mem.Allocator): !DepAction;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EnabledDepRecord {
    dep_key: &[]u8,
    by_feature: &[]u8,
    action: DepAction,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RecursiveEnables {
    features: StringList,
    deps: std.ArrayList(EnabledDepRecord),
    fn init(): RecursiveEnables;
    fn containsFeature(key: &[]u8): bool;
    fn containsDep(dep_key: &[]u8): bool;
    fn getDepEnabler(dep_key: &[]u8): (&[]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Feature {
    key: &[]u8,
    enables_deps: std.ArrayList(DepAction),
    enables_features: StringList,
    enabled_by: StringList,
    required_by_bins: StringList,
    explicit: bool,
    fn init(alloc: std.mem.Allocator, feature_key: &[]u8, is_explicit: bool): !Feature;
    fn isUserFacing(): bool;
    fn isReferenced(): bool;
    fn getDepAction(dep_key: &[]u8): DepAction?;
    fn getDepActionPtr(_: auto, dep_key: &[]u8): (&mut DepAction)?;
    fn mergeDepAction(_: auto, alloc: std.mem.Allocator, dep_key: &[]u8, is_cond: bool, is_dep: bool, dep_feat: (&[]u8)?): !void;
    fn sortInternal(_: auto);
    fn enablesRecursive(alloc: std.mem.Allocator, all_features: &[]Feature): !RecursiveEnables;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FeatureDepTarget {
    target_key: TargetKey,
    dep: Dependency,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FeatureDependency {
    key: &[]u8,
    crate_name: &[]u8,
    targets: std.ArrayList(FeatureDepTarget),
    fn dep(): Dependency;
    fn kind(): DepKind;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HiddenFeatureRedirect {
    hidden_key: &[]u8,
    replacements: StringList,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ResolvedFeatures {
    features: std.ArrayList(Feature),
    dependencies: std.ArrayList(FeatureDependency),
    removed_hidden_features: bool,
    hidden_features: std.ArrayList(HiddenFeatureRedirect),
    fn init(): ResolvedFeatures;
    fn featureCount(): usize;
    fn dependencyCount(): usize;
    fn getFeature(key: &[]u8): Feature?;
    fn containsFeature(key: &[]u8): bool;
    fn getDependency(key: &[]u8): FeatureDependency?;
    fn containsDependency(key: &[]u8): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FeatureResolver {
    keep_hidden: bool,
    fn init(): FeatureResolver;
    fn initKeepHidden(): FeatureResolver;
    fn parse(alloc: std.mem.Allocator, manifest: Manifest): !ResolvedFeatures;
}

