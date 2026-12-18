// Type definitions for CP

export fn mkdirAll(path: &[]u8);
export fn isSymlinkPath(path: &[]u8): bool;
export fn setLock(alloc: std.mem.Allocator, git_dir: &[]u8, reason: (&[]u8)?): !void;
export fn isLocked(alloc: std.mem.Allocator, git_dir: &[]u8): !bool;
export fn lockReason(alloc: std.mem.Allocator, git_dir: &[]u8): !([]u8)?;
export class AddContext {
    common_dir: &[]u8,
    git_dir: (&[]u8)?,
    fn init(common_dir: &[]u8): AddContext;
    fn withSourceGitDir(common_dir: &[]u8, git_dir: &[]u8): AddContext;
}

export enum SharedPermissions {
    umask,
    group,
    all,
    world
}

export class AddOptions {
    shared_repository_permissions: SharedPermissions,
    relative_paths: bool,
    fn defaultOptions(): AddOptions;
}

export enum WorkDirCleanup {
    none,
    clear_contents,
    remove_directory
}

export class PreparedWorktree {
    alloc: std.mem.Allocator,
    common_dir_buf: []u8,
    git_dir_buf: []u8,
    work_dir_buf: []u8,
    work_dir_cleanup: WorkDirCleanup,
    rollback_armed: bool,
    fn commonDir(): &[]u8;
    fn gitDir(): &[]u8;
    fn workDir(): &[]u8;
    fn persist(_: auto);
    fn rollback(_: auto);
    fn deinit(_: auto);
}

export fn basenameOf(path: &[]u8): &[]u8;
export fn sanitizeWorktreeId(name: &[]u8): &[]u8;
export fn computeRelativePath(alloc: std.mem.Allocator, from_dir: &[]u8, target_path: &[]u8): ![]u8;
export fn reserveWorktreeGitDir(alloc: std.mem.Allocator, common_dir: &[]u8, base_name: &[]u8): ![]u8;
export fn prepareWorktree(alloc: std.mem.Allocator, ctx: AddContext, destination: &[]u8, head_contents: (&[]u8)?, opts: AddOptions): !PreparedWorktree;
export class RemoveOptions {
    thread_limit: usize?,
    max_retries: usize,
    retry_delay_ms: u64,
    fn defaultOptions(): RemoveOptions;
    fn effectiveThreads(): usize;
}

