// cpc_cp/src/cli_ext.cp
// Phase 3 Extended CLI Handlers for `cpc_cp` (1:1 parity with Rust `cpc` / `cap from`):
//   - `cmdLsp`     (`cpc_cp lsp [--stdio] [--help]`)
//   - `cmdMcp`     (`cpc_cp mcp [--stdio] [--help]`)
//   - `cmdMigrate` (`cpc_cp migrate|from [--ts|-ts|--js|-js|--rs|-rs|--npm|--crate] ...`)
//   - `printExtendedHelp`
// Zero circular dependency on `cli.cp`; 100% Safe CP + Strict-RAII.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { writeFileSync } from "cap:fs";
import {
    pathExists, isFilePath, isDirPath, pathParent, pathFileName, joinPaths
} from "./resolver.cp";
import { runLspStdio } from "./lsp.cp";
import { PROTOCOL_VERSION, SERVER_NAME, SERVER_VERSION, runMcpStdioServer } from "./mcp.cp";
import {
    MigrateLang,
    MigrateOptions,
    runMigrate,
    PackageEcosystem,
    locateDefaultRegistryPath,
    checkRegistryBeforeImport
} from "./migrate/mod.cp";
import {
    parsePkgSpec,
    normalizeCapPkgSlug,
    isPermissiveLicense,
    fetchNpmMetadata,
    fetchCrateMetadata,
    generateAbsorbedCapJson,
    emitPackageDocsAndTypes
} from "./migrate/registry.cp";

const linux = std.os.linux;

// ============================================================================
// Low-Level Stdout / Stderr Writers (No Dependency on `cli.cp`)
// ============================================================================

fn writeAllFd(fd: i32, data: []const u8) {
    let written: usize = 0;
    while (written < data.len) {
        const rc = unsafe { linux.write(fd, data.ptr + written, data.len - written) };
        const signed: isize = @bitCast(rc);
        if (signed <= 0) return;
        written += signed as usize;
    }
}

fn writeOut(s: []const u8) {
    if (s.len == 0) return;
    writeAllFd(1, s);
}

fn writeErr(s: []const u8) {
    if (s.len == 0) return;
    writeAllFd(2, s);
}

fn printlnOut(s: []const u8) {
    writeOut(s);
    writeOut("\n");
}

fn printlnErr(s: []const u8) {
    writeErr(s);
    writeErr("\n");
}

// ============================================================================
// Extended Help Text
// ============================================================================

/// Print usage lines for Phase 3 extended CLI subcommands (`lsp`, `mcp`, `migrate` / `from`).
pub fn printExtendedHelp() {
    printlnOut("  cpc_cp lsp [--stdio] [--version] [--help]");
    printlnOut("  cpc_cp mcp [--stdio] [--version] [--help]");
    printlnOut("  cpc_cp migrate|from [--ts|-ts|--js|-js|--rs|-rs] [--npm <pkg[@ver]>] [--crate <name[@ver]>]");
    printlnOut("                      [-o|--out <dir>] [--registry <path>] [--no-deps] [--max-depth N]");
    printlnOut("                      [--verify] [--test|--include-tests] [--in-place] [--dry-run] <src_dir>");
}

fn printLspHelp() {
    printlnOut("Usage: cpc_cp lsp [OPTIONS]");
    printlnOut("");
    printlnOut("Run the CP Language Server Protocol (LSP) daemon over Content-Length stdio.");
    printlnOut("");
    printlnOut("Options:");
    printlnOut("      --stdio      Use stdin/stdout transport (default)");
    printlnOut("  -V, --version    Print LSP server version");
    printlnOut("  -h, --help       Print this help message");
}

