import { RcConfig, EnvConfig, PackageMeta, ProxyTunnel, RequestOptions, ReleaseInfo, Logger, parseLogLevel, LogLevel } from "./types.cp";
const std = @import("std");

fn parsePort(s: []const u8, default_port: u16): u16 {
    if (s.len == 0) return default_port;
    return std.fmt.parseInt(u16, s, 10) catch default_port;
}

pub fn parseProxyTunnel(target_url: []const u8, proxy_url: []const u8): ProxyTunnel {
    const uri_https = std.mem.startsWith(u8, target_url, "https:");
    const proxy_https = std.mem.startsWith(u8, proxy_url, "https:");
    const tunnel_fn: []const u8 = if (uri_https) (
        if (proxy_https) "httpsOverHttps" else "httpsOverHttp"
    ) else (
        if (proxy_https) "httpOverHttps" else "httpOverHttp"
    );

    let rest = proxy_url;
    if (scheme_end := std.mem.indexOf(u8, rest, "://")) {
        rest = rest[scheme_end + 3..];
    }
    if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
        rest = rest[0..slash];
    }

    let has_auth = false;
    if (at := std.mem.lastIndexOfScalar(u8, rest, '@')) {
        has_auth = at > 0;
        rest = rest[at + 1..];
    }

    const default_port: u16 = if (proxy_https) 443 else 80;
    let host = rest;
    let port = default_port;
    if (colon := std.mem.lastIndexOfScalar(u8, rest, ':')) {
        host = rest[0..colon];
        port = parsePort(rest[colon + 1..], default_port);
    }

    return ProxyTunnel {
        tunnel_fn: tunnel_fn,
        host: host,
        port: port,
        has_auth: has_auth,
    };
}

pub fn applyProxy(url: []const u8, opts: *const RcConfig, logger: *Logger): RequestOptions {
    let req = RequestOptions {
        url: url,
        proxy: null,
        user_agent: "simple-get",
        accept: if (opts.token != null) "application/octet-stream" else null,
        auth_token: opts.token,
        timeout_ms: 30000,
    };
    const proxy_raw = opts.https_proxy orelse opts.proxy;
    if (p := proxy_raw) {
        if (p.len > 0) {
            req.proxy = parseProxyTunnel(url, p);
            * = logger.record(LogLevel.Http);
        }
    }
    return req;
}

pub fn findAssetIdFromReleases(
    allocator: std.mem.Allocator,
    releases: []const ReleaseInfo,
    pkg: *const PackageMeta,
    opts: *const RcConfig,
    download_url: []const u8,
): !u64? {
    const expected_tag = try std.fmt.allocPrint(allocator, "{s}{s}", .{ opts.tag_prefix, pkg.version });
    defer { unsafe { allocator.free(expected_tag); } }

    for (rel of releases) {
        if (std.mem.eql(u8, rel.tag_name, expected_tag)) {
            for (asset of rel.assets) {
                if (std.mem.eql(u8, asset.browser_download_url, download_url)) {
                    return asset.id;
                }
            }
        }
    }
    return null;
}

pub fn resolveRc(pkg: *const PackageMeta, base: RcConfig, env: *const EnvConfig): RcConfig {
    let bfs = base.build_from_source;
    if (env_bfs := env.npm_config_build_from_source) {
        if (std.mem.eql(u8, env_bfs, "true") || std.mem.eql(u8, env_bfs, pkg.name)) {
            bfs = true;
        }
    }
    const libc_val: []const u8 = if (!std.mem.eql(u8, base.platform, "linux") || std.mem.eql(u8, base.libc, "glibc")) "" else base.libc;
    const abi_val: []const u8 = if (std.mem.eql(u8, base.runtime, "napi")) base.target else base.abi;

    return RcConfig {
        target: base.target,
        runtime: base.runtime,
        abi: abi_val,
        node_abi: base.node_abi,
        arch: base.arch,
        platform: base.platform,
        libc: libc_val,
        debug: base.debug,
        force: base.force,
        verbose: base.verbose,
        nolocal: base.nolocal,
        build_from_source: bfs,
        path: base.path,
        proxy: base.proxy orelse env.http_proxy,
        https_proxy: base.https_proxy orelse env.https_proxy,
        local_prebuilds: base.local_prebuilds,
        tag_prefix: base.tag_prefix,
        download: base.download,
        token: base.token,
    };
}

pub fn createLogger(opts: *const RcConfig, env: *const EnvConfig): Logger {
    if (opts.verbose) return Logger { level: LogLevel.Verbose };
    if (lvl := env.npm_config_loglevel) {
        return Logger { level: parseLogLevel(lvl) };
    }
    return Logger { level: LogLevel.Notice };
}
