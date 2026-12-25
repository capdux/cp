// cap_cp/src/main.cp
// Stage 1 CLI entry for Next-Gen Pure-CP Package Manager (`cap_cp` v2.0.0-stage1):
// - Monorepo `workspaces` (`packages`, `!exclude`, `catalog`, `catalogs`), `workspace:` & `catalog:` protocols
// - `--filter <expr>` & `--workspaces` topological selection
// - Atomic zero-copy local registry: `cap publish --local`, `cap link <pkg>[@ver-rN]`, `cap unlink <pkg|--all>`
// - Private `.cap/local-overrides.json` (never mutates `cap.json`, never clobbered by `cap install`)

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { println } from "cap:io";
import { parseManifest } from "./manifest.cp";
import { WorkspaceMember, discoverWorkspaces, selectWorkspacesTopo } from "./workspace.cp";
import {
    publishLocal,
    linkLocal,
    unlinkLocal,
    loadLocalOverrides,
    resolveEffectiveDependency,
    ResolveSource,
} from "./localStore.cp";
import { joinPath2, readFileOwned } from "./fastfs.cp";

pub const CAP_CP_VERSION: string = "2.0.0-stage1";

fn printUsage() {
    println("cap_cp v" + CAP_CP_VERSION + " — Next-Gen Pure-CP Package Manager");
    println("Usage:");
    println("  cap_cp publish --local [dir]             Publish clean snapshot to ~/.cap/local & atomically swap current/");
    println("  cap_cp link <pkg>[@ver-rN] [project]     Link local pkg via .cap/local-overrides.json (zero cap.json edits)");
    println("  cap_cp unlink <pkg|--all> [project]      Remove local override & restore cloud capdux.org dependency");
    println("  cap_cp link --list [project]             List active local overrides");
    println("  cap_cp ws list [root] [--filter <expr>]  Discover workspaces (with !exclude) in topological order");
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

    if (std.mem.eql(u8, cmd, "publish")) {
        const flag = args_iter.next() ?? "";
        if (!std.mem.eql(u8, flag, "--local")) {
            println("Stage 1 supports `cap_cp publish --local [dir]` (cloud publish migrates in Stage 2).");
            return;
        }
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

    if (std.mem.eql(u8, cmd, "link")) {
        const arg1 = args_iter.next() ?? "";
        if (arg1.len == 0) {
            printUsage();
            return;
        }
        if (std.mem.eql(u8, arg1, "--list")) {
            const proj = args_iter.next() ?? ".";
            const ovs = loadLocalOverrides(alloc, proj) catch {
                println("Error: could not read .cap/local-overrides.json");
                return;
            };
            if (ovs.length() == 0) {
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
        const mf_path = joinPath2(alloc, proj, "cap.json") catch return;
        const raw_opt = readFileOwned(alloc, mf_path.asSlice()) catch null;
        if (raw_opt != null) {
            const mf_opt = parseManifest(alloc, raw_opt.?.asSlice()) catch null;
            if (mf_opt != null) {
                const discovered = discoverWorkspaces(alloc, proj, &mf_opt.?.workspaces) catch null;
                if (discovered != null) {
                    members.~init();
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
            const members = discoverWorkspaces(alloc, root, &mf.workspaces) catch {
                println("Error: workspace discovery failed");
                return;
            };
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

    * = ResolveSource.CloudRegistry;
    * = resolveEffectiveDependency;
    printUsage();
}
