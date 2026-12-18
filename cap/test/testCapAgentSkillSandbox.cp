// End-to-end test suite for @cap/agent-skill-sandbox
// Covers 5 deep scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Global read-only skill catalog & zero-copy sharing across 1,000 tenants + install/upgrade/uninstall isolation
//   2. Least-privilege capability sandbox (`SkillPerm` bitmasks, `effective_perms`, `CapabilityDenied`,
//      exact & wildcard egress domain whitelisting, `EgressDomainDenied`, tenant global policy cap)
//   3. Deterministic dependency DAG resolution (`resolveInstallOrder`) with diamond graph & lexicographical tie-breaking
//   4. Missing dependency (`MissingDependency`) & cycle detection (`CycleDetected`: self-loop, 2-node, 3-node cycles)
//   5. RFC 8878 Zstd ("SKL1") tenant state archive compression ratio, tamper/tenant-mismatch rejection,
//      and cross-instance lossless restore

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    SKL_MAGIC,
    PERM_NONE,
    PERM_WORKSPACE_READ,
    PERM_WORKSPACE_WRITE,
    PERM_NETWORK_EGRESS,
    PERM_VAULT_READ,
    PERM_MCP_INVOKE,
    PERM_SCHEDULER,
    PERM_ALL,
    SkillError,
    SkillPerm,
    InstallAction,
    SkillManifestSpec,
    TenantSkillPolicy,
    SkillSandbox,
    computePayloadSha256Hex,
    isDomainAllowed,
    inspectStateHeader,
} from "@cap/agent-skill-sandbox";

fn seedCatalog(sb: *SkillSandbox): void! {
    const sha_core = computePayloadSha256Hex("skill:core-io:1.0.0");
    const sha_git1 = computePayloadSha256Hex("skill:git-ops:1.0.0");
    const sha_git2 = computePayloadSha256Hex("skill:git-ops:2.0.0");
    const sha_net = computePayloadSha256Hex("skill:net-fetch:1.0.0");
    const sha_rev = computePayloadSha256Hex("skill:code-review:1.0.0");
    const sha_pr = computePayloadSha256Hex("skill:pr-autopilot:1.0.0");

    const dom_github: []const []const u8 = &.{ "api.github.com", "*.githubusercontent.com" };
    const dom_net: []const []const u8 = &.{ "*.github.com", "docs.ziglang.org", "registry.cap.dev" };
    const deps_core: []const []const u8 = &.{ "core-io" };
    const deps_review: []const []const u8 = &.{ "git-ops", "net-fetch" };
    const deps_pr: []const []const u8 = &.{ "code-review", "git-ops" };

    * = sb.registerSkill(SkillManifestSpec {
        skill_id: "core-io",
        version: "1.0.0",
        sha256_hex: &sha_core,
        requested_perms: PERM_WORKSPACE_READ | PERM_WORKSPACE_WRITE,
        allowed_domains: &.{},
        deps: &.{},
    })?;

    * = sb.registerSkill(SkillManifestSpec {
        skill_id: "git-ops",
        version: "1.0.0",
        sha256_hex: &sha_git1,
        requested_perms: PERM_WORKSPACE_READ | PERM_WORKSPACE_WRITE | PERM_NETWORK_EGRESS,
        allowed_domains: dom_github,
        deps: deps_core,
    })?;

    * = sb.registerSkill(SkillManifestSpec {
        skill_id: "git-ops",
        version: "2.0.0",
        sha256_hex: &sha_git2,
        requested_perms: PERM_WORKSPACE_READ | PERM_WORKSPACE_WRITE | PERM_NETWORK_EGRESS | PERM_VAULT_READ,
        allowed_domains: dom_github,
        deps: deps_core,
    })?;

    * = sb.registerSkill(SkillManifestSpec {
        skill_id: "net-fetch",
        version: "1.0.0",
        sha256_hex: &sha_net,
        requested_perms: PERM_NETWORK_EGRESS | PERM_MCP_INVOKE,
        allowed_domains: dom_net,
        deps: deps_core,
    })?;

    * = sb.registerSkill(SkillManifestSpec {
        skill_id: "code-review",
        version: "1.0.0",
        sha256_hex: &sha_rev,
        requested_perms: PERM_WORKSPACE_READ | PERM_MCP_INVOKE,
        allowed_domains: &.{},
        deps: deps_review,
    })?;

    * = sb.registerSkill(SkillManifestSpec {
        skill_id: "pr-autopilot",
        version: "1.0.0",
        sha256_hex: &sha_pr,
        requested_perms: PERM_WORKSPACE_READ | PERM_WORKSPACE_WRITE | PERM_NETWORK_EGRESS | PERM_SCHEDULER,
        allowed_domains: dom_github,
        deps: deps_pr,
    })?;
}

