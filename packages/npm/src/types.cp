// Core types, constants, fixed-capacity string buffers, and package manifest models.
// Ported from npm@12.2.3 (lib/npm.js, lib/base-cmd.js, package.json schemas).
const std = @import("std");

pub const NPM_VERSION: []const u8 = "12.2.3";
pub const NPM_USER_AGENT_PREFIX: []const u8 = "npm/12.2.3";
pub const DEFAULT_REGISTRY: []const u8 = "https://registry.npmjs.org/";
pub const DEFAULT_TAG: []const u8 = "latest";
pub const DEFAULT_ACCESS: []const u8 = "public";
pub const DEFAULT_LOCKFILE_VERSION: u8 = 3;
pub const MAX_PACKAGE_NAME_LEN: usize = 214;
pub const MAX_DEP_ENTRIES: usize = 64;
pub const MAX_SCRIPT_ENTRIES: usize = 48;
pub const MAX_BIN_ENTRIES: usize = 24;
pub const MAX_WORKSPACE_PATTERNS: usize = 24;
pub const MAX_KEYWORDS: usize = 24;
pub const MAX_FILES_ENTRIES: usize = 32;
pub const MAX_ENGINE_ENTRIES: usize = 12;
pub const MAX_OS_CPU_ENTRIES: usize = 12;

// ============================================================================
// Fixed-capacity stack string containers (zero-alloc value semantics)
// ============================================================================

pub struct TinyStr {
    pub buf: [32]u8 = std.mem.zeroes([32]u8),
    pub len: usize = 0,

    pub static fn from(s: []const u8): TinyStr {
        let res = TinyStr{};
        res.set(s);
        return res;
    }

    pub fn set(*_, s: []const u8) {
        const n = if (s.len > _.buf.len) _.buf.len else s.len;
        if (n > 0) @memcpy(_.buf[0..n], s[0..n]);
        _.len = n;
    }

    pub fn append(*_, s: []const u8) {
        if (_.len >= _.buf.len) return;
        const avail = _.buf.len - _.len;
        const n = if (s.len > avail) avail else s.len;
        if (n > 0) {
            @memcpy(_.buf[_.len .. _.len + n], s[0..n]);
            _.len += n;
        }
    }

    pub fn appendByte(*_, ch: u8) {
        if (_.len < _.buf.len) {
            _.buf[_.len] = ch;
            _.len += 1;
        }
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    pub fn slice(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn eql(other: []const u8): bool {
        return std.mem.eql(u8, _.buf[0.._.len], other);
    }

    pub fn startsWith(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.buf[0.._.len], prefix);
    }

    pub fn endsWith(suffix: []const u8): bool {
        return std.mem.endsWith(u8, _.buf[0.._.len], suffix);
    }

    pub fn contains(needle: []const u8): bool {
        return std.mem.indexOf(u8, _.buf[0.._.len], needle) != null;
    }
}

pub struct SmallStr {
    pub buf: [64]u8 = std.mem.zeroes([64]u8),
    pub len: usize = 0,

    pub static fn from(s: []const u8): SmallStr {
        let res = SmallStr{};
        res.set(s);
        return res;
    }

    pub fn set(*_, s: []const u8) {
        const n = if (s.len > _.buf.len) _.buf.len else s.len;
        if (n > 0) @memcpy(_.buf[0..n], s[0..n]);
        _.len = n;
    }

    pub fn append(*_, s: []const u8) {
        if (_.len >= _.buf.len) return;
        const avail = _.buf.len - _.len;
        const n = if (s.len > avail) avail else s.len;
        if (n > 0) {
            @memcpy(_.buf[_.len .. _.len + n], s[0..n]);
            _.len += n;
        }
    }

    pub fn appendByte(*_, ch: u8) {
        if (_.len < _.buf.len) {
            _.buf[_.len] = ch;
            _.len += 1;
        }
    }

    pub fn appendU64(*_, val: u64) {
        let tmp: [32]u8 = undefined;
        const rendered = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return;
        _.append(rendered);
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    pub fn slice(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn eql(other: []const u8): bool {
        return std.mem.eql(u8, _.buf[0.._.len], other);
    }

    pub fn startsWith(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.buf[0.._.len], prefix);
    }

    pub fn endsWith(suffix: []const u8): bool {
        return std.mem.endsWith(u8, _.buf[0.._.len], suffix);
    }

    pub fn contains(needle: []const u8): bool {
        return std.mem.indexOf(u8, _.buf[0.._.len], needle) != null;
    }
}

pub struct MedStr {
    pub buf: [160]u8 = std.mem.zeroes([160]u8),
    pub len: usize = 0,

