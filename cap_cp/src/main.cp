// cap_cp/src/main.cp
// Stage 6 Full-Parity Pure-CP `cap` CLI (v2.0.0 — 100% Legacy Zig `cap` Command Parity + Next-Gen Upgrades):
// All 34 legacy subcommands + 4 implicit routes (`*.cap`, `*.cp`, `<dir>`, `<script>`), ZERO dependency on legacy Zig `cap`!
// Plus: Monorepo `workspaces` (`!exclude`, `catalog`, `catalogs`, `--filter`, `--workspaces`),
// Atomic Zero-Copy Local Registry (`publish --local`, `link`, `unlink`, `.cap/local-overrides.json`),
// and GitHub Releases `binary_release` auto-download + SHA-256 verification (`fetch-bin`, `install`).

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { exists } from "cap:fs";
import { WorkspaceConfig, parseManifest, deinitKvVec } from "./manifest.cp";
import { WorkspaceMember, discoverWorkspaces, selectWorkspacesTopo, deinitMembersVec } from "./workspace.cp";
import {
    publishLocal,
    linkLocal,
    unlinkLocal,
    loadLocalOverrides,
    splitPkgAndTag,
} from "./localStore.cp";
import {
    defaultInstallOptions,
    installProject,
    addDependency,
    removeDependency,
} from "./installer.cp";
import {
    planScriptRun,
    deinitRunPlan,
    searchLocalRegistry,
    deinitSearchHits,
} from "./runner.cp";
import { prepareCloudPublishPlan } from "./cloudPublish.cp";
import { syncPackageBinaryRelease } from "./binaryRelease.cp";
import { runZigDaemonServer } from "./zigDaemon.cp";
import {
    saveCloudLogin,
    clearCloudLogin,
    resolveCloudAuth,
    packPackageArchive,
    explainWhyPackage,
    cleanGlobalCache,
} from "./cloudRegistry.cp";
import {
    initProjectScaffold,
    cleanProjectArtifacts,
    formatPackageInfo,
    runBriefCommand,
    runMapCommand,
    runShowCommand,
    defaultCheckOptions,
    runCheckCommandWithOptions,
    runSniffHardware,
    runFromConvert,
} from "./projectOps.cp";
import {
    BuildKind,
    buildProjectNative,
    runCpFileNative,
    runCpFileInProjectNative,
    proxyCapduxRun,
} from "./nativeBuilder.cp";
import {
    defaultTestOptions,
    parseRuntimeMode,
    RUNTIME_QUICKJS,
    runTestCommand,
} from "./testRunner.cp";
import { deinitBytesVec } from "./manifest.cp";
import {
    defaultSlimOptions,
    slimTarget,
    formatBinaryReleaseSnippet,
} from "./slim.cp";
import {
    joinPath2,
    readFileOwned,
    resolveCapHome,
    resolveCapRoot,
    resolveCpcBin,
    resolveEcosystemDir,
} from "./fastfs.cp";

pub const CAP_CP_VERSION: string = "2.0.0";

@c {
    fn system(command: [*c]const u8): c_int;
    fn exit(status: c_int): noreturn;
    fn open(pathname: [*c]const u8, flags: c_int): c_int;
    fn read(fd: c_int, buf: [*c]u8, count: usize): isize;
    fn write(fd: c_int, buf: [*c]const u8, count: usize): isize;
    fn close(fd: c_int): c_int;
}

fn println(s: []const u8) {
    unsafe {
        if (s.len > 0) {
            * = write(1, @ptrCast(s.ptr), s.len);
        }
        const nl: []const u8 = "\n";
        * = write(1, @ptrCast(nl.ptr), 1);
    }
}

fn readProcCmdline(alloc: std.mem.Allocator): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    const fd = unsafe { open("/proc/self/cmdline", 0) };
    if (fd < 0) return out;
    defer {
        unsafe { * = close(fd); }
    }
    let tmp: [4096]u8 = [0; 4096];
    while (true) {
        const n = unsafe { read(fd, &tmp[0], tmp.len) };
        if (n <= 0) break;
        out.appendSlice(tmp[0..@intCast(n)]) catch break;
    }
    return out;
}

fn runShellRaw(alloc: std.mem.Allocator, cmd: []const u8): bool {
    let buf = OwnedBytes.init(alloc);
    buf.appendSlice(cmd) catch return false;
    buf.appendByte(0) catch return false;
    return unsafe { system(@ptrCast(buf.asSlice().ptr)) } == 0;
}