export class DirectoryError {
    path: []u8,
    message: &[]u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum RemoveStatus {
    ok,
    relative_path,
    worktree_failed,
    git_dir_failed,
    both_failed
}

export class RemoveOutcome {
    status: RemoveStatus,
    worktree_error: DirectoryError?,
    git_dir_error: DirectoryError?,
    files_removed: usize,
    dirs_removed: usize,
    fn isOk(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn isAbsolutePath(path: &[]u8): bool;
export fn removeWorktree(alloc: std.mem.Allocator, work_dir: &[]u8, git_dir: &[]u8, opts: RemoveOptions): !RemoveOutcome;
export enum Case {
    sensitive,
    fold
}

export class SparseIndexEntry {
    path: &[]u8,
    is_dir_or_gitlink: bool,
    flags: u32,
    fn isSkipped(): bool;
}

export fn readSparsePatterns(alloc: std.mem.Allocator, git_dir: &[]u8): !([]u8)?;
export class SparsePattern {
    raw: []u8,
    negative: bool,
    dir_only: bool,
    anchored: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isNegative(): bool;
    fn matches(alloc: std.mem.Allocator, path: &[]u8, is_dir: bool, case_mode: Case): !bool;
}

export fn allocAsciiLower(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn parseSparsePatterns(alloc: std.mem.Allocator, patterns_bytes: &[]u8): !std.ArrayListUnmanaged(SparsePattern);
export fn parentPath(path: &[]u8): &[]u8;
export enum ConeDecision {
    recursive,
    parent,
    unselected,
    excluded
}

export class Cone {
    alloc: std.mem.Allocator,
    full: bool,
    parents: std.StringHashMapUnmanaged(u8),
    recursive: std.StringHashMapUnmanaged(u8),
    fn deinit(_: auto);
    fn fromPatterns(alloc: std.mem.Allocator, patterns: &[]SparsePattern, case_mode: Case): !Cone?;
    fn decide(path: &[]u8, parent: ConeDecision): ConeDecision;
}

export fn applySparsePatterns(alloc: std.mem.Allocator, entries: &mut std.ArrayListUnmanaged(SparseIndexEntry), patterns_bytes: &[]u8, cone_mode: bool, case_mode: Case): !void;
export class AttributesStats {
    patterns_buffers: usize,
    pattern_files: usize,
    tried_pattern_files: usize,
    fn zero(): AttributesStats;
}

export class IgnoreStats {
    patterns_buffers: usize,
    pattern_files: usize,
    tried_pattern_files: usize,
    fn zero(): IgnoreStats;
}

export class DelegateStats {
    push_directory: usize,
    push_directory_skipped: usize,
    pop_directory: usize,
    num_mkdir_calls: usize,
    num_stat_calls: usize,
    fn zero(): DelegateStats;
}

export class StackStatistics {
    platforms: usize,
    delegate: DelegateStats,
    attributes: AttributesStats,
    ignore: IgnoreStats,
    fn zero(): StackStatistics;
}

export enum AttributesSource {
    id_mapping,
    id_mapping_then_worktree,
    worktree_then_id_mapping
}

export enum IgnoreSource {
    id_mapping,
    worktree_then_id_mapping_if_not_skipped
}

export enum IgnoreKind {
    expendable,
    precious
}

export class PathBlobMapping {
    path: []u8,
    content: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export union(enum) AttrValue {
    set: void,
    unset: void,
    unspecified: void,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !AttrValue;
}

export class AttrAssignment {
    name: []u8,
    state: AttrValue,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AttrRule {
    base_dir: []u8,
    pattern: []u8,
    anchored: bool,
    assignments: std.ArrayListUnmanaged(AttrAssignment),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn matches(alloc: std.mem.Allocator, rel_path: &[]u8, case_mode: Case): !bool;
}

export fn parseAttributesBuffer(alloc: std.mem.Allocator, buf: &[]u8, base_dir: &[]u8, out: &mut std.ArrayListUnmanaged(AttrRule)): !void;
export class AttributesState {
    alloc: std.mem.Allocator,
    source: AttributesSource,
    info_attributes: ([]u8)?,
    globals: std.ArrayListUnmanaged(AttrRule),
    dir_layers: std.ArrayListUnmanaged(std.ArrayListUnmanaged(AttrRule)),
    fn init(alloc: std.mem.Allocator, source: AttributesSource, info_attributes: (&[]u8)?): !AttributesState;
    fn deinit(_: auto);
    fn addGlobalBuffer(_: auto, buf: &[]u8): !void;
    fn pushDirectory(_: auto, root: &[]u8, rel_dir: &[]u8, mappings: &[]PathBlobMapping, stats: &mut AttributesStats): !void;
    fn popDirectory(_: auto);
    fn lookupAttribute(alloc: std.mem.Allocator, rel_path: &[]u8, attr_name: &[]u8, case_mode: Case): !AttrValue?;
}

export class IgnoreRule {
    base_dir: []u8,
    pattern: []u8,
    negative: bool,
    dir_only: bool,
    anchored: bool,
    kind: IgnoreKind,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn matches(alloc: std.mem.Allocator, rel_path: &[]u8, is_dir: bool, case_mode: Case): !bool;
}

export fn parseIgnoreBuffer(alloc: std.mem.Allocator, buf: &[]u8, base_dir: &[]u8, out: &mut std.ArrayListUnmanaged(IgnoreRule)): !void;
export class IgnoreState {
    alloc: std.mem.Allocator,
    source: IgnoreSource,
    exclude_file_name: []u8,
    overrides: std.ArrayListUnmanaged(IgnoreRule),
    globals: std.ArrayListUnmanaged(IgnoreRule),
    dir_layers: std.ArrayListUnmanaged(std.ArrayListUnmanaged(IgnoreRule)),
    fn init(alloc: std.mem.Allocator, source: IgnoreSource, exclude_file_name: (&[]u8)?): !IgnoreState;
    fn deinit(_: auto);
    fn addGlobalBuffer(_: auto, buf: &[]u8): !void;
    fn addOverrideBuffer(_: auto, buf: &[]u8): !void;
    fn pushDirectory(_: auto, root: &[]u8, rel_dir: &[]u8, mappings: &[]PathBlobMapping, stats: &mut IgnoreStats): !void;
    fn popDirectory(_: auto);
    fn excludedKind(alloc: std.mem.Allocator, rel_path: &[]u8, is_dir: bool, case_mode: Case): !IgnoreKind?;
}

export enum StackStateKind {
    create_dir_and_attributes,
    attributes_and_ignore,
    attributes_only,
    ignore_only
}

export class StackState {
    kind: StackStateKind,
    unlink_on_collision: bool,
    attributes: AttributesState?,
    ignore: IgnoreState?,
    fn forCheckout(alloc: std.mem.Allocator, unlink_on_collision: bool, attrs: AttributesState): StackState;
    fn forAdd(attrs: AttributesState, ign: IgnoreState): StackState;
    fn forAttributesOnly(attrs: AttributesState): StackState;
    fn forStatus(ign: IgnoreState): StackState;
    fn deinit(_: auto);
}

export fn isValidPathComponent(comp: &[]u8): bool;
export class Platform {
    parent: &mut Stack,
    relative_path: []u8,
    full_path: []u8,
    is_dir: bool,
    fn deinit(_: auto);
    fn relativePath(): &[]u8;
    fn fullPath(): &[]u8;
    fn isDirectoryEntry(): bool;
    fn isExcluded(): !bool;
    fn excludedKind(): !IgnoreKind?;
    fn lookupAttribute(attr_name: &[]u8): !AttrValue?;
}

export class Stack {
    alloc: std.mem.Allocator,
    root_dir: []u8,
    state: StackState,
    case_mode: Case,
    reject_terminal_symlinks: bool,
    dir_stack: std.ArrayListUnmanaged([]u8),
    root_pushed: bool,
    id_mappings: std.ArrayListUnmanaged(PathBlobMapping),
    statistics: StackStatistics,
    fn init(alloc: std.mem.Allocator, worktree_root: &[]u8, state: StackState, case_mode: Case): !Stack;
    fn deinit(_: auto);
    fn addIdMapping(_: auto, rel_path: &[]u8, content: &[]u8): !void;
    fn enableTerminalSymlinkCheck(_: auto);
    fn root(): &[]u8;
    fn stats(): StackStatistics;
    fn takeStatistics(_: auto): StackStatistics;
    fn currentRelDir(_: auto, count: usize): ![]u8;
    fn pushLayer(_: auto, rel_dir: &[]u8, create_dir: bool): !void;
    fn popLayer(_: auto);
    fn atPath(_: auto, relative: &[]u8, is_dir: bool): !Platform;
    fn atEntry(_: auto, relative: &[]u8, is_dir: bool): !Platform;
}