    pub static fn from(s: []const u8): MedStr {
        let res = MedStr{};
        res.set(s);
        return res;
    }

    pub fn set(*_, s: []const u8) {
        const n = if (s.len > _.buf.len) _.buf.len else s.len;
        if (n > 0) @memcpy(_.buf[0..n], s[0..n]);
        _.len = n;
    }

    pub fn append(*_, s: []const u8) {
        if (_.len >= _.buf.len) return;
        const avail = _.buf.len - _.len;
        const n = if (s.len > avail) avail else s.len;
        if (n > 0) {
            @memcpy(_.buf[_.len .. _.len + n], s[0..n]);
            _.len += n;
        }
    }

    pub fn appendByte(*_, ch: u8) {
        if (_.len < _.buf.len) {
            _.buf[_.len] = ch;
            _.len += 1;
        }
    }

    pub fn appendU64(*_, val: u64) {
        let tmp: [32]u8 = undefined;
        const rendered = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return;
        _.append(rendered);
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    pub fn slice(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn eql(other: []const u8): bool {
        return std.mem.eql(u8, _.buf[0.._.len], other);
    }

    pub fn startsWith(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.buf[0.._.len], prefix);
    }

    pub fn endsWith(suffix: []const u8): bool {
        return std.mem.endsWith(u8, _.buf[0.._.len], suffix);
    }

    pub fn contains(needle: []const u8): bool {
        return std.mem.indexOf(u8, _.buf[0.._.len], needle) != null;
    }
}

pub struct LongStr {
    pub buf: [384]u8 = std.mem.zeroes([384]u8),
    pub len: usize = 0,

    pub static fn from(s: []const u8): LongStr {
        let res = LongStr{};
        res.set(s);
        return res;
    }

    pub fn set(*_, s: []const u8) {
        const n = if (s.len > _.buf.len) _.buf.len else s.len;
        if (n > 0) @memcpy(_.buf[0..n], s[0..n]);
        _.len = n;
    }

    pub fn append(*_, s: []const u8) {
        if (_.len >= _.buf.len) return;
        const avail = _.buf.len - _.len;
        const n = if (s.len > avail) avail else s.len;
        if (n > 0) {
            @memcpy(_.buf[_.len .. _.len + n], s[0..n]);
            _.len += n;
        }
    }

    pub fn appendByte(*_, ch: u8) {
        if (_.len < _.buf.len) {
            _.buf[_.len] = ch;
            _.len += 1;
        }
    }

    pub fn appendU64(*_, val: u64) {
        let tmp: [32]u8 = undefined;
        const rendered = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return;
        _.append(rendered);
    }

    pub fn appendI64(*_, val: i64) {
        let tmp: [32]u8 = undefined;
        const rendered = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return;
        _.append(rendered);
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    pub fn slice(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn eql(other: []const u8): bool {
        return std.mem.eql(u8, _.buf[0.._.len], other);
    }

    pub fn startsWith(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.buf[0.._.len], prefix);
    }

    pub fn endsWith(suffix: []const u8): bool {
        return std.mem.endsWith(u8, _.buf[0.._.len], suffix);
    }

    pub fn contains(needle: []const u8): bool {
        return std.mem.indexOf(u8, _.buf[0.._.len], needle) != null;
    }
}

pub struct PathStr {
    pub buf: [512]u8 = std.mem.zeroes([512]u8),
    pub len: usize = 0,

    pub static fn from(s: []const u8): PathStr {
        let res = PathStr{};
        res.set(s);
        return res;
    }

    pub fn set(*_, s: []const u8) {
        const n = if (s.len > _.buf.len) _.buf.len else s.len;
        if (n > 0) @memcpy(_.buf[0..n], s[0..n]);
        _.len = n;
    }

    pub fn append(*_, s: []const u8) {
        if (_.len >= _.buf.len) return;
        const avail = _.buf.len - _.len;
        const n = if (s.len > avail) avail else s.len;
        if (n > 0) {
            @memcpy(_.buf[_.len .. _.len + n], s[0..n]);
            _.len += n;
        }
    }

    pub fn appendByte(*_, ch: u8) {
        if (_.len < _.buf.len) {
            _.buf[_.len] = ch;
            _.len += 1;
        }
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    pub fn slice(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn eql(other: []const u8): bool {
        return std.mem.eql(u8, _.buf[0.._.len], other);
    }

    pub fn startsWith(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.buf[0.._.len], prefix);
    }

    pub fn endsWith(suffix: []const u8): bool {
        return std.mem.endsWith(u8, _.buf[0.._.len], suffix);
    }

    pub fn contains(needle: []const u8): bool {
        return std.mem.indexOf(u8, _.buf[0.._.len], needle) != null;
    }
}

pub struct HugeStr {
    pub buf: [1536]u8 = std.mem.zeroes([1536]u8),
    pub len: usize = 0,

