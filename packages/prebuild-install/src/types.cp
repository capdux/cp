const std = @import("std");

pub enum LogLevel {
    Silent,
    Error,
    Warn,
    Notice,
    Http,
    Timing,
    Info,
    Verbose,
    Silly,
}

pub fn logLevelRank(lvl: LogLevel): u8 {
    return switch (lvl) {
        LogLevel.Silent => 0,
        LogLevel.Error => 1,
        LogLevel.Warn => 2,
        LogLevel.Notice => 3,
        LogLevel.Http => 4,
        LogLevel.Timing => 5,
        LogLevel.Info => 6,
        LogLevel.Verbose => 7,
        LogLevel.Silly => 8,
    };
}

pub fn parseLogLevel(name: []const u8): LogLevel {
    if (std.mem.eql(u8, name, "silent")) return LogLevel.Silent;
    if (std.mem.eql(u8, name, "error")) return LogLevel.Error;
    if (std.mem.eql(u8, name, "warn")) return LogLevel.Warn;
    if (std.mem.eql(u8, name, "notice")) return LogLevel.Notice;
    if (std.mem.eql(u8, name, "http")) return LogLevel.Http;
    if (std.mem.eql(u8, name, "timing")) return LogLevel.Timing;
    if (std.mem.eql(u8, name, "info")) return LogLevel.Info;
    if (std.mem.eql(u8, name, "verbose")) return LogLevel.Verbose;
    if (std.mem.eql(u8, name, "silly")) return LogLevel.Silly;
    return LogLevel.Notice;
}

pub struct Logger {
    pub level: LogLevel = LogLevel.Notice,
    pub message_count: usize = 0,

    pub fn shouldLog(msg_level: LogLevel): bool {
        return logLevelRank(msg_level) <= logLevelRank(_.level);
    }

    pub fn record(*_, msg_level: LogLevel): bool {
        if (!_.shouldLog(msg_level)) return false;
        _.message_count += 1;
        return true;
    }
}

pub struct PackageBinary {
    pub host: ([]const u8)? = null,
    pub remote_path: ([]const u8)? = null,
    pub package_name: ([]const u8)? = null,
    pub module_name: ([]const u8)? = null,
}

pub struct PackageMeta {
    pub name: []const u8,
    pub version: []const u8,
    pub repository: ([]const u8)? = null,
    pub from: ([]const u8)? = null,
    pub binary: PackageBinary? = null,
}

pub struct EnvConfig {
    pub home_dir: []const u8 = "/root",
    pub npm_config_cache: ([]const u8)? = null,
    pub appdata: ([]const u8)? = null,
    pub npm_config_loglevel: ([]const u8)? = null,
    pub npm_config_build_from_source: ([]const u8)? = null,
    pub npm_package_from: ([]const u8)? = null,
    pub npm_package_resolved: ([]const u8)? = null,
    pub host_mirror: ([]const u8)? = null,
    pub local_prebuilds_env: ([]const u8)? = null,
    pub http_proxy: ([]const u8)? = null,
    pub https_proxy: ([]const u8)? = null,
}

pub struct RcConfig {
    pub target: []const u8 = "20.0.0",
    pub runtime: []const u8 = "node",
    pub abi: []const u8 = "115",
    pub node_abi: []const u8 = "115",
    pub arch: []const u8 = "x64",
    pub platform: []const u8 = "linux",
    pub libc: []const u8 = "",
    pub debug: bool = false,
    pub force: bool = false,
    pub verbose: bool = false,
    pub nolocal: bool = false,
    pub build_from_source: bool = false,
    pub path: []const u8 = ".",
    pub proxy: ([]const u8)? = null,
    pub https_proxy: ([]const u8)? = null,
    pub local_prebuilds: []const u8 = "prebuilds",
    pub tag_prefix: []const u8 = "v",
    pub download: ([]const u8)? = null,
    pub token: ([]const u8)? = null,
}

pub struct ProxyTunnel {
    pub tunnel_fn: []const u8,
    pub host: []const u8,
    pub port: u16,
    pub has_auth: bool = false,
}

pub struct RequestOptions {
    pub url: []const u8,
    pub proxy: ProxyTunnel? = null,
    pub user_agent: []const u8 = "simple-get",
    pub accept: ([]const u8)? = null,
    pub auth_token: ([]const u8)? = null,
    pub timeout_ms: u32 = 30000,
}

pub struct ReleaseAsset {
    pub id: u64,
    pub browser_download_url: []const u8,
}

pub struct ReleaseInfo {
    pub tag_name: []const u8,
    pub assets: []const ReleaseAsset,
}

pub enum InstallAction {
    SkipGitOrigin,
    SkipBuildFromSource,
    SkipUnsupportedElectron,
    UseLocalPrebuild,
    UseCachedPrebuild,
    DownloadRemote,
    LookupGithubAsset,
}

pub struct InstallPlan {
    pub action: InstallAction,
    pub target_path: []const u8,
    pub download_url: []const u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.target_path.len > 0) unsafe { allocator.free(_.target_path); }
        if (_.download_url.len > 0) unsafe { allocator.free(_.download_url); }
    }
}
