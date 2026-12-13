// Type definitions for CP

export error FileMapError { DuplicateHasteCandidates, HasteConflicts, InvalidPath, PathOutsideRoot, SymlinkLoop, WatchmanUnavailable, CacheCorrupted, CrawlFailed, WatcherFailed, NotFound, OutOfMemory }

export enum SymlinkKind {
    None = 0,
    Relative = 1,
    Absolute = 2
}

export class FileMetaData {
    id: &[]u8,
    mtime: i64,
    size: u64,
    visited: bool,
    dependencies: &[]u8,
    sha1: (&[]u8)?,
    symlink_target: (&[]u8)?,
    fn isSymlink(): bool;
    fn hasSha1(): bool;
    fn hasId(): bool;
    fn equals(other: FileMetaData): bool;
}

export enum ChangeEventType {
    Add = 0,
    Change = 1,
    Delete = 2
}

export class RawFileChange {
    event: ChangeEventType,
    relative_path: &[]u8,
    mtime: i64,
    size: u64,
    is_symlink: bool,
    symlink_target: (&[]u8)?,
}

export class FileEntry {
    path: &[]u8,
    meta: FileMetaData,
}

export class FileSystemDelta {
    added: []FileEntry,
    modified: []FileEntry,
    removed: []&[]u8,
    fn isEmpty(): bool;
    fn totalChanges(): usize;
}

export fn isExcludedFromWorker(file_path: &[]u8): bool;
export fn hasAllowedExtension(file_path: &[]u8, allowed_extensions: &[]&[]u8): bool;
export fn normalizePathSeparatorsToPosix(allocator: std.mem.Allocator, file_path: &[]u8): ![]u8;
export fn normalizePathSeparatorsToSystem(allocator: std.mem.Allocator, file_path: &[]u8): ![]u8;
export fn compareStrings(a: &[]u8, b: &[]u8): i32;
export fn sortStrings(items: []&[]u8);
export fn binarySearchStrings(sorted: &[]&[]u8, target: &[]u8): usize?;
export fn cleanPosixPath(allocator: std.mem.Allocator, raw_path: &[]u8): ![]u8;
export fn dirnamePosix(path: &[]u8): &[]u8;
export fn basenamePosix(path: &[]u8): &[]u8;
export class RootPathUtils {
    root_dir: []u8,
    root_parts: []&[]u8,
    fn init(allocator: std.mem.Allocator, root_dir: &[]u8): !RootPathUtils;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn normalToAbsolute(allocator: std.mem.Allocator, normal_path: &[]u8): ![]u8;
    fn absoluteToNormal(allocator: std.mem.Allocator, abs_path: &[]u8): ![]u8;
    fn relativeToNormal(allocator: std.mem.Allocator, any_path: &[]u8): ![]u8;
    fn isUnderRoot(normal_path: &[]u8): bool;
    fn resolveSymlinkNormal(allocator: std.mem.Allocator, link_normal_path: &[]u8, raw_target: &[]u8): ![]u8;
}

export class CacheKeyConfig {
    build_parameters_id: &[]u8,
    roots: &[]&[]u8,
    extensions: &[]&[]u8,
    platforms: &[]&[]u8,
    compute_sha1: bool,
    enable_symlinks: bool,
    retain_all_files: bool,
    cache_breaker: &[]u8,
}

export fn computeRootRelativeCacheKey(allocator: std.mem.Allocator, root_dir: &[]u8, cfg: CacheKeyConfig): ![]u8;
export enum LookupKind {
    Missing = 0,
    File = 1,
    Directory = 2
}

export class LookupResult {
    exists: bool,
    kind: LookupKind,
    real_path: ([]u8)?,
    meta: FileMetaData?,
}

export class MatchFilesOptions {
    extensions: &[]&[]u8,
    recursive: bool,
    follow_symlinks: bool,
    prefix_filter: (&[]u8)?,
    substring_filter: (&[]u8)?,
}

export class TreeFSStats {
    file_count: usize,
    symlink_count: usize,
    dir_count: usize,
}

