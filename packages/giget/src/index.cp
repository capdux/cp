// Source: npm/giget@3.3.1 (https://github.com/unjs/giget, MIT) | Upstream LOC: 602 -> CP LOC: 696 (115.6%)
const std = @import("std");
import { isAlnum } from "cap:ascii";
import { startsWithBytes, endsWithBytes } from "cap:bin";
import {
    DEFAULT_REGISTRY, DEFAULT_GITHUB_API, DEFAULT_GITLAB_URL, DEFAULT_GIT_HOST,
    SPINNER_FRAMES, HeaderPair, ParseGitURIOptions, GitURI, ParseGitCloneOptions,
    GitCloneURI, ProviderOptions, TemplateInfo, lowerAsciiAlloc, normalizeHeaders,
    freeHeaders, sanitizeName, replaceCharAlloc, parseGitURI, parseGitCloneURI,
    githubProvider, gitlabProvider, bitbucketProvider, sourcehutProvider,
    gitProvider, httpProvider, registryUrlFor, isSafeAuthToken, isExcludedGitPath,
} from "./providers.cp";

export {
    DEFAULT_REGISTRY, DEFAULT_GITHUB_API, DEFAULT_GITLAB_URL, DEFAULT_GIT_HOST,
    SPINNER_FRAMES, HeaderPair, ParseGitURIOptions, GitURI, ParseGitCloneOptions,
    GitCloneURI, ProviderOptions, TemplateInfo, lowerAsciiAlloc, normalizeHeaders,
    freeHeaders, sanitizeName, replaceCharAlloc, parseGitURI, parseGitCloneURI,
    githubProvider, gitlabProvider, bitbucketProvider, sourcehutProvider,
    gitProvider, httpProvider, registryUrlFor, isSafeAuthToken, isExcludedGitPath,
} from "./providers.cp";

pub err GigetError {
    UnsupportedProvider,
    InvalidTemplateInfo,
    InvalidAuthToken,
    TarballNotFound,
    DestinationExists,
    DownloadFailed,
    MissingTemplateArg,
}

pub struct ResolvedSource {
    pub provider_name: []u8,
    pub source: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.provider_name); }
        unsafe { allocator.free(_.source); }
    }
}

pub struct DownloadOptions {
    pub provider: ([]const u8)? = null,
    pub registry: ([]const u8)? = null,
    pub disable_registry: bool = false,
    pub cwd: ([]const u8)? = null,
    pub dir: ([]const u8)? = null,
    pub force: bool = false,
    pub force_clean: bool = false,
    pub offline: bool = false,
    pub prefer_offline: bool = false,
    pub auth: ([]const u8)? = null,
    pub cache_dir: ([]const u8)? = null,
    pub ignore: []const []const u8 = &.{},
    pub install: bool = false,
    pub silent: bool = false,
    pub provider_options: ProviderOptions = ProviderOptions{},
}

pub struct DownloadResult {
    pub template: TemplateInfo,
    pub provider_name: []u8,
    pub source: []u8,
    pub dir: []u8,
    pub tar_path: []u8,
    pub used_offline: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.template.deinit(allocator);
        unsafe { allocator.free(_.provider_name); }
        unsafe { allocator.free(_.source); }
        unsafe { allocator.free(_.dir); }
        unsafe { allocator.free(_.tar_path); }
    }
}

pub struct CliArgs {
    pub template: []const u8 = "",
    pub dir: ([]const u8)? = null,
    pub auth: ([]const u8)? = null,
    pub cwd: ([]const u8)? = null,
    pub force: bool = false,
    pub force_clean: bool = false,
    pub offline: bool = false,
    pub prefer_offline: bool = false,
    pub shell: bool = false,
    pub install: bool = false,
    pub verbose: bool = false,
    pub ignore_patterns: std.ArrayList([]const u8) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.ignore_patterns.deinit(allocator);
    }
}

fn isProtoChar(c: u8): bool {
    return isAlnum(c) || c == '_' || c == '+' || c == '-' || c == '.';
}

