// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// All Git & Gitoxide configuration sections and keys.
// Ported from `src/config/tree/sections/*.rs`.

import {
    KeySpec,
    SectionInfo,
    SubSectionRequirement,
    ValueKind,
} from "./config_tree.cp";
import {
    GixError,
    GixErrorKind,
    eqIgnoreAsciiCase,
} from "./types.cp";

pub const EMPTY_STR_SLICE: [0][]const u8 = [];

// ---------------------------------------------------------------------------
// Section: core
// ---------------------------------------------------------------------------

pub struct CoreSection {
    pub static ABBREV: KeySpec = KeySpec.make("core", "abbrev", ValueKind.Abbrev)
        .withDefault("auto");
    pub static AUTO_CRLF: KeySpec = KeySpec.make("core", "autocrlf", ValueKind.AutoCrlf)
        .withDefault("false");
    pub static ATTRIBUTES_FILE: KeySpec = KeySpec.make("core", "attributesFile", ValueKind.Path);
    pub static BARE: KeySpec = KeySpec.make("core", "bare", ValueKind.Boolean)
        .withDefault("false");
    pub static BIG_FILE_THRESHOLD: KeySpec = KeySpec.make("core", "bigFileThreshold", ValueKind.UnsignedInteger)
        .withDefault("512m");
    pub static CHECK_STAT: KeySpec = KeySpec.make("core", "checkStat", ValueKind.CheckStat)
        .withDefault("default");
    pub static COMMENT_CHAR: KeySpec = KeySpec.make("core", "commentChar", ValueKind.String)
        .withDefault("#");
    pub static COMMIT_GRAPH: KeySpec = KeySpec.make("core", "commitGraph", ValueKind.Boolean)
        .withDefault("true");
    pub static COMPRESSION: KeySpec = KeySpec.make("core", "compression", ValueKind.Integer)
        .withDefault("-1");
    pub static DELTA_BASE_CACHE_LIMIT: KeySpec = KeySpec.make("core", "deltaBaseCacheLimit", ValueKind.UnsignedInteger)
        .withDefault("96m");
    pub static DISAMBIGUATE: KeySpec = KeySpec.make("core", "disambiguate", ValueKind.Disambiguate)
        .withDefault("committish");
    pub static EDITOR: KeySpec = KeySpec.make("core", "editor", ValueKind.Program)
        .withEnvOverride("GIT_EDITOR");
    pub static EOL: KeySpec = KeySpec.make("core", "eol", ValueKind.Eol)
        .withDefault("native");
    pub static EXCLUDES_FILE: KeySpec = KeySpec.make("core", "excludesFile", ValueKind.Path);
    pub static FILE_MODE: KeySpec = KeySpec.make("core", "fileMode", ValueKind.Boolean)
        .withDefault("true");
    pub static FSMONITOR: KeySpec = KeySpec.make("core", "fsmonitor", ValueKind.String);
    pub static FSYNC: KeySpec = KeySpec.make("core", "fsync", ValueKind.FsyncMethod);
    pub static FSYNC_OBJECT_FILES: KeySpec = KeySpec.make("core", "fsyncObjectFiles", ValueKind.FsyncMethod);
    pub static HOOKS_PATH: KeySpec = KeySpec.make("core", "hooksPath", ValueKind.Path);
    pub static IGNORE_CASE: KeySpec = KeySpec.make("core", "ignoreCase", ValueKind.Boolean)
        .withDefault("false");
    pub static LOG_ALL_REF_UPDATES: KeySpec = KeySpec.make("core", "logAllRefUpdates", ValueKind.LogAllRefUpdates)
        .withDefault("true");
    pub static LONG_PATHS: KeySpec = KeySpec.make("core", "longpaths", ValueKind.Boolean)
        .withDefault("false");
    pub static LOOSE_COMPRESSION: KeySpec = KeySpec.make("core", "looseCompression", ValueKind.Integer);
    pub static MULTI_PACK_INDEX: KeySpec = KeySpec.make("core", "multiPackIndex", ValueKind.Boolean)
        .withDefault("true");
    pub static PACKED_GIT_LIMIT: KeySpec = KeySpec.make("core", "packedGitLimit", ValueKind.UnsignedInteger);
    pub static PAGER: KeySpec = KeySpec.make("core", "pager", ValueKind.Program)
        .withEnvOverride("GIT_PAGER");
    pub static PRECOMPOSE_UNICODE: KeySpec = KeySpec.make("core", "precomposeUnicode", ValueKind.Boolean)
        .withDefault("false");
    pub static PROTECT_HFS: KeySpec = KeySpec.make("core", "protectHFS", ValueKind.Boolean)
        .withDefault("false");
    pub static PROTECT_NTFS: KeySpec = KeySpec.make("core", "protectNTFS", ValueKind.Boolean)
        .withDefault("true");
    pub static QUOTE_PATH: KeySpec = KeySpec.make("core", "quotePath", ValueKind.Boolean)
        .withDefault("true");
    pub static REPOSITORY_FORMAT_VERSION: KeySpec = KeySpec.make("core", "repositoryFormatVersion", ValueKind.UnsignedInteger)
        .withDefault("0");
    pub static SAFE_CRLF: KeySpec = KeySpec.make("core", "safecrlf", ValueKind.String)
        .withDefault("false");
    pub static SHARED_REPOSITORY: KeySpec = KeySpec.make("core", "sharedRepository", ValueKind.SharedRepository)
        .withDefault("umask");
    pub static SPARSE_CHECKOUT: KeySpec = KeySpec.make("core", "sparseCheckout", ValueKind.Boolean)
        .withDefault("false");
    pub static SPARSE_CHECKOUT_CONE: KeySpec = KeySpec.make("core", "sparseCheckoutCone", ValueKind.Boolean)
        .withDefault("false");
    pub static SPLIT_INDEX: KeySpec = KeySpec.make("core", "splitIndex", ValueKind.Boolean)
        .withDefault("false");
    pub static SSH_COMMAND: KeySpec = KeySpec.make("core", "sshCommand", ValueKind.Program)
        .withEnvOverride("GIT_SSH_COMMAND");
    pub static SYMLINKS: KeySpec = KeySpec.make("core", "symlinks", ValueKind.Boolean)
        .withDefault("true");
    pub static TRUST_STAT: KeySpec = KeySpec.make("core", "trustctime", ValueKind.Boolean)
        .withDefault("true");
    pub static UNTRACKED_CACHE: KeySpec = KeySpec.make("core", "untrackedCache", ValueKind.String)
        .withDefault("keep");
    pub static WORKTREE: KeySpec = KeySpec.make("core", "worktree", ValueKind.Path)
        .withEnvOverride("GIT_WORK_TREE");