test("1. @cap/agent-skill-sandbox — Global read-only catalog, zero-copy sharing across 1,000 tenants & lifecycle", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let sb = SkillSandbox.init(alloc);
        defer sb.deinit();

        seedCatalog(&sb)?;

        // Duplicate (skill_id, version) must be rejected
        const sha_dup = computePayloadSha256Hex("dup");
        const dup_res = sb.registerSkill(SkillManifestSpec {
            skill_id: "git-ops",
            version: "1.0.0",
            sha256_hex: &sha_dup,
            requested_perms: PERM_WORKSPACE_READ,
        });
        expect(std.meta.isError(dup_res));

        const global_git1 = sb.getSkillManifest("git-ops", "1.0.0")?;
        const global_git2 = sb.getSkillManifest("git-ops", "2.0.0")?;
        expect(std.mem.eql(u8, global_git1.version, "1.0.0"));
        expect(std.mem.eql(u8, global_git2.version, "2.0.0"));

        // Register 1,000 tenants and install git-ops@1.0.0 for every tenant
        const dom_allow: []const []const u8 = &.{ "api.github.com" };
        let tid_buf: [32]u8 = undefined;
        let i: usize = 0;
        while (i < 1000) {
            const tid = std.fmt.bufPrint(&tid_buf, "tenant-{d}", .{i}) catch unreachable;
            sb.registerTenant(tid)?;
            const res = sb.installForTenant(tid, "git-ops", "1.0.0", TenantSkillPolicy {
                allowed_perms: PERM_WORKSPACE_READ | PERM_NETWORK_EGRESS,
                allowed_domains: dom_allow,
                enabled: true,
                installed_at_ms: 1_700_000_000_000 + (i as i64),
            })?;
            expect(res.action == .Installed);
            expect_eq(res.effective_perms, PERM_WORKSPACE_READ | PERM_NETWORK_EGRESS);
            i += 1;
        }

        // Verify zero-copy pointer identity to global read-only manifest across distant tenants
        const v0 = sb.getInstalledSkill("tenant-0", "git-ops")?;
        const v999 = sb.getInstalledSkill("tenant-999", "git-ops")?;
        expect(v0.manifest.skill_id.ptr == global_git1.skill_id.ptr);
        expect(v999.manifest.skill_id.ptr == global_git1.skill_id.ptr);
        expect(v999.manifest.version.ptr == global_git1.version.ptr);
        expect(v999.manifest.allowed_domains.ptr == global_git1.allowed_domains.ptr);

        // Upgrade tenant-42 to git-ops@2.0.0 while tenant-999 remains on 1.0.0
        const upg = sb.installForTenant("tenant-42", "git-ops", "2.0.0", TenantSkillPolicy {
            allowed_perms: PERM_WORKSPACE_READ | PERM_VAULT_READ,
            allowed_domains: dom_allow,
            enabled: true,
            installed_at_ms: 1_700_000_999_000,
        })?;
        expect(upg.action == .Upgraded);
        expect(std.mem.eql(u8, upg.version, "2.0.0"));
        expect_eq(upg.effective_perms, PERM_WORKSPACE_READ | PERM_VAULT_READ);

        const v42 = sb.getInstalledSkill("tenant-42", "git-ops")?;
        expect(v42.manifest.version.ptr == global_git2.version.ptr);
        const v999_after = sb.getInstalledSkill("tenant-999", "git-ops")?;
        expect(std.mem.eql(u8, v999_after.version, "1.0.0"));

        // Uninstall from tenant-42 only
        const removed = sb.uninstallForTenant("tenant-42", "git-ops")?;
        expect(removed);
        expect_eq(sb.tenantInstalledCount("tenant-42")?, 0);
        expect_eq(sb.tenantInstalledCount("tenant-999")?, 1);

        const st = sb.stats();
        expect_eq(st.global_skill_version_count, 6);
        expect_eq(st.tenant_count, 1000);
        expect_eq(st.total_installations, 999);
    }

    expect(gpa.deinit() == .ok);
});

