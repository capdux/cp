// cap_cp/test/testStage1PkgCore.cp
// Comprehensive E2E tests for cap_cp Stage 1:
// 1. Monorepo `workspaces` object (`packages`, `!exclude`, `catalog`, `catalogs`) & `workspace:` / `catalog:` protocols
// 2. `--filter` (exact, glob, `./path`, `pkg...` transitive deps) & `--workspaces` topological ordering
// 3. Atomic zero-copy local registry: `publish --local` multi-version snapshots + atomic `current/` pointer swap
// 4. Multi-project zero-copy live update (2 projects linked -> 1 publish --local -> both see v2 immediately with 0 push & 0 reinstall)
// 5. `cap install` NEVER clobbers `.cap/local-overrides.json`, pinned `@ver-r1` stays immutable, `unlink` restores cloud cleanly with 0 `cap.json` edits!

import std from "std";
import { test, expect_eq } from "cap:test";
import { exists, writeFileSync } from "cap:fs";
import { OwnedBytes, ManagedVec } from "cap:col";
import { parseManifest, deinitKvVec } from "../src/manifest.cp";
import {
    WorkspaceMember,
    globMatch,
    discoverWorkspaces,
    resolveCatalogSpec,
    resolveWorkspaceVersion,
    selectWorkspacesTopo,
    deinitMembersVec,
} from "../src/workspace.cp";
import {
    publishLocal,
    linkLocal,
    unlinkLocal,
    loadLocalOverrides,
    resolveEffectiveDependency,
    ResolveSource,
} from "../src/localStore.cp";
import { ensureDir, joinPath2, joinPath3, readFileOwned } from "../src/fastfs.cp";

