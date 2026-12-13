// Type definitions for CP

export class TinyStr {
    buf: [32]u8,
    len: usize,
    fn from(s: &[]u8): TinyStr;
    fn set(_: auto, s: &[]u8);
    fn append(_: auto, s: &[]u8);
    fn appendByte(_: auto, ch: u8);
    fn clear(_: auto);
    fn slice(): &[]u8;
    fn isEmpty(): bool;
    fn eql(other: &[]u8): bool;
    fn startsWith(prefix: &[]u8): bool;
    fn endsWith(suffix: &[]u8): bool;
    fn contains(needle: &[]u8): bool;
}

export class SmallStr {
    buf: [64]u8,
    len: usize,
    fn from(s: &[]u8): SmallStr;
    fn set(_: auto, s: &[]u8);
    fn append(_: auto, s: &[]u8);
    fn appendByte(_: auto, ch: u8);
    fn appendU64(_: auto, val: u64);
    fn clear(_: auto);
    fn slice(): &[]u8;
    fn isEmpty(): bool;
    fn eql(other: &[]u8): bool;
    fn startsWith(prefix: &[]u8): bool;
    fn endsWith(suffix: &[]u8): bool;
    fn contains(needle: &[]u8): bool;
}

export class MedStr {
    buf: [160]u8,
    len: usize,
    fn from(s: &[]u8): MedStr;
    fn set(_: auto, s: &[]u8);
    fn append(_: auto, s: &[]u8);
    fn appendByte(_: auto, ch: u8);
    fn appendU64(_: auto, val: u64);
    fn clear(_: auto);
    fn slice(): &[]u8;
    fn isEmpty(): bool;
    fn eql(other: &[]u8): bool;
    fn startsWith(prefix: &[]u8): bool;
    fn endsWith(suffix: &[]u8): bool;
    fn contains(needle: &[]u8): bool;
}

export class LongStr {
    buf: [384]u8,
    len: usize,
    fn from(s: &[]u8): LongStr;
    fn set(_: auto, s: &[]u8);
    fn append(_: auto, s: &[]u8);
    fn appendByte(_: auto, ch: u8);
    fn appendU64(_: auto, val: u64);
    fn appendI64(_: auto, val: i64);
    fn clear(_: auto);
    fn slice(): &[]u8;
    fn isEmpty(): bool;
    fn eql(other: &[]u8): bool;
    fn startsWith(prefix: &[]u8): bool;
    fn endsWith(suffix: &[]u8): bool;
    fn contains(needle: &[]u8): bool;
}

export class PathStr {
    buf: [512]u8,
    len: usize,
    fn from(s: &[]u8): PathStr;
    fn set(_: auto, s: &[]u8);
    fn append(_: auto, s: &[]u8);
    fn appendByte(_: auto, ch: u8);
    fn clear(_: auto);
    fn slice(): &[]u8;
    fn isEmpty(): bool;
    fn eql(other: &[]u8): bool;
    fn startsWith(prefix: &[]u8): bool;
    fn endsWith(suffix: &[]u8): bool;
    fn contains(needle: &[]u8): bool;
}

export class HugeStr {
    buf: [1536]u8,
    len: usize,
    fn from(s: &[]u8): HugeStr;
    fn set(_: auto, s: &[]u8);
    fn append(_: auto, s: &[]u8);
    fn appendByte(_: auto, ch: u8);
    fn appendU64(_: auto, val: u64);
    fn appendI64(_: auto, val: i64);
    fn clear(_: auto);
    fn slice(): &[]u8;
    fn isEmpty(): bool;
    fn eql(other: &[]u8): bool;
    fn startsWith(prefix: &[]u8): bool;
    fn endsWith(suffix: &[]u8): bool;
    fn contains(needle: &[]u8): bool;
}

export enum LogLevel {
    silent,
    err,
    warn,
    notice,
    http,
    info,
    verbose,
    silly
}

export fn parseLogLevel(s: &[]u8): LogLevel;
export fn logLevelName(lvl: LogLevel): &[]u8;
export fn logLevelRank(lvl: LogLevel): u8;
export fn shouldLog(configured: LogLevel, message_level: LogLevel): bool;
export enum DepType {
    prod,
    dev,
    optional,
    peer,
    peer_optional,
    bundled,
    workspace
}

export fn depTypeName(dt: DepType): &[]u8;
export fn depTypeManifestField(dt: DepType): &[]u8;
export fn parseDepType(s: &[]u8): DepType;
export enum SpecType {
    git,
    tag,
    version,
    range,
    file,
    directory,
    remote,
    alias,
    unknown
}

export fn specTypeName(st: SpecType): &[]u8;
export enum Severity {
    info,
    low,
    moderate,
    high,
    critical,
    none
}

export fn severityName(sev: Severity): &[]u8;
export fn parseSeverityName(s: &[]u8): Severity;
export enum LifecycleStage {
    preinstall,
    install,
    postinstall,
    prepublish,
    preprepare,
    prepare,
    postprepare,
    prepublishOnly,
    prepack,
    postpack,
    publish,
    postpublish,
    preversion,
    version,
    postversion,
    pretest,
    test_stage,
    posttest,
    prestart,
    start,
    poststart,
    prestop,
    stop,
    poststop,
    prerestart,
    restart,
    postrestart,
    dependencies,
    custom
}

export fn lifecycleStageName(stage: LifecycleStage): &[]u8;
export fn parseLifecycleStage(s: &[]u8): LifecycleStage;
export enum AccessLevel {
    public_access,
    restricted
}

export fn accessLevelName(a: AccessLevel): &[]u8;
export fn parseAccessLevel(s: &[]u8): AccessLevel;
export enum AllowScriptsMode {
    allow_all,
    ignore_all,
    strict_allowlist
}

export fn allowScriptsModeName(m: AllowScriptsMode): &[]u8;
export enum OutputFormat {
    human,
    json,
    parseable,
    long_format
}

export class DepEntry {
    name: MedStr,
    spec: MedStr,
    dep_type: DepType,
    optional_peer: bool,
}

export class ScriptEntry {
    name: SmallStr,
    command: LongStr,
}

export class BinEntry {
    name: SmallStr,
    path: MedStr,
}

export class PersonInfo {
    name: SmallStr,
    email: MedStr,
    url: MedStr,
    fn isEmpty(): bool;
    fn format(out: &mut LongStr);
}

export class RepositoryInfo {
    repo_type: TinyStr,
    url: LongStr,
    directory: MedStr,
    fn isEmpty(): bool;
}

export class FundingInfo {
    funding_type: TinyStr,
    url: LongStr,
    fn isEmpty(): bool;
}

export class EngineEntry {
    runtime: TinyStr,
    range: SmallStr,
}

export class DistInfo {
    shasum: SmallStr,
    tarball: LongStr,
    integrity: MedStr,
    file_count: u32,
    unpacked_size: u64,
    signature_keyid: SmallStr,
    signature_sig: LongStr,
    has_attestations: bool,
}

export class PublishConfig {
    registry: LongStr,
    tag: SmallStr,
    access: AccessLevel,
    provenance: bool,
    directory: MedStr,
}

export class PackageManifest {
    name: MedStr,
    version: SmallStr,
    description: LongStr,
    main: MedStr,
    module_type: TinyStr,
    license: SmallStr,
    homepage: LongStr,
    bugs_url: LongStr,
    bugs_email: MedStr,
    author: PersonInfo,
    repository: RepositoryInfo,
    funding: FundingInfo,
    publish_config: PublishConfig,
    dist: DistInfo,
    is_private: bool,
    deprecated: LongStr,
    package_manager: SmallStr,
    deps: [MAX_DEP_ENTRIES]DepEntry,
    dep_count: usize,
    scripts: [MAX_SCRIPT_ENTRIES]ScriptEntry,
    script_count: usize,
    bins: [MAX_BIN_ENTRIES]BinEntry,
    bin_count: usize,
    workspaces: [MAX_WORKSPACE_PATTERNS]MedStr,
    workspace_count: usize,
    keywords: [MAX_KEYWORDS]SmallStr,
    keyword_count: usize,
    files: [MAX_FILES_ENTRIES]MedStr,
    file_count: usize,
    engines: [MAX_ENGINE_ENTRIES]EngineEntry,
    engine_count: usize,
    os_list: [MAX_OS_CPU_ENTRIES]TinyStr,
    os_count: usize,
    cpu_list: [MAX_OS_CPU_ENTRIES]TinyStr,
    cpu_count: usize,
    fn init(name: &[]u8, ver: &[]u8): PackageManifest;
    fn addDep(_: auto, name: &[]u8, spec: &[]u8, dep_type: DepType): bool;
    fn removeDep(_: auto, name: &[]u8): bool;
    fn findDep(name: &[]u8): DepEntry?;
    fn countDepsByType(dep_type: DepType): usize;
    fn addScript(_: auto, name: &[]u8, cmd: &[]u8): bool;
    fn getScript(name: &[]u8): (&[]u8)?;
    fn hasScript(name: &[]u8): bool;
    fn addBin(_: auto, name: &[]u8, path: &[]u8): bool;
    fn addWorkspace(_: auto, pattern: &[]u8): bool;
    fn addKeyword(_: auto, kw: &[]u8): bool;
    fn addFilePattern(_: auto, pat: &[]u8): bool;
    fn addEngine(_: auto, runtime: &[]u8, range: &[]u8): bool;
    fn addOs(_: auto, os_name: &[]u8): bool;
    fn addCpu(_: auto, cpu_name: &[]u8): bool;
    fn pkgid(out: &mut LongStr);
    fn hasInstallScripts(): bool;
    fn isScoped(): bool;
    fn scopeName(): &[]u8;
    fn unscopedName(): &[]u8;
}

