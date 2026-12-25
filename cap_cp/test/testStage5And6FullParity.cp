// cap_cp/test/testStage5And6FullParity.cp
// Stage 5 & 6 Full-Parity E2E Verification (Strict-RAII, 0 bytes leaked):
// 1. Stage 5: `initProjectScaffold`, `saveCloudLogin`/`resolveCloudAuth`/`clearCloudLogin`,
//    `packPackageArchive` (.tar.zst + SHA-256), `explainWhyPackage`, `formatPackageInfo(@cap/kicad)`, `cleanProjectArtifacts`
// 2. Stage 6: Standalone `buildProjectNative` + `runTestFileNative` (directly orchestrates `cpc --emit-dir` + `zig build-exe`, ZERO legacy `cap`!)

import std from "std";
import { test, expect_eq } from "cap:test";
import { exists } from "cap:fs";
import { OwnedBytes } from "cap:col";
import {
    saveCloudLogin,
    clearCloudLogin,
    resolveCloudAuth,
    packPackageArchive,
    explainWhyPackage,
} from "../src/cloudRegistry.cp";
import {
    initProjectScaffold,
    cleanProjectArtifacts,
    formatPackageInfo,
} from "../src/projectOps.cp";
import {
    buildProjectNative,
    runTestFileNative,
} from "../src/nativeBuilder.cp";
import { ensureDir } from "../src/fastfs.cp";

fn eqStr(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

fn main() {
    test("1. Stage 5: init, auth (login/whoami/logout), pack (.tar.zst), why, info(@cap/kicad) & clean", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            const cap_home = "/tmp/cap_cp_s5_home";
            const proj_dir = "/tmp/cap_cp_s5_proj";
            const out_pack = "/tmp/cap_cp_s5_pack";
            ensureDir(alloc, cap_home) catch {};
            ensureDir(alloc, out_pack) catch {};

            // 1) `cap init` scaffold
            initProjectScaffold(alloc, proj_dir, "hello-s5", "app") catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(exists("/tmp/cap_cp_s5_proj/cap.json"), true);
            expect_eq(exists("/tmp/cap_cp_s5_proj/src/main.cp"), true);
            expect_eq(exists("/tmp/cap_cp_s5_proj/test/testMain.cp"), true);

            // 2) `cap login` -> `whoami` -> `logout`
            saveCloudLogin(alloc, cap_home, "https://capdux.org", "alice", "tok_secret_123") catch {
                expect_eq(true, false);
                return;
            };
            const auth_opt = resolveCloudAuth(alloc, proj_dir, cap_home, "") catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(auth_opt != null, true);
            let auth = auth_opt.?;
            defer auth.~init();
            expect_eq(eqStr(auth.username.asSlice(), "alice"), true);
            expect_eq(eqStr(auth.token.asSlice(), "tok_secret_123"), true);

            clearCloudLogin(alloc, cap_home) catch {};
            const after_logout = resolveCloudAuth(alloc, proj_dir, cap_home, "") catch null;
            expect_eq(after_logout == null, true);

            // 3) `cap pack` (.tar.zst + SHA-256)
            const packed = packPackageArchive(alloc, proj_dir, out_pack, false) catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(exists(packed.archive_path.asSlice()), true);
            expect_eq(packed.sha256.asSlice().len, 64);

            // 4) `cap why` & `cap info @cap/kicad`
            let why_txt = explainWhyPackage(alloc, proj_dir, "@cap/kicad") catch {
                expect_eq(true, false);
                return;
            };
            defer why_txt.~init();
            expect_eq(why_txt.asSlice().len > 0, true);

            let info_txt = formatPackageInfo(alloc, "/data/dev/cp", "@cap/kicad") catch {
                expect_eq(true, false);
                return;
            };
            defer info_txt.~init();
            expect_eq(std.mem.indexOf(u8, info_txt.asSlice(), "GitHub Releases binary_release") != null, true);

            // 5) `cap clean`
            const cleaned = cleanProjectArtifacts(alloc, proj_dir) catch false;
            expect_eq(cleaned, true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. Stage 6: Standalone nativeBuilder (buildProjectNative + runTestFileNative, ZERO legacy cap!)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            const proj_dir = "/tmp/cap_cp_s6_native";
            initProjectScaffold(alloc, proj_dir, "s6-native-app", "app") catch {
                expect_eq(true, false);
                return;
            };

            // 1) Native build (`cpc --emit-dir` + `zig build-exe`) -> produces `/tmp/cap_cp_s6_native/bin/s6-native-app`
            let bin_path = buildProjectNative(alloc, proj_dir, false, false, false) catch {
                expect_eq(true, false);
                return;
            };
            defer bin_path.~init();
            expect_eq(exists(bin_path.asSlice()), true);

            // 2) Native test execution (`cpc --emit-dir` + `zig build-exe` + execute testMain.cp)
            const test_ok = runTestFileNative(alloc, "/tmp/cap_cp_s6_native/test/testMain.cp", proj_dir) catch false;
            expect_eq(test_ok, true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}
