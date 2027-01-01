// cpc_cp/src/main.cp
// Self-Hosted Pure-CP Compiler Entrypoint (100% Full CLI Parity with Rust cpc).
// Dispatches compile (default & subcommand), check, fix, brief, fmt, dcp/emit-types,
// map, show, affected, daemon, deadcode, demangle, lsp, mcp, migrate/from, dump, lex, batch-check.

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    ArgsCursor, readProcCmdline, printlnOut, printlnErr,
    cmdCompile, cmdCheck, cmdFix, cmdBrief, cmdFmt, cmdDcp,
    cmdMap, cmdShow, cmdAffected, cmdDaemon, cmdDeadcode, cmdDemangle,
    cmdDump, cmdLex, cmdBatchCheck,
} from "./cli.cp";
import { cmdLsp, cmdMcp, cmdMigrate, printExtendedHelp } from "./cli_ext.cp";

pub const CPC_CP_VERSION: string = "1.0.0-selfhost";

@c {
    fn exit(status: c_int): noreturn;
}

fn collectRestArgs(alloc: std.mem.Allocator, args: *ArgsCursor): ManagedVec<[]const u8> {
    let rest = ManagedVec<[]const u8>.init(alloc);
    while (tok := args.next()) {
        rest.push(tok) catch break;
    }
    return rest;
}

fn printUsage() {
    printlnOut("cpc_cp v" + CPC_CP_VERSION + " — Self-Hosted Pure-CP Compiler (100% Parity: Lexer + Parser + Sema + Codegen + Modular + LSP/MCP + Migrate)");
    printlnOut("Usage:");
    printlnOut("  cpc_cp [compile] [--lib] [-o out.zig] [--emit-dir dir] [--force] [-I inc]");
    printlnOut("         [--beam|--nest] [--fuzz] [--fuzz-target name] [--workers spec] [--profile name] <input.cp>");
    printlnOut("  cpc_cp check [--brief] [--json] [--max N] [--strict] [--strict-raii] [--fix]");
    printlnOut("               [--caps csv] [--deny-ffi] [--deny-unsafe] [--no-manifest-caps] [--inc] <file.cp>");
    printlnOut("  cpc_cp fix [--brief] [--json] <file.cp>");
    printlnOut("  cpc_cp brief [-n N] [--zig path] [--require-backup] [--keep-zig] [--dead] [--strict-raii] <files...>");
    printlnOut("  cpc_cp fmt [--check] [--stdout] <files...>");
    printlnOut("  cpc_cp dcp|emit-types [-o out.d.cp] <file.cp>");
    printlnOut("  cpc_cp map [--docs] [--sig pat] [--json] [path]");
    printlnOut("  cpc_cp show [--root dir] [--callers] [--docs] [--expanded] [--json] <symbol>");
    printlnOut("  cpc_cp affected [--root dir] --changed <csv> [--tests <csv>] [--json]");
    printlnOut("  cpc_cp daemon [--socket path] [--idle-timeout N] [--status] [--stop]");
    printlnOut("  cpc_cp deadcode [paths...]");
    printlnOut("  cpc_cp demangle [-m map.zig.map] [trace_file]");
    printExtendedHelp();
    printlnOut("  cpc_cp dump <file.cp> | lex [-v] <file.cp> | batch-check [--strict] [--strict-raii] <files...>");
    printlnOut("  cpc_cp version | help");
}

fn resolveMainStackSize(): usize {
    const default_mb: usize = 256;
    if (cstr := std.c.getenv("CPC_STACK_MB")) {
        const s = std.mem.span(cstr);
        if (mb := std.fmt.parseInt(usize, s, 10) catch null) {
            if (mb >= 8 && mb <= 1024) return mb * 1024 * 1024;
        }
    }
    return default_mb * 1024 * 1024;
}

fn runMainDispatch(out_exit_code: *c_int) {
    const alloc = std.heap.c_allocator;
    let exit_code: c_int = 0;

    {
        const cmdline_raw = readProcCmdline(alloc);
        let args = ArgsCursor{ raw: move cmdline_raw, pos: 0 };
        * = args.next();
        const after_prog_pos = args.pos;
        const cmd_opt = args.next();

        if (cmd_opt == null) {
            printUsage();
        } else {
            const cmd = cmd_opt.?;
            if (std.mem.eql(u8, cmd, "version") || std.mem.eql(u8, cmd, "--version") || std.mem.eql(u8, cmd, "-V")) {
                printlnOut("cpc_cp " + CPC_CP_VERSION);
            } else if (std.mem.eql(u8, cmd, "help") || std.mem.eql(u8, cmd, "--help") || std.mem.eql(u8, cmd, "-h")) {
                printUsage();
            } else if (std.mem.eql(u8, cmd, "compile")) {
                exit_code = cmdCompile(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "check")) {
                exit_code = cmdCheck(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "fix")) {
                exit_code = cmdFix(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "brief")) {
                exit_code = cmdBrief(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "fmt")) {
                exit_code = cmdFmt(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "dcp") || std.mem.eql(u8, cmd, "emit-types")) {
                exit_code = cmdDcp(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "map")) {
                exit_code = cmdMap(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "show")) {
                exit_code = cmdShow(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "affected")) {
                exit_code = cmdAffected(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "daemon")) {
                exit_code = cmdDaemon(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "deadcode")) {
                exit_code = cmdDeadcode(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "demangle")) {
                exit_code = cmdDemangle(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "lsp")) {
                const rest = collectRestArgs(alloc, &args);
                const rc = cmdLsp(alloc, rest.asSlice()) catch 1;
                exit_code = rc as c_int;
            } else if (std.mem.eql(u8, cmd, "mcp")) {
                const rest = collectRestArgs(alloc, &args);
                const rc = cmdMcp(alloc, rest.asSlice()) catch 1;
                exit_code = rc as c_int;
            } else if (std.mem.eql(u8, cmd, "migrate") || std.mem.eql(u8, cmd, "from")) {
                const rest = collectRestArgs(alloc, &args);
                const rc = cmdMigrate(alloc, rest.asSlice()) catch 1;
                exit_code = rc as c_int;
            } else if (std.mem.eql(u8, cmd, "dump")) {
                exit_code = cmdDump(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "lex")) {
                exit_code = cmdLex(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "batch-check")) {
                exit_code = cmdBatchCheck(alloc, &args);
            } else if (std.mem.startsWith(u8, cmd, "-") || std.mem.endsWith(u8, cmd, ".cp")) {
                // Default compile action: `cpc_cp [--lib] [-o out.zig] [--emit-dir dir] <input.cp>`
                args.pos = after_prog_pos;
                exit_code = cmdCompile(alloc, &args);
            } else {
                let msg = OwnedBytes.init(alloc);
                msg.appendFmt("error: unknown subcommand '{s}' (run 'cpc_cp help')", .{cmd}) catch {};
                printlnErr(msg.asSlice());
                exit_code = 2;
            }
        }
    }

    out_exit_code.* = exit_code;
}

pub fn main() {
    let exit_code: c_int = 0;
    const stack_size = resolveMainStackSize();
    if (th := std.Thread.spawn(std.Thread.SpawnConfig{ stack_size: stack_size }, runMainDispatch, .{*exit_code}) catch null) {
        th.join();
    } else {
        runMainDispatch(*exit_code);
    }

    if (exit_code != 0) {
        unsafe { exit(exit_code); }
    }
}
