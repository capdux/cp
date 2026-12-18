# @cap/agent-prompt-registry

Pure-CP, zero-FFI multi-tenant versioned **Prompt Template Registry**, injection-safe variable interpolation engine, deterministic FNV-1a A/B canary traffic router, and RFC 8878 Zstd (`"PRM1"`) archive/restore engine.

## Key Capabilities

1. **Global Read-Only Prompt Pool + Tenant Immutable Version Chains (`PromptRegistry`, `PromptVersionView`)**
   - Register shared base prompts (`coding-system`, `critique-reviewer`, etc.) once in a read-only pool so thousands of tenants inherit them with zero duplication.
   - Tenants publish isolated append-only immutable versions (`version = 1, 2, ...`) with automatic native SHA-256 content hashes, promote mutable tags (`prod`, `canary`, `draft`), and perform stack-backed one-click `rollbackTag`.
2. **Zero-FFI Injection-Safe Variable Interpolation (`renderTemplate`)**
   - Supports required `{{var}}` placeholders (returning `MissingVariable` if absent) and `{{var|default_val}}` fallback defaults.
   - Optional `escape_delimiters: true` neutralizes high-risk boundary delimiters (`</system>`, `<system>`, `<|im_end|>`, `<|im_start|>`, `` ``` ``) inside user-supplied variables to mitigate prompt boundary injection.
3. **Deterministic FNV-1a A/B Canary Routing & Experiment Telemetry (`setExperiment`, `resolvePrompt`, `recordExperimentOutcome`)**
   - Deterministically routes sessions via `FNV-1a(tenant_id + ":" + session_id) % 10000 < canary_bps` between `prod` and `canary`.
   - Tracks per-variant call count, success rate, average latency, and average token consumption.
4. **RFC 8878 Zstd (`"PRM1"`) Tenant Archive & Cross-Instance Restore (`exportTenantArchive`, `importTenantArchive`, `inspectArchiveHeader`)**
   - Compresses tenant version chains, tags, rollback histories, and experiment telemetry into a 36-byte `"PRM1"` self-verifying frame with dual FNV-1a 64-bit checksums and SHA-256 content verification on restore.

## Quick Example

```ts
import {
    PromptRegistry,
    PromptVar,
    RenderOptions,
    ExperimentSpec,
    renderTemplate,
} from "@cap/agent-prompt-registry";

let reg = PromptRegistry.init(alloc);
defer reg.deinit();

* = reg.registerGlobalPrompt(
    "coding-system",
    "You are {{role|a staff engineer}} working on {{repo}}.",
    "platform",
    "base system prompt",
    1_700_000_000_000,
)?;

reg.registerTenant("tenant-acme")?;
const v1 = reg.publishVersion("tenant-acme", "coding-system", "Acme v1: {{task}}", "alice", "init", 1_700_000_001_000)?;
const v2 = reg.publishVersion("tenant-acme", "coding-system", "Acme v2: {{task}} ({{style|concise}})", "bob", "canary", 1_700_000_002_000)?;
reg.promoteTag("tenant-acme", "coding-system", "prod", v1)?;
reg.promoteTag("tenant-acme", "coding-system", "canary", v2)?;
reg.setExperiment("tenant-acme", "coding-system", ExperimentSpec { canary_bps: 2000 })?;

const resolved = reg.resolvePrompt("tenant-acme", "coding-system", "sess-42")?;
const vars = [PromptVar { name: "task", value: "refactor parser" }];
let rendered = renderTemplate(alloc, resolved.template, vars, RenderOptions { escape_delimiters: true })?;
defer rendered.deinit(alloc);
```

## License

MIT