    pub static fn from(s: []const u8): HugeStr {
        let res = HugeStr{};
        res.set(s);
        return res;
    }

    pub fn set(*_, s: []const u8) {
        const n = if (s.len > _.buf.len) _.buf.len else s.len;
        if (n > 0) @memcpy(_.buf[0..n], s[0..n]);
        _.len = n;
    }

    pub fn append(*_, s: []const u8) {
        if (_.len >= _.buf.len) return;
        const avail = _.buf.len - _.len;
        const n = if (s.len > avail) avail else s.len;
        if (n > 0) {
            @memcpy(_.buf[_.len .. _.len + n], s[0..n]);
            _.len += n;
        }
    }

    pub fn appendByte(*_, ch: u8) {
        if (_.len < _.buf.len) {
            _.buf[_.len] = ch;
            _.len += 1;
        }
    }

    pub fn appendU64(*_, val: u64) {
        let tmp: [32]u8 = undefined;
        const rendered = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return;
        _.append(rendered);
    }

    pub fn appendI64(*_, val: i64) {
        let tmp: [32]u8 = undefined;
        const rendered = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return;
        _.append(rendered);
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    pub fn slice(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn eql(other: []const u8): bool {
        return std.mem.eql(u8, _.buf[0.._.len], other);
    }

    pub fn startsWith(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.buf[0.._.len], prefix);
    }

    pub fn endsWith(suffix: []const u8): bool {
        return std.mem.endsWith(u8, _.buf[0.._.len], suffix);
    }

    pub fn contains(needle: []const u8): bool {
        return std.mem.indexOf(u8, _.buf[0.._.len], needle) != null;
    }
}

// ============================================================================
// Core Enums
// ============================================================================

pub enum LogLevel {
    silent,
    err,
    warn,
    notice,
    http,
    info,
    verbose,
    silly,
}

pub fn parseLogLevel(s: []const u8): LogLevel {
    if (std.mem.eql(u8, s, "silent")) return .silent;
    if (std.mem.eql(u8, s, "error")) return .err;
    if (std.mem.eql(u8, s, "warn")) return .warn;
    if (std.mem.eql(u8, s, "notice")) return .notice;
    if (std.mem.eql(u8, s, "http")) return .http;
    if (std.mem.eql(u8, s, "info")) return .info;
    if (std.mem.eql(u8, s, "verbose")) return .verbose;
    if (std.mem.eql(u8, s, "silly")) return .silly;
    return .notice;
}

pub fn logLevelName(lvl: LogLevel): []const u8 {
    return switch (lvl) {
        .silent => "silent",
        .err => "error",
        .warn => "warn",
        .notice => "notice",
        .http => "http",
        .info => "info",
        .verbose => "verbose",
        .silly => "silly",
    };
}

pub fn logLevelRank(lvl: LogLevel): u8 {
    return switch (lvl) {
        .silent => 0,
        .err => 1,
        .warn => 2,
        .notice => 3,
        .http => 4,
        .info => 5,
        .verbose => 6,
        .silly => 7,
    };
}

pub fn shouldLog(configured: LogLevel, message_level: LogLevel): bool {
    if (configured == .silent) return false;
    return logLevelRank(message_level) <= logLevelRank(configured);
}

pub enum DepType {
    prod,
    dev,
    optional,
    peer,
    peer_optional,
    bundled,
    workspace,
}

pub fn depTypeName(dt: DepType): []const u8 {
    return switch (dt) {
        .prod => "prod",
        .dev => "dev",
        .optional => "optional",
        .peer => "peer",
        .peer_optional => "peerOptional",
        .bundled => "bundled",
        .workspace => "workspace",
    };
}

pub fn depTypeManifestField(dt: DepType): []const u8 {
    return switch (dt) {
        .prod => "dependencies",
        .dev => "devDependencies",
        .optional => "optionalDependencies",
        .peer => "peerDependencies",
        .peer_optional => "peerDependencies",
        .bundled => "bundleDependencies",
        .workspace => "workspaces",
    };
}

pub fn parseDepType(s: []const u8): DepType {
    if (std.mem.eql(u8, s, "dev") or std.mem.eql(u8, s, "devDependencies")) return .dev;
    if (std.mem.eql(u8, s, "optional") or std.mem.eql(u8, s, "optionalDependencies")) return .optional;
    if (std.mem.eql(u8, s, "peer") or std.mem.eql(u8, s, "peerDependencies")) return .peer;
    if (std.mem.eql(u8, s, "peerOptional")) return .peer_optional;
    if (std.mem.eql(u8, s, "bundled") or std.mem.eql(u8, s, "bundleDependencies")) return .bundled;
    if (std.mem.eql(u8, s, "workspace") or std.mem.eql(u8, s, "workspaces")) return .workspace;
    return .prod;
}

pub enum SpecType {
    git,
    tag,
    version,
    range,
    file,
    directory,
    remote,
    alias,
    unknown,
}

pub fn specTypeName(st: SpecType): []const u8 {
    return switch (st) {
        .git => "git",
        .tag => "tag",
        .version => "version",
        .range => "range",
        .file => "file",
        .directory => "directory",
        .remote => "remote",
        .alias => "alias",
        .unknown => "unknown",
    };
}

pub enum Severity {
    info,
    low,
    moderate,
    high,
    critical,
    none,
}

pub fn severityName(sev: Severity): []const u8 {
    return switch (sev) {
        .info => "info",
        .low => "low",
        .moderate => "moderate",
        .high => "high",
        .critical => "critical",
        .none => "none",
    };
}

pub fn parseSeverityName(s: []const u8): Severity {
    if (std.mem.eql(u8, s, "critical")) return .critical;
    if (std.mem.eql(u8, s, "high")) return .high;
    if (std.mem.eql(u8, s, "moderate") or std.mem.eql(u8, s, "medium")) return .moderate;
    if (std.mem.eql(u8, s, "low")) return .low;
    if (std.mem.eql(u8, s, "info")) return .info;
    return .none;
}

pub enum LifecycleStage {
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
    custom,
}

pub fn lifecycleStageName(stage: LifecycleStage): []const u8 {
    return switch (stage) {
        .preinstall => "preinstall",
        .install => "install",
        .postinstall => "postinstall",
        .prepublish => "prepublish",
        .preprepare => "preprepare",
        .prepare => "prepare",
        .postprepare => "postprepare",
        .prepublishOnly => "prepublishOnly",
        .prepack => "prepack",
        .postpack => "postpack",
        .publish => "publish",
        .postpublish => "postpublish",
        .preversion => "preversion",
        .version => "version",
        .postversion => "postversion",
        .pretest => "pretest",
        .test_stage => "test",
        .posttest => "posttest",
        .prestart => "prestart",
        .start => "start",
        .poststart => "poststart",
        .prestop => "prestop",
        .stop => "stop",
        .poststop => "poststop",
        .prerestart => "prerestart",
        .restart => "restart",
        .postrestart => "postrestart",
        .dependencies => "dependencies",
        .custom => "custom",
    };
}

pub fn parseLifecycleStage(s: []const u8): LifecycleStage {
    if (std.mem.eql(u8, s, "preinstall")) return .preinstall;
    if (std.mem.eql(u8, s, "install")) return .install;
    if (std.mem.eql(u8, s, "postinstall")) return .postinstall;
    if (std.mem.eql(u8, s, "prepublish")) return .prepublish;
    if (std.mem.eql(u8, s, "preprepare")) return .preprepare;
    if (std.mem.eql(u8, s, "prepare")) return .prepare;
    if (std.mem.eql(u8, s, "postprepare")) return .postprepare;
    if (std.mem.eql(u8, s, "prepublishOnly")) return .prepublishOnly;
    if (std.mem.eql(u8, s, "prepack")) return .prepack;
    if (std.mem.eql(u8, s, "postpack")) return .postpack;
    if (std.mem.eql(u8, s, "publish")) return .publish;
    if (std.mem.eql(u8, s, "postpublish")) return .postpublish;
    if (std.mem.eql(u8, s, "preversion")) return .preversion;
    if (std.mem.eql(u8, s, "version")) return .version;
    if (std.mem.eql(u8, s, "postversion")) return .postversion;
    if (std.mem.eql(u8, s, "pretest")) return .pretest;
    if (std.mem.eql(u8, s, "test")) return .test_stage;
    if (std.mem.eql(u8, s, "posttest")) return .posttest;
    if (std.mem.eql(u8, s, "prestart")) return .prestart;
    if (std.mem.eql(u8, s, "start")) return .start;
    if (std.mem.eql(u8, s, "poststart")) return .poststart;
    if (std.mem.eql(u8, s, "prestop")) return .prestop;
    if (std.mem.eql(u8, s, "stop")) return .stop;
    if (std.mem.eql(u8, s, "poststop")) return .poststop;
    if (std.mem.eql(u8, s, "prerestart")) return .prerestart;
    if (std.mem.eql(u8, s, "restart")) return .restart;
    if (std.mem.eql(u8, s, "postrestart")) return .postrestart;
    if (std.mem.eql(u8, s, "dependencies")) return .dependencies;
    return .custom;
}

pub enum AccessLevel {
    public_access,
    restricted,
}

pub fn accessLevelName(a: AccessLevel): []const u8 {
    return switch (a) {
        .public_access => "public",
        .restricted => "restricted",
    };
}

pub fn parseAccessLevel(s: []const u8): AccessLevel {
    if (std.mem.eql(u8, s, "restricted")) return .restricted;
    return .public_access;
}

pub enum AllowScriptsMode {
    allow_all,
    ignore_all,
    strict_allowlist,
}

pub fn allowScriptsModeName(m: AllowScriptsMode): []const u8 {
    return switch (m) {
        .allow_all => "all",
        .ignore_all => "none",
        .strict_allowlist => "strict",
    };
}

pub enum OutputFormat {
    human,
    json,
    parseable,
    long_format,
}

// ============================================================================
// Package Manifest Data Models (package.json)
// ============================================================================

pub struct DepEntry {
    pub name: MedStr = MedStr{},
    pub spec: MedStr = MedStr{},
    pub dep_type: DepType = .prod,
    pub optional_peer: bool = false,
}

pub struct ScriptEntry {
    pub name: SmallStr = SmallStr{},
    pub command: LongStr = LongStr{},
}

pub struct BinEntry {
    pub name: SmallStr = SmallStr{},
    pub path: MedStr = MedStr{},
}

pub struct PersonInfo {
    pub name: SmallStr = SmallStr{},
    pub email: MedStr = MedStr{},
    pub url: MedStr = MedStr{},

