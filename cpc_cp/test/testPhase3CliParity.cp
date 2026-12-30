// cpc_cp/test/testPhase3CliParity.cp
// Phase 3 CLI Full-Parity Test Suite (`cli_ext.cp`, `lsp.cp`, `mcp.cp`, `migrate/mod.cp`):
//   1. Arg parsing parity for `migrate`/`from` (`--ts`/`-ts`/`--js`/`-js`/`--rs`/`-rs`,
//      `-o`, `--verify`, `--in-place`, `--dry-run`, `--registry`, `--npm`, `--crate`),
//      `lsp --help`/`--stdio`, `mcp --help`/`--stdio`
//   2. Live `cmdMigrate` E2E on mini temp TS & Rust files in `/data/dev/cp/temp/cpc_cp_cli_ext_test/`
//      (including `--dry-run`, `--verify`, `--in-place`, and `--registry` deduplication)
//   3. Single-frame JSON-RPC 2.0 round-trip through `lsp.cp` and `mcp.cp`
// Verified with `std.heap.DebugAllocator(.{})` for exact 0-byte memory leaks!

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { exists, mkdir, writeFileSync } from "cap:fs";
import { StringList, isFilePath, joinPaths, readFileOwned } from "../src/resolver.cp";
import {
    SimpleCliAction,
    MigrateCliMode,
    parseLspArgs,
    parseMcpArgs,
    parseMigrateArgs,
    resolveMigrateOutDir,
    cmdLsp,
    cmdMcp,
    cmdMigrate,
    printExtendedHelp
} from "../src/cli_ext.cp";
import {
    frameLspMessage,
    parseFramedLspMessage,
    LspServer
} from "../src/lsp.cp";
import { handleMcpRequestLine } from "../src/mcp.cp";

const BASE_DIR: []const u8 = "/data/dev/cp/temp/cpc_cp_cli_ext_test";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn assertEqU8(actual: u8, expected: u8, label: []const u8) {
    if (actual != expected) {
        std.debug.print("ASSERT U8 FAILED ({s}): expected {d}, got {d}\n", .{ label, expected, actual });
        std.process.exit(1);
    }
}

fn assertEqUsize(actual: usize, expected: usize, label: []const u8) {
    if (actual != expected) {
        std.debug.print("ASSERT USIZE FAILED ({s}): expected {d}, got {d}\n", .{ label, expected, actual });
        std.process.exit(1);
    }
}

fn assertEqStr(actual: []const u8, expected: []const u8, label: []const u8) {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT STR FAILED ({s}): expected \"{s}\", got \"{s}\"\n", .{ label, expected, actual });
        std.process.exit(1);
    }
}

fn assertContains(haystack: []const u8, needle: []const u8, label: []const u8) {
    if (std.mem.indexOf(u8, haystack, needle) == null) {
        std.debug.print("ASSERT CONTAINS FAILED ({s}): missing \"{s}\"\n--- ACTUAL ---\n{s}\n", .{ label, needle, haystack });
        std.process.exit(1);
    }
}

fn ensureDir(path: []const u8) {
    if (!exists(path)) mkdir(path);
}

fn cleanupTree(path: []const u8) {
    const io = std.Io.Threaded.global_single_threaded.io();
    std.Io.Dir.deleteTree(.cwd(), io, path) catch {};
}

// ============================================================================
// 1. CLI Argument Parsing Parity (`lsp`, `mcp`, `migrate` / `from`)
// ============================================================================