fn printMcpHelp() {
    printlnOut("Usage: cpc_cp mcp [OPTIONS]");
    printlnOut("");
    printlnOut("Run the CP Model Context Protocol (MCP) JSON-RPC 2.0 server over stdio.");
    printlnOut("");
    printlnOut("Options:");
    printlnOut("      --stdio      Use line-delimited stdin/stdout transport (default)");
    printlnOut("  -V, --version    Print MCP server and protocol version");
    printlnOut("  -h, --help       Print this help message");
}

fn printMigrateHelp() {
    printlnOut("Usage: cpc_cp migrate|from [OPTIONS] [SRC_DIR]");
    printlnOut("");
    printlnOut("Migrate a TypeScript/JavaScript/Rust project (or single file) to CP,");
    printlnOut("or check/absorb an npm/crates.io package via packages/registry.json.");
    printlnOut("");
    printlnOut("Mode flags (specify exactly one):");
    printlnOut("      --ts, -ts              Migrate TypeScript/JavaScript project or file");
    printlnOut("      --js, -js              Migrate JavaScript/MJS/CJS (five-tier type inference)");
    printlnOut("      --rs, -rs              Migrate Rust crate/workspace or file");
    printlnOut("      --npm <pkg[@ver]>      Absorb/deduplicate an npm package via registry");
    printlnOut("      --crate <name[@ver]>   Absorb/deduplicate a crates.io package via registry");
    printlnOut("");
    printlnOut("Options:");
    printlnOut("  -o, --out <dir>            Output directory (default: <src_dir>_cp or packages)");
    printlnOut("      --registry <path>      Path to deduplication registry JSON");
    printlnOut("      --no-deps              Disable recursive dependency conversion");
    printlnOut("      --max-depth <N>        Maximum dependency recursion depth (default: 4)");
    printlnOut("      --verify               Run cpc_cp parse/sema check + mechanical autofix loop");
    printlnOut("      --test, --include-tests Include test files and test directories");
    printlnOut("      --in-place             Emit .cp files into the source directory");
    printlnOut("      --dry-run              Preview migration plan without writing files");
    printlnOut("  -h, --help                 Print this help message");
}

// ============================================================================
// Pure Argument Parsers (100% Unit-Testable Without Side Effects)
// ============================================================================

pub enum SimpleCliAction: u8 {
    Run,
    Help,
    Version,
    Error,
}

pub struct SimpleCliParsed {
    pub action: SimpleCliAction = SimpleCliAction.Run,
    pub stdio: bool = true,
    pub error_msg: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): SimpleCliParsed {
        return SimpleCliParsed{
            action: SimpleCliAction.Run,
            stdio: true,
            error_msg: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.error_msg.~init();
    }
}

fn parseSimpleServerArgs(
    alloc: std.mem.Allocator,
    cmd_name: []const u8,
    args: []const []const u8,
): RaiiColError!SimpleCliParsed {
    let out = SimpleCliParsed.init(alloc);
    let i: usize = 0;
    while (i < args.len) : (i += 1) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "-h") || std.mem.eql(u8, arg, "--help")) {
            out.action = SimpleCliAction.Help;
            return out;
        } else if (std.mem.eql(u8, arg, "-V") || std.mem.eql(u8, arg, "--version")) {
            out.action = SimpleCliAction.Version;
            return out;
        } else if (std.mem.eql(u8, arg, "--stdio")) {
            out.stdio = true;
        } else {
            out.action = SimpleCliAction.Error;
            out.error_msg.appendFmt("error: unknown argument '{s}' for '{s}' (run 'cpc_cp {s} --help')", .{
                arg, cmd_name, cmd_name,
            })?;
            return out;
        }
    }
    return out;
}

/// Parse arguments for `cpc_cp lsp`.
pub fn parseLspArgs(alloc: std.mem.Allocator, args: []const []const u8): RaiiColError!SimpleCliParsed {
    return parseSimpleServerArgs(alloc, "lsp", args);
}

/// Parse arguments for `cpc_cp mcp`.
pub fn parseMcpArgs(alloc: std.mem.Allocator, args: []const []const u8): RaiiColError!SimpleCliParsed {
    return parseSimpleServerArgs(alloc, "mcp", args);
}