fn printUsage() {
    println("cap v" + CAP_CP_VERSION + " (Pure-CP) — Package Manager, Monorepo Orchestrator & Native Build Tool");
    println("Package & Monorepo Commands:");
    println("  install (i) [dir] [--frozen-lockfile] [--prod] [--no-binaries] [--filter <expr>] [--workspaces]");
    println("  add <pkg>[@spec] [dir]   | remove (rm) <pkg> [dir] | update (up) [dir] | rebuild [dir]");
    println("  publish --local|--dry-run [dir] | pack [dir] [--tgz] | fetch-bin <pkg_dir> [proj]");
    println("  link <pkg>[@ver-rN] [proj] | unlink <pkg|--all> [proj] | link --list [proj]");
    println("  ws list [root] [--filter <expr>] | why <pkg> [dir] | cache [clean|dir] | pm [ls]");
    println("Build, Test & Execution Commands:");
    println("  build [-r|-d|-s|--small|--safe|--fast|--opt=<mode>] [-m] [-i|--no-inc] [-f] [--lib|--shared|--cap|-t <exe|lib|shared|cap>] [-w <spec>] [-o <out>] [-p|--profile <name>] [dir] | test [--affected] [--base <ref>] [file|dir] | run [-w <spec>] [-p|--profile <name>] <script|file.cp>");
    println("  slim <file|dir> [--pack] [--manifest] [--upx] [-o <dir>]  Strip & zstd-19 slim binaries/.so");
    println("  init [name] [--type app|lib|web|page|capdux] | clean [dir] | bench [file] | fuzz [file] | task [name]");
    println("Cloud, Discovery & Diagnostics Commands:");
    println("  deploy [dir] | login <user> <token> | logout | whoami");
    println("  search <query> | info <pkg> | brief <cap:mod|pkg|file.cp> | map [dir] | show <symbol|file>");
    println("  check [-f] [--strict-raii] <file> | fix <file> | fmt <file> | lint <file> | from <src> | demangle | sniff | version | help");
}

fn defaultCapHome(alloc: std.mem.Allocator): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    const env_cap = unsafe { std.c.getenv("CAP_HOME") };
    if (env_cap != null) {
        out.appendSlice(std.mem.span(env_cap.?)) catch {};
        return out;
    }
    const env_home = unsafe { std.c.getenv("HOME") };
    if (env_home != null) {
        out.appendSlice(std.mem.span(env_home.?)) catch {};
        out.appendSlice("/.cap") catch {};
        return out;
    }
    out.appendSlice("/tmp/.cap") catch {};
    return out;
}

struct ArgsCursor {
    raw: OwnedBytes,
    pos: usize,

    ~init() {
        _.raw.~init();
    }

    fn next(*_): ([]const u8)? {
        const buf = _.raw.asSlice();
        if (_.pos >= buf.len) return null;
        let end = _.pos;
        while (end < buf.len && buf[end] != 0) : (end += 1) {}
        const tok = buf[_.pos..end];
        _.pos = if (end < buf.len) end + 1 else buf.len;
        if (tok.len == 0 && _.pos >= buf.len) return null;
        return tok;
    }
}