    pub fn isEmpty(): bool {
        return _.name.isEmpty() and _.email.isEmpty() and _.url.isEmpty();
    }

    pub fn format(out: *LongStr) {
        out.clear();
        if (!_.name.isEmpty()) out.append(_.name.slice());
        if (!_.email.isEmpty()) {
            if (!out.isEmpty()) out.append(" ");
            out.append("<");
            out.append(_.email.slice());
            out.append(">");
        }
        if (!_.url.isEmpty()) {
            if (!out.isEmpty()) out.append(" ");
            out.append("(");
            out.append(_.url.slice());
            out.append(")");
        }
    }
}

pub struct RepositoryInfo {
    pub repo_type: TinyStr = TinyStr{},
    pub url: LongStr = LongStr{},
    pub directory: MedStr = MedStr{},

    pub fn isEmpty(): bool {
        return _.url.isEmpty();
    }
}

pub struct FundingInfo {
    pub funding_type: TinyStr = TinyStr{},
    pub url: LongStr = LongStr{},

    pub fn isEmpty(): bool {
        return _.url.isEmpty();
    }
}

pub struct EngineEntry {
    pub runtime: TinyStr = TinyStr{},
    pub range: SmallStr = SmallStr{},
}

pub struct DistInfo {
    pub shasum: SmallStr = SmallStr{},
    pub tarball: LongStr = LongStr{},
    pub integrity: MedStr = MedStr{},
    pub file_count: u32 = 0,
    pub unpacked_size: u64 = 0,
    pub signature_keyid: SmallStr = SmallStr{},
    pub signature_sig: LongStr = LongStr{},
    pub has_attestations: bool = false,
}

pub struct PublishConfig {
    pub registry: LongStr = LongStr{},
    pub tag: SmallStr = SmallStr{},
    pub access: AccessLevel = .public_access,
    pub provenance: bool = false,
    pub directory: MedStr = MedStr{},
}

pub struct PackageManifest {
    pub name: MedStr = MedStr{},
    pub version: SmallStr = SmallStr{},
    pub description: LongStr = LongStr{},
    pub main: MedStr = MedStr{},
    pub module_type: TinyStr = TinyStr{},
    pub license: SmallStr = SmallStr{},
    pub homepage: LongStr = LongStr{},
    pub bugs_url: LongStr = LongStr{},
    pub bugs_email: MedStr = MedStr{},
    pub author: PersonInfo = PersonInfo{},
    pub repository: RepositoryInfo = RepositoryInfo{},
    pub funding: FundingInfo = FundingInfo{},
    pub publish_config: PublishConfig = PublishConfig{},
    pub dist: DistInfo = DistInfo{},
    pub is_private: bool = false,
    pub deprecated: LongStr = LongStr{},
    pub package_manager: SmallStr = SmallStr{},