pub enum MigrateCliMode: u8 {
    None,
    Ts,
    Js,
    Rs,
    Npm,
    Crate,
    Help,
    Error,
}

pub struct MigrateCliParsed {
    pub mode: MigrateCliMode = MigrateCliMode.None,
    pub src_dir: []const u8 = "",
    pub has_out: bool = false,
    pub out_dir: []const u8 = "",
    pub has_registry: bool = false,
    pub registry_path: []const u8 = "",
    pub pkg_spec: []const u8 = "",
    pub no_deps: bool = false,
    pub max_depth: usize = 4,
    pub verify: bool = false,
    pub include_tests: bool = false,
    pub in_place: bool = false,
    pub dry_run: bool = false,
    pub error_msg: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): MigrateCliParsed {
        return MigrateCliParsed{
            error_msg: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.error_msg.~init();
    }
}

fn parseUsizeStrict(s: []const u8): usize? {
    if (s.len == 0) return null;
    let val: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] < '0' || s[i] > '9') return null;
        val = val * 10 + ((s[i] - '0') as usize);
    }
    return val;
}

fn stripPrefix(s: []const u8, pfx: []const u8): ([]const u8)? {
    if (!std.mem.startsWith(u8, s, pfx)) return null;
    return s[pfx.len..];
}

fn failMigrateParse(out: *MigrateCliParsed, msg: []const u8): RaiiColError!void {
    out.mode = MigrateCliMode.Error;
    out.error_msg.clear();
    out.error_msg.appendSlice(msg)?;
}