fn testArgParsing(alloc: std.mem.Allocator): RaiiColError!void {
    // 1a. LSP & MCP arg parsing + live `--help` / `--version` dispatch
    const help_args: [1]([]const u8) = ["--help"];
    const stdio_args: [1]([]const u8) = ["--stdio"];
    const bad_args: [1]([]const u8) = ["--bogus-flag"];

    const lsp_h = parseLspArgs(alloc, &help_args)?;
    assertTrue(lsp_h.action == SimpleCliAction.Help, "lsp --help");
    const lsp_s = parseLspArgs(alloc, &stdio_args)?;
    assertTrue(lsp_s.action == SimpleCliAction.Run && lsp_s.stdio, "lsp --stdio");
    const lsp_b = parseLspArgs(alloc, &bad_args)?;
    assertTrue(lsp_b.action == SimpleCliAction.Error, "lsp unknown flag");

    const mcp_h = parseMcpArgs(alloc, &help_args)?;
    assertTrue(mcp_h.action == SimpleCliAction.Help, "mcp --help");
    const mcp_s = parseMcpArgs(alloc, &stdio_args)?;
    assertTrue(mcp_s.action == SimpleCliAction.Run && mcp_s.stdio, "mcp --stdio");
    const mcp_b = parseMcpArgs(alloc, &bad_args)?;
    assertTrue(mcp_b.action == SimpleCliAction.Error, "mcp unknown flag");

    assertEqU8(cmdLsp(alloc, &help_args)?, 0, "cmdLsp --help rc");
    assertEqU8(cmdMcp(alloc, &help_args)?, 0, "cmdMcp --help rc");
    assertEqU8(cmdMigrate(alloc, &help_args)?, 0, "cmdMigrate --help rc");
    assertEqU8(cmdLsp(alloc, &bad_args)?, 2, "cmdLsp bad flag rc");
    assertEqU8(cmdMcp(alloc, &bad_args)?, 2, "cmdMcp bad flag rc");
    printExtendedHelp();

    // 1b. Migrate TS full flag set (`--ts`, `-o`, `--verify`, `--no-deps`, `--max-depth`, `--registry`, `--dry-run`)
    const ts_args: [11]([]const u8) = [
        "--ts", "-o", "/tmp/out_ts", "--verify", "--no-deps",
        "--max-depth", "2", "--registry", "/tmp/reg.json", "--dry-run", "/tmp/src_ts",
    ];
    const p_ts = parseMigrateArgs(alloc, &ts_args)?;
    assertTrue(p_ts.mode == MigrateCliMode.Ts, "parse --ts mode");
    assertEqStr(p_ts.src_dir, "/tmp/src_ts", "parse --ts src_dir");
    assertTrue(p_ts.has_out, "parse -o has_out");
    assertEqStr(p_ts.out_dir, "/tmp/out_ts", "parse -o out_dir");
    assertTrue(p_ts.verify, "parse --verify");
    assertTrue(p_ts.no_deps, "parse --no-deps");
    assertEqUsize(p_ts.max_depth, 2, "parse --max-depth");
    assertTrue(p_ts.has_registry, "parse --registry flag");
    assertEqStr(p_ts.registry_path, "/tmp/reg.json", "parse --registry path");
    assertTrue(p_ts.dry_run, "parse --dry-run");

    // 1c. Migrate short `-rs` + `--in-place` + `--include-tests` + default out dir
    const rs_args: [4]([]const u8) = ["-rs", "--in-place", "--include-tests", "/tmp/my_crate/"];
    const p_rs = parseMigrateArgs(alloc, &rs_args)?;
    assertTrue(p_rs.mode == MigrateCliMode.Rs, "parse -rs mode");
    assertTrue(p_rs.in_place, "parse --in-place");
    assertTrue(p_rs.include_tests, "parse --include-tests");
    assertEqUsize(p_rs.max_depth, 4, "default max_depth=4");
    const rs_in_place_out = resolveMigrateOutDir(alloc, &p_rs)?;
    assertEqStr(rs_in_place_out.asSlice(), "/tmp/my_crate", "in-place out dir");

    const ts_short: [2]([]const u8) = ["-ts", "/tmp/demo_app/"];
    const p_def = parseMigrateArgs(alloc, &ts_short)?;
    assertTrue(p_def.mode == MigrateCliMode.Ts, "parse -ts short flag");
    const def_out = resolveMigrateOutDir(alloc, &p_def)?;
    assertEqStr(def_out.asSlice(), "demo_app_cp", "default <base>_cp out dir");

    // 1d. `--js`, `--npm`, `--crate`, and `=` flag forms
    const npm_args: [3]([]const u8) = ["--npm=chalk@5.0.0", "--registry=/tmp/r.json", "--out=/tmp/pkgs"];
    const p_npm = parseMigrateArgs(alloc, &npm_args)?;
    assertTrue(p_npm.mode == MigrateCliMode.Npm, "parse --npm= mode");
    assertEqStr(p_npm.pkg_spec, "chalk@5.0.0", "parse --npm= spec");
    assertEqStr(p_npm.registry_path, "/tmp/r.json", "parse --registry=");
    assertEqStr(p_npm.out_dir, "/tmp/pkgs", "parse --out=");

    const crate_args: [2]([]const u8) = ["--crate", "serde"];
    const p_cr = parseMigrateArgs(alloc, &crate_args)?;
    assertTrue(p_cr.mode == MigrateCliMode.Crate, "parse --crate mode");
    assertEqStr(p_cr.pkg_spec, "serde", "parse --crate spec");

    // 1e. Error validation parity
    const conflict_lang: [3]([]const u8) = ["--ts", "--rs", "/tmp/x"];
    const p_err1 = parseMigrateArgs(alloc, &conflict_lang)?;
    assertTrue(p_err1.mode == MigrateCliMode.Error, "conflict --ts --rs");

    const missing_src: [1]([]const u8) = ["--ts"];
    const p_err2 = parseMigrateArgs(alloc, &missing_src)?;
    assertTrue(p_err2.mode == MigrateCliMode.Error, "missing src_dir");

    const conflict_reg: [4]([]const u8) = ["--npm", "a", "--crate", "b"];
    const p_err3 = parseMigrateArgs(alloc, &conflict_reg)?;
    assertTrue(p_err3.mode == MigrateCliMode.Error, "conflict --npm --crate");
    assertEqU8(cmdMigrate(alloc, &conflict_lang)?, 2, "cmdMigrate conflict rc=2");
}

