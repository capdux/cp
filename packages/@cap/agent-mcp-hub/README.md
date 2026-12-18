# @cap/agent-mcp-hub

Pure-CP, zero-FFI multi-tenant **Model Context Protocol (MCP)** tool catalog, shared read-only schema pool, 3-tier risk & HITL authorization gate, JSON-RPC 2.0 codec, and RFC 8878 Zstd (`"MCP1"`) tenant configuration snapshot/restore hub.

## Key Capabilities

1. **Shared Read-Only Tool Schema Pool + Zero-Copy Tenant Binding (`McpHub`, `McpServerSpec`, `McpToolSpec`)**
   - Public MCP servers (`filesystem`, `github`, `postgres`, etc.) store tool descriptions and JSON `inputSchema` once in memory.
   - Thousands of tenants bind to shared servers by lightweight index references without duplicating schemas, while independently configuring allowlists, denylists, per-tool disables, per-minute rate quotas (`max_calls_per_min`), and isolated private custom tools.
2. **3-Tier Risk Gate & HITL Escalation (`ToolRiskLevel`, `AuthDecisionKind`)**
   - Classifies tools into `ReadOnly`, `Mutating`, and `Destructive`.
   - `authorizeCall(tenant_id, tool_name, now_ms)` enforces tenant status, binding isolation, denylist/allowlist, per-minute rate limiting, and risk policies, returning `Allow`, `RequireHitl`, `DenyPolicy`, or `RateLimited`.
3. **Standard MCP JSON-RPC 2.0 Codec**
   - `encodeToolsListResponse`: generates MCP-compliant `tools/list` responses exposing strictly the tools visible to the tenant.
   - `encodeToolCallRequest` / `parseToolCallRequest`: pure-CP JSON-RPC 2.0 `tools/call` encoder & parser supporting string/integer IDs, escaped strings, and nested `arguments` JSON objects.
4. **RFC 8878 Zstd (`"MCP1"`) Tenant Snapshot & Cross-Instance Restore**
   - `exportTenantSnapshot` / `importTenantSnapshot` / `inspectSnapshotHeader`: compresses tenant policy, bindings, allow/denylists, private tools, and rate-limit counters into a 36-byte `"MCP1"` frame with dual FNV-1a 64-bit checksums.

## Quick Example

```ts
import {
    McpHub,
    McpServerSpec,
    McpToolSpec,
    TenantRiskPolicy,
    encodeToolCallRequest,
    parseToolCallRequest,
} from "@cap/agent-mcp-hub";

let hub = McpHub.init(alloc);
defer hub.deinit();

* = hub.registerSharedServer(McpServerSpec { name: "filesystem" })?;
* = hub.registerSharedTool("filesystem", McpToolSpec {
    name: "filesystem/read_file",
    description: "Read UTF-8 file contents",
    input_schema_json: "{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"}}}",
    risk_level: .ReadOnly,
})?;

* = hub.registerTenant("tenant-acme", TenantRiskPolicy {
    max_calls_per_min: 120,
    destructive_requires_hitl: true,
})?;
hub.bindSharedServer("tenant-acme", "filesystem")?;

const decision = hub.authorizeCall("tenant-acme", "filesystem/read_file", 1_700_000_000_000)?;
```

## License

MIT
