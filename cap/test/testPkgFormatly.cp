const std = @import("std");
import {
    FormatlyError,
    FormatterId,
    RunnerKind,
    PackageAgent,
    CommandSpec,
    ProcessOutput,
    ScriptEntry,
    DirectorySnapshot,
    ProjectSnapshot,
    ResolveOptions,
    FormatlyOptions,
    FORMATTERS,
    matchesConfigFile,
    matchesFormatScript,
    matchesScript,
    stripAnsiVt,
    orderFormatters,
    resolveFormatter,
    resolvePackageCommand,
    formatly,
    format,
    formatFiles,
    cli,
} from "../../packages/formatly/src/index.cp";

fn mockFormatExecutor(
    allocator: std.mem.Allocator,
    spec: CommandSpec,
    cwd: []const u8,
    stdin_text: []const u8,
): FormatlyError!ProcessOutput {
    * = cwd;
    if (stdin_text.len > 0) {
        const out = std.fmt.allocPrint(allocator, "{s}\n", .{stdin_text}) catch return FormatlyError.OutOfMemory;
        return ProcessOutput{ code: 0, stdout: out, owns_stdout: true };
    }
    for (a of spec.args.items) {
        if (std.mem.eql(u8, a, "--reporter=github")) {
            return ProcessOutput{
                code: 1,
                stdout: "::error title=format,file=src/app.ts,line=1::needs format\n",
            };
        }
        if (std.mem.eql(u8, a, "--check")) {
            return ProcessOutput{
                code: 1,
                stderr: "\x1b[31mfrom src/mod.ts:\x1b[0m\n",
            };
        }
        if (std.mem.eql(u8, a, "--list-different")) {
            return ProcessOutput{
                code: 20,
                stdout: "src/a.ts\nsrc/b.ts\n",
            };
        }
    }
    return ProcessOutput{ code: 0 };
}

fn testDetectionAndOrdering(alloc: std.mem.Allocator): !void {
    try std.testing.expectEqual(@as(usize, 5), FORMATTERS.len);
    try std.testing.expect(matchesConfigFile(FormatterId.Biome, "biome.jsonc"));
    try std.testing.expect(matchesConfigFile(FormatterId.Deno, "deno.json"));
    try std.testing.expect(matchesConfigFile(FormatterId.Dprint, ".dprint.json"));
    try std.testing.expect(matchesConfigFile(FormatterId.Oxfmt, "oxfmt.config.mts"));
    try std.testing.expect(matchesConfigFile(FormatterId.Prettier, ".prettierrc.yaml"));
    try std.testing.expect(!matchesConfigFile(FormatterId.Prettier, "biome.json"));

    try std.testing.expect(matchesFormatScript(FormatterId.Biome, "biome check --write ."));
    try std.testing.expect(matchesFormatScript(FormatterId.Deno, "deno fmt src/"));
    try std.testing.expect(matchesScript(FormatterId.Prettier, "prettier --write ."));

    const order_names: [2][]const u8 = [ "prettier", "biome" ];
    const ordered = try orderFormatters(alloc, &order_names);
    defer alloc.free(ordered);
    try std.testing.expectEqualStrings("prettier", ordered[0].name);
    try std.testing.expectEqualStrings("biome", ordered[1].name);

    const bad_order: [1][]const u8 = [ "unknown-fmt" ];
    try std.testing.expectError(FormatlyError.UnknownFormatter, orderFormatters(alloc, &bad_order));

    // Config file priority with order override
    const entries: [2][]const u8 = [ "biome.json", ".prettierrc" ];
    const dirs: [1]DirectorySnapshot = [ DirectorySnapshot{ path: "/repo", entries: &entries } ];
    const snap = ProjectSnapshot{ directories: &dirs };

    const f_default = (try resolveFormatter(alloc, "/repo", ResolveOptions{ snapshot: snap })).?;
    try std.testing.expectEqualStrings("biome", f_default.name);

    const f_ordered = (try resolveFormatter(alloc, "/repo", ResolveOptions{ order: &order_names, snapshot: snap })).?;
    try std.testing.expectEqualStrings("prettier", f_ordered.name);

    // Fallback to package.json scripts and packageKey
    const scripts: [1]ScriptEntry = [ ScriptEntry{ name: "fmt", command: "dprint fmt" } ];
    const snap_script = ProjectSnapshot{ scripts: &scripts };
    const f_script = (try resolveFormatter(alloc, "/repo", ResolveOptions{ snapshot: snap_script })).?;
    try std.testing.expectEqualStrings("dprint", f_script.name);

    const keys: [1][]const u8 = [ "prettier" ];
    const snap_key = ProjectSnapshot{ top_level_keys: &keys };
    const f_key = (try resolveFormatter(alloc, "/repo", ResolveOptions{ snapshot: snap_key })).?;
    try std.testing.expectEqualStrings("prettier", f_key.name);
}

