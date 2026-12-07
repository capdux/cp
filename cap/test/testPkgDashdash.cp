// Tests for dashdash (npm/dashdash@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DashdashError,
    OptionTypeKind,
    OptVal,
    OptionSpec,
    EnvEntry,
    ParserConfig,
    ParseInputs,
    HelpConfig,
    BashCompletionArgs,
    OptionParser,
    createParser,
    synopsisFromOpt,
    bashCompletionSpecFromOptions,
} from "dashdash";

test("dashdash: parse bool, string, number, positiveInteger, arrayOfString, env, defaults", () => {
    const alloc = std.testing.allocator;
    const verbose_names: [2][]const u8 = ["verbose", "v"];
    const file_names: [2][]const u8 = ["file", "f"];
    const count_names: [2][]const u8 = ["count", "c"];
    const rate_names: [1][]const u8 = ["rate"];
    const tag_names: [2][]const u8 = ["tag", "t"];
    const dry_names: [1][]const u8 = ["dry-run"];
    const host_names: [1][]const u8 = ["host"];
    const host_env: [1][]const u8 = ["APP_HOST"];

    const specs: [7]OptionSpec = [
        OptionSpec { names: &verbose_names, opt_type: OptionTypeKind.bool_t, help: "Verbose output." },
        OptionSpec { names: &file_names, opt_type: OptionTypeKind.string_t, help: "Input file path.", help_arg: "FILE" },
        OptionSpec { names: &count_names, opt_type: OptionTypeKind.positive_integer_t, help: "Repeat count." },
        OptionSpec { names: &rate_names, opt_type: OptionTypeKind.number_t, default_val: OptVal.makeNum(1.5) },
        OptionSpec { names: &tag_names, opt_type: OptionTypeKind.array_of_string_t, help: "Tags to attach." },
        OptionSpec { names: &dry_names, opt_type: OptionTypeKind.bool_t },
        OptionSpec { names: &host_names, opt_type: OptionTypeKind.string_t, env: &host_env },
    ];

    let parser = try createParser(alloc, ParserConfig { options: &specs });
    defer parser.deinit(alloc);

    const argv: [10][]const u8 = [
        "-vf", "input.txt",
        "--count=5",
        "--dry-run",
        "-t", "alpha",
        "--tag=beta",
        "--",
        "-positional",
        "extra",
    ];
    const envs: [1]EnvEntry = [EnvEntry { key: "APP_HOST", value: "127.0.0.1" }];

    let opts = try parser.parse(alloc, ParseInputs { argv: &argv, slice: 0, env: &envs });
    defer opts.deinit(alloc);

    expect(opts.getBool("verbose").?).toBe(true);
    expect(std.mem.eql(u8, opts.getString("file").?, "input.txt")).toBe(true);
    expect(opts.getInt("count").?).toBe(5);
    expect(opts.getNumber("rate").?).toBe(1.5);
    expect(opts.getBool("dry_run").?).toBe(true);
    expect(std.mem.eql(u8, opts.getString("host").?, "127.0.0.1")).toBe(true);

    const tags = opts.getStringArray("tag").?;
    expect(tags.len).toBe(2);
    expect(std.mem.eql(u8, tags[0], "alpha")).toBe(true);
    expect(std.mem.eql(u8, tags[1], "beta")).toBe(true);

    expect(opts.args.items.len).toBe(2);
    expect(std.mem.eql(u8, opts.args.items[0], "-positional")).toBe(true);
    expect(std.mem.eql(u8, opts.args.items[1], "extra")).toBe(true);
});

test("dashdash: rejects unknown option and invalid positiveInteger", () => {
    const alloc = std.testing.allocator;
    const n_names: [1][]const u8 = ["num"];
    const specs: [1]OptionSpec = [
        OptionSpec { names: &n_names, opt_type: OptionTypeKind.positive_integer_t },
    ];
    let parser = try OptionParser.init(alloc, ParserConfig { options: &specs });
    defer parser.deinit(alloc);

    const bad_opt: [1][]const u8 = ["--unknown"];
    const r1 = parser.parse(alloc, ParseInputs { argv: &bad_opt });
    expect(r1 == DashdashError.UnknownOption).toBe(true);

    const zero_arg: [2][]const u8 = ["--num", "0"];
    const r2 = parser.parse(alloc, ParseInputs { argv: &zero_arg });
    expect(r2 == DashdashError.InvalidPositiveInteger).toBe(true);
});

test("dashdash: help formatting, synopsisFromOpt, and bashCompletion", () => {
    const alloc = std.testing.allocator;
    const h_names: [2][]const u8 = ["help", "h"];
    const f_names: [2][]const u8 = ["file", "f"];
    const specs: [3]OptionSpec = [
        OptionSpec { group: "General Options" },
        OptionSpec { names: &h_names, opt_type: OptionTypeKind.bool_t, help: "Show help and exit." },
        OptionSpec { names: &f_names, opt_type: OptionTypeKind.string_t, help: "Path to file.", help_arg: "FILE" },
    ];

    let parser = try createParser(alloc, ParserConfig { options: &specs });
    defer parser.deinit(alloc);

    const help_str = try parser.help(alloc, HelpConfig { include_env: false });
    defer alloc.free(help_str);
    expect(std.mem.indexOf(u8, help_str, "General Options:") != null).toBe(true);
    expect(std.mem.indexOf(u8, help_str, "-h, --help") != null).toBe(true);
    expect(std.mem.indexOf(u8, help_str, "-f FILE, --file=FILE") != null).toBe(true);

    const syn = (try synopsisFromOpt(alloc, specs[1])).?;
    defer alloc.free(syn);
    expect(std.mem.eql(u8, syn, "[ --help | -h ]")).toBe(true);

    const spec_str = try bashCompletionSpecFromOptions(alloc, &specs, BashCompletionArgs { name: "mytool" });
    defer alloc.free(spec_str);
    expect(std.mem.indexOf(u8, spec_str, "local cmd_shortopts=\"-f -h\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, spec_str, "local cmd_longopts=\"--file --help\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, spec_str, "--file=string") != null).toBe(true);

    const comp_script = try parser.bashCompletion(alloc, BashCompletionArgs { name: "mytool" });
    defer alloc.free(comp_script);
    expect(std.mem.indexOf(u8, comp_script, "function _mytool_completion") != null).toBe(true);
    expect(std.mem.indexOf(u8, comp_script, "complete -o default -F _mytool_completion mytool") != null).toBe(true);
});