test("2. @cap/agent-skill-sandbox — Least-privilege capability sandbox & egress domain whitelisting", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let sb = SkillSandbox.init(alloc);
        defer sb.deinit();

        seedCatalog(&sb)?;
        sb.registerTenant("tenant-sec")?;

        // Format helper check
        const perm_obj = SkillPerm.fromMask(PERM_WORKSPACE_READ | PERM_NETWORK_EGRESS)?;
        const perm_label = perm_obj.format(alloc)?;
        defer alloc.free(perm_label);
        expect(std.mem.eql(u8, perm_label, "WORKSPACE_READ|NETWORK_EGRESS"));

        // net-fetch requests PERM_NETWORK_EGRESS | PERM_MCP_INVOKE,
        // manifest allows `*.github.com`, `docs.ziglang.org`, `registry.cap.dev`.
        // Tenant grants PERM_NETWORK_EGRESS | PERM_WORKSPACE_WRITE (WORKSPACE_WRITE is NOT requested by manifest!)
        // and tenant whitelist only allows `*.github.com` and `evil.example.com` (not in manifest!).
        const tenant_doms: []const []const u8 = &.{ "*.github.com", "evil.example.com" };
        const inst = sb.installForTenant("tenant-sec", "net-fetch", "1.0.0", TenantSkillPolicy {
            allowed_perms: PERM_NETWORK_EGRESS | PERM_WORKSPACE_WRITE,
            allowed_domains: tenant_doms,
            enabled: true,
        })?;

        // Effective perms = (NETWORK_EGRESS | MCP_INVOKE) & (NETWORK_EGRESS | WORKSPACE_WRITE) = NETWORK_EGRESS
        expect_eq(inst.effective_perms, PERM_NETWORK_EGRESS);

        // Allowed: NETWORK_EGRESS to api.github.com (matches *.github.com in both manifest & tenant)
        const grant = sb.checkCapability("tenant-sec", "net-fetch", PERM_NETWORK_EGRESS, "API.GitHub.COM")?;
        expect_eq(grant.effective_perms, PERM_NETWORK_EGRESS);
        expect_eq(grant.granted_perm, PERM_NETWORK_EGRESS);

        // Denied: MCP_INVOKE requested by manifest but NOT granted by tenant -> CapabilityDenied
        const err_mcp = sb.checkCapability("tenant-sec", "net-fetch", PERM_MCP_INVOKE, "");
        expect(err_mcp == SkillError.CapabilityDenied);

        // Denied: WORKSPACE_WRITE granted by tenant but NOT requested by manifest -> CapabilityDenied
        const err_write = sb.checkCapability("tenant-sec", "net-fetch", PERM_WORKSPACE_WRITE, "");
        expect(err_write == SkillError.CapabilityDenied);

        // Denied: domain in manifest (`docs.ziglang.org`) but NOT in tenant whitelist -> EgressDomainDenied
        const err_dom1 = sb.checkCapability("tenant-sec", "net-fetch", PERM_NETWORK_EGRESS, "docs.ziglang.org");
        expect(err_dom1 == SkillError.EgressDomainDenied);

        // Denied: domain in tenant whitelist (`evil.example.com`) but NOT in manifest -> EgressDomainDenied
        const err_dom2 = sb.checkCapability("tenant-sec", "net-fetch", PERM_NETWORK_EGRESS, "evil.example.com");
        expect(err_dom2 == SkillError.EgressDomainDenied);

        // Denied: bare domain `github.com` or spoofed `evilgithub.com` must NOT match `*.github.com`
        expect(!isDomainAllowed("github.com", tenant_doms));
        expect(!isDomainAllowed("evilgithub.com", tenant_doms));
        expect(!isDomainAllowed("api.github.com/evil", tenant_doms));
        const err_spoof = sb.checkCapability("tenant-sec", "net-fetch", PERM_NETWORK_EGRESS, "evilgithub.com");
        expect(err_spoof == SkillError.EgressDomainDenied);

        // Tenant global policy further caps permissions & domains
        const global_doms: []const []const u8 = &.{ "uploads.github.com" };
        sb.setTenantGlobalPolicy("tenant-sec", PERM_NETWORK_EGRESS, global_doms)?;
        const err_global_dom = sb.checkCapability("tenant-sec", "net-fetch", PERM_NETWORK_EGRESS, "api.github.com");
        expect(err_global_dom == SkillError.EgressDomainDenied);
        const ok_global_dom = sb.checkCapability("tenant-sec", "net-fetch", PERM_NETWORK_EGRESS, "uploads.github.com")?;
        expect(std.mem.eql(u8, ok_global_dom.matched_domain, "uploads.github.com"));

        // Disable skill -> SkillDisabled
        sb.setSkillEnabled("tenant-sec", "net-fetch", false)?;
        const err_disabled = sb.checkCapability("tenant-sec", "net-fetch", PERM_NETWORK_EGRESS, "uploads.github.com");
        expect(err_disabled == SkillError.SkillDisabled);
    }

    expect(gpa.deinit() == .ok);
});