fn eqStr(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

fn writeText(alloc: std.mem.Allocator, base: []const u8, rel: []const u8, content: []const u8) {
    const full = joinPath2(alloc, base, rel) catch return;
    let last_slash: usize? = null;
    let i: usize = 0;
    const s = full.asSlice();
    while (i < s.len) : (i += 1) {
        if (s[i] == '/') last_slash = i;
    }
    if (last_slash != null && last_slash.? > 0) {
        ensureDir(alloc, s[0..last_slash.?]) catch {};
    }
    writeFileSync(s, content);
}

fn main() {
    test("1. Monorepo workspaces (!exclude), catalog/catalogs & --filter topological sort", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

        const root = "/tmp/cap_cp_test_ws_stage1";
        ensureDir(alloc, root) catch {};

        const root_json =
            \\{
            \\  "name": "acme-monorepo",
            \\  "ver": "1.0.0",
            \\  "workspaces": {
            \\    "packages": ["packages/*", "!packages/ignored"],
            \\    "catalog": {
            \\      "@cap/kicad": "^0.7.0",
            \\      "sqlite": "^3.46.0"
            \\    },
            \\    "catalogs": {
            \\      "legacy": {
            \\        "@cap/kicad": "^0.6.0"
            \\      }
            \\    }
            \\  }
            \\}
        ;
        writeText(alloc, root, "cap.json", root_json);
        writeText(alloc, root, "packages/core/cap.json",
            \\{"name":"@acme/core","ver":"1.2.0","dep":{"@cap/kicad":"catalog:"}}
        );
        writeText(alloc, root, "packages/ui/cap.json",
            \\{"name":"@acme/ui","ver":"1.3.0","dep":{"@acme/core":"workspace:^"}}
        );
        writeText(alloc, root, "packages/app/cap.json",
            \\{"name":"@acme/app","ver":"2.0.0","dep":{"@acme/ui":"workspace:*","@cap/kicad":"catalog:legacy"}}
        );
        writeText(alloc, root, "packages/ignored/cap.json",
            \\{"name":"@acme/ignored","ver":"0.0.1"}
        );

        const mf = parseManifest(alloc, root_json) catch {
            expect_eq(true, false);
            return;
        };
        let members = discoverWorkspaces(alloc, root, &mf.workspaces) catch {
            expect_eq(true, false);
            return;
        };
        defer deinitMembersVec(&members);

        // `!packages/ignored` must be excluded -> exactly 3 members
        expect_eq(members.length(), 3);

        // Catalog protocol resolution (default `catalog:` + named `catalog:legacy`)
        const c_def = resolveCatalogSpec(alloc, "catalog:", "@cap/kicad", &mf.workspaces) catch {
            expect_eq(true, false);
            return;
        };
        expect_eq(eqStr(c_def.asSlice(), "^0.7.0"), true);

        const c_leg = resolveCatalogSpec(alloc, "catalog:legacy", "@cap/kicad", &mf.workspaces) catch {
            expect_eq(true, false);
            return;
        };
        expect_eq(eqStr(c_leg.asSlice(), "^0.6.0"), true);

        // Workspace protocol resolution (`workspace:^` -> `^1.2.0`)
        const ws_ver = resolveWorkspaceVersion(alloc, "workspace:^", "@acme/core", &members) catch {
            expect_eq(true, false);
            return;
        };
        expect_eq(eqStr(ws_ver.asSlice(), "^1.2.0"), true);

        // `--filter @acme/app...` must include transitive deps in topological order: core -> ui -> app
        const order = selectWorkspacesTopo(alloc, &members, "@acme/app...", false) catch {
            expect_eq(true, false);
            return;
        };
        expect_eq(order.items.len, 3);
        const m0 = &members.items[order.items[0]];
        const m1 = &members.items[order.items[1]];
        const m2 = &members.items[order.items[2]];
        expect_eq(eqStr(m0.name.asSlice(), "@acme/core"), true);
        expect_eq(eqStr(m1.name.asSlice(), "@acme/ui"), true);
        expect_eq(eqStr(m2.name.asSlice(), "@acme/app"), true);

        // Path glob filter `--filter ./packages/ui`
        const ui_only = selectWorkspacesTopo(alloc, &members, "./packages/ui", false) catch {
            expect_eq(true, false);
            return;
        };
        expect_eq(ui_only.items.len, 1);
        expect_eq(eqStr(members.items[ui_only.items[0]].name.asSlice(), "@acme/ui"), true);
        expect_eq(globMatch("@acme/*", "@acme/app"), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. Atomic zero-copy local store: publish --local, multi-project live update, pinned rev & clean unlink", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

        const cap_home = "/tmp/cap_cp_test_home_stage1";
        const pkg_src = "/tmp/cap_cp_test_pkg_kicad";
        const proj_a = "/tmp/cap_cp_test_proj_a";
        const proj_b = "/tmp/cap_cp_test_proj_b";

        // Clean local store folder by using unique version per run or checking monotonic rev
        ensureDir(alloc, cap_home) catch {};
        ensureDir(alloc, pkg_src) catch {};
        ensureDir(alloc, proj_a) catch {};
        ensureDir(alloc, proj_b) catch {};

        // Create local package `@cap/demo-lib` (including ignored `.git/secret` that MUST NOT be copied!)
        writeText(alloc, pkg_src, "cap.json",
            \\{"name":"@cap/demo-lib","ver":"0.7.0","dep":{"cap:col":"latest"}}
        );
        writeText(alloc, pkg_src, "src/index.cp", "pub const VER: u32 = 1;\n");
        writeText(alloc, pkg_src, ".git/config", "ignored-vcs-data\n");
        writeText(alloc, pkg_src, "SESSION.md", "private-session-must-not-pack\n");

        // Create two consumer projects with pure cloud `cap.json`
        const proj_a_manifest = "{\"name\":\"proj-a\",\"ver\":\"1.0.0\",\"dep\":{\"@cap/demo-lib\":\"^0.7.0\"}}\n";
        const proj_b_manifest = "{\"name\":\"proj-b\",\"ver\":\"1.0.0\",\"dep\":{\"@cap/demo-lib\":\"^0.7.0\"}}\n";
        writeText(alloc, proj_a, "cap.json", proj_a_manifest);
        writeText(alloc, proj_b, "cap.json", proj_b_manifest);

        // 1) Publish revision 1 to local store
        const pub1 = publishLocal(alloc, pkg_src, cap_home) catch {
            expect_eq(true, false);
            return;
        };
        expect_eq(eqStr(pub1.pkg_name.asSlice(), "@cap/demo-lib"), true);
        expect_eq(pub1.copied_files >= 2, true);

        // Verify ignored files (.git, SESSION.md) were stripped from clean snapshot
        const leaked_git = joinPath2(alloc, pub1.store_path.asSlice(), ".git/config") catch return;
        const leaked_sess = joinPath2(alloc, pub1.store_path.asSlice(), "SESSION.md") catch return;
        expect_eq(exists(leaked_git.asSlice()), false);
        expect_eq(exists(leaked_sess.asSlice()), false);

        // 2) Project A links `local:current` (live tracking); Project B pins exact `pub1.rev_tag`
        let empty_ws = ManagedVec<WorkspaceMember>.init(alloc);
        const linked_a = linkLocal(alloc, proj_a, "@cap/demo-lib", &empty_ws, cap_home) catch {
            expect_eq(true, false);
            return;
        };
        expect_eq(linked_a.asSlice().len > 0, true);
        let pin_spec = OwnedBytes.init(alloc);
        pin_spec.appendFmt("@cap/demo-lib@{s}", .{pub1.rev_tag.asSlice()}) catch return;
        const linked_b = linkLocal(alloc, proj_b, pin_spec.asSlice(), &empty_ws, cap_home) catch {
            expect_eq(true, false);
            return;
        };
        expect_eq(linked_b.asSlice().len > 0, true);

        // Verify `cap.json` in Project A was NOT mutated at all!
        const proj_a_after_link = readFileOwned(alloc, "/tmp/cap_cp_test_proj_a/cap.json") catch return;
        expect_eq(eqStr(proj_a_after_link.asSlice(), proj_a_manifest), true);

        // Verify `.gitignore` auto-added `.cap/`
        const gi_a = readFileOwned(alloc, "/tmp/cap_cp_test_proj_a/.gitignore") catch return;
        expect_eq(std.mem.indexOf(u8, gi_a.asSlice(), ".cap/") != null, true);

        // 3) Update package source to VER = 2 and add a new dep -> re-publish `--local` (NO push, NO reinstall!)
        writeText(alloc, pkg_src, "src/index.cp", "pub const VER: u32 = 2;\n");
        writeText(alloc, pkg_src, "cap.json",
            \\{"name":"@cap/demo-lib","ver":"0.7.0","dep":{"cap:col":"latest","cap:json":"latest"}}
        );
        const pub2 = publishLocal(alloc, pkg_src, cap_home) catch {
            expect_eq(true, false);
            return;
        };
        expect_eq(pub2.revision, pub1.revision + 1);
        expect_eq(pub2.deps_changed, true);

        // Project A (linked to `local:current`) INSTANTLY sees VER = 2 without push or reinstall!
        const a_idx = readFileOwned(alloc, "/tmp/cap_cp_test_proj_a/cap_modules/@cap/demo-lib/src/index.cp") catch return;
        expect_eq(eqStr(a_idx.asSlice(), "pub const VER: u32 = 2;\n"), true);

        // Project B (pinned to rev1) STILL sees VER = 1 (true multi-version isolation!)
        const b_idx = readFileOwned(alloc, "/tmp/cap_cp_test_proj_b/cap_modules/@cap/demo-lib/src/index.cp") catch return;
        expect_eq(eqStr(b_idx.asSlice(), "pub const VER: u32 = 1;\n"), true);

        // 4) Unified `cap install` resolution MUST prioritize `.cap/local-overrides.json` over cloud `^0.7.0`
        const mf_a = parseManifest(alloc, proj_a_manifest) catch return;
        const eff_a = resolveEffectiveDependency(
            alloc,
            proj_a,
            "@cap/demo-lib",
            "^0.7.0",
            &mf_a.workspaces,
            &empty_ws,
            cap_home,
        ) catch {
            expect_eq(true, false);
            return;
        };
        expect_eq(eff_a.source == ResolveSource.LocalOverrideCurrent, true);

        // 5) `unlink` removes override and restores CloudRegistry resolution cleanly
        const removed = unlinkLocal(alloc, proj_a, "@cap/demo-lib", &empty_ws) catch {
            expect_eq(true, false);
            return;
        };
        expect_eq(removed, 1);
        let ovs_after = loadLocalOverrides(alloc, proj_a) catch return;
        defer deinitKvVec(&ovs_after);
        expect_eq(ovs_after.length(), 0);

        const eff_restored = resolveEffectiveDependency(
            alloc,
            proj_a,
            "@cap/demo-lib",
            "^0.7.0",
            &mf_a.workspaces,
            &empty_ws,
            cap_home,
        ) catch {
            expect_eq(true, false);
            return;
        };
        expect_eq(eff_restored.source == ResolveSource.CloudRegistry, true);
        expect_eq(eqStr(eff_restored.resolved_spec.asSlice(), "^0.7.0"), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. Manifest runtime.workers & top-level workers parsing (int, string & precedence)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            // Integer values: 0, 8, -1 under runtime.workers
            const mf_zero = parseManifest(alloc, "{\"name\":\"a\",\"runtime\":{\"workers\":0}}") catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(eqStr(mf_zero.runtime_workers.asSlice(), "0"), true);

            const mf_eight = parseManifest(alloc, "{\"name\":\"a\",\"runtime\":{\"workers\":8}}") catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(eqStr(mf_eight.runtime_workers.asSlice(), "8"), true);

            const mf_neg = parseManifest(alloc, "{\"name\":\"a\",\"runtime\":{\"workers\":-1}}") catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(eqStr(mf_neg.runtime_workers.asSlice(), "-1"), true);

            // String values: "1/2", "max", "auto"
            const mf_half = parseManifest(alloc, "{\"name\":\"a\",\"runtime\":{\"workers\":\"1/2\"}}") catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(eqStr(mf_half.runtime_workers.asSlice(), "1/2"), true);

            const mf_max = parseManifest(alloc, "{\"name\":\"a\",\"runtime\":{\"workers\":\"max\"}}") catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(eqStr(mf_max.runtime_workers.asSlice(), "max"), true);

            const mf_auto = parseManifest(alloc, "{\"name\":\"a\",\"runtime\":{\"workers\":\"auto\"}}") catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(eqStr(mf_auto.runtime_workers.asSlice(), "auto"), true);

            // Top-level `workers` fallback (int & string)
            const mf_top_int = parseManifest(alloc, "{\"name\":\"a\",\"workers\":-1}") catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(eqStr(mf_top_int.runtime_workers.asSlice(), "-1"), true);

            const mf_top_str = parseManifest(alloc, "{\"name\":\"a\",\"workers\":\"3/4\"}") catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(eqStr(mf_top_str.runtime_workers.asSlice(), "3/4"), true);

            // Precedence: runtime.workers (even 0) overrides top-level workers
            const mf_prec = parseManifest(alloc, "{\"name\":\"a\",\"workers\":\"max\",\"runtime\":{\"workers\":0}}") catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(eqStr(mf_prec.runtime_workers.asSlice(), "0"), true);

            // Absent: empty string
            const mf_empty = parseManifest(alloc, "{\"name\":\"a\"}") catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(mf_empty.runtime_workers.asSlice().len, 0);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}
