// built/src/ci.cp — Continuous Integration platform detection (watson/ci-info)
const std = @import("std");

/// Various Continuous Integration platforms whose presence can be detected.
pub enum CIPlatform {
    Travis,
    Circle,
    GitLab,
    AppVeyor,
    Codeship,
    Drone,
    Magnum,
    Semaphore,
    Jenkins,
    Bamboo,
    TFS,
    TeamCity,
    Buildkite,
    Hudson,
    TaskCluster,
    GoCD,
    BitBucket,
    GitHubActions,
    Generic,

    pub fn displayName(): []const u8 {
        return switch (_) {
            .Travis => "Travis CI",
            .Circle => "CircleCI",
            .GitLab => "GitLab",
            .AppVeyor => "AppVeyor",
            .Codeship => "CodeShip",
            .Drone => "Drone",
            .Magnum => "Magnum",
            .Semaphore => "Semaphore",
            .Jenkins => "Jenkins",
            .Bamboo => "Bamboo",
            .TFS => "Team Foundation Server",
            .TeamCity => "TeamCity",
            .Buildkite => "Buildkite",
            .Hudson => "Hudson",
            .TaskCluster => "TaskCluster",
            .GoCD => "GoCD",
            .BitBucket => "BitBucket",
            .GitHubActions => "GitHub Actions",
            .Generic => "Generic CI",
        };
    }

    pub fn variantName(): []const u8 {
        return switch (_) {
            .Travis => "Travis",
            .Circle => "Circle",
            .GitLab => "GitLab",
            .AppVeyor => "AppVeyor",
            .Codeship => "Codeship",
            .Drone => "Drone",
            .Magnum => "Magnum",
            .Semaphore => "Semaphore",
            .Jenkins => "Jenkins",
            .Bamboo => "Bamboo",
            .TFS => "TFS",
            .TeamCity => "TeamCity",
            .Buildkite => "Buildkite",
            .Hudson => "Hudson",
            .TaskCluster => "TaskCluster",
            .GoCD => "GoCD",
            .BitBucket => "BitBucket",
            .GitHubActions => "GitHubActions",
            .Generic => "Generic",
        };
    }

    pub fn isGeneric(): bool {
        return _ == CIPlatform.Generic;
    }
}

pub struct CiEnvMapping {
    env_key: []const u8,
    platform: CIPlatform,
}

pub const CI_ENV_MAPPINGS: [16]CiEnvMapping = [
    CiEnvMapping { env_key: "TRAVIS", platform: CIPlatform.Travis },
    CiEnvMapping { env_key: "CIRCLECI", platform: CIPlatform.Circle },
    CiEnvMapping { env_key: "GITLAB_CI", platform: CIPlatform.GitLab },
    CiEnvMapping { env_key: "APPVEYOR", platform: CIPlatform.AppVeyor },
    CiEnvMapping { env_key: "DRONE", platform: CIPlatform.Drone },
    CiEnvMapping { env_key: "MAGNUM", platform: CIPlatform.Magnum },
    CiEnvMapping { env_key: "SEMAPHORE", platform: CIPlatform.Semaphore },
    CiEnvMapping { env_key: "JENKINS_URL", platform: CIPlatform.Jenkins },
    CiEnvMapping { env_key: "bamboo_planKey", platform: CIPlatform.Bamboo },
    CiEnvMapping { env_key: "TF_BUILD", platform: CIPlatform.TFS },
    CiEnvMapping { env_key: "TEAMCITY_VERSION", platform: CIPlatform.TeamCity },
    CiEnvMapping { env_key: "BUILDKITE", platform: CIPlatform.Buildkite },
    CiEnvMapping { env_key: "HUDSON_URL", platform: CIPlatform.Hudson },
    CiEnvMapping { env_key: "GO_PIPELINE_LABEL", platform: CIPlatform.GoCD },
    CiEnvMapping { env_key: "BITBUCKET_COMMIT", platform: CIPlatform.BitBucket },
    CiEnvMapping { env_key: "GITHUB_ACTIONS", platform: CIPlatform.GitHubActions },
];

pub const GENERIC_CI_KEYS: [3][]const u8 = [
    "CI",
    "CONTINUOUS_INTEGRATION",
    "BUILD_NUMBER",
];

pub struct EnvLookupResult {
    found: bool,
    val: []const u8,
}

pub type EnvLookupFn = *const fn (ctx: *const anyopaque, key: []const u8) EnvLookupResult;

/// Detect CI platform using a caller-supplied environment lookup callback.
pub fn detectCiWithLookup(ctx: *const anyopaque, lookup: EnvLookupFn): CIPlatform? {
    for (entry of CI_ENV_MAPPINGS) {
        if (lookup(ctx, entry.env_key).found) {
            return entry.platform;
        }
    }
    if (lookup(ctx, "TASK_ID").found && lookup(ctx, "RUN_ID").found) {
        return CIPlatform.TaskCluster;
    }
    const ci_res = lookup(ctx, "CI_NAME");
    if (ci_res.found && std.mem.eql(u8, ci_res.val, "codeship")) {
        return CIPlatform.Codeship;
    }
    for (gkey of GENERIC_CI_KEYS) {
        if (lookup(ctx, gkey).found) {
            return CIPlatform.Generic;
        }
    }
    return null;
}

/// Key-value pair slice lookup helper for deterministic CI detection.
pub struct EnvPair {
    key: []const u8,
    val: []const u8,
}

fn sliceLookup(ctx: *const anyopaque, key: []const u8): EnvLookupResult {
    let pairs_ptr: *const []const EnvPair = undefined;
    unsafe {
        pairs_ptr = @ptrCast(@alignCast(ctx));
    }
    const pairs = pairs_ptr.*;
    for (p of pairs) {
        if (std.mem.eql(u8, p.key, key)) {
            return EnvLookupResult { found: true, val: p.val };
        }
    }
    return EnvLookupResult { found: false, val: "" };
}

/// Detect CI platform from an explicit list of environment variable key/value pairs.
pub fn detectCiFromPairs(pairs: []const EnvPair): CIPlatform? {
    let slice_box = pairs;
    unsafe {
        return detectCiWithLookup(@ptrCast(&slice_box), sliceLookup);
    }
}

/// Look up an OS environment variable by name using C `getenv`.
pub fn getOsEnv(key: []const u8): ([]const u8)? {
    if (key.len == 0 || key.len >= 512) return null;
    let buf: [513]u8 = undefined;
    @memcpy(buf[0..key.len], key);
    buf[key.len] = 0;
    let ptr: ([*:0]const u8)? = null;
    unsafe {
        const key_z: [*:0]const u8 = @ptrCast(&buf[0]);
        ptr = std.c.getenv(key_z);
    }
    if (p := ptr) {
        return std.mem.span(p);
    }
    return null;
}

fn osEnvLookup(ctx: *const anyopaque, key: []const u8): EnvLookupResult {
    * = ctx;
    if (v := getOsEnv(key)) {
        return EnvLookupResult { found: true, val: v };
    }
    return EnvLookupResult { found: false, val: "" };
}

/// Detect execution on various Continuous Integration platforms from process environment.
pub fn detectCi(): CIPlatform? {
    let dummy: u8 = 0;
    unsafe {
        return detectCiWithLookup(@ptrCast(&dummy), osEnvLookup);
    }
}