export class CommandContext {
    command: SmallStr,
    args: [MAX_CMD_ARGS]MedStr,
    arg_count: usize,
    prefix: PathStr,
    local_prefix: PathStr,
    global_prefix: PathStr,
    cache_dir: PathStr,
    registry: LongStr,
    log_level: LogLevel,
    output_format: OutputFormat,
    dry_run: bool,
    force: bool,
    global_mode: bool,
    workspaces_enabled: bool,
    include_workspace_root: bool,
    ignore_scripts: bool,
    offline: bool,
    prefer_offline: bool,
    package_lock_only: bool,
    audit_enabled: bool,
    fund_enabled: bool,
    save_dev: bool,
    save_optional: bool,
    save_peer: bool,
    save_exact: bool,
    save_bundle: bool,
    no_save: bool,
    otp: TinyStr,
    tag: SmallStr,
    access: AccessLevel,
    depth: i32,
    allow_scripts_mode: AllowScriptsMode,
    fn init(cmd: &[]u8): CommandContext;
    fn addArg(_: auto, arg: &[]u8): bool;
    fn getArg(idx: usize): &[]u8;
}

export class CommandResult {
    exit_code: i32,
    ok: bool,
    command: SmallStr,
    summary: LongStr,
    output: HugeStr,
    error_code: TinyStr,
    error_message: LongStr,
    elapsed_ms: u64,
    changed_count: usize,
    added_count: usize,
    removed_count: usize,
    audited_count: usize,
    warning_count: usize,
    fn success(cmd: &[]u8, summary: &[]u8): CommandResult;
    fn failure(cmd: &[]u8, code: &[]u8, msg: &[]u8, exit_code: i32): CommandResult;
    fn appendLine(_: auto, line: &[]u8);
}

export fn asciiLower(c: u8): u8;
export fn asciiUpper(c: u8): u8;
export fn isAsciiDigit(c: u8): bool;
export fn isAsciiAlpha(c: u8): bool;
export fn isAsciiAlnum(c: u8): bool;
export fn isAsciiSpace(c: u8): bool;
export fn trimAscii(s: &[]u8): &[]u8;
export fn eqlIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn startsWithIgnoreCase(s: &[]u8, prefix: &[]u8): bool;
export fn indexOfIgnoreCase(haystack: &[]u8, needle: &[]u8): usize?;
export fn parseU64Simple(s: &[]u8, default_val: u64): u64;
export fn parseI32Simple(s: &[]u8, default_val: i32): i32;
export fn parseBoolSimple(s: &[]u8, default_val: bool): bool;
export enum NpmErrorCode {
    ERESOLVE,
    ENOLOCK,
    ENOAUDIT,
    ECONNREFUSED,
    EACCES,
    EPERM,
    EALLOWGIT,
    EALLOWREMOTE,
    ENOGIT,
    EJSONPARSE,
    EOTP,
    E401,
    E403,
    E404,
    E409,
    E422,
    E429,
    E500,
    EPUBLISHCONFLICT,
    EISGIT,
    EBADDEVENGINES,
    EBADPLATFORM,
    EBADENGINE,
    EFILESYSTEM,
    EINTEGRITY,
    ENOTEMPTY,
    ENOENT,
    EEXIST,
    ECYCLE,
    EMISSINGARG,
    EUSAGE,
    EINVALIDTAGNAME,
    EINVALIDPACKAGENAME,
    ENEEDAUTH,
    ENOPACKAGEJSON,
    EWORKSPACES,
    EALLOWSCRIPTS,
    EPATCH,
    ESBOM,
    EQUERY,
    ETIMEOUT,
    EUNKNOWN
}

export fn errorCodeStr(code: NpmErrorCode): &[]u8;
export fn parseErrorCode(s: &[]u8): NpmErrorCode;
export fn httpStatusToErrorCode(status: u16): NpmErrorCode;
export class NpmError {
    code: NpmErrorCode,
    command: SmallStr,
    message: LongStr,
    pkgid: MedStr,
    path: PathStr,
    syscall: TinyStr,
    errno_val: i32,
    http_status: u16,
    auth_scheme: TinyStr,
    auth_url: LongStr,
    done_url: LongStr,
    required_os: SmallStr,
    current_os: SmallStr,
    required_cpu: SmallStr,
    current_cpu: SmallStr,
    required_node: SmallStr,
    current_node: SmallStr,
    required_npm: SmallStr,
    current_npm: SmallStr,
    exit_code: i32,
    fn init(code: NpmErrorCode, message: &[]u8): NpmError;
    fn forCommand(code: NpmErrorCode, cmd: &[]u8, message: &[]u8): NpmError;
}

export class EresolveConflict {
    current_pkg: MedStr,
    current_version: SmallStr,
    peer_name: MedStr,
    peer_range: SmallStr,
    upstream_pkg: MedStr,
    upstream_version: SmallStr,
    edge_type: TinyStr,
    strict_peer_deps: bool,
}

export class ErrorReport {
    code: TinyStr,
    summary: LongStr,
    detail: HugeStr,
    suggestion: LongStr,
    report_file: SmallStr,
    exit_code: i32,
}

export fn exitCodeForError(code: NpmErrorCode, explicit_errno: i32): i32;
export fn redactSensitive(input: &[]u8, out: &mut HugeStr);
export fn isConflictJson(content: &[]u8): bool;
export fn explainEresolve(conflict: EresolveConflict, out: &mut HugeStr);
export fn formatErrorMessage(err: NpmError, cache_dir: &[]u8): ErrorReport;
export fn renderErrorReport(rep: ErrorReport, out: &mut HugeStr);
export enum ReleaseType {
    major,
    minor,
    patch,
    premajor,
    preminor,
    prepatch,
    prerelease
}

export fn parseReleaseType(s: &[]u8): ReleaseType?;
export class PrereleaseId {
    is_numeric: bool,
    num: u64,
    text: TinyStr,
}

export class SemVer {
    major: u64,
    minor: u64,
    patch: u64,
    prerelease: [MAX_PRERELEASE_IDS]PrereleaseId,
    prerelease_len: usize,
    build: SmallStr,
    valid: bool,
    fn make(maj: u64, min: u64, pat: u64): SemVer;
    fn hasPrerelease(): bool;
    fn format(out: &mut SmallStr);
}

export fn parseSemVer(raw: &[]u8): SemVer?;
export fn isValidSemVer(raw: &[]u8): bool;
export fn coerceSemVer(raw: &[]u8): SemVer?;
export fn compareSemVer(a: SemVer, b: SemVer): i8;
export fn compareSemVerStr(a_str: &[]u8, b_str: &[]u8): i8;
export fn incSemVer(v: SemVer, release: ReleaseType, preid: &[]u8): SemVer;
export fn diffSemVer(a: SemVer, b: SemVer): (&[]u8)?;
export enum ComparatorOp {
    any,
    eq,
    lt,
    lte,
    gt,
    gte
}

export class Comparator {
    op: ComparatorOp,
    version: SemVer,
    fn testVersion(v: SemVer): bool;
}

export class ComparatorSet {
    items: [MAX_COMPARATORS_PER_SET]Comparator,
    len: usize,
    fn add(_: auto, comp: Comparator): bool;
    fn matches(v: SemVer, include_prerelease: bool): bool;
}

export class SemVerRange {
    sets: [MAX_COMPARATOR_SETS]ComparatorSet,
    set_len: usize,
    valid: bool,
    fn matches(v: SemVer, include_prerelease: bool): bool;
}

export fn parseRange(raw: &[]u8): SemVerRange?;
export fn satisfies(version_str: &[]u8, range_str: &[]u8): bool;
export fn satisfiesWithPre(version_str: &[]u8, range_str: &[]u8, include_pre: bool): bool;
export fn isValidRange(range_str: &[]u8): bool;
export fn maxSatisfying(versions: &[]&[]u8, range_str: &[]u8): (&[]u8)?;
export fn minSatisfying(versions: &[]&[]u8, range_str: &[]u8): (&[]u8)?;
export fn minVersion(range_str: &[]u8): SemVer?;
export fn rangesIntersect(range_a: &[]u8, range_b: &[]u8): bool;
export fn isNodeBuiltin(name: &[]u8): bool;
export class NameValidationResult {
    valid_for_new_packages: bool,
    valid_for_old_packages: bool,
    error_count: usize,
    warning_count: usize,
    errors: [8]MedStr,
    warnings: [8]MedStr,
    fn addError(_: auto, msg: &[]u8);
    fn addWarning(_: auto, msg: &[]u8);
}

export fn validatePackageName(name: &[]u8): NameValidationResult;
export fn isValidPackageName(name: &[]u8): bool;
export fn isValidTagName(tag: &[]u8): bool;
export class ScopedName {
    scope: SmallStr,
    pkg: MedStr,
    is_scoped: bool,
}

export fn parseScopedName(name: &[]u8): ScopedName;
export enum GitHostKind {
    none,
    github,
    gitlab,
    bitbucket,
    gist,
    generic_git
}

export fn gitHostName(k: GitHostKind): &[]u8;
export class GitHostInfo {
    host: GitHostKind,
    user: SmallStr,
    project: SmallStr,
    committish: SmallStr,
    raw_url: LongStr,
    valid: bool,
    fn httpsUrl(out: &mut LongStr);
}

export fn parseGitHost(raw: &[]u8): GitHostInfo?;
export class PackageSpec {
    raw: LongStr,
    name: MedStr,
    scope: SmallStr,
    escaped_name: MedStr,
    raw_spec: LongStr,
    fetch_spec: LongStr,
    save_spec: LongStr,
    spec_type: SpecType,
    registry: bool,
    is_alias: bool,
    alias_target_name: MedStr,
    alias_target_spec: SmallStr,
    git_committish: SmallStr,
    git_host: GitHostKind,
    valid: bool,
}

export fn parsePackageSpec(arg: &[]u8): PackageSpec;
export fn parsePackageNameAndSpec(name: &[]u8, spec: &[]u8): PackageSpec;
export fn toPurl(name: &[]u8, version: &[]u8, out: &mut LongStr);
export fn formatPackageSpec(spec: PackageSpec, out: &mut LongStr);
export enum ConfigValueType {
    string_type,
    bool_type,
    number_type,
    path_type,
    url_type,
    list_type
}

