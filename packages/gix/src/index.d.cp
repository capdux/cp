// Type definitions for CP

export fn emptyU8Slice(): []u8;
export class GixList {
    ptr: []T,
    len_val: usize,
    cap: usize,
    fn empty(): GixList<T>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn slice(): &[]T;
    fn sliceMut(_: auto): []T;
    fn clear(_: auto);
    fn reserve(_: auto, allocator: std.mem.Allocator, additional: usize): bool;
    fn append(_: auto, allocator: std.mem.Allocator, value: T): bool;
    fn appendSlice(_: auto, allocator: std.mem.Allocator, values: &[]T): bool;
    fn pop(_: auto): T?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn dupBytes(allocator: std.mem.Allocator, src: &[]u8): ([]u8)?;
export fn freeBytes(allocator: std.mem.Allocator, buf: &[]u8);
export fn gixJoinPath(allocator: std.mem.Allocator, base: &[]u8, child: &[]u8): ([]u8)?;
export fn gixJoinPath3(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8, c: &[]u8): ([]u8)?;
export fn parentDirPath(path: &[]u8): (&[]u8)?;
export fn fileNameOfPath(path: &[]u8): &[]u8;
export fn isAbsPath(path: &[]u8): bool;
export fn eqBytes(a: &[]u8, b: &[]u8): bool;
export fn eqIgnoreAsciiCase(a: &[]u8, b: &[]u8): bool;
export fn startsWith(haystack: &[]u8, prefix: &[]u8): bool;
export fn endsWith(haystack: &[]u8, suffix: &[]u8): bool;
export fn trimAsciiWhitespace(s: &[]u8): &[]u8;
export enum GixErrorKind {
    None,
    NotFound,
    InvalidInput,
    InvalidObject,
    InvalidReference,
    InvalidConfig,
    InvalidRevision,
    AmbiguousPrefix,
    NotARepository,
    UnsupportedFormat,
    UnsupportedExtension,
    PermissionDenied,
    UntrustedRepository,
    IoError,
    Interrupted,
    UnbornHead,
    DetachedHead,
    PeelError,
    ObjectKindMismatch,
    AlreadyExists,
    Locked,
    OutOfMemory,
    CycleDetected,
    SignatureError,
    MergeConflict,
    InternalError
}

export class GixError {
    kind: GixErrorKind,
    message: &[]u8,
    detail: &[]u8,
    fn ok(): GixError;
    fn make(kind: GixErrorKind, message: &[]u8): GixError;
    fn withDetail(kind: GixErrorKind, message: &[]u8, detail: &[]u8): GixError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn isNotFound(): bool;
    fn isInterrupted(): bool;
}

export enum ObjectKind {
    Tree,
    Blob,
    Commit,
    Tag
}

export enum RepositoryKind {
    Common,
    LinkedWorkTree,
    Submodule,
    Bare
}

export enum InProgress {
    ApplyMailbox,
    ApplyMailboxRebase,
    Bisect,
    CherryPick,
    CherryPickSequence,
    Merge,
    Rebase,
    RebaseInteractive,
    Revert,
    RevertSequence
}

export class ObjectHeader {
    kind: ObjectKind,
    size: u64,
    fn init(kind: ObjectKind, size: u64): ObjectHeader;
}

export class ObjectDetached {
    id: ObjectId,
    kind: ObjectKind,
    data: []u8,
    fn init(id: ObjectId, kind: ObjectKind, data: []u8): ObjectDetached;
    fn clone(allocator: std.mem.Allocator): ObjectDetached?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn size(): usize;
    fn header(): ObjectHeader;
}

export enum HeadOwnedKind {
    Symbolic,
    Unborn,
    Detached
}

export class HeadOwned {
    kind: HeadOwnedKind,
    referent_name: []u8,
    target_id: ObjectId?,
    peeled_id: ObjectId?,
    fn symbolic(allocator: std.mem.Allocator, referent_name: &[]u8, target_id: ObjectId?, peeled_id: ObjectId?): HeadOwned?;
    fn unborn(allocator: std.mem.Allocator, referent_name: &[]u8): HeadOwned?;
    fn detached(target: ObjectId, peeled: ObjectId?): HeadOwned;
    fn isUnborn(): bool;
    fn isDetached(): bool;
    fn isSymbolic(): bool;
    fn referentName(): (&[]u8)?;
    fn id(): ObjectId?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum ProgressUnit {
    None,
    Bytes,
    Objects,
    Entries,
    Files,
    Lines,
    Commits,
    Custom
}

export class Count {
    value: usize,
    max_value: usize?,
    unit: ProgressUnit,
    fn init(max_value: usize?, unit: ProgressUnit): Count;
    fn set(_: auto, step_val: usize);
    fn step(): usize;
    fn incBy(_: auto, step_val: usize);
    fn inc(_: auto);
    fn max(): usize?;
    fn setMax(_: auto, max_val: usize?);
    fn fraction(): f64?;
}

export class Progress {
    name: &[]u8,
    count: Count,
    message: &[]u8,
    is_done: bool,
    is_failed: bool,
    depth: u16,
    fn init(name: &[]u8): Progress;
    fn discard(): Progress;
    fn initTask(_: auto, max_val: usize?, unit: ProgressUnit);
    fn setName(_: auto, name_val: &[]u8);
    fn set(_: auto, step_val: usize);
    fn inc(_: auto);
    fn incBy(_: auto, step_val: usize);
    fn info(_: auto, msg: &[]u8);
    fn done(_: auto, msg: &[]u8);
    fn fail(_: auto, msg: &[]u8);
    fn addChild(name: &[]u8): Progress;
    fn step(): usize;
    fn max(): usize?;
}

export class InterruptState {
    triggered: std.atomic.Value(bool),
    deregister_count: std.atomic.Value(usize),
    grace_count: std.atomic.Value(usize),
    received_count: std.atomic.Value(usize),
}

export fn isInterrupted(): bool;
export fn triggerInterrupt();
export fn resetInterrupt();
export class Deregister {
    do_reset: bool,
    active: bool,
    fn init(): Deregister;
    fn withReset(_: auto, toggle: bool): Deregister;
    fn deregister(_: auto): GixError;
}

export fn initInterruptHandlerDefault(grace_count: usize): Deregister;
export class InterruptFlag {
    local_flag: std.atomic.Value(bool),
    check_global: bool,
    fn init(check_global: bool): InterruptFlag;
    fn trigger(_: auto);
    fn reset(_: auto);
    fn isTriggered(): bool;
    fn check(): GixError;
}

export fn envVar(name: &[]u8): (&[]u8)?;
export fn envVarBool(name: &[]u8): bool?;
export fn envVarInt(name: &[]u8): i64?;
export fn defaultBranchName(): &[]u8;
export enum ShallowUpdateKind {
    Shallow,
    Unshallow
}

export class ShallowUpdate {
    kind: ShallowUpdateKind,
    id: ObjectId,
}

export class ShallowCommits {
    commits: GixList<ObjectId>,
    fn empty(): ShallowCommits;
    fn isShallow(): bool;
    fn len(): usize;
    fn contains(id: ObjectId): bool;
    fn add(_: auto, allocator: std.mem.Allocator, id: ObjectId): bool;
    fn remove(_: auto, id: ObjectId): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseShallowFile(allocator: std.mem.Allocator, data: &[]u8): ShallowCommits;
export fn formatShallowFile(allocator: std.mem.Allocator, commits: &ShallowCommits): ([]u8)?;
export fn calculateAutoHexLen(num_packed_objects: u64): usize;
export class MemObjectEntry {
    id: ObjectId,
    kind: ObjectKind,
    data: []u8,
}

export class MemRefEntry {
    name: []u8,
    is_symbolic: bool,
    symbolic_target: []u8,
    target_id: ObjectId?,
    peeled_id: ObjectId?,
}

export class ConfigKV {
    section: []u8,
    subsection: ([]u8)?,
    key: []u8,
    value: []u8,
    source_rank: u8,
}

export class RepoConfigFlags {
    is_bare: bool,
    file_mode: bool,
    ignore_case: bool,
    precompose_unicode: bool,
    symlinks: bool,
    trust_stat: bool,
    log_all_ref_updates: u8,
    hex_len: usize?,
    object_hash: HashKind,
    repository_format_version: u32,
    multi_pack_index: bool,
    commit_graph: bool,
    reflog_expire_days: u32,
    disambiguate_kind: u8,
    default_branch: []u8,
    user_name: ([]u8)?,
    user_email: ([]u8)?,
    excludes_file: ([]u8)?,
    attributes_file: ([]u8)?,
    hooks_path: ([]u8)?,
    worktree_override: ([]u8)?,
    ssh_command: ([]u8)?,
    fsmonitor: ([]u8)?,
    sparse_checkout: bool,
    sparse_checkout_cone: bool,
    autocrlf: u8,
    eol: u8,
    check_stat: u8,
    protect_hfs: bool,
    protect_ntfs: bool,
    quote_path: bool,
    diff_algorithm: u8,
    diff_renames: u8,
    diff_rename_limit: usize,
    merge_renormalize: bool,
    merge_conflict_style: u8,
    object_cache_size: usize?,
    fn default(): RepoConfigFlags;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RepoPermissions {
    git_dir: Trust,
    env_git_dir: Permission,
    env_identity: Permission,
    env_xdg_config_home: Permission,
    env_home: Permission,
    env_http_transport: Permission,
    env_ssh: Permission,
    config_system: bool,
    config_git: bool,
    config_user: bool,
    config_env: bool,
    config_includes: bool,
    fn all(): RepoPermissions;
    fn isolated(): RepoPermissions;
    fn secure(): RepoPermissions;
}

export class BufferFreelist {
    buffers: GixList<[]u8>,
    max_buffers: usize,
    max_buf_cap: usize,
    fn init(max_buffers: usize, max_buf_cap: usize): BufferFreelist;
    fn take(_: auto): ([]u8)?;
    fn put(_: auto, allocator: std.mem.Allocator, buf: []u8);
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Repository {
    allocator: std.mem.Allocator,
    git_dir: []u8,
    work_dir: ([]u8)?,
    common_dir: ([]u8)?,
    kind: RepositoryKind,
    permissions: RepoPermissions,
    config: RepoConfigFlags,
    config_entries: GixList<ConfigKV>,
    mem_objects: GixList<MemObjectEntry>,
    mem_refs: GixList<MemRefEntry>,
    freelist: BufferFreelist,
    object_cache_size: usize?,
    object_cache_hits: u64,
    object_cache_misses: u64,
    owns_backing: bool,
    fn createOwned(allocator: std.mem.Allocator, git_dir: &[]u8, work_dir: (&[]u8)?, common_dir: (&[]u8)?, kind: RepositoryKind): Repository?;
    fn intoSync(_: auto): ThreadSafeRepository;
    fn reuseBuffer(_: auto, buf: []u8);
    fn deinit(_: auto);
}

export class Id {
    inner: ObjectId,
    repo: &Repository,
    fn fromId(id: ObjectId, repo: &Repository): Id;
    fn repository(): &Repository;
    fn detach(): ObjectId;
    fn asOid(): ObjectId;
    fn kind(): HashKind;
    fn isNull(): bool;
    fn isEmptyTree(): bool;
    fn isEmptyBlob(): bool;
    fn eql(other: Id): bool;
    fn eqlObjectId(other: ObjectId): bool;
    fn cmp(other: Id): Ordering;
    fn toHexInto(buf: []u8): &[]u8;
    fn shorten(): Prefix;
    fn shortenOrId(): Prefix;
}

export enum SubSectionRequirementKind {
    Never,
    Optional,
    Parameter
}

export class SubSectionRequirement {
    kind: SubSectionRequirementKind,
    param_name: &[]u8,
    fn never(): SubSectionRequirement;
    fn optional(): SubSectionRequirement;
    fn parameter(name: &[]u8): SubSectionRequirement;
    fn isNever(): bool;
    fn isParameter(): bool;
}

export enum LinkKind {
    None,
    EnvironmentOverride,
    FallbackKey
}

export class Link {
    kind: LinkKind,
    target: &[]u8,
    fn none(): Link;
    fn envOverride(var_name: &[]u8): Link;
    fn fallbackKey(key_name: &[]u8): Link;
    fn envVarName(): (&[]u8)?;
    fn fallbackName(): (&[]u8)?;
}

export enum NoteKind {
    None,
    Informative,
    Deviation
}

export class Note {
    kind: NoteKind,
    text: &[]u8,
    fn none(): Note;
    fn informative(text: &[]u8): Note;
    fn deviation(text: &[]u8): Note;
    fn hasNote(): bool;
}

export enum ValueKind {
    Any,
    String,
    NonEmptyString,
    Boolean,
    Integer,
    UnsignedInteger,
    Path,
    Program,
    Color,
    DurationSeconds,
    DurationMillis,
    Time,
    Url,
    RefSpec,
    ObjectHash,
    Abbrev,
    Disambiguate,
    AutoCrlf,
    Eol,
    CheckStat,
    DiffAlgorithm,
    DiffRenames,
    MergeConflictStyle,
    LogAllRefUpdates,
    ProtocolVersion,
    SshVariant,
    SslVersion,
    ProxyAuthMethod,
    SharedRepository,
    FsyncMethod,
    UntrackedFiles,
    IgnoreSubmodules,
    TagOpt,
    PushDefault,
    GpgFormat,
    TrustMode
}

export enum AutoCrlf {
    False,
    True,
    Input
}

export enum Eol {
    Native,
    Lf,
    CrLf
}

export enum CheckStat {
    Default,
    Minimal
}

export enum DisambiguateKind {
    None,
    Commit,
    Committish,
    Tree,
    Treeish,
    Blob
}

export enum DiffAlgorithm {
    Myers,
    Minimal,
    Patience,
    Histogram
}

export enum DiffRenames {
    False,
    True,
    Copies
}

export enum MergeConflictStyle {
    Merge,
    Diff3,
    ZDiff3
}

export enum LogAllRefUpdates {
    False,
    True,
    Always
}

export enum ProtocolVersion {
    V0,
    V1,
    V2
}

export enum SshVariant {
    Auto,
    Ssh,
    Plink,
    Putty,
    TortoisePlink,
    Simple
}

export enum SslVersion {
    Default,
    SslV2,
    SslV3,
    TlsV1,
    TlsV1_0,
    TlsV1_1,
    TlsV1_2,
    TlsV1_3
}

export enum ProxyAuthMethod {
    AnyAuth,
    Basic,
    Digest,
    Negotiate,
    Ntlm
}

export enum PushDefault {
    Nothing,
    Current,
    Upstream,
    Tracking,
    Simple,
    Matching
}

export enum GpgFormat {
    OpenPgp,
    X509,
    Ssh
}

export enum UntrackedFilesMode {
    No,
    Normal,
    All
}

export enum IgnoreSubmodulesMode {
    None,
    Untracked,
    Dirty,
    All
}

export enum TagOpt {
    Auto,
    Tags,
    NoTags
}

export class AbbrevValue {
    is_auto: bool,
    is_no: bool,
    len: usize?,
    fn auto(): AbbrevValue;
    fn none(): AbbrevValue;
    fn fixed(len: usize): AbbrevValue;
}

export fn parseConfigBool(raw: &[]u8): bool?;
export fn parseConfigInt(raw: &[]u8): i64?;
export fn parseConfigUint(raw: &[]u8): u64?;
export fn parseObjectHash(raw: &[]u8): HashKind?;
export fn parseAbbrev(raw: &[]u8, hash_kind: HashKind): AbbrevValue?;
export fn parseDisambiguate(raw: &[]u8): DisambiguateKind?;
export fn parseAutoCrlf(raw: &[]u8): AutoCrlf?;
export fn parseEol(raw: &[]u8): Eol?;
export fn parseCheckStat(raw: &[]u8): CheckStat?;
export fn parseDiffAlgorithm(raw: &[]u8): DiffAlgorithm?;
export fn parseDiffRenames(raw: &[]u8): DiffRenames?;
export fn parseMergeConflictStyle(raw: &[]u8): MergeConflictStyle?;
export fn parseLogAllRefUpdates(raw: &[]u8): LogAllRefUpdates?;
export fn parseProtocolVersion(raw: &[]u8): ProtocolVersion?;
export fn parseSshVariant(raw: &[]u8): SshVariant?;
export fn parseSslVersion(raw: &[]u8): SslVersion?;
export fn parseProxyAuthMethod(raw: &[]u8): ProxyAuthMethod?;
export fn parsePushDefault(raw: &[]u8): PushDefault?;
export fn parseGpgFormat(raw: &[]u8): GpgFormat?;
export fn parseUntrackedFilesMode(raw: &[]u8): UntrackedFilesMode?;
export fn parseIgnoreSubmodulesMode(raw: &[]u8): IgnoreSubmodulesMode?;
export fn parseTagOpt(raw: &[]u8): TagOpt?;
export class KeySpec {
    section_name: &[]u8,
    parent_section: (&[]u8)?,
    name: &[]u8,
    value_kind: ValueKind,
    subsection: SubSectionRequirement,
    link: Link,
    default_val: (&[]u8)?,
    note: Note,
    fn make(section_name: &[]u8, name: &[]u8, value_kind: ValueKind): KeySpec;
    fn withParent(parent_section: &[]u8, section_name: &[]u8, name: &[]u8, value_kind: ValueKind): KeySpec;
    fn withSubsection(req: SubSectionRequirement): KeySpec;
    fn withEnvOverride(var_name: &[]u8): KeySpec;
    fn withFallback(key_name: &[]u8): KeySpec;
    fn withDefault(val: &[]u8): KeySpec;
    fn withNote(text: &[]u8): KeySpec;
    fn withDeviation(text: &[]u8): KeySpec;
    fn environmentOverride(): (&[]u8)?;
    fn defaultValue(): (&[]u8)?;
    fn logicalName(allocator: std.mem.Allocator): ([]u8)?;
    fn fullName(allocator: std.mem.Allocator, subsection_val: (&[]u8)?): ([]u8)?;
    fn enrichedAssignment(allocator: std.mem.Allocator, subsection_val: (&[]u8)?, value: &[]u8): ([]u8)?;
    fn validate(raw: &[]u8): GixError;
}

export fn validateByKind(kind: ValueKind, raw: &[]u8, key_name: &[]u8): GixError;
export class SectionInfo {
    name: &[]u8,
    parent: (&[]u8)?,
    keys: &[]KeySpec,
    sub_section_names: &[]&[]u8,
    fn findKey(key_name: &[]u8): KeySpec?;
    fn keyCount(): usize;
    fn hasSubSections(): bool;
}

export class CoreSection {
    ABBREV: KeySpec,
    AUTO_CRLF: KeySpec,
    ATTRIBUTES_FILE: KeySpec,
    BARE: KeySpec,
    BIG_FILE_THRESHOLD: KeySpec,
    CHECK_STAT: KeySpec,
    COMMENT_CHAR: KeySpec,
    COMMIT_GRAPH: KeySpec,
    COMPRESSION: KeySpec,
    DELTA_BASE_CACHE_LIMIT: KeySpec,
    DISAMBIGUATE: KeySpec,
    EDITOR: KeySpec,
    EOL: KeySpec,
    EXCLUDES_FILE: KeySpec,
    FILE_MODE: KeySpec,
    FSMONITOR: KeySpec,
    FSYNC: KeySpec,
    FSYNC_OBJECT_FILES: KeySpec,
    HOOKS_PATH: KeySpec,
    IGNORE_CASE: KeySpec,
    LOG_ALL_REF_UPDATES: KeySpec,
    LONG_PATHS: KeySpec,
    LOOSE_COMPRESSION: KeySpec,
    MULTI_PACK_INDEX: KeySpec,
    PACKED_GIT_LIMIT: KeySpec,
    PAGER: KeySpec,
    PRECOMPOSE_UNICODE: KeySpec,
    PROTECT_HFS: KeySpec,
    PROTECT_NTFS: KeySpec,
    QUOTE_PATH: KeySpec,
    REPOSITORY_FORMAT_VERSION: KeySpec,
    SAFE_CRLF: KeySpec,
    SHARED_REPOSITORY: KeySpec,
    SPARSE_CHECKOUT: KeySpec,
    SPARSE_CHECKOUT_CONE: KeySpec,
    SPLIT_INDEX: KeySpec,
    SSH_COMMAND: KeySpec,
    SYMLINKS: KeySpec,
    TRUST_STAT: KeySpec,
    UNTRACKED_CACHE: KeySpec,
    WORKTREE: KeySpec,
    KEYS: [41]KeySpec,
    fn info(): SectionInfo;
}

export class GitoxideSection {
    AUTHOR_NAME_FALLBACK: KeySpec,
    AUTHOR_EMAIL_FALLBACK: KeySpec,
    COMMITTER_NAME_FALLBACK: KeySpec,
    COMMITTER_EMAIL_FALLBACK: KeySpec,
    COMMIT_AUTHOR_DATE: KeySpec,
    COMMIT_COMMITTER_DATE: KeySpec,
    CORE_DEFAULT_BRANCH_NAME: KeySpec,
    CORE_REFS_NAMESPACE: KeySpec,
    CORE_SHALLOW_FILE: KeySpec,
    CORE_USE_REPLACE_REFS: KeySpec,
    CORE_EXTERNAL_COMMAND_STDERR: KeySpec,
    CORE_DELTA_CACHE_LIMIT: KeySpec,
    CORE_OBJECT_CACHE_LIMIT: KeySpec,
    CREDENTIALS_TERMINAL_PROMPT: KeySpec,
    CREDENTIALS_PROTOCOL_DEBUG: KeySpec,
    HTTP_PROXY: KeySpec,
    HTTPS_PROXY: KeySpec,
    HTTP_ALL_PROXY: KeySpec,
    HTTP_NO_PROXY: KeySpec,
    HTTP_CONNECT_TIMEOUT: KeySpec,
    HTTP_VERBOSE: KeySpec,
    HTTP_SSL_NO_VERIFY: KeySpec,
    HTTP_SSL_CA_INFO: KeySpec,
    OBJECTS_CACHE_LIMIT: KeySpec,
    OBJECTS_NO_REPLACE: KeySpec,
    OBJECTS_REPLACE_REF_BASE: KeySpec,
    PATH_AUTHOR_IDENTITY: KeySpec,
    SSH_COMMAND_WITHOUT_SHELL_FALLBACK: KeySpec,
    TRACE_PACKET: KeySpec,
    USER_AGENT: KeySpec,
    USER_EMAIL_FALLBACK: KeySpec,
    ALLOW_PROTOCOL_FROM_USER: KeySpec,
    KEYS: [32]KeySpec,
    SUBSECTIONS: [11]&[]u8,
    fn info(): SectionInfo;
}

export class BranchSection {
    MERGE: KeySpec,
    PUSH_REMOTE: KeySpec,
    REMOTE: KeySpec,
    REBASE: KeySpec,
    AUTO_SETUP_MERGE: KeySpec,
    AUTO_SETUP_REBASE: KeySpec,
    KEYS: [6]KeySpec,
    fn info(): SectionInfo;
}

export class RemoteSection {
    URL: KeySpec,
    PUSH_URL: KeySpec,
    FETCH: KeySpec,
    PUSH: KeySpec,
    TAG_OPT: KeySpec,
    PUSH_DEFAULT: KeySpec,
    PRUNE: KeySpec,
    PRUNE_TAGS: KeySpec,
    MIRROR: KeySpec,
    PARTIAL_CLONE_FILTER: KeySpec,
    PROMISOR: KeySpec,
    KEYS: [11]KeySpec,
    fn info(): SectionInfo;
}

export class UserSection {
    NAME: KeySpec,
    EMAIL: KeySpec,
    SIGNING_KEY: KeySpec,
    USE_CONFIG_ONLY: KeySpec,
    KEYS: [4]KeySpec,
    fn info(): SectionInfo;
}

export class AuthorSection {
    NAME: KeySpec,
    EMAIL: KeySpec,
    KEYS: [2]KeySpec,
    fn info(): SectionInfo;
}

export class CommitterSection {
    NAME: KeySpec,
    EMAIL: KeySpec,
    KEYS: [2]KeySpec,
    fn info(): SectionInfo;
}

export class CommitSection {
    GPG_SIGN: KeySpec,
    TEMPLATE: KeySpec,
    VERBOSE: KeySpec,
    KEYS: [3]KeySpec,
    fn info(): SectionInfo;
}

export class InitSection {
    DEFAULT_BRANCH: KeySpec,
    TEMPLATE_DIR: KeySpec,
    KEYS: [2]KeySpec,
    fn info(): SectionInfo;
}

export class CheckoutSection {
    WORKERS: KeySpec,
    THRESHOLD_FOR_PARALLELISM: KeySpec,
    DEFAULT_REMOTE: KeySpec,
    GUESS: KeySpec,
    KEYS: [4]KeySpec,
    fn info(): SectionInfo;
}

export class CloneSection {
    DEFAULT_REMOTE_NAME: KeySpec,
    REJECT_SHALLOW: KeySpec,
    KEYS: [2]KeySpec,
    fn info(): SectionInfo;
}

export class FetchSection {
    NEGOTIATION_ALGORITHM: KeySpec,
    PRUNE: KeySpec,
    PRUNE_TAGS: KeySpec,
    RECURSE_SUBMODULES: KeySpec,
    WRITE_COMMIT_GRAPH: KeySpec,
    PARALLEL: KeySpec,
    SHALLOW_SUBMODULES: KeySpec,
    KEYS: [7]KeySpec,
    fn info(): SectionInfo;
}

export class PushSection {
    DEFAULT: KeySpec,
    AUTO_SETUP_REMOTE: KeySpec,
    FOLLOW_TAGS: KeySpec,
    GPG_SIGN: KeySpec,
    KEYS: [4]KeySpec,
    fn info(): SectionInfo;
}

export class DiffSection {
    ALGORITHM: KeySpec,
    RENAMES: KeySpec,
    RENAME_LIMIT: KeySpec,
    CONTEXT: KeySpec,
    IGNORE_SUBMODULES: KeySpec,
    EXTERNAL: KeySpec,
    DRIVER_COMMAND: KeySpec,
    DRIVER_BINARY: KeySpec,
    DRIVER_TEXTCONV: KeySpec,
    DRIVER_CACHE_TEXTCONV: KeySpec,
    DRIVER_XFUNCNAME: KeySpec,
    KEYS: [11]KeySpec,
    fn info(): SectionInfo;
}

export class MergeSection {
    CONFLICT_STYLE: KeySpec,
    RENORMALIZE: KeySpec,
    RENAME_LIMIT: KeySpec,
    FF: KeySpec,
    DRIVER_NAME: KeySpec,
    DRIVER_DRIVER: KeySpec,
    DRIVER_RECURSIVE: KeySpec,
    KEYS: [7]KeySpec,
    fn info(): SectionInfo;
}

export class HttpSection {
    PROXY: KeySpec,
    PROXY_AUTH_METHOD: KeySpec,
    USER_AGENT: KeySpec,
    EXTRA_HEADER: KeySpec,
    FOLLOW_REDIRECTS: KeySpec,
    LOW_SPEED_LIMIT: KeySpec,
    LOW_SPEED_TIME: KeySpec,
    SSL_CA_INFO: KeySpec,
    SSL_VERIFY: KeySpec,
    SSL_VERSION: KeySpec,
    VERSION: KeySpec,
    POST_BUFFER: KeySpec,
    SCHANNEL_CHECK_REVOKE: KeySpec,
    KEYS: [13]KeySpec,
    fn info(): SectionInfo;
}

export class SshSection {
    VARIANT: KeySpec,
    KEYS: [1]KeySpec,
    fn info(): SectionInfo;
}

export class ProtocolSection {
    VERSION: KeySpec,
    ALLOW: KeySpec,
    KEYS: [2]KeySpec,
    fn info(): SectionInfo;
}

export class ExtensionsSection {
    OBJECT_FORMAT: KeySpec,
    WORKTREE_CONFIG: KeySpec,
    RELATIVE_WORKTREES: KeySpec,
    PARTIAL_CLONE: KeySpec,
    REF_STORAGE: KeySpec,
    PRECIUS_OBJECTS: KeySpec,
    KEYS: [6]KeySpec,
    fn info(): SectionInfo;
}

export class SafeSection {
    DIRECTORY: KeySpec,
    KEYS: [1]KeySpec,
    fn info(): SectionInfo;
}

export class StatusSection {
    SHOW_UNTRACKED_FILES: KeySpec,
    IGNORE_SUBMODULES: KeySpec,
    RELATIVE_PATHS: KeySpec,
    KEYS: [3]KeySpec,
    fn info(): SectionInfo;
}

export class PackSection {
    INDEX_VERSION: KeySpec,
    THREADS: KeySpec,
    USE_BITMAP_INDEX: KeySpec,
    WRITE_REVERSE_INDEX: KeySpec,
    WINDOW: KeySpec,
    DEPTH: KeySpec,
    KEYS: [6]KeySpec,
    fn info(): SectionInfo;
}

export class IndexSection {
    THREADS: KeySpec,
    SKIP_HASH: KeySpec,
    MANY_FILES: KeySpec,
    SPARSE: KeySpec,
    VERSION: KeySpec,
    KEYS: [5]KeySpec,
    fn info(): SectionInfo;
}

export class UrlSection {
    INSTEAD_OF: KeySpec,
    PUSH_INSTEAD_OF: KeySpec,
    KEYS: [2]KeySpec,
    fn info(): SectionInfo;
}

export class CredentialSection {
    HELPER: KeySpec,
    USERNAME: KeySpec,
    USE_HTTP_PATH: KeySpec,
    KEYS: [3]KeySpec,
    fn info(): SectionInfo;
}

export class SubmoduleSection {
    ACTIVE: KeySpec,
    URL: KeySpec,
    PATH: KeySpec,
    BRANCH: KeySpec,
    IGNORE: KeySpec,
    UPDATE: KeySpec,
    SHALLOW: KeySpec,
    FETCH_RECURSE_SUBMODULES: KeySpec,
    KEYS: [8]KeySpec,
    fn info(): SectionInfo;
}

export class GpgSection {
    FORMAT: KeySpec,
    PROGRAM: KeySpec,
    MIN_TRUST_LEVEL: KeySpec,
    SSH_PROGRAM: KeySpec,
    SSH_ALLOWED_SIGNERS_FILE: KeySpec,
    SSH_REVOCATION_FILE: KeySpec,
    SSH_DEFAULT_KEY_COMMAND: KeySpec,
    X509_PROGRAM: KeySpec,
    KEYS: [8]KeySpec,
    fn info(): SectionInfo;
}

export class NotesSection {
    DISPLAY_REF: KeySpec,
    NOTES_REF: KeySpec,
    REWRITE_MODE: KeySpec,
    REWRITE_REF: KeySpec,
    KEYS: [4]KeySpec,
    fn info(): SectionInfo;
}

export class MailmapSection {
    FILE: KeySpec,
    BLOB: KeySpec,
    KEYS: [2]KeySpec,
    fn info(): SectionInfo;
}

export class FsMonitorSection {
    ALLOW_REMOTE: KeySpec,
    SOCKET_DIR: KeySpec,
    KEYS: [2]KeySpec,
    fn info(): SectionInfo;
}

export class WorktreeSection {
    GUESS_REMOTE: KeySpec,
    USE_RELATIVE_PATHS: KeySpec,
    KEYS: [2]KeySpec,
    fn info(): SectionInfo;
}

export class ConfigTree {
    fn allSections(): [30]SectionInfo;
    fn findSection(section_name: &[]u8): SectionInfo?;
    fn findKey(section_name: &[]u8, key_name: &[]u8): KeySpec?;
    fn validateKeyValue(section_name: &[]u8, key_name: &[]u8, raw_value: &[]u8): GixError;
}

export enum ConfigSourceKind {
    System,
    GitInstallation,
    UserGlobal,
    Local,
    Worktree,
    Env,
    Cli,
    Api
}

export class ParsedKeyParts {
    section: &[]u8,
    subsection: (&[]u8)?,
    key: &[]u8,
}

export fn splitConfigKey(full_key: &[]u8): ParsedKeyParts?;
export class ConfigOverride {
    section: &[]u8,
    subsection: (&[]u8)?,
    key: &[]u8,
    value: &[]u8,
    fn parse(assignment: &[]u8): ConfigOverride?;
}

export fn unescapeConfigValue(allocator: std.mem.Allocator, raw: &[]u8): ([]u8)?;
export fn parseSectionHeader(line: &[]u8): ConfigCacheSectionRes1?;
export fn parseGitConfigBytes(allocator: std.mem.Allocator, data: &[]u8, source: ConfigSourceKind, entries: &mut GixList<ConfigKV>): GixError;
export class FsCapabilities {
    precompose_unicode: bool,
    ignore_case: bool,
    executable_bit: bool,
    symlink: bool,
    fn defaultPosix(): FsCapabilities;
    fn fromConfigFlags(flags: &RepoConfigFlags): FsCapabilities;
}

export class UserSettings {
    name: (&[]u8)?,
    email: (&[]u8)?,
    signing_key: (&[]u8)?,
    use_config_only: bool,
}

export class DiffSettings {
    algorithm: DiffAlgorithm,
    renames: DiffRenames,
    rename_limit: usize,
    context_lines: usize,
    external: (&[]u8)?,
}

export class MergeSettings {
    conflict_style: MergeConflictStyle,
    renormalize: bool,
    rename_limit: usize?,
}

export class FetchSettings {
    prune: bool,
    prune_tags: bool,
    parallel: usize,
    write_commit_graph: bool,
    negotiation_algorithm: &[]u8,
}

export class PushSettings {
    default_mode: PushDefault,
    auto_setup_remote: bool,
    follow_tags: bool,
}

export class HttpSettings {
    proxy: (&[]u8)?,
    user_agent: (&[]u8)?,
    ssl_verify: bool,
    ssl_ca_info: (&[]u8)?,
    low_speed_limit: u64,
    low_speed_time: u64,
    post_buffer: u64,
    follow_redirects: &[]u8,
}

export class SshSettings {
    command: (&[]u8)?,
    variant: SshVariant,
}

export class ExtensionsSettings {
    object_format: HashKind,
    worktree_config: bool,
    relative_worktrees: bool,
    partial_clone: (&[]u8)?,
    ref_storage: &[]u8,
}

export class StatusSettings {
    show_untracked_files: UntrackedFilesMode,
    relative_paths: bool,
}

export class PackSettings {
    index_version: u32,
    threads: usize,
    use_bitmaps: bool,
    write_reverse_index: bool,
}

export class IndexSettings {
    skip_hash: bool,
    many_files: bool,
    sparse: bool,
    version: u32?,
}

export class CacheInitOptions {
    load_system: bool,
    load_global: bool,
    load_local: bool,
    load_worktree: bool,
    load_env: bool,
    follow_includes: bool,
    max_include_depth: u8,
    strict_validation: bool,
    fn default(): CacheInitOptions;
    fn isolated(): CacheInitOptions;
    fn fromPermissions(perms: RepoPermissions): CacheInitOptions;
}

export fn lookupLastEntry(entries: &[]ConfigKV, section: &[]u8, subsection: (&[]u8)?, key: &[]u8): (&[]u8)?;
export fn lookupAllEntries(allocator: std.mem.Allocator, entries: &[]ConfigKV, section: &[]u8, subsection: (&[]u8)?, key: &[]u8): GixList<[]const u8>;
export fn appendEntry(allocator: std.mem.Allocator, entries: &mut GixList<ConfigKV>, section: &[]u8, subsection: (&[]u8)?, key: &[]u8, value: &[]u8, source: ConfigSourceKind): GixError;
export fn applyOverrides(allocator: std.mem.Allocator, entries: &mut GixList<ConfigKV>, overrides: &[]&[]u8, source: ConfigSourceKind): GixError;
export fn applyEnvConfigCount(allocator: std.mem.Allocator, entries: &mut GixList<ConfigKV>): GixError;
export fn loadConfigFileIfExists(allocator: std.mem.Allocator, path: &[]u8, source: ConfigSourceKind, entries: &mut GixList<ConfigKV>): GixError;
export fn incubateConfigFlags(allocator: std.mem.Allocator, entries: &[]ConfigKV, flags: &mut RepoConfigFlags): GixError;
export fn isSafeDirectory(entries: &[]ConfigKV, repo_dir: &[]u8): bool;
export fn formatConfigEntries(allocator: std.mem.Allocator, entries: &[]ConfigKV): ([]u8)?;
export fn readUserSettings(entries: &[]ConfigKV): UserSettings;
export fn readDiffSettings(entries: &[]ConfigKV): DiffSettings;
export fn readMergeSettings(entries: &[]ConfigKV): MergeSettings;
export fn readFetchSettings(entries: &[]ConfigKV): FetchSettings;
export fn readPushSettings(entries: &[]ConfigKV): PushSettings;
export fn readHttpSettings(entries: &[]ConfigKV): HttpSettings;
export fn readSshSettings(entries: &[]ConfigKV): SshSettings;
export fn readExtensionsSettings(entries: &[]ConfigKV): ExtensionsSettings;
export fn readStatusSettings(entries: &[]ConfigKV): StatusSettings;
export fn readPackSettings(entries: &[]ConfigKV): PackSettings;
export fn readIndexSettings(entries: &[]ConfigKV): IndexSettings;
export class ConfigCacheSectionRes1 {
    section: &[]u8,
    subsection: (&[]u8)?,
}

export enum CredentialHelperKind {
    BuiltinOrShortName,
    ShellCommand,
    ExecutablePath
}

export class CredentialHelper {
    kind: CredentialHelperKind,
    spec: &[]u8,
    use_http_path: bool,
    username: (&[]u8)?,
    fn parse(raw: &[]u8, use_http_path: bool, username: (&[]u8)?): CredentialHelper;
}

export class CredentialHelperCascade {
    helpers: GixList<CredentialHelper>,
    use_http_path: bool,
    username: (&[]u8)?,
    terminal_prompt: bool,
    fn empty(): CredentialHelperCascade;
    fn len(): usize;
    fn isEmpty(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn credentialUrlMatches(pattern: &[]u8, target_url: &[]u8): bool;
export fn resolveCredentialHelpers(allocator: std.mem.Allocator, entries: &[]ConfigKV, target_url: (&[]u8)?): CredentialHelperCascade;
export class Snapshot {
    repo: &Repository,
    fn fromRepo(repo: &Repository): Snapshot;
    fn entries(): &[]ConfigKV;
    fn entryCount(): usize;
    fn rawValue(section: &[]u8, subsection: (&[]u8)?, key: &[]u8): (&[]u8)?;
    fn rawValueByKey(full_key: &[]u8): (&[]u8)?;
    fn rawValueBySpec(spec: KeySpec, subsection: (&[]u8)?): (&[]u8)?;
    fn boolean(full_key: &[]u8): bool?;
    fn booleanBy(section: &[]u8, subsection: (&[]u8)?, key: &[]u8): bool?;
    fn booleanBySpec(spec: KeySpec, subsection: (&[]u8)?): bool?;
    fn booleanOr(full_key: &[]u8, default_val: bool): bool;
    fn integer(full_key: &[]u8): i64?;
    fn integerBy(section: &[]u8, subsection: (&[]u8)?, key: &[]u8): i64?;
    fn integerBySpec(spec: KeySpec, subsection: (&[]u8)?): i64?;
    fn integerOr(full_key: &[]u8, default_val: i64): i64;
    fn uinteger(full_key: &[]u8): u64?;
    fn string(full_key: &[]u8): (&[]u8)?;
    fn stringBy(section: &[]u8, subsection: (&[]u8)?, key: &[]u8): (&[]u8)?;
    fn stringBySpec(spec: KeySpec, subsection: (&[]u8)?): (&[]u8)?;
    fn stringOr(full_key: &[]u8, default_val: &[]u8): &[]u8;
    fn strings(allocator: std.mem.Allocator, full_key: &[]u8): GixList<[]const u8>;
    fn stringsBy(allocator: std.mem.Allocator, section: &[]u8, subsection: (&[]u8)?, key: &[]u8): GixList<[]const u8>;
    fn path(full_key: &[]u8): (&[]u8)?;
    fn trustedPath(full_key: &[]u8): (&[]u8)?;
    fn hasSection(section: &[]u8, subsection: (&[]u8)?): bool;
    fn subsectionNames(allocator: std.mem.Allocator, section: &[]u8): GixList<[]const u8>;
    fn credentialHelpers(allocator: std.mem.Allocator, target_url: (&[]u8)?): CredentialHelperCascade;
    fn isSafeDirectory(repo_dir: &[]u8): bool;
    fn userSettings(): UserSettings;
    fn diffSettings(): DiffSettings;
    fn mergeSettings(): MergeSettings;
    fn fetchSettings(): FetchSettings;
    fn pushSettings(): PushSettings;
    fn httpSettings(): HttpSettings;
    fn sshSettings(): SshSettings;
    fn extensionsSettings(): ExtensionsSettings;
    fn statusSettings(): StatusSettings;
    fn packSettings(): PackSettings;
    fn indexSettings(): IndexSettings;
    fn format(allocator: std.mem.Allocator): ([]u8)?;
}

export class CommitRollback {
    repo: &mut Repository,
    saved_entries: GixList<ConfigKV>,
    active: bool,
    fn rollback(_: auto): GixError;
    fn forget(_: auto);
}

export fn cloneConfigEntries(allocator: std.mem.Allocator, src: &[]ConfigKV): GixList<ConfigKV>?;
export fn freeConfigList(allocator: std.mem.Allocator, list: &mut GixList<ConfigKV>);
export class SnapshotMut {
    repo: &mut Repository,
    staged: GixList<ConfigKV>,
    dirty: bool,
    fn fromRepo(repo: &mut Repository): SnapshotMut?;
    fn setRawValue(_: auto, full_key: &[]u8, value: &[]u8): GixError;
    fn setRawValueBy(_: auto, section: &[]u8, subsection: (&[]u8)?, key: &[]u8, value: &[]u8): GixError;
    fn setBoolean(_: auto, full_key: &[]u8, value: bool): GixError;
    fn setInteger(_: auto, full_key: &[]u8, value: i64): GixError;
    fn removeValue(_: auto, full_key: &[]u8): bool;
    fn removeSection(_: auto, section: &[]u8, subsection: (&[]u8)?): bool;
    fn commit(_: auto): GixError;
    fn commitAutoRollback(_: auto): ConfigSnapshotRollbackRes1;
    fn writeToDisk(_: auto): GixError;
    fn forget(_: auto);
}

export class ConfigSnapshotRollbackRes1 {
    rollback: CommitRollback?,
    err: GixError,
}

export class ConfigPermissions {
    system: bool,
    git: bool,
    user: bool,
    env: bool,
    includes: bool,
    git_binary: bool,
    fn all(): ConfigPermissions;
    fn isolated(): ConfigPermissions;
    fn secure(): ConfigPermissions;
}

export class EnvironmentPermissions {
    git_dir: Permission,
    xdg_config_home: Permission,
    home: Permission,
    http_transport: Permission,
    identity: Permission,
    objects: Permission,
    ssh_prefix: Permission,
    fn all(): EnvironmentPermissions;
    fn isolated(): EnvironmentPermissions;
}

export class Permissions {
    env: EnvironmentPermissions,
    config: ConfigPermissions,
    git_dir_trust: Trust,
    fn all(): Permissions;
    fn isolated(): Permissions;
    fn secure(): Permissions;
    fn toRepoPermissions(): RepoPermissions;
}

export class Isolated {
    fn permissions(): Permissions;
    fn openOptions(): OpenOptions;
}

export class OpenOptions {
    permissions: Permissions,
    strict_config: bool,
    lossy_config: bool,
    open_path_as_is: bool,
    check_safe_directory: bool,
    cli_overrides: &[]&[]u8,
    api_overrides: &[]&[]u8,
    object_store_slots: usize,
    git_dir_trust_override: Trust?,
    fn default(): OpenOptions;
    fn isolated(): OpenOptions;
    fn withStrictConfig(strict: bool): OpenOptions;
    fn withOpenPathAsIs(as_is: bool): OpenOptions;
    fn withCliOverrides(overrides: &[]&[]u8): OpenOptions;
    fn withConfigOverrides(overrides: &[]&[]u8): OpenOptions;
    fn withPermissions(perms: Permissions): OpenOptions;
    fn withTrust(trust: Trust): OpenOptions;
}

export class RepoResult {
    repo: Repository?,
    err: GixError,
    fn ok(repo: Repository): RepoResult;
    fn fail(err: GixError): RepoResult;
    fn isOk(): bool;
}

export class ThreadSafeRepoResult {
    repo: ThreadSafeRepository?,
    err: GixError,
    fn ok(repo: ThreadSafeRepository): ThreadSafeRepoResult;
    fn fail(err: GixError): ThreadSafeRepoResult;
    fn isOk(): bool;
}

export class ResolvedGitPaths {
    git_dir: []u8,
    work_dir: ([]u8)?,
    common_dir: ([]u8)?,
    kind: RepositoryKind,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn isGitDir(allocator: std.mem.Allocator, path: &[]u8): bool;
export fn parseDotGitFile(allocator: std.mem.Allocator, dot_git_file: &[]u8): ([]u8)?;
export fn resolveCommonDir(allocator: std.mem.Allocator, git_dir: &[]u8): ([]u8)?;
export fn resolveGitPaths(allocator: std.mem.Allocator, path: &[]u8, open_as_is: bool): OpenPathsRes1;
export fn validateRepoFormat(repo: &Repository): GixError;
export fn openOpts(allocator: std.mem.Allocator, path: &[]u8, opts: OpenOptions): RepoResult;
export fn open(allocator: std.mem.Allocator, path: &[]u8): RepoResult;
export fn openThreadSafeOpts(allocator: std.mem.Allocator, path: &[]u8, opts: OpenOptions): ThreadSafeRepoResult;
export fn openThreadSafe(allocator: std.mem.Allocator, path: &[]u8): ThreadSafeRepoResult;
export fn isAtCeiling(current_dir: &[]u8, ceilings: &[]&[]u8): bool;
export fn discoverPath(allocator: std.mem.Allocator, start_dir: &[]u8, opts: DiscoverOptions): OpenPathRes2;
export fn discoverOpts(allocator: std.mem.Allocator, start_dir: &[]u8, opts: DiscoverOptions): RepoResult;
export fn discover(allocator: std.mem.Allocator, start_dir: &[]u8): RepoResult;
export fn discoverWithEnvironmentOverridesOpts(allocator: std.mem.Allocator, start_dir: &[]u8, opts: DiscoverOptions): RepoResult;
export fn createWithOpts(allocator: std.mem.Allocator, directory: &[]u8, opts: CreateOptions): RepoResult;
export fn init(allocator: std.mem.Allocator, directory: &[]u8): RepoResult;
export fn initBare(allocator: std.mem.Allocator, directory: &[]u8): RepoResult;
export fn create(allocator: std.mem.Allocator, directory: &[]u8, kind: CreateKind): RepoResult;
export class OpenPathsRes1 {
    paths: ResolvedGitPaths?,
    err: GixError,
}

export class OpenPathRes2 {
    path: ([]u8)?,
    err: GixError,
}

export enum CreateKind {
    Bare,
    WithWorktree
}

export class CreateOptions {
    destination_must_be_empty: bool,
    fs_caps: FsCapabilities?,
    object_hash: HashKind?,
    initial_branch: (&[]u8)?,
    fn defaults(): CreateOptions;
    fn strictEmpty(): CreateOptions;
}

export class CreatedRepoPaths {
    git_dir: []u8,
    work_dir: ([]u8)?,
    capabilities: FsCapabilities,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn probeFsCapabilities(allocator: std.mem.Allocator, dir_path: &[]u8): FsCapabilities;
export fn createRepositoryOnDisk(allocator: std.mem.Allocator, directory: &[]u8, kind: CreateKind, options: CreateOptions): CreateDiskRes;
export fn initRepository(allocator: std.mem.Allocator, directory: &[]u8): InitRepoRes;
export fn initBareRepository(allocator: std.mem.Allocator, directory: &[]u8): InitRepoRes;
export fn initRepositoryOpts(allocator: std.mem.Allocator, directory: &[]u8, kind: CreateKind, create_opts: CreateOptions, open_opts: OpenOptions): InitRepoRes;
export class DiscoverOptions {
    ceiling_dirs: GixList<[]const u8>,
    match_ceiling_dir_or_error: bool,
    cross_fs: bool,
    required_kind: RepositoryKind?,
    fn defaults(): DiscoverOptions;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn discoverRepository(allocator: std.mem.Allocator, directory: &[]u8): InitRepoRes;
export fn discoverRepositoryOpts(allocator: std.mem.Allocator, directory: &[]u8, discover_opts: &DiscoverOptions, open_opts: OpenOptions): InitRepoRes;
export fn discoverWithEnvironmentOverrides(allocator: std.mem.Allocator, directory: &[]u8): InitRepoRes;
export enum AttributeValueKind {
    Set,
    Unset,
    Value,
    Unspecified
}

export class AttributeEntry {
    pattern: []u8,
    attr_name: []u8,
    value_kind: AttributeValueKind,
    value: ([]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class AttributeStack {
    repo: &Repository,
    excludes: ExcludesStack?,
    entries: GixList<AttributeEntry>,
    fn init(repo: &Repository, include_excludes: bool): AttributeStack;
    fn isExcluded(rela_path: &[]u8, is_dir: bool): bool;
    fn lookupAttribute(rela_path: &[]u8, attr_name: &[]u8): AttributeValueKind;
    fn deinit(_: auto);
}

export fn idFindObject(id_handle: &Id): ObjectResult;
export fn idTryFindObject(id_handle: &Id): ObjectResult;
export fn idHeader(id_handle: &Id): HeaderResult;
export fn idShorten(allocator: std.mem.Allocator, id_handle: &Id, min_hex_len: usize): ShortIdRes;
export class OwnedOrStaticInterrupt {
    local: InterruptFlag?,
    use_global: bool,
    fn global(): OwnedOrStaticInterrupt;
    fn owned(flag: InterruptFlag): OwnedOrStaticInterrupt;
    fn isInterrupted(): bool;
    fn trigger(_: auto);
}

export fn isDirToMode(is_dir: bool): u32;
export class CreateDiskRes {
    paths: CreatedRepoPaths?,
    err: GixError,
}

export class InitRepoRes {
    repo: Repository?,
    err: GixError,
    fn isOk(): bool;
}

export class ShortIdRes {
    prefix: ([]u8)?,
    err: GixError,
}

export class ActorSignature {
    name: &[]u8,
    email: &[]u8,
    time_seconds: i64,
    offset_seconds: i32,
    fn init(name: &[]u8, email: &[]u8, time_seconds: i64, offset_seconds: i32): ActorSignature;
    fn parse(raw: &[]u8): ActorSignature?;
    fn format(allocator: std.mem.Allocator): ([]u8)?;
}

export fn parseTzOffset(tz_str: &[]u8): i32;
export fn encodeLooseObjectBytes(allocator: std.mem.Allocator, kind: ObjectKind, payload: &[]u8): ([]u8)?;
export fn computeObjectIdForBytes(hash_kind: HashKind, kind: ObjectKind, payload: &[]u8): ObjectId;
export class DecodedLooseObject {
    kind: ObjectKind,
    size: u64,
    payload_offset: usize,
}

export fn decodeLooseObjectHeader(raw: &[]u8): DecodedLooseObject?;
export fn looseObjectPath(allocator: std.mem.Allocator, common_dir: &[]u8, id: ObjectId): ([]u8)?;
export class RawObjectResult {
    obj: ObjectDetached?,
    err: GixError,
    fn ok(obj: ObjectDetached): RawObjectResult;
    fn notFound(): RawObjectResult;
    fn fail(err: GixError): RawObjectResult;
    fn isOk(): bool;
}

export class HeaderResult {
    header: ObjectHeader?,
    err: GixError,
    fn ok(hdr: ObjectHeader): HeaderResult;
    fn notFound(): HeaderResult;
    fn fail(err: GixError): HeaderResult;
    fn isOk(): bool;
}

export fn findObjectDetached(repo: &Repository, id: ObjectId): RawObjectResult;
export fn findObjectHeader(repo: &Repository, id: ObjectId): HeaderResult;
export fn hasObjectInRepo(repo: &Repository, id: ObjectId): bool;
export fn writeObjectToRepo(repo: &mut Repository, kind: ObjectKind, payload: &[]u8): ObjectCoreIdRes1;
export class ParsedTag {
    target_id: ObjectId,
    target_kind: ObjectKind,
    name: &[]u8,
    tagger: ActorSignature?,
    message: &[]u8,
    pgp_signature: (&[]u8)?,
}

export fn parseTagData(data: &[]u8): ParsedTag?;
export fn encodeTagBytes(allocator: std.mem.Allocator, target_id: ObjectId, target_kind: ObjectKind, tag_name: &[]u8, tagger: ActorSignature?, message: &[]u8): ([]u8)?;
export class Blob {
    id: ObjectId,
    data: []u8,
    repo: &Repository,
    fn init(id: ObjectId, data: []u8, repo: &Repository): Blob;
    fn size(): usize;
    fn isEmpty(): bool;
    fn isBinary(): bool;
    fn lineCount(): usize;
    fn lines(allocator: std.mem.Allocator): GixList<[]const u8>;
    fn idHandle(): Id;
    fn detach(): ObjectDetached;
    fn deinit(_: auto);
}

export class Tag {
    id: ObjectId,
    data: []u8,
    repo: &Repository,
    fn init(id: ObjectId, data: []u8, repo: &Repository): Tag;
    fn decode(): ParsedTag?;
    fn name(): (&[]u8)?;
    fn targetId(): ObjectId?;
    fn targetKind(): ObjectKind?;
    fn tagger(): ActorSignature?;
    fn message(): (&[]u8)?;
    fn pgpSignature(): (&[]u8)?;
    fn idHandle(): Id;
    fn detach(): ObjectDetached;
    fn deinit(_: auto);
}

export class ObjectResult {
    object: Object?,
    err: GixError,
    fn ok(obj: Object): ObjectResult;
    fn fail(err: GixError): ObjectResult;
    fn isOk(): bool;
}

export fn extractCommitTreeId(commit_data: &[]u8): ObjectId?;
export class Object {
    id: ObjectId,
    kind: ObjectKind,
    data: []u8,
    repo: &Repository,
    fn init(id: ObjectId, kind: ObjectKind, data: []u8, repo: &Repository): Object;
    fn fromDetached(det: ObjectDetached, repo: &Repository): Object;
    fn size(): usize;
    fn header(): ObjectHeader;
    fn idHandle(): Id;
    fn shortId(): Prefix;
    fn detach(): ObjectDetached;
    fn tryIntoBlob(): Blob?;
    fn tryIntoTag(): Tag?;
    fn peelTagsToEnd(): ObjectResult;
    fn peelToKind(target_kind: ObjectKind): ObjectResult;
    fn peelToId(target_kind: ObjectKind): ObjectCoreIdRes1;
    fn deinit(_: auto);
}

export class ObjectCoreIdRes1 {
    id: ObjectId?,
    err: GixError,
}

export enum TreeEntryMode {
    Tree,
    Blob,
    BlobExecutable,
    Link,
    Commit
}

export class TreeEntryRef {
    mode: TreeEntryMode,
    filename: &[]u8,
    oid: ObjectId,
    fn isTree(): bool;
    fn isBlob(): bool;
    fn isLink(): bool;
    fn isCommit(): bool;
}

export class TreeEntry {
    mode: TreeEntryMode,
    filename: []u8,
    oid: ObjectId,
    repo: &Repository,
    fn idHandle(): Id;
    fn object(): ObjectResult;
    fn deinit(_: auto);
}

export class TreeIter {
    data: &[]u8,
    pos: usize,
    hash_kind: HashKind,
    fn init(data: &[]u8, hash_kind: HashKind): TreeIter;
    fn next(_: auto): TreeEntryRef?;
    fn reset(_: auto);
}

export fn compareTreeEntryNames(a_name: &[]u8, a_is_tree: bool, b_name: &[]u8, b_is_tree: bool): Ordering;
export fn encodeTreeBytes(allocator: std.mem.Allocator, entries: &[]TreeEntryRef): ([]u8)?;
export class Tree {
    id: ObjectId,
    data: []u8,
    repo: &Repository,
    fn init(id: ObjectId, data: []u8, repo: &Repository): Tree;
    fn iter(): TreeIter;
    fn isEmpty(): bool;
    fn entryCount(): usize;
    fn findEntry(filename: &[]u8): TreeEntryRef?;
    fn lookupEntryByPath(rel_path: &[]u8): ObjectTreeEntryRes1;
    fn idHandle(): Id;
    fn deinit(_: auto);
}

export enum TreeTraverseOrder {
    DepthFirst,
    BreadthFirst
}

export class RecordedTreeEntry {
    path: []u8,
    mode: TreeEntryMode,
    oid: ObjectId,
}

export class TreeRecorder {
    records: GixList<RecordedTreeEntry>,
    include_trees: bool,
    fn init(include_trees: bool): TreeRecorder;
    fn len(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn traverseTree(tree: &Tree, include_trees: bool): struct { recorder: TreeRecorder, err: GixError };
export class FlatEditEntry {
    path: []u8,
    mode: TreeEntryMode,
    oid: ObjectId,
}

export class TreeEditor {
    repo: &mut Repository,
    entries: GixList<FlatEditEntry>,
    fn empty(repo: &mut Repository): TreeEditor;
    fn fromTree(repo: &mut Repository, tree: &Tree): struct { editor: TreeEditor, err: GixError };
    fn upsert(_: auto, rel_path: &[]u8, mode: TreeEntryMode, oid: ObjectId): GixError;
    fn remove(_: auto, rel_path: &[]u8): bool;
    fn get(rel_path: &[]u8): FlatEditEntry?;
    fn write(_: auto): ObjectTreeIdRes2;
    fn deinit(_: auto);
}

export enum TreeDiffChangeKind {
    Addition,
    Deletion,
    Modification,
    Rewrite
}

export class TreeDiffChange {
    kind: TreeDiffChangeKind,
    location: []u8,
    source_location: ([]u8)?,
    old_mode: TreeEntryMode?,
    new_mode: TreeEntryMode?,
    old_id: ObjectId?,
    new_id: ObjectId?,
    is_copy: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class TreeDiffOptions {
    track_rewrites: bool,
    track_copies: bool,
    fn default(): TreeDiffOptions;
}

export class TreeDiffResult {
    changes: GixList<TreeDiffChange>,
    err: GixError,
    fn len(): usize;
    fn isEmpty(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn diffTrees(lhs: &Tree, rhs: &Tree, opts: TreeDiffOptions): TreeDiffResult;
export class ObjectTreeEntryRes1 {
    entry: TreeEntry?,
    err: GixError,
}

export class ObjectTreeIdRes2 {
    id: ObjectId?,
    err: GixError,
}

export class ExtraHeader {
    name: &[]u8,
    value: &[]u8,
}

export class ParsedCommit {
    tree_id: ObjectId,
    parents: GixList<ObjectId>,
    author: ActorSignature?,
    committer: ActorSignature?,
    encoding: (&[]u8)?,
    gpgsig: ([]u8)?,
    extra_headers: GixList<ExtraHeader>,
    message: &[]u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseCommitData(allocator: std.mem.Allocator, data: &[]u8): ParsedCommit?;
export fn encodeCommitBytes(allocator: std.mem.Allocator, tree_id: ObjectId, parents: &[]ObjectId, author: ActorSignature, committer: ActorSignature, message: &[]u8, encoding: (&[]u8)?): ([]u8)?;
export class Trailer {
    token: &[]u8,
    value: &[]u8,
}

export class CommitMessage {
    raw: &[]u8,
    fn fromBytes(raw: &[]u8): CommitMessage;
    fn summary(): &[]u8;
    fn body(): (&[]u8)?;
    fn trailers(allocator: std.mem.Allocator): GixList<Trailer>;
}

export class Commit {
    id: ObjectId,
    data: []u8,
    repo: &Repository,
    fn init(id: ObjectId, data: []u8, repo: &Repository): Commit;
    fn decode(): ParsedCommit?;
    fn treeId(): ObjectId?;
    fn tree(): CommitTreeRes1;
    fn parentIds(allocator: std.mem.Allocator): GixList<ObjectId>;
    fn firstParentId(): ObjectId?;
    fn author(): ActorSignature?;
    fn committer(): ActorSignature?;
    fn timeSeconds(): i64;
    fn messageRaw(): &[]u8;
    fn message(): CommitMessage;
    fn summary(): &[]u8;
    fn body(): (&[]u8)?;
    fn idHandle(): Id;
    fn shortId(): Prefix;
    fn ancestors(): Ancestors;
    fn describe(): DescribePlatform;
    fn detach(): ObjectDetached;
    fn deinit(_: auto);
}

export enum AncestorsSorting {
    BreadthFirst,
    ByCommitTime,
    ByCommitTimeCutoff
}

export class AncestorInfo {
    id: ObjectId,
    commit_time: i64,
    parent_count: usize,
    first_parent: ObjectId?,
}

export class Ancestors {
    repo: &Repository,
    tips: GixList<ObjectId>,
    hidden: GixList<ObjectId>,
    sorting: AncestorsSorting,
    first_parent_only: bool,
    cutoff_time: i64?,
    fn fromTip(repo: &Repository, tip: ObjectId): Ancestors;
    fn fromTips(repo: &Repository, tips_slice: &[]ObjectId): Ancestors;
    fn withSorting(_: auto, sorting: AncestorsSorting): Ancestors;
    fn withFirstParentOnly(_: auto, enable: bool): Ancestors;
    fn withHidden(_: auto, hidden_ids: &[]ObjectId): Ancestors;
    fn withCutoffTime(_: auto, ts: i64): Ancestors;
    fn collect(allocator: std.mem.Allocator): CommitCollectRes;
    fn deinit(_: auto);
}

export enum DescribeSelectRef {
    AnnotatedTags,
    AllTags,
    AllRefs
}

export class DescribeFormat {
    name: ([]u8)?,
    depth: usize,
    id: ObjectId,
    hex_len: usize,
    dirty_suffix: (&[]u8)?,
    long_format: bool,
    fn toString(allocator: std.mem.Allocator): ([]u8)?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DescribePlatform {
    repo: &Repository,
    commit_id: ObjectId,
    select_ref: DescribeSelectRef,
    first_parent: bool,
    id_as_fallback: bool,
    max_candidates: usize,
    long_format: bool,
    dirty_suffix: (&[]u8)?,
    fn init(repo: &Repository, commit_id: ObjectId): DescribePlatform;
    fn names(select: DescribeSelectRef): DescribePlatform;
    fn traverseFirstParent(enable: bool): DescribePlatform;
    fn idAsFallback(enable: bool): DescribePlatform;
    fn maxCandidates(max: usize): DescribePlatform;
    fn withLongFormat(enable: bool): DescribePlatform;
    fn format(allocator: std.mem.Allocator): CommitFmtRes2;
}

export enum SignatureFormat {
    OpenPgp,
    X509,
    Ssh
}

export enum VerifyStatus {
    NoSignature,
    ValidFormat,
    InvalidFormat
}

export class VerifyOutcome {
    status: VerifyStatus,
    format: SignatureFormat?,
    signature: ([]u8)?,
    fn isSigned(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn extractUnsignedCommitPayload(allocator: std.mem.Allocator, commit_data: &[]u8): ([]u8)?;
export fn inspectCommitSignature(allocator: std.mem.Allocator, commit_data: &[]u8): VerifyOutcome;
export class CommitTreeRes1 {
    tree: Tree?,
    err: GixError,
}

export class CommitFmtRes2 {
    fmt: DescribeFormat?,
    err: GixError,
}

export class CommitCollectRes {
    commits: GixList<AncestorInfo>,
    err: GixError,
}

export enum Category {
    Tag,
    LocalBranch,
    RemoteBranch,
    Note,
    PseudoRef,
    MainPseudoRef,
    WorktreePrivate,
    LinkedPseudoRef,
    Bisect,
    Rewritten,
    Worktree
}

export fn classifyRefName(full_name: &[]u8): Category?;
export fn shortenRefName(full_name: &[]u8): &[]u8;
export fn validateRefName(name: &[]u8): GixError;
export enum TargetKind {
    Object,
    Symbolic
}

export class Target {
    kind: TargetKind,
    oid: ObjectId?,
    symbolic_name: []u8,
    fn object(oid: ObjectId): Target;
    fn symbolic(allocator: std.mem.Allocator, referent: &[]u8): Target?;
    fn isSymbolic(): bool;
    fn tryId(): ObjectId?;
    fn tryName(): (&[]u8)?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class LogLine {
    previous_oid: ObjectId,
    new_oid: ObjectId,
    signature: ActorSignature,
    message: &[]u8,
}

export class ReferenceLog {
    raw_data: []u8,
    lines: GixList<LogLine>,
    fn empty(): ReferenceLog;
    fn len(): usize;
    fn isEmpty(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseReflogLine(line: &[]u8): LogLine?;
export fn readReflogForName(repo: &Repository, full_name: &[]u8): ReferenceLog;
export fn reflogExistsForName(repo: &Repository, full_name: &[]u8): bool;
export class RawRefRecord {
    name: []u8,
    target: Target,
    peeled: ObjectId?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseLooseRefContent(allocator: std.mem.Allocator, content: &[]u8): Target?;
export fn findInPackedRefs(repo: &Repository, full_name: &[]u8): RawRefRecord?;
export fn findRefExact(repo: &Repository, full_name: &[]u8): RawRefRecord?;
export fn findRefPartial(repo: &Repository, partial: &[]u8): RawRefRecord?;
export class Reference {
    full_name: []u8,
    target: Target,
    peeled: ObjectId?,
    repo: &Repository,
    fn fromRecord(rec: RawRefRecord, repo: &Repository): Reference;
    fn name(): &[]u8;
    fn shorthand(): &[]u8;
    fn category(): Category?;
    fn isSymbolic(): bool;
    fn tryId(): ObjectId?;
    fn idHandle(): Id?;
    fn follow(): ReferenceRefOutRes1;
    fn peelToId(): ReferenceIdRes2;
    fn peelToIdInPlace(_: auto): ReferenceIdRes2;
    fn peelToObject(): ObjectResult;
    fn peelToTree(): ReferenceTreeRes3;
    fn logExists(): bool;
    fn logIter(): ReferenceLog;
    fn remoteName(): (&[]u8)?;
    fn deinit(_: auto);
}

export enum PreviousValueKind {
    Any,
    MustNotExist,
    ExistingMustMatch,
    MustExist
}

export class PreviousValue {
    kind: PreviousValueKind,
    expected_id: ObjectId?,
    fn any(): PreviousValue;
    fn mustNotExist(): PreviousValue;
    fn mustExist(): PreviousValue;
    fn mustExistAndMatch(oid: ObjectId): PreviousValue;
}

export enum ReferenceChangeKind {
    UpdateObject,
    UpdateSymbolic,
    Delete
}

export class ReferenceEdit {
    name: &[]u8,
    change_kind: ReferenceChangeKind,
    new_id: ObjectId?,
    new_symbolic: &[]u8,
    expected: PreviousValue,
    log_message: &[]u8,
    fn updateObject(name: &[]u8, new_id: ObjectId, expected: PreviousValue, log_msg: &[]u8): ReferenceEdit;
    fn updateSymbolic(name: &[]u8, target_ref: &[]u8, expected: PreviousValue, log_msg: &[]u8): ReferenceEdit;
    fn deleteRef(name: &[]u8, expected: PreviousValue): ReferenceEdit;
}

export fn applyReferenceEdit(repo: &mut Repository, edit: ReferenceEdit): GixError;
export fn applyReferenceEdits(repo: &mut Repository, edits: &[]ReferenceEdit): GixError;
export class ReferenceList {
    refs: GixList<Reference>,
    fn empty(): ReferenceList;
    fn len(): usize;
    fn isEmpty(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ReferencesPlatform {
    repo: &Repository,
    fn fromRepo(repo: &Repository): ReferencesPlatform;
    fn prefixed(prefix: &[]u8): ReferenceList;
    fn all(): ReferenceList;
    fn localBranches(): ReferenceList;
    fn remoteBranches(): ReferenceList;
    fn tags(): ReferenceList;
    fn notes(): ReferenceList;
}

export class ReferenceRefOutRes1 {
    ref_out: Reference?,
    err: GixError,
}

export class ReferenceIdRes2 {
    id: ObjectId?,
    err: GixError,
}

export class ReferenceTreeRes3 {
    tree: Tree?,
    err: GixError,
}

export enum HeadKind {
    Symbolic,
    Unborn,
    Detached
}

export class Head {
    kind: HeadKind,
    referent: Reference?,
    unborn_name: []u8,
    detached_target: ObjectId?,
    detached_peeled: ObjectId?,
    repo: &Repository,
    fn isUnborn(): bool;
    fn isDetached(): bool;
    fn isSymbolic(): bool;
    fn name(): &[]u8;
    fn referentName(): (&[]u8)?;
    fn id(): Id?;
    fn tryPeelToId(): HeadIdRes1;
    fn peelToId(): HeadIdRes1;
    fn peelToIdInPlace(_: auto): HeadIdRes1;
    fn peelToObject(): ObjectResult;
    fn peelToCommit(): HeadCommitRes2;
    fn peelToTree(): HeadTreeRes3;
    fn tryIntoReferent(_: auto): Reference?;
    fn intoOwned(allocator: std.mem.Allocator): HeadOwned?;
    fn logExists(): bool;
    fn logIter(): ReferenceLog;
    fn deinit(_: auto);
}

export class HeadResult {
    head: Head?,
    err: GixError,
    fn ok(h: Head): HeadResult;
    fn fail(err: GixError): HeadResult;
    fn isOk(): bool;
}

export fn readHead(repo: &Repository): HeadResult;
export class HeadIdRes1 {
    id: Id?,
    err: GixError,
}

export class HeadCommitRes2 {
    commit: Commit?,
    err: GixError,
}

export class HeadTreeRes3 {
    tree: Tree?,
    err: GixError,
}

export enum IndexStage {
    Unconflicted,
    Base,
    Ours,
    Theirs
}

export class IndexStat {
    ctime_sec: u32,
    ctime_nsec: u32,
    mtime_sec: u32,
    mtime_nsec: u32,
    dev: u32,
    ino: u32,
    uid: u32,
    gid: u32,
    file_size: u32,
    fn zero(): IndexStat;
}

export class IndexEntry {
    stat: IndexStat,
    mode: TreeEntryMode,
    oid: ObjectId,
    stage: IndexStage,
    assume_valid: bool,
    intent_to_add: bool,
    skip_worktree: bool,
    path: []u8,
    fn isConflicted(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class IndexFile {
    version: u32,
    hash_kind: HashKind,
    entries: GixList<IndexEntry>,
    fn empty(hash_kind: HashKind): IndexFile;
    fn len(): usize;
    fn isEmpty(): bool;
    fn findEntry(rel_path: &[]u8): IndexEntry?;
    fn hasConflicts(): bool;
    fn upsert(_: auto, allocator: std.mem.Allocator, rel_path: &[]u8, mode: TreeEntryMode, oid: ObjectId, stage: IndexStage): GixError;
    fn remove(_: auto, allocator: std.mem.Allocator, rel_path: &[]u8): bool;
    fn sortEntries(_: auto);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseIndexBytes(allocator: std.mem.Allocator, data: &[]u8, hash_kind: HashKind): IndexOpsIndexRes1;
export fn encodeIndexBytes(allocator: std.mem.Allocator, idx: &mut IndexFile): ([]u8)?;
export fn repoReadIndex(repo: &Repository): IndexOpsIndexRes1;
export fn repoWriteIndex(repo: &Repository, idx: &mut IndexFile): GixError;
export fn indexFromTree(tree: &Tree): struct { index: IndexFile, err: GixError };
export fn treeFromIndex(repo: &mut Repository, idx: &IndexFile): IndexOpsIdRes2;
export class UrlRewriteRule {
    replacement: &[]u8,
    match_prefix: &[]u8,
    push_only: bool,
}

export fn rewriteUrl(repo: &Repository, raw_url: &[]u8, for_push: bool): ([]u8)?;
export class TransportConfig {
    protocol_version: ProtocolVersion,
    ssh_variant: SshVariant,
    ssh_command: (&[]u8)?,
    http_proxy: (&[]u8)?,
    http_ssl_verify: bool,
    http_user_agent: (&[]u8)?,
    http_follow_redirects: &[]u8,
    http_post_buffer: u64,
}

export fn resolveTransportConfig(repo: &Repository): TransportConfig;
export class IndexOpsIndexRes1 {
    index: IndexFile?,
    err: GixError,
}

export class IndexOpsIdRes2 {
    id: ObjectId?,
    err: GixError,
}

export enum EolMode {
    None,
    Lf,
    CrLf
}

export enum TextMode {
    Unspecified,
    Text,
    Binary,
    Auto
}

export class TextStats {
    total_bytes: usize,
    nul_bytes: usize,
    cr_count: usize,
    lf_count: usize,
    crlf_count: usize,
    lone_cr_count: usize,
    lone_lf_count: usize,
    printable_count: usize,
    non_printable_count: usize,
    fn isBinary(): bool;
    fn hasMixedLineEndings(): bool;
}

export fn analyzeTextStats(data: &[]u8): TextStats;
export fn convertCrLfToLf(allocator: std.mem.Allocator, input: &[]u8): ([]u8)?;
export fn convertLfToCrLf(allocator: std.mem.Allocator, input: &[]u8): ([]u8)?;
export fn identClean(allocator: std.mem.Allocator, input: &[]u8): ([]u8)?;
export fn identSmudge(allocator: std.mem.Allocator, input: &[]u8, hash_kind: HashKind): ([]u8)?;
export class FilterDriver {
    name: []u8,
    clean: ([]u8)?,
    smudge: ([]u8)?,
    process: ([]u8)?,
    required: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class FilterOutcome {
    data: []u8,
    changed: bool,
    err: GixError,
    fn isOk(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class FilterPipeline {
    repo: &Repository,
    attrs: AttributesStack,
    drivers: GixList<FilterDriver>,
    autocrlf: AutoCrlf,
    core_eol: Eol,
    fn fromRepo(repo: &Repository): FilterPipeline;
    fn resolveTextMode(rel_path: &[]u8): TextMode;
    fn resolveEolMode(rel_path: &[]u8): EolMode;
    fn hasIdentAttr(rel_path: &[]u8): bool;
    fn findDriver(name: &[]u8): FilterDriver?;
    fn convertToGit(allocator: std.mem.Allocator, rel_path: &[]u8, input: &[]u8): FilterOutcome;
    fn convertToWorktree(allocator: std.mem.Allocator, rel_path: &[]u8, input: &[]u8): FilterOutcome;
    fn deinit(_: auto);
}

export fn toUnixSeparators(allocator: std.mem.Allocator, path: &[]u8): ([]u8)?;
export fn normalizeRelativePath(allocator: std.mem.Allocator, raw: &[]u8): ([]u8)?;
export fn stripWorkdirPrefix(path: &[]u8, workdir: &[]u8): (&[]u8)?;
export class MagicSignature {
    top: bool,
    literal: bool,
    icase: bool,
    glob: bool,
    exclude: bool,
    fn empty(): MagicSignature;
}

export class PathspecPattern {
    raw: []u8,
    path: []u8,
    magic: MagicSignature,
    fn isExcluded(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parsePathspecPattern(allocator: std.mem.Allocator, raw: &[]u8): PathspecPatRes1;
export class Pathspec {
    patterns: GixList<PathspecPattern>,
    has_positive: bool,
    fn empty(): Pathspec;
    fn parse(allocator: std.mem.Allocator, raw_patterns: &[]&[]u8): struct { ps: Pathspec, err: GixError };
    fn isEmpty(): bool;
    fn len(): usize;
    fn matchesPath(rel_path: &[]u8): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn repoPathspec(repo: &Repository, raw_patterns: &[]&[]u8): struct { ps: Pathspec, err: GixError };
export class PathspecPatRes1 {
    pat: PathspecPattern?,
    err: GixError,
}

export enum DiffLineKind {
    Context,
    Addition,
    Deletion
}

export class DiffLine {
    kind: DiffLineKind,
    old_lineno: usize?,
    new_lineno: usize?,
    text: &[]u8,
}

export class DiffStats {
    insertions: usize,
    deletions: usize,
    unchanged: usize,
}

export class BlobDiffOutcome {
    lines: GixList<DiffLine>,
    stats: DiffStats,
    fn empty(): BlobDiffOutcome;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn splitIntoLines(allocator: std.mem.Allocator, data: &[]u8): GixList<[]const u8>;
export fn diffBlobLines(allocator: std.mem.Allocator, old_bytes: &[]u8, new_bytes: &[]u8): BlobDiffOutcome;
export fn formatUnifiedDiff(allocator: std.mem.Allocator, old_label: &[]u8, new_label: &[]u8, diff: &BlobDiffOutcome): ([]u8)?;
export enum TreeMergeConflictKind {
    BothModified,
    BothAdded,
    ModifyDelete,
    DeleteModify,
    ModeConflict
}

export class TreeMergeConflict {
    path: []u8,
    kind: TreeMergeConflictKind,
    base_id: ObjectId?,
    ours_id: ObjectId?,
    theirs_id: ObjectId?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MergeTreeOutcome {
    tree_id: ObjectId?,
    conflicts: GixList<TreeMergeConflict>,
    err: GixError,
    fn hasConflicts(): bool;
    fn isClean(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn mergeTrees(repo: &mut Repository, base_tree: &Tree, ours_tree: &Tree, theirs_tree: &Tree): MergeTreeOutcome;
export class BlameLine {
    lineno: usize,
    commit_id: ObjectId,
    content: []u8,
}

export class BlameOutcome {
    lines: GixList<BlameLine>,
    err: GixError,
    fn len(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn blameFileAtCommit(repo: &Repository, suspect_commit_id: ObjectId, rel_path: &[]u8): BlameOutcome;
export enum NoteWriteMode {
    Overwrite,
    Concatenate,
    IgnoreIfExists
}

export class NoteRecord {
    annotated_object_id: ObjectId,
    note_blob_id: ObjectId,
}

export class NotesListResult {
    notes: GixList<NoteRecord>,
    err: GixError,
    fn len(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseNotePathToOid(allocator: std.mem.Allocator, path: &[]u8): ObjectId?;
export fn listNotes(repo: &Repository, notes_ref_opt: (&[]u8)?): NotesListResult;
export fn writeNote(repo: &mut Repository, notes_ref_opt: (&[]u8)?, target_id: ObjectId, note_message: &[]u8, mode: NoteWriteMode): NoteCommitIdRes1;
export fn removeNote(repo: &mut Repository, notes_ref_opt: (&[]u8)?, target_id: ObjectId): struct { removed: bool, err: GixError };
export fn parseMailmapBytes(allocator: std.mem.Allocator, data: &[]u8): Mailmap;
export fn resolveMailmapSignature(mm: &Mailmap, sig: ActorSignature): ActorSignature;
export class NoteCommitIdRes1 {
    commit_id: ObjectId?,
    err: GixError,
}

export class ObjectIdExt {
    fn attach(oid: ObjectId, repo: &Repository): Id;
    fn attachAll(allocator: std.mem.Allocator, oids: &[]ObjectId, repo: &Repository): GixList<Id>;
    fn shorten(oid: ObjectId, repo: &Repository): Prefix;
    fn toHexWithLen(oid: ObjectId, hex_len: usize, buf: []u8): &[]u8;
    fn isEmptyTree(oid: ObjectId): bool;
    fn isEmptyBlob(oid: ObjectId): bool;
    fn isNull(oid: ObjectId): bool;
}

export class ReferenceExt {
    fn attach(rec: RawRefRecord, repo: &Repository): Reference;
}

export class RevSpecExt {
    fn attachSingle(oid: ObjectId, repo: &Repository): Spec;
}

export class TreeEntryRefExt {
    fn attach(entry: TreeEntryRef, repo: &Repository): TreeEntry?;
    fn object(entry: TreeEntryRef, repo: &Repository): ObjectResult;
    fn idHandle(entry: TreeEntryRef, repo: &Repository): Id;
}

export class TreeIterExt {
    fn findEntry(iter: &mut TreeIter, filename: &[]u8): TreeEntryRef?;
    fn collectEntries(allocator: std.mem.Allocator, iter: &mut TreeIter): GixList<TreeEntryRef>;
    fn lookupEntryByPath(tree_data: []u8, tree_id: ObjectId, repo: &Repository, rel_path: &[]u8): ExtEntryRes1;
}

export class ExtEntryRes1 {
    entry: TreeEntry?,
    err: GixError,
}

export enum SpecKind {
    Include,
    Exclude,
    RangeBetween,
    Merge,
    IncludeOnlyParents,
    ExcludeParents
}

export class Spec {
    kind: SpecKind,
    first: ObjectId?,
    second: ObjectId?,
    first_ref_name: ([]u8)?,
    second_ref_name: ([]u8)?,
    repo: &Repository,
    fn single(oid: ObjectId, ref_name: ([]u8)?, repo: &Repository): Spec;
    fn singleId(): Id?;
    fn firstId(): Id?;
    fn secondId(): Id?;
    fn firstRefName(): (&[]u8)?;
    fn secondRefName(): (&[]u8)?;
    fn deinit(_: auto);
}

export class RevParseResult {
    spec: Spec?,
    err: GixError,
    fn ok(spec: Spec): RevParseResult;
    fn fail(err: GixError): RevParseResult;
    fn isOk(): bool;
}

export class SingleRevResult {
    id: Id?,
    ref_name: ([]u8)?,
    err: GixError,
    fn ok(id: Id, ref_name: ([]u8)?): SingleRevResult;
    fn fail(err: GixError): SingleRevResult;
    fn isOk(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn isAllHexChars(s: &[]u8): bool;
export fn disambiguatePrefixInRepo(repo: &Repository, hex_prefix: &[]u8): RevisionIdRes1;
export fn navigateNthParent(repo: &Repository, commit_id: ObjectId, parent_num: usize): RevisionIdRes2;
export fn navigateFirstParentAncestors(repo: &Repository, start_id: ObjectId, generations: usize): RevisionIdRes2;
export fn peelIdToKind(repo: &Repository, oid: ObjectId, target_kind: ObjectKind?): RevisionIdRes2;
export fn resolveTreePathFromRev(repo: &Repository, rev_id: ObjectId, path: &[]u8): RevisionIdRes2;
export fn revParseSingle(repo: &Repository, expr: &[]u8): SingleRevResult;
export fn revParse(repo: &Repository, spec_str: &[]u8): RevParseResult;
export class MergeBaseResult {
    id: ObjectId?,
    err: GixError,
    fn ok(id: ObjectId): MergeBaseResult;
    fn none(): MergeBaseResult;
    fn fail(err: GixError): MergeBaseResult;
    fn isOk(): bool;
}

export fn mergeBase(repo: &Repository, one: ObjectId, two: ObjectId): MergeBaseResult;
export fn mergeBaseOctopus(repo: &Repository, commits: &[]ObjectId): MergeBaseResult;
export fn isAncestor(repo: &Repository, ancestor: ObjectId, descendant: ObjectId): bool;
export class AheadBehind {
    ahead: usize,
    behind: usize,
}

export fn aheadBehindCounts(repo: &Repository, local: ObjectId, upstream: ObjectId): AheadBehind;
export class RevisionIdRes1 {
    id: ObjectId?,
    ambiguous: bool,
}

export class RevisionIdRes2 {
    id: ObjectId?,
    err: GixError,
}

export enum RevParseErrorKind {
    Empty,
    InvalidSyntax,
    AmbiguousPrefix,
    NotFound,
    PeelFailed,
    NoUpstream,
    NoPushBranch,
    InvalidReflog,
    RangeNotAllowed,
    InvalidIndexStage,
    MessageSearchNotFound
}

export class RevParseError {
    kind: RevParseErrorKind,
    message: &[]u8,
    input: &[]u8,
    fn toGixError(): GixError;
}

export enum RevNavOpKind {
    Parent,
    Ancestor,
    Peel,
    MessageSearch,
    TreePath,
    ReflogIndex,
    Upstream,
    Push
}

export class RevNavStep {
    kind: RevNavOpKind,
    count: usize,
    peel_kind: ObjectKind?,
    negated: bool,
    text_arg: ([]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum RevBaseKind {
    NameOrOid,
    IndexPath,
    GlobalMessageSearch,
    ImplicitHead
}

export class ParsedRevTerm {
    base_kind: RevBaseKind,
    base_text: []u8,
    index_stage: u8,
    negated_search: bool,
    steps: GixList<RevNavStep>,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum RevRangeOp {
    Single,
    Exclude,
    RangeBetween,
    Merge,
    IncludeOnly,
    ParentsOnly,
    ExcludeNthParent
}

export class ParsedRevSpec {
    op: RevRangeOp,
    first: ParsedRevTerm,
    second: ParsedRevTerm?,
    exclude_parent_index: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseRevTerm(allocator: std.mem.Allocator, raw: &[]u8): ParseTermRes;
export fn parseRevSpecAst(allocator: std.mem.Allocator, raw_spec: &[]u8): ParseSpecRes;
export fn resolveParsedRevTerm(repo: &Repository, term: &ParsedRevTerm): ResolveOidRes;
export fn parseAndResolveRevSpec(repo: &Repository, spec_str: &[]u8): RevParseResult;
export class ParseTermRes {
    term: ParsedRevTerm,
    err: RevParseError?,
}

export class ParseSpecRes {
    ast: ParsedRevSpec?,
    err: RevParseError?,
}

export class ResolveOidRes {
    id: ObjectId?,
    err: GixError,
}

export enum Direction {
    Fetch,
    Push
}

export enum FetchTags {
    Included,
    All,
    None
}

export enum ShallowKind {
    NoChange,
    DepthAtRemote,
    Deepen,
    Since,
    Exclude
}

export class Shallow {
    kind: ShallowKind,
    depth: u32,
    since_seconds: i64,
    exclude_ref: []u8,
    fn noChange(): Shallow;
    fn depthAtRemote(commits: u32): Shallow;
    fn deepen(commits: u32): Shallow;
    fn since(unix_seconds: i64): Shallow;
    fn exclude(allocator: std.mem.Allocator, rev: &[]u8): Shallow?;
    fn isShallow(): bool;
    fn clone(allocator: std.mem.Allocator): Shallow?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum RemoteNameKind {
    Symbol,
    Url
}

export class RemoteName {
    kind: RemoteNameKind,
    value: []u8,
    fn symbol(allocator: std.mem.Allocator, name: &[]u8): RemoteName?;
    fn url(allocator: std.mem.Allocator, raw_url: &[]u8): RemoteName?;
    fn asSymbol(): (&[]u8)?;
    fn asUrl(): (&[]u8)?;
    fn asBstr(): &[]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum RefSpecMode {
    Normal,
    Force,
    Negative
}

export enum RefSpecOp {
    Fetch,
    Push
}

export class RefSpec {
    mode: RefSpecMode,
    op: RefSpecOp,
    src: []u8,
    dst: []u8,
    has_dst: bool,
    has_glob: bool,
    fn isForce(): bool;
    fn isNegative(): bool;
    fn isDeletion(): bool;
    fn source(): (&[]u8)?;
    fn destination(): (&[]u8)?;
    fn format(allocator: std.mem.Allocator): ([]u8)?;
    fn clone(allocator: std.mem.Allocator): RefSpec?;
    fn eql(other: &RefSpec): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RefSpecParseResult {
    spec: RefSpec?,
    err: GixError,
    fn isOk(): bool;
}

export fn parseRefSpec(allocator: std.mem.Allocator, raw: &[]u8, op: RefSpecOp): RefSpecParseResult;
export class RefSpecSingleMatch {
    matched: bool,
    mapped_dst: ([]u8)?,
    is_force: bool,
    is_negative: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn matchSingleRefSpec(allocator: std.mem.Allocator, spec: &RefSpec, ref_name: &[]u8): RefSpecSingleMatch;
export class RefSpecMatchItem {
    spec_index: usize,
    src_name: []u8,
    dst_name: ([]u8)?,
    is_force: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RefSpecMatchGroup {
    mappings: GixList<RefSpecMatchItem>,
    unmatched_spec_indices: GixList<usize>,
    fn empty(): RefSpecMatchGroup;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn matchRefSpecs(allocator: std.mem.Allocator, specs: &[]RefSpec, ref_names: &[]&[]u8): RefSpecMatchGroup;
export enum UrlScheme {
    File,
    Git,
    Ssh,
    Http,
    Https,
    Custom
}

export enum SchemePermission {
    Allow,
    Deny,
    AllowForUser
}

export fn detectUrlScheme(raw_url: &[]u8): UrlScheme;
export fn fileUrlToPath(raw_url: &[]u8): &[]u8;
export fn checkSchemePermission(repo: &Repository, scheme: UrlScheme, is_user_initiated: bool): GixError;
export fn collectUrlRewriteRules(repo: &Repository, direction: Direction): GixList<UrlRewriteRule>;
export fn rewriteRemoteUrl(repo: &Repository, raw_url: &[]u8, direction: Direction): ([]u8)?;
export class Remote {
    repo: &Repository,
    name: RemoteName?,
    url: ([]u8)?,
    push_url: ([]u8)?,
    fetch_specs: GixList<RefSpec>,
    push_specs: GixList<RefSpec>,
    fetch_tags: FetchTags,
    mirror: bool,
    prune: bool,
    prune_tags: bool,
    promisor: bool,
    partial_clone_filter: ([]u8)?,
    fn initAnonymous(repo: &Repository, raw_url: &[]u8): Remote?;
    fn remoteName(): (&[]u8)?;
    fn symbolName(): (&[]u8)?;
    fn urlFor(direction: Direction): (&[]u8)?;
    fn urlScheme(direction: Direction): UrlScheme?;
    fn refSpecs(direction: Direction): &[]RefSpec;
    fn withFetchTags(_: auto, tags: FetchTags);
    fn replaceRefSpecs(_: auto, raw_specs: &[]&[]u8, direction: Direction): GixError;
    fn addRefSpec(_: auto, raw_spec: &[]u8, direction: Direction): GixError;
    fn setUrl(_: auto, raw_url: &[]u8, direction: Direction): GixError;
    fn saveToRepoConfig(repo_mut: &mut Repository): GixError;
    fn deinit(_: auto);
}

export class RemoteResult {
    remote: Remote?,
    err: GixError,
    fn isOk(): bool;
    fn deinit(_: auto);
}

export fn remoteNames(repo: &Repository): GixList<[]u8>;
export fn freeRemoteNames(allocator: std.mem.Allocator, names: &mut GixList<[]u8>);
export fn remoteAt(repo: &Repository, raw_url: &[]u8): RemoteResult;
export fn newRemoteWithDefaultFetchSpec(repo: &Repository, name: &[]u8, raw_url: &[]u8): RemoteResult;
export fn tryFindRemote(repo: &Repository, name: &[]u8): RemoteResult;
export fn findRemote(repo: &Repository, name: &[]u8): RemoteResult;
export fn findDefaultRemote(repo: &Repository, current_branch: (&[]u8)?, direction: Direction): RemoteResult;
export enum CredentialActionKind {
    Get,
    Store,
    Erase
}

export class CredentialPrompt {
    action: CredentialActionKind,
    url: &[]u8,
    username: (&[]u8)?,
    password: (&[]u8)?,
    attempt: u32,
}

export class CredentialResponse {
    username: ([]u8)?,
    password: ([]u8)?,
    accepted: bool,
    fn none(): CredentialResponse;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn defaultNoopAuthenticate(allocator: std.mem.Allocator, prompt: CredentialPrompt): CredentialResponse;
export class CapabilityEntry {
    name: []u8,
    value: ([]u8)?,
    fn hasValue(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RemoteCapabilities {
    protocol_version: ProtocolVersion,
    entries: GixList<CapabilityEntry>,
    fn empty(version: ProtocolVersion): RemoteCapabilities;
    fn contains(cap_name: &[]u8): bool;
    fn valueOf(cap_name: &[]u8): (&[]u8)?;
    fn agent(): (&[]u8)?;
    fn objectFormat(): HashKind;
    fn supportsShallow(): bool;
    fn supportsFilter(): bool;
    fn supportsRefInWant(): bool;
    fn supportsSideBand64k(): bool;
    fn supportsThinPack(): bool;
    fn supportsOfsDelta(): bool;
    fn supportsLsRefs(): bool;
    fn addCapability(_: auto, allocator: std.mem.Allocator, raw_token: &[]u8): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseV1Capabilities(allocator: std.mem.Allocator, raw: &[]u8): RemoteCapabilities;
export fn parseV2Capabilities(allocator: std.mem.Allocator, lines: &[]&[]u8): RemoteCapabilities;
export enum RemoteRefKind {
    Direct,
    Symbolic,
    Peeled,
    Unborn
}

export class RemoteRef {
    kind: RemoteRefKind,
    full_ref_name: []u8,
    target: ObjectId?,
    peeled: ObjectId?,
    symref_target: ([]u8)?,
    fn isDirect(): bool;
    fn isSymbolic(): bool;
    fn unpackId(): ObjectId?;
    fn clone(allocator: std.mem.Allocator): RemoteRef?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseLsRefsLine(allocator: std.mem.Allocator, line: &[]u8): RemoteRef?;
export fn formatLsRefsCommand(allocator: std.mem.Allocator, ref_prefixes: &[]&[]u8, include_peel: bool, include_symrefs: bool, include_unborn: bool): ([]u8)?;
export class V1Advertisement {
    capabilities: RemoteCapabilities,
    refs: GixList<RemoteRef>,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseV1RefAdvertisement(allocator: std.mem.Allocator, lines: &[]&[]u8): V1Advertisement;
export enum TransportKind {
    LocalFile,
    GitDaemon,
    Ssh,
    Http,
    Https,
    Custom
}

export enum ConnectionState {
    Disconnected,
    Connected,
    HandshakeComplete,
    Closed
}

export class ConnectOptions {
    direction: Direction,
    protocol_version: ProtocolVersion,
    user_initiated: bool,
    trace_packetlines: bool,
    connect_timeout_ms: u64,
    authenticate: AuthenticateFn,
    fn default(direction: Direction): ConnectOptions;
    fn withProtocolVersion(ver: ProtocolVersion): ConnectOptions;
    fn withAuthenticate(auth_fn: AuthenticateFn): ConnectOptions;
    fn withTimeoutMs(ms: u64): ConnectOptions;
}

export class Connection {
    remote: &Remote,
    direction: Direction,
    transport_kind: TransportKind,
    transport_config: TransportConfig,
    resolved_url: []u8,
    state: ConnectionState,
    capabilities: RemoteCapabilities,
    advertised_refs: GixList<RemoteRef>,
    authenticate: AuthenticateFn,
    round_trips: u32,
    fn isConnected(): bool;
    fn isStateless(): bool;
    fn protocolVersion(): ProtocolVersion;
    fn url(): &[]u8;
    fn remoteRefCount(): usize;
    fn addAdvertisedRef(_: auto, r: RemoteRef): bool;
    fn findAdvertisedRef(full_name: &[]u8): RemoteRef?;
    fn remoteHeadTarget(): (&[]u8)?;
    fn close(_: auto);
    fn deinit(_: auto);
}

export class ConnectionResult {
    conn: Connection?,
    err: GixError,
    fn isOk(): bool;
    fn deinit(_: auto);
}

export fn negotiateProtocolVersion(requested: ProtocolVersion, cfg: TransportConfig): ProtocolVersion;
export fn connectRemote(remote: &Remote, opts: ConnectOptions): ConnectionResult;
export fn connectionLocalPath(conn: &Connection): (&[]u8)?;
export enum RefMapSourceKind {
    ObjectId,
    Ref
}

export class RefMapMapping {
    remote_ref_name: []u8,
    remote_oid: ObjectId?,
    remote_peeled: ObjectId?,
    local_ref_name: ([]u8)?,
    spec_index: usize?,
    is_force: bool,
    is_tag_auto_follow: bool,
    fn effectiveOid(): ObjectId?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RefMapOptions {
    extra_refspecs: GixList<RefSpec>,
    prefix_from_spec_as_fallback_on_empty: bool,
    fetch_tags: FetchTags,
    fn default(): RefMapOptions;
    fn addExtraRefSpec(_: auto, allocator: std.mem.Allocator, raw: &[]u8): GixError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RefMap {
    mappings: GixList<RefMapMapping>,
    remote_refs: GixList<RemoteRef>,
    extra_refspecs_start_index: usize,
    fixes_applied: usize,
    fn empty(): RefMap;
    fn mappingCount(): usize;
    fn remoteRefCount(): usize;
    fn remoteHeadTarget(): (&[]u8)?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn buildRefMap(allocator: std.mem.Allocator, conn: &Connection, opts: &RefMapOptions): RefMap;
export enum NegotiationAlgorithm {
    Consecutive,
    Skipping,
    Noop
}

export class NegotiationRound {
    round_number: u32,
    wants_sent: usize,
    haves_sent: usize,
    common_acks: usize,
    done: bool,
}

export class NegotiationState {
    algorithm: NegotiationAlgorithm,
    wants: GixList<ObjectId>,
    haves: GixList<ObjectId>,
    common: GixList<ObjectId>,
    rounds: GixList<NegotiationRound>,
    max_rounds: u32,
    fn init(algo: NegotiationAlgorithm): NegotiationState;
    fn addWant(_: auto, allocator: std.mem.Allocator, oid: ObjectId): bool;
    fn addHave(_: auto, allocator: std.mem.Allocator, oid: ObjectId): bool;
    fn addCommon(_: auto, allocator: std.mem.Allocator, oid: ObjectId): bool;
    fn needsPack(): bool;
    fn formatFetchRequestV2(allocator: std.mem.Allocator, shallow: &Shallow): ([]u8)?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn runFetchNegotiation(repo: &Repository, ref_map: &RefMap, algo: NegotiationAlgorithm): NegotiationState;
export enum RefUpdateMode {
    Apply,
    DryRun
}

export enum RefUpdateStatus {
    NewRef,
    FastForward,
    Forced,
    NoChange,
    RejectedNonFastForward,
    RejectedTagOverwrite,
    Pruned,
    Skipped
}

export class RefUpdateEntry {
    local_ref_name: []u8,
    old_target: ObjectId?,
    new_target: ObjectId?,
    status: RefUpdateStatus,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RefUpdateOutcome {
    updates: GixList<RefUpdateEntry>,
    err: GixError,
    fn empty(): RefUpdateOutcome;
    fn updatedCount(): usize;
    fn rejectedCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn applyRefMapUpdates(repo: &mut Repository, ref_map: &RefMap, mode: RefUpdateMode, reflog_msg: &[]u8): RefUpdateOutcome;
export class PackReceiveStats {
    bytes_received: u64,
    objects_received: u64,
    deltas_resolved: u64,
    pack_kept: bool,
    index_path: ([]u8)?,
    fn zero(): PackReceiveStats;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum FetchStatusKind {
    NoPackRequired,
    PackReceived,
    DryRun
}

export class FetchOutcome {
    status: FetchStatusKind,
    ref_map: RefMap,
    ref_updates: RefUpdateOutcome,
    pack_stats: PackReceiveStats,
    negotiation_rounds: u32,
    shallow_updates: GixList<ShallowUpdate>,
    err: GixError,
    fn isOk(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn computeShallowBoundary(allocator: std.mem.Allocator, existing: &ShallowCommits, updates: &[]ShallowUpdate): ShallowCommits;
export fn repoGitDir(repo: &Repository): &[]u8;
export fn repoWorkDir(repo: &Repository): (&[]u8)?;
export fn repoCommonDir(repo: &Repository): &[]u8;
export fn repoPath(repo: &Repository): &[]u8;
export fn repoKind(repo: &Repository): RepositoryKind;
export fn repoIsBare(repo: &Repository): bool;
export fn repoObjectHash(repo: &Repository): HashKind;
export fn repoPermissions(repo: &Repository): RepoPermissions;
export fn repoFsCapabilities(repo: &Repository): FsCapabilities;
export fn repoConfigSnapshot(repo: &Repository): Snapshot;
export fn repoConfigSnapshotMut(repo: &mut Repository): SnapshotMut?;
export fn repoObjectsDir(repo: &Repository): ([]u8)?;
export fn repoIndexPath(repo: &Repository): ([]u8)?;
export fn repoHooksDir(repo: &Repository): ([]u8)?;
export fn repoObjectCacheSize(repo: &mut Repository, bytes: usize?);
export fn repoObjectCacheSizeIfUnset(repo: &mut Repository, bytes: usize);
export fn repoClearObjectCache(repo: &mut Repository);
export fn repoAuthor(repo: &Repository): ActorSignature?;
export fn repoCommitter(repo: &Repository): ActorSignature?;
export fn repoState(repo: &Repository): InProgress?;
export fn repoShallowFilePath(repo: &Repository): ([]u8)?;
export fn repoShallowCommits(repo: &Repository): ShallowCommits;
export fn repoIsShallow(repo: &Repository): bool;
export fn repoBranchRemoteName(repo: &Repository, branch_short_name: &[]u8): (&[]u8)?;
export fn repoBranchPushRemoteName(repo: &Repository, branch_short_name: &[]u8): (&[]u8)?;
export fn repoBranchMergeRefName(repo: &Repository, branch_short_name: &[]u8): (&[]u8)?;
export fn repoBranchRemoteTrackingRefName(repo: &Repository, branch_short_name: &[]u8): ([]u8)?;
export fn repoRemoteNames(repo: &Repository): GixList<[]const u8>;
export fn repoDefaultBranchName(repo: &Repository): &[]u8;
export class WorktreeHandle {
    repo: &Repository,
    base_path: &[]u8,
    fn base(): &[]u8;
    fn isMain(): bool;
    fn resolvePath(allocator: std.mem.Allocator, rel_path: &[]u8): ([]u8)?;
}

export fn repoWorktree(repo: &Repository): WorktreeHandle?;
export class IgnoreRule {
    pattern: []u8,
    negated: bool,
    dir_only: bool,
    anchored: bool,
}

export class ExcludesStack {
    rules: GixList<IgnoreRule>,
    fn empty(): ExcludesStack;
    fn addFileBytes(_: auto, allocator: std.mem.Allocator, bytes: &[]u8);
    fn isIgnored(rel_path: &[]u8, is_dir: bool): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn simpleGlobMatch(pattern: &[]u8, text: &[]u8): bool;
export fn repoExcludes(repo: &Repository): ExcludesStack;
export class AttributesStack {
    entries: GixList<AttributeEntry>,
    fn empty(): AttributesStack;
    fn addFileBytes(_: auto, allocator: std.mem.Allocator, bytes: &[]u8);
    fn lookup(rel_path: &[]u8, attr_name: &[]u8): (&[]u8)?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn repoFsmonitorSocket(repo: &Repository): ([]u8)?;
export fn repoFindObject(repo: &Repository, id: ObjectId): ObjectResult;
export fn repoTryFindObject(repo: &Repository, id: ObjectId): ObjectResult;
export fn repoFindHeader(repo: &Repository, id: ObjectId): HeaderResult;
export fn repoTryFindHeader(repo: &Repository, id: ObjectId): HeaderResult;
export fn repoHasObject(repo: &Repository, id: ObjectId): bool;
export class CommitResult {
    commit: Commit?,
    err: GixError,
    fn ok(c: Commit): CommitResult;
    fn fail(err: GixError): CommitResult;
    fn isOk(): bool;
}

export class TreeResult {
    tree: Tree?,
    err: GixError,
    fn ok(t: Tree): TreeResult;
    fn fail(err: GixError): TreeResult;
    fn isOk(): bool;
}

export class BlobResult {
    blob: Blob?,
    err: GixError,
    fn ok(b: Blob): BlobResult;
    fn fail(err: GixError): BlobResult;
    fn isOk(): bool;
}

export class TagResult {
    tag: Tag?,
    err: GixError,
    fn ok(t: Tag): TagResult;
    fn fail(err: GixError): TagResult;
    fn isOk(): bool;
}

export fn repoFindCommit(repo: &Repository, id: ObjectId): CommitResult;
export fn repoTryFindCommit(repo: &Repository, id: ObjectId): CommitResult;
export fn repoFindTree(repo: &Repository, id: ObjectId): TreeResult;
export fn repoTryFindTree(repo: &Repository, id: ObjectId): TreeResult;
export fn repoFindBlob(repo: &Repository, id: ObjectId): BlobResult;
export fn repoTryFindBlob(repo: &Repository, id: ObjectId): BlobResult;
export fn repoFindTag(repo: &Repository, id: ObjectId): TagResult;
export fn repoTryFindTag(repo: &Repository, id: ObjectId): TagResult;
export fn repoEmptyTreeId(repo: &Repository): ObjectId;
export fn repoEmptyBlobId(repo: &Repository): ObjectId;
export fn repoEmptyTree(repo: &Repository): Tree;
export class WriteIdResult {
    id: Id?,
    err: GixError,
    fn ok(id: Id): WriteIdResult;
    fn fail(err: GixError): WriteIdResult;
    fn isOk(): bool;
}

export fn repoWriteObject(repo: &mut Repository, kind: ObjectKind, payload: &[]u8): WriteIdResult;
export fn repoWriteBlob(repo: &mut Repository, data: &[]u8): WriteIdResult;
export fn repoWriteTree(repo: &mut Repository, entries: &[]TreeEntryRef): WriteIdResult;
export fn repoWriteCommit(repo: &mut Repository, tree_id: ObjectId, parents: &[]ObjectId, author: ActorSignature, committer: ActorSignature, message: &[]u8): WriteIdResult;
export fn repoWriteTag(repo: &mut Repository, target_id: ObjectId, target_kind: ObjectKind, tag_name: &[]u8, tagger: ActorSignature?, message: &[]u8): WriteIdResult;
export fn repoCommitTreeWithParents(repo: &mut Repository, update_ref: (&[]u8)?, tree_id: ObjectId, parents: &[]ObjectId, message: &[]u8, author_opt: ActorSignature?, committer_opt: ActorSignature?): WriteIdResult;
export fn repoTag(repo: &mut Repository, tag_name: &[]u8, target_id: ObjectId, target_kind: ObjectKind, message: &[]u8, tagger_opt: ActorSignature?): WriteIdResult;
export fn repoEditTree(repo: &mut Repository, base_tree: &Tree): struct { editor: TreeEditor, err: GixError };
export fn repoDiffTreeToTree(lhs: &Tree, rhs: &Tree, opts: TreeDiffOptions): TreeDiffResult;
export enum MergeResolutionKind {
    Clean,
    Conflict
}

export class MergeBlobResult {
    resolution: MergeResolutionKind,
    content: []u8,
    conflict_count: usize,
    fn isClean(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn repoMergeBlobs(allocator: std.mem.Allocator, base: &[]u8, ours: &[]u8, theirs: &[]u8, ours_label: &[]u8, theirs_label: &[]u8): MergeBlobResult?;
export fn repoDefaultNotesRef(repo: &Repository): &[]u8;
export fn repoReadNote(repo: &Repository, notes_ref: &[]u8, target_id: ObjectId): BlobResult;
export class ReferenceResult {
    reference: Reference?,
    err: GixError,
    fn ok(r: Reference): ReferenceResult;
    fn fail(err: GixError): ReferenceResult;
    fn isOk(): bool;
}

export fn repoReferences(repo: &Repository): ReferencesPlatform;
export fn repoFindReference(repo: &Repository, partial_name: &[]u8): ReferenceResult;
export fn repoTryFindReference(repo: &Repository, partial_name: &[]u8): ReferenceResult;
export fn repoEditReference(repo: &mut Repository, edit: ReferenceEdit): GixError;
export fn repoEditReferences(repo: &mut Repository, edits: &[]ReferenceEdit): GixError;
export fn repoReference(repo: &mut Repository, full_name: &[]u8, target_id: ObjectId, expected: PreviousValue, log_message: &[]u8): ReferenceResult;
export fn repoTagReference(repo: &mut Repository, tag_name: &[]u8, target_id: ObjectId, expected: PreviousValue): ReferenceResult;
export fn repoHead(repo: &Repository): HeadResult;
export fn repoHeadId(repo: &Repository): RepositoryRefsIdRes1;
export fn repoHeadCommit(repo: &Repository): CommitResult;
export fn repoHeadTree(repo: &Repository): TreeResult;
export fn repoHeadTreeId(repo: &Repository): RepositoryRefsIdRes1;
export fn repoHeadName(repo: &Repository): ([]u8)?;
export fn repoHeadRef(repo: &Repository): ReferenceResult;
export fn repoSetHead(repo: &mut Repository, full_ref_name: &[]u8): GixError;
export fn repoSetHeadDetached(repo: &mut Repository, target_id: ObjectId): GixError;
export fn repoCreateBranch(repo: &mut Repository, branch_name: &[]u8, target_id: ObjectId, force: bool): ReferenceResult;
export fn repoDeleteBranch(repo: &mut Repository, branch_name: &[]u8): GixError;
export fn repoRenameBranch(repo: &mut Repository, old_name: &[]u8, new_name: &[]u8, force: bool): ReferenceResult;
export fn repoRevParse(repo: &Repository, spec_str: &[]u8): RevParseResult;
export fn repoRevParseSingle(repo: &Repository, expr: &[]u8): SingleRevResult;
export fn repoRevWalk(repo: &Repository, tips: &[]ObjectId): Ancestors;
export fn repoMergeBase(repo: &Repository, one: ObjectId, two: ObjectId): MergeBaseResult;
export fn repoMergeBaseOctopus(repo: &Repository, commits: &[]ObjectId): MergeBaseResult;
export fn repoIsAncestor(repo: &Repository, ancestor: ObjectId, descendant: ObjectId): bool;
export fn repoAheadBehind(repo: &Repository, local: ObjectId, upstream: ObjectId): AheadBehind;
export class RepositoryRefsIdRes1 {
    id: Id?,
    err: GixError,
}

export enum ConfiguredProtocolVersion {
    V0,
    V1,
    V2
}

export enum HttpFollowRedirects {
    Initial,
    True,
    False
}

export class ResolvedHttpTransportConfig {
    ssl_verify: bool,
    ssl_cainfo: (&[]u8)?,
    proxy: (&[]u8)?,
    user_agent: &[]u8,
    follow_redirects: HttpFollowRedirects,
    low_speed_limit: u32,
    low_speed_time_secs: u64,
    post_buffer_bytes: u64,
    connect_timeout_ms: u64?,
    extra_headers: GixList<[]const u8>,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ResolvedSshTransportConfig {
    command: (&[]u8)?,
    variant: SshVariant,
    disallow_shell: bool,
}

export class ResolvedTransportConfig {
    protocol_version: ConfiguredProtocolVersion,
    http: ResolvedHttpTransportConfig,
    ssh: ResolvedSshTransportConfig,
    connect_timeout_ms: u64?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn repoProtocolVersion(repo: &Repository): ConfiguredProtocolVersion;
export fn lookupHttpUrlScoped(entries: &[]ConfigKV, target_url: &[]u8, key: &[]u8): (&[]u8)?;
export fn repoHttpTransportConfig(repo: &Repository, target_url: &[]u8): ResolvedHttpTransportConfig;
export fn repoSshTransportConfig(repo: &Repository): ResolvedSshTransportConfig;
export fn repoTransportConfig(repo: &Repository, target_url: &[]u8): ResolvedTransportConfig;
export enum BranchRebaseMode {
    False,
    True,
    Merges,
    Interactive
}

export enum AutoSetupMerge {
    False,
    True,
    Always,
    Inherit,
    Simple
}

export enum AutoSetupRebase {
    Never,
    Local,
    Remote,
    Always
}

export class BranchConfig {
    remote_name: (&[]u8)?,
    push_remote_name: (&[]u8)?,
    merge_ref: (&[]u8)?,
    description: (&[]u8)?,
    rebase_mode: BranchRebaseMode?,
}

export fn repoBranchConfig(repo: &Repository, short_name: &[]u8): BranchConfig;
export fn repoBranchAutoSetupMerge(repo: &Repository): AutoSetupMerge;
export fn repoBranchAutoSetupRebase(repo: &Repository): AutoSetupRebase;
export fn repoRemoteDefaultNameFor(repo: &Repository, direction: Direction): (&[]u8)?;
export fn repoFindRemoteForBranch(repo: &Repository, branch_short_name: &[]u8, direction: Direction): RemoteResult;
export fn repoFindDefaultRemote(repo: &Repository, direction: Direction): RemoteResult;
export fn repoConfigString(repo: &Repository, section: &[]u8, subsection: (&[]u8)?, key: &[]u8): (&[]u8)?;
export fn repoConfigBool(repo: &Repository, section: &[]u8, subsection: (&[]u8)?, key: &[]u8): bool?;
export fn repoConfigInt(repo: &Repository, section: &[]u8, subsection: (&[]u8)?, key: &[]u8): i64?;
export fn repoConfigAllStrings(repo: &Repository, section: &[]u8, subsection: (&[]u8)?, key: &[]u8): GixList<[]const u8>;
export fn repoFetchSettings(repo: &Repository): FetchSettings;
export fn repoPushSettings(repo: &Repository): PushSettings;
export fn repoDiffSettings(repo: &Repository): DiffSettings;
export fn repoMergeSettings(repo: &Repository): MergeSettings;
export fn repoPackSettings(repo: &Repository): PackSettings;
export fn repoIndexSettings(repo: &Repository): IndexSettings;
export fn repoStatusSettings(repo: &Repository): StatusSettings;
export enum PushDefaultMode {
    Nothing,
    Current,
    Upstream,
    Simple,
    Matching
}

export fn repoPushDefaultMode(repo: &Repository): PushDefaultMode;
export fn repoHttpProxyAuthMethod(repo: &Repository, target_url: &[]u8): ProxyAuthMethod;
export fn repoHttpSslVersion(repo: &Repository, target_url: &[]u8): SslVersion;
export class CoreRepositoryConfig {
    bare: bool,
    filemode: bool,
    symlinks: bool,
    ignore_case: bool,
    precompose_unicode: bool,
    long_paths: bool,
    protect_hfs: bool,
    protect_ntfs: bool,
    abbrev_len: usize?,
    editor: (&[]u8)?,
    pager: (&[]u8)?,
    excludes_file: (&[]u8)?,
    attributes_file: (&[]u8)?,
    hooks_path: (&[]u8)?,
}

export fn repoCoreConfig(repo: &Repository): CoreRepositoryConfig;
export class BranchUpstreamInfo {
    remote_name: &[]u8,
    merge_ref: &[]u8,
    tracking_ref_owned: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn repoResolveBranchUpstream(repo: &Repository, branch_short_name: &[]u8): BranchUpstreamInfo?;
export fn isHostBypassedByNoProxy(target_host: &[]u8, no_proxy_list: &[]u8): bool;
export fn repoRewriteRemoteUrl(repo: &Repository, raw_url: &[]u8, direction: Direction): ([]u8)?;
export class ThreadSafeRepository {
    inner: Repository,
    fn open(allocator: std.mem.Allocator, directory: &[]u8): ThreadSafeRepoRes;
    fn openOpts(allocator: std.mem.Allocator, directory: &[]u8, opts: OpenOptions): ThreadSafeRepoRes;
    fn discover(allocator: std.mem.Allocator, directory: &[]u8): ThreadSafeRepoRes;
    fn init(allocator: std.mem.Allocator, directory: &[]u8, kind: CreateKind, opts: CreateOptions): ThreadSafeRepoRes;
    fn toThreadLocal(): Repository;
    fn gitDir(): &[]u8;
    fn workDir(): (&[]u8)?;
    fn deinit(_: auto);
}

export fn repoIntoSync(repo: Repository): ThreadSafeRepository;
export class MailmapEntry {
    new_name: ([]u8)?,
    new_email: ([]u8)?,
    old_name: ([]u8)?,
    old_email: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ResolvedIdentity {
    name: &[]u8,
    email: &[]u8,
}

export class Mailmap {
    entries: GixList<MailmapEntry>,
    allocator: std.mem.Allocator,
    fn empty(allocator: std.mem.Allocator): Mailmap;
    fn parseBytes(_: auto, data: &[]u8);
    fn resolve(name: &[]u8, email: &[]u8): ResolvedIdentity;
    fn len(): usize;
    fn deinit(_: auto);
}

export fn repoOpenMailmap(repo: &Repository): Mailmap;
export class CommitGraphHeader {
    version: u8,
    hash_version: u8,
    num_chunks: u8,
    num_base_graphs: u8,
    file_size: u64,
}

export fn repoCommitGraphHeader(repo: &Repository): CommitGraphHeader?;
export enum FsMonitorKind {
    Disabled,
    Builtin,
    HookCommand
}

export class FsMonitorConfig {
    kind: FsMonitorKind,
    hook_command: (&[]u8)?,
}

export fn repoFsMonitorConfig(repo: &Repository): FsMonitorConfig;
export class RepositoryLocationInfo {
    git_dir: &[]u8,
    common_dir: &[]u8,
    work_dir: (&[]u8)?,
    kind: RepositoryKind,
    is_bare: bool,
    is_linked_worktree: bool,
    is_shallow: bool,
    in_progress: InProgress?,
}

export fn repoLocationInfo(repo: &Repository): RepositoryLocationInfo;
export fn repoAttributes(repo: &Repository): AttributeStack;
export fn repoAttributesOnly(repo: &Repository): AttributeStack;
export fn repoBlameFile(repo: &Repository, file_path: &[]u8, suspect_commit: ObjectId?): BlameOutcome;
export fn repoCheckoutHead(repo: &Repository, opts: CheckoutOptions, interrupt: (&InterruptFlag)?): RepoCheckoutHeadRes;
export fn repoModulesFile(repo: &Repository): ModulesFile?;
export fn repoSubmoduleByName(repo: &Repository, modules: &ModulesFile, name: &[]u8): Submodule?;
export fn repoMainOrLinkedWorktree(repo: &Repository): Worktree?;
export class ThreadSafeRepoRes {
    repo: ThreadSafeRepository?,
    err: GixError,
    fn isOk(): bool;
}

export class RepoCheckoutHeadRes {
    outcome: CheckoutOutcome,
    err: GixError,
}

export class ByteBufferFreelist {
    buffers: GixList<[]u8>,
    max_buffers: usize,
    max_buffer_bytes: usize,
    hits: u64,
    misses: u64,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, max_buffers: usize, max_buffer_bytes: usize): ByteBufferFreelist;
    fn acquire(_: auto, min_cap: usize): ([]u8)?;
    fn release(_: auto, buf: []u8);
    fn pooledCount(): usize;
    fn clear(_: auto);
    fn deinit(_: auto);
}

export fn repoWriteShallowCommits(repo: &Repository, commits: &[]ObjectId): GixError;
export fn repoCommitterOrFallback(repo: &Repository): ActorSignature;
export fn repoAuthorOrFallback(repo: &Repository): ActorSignature;
export fn validateBranchShortName(short_name: &[]u8): GixError;
export fn formatLocalBranchFullName(allocator: std.mem.Allocator, short_name: &[]u8): BranchFullNameRes;
export class BranchFullNameRes {
    full_name: ([]u8)?,
    err: GixError,
}

export enum EmissionMode {
    Matching,
    CollapseDirectory
}

export enum ForDeletionMode {
    IgnoredDirectoriesCanHideNestedRepositories,
    FindNonBareRepositoriesInIgnoredDirectories,
    FindRepositoriesInIgnoredDirectories
}

export enum CollapsedEntriesEmissionMode {
    All,
    OnStatusMismatch
}

export enum DirEntryKind {
    File,
    Symlink,
    Directory,
    Repository,
    Untracked
}

export enum DirEntryStatus {
    Pruned,
    Tracked,
    Untracked,
    IgnoredExpendable,
    IgnoredPrecious
}

export class DirEntry {
    rela_path: []u8,
    status: DirEntryStatus,
    disk_kind: DirEntryKind?,
    index_kind: DirEntryKind?,
    pathspec_match: usize?,
    fn clone(allocator: std.mem.Allocator): DirEntry?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DirWalkStats {
    returned_entries: usize,
    read_dir_calls: usize,
    read_dir_errors: usize,
    interrupted: bool,
    fn empty(): DirWalkStats;
}

export class DirWalkOptions {
    precompose_unicode: bool,
    ignore_case: bool,
    recurse_repositories: bool,
    emit_pruned: bool,
    emit_ignored: EmissionMode?,
    for_deletion: ForDeletionMode?,
    emit_tracked: bool,
    emit_untracked: EmissionMode,
    emit_empty_directories: bool,
    classify_untracked_bare_repositories: bool,
    emit_collapsed: CollapsedEntriesEmissionMode?,
    symlinks_to_directories_are_ignored_like_directories: bool,
    empty_patterns_match_prefix: bool,
    fn fromFsCaps(caps: FsCapabilities): DirWalkOptions;
    fn defaults(): DirWalkOptions;
    fn emptyPatternsMatchPrefix(toggle: bool): DirWalkOptions;
    fn setEmptyPatternsMatchPrefix(_: auto, toggle: bool): &mut DirWalkOptions;
    fn recurseRepositories(toggle: bool): DirWalkOptions;
    fn setRecurseRepositories(_: auto, toggle: bool): &mut DirWalkOptions;
    fn emitPruned(toggle: bool): DirWalkOptions;
    fn setEmitPruned(_: auto, toggle: bool): &mut DirWalkOptions;
    fn emitIgnored(value: EmissionMode?): DirWalkOptions;
    fn setEmitIgnored(_: auto, value: EmissionMode?): &mut DirWalkOptions;
    fn forDeletion(value: ForDeletionMode?): DirWalkOptions;
    fn setForDeletion(_: auto, value: ForDeletionMode?): &mut DirWalkOptions;
    fn emitTracked(toggle: bool): DirWalkOptions;
    fn setEmitTracked(_: auto, toggle: bool): &mut DirWalkOptions;
    fn emitUntracked(mode: EmissionMode): DirWalkOptions;
    fn setEmitUntracked(_: auto, mode: EmissionMode): &mut DirWalkOptions;
    fn emitEmptyDirectories(toggle: bool): DirWalkOptions;
    fn setEmitEmptyDirectories(_: auto, toggle: bool): &mut DirWalkOptions;
    fn classifyUntrackedBareRepositories(toggle: bool): DirWalkOptions;
    fn setClassifyUntrackedBareRepositories(_: auto, toggle: bool): &mut DirWalkOptions;
    fn emitCollapsed(value: CollapsedEntriesEmissionMode?): DirWalkOptions;
    fn setEmitCollapsed(_: auto, value: CollapsedEntriesEmissionMode?): &mut DirWalkOptions;
    fn symlinksToDirectoriesAreIgnoredLikeDirectories(toggle: bool): DirWalkOptions;
    fn setSymlinksToDirectoriesAreIgnoredLikeDirectories(_: auto, toggle: bool): &mut DirWalkOptions;
}

export class DirWalkItem {
    entry: DirEntry,
    collapsed_directory_status: DirEntryStatus?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DirWalkOutcome {
    excludes: ExcludesStack,
    pathspec: Pathspec,
    traversal_root: []u8,
    stats: DirWalkStats,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DirWalkIter {
    items: GixList<DirWalkItem>,
    cursor: usize,
    out: DirWalkOutcome?,
    allocator: std.mem.Allocator,
    fn next(_: auto): DirWalkItem?;
    fn remaining(): usize;
    fn outcomeMut(_: auto): (&mut DirWalkOutcome)?;
    fn intoOutcome(_: auto): DirWalkOutcome?;
    fn deinit(_: auto);
}

export class DirWalkResult {
    iter: DirWalkIter?,
    err: GixError,
    fn ok(it: DirWalkIter): DirWalkResult;
    fn fail(err: GixError): DirWalkResult;
    fn isOk(): bool;
}

export fn repoDirwalkOptions(repo: &Repository): DirWalkOptions;
export fn repoDirwalkIter(repo: &Repository, index: &IndexFile, patterns: &[]&[]u8, interrupt: (&InterruptFlag)?, options: DirWalkOptions): DirWalkResult;
export enum StatusSubmoduleModeKind {
    AsConfigured,
    Given
}

export class StatusSubmoduleMode {
    kind: StatusSubmoduleModeKind,
    ignore: SubmoduleIgnore,
    check_dirty: bool,
    fn asConfigured(check_dirty: bool): StatusSubmoduleMode;
    fn given(ignore: SubmoduleIgnore, check_dirty: bool): StatusSubmoduleMode;
    fn disabled(): StatusSubmoduleMode;
    fn defaults(): StatusSubmoduleMode;
}

export enum UntrackedFiles {
    None,
    Collapsed,
    Files
}

export enum StatusSorting {
    ByPathCaseSensitive,
    ByPathCaseInsensitive
}

export class StatusRewriteConfig {
    percentage: u8,
    limit: usize,
    track_copies: bool,
    track_empty: bool,
    fn defaults(): StatusRewriteConfig;
}

export enum TrackRenamesKind {
    AsConfigured,
    Given,
    Disabled
}

export class TrackRenames {
    kind: TrackRenamesKind,
    rewrites: StatusRewriteConfig,
    fn asConfigured(): TrackRenames;
    fn given(cfg: StatusRewriteConfig): TrackRenames;
    fn disabled(): TrackRenames;
}

export class IndexWorktreeOptions {
    dirwalk_options: DirWalkOptions?,
    rewrites: StatusRewriteConfig?,
    sorting: StatusSorting?,
    thread_limit: usize?,
    check_stat: bool,
    ignore_case: bool,
    fn defaults(dirwalk: DirWalkOptions?): IndexWorktreeOptions;
}

export enum WorktreeModificationKind {
    ContentModified,
    TypeChanged,
    Removed,
    ExecutableBitChanged,
    SubmoduleDirty,
    Conflict
}

export enum IndexWorktreeItemKind {
    Modification,
    DirectoryContents,
    Rewrite
}

export class IndexWorktreeItem {
    kind: IndexWorktreeItemKind,
    rela_path: []u8,
    source_path: ([]u8)?,
    mod_kind: WorktreeModificationKind?,
    dir_status: DirEntryStatus?,
    index_id: ObjectId?,
    entry_index: usize?,
    similarity: u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum TreeIndexChangeKind {
    Addition,
    Deletion,
    Modification,
    Rewrite
}

export class TreeIndexChange {
    kind: TreeIndexChangeKind,
    location: []u8,
    source_location: ([]u8)?,
    prev_id: ObjectId?,
    new_id: ObjectId?,
    prev_mode: u32,
    new_mode: u32,
    similarity: u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum StatusItemKind {
    IndexWorktree,
    TreeIndex
}

export class StatusItem {
    kind: StatusItemKind,
    index_worktree: IndexWorktreeItem?,
    tree_index: TreeIndexChange?,
    fn fromIndexWorktree(item: IndexWorktreeItem): StatusItem;
    fn fromTreeIndex(change: TreeIndexChange): StatusItem;
    fn location(): &[]u8;
    fn isIndexWorktree(): bool;
    fn isTreeIndex(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class IndexWorktreeStats {
    checked_entries: usize,
    modified_entries: usize,
    untracked_entries: usize,
    ignored_entries: usize,
    conflict_entries: usize,
    fn empty(): IndexWorktreeStats;
}

export class TreeIndexOutcome {
    added: usize,
    deleted: usize,
    modified: usize,
    renamed: usize,
    fn empty(): TreeIndexOutcome;
    fn totalChanges(): usize;
}

export class PendingStatUpdate {
    entry_index: usize,
    new_size: u32,
    new_mtime_sec: u32,
}

export class StatusOutcome {
    index_worktree: IndexWorktreeStats,
    tree_index: TreeIndexOutcome?,
    pending_updates: GixList<PendingStatUpdate>,
    has_index: bool,
    fn empty(): StatusOutcome;
    fn hasChanges(): bool;
    fn writeChanges(_: auto, repo: &Repository): GixError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class StatusIter {
    items: GixList<StatusItem>,
    cursor: usize,
    out: StatusOutcome?,
    allocator: std.mem.Allocator,
    fn next(_: auto): StatusItem?;
    fn remaining(): usize;
    fn len(): usize;
    fn outcomeMut(_: auto): (&mut StatusOutcome)?;
    fn intoOutcome(_: auto): StatusOutcome?;
    fn deinit(_: auto);
}

export class StatusIterResult {
    iter: StatusIter?,
    err: GixError,
    fn ok(it: StatusIter): StatusIterResult;
    fn fail(err: GixError): StatusIterResult;
    fn isOk(): bool;
}

export class StatusPlatform {
    repo: &Repository,
    progress: Progress,
    custom_index: IndexFile?,
    head_tree: ObjectId?,
    has_explicit_head_tree: bool,
    submodules: StatusSubmoduleMode,
    index_worktree_options: IndexWorktreeOptions,
    tree_index_renames: TrackRenames,
    interrupt: (&InterruptFlag)?,
    fn init(repo: &Repository, progress: Progress): StatusPlatform;
    fn untrackedFiles(mode: UntrackedFiles): StatusPlatform;
    fn shouldInterrupt(flag: &InterruptFlag): StatusPlatform;
    fn indexWorktreeSubmodules(mode: StatusSubmoduleMode?): StatusPlatform;
    fn indexWorktreeRewrites(rewrites: StatusRewriteConfig?): StatusPlatform;
    fn sorting(mode: StatusSorting?): StatusPlatform;
    fn headTree(tree_id: ObjectId): StatusPlatform;
    fn treeIndexTrackRenames(renames: TrackRenames): StatusPlatform;
    fn intoIter(patterns: &[]&[]u8): StatusIterResult;
    fn intoIndexWorktreeIter(patterns: &[]&[]u8): StatusIterResult;
    fn executeStatus(patterns: &[]&[]u8, include_tree_index: bool): StatusIterResult;
}

export fn repoStatus(repo: &Repository, progress: Progress): StatusPlatform;
export fn repoIsDirty(repo: &Repository): RepoDirtyRes;
export class RepoDirtyRes {
    dirty: bool,
    err: GixError,
}

export class StatusSummary {
    staged_added: usize,
    staged_modified: usize,
    staged_deleted: usize,
    staged_renamed: usize,
    worktree_modified: usize,
    worktree_deleted: usize,
    worktree_type_changed: usize,
    untracked: usize,
    ignored: usize,
    conflicts: usize,
    fn empty(): StatusSummary;
    fn isClean(): bool;
    fn isCompletelyClean(): bool;
    fn totalStaged(): usize;
    fn totalWorktree(): usize;
}

export fn summarizeStatusItems(items: &[]StatusItem): StatusSummary;
export fn computeBlobSimilarityPercent(a: &[]u8, b: &[]u8): u8;
export fn detectExactTreeIndexRenames(allocator: std.mem.Allocator, items: &mut GixList<StatusItem>): usize;
export fn formatStatusItemPorcelainV1(allocator: std.mem.Allocator, item: &StatusItem): ([]u8)?;
export fn formatStatusPorcelainV1(allocator: std.mem.Allocator, items: &[]StatusItem): ([]u8)?;
export enum SubmoduleUpdate {
    Checkout,
    Rebase,
    Merge,
    None,
    Command
}

export enum SubmoduleBranchKind {
    CurrentInSuperproject,
    Name
}

export class SubmoduleBranch {
    kind: SubmoduleBranchKind,
    name: &[]u8,
    fn parse(raw: &[]u8): SubmoduleBranch?;
}

export enum SubmoduleFetchRecurse {
    No,
    OnDemand,
    Yes
}

export enum SubmoduleIgnore {
    None,
    Untracked,
    Dirty,
    All
}

export class SubmoduleState {
    repository_exists: bool,
    is_old_form: bool,
    worktree_checkout: bool,
    superproject_configuration: bool,
    fn empty(): SubmoduleState;
}

export class SubmoduleStatus {
    state: SubmoduleState,
    index_id: ObjectId?,
    checked_out_head_id: ObjectId?,
    has_worktree_changes: bool,
    checked_worktree: bool,
    fn empty(): SubmoduleStatus;
    fn isDirty(): bool?;
}

export fn validateSubmoduleName(name: &[]u8): GixError;
export fn validateSubmodulePath(path: &[]u8): GixError;
export fn submoduleGitDirFromName(allocator: std.mem.Allocator, git_dir: &[]u8, name: &[]u8): SubmodulePathRes;
export fn resolveRelativeSubmoduleUrl(allocator: std.mem.Allocator, remote_url: &[]u8, raw_sub_url: &[]u8): SubmodulePathRes;
export class ModulesFile {
    entries: GixList<ConfigKV>,
    names: GixList<[]u8>,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8): ModulesFile;
    fn lookupValue(name: &[]u8, key: &[]u8): (&[]u8)?;
    fn deinit(_: auto);
}

export fn loadModulesFile(repo: &Repository): ModulesFile?;
export class Submodule {
    repo: &Repository,
    modules: &ModulesFile,
    name_buf: &[]u8,
    fn init(repo: &Repository, modules: &ModulesFile, name_str: &[]u8): Submodule;
    fn name(): &[]u8;
    fn validatedName(): SubmoduleStrRes;
    fn lookupEffective(key: &[]u8): (&[]u8)?;
    fn tryPath(): SubmoduleStrRes;
    fn path(): SubmoduleStrRes;
    fn url(): SubmoduleStrRes;
    fn resolvedUrl(allocator: std.mem.Allocator): SubmodulePathRes;
    fn update(): SubmoduleUpdate?;
    fn branch(): SubmoduleBranch?;
    fn fetchRecurse(): SubmoduleFetchRecurse?;
    fn ignore(): SubmoduleIgnore?;
    fn shallow(): bool?;
    fn isActive(): bool;
    fn indexId(): SubmoduleOidRes;
    fn headId(): SubmoduleOidRes;
    fn gitDir(allocator: std.mem.Allocator): SubmodulePathRes;
    fn workDir(allocator: std.mem.Allocator): SubmodulePathRes;
    fn gitDirTryOldForm(allocator: std.mem.Allocator): SubmodulePathRes;
    fn state(): SubmoduleStateRes;
    fn open(): SubmoduleRepoRes;
    fn status(ignore_mode: SubmoduleIgnore, check_dirty: bool): SubmoduleStatusRes;
}

export class SubmodulePathRes {
    path: ([]u8)?,
    err: GixError,
}

export class SubmoduleStrRes {
    value: (&[]u8)?,
    err: GixError,
}

export class SubmoduleOidRes {
    id: ObjectId?,
    err: GixError,
}

export class SubmoduleStateRes {
    state: SubmoduleState,
    err: GixError,
}

export class SubmoduleRepoRes {
    repo: Repository?,
    err: GixError,
}

export class SubmoduleStatusRes {
    status: SubmoduleStatus,
    err: GixError,
}

export fn setWorktreeLockFile(allocator: std.mem.Allocator, wt_git_dir: &[]u8, reason: (&[]u8)?): GixError;
export class WorktreeProxy {
    parent: &Repository,
    git_dir_owned: []u8,
    fn init(parent: &Repository, git_dir: &[]u8): WorktreeProxy?;
    fn initIfGitdirExists(parent: &Repository, git_dir: &[]u8): WorktreeProxy?;
    fn gitDir(): &[]u8;
    fn id(): &[]u8;
    fn dotGitPath(allocator: std.mem.Allocator): WorktreePathRes;
    fn base(allocator: std.mem.Allocator): WorktreePathRes;
    fn isLocked(): bool;
    fn lockReason(allocator: std.mem.Allocator): ([]u8)?;
    fn isPrunable(): bool;
    fn setLock(reason: (&[]u8)?): GixError;
    fn intoRepo(): WorktreeRepoRes;
    fn intoRepoWithPossiblyInaccessibleWorktree(): WorktreeRepoRes;
    fn deinit(_: auto);
}

export class Worktree {
    parent: &Repository,
    path: &[]u8,
    fn fromRepo(repo: &Repository): Worktree?;
    fn base(): &[]u8;
    fn id(): (&[]u8)?;
    fn isMain(): bool;
    fn isLocked(): bool;
    fn lockReason(allocator: std.mem.Allocator): ([]u8)?;
    fn dotGitExists(): bool;
    fn setLock(reason: (&[]u8)?): GixError;
    fn openIndex(): WorktreeIndexRes;
    fn excludes(): ExcludesStack;
    fn pathspec(patterns: &[]&[]u8): WorktreePathspecRes;
}

export fn repoWorktrees(repo: &Repository): WorktreeListRes;
export class CheckoutOptions {
    overwrite_existing: bool,
    destination_is_initially_empty: bool,
    keep_going: bool,
    write_index: bool,
    fn defaults(): CheckoutOptions;
}

export class CheckoutOutcome {
    files_written: usize,
    bytes_written: u64,
    directories_created: usize,
    collisions: usize,
    errors: usize,
    fn empty(): CheckoutOutcome;
}

export fn checkoutTreeToWorktree(repo: &Repository, tree_id: ObjectId, workdir: &[]u8, opts: CheckoutOptions, interrupt: (&InterruptFlag)?): CheckoutTreeRes;
export enum WorktreeAddTargetKind {
    Detached,
    ExistingBranch,
    NewBranch,
    Orphan
}

export class WorktreeAddOptions {
    target_kind: WorktreeAddTargetKind,
    branch_name: (&[]u8)?,
    commit_id: ObjectId?,
    checkout: bool,
    lock_reason: (&[]u8)?,
    force: bool,
    fn detached(commit_id: ObjectId): WorktreeAddOptions;
    fn newBranch(branch_name: &[]u8, commit_id: ObjectId): WorktreeAddOptions;
    fn orphan(branch_name: &[]u8): WorktreeAddOptions;
}

export class WorktreeAddOutcome {
    id: []u8,
    git_dir: []u8,
    work_dir: []u8,
    checkout: CheckoutOutcome,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn repoAddWorktree(repo: &mut Repository, dest_path: &[]u8, opts: WorktreeAddOptions): WorktreeAddRes;
export class WorktreeRemoveOptions {
    force: bool,
    remove_locked: bool,
    fn defaults(): WorktreeRemoveOptions;
}

export fn repoRemoveWorktree(proxy: &WorktreeProxy, opts: WorktreeRemoveOptions): GixError;
export class WorktreePathRes {
    path: ([]u8)?,
    err: GixError,
}

export class WorktreeRepoRes {
    repo: Repository?,
    err: GixError,
}

export class WorktreeIndexRes {
    index: IndexFile?,
    err: GixError,
}

export class WorktreePathspecRes {
    ps: Pathspec,
    err: GixError,
}

export class WorktreeListRes {
    proxies: GixList<WorktreeProxy>,
    err: GixError,
}

export class CheckoutTreeRes {
    outcome: CheckoutOutcome,
    err: GixError,
}

export class WorktreeAddRes {
    outcome: WorktreeAddOutcome?,
    err: GixError,
}

export fn validateWorktreeId(id: &[]u8): GixError;
export fn isBranchCheckedOutInWorktrees(repo: &Repository, branch_full_name: &[]u8): bool;
export class WorktreePruneOptions {
    dry_run: bool,
    prune_locked: bool,
    fn defaults(): WorktreePruneOptions;
}

export class WorktreePruneOutcome {
    pruned_ids: GixList<[]u8>,
    skipped_locked: usize,
    kept_active: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn repoPruneWorktrees(repo: &Repository, opts: WorktreePruneOptions): WorktreePruneRes;
export class WorktreePruneRes {
    outcome: WorktreePruneOutcome,
    err: GixError,
}

export fn repoRepairWorktree(proxy: &WorktreeProxy, new_worktree_base: &[]u8): GixError;
export enum CloneKind {
    Bare,
    WithWorktree
}

export class CloneCreateOptions {
    destination_must_be_empty: bool,
    object_hash: HashKind,
    initial_branch: (&[]u8)?,
    fn defaults(): CloneCreateOptions;
}

export enum CloneProgressId {
    CheckoutFiles,
    BytesWritten
}

export fn validateCloneRevision(rev: &[]u8): GixError;
export class PrepareCheckout {
    repo_opt: Repository?,
    remove_worktree_on_drop: bool,
    allocator: std.mem.Allocator,
    fn repo(): (&Repository)?;
    fn persist(_: auto): Repository?;
    fn mainWorktree(_: auto, progress: &mut Progress, interrupt: (&InterruptFlag)?): CloneCheckoutRes;
    fn deinit(_: auto);
}

export class CloneFetchOutcome {
    objects_copied: usize,
    refs_updated: usize,
    default_branch: ([]u8)?,
    is_empty_remote: bool,
    fn empty(): CloneFetchOutcome;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PrepareFetch {
    repo_opt: Repository?,
    url_owned: []u8,
    remote_name_owned: ([]u8)?,
    ref_name_owned: ([]u8)?,
    revision_owned: ([]u8)?,
    config_overrides: GixList<[]u8>,
    shallow: ShallowMode,
    fetch_options: RefMapOptions,
    kind: CloneKind,
    remove_worktree_on_drop: bool,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, url: &[]u8, dest_path: &[]u8, kind: CloneKind, create_opts: CloneCreateOptions, open_opts: OpenOptions): PrepareFetchRes;
    fn withRemoteName(_: auto, name: &[]u8): GixError;
    fn withRefName(_: auto, name: &[]u8): GixError;
    fn withRevision(_: auto, rev: &[]u8): GixError;
    fn withShallow(_: auto, mode: ShallowMode);
    fn withConfigOverride(_: auto, kv_expr: &[]u8): GixError;
    fn withFetchOptions(_: auto, opts: RefMapOptions);
    fn persist(_: auto): Repository?;
    fn fetchOnly(_: auto, progress: &mut Progress, interrupt: (&InterruptFlag)?): CloneFetchOnlyRes;
    fn fetchThenCheckout(_: auto, progress: &mut Progress, interrupt: (&InterruptFlag)?): CloneFetchCheckoutRes;
    fn deinit(_: auto);
}

export fn prepareClone(allocator: std.mem.Allocator, url: &[]u8, dest_path: &[]u8): PrepareFetchRes;
export fn prepareCloneBare(allocator: std.mem.Allocator, url: &[]u8, dest_path: &[]u8): PrepareFetchRes;
export class PrepareFetchRes {
    prep: PrepareFetch?,
    err: GixError,
    fn isOk(): bool;
}

export class CloneFetchOnlyRes {
    repo: Repository?,
    outcome: CloneFetchOutcome,
    err: GixError,
    fn isOk(): bool;
}

export class CloneFetchCheckoutRes {
    checkout: PrepareCheckout?,
    outcome: CloneFetchOutcome,
    err: GixError,
    fn isOk(): bool;
}

export class CloneCheckoutRes {
    repo: Repository?,
    outcome: CheckoutOutcome,
    err: GixError,
    fn isOk(): bool;
}

export enum CloneRefLayout {
    WorktreeTracking,
    BareMirror,
    SingleBranch,
    DetachedRevision
}

export class CloneRefSpecPlan {
    layout: CloneRefLayout,
    remote_name: []u8,
    fetch_specs: GixList<[]u8>,
    persist_specs_in_config: bool,
    configure_upstream: bool,
    tags_mode: TagsMode,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn computeCloneRefSpecPlan(allocator: std.mem.Allocator, kind: CloneKind, remote_name: &[]u8, ref_name: (&[]u8)?, revision: (&[]u8)?): CloneRefSpecPlan;
export enum CloneHeadResolutionKind {
    Branch,
    Detached,
    Unborn
}

export class CloneHeadResolution {
    kind: CloneHeadResolutionKind,
    branch_name: ([]u8)?,
    commit_id: ObjectId?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn validateCloneRemoteName(name: &[]u8): GixError;
export class ParsedConfigOverride {
    key: &[]u8,
    value: &[]u8,
}

export fn parseCloneConfigOverride(expr: &[]u8): ParsedConfigOverride?;
export fn canonicalizeCloneUrl(allocator: std.mem.Allocator, raw_url: &[]u8, base_dir: &[]u8): CloneUrlRes;
export class CloneUrlRes {
    url: ([]u8)?,
    err: GixError,
}

export fn writeRemoteHeadSymref(repo: &mut Repository, remote_name: &[]u8, default_branch: &[]u8): GixError;
export enum DependencyKind {
    Configuration,
    Ignore,
    Attributes
}

export class WatchedDependency {
    path: []u8,
    kind: DependencyKind,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class NotifyLayout {
    git_dir: []u8,
    common_dir: []u8,
    index: []u8,
    worktree: ([]u8)?,
    dependencies: GixList<WatchedDependency>,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum WorktreeScope {
    Paths,
    All
}

export class NotifyChanges {
    configuration: bool,
    ignores: bool,
    attributes: bool,
    layout: bool,
    references: bool,
    operations: bool,
    index: bool,
    objects: bool,
    worktree_scope: WorktreeScope?,
    fn empty(): NotifyChanges;
    fn metadataAll(): NotifyChanges;
    fn isEmpty(): bool;
    fn merge(_: auto, other: NotifyChanges);
}

export enum MetadataScope {
    SelectedOnly,
    Primary,
    Other
}

export class ClassifyResult {
    changes: NotifyChanges,
    refresh_inventory: bool,
}

export fn notifySamePath(a: &[]u8, b: &[]u8, ignore_case: bool): bool;
export fn notifyStripPrefix(path: &[]u8, base: &[]u8, ignore_case: bool): (&[]u8)?;
export fn notifyIsBeneath(path: &[]u8, base: &[]u8, ignore_case: bool): bool;
export fn isPrivateWorktreeMetadata(path: &[]u8, common_dir: &[]u8, ignore_case: bool): bool;
export fn classifyDependencies(path: &[]u8, layout: &NotifyLayout, ignore_case: bool): ClassifyResult;
export fn classifyMetadataScoped(path: &[]u8, layout: &NotifyLayout, ignore_case: bool, scope: MetadataScope): ClassifyResult;
export fn classifyMetadata(path: &[]u8, layout: &NotifyLayout, ignore_case: bool): ClassifyResult;
export fn classifyWorktreePath(path: &[]u8, layout: &NotifyLayout, ignore_case: bool): ClassifyResult;
export enum LockfileKind {
    None,
    IndexLock,
    ConfigLock,
    PackedRefsLock,
    ShallowLock,
    RefLock,
    HeadLock,
    OtherLock
}

export fn classifyLockfile(path: &[]u8, layout: &NotifyLayout, ignore_case: bool): LockfileKind;
export fn isWorktreePrivateRefPath(path: &[]u8, git_or_common_dir: &[]u8, ignore_case: bool): bool;
export fn classifySubmoduleMetadata(path: &[]u8, layout: &NotifyLayout, ignore_case: bool): ClassifyResult;
export fn classifyReflogPath(path: &[]u8, layout: &NotifyLayout, ignore_case: bool): ClassifyResult;
export fn classifyHooksPath(path: &[]u8, layout: &NotifyLayout, ignore_case: bool): ClassifyResult;
export enum WorktreeEventTarget {
    Unrelated,
    SharedMetadata,
    PrimaryWorktree,
    LinkedWorktree
}

export class RoutedClassification {
    target: WorktreeEventTarget,
    linked_worktree_id: (&[]u8)?,
    result: ClassifyResult,
}

export fn routeAndClassifyPath(path: &[]u8, layout: &NotifyLayout, ignore_case: bool, scope: MetadataScope): RoutedClassification;
export fn countAffectedSubsystems(changes: &NotifyChanges): usize;
export fn requiresRepositoryReload(changes: &NotifyChanges): bool;
export fn invalidatesStatus(changes: &NotifyChanges): bool;
export fn formatChangesSummary(allocator: std.mem.Allocator, changes: &NotifyChanges): ([]u8)?;
export class CoverageMatcher {
    layout: &NotifyLayout,
    watch_worktree: bool,
    ignore_case: bool,
    fn init(layout: &NotifyLayout, watch_worktree: bool, ignore_case: bool): CoverageMatcher;
    fn isCovered(path: &[]u8): bool;
    fn isTemporaryNoise(path: &[]u8): bool;
}

export enum WatchMode {
    NonRecursive,
    Recursive
}

export class WatchTarget {
    path: []u8,
    mode: WatchMode,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WatchInventory {
    targets: GixList<WatchTarget>,
    ignore_case: bool,
    fn empty(ignore_case: bool): WatchInventory;
    fn addTarget(_: auto, allocator: std.mem.Allocator, path: &[]u8, mode: WatchMode): bool;
    fn len(): usize;
    fn contains(path: &[]u8): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn buildWatchInventory(allocator: std.mem.Allocator, layout: &NotifyLayout, watch_worktree: bool, ignore_case: bool): WatchInventory;
export class InventoryDiff {
    to_add: GixList<WatchTarget>,
    to_remove: GixList<[]u8>,
    fn isEmpty(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn diffWatchInventories(allocator: std.mem.Allocator, old_inv: &WatchInventory, new_inv: &WatchInventory): InventoryDiff;
export enum FsEventKind {
    Create,
    Modify,
    Remove,
    Rename,
    Rescan
}

export class RawFsEvent {
    kind: FsEventKind,
    path: &[]u8,
    secondary_path: (&[]u8)?,
    fn single(kind: FsEventKind, path: &[]u8): RawFsEvent;
    fn rename(from_path: &[]u8, to_path: &[]u8): RawFsEvent;
}

export class NotifyBatch {
    changes: NotifyChanges,
    worktree_paths: GixList<[]u8>,
    needs_inventory_refresh: bool,
    overflowed: bool,
    event_count: usize,
    fn empty(): NotifyBatch;
    fn isEmpty(): bool;
    fn addWorktreePath(_: auto, allocator: std.mem.Allocator, rel_path: &[]u8, max_paths: usize, ignore_case: bool);
    fn clearWorktreePaths(_: auto, allocator: std.mem.Allocator);
    fn markOverflow(_: auto, allocator: std.mem.Allocator);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MonitorOptions {
    debounce_ms: u64,
    watch_worktree: bool,
    watch_all_worktrees: bool,
    ignore_case: bool,
    max_worktree_paths: usize,
    fn defaults(): MonitorOptions;
}

export fn buildNotifyLayoutFromRepo(repo: &Repository): NotifyLayoutRes;
export class RepositoryMonitor {
    layout: NotifyLayout,
    inventory: WatchInventory,
    options: MonitorOptions,
    pending: NotifyBatch,
    scope: MetadataScope,
    allocator: std.mem.Allocator,
    fn init(repo: &Repository, opts: MonitorOptions): MonitorInitRes;
    fn ingestPath(_: auto, abs_path: &[]u8);
    fn ingestEvent(_: auto, ev: RawFsEvent);
    fn drainBatch(_: auto): NotifyBatch;
    fn refreshInventory(_: auto): InventoryDiff;
    fn deinit(_: auto);
}

export class AsyncNotifyStream {
    queue: GixList<NotifyBatch>,
    head: usize,
    closed: bool,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): AsyncNotifyStream;
    fn push(_: auto, batch: NotifyBatch): bool;
    fn pollNext(_: auto): NotifyBatch?;
    fn pendingCount(): usize;
    fn close(_: auto);
    fn deinit(_: auto);
}

export class NotifyLayoutRes {
    layout: NotifyLayout?,
    err: GixError,
}

export class MonitorInitRes {
    monitor: RepositoryMonitor?,
    err: GixError,
    fn isOk(): bool;
}

export class DebounceWindow {
    debounce_ms: u64,
    max_wait_ms: u64,
    first_event_ms: u64?,
    last_event_ms: u64?,
    fn init(debounce_ms: u64, max_wait_ms: u64): DebounceWindow;
    fn recordEvent(_: auto, now_ms: u64);
    fn isReady(now_ms: u64): bool;
    fn reset(_: auto);
}

export class NotifyMonitorStats {
    events_ingested: u64,
    batches_emitted: u64,
    overflows: u64,
    inventory_refreshes: u64,
    noise_events_skipped: u64,
    fn empty(): NotifyMonitorStats;
}

export class LinkedWorktreeSlot {
    id: []u8,
    git_dir: []u8,
    work_dir: ([]u8)?,
    pending: NotifyBatch,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MultiWorktreeMonitor {
    primary: RepositoryMonitor,
    linked: GixList<LinkedWorktreeSlot>,
    debounce: DebounceWindow,
    stats: NotifyMonitorStats,
    fn init(repo: &Repository, opts: MonitorOptions): MultiMonitorInitRes;
    fn discoverLinkedWorktrees(_: auto, repo: &Repository);
    fn ingestEventAt(_: auto, ev: RawFsEvent, now_ms: u64);
    fn linkedWorktreeCount(): usize;
    fn pollPrimaryBatch(_: auto, now_ms: u64): NotifyBatch?;
    fn deinit(_: auto);
}

export class MultiMonitorInitRes {
    monitor: MultiWorktreeMonitor?,
    err: GixError,
    fn isOk(): bool;
}

export enum CoreAbbrevMode {
    Auto,
    No,
    Fixed
}

export class CoreAbbrevValue {
    mode: CoreAbbrevMode,
    length: usize,
    err: GixError,
    fn okAuto(): CoreAbbrevValue;
    fn okNo(): CoreAbbrevValue;
    fn okFixed(len: usize): CoreAbbrevValue;
    fn fail(msg: &[]u8): CoreAbbrevValue;
    fn isOk(): bool;
}

export fn validateCoreAbbrev(raw: &[]u8, max_hex_len: usize): CoreAbbrevValue;
export enum AutoCrlfMode {
    False,
    True,
    Input
}

export class AutoCrlfRes {
    mode: AutoCrlfMode,
    err: GixError,
}

export fn validateCoreAutoCrlf(raw: &[]u8): AutoCrlfRes;
export enum CoreEolMode {
    Lf,
    Crlf,
    Native
}

export class CoreEolRes {
    mode: CoreEolMode,
    err: GixError,
}

export fn validateCoreEol(raw: &[]u8): CoreEolRes;
export enum CheckStatMode {
    Default,
    Minimal
}

export class CheckStatRes {
    mode: CheckStatMode,
    err: GixError,
}

export fn validateCoreCheckStat(raw: &[]u8): CheckStatRes;
export enum SafeCrlfMode {
    False,
    True,
    Warn
}

export class SafeCrlfRes {
    mode: SafeCrlfMode,
    err: GixError,
}

export fn validateCoreSafeCrlf(raw: &[]u8): SafeCrlfRes;
export enum LogAllRefUpdatesMode {
    False,
    True,
    Always
}

export class LogAllRefUpdatesRes {
    mode: LogAllRefUpdatesMode,
    err: GixError,
}

export fn validateCoreLogAllRefUpdates(raw: &[]u8): LogAllRefUpdatesRes;
export enum CoreSharedRepository {
    Umask,
    Group,
    All,
    Octal
}

export class SharedRepoRes {
    kind: CoreSharedRepository,
    octal_mode: u32,
    err: GixError,
}

export fn validateCoreSharedRepository(raw: &[]u8): SharedRepoRes;
export class CoreRepoFormatRes {
    version: u32,
    err: GixError,
}

export fn validateCoreRepositoryFormatVersion(raw: &[]u8): CoreRepoFormatRes;
export class CoreDeltaBaseCacheLimitRes {
    bytes: u64,
    err: GixError,
}

export fn validateCoreDeltaBaseCacheLimit(raw: &[]u8): CoreDeltaBaseCacheLimitRes;
export class CoreCompressionRes {
    level: i32,
    err: GixError,
}

export fn validateCoreCompression(raw: &[]u8): CoreCompressionRes;
export enum HttpProtocolVersion {
    Http1_1,
    Http2
}

export class HttpVersionRes {
    version: HttpProtocolVersion,
    err: GixError,
}

export fn validateHttpVersion(raw: &[]u8): HttpVersionRes;
export enum HttpSslVersion {
    Default,
    TlsV1,
    SslV2,
    SslV3,
    TlsV1_0,
    TlsV1_1,
    TlsV1_2,
    TlsV1_3
}

export class HttpSslVersionRes {
    version: HttpSslVersion,
    err: GixError,
}

export fn validateHttpSslVersion(raw: &[]u8): HttpSslVersionRes;
export enum HttpFollowRedirects {
    Initial,
    All,
    None
}

export class HttpFollowRedirectsRes {
    mode: HttpFollowRedirects,
    err: GixError,
}

export fn validateHttpFollowRedirects(raw: &[]u8): HttpFollowRedirectsRes;
export enum HttpProxyAuthMethod {
    AnyAuth,
    Basic,
    Digest,
    Negotiate,
    Ntlm
}

export class HttpProxyAuthMethodRes {
    method: HttpProxyAuthMethod,
    err: GixError,
}

export fn validateHttpProxyAuthMethod(raw: &[]u8): HttpProxyAuthMethodRes;
export class HttpLowSpeedRes {
    limit_bytes_per_sec: u64,
    time_secs: u64,
    err: GixError,
}

export fn validateHttpLowSpeed(limit_raw: &[]u8, time_raw: &[]u8): HttpLowSpeedRes;
export enum DiffAlgorithmConfig {
    Myers,
    Minimal,
    Patience,
    Histogram
}

export class DiffAlgorithmRes {
    algo: DiffAlgorithmConfig,
    err: GixError,
}

export fn validateDiffAlgorithm(raw: &[]u8): DiffAlgorithmRes;
export enum DiffRenamesConfig {
    Disabled,
    Renames,
    Copies
}

export class DiffRenamesRes {
    mode: DiffRenamesConfig,
    err: GixError,
}

export fn validateDiffRenames(raw: &[]u8): DiffRenamesRes;
export enum DiffSubmoduleMode {
    Short,
    Log,
    Diff
}

export class DiffSubmoduleRes {
    mode: DiffSubmoduleMode,
    err: GixError,
}

export fn validateDiffSubmodule(raw: &[]u8): DiffSubmoduleRes;
export enum MergeConflictStyle {
    Merge,
    Diff3,
    ZDiff3
}

export class MergeConflictStyleRes {
    style: MergeConflictStyle,
    err: GixError,
}

export fn validateMergeConflictStyle(raw: &[]u8): MergeConflictStyleRes;
export enum MergeFfMode {
    True,
    False,
    Only
}

export class MergeFfRes {
    mode: MergeFfMode,
    err: GixError,
}

export fn validateMergeFf(raw: &[]u8): MergeFfRes;
export enum ProtocolVersionConfig {
    V0,
    V1,
    V2
}

export class ProtocolVersionRes {
    version: ProtocolVersionConfig,
    err: GixError,
}

export fn validateProtocolVersion(raw: &[]u8): ProtocolVersionRes;
export enum ProtocolAllowPolicy {
    Always,
    Never,
    User
}

export class ProtocolAllowRes {
    policy: ProtocolAllowPolicy,
    err: GixError,
}

export fn validateProtocolAllow(raw: &[]u8): ProtocolAllowRes;
export enum FetchNegotiationAlgorithm {
    Consecutive,
    Skipping,
    Noop
}

export class FetchNegotiationRes {
    algo: FetchNegotiationAlgorithm,
    err: GixError,
}

export fn validateFetchNegotiationAlgorithm(raw: &[]u8): FetchNegotiationRes;
export enum FetchRecurseSubmodules {
    No,
    OnDemand,
    Yes
}

export class FetchRecurseSubmodulesRes {
    mode: FetchRecurseSubmodules,
    err: GixError,
}

export fn validateFetchRecurseSubmodules(raw: &[]u8): FetchRecurseSubmodulesRes;
export enum GpgFormatConfig {
    OpenPgp,
    X509,
    Ssh
}

export class GpgFormatRes {
    fmt: GpgFormatConfig,
    err: GixError,
}

export fn validateGpgFormat(raw: &[]u8): GpgFormatRes;
export enum ExtensionsObjectFormat {
    Sha1,
    Sha256
}

export class ExtensionsObjectFormatRes {
    fmt: ExtensionsObjectFormat,
    err: GixError,
}

export fn validateExtensionsObjectFormat(raw: &[]u8): ExtensionsObjectFormatRes;
export enum ExtensionsRefStorage {
    Files,
    Reftable
}

export class ExtensionsRefStorageRes {
    storage: ExtensionsRefStorage,
    err: GixError,
}

export fn validateExtensionsRefStorage(raw: &[]u8): ExtensionsRefStorageRes;
export enum StatusUntrackedFilesMode {
    No,
    Normal,
    All
}

export class StatusUntrackedFilesRes {
    mode: StatusUntrackedFilesMode,
    err: GixError,
}

export fn validateStatusShowUntrackedFiles(raw: &[]u8): StatusUntrackedFilesRes;
export enum SshVariantConfig {
    Auto,
    Ssh,
    Plink,
    Putty,
    TortoisePlink,
    Simple
}

export class SshVariantRes {
    variant: SshVariantConfig,
    err: GixError,
}

export fn validateSshVariant(raw: &[]u8): SshVariantRes;
export enum BranchAutoSetupMerge {
    False,
    True,
    Always,
    Inherit,
    Simple
}

export class BranchAutoSetupMergeRes {
    mode: BranchAutoSetupMerge,
    err: GixError,
}

export fn validateBranchAutoSetupMerge(raw: &[]u8): BranchAutoSetupMergeRes;
export enum PushDefaultMode {
    Nothing,
    Current,
    Upstream,
    Tracking,
    Simple,
    Matching
}

export class PushDefaultRes {
    mode: PushDefaultMode,
    err: GixError,
}

export fn validatePushDefault(raw: &[]u8): PushDefaultRes;
export enum RemoteTagOptMode {
    Default,
    AllTags,
    NoTags
}

export class RemoteTagOptRes {
    mode: RemoteTagOptMode,
    err: GixError,
}

export fn validateRemoteTagOpt(raw: &[]u8): RemoteTagOptRes;
export enum IndexVersionConfig {
    V2,
    V3,
    V4
}

export class IndexVersionRes {
    version: IndexVersionConfig,
    err: GixError,
}

export fn validateIndexVersion(raw: &[]u8): IndexVersionRes;
export enum PackIndexVersionConfig {
    V1,
    V2
}

export class PackIndexVersionRes {
    version: PackIndexVersionConfig,
    err: GixError,
}

export fn validatePackIndexVersion(raw: &[]u8): PackIndexVersionRes;
export enum CheckoutWorkersMode {
    Sequential,
    Auto,
    Fixed
}

export class CheckoutWorkersRes {
    mode: CheckoutWorkersMode,
    count: usize,
    err: GixError,
}

export fn validateCheckoutWorkers(raw: &[]u8): CheckoutWorkersRes;
export enum GitoxideAllowProtocol {
    Always,
    Never,
    User
}

export class GitoxideAllowProtocolRes {
    policy: GitoxideAllowProtocol,
    err: GixError,
}

export fn validateGitoxideAllowProtocolFromUser(raw: &[]u8): GitoxideAllowProtocolRes;
export class GitoxideHttpConnectTimeoutRes {
    millis: u64,
    err: GixError,
}

export fn validateGitoxideHttpConnectTimeout(raw: &[]u8): GitoxideHttpConnectTimeoutRes;
export class GitoxidePackCacheRes {
    bytes: u64,
    err: GixError,
}

export fn validateGitoxidePackCache(raw: &[]u8): GitoxidePackCacheRes;
export enum ConfigValidationSeverity {
    Ok,
    Warning,
    Error
}

export class ConfigValidationIssue {
    key: &[]u8,
    value: &[]u8,
    severity: ConfigValidationSeverity,
    message: &[]u8,
}

export class ConfigValidationReport {
    issues: GixList<ConfigValidationIssue>,
    checked_count: usize,
    error_count: usize,
    warning_count: usize,
    fn empty(): ConfigValidationReport;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isValid(): bool;
    fn recordError(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8, msg: &[]u8);
    fn recordWarning(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8, msg: &[]u8);
}

export fn validateKnownConfigKey(section: &[]u8, key: &[]u8, raw_value: &[]u8): GixError;
export class EnvConfigMapping {
    env_var: &[]u8,
    section: &[]u8,
    subsection: (&[]u8)?,
    key: &[]u8,
    is_sensitive: bool,
}

export fn standardEnvConfigMappings(): [24]EnvConfigMapping;
export fn findEnvConfigMapping(env_var: &[]u8): EnvConfigMapping?;
export fn findEnvOverrideForKey(section: &[]u8, subsection: (&[]u8)?, key: &[]u8): (&[]u8)?;
export fn formatConfigBool(v: bool): &[]u8;
export fn formatAutoCrlfMode(mode: AutoCrlfMode): &[]u8;
export fn formatCoreEolMode(mode: CoreEolMode): &[]u8;
export fn formatDiffAlgorithm(algo: DiffAlgorithmConfig): &[]u8;
export fn formatMergeConflictStyle(style: MergeConflictStyle): &[]u8;
export fn formatProtocolVersion(v: ProtocolVersionConfig): &[]u8;
export fn formatGpgFormat(fmt: GpgFormatConfig): &[]u8;
export fn formatPushDefault(mode: PushDefaultMode): &[]u8;
export fn formatExtensionsObjectFormat(fmt: ExtensionsObjectFormat): &[]u8;
export fn formatSshVariant(v: SshVariantConfig): &[]u8;
export fn isValidSectionName(name: &[]u8): bool;
export fn isValidKeyName(name: &[]u8): bool;
export fn isValidSubsectionName(name: &[]u8): bool;
export fn normalizeConfigIdentifier(allocator: std.mem.Allocator, raw: &[]u8): ([]u8)?;
export fn escapeConfigValue(allocator: std.mem.Allocator, raw: &[]u8): ([]u8)?;
export class ParsedByteSize {
    bytes: u64,
    err: GixError,
}

export fn parseConfigByteSize(raw: &[]u8): ParsedByteSize;
export class ParsedExpiry {
    is_never: bool,
    is_now: bool,
    seconds: u64,
    err: GixError,
}

export fn parseConfigExpiry(raw: &[]u8): ParsedExpiry;
export enum NotesMergeStrategy {
    Manual,
    Ours,
    Theirs,
    Union,
    CatSortUniq
}

export class NotesMergeStrategyRes {
    strategy: NotesMergeStrategy,
    err: GixError,
}

export fn validateNotesMergeStrategy(raw: &[]u8): NotesMergeStrategyRes;
export enum SubmoduleIgnoreMode {
    None,
    Untracked,
    Dirty,
    All
}

export class SubmoduleIgnoreRes {
    mode: SubmoduleIgnoreMode,
    err: GixError,
}

export fn validateSubmoduleIgnore(raw: &[]u8): SubmoduleIgnoreRes;
export enum SubmoduleUpdateStrategy {
    Checkout,
    Rebase,
    Merge,
    None,
    Command
}

export class SubmoduleUpdateRes {
    strategy: SubmoduleUpdateStrategy,
    err: GixError,
}

export fn validateSubmoduleUpdate(raw: &[]u8): SubmoduleUpdateRes;
export enum InitDefaultBranchValidation {
    Valid,
    Empty,
    InvalidRefFormat
}

export fn validateInitDefaultBranch(raw: &[]u8): InitDefaultBranchValidation;
export fn version(): &[]u8;
