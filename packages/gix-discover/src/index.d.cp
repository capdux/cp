// Type definitions for CP

export enum DiscoverError {
    None,
    IoError,
    NotFound,
    NotADirectory,
    FileTooLarge,
    EmptyPathFile,
    InvalidGitdirFormat,
    InvalidHead,
    MissingHead,
    MissingObjectsDir,
    MissingRefsDir,
    InvalidCommondir,
    PathEscapesRoot,
    NoCeilingMatch,
    NoGitRepository,
    NoGitRepositoryWithinCeiling,
    NoGitRepositoryWithinFs,
    NoTrustedGitRepository,
    TrustCheckFailed,
    OutOfMemory
}

export union(enum) PathBufResult {
    ok: []u8,
    err: DiscoverError,
}

export fn trimAsciiEnd(bytes: &[]u8): &[]u8;
export fn parseGitdir(alloc: std.mem.Allocator, input: &[]u8): PathBufResult;
export enum RepositoryKind {
    Submodule,
    LinkedWorktree,
    Common
}

export union(enum) OptionalPathResult {
    found: []u8,
    missing: void,
    err: DiscoverError,
}

export fn readRegularFileWithLimit(alloc: std.mem.Allocator, path_str: &[]u8): PathBufResult;
export fn repositoryKind(git_dir: &[]u8): RepositoryKind?;
export fn fromPlainFile(alloc: std.mem.Allocator, path_str: &[]u8): OptionalPathResult;
export fn fromPlainFileRelativeToFile(alloc: std.mem.Allocator, path_str: &[]u8): OptionalPathResult;
export fn fromGitdirFile(alloc: std.mem.Allocator, path_str: &[]u8): PathBufResult;
export fn withoutDotGitDir(alloc: std.mem.Allocator, path_str: &[]u8): ([]u8)?;
export fn joinOrAbs(alloc: std.mem.Allocator, base: &[]u8, rel: &[]u8): ([]u8)?;
export union(enum) RepoKind {
    possibly_bare: void,
    work_tree: ([]u8)?,
    work_tree_git_dir: []u8,
    submodule: []u8,
    submodule_git_dir: void,
    fn isBare(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class LinkedWorkTreePaths {
    work_dir: []u8,
    git_dir: []u8,
}

export class SplitRepoDirs {
    git_dir: []u8,
    work_tree: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export union(enum) RepoPath {
    linked_work_tree: LinkedWorkTreePaths,
    work_tree: []u8,
    repository: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asPath(): &[]u8;
    fn fromDotGitDir(alloc: std.mem.Allocator, dir: &[]u8, repo_kind: RepoKind, current_dir: &[]u8): RepoPath?;
    fn kind(alloc: std.mem.Allocator): RepoKind?;
    fn intoRepositoryAndWorkTreeDirectories(alloc: std.mem.Allocator): SplitRepoDirs?;
}

export fn defaultTrustFromPath(_ctx: &mut anyopaque, path_str: &[]u8): TrustResult;
export union(enum) RepoTrustResult {
    ok: Trust,
    err: DiscoverError,
}

export fn repositoryTrust(alloc: std.mem.Allocator, git_dir: &[]u8, work_dir: (&[]u8)?, current_dir: &[]u8, candidate: &[]u8, candidate_trust: Trust?): RepoTrustResult;
export fn repositoryTrustWith(alloc: std.mem.Allocator, git_dir_in: &[]u8, work_dir: (&[]u8)?, current_dir: &[]u8, candidate_in: &[]u8, candidate_trust: Trust?, ctx: &mut anyopaque, trust_fn: TrustFromPathFn): RepoTrustResult;
export union(enum) IsGitResult {
    ok: RepoKind,
    err: DiscoverError,
}

export fn pathExists(path_str: &[]u8): bool;
export fn pathIsDir(path_str: &[]u8): bool;
export fn pathIsFile(path_str: &[]u8): bool;
export fn isBare(alloc: std.mem.Allocator, git_dir_candidate: &[]u8): bool;
export fn isSubmoduleGitDir(git_dir: &[]u8): bool;
export fn isValidHeadContent(content: &[]u8): bool;
export fn isGit(alloc: std.mem.Allocator, git_dir: &[]u8): IsGitResult;
export fn isGitWithCwd(alloc: std.mem.Allocator, git_dir: &[]u8, cwd: &[]u8): IsGitResult;
export fn isGitWithMetadata(alloc: std.mem.Allocator, git_dir: &[]u8, is_file: bool, cwd: &[]u8): IsGitResult;
export union(enum) TrustPolicy {
    required: Trust,
    assume: Trust,
    fn default(): TrustPolicy;
}

export class Options {
    trust: TrustPolicy,
    ceiling_dirs: &[]&[]u8,
    match_ceiling_dir_or_error: bool,
    cross_fs: bool,
    dot_git_only: bool,
    current_dir: (&[]u8)?,
    fn default(): Options;
}

export class DiscoverOutcome {
    path: RepoPath,
    trust: Trust,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export union(enum) DiscoverResult {
    ok: DiscoverOutcome,
    err: DiscoverError,
}

export fn parseCeilingDirs(alloc: std.mem.Allocator, raw: &[]u8): std.ArrayList([]u8);
export fn shortenPathWithCwd(alloc: std.mem.Allocator, cursor: &[]u8, cwd: &[]u8): ([]u8)?;
export fn findCeilingHeight(alloc: std.mem.Allocator, search_dir: &[]u8, ceiling_dirs: &[]&[]u8, cwd: &[]u8): usize?;
export fn deviceIdOfPath(path_str: &[]u8): u64?;
export fn upwards(alloc: std.mem.Allocator, directory: &[]u8): DiscoverResult;
export fn upwardsOpts(alloc: std.mem.Allocator, directory: &[]u8, options: Options): DiscoverResult;
export fn upwardsOptsWithTrust(alloc: std.mem.Allocator, directory: &[]u8, options: Options, trust_ctx: &mut anyopaque, trust_fn: TrustFromPathFn): DiscoverResult;