export enum ConfigLocation {
    default_loc,
    builtin_loc,
    global_loc,
    user_loc,
    project_loc,
    env_loc,
    cli_loc
}

export fn configLocationName(loc: ConfigLocation): &[]u8;
export fn configLocationPriority(loc: ConfigLocation): u8;
export class ConfigDef {
    key: &[]u8,
    default_val: &[]u8,
    val_type: ConfigValueType,
    shorthand: u8,
    sensitive: bool,
    description: &[]u8,
}

export fn findConfigDef(key: &[]u8): ConfigDef?;
export fn lookupShorthand(ch: u8): (&[]u8)?;
export fn isSensitiveConfigKey(key: &[]u8): bool;
export class ConfigEntry {
    key: MedStr,
    value: LongStr,
    location: ConfigLocation,
}

export class NpmConfig {
    entries: [MAX_CONFIG_ENTRIES]ConfigEntry,
    count: usize,
    fn init(): NpmConfig;
    fn setWithLocation(_: auto, key: &[]u8, val: &[]u8, loc: ConfigLocation): bool;
    fn set(_: auto, key: &[]u8, val: &[]u8): bool;
    fn delete(_: auto, key: &[]u8): bool;
    fn get(key: &[]u8): (&[]u8)?;
    fn getOrDefault(key: &[]u8, fallback: &[]u8): &[]u8;
    fn getBool(key: &[]u8): bool;
    fn getInt(key: &[]u8, fallback: i32): i32;
    fn getU64(key: &[]u8, fallback: u64): u64;
    fn getLogLevel(): LogLevel;
    fn getRegistryForScope(scope: &[]u8): &[]u8;
    fn getAuthTokenForRegistry(registry_url: &[]u8): (&[]u8)?;
}

export fn parseNpmrc(content: &[]u8, loc: ConfigLocation, cfg: &mut NpmConfig): usize;
export fn serializeNpmrc(cfg: NpmConfig, show_secrets: bool, out: &mut HugeStr);
export fn applyNpmConfigEnv(env_name: &[]u8, env_val: &[]u8, cfg: &mut NpmConfig): bool;
export class ParsedCliArgs {
    positionals: [MAX_POSITIONAL_ARGS]MedStr,
    positional_count: usize,
    extra_args: [MAX_POSITIONAL_ARGS]MedStr,
    extra_count: usize,
    workspaces: [16]SmallStr,
    workspace_count: usize,
    omits: [8]TinyStr,
    omit_count: usize,
    flag_count: usize,
}

export fn parseCliFlags(argv: &[]&[]u8, cfg: &mut NpmConfig): ParsedCliArgs;
export enum HashAlgo {
    sha1,
    sha256,
    sha384,
    sha512,
    unknown
}

export fn hashAlgoName(algo: HashAlgo): &[]u8;
export fn parseHashAlgo(s: &[]u8): HashAlgo;
export class SriHash {
    algo: HashAlgo,
    digest: MedStr,
    valid: bool,
    fn format(out: &mut MedStr);
}

export fn parseSri(raw: &[]u8): SriHash;
export fn isValidSri(raw: &[]u8): bool;
export fn computeSha512Sri(data: &[]u8, out: &mut MedStr);
export fn computeSha1Hex(data: &[]u8, out: &mut SmallStr);
export fn normalizeRegistryUrl(raw: &[]u8, out: &mut LongStr);
export fn buildPackageUrl(registry: &[]u8, pkg_name: &[]u8, out: &mut LongStr);
export fn buildTarballUrl(registry: &[]u8, pkg_name: &[]u8, version: &[]u8, out: &mut LongStr);
export fn buildDistTagUrl(registry: &[]u8, pkg_name: &[]u8, out: &mut LongStr);
export fn buildSearchUrl(registry: &[]u8, query_text: &[]u8, size: u32, offset: u32, out: &mut LongStr);
export fn buildAuditBulkUrl(registry: &[]u8, out: &mut LongStr);
export fn buildAuditQuickUrl(registry: &[]u8, out: &mut LongStr);
export fn buildPingUrl(registry: &[]u8, out: &mut LongStr);
export fn buildWhoamiUrl(registry: &[]u8, out: &mut LongStr);
export fn buildTokensUrl(registry: &[]u8, out: &mut LongStr);
export fn buildOrgUsersUrl(registry: &[]u8, org: &[]u8, out: &mut LongStr);
export enum AuthMethod {
    none,
    bearer_token,
    basic_auth,
    legacy_auth
}

export class RegistryAuth {
    method: AuthMethod,
    token: MedStr,
    username: SmallStr,
    otp: TinyStr,
    always_auth: bool,
}

export fn resolveRegistryAuth(cfg: NpmConfig, registry: &[]u8): RegistryAuth;
export fn buildAuthHeader(auth: RegistryAuth, out: &mut LongStr): bool;
export fn computeCacheKey(method: &[]u8, url: &[]u8, out: &mut LongStr);
export class DistTagEntry {
    tag: SmallStr,
    version: SmallStr,
}

export class PackumentVersion {
    version: SmallStr,
    dist: DistInfo,
    deprecated: LongStr,
    published_at: SmallStr,
    has_install_script: bool,
}

export class Packument {
    name: MedStr,
    description: LongStr,
    license: SmallStr,
    homepage: LongStr,
    versions: [MAX_PACKUMENT_VERSIONS]PackumentVersion,
    version_count: usize,
    dist_tags: [MAX_DIST_TAGS]DistTagEntry,
    dist_tag_count: usize,
    maintainers: [MAX_MAINTAINERS]SmallStr,
    maintainer_count: usize,
    fn init(name: &[]u8): Packument;
    fn addVersion(_: auto, ver: &[]u8, tarball: &[]u8, integrity: &[]u8): bool;
    fn setDistTag(_: auto, tag: &[]u8, ver: &[]u8): bool;
    fn getDistTag(tag: &[]u8): (&[]u8)?;
    fn removeDistTag(_: auto, tag: &[]u8): bool;
    fn addMaintainer(_: auto, user: &[]u8): bool;
    fn selectVersion(spec: &[]u8): PackumentVersion?;
}

export class SearchResultObject {
    name: MedStr,
    version: SmallStr,
    description: LongStr,
    author: SmallStr,
    date: SmallStr,
    score_final: f64,
    score_quality: f64,
    score_popularity: f64,
    score_maintenance: f64,
}

export class TokenInfo {
    key: SmallStr,
    token_prefix: TinyStr,
    readonly: bool,
    automation: bool,
    cidr_whitelist: MedStr,
    created: SmallStr,
}

export class ProfileInfo {
    name: SmallStr,
    email: MedStr,
    fullname: SmallStr,
    homepage: LongStr,
    github: SmallStr,
    tfa_mode: TinyStr,
    email_verified: bool,
}

export class OidcProvenance {
    issuer: LongStr,
    subject: LongStr,
    repository: MedStr,
    workflow: MedStr,
    verified: bool,
}

export fn isTrustedOidcIssuer(issuer: &[]u8): bool;
export enum InstallStrategy {
    hoisted,
    nested,
    shallow,
    linked
}

export fn parseInstallStrategy(s: &[]u8): InstallStrategy;
export fn installStrategyName(st: InstallStrategy): &[]u8;
export enum EdgeValidity {
    valid,
    missing,
    invalid_version,
    peer_conflict,
    extraneous
}

export fn edgeValidityName(v: EdgeValidity): &[]u8;
export enum DiffAction {
    add,
    remove,
    change,
    unchanged
}

export fn diffActionName(a: DiffAction): &[]u8;
export class ArboristNode {
    id: usize,
    name: MedStr,
    version: SmallStr,
    location: PathStr,
    resolved: LongStr,
    integrity: MedStr,
    license: SmallStr,
    parent_id: i32,
    depth: u32,
    is_root: bool,
    is_link: bool,
    is_workspace: bool,
    is_dev: bool,
    is_optional: bool,
    is_peer: bool,
    is_bundled: bool,
    is_extraneous: bool,
    is_overridden: bool,
    is_private: bool,
    has_install_script: bool,
    has_shrinkwrap: bool,
    funding_url: LongStr,
    deprecated: LongStr,
    target_location: PathStr,
    fn pkgid(out: &mut LongStr);
    fn isProd(): bool;
}

export class ArboristEdge {
    source_id: usize,
    target_id: i32,
    name: MedStr,
    spec: SmallStr,
    dep_type: DepType,
    validity: EdgeValidity,
    overridden: bool,
}

export class TreeDiffEntry {
    action: DiffAction,
    name: MedStr,
    location: PathStr,
    old_version: SmallStr,
    new_version: SmallStr,
    is_dev: bool,
    is_optional: bool,
}

export class ReifyDiff {
    entries: [MAX_DIFF_ENTRIES]TreeDiffEntry,
    count: usize,
    added: usize,
    removed: usize,
    changed: usize,
    fn record(_: auto, entry: TreeDiffEntry): bool;
    fn hasChanges(): bool;
}

export class TreeStats {
    total_nodes: usize,
    prod_nodes: usize,
    dev_nodes: usize,
    optional_nodes: usize,
    peer_nodes: usize,
    workspace_nodes: usize,
    extraneous_nodes: usize,
    link_nodes: usize,
    max_depth: u32,
    missing_edges: usize,
    invalid_edges: usize,
    peer_conflicts: usize,
}