export fn matchGlob(pattern: &[]u8, text: &[]u8): bool;
export class TreeFS {
    allocator: std.mem.Allocator,
    path_utils: RootPathUtils,
    files: std.StringHashMap(FileMetaData),
    dirs: std.StringHashMap(usize),
    owned_strings: std.ArrayList([]u8),
    fn init(allocator: std.mem.Allocator, root_dir: &[]u8): !TreeFS;
    fn deinit(_: auto);
    fn intern(_: auto, s: &[]u8): !&[]u8;
    fn cloneMeta(_: auto, meta: FileMetaData): !FileMetaData;
    fn registerParentDirs(_: auto, normal_path: &[]u8): !void;
    fn unregisterParentDirs(_: auto, normal_path: &[]u8);
    fn addOrModify(_: auto, file_path: &[]u8, meta: FileMetaData): !void;
    fn bulkAddOrModify(_: auto, entries: &[]FileEntry): !void;
    fn remove(_: auto, file_path: &[]u8): !FileMetaData?;
    fn resolveRealNormal(allocator: std.mem.Allocator, start_normal: &[]u8): ![]u8;
    fn lookup(allocator: std.mem.Allocator, file_path: &[]u8): !LookupResult;
    fn exists(file_path: &[]u8): bool;
    fn directoryExists(dir_path: &[]u8): bool;
    fn getFileMeta(file_path: &[]u8): FileMetaData?;
    fn getSha1(file_path: &[]u8): (&[]u8)?;
    fn getSize(file_path: &[]u8): u64?;
    fn getMtime(file_path: &[]u8): i64?;
    fn getModuleName(file_path: &[]u8): (&[]u8)?;
    fn getRealPath(allocator: std.mem.Allocator, file_path: &[]u8): !([]u8)?;
    fn getAllFiles(allocator: std.mem.Allocator): ![][]u8;
    fn getAllNormalFiles(allocator: std.mem.Allocator): ![]&[]u8;
    fn listDirectory(allocator: std.mem.Allocator, dir_path: &[]u8): ![]&[]u8;
    fn matchFiles(allocator: std.mem.Allocator, glob_pattern: (&[]u8)?, opts: MatchFilesOptions): ![][]u8;
    fn getDifference(allocator: std.mem.Allocator, next_entries: &[]FileEntry): !FileSystemDelta;
    fn getStats(): TreeFSStats;
}

export enum LinkFileType {
    File = 0,
    Symlink = 1,
    Directory = 2,
    Missing = 3
}

export class LinkStats {
    file_type: LinkFileType,
    modified_time: i64,
    size: u64,
    is_symlink: bool,
    symlink_target: (&[]u8)?,
}

export fn getLinkStats(tfs: &TreeFS, file_path: &[]u8): LinkStats;
export class HierarchicalLookupResult {
    found: bool,
    absolute_path: ([]u8)?,
    normal_path: ([]u8)?,
    matched_candidate: (&[]u8)?,
    levels_climbed: usize,
}

export fn hierarchicalLookup(allocator: std.mem.Allocator, tfs: &TreeFS, start_dir: &[]u8, subpath: &[]u8, candidates: &[]&[]u8): !HierarchicalLookupResult;
export class ContextMatchOptions {
    context_root: &[]u8,
    glob_pattern: (&[]u8)?,
    recursive: bool,
    follow_symlinks: bool,
    extensions: &[]&[]u8,
}

export fn matchFilesWithContext(allocator: std.mem.Allocator, tfs: &TreeFS, opts: ContextMatchOptions): ![][]u8;
export fn applyDeltaToTreeFS(tfs: &mut TreeFS, delta: FileSystemDelta): !void;
export fn exportTreeEntries(allocator: std.mem.Allocator, tfs: &TreeFS): ![]FileEntry;
export fn findFilesBySha1(allocator: std.mem.Allocator, tfs: &TreeFS, sha1_hex: &[]u8): ![]&[]u8;
export fn findSymlinksTargeting(allocator: std.mem.Allocator, tfs: &TreeFS, target_prefix: &[]u8): ![]&[]u8;
export fn resolveCaseInsensitivePath(tfs: &TreeFS, normal_path: &[]u8): (&[]u8)?;
export class DirectorySummary {
    dir_path: &[]u8,
    direct_files: usize,
    total_files: usize,
    total_bytes: u64,
    symlink_count: usize,
}

export fn computeDirectorySummary(tfs: &TreeFS, dir_path: &[]u8): DirectorySummary;
export fn findFilesByExtensions(allocator: std.mem.Allocator, tfs: &TreeFS, extensions: &[]&[]u8): ![]&[]u8;
export fn renameFileInTreeFS(tfs: &mut TreeFS, old_path: &[]u8, new_path: &[]u8): !bool;
export class FileProcessorOptions {
    compute_sha1: bool,
    compute_dependencies: bool,
    enable_haste_packages: bool,
    max_workers: usize,
}

export class ProcessedFileResult {
    sha1: ([]u8)?,
    haste_id: ([]u8)?,
    dependencies: ([]u8)?,
    bytes_read: usize,
}

