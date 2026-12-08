// Type definitions for CP

import { isAlnum } from "cap:ascii";
import { startsWithBytes, endsWithBytes } from "cap:bin";
import { DEFAULT_REGISTRY, DEFAULT_GITHUB_API, DEFAULT_GITLAB_URL, DEFAULT_GIT_HOST, SPINNER_FRAMES, HeaderPair, ParseGitURIOptions, GitURI, ParseGitCloneOptions, GitCloneURI, ProviderOptions, TemplateInfo, lowerAsciiAlloc, normalizeHeaders, freeHeaders, sanitizeName, replaceCharAlloc, parseGitURI, parseGitCloneURI, githubProvider, gitlabProvider, bitbucketProvider, sourcehutProvider, gitProvider, httpProvider, registryUrlFor, isSafeAuthToken, isExcludedGitPath } from "./providers.cp";
export error GigetError { UnsupportedProvider, InvalidTemplateInfo, InvalidAuthToken, TarballNotFound, DestinationExists, DownloadFailed, MissingTemplateArg }

export class ResolvedSource {
    provider_name: []u8,
    source: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DownloadOptions {
    provider: (&[]u8)?,
    registry: (&[]u8)?,
    disable_registry: bool,
    cwd: (&[]u8)?,
    dir: (&[]u8)?,
    force: bool,
    force_clean: bool,
    offline: bool,
    prefer_offline: bool,
    auth: (&[]u8)?,
    cache_dir: (&[]u8)?,
    ignore: &[]&[]u8,
    install: bool,
    silent: bool,
    provider_options: ProviderOptions,
}

export class DownloadResult {
    template: TemplateInfo,
    provider_name: []u8,
    source: []u8,
    dir: []u8,
    tar_path: []u8,
    used_offline: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CliArgs {
    template: &[]u8,
    dir: (&[]u8)?,
    auth: (&[]u8)?,
    cwd: (&[]u8)?,
    force: bool,
    force_clean: bool,
    offline: bool,
    prefer_offline: bool,
    shell: bool,
    install: bool,
    verbose: bool,
    ignore_patterns: std.ArrayList([]const u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn isProtoChar(c: u8): bool;
export fn resolveProviderSource(allocator: std.mem.Allocator, input: &[]u8, default_provider: &[]u8): !ResolvedSource;
export fn cacheDirectory(allocator: std.mem.Allocator, xdg_cache_home: (&[]u8)?, home_dir: (&[]u8)?): ![]u8;
export fn currentShell(env_shell: (&[]u8)?, is_windows: bool): &[]u8;
export fn globMatch(pattern: &[]u8, text: &[]u8): bool;
export fn matchesIgnorePatterns(path: &[]u8, patterns: &[]&[]u8): bool;
export fn rewriteArchiveEntryPath(allocator: std.mem.Allocator, entry_path: &[]u8, subdir: &[]u8, ignore: &[]&[]u8): !([]u8)?;
export fn resolveTemplate(allocator: std.mem.Allocator, input: &[]u8, options: DownloadOptions): !DownloadResult;
export fn parseCliArgs(allocator: std.mem.Allocator, argv: &[]&[]u8): !CliArgs;