export class ArboristTree {
    nodes: [MAX_TREE_NODES]ArboristNode,
    node_count: usize,
    edges: [MAX_TREE_EDGES]ArboristEdge,
    edge_count: usize,
    lockfile_version: u8,
    strategy: InstallStrategy,
    fn init(root_name: &[]u8, root_version: &[]u8): ArboristTree;
    fn addNode(_: auto, node: ArboristNode): usize?;
    fn addChildPackage(_: auto, parent_id: usize, name: &[]u8, version: &[]u8, dep_type: DepType, resolved: &[]u8, integrity: &[]u8): usize?;
    fn findByLocationSimple(pkg_name: &[]u8): usize?;
    fn findNodeByLocation(location: &[]u8): usize?;
    fn findNodeByName(name: &[]u8): usize?;
    fn addEdge(_: auto, source_id: usize, dep_name: &[]u8, spec: &[]u8, dep_type: DepType): bool;
    fn resolveAllEdges(_: auto);
    fn resolveTargetForEdge(source_id: usize, dep_name: &[]u8): usize?;
    fn computeStats(): TreeStats;
    fn hasCycle(): bool;
    fn dfsCycle(u: usize, color: &mut [MAX_TREE_NODES]u8): bool;
    fn markExtraneous(_: auto): usize;
}

export fn computeTreeDiff(actual: ArboristTree, ideal: ArboristTree): ReifyDiff;
export fn countDeduplicableNodes(tree: ArboristTree): usize;
export fn explainDep(tree: ArboristTree, pkg_name: &[]u8, out: &mut HugeStr): bool;
export class LockfileValidation {
    valid: bool,
    lockfile_version: u8,
    error_count: usize,
    errors: [16]LongStr,
    fn addError(_: auto, msg: &[]u8);
}

export fn validateLockfile(manifest: PackageManifest, tree: ArboristTree): LockfileValidation;
export fn checkPlatformCompat(manifest: PackageManifest, current_os: &[]u8, current_cpu: &[]u8): bool;
export class ScriptStep {
    event: SmallStr,
    command: LongStr,
    package_name: MedStr,
    package_version: SmallStr,
    cwd: PathStr,
}

export class ScriptPlan {
    steps: [MAX_HOOK_STEPS]ScriptStep,
    count: usize,
    skipped_count: usize,
    blocked_by_policy: bool,
    fn addStep(_: auto, event: &[]u8, cmd: &[]u8, pkg: &[]u8, ver: &[]u8, cwd: &[]u8): bool;
}

export class ScriptEnvVar {
    key: SmallStr,
    value: LongStr,
}

export class ScriptEnv {
    vars: [MAX_ENV_VARS]ScriptEnvVar,
    count: usize,
    fn set(_: auto, key: &[]u8, val: &[]u8): bool;
    fn get(key: &[]u8): (&[]u8)?;
}

export fn isBuiltinLifecycleEvent(name: &[]u8): bool;
export fn planScriptExecution(manifest: PackageManifest, event: &[]u8, cwd: &[]u8, ignore_scripts: bool): ScriptPlan;
export fn planInstallLifecycle(manifest: PackageManifest, cwd: &[]u8, ignore_scripts: bool): ScriptPlan;
export fn planPublishLifecycle(manifest: PackageManifest, cwd: &[]u8, ignore_scripts: bool): ScriptPlan;
export fn buildScriptEnv(manifest: PackageManifest, event: &[]u8, command_str: &[]u8, prefix: &[]u8): ScriptEnv;
export enum AllowScriptsDecision {
    approved,
    denied,
    pending_review
}

export fn allowScriptsDecisionName(d: AllowScriptsDecision): &[]u8;
export class AllowScriptsEntry {
    package_name: MedStr,
    decision: AllowScriptsDecision,
    version_constraint: SmallStr,
}

export class AllowScriptsPolicy {
    mode: AllowScriptsMode,
    entries: [MAX_ALLOW_SCRIPTS_ENTRIES]AllowScriptsEntry,
    count: usize,
    fn init(mode: AllowScriptsMode): AllowScriptsPolicy;
    fn approve(_: auto, pkg_name: &[]u8): bool;
    fn deny(_: auto, pkg_name: &[]u8): bool;
    fn setDecision(_: auto, pkg_name: &[]u8, decision: AllowScriptsDecision): bool;
    fn evaluate(pkg_name: &[]u8): AllowScriptsDecision;
    fn pruneUnused(_: auto, tree: ArboristTree): usize;
}

export class AllowScriptsAuditResult {
    approved_count: usize,
    denied_count: usize,
    pending_count: usize,
    pending_packages: [16]MedStr,
}

export fn auditAllowScripts(tree: ArboristTree, policy: AllowScriptsPolicy): AllowScriptsAuditResult;
export fn formatAllowScriptsRemediation(audit: AllowScriptsAuditResult, out: &mut HugeStr);
export class WorkspaceInfo {
    name: MedStr,
    version: SmallStr,
    rel_path: PathStr,
    abs_path: PathStr,
    is_private: bool,
    deps: [MAX_WS_DEPS]MedStr,
    dep_count: usize,
    fn init(name: &[]u8, ver: &[]u8, rel_path: &[]u8): WorkspaceInfo;
    fn addDep(_: auto, dep_name: &[]u8): bool;
}

export class WorkspaceSet {
    items: [MAX_WORKSPACES]WorkspaceInfo,
    count: usize,
    fn add(_: auto, ws: WorkspaceInfo): bool;
    fn findByName(name: &[]u8): usize?;
    fn findByPath(rel_path: &[]u8): usize?;
}

export fn matchWorkspaceGlob(pattern: &[]u8, path: &[]u8): bool;
export fn matchesWorkspacePatterns(patterns: &[]MedStr, rel_path: &[]u8): bool;
export fn filterWorkspaces(all: WorkspaceSet, filters: &[]&[]u8): WorkspaceSet;
export class TopoSortResult {
    order: [MAX_WORKSPACES]usize,
    count: usize,
    has_cycle: bool,
}

export fn topologicalSortWorkspaces(set: WorkspaceSet): TopoSortResult;
export fn formatWorkspaceSummary(set: WorkspaceSet, out: &mut HugeStr);
export fn severityRank(sev: Severity): u8;
export fn meetsAuditLevel(vuln_sev: Severity, audit_level: Severity): bool;
export fn cvssScoreToSeverity(score: f64): Severity;
export class Advisory {
    id: u64,
    package_name: MedStr,
    title: LongStr,
    url: LongStr,
    vulnerable_range: SmallStr,
    patched_version: SmallStr,
    severity: Severity,
    cvss_score: f64,
    cwe: TinyStr,
    is_semver_major_fix: bool,
    fn init(id: u64, pkg: &[]u8, range: &[]u8, sev: Severity, title: &[]u8): Advisory;
}

export class AuditVulnerability {
    package_name: MedStr,
    installed_version: SmallStr,
    severity: Severity,
    advisory_id: u64,
    title: LongStr,
    url: LongStr,
    fix_available: bool,
    fix_is_major: bool,
    fix_target_version: SmallStr,
    is_direct: bool,
    is_dev: bool,
}

export class AuditMetadata {
    info_count: usize,
    low_count: usize,
    moderate_count: usize,
    high_count: usize,
    critical_count: usize,
    total_vulns: usize,
    total_deps: usize,
    prod_deps: usize,
    dev_deps: usize,
    optional_deps: usize,
    fn recordSeverity(_: auto, sev: Severity);
    fn highestSeverity(): Severity;
}

export class AuditFixAction {
    package_name: MedStr,
    current_version: SmallStr,
    target_version: SmallStr,
    is_breaking: bool,
    requires_force: bool,
    resolves_count: usize,
}

export class AuditReport {
    vulns: [MAX_VULNERABILITIES]AuditVulnerability,
    vuln_count: usize,
    fixes: [MAX_FIX_ACTIONS]AuditFixAction,
    fix_count: usize,
    metadata: AuditMetadata,
    fn shouldFail(audit_level: Severity): bool;
}

export fn evaluateAudit(tree: ArboristTree, advisories: &[]Advisory, omit_dev: bool): AuditReport;
export fn formatAuditSummary(report: AuditReport, out: &mut HugeStr);
export class SignatureVerifyResult {
    total_checked: usize,
    verified_signatures: usize,
    verified_attestations: usize,
    invalid_count: usize,
    missing_count: usize,
}

export fn verifyTreeSignatures(tree: ArboristTree): SignatureVerifyResult;
export class IgnoreRule {
    pattern: MedStr,
    negated: bool,
    dir_only: bool,
}

export class IgnoreRuleSet {
    rules: [MAX_IGNORE_RULES]IgnoreRule,
    count: usize,
    fn addRule(_: auto, raw_line: &[]u8): bool;
    fn parseContent(_: auto, content: &[]u8): usize;
    fn isIgnored(rel_path: &[]u8, is_dir: bool): bool;
}

export fn isAlwaysIncludedPackFile(rel_path: &[]u8): bool;
export fn isAlwaysExcludedPackFile(rel_path: &[]u8): bool;
export class PackFileEntry {
    path: PathStr,
    size: u64,
    mode: u32,
}

export class PackManifest {
    name: MedStr,
    version: SmallStr,
    filename: MedStr,
    files: [MAX_PACK_FILES]PackFileEntry,
    file_count: usize,
    unpacked_size: u64,
    packed_size: u64,
    shasum: SmallStr,
    integrity: MedStr,
    fn addFile(_: auto, path: &[]u8, size: u64, mode: u32): bool;
}

export fn formatTarballName(pkg_name: &[]u8, version: &[]u8, out: &mut MedStr);
export fn resolvePackFiles(manifest: PackageManifest, candidates: &[]PackFileEntry, ignores: IgnoreRuleSet): PackManifest;
export fn formatPackSummary(pack: PackManifest, out: &mut HugeStr);
export class PatchSummary {
    files_changed: usize,
    insertions: usize,
    deletions: usize,
    valid: bool,
}

export fn analyzeUnifiedDiff(diff_text: &[]u8): PatchSummary;
export enum SbomFormat {
    cyclonedx,
    spdx
}

export fn parseSbomFormat(s: &[]u8): SbomFormat?;
export fn sbomFormatName(f: SbomFormat): &[]u8;
export enum SbomPackageType {
    library,
    application,
    framework,
    device,
    file,
    container,
    firmware,
    operating_system
}