    pub deps: [MAX_DEP_ENTRIES]DepEntry = std.mem.zeroes([MAX_DEP_ENTRIES]DepEntry),
    pub dep_count: usize = 0,

    pub scripts: [MAX_SCRIPT_ENTRIES]ScriptEntry = std.mem.zeroes([MAX_SCRIPT_ENTRIES]ScriptEntry),
    pub script_count: usize = 0,

    pub bins: [MAX_BIN_ENTRIES]BinEntry = std.mem.zeroes([MAX_BIN_ENTRIES]BinEntry),
    pub bin_count: usize = 0,

    pub workspaces: [MAX_WORKSPACE_PATTERNS]MedStr = std.mem.zeroes([MAX_WORKSPACE_PATTERNS]MedStr),
    pub workspace_count: usize = 0,

    pub keywords: [MAX_KEYWORDS]SmallStr = std.mem.zeroes([MAX_KEYWORDS]SmallStr),
    pub keyword_count: usize = 0,

    pub files: [MAX_FILES_ENTRIES]MedStr = std.mem.zeroes([MAX_FILES_ENTRIES]MedStr),
    pub file_count: usize = 0,

    pub engines: [MAX_ENGINE_ENTRIES]EngineEntry = std.mem.zeroes([MAX_ENGINE_ENTRIES]EngineEntry),
    pub engine_count: usize = 0,

