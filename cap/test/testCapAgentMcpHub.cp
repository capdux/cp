// End-to-end test suite for @cap/agent-mcp-hub
// Covers 5 deep scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Shared read-only tool schema pool & zero-copy isolation across 1,000 tenants
//   2. 3-tier risk gate (`ReadOnly`/`Mutating`/`Destructive`), allowlist/denylist,
//      per-tool switches, and HITL escalation (`Allow`/`RequireHitl`/`DenyPolicy`)
//   3. Per-minute sliding/fixed-window rate limiting (`max_calls_per_min`) & window reset
//   4. Standard MCP JSON-RPC 2.0 codec (`encodeToolsListResponse`, `encodeToolCallRequest`,
//      `parseToolCallRequest`, `encodeJsonRpcError`) with strict tenant visibility filtering
//   5. RFC 8878 Zstd ("MCP1") tenant snapshot compression ratio, corruption/mismatch
//      rejection, and cross-instance restore with automatic shared-server remapping

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    MCP_MAGIC,
    McpError,
    ToolRiskLevel,
    AuthDecisionKind,
    McpServerSpec,
    McpToolSpec,
    TenantRiskPolicy,
    McpHub,
    encodeToolCallRequest,
    encodeJsonRpcError,
    parseToolCallRequest,
    inspectSnapshotHeader,
} from "@cap/agent-mcp-hub";

fn seedPublicCatalog(hub: *McpHub): void! {
    * = hub.registerSharedServer(McpServerSpec {
        name: "filesystem",
        version: "1.2.0",
        description: "Sandboxed workspace filesystem MCP server",
    })?;
    * = hub.registerSharedServer(McpServerSpec {
        name: "github",
        version: "2.0.1",
        description: "GitHub repository and pull request MCP server",
    })?;
    * = hub.registerSharedServer(McpServerSpec {
        name: "postgres",
        version: "1.4.0",
        description: "PostgreSQL query and schema inspection MCP server",
    })?;

    * = hub.registerSharedTool("filesystem", McpToolSpec {
        name: "filesystem/read_file",
        description: "Read a UTF-8 file from the tenant workspace",
        input_schema_json: "{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"maxBytes\":{\"type\":\"integer\"}},\"required\":[\"path\"]}",
        risk_level: .ReadOnly,
    })?;
    * = hub.registerSharedTool("filesystem", McpToolSpec {
        name: "filesystem/write_file",
        description: "Write or overwrite a file in the tenant workspace",
        input_schema_json: "{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"content\":{\"type\":\"string\"}},\"required\":[\"path\",\"content\"]}",
        risk_level: .Mutating,
    })?;
    * = hub.registerSharedTool("filesystem", McpToolSpec {
        name: "filesystem/delete_tree",
        description: "Recursively delete a directory tree inside the workspace",
        input_schema_json: "{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"force\":{\"type\":\"boolean\"}},\"required\":[\"path\"]}",
        risk_level: .Destructive,
    })?;

    * = hub.registerSharedTool("github", McpToolSpec {
        name: "github/list_prs",
        description: "List open pull requests for a repository",
        input_schema_json: "{\"type\":\"object\",\"properties\":{\"repo\":{\"type\":\"string\"},\"state\":{\"type\":\"string\"}},\"required\":[\"repo\"]}",
        risk_level: .ReadOnly,
    })?;
    * = hub.registerSharedTool("github", McpToolSpec {
        name: "github/create_pr",
        description: "Open a new pull request against the target branch",
        input_schema_json: "{\"type\":\"object\",\"properties\":{\"repo\":{\"type\":\"string\"},\"title\":{\"type\":\"string\"},\"head\":{\"type\":\"string\"},\"base\":{\"type\":\"string\"}},\"required\":[\"repo\",\"title\",\"head\",\"base\"]}",
        risk_level: .Mutating,
    })?;
    * = hub.registerSharedTool("github", McpToolSpec {
        name: "github/force_push",
        description: "Force-push a branch ref to remote repository",
        input_schema_json: "{\"type\":\"object\",\"properties\":{\"repo\":{\"type\":\"string\"},\"branch\":{\"type\":\"string\"}},\"required\":[\"repo\",\"branch\"]}",
        risk_level: .Destructive,
    })?;

    * = hub.registerSharedTool("postgres", McpToolSpec {
        name: "postgres/select_query",
        description: "Execute a read-only SELECT query with row limit",
        input_schema_json: "{\"type\":\"object\",\"properties\":{\"sql\":{\"type\":\"string\"},\"limit\":{\"type\":\"integer\"}},\"required\":[\"sql\"]}",
        risk_level: .ReadOnly,
    })?;
    * = hub.registerSharedTool("postgres", McpToolSpec {
        name: "postgres/drop_table",
        description: "Drop a table from the connected PostgreSQL database",
        input_schema_json: "{\"type\":\"object\",\"properties\":{\"table\":{\"type\":\"string\"},\"cascade\":{\"type\":\"boolean\"}},\"required\":[\"table\"]}",
        risk_level: .Destructive,
    })?;
}

