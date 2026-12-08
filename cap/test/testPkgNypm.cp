import { mkdir, writeFileSync, remove } from "cap:fs";
import {
    PACKAGE_MANAGERS,
    findPackageManager,
    parsePackageManagerField,
    detectPackageManager,
    DetectOptions,
    installDependenciesCommand,
    InstallCmdOptions,
    addDependencyCommand,
    removeDependencyCommand,
    AddCmdOptions,
    runScriptCommand,
    dlxCommand,
    DlxOptions,
    dedupeCommand,
    isDedupeSupported,
} from "../../packages/nypm/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Registry & packageManager field parsing (including sanitization)
    {
        try std.testing.expectEqual(@as(usize, 8), PACKAGE_MANAGERS.len);
        try std.testing.expect(findPackageManager("pnpm") != null);
        try std.testing.expect(findPackageManager("bun") != null);
        try std.testing.expect(findPackageManager("unknown") == null);

        let pf = try parsePackageManagerField(alloc, "pnpm@9.12.0+sha256.abcdef");
        defer pf.deinit(alloc);
        try std.testing.expectEqualStrings("pnpm", pf.name);
        try std.testing.expectEqualStrings("9.12.0", pf.version.?);
        try std.testing.expectEqualStrings("sha256.abcdef", pf.build_meta.?);
        try std.testing.expect(pf.warning == null);

        let bad = try parsePackageManagerField(alloc, "yarn;rm -rf@4.0.0");
        defer bad.deinit(alloc);
        try std.testing.expectEqualStrings("yarnrmrf", bad.name);
        try std.testing.expect(bad.warning != null);
    }

    // 2. detectPackageManager via package.json, lockfile, parent dirs, and argv1
    {
        const root = "/tmp/test_nypm_proj";
        const sub = "/tmp/test_nypm_proj/packages/app";
        mkdir(root);
        mkdir("/tmp/test_nypm_proj/packages");
        mkdir(sub);
        writeFileSync("/tmp/test_nypm_proj/package.json", "{\"name\":\"demo\",\"packageManager\":\"pnpm@9.5.0\"}");
        defer remove("/tmp/test_nypm_proj/package.json");

        const detected = try detectPackageManager(alloc, sub, DetectOptions{});
        try std.testing.expect(detected != null);
        try std.testing.expectEqualStrings("pnpm", detected.?.name);
        try std.testing.expectEqualStrings("9", detected.?.major_version.?);
        alloc.free(detected.?.name);

        // Lockfile detection when ignoring package.json
        writeFileSync("/tmp/test_nypm_proj/bun.lock", "");
        defer remove("/tmp/test_nypm_proj/bun.lock");
        const by_lock = try detectPackageManager(alloc, sub, DetectOptions{ ignore_package_json: true });
        try std.testing.expect(by_lock != null);
        try std.testing.expectEqualStrings("bun", by_lock.?.name);

        // argv1 fallback
        const by_argv = try detectPackageManager(alloc, "/tmp", DetectOptions{
            include_parent_dirs: false,
            ignore_lock_file: true,
            ignore_package_json: true,
            argv1: "/usr/local/bin/yarn",
        });
        try std.testing.expect(by_argv != null);
        try std.testing.expectEqualStrings("yarn", by_argv.?.name);
    }

    // 3. Command generation: install, add, remove, run, dlx, dedupe
    {
        const c1 = try installDependenciesCommand(alloc, "npm", InstallCmdOptions{ frozen_lock_file: true });
        defer alloc.free(c1);
        try std.testing.expectEqualStrings("npm ci", c1);

        const c2 = try installDependenciesCommand(alloc, "pnpm", InstallCmdOptions{ frozen_lock_file: true, ignore_workspace: true });
        defer alloc.free(c2);
        try std.testing.expectEqualStrings("pnpm install --frozen-lockfile --ignore-workspace", c2);

        const pkgs: [2][]const u8 = ["zod", "ufo"];
        const c3 = try addDependencyCommand(alloc, "pnpm", &pkgs, AddCmdOptions{ dev: true, workspace_pkg: "web" });
        defer alloc.free(c3);
        try std.testing.expectEqualStrings("pnpm add --filter web --save-dev zod ufo", c3);

        const deno_pkgs: [1][]const u8 = ["hono"];
        const c4 = try addDependencyCommand(alloc, "deno", &deno_pkgs, AddCmdOptions{});
        defer alloc.free(c4);
        try std.testing.expectEqualStrings("deno add npm:hono", c4);

        const c5 = try removeDependencyCommand(alloc, "npm", &pkgs, AddCmdOptions{ dev: true });
        defer alloc.free(c5);
        try std.testing.expectEqualStrings("npm uninstall -D zod ufo", c5);

        const script_args: [2][]const u8 = ["--port", "3000"];
        const c6 = try runScriptCommand(alloc, "deno", "dev", &script_args);
        defer alloc.free(c6);
        try std.testing.expectEqualStrings("deno task dev --port 3000", c6);

        const dlx_extra: [1][]const u8 = ["--help"];
        const c7 = try dlxCommand(alloc, "npm", "vite", DlxOptions{ args: &dlx_extra });
        defer alloc.free(c7);
        try std.testing.expectEqualStrings("npm exec vite -- --help", c7);

        const c8 = try dlxCommand(alloc, "bun", "create-app", DlxOptions{ short: true });
        defer alloc.free(c8);
        try std.testing.expectEqualStrings("bunx create-app", c8);

        try std.testing.expect(isDedupeSupported("pnpm"));
        try std.testing.expect(!isDedupeSupported("bun"));
        const c9 = try dedupeCommand(alloc, "yarn", true);
        defer alloc.free(c9);
        try std.testing.expectEqualStrings("yarn install", c9);
    }

    std.debug.print("testPkgNypm: ALL PASSED\n", .{});
}