    pub os_list: [MAX_OS_CPU_ENTRIES]TinyStr = std.mem.zeroes([MAX_OS_CPU_ENTRIES]TinyStr),
    pub os_count: usize = 0,

    pub cpu_list: [MAX_OS_CPU_ENTRIES]TinyStr = std.mem.zeroes([MAX_OS_CPU_ENTRIES]TinyStr),
    pub cpu_count: usize = 0,

    pub static fn init(name: []const u8, ver: []const u8): PackageManifest {
        let m = PackageManifest{};
        m.name.set(name);
        m.version.set(ver);
        return m;
    }

    pub fn addDep(*_, name: []const u8, spec: []const u8, dep_type: DepType): bool {
        let i: usize = 0;
        while (i < _.dep_count) {
            if (_.deps[i].name.eql(name) and _.deps[i].dep_type == dep_type) {
                _.deps[i].spec.set(spec);
                return true;
            }
            i += 1;
        }
        if (_.dep_count >= MAX_DEP_ENTRIES) return false;
        let e = DepEntry{};
        e.name.set(name);
        e.spec.set(spec);
        e.dep_type = dep_type;
        e.optional_peer = (dep_type == .peer_optional);
        _.deps[_.dep_count] = e;
        _.dep_count += 1;
        return true;
    }

    pub fn removeDep(*_, name: []const u8): bool {
        let removed = false;
        let i: usize = 0;
        while (i < _.dep_count) {
            if (_.deps[i].name.eql(name)) {
                let j = i;
                while (j + 1 < _.dep_count) {
                    _.deps[j] = _.deps[j + 1];
                    j += 1;
                }
                _.dep_count -= 1;
                removed = true;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    pub fn findDep(name: []const u8): DepEntry? {
        let i: usize = 0;
        while (i < _.dep_count) {
            if (_.deps[i].name.eql(name)) return _.deps[i];
            i += 1;
        }
        return null;
    }

    pub fn countDepsByType(dep_type: DepType): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.dep_count) {
            if (_.deps[i].dep_type == dep_type) count += 1;
            i += 1;
        }
        return count;
    }

    pub fn addScript(*_, name: []const u8, cmd: []const u8): bool {
        let i: usize = 0;
        while (i < _.script_count) {
            if (_.scripts[i].name.eql(name)) {
                _.scripts[i].command.set(cmd);
                return true;
            }
            i += 1;
        }
        if (_.script_count >= MAX_SCRIPT_ENTRIES) return false;
        let s = ScriptEntry{};
        s.name.set(name);
        s.command.set(cmd);
        _.scripts[_.script_count] = s;
        _.script_count += 1;
        return true;
    }

    pub fn getScript(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.script_count) {
            if (_.scripts[i].name.eql(name)) return _.scripts[i].command.slice();
            i += 1;
        }
        return null;
    }

    pub fn hasScript(name: []const u8): bool {
        return _.getScript(name) != null;
    }

    pub fn addBin(*_, name: []const u8, path: []const u8): bool {
        if (_.bin_count >= MAX_BIN_ENTRIES) return false;
        let b = BinEntry{};
        b.name.set(name);
        b.path.set(path);
        _.bins[_.bin_count] = b;
        _.bin_count += 1;
        return true;
    }

