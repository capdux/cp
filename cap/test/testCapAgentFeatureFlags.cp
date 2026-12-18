// Comprehensive end-to-end test suite for @cap/agent-feature-flags
// Covers 5 production scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. 1,000-tenant deterministic FNV-1a64 + SplitMix64 sticky bucketing (50/30/20 split)
//      and monotonic progressive rollout expansion (1% -> 10% -> 50% -> 100%) without drift
//   2. Hierarchical targeting rules & strict precedence:
//      KillSwitchGlobal > KillSwitchTenant > FlagDisabled > Denylist > TenantOverride >
//      TargetingRule (by priority) > PercentageRollout > DefaultFallback
//   3. Prerequisite flag chains (`prerequisite_flag`) & DFS cycle detection (`CyclicPrerequisite`)
//   4. Millisecond global / tenant / hub-wide emergency kill-switch (`emergencyKillFlag`,
//      `restoreFlag`, `emergencyKillTenantFlag`, `emergencyKillAll`), exposure stats & Markdown report
//   5. RFC 8878 Zstd ("FFL1") ruleset snapshot archive, single-bit tamper detection
//      (`ChecksumMismatch`), full & single-tenant export, cross-instance lossless cold restore
//      & real compression ratio output

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    FFL_MAGIC,
    FFL_HEADER_SIZE,
    BPS_SCALE,
    FeatureFlagError,
    TenantTier,
    FlagStatus,
    MatchOp,
    OverrideKind,
    EvalReason,
    KillActionKind,
    EngineConfig,
    AttributeKv,
    EvalContext,
    VariantInput,
    RuleConditionInput,
    TargetingRuleInput,
    TenantOverrideInput,
    PrerequisiteInput,
    FlagDefinitionInput,
    FeatureFlagEngine,
    computeBucketBps,
    computeFnv1a64,
    inspectArchiveHeader,
} from "@cap/agent-feature-flags";

// ============================================================================
// Scenario 1: 1,000-Tenant Deterministic FNV-1a64 Bucketing & Monotonic Rollout
// ============================================================================

