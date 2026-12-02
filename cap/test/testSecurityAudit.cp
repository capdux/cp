// Source: cp/cap/test/testSecurityAudit.cp
// Regression suite for cap:security 9-Gate Audit & SBOM Engine (audit.cp)

const std = @import("std");
import { test, expect_eq } from "cap:test";
import {
    AuditPolicy,
    AuditGate,
    AuditLicenseInfo,
    parseAuditPolicy,
    detectSpdxLicense,
    calcShannonEntropy,
    handleAuditScan,
    scanSource,
} from "cap:security";

fn main() {
    test("1. Clean MIT CP source passes all 9 gates with SPDX + SHA-256 SBOM", () => {
        const alloc: std.mem.Allocator = std.heap.page_allocator;
        const clean_src = "// SPDX-License-Identifier: MIT\nimport { HashAlg } from \"cap:crypto\";\npub fn add(a: i32, b: i32): i32 { return a + b; }\n";
        const report = scanSource(alloc, "strict", "demo-repo", "src/math.cp", clean_src) catch unreachable;
        defer alloc.free(report);
        expect_eq(std.mem.indexOf(u8, report, "\"passed\":true") != null, true);
        expect_eq(std.mem.indexOf(u8, report, "\"score\":100") != null, true);
        expect_eq(std.mem.indexOf(u8, report, "\"spdx_license\":\"MIT\"") != null, true);
        expect_eq(std.mem.indexOf(u8, report, "\"sbom_sha256\":\"") != null, true);
        expect_eq(std.mem.indexOf(u8, report, "\"failed_gates\":0") != null, true);
    });

    test("2. Copyleft GPL license rejected under strict policy and allowed with allow_gpl", () => {
        const alloc: std.mem.Allocator = std.heap.page_allocator;
        const gpl_src = "// SPDX-License-Identifier: GPL-3.0-only\npub fn run(): i32 { return 1; }\n";
        const lic = detectSpdxLicense(alloc, gpl_src) catch unreachable;
        defer alloc.free(lic.spdx);
        expect_eq(lic.is_copyleft, true);
        expect_eq(lic.has_explicit_spdx, true);

        const strict_rep = scanSource(alloc, "strict", "repo", "a.cp", gpl_src) catch unreachable;
        defer alloc.free(strict_rep);
        expect_eq(std.mem.indexOf(u8, strict_rep, "\"passed\":false") != null, true);

        const allow_rep = scanSource(alloc, "allow_gpl", "repo", "a.cp", gpl_src) catch unreachable;
        defer alloc.free(allow_rep);
        expect_eq(std.mem.indexOf(u8, allow_rep, "\"passed\":true") != null, true);
    });

    test("3. Shannon entropy & policy flag parsing helpers", () => {
        const low = calcShannonEntropy("aaaaaaaaaaaaaaaaaaaa");
        const high = calcShannonEntropy("aB3$kL9!pQ2@zX7#mN5%");
        expect_eq(low < 0.5, true);
        expect_eq(high > 4.0, true);

        const pol = parseAuditPolicy("allow_http,allow_spawn");
        expect_eq(pol.allow_http, true);
        expect_eq(pol.allow_spawn, true);
        expect_eq(pol.allow_gpl, false);
    });

    test("4. handleAuditScan raw payload API compatibility", () => {
        const alloc: std.mem.Allocator = std.heap.page_allocator;
        const raw = "// SPDX-License-Identifier: Apache-2.0\npub fn ok(): bool { return true; }\n";
        const report = handleAuditScan(alloc, raw) catch unreachable;
        defer alloc.free(report);
        expect_eq(std.mem.indexOf(u8, report, "\"passed\":true") != null, true);
        expect_eq(std.mem.indexOf(u8, report, "\"spdx_license\":\"Apache-2.0\"") != null, true);
    });
}
