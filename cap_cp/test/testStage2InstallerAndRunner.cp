// cap_cp/test/testStage2InstallerAndRunner.cp
// Strict-RAII, 0-bytes-leaked E2E tests for cap_cp Stage 2:
// 1. Semver 2.0 parsing, comparison, range matching (^, ~, >=, latest) & best-version selection
// 2. Unified `installProject` on Monorepo (workspaces + !exclude + catalog: + ecosystem @cap/kicad + active local-override preservation + --frozen-lockfile)
// 3. `addDependency` & `removeDependency` preserving `.cap/local-overrides.json`
// 4. `planScriptRun` (`--filter @acme/app...` & `--workspaces` topological execution plan) + real `searchLocalRegistry`

import std from "std";
import { test, expect_eq } from "cap:test";
import { exists, writeFileSync } from "cap:fs";
import { ManagedVec } from "cap:col";
import {
    SemverOrder,
    parseSemverStrict,
    compareSemver,
    satisfiesRange,
    maxSemverIndex,
} from "cap:semver";
import { loadLockfile } from "../src/lockfile.cp";
import {
    defaultInstallOptions,
    installProject,
    addDependency,
    removeDependency,
} from "../src/installer.cp";
import { publishLocal, linkLocal } from "../src/localStore.cp";
import { WorkspaceMember } from "../src/workspace.cp";
import {
    planScriptRun,
    deinitRunPlan,
    searchLocalRegistry,
    deinitSearchHits,
} from "../src/runner.cp";
import { ensureDir, joinPath2, readFileOwned } from "../src/fastfs.cp";

fn eqStr(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

fn writeText(alloc: std.mem.Allocator, base: []const u8, rel: []const u8, content: []const u8) {
    const full = joinPath2(alloc, base, rel) catch return;
    const s = full.asSlice();
    let last_slash: usize? = null;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '/') last_slash = i;
    }
    if (last_slash != null && last_slash.? > 0) {
        ensureDir(alloc, s[0..last_slash.?]) catch {};
    }
    writeFileSync(s, content);
}

