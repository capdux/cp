// Standalone verification suite for @agent/memoryGraph Memory Hypercube v2
// Ported & expanded from /data/dev/capchat/test/testStage22MemoryHypercubeV2.cp
// Verifies with std.heap.DebugAllocator 0-byte leak check:
//   1. 8-Layer Orthogonal Coordinates & Canonical URI round-trip
//   2. Zero-Trust RBAC Visibility (priv / role / prj / org / pub, cross-user & cross-org isolation, canWrite)
//   3. Exact Reference / Bit-Tag / In-Memory FTS5+BM25 Retrieval + SQLite WAL/FTS5 DDL & Query Builders
//   4. 1-Hop Entity & Cross-App Knowledge Graph Traversal (`U3 --powers--> L1`) with RBAC filtering
//   5. 8-Layer Skill Overlay Resolver (deterministic cascade precedence, JSON merge, tombstones, role ACL)
//   6. Memory Inspector (8-layer stats, RBAC audit, pin/forget, JSON/Markdown export) & Tiered Compaction
//   7. Additive coexistence with existing MemoryGraphHub API

const std = @import("std");
import { expect, expect_eq } from "cap:test";
import {
    MemoryGraphHub,
    EntityInput,
    hypercube,
    HypercubeError,
    TAG_BIT_SAFETY,
    TAG_BIT_DESIGNATOR,
    TAG_BIT_POWER,
    TAG_BIT_SCHEDULE,
    TAG_BIT_COST,
    RANK_SYS_PINNED_SAFETY,
    RANK_EXACT_ENTITY,
    RANK_GRAPH_1HOP_FLOOR,
    SQLITE_WAL_PRAGMAS,
    SQLITE_HYPERCUBE_SCHEMA_DDL,
    buildSqliteRecallSql,
    ScopeLayer,
    Visibility,
    MemoryTier,
    OverlayCascadeMode,
    HypercubeCoord,
    AccessContext,
    parseScopeLayer,
    scopeLayerName,
    formatCanonicalLayerKey,
    canRead,
    canWrite,
    HypercubeMemoryInput,
    HypercubeEdgeInput,
    RecallOptions,
    SkillOverlayInput,
    InspectorOptions,
    HypercubeStore,
} from "@agent/memoryGraph";