// ============================================================================
// 2. Live `cmdMigrate` E2E on Mini Temp TS & Rust Files
// ============================================================================

fn testLiveMigrate(alloc: std.mem.Allocator): RaiiColError!void {
    cleanupTree(BASE_DIR);
    ensureDir("/data/dev/cp/temp");
    ensureDir(BASE_DIR);

    // Prepare mini TypeScript & Rust source files + custom registry.json
    const ts_src_dir = joinPaths(alloc, BASE_DIR, "ts_in")?;
    const rs_src_dir = joinPaths(alloc, BASE_DIR, "rs_in")?;
    const inplace_dir = joinPaths(alloc, BASE_DIR, "inplace_ts")?;
    ensureDir(ts_src_dir.asSlice());
    ensureDir(rs_src_dir.asSlice());
    ensureDir(inplace_dir.asSlice());

    const ts_file = joinPaths(alloc, ts_src_dir.asSlice(), "math.ts")?;
    writeFileSync(
        ts_file.asSlice(),
        "export function add(a: number, b: number): number {\n" ++
        "    return a + b;\n" ++
        "}\n" ++
        "export function doubleVal(x: number): number {\n" ++
        "    return add(x, x);\n" ++
        "}\n",
    );

    const rs_file = joinPaths(alloc, rs_src_dir.asSlice(), "calc.rs")?;
    writeFileSync(
        rs_file.asSlice(),
        "pub fn mul(a: i64, b: i64) -> i64 {\n" ++
        "    return a * b;\n" ++
        "}\n" ++
        "pub fn square(n: i64) -> i64 {\n" ++
        "    return mul(n, n);\n" ++
        "}\n",
    );

    const inplace_file = joinPaths(alloc, inplace_dir.asSlice(), "inline.ts")?;
    writeFileSync(
        inplace_file.asSlice(),
        "export function inc(v: number): number {\n    return v + 1;\n}\n",
    );

    // 2a. `--dry-run` does NOT create output directory
    const dry_out = joinPaths(alloc, BASE_DIR, "dry_out_never_created")?;
    const dry_args: [5]([]const u8) = ["--ts", "--dry-run", "-o", dry_out.asSlice(), ts_file.asSlice()];
    assertEqU8(cmdMigrate(alloc, &dry_args)?, 0, "cmdMigrate --dry-run rc");
    assertTrue(!exists(dry_out.asSlice()), "dry-run must not create out_dir");

    // 2b. Live TS migration with `--ts -o <out> --verify`
    const ts_out = joinPaths(alloc, BASE_DIR, "ts_out")?;
    const ts_cmd: [5]([]const u8) = ["--ts", "-o", ts_out.asSlice(), "--verify", ts_file.asSlice()];
    assertEqU8(cmdMigrate(alloc, &ts_cmd)?, 0, "cmdMigrate --ts --verify rc");

    const ts_cp_path = joinPaths(alloc, ts_out.asSlice(), "math.cp")?;
    const ts_cap_json = joinPaths(alloc, ts_out.asSlice(), "cap.json")?;
    const ts_mig_md = joinPaths(alloc, ts_out.asSlice(), "migrate.md")?;
    assertTrue(isFilePath(ts_cp_path.asSlice()), "ts math.cp emitted");
    assertTrue(isFilePath(ts_cap_json.asSlice()), "ts cap.json emitted");
    assertTrue(isFilePath(ts_mig_md.asSlice()), "ts migrate.md emitted");
    const ts_cp_text = readFileOwned(alloc, ts_cp_path.asSlice()).?;
    assertContains(ts_cp_text.asSlice(), "fn add", "ts migrated fn add");
    assertContains(ts_cp_text.asSlice(), "fn doubleVal", "ts migrated fn doubleVal");

    // 2c. Live Rust migration with `-rs -o <out> --verify`
    const rs_out = joinPaths(alloc, BASE_DIR, "rs_out")?;
    const rs_cmd: [5]([]const u8) = ["-rs", "-o", rs_out.asSlice(), "--verify", rs_file.asSlice()];
    assertEqU8(cmdMigrate(alloc, &rs_cmd)?, 0, "cmdMigrate -rs --verify rc");

    const rs_cp_path = joinPaths(alloc, rs_out.asSlice(), "calc.cp")?;
    const rs_cap_json = joinPaths(alloc, rs_out.asSlice(), "cap.json")?;
    const rs_mig_md = joinPaths(alloc, rs_out.asSlice(), "migrate.md")?;
    assertTrue(isFilePath(rs_cp_path.asSlice()), "rs calc.cp emitted");
    assertTrue(isFilePath(rs_cap_json.asSlice()), "rs cap.json emitted");
    assertTrue(isFilePath(rs_mig_md.asSlice()), "rs migrate.md emitted");
    const rs_cp_text = readFileOwned(alloc, rs_cp_path.asSlice()).?;
    assertContains(rs_cp_text.asSlice(), "fn mul", "rs migrated fn mul");
    assertContains(rs_cp_text.asSlice(), "fn square", "rs migrated fn square");

    // 2d. Live `--in-place` migration
    const ip_cmd: [3]([]const u8) = ["-ts", "--in-place", inplace_file.asSlice()];
    assertEqU8(cmdMigrate(alloc, &ip_cmd)?, 0, "cmdMigrate --in-place rc");
    const ip_cp_path = joinPaths(alloc, inplace_dir.asSlice(), "inline.cp")?;
    assertTrue(isFilePath(ip_cp_path.asSlice()), "in-place inline.cp emitted");

    // 2e. Registry deduplication check (`--npm` + `--registry`)
    const reg_path = joinPaths(alloc, BASE_DIR, "registry.json")?;
    writeFileSync(
        reg_path.asSlice(),
        "{\n" ++
        "  \"version\": 1,\n" ++
        "  \"entries\": [\n" ++
        "    {\"source_registry\":\"npm\",\"source_name\":\"dayjs\",\"cp_target\":\"cap:time\",\"kind\":\"stdlib\",\"aliases\":[\"moment\"]},\n" ++
        "    {\"source_registry\":\"crates.io\",\"source_name\":\"serde_json\",\"cp_target\":\"cap:json\",\"kind\":\"stdlib\",\"aliases\":[]}\n" ++
        "  ]\n" ++
        "}\n",
    );
    const reg_hit_args: [4]([]const u8) = ["--npm", "dayjs", "--registry", reg_path.asSlice()];
    assertEqU8(cmdMigrate(alloc, &reg_hit_args)?, 0, "registry stdlib hit rc=0");

    const reg_miss_dry: [5]([]const u8) = ["--crate", "unseen_crate", "--registry", reg_path.asSlice(), "--dry-run"];
    assertEqU8(cmdMigrate(alloc, &reg_miss_dry)?, 0, "registry dry-run miss rc=0");

    // 2f. Non-existent source path returns exit code 1
    const missing_path: [2]([]const u8) = ["--ts", "/data/dev/cp/temp/cpc_cp_cli_ext_test/no_such_dir"];
    assertEqU8(cmdMigrate(alloc, &missing_path)?, 1, "missing src_dir path rc=1");
}

