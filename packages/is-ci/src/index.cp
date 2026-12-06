// Source: crates.io/is_ci@1.2.0 (https://github.com/zkat/is_ci, ISC) | Upstream LOC: 76 -> CP LOC: 163 (214.5%)
//
// Super lightweight CI environment checker. Just tells you if you're in CI or
// not without much fuss. 1:1 port of `crates.io/is_ci@1.2.0`.

const std = @import("std");

/// Atomic initialization guard matching Rust's `std::sync::Once`.
let init_done: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

/// Cached CI detection result matching Rust's `AtomicBool`.
let is_ci_cached: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

/// All environment variable names whose mere presence indicates a CI service.
pub const CI_PRESENCE_VARS: [35][:0]const u8 = .{
    "CI_NAME",
    "GITHUB_ACTION",
    "GITLAB_CI",
    "NETLIFY",
    "TRAVIS",
    "CODEBUILD_SRC_DIR",
    "BUILDER_OUTPUT",
    "GITLAB_DEPLOYMENT",
    "NOW_GITHUB_DEPLOYMENT",
    "NOW_BUILDER",
    "BITBUCKET_DEPLOYMENT",
    "GERRIT_PROJECT",
    "SYSTEM_TEAMFOUNDATIONCOLLECTIONURI",
    "BITRISE_IO",
    "BUDDY_WORKSPACE_ID",
    "BUILDKITE",
    "CIRRUS_CI",
    "APPVEYOR",
    "CIRCLECI",
    "SEMAPHORE",
    "DRONE",
    "DSARI",
    "TDDIUM",
    "STRIDER",
    "TASKCLUSTER_ROOT_URL",
    "JENKINS_URL",
    "bamboo.buildKey",
    "GO_PIPELINE_NAME",
    "HUDSON_URL",
    "WERCKER",
    "MAGNUM",
    "NEVERCODE",
    "RENDER",
    "SAIL_CI",
    "SHIPPABLE",
};

/// Suffix of the `NODE` environment variable used by Heroku CI.
pub const HEROKU_NODE_SUFFIX: []const u8 = "//heroku/node/bin/node";

/// Key-value pair used for deterministic offline CI detection testing.
pub struct EnvEntry {
    pub key: []const u8,
    pub value: []const u8,
}

/// Returns true if the current environment is found to probably be a CI
/// environment or service. That's it, that's all it does.
///
/// Deprecated since 1.1.0: use `cached` or `uncached` instead.
pub fn is_ci(): bool {
    return uncached();
}

/// CamelCase alias for `is_ci`.
pub fn isCi(): bool {
    return uncached();
}

/// Returns true if the current environment is found to probably be a CI
/// environment or service, and caches the result for future calls. If you
/// expect the environment to change, use `uncached`.
pub fn cached(): bool {
    if (!init_done.load(.acquire)) {
        const result = uncached();
        is_ci_cached.store(result, .relaxed);
        init_done.store(true, .release);
    }
    return is_ci_cached.load(.relaxed);
}

/// Resets the internal `cached()` state so the next call re-probes the environment.
pub fn resetCache() {
    is_ci_cached.store(false, .relaxed);
    init_done.store(false, .release);
}

/// Returns true if the current environment is found to probably be a CI
/// environment or service. If you expect to call this multiple times without
/// the environment changing, use `cached`.
pub fn uncached(): bool {
    if (ci_val := getEnv("CI")) {
        if (std.mem.eql(u8, ci_val, "true") ||
            std.mem.eql(u8, ci_val, "1") ||
            std.mem.eql(u8, ci_val, "woodpecker"))
        {
            return true;
        }
    }

    if (node_val := getEnv("NODE")) {
        if (std.mem.endsWith(u8, node_val, HEROKU_NODE_SUFFIX)) {
            return true;
        }
    }

    for (name of CI_PRESENCE_VARS) {
        if (check(name)) {
            return true;
        }
    }

    return false;
}

/// Evaluates CI detection against an explicit list of environment entries
/// instead of reading the host process environment.
pub fn uncachedFromEntries(entries: []const EnvEntry): bool {
    for (entry of entries) {
        if (std.mem.eql(u8, entry.key, "CI")) {
            if (std.mem.eql(u8, entry.value, "true") ||
                std.mem.eql(u8, entry.value, "1") ||
                std.mem.eql(u8, entry.value, "woodpecker"))
            {
                return true;
            }
        } else if (std.mem.eql(u8, entry.key, "NODE")) {
            if (std.mem.endsWith(u8, entry.value, HEROKU_NODE_SUFFIX)) {
                return true;
            }
        } else {
            for (name of CI_PRESENCE_VARS) {
                const name_slice: []const u8 = name;
                if (std.mem.eql(u8, entry.key, name_slice)) {
                    return true;
                }
            }
        }
    }
    return false;
}

/// Returns the CLI exit code corresponding to `is_ci`'s `main.rs`:
/// `0` if running in CI, `1` otherwise.
pub fn cliExitCode(): i32 {
    return if (uncached()) 0 else 1;
}

fn getEnv(name: [:0]const u8): ([]const u8)? {
    if (ptr := std.c.getenv(name)) {
        return std.mem.span(ptr);
    }
    return null;
}

fn check(name: [:0]const u8): bool {
    return std.c.getenv(name) != null;
}