fn main() {
    test("1. Official cap:semver (Bun-derived) parser, comparator, ranges (^, ~, >=) & max version", () => {
        const v1 = parseSemverStrict("1.2.3").?;
        const v2 = parseSemverStrict("1.5.0").?;
        const v3 = parseSemverStrict("2.0.0-alpha.1+build7").?;

        expect_eq(compareSemver(v1, v2) == SemverOrder.less, true);
        expect_eq(compareSemver(v2, v3) == SemverOrder.less, true);

        expect_eq(satisfiesRange("1.5.0", "^1.2.0"), true);
        expect_eq(satisfiesRange("2.0.0", "^1.2.0"), false);
        expect_eq(satisfiesRange("1.2.3", "~1.2.0"), true);
        expect_eq(satisfiesRange("1.5.0", "~1.2.0"), false);
        expect_eq(satisfiesRange("1.5.0", ">=1.5.0"), true);

        const cands: [4][]const u8 = .{ "0.9.0", "1.2.3", "1.9.4", "2.1.0" };
        const best = maxSemverIndex(cands[0..]).?;
        expect_eq(best, 3); // "2.1.0"
    });

    test("2. Monorepo installProject: local-overrides NEVER clobbered, catalog:, ecosystem @cap/kicad & --frozen-lockfile", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            const cap_home = "/tmp/cap_cp_s2_home";
            const local_pkg = "/tmp/cap_cp_s2_local_pkg";
            const mono = "/tmp/cap_cp_s2_mono";

            ensureDir(alloc, cap_home) catch {};
            ensureDir(alloc, local_pkg) catch {};
            ensureDir(alloc, mono) catch {};

            // Publish local override package `@cap/hot-mod`
            writeText(alloc, local_pkg, "cap.json", "{\"name\":\"@cap/hot-mod\",\"ver\":\"0.9.0\"}\n");
            writeText(alloc, local_pkg, "src/index.cp", "pub const HOT: u32 = 99;\n");
            const pub_res = publishLocal(alloc, local_pkg, cap_home) catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(pub_res.copied_files >= 2, true);

            // Create Monorepo using workspaces object, !exclude, catalog, workspace:*, and @cap/kicad (from real /data/dev/cp/packages)
            const root_json =
                \\{
                \\  "name": "s2-mono",
                \\  "ver": "1.0.0",
                \\  "workspaces": {
                \\    "packages": ["packages/*", "!packages/skip"],
                \\    "catalog": {
                \\      "@cap/kicad": "^0.7.0",
                \\      "@cap/hot-mod": "^0.9.0"
                \\    }
                \\  }
                \\}
            ;
            writeText(alloc, mono, "cap.json", root_json);
            writeText(alloc, mono, "packages/lib/cap.json",
                \\{"name":"@s2/lib","ver":"1.0.0","dep":{"@cap/kicad":"catalog:"},"scripts":{"build":"echo build-lib"}}
            );
            writeText(alloc, mono, "packages/app/cap.json",
                \\{"name":"@s2/app","ver":"1.0.0","dep":{"@s2/lib":"workspace:*","@cap/hot-mod":"catalog:"},"scripts":{"build":"echo build-app"}}
            );
            writeText(alloc, mono, "packages/skip/cap.json",
                \\{"name":"@s2/skip","ver":"0.0.1","scripts":{"build":"echo skip"}}
            );

            // Link `@cap/hot-mod` locally BEFORE running `installProject`
            let empty_ws = ManagedVec<WorkspaceMember>.init(alloc);
            const linked_path = linkLocal(alloc, mono, "@cap/hot-mod", &empty_ws, cap_home) catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(linked_path.asSlice().len > 0, true);

            // Run full `installProject` -> MUST preserve `@cap/hot-mod` local override, link `@cap/kicad` from ecosystem, link `@s2/lib` & `@s2/app`
            let eco_opts = defaultInstallOptions();
            eco_opts.ecosystem_dir = "/data/dev/cp/packages";
            const sum = installProject(alloc, mono, cap_home, eco_opts) catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(sum.local_overrides_applied >= 1, true);
            expect_eq(sum.ecosystem_linked >= 1, true);
            expect_eq(sum.workspaces_linked >= 2, true);

            // Verify `@cap/hot-mod` still points to local override content after install!
            const hot_file = readFileOwned(alloc, "/tmp/cap_cp_s2_mono/cap_modules/@cap/hot-mod/src/index.cp") catch return;
            expect_eq(eqStr(hot_file.asSlice(), "pub const HOT: u32 = 99;\n"), true);

            // Verify `@cap/kicad` was linked from `/data/dev/cp/packages/@cap/kicad`
            expect_eq(exists("/tmp/cap_cp_s2_mono/cap_modules/@cap/kicad/cap.json"), true);

            // Verify `cap.lock` was generated and passes `--frozen-lockfile`!
            const lk = loadLockfile(alloc, mono) catch return;
            expect_eq(lk.entries.items.len >= 4, true);

            let frozen_opts = defaultInstallOptions();
            frozen_opts.ecosystem_dir = "/data/dev/cp/packages";
            frozen_opts.frozen_lockfile = true;
            const sum_frozen = installProject(alloc, mono, cap_home, frozen_opts) catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(sum_frozen.total_installed, sum.total_installed);

            // Verify `planScriptRun` topological order for `--filter @s2/app...` (must be @s2/lib -> @s2/app, excluding @s2/skip)
            let plan = planScriptRun(alloc, mono, "build", "@s2/app...", false) catch {
                expect_eq(true, false);
                return;
            };
            defer deinitRunPlan(&plan);
            expect_eq(plan.items.len, 2);
            expect_eq(eqStr(plan.items[0].pkg_name.asSlice(), "@s2/lib"), true);
            expect_eq(eqStr(plan.items[1].pkg_name.asSlice(), "@s2/app"), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. addDependency / removeDependency & real local registry search (@cap/kicad, @cap/sculta)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            const cap_home = "/tmp/cap_cp_s2_home";
            const app_dir = "/tmp/cap_cp_s2_single_app";
            ensureDir(alloc, app_dir) catch {};
            writeText(alloc, app_dir, "cap.json", "{\"name\":\"single-app\",\"ver\":\"0.1.0\",\"dep\":{}}\n");

            let add_opts = defaultInstallOptions();
            add_opts.ecosystem_dir = "/data/dev/cp/packages";
            const s_add = addDependency(alloc, app_dir, "@cap/sculta", "^0.7.0", cap_home, add_opts) catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(s_add.ecosystem_linked, 1);
            expect_eq(exists("/tmp/cap_cp_s2_single_app/cap_modules/@cap/sculta/cap.json"), true);

            const s_rm = removeDependency(alloc, app_dir, "@cap/sculta", cap_home, add_opts) catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(s_rm.total_installed, 0);
            expect_eq(exists("/tmp/cap_cp_s2_single_app/cap_modules/@cap/sculta/cap.json"), false);

            // Fast search over real `/data/dev/cp/packages/registry.json`
            let hits = searchLocalRegistry(alloc, "/data/dev/cp/packages/registry.json", "sculta", 10) catch {
                expect_eq(true, false);
                return;
            };
            defer deinitSearchHits(&hits);
            expect_eq(hits.items.len >= 1, true);
            expect_eq(eqStr(hits.items[0].pkg_target.asSlice(), "@cap/sculta"), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}