test("3. @cap/agent-skill-sandbox — Deterministic dependency DAG topological resolution", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let sb = SkillSandbox.init(alloc);
        defer sb.deinit();

        seedCatalog(&sb)?;
        sb.registerTenant("tenant-a")?;
        sb.registerTenant("tenant-b")?;

        const p = TenantSkillPolicy { allowed_perms: PERM_ALL };

        // Tenant A installs in reverse / scrambled order
        * = sb.installForTenant("tenant-a", "pr-autopilot", "1.0.0", p)?;
        * = sb.installForTenant("tenant-a", "code-review", "1.0.0", p)?;
        * = sb.installForTenant("tenant-a", "net-fetch", "1.0.0", p)?;
        * = sb.installForTenant("tenant-a", "git-ops", "1.0.0", p)?;
        * = sb.installForTenant("tenant-a", "core-io", "1.0.0", p)?;

        // Tenant B installs in forward order
        * = sb.installForTenant("tenant-b", "core-io", "1.0.0", p)?;
        * = sb.installForTenant("tenant-b", "git-ops", "1.0.0", p)?;
        * = sb.installForTenant("tenant-b", "net-fetch", "1.0.0", p)?;
        * = sb.installForTenant("tenant-b", "code-review", "1.0.0", p)?;
        * = sb.installForTenant("tenant-b", "pr-autopilot", "1.0.0", p)?;

        let order_a = sb.resolveInstallOrder("tenant-a", alloc)?;
        defer order_a.deinit(alloc);
        let order_b = sb.resolveInstallOrder("tenant-b", alloc)?;
        defer order_b.deinit(alloc);

        // Expected deterministic order:
        //   0: core-io (in-degree 0)
        //   1: git-ops (unlocked with net-fetch; "git-ops" < "net-fetch")
        //   2: net-fetch
        //   3: code-review (depends on git-ops + net-fetch)
        //   4: pr-autopilot (depends on code-review + git-ops)
        expect_eq(order_a.len(), 5);
        expect_eq(order_b.len(), 5);

        const expected: [5][]const u8 = .{
            "core-io",
            "git-ops",
            "net-fetch",
            "code-review",
            "pr-autopilot",
        };
        let i: usize = 0;
        while (i < 5) {
            expect(std.mem.eql(u8, order_a.items[i].skill_id, expected[i]));
            expect(std.mem.eql(u8, order_b.items[i].skill_id, expected[i]));
            i += 1;
        }
    }

    expect(gpa.deinit() == .ok);
});