/// Parse arguments for `cpc_cp migrate` / `cpc_cp from` (1:1 parity with Rust `Commands::From`).
pub fn parseMigrateArgs(alloc: std.mem.Allocator, args: []const []const u8): RaiiColError!MigrateCliParsed {
    let out = MigrateCliParsed.init(alloc);
    let flag_ts = false;
    let flag_js = false;
    let flag_rs = false;
    let has_npm = false;
    let has_crate = false;

    let i: usize = 0;
    while (i < args.len) : (i += 1) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "-h") || std.mem.eql(u8, arg, "--help")) {
            out.mode = MigrateCliMode.Help;
            return out;
        } else if (std.mem.eql(u8, arg, "--ts") || std.mem.eql(u8, arg, "-ts")) {
            flag_ts = true;
        } else if (std.mem.eql(u8, arg, "--js") || std.mem.eql(u8, arg, "-js")) {
            flag_js = true;
        } else if (std.mem.eql(u8, arg, "--rs") || std.mem.eql(u8, arg, "-rs")) {
            flag_rs = true;
        } else if (std.mem.eql(u8, arg, "--npm")) {
            if (i + 1 >= args.len) {
                failMigrateParse(&out, "error: missing value for '--npm <pkg[@ver]>'")?;
                return out;
            }
            i += 1;
            has_npm = true;
            out.pkg_spec = args[i];
        } else if (v := stripPrefix(arg, "--npm=")) {
            if (v.len == 0) {
                failMigrateParse(&out, "error: empty value for '--npm='")?;
                return out;
            }
            has_npm = true;
            out.pkg_spec = v;
        } else if (std.mem.eql(u8, arg, "--crate")) {
            if (i + 1 >= args.len) {
                failMigrateParse(&out, "error: missing value for '--crate <name[@ver]>'")?;
                return out;
            }
            i += 1;
            has_crate = true;
            out.pkg_spec = args[i];
        } else if (v := stripPrefix(arg, "--crate=")) {
            if (v.len == 0) {
                failMigrateParse(&out, "error: empty value for '--crate='")?;
                return out;
            }
            has_crate = true;
            out.pkg_spec = v;
        } else if (std.mem.eql(u8, arg, "-o") || std.mem.eql(u8, arg, "--out") || std.mem.eql(u8, arg, "--output")) {
            if (i + 1 >= args.len) {
                failMigrateParse(&out, "error: missing value for '-o/--out <dir>'")?;
                return out;
            }
            i += 1;
            out.has_out = true;
            out.out_dir = args[i];
        } else if (v := stripPrefix(arg, "--out=")) {
            out.has_out = true;
            out.out_dir = v;
        } else if (v := stripPrefix(arg, "--output=")) {
            out.has_out = true;
            out.out_dir = v;
        } else if (std.mem.eql(u8, arg, "--registry")) {
            if (i + 1 >= args.len) {
                failMigrateParse(&out, "error: missing value for '--registry <path>'")?;
                return out;
            }
            i += 1;
            out.has_registry = true;
            out.registry_path = args[i];
        } else if (v := stripPrefix(arg, "--registry=")) {
            out.has_registry = true;
            out.registry_path = v;
        } else if (std.mem.eql(u8, arg, "--no-deps")) {
            out.no_deps = true;
        } else if (std.mem.eql(u8, arg, "--max-depth")) {
            if (i + 1 >= args.len) {
                failMigrateParse(&out, "error: missing integer value for '--max-depth <N>'")?;
                return out;
            }
            i += 1;
            if (n := parseUsizeStrict(args[i])) {
                out.max_depth = n;
            } else {
                failMigrateParse(&out, "error: invalid integer for '--max-depth'")?;
                return out;
            }
        } else if (v := stripPrefix(arg, "--max-depth=")) {
            if (n := parseUsizeStrict(v)) {
                out.max_depth = n;
            } else {
                failMigrateParse(&out, "error: invalid integer for '--max-depth='")?;
                return out;
            }
        } else if (std.mem.eql(u8, arg, "--verify")) {
            out.verify = true;
        } else if (std.mem.eql(u8, arg, "--test") || std.mem.eql(u8, arg, "--include-tests")) {
            out.include_tests = true;
        } else if (std.mem.eql(u8, arg, "--in-place")) {
            out.in_place = true;
        } else if (std.mem.eql(u8, arg, "--dry-run")) {
            out.dry_run = true;
        } else if (std.mem.startsWith(u8, arg, "-")) {
            out.mode = MigrateCliMode.Error;
            out.error_msg.appendFmt("error: unknown option '{s}' for 'migrate' (run 'cpc_cp migrate --help')", .{arg})?;
            return out;
        } else {
            if (out.src_dir.len > 0) {
                out.mode = MigrateCliMode.Error;
                out.error_msg.appendFmt("error: unexpected extra positional argument '{s}'", .{arg})?;
                return out;
            }
            out.src_dir = arg;
        }
    }

    // Validate mutually exclusive modes (exact 1:1 with Rust `Commands::From`)
    if (has_npm || has_crate) {
        if (has_npm && has_crate) {
            failMigrateParse(&out, "error: specify only one of '--npm <pkg>' or '--crate <name>'")?;
            return out;
        }
        if (flag_ts || flag_js || flag_rs) {
            failMigrateParse(&out, "error: cannot combine '--npm'/'--crate' with '--ts'/'--js'/'--rs'")?;
            return out;
        }
        out.mode = if (has_npm) MigrateCliMode.Npm else MigrateCliMode.Crate;
        return out;
    }

    let lang_count: usize = 0;
    if (flag_ts) lang_count += 1;
    if (flag_js) lang_count += 1;
    if (flag_rs) lang_count += 1;

    if (lang_count != 1) {
        failMigrateParse(
            &out,
            "error: specify one mode: '--ts <dir>', '--js <dir>', '--rs <dir>', '--npm <pkg[@ver]>', or '--crate <name[@ver]>'",
        )?;
        return out;
    }

    if (out.src_dir.len == 0) {
        failMigrateParse(&out, "error: missing <src_dir> argument for '--ts' / '--js' / '--rs'")?;
        return out;
    }

    if (flag_ts) {
        out.mode = MigrateCliMode.Ts;
    } else if (flag_js) {
        out.mode = MigrateCliMode.Js;
    } else {
        out.mode = MigrateCliMode.Rs;
    }
    return out;
}