pub fn resolveProviderSource(allocator: std.mem.Allocator, input: []const u8, default_provider: []const u8): !ResolvedSource {
    let provider_name: []const u8 = default_provider;
    let source: []const u8 = input;
    if (colon_idx := std.mem.indexOfScalar(u8, input, ':')) {
        if (colon_idx > 0) {
            let valid = true;
            let i: usize = 0;
            while (i < colon_idx) : (i += 1) {
                if (!isProtoChar(input[i])) { valid = false; break; }
            }
            if (valid) {
                provider_name = input[0..colon_idx];
                source = input[colon_idx + 1 ..];
                if (std.mem.eql(u8, provider_name, "http") || std.mem.eql(u8, provider_name, "https")) source = input;
            }
        }
    }
    if (endsWithBytes(provider_name, "+git")) {
        const prefix = provider_name[0 .. provider_name.len - 4];
        return ResolvedSource{
            provider_name: try unsafe { allocator.dupe(u8, "git") },
            source: try std.fmt.allocPrint(allocator, "{s}:{s}", .{ prefix, source }),
        };
    }
    return ResolvedSource{ provider_name: try unsafe { allocator.dupe(u8, provider_name) }, source: try unsafe { allocator.dupe(u8, source) } };
}

pub fn cacheDirectory(allocator: std.mem.Allocator, xdg_cache_home: ([]const u8)?, home_dir: ([]const u8)?): ![]u8 {
    if (xdg := xdg_cache_home) {
        if (xdg.len > 0) {
            const p: [2][]const u8 = [ xdg, "giget" ];
            return try std.fs.path.resolve(allocator, &p);
        }
    }
    const p: [2][]const u8 = [ home_dir ?? ".", ".cache/giget" ];
    return try std.fs.path.resolve(allocator, &p);
}

pub fn currentShell(env_shell: ([]const u8)?, is_windows: bool): []const u8 {
    if (sh := env_shell) { if (sh.len > 0) return sh; }
    return if (is_windows) "cmd.exe" else "/bin/bash";
}

pub fn globMatch(pattern: []const u8, text: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;
    while (ti < text.len) {
        if (pi < pattern.len && (pattern[pi] == '?' || pattern[pi] == text[ti])) {
            pi += 1; ti += 1;
        } else if (pi < pattern.len && pattern[pi] == '*') {
            star_pi = pi; star_ti = ti; pi += 1;
        } else if (sp := star_pi) {
            pi = sp + 1; star_ti += 1; ti = star_ti;
        } else return false;
    }
    while (pi < pattern.len && pattern[pi] == '*') : (pi += 1) {}
    return pi == pattern.len;
}

pub fn matchesIgnorePatterns(path: []const u8, patterns: []const []const u8): bool {
    let clean = path;
    while (clean.len > 0 && clean[0] == '/') clean = clean[1..];
    const base = std.fs.path.basename(clean);
    let i: usize = 0;
    while (i < patterns.len) : (i += 1) {
        const pat = patterns[i];
        if (pat.len > 0 && (globMatch(pat, clean) || globMatch(pat, base))) return true;
    }
    return false;
}

pub fn rewriteArchiveEntryPath(allocator: std.mem.Allocator, entry_path: []const u8, subdir: []const u8, ignore: []const []const u8): !([]u8)? {
    const first_slash = std.mem.indexOfScalar(u8, entry_path, '/') ?? return null;
    let rel = entry_path[first_slash + 1 ..];
    if (rel.len == 0) return null;
    let clean_sub = subdir;
    while (clean_sub.len > 0 && clean_sub[0] == '/') clean_sub = clean_sub[1..];
    while (clean_sub.len > 0 && clean_sub[clean_sub.len - 1] == '/') clean_sub = clean_sub[0 .. clean_sub.len - 1];
    if (clean_sub.len > 0) {
        if (rel.len > clean_sub.len && startsWithBytes(rel, clean_sub) && rel[clean_sub.len] == '/') {
            rel = rel[clean_sub.len + 1 ..];
        } else return null;
    }
    if (rel.len == 0 || matchesIgnorePatterns(rel, ignore)) return null;
    return try unsafe { allocator.dupe(u8, rel) };
}

