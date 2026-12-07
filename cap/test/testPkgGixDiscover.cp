// cap/test/testPkgGixDiscover.cp — Tests for gix-discover package
const std = @import("std");
import { test, expect } from "cap:test";
import { Trust } from "gix-sec";
import {
    DOT_GIT_DIR,
    DiscoverError,
    parseGitdir,
    RepositoryKind,
    repositoryKind,
    withoutDotGitDir,
    isBare,
    isSubmoduleGitDir,
    isValidHeadContent,
    isGit,
    TrustPolicy,
    Options,
    parseCeilingDirs,
    shortenPathWithCwd,
    findCeilingHeight,
    upwards,
    upwardsOpts,
} from "gix-discover";

test("gix-discover parseGitdir and path classification", () => {
    const alloc = std.testing.allocator;

    switch (parseGitdir(alloc, "gitdir: ../.git/modules/sub\n")) {
        .ok => |p| {
            defer alloc.free(p);
            expect(std.mem.eql(u8, p, "../.git/modules/sub")).toBe(true);
        },
        .err => expect(false).toBe(true),
    }

    switch (parseGitdir(alloc, "notgitdir: foo")) {
        .ok => expect(false).toBe(true),
        .err => |e| expect(e == DiscoverError.InvalidGitdirFormat).toBe(true),
    }

    switch (parseGitdir(alloc, "gitdir:    \n")) {
        .ok => expect(false).toBe(true),
        .err => |e| expect(e == DiscoverError.InvalidGitdirFormat).toBe(true),
    }

    expect(repositoryKind("/repo/.git").? == RepositoryKind.Common).toBe(true);
    expect(repositoryKind("/repo/.git/modules/sub").? == RepositoryKind.Submodule).toBe(true);
    expect(repositoryKind("/repo/.git/worktrees/wt1").? == RepositoryKind.LinkedWorktree).toBe(true);
    expect(repositoryKind("/repo/bare.git") == null).toBe(true);

    expect(isSubmoduleGitDir("/repo/.git/modules/sub")).toBe(true);
    expect(isSubmoduleGitDir("/repo/.git")).toBe(false);

    const stripped = withoutDotGitDir(alloc, "/a/b/.git").?;
    defer alloc.free(stripped);
    expect(std.mem.eql(u8, stripped, "/a/b")).toBe(true);

    expect(isValidHeadContent("ref: refs/heads/main\n")).toBe(true);
    expect(isValidHeadContent("1111111111111111111111111111111111111111\n")).toBe(true);
    expect(isValidHeadContent("invalid")).toBe(false);
});

test("gix-discover parseCeilingDirs, shortenPathWithCwd, and findCeilingHeight", () => {
    const alloc = std.testing.allocator;

    let ceils = parseCeilingDirs(alloc, "/tmp:relative/path::/var/tmp");
    defer {
        for (item of ceils.items) alloc.free(item);
        ceils.deinit(alloc);
    }
    expect(ceils.items.len).toBe(2);

    const short = shortenPathWithCwd(alloc, "/a/b/c/.git", "/a/b/c/d/e").?;
    defer alloc.free(short);
    expect(std.mem.eql(u8, short, "../../.git")).toBe(true);

    let cdirs: [1][]const u8 = ["/a/b"];
    const h = findCeilingHeight(alloc, "/a/b/c/d", &cdirs, "/a/b/c/d");
    expect(h != null).toBe(true);
    expect(h.?).toBe(2);
});

test("gix-discover upwards discovers /data/dev/cp repository and respects ceiling_dirs", () => {
    const alloc = std.testing.allocator;

    // Discover from nested directory inside /data/dev/cp
    const res = upwards(alloc, "/data/dev/cp/packages/gix-discover/src");
    switch (res) {
        .ok => |outcome| {
            let out = outcome;
            defer out.deinit(alloc);
            let split = out.path.intoRepositoryAndWorkTreeDirectories(alloc).?;
            defer split.deinit(alloc);
            expect(std.mem.endsWith(u8, split.git_dir, "/.git")).toBe(true);
            expect(split.work_tree != null).toBe(true);
            expect(isBare(alloc, split.git_dir)).toBe(false);

            switch (isGit(alloc, split.git_dir)) {
                .ok => |k| {
                    let km = k;
                    defer km.deinit(alloc);
                    expect(km.isBare()).toBe(false);
                },
                .err => expect(false).toBe(true),
            }
        },
        .err => expect(false).toBe(true),
    }

    // Ceiling dir at /data/dev/cp/packages should prevent finding /data/dev/cp/.git
    let ceil_arr: [1][]const u8 = ["/data/dev/cp/packages"];
    let opts = Options.default();
    opts.ceiling_dirs = &ceil_arr;
    opts.trust = TrustPolicy { assume: Trust.Full };

    const res2 = upwardsOpts(alloc, "/data/dev/cp/packages/gix-discover/src", opts);
    switch (res2) {
        .ok => |outcome| {
            let out = outcome;
            out.deinit(alloc);
            expect(false).toBe(true);
        },
        .err => |e| {
            expect(e == DiscoverError.NoGitRepositoryWithinCeiling).toBe(true);
        },
    }
});