    pub static KEYS: [41]KeySpec = [
        CoreSection.ABBREV,
        CoreSection.AUTO_CRLF,
        CoreSection.ATTRIBUTES_FILE,
        CoreSection.BARE,
        CoreSection.BIG_FILE_THRESHOLD,
        CoreSection.CHECK_STAT,
        CoreSection.COMMENT_CHAR,
        CoreSection.COMMIT_GRAPH,
        CoreSection.COMPRESSION,
        CoreSection.DELTA_BASE_CACHE_LIMIT,
        CoreSection.DISAMBIGUATE,
        CoreSection.EDITOR,
        CoreSection.EOL,
        CoreSection.EXCLUDES_FILE,
        CoreSection.FILE_MODE,
        CoreSection.FSMONITOR,
        CoreSection.FSYNC,
        CoreSection.FSYNC_OBJECT_FILES,
        CoreSection.HOOKS_PATH,
        CoreSection.IGNORE_CASE,
        CoreSection.LOG_ALL_REF_UPDATES,
        CoreSection.LONG_PATHS,
        CoreSection.LOOSE_COMPRESSION,
        CoreSection.MULTI_PACK_INDEX,
        CoreSection.PACKED_GIT_LIMIT,
        CoreSection.PAGER,
        CoreSection.PRECOMPOSE_UNICODE,
        CoreSection.PROTECT_HFS,
        CoreSection.PROTECT_NTFS,
        CoreSection.QUOTE_PATH,
        CoreSection.REPOSITORY_FORMAT_VERSION,
        CoreSection.SAFE_CRLF,
        CoreSection.SHARED_REPOSITORY,
        CoreSection.SPARSE_CHECKOUT,
        CoreSection.SPARSE_CHECKOUT_CONE,
        CoreSection.SPLIT_INDEX,
        CoreSection.SSH_COMMAND,
        CoreSection.SYMLINKS,
        CoreSection.TRUST_STAT,
        CoreSection.UNTRACKED_CACHE,
        CoreSection.WORKTREE,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "core",
            parent: null,
            keys: &CoreSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

// ---------------------------------------------------------------------------
// Section: gitoxide (and subsections)
// ---------------------------------------------------------------------------

pub struct GitoxideSection {
    pub static AUTHOR_NAME_FALLBACK: KeySpec = KeySpec.withParent("gitoxide", "author", "nameFallback", ValueKind.String)
        .withEnvOverride("GIT_AUTHOR_NAME");
    pub static AUTHOR_EMAIL_FALLBACK: KeySpec = KeySpec.withParent("gitoxide", "author", "emailFallback", ValueKind.String)
        .withEnvOverride("GIT_AUTHOR_EMAIL");
    pub static COMMITTER_NAME_FALLBACK: KeySpec = KeySpec.withParent("gitoxide", "committer", "nameFallback", ValueKind.String)
        .withEnvOverride("GIT_COMMITTER_NAME");
    pub static COMMITTER_EMAIL_FALLBACK: KeySpec = KeySpec.withParent("gitoxide", "committer", "emailFallback", ValueKind.String)
        .withEnvOverride("GIT_COMMITTER_EMAIL");
    pub static COMMIT_AUTHOR_DATE: KeySpec = KeySpec.withParent("gitoxide", "commit", "authorDate", ValueKind.Time)
        .withEnvOverride("GIT_AUTHOR_DATE");
    pub static COMMIT_COMMITTER_DATE: KeySpec = KeySpec.withParent("gitoxide", "commit", "committerDate", ValueKind.Time)
        .withEnvOverride("GIT_COMMITTER_DATE");
    pub static CORE_DEFAULT_BRANCH_NAME: KeySpec = KeySpec.withParent("gitoxide", "core", "defaultBranchName", ValueKind.NonEmptyString)
        .withDefault("main");
    pub static CORE_REFS_NAMESPACE: KeySpec = KeySpec.withParent("gitoxide", "core", "refsNamespace", ValueKind.String)
        .withEnvOverride("GIT_NAMESPACE");
    pub static CORE_SHALLOW_FILE: KeySpec = KeySpec.withParent("gitoxide", "core", "shallowFile", ValueKind.Path);
    pub static CORE_USE_REPLACE_REFS: KeySpec = KeySpec.withParent("gitoxide", "core", "useReplaceRefs", ValueKind.Boolean)
        .withDefault("true");
    pub static CORE_EXTERNAL_COMMAND_STDERR: KeySpec = KeySpec.withParent("gitoxide", "core", "externalCommandStderr", ValueKind.String)
        .withDefault("inherit");
    pub static CORE_DELTA_CACHE_LIMIT: KeySpec = KeySpec.withParent("gitoxide", "core", "deltaCacheLimit", ValueKind.UnsignedInteger);
    pub static CORE_OBJECT_CACHE_LIMIT: KeySpec = KeySpec.withParent("gitoxide", "core", "objectCacheLimit", ValueKind.UnsignedInteger);
    pub static CREDENTIALS_TERMINAL_PROMPT: KeySpec = KeySpec.withParent("gitoxide", "credentials", "terminalPrompt", ValueKind.Boolean)
        .withEnvOverride("GIT_TERMINAL_PROMPT")
        .withDefault("true");
    pub static CREDENTIALS_PROTOCOL_DEBUG: KeySpec = KeySpec.withParent("gitoxide", "credentials", "protocolDebug", ValueKind.Boolean)
        .withDefault("false");
    pub static HTTP_PROXY: KeySpec = KeySpec.withParent("gitoxide", "http", "proxy", ValueKind.Url)
        .withEnvOverride("http_proxy");
    pub static HTTPS_PROXY: KeySpec = KeySpec.withParent("gitoxide", "https", "proxy", ValueKind.Url)
        .withEnvOverride("https_proxy");
    pub static HTTP_ALL_PROXY: KeySpec = KeySpec.withParent("gitoxide", "http", "allProxy", ValueKind.Url)
        .withEnvOverride("all_proxy");
    pub static HTTP_NO_PROXY: KeySpec = KeySpec.withParent("gitoxide", "http", "noProxy", ValueKind.String)
        .withEnvOverride("no_proxy");
    pub static HTTP_CONNECT_TIMEOUT: KeySpec = KeySpec.withParent("gitoxide", "http", "connectTimeout", ValueKind.DurationMillis);
    pub static HTTP_VERBOSE: KeySpec = KeySpec.withParent("gitoxide", "http", "verbose", ValueKind.Boolean)
        .withEnvOverride("GIT_CURL_VERBOSE")
        .withDefault("false");
    pub static HTTP_SSL_NO_VERIFY: KeySpec = KeySpec.withParent("gitoxide", "http", "sslNoVerify", ValueKind.Boolean)
        .withEnvOverride("GIT_SSL_NO_VERIFY")
        .withDefault("false");
    pub static HTTP_SSL_CA_INFO: KeySpec = KeySpec.withParent("gitoxide", "http", "sslCAInfo", ValueKind.Path)
        .withEnvOverride("GIT_SSL_CAINFO");
    pub static OBJECTS_CACHE_LIMIT: KeySpec = KeySpec.withParent("gitoxide", "objects", "cacheLimit", ValueKind.UnsignedInteger);
    pub static OBJECTS_NO_REPLACE: KeySpec = KeySpec.withParent("gitoxide", "objects", "noReplace", ValueKind.Boolean)
        .withEnvOverride("GIT_NO_REPLACE_OBJECTS")
        .withDefault("false");
    pub static OBJECTS_REPLACE_REF_BASE: KeySpec = KeySpec.withParent("gitoxide", "objects", "replaceRefBase", ValueKind.String)
        .withEnvOverride("GIT_REPLACE_REF_BASE")
        .withDefault("refs/replace/");
    pub static PATH_AUTHOR_IDENTITY: KeySpec = KeySpec.withParent("gitoxide", "path", "authorIdentity", ValueKind.Path);
    pub static SSH_COMMAND_WITHOUT_SHELL_FALLBACK: KeySpec = KeySpec.withParent("gitoxide", "ssh", "commandWithoutShellFallback", ValueKind.Program)
        .withEnvOverride("GIT_SSH");
    pub static TRACE_PACKET: KeySpec = KeySpec.withParent("gitoxide", "trace", "packet", ValueKind.Boolean)
        .withEnvOverride("GIT_TRACE_PACKET")
        .withDefault("false");
    pub static USER_AGENT: KeySpec = KeySpec.withParent("gitoxide", "user", "agent", ValueKind.String);
    pub static USER_EMAIL_FALLBACK: KeySpec = KeySpec.withParent("gitoxide", "user", "emailFallback", ValueKind.String)
        .withEnvOverride("EMAIL");
    pub static ALLOW_PROTOCOL_FROM_USER: KeySpec = KeySpec.withParent("gitoxide", "allow", "protocolFromUser", ValueKind.Boolean)
        .withEnvOverride("GIT_PROTOCOL_FROM_USER")
        .withDefault("true");

    pub static KEYS: [32]KeySpec = [
        GitoxideSection.AUTHOR_NAME_FALLBACK,
        GitoxideSection.AUTHOR_EMAIL_FALLBACK,
        GitoxideSection.COMMITTER_NAME_FALLBACK,
        GitoxideSection.COMMITTER_EMAIL_FALLBACK,
        GitoxideSection.COMMIT_AUTHOR_DATE,
        GitoxideSection.COMMIT_COMMITTER_DATE,
        GitoxideSection.CORE_DEFAULT_BRANCH_NAME,
        GitoxideSection.CORE_REFS_NAMESPACE,
        GitoxideSection.CORE_SHALLOW_FILE,
        GitoxideSection.CORE_USE_REPLACE_REFS,
        GitoxideSection.CORE_EXTERNAL_COMMAND_STDERR,
        GitoxideSection.CORE_DELTA_CACHE_LIMIT,
        GitoxideSection.CORE_OBJECT_CACHE_LIMIT,
        GitoxideSection.CREDENTIALS_TERMINAL_PROMPT,
        GitoxideSection.CREDENTIALS_PROTOCOL_DEBUG,
        GitoxideSection.HTTP_PROXY,
        GitoxideSection.HTTPS_PROXY,
        GitoxideSection.HTTP_ALL_PROXY,
        GitoxideSection.HTTP_NO_PROXY,
        GitoxideSection.HTTP_CONNECT_TIMEOUT,
        GitoxideSection.HTTP_VERBOSE,
        GitoxideSection.HTTP_SSL_NO_VERIFY,
        GitoxideSection.HTTP_SSL_CA_INFO,
        GitoxideSection.OBJECTS_CACHE_LIMIT,
        GitoxideSection.OBJECTS_NO_REPLACE,
        GitoxideSection.OBJECTS_REPLACE_REF_BASE,
        GitoxideSection.PATH_AUTHOR_IDENTITY,
        GitoxideSection.SSH_COMMAND_WITHOUT_SHELL_FALLBACK,
        GitoxideSection.TRACE_PACKET,
        GitoxideSection.USER_AGENT,
        GitoxideSection.USER_EMAIL_FALLBACK,
        GitoxideSection.ALLOW_PROTOCOL_FROM_USER,
    ];

    pub static SUBSECTIONS: [11][]const u8 = [
        "allow",
        "author",
        "commit",
        "committer",
        "core",
        "credentials",
        "http",
        "https",
        "objects",
        "ssh",
        "user",
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "gitoxide",
            parent: null,
            keys: &GitoxideSection.KEYS,
            sub_section_names: &GitoxideSection.SUBSECTIONS,
        };
    }
}

// ---------------------------------------------------------------------------
// Section: branch
// ---------------------------------------------------------------------------

pub struct BranchSection {
    pub static MERGE: KeySpec = KeySpec.make("branch", "merge", ValueKind.String)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static PUSH_REMOTE: KeySpec = KeySpec.make("branch", "pushRemote", ValueKind.String)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static REMOTE: KeySpec = KeySpec.make("branch", "remote", ValueKind.String)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static REBASE: KeySpec = KeySpec.make("branch", "rebase", ValueKind.String)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static AUTO_SETUP_MERGE: KeySpec = KeySpec.make("branch", "autoSetupMerge", ValueKind.String)
        .withDefault("true");
    pub static AUTO_SETUP_REBASE: KeySpec = KeySpec.make("branch", "autoSetupRebase", ValueKind.String)
        .withDefault("never");

