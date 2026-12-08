import {
    Jake,
    JakeError,
    TaskContext,
    TaskStatus,
    ArgParser,
    AVAILABLE_OPTS,
    Program,
    JAKE_VERSION,
    splitNamespace,
    joinNamespace,
    resolveNamespaceName,
    parsePrereqName,
    Rule,
    StemRule,
    matchesGlob,
    replaceExtension,
    rebasePaths,
    PackageTask,
    ArchiveFormat,
    PublishTask,
    SemverBump,
    bumpSemverVersion,
    Semver,
    parsePackageJsonVersion,
    updatePackageJsonVersion,
    parseGitStatusPorcelain,
    buildPublishPlan,
    TestTask,
    TestSuiteReport,
    filterTestNames,
    BuildCache,
    BuildManifest,
    computeExecutionPlan,
    hasCycle,
    formatDotGraph,
    formatAsciiTree,
    TaskEventBus,
    TaskEventKind,
    runWithReport,
    expandEnvTemplate,
    EnvPair,
    registerPackageTasks,
    registerCleanTasks,
    checkVersionMismatch,
    scanJakefileDeclarations,
    runJakeCli,
    collectJakeStats,
    generateUuid,
    quoteShellArg,
    normalizePath,
    dirname,
    basename,
    extname,
    mkdirP,
    rmRf,
    fileExists,
    isDirectoryPath,
} from "../../packages/jake/src/index.cp";
const std = @import("std");

let g_last_arg: [64]u8 = undefined;
let g_last_arg_len: usize = 0;