export fn extractHasteIdFromContent(allocator: std.mem.Allocator, file_path: &[]u8, content: &[]u8): !([]u8)?;
export fn computeContentSha1(allocator: std.mem.Allocator, content: &[]u8): ![]u8;
export fn extractDependenciesPacked(allocator: std.mem.Allocator, content: &[]u8): ![]u8;
export class FileProcessor {
    options: FileProcessorOptions,
    files_processed: usize,
    fn init(options: FileProcessorOptions): FileProcessor;
    fn processContent(_: auto, allocator: std.mem.Allocator, file_path: &[]u8, content: &[]u8): !ProcessedFileResult;
    fn processFileOnDisk(_: auto, allocator: std.mem.Allocator, abs_path: &[]u8): !ProcessedFileResult;
}

export class FileSystemChangeAggregator {
    allocator: std.mem.Allocator,
    changes: std.StringHashMap(RawFileChange),
    fn init(allocator: std.mem.Allocator): FileSystemChangeAggregator;
    fn deinit(_: auto);
    fn addEvent(_: auto, change: RawFileChange): !void;
    fn flush(_: auto, allocator: std.mem.Allocator): ![]RawFileChange;
    fn count(): usize;
}

export class PluginChangeSummary {
    added_count: usize,
    modified_count: usize,
    removed_count: usize,
}

export fn getPluginChanges(added: &[]FileEntry, modified: &[]FileEntry, removed: &[]&[]u8): PluginChangeSummary;
export fn getPlatformExtension(file_path: &[]u8, platforms: &[]&[]u8): (&[]u8)?;
export enum HasteConflictKind {
    Duplicate = 0,
    Shadowing = 1
}

export class HasteConflict {
    id: &[]u8,
    platform: (&[]u8)?,
    absolute_paths: []&[]u8,
    kind: HasteConflictKind,
}

export class DuplicateHasteCandidatesInfo {
    name: &[]u8,
    platform: &[]u8,
    supports_native_platform: bool,
    duplicate_paths: []&[]u8,
}

export fn formatDuplicateHasteError(allocator: std.mem.Allocator, info: DuplicateHasteCandidatesInfo): ![]u8;
export fn formatHasteConflictsError(allocator: std.mem.Allocator, conflicts: &[]HasteConflict): ![]u8;
export class PlatformModuleEntry {
    platform: &[]u8,
    file_path: &[]u8,
    module_type: u8,
}

export class HasteModuleRecord {
    entries: std.ArrayList(PlatformModuleEntry),
    duplicates: std.ArrayList(PlatformModuleEntry),
    fn init(): HasteModuleRecord;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn findPlatform(platform: &[]u8): PlatformModuleEntry?;
    fn hasDuplicateForPlatform(platform: &[]u8): bool;
}

export class HastePluginOptions {
    platforms: &[]&[]u8,
    enable_haste_packages: bool,
    fail_validation_on_conflicts: bool,
    root_dir: &[]u8,
}

export class HastePlugin {
    allocator: std.mem.Allocator,
    options: HastePluginOptions,
    modules: std.StringHashMap(HasteModuleRecord),
    file_to_id: std.StringHashMap([]const u8),
    owned_strings: std.ArrayList([]u8),
    fn init(allocator: std.mem.Allocator, options: HastePluginOptions): HastePlugin;
    fn deinit(_: auto);
    fn intern(_: auto, s: &[]u8): !&[]u8;
    fn initialize(_: auto, entries: &[]FileEntry): !void;
    fn onChanged(_: auto, normal_path: &[]u8, meta: FileMetaData): !void;
    fn removeFromModuleRecord(_: auto, id: &[]u8, normal_path: &[]u8);
    fn onRemovedFile(_: auto, normal_path: &[]u8);
    fn getModule(name: &[]u8, platform: (&[]u8)?, supports_native_platform: bool, expected_type: u8?): !(&[]u8)?;
    fn getPackage(name: &[]u8, platform: (&[]u8)?, supports_native_platform: bool): !(&[]u8)?;
    fn getModuleName(normal_path: &[]u8): (&[]u8)?;
    fn getAllModules(allocator: std.mem.Allocator): ![]&[]u8;
    fn computeConflicts(allocator: std.mem.Allocator): ![]HasteConflict;
    fn moduleCount(): usize;
}

export enum DetailedConflictKind {
    DuplicateSamePlatform = 0,
    ModulePackageCollision = 1,
    PlatformShadowing = 2,
    CaseInsensitiveCollision = 3
}

export class DetailedHasteConflict {
    id: &[]u8,
    other_id: (&[]u8)?,
    platform: (&[]u8)?,
    paths: []&[]u8,
    kind: DetailedConflictKind,
}

export class HasteValidationReport {
    total_modules: usize,
    total_packages: usize,
    duplicate_count: usize,
    shadowing_count: usize,
    case_collision_count: usize,
    conflicts: []DetailedHasteConflict,
    fn isValid(): bool;
}

