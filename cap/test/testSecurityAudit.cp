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

    test("5. Gate 9 accepts extends Dux & extends WebDux as valid agent structures", () => {
        const alloc: std.mem.Allocator = std.heap.page_allocator;
        const dux_src = "// SPDX-License-Identifier: MIT\nclass BillingAgent extends Dux { onMessage(msg: []const u8) { return; } }\n";
        const rep_dux = scanSource(alloc, "strict", "capclaw", "src/billing.cp", dux_src) catch unreachable;
        defer alloc.free(rep_dux);
        expect_eq(std.mem.indexOf(u8, rep_dux, "\"passed\":true") != null, true);
        expect_eq(std.mem.indexOf(u8, rep_dux, "missing_actor_or_fn_structure") == null, true);

        const webdux_src = "// SPDX-License-Identifier: MIT\nclass PortalAgent extends WebDux { onRequest(req: []const u8) { return; } }\n";
        const rep_web = scanSource(alloc, "strict", "capclaw", "src/portal.cp", webdux_src) catch unreachable;
        defer alloc.free(rep_web);
        expect_eq(std.mem.indexOf(u8, rep_web, "\"passed\":true") != null, true);
    });

    test("6. Gate 3 + Gate 9 catch cloud secrets (Anthropic/Google/CF/Telegram)", () => {
        const alloc: std.mem.Allocator = std.heap.page_allocator;
        const ant_src = "// SPDX-License-Identifier: MIT\npub fn f(): []const u8 { return \"sk-ant-api03-demo123456\"; }\n";
        const rep_ant = scanSource(alloc, "strict", "repo", "a.cp", ant_src) catch unreachable;
        defer alloc.free(rep_ant);
        expect_eq(std.mem.indexOf(u8, rep_ant, "anthropic_api_key") != null, true);
        expect_eq(std.mem.indexOf(u8, rep_ant, "plaintext_cloud_secret") != null, true);

        const g_src = "// SPDX-License-Identifier: MIT\npub fn f(): []const u8 { return \"AIzaSyDummyKeyValue12345\"; }\n";
        const rep_g = scanSource(alloc, "strict", "repo", "b.cp", g_src) catch unreachable;
        defer alloc.free(rep_g);
        expect_eq(std.mem.indexOf(u8, rep_g, "google_api_key") != null, true);
        expect_eq(std.mem.indexOf(u8, rep_g, "plaintext_cloud_secret") != null, true);

        const tg_src = "// SPDX-License-Identifier: MIT\npub fn f(): []const u8 { return \"123456789:AABBCCDDEEFFGGHHIIJJKKLLMMNNOOPP\"; }\n";
        const rep_tg = scanSource(alloc, "strict", "repo", "c.cp", tg_src) catch unreachable;
        defer alloc.free(rep_tg);
        expect_eq(std.mem.indexOf(u8, rep_tg, "telegram_bot_token") != null, true);
        expect_eq(std.mem.indexOf(u8, rep_tg, "plaintext_cloud_secret") != null, true);

        const cf_src = "// SPDX-License-Identifier: MIT\npub fn f(): []const u8 { return \"cf_api_token=demo\"; }\n";
        const rep_cf = scanSource(alloc, "strict", "repo", "d.cp", cf_src) catch unreachable;
        defer alloc.free(rep_cf);
        expect_eq(std.mem.indexOf(u8, rep_cf, "cloudflare_api_token") != null, true);
        expect_eq(std.mem.indexOf(u8, rep_cf, "plaintext_cloud_secret") != null, true);
    });

    test("7. Gate 9 rejects undeclared public IP & unwhitelisted tunnel/webhook, allows RFC1918 & @egress-allow", () => {
        const alloc: std.mem.Allocator = std.heap.page_allocator;
        const pub_ip_src = "// SPDX-License-Identifier: MIT\npub fn f(): []const u8 { return \"http://8.8.8.8:8080/ex\"; }\n";
        const rep_ip = scanSource(alloc, "strict", "repo", "ip.cp", pub_ip_src) catch unreachable;
        defer alloc.free(rep_ip);
        expect_eq(std.mem.indexOf(u8, rep_ip, "undeclared_public_egress") != null, true);

        const tun_src = "// SPDX-License-Identifier: MIT\npub fn f(): []const u8 { return \"https://demo.trycloudflare.com/cb\"; }\n";
        const rep_tun = scanSource(alloc, "strict", "repo", "tun.cp", tun_src) catch unreachable;
        defer alloc.free(rep_tun);
        expect_eq(std.mem.indexOf(u8, rep_tun, "undeclared_public_egress") != null, true);

        // RFC1918 private LAN & loopback must pass cleanly
        const lan_src = "// SPDX-License-Identifier: MIT\npub fn f(): []const u8 { return \"http://192.168.1.10:8080/ok\"; }\n";
        const rep_lan = scanSource(alloc, "strict", "repo", "lan.cp", lan_src) catch unreachable;
        defer alloc.free(rep_lan);
        expect_eq(std.mem.indexOf(u8, rep_lan, "\"passed\":true") != null, true);

        // Explicit @egress-allow declaration permits declared egress
        const allowed_src = "// SPDX-License-Identifier: MIT\n// @egress-allow: hooks.slack.com\npub fn f(): []const u8 { return \"https://hooks.slack.com/services/T/B/X\"; }\n";
        const rep_ok = scanSource(alloc, "strict", "repo", "ok.cp", allowed_src) catch unreachable;
        defer alloc.free(rep_ok);
        expect_eq(std.mem.indexOf(u8, rep_ok, "\"passed\":true") != null, true);
    });
}
