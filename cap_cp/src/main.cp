// cap_cp/src/main.cp
// Stage 2 CLI entry for Next-Gen Pure-CP Package Manager (`cap_cp` v2.0.0-stage2):
// - Monorepo `workspaces` (`packages`, `!exclude`, `catalog`, `catalogs`), `workspace:` & `catalog:`
// - `install [--frozen-lockfile] [--prod] [--filter <expr>] [--workspaces]`
// - `add <pkg>[@spec]` / `remove <pkg>`
// - `run <script> [--filter <expr>] [--workspaces] [--dry-run]`
// - `publish --local` / `link <pkg>[@ver-rN]` / `unlink <pkg|--all>` / `link --list`
// - `ws list [root] [--filter <expr>]` / `search <query>`

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { println } from "cap:io";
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
import { runStrictBrief, runProjectTests, runProjectBuild } from "./toolchain.cp";
import { joinPath2, readFileOwned } from "./fastfs.cp";

pub const CAP_CP_VERSION: string = "2.0.0-stage4";

fn printUsage() {
    println("cap_cp v" + CAP_CP_VERSION + " — Next-Gen Pure-CP Package Manager");
    println("Usage:");
    println("  cap_cp install [dir] [--frozen-lockfile] [--prod] [--no-binaries] [--filter <expr>] [--workspaces]");
    println("  cap_cp add <pkg>[@spec] [dir]            Add dependency to cap.json & install (auto-downloads GitHub Release binaries)");
    println("  cap_cp remove <pkg> [dir]                Remove dependency from cap.json & cap_modules");
    println("  cap_cp fetch-bin <pkg_dir> [project]     Download & SHA-256 verify GitHub Release binary_release asset");
    println("  cap_cp run <script> [dir] [--filter <expr>] [--workspaces]");
    println("  cap_cp publish --local|--dry-run [dir]   Local atomic snapshot OR cloud publish preflight");
    println("  cap_cp link <pkg>[@ver-rN] [project]     Link local pkg via .cap/local-overrides.json (0 cap.json edits)");
    println("  cap_cp unlink <pkg|--all> [project]      Remove local override & restore cloud dependency");
    println("  cap_cp link --list [project]             List active local overrides");
    println("  cap_cp ws list [root] [--filter <expr>]  Discover workspaces (with !exclude) in topological order");
    println("  cap_cp search <query> [registry.json]    Fast local package search");
    println("  cap_cp brief <file.cp>                   Run Strict-RAII static gate");
    println("  cap_cp build [-r] | test [file.cp]       Build native binary or run modular parallel tests");
}

fn defaultCapHome(alloc: std.mem.Allocator): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    const env_cap = std.posix.getenv("CAP_HOME");
    if (env_cap != null) {
        out.appendSlice(env_cap.?) catch {};
        return out;
    }
    const env_home = std.posix.getenv("HOME");
    if (env_home != null) {
        out.appendSlice(env_home.?) catch {};
        out.appendSlice("/.cap") catch {};
        return out;
    }
    out.appendSlice("/tmp/.cap") catch {};
    return out;
}

