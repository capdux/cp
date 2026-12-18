# `@cap/agent-schema-guard`

Pure-CP, zero-FFI multi-tenant LLM structured-output **JSON extraction & auto-repair**, **recursive JSON Schema validator with JSONPath diagnostics**, **self-healing retry prompt generator**, **versioned schema registry**, and **RFC 8878 Zstd (`SCG1`) cold archive** engine.

Built for production AI Agent pipelines (CapClaw tool calling, CapCode structured patches, CapSurf browser action plans, and Harness DAG orchestration) with explicit `std.mem.Allocator` ownership and deterministic `~init()`/`deinit()` RAII verified at **0 bytes leaked** under `std.heap.DebugAllocator(.{})`.

---

## Key Capabilities

1. **Deterministic LLM JSON Extraction & Auto-Repair (`extractAndRepairJson`)**
   - Strips leading/trailing natural-language chatter and Markdown ```` ```json ... ``` ```` code fences (including unclosed fences caused by streamed truncation).
   - Repairs trailing commas, single-quoted strings, unquoted object keys, unescaped control characters (`\n`, `\r`, `\t`, `< 0x20`), `//` and `/* ... */` comments, Python literals (`True`/`False`/`None`), dangling keys/commas, and missing closing `}`/`]` brackets.
   - Re-validates every repaired payload through the strict RFC 8259 parser (`parseStrictJson`) and emits a structured `RepairAction` audit trail.

2. **Recursive JSON Schema Validator & Self-Healing Prompt Generator (`validateJsonAgainstSchema` & `renderRepairPrompt`)**
   - Supports standard JSON Schema keywords: `type` (`object`/`array`/`string`/`integer`/`number`/`boolean`/`null` and union arrays), `required`, `properties`, `additionalProperties: false`, `items`, `enum` (deep equality), `minLength`/`maxLength` (UTF-8 codepoint length), `minimum`/`maximum`, and `minItems`/`maxItems`.
   - Reports exact JSONPath locations (e.g. `$.steps[1].action`) and generates a concise, high-signal retry prompt (`renderRepairPrompt`) so LLMs can self-correct in a single turn.

3. **Multi-Tenant Versioned Schema Registry (`SchemaGuardHub`) & RFC 8878 Zstd (`SCG1`) Archive**
   - Strict tenant isolation with versioned schemas (`registerSchema`, `setSchemaMode`, `deleteSchemaVersion`, `deleteTenant`), configurable `ValidationMode.Strict` vs `ValidationMode.AutoRepair`, per-tenant & hub-wide metrics (`getTenantStats`, `getMetrics`), and Markdown reporting (`renderMarkdownReport`).
   - 36-byte dual FNV-1a64 self-verifying `"SCG1"` Zstd frame (`exportArchive`, `exportTenantArchive`, `importArchive`, `inspectArchiveHeader`) with single-bit tamper detection (`ChecksumMismatch`) and atomic lossless cross-instance restore.

---

## Quick Start

```cp
const std = @import("std");
import {
    SchemaGuardHub,
    ValidationMode,
    extractAndRepairJson,
    validateJsonAgainstSchema,
    renderRepairPrompt,
    RepairOptions,
    ValidationOptions,
    RepairPromptOptions,
} from "@cap/agent-schema-guard";

pub fn run(alloc: std.mem.Allocator): void! {
    let hub = SchemaGuardHub.init(alloc);
    defer hub.deinit();

    const schema =
        "{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"action\",\"target\"]," ++
        "\"properties\":{\"action\":{\"type\":\"string\",\"enum\":[\"click\",\"navigate\"]}," ++
        "\"target\":{\"type\":\"string\",\"minLength\":1}}}";

    * = hub.registerSchema("tenant-a", "browser_step", "1.0.0", schema, ValidationMode.AutoRepair, "Browser action step")?;

    const raw_llm = "Sure! Here is the step:\n```json\n{'action': 'click', 'target': '#submit',}\n```";
    let res = hub.guardOutput(alloc, "tenant-a", "browser_step", "1.0.0", raw_llm)?;
    defer res.deinit();

    if (res.valid) {
        // res.normalized_json == "{\"action\":\"click\",\"target\":\"#submit\"}"
    } else {
        // Feed res.repair_prompt directly back to the LLM for single-turn self-healing
    }
}
```

## Verification

```bash
cap test -m cap/test/testCapAgentSchemaGuard.cp
```

## License

MIT