export fn computeDetailedHasteConflicts(allocator: std.mem.Allocator, plugin: &HastePlugin, check_shadowing: bool, check_case_collisions: bool): !HasteValidationReport;
export fn formatValidationReport(allocator: std.mem.Allocator, report: HasteValidationReport): ![]u8;
export fn findHasteModulesByPrefix(allocator: std.mem.Allocator, plugin: &HastePlugin, prefix: &[]u8): ![]&[]u8;
export fn getAllHastePackages(allocator: std.mem.Allocator, plugin: &HastePlugin): ![]&[]u8;
export fn getPlatformsForModule(allocator: std.mem.Allocator, plugin: &HastePlugin, module_name: &[]u8): ![]&[]u8;
export fn exportHasteMapJson(allocator: std.mem.Allocator, plugin: &HastePlugin): ![]u8;
export fn getMockName(allocator: std.mem.Allocator, file_path: &[]u8): !([]u8)?;
export class DuplicateMockEntry {
    mock_name: &[]u8,
    existing_path: &[]u8,
    duplicate_path: &[]u8,
}

export class MockPluginOptions {
    root_dir: &[]u8,
    mocks_pattern: &[]u8,
    throw_on_module_collision: bool,
}

export class MockPlugin {
    allocator: std.mem.Allocator,
    options: MockPluginOptions,
    mocks: std.StringHashMap([]const u8),
    path_to_mock: std.StringHashMap([]const u8),
    duplicates: std.ArrayList(DuplicateMockEntry),
    owned_strings: std.ArrayList([]u8),
    fn init(allocator: std.mem.Allocator, options: MockPluginOptions): MockPlugin;
    fn deinit(_: auto);
    fn intern(_: auto, s: &[]u8): !&[]u8;
    fn isMockPath(normal_path: &[]u8): bool;
    fn initialize(_: auto, entries: &[]FileEntry): !void;
    fn onChanged(_: auto, normal_path: &[]u8, meta: FileMetaData): !void;
    fn onRemovedFile(_: auto, normal_path: &[]u8);
    fn getMockModule(name: &[]u8): (&[]u8)?;
    fn hasMock(name: &[]u8): bool;
    fn mockCount(): usize;
    fn getAllMockNames(allocator: std.mem.Allocator): ![]&[]u8;
    fn getDuplicateWarnings(): &[]DuplicateMockEntry;
}

export fn extractDependencies(allocator: std.mem.Allocator, code: &[]u8): ![][]u8;
export fn unpackDependencies(allocator: std.mem.Allocator, packed_deps: &[]u8): ![]&[]u8;
export class DependencyPlugin {
    allocator: std.mem.Allocator,
    deps_by_file: std.StringHashMap([]const u8),
    owned_strings: std.ArrayList([]u8),
    fn init(allocator: std.mem.Allocator): DependencyPlugin;
    fn deinit(_: auto);
    fn intern(_: auto, s: &[]u8): !&[]u8;
    fn initialize(_: auto, entries: &[]FileEntry): !void;
    fn onChanged(_: auto, normal_path: &[]u8, meta: FileMetaData): !void;
    fn onRemovedFile(_: auto, normal_path: &[]u8);
    fn getDependencies(allocator: std.mem.Allocator, normal_path: &[]u8): ![]&[]u8;
    fn getDependents(allocator: std.mem.Allocator, target_specifier: &[]u8): ![]&[]u8;
    fn trackedFileCount(): usize;
}

export class FileDataPlugin {
    allocator: std.mem.Allocator,
    name: &[]u8,
    data: std.StringHashMap([]const u8),
    owned_strings: std.ArrayList([]u8),
    fn init(allocator: std.mem.Allocator, name: &[]u8): FileDataPlugin;
    fn deinit(_: auto);
    fn intern(_: auto, s: &[]u8): !&[]u8;
    fn set(_: auto, normal_path: &[]u8, payload: &[]u8): !void;
    fn get(normal_path: &[]u8): (&[]u8)?;
    fn remove(_: auto, normal_path: &[]u8);
    fn count(): usize;
}

export class CacheClockEntry {
    root: &[]u8,
    clock: &[]u8,
}

export class CacheSnapshot {
    version: u32,
    root_dir: &[]u8,
    clocks: []CacheClockEntry,
    files: []FileEntry,
}

export class DiskCacheManagerOptions {
    cache_directory: &[]u8,
    cache_file_prefix: &[]u8,
    root_dir: &[]u8,
    key_config: CacheKeyConfig,
}