/// Resolve the effective output directory for local migration according to `-o` and `--in-place`.
pub fn resolveMigrateOutDir(alloc: std.mem.Allocator, parsed: &MigrateCliParsed): RaiiColError!OwnedBytes {
    if (parsed.has_out && parsed.out_dir.len > 0) {
        return OwnedBytes.fromSlice(alloc, parsed.out_dir);
    }

    let trimmed = parsed.src_dir;
    while (trimmed.len > 1 && trimmed[trimmed.len - 1] == '/') {
        trimmed = trimmed[0 .. trimmed.len - 1];
    }

    if (parsed.in_place) {
        if (isFilePath(trimmed)) {
            const par = pathParent(trimmed);
            return OwnedBytes.fromSlice(alloc, if (par.len > 0) par else ".");
        }
        return OwnedBytes.fromSlice(alloc, trimmed);
    }

    const fname = pathFileName(trimmed);
    const base = if (fname.len > 0 && !std.mem.eql(u8, fname, ".") && !std.mem.eql(u8, fname, ".."))
        fname
    else
        "migrated";
    let out = OwnedBytes.init(alloc);
    out.appendFmt("{s}_cp", .{base})?;
    return out;
}

// ============================================================================
// Subcommand Entry Points (Ready for 1-Line Dispatch from `cli.cp` / `main.cp`)
// ============================================================================

/// Run `cpc_cp lsp [args...]`.
pub fn cmdLsp(alloc: std.mem.Allocator, args: []const []const u8): RaiiColError!u8 {
    const parsed = parseLspArgs(alloc, args)?;
    switch (parsed.action) {
        .Help => {
            printLspHelp();
            return 0;
        },
        .Version => {
            printlnOut("cpc_cp lsp 1.0.0 (JSON-RPC 2.0 Content-Length stdio)");
            return 0;
        },
        .Error => {
            printlnErr(parsed.error_msg.asSlice());
            return 2;
        },
        .Run => {
            runLspStdio(alloc)?;
            return 0;
        },
    }
}

/// Run `cpc_cp mcp [args...]`.
pub fn cmdMcp(alloc: std.mem.Allocator, args: []const []const u8): RaiiColError!u8 {
    const parsed = parseMcpArgs(alloc, args)?;
    switch (parsed.action) {
        .Help => {
            printMcpHelp();
            return 0;
        },
        .Version => {
            let line = OwnedBytes.init(alloc);
            line.appendFmt("{s} {s} (protocol {s})\n", .{ SERVER_NAME, SERVER_VERSION, PROTOCOL_VERSION })?;
            writeOut(line.asSlice());
            return 0;
        },
        .Error => {
            printlnErr(parsed.error_msg.asSlice());
            return 2;
        },
        .Run => {
            runMcpStdioServer(alloc)?;
            return 0;
        },
    }
}

