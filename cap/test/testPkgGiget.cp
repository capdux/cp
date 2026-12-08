const std = @import("std");
import {
    parseGitURI,
    ParseGitURIOptions,
    parseGitCloneURI,
    ParseGitCloneOptions,
    githubProvider,
    gitlabProvider,
    bitbucketProvider,
    sourcehutProvider,
    gitProvider,
    httpProvider,
    ProviderOptions,
    resolveProviderSource,
    resolveTemplate,
    DownloadOptions,
    rewriteArchiveEntryPath,
    matchesIgnorePatterns,
    normalizeHeaders,
    freeHeaders,
    HeaderPair,
    sanitizeName,
    cacheDirectory,
    currentShell,
    parseCliArgs,
    isSafeAuthToken,
    isExcludedGitPath,
} from "../../packages/giget/src/index.cp";

fn testParseGitURI(alloc: std.mem.Allocator): !void {
    let uri1 = try parseGitURI(alloc, "unjs/template", ParseGitURIOptions{});
    defer uri1.deinit(alloc);
    try std.testing.expectEqualStrings("unjs/template", uri1.repo);
    try std.testing.expectEqualStrings("/", uri1.subdir);
    try std.testing.expectEqualStrings("main", uri1.ref);

    let uri2 = try parseGitURI(alloc, "unjs/template/sub/dir#dev", ParseGitURIOptions{});
    defer uri2.deinit(alloc);
    try std.testing.expectEqualStrings("unjs/template", uri2.repo);
    try std.testing.expectEqualStrings("/sub/dir", uri2.subdir);
    try std.testing.expectEqualStrings("dev", uri2.ref);

    let uri3 = try parseGitURI(alloc, "group/sub/repo::apps/web#v2", ParseGitURIOptions{ expand_repo: true });
    defer uri3.deinit(alloc);
    try std.testing.expectEqualStrings("group/sub/repo", uri3.repo);
    try std.testing.expectEqualStrings("/apps/web", uri3.subdir);
    try std.testing.expectEqualStrings("v2", uri3.ref);
}

fn testParseGitCloneURI(alloc: std.mem.Allocator): !void {
    let c1 = try parseGitCloneURI(alloc, "gh:unjs/giget/templates#v3:sub", ParseGitCloneOptions{});
    defer c1.deinit(alloc);
    try std.testing.expectEqualStrings("https://github.com/unjs/giget", c1.uri);
    try std.testing.expectEqualStrings("github.com-unjs-giget", c1.name);
    try std.testing.expectEqualStrings("v3", c1.version.?);
    try std.testing.expectEqualStrings("sub", c1.subdir.?);

    let c2 = try parseGitCloneURI(alloc, "git@github.com:unjs/giget.git#main", ParseGitCloneOptions{});
    defer c2.deinit(alloc);
    try std.testing.expectEqualStrings("git@github.com:unjs/giget", c2.uri);
    try std.testing.expectEqualStrings("github.com-unjs-giget", c2.name);
    try std.testing.expectEqualStrings("main", c2.version.?);
}

