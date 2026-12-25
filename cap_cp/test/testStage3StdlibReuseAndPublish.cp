// cap_cp/test/testStage3StdlibReuseAndPublish.cp
// Verifies zero-wheel-reinvention reuse of Bun-derived `cap:pkg` & `cap:semver` stdlib
// and Monorepo cloud publish preflight (`workspace:^` + `catalog:` -> concrete Semver + `capdux.org` PUT URL).

import std from "std";
import { test, expect_eq } from "cap:test";
import { writeFileSync } from "cap:fs";
import { OwnedBytes } from "cap:col";
import { isCatalogProtocol, parseCatalogRef, matchFilterGlob } from "cap:pkg";
import { parseManifest } from "../src/manifest.cp";
import { discoverWorkspaces, deinitMembersVec } from "../src/workspace.cp";
import { prepareCloudPublishPlan } from "../src/cloudPublish.cp";
import { ensureDir, joinPath2 } from "../src/fastfs.cp";

fn eqStr(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

fn writeText(alloc: std.mem.Allocator, base: []const u8, rel: []const u8, content: []const u8) {
    let full = joinPath2(alloc, base, rel) catch return;
    defer full.~init();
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
    test("1. Direct reuse of Bun-derived cap:pkg (catalog, filter glob) & cloud publish protocol rewrite", () => {
        // Verify cap:pkg catalog & filter primitives directly
        expect_eq(isCatalogProtocol("catalog:"), true);
        expect_eq(isCatalogProtocol("catalog:eda"), true);
        expect_eq(isCatalogProtocol("^1.0.0"), false);

        const cref = parseCatalogRef("catalog:eda").?;
        expect_eq(eqStr(cref.catalog_name, "eda"), true);
        expect_eq(matchFilterGlob("packages/*", "packages/core", true), true);
        expect_eq(matchFilterGlob("packages/*", "apps/web", true), false);

        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            const root = "/tmp/cap_cp_s3_pub";
            ensureDir(alloc, root) catch {};

            const root_json =
                \\{
                \\  "name": "s3-mono",
                \\  "ver": "1.0.0",
                \\  "workspaces": {
                \\    "packages": ["packages/*"],
                \\    "catalog": {
                \\      "@cap/kicad": "^0.7.0"
                \\    },
                \\    "catalogs": {
                \\      "cad3d": {
                \\        "@cap/sculta": "^0.7.0"
                \\      }
                \\    }
                \\  }
                \\}
            ;
            writeText(alloc, root, "cap.json", root_json);
            writeText(alloc, root, "packages/core/cap.json",
                \\{"name":"@cap/eda-core","ver":"1.4.2","dep":{"@cap/kicad":"catalog:"}}
            );
            writeText(alloc, root, "packages/cli/cap.json",
                \\{"name":"@cap/eda-cli","ver":"1.5.0","dep":{"@cap/eda-core":"workspace:^","@cap/sculta":"catalog:cad3d","sqlite":"^3.46.0"}}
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

            const plan = prepareCloudPublishPlan(
                alloc,
                "/tmp/cap_cp_s3_pub/packages/cli",
                "https://capdux.org",
                &mf.workspaces,
                &members,
            ) catch {
                expect_eq(true, false);
                return;
            };

            expect_eq(eqStr(plan.pkg_name.asSlice(), "@cap/eda-cli"), true);
            expect_eq(eqStr(plan.version.asSlice(), "1.5.0"), true);
            expect_eq(eqStr(plan.put_url.asSlice(), "https://capdux.org/@cap%2feda-cli"), true);

            // Verify `workspace:^` -> `^1.4.2` and `catalog:cad3d` -> `^0.7.0`!
            expect_eq(plan.rewritten_deps.items.len, 3);
            let saw_core = false;
            let saw_sculta = false;
            let saw_sqlite = false;
            let i: usize = 0;
            while (i < plan.rewritten_deps.items.len) : (i += 1) {
                const d = &plan.rewritten_deps.items[i];
                if (eqStr(d.key.asSlice(), "@cap/eda-core")) {
                    expect_eq(eqStr(d.val.asSlice(), "^1.4.2"), true);
                    saw_core = true;
                } else if (eqStr(d.key.asSlice(), "@cap/sculta")) {
                    expect_eq(eqStr(d.val.asSlice(), "^0.7.0"), true);
                    saw_sculta = true;
                } else if (eqStr(d.key.asSlice(), "sqlite")) {
                    expect_eq(eqStr(d.val.asSlice(), "^3.46.0"), true);
                    saw_sqlite = true;
                }
            }
            expect_eq(saw_core, true);
            expect_eq(saw_sculta, true);
            expect_eq(saw_sqlite, true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}