test("1. @cap/agent-feature-flags — 1000-tenant 50/30/20 sticky bucketing & monotonic rollout", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let engine = FeatureFlagEngine.init(alloc)?;
        defer engine.deinit();

        const variants: []const VariantInput = &.{
            VariantInput { key: "control", payload: "gpt-4o-mini", weight_bps: 5_000, description: "baseline" },
            VariantInput { key: "deepseek_v3", payload: "deepseek-v3", weight_bps: 3_000, description: "cost optimized" },
            VariantInput { key: "claude_sonnet", payload: "claude-3.7-sonnet", weight_bps: 2_000, description: "frontier" },
        };

        const ver = engine.registerFlag(FlagDefinitionInput {
            flag_key: "llm_router_v2",
            description: "Multivariate LLM routing experiment",
            salt: "exp-2026-q4-salt",
            default_variant_key: "control",
            fallback_variant_key: "control",
            rollout_bps: BPS_SCALE,
            variants: variants,
            now_ms: 1_700_000_000_000,
        })?;
        expect_eq(ver, @as(u64, 1));

        // Evaluate 1,000 tenants twice: verify 100% deterministic stickiness & 50/30/20 distribution
        let cnt_control: usize = 0;
        let cnt_deepseek: usize = 0;
        let cnt_claude: usize = 0;

        let i: usize = 0;
        while (i < 1000) {
            let tid_buf: [32]u8 = undefined;
            const tid = std.fmt.bufPrint(&tid_buf, "tenant-{d:0>4}", .{i}) catch unreachable;

            const ctx = EvalContext {
                tenant_id: tid,
                tier: TenantTier.Pro,
                region: "us-west",
                now_ms: 1_700_000_001_000 + @as(i64, @intCast(i)),
                record_exposure: false,
            };

            let d1 = engine.evaluate(alloc, "llm_router_v2", ctx)?;
            defer d1.deinit();
            let d2 = engine.evaluate(alloc, "llm_router_v2", ctx)?;
            defer d2.deinit();

            expect(std.mem.eql(u8, d1.variant_key, d2.variant_key));
            expect_eq(d1.bucket_bps, d2.bucket_bps);
            expect_eq(d1.reason, EvalReason.PercentageRollout);

            if (std.mem.eql(u8, d1.variant_key, "control")) {
                cnt_control += 1;
            } else if (std.mem.eql(u8, d1.variant_key, "deepseek_v3")) {
                cnt_deepseek += 1;
            } else if (std.mem.eql(u8, d1.variant_key, "claude_sonnet")) {
                cnt_claude += 1;
            } else {
                expect(false);
            }
            i += 1;
        }

        expect_eq(cnt_control + cnt_deepseek + cnt_claude, @as(usize, 1000));
        // Expected 500 / 300 / 200; allow generous 4-sigma statistical bands
        expect(cnt_control >= 430 and cnt_control <= 570);
        expect(cnt_deepseek >= 235 and cnt_deepseek <= 365);
        expect(cnt_claude >= 140 and cnt_claude <= 260);

        // Monotonic progressive rollout: 1% -> 10% -> 50% -> 100% without bucket drift
        const rollout_variants: []const VariantInput = &.{
            VariantInput { key: "off", payload: "false", weight_bps: 0 },
            VariantInput { key: "on", payload: "true", weight_bps: BPS_SCALE },
        };
        * = engine.registerFlag(FlagDefinitionInput {
            flag_key: "agent_code_exec",
            salt: "rollout-salt-v1",
            default_variant_key: "off",
            fallback_variant_key: "off",
            rollout_bps: 100, // 1%
            variants: rollout_variants,
            now_ms: 1_700_000_010_000,
        })?;

        let hit_stage: [1000]u8 = @splat(0);
        const stages: [4]u32 = [ @as(u32, 100), @as(u32, 1_000), @as(u32, 5_000), @as(u32, 10_000) ];
        let stage_counts: [4]usize = @splat(0);

        let s: usize = 0;
        while (s < stages.len) {
            * = engine.setRolloutBps("agent_code_exec", stages[s], 1_700_000_020_000 + @as(i64, @intCast(s)))?;
            let t: usize = 0;
            while (t < 1000) {
                let tid_buf: [32]u8 = undefined;
                const tid = std.fmt.bufPrint(&tid_buf, "tenant-{d:0>4}", .{t}) catch unreachable;
                let decision = engine.evaluate(alloc, "agent_code_exec", EvalContext {
                    tenant_id: tid,
                    record_exposure: false,
                })?;
                defer decision.deinit();

                const is_on = std.mem.eql(u8, decision.variant_key, "on");
                if (hit_stage[t] == 1) {
                    // Already bucketed at earlier stage: must NEVER drift back to off!
                    expect(is_on);
                }
                if (is_on) {
                    hit_stage[t] = 1;
                    stage_counts[s] += 1;
                }
                t += 1;
            }
            s += 1;
        }

        expect(stage_counts[0] >= 1 and stage_counts[0] <= 30);
        expect(stage_counts[1] >= 65 and stage_counts[1] <= 140);
        expect(stage_counts[2] >= 440 and stage_counts[2] <= 560);
        expect_eq(stage_counts[3], @as(usize, 1000));
        expect(stage_counts[0] < stage_counts[1]);
        expect(stage_counts[1] < stage_counts[2]);
        expect(stage_counts[2] < stage_counts[3]);

        // Weight sum > 10000 must be rejected
        const bad_keys: []const []const u8 = &.{ "control", "deepseek_v3" };
        const bad_weights: []const u32 = &.{ @as(u32, 7_000), @as(u32, 4_000) };
        const w_res = engine.updateVariantWeights("llm_router_v2", bad_keys, bad_weights, 1_700_000_030_000);
        expect(w_res == error.InvalidWeightSum);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok);
});

// ============================================================================
// Scenario 2: Hierarchical Targeting Rules & Strict Precedence Chain
// ============================================================================