export fn serializeSnapshot(allocator: std.mem.Allocator, snap: CacheSnapshot): ![]u8;
export fn deserializeSnapshot(allocator: std.mem.Allocator, json_bytes: &[]u8): !CacheSnapshot;
export class DiskCacheManager {
    cache_path: []u8,
    fn init(allocator: std.mem.Allocator, opts: DiskCacheManagerOptions): !DiskCacheManager;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getCacheFilePath(): &[]u8;
    fn read(allocator: std.mem.Allocator): !CacheSnapshot?;
    fn write(allocator: std.mem.Allocator, snap: CacheSnapshot): !void;
    fn clear();
}

export class NoopCacheManager {
    reads: usize,
    writes: usize,
    fn init(): NoopCacheManager;
    fn read(_: auto): CacheSnapshot?;
    fn write(_: auto, snap: CacheSnapshot);
}

export class CrawlOptions {
    root_dir: &[]u8,
    roots: &[]&[]u8,
    extensions: &[]&[]u8,
    ignore_substrings: &[]&[]u8,
    enable_symlinks: bool,
    include_symlinks_in_files: bool,
    compute_sha1: bool,
    force_node_filesystem_api: bool,
}

export class CrawlStats {
    dirs_visited: usize,
    files_scanned: usize,
    files_matched: usize,
    files_reused_from_cache: usize,
    symlinks_found: usize,
    ignored_entries: usize,
    removed_files: usize,
}

export class CrawlResult {
    changed_files: []FileEntry,
    removed_files: [][]u8,
    clocks: []CacheClockEntry,
    stats: CrawlStats,
}

export fn isPathIgnored(path: &[]u8, ignore_substrings: &[]&[]u8): bool;
export fn nodeCrawl(allocator: std.mem.Allocator, opts: CrawlOptions, previous_fs: (&TreeFS)?): !CrawlResult;
export class WatchmanCapabilityRequirement {
    required: &[]&[]u8,
    optional: &[]&[]u8,
}

export class WatchmanCapabilityReport {
    version: &[]u8,
    all_required_supported: bool,
    missing_required: []&[]u8,
    supports_clock_spec: bool,
    supports_glob_generator: bool,
    supports_sha1_field: bool,
    supports_symlink_target: bool,
}

export fn checkWatchmanCapabilities(allocator: std.mem.Allocator, server_version: &[]u8, supported_caps: &[]&[]u8, req: WatchmanCapabilityRequirement): !WatchmanCapabilityReport;
export class WatchmanQueryPlanInput {
    since: (&[]u8)?,
    extensions: &[]&[]u8,
    directory_filters: &[]&[]u8,
    include_sha1: bool,
    include_symlinks: bool,
    relative_root: (&[]u8)?,
}

export class WatchmanQueryPlan {
    query_json: []u8,
    uses_since_clock: bool,
    field_count: usize,
}

export fn planWatchmanQuery(allocator: std.mem.Allocator, input: WatchmanQueryPlanInput): !WatchmanQueryPlan;
export class WatchmanFileRecord {
    name: &[]u8,
    exists: bool,
    mtime_ms: i64,
    size: u64,
    file_type: u8,
    sha1hex: (&[]u8)?,
    symlink_target: (&[]u8)?,
}

export class WatchmanResponse {
    clock: &[]u8,
    is_fresh_instance: bool,
    warning: (&[]u8)?,
    files: &[]WatchmanFileRecord,
}

export fn processWatchmanResponse(allocator: std.mem.Allocator, watch_root: &[]u8, response: WatchmanResponse, opts: CrawlOptions, previous_fs: (&TreeFS)?): !CrawlResult;
export enum WatcherBackend {
    Watchman = 0,
    Native = 1,
    Fallback = 2
}

export class WatcherOptions {
    root_dir: &[]u8,
    roots: &[]&[]u8,
    ignored_substrings: &[]&[]u8,
    dot: bool,
    watchman: bool,
    watchman_defer_states: &[]&[]u8,
    health_check_enabled: bool,
    health_check_interval_ms: u64,
    health_check_timeout_ms: u64,
    health_check_file_prefix: &[]u8,
    poll_interval_ms: u64,
}

export class RecrawlWarning {
    root: &[]u8,
    count: usize,
    fn findByRoot(warning_msg: &[]u8): RecrawlWarning?;
    fn formatMessage(allocator: std.mem.Allocator): ![]u8;
}

export fn isFileIncludedByWatcher(relative_path: &[]u8, dot: bool, ignored_substrings: &[]&[]u8): bool;
export class HealthCheckResult {
    healthy: bool,
    latency_ms: u64,
    watcher_name: &[]u8,
    error_message: (&[]u8)?,
}

