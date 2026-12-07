// Tests for citty (npm/citty@0.2.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ArgDef,
    ArgType,
    CommandDef,
    CommandMeta,
    CommandContext,
    SubCommandEntry,
    defineCommand,
    parseArgs,
    runCommand,
    runMain,
    renderUsage,
    camelCase,
    kebabCase,
    snakeCase,
} from "citty";

let last_run_tag: i32 = 0;

fn buildRun(ctx: *const CommandContext): i32 {
    if (ctx.args.getBool("watch") orelse false) {
        last_run_tag = 200;
    } else {
        last_run_tag = 100;
    }
    return 0;
}

test("citty: parseArgs handles flags, aliases, negation, defaults, enum, positionals, case-lookup", () => {
    const alloc = std.testing.allocator;
    const out_aliases: [1][]const u8 = [ "o" ];
    const mode_opts: [2][]const u8 = [ "dev", "prod" ];
    const defs: [5]ArgDef = [
        ArgDef { name: "entry", kind: .Positional, required: true },
        ArgDef { name: "outDir", kind: .String, aliases: out_aliases[0..], default_val: "dist" },
        ArgDef { name: "minify", kind: .Boolean, default_bool: true },
        ArgDef { name: "mode", kind: .Enum, options: mode_opts[0..], default_val: "dev" },
        ArgDef { name: "verbose", kind: .Boolean, default_bool: false },
    ];
    const raw: [6][]const u8 = [ "src/main.cp", "-o", "build", "--no-minify", "--mode=prod", "--verbose" ];

    let parsed = try parseArgs(alloc, raw[0..], defs[0..]);
    defer parsed.deinit();

    expect(std.mem.eql(u8, parsed.getString("entry").?, "src/main.cp")).toBe(true);
    expect(std.mem.eql(u8, parsed.getString("outDir").?, "build")).toBe(true);
    expect(std.mem.eql(u8, parsed.getString("out-dir").?, "build")).toBe(true);
    expect(std.mem.eql(u8, parsed.getString("o").?, "build")).toBe(true);
    expect(parsed.getBool("minify").? == false).toBe(true);
    expect(std.mem.eql(u8, parsed.getString("mode").?, "prod")).toBe(true);
    expect(parsed.getBool("verbose").? == true).toBe(true);

    // Invalid enum value returns error
    const bad_raw: [2][]const u8 = [ "src/main.cp", "--mode=staging" ];
    expect(std.meta.isError(parseArgs(alloc, bad_raw[0..], defs[0..]))).toBe(true);
});

test("citty: subcommand dispatch, --version, --help usage rendering, case helpers", () => {
    const alloc = std.testing.allocator;
    const build_aliases: [1][]const u8 = [ "b" ];
    const build_args: [1]ArgDef = [
        ArgDef { name: "watch", kind: .Boolean, description: "Watch mode", default_bool: false },
    ];
    const build_cmd = defineCommand(CommandDef {
        meta: CommandMeta { name: "build", description: "Build project", aliases: build_aliases[0..] },
        args: build_args[0..],
        run: buildRun,
    });
    const subs: [1]SubCommandEntry = [
        SubCommandEntry { name: "build", cmd: &build_cmd },
    ];
    const root_cmd = defineCommand(CommandDef {
        meta: CommandMeta { name: "mycli", version: "1.2.3", description: "Demo CLI" },
        sub_commands: subs[0..],
    });

    // Subcommand by alias + flag
    last_run_tag = 0;
    const run_args: [2][]const u8 = [ "b", "--watch" ];
    const rc = try runCommand(alloc, &root_cmd, run_args[0..], 0);
    expect(rc == 0).toBe(true);
    expect(last_run_tag == 200).toBe(true);

    // Built-in --version
    const ver_args: [1][]const u8 = [ "--version" ];
    const ver_res = try runMain(alloc, &root_cmd, ver_args[0..]);
    defer if (ver_res.output != null) alloc.free(ver_res.output.?);
    expect(std.mem.eql(u8, ver_res.output.?, "1.2.3")).toBe(true);

    // Built-in --help
    const help_args: [1][]const u8 = [ "--help" ];
    const help_res = try runMain(alloc, &root_cmd, help_args[0..]);
    defer if (help_res.output != null) alloc.free(help_res.output.?);
    expect(std.mem.indexOf(u8, help_res.output.?, "USAGE mycli build") != null).toBe(true);
    expect(std.mem.indexOf(u8, help_res.output.?, "COMMANDS") != null).toBe(true);

    // Case helpers
    const cc = try camelCase(alloc, "out-dir-path");
    defer alloc.free(cc);
    expect(std.mem.eql(u8, cc, "outDirPath")).toBe(true);
    const kc = try kebabCase(alloc, "outDirPath", '-');
    defer alloc.free(kc);
    expect(std.mem.eql(u8, kc, "out-dir-path")).toBe(true);
    const sc = try snakeCase(alloc, "outDirPath");
    defer alloc.free(sc);
    expect(std.mem.eql(u8, sc, "out_dir_path")).toBe(true);
});