export fn parseSbomPackageType(s: &[]u8): SbomPackageType?;
export fn sbomPackageTypeName(t: SbomPackageType): &[]u8;
export fn mapHashAlgoToCycloneDx(algo: HashAlgo): &[]u8;
export fn mapHashAlgoToSpdx(algo: HashAlgo): &[]u8;
export fn isCommonSpdxLicense(lic: &[]u8): bool;
export class SbomComponent {
    bom_ref: LongStr,
    name: MedStr,
    version: SmallStr,
    purl: LongStr,
    license: SmallStr,
    hash_algo: TinyStr,
    hash_value: MedStr,
    resolved: LongStr,
    is_dev: bool,
    is_optional: bool,
    is_bundled: bool,
    is_private: bool,
}

export class SbomDocument {
    format: SbomFormat,
    package_type: SbomPackageType,
    root: SbomComponent,
    components: [64]SbomComponent,
    component_count: usize,
    package_lock_only: bool,
}

export fn generateSbom(tree: ArboristTree, format: SbomFormat, pkg_type: SbomPackageType, lock_only: bool): SbomDocument;
export fn formatCycloneDxJson(doc: SbomDocument, out: &mut HugeStr);
export fn formatSpdxJson(doc: SbomDocument, out: &mut HugeStr);
export enum SelectorKind {
    universal,
    id_name,
    class_dep,
    pseudo,
    attr
}

export enum AttrOp {
    exists,
    eq,
    prefix,
    suffix,
    contains
}

export class SelectorTerm {
    kind: SelectorKind,
    negated: bool,
    key: SmallStr,
    value: MedStr,
    attr_op: AttrOp,
}

export class ParsedSelector {
    terms: [MAX_SELECTOR_TERMS]SelectorTerm,
    count: usize,
    valid: bool,
    fn addTerm(_: auto, term: SelectorTerm): bool;
}

export class QueryResult {
    node_ids: [MAX_TREE_NODES]usize,
    count: usize,
    valid: bool,
    error_msg: MedStr,
    fn add(_: auto, id: usize);
}

export fn parseQuerySelector(raw: &[]u8): ParsedSelector;
export fn executeQuery(tree: ArboristTree, selector_str: &[]u8): QueryResult;
export fn formatQueryJson(tree: ArboristTree, qres: QueryResult, out: &mut HugeStr);
export fn formatBytes(bytes: u64, out: &mut SmallStr);
export fn formatDurationMs(ms: u64, out: &mut SmallStr);
export fn isValidUuid(s: &[]u8): bool;
export class EngineValidationResult {
    supported: bool,
    node_version: SmallStr,
    required_range: SmallStr,
    message: LongStr,
}

export fn validateNodeEngine(node_version: &[]u8, required_range: &[]u8): EngineValidationResult;
export class UpdateNotice {
    has_update: bool,
    current_version: SmallStr,
    latest_version: SmallStr,
    diff_type: TinyStr,
    message: LongStr,
}

export fn checkUpdateNotifier(current_ver: &[]u8, latest_ver: &[]u8): UpdateNotice;
export class TimerEntry {
    name: SmallStr,
    start_ms: u64,
    end_ms: u64,
    finished: bool,
    fn elapsedMs(): u64;
}

export class TimerTracker {
    entries: [MAX_TIMERS]TimerEntry,
    count: usize,
    fn start(_: auto, name: &[]u8, now_ms: u64): bool;
    fn finish(_: auto, name: &[]u8, now_ms: u64): u64;
    fn totalElapsedMs(): u64;
}

export fn jsonEscapeAppend(s: &[]u8, out: &mut HugeStr);
export fn joinPosixPath(a: &[]u8, b: &[]u8, out: &mut PathStr);
export fn isWindowsPath(p: &[]u8): bool;
export fn formatTreePrefix(depth: u32, is_last: bool, out: &mut SmallStr);
export fn formatKeyValueLine(key: &[]u8, val: &[]u8, width: usize, out: &mut LongStr);
export fn openUrlCommandForOs(os_name: &[]u8): &[]u8;
export enum LockfileKind {
    package_lock,
    npm_shrinkwrap,
    hidden_lockfile
}

export fn lockfileFilename(kind: LockfileKind): &[]u8;
export class LockDepRef {
    name: MedStr,
    spec: SmallStr,
}

export class LockPackageEntry {
    path: PathStr,
    name: MedStr,
    version: SmallStr,
    resolved: LongStr,
    integrity: MedStr,
    license: SmallStr,
    is_dev: bool,
    is_optional: bool,
    is_peer: bool,
    is_dev_optional: bool,
    is_bundled: bool,
    is_extraneous: bool,
    is_link: bool,
    has_install_script: bool,
    has_shrinkwrap: bool,
    link_target: PathStr,
    funding_url: LongStr,
    deprecated: LongStr,
    deps: [MAX_LOCK_REQUIRES]LockDepRef,
    dep_count: usize,
    fn addDepRef(_: auto, dep_name: &[]u8, spec: &[]u8): bool;
}

export class LockfileDocument {
    name: MedStr,
    version: SmallStr,
    lockfile_version: u8,
    requires: bool,
    kind: LockfileKind,
    packages: [MAX_LOCK_PACKAGES]LockPackageEntry,
    package_count: usize,
    fn init(name: &[]u8, ver: &[]u8, lf_version: u8): LockfileDocument;
    fn addPackage(_: auto, entry: LockPackageEntry): bool;
    fn findByPath(path: &[]u8): usize?;
    fn findByName(name: &[]u8): usize?;
    fn countProd(): usize;
    fn countDev(): usize;
    fn countWithIntegrity(): usize;
}

export fn lockfileFromTree(tree: ArboristTree, lf_version: u8): LockfileDocument;
export fn treeFromLockfile(doc: LockfileDocument): ArboristTree;
export fn extractNameFromNodeModulesPath(path: &[]u8): &[]u8;
export fn serializeLockfileJson(doc: LockfileDocument, out: &mut HugeStr);
export fn detectLockfileVersionFromJson(json_text: &[]u8): u8?;
export fn convertLockfileVersion(doc: LockfileDocument, target_version: u8): LockfileDocument;
export class LockfileDiffSummary {
    added: usize,
    removed: usize,
    updated: usize,
    integrity_changed: usize,
}

export fn diffLockfiles(old_doc: LockfileDocument, new_doc: LockfileDocument): LockfileDiffSummary;
export fn colorize(text: &[]u8, ansi_code: &[]u8, color_enabled: bool, out: &mut LongStr);
export class LogRecord {
    seq: u32,
    level: LogLevel,
    prefix: TinyStr,
    message: LongStr,
}

export class DisplayLogger {
    level: LogLevel,
    heading: TinyStr,
    color: bool,
    json_mode: bool,
    progress_enabled: bool,
    records: [MAX_LOG_RECORDS]LogRecord,
    record_count: usize,
    next_seq: u32,
    stdout_buf: HugeStr,
    stderr_buf: HugeStr,
    fn init(level: LogLevel): DisplayLogger;
    fn log(_: auto, lvl: LogLevel, prefix: &[]u8, msg: &[]u8);
    fn info(_: auto, prefix: &[]u8, msg: &[]u8);
    fn notice(_: auto, prefix: &[]u8, msg: &[]u8);
    fn warn(_: auto, prefix: &[]u8, msg: &[]u8);
    fn err(_: auto, prefix: &[]u8, msg: &[]u8);
    fn verbose(_: auto, prefix: &[]u8, msg: &[]u8);
    fn http(_: auto, method: &[]u8, status: u16, url: &[]u8);
    fn output(_: auto, line: &[]u8);
    fn countByLevel(lvl: LogLevel): usize;
    fn formatDebugLog(out: &mut HugeStr);
}

export class TableRow {
    cells: [MAX_TABLE_COLS]SmallStr,
    col_count: usize,
}

export class TableBuilder {
    headers: TableRow,
    rows: [MAX_TABLE_ROWS]TableRow,
    row_count: usize,
    col_widths: [MAX_TABLE_COLS]usize,
    fn setHeaders(_: auto, cols: &[]&[]u8);
    fn addRow(_: auto, cols: &[]&[]u8): bool;
    fn render(out: &mut HugeStr);
    fn renderRow(row: TableRow, out: &mut HugeStr);
}