export class FallbackWatcher {
    allocator: std.mem.Allocator,
    root_dir: []u8,
    options: WatcherOptions,
    snapshot: std.StringHashMap(PollFileStat),
    owned_keys: std.ArrayList([]u8),
    running: bool,
    poll_count: usize,
    fn init(allocator: std.mem.Allocator, root_dir: &[]u8, options: WatcherOptions): !FallbackWatcher;
    fn deinit(_: auto);
    fn scanDirIntoMap(_: auto, abs_dir: &[]u8, rel_prefix: &[]u8, out_map: &mut std.StringHashMap(PollFileStat), temp_keys: &mut std.ArrayList([]u8)): !void;
    fn start(_: auto): !void;
    fn stop(_: auto);
    fn pollOnce(_: auto, allocator: std.mem.Allocator): ![]RawFileChange;
}

export class EventQueueWatcher {
    allocator: std.mem.Allocator,
    backend: WatcherBackend,
    root_dir: []u8,
    options: WatcherOptions,
    clock: ([]u8)?,
    running: bool,
    pending: std.ArrayList(RawFileChange),
    recrawl_warnings: usize,
    fn init(allocator: std.mem.Allocator, backend: WatcherBackend, root_dir: &[]u8, options: WatcherOptions): !EventQueueWatcher;
    fn deinit(_: auto);
    fn start(_: auto);
    fn stop(_: auto);
    fn updateClock(_: auto, new_clock: &[]u8): !void;
    fn ingestEvent(_: auto, change: RawFileChange): !void;
    fn ingestWarning(_: auto, warning_msg: &[]u8): bool;
    fn drainEvents(_: auto, allocator: std.mem.Allocator): ![]RawFileChange;
}

export class Watcher {
    allocator: std.mem.Allocator,
    backend: WatcherBackend,
    options: WatcherOptions,
    fallback: FallbackWatcher?,
    queue_watcher: EventQueueWatcher?,
    active: bool,
    fn init(allocator: std.mem.Allocator, options: WatcherOptions): !Watcher;
    fn deinit(_: auto);
    fn watch(_: auto): !void;
    fn close(_: auto);
    fn checkHealth(): HealthCheckResult;
    fn pollChanges(_: auto, allocator: std.mem.Allocator): ![]RawFileChange;
}

