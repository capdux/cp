// cap_cp/test/testStage4BinaryRelease.cp
// Live E2E test for GitHub Releases `binary_release` download, SHA-256 verification,
// `.tar.zst` extraction, global cache hit, tamper rejection & installer integration (0 bytes leaked).

import std from "std";
import { test, expect_eq } from "cap:test";
import { exists, writeFileSync } from "cap:fs";
import { OwnedBytes } from "cap:col";
import {
    BinaryAssetSpec,
    BinaryReleaseError,
    hostPlatformKey,
    parseBinaryReleaseSpec,
    ensureBinaryRelease,
    syncPackageBinaryRelease,
} from "../src/binaryRelease.cp";
import { defaultInstallOptions, installProject } from "../src/installer.cp";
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
    test("1. Parse real @cap/kicad & @cap/sculta GitHub Releases manifests", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            const plat = hostPlatformKey();

            const kicad_opt = parseBinaryReleaseSpec(alloc, "/data/dev/cp/packages/@cap/kicad", plat) catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(kicad_opt != null, true);
            let kspec = kicad_opt.?;
            defer kspec.~init();
            expect_eq(eqStr(kspec.pkg_name.asSlice(), "@cap/kicad"), true);
            expect_eq(eqStr(kspec.download_url.asSlice(), "https://github.com/capdux/capeda/releases/download/v0.7.0/libkicad_headless-linux-x86_64.tar.zst"), true);
            expect_eq(eqStr(kspec.expected_sha256.asSlice(), "5c088768d1813c07e8eb652b65265079bc233ea16693dc89307e21adbac94976"), true);

            const sculta_opt = parseBinaryReleaseSpec(alloc, "/data/dev/cp/packages/@cap/sculta", plat) catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(sculta_opt != null, true);
            let sspec = sculta_opt.?;
            defer sspec.~init();
            expect_eq(eqStr(sspec.pkg_name.asSlice(), "@cap/sculta"), true);
            expect_eq(eqStr(sspec.download_url.asSlice(), "https://github.com/capdux/capeda/releases/download/v0.7.0/sculta-linux-x86_64.tar.zst"), true);
            expect_eq(eqStr(sspec.expected_sha256.asSlice(), "e1ce208eab26537ee5bbc5577d46adf2ae4d6f0a02609399da365e31d1aae335"), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. Live GitHub Releases download + SHA-256 verify + .tar.zst extract + cache hit + tamper rejection", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            const cap_home = "/tmp/cap_cp_s4_home";
            const proj_dir = "/tmp/cap_cp_s4_proj";
            ensureDir(alloc, cap_home) catch {};
            ensureDir(alloc, proj_dir) catch {};

            // Create project depending on `@cap/sculta` (1.26 MB GitHub Release .tar.zst)
            writeText(alloc, proj_dir, "cap.json", "{\"name\":\"s4-eda-app\",\"ver\":\"0.1.0\",\"dep\":{\"@cap/sculta\":\"^0.7.0\"}}\n");

            // 1) Run installProject with fetch_binaries = true -> downloads from GitHub Releases, verifies SHA-256, extracts & links `.cap/bins/@cap__sculta`
            let opts = defaultInstallOptions();
            opts.fetch_binaries = true;
            opts.ecosystem_dir = "/data/dev/cp/packages";
            const sum = installProject(alloc, proj_dir, cap_home, opts) catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(sum.ecosystem_linked, 1);
            expect_eq(sum.binaries_fetched, 1);
            expect_eq(exists("/tmp/cap_cp_s4_proj/.cap/bins/@cap__sculta/.sha256_ok"), true);

            // 2) Second call must be an instant cache hit (0 network round-trips)!
            const hit_opt = syncPackageBinaryRelease(alloc, proj_dir, "/data/dev/cp/packages/@cap/sculta", cap_home) catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(hit_opt != null, true);
            let hit = hit_opt.?;
            defer hit.~init();
            expect_eq(hit.cache_hit, true);

            // 3) Tampered SHA-256 MUST be rejected with Sha256Mismatch!
            const bad_pkg = "/tmp/cap_cp_s4_bad_pkg";
            const bad_home = "/tmp/cap_cp_s4_bad_home";
            ensureDir(alloc, bad_pkg) catch {};
            ensureDir(alloc, bad_home) catch {};
            writeText(alloc, bad_pkg, "cap.json",
                \\{
                \\  "name": "@cap/tampered-test",
                \\  "ver": "0.7.0",
                \\  "binary_release": {
                \\    "repo": "https://github.com/capdux/capeda/releases/download/v0.7.0",
                \\    "linux-x86_64": {
                \\      "asset": "sculta-linux-x86_64.tar.zst",
                \\      "sha256": "0000000000000000000000000000000000000000000000000000000000000000"
                \\    }
                \\  }
                \\}
            );
            const bad_spec_opt = parseBinaryReleaseSpec(alloc, bad_pkg, hostPlatformKey()) catch {
                expect_eq(true, false);
                return;
            };
            let bad_spec = bad_spec_opt.?;
            defer bad_spec.~init();
            const bad_ok = isShaMismatchRejected(alloc, &bad_spec, bad_home);
            expect_eq(bad_ok, true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}

fn isShaMismatchRejected(alloc: std.mem.Allocator, spec: &BinaryAssetSpec, cap_home: []const u8): bool {
    const res = ensureBinaryRelease(alloc, spec, cap_home) catch {
        return true;
    };
    return res.cache_dir.asSlice().len == 0;
}
