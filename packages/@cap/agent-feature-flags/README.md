# `@cap/agent-feature-flags`

Pure-CP, zero-FFI multi-tenant AI Agent **feature flags, deterministic progressive rollout, multivariate A/B/n experimentation, hierarchical targeting, prerequisite DAG cycle guard, millisecond emergency kill-switch, and RFC 8878 Zstd (`"FFL1"`) cold archive engine** for Capdux / CapClaw / CapCode production release governance.

## Key Capabilities

1. **Deterministic FNV-1a64 + SplitMix64 Sticky Bucketing (`0..10000` bps)**:
   - `computeBucketBps(salt, flag_key, subject_key)` guarantees identical bucketing per tenant/user under a fixed salt.
   - **Monotonic Progressive Rollout**: Expanding `rollout_bps` from `100` (1%) -> `1000` (10%) -> `5000` (50%) -> `10000` (100%) never causes already-bucketed tenants to drift back out.
   - **Multivariate A/B/n Splits**: Weighted traffic allocation (e.g. `control: 5000 bps`, `deepseek_v3: 3000 bps`, `claude_sonnet: 2000 bps`) with strict weight-sum validation (`<= 10000`).
2. **Hierarchical Targeting & Strict Evaluation Precedence**:
   - Strict deterministic precedence:
     `KillSwitchGlobal > KillSwitchTenant > FlagDisabled > PrerequisiteFailed > TenantDenylist > TenantOverride > TargetingRule (ascending priority) > PercentageRollout > DefaultFallback`.
   - Built-in matchers for `tier` (`Free`/`Pro`/`Enterprise`), `region`, `tenant_id`, `user_id`, and custom `AttributeKv` with `Equals`, `NotEquals`, `InList`, `NotInList`, `Prefix`, `Suffix`, `Contains`, and `TierAtLeast`.
3. **Prerequisite Flag Chains & Cycle Guard**:
   - `addPrerequisite` enforces upstream flag dependencies (e.g. `agent_auto_checkout` requires `agent_browser_tools == "on"`) with write-time DFS cycle rejection (`CyclicPrerequisite`) and eval-time depth guards.
4. **Millisecond Emergency Kill-Switch & Exposure Telemetry**:
   - Instant `emergencyKillFlag` / `restoreFlag` (global), `emergencyKillTenantFlag` / `restoreTenantFlag` (single tenant), and `emergencyKillAll` (hub-wide), automatically falling back to `fallback_variant_key`.
   - Bounded exposure & kill-switch audit logs, per-variant counters (`getFlagStats`), and production Markdown ops reporting (`renderMarkdownReport`).
5. **RFC 8878 Zstd `"FFL1"` Snapshot Archive & Cold Restore**:
   - 36-byte dual FNV-1a64 self-verifying `"FFL1"` frame compressed via `cap:pack`, supporting full (`exportArchive`) and privacy-scoped single-tenant (`exportTenantArchive`) export, single-bit tamper detection (`ChecksumMismatch`), and atomic cross-instance restore (`importArchive`).
   - Explicit `std.mem.Allocator` + idempotent `~init()`/`deinit()` RAII verified **0 bytes leaked** under `std.heap.DebugAllocator`.

## Quick Start

```cp
const std = @import("std");
import {
    BPS_SCALE,
    TenantTier,
    MatchOp,
    VariantInput,
    RuleConditionInput,
    TargetingRuleInput,
    FlagDefinitionInput,
    EvalContext,
    FeatureFlagEngine,
} from "@cap/agent-feature-flags";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    defer * = gpa.deinit();
    const alloc = gpa.allocator();

    let engine = FeatureFlagEngine.init(alloc)?;
    defer engine.deinit();

    const variants: []const VariantInput = &.{
        VariantInput { key: "control", payload: "gpt-4o-mini", weight_bps: 5_000 },
        VariantInput { key: "deepseek_v3", payload: "deepseek-v3", weight_bps: 3_000 },
        VariantInput { key: "claude_sonnet", payload: "claude-3.7-sonnet", weight_bps: 2_000 },
    };

    * = engine.registerFlag(FlagDefinitionInput {
        flag_key: "llm_router_v2",
        salt: "exp-2026-q4",
        default_variant_key: "control",
        fallback_variant_key: "control",
        rollout_bps: BPS_SCALE,
        variants: variants,
    })?;

    // Target Enterprise tenants in cn-east directly to claude_sonnet
    const conds: []const RuleConditionInput = &.{
        RuleConditionInput { attr_key: "tier", op: MatchOp.TierAtLeast, value: "enterprise" },
        RuleConditionInput { attr_key: "region", op: MatchOp.InList, value: "cn-east,cn-north" },
    };
    * = engine.addTargetingRule("llm_router_v2", TargetingRuleInput {
        rule_id: "ent-cn",
        priority: 10,
        conditions: conds,
        serve_variant_key: "claude_sonnet",
        rollout_bps: BPS_SCALE,
    }, 1000)?;

    let decision = engine.evaluate(alloc, "llm_router_v2", EvalContext {
        tenant_id: "tenant-0042",
        tier: TenantTier.Enterprise,
        region: "cn-east",
        now_ms: 2000,
    })?;
    defer decision.deinit();

    // Emergency kill-switch on upstream outage
    * = engine.emergencyKillFlag("llm_router_v2", "upstream 503", 2500)?;
    * = engine.restoreFlag("llm_router_v2", 3000)?;

    // Export Zstd "FFL1" snapshot
    const snapshot = engine.exportArchive(alloc)?;
    defer alloc.free(snapshot);
}
```

## License

MIT