test("1. @cap/agent-mcp-hub — Shared read-only schema pool & zero-copy isolation across 1,000 tenants", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = McpHub.init(alloc);
        defer hub.deinit();

        seedPublicCatalog(&hub)?;
        const base_stats = hub.hubStats();
        expect_eq(base_stats.shared_server_count, 3 as usize);
        expect_eq(base_stats.shared_tool_count, 8 as usize);
        expect(base_stats.shared_schema_bytes > 800).toBe(true);

        // Guard checks
        expect(hub.registerSharedServer(McpServerSpec { name: "" }) == McpError.EmptyServerName).toBe(true);
        expect(hub.registerSharedServer(McpServerSpec { name: "filesystem" }) == McpError.DuplicateServer).toBe(true);
        expect(hub.registerSharedTool("filesystem", McpToolSpec {
            name: "filesystem/bad_schema",
            input_schema_json: "not-json",
        }) == McpError.InvalidSchemaJson).toBe(true);

        // Bind 1,000 tenants to shared servers without duplicating schemas
        let i: usize = 0;
        while (i < 1000) {
            let tid_buf: [32]u8 = undefined;
            const tid = std.fmt.bufPrint(&tid_buf, "tenant-{d}", .{i}) catch unreachable;
            * = hub.registerTenant(tid, TenantRiskPolicy {
                max_calls_per_min: 100,
                destructive_requires_hitl: true,
            })?;
            hub.bindSharedServer(tid, "filesystem")?;
            if ((i % 2) == 0) {
                hub.bindSharedServer(tid, "github")?;
            }
            i += 1;
        }

        const after_stats = hub.hubStats();
        expect_eq(after_stats.tenant_count, 1000 as usize);
        // Shared schema pool size stays 100% invariant regardless of tenant count
        expect_eq(after_stats.shared_tool_count, base_stats.shared_tool_count);
        expect_eq(after_stats.shared_schema_bytes, base_stats.shared_schema_bytes);

        // Register a private custom tool only on tenant-0
        * = hub.registerPrivateTool("tenant-0", McpToolSpec {
            name: "corp/approve_expense",
            description: "Approve an internal corporate expense report",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"report_id\":{\"type\":\"string\"}},\"required\":[\"report_id\"]}",
            risk_level: .Mutating,
        })?;

        // tenant-0 can call its private tool and github; tenant-1 cannot call either
        const d0_priv = hub.authorizeCall("tenant-0", "corp/approve_expense", 1_700_000_000_000)?;
        expect(d0_priv.kind == .Allow).toBe(true);
        expect(d0_priv.is_private).toBe(true);
        expect(std.mem.eql(u8, d0_priv.server_name, "private")).toBe(true);

        const d1_priv = hub.authorizeCall("tenant-1", "corp/approve_expense", 1_700_000_000_000)?;
        expect(d1_priv.kind == .DenyPolicy).toBe(true);
        expect(std.mem.eql(u8, d1_priv.reason, "tool_not_bound")).toBe(true);

        const d1_gh = hub.authorizeCall("tenant-1", "github/list_prs", 1_700_000_000_000)?;
        expect(d1_gh.kind == .DenyPolicy).toBe(true);

        // Unbinding github from tenant-0 immediately revokes access
        expect(hub.unbindSharedServer("tenant-0", "github")?).toBe(true);
        const d0_gh_after = hub.authorizeCall("tenant-0", "github/list_prs", 1_700_000_000_100)?;
        expect(d0_gh_after.kind == .DenyPolicy).toBe(true);

        // Deleting tenant-1 leaves shared pool & other tenants intact
        expect(hub.deleteTenant("tenant-1")).toBe(true);
        expect(hub.deleteTenant("tenant-1")).toBe(false);
        expect_eq(hub.hubStats().tenant_count, 999 as usize);
        expect_eq(hub.hubStats().shared_schema_bytes, base_stats.shared_schema_bytes);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("2. @cap/agent-mcp-hub — 3-tier risk gate, allowlist/denylist & HITL escalation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = McpHub.init(alloc);
        defer hub.deinit();

        seedPublicCatalog(&hub)?;

        // Tenant A: strict enterprise policy (Mutating -> HITL, Destructive -> Hard Deny)
        * = hub.registerTenant("tenant-strict", TenantRiskPolicy {
            enabled: true,
            allow_read_only: true,
            mutating_requires_hitl: true,
            destructive_requires_hitl: true,
            deny_destructive: true,
            use_allowlist: false,
            max_calls_per_min: 60,
        })?;
        hub.bindSharedServer("tenant-strict", "filesystem")?;
        hub.bindSharedServer("tenant-strict", "postgres")?;
        hub.denyTool("tenant-strict", "postgres/select_query")?;

        const t0: i64 = 1_700_000_100_000;
        const r_read = hub.authorizeCall("tenant-strict", "filesystem/read_file", t0)?;
        expect(r_read.kind == .Allow).toBe(true);
        expect(r_read.risk_level == .ReadOnly).toBe(true);

        const r_mut = hub.authorizeCall("tenant-strict", "filesystem/write_file", t0)?;
        expect(r_mut.kind == .RequireHitl).toBe(true);
        expect(r_mut.risk_level == .Mutating).toBe(true);
        expect(std.mem.eql(u8, r_mut.reason, "mutating_requires_hitl")).toBe(true);

        const r_dest = hub.authorizeCall("tenant-strict", "filesystem/delete_tree", t0)?;
        expect(r_dest.kind == .DenyPolicy).toBe(true);
        expect(r_dest.risk_level == .Destructive).toBe(true);
        expect(std.mem.eql(u8, r_dest.reason, "destructive_denied")).toBe(true);

        const r_denied_sql = hub.authorizeCall("tenant-strict", "postgres/select_query", t0)?;
        expect(r_denied_sql.kind == .DenyPolicy).toBe(true);
        expect(std.mem.eql(u8, r_denied_sql.reason, "tool_in_denylist")).toBe(true);

        // Tenant B: Allowlist mode + Destructive requires HITL
        * = hub.registerTenant("tenant-allowlist", TenantRiskPolicy {
            enabled: true,
            allow_read_only: true,
            mutating_requires_hitl: false,
            destructive_requires_hitl: true,
            deny_destructive: false,
            use_allowlist: true,
            max_calls_per_min: 30,
        })?;
        hub.bindSharedServer("tenant-allowlist", "github")?;
        hub.allowTool("tenant-allowlist", "github/list_prs")?;
        hub.allowTool("tenant-allowlist", "github/force_push")?;

        const b_unlisted = hub.authorizeCall("tenant-allowlist", "github/create_pr", t0)?;
        expect(b_unlisted.kind == .DenyPolicy).toBe(true);
        expect(std.mem.eql(u8, b_unlisted.reason, "tool_not_in_allowlist")).toBe(true);

        const b_list = hub.authorizeCall("tenant-allowlist", "github/list_prs", t0)?;
        expect(b_list.kind == .Allow).toBe(true);

        const b_force = hub.authorizeCall("tenant-allowlist", "github/force_push", t0)?;
        expect(b_force.kind == .RequireHitl).toBe(true);
        expect(std.mem.eql(u8, b_force.reason, "destructive_requires_hitl")).toBe(true);

        // Per-tenant tool disable toggle
        hub.setTenantToolDisabled("tenant-allowlist", "github/list_prs", true)?;
        const b_disabled = hub.authorizeCall("tenant-allowlist", "github/list_prs", t0)?;
        expect(b_disabled.kind == .DenyPolicy).toBe(true);
        expect(std.mem.eql(u8, b_disabled.reason, "tool_disabled_for_tenant")).toBe(true);
        hub.setTenantToolDisabled("tenant-allowlist", "github/list_prs", false)?;
        expect((hub.authorizeCall("tenant-allowlist", "github/list_prs", t0)?).kind == .Allow).toBe(true);

        // Global shared server kill-switch
        hub.setSharedServerEnabled("github", false)?;
        const b_srv_off = hub.authorizeCall("tenant-allowlist", "github/list_prs", t0)?;
        expect(b_srv_off.kind == .DenyPolicy).toBe(true);
        expect(std.mem.eql(u8, b_srv_off.reason, "tool_or_server_disabled")).toBe(true);
        hub.setSharedServerEnabled("github", true)?;

        const st = hub.tenantStats("tenant-strict")?;
        expect_eq(st.total_allowed, 1 as u64);
        expect_eq(st.total_hitl, 1 as u64);
        expect_eq(st.total_denied, 2 as u64);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("3. @cap/agent-mcp-hub — Per-minute rate limiting & automatic window reset", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = McpHub.init(alloc);
        defer hub.deinit();

        seedPublicCatalog(&hub)?;

        * = hub.registerTenant("tenant-rl", TenantRiskPolicy {
            max_calls_per_min: 3,
            deny_destructive: true,
        })?;
        hub.bindSharedServer("tenant-rl", "filesystem")?;

        const t0: i64 = 1_700_000_200_000;

        // Policy-denied calls must NOT burn rate quota
        const d_deny = hub.authorizeCall("tenant-rl", "filesystem/delete_tree", t0)?;
        expect(d_deny.kind == .DenyPolicy).toBe(true);

        const c1 = hub.authorizeCall("tenant-rl", "filesystem/read_file", t0 + 100)?;
        expect(c1.kind == .Allow).toBe(true);
        expect_eq(c1.remaining_quota, 2 as u32);

        const c2 = hub.authorizeCall("tenant-rl", "filesystem/read_file", t0 + 200)?;
        expect(c2.kind == .Allow).toBe(true);
        expect_eq(c2.remaining_quota, 1 as u32);

        const c3 = hub.authorizeCall("tenant-rl", "filesystem/write_file", t0 + 300)?;
        expect(c3.kind == .Allow).toBe(true);
        expect_eq(c3.remaining_quota, 0 as u32);

        // 4th call within the same minute -> RateLimited
        const c4 = hub.authorizeCall("tenant-rl", "filesystem/read_file", t0 + 59_000)?;
        expect(c4.kind == .RateLimited).toBe(true);
        expect_eq(c4.remaining_quota, 0 as u32);
        expect(std.mem.eql(u8, c4.reason, "rate_limit_exceeded")).toBe(true);

        // Next minute window (t0 + 100 + 60_000) resets automatically
        const c5 = hub.authorizeCall("tenant-rl", "filesystem/read_file", t0 + 60_100)?;
        expect(c5.kind == .Allow).toBe(true);
        expect_eq(c5.remaining_quota, 2 as u32);

        const st = hub.tenantStats("tenant-rl")?;
        expect_eq(st.total_allowed, 4 as u64);
        expect_eq(st.total_denied, 1 as u64);
        expect_eq(st.total_rate_limited, 1 as u64);
        expect_eq(st.calls_in_window, 1 as u32);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("4. @cap/agent-mcp-hub — Standard MCP JSON-RPC 2.0 tools/list & tools/call codec", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = McpHub.init(alloc);
        defer hub.deinit();

        seedPublicCatalog(&hub)?;

        * = hub.registerTenant("tenant-alpha", TenantRiskPolicy { max_calls_per_min: 60 })?;
        hub.bindSharedServer("tenant-alpha", "filesystem")?;
        hub.denyTool("tenant-alpha", "filesystem/delete_tree")?;
        * = hub.registerPrivateTool("tenant-alpha", McpToolSpec {
            name: "alpha/internal_metrics",
            description: "Query Alpha internal \"live\" metrics\nfor dashboards",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"window\":{\"type\":\"string\"}}}",
            risk_level: .ReadOnly,
        })?;

        * = hub.registerTenant("tenant-beta", TenantRiskPolicy { max_calls_per_min: 60 })?;
        hub.bindSharedServer("tenant-beta", "postgres")?;
        * = hub.registerPrivateTool("tenant-beta", McpToolSpec {
            name: "beta/secret_tool",
            description: "Beta-only secret tool",
            input_schema_json: "{\"type\":\"object\",\"properties\":{}}",
            risk_level: .Destructive,
        })?;

        // Visible tool list for tenant-alpha: read_file, write_file, alpha/internal_metrics (3 tools)
        let vis_a = hub.listVisibleTools(alloc, "tenant-alpha")?;
        defer vis_a.deinit(alloc);
        expect_eq(vis_a.len(), 3 as usize);

        const list_json = hub.encodeToolsListResponse(alloc, "tenant-alpha", "req-list-42")?;
        defer alloc.free(list_json);

        expect(std.mem.indexOf(u8, list_json, "\"jsonrpc\":\"2.0\"") != null).toBe(true);
        expect(std.mem.indexOf(u8, list_json, "\"id\":\"req-list-42\"") != null).toBe(true);
        expect(std.mem.indexOf(u8, list_json, "\"name\":\"filesystem/read_file\"") != null).toBe(true);
        expect(std.mem.indexOf(u8, list_json, "\"name\":\"filesystem/write_file\"") != null).toBe(true);
        expect(std.mem.indexOf(u8, list_json, "\"name\":\"alpha/internal_metrics\"") != null).toBe(true);
        expect(std.mem.indexOf(u8, list_json, "\\\"live\\\" metrics\\nfor dashboards") != null).toBe(true);
        // Strictly isolated: denied tool, unbound server tool, and beta's private tool must NOT appear
        expect(std.mem.indexOf(u8, list_json, "filesystem/delete_tree") == null).toBe(true);
        expect(std.mem.indexOf(u8, list_json, "postgres/select_query") == null).toBe(true);
        expect(std.mem.indexOf(u8, list_json, "beta/secret_tool") == null).toBe(true);

        // Encode & parse tools/call request with nested JSON arguments
        const args_in = "{\"path\":\"src/main.cp\",\"meta\":{\"tags\":[\"a\",\"b\"],\"nested\":{\"ok\":true}}}";
        const call_json = encodeToolCallRequest(alloc, "call-99", "filesystem/read_file", args_in)?;
        defer alloc.free(call_json);

        let parsed = parseToolCallRequest(alloc, call_json)?;
        defer parsed.deinit(alloc);
        expect(parsed.id_is_string).toBe(true);
        expect(std.mem.eql(u8, parsed.id, "call-99")).toBe(true);
        expect(std.mem.eql(u8, parsed.tool_name, "filesystem/read_file")).toBe(true);
        expect(std.mem.eql(u8, parsed.arguments_json, args_in)).toBe(true);

        // Parse integer-ID tools/call with omitted arguments (defaults to "{}")
        const int_id_req = " { \"jsonrpc\" : \"2.0\" , \"id\" : 7788 , \"method\" : \"tools/call\" , \"params\" : { \"name\" : \"alpha/internal_metrics\" } } ";
        let parsed2 = parseToolCallRequest(alloc, int_id_req)?;
        defer parsed2.deinit(alloc);
        expect(parsed2.id_is_string).toBe(false);
        expect(std.mem.eql(u8, parsed2.id, "7788")).toBe(true);
        expect(std.mem.eql(u8, parsed2.tool_name, "alpha/internal_metrics")).toBe(true);
        expect(std.mem.eql(u8, parsed2.arguments_json, "{}")).toBe(true);

        // Error handling for malformed or unsupported JSON-RPC requests
        expect(parseToolCallRequest(alloc, "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\",\"params\":{}}") == McpError.UnsupportedMethod).toBe(true);
        expect(parseToolCallRequest(alloc, "{\"jsonrpc\":\"1.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"x\"}}") == McpError.InvalidJsonRpc).toBe(true);
        expect(parseToolCallRequest(alloc, "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{}}") == McpError.MissingField).toBe(true);

        // JSON-RPC error response helper
        const err_json = encodeJsonRpcError(alloc, "call-99", -32001, "Rate limit exceeded")?;
        defer alloc.free(err_json);
        expect(std.mem.indexOf(u8, err_json, "\"code\":-32001") != null).toBe(true);
        expect(std.mem.indexOf(u8, err_json, "\"message\":\"Rate limit exceeded\"") != null).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("5. @cap/agent-mcp-hub — RFC 8878 Zstd (MCP1) tenant snapshot & cross-instance restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub1 = McpHub.init(alloc);
        defer hub1.deinit();

        seedPublicCatalog(&hub1)?;

        * = hub1.registerTenant("tenant-enterprise", TenantRiskPolicy {
            enabled: true,
            allow_read_only: true,
            mutating_requires_hitl: true,
            destructive_requires_hitl: true,
            deny_destructive: false,
            use_allowlist: false,
            max_calls_per_min: 120,
        })?;
        hub1.bindSharedServer("tenant-enterprise", "filesystem")?;
        hub1.bindSharedServer("tenant-enterprise", "github")?;
        hub1.bindSharedServer("tenant-enterprise", "postgres")?;
        hub1.denyTool("tenant-enterprise", "postgres/drop_table")?;
        hub1.setTenantToolDisabled("tenant-enterprise", "github/force_push", true)?;

        // Register 24 rich private tools with repetitive enterprise JSON schemas
        let i: usize = 0;
        while (i < 24) {
            let name_buf: [64]u8 = undefined;
            let desc_buf: [160]u8 = undefined;
            const tname = std.fmt.bufPrint(&name_buf, "erp/workflow_action_{d}", .{i}) catch unreachable;
            const tdesc = std.fmt.bufPrint(
                &desc_buf,
                "Execute tenant-enterprise ERP workflow step #{d} with strict audit logging and idempotency key",
                .{i},
            ) catch unreachable;
            const risk: ToolRiskLevel = if ((i % 3) == 0) .ReadOnly else if ((i % 3) == 1) .Mutating else .Destructive;
            * = hub1.registerPrivateTool("tenant-enterprise", McpToolSpec {
                name: tname,
                description: tdesc,
                input_schema_json: "{\"type\":\"object\",\"properties\":{\"workflow_id\":{\"type\":\"string\",\"description\":\"UUID of target workflow\"},\"idempotency_key\":{\"type\":\"string\",\"description\":\"Client dedupe token\"},\"dry_run\":{\"type\":\"boolean\",\"default\":false}},\"required\":[\"workflow_id\",\"idempotency_key\"]}",
                risk_level: risk,
            })?;
            i += 1;
        }

        // Accumulate some rate-limit & authorization metrics
        const ts: i64 = 1_700_000_500_000;
        expect((hub1.authorizeCall("tenant-enterprise", "filesystem/read_file", ts)?).kind == .Allow).toBe(true);
        expect((hub1.authorizeCall("tenant-enterprise", "filesystem/write_file", ts + 10)?).kind == .RequireHitl).toBe(true);
        expect((hub1.authorizeCall("tenant-enterprise", "postgres/drop_table", ts + 20)?).kind == .DenyPolicy).toBe(true);

        const list_before = hub1.encodeToolsListResponse(alloc, "tenant-enterprise", "snap-check")?;
        defer alloc.free(list_before);

        // Export RFC 8878 Zstd ("MCP1") snapshot
        let snap = hub1.exportTenantSnapshot(alloc, "tenant-enterprise")?;
        defer snap.deinit(alloc);

        expect_eq(snap.bound_server_count, 3 as usize);
        expect_eq(snap.private_tool_count, 24 as usize);
        expect(snap.raw_size > 8000).toBe(true);
        expect(snap.bytes.len < snap.raw_size).toBe(true);
        expect(snap.compression_ratio > 2.5).toBe(true);
        expect(std.mem.eql(u8, snap.bytes[0..4], MCP_MAGIC)).toBe(true);

        std.debug.print(
            "[MCP1 Zstd] raw={d}B frame={d}B compressed={d}B ratio={d:.2}x\n",
            .{ snap.raw_size, snap.bytes.len, snap.compressed_size, snap.compression_ratio },
        );

        const hdr = inspectSnapshotHeader(snap.bytes)?;
        expect_eq(hdr.raw_size as usize, snap.raw_size);
        expect_eq(hdr.compressed_size as usize, snap.compressed_size);
        expect_eq(hdr.raw_checksum, snap.raw_checksum);
        expect_eq(hdr.frame_checksum, snap.frame_checksum);

        // Corruption detection: flip 1 byte in compressed payload
        let corrupted = alloc.alloc(u8, snap.bytes.len) catch unreachable;
        defer alloc.free(corrupted);
        @memcpy(corrupted, snap.bytes);
        corrupted[corrupted.len - 1] ^= 0xFF;
        expect(inspectSnapshotHeader(corrupted) == McpError.ChecksumMismatch).toBe(true);

        // Restore into a brand-new McpHub instance where shared servers are registered in REVERSE order
        let hub2 = McpHub.init(alloc);
        defer hub2.deinit();

        // Missing shared servers must be rejected cleanly
        expect(hub2.importTenantSnapshot("tenant-enterprise", snap.bytes, false) == McpError.ServerNotFound).toBe(true);

        // Register shared servers in reverse order to verify name-based remapping
        * = hub2.registerSharedServer(McpServerSpec { name: "postgres" })?;
        * = hub2.registerSharedServer(McpServerSpec { name: "github" })?;
        * = hub2.registerSharedServer(McpServerSpec { name: "filesystem" })?;

        * = hub2.registerSharedTool("postgres", McpToolSpec {
            name: "postgres/select_query",
            description: "Execute a read-only SELECT query with row limit",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"sql\":{\"type\":\"string\"},\"limit\":{\"type\":\"integer\"}},\"required\":[\"sql\"]}",
            risk_level: .ReadOnly,
        })?;
        * = hub2.registerSharedTool("postgres", McpToolSpec {
            name: "postgres/drop_table",
            description: "Drop a table from the connected PostgreSQL database",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"table\":{\"type\":\"string\"},\"cascade\":{\"type\":\"boolean\"}},\"required\":[\"table\"]}",
            risk_level: .Destructive,
        })?;
        * = hub2.registerSharedTool("github", McpToolSpec {
            name: "github/list_prs",
            description: "List open pull requests for a repository",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"repo\":{\"type\":\"string\"},\"state\":{\"type\":\"string\"}},\"required\":[\"repo\"]}",
            risk_level: .ReadOnly,
        })?;
        * = hub2.registerSharedTool("github", McpToolSpec {
            name: "github/create_pr",
            description: "Open a new pull request against the target branch",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"repo\":{\"type\":\"string\"},\"title\":{\"type\":\"string\"},\"head\":{\"type\":\"string\"},\"base\":{\"type\":\"string\"}},\"required\":[\"repo\",\"title\",\"head\",\"base\"]}",
            risk_level: .Mutating,
        })?;
        * = hub2.registerSharedTool("github", McpToolSpec {
            name: "github/force_push",
            description: "Force-push a branch ref to remote repository",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"repo\":{\"type\":\"string\"},\"branch\":{\"type\":\"string\"}},\"required\":[\"repo\",\"branch\"]}",
            risk_level: .Destructive,
        })?;
        * = hub2.registerSharedTool("filesystem", McpToolSpec {
            name: "filesystem/read_file",
            description: "Read a UTF-8 file from the tenant workspace",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"maxBytes\":{\"type\":\"integer\"}},\"required\":[\"path\"]}",
            risk_level: .ReadOnly,
        })?;
        * = hub2.registerSharedTool("filesystem", McpToolSpec {
            name: "filesystem/write_file",
            description: "Write or overwrite a file in the tenant workspace",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"content\":{\"type\":\"string\"}},\"required\":[\"path\",\"content\"]}",
            risk_level: .Mutating,
        })?;
        * = hub2.registerSharedTool("filesystem", McpToolSpec {
            name: "filesystem/delete_tree",
            description: "Recursively delete a directory tree inside the workspace",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"force\":{\"type\":\"boolean\"}},\"required\":[\"path\"]}",
            risk_level: .Destructive,
        })?;

        // Tenant mismatch rejection
        expect(hub2.importTenantSnapshot("tenant-other", snap.bytes, false) == McpError.TenantMismatch).toBe(true);

        // Clean cross-instance restore
        const rep = hub2.importTenantSnapshot("tenant-enterprise", snap.bytes, false)?;
        expect_eq(rep.bound_server_count, 3 as usize);
        expect_eq(rep.denylist_count, 1 as usize);
        expect_eq(rep.disabled_tool_count, 1 as usize);
        expect_eq(rep.private_tool_count, 24 as usize);
        expect_eq(rep.max_calls_per_min, 120 as u32);

        // Duplicate import without overwrite fails; with overwrite succeeds
        expect(hub2.importTenantSnapshot("tenant-enterprise", snap.bytes, false) == McpError.DuplicateTenant).toBe(true);
        const rep2 = hub2.importTenantSnapshot("tenant-enterprise", snap.bytes, true)?;
        expect_eq(rep2.private_tool_count, 24 as usize);

        // Verify restored policy, counters, denylist, private tools, and tools/list equivalence
        const st2 = hub2.tenantStats("tenant-enterprise")?;
        expect_eq(st2.bound_server_count, 3 as usize);
        expect_eq(st2.private_tool_count, 24 as usize);
        expect_eq(st2.total_allowed, 1 as u64);
        expect_eq(st2.total_hitl, 1 as u64);
        expect_eq(st2.total_denied, 1 as u64);
        expect_eq(st2.calls_in_window, 2 as u32);

        const list_after = hub2.encodeToolsListResponse(alloc, "tenant-enterprise", "snap-check")?;
        defer alloc.free(list_after);
        expect(std.mem.eql(u8, list_before, list_after)).toBe(true);

        // Verify restored authorization decisions match original hub
        expect((hub2.authorizeCall("tenant-enterprise", "postgres/drop_table", ts + 30)?).kind == .DenyPolicy).toBe(true);
        expect((hub2.authorizeCall("tenant-enterprise", "github/force_push", ts + 40)?).kind == .DenyPolicy).toBe(true);
        expect((hub2.authorizeCall("tenant-enterprise", "erp/workflow_action_0", ts + 50)?).kind == .Allow).toBe(true);
        expect((hub2.authorizeCall("tenant-enterprise", "erp/workflow_action_2", ts + 60)?).kind == .RequireHitl).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});