export fn formatSearchResults(results: &[]SearchResultObject, format: OutputFormat, out: &mut HugeStr);
export fn isCliOnlyFlag(key: &[]u8): bool;
export fn formatReifySummary(added: usize, removed: usize, changed: usize, audited: usize, elapsed_ms: u64, out: &mut LongStr);
export fn resolveSaveDepType(ctx: CommandContext): DepType;
export fn formatSavedSpec(version: &[]u8, save_exact: bool, prefix: &[]u8, out: &mut SmallStr);
export fn cmdInstall(ctx: CommandContext, manifest: &mut PackageManifest, tree: &mut ArboristTree, policy: AllowScriptsPolicy): CommandResult;
export fn cmdCi(ctx: CommandContext, manifest: PackageManifest, tree: ArboristTree, has_lockfile: bool): CommandResult;
export fn cmdUninstall(ctx: CommandContext, manifest: &mut PackageManifest, tree: &mut ArboristTree): CommandResult;
export fn cmdUpdate(ctx: CommandContext, tree: &mut ArboristTree, available_versions: &[]&[]u8): CommandResult;
export fn cmdDedupe(ctx: CommandContext, tree: ArboristTree): CommandResult;
export fn cmdFindDupes(ctx: CommandContext, tree: ArboristTree): CommandResult;
export fn cmdPrune(ctx: CommandContext, tree: &mut ArboristTree, omit_dev: bool): CommandResult;
export fn cmdLink(ctx: CommandContext, manifest: PackageManifest): CommandResult;
export fn cmdRebuild(ctx: CommandContext, tree: ArboristTree): CommandResult;
export fn cmdInstallTest(ctx: CommandContext, manifest: &mut PackageManifest, tree: &mut ArboristTree, policy: AllowScriptsPolicy): CommandResult;
export fn cmdInstallCiTest(ctx: CommandContext, manifest: PackageManifest, tree: ArboristTree, has_lockfile: bool): CommandResult;
export fn cmdApproveScripts(ctx: CommandContext, policy: &mut AllowScriptsPolicy): CommandResult;
export fn cmdDenyScripts(ctx: CommandContext, policy: &mut AllowScriptsPolicy): CommandResult;
export fn cmdInstallScripts(ctx: CommandContext, tree: ArboristTree, policy: AllowScriptsPolicy): CommandResult;
export fn cmdPatch(ctx: CommandContext, diff_text: &[]u8): CommandResult;
export fn cmdPublish(ctx: CommandContext, manifest: PackageManifest, cfg: NpmConfig, candidates: &[]PackFileEntry, ignores: IgnoreRuleSet): CommandResult;
export fn cmdUnpublish(ctx: CommandContext, cfg: NpmConfig): CommandResult;
export fn cmdPack(ctx: CommandContext, manifest: PackageManifest, candidates: &[]PackFileEntry, ignores: IgnoreRuleSet): CommandResult;
export fn cmdDeprecate(ctx: CommandContext, packument: &mut Packument): CommandResult;
export fn cmdUndeprecate(ctx: CommandContext, packument: &mut Packument): CommandResult;
export fn cmdDistTag(ctx: CommandContext, packument: &mut Packument): CommandResult;
export fn cmdVersion(ctx: CommandContext, manifest: &mut PackageManifest, allow_same: bool, preid: &[]u8): CommandResult;
export fn cmdAccess(ctx: CommandContext, manifest: &mut PackageManifest): CommandResult;
export fn cmdOwner(ctx: CommandContext, packument: &mut Packument): CommandResult;
export fn cmdLogin(ctx: CommandContext, cfg: &mut NpmConfig, token: &[]u8): CommandResult;
export fn cmdLogout(ctx: CommandContext, cfg: &mut NpmConfig): CommandResult;
export fn cmdWhoami(ctx: CommandContext, cfg: NpmConfig, username: &[]u8): CommandResult;
export fn cmdToken(ctx: CommandContext, cfg: NpmConfig): CommandResult;
export fn cmdOrg(ctx: CommandContext): CommandResult;
export fn cmdTeam(ctx: CommandContext): CommandResult;
export fn cmdProfile(ctx: CommandContext, profile: ProfileInfo): CommandResult;
export fn cmdTrust(ctx: CommandContext, issuer: &[]u8): CommandResult;
export fn cmdStage(ctx: CommandContext, manifest: PackageManifest): CommandResult;
export fn cmdView(ctx: CommandContext, packument: Packument): CommandResult;
export fn cmdSearch(ctx: CommandContext, results: &[]SearchResultObject): CommandResult;
export fn cmdLs(ctx: CommandContext, tree: ArboristTree, long_mode: bool): CommandResult;
export fn cmdLl(ctx: CommandContext, tree: ArboristTree): CommandResult;
export fn cmdExplain(ctx: CommandContext, tree: ArboristTree): CommandResult;
export class OutdatedEntry {
    name: MedStr,
    current: SmallStr,
    wanted: SmallStr,
    latest: SmallStr,
    dependent: MedStr,
}

export fn cmdOutdated(ctx: CommandContext, entries: &[]OutdatedEntry): CommandResult;
export fn cmdFund(ctx: CommandContext, tree: ArboristTree): CommandResult;
export fn resolvePackageUrl(manifest: PackageManifest, kind: &[]u8, out: &mut LongStr): bool;
export fn cmdBugs(ctx: CommandContext, manifest: PackageManifest): CommandResult;
export fn cmdDocs(ctx: CommandContext, manifest: PackageManifest): CommandResult;
export fn cmdRepo(ctx: CommandContext, manifest: PackageManifest): CommandResult;
export fn cmdPing(ctx: CommandContext, rtt_ms: u64): CommandResult;
export class DoctorCheck {
    name: SmallStr,
    ok: bool,
    detail: MedStr,
}

export fn cmdDoctor(ctx: CommandContext, node_version: &[]u8, git_available: bool, cache_ok: bool): CommandResult;
export fn cmdAudit(ctx: CommandContext, tree: ArboristTree, advisories: &[]Advisory, audit_level_str: &[]u8): CommandResult;
export fn cmdDiff(ctx: CommandContext, actual: ArboristTree, ideal: ArboristTree): CommandResult;
export fn cmdQuery(ctx: CommandContext, tree: ArboristTree): CommandResult;
export fn cmdSbom(ctx: CommandContext, tree: ArboristTree, format_str: &[]u8, pkg_type_str: &[]u8): CommandResult;
export fn cmdRun(ctx: CommandContext, manifest: PackageManifest, if_present: bool): CommandResult;
export fn cmdStart(ctx: CommandContext, manifest: PackageManifest): CommandResult;
export fn cmdStop(ctx: CommandContext, manifest: PackageManifest): CommandResult;
export fn cmdRestart(ctx: CommandContext, manifest: PackageManifest): CommandResult;
export fn cmdTest(ctx: CommandContext, manifest: PackageManifest): CommandResult;
export fn cmdExec(ctx: CommandContext, manifest: PackageManifest): CommandResult;
export fn cmdExplore(ctx: CommandContext): CommandResult;
export fn generateInitPackageJson(name: &[]u8, cfg: NpmConfig, out: &mut HugeStr);
export fn cmdInit(ctx: CommandContext, cfg: NpmConfig, dir_name: &[]u8): CommandResult;
export fn cmdPkg(ctx: CommandContext, manifest: &mut PackageManifest): CommandResult;
export fn cmdConfig(ctx: CommandContext, cfg: &mut NpmConfig): CommandResult;
export fn cmdGet(ctx: CommandContext, cfg: &mut NpmConfig): CommandResult;
export fn cmdSet(ctx: CommandContext, cfg: &mut NpmConfig): CommandResult;
export fn cmdEdit(ctx: CommandContext, cfg: NpmConfig): CommandResult;
export fn cmdCache(ctx: CommandContext): CommandResult;
export fn cmdPrefix(ctx: CommandContext): CommandResult;
export fn cmdRoot(ctx: CommandContext): CommandResult;
export fn cmdCompletion(ctx: CommandContext): CommandResult;
export fn cmdHelpSearch(ctx: CommandContext): CommandResult;
export class CommandMeta {
    name: &[]u8,
    description: &[]u8,
    usage: &[]u8,
    workspace_aware: bool,
}

export class AliasEntry {
    alias: &[]u8,
    target: &[]u8,
}

export fn findCommandMeta(name: &[]u8): CommandMeta?;
export fn derefCommand(raw: &[]u8): (&[]u8)?;
export fn levenshteinDistance(a: &[]u8, b: &[]u8): usize;
export fn didYouMean(manifest: PackageManifest, scmd: &[]u8, out: &mut HugeStr): usize;
export fn formatNpmUsage(out: &mut HugeStr);
export fn formatCommandHelp(cmd_name: &[]u8, out: &mut HugeStr): bool;
export class NpmCli {
    config: NpmConfig,
    manifest: PackageManifest,
    tree: ArboristTree,
    allow_scripts: AllowScriptsPolicy,
    packument: Packument,
    profile: ProfileInfo,
    has_lockfile: bool,
    node_version: SmallStr,
    username: SmallStr,
    fn init(project_name: &[]u8, project_version: &[]u8): NpmCli;
    fn run(_: auto, argv: &[]&[]u8): CommandResult;
    fn dispatchInstall(_: auto, cmd_name: &[]u8, ctx: CommandContext): CommandResult?;
    fn dispatchPublish(_: auto, cmd_name: &[]u8, ctx: CommandContext): CommandResult?;
    fn dispatchInfo(_: auto, cmd_name: &[]u8, ctx: CommandContext): CommandResult?;
    fn dispatchExec(_: auto, cmd_name: &[]u8, ctx: CommandContext): CommandResult?;
    fn dispatch(_: auto, cmd_name: &[]u8, ctx: CommandContext): CommandResult;
}

export class OverrideAncestor {
    name: MedStr,
    version_spec: SmallStr,
}

export class OverrideRule {
    target_name: MedStr,
    target_spec: SmallStr,
    replacement_spec: MedStr,
    is_self_ref: bool,
    self_ref_name: MedStr,
    ancestors: [MAX_OVERRIDE_PATH_DEPTH]OverrideAncestor,
    ancestor_depth: usize,
    fn isGlobal(): bool;
    fn addAncestor(_: auto, name: &[]u8, ver_spec: &[]u8): bool;
}

export class OverrideSet {
    rules: [MAX_OVERRIDE_RULES]OverrideRule,
    count: usize,
    fn addRule(_: auto, target_raw: &[]u8, replacement_raw: &[]u8, manifest: PackageManifest): bool;
    fn addNestedRule(_: auto, parent_raw: &[]u8, target_raw: &[]u8, replacement_raw: &[]u8, manifest: PackageManifest): bool;
    fn findMatch(parent_name: &[]u8, parent_version: &[]u8, dep_name: &[]u8, dep_version: &[]u8): OverrideRule?;
}

export fn parseOverrideRule(target_raw: &[]u8, replacement_raw: &[]u8, manifest: PackageManifest): OverrideRule?;
export class OverrideApplyReport {
    edges_overridden: usize,
    nodes_marked: usize,
}

export fn applyOverridesToTree(tree: &mut ArboristTree, overrides: OverrideSet): OverrideApplyReport;
export fn validateOverridesAgainstManifest(manifest: PackageManifest, overrides: OverrideSet, out_err: &mut LongStr): bool;
export fn formatOverridesSummary(overrides: OverrideSet, out: &mut HugeStr);
export class ManifestParseResult {
    manifest: PackageManifest,
    ok: bool,
    error_msg: LongStr,
}

export fn parsePackageJson(json_text: &[]u8): ManifestParseResult;
export fn normalizePackageManifest(m: &mut PackageManifest);
export fn serializePackageJson(m: PackageManifest, out: &mut HugeStr);
export enum CachePolicy {
    default_policy,
    prefer_offline,
    prefer_online,
    force_offline,
    no_cache
}