test("2. @cap/agent-feature-flags — targeting rules & strict evaluation precedence", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let engine = FeatureFlagEngine.init(alloc)?;
        defer engine.deinit();

        const variants: []const VariantInput = &.{
            VariantInput { key: "safe_default", payload: "gpt-4o-mini", weight_bps: 0 },
            VariantInput { key: "pro_model", payload: "deepseek-v3", weight_bps: 5_000 },
            VariantInput { key: "ent_model", payload: "claude-3.7-sonnet", weight_bps: 5_000 },
        };

        * = engine.registerFlag(FlagDefinitionInput {
            flag_key: "premium_planner",
            salt: "planner-salt",
            default_variant_key: "safe_default",
            fallback_variant_key: "safe_default",
            rollout_bps: 0, // 0% global rollout; traffic enters via targeting/overrides
            variants: variants,
            now_ms: 1000,
        })?;

        // Rule 1 (priority 10): Enterprise + region in (cn-east, cn-north) -> ent_model
        const r1_conds: []const RuleConditionInput = &.{
            RuleConditionInput { attr_key: "tier", op: MatchOp.TierAtLeast, value: "enterprise" },
            RuleConditionInput { attr_key: "region", op: MatchOp.InList, value: "cn-east, cn-north" },
        };
        * = engine.addTargetingRule("premium_planner", TargetingRuleInput {
            rule_id: "ent-cn-priority",
            priority: 10,
            conditions: r1_conds,
            serve_variant_key: "ent_model",
            rollout_bps: BPS_SCALE,
        }, 1001)?;

        // Rule 2 (priority 20): Pro + custom attr beta_group=alpha + email suffix .ai -> pro_model
        const r2_conds: []const RuleConditionInput = &.{
            RuleConditionInput { attr_key: "tier", op: MatchOp.Equals, value: "pro" },
            RuleConditionInput { attr_key: "beta_group", op: MatchOp.Equals, value: "alpha" },
            RuleConditionInput { attr_key: "org_domain", op: MatchOp.Suffix, value: ".ai" },
        };
        * = engine.addTargetingRule("premium_planner", TargetingRuleInput {
            rule_id: "pro-alpha-ai",
            priority: 20,
            conditions: r2_conds,
            serve_variant_key: "pro_model",
            rollout_bps: BPS_SCALE,
        }, 1002)?;

        // 2a. Enterprise in cn-east matches rule 1
        {
            let d = engine.evaluate(alloc, "premium_planner", EvalContext {
                tenant_id: "acme-ent",
                tier: TenantTier.Enterprise,
                region: "cn-east",
                now_ms: 2000,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "ent_model"));
            expect_eq(d.reason, EvalReason.TargetingRule);
            expect(std.mem.eql(u8, d.matched_rule_id, "ent-cn-priority"));
        }

        // 2b. Pro with beta_group=alpha & org_domain=cap.ai matches rule 2
        {
            const attrs: []const AttributeKv = &.{
                AttributeKv { key: "beta_group", value: "alpha" },
                AttributeKv { key: "org_domain", value: "cap.ai" },
            };
            let d = engine.evaluate(alloc, "premium_planner", EvalContext {
                tenant_id: "startup-pro",
                tier: TenantTier.Pro,
                region: "us-east",
                attributes: attrs,
                now_ms: 2001,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "pro_model"));
            expect_eq(d.reason, EvalReason.TargetingRule);
            expect(std.mem.eql(u8, d.matched_rule_id, "pro-alpha-ai"));
        }

        // 2c. Free tenant falls back to default
        {
            let d = engine.evaluate(alloc, "premium_planner", EvalContext {
                tenant_id: "free-user-1",
                tier: TenantTier.Free,
                region: "eu-west",
                now_ms: 2002,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "safe_default"));
            expect_eq(d.reason, EvalReason.DefaultFallback);
            expect(d.is_fallback);
        }

        // 2d. Explicit TenantOverride (AllowVariant) beats TargetingRule
        * = engine.setTenantOverride("premium_planner", TenantOverrideInput {
            tenant_id: "acme-ent",
            kind: OverrideKind.AllowVariant,
            variant_key: "pro_model",
            reason: "customer requested cost cap",
            updated_at_ms: 2010,
        })?;
        {
            let d = engine.evaluate(alloc, "premium_planner", EvalContext {
                tenant_id: "acme-ent",
                tier: TenantTier.Enterprise,
                region: "cn-east",
                now_ms: 2011,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "pro_model"));
            expect_eq(d.reason, EvalReason.TenantOverride);
        }

        // 2e. Explicit TenantOverride (Deny) beats TargetingRule and forces fallback
        * = engine.setTenantOverride("premium_planner", TenantOverrideInput {
            tenant_id: "acme-ent",
            kind: OverrideKind.Deny,
            reason: "compliance hold",
            updated_at_ms: 2020,
        })?;
        {
            let d = engine.evaluate(alloc, "premium_planner", EvalContext {
                tenant_id: "acme-ent",
                tier: TenantTier.Enterprise,
                region: "cn-east",
                now_ms: 2021,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "safe_default"));
            expect_eq(d.reason, EvalReason.TenantDenylist);
            expect(d.is_fallback);
        }

        // 2f. Tenant Kill-Switch beats TenantOverride (AllowVariant)
        * = engine.setTenantOverride("premium_planner", TenantOverrideInput {
            tenant_id: "acme-ent",
            kind: OverrideKind.AllowVariant,
            variant_key: "ent_model",
            reason: "vip",
            updated_at_ms: 2030,
        })?;
        * = engine.emergencyKillTenantFlag("premium_planner", "acme-ent", "quota anomaly", 2035)?;
        {
            let d = engine.evaluate(alloc, "premium_planner", EvalContext {
                tenant_id: "acme-ent",
                tier: TenantTier.Enterprise,
                region: "cn-east",
                now_ms: 2036,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "safe_default"));
            expect_eq(d.reason, EvalReason.KillSwitchTenant);
        }

        // 2g. Global Kill-Switch beats Tenant Kill-Switch
        * = engine.emergencyKillFlag("premium_planner", "upstream 503 outage", 2040)?;
        {
            let d = engine.evaluate(alloc, "premium_planner", EvalContext {
                tenant_id: "acme-ent",
                tier: TenantTier.Enterprise,
                region: "cn-east",
                now_ms: 2041,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "safe_default"));
            expect_eq(d.reason, EvalReason.KillSwitchGlobal);
        }
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok);
});