pub fn resolveTemplate(allocator: std.mem.Allocator, input: []const u8, options: DownloadOptions): !DownloadResult {
    if (token := options.auth) { if (!isSafeAuthToken(token)) return error.InvalidAuthToken; }
    const default_prov = options.provider ?? (if (options.disable_registry) "github" else "registry");
    let resolved = try resolveProviderSource(allocator, input, default_prov);
    errdefer resolved.deinit(allocator);
    let prov_opts = options.provider_options;
    if (prov_opts.auth == null) prov_opts.auth = options.auth;
    if (prov_opts.cwd == null) prov_opts.cwd = options.cwd;

    let template: TemplateInfo = undefined;
    if (std.mem.eql(u8, resolved.provider_name, "github") || std.mem.eql(u8, resolved.provider_name, "gh")) {
        template = try githubProvider(allocator, resolved.source, prov_opts);
    } else if (std.mem.eql(u8, resolved.provider_name, "gitlab")) {
        template = try gitlabProvider(allocator, resolved.source, prov_opts);
    } else if (std.mem.eql(u8, resolved.provider_name, "bitbucket")) {
        template = try bitbucketProvider(allocator, resolved.source, prov_opts);
    } else if (std.mem.eql(u8, resolved.provider_name, "sourcehut")) {
        template = try sourcehutProvider(allocator, resolved.source, prov_opts);
    } else if (std.mem.eql(u8, resolved.provider_name, "git")) {
        template = try gitProvider(allocator, resolved.source, prov_opts);
    } else if (std.mem.eql(u8, resolved.provider_name, "http") || std.mem.eql(u8, resolved.provider_name, "https")) {
        template = try httpProvider(allocator, resolved.source, prov_opts);
    } else if (std.mem.eql(u8, resolved.provider_name, "registry")) {
        const reg_url = try registryUrlFor(allocator, options.registry, resolved.source);
        template = TemplateInfo{
            name: try unsafe { allocator.dupe(u8, resolved.source) },
            version: try unsafe { allocator.dupe(u8, "") },
            subdir: try unsafe { allocator.dupe(u8, "") },
            url: try unsafe { allocator.dupe(u8, reg_url) },
            tar: reg_url,
            default_dir: try unsafe { allocator.dupe(u8, resolved.source) },
        };
    } else return error.UnsupportedProvider;
    errdefer template.deinit(allocator);

    const safe_name = try sanitizeName(allocator, template.name);
    unsafe { allocator.free(template.name); }
    template.name = safe_name;
    const safe_dir = try sanitizeName(allocator, if (template.default_dir.len > 0) template.default_dir else template.name);
    unsafe { allocator.free(template.default_dir); }
    template.default_dir = safe_dir;

    const cache_root = if (cd := options.cache_dir) try unsafe { allocator.dupe(u8, cd) } else try cacheDirectory(allocator, null, null);
    defer { unsafe { allocator.free(cache_root); } }
    const ver_file = try std.fmt.allocPrint(allocator, "{s}.tar.gz", .{if (template.version.len > 0) template.version else template.name});
    defer { unsafe { allocator.free(ver_file); } }
    const tp_parts: [4][]const u8 = [ cache_root, resolved.provider_name, template.name, ver_file ];
    const tar_path = try std.fs.path.resolve(allocator, &tp_parts);
    errdefer { unsafe { allocator.free(tar_path); } }
    const ep_parts: [2][]const u8 = [ options.cwd ?? ".", options.dir ?? template.default_dir ];
    return DownloadResult{
        template: template,
        provider_name: resolved.provider_name,
        source: resolved.source,
        dir: try std.fs.path.resolve(allocator, &ep_parts),
        tar_path: tar_path,
        used_offline: options.offline,
    };
}

pub fn parseCliArgs(allocator: std.mem.Allocator, argv: []const []const u8): !CliArgs {
    let out = CliArgs{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    let pos_idx: usize = 0;
    while (i < argv.len) : (i += 1) {
        const arg = argv[i];
        if (std.mem.eql(u8, arg, "--force")) out.force = true
        else if (std.mem.eql(u8, arg, "--forceClean") || std.mem.eql(u8, arg, "--force-clean")) out.force_clean = true
        else if (std.mem.eql(u8, arg, "--offline")) out.offline = true
        else if (std.mem.eql(u8, arg, "--preferOffline") || std.mem.eql(u8, arg, "--prefer-offline")) out.prefer_offline = true
        else if (std.mem.eql(u8, arg, "--shell")) out.shell = true
        else if (std.mem.eql(u8, arg, "--install")) out.install = true
        else if (std.mem.eql(u8, arg, "--verbose")) out.verbose = true
        else if (std.mem.eql(u8, arg, "--auth") && i + 1 < argv.len) { i += 1; out.auth = argv[i]; }
        else if (std.mem.eql(u8, arg, "--cwd") && i + 1 < argv.len) { i += 1; out.cwd = argv[i]; }
        else if (std.mem.eql(u8, arg, "--ignore") && i + 1 < argv.len) {
            i += 1;
            let it = std.mem.splitScalar(u8, argv[i], ',');
            while (raw := it.next()) {
                const trimmed = std.mem.trim(u8, raw, " \t\r\n");
                if (trimmed.len > 0) try out.ignore_patterns.append(allocator, trimmed);
            }
        } else if (!startsWithBytes(arg, "-")) {
            if (pos_idx == 0) out.template = arg else if (pos_idx == 1) out.dir = arg;
            pos_idx += 1;
        }
    }
    if (out.template.len == 0) return error.MissingTemplateArg;
    return out;
}
