import {
    ConcurrentlyOptions,
    KillOthersOn,
    escapeRegExp,
    stripJsonc,
    normalizeCliCommand,
    DateTime,
    DateFormatter,
    PrefixColorSelector,
    applyAnsiColor,
    CommandInfo,
    stripOuterQuotes,
    expandShortcut,
    expandWildcard,
    expandArguments,
    Command,
    CloseEvent,
    CompletionListener,
    Logger,
    LoggerOptions,
    shortenText,
    RestartPolicy,
    routeInput,
    ExecOutcome,
    CommandSpec,
    runConcurrently,
    extractScriptNamesFromJsonc,
    parseCliArgs,
    getSpawnOptions,
} from "../../packages/concurrently/src/index.cp";
const std = @import("std");

fn mockExecutor(cmd_index: usize, command: []const u8, attempt: u32): ExecOutcome {
    if (std.mem.indexOf(u8, command, "flaky") != null && attempt == 0) {
        return ExecOutcome{
            pid: 2000 + @as(i64, @intCast(cmd_index)),
            exit_code: 1,
            stdout: "first attempt failed\n",
            start_ms: 1700000000000,
            end_ms: 1700000000050,
        };
    }
    if (std.mem.indexOf(u8, command, "fail-now") != null) {
        return ExecOutcome{
            pid: 3000 + @as(i64, @intCast(cmd_index)),
            exit_code: 2,
            stdout: "boom\n",
            start_ms: 1700000000000,
            end_ms: 1700000000020,
        };
    }
    return ExecOutcome{
        pid: 1000 + @as(i64, @intCast(cmd_index)),
        exit_code: 0,
        stdout: "hello from child\n",
        start_ms: 1700000000000,
        end_ms: 1700000000120,
    };
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. DateFormatter & DateTime
    {
        const dt = DateTime.fromEpochMillis(1700000000123);
        const fmt = DateFormatter.init("yyyy-MM-dd HH:mm:ss.SSS 'UTC'");
        const s = try fmt.format(alloc, dt);
        defer alloc.free(s);
        try std.testing.expectEqualStrings("2023-11-14 22:13:20.123 UTC", s);
    }

    // 2. PrefixColorSelector (auto cycling, custom colors, repeat last non-auto)
    {
        const custom: [2][]const u8 = .{ "red", "auto" };
        let sel = try PrefixColorSelector.init(alloc, &custom);
        defer sel.deinit(alloc);
        try std.testing.expectEqualStrings("red", try sel.getNextColor(alloc));
        try std.testing.expectEqualStrings("cyan", try sel.getNextColor(alloc));
        try std.testing.expectEqualStrings("magenta", try sel.getNextColor(alloc));

        const fixed: [1][]const u8 = .{"blue.bold"};
        let sel2 = try PrefixColorSelector.init(alloc, &fixed);
        defer sel2.deinit(alloc);
        try std.testing.expectEqualStrings("blue.bold", try sel2.getNextColor(alloc));
        try std.testing.expectEqualStrings("blue.bold", try sel2.getNextColor(alloc));

        const colored = try applyAnsiColor(alloc, "[api]", "bgBlue.bold.white");
        defer alloc.free(colored);
        try std.testing.expectEqualStrings("\x1b[44;1;37m[api]\x1b[0m", colored);
    }

    // 3. Command parsers: shortcut, wildcard with omission, argument placeholders
    {
        let base = try CommandInfo.init(alloc, "npm:watch-*(!*-test) --port {1} {@}", "", "cyan");
        defer base.deinit(alloc);
        let sc = try expandShortcut(alloc, base);
        defer sc.deinit(alloc);
        try std.testing.expect(std.mem.startsWith(u8, sc.command, "npm run watch-*"));

        const scripts: [3][]const u8 = .{ "watch-css", "watch-js", "watch-js-test" };
        const expanded = try expandWildcard(alloc, sc, &scripts);
        defer {
            for (*e of expanded) e.deinit(alloc);
            alloc.free(expanded);
        }
        try std.testing.expectEqual(@as(usize, 2), expanded.len);
        try std.testing.expectEqualStrings("css", expanded[0].name);
        try std.testing.expectEqualStrings("js", expanded[1].name);

        const extra_args: [2][]const u8 = .{ "3000", "hello world" };
        let with_args = try expandArguments(alloc, expanded[0], &extra_args);
        defer with_args.deinit(alloc);
        try std.testing.expectEqualStrings("npm run watch-css --port 3000 3000 'hello world'", with_args.command);
    }

    // 4. JSONC stripping & package.json script extraction
    {
        const pkg_jsonc =
            "{\n" ++
            "  // comment\n" ++
            "  \"scripts\": {\n" ++
            "    \"build\": \"tsc\", /* inline */\n" ++
            "    \"test\": \"vitest\",\n" ++
            "  },\n" ++
            "}\n";
        const names = try extractScriptNamesFromJsonc(alloc, pkg_jsonc, "scripts");
        defer {
            for (n of names) alloc.free(n);
            alloc.free(names);
        }
        try std.testing.expectEqual(@as(usize, 2), names.len);
        try std.testing.expectEqualStrings("build", names[0]);
        try std.testing.expectEqualStrings("test", names[1]);
    }

    // 5. CompletionListener success conditions
    {
        const evs: [2]CloseEvent = .{
            CloseEvent{ command_index: 0, command_name: "api", command_str: "node api", exit_code: 0 },
            CloseEvent{ command_index: 1, command_name: "worker", command_str: "node worker", exit_code: 1 },
        };
        try std.testing.expect(!CompletionListener.init("all").isSuccess(&evs));
        try std.testing.expect(CompletionListener.init("first").isSuccess(&evs));
        try std.testing.expect(!CompletionListener.init("last").isSuccess(&evs));
        try std.testing.expect(CompletionListener.init("command-api").isSuccess(&evs));
        try std.testing.expect(CompletionListener.init("!command-worker").isSuccess(&evs));
        try std.testing.expect(!CompletionListener.init("!command-api").isSuccess(&evs));
    }

    // 6. CLI parser + full runConcurrently (restart, timings, teardown, padding, hide/show)
    {
        const argv: [12][]const u8 = .{
            "-n", "api,flaky",
            "-c", "cyan,magenta",
            "--pad-prefix",
            "--restart-tries", "1",
            "--timings",
            "--teardown", "echo cleanup",
            "echo api",
            "run flaky",
        };
        let cli = try parseCliArgs(alloc, &argv);
        defer cli.deinit(alloc);
        const specs = try cli.buildCommandSpecs(alloc);
        defer alloc.free(specs);

        let res = try runConcurrently(alloc, specs, cli.toOptions(), &.{}, mockExecutor);
        defer res.deinit(alloc);
        try std.testing.expect(res.success);
        try std.testing.expectEqual(@as(usize, 2), res.events.len);
        try std.testing.expectEqual(@as(usize, 1), res.teardown_ran);
        try std.testing.expect(std.mem.indexOf(u8, res.output, "name | duration (ms)") != null);
        try std.testing.expect(std.mem.indexOf(u8, res.output, "Running teardown command") != null);
    }

    // 7. KillOthers on failure & InputHandler routing
    {
        const specs: [2]CommandSpec = .{
            CommandSpec{ command: "fail-now", name: "a" },
            CommandSpec{ command: "echo b", name: "b" },
        };
        let res = try runConcurrently(alloc, &specs, ConcurrentlyOptions{
            kill_others_on: .failure,
            handle_color: false,
        }, &.{}, mockExecutor);
        defer res.deinit(alloc);
        try std.testing.expect(!res.success);
        try std.testing.expect(res.events[0].killed || res.events[1].killed);

        const short = try shortenText(alloc, "abcdefghijklmnop", 10);
        defer alloc.free(short);
        try std.testing.expectEqualStrings("abcd..mnop", short);

        const sp = getSpawnOptions("echo hi", null, false, false);
        try std.testing.expectEqualStrings("-c", sp.shell_flag);
    }

    std.debug.print("testPkgConcurrently: PASS\n", .{});
}
