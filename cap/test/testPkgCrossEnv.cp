// Tests for cross-env (npm/cross-env@10.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    CrossEnvOptions,
    replaceListDelimiters,
    resolveEnvVars,
    varValueConvert,
    commandConvert,
    parseCommand,
    normalizeExitCode,
    buildCrossEnv,
} from "cross-env";

test("cross-env: parseCommand extracts env setters, quotes & command args", () => {
    const alloc = std.testing.allocator;
    const args: [7][]const u8 = [
        "NODE_ENV=production",
        "GREETING='hello world'",
        "QUOTED=\"foo bar\"",
        "echo",
        "\\$FOO",
        "it\\'s",
        "plain",
    ];
    let parsed = try parseCommand(alloc, &args);
    defer parsed.deinit(alloc);

    expect(parsed.env_setters.len).toBe(3);
    expect(std.mem.eql(u8, parsed.env_setters[0].key, "NODE_ENV")).toBe(true);
    expect(std.mem.eql(u8, parsed.env_setters[0].value, "production")).toBe(true);
    expect(std.mem.eql(u8, parsed.env_setters[1].value, "hello world")).toBe(true);
    expect(std.mem.eql(u8, parsed.env_setters[2].value, "foo bar")).toBe(true);
    expect(std.mem.eql(u8, parsed.command.?, "echo")).toBe(true);
    expect(parsed.command_args.len).toBe(3);
    expect(std.mem.eql(u8, parsed.command_args[0], "$FOO")).toBe(true);
    expect(std.mem.eql(u8, parsed.command_args[1], "it's")).toBe(true);
});

test("cross-env: replaceListDelimiters & resolveEnvVars", () => {
    const alloc = std.testing.allocator;
    let env = std.StringHashMap([]const u8).init(alloc);
    defer env.deinit();
    try env.put("NODE_ENV", "development");
    try env.put("PORT", "3000");

    const win_path = try replaceListDelimiters(alloc, "/usr/bin:/usr/local/bin:.", "PATH", true);
    defer alloc.free(win_path);
    expect(std.mem.eql(u8, win_path, "/usr/bin;/usr/local/bin;.")).toBe(true);

    const escaped = try replaceListDelimiters(alloc, "a\\:b:c", "PATH", true);
    defer alloc.free(escaped);
    expect(std.mem.eql(u8, escaped, "a:b;c")).toBe(true);

    const expanded = try resolveEnvVars(alloc, "mode=$NODE_ENV:${PORT}:\\$NODE_ENV", &env);
    defer alloc.free(expanded);
    expect(std.mem.eql(u8, expanded, "mode=development:3000:$NODE_ENV")).toBe(true);

    const conv = try varValueConvert(alloc, "$NODE_ENV:/opt", "PATH", &env, true);
    defer alloc.free(conv);
    expect(std.mem.eql(u8, conv, "development;/opt")).toBe(true);
});

test("cross-env: commandConvert Windows & buildCrossEnv end-to-end", () => {
    const alloc = std.testing.allocator;
    let base_env = std.StringHashMap([]const u8).init(alloc);
    defer base_env.deinit();
    try base_env.put("EXISTING", "ok");

    const win_cmd = try commandConvert(alloc, "./run.bat", &base_env, true, true);
    defer alloc.free(win_cmd);
    expect(std.mem.eql(u8, win_cmd, "run.bat")).toBe(true);

    const win_arg = try commandConvert(alloc, "$EXISTING ${MISSING:-fallback} $MISSING", &base_env, false, true);
    defer alloc.free(win_arg);
    expect(std.mem.eql(u8, win_arg, "%EXISTING% fallback ")).toBe(true);

    const args: [5][]const u8 = [ "FOO=$EXISTING", "BAR=baz", "node", "$FOO", "${UNSET:-def}" ];
    let plan = try buildCrossEnv(alloc, &args, &base_env, CrossEnvOptions { is_windows: true });
    defer plan.deinit(alloc);

    expect(std.mem.eql(u8, plan.env.get("FOO").?, "ok")).toBe(true);
    expect(std.mem.eql(u8, plan.env.get("BAR").?, "baz")).toBe(true);
    expect(std.mem.eql(u8, plan.command.?, "node")).toBe(true);
    expect(std.mem.eql(u8, plan.command_args[0], "%FOO%")).toBe(true);
    expect(std.mem.eql(u8, plan.command_args[1], "def")).toBe(true);

    expect(normalizeExitCode(0, null)).toBe(0);
    expect(normalizeExitCode(null, "SIGINT")).toBe(0);
    expect(normalizeExitCode(null, "SIGTERM")).toBe(1);
});