test("4. @cap/agent-skill-sandbox — MissingDependency & CycleDetected (self-loop, 2-node, 3-node)", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let sb = SkillSandbox.init(alloc);
        defer sb.deinit();

        seedCatalog(&sb)?;

        // Register cyclic skills in global catalog
        const sha = computePayloadSha256Hex("cyclic-skill");
        const dep_self: []const []const u8 = &.{ "self-loop" };
        const dep_b: []const []const u8 = &.{ "cyc-b" };
        const dep_a: []const []const u8 = &.{ "cyc-a" };
        const dep_y: []const []const u8 = &.{ "cyc-y" };
        const dep_z: []const []const u8 = &.{ "cyc-z" };
        const dep_x: []const []const u8 = &.{ "cyc-x" };

        * = sb.registerSkill(SkillManifestSpec { skill_id: "self-loop", version: "1.0.0", sha256_hex: &sha, deps: dep_self })?;
        * = sb.registerSkill(SkillManifestSpec { skill_id: "cyc-a", version: "1.0.0", sha256_hex: &sha, deps: dep_b })?;
        * = sb.registerSkill(SkillManifestSpec { skill_id: "cyc-b", version: "1.0.0", sha256_hex: &sha, deps: dep_a })?;
        * = sb.registerSkill(SkillManifestSpec { skill_id: "cyc-x", version: "1.0.0", sha256_hex: &sha, deps: dep_y })?;
        * = sb.registerSkill(SkillManifestSpec { skill_id: "cyc-y", version: "1.0.0", sha256_hex: &sha, deps: dep_z })?;
        * = sb.registerSkill(SkillManifestSpec { skill_id: "cyc-z", version: "1.0.0", sha256_hex: &sha, deps: dep_x })?;

        const p = TenantSkillPolicy { allowed_perms: PERM_WORKSPACE_READ };

        // Case A: MissingDependency (git-ops depends on core-io which is not installed)
        sb.registerTenant("t-missing")?;
        * = sb.installForTenant("t-missing", "git-ops", "1.0.0", p)?;
        const miss_res = sb.resolveInstallOrder("t-missing", alloc);
        expect(miss_res == SkillError.MissingDependency);

        // Case B: Self-loop cycle
        sb.registerTenant("t-self")?;
        * = sb.installForTenant("t-self", "self-loop", "1.0.0", p)?;
        const self_res = sb.resolveInstallOrder("t-self", alloc);
        expect(self_res == SkillError.CycleDetected);

        // Case C: 2-node cycle (cyc-a <-> cyc-b)
        sb.registerTenant("t-cyc2")?;
        * = sb.installForTenant("t-cyc2", "cyc-a", "1.0.0", p)?;
        * = sb.installForTenant("t-cyc2", "cyc-b", "1.0.0", p)?;
        const cyc2_res = sb.resolveInstallOrder("t-cyc2", alloc);
        expect(cyc2_res == SkillError.CycleDetected);

        // Case D: 3-node cycle (cyc-x -> cyc-y -> cyc-z -> cyc-x) alongside a valid root `core-io`
        sb.registerTenant("t-cyc3")?;
        * = sb.installForTenant("t-cyc3", "core-io", "1.0.0", p)?;
        * = sb.installForTenant("t-cyc3", "cyc-x", "1.0.0", p)?;
        * = sb.installForTenant("t-cyc3", "cyc-y", "1.0.0", p)?;
        * = sb.installForTenant("t-cyc3", "cyc-z", "1.0.0", p)?;
        const cyc3_res = sb.resolveInstallOrder("t-cyc3", alloc);
        expect(cyc3_res == SkillError.CycleDetected);
    }

    expect(gpa.deinit() == .ok);
});

