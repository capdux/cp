// Source: crates.io/gix-discover@0.58.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1326 -> CP LOC: 1417 (106.9%)
//
// Find git repositories upwards from a starting directory, determine if a directory looks
// like a git repository, parse gitdir files, and verify ceiling/filesystem/trust policies.
// Ported 1:1 from Rust `gix-discover` 0.58.0 to pure CP.

export {
    DOT_GIT_DIR,
    MODULES,
    MAX_GITFILE_SIZE,
    DiscoverError,
    PathBufResult,
    trimAsciiEnd,
    parseGitdir,
} from "./parse.cp";

export {
    RepositoryKind,
    OptionalPathResult,
    readRegularFileWithLimit,
    repositoryKind,
    fromPlainFile,
    fromPlainFileRelativeToFile,
    fromGitdirFile,
    withoutDotGitDir,
    joinOrAbs,
} from "./path.cp";

export {
    RepoKind,
    LinkedWorkTreePaths,
    SplitRepoDirs,
    RepoPath,
    TrustFromPathFn,
    defaultTrustFromPath,
    RepoTrustResult,
    repositoryTrust,
    repositoryTrustWith,
} from "./repository.cp";

export {
    IsGitResult,
    pathExists,
    pathIsDir,
    pathIsFile,
    isBare,
    isSubmoduleGitDir,
    isValidHeadContent,
    isGit,
    isGitWithCwd,
    isGitWithMetadata,
} from "./is.cp";

export {
    TrustPolicy,
    Options,
    DiscoverOutcome,
    DiscoverResult,
    parseCeilingDirs,
    shortenPathWithCwd,
    findCeilingHeight,
    deviceIdOfPath,
    upwards,
    upwardsOpts,
    upwardsOptsWithTrust,
} from "./upwards.cp";