    pub static KEYS: [6]KeySpec = [
        BranchSection.MERGE,
        BranchSection.PUSH_REMOTE,
        BranchSection.REMOTE,
        BranchSection.REBASE,
        BranchSection.AUTO_SETUP_MERGE,
        BranchSection.AUTO_SETUP_REBASE,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "branch",
            parent: null,
            keys: &BranchSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

// ---------------------------------------------------------------------------
// Section: remote
// ---------------------------------------------------------------------------

pub struct RemoteSection {
    pub static URL: KeySpec = KeySpec.make("remote", "url", ValueKind.Url)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static PUSH_URL: KeySpec = KeySpec.make("remote", "pushUrl", ValueKind.Url)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static FETCH: KeySpec = KeySpec.make("remote", "fetch", ValueKind.RefSpec)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static PUSH: KeySpec = KeySpec.make("remote", "push", ValueKind.RefSpec)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static TAG_OPT: KeySpec = KeySpec.make("remote", "tagOpt", ValueKind.TagOpt)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static PUSH_DEFAULT: KeySpec = KeySpec.make("remote", "pushDefault", ValueKind.String);
    pub static PRUNE: KeySpec = KeySpec.make("remote", "prune", ValueKind.Boolean)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static PRUNE_TAGS: KeySpec = KeySpec.make("remote", "pruneTags", ValueKind.Boolean)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static MIRROR: KeySpec = KeySpec.make("remote", "mirror", ValueKind.Boolean)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static PARTIAL_CLONE_FILTER: KeySpec = KeySpec.make("remote", "partialCloneFilter", ValueKind.String)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static PROMISOR: KeySpec = KeySpec.make("remote", "promisor", ValueKind.Boolean)
        .withSubsection(SubSectionRequirement.parameter("name"));

    pub static KEYS: [11]KeySpec = [
        RemoteSection.URL,
        RemoteSection.PUSH_URL,
        RemoteSection.FETCH,
        RemoteSection.PUSH,
        RemoteSection.TAG_OPT,
        RemoteSection.PUSH_DEFAULT,
        RemoteSection.PRUNE,
        RemoteSection.PRUNE_TAGS,
        RemoteSection.MIRROR,
        RemoteSection.PARTIAL_CLONE_FILTER,
        RemoteSection.PROMISOR,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "remote",
            parent: null,
            keys: &RemoteSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

// ---------------------------------------------------------------------------
// Sections: user, author, committer, commit
// ---------------------------------------------------------------------------

pub struct UserSection {
    pub static NAME: KeySpec = KeySpec.make("user", "name", ValueKind.String);
    pub static EMAIL: KeySpec = KeySpec.make("user", "email", ValueKind.String);
    pub static SIGNING_KEY: KeySpec = KeySpec.make("user", "signingKey", ValueKind.String);
    pub static USE_CONFIG_ONLY: KeySpec = KeySpec.make("user", "useConfigOnly", ValueKind.Boolean)
        .withDefault("false");

    pub static KEYS: [4]KeySpec = [
        UserSection.NAME,
        UserSection.EMAIL,
        UserSection.SIGNING_KEY,
        UserSection.USE_CONFIG_ONLY,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "user",
            parent: null,
            keys: &UserSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct AuthorSection {
    pub static NAME: KeySpec = KeySpec.make("author", "name", ValueKind.String)
        .withEnvOverride("GIT_AUTHOR_NAME");
    pub static EMAIL: KeySpec = KeySpec.make("author", "email", ValueKind.String)
        .withEnvOverride("GIT_AUTHOR_EMAIL");

    pub static KEYS: [2]KeySpec = [AuthorSection.NAME, AuthorSection.EMAIL];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "author",
            parent: null,
            keys: &AuthorSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct CommitterSection {
    pub static NAME: KeySpec = KeySpec.make("committer", "name", ValueKind.String)
        .withEnvOverride("GIT_COMMITTER_NAME");
    pub static EMAIL: KeySpec = KeySpec.make("committer", "email", ValueKind.String)
        .withEnvOverride("GIT_COMMITTER_EMAIL");

    pub static KEYS: [2]KeySpec = [CommitterSection.NAME, CommitterSection.EMAIL];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "committer",
            parent: null,
            keys: &CommitterSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct CommitSection {
    pub static GPG_SIGN: KeySpec = KeySpec.make("commit", "gpgSign", ValueKind.Boolean)
        .withDefault("false");
    pub static TEMPLATE: KeySpec = KeySpec.make("commit", "template", ValueKind.Path);
    pub static VERBOSE: KeySpec = KeySpec.make("commit", "verbose", ValueKind.Boolean)
        .withDefault("false");

    pub static KEYS: [3]KeySpec = [
        CommitSection.GPG_SIGN,
        CommitSection.TEMPLATE,
        CommitSection.VERBOSE,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "commit",
            parent: null,
            keys: &CommitSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

// ---------------------------------------------------------------------------
// Sections: init, checkout, clone
// ---------------------------------------------------------------------------

pub struct InitSection {
    pub static DEFAULT_BRANCH: KeySpec = KeySpec.make("init", "defaultBranch", ValueKind.NonEmptyString)
        .withDefault("main");
    pub static TEMPLATE_DIR: KeySpec = KeySpec.make("init", "templateDir", ValueKind.Path)
        .withEnvOverride("GIT_TEMPLATE_DIR");

    pub static KEYS: [2]KeySpec = [InitSection.DEFAULT_BRANCH, InitSection.TEMPLATE_DIR];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "init",
            parent: null,
            keys: &InitSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct CheckoutSection {
    pub static WORKERS: KeySpec = KeySpec.make("checkout", "workers", ValueKind.Integer)
        .withDefault("1");
    pub static THRESHOLD_FOR_PARALLELISM: KeySpec = KeySpec.make("checkout", "thresholdForParallelism", ValueKind.UnsignedInteger)
        .withDefault("100");
    pub static DEFAULT_REMOTE: KeySpec = KeySpec.make("checkout", "defaultRemote", ValueKind.String);
    pub static GUESS: KeySpec = KeySpec.make("checkout", "guess", ValueKind.Boolean)
        .withDefault("true");

    pub static KEYS: [4]KeySpec = [
        CheckoutSection.WORKERS,
        CheckoutSection.THRESHOLD_FOR_PARALLELISM,
        CheckoutSection.DEFAULT_REMOTE,
        CheckoutSection.GUESS,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "checkout",
            parent: null,
            keys: &CheckoutSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct CloneSection {
    pub static DEFAULT_REMOTE_NAME: KeySpec = KeySpec.make("clone", "defaultRemoteName", ValueKind.NonEmptyString)
        .withDefault("origin");
    pub static REJECT_SHALLOW: KeySpec = KeySpec.make("clone", "rejectShallow", ValueKind.Boolean)
        .withDefault("false");

    pub static KEYS: [2]KeySpec = [CloneSection.DEFAULT_REMOTE_NAME, CloneSection.REJECT_SHALLOW];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "clone",
            parent: null,
            keys: &CloneSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

// ---------------------------------------------------------------------------
// Sections: fetch, push
// ---------------------------------------------------------------------------

pub struct FetchSection {
    pub static NEGOTIATION_ALGORITHM: KeySpec = KeySpec.make("fetch", "negotiationAlgorithm", ValueKind.String)
        .withDefault("consecutive");
    pub static PRUNE: KeySpec = KeySpec.make("fetch", "prune", ValueKind.Boolean)
        .withDefault("false");
    pub static PRUNE_TAGS: KeySpec = KeySpec.make("fetch", "pruneTags", ValueKind.Boolean)
        .withDefault("false");
    pub static RECURSE_SUBMODULES: KeySpec = KeySpec.make("fetch", "recurseSubmodules", ValueKind.String)
        .withDefault("on-demand");
    pub static WRITE_COMMIT_GRAPH: KeySpec = KeySpec.make("fetch", "writeCommitGraph", ValueKind.Boolean)
        .withDefault("false");
    pub static PARALLEL: KeySpec = KeySpec.make("fetch", "parallel", ValueKind.UnsignedInteger)
        .withDefault("1");
    pub static SHALLOW_SUBMODULES: KeySpec = KeySpec.make("fetch", "shallowSubmodules", ValueKind.Boolean)
        .withDefault("false");

    pub static KEYS: [7]KeySpec = [
        FetchSection.NEGOTIATION_ALGORITHM,
        FetchSection.PRUNE,
        FetchSection.PRUNE_TAGS,
        FetchSection.RECURSE_SUBMODULES,
        FetchSection.WRITE_COMMIT_GRAPH,
        FetchSection.PARALLEL,
        FetchSection.SHALLOW_SUBMODULES,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "fetch",
            parent: null,
            keys: &FetchSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct PushSection {
    pub static DEFAULT: KeySpec = KeySpec.make("push", "default", ValueKind.PushDefault)
        .withDefault("simple");
    pub static AUTO_SETUP_REMOTE: KeySpec = KeySpec.make("push", "autoSetupRemote", ValueKind.Boolean)
        .withDefault("false");
    pub static FOLLOW_TAGS: KeySpec = KeySpec.make("push", "followTags", ValueKind.Boolean)
        .withDefault("false");
    pub static GPG_SIGN: KeySpec = KeySpec.make("push", "gpgSign", ValueKind.String)
        .withDefault("false");

    pub static KEYS: [4]KeySpec = [
        PushSection.DEFAULT,
        PushSection.AUTO_SETUP_REMOTE,
        PushSection.FOLLOW_TAGS,
        PushSection.GPG_SIGN,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "push",
            parent: null,
            keys: &PushSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

// ---------------------------------------------------------------------------
// Sections: diff, merge
// ---------------------------------------------------------------------------

pub struct DiffSection {
    pub static ALGORITHM: KeySpec = KeySpec.make("diff", "algorithm", ValueKind.DiffAlgorithm)
        .withDefault("myers");
    pub static RENAMES: KeySpec = KeySpec.make("diff", "renames", ValueKind.DiffRenames)
        .withDefault("true");
    pub static RENAME_LIMIT: KeySpec = KeySpec.make("diff", "renameLimit", ValueKind.UnsignedInteger)
        .withDefault("1000");
    pub static CONTEXT: KeySpec = KeySpec.make("diff", "context", ValueKind.UnsignedInteger)
        .withDefault("3");
    pub static IGNORE_SUBMODULES: KeySpec = KeySpec.make("diff", "ignoreSubmodules", ValueKind.IgnoreSubmodules)
        .withDefault("none");
    pub static EXTERNAL: KeySpec = KeySpec.make("diff", "external", ValueKind.Program)
        .withEnvOverride("GIT_EXTERNAL_DIFF");
    pub static DRIVER_COMMAND: KeySpec = KeySpec.make("diff", "command", ValueKind.Program)
        .withSubsection(SubSectionRequirement.parameter("driver"));
    pub static DRIVER_BINARY: KeySpec = KeySpec.make("diff", "binary", ValueKind.Boolean)
        .withSubsection(SubSectionRequirement.parameter("driver"));
    pub static DRIVER_TEXTCONV: KeySpec = KeySpec.make("diff", "textconv", ValueKind.Program)
        .withSubsection(SubSectionRequirement.parameter("driver"));
    pub static DRIVER_CACHE_TEXTCONV: KeySpec = KeySpec.make("diff", "cachetextconv", ValueKind.Boolean)
        .withSubsection(SubSectionRequirement.parameter("driver"));
    pub static DRIVER_XFUNCNAME: KeySpec = KeySpec.make("diff", "xfuncname", ValueKind.String)
        .withSubsection(SubSectionRequirement.parameter("driver"));

    pub static KEYS: [11]KeySpec = [
        DiffSection.ALGORITHM,
        DiffSection.RENAMES,
        DiffSection.RENAME_LIMIT,
        DiffSection.CONTEXT,
        DiffSection.IGNORE_SUBMODULES,
        DiffSection.EXTERNAL,
        DiffSection.DRIVER_COMMAND,
        DiffSection.DRIVER_BINARY,
        DiffSection.DRIVER_TEXTCONV,
        DiffSection.DRIVER_CACHE_TEXTCONV,
        DiffSection.DRIVER_XFUNCNAME,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "diff",
            parent: null,
            keys: &DiffSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct MergeSection {
    pub static CONFLICT_STYLE: KeySpec = KeySpec.make("merge", "conflictStyle", ValueKind.MergeConflictStyle)
        .withDefault("merge");
    pub static RENORMALIZE: KeySpec = KeySpec.make("merge", "renormalize", ValueKind.Boolean)
        .withDefault("false");
    pub static RENAME_LIMIT: KeySpec = KeySpec.make("merge", "renameLimit", ValueKind.UnsignedInteger);
    pub static FF: KeySpec = KeySpec.make("merge", "ff", ValueKind.String)
        .withDefault("true");
    pub static DRIVER_NAME: KeySpec = KeySpec.make("merge", "name", ValueKind.String)
        .withSubsection(SubSectionRequirement.parameter("driver"));
    pub static DRIVER_DRIVER: KeySpec = KeySpec.make("merge", "driver", ValueKind.Program)
        .withSubsection(SubSectionRequirement.parameter("driver"));
    pub static DRIVER_RECURSIVE: KeySpec = KeySpec.make("merge", "recursive", ValueKind.String)
        .withSubsection(SubSectionRequirement.parameter("driver"));

    pub static KEYS: [7]KeySpec = [
        MergeSection.CONFLICT_STYLE,
        MergeSection.RENORMALIZE,
        MergeSection.RENAME_LIMIT,
        MergeSection.FF,
        MergeSection.DRIVER_NAME,
        MergeSection.DRIVER_DRIVER,
        MergeSection.DRIVER_RECURSIVE,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "merge",
            parent: null,
            keys: &MergeSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

// ---------------------------------------------------------------------------
// Sections: http, ssh, protocol
// ---------------------------------------------------------------------------

pub struct HttpSection {
    pub static PROXY: KeySpec = KeySpec.make("http", "proxy", ValueKind.Url)
        .withSubsection(SubSectionRequirement.optional());
    pub static PROXY_AUTH_METHOD: KeySpec = KeySpec.make("http", "proxyAuthMethod", ValueKind.ProxyAuthMethod)
        .withSubsection(SubSectionRequirement.optional())
        .withDefault("anyauth");
    pub static USER_AGENT: KeySpec = KeySpec.make("http", "userAgent", ValueKind.String)
        .withEnvOverride("GIT_HTTP_USER_AGENT");
    pub static EXTRA_HEADER: KeySpec = KeySpec.make("http", "extraHeader", ValueKind.String)
        .withSubsection(SubSectionRequirement.optional());
    pub static FOLLOW_REDIRECTS: KeySpec = KeySpec.make("http", "followRedirects", ValueKind.String)
        .withDefault("initial");
    pub static LOW_SPEED_LIMIT: KeySpec = KeySpec.make("http", "lowSpeedLimit", ValueKind.UnsignedInteger)
        .withEnvOverride("GIT_HTTP_LOW_SPEED_LIMIT")
        .withDefault("0");
    pub static LOW_SPEED_TIME: KeySpec = KeySpec.make("http", "lowSpeedTime", ValueKind.DurationSeconds)
        .withEnvOverride("GIT_HTTP_LOW_SPEED_TIME")
        .withDefault("0");
    pub static SSL_CA_INFO: KeySpec = KeySpec.make("http", "sslCAInfo", ValueKind.Path)
        .withSubsection(SubSectionRequirement.optional())
        .withEnvOverride("GIT_SSL_CAINFO");
    pub static SSL_VERIFY: KeySpec = KeySpec.make("http", "sslVerify", ValueKind.Boolean)
        .withSubsection(SubSectionRequirement.optional())
        .withDefault("true");
    pub static SSL_VERSION: KeySpec = KeySpec.make("http", "sslVersion", ValueKind.SslVersion)
        .withSubsection(SubSectionRequirement.optional())
        .withEnvOverride("GIT_SSL_VERSION");
    pub static VERSION: KeySpec = KeySpec.make("http", "version", ValueKind.String);
    pub static POST_BUFFER: KeySpec = KeySpec.make("http", "postBuffer", ValueKind.UnsignedInteger)
        .withDefault("1048576");
    pub static SCHANNEL_CHECK_REVOKE: KeySpec = KeySpec.make("http", "schannelCheckRevoke", ValueKind.Boolean)
        .withDefault("true");

    pub static KEYS: [13]KeySpec = [
        HttpSection.PROXY,
        HttpSection.PROXY_AUTH_METHOD,
        HttpSection.USER_AGENT,
        HttpSection.EXTRA_HEADER,
        HttpSection.FOLLOW_REDIRECTS,
        HttpSection.LOW_SPEED_LIMIT,
        HttpSection.LOW_SPEED_TIME,
        HttpSection.SSL_CA_INFO,
        HttpSection.SSL_VERIFY,
        HttpSection.SSL_VERSION,
        HttpSection.VERSION,
        HttpSection.POST_BUFFER,
        HttpSection.SCHANNEL_CHECK_REVOKE,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "http",
            parent: null,
            keys: &HttpSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct SshSection {
    pub static VARIANT: KeySpec = KeySpec.make("ssh", "variant", ValueKind.SshVariant)
        .withEnvOverride("GIT_SSH_VARIANT")
        .withDefault("auto");

    pub static KEYS: [1]KeySpec = [SshSection.VARIANT];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "ssh",
            parent: null,
            keys: &SshSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct ProtocolSection {
    pub static VERSION: KeySpec = KeySpec.make("protocol", "version", ValueKind.ProtocolVersion)
        .withDefault("2");
    pub static ALLOW: KeySpec = KeySpec.make("protocol", "allow", ValueKind.String)
        .withSubsection(SubSectionRequirement.optional());

    pub static KEYS: [2]KeySpec = [ProtocolSection.VERSION, ProtocolSection.ALLOW];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "protocol",
            parent: null,
            keys: &ProtocolSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

// ---------------------------------------------------------------------------
// Sections: extensions, safe, status, pack, index, url, credential, submodule
// ---------------------------------------------------------------------------

pub struct ExtensionsSection {
    pub static OBJECT_FORMAT: KeySpec = KeySpec.make("extensions", "objectFormat", ValueKind.ObjectHash)
        .withDefault("sha1");
    pub static WORKTREE_CONFIG: KeySpec = KeySpec.make("extensions", "worktreeConfig", ValueKind.Boolean)
        .withDefault("false");
    pub static RELATIVE_WORKTREES: KeySpec = KeySpec.make("extensions", "relativeWorktrees", ValueKind.Boolean)
        .withDefault("false");
    pub static PARTIAL_CLONE: KeySpec = KeySpec.make("extensions", "partialClone", ValueKind.String);
    pub static REF_STORAGE: KeySpec = KeySpec.make("extensions", "refStorage", ValueKind.String)
        .withDefault("files");
    pub static PRECIUS_OBJECTS: KeySpec = KeySpec.make("extensions", "preciousObjects", ValueKind.Boolean)
        .withDefault("false");

    pub static KEYS: [6]KeySpec = [
        ExtensionsSection.OBJECT_FORMAT,
        ExtensionsSection.WORKTREE_CONFIG,
        ExtensionsSection.RELATIVE_WORKTREES,
        ExtensionsSection.PARTIAL_CLONE,
        ExtensionsSection.REF_STORAGE,
        ExtensionsSection.PRECIUS_OBJECTS,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "extensions",
            parent: null,
            keys: &ExtensionsSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct SafeSection {
    pub static DIRECTORY: KeySpec = KeySpec.make("safe", "directory", ValueKind.Path);

    pub static KEYS: [1]KeySpec = [SafeSection.DIRECTORY];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "safe",
            parent: null,
            keys: &SafeSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct StatusSection {
    pub static SHOW_UNTRACKED_FILES: KeySpec = KeySpec.make("status", "showUntrackedFiles", ValueKind.UntrackedFiles)
        .withDefault("normal");
    pub static IGNORE_SUBMODULES: KeySpec = KeySpec.make("status", "submoduleSummary", ValueKind.Boolean)
        .withDefault("false");
    pub static RELATIVE_PATHS: KeySpec = KeySpec.make("status", "relativePaths", ValueKind.Boolean)
        .withDefault("true");

    pub static KEYS: [3]KeySpec = [
        StatusSection.SHOW_UNTRACKED_FILES,
        StatusSection.IGNORE_SUBMODULES,
        StatusSection.RELATIVE_PATHS,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "status",
            parent: null,
            keys: &StatusSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct PackSection {
    pub static INDEX_VERSION: KeySpec = KeySpec.make("pack", "indexVersion", ValueKind.UnsignedInteger)
        .withDefault("2");
    pub static THREADS: KeySpec = KeySpec.make("pack", "threads", ValueKind.UnsignedInteger)
        .withDefault("0");
    pub static USE_BITMAP_INDEX: KeySpec = KeySpec.make("pack", "useBitmaps", ValueKind.Boolean)
        .withDefault("true");
    pub static WRITE_REVERSE_INDEX: KeySpec = KeySpec.make("pack", "writeReverseIndex", ValueKind.Boolean)
        .withDefault("true");
    pub static WINDOW: KeySpec = KeySpec.make("pack", "window", ValueKind.UnsignedInteger)
        .withDefault("10");
    pub static DEPTH: KeySpec = KeySpec.make("pack", "depth", ValueKind.UnsignedInteger)
        .withDefault("50");

    pub static KEYS: [6]KeySpec = [
        PackSection.INDEX_VERSION,
        PackSection.THREADS,
        PackSection.USE_BITMAP_INDEX,
        PackSection.WRITE_REVERSE_INDEX,
        PackSection.WINDOW,
        PackSection.DEPTH,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "pack",
            parent: null,
            keys: &PackSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct IndexSection {
    pub static THREADS: KeySpec = KeySpec.make("index", "threads", ValueKind.String)
        .withDefault("true");
    pub static SKIP_HASH: KeySpec = KeySpec.make("index", "skipHash", ValueKind.Boolean)
        .withDefault("false");
    pub static MANY_FILES: KeySpec = KeySpec.make("index", "manyFiles", ValueKind.Boolean)
        .withDefault("false");
    pub static SPARSE: KeySpec = KeySpec.make("index", "sparse", ValueKind.Boolean)
        .withDefault("false");
    pub static VERSION: KeySpec = KeySpec.make("index", "version", ValueKind.UnsignedInteger);

    pub static KEYS: [5]KeySpec = [
        IndexSection.THREADS,
        IndexSection.SKIP_HASH,
        IndexSection.MANY_FILES,
        IndexSection.SPARSE,
        IndexSection.VERSION,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "index",
            parent: null,
            keys: &IndexSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct UrlSection {
    pub static INSTEAD_OF: KeySpec = KeySpec.make("url", "insteadOf", ValueKind.String)
        .withSubsection(SubSectionRequirement.parameter("base"));
    pub static PUSH_INSTEAD_OF: KeySpec = KeySpec.make("url", "pushInsteadOf", ValueKind.String)
        .withSubsection(SubSectionRequirement.parameter("base"));

    pub static KEYS: [2]KeySpec = [UrlSection.INSTEAD_OF, UrlSection.PUSH_INSTEAD_OF];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "url",
            parent: null,
            keys: &UrlSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct CredentialSection {
    pub static HELPER: KeySpec = KeySpec.make("credential", "helper", ValueKind.Program)
        .withSubsection(SubSectionRequirement.optional());
    pub static USERNAME: KeySpec = KeySpec.make("credential", "username", ValueKind.String)
        .withSubsection(SubSectionRequirement.optional());
    pub static USE_HTTP_PATH: KeySpec = KeySpec.make("credential", "useHttpPath", ValueKind.Boolean)
        .withSubsection(SubSectionRequirement.optional())
        .withDefault("false");

    pub static KEYS: [3]KeySpec = [
        CredentialSection.HELPER,
        CredentialSection.USERNAME,
        CredentialSection.USE_HTTP_PATH,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "credential",
            parent: null,
            keys: &CredentialSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct SubmoduleSection {
    pub static ACTIVE: KeySpec = KeySpec.make("submodule", "active", ValueKind.String);
    pub static URL: KeySpec = KeySpec.make("submodule", "url", ValueKind.Url)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static PATH: KeySpec = KeySpec.make("submodule", "path", ValueKind.Path)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static BRANCH: KeySpec = KeySpec.make("submodule", "branch", ValueKind.String)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static IGNORE: KeySpec = KeySpec.make("submodule", "ignore", ValueKind.IgnoreSubmodules)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static UPDATE: KeySpec = KeySpec.make("submodule", "update", ValueKind.String)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static SHALLOW: KeySpec = KeySpec.make("submodule", "shallow", ValueKind.Boolean)
        .withSubsection(SubSectionRequirement.parameter("name"));
    pub static FETCH_RECURSE_SUBMODULES: KeySpec = KeySpec.make("submodule", "fetchRecurseSubmodules", ValueKind.String)
        .withSubsection(SubSectionRequirement.parameter("name"));

    pub static KEYS: [8]KeySpec = [
        SubmoduleSection.ACTIVE,
        SubmoduleSection.URL,
        SubmoduleSection.PATH,
        SubmoduleSection.BRANCH,
        SubmoduleSection.IGNORE,
        SubmoduleSection.UPDATE,
        SubmoduleSection.SHALLOW,
        SubmoduleSection.FETCH_RECURSE_SUBMODULES,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "submodule",
            parent: null,
            keys: &SubmoduleSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

// ---------------------------------------------------------------------------
// Sections: gpg, notes, mailmap, fsmonitor, worktree
// ---------------------------------------------------------------------------

pub struct GpgSection {
    pub static FORMAT: KeySpec = KeySpec.make("gpg", "format", ValueKind.GpgFormat)
        .withDefault("openpgp");
    pub static PROGRAM: KeySpec = KeySpec.make("gpg", "program", ValueKind.Program);
    pub static MIN_TRUST_LEVEL: KeySpec = KeySpec.make("gpg", "minTrustLevel", ValueKind.String)
        .withDefault("undefined");
    pub static SSH_PROGRAM: KeySpec = KeySpec.withParent("gpg", "ssh", "program", ValueKind.Program);
    pub static SSH_ALLOWED_SIGNERS_FILE: KeySpec = KeySpec.withParent("gpg", "ssh", "allowedSignersFile", ValueKind.Path);
    pub static SSH_REVOCATION_FILE: KeySpec = KeySpec.withParent("gpg", "ssh", "revocationFile", ValueKind.Path);
    pub static SSH_DEFAULT_KEY_COMMAND: KeySpec = KeySpec.withParent("gpg", "ssh", "defaultKeyCommand", ValueKind.Program);
    pub static X509_PROGRAM: KeySpec = KeySpec.withParent("gpg", "x509", "program", ValueKind.Program);

    pub static KEYS: [8]KeySpec = [
        GpgSection.FORMAT,
        GpgSection.PROGRAM,
        GpgSection.MIN_TRUST_LEVEL,
        GpgSection.SSH_PROGRAM,
        GpgSection.SSH_ALLOWED_SIGNERS_FILE,
        GpgSection.SSH_REVOCATION_FILE,
        GpgSection.SSH_DEFAULT_KEY_COMMAND,
        GpgSection.X509_PROGRAM,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "gpg",
            parent: null,
            keys: &GpgSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct NotesSection {
    pub static DISPLAY_REF: KeySpec = KeySpec.make("notes", "displayRef", ValueKind.String);
    pub static NOTES_REF: KeySpec = KeySpec.make("notes", "notesRef", ValueKind.String)
        .withEnvOverride("GIT_NOTES_REF")
        .withDefault("refs/notes/commits");
    pub static REWRITE_MODE: KeySpec = KeySpec.make("notes", "rewriteMode", ValueKind.String);
    pub static REWRITE_REF: KeySpec = KeySpec.make("notes", "rewriteRef", ValueKind.String);

    pub static KEYS: [4]KeySpec = [
        NotesSection.DISPLAY_REF,
        NotesSection.NOTES_REF,
        NotesSection.REWRITE_MODE,
        NotesSection.REWRITE_REF,
    ];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "notes",
            parent: null,
            keys: &NotesSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct MailmapSection {
    pub static FILE: KeySpec = KeySpec.make("mailmap", "file", ValueKind.Path);
    pub static BLOB: KeySpec = KeySpec.make("mailmap", "blob", ValueKind.String);

    pub static KEYS: [2]KeySpec = [MailmapSection.FILE, MailmapSection.BLOB];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "mailmap",
            parent: null,
            keys: &MailmapSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct FsMonitorSection {
    pub static ALLOW_REMOTE: KeySpec = KeySpec.make("fsmonitor", "allowRemote", ValueKind.Boolean)
        .withDefault("false");
    pub static SOCKET_DIR: KeySpec = KeySpec.make("fsmonitor", "socketDir", ValueKind.Path);

    pub static KEYS: [2]KeySpec = [FsMonitorSection.ALLOW_REMOTE, FsMonitorSection.SOCKET_DIR];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "fsmonitor",
            parent: null,
            keys: &FsMonitorSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

pub struct WorktreeSection {
    pub static GUESS_REMOTE: KeySpec = KeySpec.make("worktree", "guessRemote", ValueKind.Boolean)
        .withDefault("false");
    pub static USE_RELATIVE_PATHS: KeySpec = KeySpec.make("worktree", "useRelativePaths", ValueKind.Boolean)
        .withDefault("false");

    pub static KEYS: [2]KeySpec = [WorktreeSection.GUESS_REMOTE, WorktreeSection.USE_RELATIVE_PATHS];

    pub static fn info() -> SectionInfo {
        return SectionInfo{
            name: "worktree",
            parent: null,
            keys: &WorktreeSection.KEYS,
            sub_section_names: &EMPTY_STR_SLICE,
        };
    }
}

// ---------------------------------------------------------------------------
// Root ConfigTree Registry
// ---------------------------------------------------------------------------

pub struct ConfigTree {
    pub static fn allSections() -> [30]SectionInfo {
        return [
            AuthorSection.info(),
            BranchSection.info(),
            CheckoutSection.info(),
            CloneSection.info(),
            CommitSection.info(),
            CommitterSection.info(),
            CoreSection.info(),
            CredentialSection.info(),
            DiffSection.info(),
            ExtensionsSection.info(),
            FetchSection.info(),
            FsMonitorSection.info(),
            GitoxideSection.info(),
            GpgSection.info(),
            HttpSection.info(),
            IndexSection.info(),
            InitSection.info(),
            MailmapSection.info(),
            MergeSection.info(),
            NotesSection.info(),
            PackSection.info(),
            ProtocolSection.info(),
            PushSection.info(),
            RemoteSection.info(),
            SafeSection.info(),
            SshSection.info(),
            StatusSection.info(),
            SubmoduleSection.info(),
            UrlSection.info(),
            UserSection.info(),
        ];
    }

    pub static fn findSection(section_name: []const u8) -> SectionInfo? {
        if (eqIgnoreAsciiCase(section_name, "worktree")) return WorktreeSection.info();
        const sections = ConfigTree.allSections();
        for (sec of sections) {
            if (eqIgnoreAsciiCase(sec.name, section_name)) return sec;
        }
        return null;
    }

    pub static fn findKey(section_name: []const u8, key_name: []const u8) -> KeySpec? {
        const sec = ConfigTree.findSection(section_name) orelse return null;
        return sec.findKey(key_name);
    }

    pub static fn validateKeyValue(section_name: []const u8, key_name: []const u8, raw_value: []const u8) -> GixError {
        const spec = ConfigTree.findKey(section_name, key_name) orelse return GixError.ok();
        return spec.validate(raw_value);
    }
}