fn testRunFormatFilesAndCli(alloc: std.mem.Allocator): !void {
    const entries: [1][]const u8 = [ "biome.json" ];
    const dirs: [1]DirectorySnapshot = [ DirectorySnapshot{ path: "/app", entries: &entries } ];
    const snap_bun = ProjectSnapshot{ directories: &dirs, agent: PackageAgent.Bun };

    // Dry-run with Bun agent -> bun x @biomejs/biome format ...
    const pats: [1][]const u8 = [ "src/" ];
    let dry = try formatly(alloc, &pats, FormatlyOptions{ cwd: "/app", dry_run: true, snapshot: snap_bun });
    defer dry.deinit(alloc);
    try std.testing.expect(dry.ran);
    try std.testing.expectEqual(RunnerKind.DryRun, dry.runner);
    try std.testing.expectEqualStrings("biome", dry.formatter_name);
    try std.testing.expect(std.mem.startsWith(u8, dry.command_line, "bun x @biomejs/biome format"));

    // format() stdin text formatting
    let txt = try format(alloc, "const x=1;", FormatlyOptions{
        cwd: "/app",
        file_path: "src/index.ts",
        snapshot: snap_bun,
        executor: mockFormatExecutor,
    });
    defer txt.deinit(alloc);
    try std.testing.expect(txt.ran);
    try std.testing.expectEqualStrings("const x=1;\n", txt.formatted);

    // formatFiles() check mode for Biome & Deno & Dprint
    const files: [2][]const u8 = [ "src/app.ts", "src/mod.ts" ];
    let chk_biome = try formatFiles(alloc, &files, FormatlyOptions{
        cwd: "/app",
        check: true,
        formatter: "biome",
        snapshot: snap_bun,
        executor: mockFormatExecutor,
    });
    defer chk_biome.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 1), chk_biome.changed.items.len);
    try std.testing.expectEqualStrings("src/app.ts", chk_biome.changed.items[0]);

    let chk_deno = try formatFiles(alloc, &files, FormatlyOptions{
        cwd: "/app",
        check: true,
        formatter: "deno",
        executor: mockFormatExecutor,
    });
    defer chk_deno.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 1), chk_deno.changed.items.len);
    try std.testing.expectEqualStrings("src/mod.ts", chk_deno.changed.items[0]);

    let chk_dprint = try formatFiles(alloc, &files, FormatlyOptions{
        cwd: "/app",
        check: true,
        formatter: "dprint",
        executor: mockFormatExecutor,
    });
    defer chk_dprint.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 2), chk_dprint.changed.items.len);

    // CLI dry-run and version
    const cli_args: [2][]const u8 = [ "--dry-run", "src/" ];
    let cli_res = try cli(alloc, &cli_args, FormatlyOptions{ cwd: "/app", snapshot: snap_bun });
    defer cli_res.deinit(alloc);
    try std.testing.expectEqual(@as(i32, 0), cli_res.exit_code);
    try std.testing.expect(std.mem.indexOf(u8, cli_res.stdout, "Detected biome.") != null);

    const ver_args: [1][]const u8 = [ "--version" ];
    let ver_res = try cli(alloc, &ver_args, FormatlyOptions{});
    defer ver_res.deinit(alloc);
    try std.testing.expectEqual(@as(i32, 0), ver_res.exit_code);
    try std.testing.expectEqualStrings("0.12.3\n", ver_res.stdout);

    const clean = try stripAnsiVt(alloc, "\x1b[32mok\x1b[0m");
    defer alloc.free(clean);
    try std.testing.expectEqualStrings("ok", clean);

    const bins: [1][]const u8 = [ "biome" ];
    let pkg_spec = try resolvePackageCommand(alloc, FORMATTERS[0], &pats, ProjectSnapshot{
        local_bins: &bins,
    });
    defer pkg_spec.deinit(alloc);
    try std.testing.expectEqualStrings("node_modules/.bin/biome", pkg_spec.command);
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testDetectionAndOrdering(alloc);
    try testRunFormatFilesAndCli(alloc);
}