fn runRegistryMode(
    alloc: std.mem.Allocator,
    ecosystem: PackageEcosystem,
    parsed: &MigrateCliParsed,
): RaiiColError!u8 {
    const default_reg = locateDefaultRegistryPath(alloc)?;
    const reg_path = if (parsed.has_registry && parsed.registry_path.len > 0)
        parsed.registry_path
    else
        default_reg.asSlice();
    const packages_root = if (parsed.has_out && parsed.out_dir.len > 0)
        parsed.out_dir
    else
        "packages";

    const outcome = checkRegistryBeforeImport(alloc, reg_path, parsed.pkg_spec)?;
    if (outcome.already_existed) {
        let msg = OwnedBytes.init(alloc);
        if (std.mem.eql(u8, outcome.kind.asSlice(), "stdlib")) {
            msg.appendFmt(
                "[cap from] '{s}' is already built into CP stdlib -> use: import {{ ... }} from \"{s}\"; (zero installation needed, skipped duplicate conversion)\n",
                .{ parsed.pkg_spec, outcome.cp_target.asSlice() },
            )?;
        } else {
            msg.appendFmt(
                "[cap from] '{s}' is already available in packages/registry.json -> use: import {{ ... }} from \"{s}\"; (skipped duplicate conversion)\n",
                .{ parsed.pkg_spec, outcome.cp_target.asSlice() },
            )?;
        }
        writeOut(msg.asSlice());
        return 0;
    }

    if (parsed.dry_run) {
        let msg = OwnedBytes.init(alloc);
        msg.appendFmt(
            "[cap from] dry-run: '{s}' ({s}) not found in '{s}' -> would absorb into '{s}'\n",
            .{ parsed.pkg_spec, ecosystem.asStr(), reg_path, packages_root },
        )?;
        writeOut(msg.asSlice());
        return 0;
    }

    const spec = parsePkgSpec(alloc, parsed.pkg_spec)?;
    const ver_opt: ([]const u8)? = if (spec.has_version) spec.version.asSlice() else null;
    const meta_opt = switch (ecosystem) {
        .Npm => fetchNpmMetadata(alloc, spec.name.asSlice(), ver_opt)?,
        .Crate => fetchCrateMetadata(alloc, spec.name.asSlice(), ver_opt)?,
    };
    if (meta_opt == null) {
        let em = OwnedBytes.init(alloc);
        em.appendFmt("error: failed to fetch upstream metadata for '{s}' from {s}\n", .{
            parsed.pkg_spec, ecosystem.asStr(),
        })?;
        writeErr(em.asSlice());
        return 1;
    }
    const meta = meta_opt.?;
    if (meta.license.len > 0 && !isPermissiveLicense(meta.license.asSlice())) {
        let em = OwnedBytes.init(alloc);
        em.appendFmt("error: upstream license '{s}' for '{s}' is not permissive (MIT/Apache-2.0/BSD/ISC/Zlib required)\n", .{
            meta.license.asSlice(), parsed.pkg_spec,
        })?;
        writeErr(em.asSlice());
        return 1;
    }

    const slug = normalizeCapPkgSlug(alloc, spec.name.asSlice())?;
    const pkg_dir = joinPaths(alloc, packages_root, slug.asSlice())?;
    const main_rel = emitPackageDocsAndTypes(alloc, pkg_dir.asSlice(), slug.asSlice(), &meta)?;
    const empty_deps: [0]([]const u8) = .{};
    const cap_json = generateAbsorbedCapJson(
        alloc, ecosystem, slug.asSlice(), main_rel.asSlice(), &meta, &empty_deps,
    )?;
    const cap_json_path = joinPaths(alloc, pkg_dir.asSlice(), "cap.json")?;
    writeFileSync(cap_json_path.asSlice(), cap_json.asSlice());

    let msg = OwnedBytes.init(alloc);
    msg.appendFmt(
        "[cap from] Absorbed '{s}' -> {s} (dir: {s}) | registry: {s}\n",
        .{ parsed.pkg_spec, slug.asSlice(), pkg_dir.asSlice(), reg_path },
    )?;
    writeOut(msg.asSlice());
    return 0;
}