fn noopAction(ctx: *const TaskContext, allocator: std.mem.Allocator): !void {
    * = allocator;
    if (ctx.args.len > 0) {
        const n = if (ctx.args[0].len < 64) ctx.args[0].len else 64;
        @memcpy(g_last_arg[0..n], ctx.args[0][0..n]);
        g_last_arg_len = n;
    }
}

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. ArgParser & Program CLI parsing
    const parser = ArgParser.init(&AVAILABLE_OPTS);
    const argv: [6][]const u8 = ["-f", "CustomJakefile.js", "-q", "NODE_ENV=prod", "build[release,fast]", "test"];
    let parsed = try parser.parse(allocator, &argv);
    defer parsed.deinit(allocator);
    try std.testing.expectEqualStrings("CustomJakefile.js", parsed.getOpt("jakefile").?);
    try std.testing.expect(parsed.hasOpt("quiet"));
    try std.testing.expectEqualStrings("prod", parsed.getEnv("NODE_ENV").?);
    try std.testing.expectEqual(@as(usize, 2), parsed.task_names.items.len);
    try std.testing.expectEqualStrings("build[release,fast]", parsed.task_names.items[0]);

    // 2. Namespaces, Tasks, Prerequisites, Arguments, and Execution Order
    let jake = try Jake.init(allocator);
    defer jake.deinit(allocator);

    const empty_p: [0][]const u8 = [];
    try jake.desc(allocator, "Compile sources");
    * = try jake.task(allocator, "compile", &empty_p, noopAction);

    try jake.beginNamespace(allocator, "db");
    try jake.desc(allocator, "Run database migrations");
    * = try jake.task(allocator, "migrate", &empty_p, noopAction);
    const seed_p: [1][]const u8 = ["migrate"];
    try jake.desc(allocator, "Seed database");
    * = try jake.task(allocator, "seed", &seed_p, noopAction);
    jake.endNamespace(allocator);

    const build_p: [2][]const u8 = ["compile", "db:seed"];
    try jake.desc(allocator, "Full project build");
    * = try jake.task(allocator, "build", &build_p, noopAction);

    // 3. DAG topological plan, parallel waves, cycle check, DOT & ASCII tree
    try std.testing.expect(!try hasCycle(allocator, &jake));
    let plan = try computeExecutionPlan(allocator, &jake, "build");
    defer plan.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 4), plan.totalTasks());
    try std.testing.expectEqualStrings("build", plan.order.items[3]);
    try std.testing.expect(plan.waveCount() >= 2);

    const dot = try formatDotGraph(allocator, &jake);
    defer allocator.free(dot);
    try std.testing.expect(std.mem.indexOf(u8, dot, "\"build\" -> \"compile\"") != null);

    const tree = try formatAsciiTree(allocator, &jake, "build");
    defer allocator.free(tree);
    try std.testing.expect(std.mem.indexOf(u8, tree, "db:seed") != null);

    // Invoke with arguments and verify execution order
    try jake.invoke(allocator, "build[prod]");
    try std.testing.expectEqual(@as(usize, 4), jake.execution_log.items.len);
    try std.testing.expectEqualStrings("prod", g_last_arg[0..g_last_arg_len]);

    // 4. TaskEventBus & Dry-Run BuildReport
    let bus = TaskEventBus.init();
    defer bus.deinit(allocator);
    let report = try runWithReport(&jake, allocator, "build", &bus, true, false);
    defer report.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 4), bus.countByKind(TaskEventKind.Skip));
    try std.testing.expectEqual(@as(usize, 0), report.failedCount());

    // 5. CLI driver (--version, --tasks filter)
    const ver_argv: [1][]const u8 = ["-V"];
    let cli_ver = try runJakeCli(&jake, allocator, &ver_argv, "13.0.0");
    defer cli_ver.deinit(allocator);
    try std.testing.expectEqual(@as(u8, 0), cli_ver.exit_code);
    try std.testing.expectEqualStrings("13.0.3\n", cli_ver.stdout);
    try std.testing.expect(std.mem.indexOf(u8, cli_ver.stderr, "Warning:") != null);

    const list_str = try jake.formatTaskDescriptions(allocator, "db:");
    defer allocator.free(list_str);
    try std.testing.expect(std.mem.indexOf(u8, list_str, "jake db:migrate") != null);

    // 6. Rules, StemRule, Glob, Path Rebasing, DirectoryTask
    let srule = try StemRule.parse(allocator, "build/%.o", "src/%.c");
    defer srule.deinit(allocator);
    const resolved_src = (try srule.resolveSource(allocator, "build/net/http.o")).?;
    defer allocator.free(resolved_src);
    try std.testing.expectEqualStrings("src/net/http.c", resolved_src);
    try std.testing.expect(matchesGlob("src/**/*.cp", "src/a/b.cp"));

    const src_paths: [2][]const u8 = ["src/a.c", "src/sub/b.c"];
    const obj_paths = try rebasePaths(allocator, &src_paths, "src", "build", ".o");
    defer {
        for (p of obj_paths) allocator.free(p);
        allocator.free(obj_paths);
    }
    try std.testing.expectEqualStrings("build/a.o", obj_paths[0]);
    try std.testing.expectEqualStrings("build/sub/b.o", obj_paths[1]);

    // Real filesystem mkdirP / rmRf test in /tmp
    const tmp_dir = "/tmp/jake_cp_test_dir/nested";
    try rmRf("/tmp/jake_cp_test_dir");
    try mkdirP(tmp_dir);
    try std.testing.expect(fileExists(tmp_dir));
    try std.testing.expect(isDirectoryPath(tmp_dir));
    try rmRf("/tmp/jake_cp_test_dir");
    try std.testing.expect(!fileExists("/tmp/jake_cp_test_dir"));

    // 7. PackageTask, PublishTask, Semver, package.json version update, Git status porcelain
    let ptask = try PackageTask.init(allocator, "my-lib", "1.2.3");
    defer ptask.deinit(allocator);
    const arc_name = try ptask.archiveFileName(allocator, ArchiveFormat.TarGz);
    defer allocator.free(arc_name);
    try std.testing.expectEqualStrings("my-lib-1.2.3.tar.gz", arc_name);

    const next_v = try bumpSemverVersion(allocator, "1.2.3", SemverBump.Minor);
    defer allocator.free(next_v);
    try std.testing.expectEqualStrings("1.3.0", next_v);

    const sample_pkg = "{\n  \"name\": \"demo\",\n  \"version\": \"1.2.3\"\n}";
    const old_v = try parsePackageJsonVersion(allocator, sample_pkg);
    defer allocator.free(old_v);
    try std.testing.expectEqualStrings("1.2.3", old_v);
    const updated_pkg = try updatePackageJsonVersion(allocator, sample_pkg, "1.3.0");
    defer allocator.free(updated_pkg);
    try std.testing.expect(std.mem.indexOf(u8, updated_pkg, "\"1.3.0\"") != null);

    const gs_dirty = parseGitStatusPorcelain(" M src/index.cp\n?? temp.txt\n");
    try std.testing.expect(!gs_dirty.clean);
    try std.testing.expectEqual(@as(usize, 1), gs_dirty.modified_count);
    try std.testing.expectEqual(@as(usize, 1), gs_dirty.untracked_count);

    let pub_plan = try buildPublishPlan(allocator, "demo", "1.2.3", SemverBump.Patch, "main", "git", "npm");
    defer pub_plan.deinit(allocator);
    try std.testing.expectEqualStrings("1.2.4", pub_plan.new_version);
    try std.testing.expectEqual(@as(usize, 4), pub_plan.stepCount());

    // 8. TestSuiteReport TAP output, BuildCache, BuildManifest, Env expansion, Jakefile scanner, UUID
    let suite = try TestSuiteReport.init(allocator, "unit");
    defer suite.deinit(allocator);
    try suite.addPass(allocator, "test_add", 1.2);
    try suite.addFail(allocator, "test_sub", 0.5, "expected 2");
    const tap = try suite.formatTap(allocator);
    defer allocator.free(tap);
    try std.testing.expect(std.mem.indexOf(u8, tap, "ok 1 - test_add") != null);
    try std.testing.expect(std.mem.indexOf(u8, tap, "not ok 2 - test_sub") != null);

    let bcache = BuildCache.init();
    defer bcache.deinit(allocator);
    try bcache.recordContent(allocator, "a.cp", "const x = 1;");
    try std.testing.expect(!bcache.isContentChanged("a.cp", "const x = 1;"));
    try std.testing.expect(bcache.isContentChanged("a.cp", "const x = 2;"));

    const envs: [1]EnvPair = [EnvPair{ key: "TARGET", value: "linux-x64" }];
    const expanded = try expandEnvTemplate(allocator, "dist/${TARGET}/app", &envs);
    defer allocator.free(expanded);
    try std.testing.expectEqualStrings("dist/linux-x64/app", expanded);

    const decls = try scanJakefileDeclarations(allocator, "desc('Build app');\ntask('build', [], () => {});\n");
    defer {
        for (i of 0..decls.len) decls[@as(usize, @intCast(i))].deinit(allocator);
        allocator.free(decls);
    }
    try std.testing.expectEqual(@as(usize, 1), decls.len);
    try std.testing.expectEqualStrings("build", decls[0].name);
    try std.testing.expectEqualStrings("Build app", decls[0].description);

    const u = try generateUuid(allocator, 123456789);
    defer allocator.free(u);
    try std.testing.expectEqual(@as(usize, 36), u.len);
    try std.testing.expectEqual(@as(u8, '4'), u[14]);

    const stats = collectJakeStats(&jake);
    try std.testing.expectEqual(@as(usize, 4), stats.total_tasks);
}