// ============================================================================
// 3. LSP & MCP Single-Frame JSON-RPC 2.0 Round-Trip
// ============================================================================

fn testLspMcpRoundTrip(alloc: std.mem.Allocator): RaiiColError!void {
    // 3a. LSP single-frame Content-Length encode -> parse -> handleMessage -> re-frame
    let server = LspServer.init(alloc);
    let out_msgs = StringList.init(alloc);

    const init_body = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"processId\":null,\"rootUri\":null,\"capabilities\":{}}}";
    const framed_in = frameLspMessage(alloc, init_body)?;
    const parsed = parseFramedLspMessage(framed_in.asSlice());
    assertTrue(parsed != null, "LSP frame parsed");
    const pf = parsed.?;
    server.handleMessage(framed_in.asSlice()[pf.body_start..pf.body_end], &out_msgs)?;
    assertEqUsize(out_msgs.count(), 1, "LSP initialize 1 response");
    assertContains(out_msgs.get(0), "\"hoverProvider\":true", "LSP capabilities hoverProvider");
    const framed_out = frameLspMessage(alloc, out_msgs.get(0))?;
    assertTrue(parseFramedLspMessage(framed_out.asSlice()) != null, "LSP response frame valid");

    // LSP didOpen -> publishDiagnostics + completion
    out_msgs.clear();
    const did_open = "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didOpen\",\"params\":{\"textDocument\":{\"uri\":\"file:///tmp/parity.cp\",\"languageId\":\"cp\",\"version\":1,\"text\":\"pub fn sum(a: i32, b: i32): i32 {\\n    return a + b;\\n}\\n\"}}}";
    server.handleMessage(did_open, &out_msgs)?;
    assertEqUsize(out_msgs.count(), 1, "LSP didOpen publishes diagnostics");
    assertContains(out_msgs.get(0), "textDocument/publishDiagnostics", "LSP publishDiagnostics method");
    assertContains(out_msgs.get(0), "\"diagnostics\":[]", "LSP clean file 0 diagnostics");

    out_msgs.clear();
    const comp_req = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"textDocument/completion\",\"params\":{\"textDocument\":{\"uri\":\"file:///tmp/parity.cp\"},\"position\":{\"line\":1,\"character\":11}}}";
    server.handleMessage(comp_req, &out_msgs)?;
    assertEqUsize(out_msgs.count(), 1, "LSP completion 1 response");
    assertContains(out_msgs.get(0), "\"label\":\"sum\"", "LSP completion includes document symbol");

    // 3b. MCP single-frame JSON-RPC round-trip (`initialize`, `tools/list`, `tools/call`)
    let resp = OwnedBytes.init(alloc);

    const mcp_init = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{}}";
    assertTrue(handleMcpRequestLine(alloc, mcp_init, &resp)?, "MCP initialize responds");
    assertContains(resp.asSlice(), "\"serverInfo\":{\"name\":\"cpc-mcp\"", "MCP serverInfo");

    const mcp_list = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}";
    assertTrue(handleMcpRequestLine(alloc, mcp_list, &resp)?, "MCP tools/list responds");
    assertContains(resp.asSlice(), "\"name\":\"cpc_check\"", "MCP lists cpc_check");
    assertContains(resp.asSlice(), "\"name\":\"cp_fmt\"", "MCP lists cp_fmt");

    const mcp_call = "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"cp_fmt\",\"arguments\":{\"code\":\"pub fn f(): i32 { return 1; }\"}}}";
    assertTrue(handleMcpRequestLine(alloc, mcp_call, &resp)?, "MCP tools/call responds");
    assertContains(resp.asSlice(), "\"content\":[{\"type\":\"text\"", "MCP tool text content");
    assertContains(resp.asSlice(), "pub fn f(): i32", "MCP cp_fmt formatted code");
}

pub fn main()! {
    let gpa = std.heap.DebugAllocator(.{}){};
    defer {
        const leak_status = gpa.deinit();
        if (leak_status == .leak) {
            std.debug.print("MEMORY LEAK DETECTED in testPhase3CliParity!\n", .{});
            std.process.exit(1);
        }
    }
    const alloc = gpa.allocator();
    defer cleanupTree(BASE_DIR);

    testArgParsing(alloc)?;
    testLiveMigrate(alloc)?;
    testLspMcpRoundTrip(alloc)?;

    std.debug.print("PASS testPhase3CliParity (0 leaks)\n", .{});
}