fn has(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn runAllTests(alloc: std.mem.Allocator): ! {
    // ========================================================================
    // 1. 8-Layer Orthogonal Coordinates & Canonical URI Round-Trip
    // ========================================================================
    expect_eq(parseScopeLayer("top"), 0);
    expect_eq(parseScopeLayer("topic"), 0);
    expect_eq(parseScopeLayer("scn"), 1);
    expect_eq(parseScopeLayer("prj"), 2);
    expect_eq(parseScopeLayer("usr"), 3);
    expect_eq(parseScopeLayer("org"), 4);
    expect_eq(parseScopeLayer("app"), 5);
    expect_eq(parseScopeLayer("dom"), 6);
    expect_eq(parseScopeLayer("industry"), 6);
    expect_eq(parseScopeLayer("sys"), 7);
    expect_eq(parseScopeLayer("invalid_layer"), -1);
    expect(std.mem.eql(u8, scopeLayerName(2), "prj"));
    expect(std.mem.eql(u8, scopeLayerName(6), "dom"));
    expect(ScopeLayer.Sys.defaultVisibility() == Visibility.Pub);
    expect(ScopeLayer.User.defaultVisibility() == Visibility.Priv);
    expect(ScopeLayer.Org.defaultVisibility() == Visibility.Org);
    expect(ScopeLayer.Prj.defaultVisibility() == Visibility.Prj);

    const coord_full = HypercubeCoord {
        user_key: "u_ee",
        role: "hw_eng",
        org_id: "org_hw",
        sys_key: "capdux_core",
        dom_key: "eda",
        app_key: "capeda",
        prj_key: "mb_rev3",
        scene_key: "power_rail",
        topic_key: "mb_rev3:thermal",
        entity_id: "U3",
    };
    let uri = coord_full.formatCanonicalUri(alloc)?;
    defer uri.~init();
    const parsed_coord = HypercubeCoord.parseCanonicalUri(uri.asSlice());
    expect(std.mem.eql(u8, parsed_coord.org_id, "org_hw"));
    expect(std.mem.eql(u8, parsed_coord.user_key, "u_ee"));
    expect(std.mem.eql(u8, parsed_coord.role, "hw_eng"));
    expect(std.mem.eql(u8, parsed_coord.dom_key, "eda"));
    expect(std.mem.eql(u8, parsed_coord.app_key, "capeda"));
    expect(std.mem.eql(u8, parsed_coord.prj_key, "mb_rev3"));
    expect(std.mem.eql(u8, parsed_coord.scene_key, "power_rail"));
    expect(std.mem.eql(u8, parsed_coord.topic_key, "mb_rev3:thermal"));
    expect(std.mem.eql(u8, parsed_coord.entity_id, "U3"));

    let layer_key = formatCanonicalLayerKey(alloc, ScopeLayer.Prj, "house_08")?;
    defer layer_key.~init();
    expect(std.mem.eql(u8, layer_key.asSlice(), "prj:house_08"));

    // ========================================================================
    // 2. Zero-Trust RBAC Visibility (priv / role / prj / org / pub)
    // ========================================================================
    let store = HypercubeStore.init(alloc);
    defer store.deinit();

    // CapBIM Enterprise RBAC: Procurement secret bid price (vis=role) + shared delay (vis=prj)
    let id_price = store.remember(HypercubeMemoryInput {
        memory_id: "bim_price",
        layer: ScopeLayer.Prj,
        scope_key: "house_08",
        org_id: "org_buildco",
        owner_usr: "u_buyer",
        vis: Visibility.Role,
        role_acl: "procurement,boss",
        subject: "rebar_bid",
        summary: "Rebar confidential bid price 3850/ton",
        tags: "rebar,bid,confidential",
        tag_bits: TAG_BIT_COST,
        now_ms: 1000,
    })?;
    defer id_price.~init();

    let id_delay = store.remember(HypercubeMemoryInput {
        memory_id: "bim_delay",
        layer: ScopeLayer.Prj,
        scope_key: "house_08",
        org_id: "org_buildco",
        owner_usr: "u_buyer",
        vis: Visibility.Prj,
        subject: "rebar_schedule",
        summary: "Rebar delivery delayed by 2 days",
        tags: "rebar,schedule,delay",
        tag_bits: TAG_BIT_SCHEDULE,
        now_ms: 1001,
    })?;
    defer id_delay.~init();

    // Strict private memory owned by u_buyer (MUST NEVER leak to u_site OR u_boss!)
    let id_priv = store.remember(HypercubeMemoryInput {
        memory_id: "buyer_private_note",
        layer: ScopeLayer.User,
        scope_key: "u_buyer",
        org_id: "org_buildco",
        owner_usr: "u_buyer",
        vis: Visibility.Priv,
        summary: "Personal salary negotiation notes",
        now_ms: 1002,
    })?;
    defer id_priv.~init();

    // System pinned safety redline (vis=pub, rank=1000)
    let id_sys = store.remember(HypercubeMemoryInput {
        memory_id: "sys_safety_redline",
        layer: ScopeLayer.Sys,
        scope_key: "capdux_core",
        vis: Visibility.Pub,
        summary: "Never execute destructive operations without user confirmation",
        tag_bits: TAG_BIT_SAFETY,
        pinned: true,
        now_ms: 1003,
    })?;
    defer id_sys.~init();

    // Site engineer sees shared delay & sys safety, NEVER sees confidential bid price or buyer private note
    let rec_site = store.recall(
        alloc,
        HypercubeCoord {
            org_id: "org_buildco",
            user_key: "u_site",
            role: "site_eng",
            prj_key: "house_08",
        },
        RecallOptions {},
    )?;
    defer rec_site.deinit();
    expect(rec_site.containsMemoryId("bim_delay"));
    expect(rec_site.containsMemoryId("sys_safety_redline"));
    expect(!rec_site.containsMemoryId("bim_price"));
    expect(!rec_site.containsMemoryId("buyer_private_note"));
    expect(rec_site.blocked_by_rbac >= 1);
    // Sys pinned safety redline MUST be rank 1000 at index 0
    expect_eq(rec_site.items.items[0].rank_score, RANK_SYS_PINNED_SAFETY);
    expect(std.mem.eql(u8, rec_site.items.items[0].memory_id.asSlice(), "sys_safety_redline"));

    // Boss sees BOTH delay and bid price, STILL cannot see u_buyer's private memory!
    let rec_boss = store.recall(
        alloc,
        HypercubeCoord {
            org_id: "org_buildco",
            user_key: "u_boss",
            role: "boss",
            prj_key: "house_08",
        },
        RecallOptions {},
    )?;
    defer rec_boss.deinit();
    expect(rec_boss.containsMemoryId("bim_delay"));
    expect(rec_boss.containsMemoryId("bim_price"));
    expect(!rec_boss.containsMemoryId("buyer_private_note"));

    // Cross-org isolation: boss of another org NEVER sees org_buildco's prj or role memories
    let rec_other_org = store.recall(
        alloc,
        HypercubeCoord {
            org_id: "org_rival",
            user_key: "u_rival_boss",
            role: "boss",
            prj_key: "house_08",
        },
        RecallOptions {},
    )?;
    defer rec_other_org.deinit();
    expect(!rec_other_org.containsMemoryId("bim_delay"));
    expect(!rec_other_org.containsMemoryId("bim_price"));
    expect(rec_other_org.containsMemoryId("sys_safety_redline"));

    // Direct canRead & canWrite checks (including rememberAuthorized rejection)
    const site_ctx = AccessContext { org_id: "org_buildco", user_key: "u_site", role: "site_eng" };
    const buyer_ctx = AccessContext { org_id: "org_buildco", user_key: "u_buyer", role: "procurement" };
    expect(!canRead(site_ctx, Visibility.Priv, "org_buildco", "u_buyer", ""));
    expect(canRead(buyer_ctx, Visibility.Priv, "org_buildco", "u_buyer", ""));
    expect(!canWrite(site_ctx, ScopeLayer.Sys, Visibility.Pub, "self", "", ""));
    expect(!canWrite(site_ctx, ScopeLayer.User, Visibility.Priv, "org_buildco", "u_buyer", ""));
    const before_nodes = store.nodeCount();
    if (ok_id := store.rememberAuthorized(site_ctx, HypercubeMemoryInput {
        memory_id: "illegal_sys_write",
        layer: ScopeLayer.Sys,
        scope_key: "capdux_core",
        vis: Visibility.Pub,
        summary: "Unauthorized system write attempt",
        now_ms: 1004,
    }) catch null) {
        let tmp_id = move ok_id;
        tmp_id.~init();
        expect(false);
    }
    expect_eq(store.nodeCount(), before_nodes);

    // ========================================================================
    // 3. 1-Hop Entity Graph Traversal (`U3 --powers--> L1`) + RBAC Filter
    // ========================================================================
    let id_l1 = store.remember(HypercubeMemoryInput {
        memory_id: "eda_l1",
        layer: ScopeLayer.Prj,
        scope_key: "mb_rev3",
        org_id: "org_hw",
        vis: Visibility.Prj,
        entity_id: "L1",
        subject: "inductor_spec",
        summary: "L1 inductor requires >= 3.5A saturation current",
        tags: "L1,power,inductor",
        tag_bits: TAG_BIT_POWER | TAG_BIT_DESIGNATOR,
        now_ms: 2000,
    })?;
    defer id_l1.~init();

    // Role-restricted secret attached to L1 (must be blocked in 1-hop traversal for regular ee!)
    let id_l1_secret = store.remember(HypercubeMemoryInput {
        memory_id: "eda_l1_bom_cost",
        layer: ScopeLayer.Prj,
        scope_key: "mb_rev3",
        org_id: "org_hw",
        vis: Visibility.Role,
        role_acl: "finance,boss",
        entity_id: "L1",
        summary: "L1 unit reel negotiated price $0.14",
        tag_bits: TAG_BIT_COST,
        now_ms: 2001,
    })?;
    defer id_l1_secret.~init();

    store.addEdge(HypercubeEdgeInput {
        org_id: "org_hw",
        prj_key: "mb_rev3",
        src_ent: "U3",
        rel: "powers",
        dst_ent: "L1",
        weight: 100,
        created_at: 2002,
    })?;

    // Querying ent=U3 on another topic still pulls 1-Hop neighbor L1 memory!
    let rec_u3 = store.recall(
        alloc,
        HypercubeCoord {
            org_id: "org_hw",
            user_key: "u_ee",
            role: "hw_eng",
            entity_id: "U3",
            topic_key: "mb_rev3:thermal",
        },
        RecallOptions {},
    )?;
    defer rec_u3.deinit();
    expect(rec_u3.containsMemoryId("eda_l1"));
    expect(!rec_u3.containsMemoryId("eda_l1_bom_cost"));
    expect_eq(rec_u3.graph_hits, 1);
    let rec_u3_json = rec_u3.toJson(alloc)?;
    defer rec_u3_json.~init();
    expect(has(rec_u3_json.asSlice(), "\"graph_1hop\":true"));

    // Standalone 1-Hop traversal verifies edge + visibility filtering + cross-org isolation
    let hop_ee = store.traverse1Hop(
        alloc,
        AccessContext { org_id: "org_hw", user_key: "u_ee", role: "hw_eng" },
        "U3",
        16,
    )?;
    defer hop_ee.deinit();
    expect_eq(hop_ee.edges.len, 1);
    expect_eq(hop_ee.memories.len, 1);
    expect_eq(hop_ee.blocked_by_rbac, 1);
    expect(hop_ee.memories.items[0].rank_score >= RANK_GRAPH_1HOP_FLOOR);

    let hop_other_org = store.traverse1Hop(
        alloc,
        AccessContext { org_id: "org_rival", user_key: "u_spy", role: "boss" },
        "U3",
        16,
    )?;
    defer hop_other_org.deinit();
    expect_eq(hop_other_org.edges.len, 0);
    expect_eq(hop_other_org.memories.len, 0);

    // ========================================================================
    // 4. Exact Reference / Bit-Tag / FTS5+BM25 + SQLite WAL/FTS5 Helpers
    // ========================================================================
    // Bit-tag + exact reference designator retrieval
    let rec_tag = store.recall(
        alloc,
        HypercubeCoord { org_id: "org_hw", user_key: "u_ee", role: "hw_eng", prj_key: "mb_rev3" },
        RecallOptions {
            required_tag_bits: TAG_BIT_POWER | TAG_BIT_DESIGNATOR,
            exact_tag: "inductor",
            exact_ref: "L1",
            query: "satur* \"saturation current\" -price",
        },
    )?;
    defer rec_tag.deinit();
    expect_eq(rec_tag.count(), 1);
    expect(rec_tag.containsMemoryId("eda_l1"));
    expect_eq(rec_tag.exact_ref_hits, 1);
    expect(rec_tag.items.items[0].exact_ref_hit);
    expect(rec_tag.items.items[0].fts_score_bps > 0);
    expect(rec_tag.items.items[0].rank_score >= RANK_EXACT_ENTITY);

    // FTS5 negation test: exclude confidential bid price even for boss
    let rec_neg = store.recall(
        alloc,
        HypercubeCoord { org_id: "org_buildco", user_key: "u_boss", role: "boss", prj_key: "house_08" },
        RecallOptions { query: "rebar -confidential" },
    )?;
    defer rec_neg.deinit();
    expect(rec_neg.containsMemoryId("bim_delay"));
    expect(!rec_neg.containsMemoryId("bim_price"));

    // Hard token budget enforcement
    let rec_tight = store.recall(
        alloc,
        HypercubeCoord { org_id: "org_buildco", user_key: "u_boss", role: "boss", prj_key: "house_08" },
        RecallOptions { token_budget: 25 },
    )?;
    defer rec_tight.deinit();
    expect(rec_tight.truncated);
    expect_eq(rec_tight.count(), 1);

    // Verify Zero-FFI SQLite WAL/FTS5 DDL & query builders match CapChat canonical schema
    expect(has(SQLITE_WAL_PRAGMAS, "journal_mode=WAL"));
    expect(has(SQLITE_HYPERCUBE_SCHEMA_DDL, "scoped_memories_fts USING fts5"));
    expect(has(SQLITE_HYPERCUBE_SCHEMA_DDL, "CREATE TABLE IF NOT EXISTS memory_edges"));
    let sqlite_sql = buildSqliteRecallSql(alloc, true)?;
    defer sqlite_sql.~init();
    expect(has(sqlite_sql.asSlice(), "scoped_memories_fts MATCH ?10"));
    expect(has(sqlite_sql.asSlice(), "memory_edges"));

    // ========================================================================
    // 5. 8-Layer Skill Overlay Resolver (Cascade Merge, Tombstone, Role ACL)
    // ========================================================================
    store.registerSkill(SkillOverlayInput {
        skill_id: "drc_checker",
        layer: ScopeLayer.Sys,
        scope_key: "capdux_core",
        name: "Core DRC",
        manifest_json: "{\"timeout\":30,\"mode\":\"safe\",\"clearance_mm\":0.2}",
        priority: 10,
        updated_at: 3000,
    })?;
    store.registerSkill(SkillOverlayInput {
        skill_id: "drc_checker",
        layer: ScopeLayer.Dom,
        scope_key: "eda",
        name: "EDA DRC",
        manifest_json: "{\"clearance_mm\":0.15,\"net_check\":true}",
        priority: 20,
        updated_at: 3001,
    })?;
    store.registerSkill(SkillOverlayInput {
        skill_id: "drc_checker",
        layer: ScopeLayer.App,
        scope_key: "capeda",
        name: "CapEDA DRC",
        manifest_json: "{\"via_stitch\":true}",
        priority: 30,
        updated_at: 3002,
    })?;
    store.registerSkill(SkillOverlayInput {
        skill_id: "drc_checker",
        layer: ScopeLayer.Org,
        scope_key: "org_hw",
        name: "OrgHW DRC",
        manifest_json: "{\"clearance_mm\":0.12}",
        priority: 40,
        updated_at: 3003,
    })?;
    store.registerSkill(SkillOverlayInput {
        skill_id: "drc_checker",
        layer: ScopeLayer.User,
        scope_key: "u_ee",
        name: "EE Personal DRC",
        manifest_json: "{\"mode\":\"personal_fast\"}",
        priority: 50,
        updated_at: 3004,
    })?;
    store.registerSkill(SkillOverlayInput {
        skill_id: "drc_checker",
        layer: ScopeLayer.Prj,
        scope_key: "mb_rev3",
        name: "MB_Rev3 DRC",
        manifest_json: "{\"mode\":\"turbo\",\"impedance_ohm\":50}",
        priority: 60,
        updated_at: 3005,
    })?;
    // Tombstone masking test: enabled at Sys, disabled at Scene
    store.registerSkill(SkillOverlayInput {
        skill_id: "auto_route",
        layer: ScopeLayer.Sys,
        scope_key: "capdux_core",
        name: "Auto Router",
        enabled: true,
        updated_at: 3006,
    })?;
    store.registerSkill(SkillOverlayInput {
        skill_id: "auto_route",
        layer: ScopeLayer.Scene,
        scope_key: "power_rail",
        name: "Auto Router Disabled for Power Rail",
        enabled: false,
        updated_at: 3007,
    })?;
    // Role-restricted skill
    store.registerSkill(SkillOverlayInput {
        skill_id: "bom_margin_audit",
        layer: ScopeLayer.Org,
        scope_key: "org_hw",
        name: "BOM Margin Audit",
        role_acl: "finance,boss",
        enabled: true,
        updated_at: 3008,
    })?;

    // ScopedSpecificFirst: Prj wins over User/Org/App/Dom/Sys; auto_route masked; bom_margin_audit blocked for hw_eng
    let resolved_scoped = store.resolveSkills(alloc, coord_full, OverlayCascadeMode.ScopedSpecificFirst)?;
    defer resolved_scoped.deinit();
    expect_eq(resolved_scoped.count(), 1);
    expect_eq(resolved_scoped.disabled_count, 1);
    expect_eq(resolved_scoped.blocked_by_role, 1);
    const drc_idx = resolved_scoped.findIndexById("drc_checker") ?? unreachable;
    const drc_item = &resolved_scoped.skills.items[drc_idx];
    expect(drc_item.winning_layer == ScopeLayer.Prj);
    expect_eq(drc_item.layers_merged, 6);
    expect(std.mem.eql(u8, drc_item.cascade_trace.asSlice(), "sys->dom->app->org->user->prj"));
    // Verify base keys preserved + upper layer overrides merged cleanly!
    expect(has(drc_item.merged_manifest_json.asSlice(), "\"timeout\":30"));
    expect(has(drc_item.merged_manifest_json.asSlice(), "\"clearance_mm\":0.12"));
    expect(has(drc_item.merged_manifest_json.asSlice(), "\"mode\":\"turbo\""));
    expect(has(drc_item.merged_manifest_json.asSlice(), "\"impedance_ohm\":50"));

    // UserOverrideTop: User wins over Prj
    let resolved_user_top = store.resolveSkills(alloc, coord_full, OverlayCascadeMode.UserOverrideTop)?;
    defer resolved_user_top.deinit();
    const u_idx = resolved_user_top.findIndexById("drc_checker") ?? unreachable;
    expect(resolved_user_top.skills.items[u_idx].winning_layer == ScopeLayer.User);
    expect(has(resolved_user_top.skills.items[u_idx].merged_manifest_json.asSlice(), "\"mode\":\"personal_fast\""));

    // ========================================================================
    // 6. Memory Inspector (Audit, Pin, Forget, Snapshot) & Tiered Compaction
    // ========================================================================
    let insp = store.inspectMemories(
        alloc,
        AccessContext { org_id: "org_hw", user_key: "u_ee", role: "hw_eng" },
        InspectorOptions {},
    )?;
    defer insp.deinit();
    expect(insp.containsMemoryId("eda_l1"));
    expect(!insp.containsMemoryId("eda_l1_bom_cost"));
    expect(!insp.containsMemoryId("bim_price"));
    expect(insp.blocked_by_rbac_count >= 3);
    let insp_json = insp.toJson(alloc)?;
    defer insp_json.~init();
    expect(has(insp_json.asSlice(), "\"blocked_by_rbac_count\":"));
    let insp_md = insp.toMarkdownReport(alloc)?;
    defer insp_md.~init();
    expect(has(insp_md.asSlice(), "# Memory Hypercube Inspector Report"));

    // Pin -> Forget -> immediately vanishes from recall & active inspect
    store.pinMemory("eda_l1", true, 5001)?;
    store.forgetMemory("eda_l1", 5002)?;
    let rec_after_forget = store.recall(
        alloc,
        HypercubeCoord { org_id: "org_hw", user_key: "u_ee", role: "hw_eng", entity_id: "U3" },
        RecallOptions {},
    )?;
    defer rec_after_forget.deinit();
    expect(!rec_after_forget.containsMemoryId("eda_l1"));

    // Nightly stale Hot -> Warm compaction sweep (like testStage22 step 6)
    const compacted_stale = store.compactStaleHot(8000, 9000);
    expect(compacted_stale >= 2);

    // Scoped compaction with source_seq provenance
    let ep1 = store.remember(HypercubeMemoryInput {
        memory_id: "ep_1",
        layer: ScopeLayer.Topic,
        scope_key: "sprint_9",
        org_id: "org_hw",
        summary: "Draft schematic review pass 1",
        source_seq: 41,
        now_ms: 9100,
    })?;
    defer ep1.~init();
    let ep2 = store.remember(HypercubeMemoryInput {
        memory_id: "ep_2",
        layer: ScopeLayer.Topic,
        scope_key: "sprint_9",
        org_id: "org_hw",
        summary: "Draft schematic review pass 2",
        source_seq: 42,
        now_ms: 9101,
    })?;
    defer ep2.~init();
    let cmp_rep = store.compactScope(alloc, ScopeLayer.Topic, "sprint_9", MemoryTier.Warm, "", 9200)?;
    defer cmp_rep.deinit();
    expect_eq(cmp_rep.compacted_count, 2);
    expect_eq(cmp_rep.provenance_seq, 42);

    // ========================================================================
    // 7. Additive Coexistence with Existing MemoryGraphHub & hypercube Namespace
    // ========================================================================
    let hub = MemoryGraphHub.init(alloc)?;
    defer hub.deinit();
    let ent_res = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "org_hw",
        entity_id: "chip:U3",
        entity_type: "ic",
        name: "Buck Regulator U3",
        summary: "Main 3.3V regulator",
        confidence_bps: 9800,
        now_ms: 1000,
    })?;
    defer ent_res.deinit();
    expect(ent_res.created);

    let ns_store = hypercube.HypercubeStore.init(alloc);
    defer ns_store.deinit();
    expect_eq(ns_store.nodeCount(), 0);
}

pub fn main()! {
    let gpa = std.heap.DebugAllocator(.{}){};
    {
        const alloc = gpa.allocator();
        runAllTests(alloc)?;
    }
    const leaked = gpa.deinit();
    expect(leaked == .ok);
    std.debug.print("PASS: testAgentMemoryGraphHypercube (all 7 suites, 0 leaks)\n", .{});
}