export fn parseCachePolicy(offline: bool, prefer_offline: bool, prefer_online: bool): CachePolicy;
export class CacheIndexEntry {
    key: LongStr,
    integrity: MedStr,
    size: u64,
    timestamp_ms: u64,
    max_age_sec: u64,
    etag: SmallStr,
    content_type: SmallStr,
    verified: bool,
    fn isFresh(now_ms: u64): bool;
}

export class CacheVerifyStats {
    total_entries: usize,
    verified_content: usize,
    corrupted_entries: usize,
    reclaimed_entries: usize,
    total_bytes: u64,
    reclaimed_bytes: u64,
}

export class NpxCacheEntry {
    hash_key: SmallStr,
    package_spec: MedStr,
    install_dir: PathStr,
    created_ms: u64,
}

export fn hashCacheKeySha256(key: &[]u8, out: &mut SmallStr);
export fn buildCacheIndexPath(cache_dir: &[]u8, key: &[]u8, out: &mut PathStr);
export fn buildCacheContentPath(cache_dir: &[]u8, integrity: &[]u8, out: &mut PathStr): bool;
export class CacheStore {
    cache_dir: PathStr,
    entries: [MAX_CACHE_ENTRIES]CacheIndexEntry,
    count: usize,
    npx_entries: [MAX_NPX_CACHE_ENTRIES]NpxCacheEntry,
    npx_count: usize,
    fn init(dir: &[]u8): CacheStore;
    fn put(_: auto, key: &[]u8, payload: &[]u8, now_ms: u64, max_age_sec: u64): bool;
    fn putWithIntegrity(_: auto, key: &[]u8, integrity: &[]u8, size: u64, now_ms: u64, max_age_sec: u64, etag: &[]u8): bool;
    fn lookup(key: &[]u8, now_ms: u64, policy: CachePolicy): CacheIndexEntry?;
    fn remove(_: auto, key: &[]u8): bool;
    fn clear(_: auto): usize;
    fn verify(_: auto): CacheVerifyStats;
    fn registerNpx(_: auto, spec: &[]u8, now_ms: u64): bool;
    fn clearNpx(_: auto): usize;
}

export fn formatCacheVerifyReport(cache_dir: &[]u8, stats: CacheVerifyStats, out: &mut HugeStr);
export class CatalogDep {
    name: MedStr,
    range: SmallStr,
    dep_type: DepType,
}

export class CatalogEntry {
    name: MedStr,
    version: SmallStr,
    integrity: MedStr,
    license: SmallStr,
    published_days_ago: u32,
    has_install_script: bool,
    deprecated: LongStr,
    deps: [MAX_PKG_TRANSITIVE_DEPS]CatalogDep,
    dep_count: usize,
    fn init(name: &[]u8, ver: &[]u8): CatalogEntry;
    fn addDep(_: auto, dep_name: &[]u8, range: &[]u8, dt: DepType): bool;
}

export class RegistryCatalog {
    entries: [MAX_CATALOG_PACKAGES]CatalogEntry,
    count: usize,
    fn register(_: auto, entry: CatalogEntry): bool;
    fn resolveBest(pkg_name: &[]u8, range: &[]u8, min_release_age_days: u32): CatalogEntry?;
}

export class ResolveOptions {
    strategy: InstallStrategy,
    legacy_peer_deps: bool,
    strict_peer_deps: bool,
    omit_dev: bool,
    omit_optional: bool,
    min_release_age_days: u32,
    registry: LongStr,
}

export class PeerConflictInfo {
    requester_name: MedStr,
    peer_name: MedStr,
    required_range: SmallStr,
    installed_version: SmallStr,
}

export class ResolveResult {
    tree: ArboristTree,
    ok: bool,
    unresolved_count: usize,
    peer_conflict_count: usize,
    peer_conflicts: [MAX_CONFLICTS]PeerConflictInfo,
    deprecated_warnings: usize,
}

export fn buildIdealTreeFromCatalog(root_manifest: PackageManifest, catalog: RegistryCatalog, overrides: OverrideSet, opts: ResolveOptions): ResolveResult;
export class InstallOrder {
    node_ids: [MAX_TREE_NODES]usize,
    count: usize,
}

export fn computeBuildOrder(tree: ArboristTree): InstallOrder;
export enum DiffLineOp {
    context,
    added,
    removed
}

export class DiffLine {
    op: DiffLineOp,
    old_line: u32,
    new_line: u32,
    text: MedStr,
}

export class UnifiedDiffResult {
    old_path: PathStr,
    new_path: PathStr,
    lines: [MAX_DIFF_LINES]DiffLine,
    line_count: usize,
    insertions: usize,
    deletions: usize,
    identical: bool,
}

export class DiffOptions {
    ignore_all_space: bool,
    name_only: bool,
    unified_context: u32,
}

export fn diffLinesEqual(a: &[]u8, b: &[]u8, ignore_all_space: bool): bool;
export fn computeUnifiedDiff(old_path: &[]u8, new_path: &[]u8, old_text: &[]u8, new_text: &[]u8, opts: DiffOptions): UnifiedDiffResult;
export fn formatUnifiedDiff(diff: UnifiedDiffResult, name_only: bool, out: &mut HugeStr);
export class ManifestDiffReport {
    version_changed: bool,
    deps_added: usize,
    deps_removed: usize,
    deps_changed: usize,
    scripts_changed: usize,
}

export fn diffManifests(old_m: PackageManifest, new_m: PackageManifest): ManifestDiffReport;
export enum NpxPromptPolicy {
    prompt_user,
    auto_yes,
    auto_no
}

export class NpxInvocation {
    packages: [MAX_NPX_PACKAGES]MedStr,
    package_count: usize,
    command: MedStr,
    args: [MAX_NPX_ARGS]MedStr,
    arg_count: usize,
    call_shell: LongStr,
    prompt_policy: NpxPromptPolicy,
    quiet: bool,
    offline: bool,
    no_install: bool,
    valid: bool,
    error_msg: MedStr,
    fn addPackage(_: auto, pkg: &[]u8): bool;
    fn addArg(_: auto, arg: &[]u8): bool;
}

export fn parseNpxArgs(argv: &[]&[]u8): NpxInvocation;
export enum BinResolutionSource {
    local_node_modules,
    ephemeral_cache,
    not_found
}

export class BinResolution {
    source: BinResolutionSource,
    bin_name: SmallStr,
    bin_path: PathStr,
    cache_install_dir: PathStr,
    requires_install: bool,
}

export fn resolveNpxBin(inv: NpxInvocation, manifest: PackageManifest, local_prefix: &[]u8, cache_dir: &[]u8): BinResolution;
export fn buildNodeModulesPath(prefix: &[]u8, existing_path: &[]u8, out: &mut HugeStr);
export enum CommandCategory {
    dependencies,
    publishing,
    inspection,
    lifecycle_exec,
    configuration,
    security_audit,
    orgs_access,
    help_meta
}

export fn commandCategoryName(cat: CommandCategory): &[]u8;
export class HelpDocEntry {
    name: &[]u8,
    category: CommandCategory,
    synopsis: &[]u8,
    summary: &[]u8,
    flags: &[]u8,
    see_also: &[]u8,
}

export fn findHelpDoc(name: &[]u8): HelpDocEntry?;
export class HelpSearchHit {
    command: SmallStr,
    score: u32,
    summary: LongStr,
}

export class HelpSearchResult {
    hits: [MAX_HELP_SEARCH_HITS]HelpSearchHit,
    count: usize,
}

export fn searchHelpCatalog(term: &[]u8): HelpSearchResult;
export fn formatDetailedHelpDoc(name: &[]u8, out: &mut HugeStr): bool;
export enum FundingProvider {
    github_sponsors,
    open_collective,
    patreon,
    tidelift,
    ko_fi,
    liberapay,
    polar,
    individual,
    other
}

export fn fundingProviderName(p: FundingProvider): &[]u8;
export fn classifyFundingUrl(url: &[]u8): FundingProvider;
export fn isValidFundingUrl(url: &[]u8): bool;
export class FundingGroup {
    url: LongStr,
    provider: FundingProvider,
    packages: [MAX_PACKAGES_PER_FUNDING]MedStr,
    package_count: usize,
    fn addPackage(_: auto, name: &[]u8): bool;
}

export class FundingReport {
    root_name: MedStr,
    root_version: SmallStr,
    groups: [MAX_FUNDING_GROUPS]FundingGroup,
    group_count: usize,
    total_funded_packages: usize,
    fn addFunding(_: auto, url: &[]u8, pkg_name: &[]u8): bool;
}

export fn collectFundingReport(tree: ArboristTree): FundingReport;
export fn formatFundingReportTree(rep: FundingReport, out: &mut HugeStr);
export fn formatFundingReportJson(rep: FundingReport, out: &mut HugeStr);
export enum AuthFlowType {
    web,
    legacy
}

export fn parseAuthFlowType(s: &[]u8): AuthFlowType;
export enum TwoFactorMode {
    disabled,
    auth_only,
    auth_and_writes
}

export fn twoFactorModeName(m: TwoFactorMode): &[]u8;
export fn parseTwoFactorMode(s: &[]u8): TwoFactorMode?;
export fn isValidOtpCode(otp: &[]u8): bool;
export fn isValidRegistryUsername(user: &[]u8): bool;
export fn isValidEmail(email: &[]u8): bool;
export class CidrInfo {
    is_ipv6: bool,
    prefix_len: u8,
    valid: bool,
}

export fn parseCidrBlock(raw: &[]u8): CidrInfo;
export fn validateCidrList(list_str: &[]u8): bool;
export fn formatNpmrcAuthTokenLine(registry_url: &[]u8, token: &[]u8, out: &mut LongStr);
export fn buildCouchDbUserJson(username: &[]u8, password: &[]u8, email: &[]u8, out: &mut HugeStr);
export fn stripRegistryAuthLines(npmrc_text: &[]u8, registry_url: &[]u8, out: &mut HugeStr): usize;
export class InstalledEntry {
    name: MedStr,
    version: SmallStr,
    location: PathStr,
    depth: u32,
    is_dev: bool,
    is_optional: bool,
    is_extraneous: bool,
}

