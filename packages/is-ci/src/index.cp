// Source: crates.io/is_ci@1.2.0 (https://github.com/zkat/is_ci, ISC) | Upstream LOC: 76 -> CP LOC: 73 (96.1%)
const std = @import("std");

let init_done: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);
let is_ci_cached: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

pub const CI_PRESENCE_VARS: [35][:0]const u8 = .{
    "CI_NAME", "GITHUB_ACTION", "GITLAB_CI", "NETLIFY", "TRAVIS",
    "CODEBUILD_SRC_DIR", "BUILDER_OUTPUT", "GITLAB_DEPLOYMENT", "NOW_GITHUB_DEPLOYMENT", "NOW_BUILDER",
    "BITBUCKET_DEPLOYMENT", "GERRIT_PROJECT", "SYSTEM_TEAMFOUNDATIONCOLLECTIONURI", "BITRISE_IO", "BUDDY_WORKSPACE_ID",
    "BUILDKITE", "CIRRUS_CI", "APPVEYOR", "CIRCLECI", "SEMAPHORE",
    "DRONE", "DSARI", "TDDIUM", "STRIDER", "TASKCLUSTER_ROOT_URL",
    "JENKINS_URL", "bamboo.buildKey", "GO_PIPELINE_NAME", "HUDSON_URL", "WERCKER",
    "MAGNUM", "NEVERCODE", "RENDER", "SAIL_CI", "SHIPPABLE",
};

pub const HEROKU_NODE_SUFFIX: []const u8 = "//heroku/node/bin/node";

pub struct EnvEntry {
    pub key: []const u8,
    pub value: []const u8,
}

fn isCiVal(v: []const u8): bool {
    return std.mem.eql(u8, v, "true") || std.mem.eql(u8, v, "1") || std.mem.eql(u8, v, "woodpecker");
}

pub fn is_ci(): bool { return uncached(); }
pub fn isCi(): bool { return uncached(); }

pub fn cached(): bool {
    if (!init_done.load(.acquire)) {
        is_ci_cached.store(uncached(), .monotonic);
        init_done.store(true, .release);
    }
    return is_ci_cached.load(.monotonic);
}

pub fn resetCache() {
    is_ci_cached.store(false, .monotonic);
    init_done.store(false, .release);
}

pub fn uncached(): bool {
    if (ptr := std.c.getenv("CI")) {
        if (isCiVal(std.mem.span(ptr))) return true;
    }
    if (ptr := std.c.getenv("NODE")) {
        if (std.mem.endsWith(u8, std.mem.span(ptr), HEROKU_NODE_SUFFIX)) return true;
    }
    for (name of CI_PRESENCE_VARS) {
        if (std.c.getenv(name) != null) return true;
    }
    return false;
}

pub fn uncachedFromEntries(entries: []const EnvEntry): bool {
    for (e of entries) {
        if (std.mem.eql(u8, e.key, "CI")) {
            if (isCiVal(e.value)) return true;
        } else if (std.mem.eql(u8, e.key, "NODE")) {
            if (std.mem.endsWith(u8, e.value, HEROKU_NODE_SUFFIX)) return true;
        } else {
            for (name of CI_PRESENCE_VARS) {
                const ns: []const u8 = name;
                if (std.mem.eql(u8, e.key, ns)) return true;
            }
        }
    }
    return false;
}

pub fn cliExitCode(): i32 { return if (uncached()) 0 else 1; }