fn testProvidersAndResolve(alloc: std.mem.Allocator): !void {
    let gh = try githubProvider(alloc, "unjs/nitro/examples#v2", ProviderOptions{ auth: "tok123" });
    defer gh.deinit(alloc);
    try std.testing.expectEqualStrings("unjs-nitro", gh.name);
    try std.testing.expectEqualStrings("v2", gh.version);
    try std.testing.expectEqualStrings("/examples", gh.subdir);
    try std.testing.expectEqualStrings("https://api.github.com/repos/unjs/nitro/tarball/v2", gh.tar);
    try std.testing.expectEqual(@as(usize, 3), gh.headers.items.len);

    let gl = try gitlabProvider(alloc, "org/team/app::pkg#release", ProviderOptions{});
    defer gl.deinit(alloc);
    try std.testing.expectEqualStrings("https://gitlab.com/org/team/app/-/archive/release.tar.gz", gl.tar);
    try std.testing.expectEqualStrings("/pkg", gl.subdir);

    let bb = try bitbucketProvider(alloc, "acme/starter#main", ProviderOptions{});
    defer bb.deinit(alloc);
    try std.testing.expectEqualStrings("https://bitbucket.org/acme/starter/get/main.tar.gz", bb.tar);

    let sh = try sourcehutProvider(alloc, "alice/demo#v1", ProviderOptions{});
    defer sh.deinit(alloc);
    try std.testing.expectEqualStrings("https://git.sr.ht/~alice/demo/archive/v1.tar.gz", sh.tar);

    let rs1 = try resolveProviderSource(alloc, "gh:unjs/giget", "registry");
    defer rs1.deinit(alloc);
    try std.testing.expectEqualStrings("gh", rs1.provider_name);
    try std.testing.expectEqualStrings("unjs/giget", rs1.source);

    let rs2 = try resolveProviderSource(alloc, "github+git:unjs/giget", "registry");
    defer rs2.deinit(alloc);
    try std.testing.expectEqualStrings("git", rs2.provider_name);
    try std.testing.expectEqualStrings("github:unjs/giget", rs2.source);

    let res = try resolveTemplate(alloc, "gh:unjs/giget/templates#main", DownloadOptions{
        cwd: "/tmp/work",
        cache_dir: "/tmp/cache",
        dir: "my-app",
        offline: true,
    });
    defer res.deinit(alloc);
    try std.testing.expectEqualStrings("gh", res.provider_name);
    try std.testing.expectEqualStrings("/tmp/work/my-app", res.dir);
    try std.testing.expect(res.used_offline);
}

fn testArchiveAndCli(alloc: std.mem.Allocator): !void {
    const ignores: [2][]const u8 = [ "*.md", "pnpm-lock.yaml" ];
    const p1 = try rewriteArchiveEntryPath(alloc, "repo-main/templates/src/app.ts", "/templates", &ignores);
    defer if (v := p1) alloc.free(v);
    try std.testing.expectEqualStrings("src/app.ts", p1.?);

    const p2 = try rewriteArchiveEntryPath(alloc, "repo-main/templates/README.md", "/templates", &ignores);
    try std.testing.expect(p2 == null);

    try std.testing.expect(matchesIgnorePatterns("docs/guide.md", &ignores));
    try std.testing.expect(!matchesIgnorePatterns("src/main.cp", &ignores));
    try std.testing.expect(isSafeAuthToken("ghp_valid123"));
    try std.testing.expect(!isSafeAuthToken("bad\ntoken"));
    try std.testing.expect(isExcludedGitPath(".git/config"));
    try std.testing.expect(!isExcludedGitPath("src/git.cp"));

    const raw_hdrs: [3]HeaderPair = [
        HeaderPair{ key: "Authorization", value: "Bearer abc" },
        HeaderPair{ key: "X-Empty", value: "" },
        HeaderPair{ key: "authorization", value: "Bearer xyz" },
    ];
    const norm = try normalizeHeaders(alloc, &raw_hdrs);
    defer freeHeaders(alloc, norm);
    try std.testing.expectEqual(@as(usize, 1), norm.len);
    try std.testing.expectEqualStrings("Bearer xyz", norm[0].value);

    const sn = try sanitizeName(alloc, "unjs/giget@v3");
    defer alloc.free(sn);
    try std.testing.expectEqualStrings("unjs-giget-v3", sn);

    const cd = try cacheDirectory(alloc, "/var/cache", "/home/u");
    defer alloc.free(cd);
    try std.testing.expectEqualStrings("/var/cache/giget", cd);
    try std.testing.expectEqualStrings("cmd.exe", currentShell(null, true));

    const argv: [8][]const u8 = [
        "gh:unjs/template", "out-dir", "--force", "--offline",
        "--auth", "secret", "--ignore", "*.md, pnpm-lock.yaml",
    ];
    let cli = try parseCliArgs(alloc, &argv);
    defer cli.deinit(alloc);
    try std.testing.expectEqualStrings("gh:unjs/template", cli.template);
    try std.testing.expectEqualStrings("out-dir", cli.dir.?);
    try std.testing.expect(cli.force);
    try std.testing.expect(cli.offline);
    try std.testing.expectEqualStrings("secret", cli.auth.?);
    try std.testing.expectEqual(@as(usize, 2), cli.ignore_patterns.items.len);
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testParseGitURI(alloc);
    try testParseGitCloneURI(alloc);
    try testProvidersAndResolve(alloc);
    try testArchiveAndCli(alloc);
}