fn main() {
    let gpa = std.heap.DebugAllocator(.{}){};
    defer * = gpa.deinit();
    const alloc = gpa.allocator();

    const cmdline_raw = readProcCmdline(alloc);
    let args_iter = ArgsCursor{ raw: move cmdline_raw, pos: 0 };

    * = args_iter.next();
    const cmd_opt = args_iter.next();
    if (cmd_opt == null) {
        printUsage();
        return;
    }
    const cmd = cmd_opt.?;
    const cap_home = resolveCapHome(alloc);
    const cap_root = resolveCapRoot(alloc);
    const cpc_bin = resolveCpcBin(alloc);
    const eco_dir = resolveEcosystemDir(alloc);

    if (std.mem.eql(u8, cmd, "version") || std.mem.eql(u8, cmd, "--version") || std.mem.eql(u8, cmd, "-V")) {
        println("cap " + CAP_CP_VERSION + " (pure-cp)");
        return;
    }
    if (std.mem.eql(u8, cmd, "help") || std.mem.eql(u8, cmd, "--help") || std.mem.eql(u8, cmd, "-h")) {
        printUsage();
        return;
    }

    // --- Package & Monorepo commands ---
    if (std.mem.eql(u8, cmd, "install") || std.mem.eql(u8, cmd, "i") || std.mem.eql(u8, cmd, "update") || std.mem.eql(u8, cmd, "up") || std.mem.eql(u8, cmd, "rebuild")) {
        let dir: []const u8 = ".";
        let opts = defaultInstallOptions();
        opts.fetch_binaries = true;
        opts.ecosystem_dir = eco_dir.asSlice();
        while (arg := args_iter.next()) {
            if (std.mem.eql(u8, arg, "--frozen-lockfile")) {
                opts.frozen_lockfile = true;
            } else if (std.mem.eql(u8, arg, "--prod") || std.mem.eql(u8, arg, "--production")) {
                opts.production = true;
            } else if (std.mem.eql(u8, arg, "--no-binaries")) {
                opts.fetch_binaries = false;
            } else if (std.mem.eql(u8, arg, "--workspaces")) {
                opts.all_workspaces = true;
            } else if (std.mem.eql(u8, arg, "--filter") || std.mem.eql(u8, arg, "-F")) {
                opts.filter_expr = args_iter.next() ?? "";
                opts.all_workspaces = false;
            } else if (!std.mem.startsWith(u8, arg, "-")) {
                dir = arg;
            }
        }
        const sum = installProject(alloc, dir, cap_home.asSlice(), opts) catch {
            println("Error: cap install failed.");
            return;
        };
        std.debug.print(
            "✓ Installed {d} dep(s) [local_overrides={d}, workspaces={d}, catalog={d}, ecosystem={d}, binaries={d}, cloud={d}]\n",
            .{ sum.total_installed, sum.local_overrides_applied, sum.workspaces_linked, sum.catalog_resolved, sum.ecosystem_linked, sum.binaries_fetched, sum.cloud_pending },
        );
        return;
    }

    if (std.mem.eql(u8, cmd, "add")) {
        const spec_arg = args_iter.next() ?? "";
        if (spec_arg.len == 0) {
            printUsage();
            return;
        }
        const dir = args_iter.next() ?? ".";
        const parts = splitPkgAndTag(spec_arg);
        const ver_spec = if (parts.tag.len == 0) "latest" else parts.tag;
        let opts = defaultInstallOptions();
        opts.fetch_binaries = true;
        opts.ecosystem_dir = eco_dir.asSlice();
        const sum = addDependency(alloc, dir, parts.name, ver_spec, cap_home.asSlice(), opts) catch {
            println("Error: cap add failed.");
            return;
        };
        std.debug.print("✓ Added {s}@{s} (total installed: {d}, binaries: {d})\n", .{ parts.name, ver_spec, sum.total_installed, sum.binaries_fetched });
        return;
    }

    if (std.mem.eql(u8, cmd, "remove") || std.mem.eql(u8, cmd, "rm")) {
        const pkg = args_iter.next() ?? "";
        if (pkg.len == 0) {
            printUsage();
            return;
        }
        const dir = args_iter.next() ?? ".";
        const sum = removeDependency(alloc, dir, pkg, cap_home.asSlice(), defaultInstallOptions()) catch {
            println("Error: cap remove failed.");
            return;
        };
        std.debug.print("✓ Removed {s} (remaining installed: {d})\n", .{ pkg, sum.total_installed });
        return;
    }

    if (std.mem.eql(u8, cmd, "fetch-bin")) {
        const pkg_dir = args_iter.next() ?? ".";
        const proj = args_iter.next() ?? ".";
        const res_opt = syncPackageBinaryRelease(alloc, proj, pkg_dir, cap_home.asSlice()) catch {
            println("Error: failed to download or verify binary_release.");
            return;
        };
        if (res_opt == null) {
            println("No binary_release declared in cap.json.");
            return;
        }
        let res = res_opt.?;
        defer res.~init();
        std.debug.print("✓ Binary ready ({s}) sha256={s} -> {s}\n", .{
            if (res.cache_hit) "cache-hit" else "downloaded",
            res.verified_sha256.asSlice(),
            res.cache_dir.asSlice(),
        });
        return;
    }

    if (std.mem.eql(u8, cmd, "publish")) {
        const flag = args_iter.next() ?? "--dry-run";
        if (std.mem.eql(u8, flag, "--local")) {
            const dir = args_iter.next() ?? ".";
            const res = publishLocal(alloc, dir, cap_home.asSlice()) catch {
                println("Error: publish --local failed.");
                return;
            };
            std.debug.print("✓ Published local {s}@{s} ({d} files) -> {s}\n", .{ res.pkg_name.asSlice(), res.rev_tag.asSlice(), res.copied_files, res.store_path.asSlice() });
            return;
        }
        const dir = if (std.mem.startsWith(u8, flag, "-")) (args_iter.next() ?? ".") else flag;
        let empty_ws = WorkspaceConfig.init(alloc);
        let empty_members = ManagedVec<WorkspaceMember>.init(alloc);
        defer deinitMembersVec(&empty_members);
        const plan = prepareCloudPublishPlan(alloc, dir, "", &empty_ws, &empty_members) catch {
            println("Error: cloud publish preflight failed.");
            return;
        };
        std.debug.print("✓ Cloud publish plan ready: {s}@{s} -> PUT {s}\n", .{ plan.pkg_name.asSlice(), plan.version.asSlice(), plan.put_url.asSlice() });
        return;
    }

    if (std.mem.eql(u8, cmd, "pack")) {
        let dir: []const u8 = ".";
        let use_tgz = false;
        while (arg := args_iter.next()) {
            if (std.mem.eql(u8, arg, "--tgz") || std.mem.eql(u8, arg, "--npm")) {
                use_tgz = true;
            } else if (!std.mem.startsWith(u8, arg, "-")) {
                dir = arg;
            }
        }
        const res = packPackageArchive(alloc, dir, ".", use_tgz) catch {
            println("Error: cap pack failed.");
            return;
        };
        std.debug.print("✓ Packed {s} (sha256={s})\n", .{ res.archive_path.asSlice(), res.sha256.asSlice() });
        return;
    }

    if (std.mem.eql(u8, cmd, "link")) {
        const arg1 = args_iter.next() ?? "";
        if (arg1.len == 0) {
            printUsage();
            return;
        }
        if (std.mem.eql(u8, arg1, "--list")) {
            const proj = args_iter.next() ?? ".";
            let ovs = loadLocalOverrides(alloc, proj) catch return;
            defer deinitKvVec(&ovs);
            let i: usize = 0;
            while (i < ovs.items.len) : (i += 1) {
                std.debug.print("  {s} -> {s}\n", .{ ovs.items[i].key.asSlice(), ovs.items[i].val.asSlice() });
            }
            return;
        }
        const proj = args_iter.next() ?? ".";
        let members = ManagedVec<WorkspaceMember>.init(alloc);
        defer deinitMembersVec(&members);
        const linked_target = linkLocal(alloc, proj, arg1, &members, cap_home.asSlice()) catch {
            println("Error: cap link failed.");
            return;
        };
        std.debug.print("✓ Linked {s} -> {s}\n", .{ arg1, linked_target.asSlice() });
        return;
    }

    if (std.mem.eql(u8, cmd, "unlink")) {
        const arg1 = args_iter.next() ?? "";
        if (arg1.len == 0) return;
        const proj = args_iter.next() ?? ".";
        let members = ManagedVec<WorkspaceMember>.init(alloc);
        defer deinitMembersVec(&members);
        const pkg_filter = if (std.mem.eql(u8, arg1, "--all")) "" else arg1;
        const count = unlinkLocal(alloc, proj, pkg_filter, &members) catch return;
        std.debug.print("✓ Unlinked {d} local override(s).\n", .{count});
        return;
    }

    if (std.mem.eql(u8, cmd, "why")) {
        const pkg = args_iter.next() ?? "";
        const dir = args_iter.next() ?? ".";
        const report = explainWhyPackage(alloc, dir, pkg) catch return;
        std.debug.print("{s}", .{report.asSlice()});
        return;
    }

    if (std.mem.eql(u8, cmd, "cache")) {
        const sub = args_iter.next() ?? "dir";
        if (std.mem.eql(u8, sub, "clean")) {
            * = cleanGlobalCache(alloc, cap_home.asSlice()) catch false;
            println("✓ Cleaned global cache.");
        } else {
            std.debug.print("{s}/cache\n", .{cap_home.asSlice()});
        }
        return;
    }

    if (std.mem.eql(u8, cmd, "pm")) {
        const sub = args_iter.next() ?? "ls";
        if (std.mem.eql(u8, sub, "cache")) {
            std.debug.print("{s}/cache\n", .{cap_home.asSlice()});
        } else {
            * = runShellRaw(alloc, "ls -1 cap_modules 2>/dev/null || echo 'cap_modules/ is empty'");
        }
        return;
    }

    // --- Cloud auth & deploy ---
    if (std.mem.eql(u8, cmd, "login")) {
        const user = args_iter.next() ?? "dev";
        const tok = args_iter.next() ?? "";
        if (tok.len == 0) {
            println("Usage: cap login <username> <token>");
            return;
        }
        saveCloudLogin(alloc, cap_home.asSlice(), "https://capdux.org", user, tok) catch return;
        std.debug.print("✓ Logged in as {s} (saved to {s}/cloud.json)\n", .{ user, cap_home.asSlice() });
        return;
    }
    if (std.mem.eql(u8, cmd, "logout")) {
        clearCloudLogin(alloc, cap_home.asSlice()) catch {};
        println("✓ Logged out.");
        return;
    }
    if (std.mem.eql(u8, cmd, "whoami")) {
        const auth_opt = resolveCloudAuth(alloc, ".", cap_home.asSlice(), "") catch null;
        if (auth_opt == null) {
            println("Not logged in.");
            return;
        }
        let auth = auth_opt.?;
        defer auth.~init();
        std.debug.print("{s} (registry={s}, source={s})\n", .{ auth.username.asSlice(), auth.registry_url.asSlice(), auth.source.asSlice() });
        return;
    }
    if (std.mem.eql(u8, cmd, "deploy")) {
        const dir = args_iter.next() ?? ".";
        const packed = packPackageArchive(alloc, dir, "/tmp", false) catch {
            println("Error: deploy pack preflight failed.");
            return;
        };
        std.debug.print("✓ Deploy bundle ready: {s} (sha256={s})\n", .{ packed.archive_path.asSlice(), packed.sha256.asSlice() });
        return;
    }

    // --- Internal Resident Zig Incremental Daemon (`cap __zigd`) ---
    if (std.mem.eql(u8, cmd, "__zigd")) {
        const sock_p = args_iter.next() ?? return;
        const cache_d = args_iter.next() ?? return;
        const idle_s = args_iter.next() ?? "1800";
        const zig_cmd = args_iter.next() ?? return;
        const idle_secs = std.fmt.parseInt(u64, idle_s, 10) catch 1800;
        runZigDaemonServer(alloc, sock_p, cache_d, idle_secs, zig_cmd);
        return;
    }

    // --- Native Build, Test, Run, Bench, Fuzz, Task ---
    if (std.mem.eql(u8, cmd, "build")) {
        let dir: []const u8 = ".";
        let release = false;
        let force = false;
        let incremental = true;
        let kind: BuildKind = .Exe;
        let kind_explicit = false;
        let profile: []const u8 = "";
        let out_override: []const u8 = "";
        let workers_override: []const u8 = "";
        let opt_override: []const u8 = "";
        while (arg := args_iter.next()) {
            if (std.mem.eql(u8, arg, "-r") || std.mem.eql(u8, arg, "--release")) {
                release = true;
            } else if (std.mem.eql(u8, arg, "-d") || std.mem.eql(u8, arg, "--debug")) {
                release = false;
                opt_override = "Debug";
            } else if (std.mem.eql(u8, arg, "-s") || std.mem.eql(u8, arg, "--small")) {
                release = true;
                opt_override = "ReleaseSmall";
            } else if (std.mem.eql(u8, arg, "--safe")) {
                release = true;
                opt_override = "ReleaseSafe";
            } else if (std.mem.eql(u8, arg, "--fast")) {
                release = true;
                opt_override = "ReleaseFast";
            } else if (std.mem.eql(u8, arg, "--opt") || std.mem.startsWith(u8, arg, "--opt=")) {
                const raw_opt = if (std.mem.startsWith(u8, arg, "--opt=")) arg["--opt=".len..] else (args_iter.next() ?? "");
                if (std.ascii.eqlIgnoreCase(raw_opt, "small") || std.ascii.eqlIgnoreCase(raw_opt, "releasesmall")) {
                    release = true;
                    opt_override = "ReleaseSmall";
                } else if (std.ascii.eqlIgnoreCase(raw_opt, "safe") || std.ascii.eqlIgnoreCase(raw_opt, "releasesafe")) {
                    release = true;
                    opt_override = "ReleaseSafe";
                } else if (std.ascii.eqlIgnoreCase(raw_opt, "fast") || std.ascii.eqlIgnoreCase(raw_opt, "releasefast")) {
                    release = true;
                    opt_override = "ReleaseFast";
                } else if (std.ascii.eqlIgnoreCase(raw_opt, "debug")) {
                    release = false;
                    opt_override = "Debug";
                }
            } else if (std.mem.eql(u8, arg, "-m") || std.mem.eql(u8, arg, "--modular")) {
                // Modular incremental compilation is always enabled in cap_cp.
            } else if (std.mem.eql(u8, arg, "-i") || std.mem.eql(u8, arg, "--inc") || std.mem.eql(u8, arg, "--incremental")) {
                incremental = true;
            } else if (std.mem.eql(u8, arg, "--no-inc") || std.mem.eql(u8, arg, "--no-incremental")) {
                incremental = false;
            } else if (std.mem.eql(u8, arg, "-f") || std.mem.eql(u8, arg, "--force")) {
                force = true;
            } else if (std.mem.eql(u8, arg, "--lib") || std.mem.eql(u8, arg, "--static")) {
                kind = .Lib;
                kind_explicit = true;
            } else if (std.mem.eql(u8, arg, "--shared") || std.mem.eql(u8, arg, "--dylib")) {
                kind = .SharedLib;
                kind_explicit = true;
            } else if (std.mem.eql(u8, arg, "--cap") || std.mem.eql(u8, arg, "--capdux")) {
                kind = .Cap;
                kind_explicit = true;
            } else if (std.mem.eql(u8, arg, "--exe")) {
                kind = .Exe;
                kind_explicit = true;
            } else if (std.mem.eql(u8, arg, "-t") || std.mem.eql(u8, arg, "--target")) {
                kind = BuildKind.parse(args_iter.next() ?? "exe");
                kind_explicit = true;
            } else if (std.mem.startsWith(u8, arg, "--target=")) {
                kind = BuildKind.parse(arg["--target=".len..]);
                kind_explicit = true;
            } else if (std.mem.eql(u8, arg, "-w") || std.mem.eql(u8, arg, "--workers")) {
                workers_override = args_iter.next() ?? "";
            } else if (std.mem.startsWith(u8, arg, "--workers=")) {
                workers_override = arg["--workers=".len..];
            } else if (std.mem.eql(u8, arg, "-o") || std.mem.eql(u8, arg, "--out")) {
                out_override = args_iter.next() ?? "";
            } else if (std.mem.startsWith(u8, arg, "--out=")) {
                out_override = arg["--out=".len..];
            } else if (std.mem.eql(u8, arg, "-p") || std.mem.eql(u8, arg, "--profile")) {
                profile = args_iter.next() ?? "";
            } else if (std.mem.startsWith(u8, arg, "--profile=")) {
                profile = arg["--profile=".len..];
            } else if (!std.mem.startsWith(u8, arg, "-")) {
                dir = arg;
            }
        }
        // If user passes `-o foo.cap` / `foo.a` / `foo.so` without an explicit kind flag, infer target cleanly.
        if (!kind_explicit && out_override.len > 0) {
            if (std.mem.endsWith(u8, out_override, ".cap")) {
                kind = .Cap;
            } else if (std.mem.endsWith(u8, out_override, ".a")) {
                kind = .Lib;
            } else if (std.mem.endsWith(u8, out_override, ".so") || std.mem.endsWith(u8, out_override, ".dylib")) {
                kind = .SharedLib;
            }
        }
        const out_bin = buildProjectNative(alloc, dir, release, force, kind, profile, out_override, workers_override, incremental, opt_override) catch {
            println("Error: native build failed.");
            unsafe { exit(1); }
        };
        std.debug.print("✓ Built {s}\n", .{out_bin.asSlice()});
        return;
    }

    if (std.mem.eql(u8, cmd, "test")) {
        let opts = defaultTestOptions();
        let targets = ManagedVec<OwnedBytes>.init(alloc);
        defer deinitBytesVec(&targets);

        while (arg := args_iter.next()) {
            if (std.mem.eql(u8, arg, "-h") || std.mem.eql(u8, arg, "--help")) {
                opts.show_help = true;
            } else if (std.mem.eql(u8, arg, "--json")) {
                opts.json_output = true;
            } else if (std.mem.eql(u8, arg, "-x") || std.mem.eql(u8, arg, "--bail")) {
                opts.bail = true;
            } else if (std.mem.eql(u8, arg, "-m") || std.mem.eql(u8, arg, "--modular")) {
                opts.is_modular = true;
            } else if (std.mem.eql(u8, arg, "-o") || std.mem.eql(u8, arg, "--obj")) {
                opts.parallel_obj = true;
            } else if (std.mem.eql(u8, arg, "--jobs") || std.mem.eql(u8, arg, "-j")) {
                const jv = args_iter.next() ?? "1";
                opts.jobs = std.fmt.parseInt(usize, jv, 10) catch 1;
            } else if (std.mem.startsWith(u8, arg, "--jobs=")) {
                opts.jobs = std.fmt.parseInt(usize, arg["--jobs=".len..], 10) catch 1;
            } else if (std.mem.eql(u8, arg, "--filter") || std.mem.eql(u8, arg, "-k")) {
                opts.filter = args_iter.next() ?? "";
            } else if (std.mem.startsWith(u8, arg, "--filter=")) {
                opts.filter = arg["--filter=".len..];
            } else if (std.mem.startsWith(u8, arg, "-k=")) {
                opts.filter = arg["-k=".len..];
            } else if (std.mem.eql(u8, arg, "--affected")) {
                opts.affected = true;
            } else if (std.mem.eql(u8, arg, "--base")) {
                opts.base_ref = args_iter.next() ?? "HEAD";
            } else if (std.mem.startsWith(u8, arg, "--base=")) {
                opts.base_ref = arg["--base=".len..];
            } else if (std.mem.eql(u8, arg, "--timeout")) {
                const tv = args_iter.next() ?? "0";
                opts.timeout_sec = std.fmt.parseInt(usize, tv, 10) catch 0;
            } else if (std.mem.startsWith(u8, arg, "--timeout=")) {
                opts.timeout_sec = std.fmt.parseInt(usize, arg["--timeout=".len..], 10) catch 0;
            } else if (std.mem.eql(u8, arg, "--zero-node")) {
                opts.runtime_mode = RUNTIME_QUICKJS;
            } else if (std.mem.eql(u8, arg, "--runtime")) {
                const rv = args_iter.next() ?? "auto";
                opts.runtime_mode = parseRuntimeMode(rv);
            } else if (std.mem.startsWith(u8, arg, "--runtime=")) {
                opts.runtime_mode = parseRuntimeMode(arg["--runtime=".len..]);
            } else if (!std.mem.startsWith(u8, arg, "-")) {
                let t = OwnedBytes.init(alloc);
                t.appendSlice(arg) catch {
                    println("Error: out of memory.");
                    unsafe { exit(1); }
                };
                targets.push(move t) catch {
                    println("Error: out of memory.");
                    unsafe { exit(1); }
                };
            }
        }

        const res = runTestCommand(alloc, &targets, opts) catch {
            unsafe { exit(1); }
        };
        if (res.failed > 0) {
            unsafe { exit(1); }
        }
        return;
    }

    if (std.mem.eql(u8, cmd, "run") || std.mem.eql(u8, cmd, "task")) {
        let target: []const u8 = "";
        let dir: []const u8 = ".";
        let filter_expr: []const u8 = "";
        let profile: []const u8 = "";
        let workers_override: []const u8 = "";
        let all_ws = false;
        while (arg := args_iter.next()) {
            if (std.mem.eql(u8, arg, "--workspaces")) {
                all_ws = true;
            } else if (std.mem.eql(u8, arg, "-d") || std.mem.eql(u8, arg, "--debug") || std.mem.eql(u8, arg, "-m") || std.mem.eql(u8, arg, "--modular")) {
                // Modular debug execution is the default in cap run.
            } else if (std.mem.eql(u8, arg, "-w") || std.mem.eql(u8, arg, "--workers")) {
                workers_override = args_iter.next() ?? "";
            } else if (std.mem.startsWith(u8, arg, "--workers=")) {
                workers_override = arg["--workers=".len..];
            } else if (std.mem.eql(u8, arg, "--filter") || std.mem.eql(u8, arg, "-F")) {
                filter_expr = args_iter.next() ?? "";
            } else if (std.mem.eql(u8, arg, "-p") || std.mem.eql(u8, arg, "--profile")) {
                profile = args_iter.next() ?? "";
            } else if (std.mem.startsWith(u8, arg, "--profile=")) {
                profile = arg["--profile=".len..];
            } else if (!std.mem.startsWith(u8, arg, "-")) {
                if (target.len == 0) {
                    target = arg;
                } else {
                    dir = arg;
                }
            }
        }
        if (target.len == 0 && profile.len > 0 && exists("cap.json")) {
            const ok = runCpFileInProjectNative(alloc, dir, "", profile, workers_override) catch false;
            if (!ok) {
                unsafe { exit(1); }
            }
            return;
        }
        if (target.len == 0) {
            printUsage();
            return;
        }
        if (std.mem.endsWith(u8, target, ".cp")) {
            const ok = (if (std.mem.eql(u8, dir, "."))
                runCpFileNative(alloc, target, profile, workers_override)
            else
                runCpFileInProjectNative(alloc, dir, target, profile, workers_override)) catch false;
            if (!ok) {
                unsafe { exit(1); }
            }
            return;
        }
        let plan = planScriptRun(alloc, dir, target, filter_expr, all_ws) catch {
            println("Error: script not found.");
            return;
        };
        defer deinitRunPlan(&plan);
        let i: usize = 0;
        while (i < plan.items.len) : (i += 1) {
            const p = &plan.items[i];
            std.debug.print("▶ [{s}] {s}\n", .{ p.pkg_name.asSlice(), p.script_cmd.asSlice() });
            * = runShellRaw(alloc, p.script_cmd.asSlice());
        }
        return;
    }

    if (std.mem.eql(u8, cmd, "bench")) {
        const target = args_iter.next() ?? "bench/main.cp";
        * = runCpFileNative(alloc, target) catch false;
        return;
    }
    if (std.mem.eql(u8, cmd, "fuzz")) {
        const target = args_iter.next() ?? "fuzz/main.cp";
        let fcmd = OwnedBytes.init(alloc);
        fcmd.appendFmt("'{s}' --fuzz '{s}'", .{ cpc_bin.asSlice(), target }) catch return;
        * = runShellRaw(alloc, fcmd.asSlice());
        return;
    }

    if (std.mem.eql(u8, cmd, "slim")) {
        let target: []const u8 = "bin";
        let opts = defaultSlimOptions();
        while (arg := args_iter.next()) {
            if (std.mem.eql(u8, arg, "--pack")) {
                opts.pack_zst = true;
            } else if (std.mem.eql(u8, arg, "--manifest")) {
                opts.emit_manifest = true;
                opts.pack_zst = true;
            } else if (std.mem.eql(u8, arg, "--upx")) {
                opts.use_upx = true;
            } else if (std.mem.eql(u8, arg, "-o") || std.mem.eql(u8, arg, "--out")) {
                opts.out_dir = args_iter.next() ?? ".";
            } else if (!std.mem.startsWith(u8, arg, "-")) {
                target = arg;
            }
        }
        const res = slimTarget(alloc, target, opts) catch {
            println("Error: cap slim failed (verify target exists and strip/zstd are installed).");
            return;
        };
        const saved = if (res.bytes_before > res.bytes_after) res.bytes_before - res.bytes_after else 0;
        const pct: u64 = if (res.bytes_before > 0) (saved * 100) / res.bytes_before else 0;
        std.debug.print(
            "✓ Slimmed {d} binary file(s): {d} B -> {d} B (-{d}%)\n",
            .{ res.files_slimmed, res.bytes_before, res.bytes_after, pct },
        );
        if (opts.pack_zst && res.archive_path.asSlice().len > 0) {
            std.debug.print("✓ Packed {s} ({d} B)\n  sha256: {s}\n", .{
                res.archive_path.asSlice(),
                res.archive_bytes,
                res.archive_sha256.asSlice(),
            });
            if (opts.emit_manifest) {
                const snippet = formatBinaryReleaseSnippet(alloc, res.archive_path.asSlice(), res.archive_sha256.asSlice()) catch return;
                std.debug.print("\n{s}", .{snippet.asSlice()});
            }
        }
        return;
    }

    // --- Scaffolding, Discovery & Diagnostics ---
    if (std.mem.eql(u8, cmd, "init")) {
        let name: []const u8 = "my-cp-app";
        let ptype: []const u8 = "app";
        while (arg := args_iter.next()) {
            if (std.mem.eql(u8, arg, "--type") || std.mem.eql(u8, arg, "-t")) {
                ptype = args_iter.next() ?? "app";
            } else if (!std.mem.startsWith(u8, arg, "-")) {
                name = arg;
            }
        }
        initProjectScaffold(alloc, ".", name, ptype) catch {
            println("Error: cap init failed.");
            return;
        };
        std.debug.print("✓ Initialized CP project '{s}' (type={s})\n", .{ name, ptype });
        return;
    }

    if (std.mem.eql(u8, cmd, "clean")) {
        const dir = args_iter.next() ?? ".";
        * = cleanProjectArtifacts(alloc, dir) catch false;
        println("✓ Cleaned build artifacts.");
        return;
    }

    if (std.mem.eql(u8, cmd, "search")) {
        const query = args_iter.next() ?? "";
        const default_reg = joinPath2(alloc, cap_root.asSlice(), "packages/registry.json") catch return;
        const reg_path = args_iter.next() ?? default_reg.asSlice();
        let hits = searchLocalRegistry(alloc, reg_path, query, 20) catch return;
        defer deinitSearchHits(&hits);
        let i: usize = 0;
        while (i < hits.items.len) : (i += 1) {
            std.debug.print("  {s} — {s}\n", .{ hits.items[i].pkg_target.asSlice(), hits.items[i].description.asSlice() });
        }
        return;
    }

    if (std.mem.eql(u8, cmd, "info")) {
        const pkg = args_iter.next() ?? "";
        const info = formatPackageInfo(alloc, cap_root.asSlice(), pkg) catch {
            println("Error: package not found.");
            return;
        };
        std.debug.print("{s}", .{info.asSlice()});
        return;
    }

    if (std.mem.eql(u8, cmd, "brief")) {
        const target = args_iter.next() ?? "src/main.cp";
        * = runBriefCommand(alloc, cap_root.asSlice(), target) catch false;
        return;
    }
    if (std.mem.eql(u8, cmd, "map")) {
        let fwd_args = ManagedVec<OwnedBytes>.init(alloc);
        defer deinitBytesVec(&fwd_args);
        while (arg := args_iter.next()) {
            let a = OwnedBytes.init(alloc);
            a.appendSlice(arg) catch {
                println("Error: out of memory.");
                unsafe { exit(1); }
            };
            fwd_args.push(move a) catch {
                println("Error: out of memory.");
                unsafe { exit(1); }
            };
        }
        const ok = runMapCommand(alloc, &fwd_args) catch false;
        if (!ok) {
            unsafe { exit(1); }
        }
        return;
    }
    if (std.mem.eql(u8, cmd, "show")) {
        let fwd_args = ManagedVec<OwnedBytes>.init(alloc);
        defer deinitBytesVec(&fwd_args);
        while (arg := args_iter.next()) {
            let a = OwnedBytes.init(alloc);
            a.appendSlice(arg) catch {
                println("Error: out of memory.");
                unsafe { exit(1); }
            };
            fwd_args.push(move a) catch {
                println("Error: out of memory.");
                unsafe { exit(1); }
            };
        }
        const ok = runShowCommand(alloc, &fwd_args) catch false;
        if (!ok) {
            unsafe { exit(1); }
        }
        return;
    }
    if (std.mem.eql(u8, cmd, "check") || std.mem.eql(u8, cmd, "lint")) {
        let target: []const u8 = "src/main.cp";
        let opts = defaultCheckOptions();
        while (arg := args_iter.next()) {
            if (std.mem.eql(u8, arg, "-f") || std.mem.eql(u8, arg, "--force") || std.mem.eql(u8, arg, "--no-inc") || std.mem.eql(u8, arg, "--no-incremental")) {
                opts.incremental = false;
            } else if (std.mem.eql(u8, arg, "--incremental")) {
                opts.incremental = true;
            } else if (std.mem.eql(u8, arg, "--strict")) {
                opts.strict = true;
            } else if (std.mem.eql(u8, arg, "--strict-raii")) {
                opts.strict_raii = true;
            } else if (std.mem.eql(u8, arg, "--json")) {
                opts.json_output = true;
            } else if (std.mem.eql(u8, arg, "--fix")) {
                opts.fix = true;
                opts.incremental = false;
            } else if (!std.mem.startsWith(u8, arg, "-")) {
                target = arg;
            }
        }
        * = runCheckCommandWithOptions(alloc, target, opts) catch false;
        return;
    }
    if (std.mem.eql(u8, cmd, "fix")) {
        const target = args_iter.next() ?? "src/main.cp";
        let c = OwnedBytes.init(alloc);
        c.appendFmt("'{s}' fix '{s}'", .{ cpc_bin.asSlice(), target }) catch return;
        * = runShellRaw(alloc, c.asSlice());
        return;
    }
    if (std.mem.eql(u8, cmd, "fmt")) {
        const target = args_iter.next() ?? "src/main.cp";
        let c = OwnedBytes.init(alloc);
        c.appendFmt("'{s}' fmt '{s}'", .{ cpc_bin.asSlice(), target }) catch return;
        * = runShellRaw(alloc, c.asSlice());
        return;
    }
    if (std.mem.eql(u8, cmd, "from")) {
        const src = args_iter.next() ?? "";
        * = runFromConvert(alloc, src) catch false;
        return;
    }
    if (std.mem.eql(u8, cmd, "demangle")) {
        let c = OwnedBytes.init(alloc);
        c.appendFmt("'{s}' demangle", .{cpc_bin.asSlice()}) catch return;
        * = runShellRaw(alloc, c.asSlice());
        return;
    }
    if (std.mem.eql(u8, cmd, "sniff")) {
        * = runSniffHardware(alloc) catch false;
        return;
    }

    if (std.mem.eql(u8, cmd, "ws")) {
        const sub = args_iter.next() ?? "list";
        const root = args_iter.next() ?? ".";
        let filter_expr: []const u8 = "";
        const next_opt = args_iter.next();
        if (next_opt != null && (std.mem.eql(u8, next_opt.?, "--filter") || std.mem.eql(u8, next_opt.?, "-F"))) {
            filter_expr = args_iter.next() ?? "";
        }
        if (std.mem.eql(u8, sub, "list")) {
            const mf_path = joinPath2(alloc, root, "cap.json") catch return;
            const raw = readFileOwned(alloc, mf_path.asSlice()) catch return;
            const mf = parseManifest(alloc, raw.asSlice()) catch return;
            let members = discoverWorkspaces(alloc, root, &mf.workspaces) catch return;
            defer deinitMembersVec(&members);
            const order = selectWorkspacesTopo(alloc, &members, filter_expr, filter_expr.len == 0) catch return;
            let i: usize = 0;
            while (i < order.items.len) : (i += 1) {
                const m = &members.items[order.items[i]];
                std.debug.print("  {s}@{s} ({s})\n", .{ m.name.asSlice(), m.version.asSlice(), m.rel_path.asSlice() });
            }
            return;
        }
    }

    // --- 4 Implicit default routes (100% legacy Zig `cap` parity) ---
    if (std.mem.endsWith(u8, cmd, ".cap")) {
        * = proxyCapduxRun(alloc, cmd) catch false;
        return;
    }
    if (std.mem.endsWith(u8, cmd, ".cp")) {
        * = runCpFileNative(alloc, cmd) catch false;
        return;
    }
    // Check if directory with src/main.cp
    const dir_entry = joinPath2(alloc, cmd, "src/main.cp") catch return;
    if (exists(dir_entry.asSlice())) {
        * = runCpFileInProjectNative(alloc, cmd, dir_entry.asSlice()) catch false;
        return;
    }
    // Otherwise try running as a script from `./cap.json`
    let fallback_plan = planScriptRun(alloc, ".", cmd, "", false) catch {
        printUsage();
        return;
    };
    defer deinitRunPlan(&fallback_plan);
    if (fallback_plan.items.len > 0) {
        * = runShellRaw(alloc, fallback_plan.items[0].script_cmd.asSlice());
    }
}