// ============================================================================
// Scenario 3: Prerequisite Flag Chains & Cycle Guard (`CyclicPrerequisite`)
// ============================================================================

test("3. @cap/agent-feature-flags — prerequisite chains & cyclic dependency guard", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let engine = FeatureFlagEngine.init(alloc)?;
        defer engine.deinit();

        const bool_vars: []const VariantInput = &.{
            VariantInput { key: "off", payload: "false", weight_bps: 0 },
            VariantInput { key: "on", payload: "true", weight_bps: BPS_SCALE },
        };

        * = engine.registerFlag(FlagDefinitionInput {
            flag_key: "agent_sandbox_v2",
            salt: "s-a",
            default_variant_key: "off",
            fallback_variant_key: "off",
            rollout_bps: BPS_SCALE,
            variants: bool_vars,
        })?;
        * = engine.registerFlag(FlagDefinitionInput {
            flag_key: "agent_browser_tools",
            salt: "s-b",
            default_variant_key: "off",
            fallback_variant_key: "off",
            rollout_bps: BPS_SCALE,
            variants: bool_vars,
        })?;
        * = engine.registerFlag(FlagDefinitionInput {
            flag_key: "agent_auto_checkout",
            salt: "s-c",
            default_variant_key: "off",
            fallback_variant_key: "off",
            rollout_bps: BPS_SCALE,
            variants: bool_vars,
        })?;

        // Chain: agent_auto_checkout -> agent_browser_tools(on) -> agent_sandbox_v2(on)
        * = engine.addPrerequisite("agent_browser_tools", PrerequisiteInput {
            flag_key: "agent_sandbox_v2",
            required_variant_key: "on",
        }, 100)?;
        * = engine.addPrerequisite("agent_auto_checkout", PrerequisiteInput {
            flag_key: "agent_browser_tools",
            required_variant_key: "on",
        }, 101)?;

        // Direct self-cycle must fail with CyclicPrerequisite
        const self_cyc = engine.addPrerequisite("agent_sandbox_v2", PrerequisiteInput {
            flag_key: "agent_sandbox_v2",
            required_variant_key: "on",
        }, 102);
        expect(self_cyc == error.CyclicPrerequisite);

        // Transitive 3-node cycle (sandbox -> auto_checkout -> browser -> sandbox) must fail
        const trans_cyc = engine.addPrerequisite("agent_sandbox_v2", PrerequisiteInput {
            flag_key: "agent_auto_checkout",
            required_variant_key: "on",
        }, 103);
        expect(trans_cyc == error.CyclicPrerequisite);

        // All prerequisites satisfied -> agent_auto_checkout evaluates to "on"
        {
            let d = engine.evaluate(alloc, "agent_auto_checkout", EvalContext {
                tenant_id: "tenant-ok",
                now_ms: 200,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "on"));
            expect_eq(d.reason, EvalReason.PercentageRollout);
        }

        // Kill root prerequisite `agent_sandbox_v2` for tenant-ok -> cascades PrerequisiteFailed to leaf
        * = engine.emergencyKillTenantFlag("agent_sandbox_v2", "tenant-ok", "sandbox crash", 210)?;
        {
            let d = engine.evaluate(alloc, "agent_auto_checkout", EvalContext {
                tenant_id: "tenant-ok",
                now_ms: 211,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "off"));
            expect_eq(d.reason, EvalReason.PrerequisiteFailed);
            expect(d.is_fallback);
        }

        // Another tenant is unaffected
        {
            let d = engine.evaluate(alloc, "agent_auto_checkout", EvalContext {
                tenant_id: "tenant-other",
                now_ms: 212,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "on"));
            expect_eq(d.reason, EvalReason.PercentageRollout);
        }
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok);
});