fn main() {
    let gpa = std.heap.DebugAllocator(.{}){};
    defer * = gpa.deinit();
    const alloc = gpa.allocator();

    let args_iter = std.process.argsWithAllocator(alloc) catch {
        printUsage();
        return;
    };
    defer args_iter.deinit();

    * = args_iter.next(); // program name
    const cmd_opt = args_iter.next();
    if (cmd_opt == null) {
        printUsage();
        return;
    }
    const cmd = cmd_opt.?;
    const cap_home = defaultCapHome(alloc);

    if (std.mem.eql(u8, cmd, "version") || std.mem.eql(u8, cmd, "--version")) {
        println("cap_cp v" + CAP_CP_VERSION);
        return;
    }

    if (std.mem.eql(u8, cmd, "install") || std.mem.eql(u8, cmd, "i")) {
        let dir: []const u8 = ".";
        let opts = defaultInstallOptions();
        opts.fetch_binaries = true;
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
            println("Error: cap_cp install failed (check cap.json, binary SHA-256, or --frozen-lockfile).");
            return;
        };
        std.debug.print(
            "✓ Installed {d} dep(s) [local_overrides={d}, workspaces={d}, catalog={d}, ecosystem={d}, binaries={d}, cloud={d}]\n",
            .{
                sum.total_installed,
                sum.local_overrides_applied,
                sum.workspaces_linked,
                sum.catalog_resolved,
                sum.ecosystem_linked,
                sum.binaries_fetched,
                sum.cloud_pending,
            },
        );
        return;
    }

    if (std.mem.eql(u8, cmd, "fetch-bin")) {
        const pkg_dir = args_iter.next() ?? ".";
        const proj = args_iter.next() ?? ".";
        const res_opt = syncPackageBinaryRelease(alloc, proj, pkg_dir, cap_home.asSlice()) catch {
            println("Error: failed to download or verify GitHub Release binary_release asset.");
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

    if (std.mem.eql(u8, cmd, "brief")) {
        const target = args_iter.next() ?? "src/main.cp";
        * = runStrictBrief(alloc, target) catch false;
        return;
    }

    if (std.mem.eql(u8, cmd, "test")) {
        const target = args_iter.next() ?? "";
        * = runProjectTests(alloc, target) catch false;
        return;
    }

    if (std.mem.eql(u8, cmd, "build")) {
        const flag = args_iter.next() ?? "";
        const is_rel = std.mem.eql(u8, flag, "-r") || std.mem.eql(u8, flag, "--release");
        * = runProjectBuild(alloc, is_rel) catch false;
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
        const sum = addDependency(alloc, dir, parts.name, ver_spec, cap_home.asSlice(), defaultInstallOptions()) catch {
            println("Error: cap_cp add failed.");
            return;
        };
        std.debug.print("✓ Added {s}@{s} (total installed: {d})\n", .{ parts.name, ver_spec, sum.total_installed });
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
            println("Error: cap_cp remove failed.");
            return;
        };
        std.debug.print("✓ Removed {s} (remaining installed: {d})\n", .{ pkg, sum.total_installed });
        return;
    }

    if (std.mem.eql(u8, cmd, "run")) {
        const script = args_iter.next() ?? "";
        if (script.len == 0) {
            printUsage();
            return;
        }
        let dir: []const u8 = ".";
        let filter_expr: []const u8 = "";
        let all_ws = false;
        while (arg := args_iter.next()) {
            if (std.mem.eql(u8, arg, "--workspaces")) {
                all_ws = true;
            } else if (std.mem.eql(u8, arg, "--filter") || std.mem.eql(u8, arg, "-F")) {
                filter_expr = args_iter.next() ?? "";
            } else if (!std.mem.startsWith(u8, arg, "-")) {
                dir = arg;
            }
        }
        let plan = planScriptRun(alloc, dir, script, filter_expr, all_ws) catch {
            println("Error: script not found or invalid workspace.");
            return;
        };
        defer deinitRunPlan(&plan);
        let i: usize = 0;
        while (i < plan.items.len) : (i += 1) {
            const p = &plan.items[i];
            std.debug.print("▶ [{s}] ({s}): {s}\n", .{ p.pkg_name.asSlice(), p.work_dir.asSlice(), p.script_cmd.asSlice() });
        }
        return;
    }

    if (std.mem.eql(u8, cmd, "search")) {
        const query = args_iter.next() ?? "";
        const reg_path = args_iter.next() ?? "/data/dev/cp/packages/registry.json";
        let hits = searchLocalRegistry(alloc, reg_path, query, 20) catch {
            println("Error: failed to read registry.json");
            return;
        };
        defer deinitSearchHits(&hits);
        let i: usize = 0;
        while (i < hits.items.len) : (i += 1) {
            const h = &hits.items[i];
            std.debug.print("  {s} — {s}\n", .{ h.pkg_target.asSlice(), h.description.asSlice() });
        }
        return;
    }

    if (std.mem.eql(u8, cmd, "publish")) {
        const flag = args_iter.next() ?? "--dry-run";
        if (std.mem.eql(u8, flag, "--local")) {
            const dir = args_iter.next() ?? ".";
            const res = publishLocal(alloc, dir, cap_home.asSlice()) catch {
                println("Error: failed to publish local package from directory.");
                return;
            };
            std.debug.print(
                "✓ Published local snapshot {s}@{s} ({d} files) -> {s}\n",
                .{ res.pkg_name.asSlice(), res.rev_tag.asSlice(), res.copied_files, res.store_path.asSlice() },
            );
            std.debug.print("  ↻ Atomic current pointer: {s}\n", .{res.current_link.asSlice()});
            if (res.deps_changed) {
                println("  ⚠ Dependency graph changed: linked projects may need `cap install` to fetch new transitive deps.");
            }
            return;
        }
        // Cloud publish preflight (`--dry-run` or default): rewrites `workspace:` & `catalog:` via `cap:pkg`
        const dir = if (std.mem.startsWith(u8, flag, "-")) (args_iter.next() ?? ".") else flag;
        let empty_ws = WorkspaceConfig.init(alloc);
        let empty_members = ManagedVec<WorkspaceMember>.init(alloc);
        defer deinitMembersVec(&empty_members);
        const plan = prepareCloudPublishPlan(alloc, dir, "", &empty_ws, &empty_members) catch {
            println("Error: cloud publish preflight failed (invalid package name/semver or unresolved protocol dep).");
            return;
        };
        std.debug.print("✓ Cloud publish plan ready: {s}@{s} -> PUT {s}\n", .{
            plan.pkg_name.asSlice(),
            plan.version.asSlice(),
            plan.put_url.asSlice(),
        });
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
            let ovs = loadLocalOverrides(alloc, proj) catch {
                println("Error: could not read .cap/local-overrides.json");
                return;
            };
            defer deinitKvVec(&ovs);
            if (ovs.items.len == 0) {
                println("No active local overrides.");
                return;
            }
            let i: usize = 0;
            while (i < ovs.items.len) : (i += 1) {
                const e = &ovs.items[i];
                std.debug.print("  {s} -> {s}\n", .{ e.key.asSlice(), e.val.asSlice() });
            }
            return;
        }
        const proj = args_iter.next() ?? ".";
        let members = ManagedVec<WorkspaceMember>.init(alloc);
        defer deinitMembersVec(&members);
        const mf_path = joinPath2(alloc, proj, "cap.json") catch return;
        const raw_opt = readFileOwned(alloc, mf_path.asSlice()) catch null;
        if (raw_opt != null) {
            const mf_opt = parseManifest(alloc, raw_opt.?.asSlice()) catch null;
            if (mf_opt != null) {
                const discovered = discoverWorkspaces(alloc, proj, &mf_opt.?.workspaces) catch null;
                if (discovered != null) {
                    deinitMembersVec(&members);
                    members = discovered.?;
                }
            }
        }
        const target = linkLocal(alloc, proj, arg1, &members, cap_home.asSlice()) catch {
            println("Error: failed to link local package (run `cap_cp publish --local` first).");
            return;
        };
        std.debug.print("✓ Linked {s} -> {s} (via .cap/local-overrides.json; cap.json untouched)\n", .{ arg1, target.asSlice() });
        return;
    }

    if (std.mem.eql(u8, cmd, "unlink")) {
        const arg1 = args_iter.next() ?? "";
        if (arg1.len == 0) {
            printUsage();
            return;
        }
        const proj = args_iter.next() ?? ".";
        let members = ManagedVec<WorkspaceMember>.init(alloc);
        defer deinitMembersVec(&members);
        const pkg_filter = if (std.mem.eql(u8, arg1, "--all")) "" else arg1;
        const count = unlinkLocal(alloc, proj, pkg_filter, &members) catch {
            println("Error: unlink failed.");
            return;
        };
        std.debug.print("✓ Unlinked {d} local override(s); cap.json cloud dependencies restored.\n", .{count});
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
            const raw = readFileOwned(alloc, mf_path.asSlice()) catch {
                println("Error: cannot read cap.json");
                return;
            };
            const mf = parseManifest(alloc, raw.asSlice()) catch {
                println("Error: invalid cap.json");
                return;
            };
            let members = discoverWorkspaces(alloc, root, &mf.workspaces) catch {
                println("Error: workspace discovery failed");
                return;
            };
            defer deinitMembersVec(&members);
            const order = selectWorkspacesTopo(alloc, &members, filter_expr, filter_expr.len == 0) catch {
                println("Error: workspace topological sort failed");
                return;
            };
            let i: usize = 0;
            while (i < order.items.len) : (i += 1) {
                const idx = order.items[i];
                const m = &members.items[idx];
                std.debug.print("  {s}@{s} ({s})\n", .{ m.name.asSlice(), m.version.asSlice(), m.rel_path.asSlice() });
            }
            return;
        }
    }

    printUsage();
}