export fn buildWatchProjectCommand(allocator: std.mem.Allocator, dir_path: &[]u8): ![]u8;
export fn buildClockCommand(allocator: std.mem.Allocator, watch_root: &[]u8): ![]u8;
export fn buildVersionCommand(allocator: std.mem.Allocator, required_caps: &[]&[]u8, optional_caps: &[]&[]u8): ![]u8;
export fn buildUnsubscribeCommand(allocator: std.mem.Allocator, watch_root: &[]u8, subscription_name: &[]u8): ![]u8;
export class WatchmanProjectRoot {
    watch_root: []u8,
    relative_paths: std.ArrayList([]u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WatchmanRootTable {
    allocator: std.mem.Allocator,
    projects: std.ArrayList(WatchmanProjectRoot),
    fn init(allocator: std.mem.Allocator): WatchmanRootTable;
    fn deinit(_: auto);
    fn registerRoot(_: auto, watch_root: &[]u8, relative_path: (&[]u8)?): !void;
    fn projectCount(): usize;
}

export class WatchmanSubscription {
    allocator: std.mem.Allocator,
    name: []u8,
    watch_root: []u8,
    clock: []u8,
    active_defer_states: std.ArrayList([]u8),
    buffered_changes: std.ArrayList(RawFileChange),
    ignored_substrings: &[]&[]u8,
    dot: bool,
    fresh_instance_count: usize,
    recrawl_warning_count: usize,
    fn init(allocator: std.mem.Allocator, name: &[]u8, watch_root: &[]u8, initial_clock: &[]u8, dot: bool, ignored_substrings: &[]&[]u8): !WatchmanSubscription;
    fn deinit(_: auto);
    fn isDeferred(): bool;
    fn onStateEnter(_: auto, state_name: &[]u8): !void;
    fn onStateLeave(_: auto, state_name: &[]u8);
    fn onSubscriptionPayload(_: auto, new_clock: &[]u8, is_fresh_instance: bool, warning_msg: (&[]u8)?, records: &[]WatchmanFileRecord): !usize;
    fn flushIfReady(_: auto, allocator: std.mem.Allocator): ![]RawFileChange;
}

export fn runSentinelHealthCheck(allocator: std.mem.Allocator, root_dir: &[]u8, prefix: &[]u8, nonce: u64): !bool;
export class ChangeBatchRecord {
    sequence: u64,
    timestamp_ms: i64,
    added_count: usize,
    modified_count: usize,
    removed_count: usize,
    paths: [][]u8,
}

export class ChangeStream {
    allocator: std.mem.Allocator,
    max_history: usize,
    next_sequence: u64,
    paused: bool,
    batches: std.ArrayList(ChangeBatchRecord),
    fn init(allocator: std.mem.Allocator, max_history: usize): ChangeStream;
    fn deinit(_: auto);
    fn pause(_: auto);
    fn resumeStream(_: auto);
    fn publish(_: auto, changes: &[]RawFileChange, timestamp_ms: i64): !u64;
    fn replaySince(allocator: std.mem.Allocator, since_sequence: u64): ![]ChangeBatchRecord;
    fn latestSequence(): u64;
    fn batchCount(): usize;
}

export class DependencyGraphIndex {
    plugin: &DependencyPlugin,
    fn init(plugin: &DependencyPlugin): DependencyGraphIndex;
    fn getTransitiveDependencies(allocator: std.mem.Allocator, start_file: &[]u8): ![]&[]u8;
    fn getTransitiveDependents(allocator: std.mem.Allocator, changed_file: &[]u8): ![]&[]u8;
    fn computeAffectedFiles(allocator: std.mem.Allocator, changed_files: &[]&[]u8): ![]&[]u8;
    fn hasCycleFrom(allocator: std.mem.Allocator, start_file: &[]u8): !bool;
}

export class StringBucket {
    items: std.ArrayList([]const u8),
    fn init(): StringBucket;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addUnique(_: auto, allocator: std.mem.Allocator, value: &[]u8): !void;
    fn removeValue(_: auto, value: &[]u8): bool;
}

export class ExtensionStat {
    extension: &[]u8,
    count: usize,
}

export class ExtensionIndex {
    allocator: std.mem.Allocator,
    buckets: std.StringHashMap(StringBucket),
    owned_keys: std.ArrayList([]u8),
    fn init(allocator: std.mem.Allocator): ExtensionIndex;
    fn deinit(_: auto);
    fn rebuildFromTreeFS(_: auto, tfs: &TreeFS): !void;
    fn addFile(_: auto, normal_path: &[]u8): !void;
    fn removeFile(_: auto, normal_path: &[]u8);
    fn getFiles(allocator: std.mem.Allocator, ext: &[]u8): ![]&[]u8;
    fn getHistogram(allocator: std.mem.Allocator): ![]ExtensionStat;
}

export class BasenameIndex {
    allocator: std.mem.Allocator,
    buckets: std.StringHashMap(StringBucket),
    fn init(allocator: std.mem.Allocator): BasenameIndex;
    fn deinit(_: auto);
    fn rebuildFromTreeFS(_: auto, tfs: &TreeFS): !void;
    fn addFile(_: auto, normal_path: &[]u8): !void;
    fn removeFile(_: auto, normal_path: &[]u8);
    fn findByBasename(allocator: std.mem.Allocator, base: &[]u8): ![]&[]u8;
    fn countWithBasename(base: &[]u8): usize;
}

export class DuplicateContentGroup {
    sha1: &[]u8,
    paths: []&[]u8,
}

export class Sha1Index {
    allocator: std.mem.Allocator,
    buckets: std.StringHashMap(StringBucket),
    fn init(allocator: std.mem.Allocator): Sha1Index;
    fn deinit(_: auto);
    fn rebuildFromTreeFS(_: auto, tfs: &TreeFS): !void;
    fn addEntry(_: auto, sha1_hex: &[]u8, normal_path: &[]u8): !void;
    fn getFilesByHash(allocator: std.mem.Allocator, sha1_hex: &[]u8): ![]&[]u8;
    fn findDuplicateContents(allocator: std.mem.Allocator): ![]DuplicateContentGroup;
    fn uniqueHashCount(): usize;
}

export class DirectoryIndex {
    allocator: std.mem.Allocator,
    dir_files: std.StringHashMap(StringBucket),
    fn init(allocator: std.mem.Allocator): DirectoryIndex;
    fn deinit(_: auto);
    fn rebuildFromTreeFS(_: auto, tfs: &TreeFS): !void;
    fn getDirectFiles(allocator: std.mem.Allocator, dir_normal: &[]u8): ![]&[]u8;
    fn directoryCount(): usize;
}

export class CacheIntegrityReport {
    checked_files: usize,
    valid_files: usize,
    missing_on_disk: usize,
    mtime_mismatches: usize,
    size_mismatches: usize,
    stale_paths: []&[]u8,
    fn isClean(): bool;
}

export fn verifyCacheIntegrity(allocator: std.mem.Allocator, tfs: &TreeFS): !CacheIntegrityReport;
export enum SymlinkIssueKind {
    Dangling = 0,
    EscapesRoot = 1,
    Cycle = 2
}

export class SymlinkIssue {
    link_path: &[]u8,
    target: &[]u8,
    kind: SymlinkIssueKind,
}

export class SymlinkAuditReport {
    total_symlinks: usize,
    valid_symlinks: usize,
    dangling_count: usize,
    escaping_count: usize,
    cycle_count: usize,
    issues: []SymlinkIssue,
    fn isHealthy(): bool;
}

export fn auditSymlinks(allocator: std.mem.Allocator, tfs: &TreeFS): !SymlinkAuditReport;
export class PlatformCoverageEntry {
    platform: &[]u8,
    override_count: usize,
}

export class PlatformCoverageReport {
    total_haste_names: usize,
    generic_only_count: usize,
    platform_specific_count: usize,
    per_platform: []PlatformCoverageEntry,
}

export fn analyzePlatformCoverage(allocator: std.mem.Allocator, plugin: &HastePlugin, platforms: &[]&[]u8): !PlatformCoverageReport;
export class FileMapDiagnosticsSummary {
    total_files: usize,
    total_dirs: usize,
    total_symlinks: usize,
    total_bytes: u64,
    files_with_sha1: usize,
    haste_modules: usize,
    mock_modules: usize,
    dependency_tracked_files: usize,
}

export fn collectFileMapDiagnostics(tfs: &TreeFS, haste: &HastePlugin, mocks: &MockPlugin, deps: &DependencyPlugin): FileMapDiagnosticsSummary;
export fn formatDiagnosticsSummary(allocator: std.mem.Allocator, diag: FileMapDiagnosticsSummary): ![]u8;
export class AssetVariant {
    path: &[]u8,
    scale: f64,
    platform: (&[]u8)?,
}

export class AssetResolutionResult {
    base_name: &[]u8,
    extension: &[]u8,
    variants: []AssetVariant,
}

export fn parseAssetScale(stem: &[]u8): struct { base: []const u8, scale: f64 };
export fn resolveAssetVariants(allocator: std.mem.Allocator, tfs: &TreeFS, asset_path: &[]u8, platform: (&[]u8)?): !AssetResolutionResult;
export class ResolveModuleOptions {
    platform: (&[]u8)?,
    prefer_native_platform: bool,
    source_exts: &[]&[]u8,
}

export class ResolvedModule {
    found: bool,
    normal_path: ([]u8)?,
    absolute_path: ([]u8)?,
    via_haste: bool,
}

export fn resolveModule(allocator: std.mem.Allocator, tfs: &TreeFS, haste: &HastePlugin, origin_file: &[]u8, specifier: &[]u8, opts: ResolveModuleOptions): !ResolvedModule;
export class FileMapOptions {
    root_dir: &[]u8,
    roots: &[]&[]u8,
    extensions: &[]&[]u8,
    platforms: &[]&[]u8,
    ignore_substrings: &[]&[]u8,
    compute_dependencies: bool,
    compute_sha1: bool,
    enable_haste_packages: bool,
    enable_symlinks: bool,
    fail_validation_on_conflicts: bool,
    force_node_filesystem_api: bool,
    mocks_pattern: &[]u8,
    reset_cache: bool,
    retain_all_files: bool,
    throw_on_module_collision: bool,
    use_watchman: bool,
    watch: bool,
    cache_directory: (&[]u8)?,
    cache_breaker: &[]u8,
    max_workers: usize,
}

export class FileMapBuildStats {
    cache_hit: bool,
    crawl_stats: CrawlStats,
    files_processed: usize,
    tree_stats: TreeFSStats,
    haste_modules: usize,
    mock_modules: usize,
    tracked_dep_files: usize,
}

export class FileMapChangeEvent {
    added_count: usize,
    modified_count: usize,
    removed_count: usize,
}

export class FileMap {
    allocator: std.mem.Allocator,
    options: FileMapOptions,
    tree_fs: TreeFS,
    haste_plugin: HastePlugin,
    mock_plugin: MockPlugin,
    dep_plugin: DependencyPlugin,
    processor: FileProcessor,
    cache_manager: DiskCacheManager?,
    watcher: Watcher?,
    clocks: std.ArrayList(CacheClockEntry),
    built: bool,
    ended: bool,
    fn create(allocator: std.mem.Allocator, options: FileMapOptions): !FileMap;
    fn deinit(_: auto);
    fn getCacheFilePath(): (&[]u8)?;
    fn build(_: auto): !FileMapBuildStats;
    fn applyFileChanges(_: auto, raw_changes: &[]RawFileChange): !FileMapChangeEvent;
    fn pollWatcherAndApply(_: auto): !FileMapChangeEvent;
    fn end(_: auto);
}