    pub fn addWorkspace(*_, pattern: []const u8): bool {
        if (_.workspace_count >= MAX_WORKSPACE_PATTERNS) return false;
        _.workspaces[_.workspace_count] = MedStr.from(pattern);
        _.workspace_count += 1;
        return true;
    }

    pub fn addKeyword(*_, kw: []const u8): bool {
        if (_.keyword_count >= MAX_KEYWORDS) return false;
        _.keywords[_.keyword_count] = SmallStr.from(kw);
        _.keyword_count += 1;
        return true;
    }

    pub fn addFilePattern(*_, pat: []const u8): bool {
        if (_.file_count >= MAX_FILES_ENTRIES) return false;
        _.files[_.file_count] = MedStr.from(pat);
        _.file_count += 1;
        return true;
    }

    pub fn addEngine(*_, runtime: []const u8, range: []const u8): bool {
        if (_.engine_count >= MAX_ENGINE_ENTRIES) return false;
        let e = EngineEntry{};
        e.runtime.set(runtime);
        e.range.set(range);
        _.engines[_.engine_count] = e;
        _.engine_count += 1;
        return true;
    }

    pub fn addOs(*_, os_name: []const u8): bool {
        if (_.os_count >= MAX_OS_CPU_ENTRIES) return false;
        _.os_list[_.os_count] = TinyStr.from(os_name);
        _.os_count += 1;
        return true;
    }

    pub fn addCpu(*_, cpu_name: []const u8): bool {
        if (_.cpu_count >= MAX_OS_CPU_ENTRIES) return false;
        _.cpu_list[_.cpu_count] = TinyStr.from(cpu_name);
        _.cpu_count += 1;
        return true;
    }

    pub fn pkgid(out: *LongStr) {
        out.clear();
        out.append(_.name.slice());
        if (!_.version.isEmpty()) {
            out.append("@");
            out.append(_.version.slice());
        }
    }

    pub fn hasInstallScripts(): bool {
        return _.hasScript("preinstall") or _.hasScript("install") or _.hasScript("postinstall");
    }

    pub fn isScoped(): bool {
        return _.name.startsWith("@") and _.name.contains("/");
    }

    pub fn scopeName(): []const u8 {
        const s = _.name.slice();
        if (s.len == 0 or s[0] != '@') return "";
        if (slash := std.mem.indexOfScalar(u8, s, '/')) {
            return s[0..slash];
        }
        return "";
    }

    pub fn unscopedName(): []const u8 {
        const s = _.name.slice();
        if (s.len > 0 and s[0] == '@') {
            if (slash := std.mem.indexOfScalar(u8, s, '/')) {
                return s[slash + 1 ..];
            }
        }
        return s;
    }
}

// ============================================================================
// Command Execution Context & Result
// ============================================================================

pub const MAX_CMD_ARGS: usize = 48;

pub struct CommandContext {
    pub command: SmallStr = SmallStr{},
    pub args: [MAX_CMD_ARGS]MedStr = std.mem.zeroes([MAX_CMD_ARGS]MedStr),
    pub arg_count: usize = 0,
    pub prefix: PathStr = PathStr{},
    pub local_prefix: PathStr = PathStr{},
    pub global_prefix: PathStr = PathStr{},
    pub cache_dir: PathStr = PathStr{},
    pub registry: LongStr = LongStr.from(DEFAULT_REGISTRY),
    pub log_level: LogLevel = .notice,
    pub output_format: OutputFormat = .human,
    pub dry_run: bool = false,
    pub force: bool = false,
    pub global_mode: bool = false,
    pub workspaces_enabled: bool = false,
    pub include_workspace_root: bool = false,
    pub ignore_scripts: bool = false,
    pub offline: bool = false,
    pub prefer_offline: bool = false,
    pub package_lock_only: bool = false,
    pub audit_enabled: bool = true,
    pub fund_enabled: bool = true,
    pub save_dev: bool = false,
    pub save_optional: bool = false,
    pub save_peer: bool = false,
    pub save_exact: bool = false,
    pub save_bundle: bool = false,
    pub no_save: bool = false,
    pub otp: TinyStr = TinyStr{},
    pub tag: SmallStr = SmallStr.from(DEFAULT_TAG),
    pub access: AccessLevel = .public_access,
    pub depth: i32 = -1,
    pub allow_scripts_mode: AllowScriptsMode = .allow_all,