export class InstalledList {
    items: [MAX_TREE_NODES]InstalledEntry,
    count: usize,
    fn add(_: auto, node: ArboristNode);
}

export fn collectInstalledShallow(tree: ArboristTree, include_dev: bool): InstalledList;
export fn collectInstalledDeep(tree: ArboristTree, max_depth: u32, include_dev: bool): InstalledList;
export class DuplicateVersionGroup {
    name: MedStr,
    count: usize,
    versions: [4]SmallStr,
    version_count: usize,
}

export class DuplicateReport {
    groups: [MAX_DUPE_GROUPS]DuplicateVersionGroup,
    count: usize,
}

export fn detectDuplicateInstallations(tree: ArboristTree): DuplicateReport;
export class LicenseBucket {
    license: SmallStr,
    count: usize,
}

export class LicenseInventory {
    buckets: [MAX_LICENSE_BUCKETS]LicenseBucket,
    count: usize,
    unknown_count: usize,
}

export fn collectLicenseInventory(tree: ArboristTree): LicenseInventory;
export fn formatLsJson(tree: ArboristTree, out: &mut HugeStr);
export class IsoDate {
    year: i32,
    month: u8,
    day: u8,
    valid: bool,
}

export fn parseIsoDate(raw: &[]u8): IsoDate;
export fn daysFromCivil(year: i32, month: u8, day: u8): i64;
export fn daysBetweenIsoDates(published_iso: &[]u8, now_iso: &[]u8): i64?;
export fn meetsMinReleaseAge(published_iso: &[]u8, now_iso: &[]u8, min_days: u32): bool;
export enum AllowGitPolicy {
    all,
    root_only,
    none
}

export fn parseAllowGitPolicy(s: &[]u8): AllowGitPolicy;
export fn checkDependencyFetchPolicy(spec: PackageSpec, is_root_dep: bool, git_policy: AllowGitPolicy, allow_remote: bool): bool;
export class ProvenanceAttestation {
    predicate_type: LongStr,
    issuer: LongStr,
    source_repo: MedStr,
    subject_digest_sha512: MedStr,
    rekor_log_index: u64,
}

export fn verifyProvenanceAttestation(att: ProvenanceAttestation, expected_digest: &[]u8): bool;
export class PreflightResult {
    allowed: bool,
    blocked_count: usize,
    warning_msg: LongStr,
}

export fn preflightStrictAllowScripts(tree: ArboristTree, policy: AllowScriptsPolicy, in_workspace: bool): PreflightResult;
export enum LicenseCategory {
    permissive,
    weak_copyleft,
    strong_copyleft,
    public_domain,
    proprietary,
    unknown
}

export fn licenseCategoryName(c: LicenseCategory): &[]u8;
export class SpdxLicenseEntry {
    id: &[]u8,
    name: &[]u8,
    osi_approved: bool,
    fsf_libre: bool,
    category: LicenseCategory,
}

export fn lookupSpdxLicense(id: &[]u8): SpdxLicenseEntry?;
export fn correctSpdxLicenseId(raw: &[]u8): (&[]u8)?;
export class SpdxValidationResult {
    valid: bool,
    valid_for_new_packages: bool,
    is_spdx: bool,
    is_unlicensed: bool,
    is_file_ref: bool,
    license_count: usize,
    has_copyleft: bool,
    error_msg: MedStr,
}

export fn validatePackageLicense(raw: &[]u8): SpdxValidationResult;
export enum TarEntryType {
    regular_file,
    hard_link,
    sym_link,
    directory,
    pax_header,
    other
}

export fn tarTypeFlag(t: TarEntryType): u8;
export fn parseTarTypeFlag(flag: u8): TarEntryType;
export class TarHeader {
    name: PathStr,
    mode: u32,
    uid: u32,
    gid: u32,
    size: u64,
    mtime: u64,
    entry_type: TarEntryType,
    linkname: PathStr,
    uname: SmallStr,
    gname: SmallStr,
    checksum: u32,
    valid: bool,
}

export fn encodeOctal(val: u64, buf: []u8);
export fn decodeOctal(field: &[]u8): u64?;
export fn computeTarChecksum(block: &[TAR_BLOCK_SIZE]u8): u32;
export fn buildUstarHeader(hdr: TarHeader, out: &mut [TAR_BLOCK_SIZE]u8): bool;
export fn parseUstarHeader(block: &[TAR_BLOCK_SIZE]u8): TarHeader;
export fn tarPaddedSize(raw_size: u64): u64;
export fn isSafeTarExtractPath(path: &[]u8): bool;
export fn stripTarPackagePrefix(path: &[]u8): &[]u8;
export class RetryConfig {
    retries: u32,
    factor: u32,
    min_timeout_ms: u64,
    max_timeout_ms: u64,
}

export fn isRetryableHttpStatus(status: u16): bool;
export fn computeRetryDelayMs(cfg: RetryConfig, attempt: u32): u64;
export fn parseRetryAfterMs(header_val: &[]u8): u64?;
export fn extractUrlHost(url: &[]u8): &[]u8;
export fn shouldBypassProxy(target_url: &[]u8, no_proxy: &[]u8): bool;
export fn resolveProxyForUrl(target_url: &[]u8, http_proxy: &[]u8, https_proxy: &[]u8, no_proxy: &[]u8): (&[]u8)?;
export class HttpHeader {
    name: SmallStr,
    value: LongStr,
}

export class RegistryRequest {
    method: TinyStr,
    url: LongStr,
    headers: [12]HttpHeader,
    header_count: usize,
    fn addHeader(_: auto, name: &[]u8, val: &[]u8): bool;
    fn getHeader(name: &[]u8): (&[]u8)?;
}

export fn buildRegistryRequest(method: &[]u8, url: &[]u8, command_name: &[]u8, corgi_mode: bool, auth: RegistryAuth, etag: &[]u8): RegistryRequest;
export class WorkspaceExecTarget {
    name: MedStr,
    version: SmallStr,
    rel_path: PathStr,
    abs_path: PathStr,
    is_root: bool,
}

export class WorkspaceRunPlan {
    targets: [MAX_WORKSPACES + 1]WorkspaceExecTarget,
    count: usize,
    has_cycle: bool,
    skipped_count: usize,
    fn addTarget(_: auto, t: WorkspaceExecTarget): bool;
}

export fn planWorkspaceCommand(root_name: &[]u8, root_version: &[]u8, root_prefix: &[]u8, all_workspaces: WorkspaceSet, filters: &[]&[]u8, include_root: bool, topological: bool): WorkspaceRunPlan;
export fn linkWorkspacesIntoTree(tree: &mut ArboristTree, set: WorkspaceSet): usize;
export fn formatWorkspaceBanner(target: WorkspaceExecTarget, cmd_name: &[]u8, out: &mut LongStr);
export class WorkspaceBatchSummary {
    total_run: usize,
    succeeded: usize,
    failed: usize,
    first_exit_code: i32,
}

export fn summarizeWorkspaceResults(results: &[]CommandResult): WorkspaceBatchSummary;
export fn formatWorkspaceBatchSummary(sum: WorkspaceBatchSummary, out: &mut LongStr);
export enum ValidationLevel {
    err,
    warn
}

export class ValidationIssue {
    level: ValidationLevel,
    field: SmallStr,
    message: LongStr,
}

export class PackageValidationReport {
    issues: [MAX_VALIDATION_ISSUES]ValidationIssue,
    count: usize,
    error_count: usize,
    warning_count: usize,
    fn addError(_: auto, field: &[]u8, msg: &[]u8);
    fn addWarning(_: auto, field: &[]u8, msg: &[]u8);
    fn isPublishable(): bool;
}

export fn validateManifestForPublish(m: PackageManifest): PackageValidationReport;
export fn formatValidationReport(rep: PackageValidationReport, out: &mut HugeStr);
export enum ExportCondition {
    default_cond,
    import_cond,
    require_cond,
    node_cond,
    browser_cond,
    types_cond,
    development_cond,
    production_cond
}

export fn exportConditionName(c: ExportCondition): &[]u8;
export fn parseExportCondition(s: &[]u8): ExportCondition;
export class ExportEntry {
    subpath: MedStr,
    condition: ExportCondition,
    target: PathStr,
    blocked: bool,
}

export class ExportsMap {
    entries: [MAX_EXPORT_ENTRIES]ExportEntry,
    count: usize,
    fn add(_: auto, subpath: &[]u8, cond: ExportCondition, target: &[]u8): bool;
    fn block(_: auto, subpath: &[]u8): bool;
    fn resolve(subpath: &[]u8, conditions: &[]ExportCondition, out_target: &mut PathStr): bool;
}

export fn isValidExportTarget(target: &[]u8): bool;
export fn isSubpathImport(spec: &[]u8): bool;
export enum PeerIssueKind {
    missing_peer,
    version_mismatch,
    incompatible_siblings
}

export fn peerIssueKindName(k: PeerIssueKind): &[]u8;
export class PeerIssue {
    kind: PeerIssueKind,
    requester: MedStr,
    requester_version: SmallStr,
    peer_name: MedStr,
    required_range: SmallStr,
    found_version: SmallStr,
    is_optional: bool,
}

export class PeerAnalysisReport {
    issues: [MAX_PEER_ISSUES]PeerIssue,
    count: usize,
    fatal_count: usize,
    optional_missing_count: usize,
    fn addIssue(_: auto, iss: PeerIssue);
    fn isHealthy(): bool;
}

export fn analyzePeerDependencies(tree: ArboristTree): PeerAnalysisReport;
export fn formatPeerAnalysisReport(rep: PeerAnalysisReport, out: &mut HugeStr);