/// Run `cpc_cp migrate [args...]` / `cpc_cp from [args...]`.
pub fn cmdMigrate(alloc: std.mem.Allocator, args: []const []const u8): RaiiColError!u8 {
    const parsed = parseMigrateArgs(alloc, args)?;
    switch (parsed.mode) {
        .Help => {
            printMigrateHelp();
            return 0;
        },
        .Error, .None => {
            printlnErr(parsed.error_msg.asSlice());
            return 2;
        },
        .Npm => return runRegistryMode(alloc, PackageEcosystem.Npm, &parsed),
        .Crate => return runRegistryMode(alloc, PackageEcosystem.Crate, &parsed),
        .Ts, .Js, .Rs => {},
    }

    const lang = switch (parsed.mode) {
        .Ts => MigrateLang.Ts,
        .Js => MigrateLang.Js,
        else => MigrateLang.Rs,
    };

    if (!pathExists(parsed.src_dir)) {
        let em = OwnedBytes.init(alloc);
        em.appendFmt("error: source path not found: '{s}'\n", .{parsed.src_dir})?;
        writeErr(em.asSlice());
        return 1;
    }

    const out_dir_buf = resolveMigrateOutDir(alloc, &parsed)?;
    const reg_opt: ([]const u8)? = if (parsed.has_registry && parsed.registry_path.len > 0)
        parsed.registry_path
    else
        null;

    if (parsed.dry_run) {
        const kind_str: []const u8 = if (isDirPath(parsed.src_dir)) "dir" else "file";
        let msg = OwnedBytes.init(alloc);
        msg.appendFmt(
            "[cap from] dry-run ({s}): '{s}' ({s}) -> '{s}' | recursive_deps={s} max_depth={d} verify={s} include_tests={s} in_place={s}\n",
            .{
                lang.shortFlag(),
                parsed.src_dir,
                kind_str,
                out_dir_buf.asSlice(),
                if (!parsed.no_deps) "true" else "false",
                parsed.max_depth,
                if (parsed.verify) "true" else "false",
                if (parsed.include_tests) "true" else "false",
                if (parsed.in_place) "true" else "false",
            },
        )?;
        writeOut(msg.asSlice());
        return 0;
    }

    const report = runMigrate(alloc, MigrateOptions{
        lang: lang,
        src_dir: parsed.src_dir,
        out_dir: out_dir_buf.asSlice(),
        recursive_deps: !parsed.no_deps,
        max_depth: parsed.max_depth,
        verify: parsed.verify,
        include_tests: parsed.include_tests,
        registry_path: reg_opt,
    })?;

    if (!report.ok) {
        let em = OwnedBytes.init(alloc);
        em.appendFmt("error: migration failed: {s}\n", .{report.error_msg.asSlice()})?;
        writeErr(em.asSlice());
        return 1;
    }

    const total = report.summary.files.len;
    let parse_ok: usize = 0;
    let total_todos: usize = 0;
    let fi: usize = 0;
    while (fi < total) : (fi += 1) {
        if (report.summary.files.items[fi].parse_ok) parse_ok += 1;
        total_todos += report.summary.files.items[fi].todo_count;
    }
    const pct_tenths: usize = if (total == 0) 1000 else (parse_ok * 1000) / total;
    const pct_whole = pct_tenths / 10;
    const pct_frac = pct_tenths % 10;

    let line = OwnedBytes.init(alloc);
    line.appendFmt(
        "[cap from] Migrated '{s}' -> {s} | files={d} (cpc parse ok: {d}/{d}, {d}.{d}%) | deps={d} (recursive pkgs: {d}) | TODOs={d}\n",
        .{
            report.summary.project_name.asSlice(),
            report.summary.out_dir.asSlice(),
            total,
            parse_ok,
            total,
            pct_whole,
            pct_frac,
            report.summary.deps.len,
            report.summary.converted_dep_pkgs.count(),
            total_todos,
        },
    )?;
    writeOut(line.asSlice());

    if (report.has_verify) {
        const vline = report.verify.formatLine(alloc)?;
        let vout = OwnedBytes.init(alloc);
        vout.appendFmt("[cap from] {s}\n", .{vline.asSlice()})?;
        writeOut(vout.asSlice());
    }

    let rep_line = OwnedBytes.init(alloc);
    rep_line.appendFmt("[cap from] Report written to: {s}/migrate.md\n", .{report.summary.out_dir.asSlice()})?;
    writeOut(rep_line.asSlice());
    return 0;
}