    pub static fn init(cmd: []const u8): CommandContext {
        let ctx = CommandContext{};
        ctx.command.set(cmd);
        ctx.prefix.set("/project");
        ctx.local_prefix.set("/project");
        ctx.global_prefix.set("/usr/local");
        ctx.cache_dir.set("/root/.npm");
        return ctx;
    }

    pub fn addArg(*_, arg: []const u8): bool {
        if (_.arg_count >= MAX_CMD_ARGS) return false;
        _.args[_.arg_count] = MedStr.from(arg);
        _.arg_count += 1;
        return true;
    }

    pub fn getArg(idx: usize): []const u8 {
        if (idx >= _.arg_count) return "";
        return _.args[idx].slice();
    }
}

pub struct CommandResult {
    pub exit_code: i32 = 0,
    pub ok: bool = true,
    pub command: SmallStr = SmallStr{},
    pub summary: LongStr = LongStr{},
    pub output: HugeStr = HugeStr{},
    pub error_code: TinyStr = TinyStr{},
    pub error_message: LongStr = LongStr{},
    pub elapsed_ms: u64 = 0,
    pub changed_count: usize = 0,
    pub added_count: usize = 0,
    pub removed_count: usize = 0,
    pub audited_count: usize = 0,
    pub warning_count: usize = 0,

    pub static fn success(cmd: []const u8, summary: []const u8): CommandResult {
        let r = CommandResult{};
        r.exit_code = 0;
        r.ok = true;
        r.command.set(cmd);
        r.summary.set(summary);
        return r;
    }

    pub static fn failure(cmd: []const u8, code: []const u8, msg: []const u8, exit_code: i32): CommandResult {
        let r = CommandResult{};
        r.exit_code = if (exit_code == 0) 1 else exit_code;
        r.ok = false;
        r.command.set(cmd);
        r.error_code.set(code);
        r.error_message.set(msg);
        return r;
    }

    pub fn appendLine(*_, line: []const u8) {
        if (!_.output.isEmpty()) _.output.appendByte('\n');
        _.output.append(line);
    }
}

// ============================================================================
// Common ASCII String Helpers
// ============================================================================

pub fn asciiLower(c: u8): u8 {
    return if (c >= 'A' and c <= 'Z') c + 32 else c;
}

pub fn asciiUpper(c: u8): u8 {
    return if (c >= 'a' and c <= 'z') c - 32 else c;
}

pub fn isAsciiDigit(c: u8): bool {
    return c >= '0' and c <= '9';
}

pub fn isAsciiAlpha(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z');
}

pub fn isAsciiAlnum(c: u8): bool {
    return isAsciiAlpha(c) or isAsciiDigit(c);
}

pub fn isAsciiSpace(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\r' or c == '\n';
}

pub fn trimAscii(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, " \t\r\n");
}

pub fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
        i += 1;
    }
    return true;
}

pub fn startsWithIgnoreCase(s: []const u8, prefix: []const u8): bool {
    if (prefix.len > s.len) return false;
    return eqlIgnoreCase(s[0..prefix.len], prefix);
}

pub fn indexOfIgnoreCase(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (needle.len > haystack.len) return null;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        if (eqlIgnoreCase(haystack[i .. i + needle.len], needle)) return i;
        i += 1;
    }
    return null;
}

pub fn parseU64Simple(s: []const u8, default_val: u64): u64 {
    const t = trimAscii(s);
    if (t.len == 0) return default_val;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < t.len) {
        if (!isAsciiDigit(t[i])) return default_val;
        acc = acc * 10 + @as(u64, t[i] - '0');
        i += 1;
    }
    return acc;
}

pub fn parseI32Simple(s: []const u8, default_val: i32): i32 {
    const t = trimAscii(s);
    if (t.len == 0) return default_val;
    let neg = false;
    let i: usize = 0;
    if (t[0] == '-') {
        neg = true;
        i = 1;
    } else if (t[0] == '+') {
        i = 1;
    }
    if (i >= t.len) return default_val;
    let acc: i64 = 0;
    while (i < t.len) {
        if (!isAsciiDigit(t[i])) return default_val;
        acc = acc * 10 + @as(i64, t[i] - '0');
        i += 1;
    }
    if (neg) acc = -acc;
    return @intCast(acc);
}

pub fn parseBoolSimple(s: []const u8, default_val: bool): bool {
    const t = trimAscii(s);
    if (eqlIgnoreCase(t, "true") or std.mem.eql(u8, t, "1") or eqlIgnoreCase(t, "yes")) return true;
    if (eqlIgnoreCase(t, "false") or std.mem.eql(u8, t, "0") or eqlIgnoreCase(t, "no")) return false;
    return default_val;
}