// ============================================================================
// Scenario 4: Emergency Kill-Switch, Restore, Telemetry & Markdown Report
// ============================================================================

test("4. @cap/agent-feature-flags — emergency kill-switch, restore & Markdown ops report", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let engine = FeatureFlagEngine.init(alloc)?;
        defer engine.deinit();

        const variants: []const VariantInput = &.{
            VariantInput { key: "safe_v1", payload: "gpt-4o-mini", weight_bps: 0 },
            VariantInput { key: "canary_v2", payload: "claude-sonnet", weight_bps: BPS_SCALE },
        };

        * = engine.registerFlag(FlagDefinitionInput {
            flag_key: "codegen_model",
            salt: "cg-salt",
            default_variant_key: "safe_v1",
            fallback_variant_key: "safe_v1",
            rollout_bps: BPS_SCALE,
            variants: variants,
            now_ms: 1000,
        })?;

        // Normal hit -> canary_v2
        {
            let d = engine.evaluate(alloc, "codegen_model", EvalContext {
                tenant_id: "t-01",
                user_id: "u-01",
                now_ms: 1100,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "canary_v2"));
        }

        // Emergency global kill -> immediate fallback to safe_v1
        * = engine.emergencyKillFlag("codegen_model", "p99 latency spike > 15s", 1200)?;
        {
            let d = engine.evaluate(alloc, "codegen_model", EvalContext {
                tenant_id: "t-01",
                user_id: "u-01",
                now_ms: 1205,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "safe_v1"));
            expect_eq(d.reason, EvalReason.KillSwitchGlobal);
            expect(d.is_fallback);
        }

        // Restore -> resumes canary_v2
        * = engine.restoreFlag("codegen_model", 1300)?;
        {
            let d = engine.evaluate(alloc, "codegen_model", EvalContext {
                tenant_id: "t-01",
                user_id: "u-01",
                now_ms: 1305,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "canary_v2"));
            expect_eq(d.reason, EvalReason.PercentageRollout);
        }

        // Verify per-flag telemetry, exposure audit log, kill log & Markdown report
        let stats = engine.getFlagStats(alloc, "codegen_model")?;
        defer stats.deinit();
        expect_eq(stats.total_evaluations, @as(u64, 3));
        expect_eq(stats.kill_switch_hits, @as(u64, 1));
        expect_eq(stats.rollout_hits, @as(u64, 2));
        expect_eq(stats.variants.len, @as(usize, 2));

        let exposures = engine.listExposures(alloc, "codegen_model", "t-01", 10)?;
        defer exposures.deinit();
        expect_eq(exposures.len(), @as(usize, 3));
        expect_eq(exposures.items[1].reason, EvalReason.KillSwitchGlobal);

        let kills = engine.listKillSwitchEvents(alloc, 10)?;
        defer kills.deinit();
        expect_eq(kills.len(), @as(usize, 2));
        expect_eq(kills.items[0].action, KillActionKind.KillGlobal);
        expect_eq(kills.items[1].action, KillActionKind.RestoreGlobal);

        const md = engine.renderMarkdownReport(alloc)?;
        defer alloc.free(md);
        expect(std.mem.indexOf(u8, md, "# Agent Feature Flags & Experimentation Report") != null);
        expect(std.mem.indexOf(u8, md, "`codegen_model`") != null);
        expect(std.mem.indexOf(u8, md, "p99 latency spike > 15s") != null);

        // Hub-wide emergencyKillAll
        const killed_cnt = engine.emergencyKillAll("incident-sev1", 1400)?;
        expect_eq(killed_cnt, @as(usize, 1));
        const m = engine.getMetrics();
        expect_eq(m.killed_flag_count, @as(usize, 1));
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("FFL1") Archive, Tamper Check & Lossless Restore
// ============================================================================

test("5. @cap/agent-feature-flags — FFL1 Zstd archive, single-bit tamper & cold restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let src = FeatureFlagEngine.init(alloc)?;
        defer src.deinit();

        const variants: []const VariantInput = &.{
            VariantInput { key: "control", payload: "{\"model\":\"gpt-4o-mini\",\"max_tokens\":4096}", weight_bps: 5_000, description: "control group" },
            VariantInput { key: "deepseek_v3", payload: "{\"model\":\"deepseek-v3\",\"max_tokens\":8192}", weight_bps: 3_000, description: "deepseek variant" },
            VariantInput { key: "claude_sonnet", payload: "{\"model\":\"claude-3.7-sonnet\",\"max_tokens\":8192}", weight_bps: 2_000, description: "claude variant" },
        };

        * = src.registerFlag(FlagDefinitionInput {
            flag_key: "flag_base_gate",
            description: "Base gate prerequisite flag",
            salt: "base-salt-2026",
            default_variant_key: "control",
            fallback_variant_key: "control",
            rollout_bps: BPS_SCALE,
            variants: variants,
            now_ms: 1000,
        })?;

        * = src.registerFlag(FlagDefinitionInput {
            flag_key: "flag_llm_ab_test",
            description: "Production multi-tenant LLM A/B/n routing",
            salt: "ab-salt-2026",
            default_variant_key: "control",
            fallback_variant_key: "control",
            rollout_bps: BPS_SCALE,
            variants: variants,
            now_ms: 1001,
        })?;

        const conds: []const RuleConditionInput = &.{
            RuleConditionInput { attr_key: "tier", op: MatchOp.TierAtLeast, value: "enterprise" },
            RuleConditionInput { attr_key: "region", op: MatchOp.InList, value: "us-east,us-west,eu-central" },
        };
        * = src.addTargetingRule("flag_llm_ab_test", TargetingRuleInput {
            rule_id: "ent-global-route",
            priority: 10,
            conditions: conds,
            serve_variant_key: "claude_sonnet",
            rollout_bps: BPS_SCALE,
        }, 1002)?;

        * = src.setTenantOverride("flag_llm_ab_test", TenantOverrideInput {
            tenant_id: "tenant-alpha",
            kind: OverrideKind.AllowVariant,
            variant_key: "deepseek_v3",
            reason: "alpha pinned",
            updated_at_ms: 1003,
        })?;
        * = src.setTenantOverride("flag_llm_ab_test", TenantOverrideInput {
            tenant_id: "tenant-beta",
            kind: OverrideKind.Deny,
            reason: "beta suspended",
            updated_at_ms: 1004,
        })?;
        * = src.emergencyKillTenantFlag("flag_base_gate", "tenant-beta", "beta incident", 1005)?;

        // Generate 80 exposure events for realistic archive compression ratio
        let i: usize = 0;
        while (i < 80) {
            const tid = if (i % 2 == 0) "tenant-alpha" else "tenant-beta";
            let d = src.evaluate(alloc, "flag_llm_ab_test", EvalContext {
                tenant_id: tid,
                tier: TenantTier.Pro,
                region: "us-east",
                now_ms: 2000 + @as(i64, @intCast(i)),
                record_exposure: true,
            })?;
            d.deinit();
            i += 1;
        }

        // Export full "FFL1" Zstd archive
        const archive = src.exportArchive(alloc)?;
        defer alloc.free(archive);

        const hdr = inspectArchiveHeader(archive)?;
        expect(std.mem.eql(u8, &hdr.magic, FFL_MAGIC));
        expect_eq(hdr.flag_count, @as(u32, 2));
        expect(hdr.compressed_len < hdr.raw_len);

        const ratio_bps = hdr.compressionRatioBps();
        std.debug.print(
            "\n[FFL1 Archive] raw={d}B -> compressed={d}B (total={d}B, ratio={d}.{d:0>2}%)\n",
            .{ hdr.raw_len, hdr.compressed_len, archive.len, ratio_bps / 100, ratio_bps % 100 },
        );

        // Single-bit tamper in compressed payload -> ChecksumMismatch
        let tampered = alloc.dupe(u8, archive)?;
        defer alloc.free(tampered);
        tampered[FFL_HEADER_SIZE + 2] ^= 0x01;

        const hdr_err = inspectArchiveHeader(tampered);
        expect(hdr_err == error.ChecksumMismatch);

        // Single-bit tamper in header -> ChecksumMismatch
        let hdr_tampered = alloc.dupe(u8, archive)?;
        defer alloc.free(hdr_tampered);
        hdr_tampered[8] ^= 0x04;
        let dst_bad = FeatureFlagEngine.init(alloc)?;
        defer dst_bad.deinit();
        const imp_err = dst_bad.importArchive(hdr_tampered);
        expect(imp_err == error.ChecksumMismatch);

        // Cross-instance lossless cold restore
        let dst = FeatureFlagEngine.init(alloc)?;
        defer dst.deinit();
        const rep = dst.importArchive(archive)?;
        expect_eq(rep.flags_restored, @as(usize, 2));
        expect_eq(rep.rules_restored, @as(usize, 1));
        expect_eq(rep.overrides_restored, @as(usize, 2));
        expect_eq(rep.exposure_events_restored, @as(usize, 80));

        // Verify restored decisions match source identically
        {
            let da = dst.evaluate(alloc, "flag_llm_ab_test", EvalContext {
                tenant_id: "tenant-alpha",
                now_ms: 3000,
                record_exposure: false,
            })?;
            defer da.deinit();
            expect(std.mem.eql(u8, da.variant_key, "deepseek_v3"));
            expect_eq(da.reason, EvalReason.TenantOverride);

            let db = dst.evaluate(alloc, "flag_llm_ab_test", EvalContext {
                tenant_id: "tenant-beta",
                now_ms: 3001,
                record_exposure: false,
            })?;
            defer db.deinit();
            expect(std.mem.eql(u8, db.variant_key, "control"));
            expect_eq(db.reason, EvalReason.TenantDenylist);
        }

        // Single-tenant export only retains tenant-alpha's overrides & exposures
        const t_archive = src.exportTenantArchive(alloc, "tenant-alpha")?;
        defer alloc.free(t_archive);
        let tenant_dst = FeatureFlagEngine.init(alloc)?;
        defer tenant_dst.deinit();
        const t_rep = tenant_dst.importArchive(t_archive)?;
        expect_eq(t_rep.flags_restored, @as(usize, 2));
        expect_eq(t_rep.overrides_restored, @as(usize, 1));
        expect_eq(t_rep.exposure_events_restored, @as(usize, 40));

        // tenant-beta's Deny override was NOT leaked into tenant-alpha's archive
        {
            let db = tenant_dst.evaluate(alloc, "flag_llm_ab_test", EvalContext {
                tenant_id: "tenant-beta",
                now_ms: 3010,
                record_exposure: false,
            })?;
            defer db.deinit();
            expect(db.reason != EvalReason.TenantDenylist);
        }
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok);
});