test("5. @cap/agent-skill-sandbox — RFC 8878 Zstd (SKL1) archive, tamper guard & cross-instance lossless restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let sb_src = SkillSandbox.init(alloc);
        defer sb_src.deinit();
        seedCatalog(&sb_src)?;

        // Register 12 additional enterprise skills to exercise realistic Zstd compression
        const shared_doms: []const []const u8 = &.{
            "api.github.com",
            "*.githubusercontent.com",
            "registry.cap.dev",
            "docs.ziglang.org",
            "telemetry.capdux.internal",
        };
        const deps_core: []const []const u8 = &.{ "core-io" };
        let name_buf: [32]u8 = undefined;
        let k: usize = 0;
        while (k < 12) {
            const sname = std.fmt.bufPrint(&name_buf, "enterprise-skill-{d}", .{k}) catch unreachable;
            const sha = computePayloadSha256Hex(sname);
            * = sb_src.registerSkill(SkillManifestSpec {
                skill_id: sname,
                version: "1.2.0",
                sha256_hex: &sha,
                requested_perms: PERM_WORKSPACE_READ | PERM_NETWORK_EGRESS | PERM_MCP_INVOKE,
                allowed_domains: shared_doms,
                deps: deps_core,
            })?;
            k += 1;
        }

        sb_src.registerTenant("tenant-ent-01")?;
        sb_src.setTenantGlobalPolicy(
            "tenant-ent-01",
            PERM_WORKSPACE_READ | PERM_WORKSPACE_WRITE | PERM_NETWORK_EGRESS | PERM_MCP_INVOKE | PERM_SCHEDULER,
            shared_doms,
        )?;

        * = sb_src.installForTenant("tenant-ent-01", "core-io", "1.0.0", TenantSkillPolicy {
            allowed_perms: PERM_WORKSPACE_READ | PERM_WORKSPACE_WRITE,
            installed_at_ms: 1_700_000_000_001,
        })?;
        * = sb_src.installForTenant("tenant-ent-01", "git-ops", "2.0.0", TenantSkillPolicy {
            allowed_perms: PERM_WORKSPACE_READ | PERM_NETWORK_EGRESS,
            allowed_domains: &.{ "api.github.com", "*.githubusercontent.com" },
            installed_at_ms: 1_700_000_000_002,
        })?;
        * = sb_src.installForTenant("tenant-ent-01", "net-fetch", "1.0.0", TenantSkillPolicy {
            allowed_perms: PERM_NETWORK_EGRESS | PERM_MCP_INVOKE,
            allowed_domains: &.{ "registry.cap.dev", "docs.ziglang.org" },
            installed_at_ms: 1_700_000_000_003,
        })?;
        * = sb_src.installForTenant("tenant-ent-01", "code-review", "1.0.0", TenantSkillPolicy {
            allowed_perms: PERM_WORKSPACE_READ | PERM_MCP_INVOKE,
            installed_at_ms: 1_700_000_000_004,
        })?;

        let j: usize = 0;
        while (j < 12) {
            const sname = std.fmt.bufPrint(&name_buf, "enterprise-skill-{d}", .{j}) catch unreachable;
            * = sb_src.installForTenant("tenant-ent-01", sname, "1.2.0", TenantSkillPolicy {
                allowed_perms: PERM_WORKSPACE_READ | PERM_NETWORK_EGRESS,
                allowed_domains: shared_doms,
                enabled: (j != 5), // disable one skill to verify `enabled=false` roundtrip
                installed_at_ms: 1_700_000_001_000 + (j as i64),
            })?;
            j += 1;
        }

        // Export RFC 8878 Zstd ("SKL1") archive
        let archive = sb_src.exportTenantState("tenant-ent-01", alloc)?;
        defer archive.deinit(alloc);

        expect(std.mem.eql(u8, archive.bytes[0..4], SKL_MAGIC));
        expect_eq(archive.installed_count, 16);
        expect(archive.compressed_size < archive.raw_size);
        expect(archive.compression_ratio < 0.5);

        std.debug.print(
            "[SKL1 Zstd] raw={d}B compressed={d}B frame={d}B ratio={d:.3} ({d:.1}% saved)\n",
            .{
                archive.raw_size,
                archive.compressed_size,
                archive.bytes.len,
                archive.compression_ratio,
                (1.0 - archive.compression_ratio) * 100.0,
            },
        );

        // Verify header inspection
        const hdr = inspectStateHeader(archive.bytes)?;
        expect_eq(hdr.raw_size as usize, archive.raw_size);
        expect_eq(hdr.compressed_size as usize, archive.compressed_size);
        expect_eq(hdr.raw_checksum, archive.raw_checksum);
        expect_eq(hdr.frame_checksum, archive.frame_checksum);

        // Tamper detection: flipping 1 byte in compressed payload must fail with ChecksumMismatch
        let tampered = alloc.dupe(u8, archive.bytes) catch unreachable;
        defer alloc.free(tampered);
        tampered[tampered.len - 1] ^= 0x5A;
        const tamper_hdr = inspectStateHeader(tampered);
        expect(tamper_hdr == SkillError.ChecksumMismatch);

        // Restore into a brand-new SkillSandbox instance with the same global catalog
        let sb_dst = SkillSandbox.init(alloc);
        defer sb_dst.deinit();
        seedCatalog(&sb_dst)?;
        let m: usize = 0;
        while (m < 12) {
            const sname = std.fmt.bufPrint(&name_buf, "enterprise-skill-{d}", .{m}) catch unreachable;
            const sha = computePayloadSha256Hex(sname);
            * = sb_dst.registerSkill(SkillManifestSpec {
                skill_id: sname,
                version: "1.2.0",
                sha256_hex: &sha,
                requested_perms: PERM_WORKSPACE_READ | PERM_NETWORK_EGRESS | PERM_MCP_INVOKE,
                allowed_domains: shared_doms,
                deps: deps_core,
            })?;
            m += 1;
        }

        // Cross-tenant import must fail with TenantMismatch
        const wrong_tenant = sb_dst.importTenantState("tenant-other", archive.bytes);
        expect(wrong_tenant == SkillError.TenantMismatch);

        // Lossless restore
        const report = sb_dst.importTenantState("tenant-ent-01", archive.bytes)?;
        expect_eq(report.installed_count, 16);
        expect_eq(report.raw_size, archive.raw_size);
        expect_eq(sb_dst.tenantInstalledCount("tenant-ent-01")?, 16);

        // Verify capabilities, disabled flag, and DAG order match 100% after restore
        const grant_git = sb_dst.checkCapability("tenant-ent-01", "git-ops", PERM_NETWORK_EGRESS, "api.github.com")?;
        expect(std.mem.eql(u8, grant_git.version, "2.0.0"));
        const disabled_check = sb_dst.checkCapability("tenant-ent-01", "enterprise-skill-5", PERM_WORKSPACE_READ, "");
        expect(disabled_check == SkillError.SkillDisabled);
        const denied_vault = sb_dst.checkCapability("tenant-ent-01", "git-ops", PERM_VAULT_READ, "");
        expect(denied_vault == SkillError.CapabilityDenied);

        let order_dst = sb_dst.resolveInstallOrder("tenant-ent-01", alloc)?;
        defer order_dst.deinit(alloc);
        expect_eq(order_dst.len(), 16);
        expect(std.mem.eql(u8, order_dst.items[0].skill_id, "core-io"));
        expect(std.mem.eql(u8, order_dst.items[order_dst.len() - 1].skill_id, "code-review"));
    }

    expect(gpa.deinit() == .ok);
});
