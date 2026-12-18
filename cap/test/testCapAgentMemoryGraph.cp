// Comprehensive end-to-end test suite for @cap/agent-memory-graph
// Covers 5 bi-temporal knowledge graph & episodic memory scenarios with
// `std.heap.DebugAllocator(.{})` 0-byte leak verification:
//   1. Multi-tenant entity & relation CRUD, strict cross-tenant isolation, attribute/search queries,
//      bi-temporal validity filtering & manual relation invalidation
//   2. `assertFunctionalFact` automatic conflict supersession (`valid_until_ms` closure +
//      `superseded_by_edge_id` lineage) & `as_of_ms` time-travel verification across old/new slices
//   3. Cycle-safe multi-hop BFS `traverseNeighborhood`, `findShortestPath` across time slices &
//      compact `renderSubgraphContext` LLM prompt rendering
//   4. Tenant/hub graph metrics (`getTenantStats` / `getMetrics`) & `renderMarkdownReport` validation
//   5. RFC 8878 Zstd ("MGR1") archive compression, single-bit tamper detection (`ChecksumMismatch`),
//      full & single-tenant privacy-isolated export, cross-instance lossless restore & real compression ratio

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    MGR_MAGIC,
    MGR_HEADER_SIZE,
    NO_EXPIRY_MS,
    MemoryGraphError,
    EdgeStatus,
    TraversalDirection,
    MemoryGraphConfig,
    AttrKv,
    EntityInput,
    RelationInput,
    InvalidateRelationInput,
    TraversalOptions,
    ShortestPathOptions,
    ContextRenderOptions,
    MemoryGraphHub,
    isEdgeValidAt,
    inspectArchiveHeader,
    renderSubgraphContext,
} from "@cap/agent-memory-graph";

test("1. Multi-tenant entity/relation CRUD, strict cross-tenant isolation & validity filtering", () => {
    let gpa = std.heap.DebugAllocator(.{}).init;
    defer expect(gpa.deinit() == .ok);
    const alloc = gpa.allocator();

    let hub = MemoryGraphHub.init(alloc)?;
    defer hub.deinit();

    // Upsert entities in tenant-acme
    const alice_attrs: [2]AttrKv = .{
        AttrKv { key: "role", value: "principal_architect" },
        AttrKv { key: "region", value: "us-west" },
    };
    let u1 = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "tenant-acme",
        entity_id: "user:alice",
        entity_type: "user",
        name: "Alice Chen",
        summary: "Leads CapClaw runtime architecture",
        confidence_bps: 9_800,
        attributes: &alice_attrs,
        now_ms: 1_000,
    })?;
    defer u1.deinit();
    expect(u1.created);
    expect_eq(u1.version, 1);

    // Update same entity -> version increments to 2
    let u1_v2 = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "tenant-acme",
        entity_id: "user:alice",
        entity_type: "user",
        name: "Alice Chen",
        summary: "Leads CapClaw & Capdux runtime architecture",
        confidence_bps: 10_000,
        attributes: &alice_attrs,
        now_ms: 1_100,
    })?;
    defer u1_v2.deinit();
    expect(!u1_v2.created);
    expect_eq(u1_v2.version, 2);

    let p1 = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "tenant-acme",
        entity_id: "proj:capclaw",
        entity_type: "project",
        name: "CapClaw",
        summary: "Autonomous agent framework",
        confidence_bps: 9_500,
        now_ms: 1_200,
    })?;
    defer p1.deinit();

    // Same entity_id in tenant-beta is completely isolated
    let b1 = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "tenant-beta",
        entity_id: "user:alice",
        entity_type: "user",
        name: "Alice Beta",
        summary: "Independent customer in tenant-beta",
        confidence_bps: 9_000,
        now_ms: 1_300,
    })?;
    defer b1.deinit();
    expect(b1.created);
    expect_eq(hub.tenantCount(), 2);

    let acme_alice = hub.getEntity(alloc, "tenant-acme", "user:alice")?;
    defer acme_alice.deinit();
    expect(std.mem.eql(u8, acme_alice.name, "Alice Chen"));
    expect_eq(acme_alice.version, 2);
    expect_eq(acme_alice.attributes.len, 2);

    let beta_alice = hub.getEntity(alloc, "tenant-beta", "user:alice")?;
    defer beta_alice.deinit();
    expect(std.mem.eql(u8, beta_alice.name, "Alice Beta"));
    expect_eq(beta_alice.version, 1);

    // Cross-tenant isolation: tenant-beta cannot see proj:capclaw
    expect(!hub.hasEntity("tenant-beta", "proj:capclaw"));

    // Add time-bounded relation in tenant-acme: valid [2_000, 5_000)
    let r1 = hub.addRelation(alloc, RelationInput {
        tenant_id: "tenant-acme",
        edge_id: "edge:owns-1",
        source_id: "user:alice",
        relation: "leads_project",
        target_id: "proj:capclaw",
        fact_text: "Alice leads CapClaw during Q1",
        source_episode_id: "ep-001",
        confidence_bps: 9_600,
        valid_from_ms: 2_000,
        valid_until_ms: 5_000,
    })?;
    defer r1.deinit();

    // Validity window checks
    let edges_before = hub.listEdges(alloc, "tenant-acme", 1_500, false)?;
    defer edges_before.deinit();
    expect_eq(edges_before.len(), 0);

    let edges_during = hub.listEdges(alloc, "tenant-acme", 3_000, false)?;
    defer edges_during.deinit();
    expect_eq(edges_during.len(), 1);

    let edges_after = hub.listEdges(alloc, "tenant-acme", 5_000, false)?;
    defer edges_after.deinit();
    expect_eq(edges_after.len(), 0);

    // Manual invalidation of an open-ended edge
    let r2 = hub.addRelation(alloc, RelationInput {
        tenant_id: "tenant-acme",
        edge_id: "edge:reviews-1",
        source_id: "user:alice",
        relation: "reviews_pr",
        target_id: "proj:capclaw",
        valid_from_ms: 2_500,
    })?;
    defer r2.deinit();

    hub.invalidateRelation(InvalidateRelationInput {
        tenant_id: "tenant-acme",
        edge_id: "edge:reviews-1",
        valid_until_ms: 4_000,
        reason: "rotated_off_review_duty",
    })?;

    let inv_edge = hub.getEdge(alloc, "tenant-acme", "edge:reviews-1")?;
    defer inv_edge.deinit();
    expect(inv_edge.status == .Invalidated);
    expect_eq(inv_edge.valid_until_ms, 4_000);
    expect(std.mem.eql(u8, inv_edge.invalidation_reason, "rotated_off_review_duty"));

    // Search helpers
    let users = hub.searchEntitiesByType(alloc, "tenant-acme", "user")?;
    defer users.deinit();
    expect_eq(users.len(), 1);

    let by_name = hub.findEntitiesByName(alloc, "tenant-acme", "capclaw")?;
    defer by_name.deinit();
    expect_eq(by_name.len(), 1);

    // Removing entity cascades incident edge cleanup
    const removed = hub.removeEntity("tenant-acme", "proj:capclaw")?;
    expect_eq(removed, 2);
    expect(!hub.hasEntity("tenant-acme", "proj:capclaw"));
});

test("2. Functional fact conflict supersession & as_of_ms time-travel lineage", () => {
    let gpa = std.heap.DebugAllocator(.{}).init;
    defer expect(gpa.deinit() == .ok);
    const alloc = gpa.allocator();

    let hub = MemoryGraphHub.init(alloc)?;
    defer hub.deinit();

    // Seed entities: user + 3 LLM models
    let e_u = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "tenant-ai",
        entity_id: "user:bob",
        entity_type: "user",
        name: "Bob",
        now_ms: 100,
    })?;
    defer e_u.deinit();

    let e_m1 = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "tenant-ai",
        entity_id: "model:gpt4o",
        entity_type: "model",
        name: "GPT-4o",
        now_ms: 100,
    })?;
    defer e_m1.deinit();

    let e_m2 = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "tenant-ai",
        entity_id: "model:claude-sonnet",
        entity_type: "model",
        name: "Claude 3.7 Sonnet",
        now_ms: 100,
    })?;
    defer e_m2.deinit();

    let e_m3 = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "tenant-ai",
        entity_id: "model:gemini-pro",
        entity_type: "model",
        name: "Gemini 2.5 Pro",
        now_ms: 100,
    })?;
    defer e_m3.deinit();

    // t=1000: Bob prefers GPT-4o
    let f1 = hub.assertFunctionalFact(alloc, RelationInput {
        tenant_id: "tenant-ai",
        edge_id: "pref-1",
        source_id: "user:bob",
        relation: "prefers_model",
        target_id: "model:gpt4o",
        fact_text: "Bob chose GPT-4o for initial prototyping",
        source_episode_id: "ep-101",
        confidence_bps: 9_000,
        valid_from_ms: 1_000,
    })?;
    defer f1.deinit();
    expect_eq(f1.superseded_count, 0);

    // t=2000: Bob switches preference to Claude Sonnet -> automatically supersedes pref-1
    let f2 = hub.assertFunctionalFact(alloc, RelationInput {
        tenant_id: "tenant-ai",
        edge_id: "pref-2",
        source_id: "user:bob",
        relation: "prefers_model",
        target_id: "model:claude-sonnet",
        fact_text: "Bob switched to Claude Sonnet for coding",
        source_episode_id: "ep-102",
        confidence_bps: 9_500,
        valid_from_ms: 2_000,
    })?;
    defer f2.deinit();
    expect_eq(f2.superseded_count, 1);
    expect(std.mem.eql(u8, f2.superseded_edge_ids[0], "pref-1"));

    // t=3000: Bob switches preference to Gemini Pro -> automatically supersedes pref-2
    let f3 = hub.assertFunctionalFact(alloc, RelationInput {
        tenant_id: "tenant-ai",
        edge_id: "pref-3",
        source_id: "user:bob",
        relation: "prefers_model",
        target_id: "model:gemini-pro",
        fact_text: "Bob moved to Gemini Pro for 1M context",
        source_episode_id: "ep-103",
        confidence_bps: 9_900,
        valid_from_ms: 3_000,
    })?;
    defer f3.deinit();
    expect_eq(f3.superseded_count, 1);
    expect(std.mem.eql(u8, f3.superseded_edge_ids[0], "pref-2"));

    // Verify closed intervals and lineage links
    let old1 = hub.getEdge(alloc, "tenant-ai", "pref-1")?;
    defer old1.deinit();
    expect(old1.status == .Superseded);
    expect_eq(old1.valid_from_ms, 1_000);
    expect_eq(old1.valid_until_ms, 2_000);
    expect(std.mem.eql(u8, old1.superseded_by_edge_id, "pref-2"));

    let old2 = hub.getEdge(alloc, "tenant-ai", "pref-2")?;
    defer old2.deinit();
    expect(old2.status == .Superseded);
    expect_eq(old2.valid_from_ms, 2_000);
    expect_eq(old2.valid_until_ms, 3_000);
    expect(std.mem.eql(u8, old2.superseded_by_edge_id, "pref-3"));

    let cur3 = hub.getEdge(alloc, "tenant-ai", "pref-3")?;
    defer cur3.deinit();
    expect(cur3.status == .Active);
    expect_eq(cur3.valid_until_ms, NO_EXPIRY_MS);

    // Time-travel slice queries: t=1500 -> GPT-4o, t=2500 -> Claude, t=3500 -> Gemini
    let slice1 = hub.listEntityEdges(alloc, "tenant-ai", "user:bob", .Outgoing, 1_500, false)?;
    defer slice1.deinit();
    expect_eq(slice1.len(), 1);
    expect(std.mem.eql(u8, slice1.items[0].target_id, "model:gpt4o"));

    let slice2 = hub.listEntityEdges(alloc, "tenant-ai", "user:bob", .Outgoing, 2_500, false)?;
    defer slice2.deinit();
    expect_eq(slice2.len(), 1);
    expect(std.mem.eql(u8, slice2.items[0].target_id, "model:claude-sonnet"));

    let slice3 = hub.listEntityEdges(alloc, "tenant-ai", "user:bob", .Outgoing, 3_500, false)?;
    defer slice3.deinit();
    expect_eq(slice3.len(), 1);
    expect(std.mem.eql(u8, slice3.items[0].target_id, "model:gemini-pro"));

    // Current latest slice (as_of_ms = 0)
    let current = hub.listEntityEdges(alloc, "tenant-ai", "user:bob", .Outgoing, 0, false)?;
    defer current.deinit();
    expect_eq(current.len(), 1);
    expect(std.mem.eql(u8, current.items[0].target_id, "model:gemini-pro"));

    // Full chronological fact history retains all 3 records in order
    let hist = hub.getFactHistory(alloc, "tenant-ai", "user:bob", "prefers_model")?;
    defer hist.deinit();
    expect_eq(hist.len(), 3);
    expect(std.mem.eql(u8, hist.items[0].edge_id, "pref-1"));
    expect(std.mem.eql(u8, hist.items[1].edge_id, "pref-2"));
    expect(std.mem.eql(u8, hist.items[2].edge_id, "pref-3"));
});

test("3. Cycle-safe multi-hop BFS traversal, shortest path reasoning & LLM context rendering", () => {
    let gpa = std.heap.DebugAllocator(.{}).init;
    defer expect(gpa.deinit() == .ok);
    const alloc = gpa.allocator();

    let hub = MemoryGraphHub.init(alloc)?;
    defer hub.deinit();

    // Build a cyclic graph:
    //   A -> B -> C -> D
    //   C -> A (cycle!)
    //   A -> E -> D (shortcut valid only after t=2000)
    const ids: [5][]const u8 = .{ "node:a", "node:b", "node:c", "node:d", "node:e" };
    const names: [5][]const u8 = .{ "Agent Alpha", "Service Beta", "Module Gamma", "Database Delta", "Cache Epsilon" };
    let i: usize = 0;
    while (i < ids.len) {
        let res = hub.upsertEntity(alloc, EntityInput {
            tenant_id: "tenant-graph",
            entity_id: ids[i],
            entity_type: "service",
            name: names[i],
            summary: "Core production component",
            confidence_bps: 9_500,
            now_ms: 500,
        })?;
        res.deinit();
        i += 1;
    }

    let r_ab = hub.addRelation(alloc, RelationInput {
        tenant_id: "tenant-graph",
        edge_id: "e-ab",
        source_id: "node:a",
        relation: "calls",
        target_id: "node:b",
        fact_text: "Alpha calls Beta via RPC",
        valid_from_ms: 1_000,
    })?;
    defer r_ab.deinit();

    let r_bc = hub.addRelation(alloc, RelationInput {
        tenant_id: "tenant-graph",
        edge_id: "e-bc",
        source_id: "node:b",
        relation: "calls",
        target_id: "node:c",
        fact_text: "Beta calls Gamma pipeline",
        valid_from_ms: 1_000,
    })?;
    defer r_bc.deinit();

    let r_cd = hub.addRelation(alloc, RelationInput {
        tenant_id: "tenant-graph",
        edge_id: "e-cd",
        source_id: "node:c",
        relation: "writes_to",
        target_id: "node:d",
        fact_text: "Gamma persists state to Delta",
        valid_from_ms: 1_000,
    })?;
    defer r_cd.deinit();

    // Cycle back-edge C -> A
    let r_ca = hub.addRelation(alloc, RelationInput {
        tenant_id: "tenant-graph",
        edge_id: "e-ca",
        source_id: "node:c",
        relation: "notifies",
        target_id: "node:a",
        fact_text: "Gamma notifies Alpha on completion",
        valid_from_ms: 1_000,
    })?;
    defer r_ca.deinit();

    // Later shortcut A -> E -> D introduced at t=2000
    let r_ae = hub.addRelation(alloc, RelationInput {
        tenant_id: "tenant-graph",
        edge_id: "e-ae",
        source_id: "node:a",
        relation: "reads_cache",
        target_id: "node:e",
        fact_text: "Alpha reads Epsilon cache",
        valid_from_ms: 2_000,
    })?;
    defer r_ae.deinit();

    let r_ed = hub.addRelation(alloc, RelationInput {
        tenant_id: "tenant-graph",
        edge_id: "e-ed",
        source_id: "node:e",
        relation: "backed_by",
        target_id: "node:d",
        fact_text: "Epsilon backed by Delta",
        valid_from_ms: 2_000,
    })?;
    defer r_ed.deinit();

    // 2-hop outgoing traversal from A at t=1500: reaches A(0), B(1), C(2); D is at depth 3 so excluded
    let sub_d2 = hub.traverseNeighborhood(alloc, "tenant-graph", "node:a", TraversalOptions {
        as_of_ms: 1_500,
        max_depth: 2,
        direction: .Outgoing,
    })?;
    defer sub_d2.deinit();
    expect_eq(sub_d2.nodeCount(), 3);
    expect(!sub_d2.truncated);

    // 3-hop outgoing traversal at t=1500: reaches A, B, C, D without infinite loop on C->A
    let sub_d3 = hub.traverseNeighborhood(alloc, "tenant-graph", "node:a", TraversalOptions {
        as_of_ms: 1_500,
        max_depth: 3,
        direction: .Outgoing,
    })?;
    defer sub_d3.deinit();
    expect_eq(sub_d3.nodeCount(), 4);

    // Shortest path A -> D at t=1500 must be 3 hops: A -> B -> C -> D
    let path_old = hub.findShortestPath(alloc, "tenant-graph", "node:a", "node:d", ShortestPathOptions {
        as_of_ms: 1_500,
        max_depth: 6,
        direction: .Outgoing,
    })?;
    defer path_old.deinit();
    expect(path_old.found);
    expect_eq(path_old.hop_count, 3);
    expect(std.mem.eql(u8, path_old.node_ids[0], "node:a"));
    expect(std.mem.eql(u8, path_old.node_ids[1], "node:b"));
    expect(std.mem.eql(u8, path_old.node_ids[2], "node:c"));
    expect(std.mem.eql(u8, path_old.node_ids[3], "node:d"));

    // Shortest path A -> D at t=2500 uses the new 2-hop shortcut: A -> E -> D
    let path_new = hub.findShortestPath(alloc, "tenant-graph", "node:a", "node:d", ShortestPathOptions {
        as_of_ms: 2_500,
        max_depth: 6,
        direction: .Outgoing,
    })?;
    defer path_new.deinit();
    expect(path_new.found);
    expect_eq(path_new.hop_count, 2);
    expect(std.mem.eql(u8, path_new.node_ids[0], "node:a"));
    expect(std.mem.eql(u8, path_new.node_ids[1], "node:e"));
    expect(std.mem.eql(u8, path_new.node_ids[2], "node:d"));

    // Render compact LLM context text
    const ctx_text = renderSubgraphContext(alloc, sub_d3, ContextRenderOptions {
        max_chars: 2_048,
        include_timestamps: true,
        include_confidence: true,
        include_entity_summaries: true,
    })?;
    defer alloc.free(ctx_text);
    expect(std.mem.indexOf(u8, ctx_text, "[MemoryGraph tenant=tenant-graph seed=node:a") != null);
    expect(std.mem.indexOf(u8, ctx_text, "Agent Alpha") != null);
    expect(std.mem.indexOf(u8, ctx_text, "-[calls]->") != null);
    expect(std.mem.indexOf(u8, ctx_text, "-[writes_to]->") != null);

    // Compact truncation budget test
    const ctx_short = renderSubgraphContext(alloc, sub_d3, ContextRenderOptions {
        max_chars: 96,
    })?;
    defer alloc.free(ctx_short);
    expect(ctx_short.len <= 96);
});

test("4. Graph metrics & Markdown operations diagnostics report", () => {
    let gpa = std.heap.DebugAllocator(.{}).init;
    defer expect(gpa.deinit() == .ok);
    const alloc = gpa.allocator();

    let hub = MemoryGraphHub.init(alloc)?;
    defer hub.deinit();

    let e1 = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "org-alpha",
        entity_id: "agent:planner",
        entity_type: "agent",
        name: "Planner Agent",
        now_ms: 1_000,
    })?;
    defer e1.deinit();

    let e2 = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "org-alpha",
        entity_id: "tool:git",
        entity_type: "tool",
        name: "Git Tool",
        now_ms: 1_000,
    })?;
    defer e2.deinit();

    let e3 = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "org-alpha",
        entity_id: "tool:jj",
        entity_type: "tool",
        name: "Jujutsu VCS",
        now_ms: 1_000,
    })?;
    defer e3.deinit();

    let f1 = hub.assertFunctionalFact(alloc, RelationInput {
        tenant_id: "org-alpha",
        source_id: "agent:planner",
        relation: "default_vcs",
        target_id: "tool:git",
        source_episode_id: "ep-1",
        confidence_bps: 8_000,
        valid_from_ms: 1_000,
    })?;
    defer f1.deinit();

    let f2 = hub.assertFunctionalFact(alloc, RelationInput {
        tenant_id: "org-alpha",
        source_id: "agent:planner",
        relation: "default_vcs",
        target_id: "tool:jj",
        source_episode_id: "ep-2",
        confidence_bps: 10_000,
        valid_from_ms: 2_000,
    })?;
    defer f2.deinit();

    let stats = hub.getTenantStats(alloc, "org-alpha")?;
    defer stats.deinit();
    expect_eq(stats.entity_count, 3);
    expect_eq(stats.total_edge_count, 2);
    expect_eq(stats.active_edge_count, 1);
    expect_eq(stats.superseded_edge_count, 1);
    expect_eq(stats.invalidated_edge_count, 0);
    expect_eq(stats.functional_conflict_count, 1);
    expect_eq(stats.episode_ref_count, 2);
    expect_eq(stats.avg_confidence_bps, 9_000);

    const metrics = hub.getMetrics();
    expect_eq(metrics.tenant_count, 1);
    expect_eq(metrics.total_entities, 3);
    expect_eq(metrics.total_edges, 2);
    expect_eq(metrics.total_functional_supersessions, 1);

    const report = hub.renderMarkdownReport(alloc)?;
    defer alloc.free(report);
    expect(std.mem.indexOf(u8, report, "# Agent Memory Graph Report") != null);
    expect(std.mem.indexOf(u8, report, "`org-alpha`") != null);
    expect(std.mem.indexOf(u8, report, "functional_supersessions=1") != null);
});

test("5. RFC 8878 Zstd (MGR1) archive, tamper detection, single-tenant export & lossless cold restore", () => {
    let gpa = std.heap.DebugAllocator(.{}).init;
    defer expect(gpa.deinit() == .ok);
    const alloc = gpa.allocator();

    let src = MemoryGraphHub.init(alloc)?;
    defer src.deinit();

    // Populate rich multi-tenant temporal graph (2 tenants, 24 entities, 30+ edges with supersessions)
    const tenants: [2][]const u8 = .{ "tenant-enterprise-a", "tenant-enterprise-b" };
    let t_i: usize = 0;
    while (t_i < tenants.len) {
        const tid = tenants[t_i];
        let u_i: usize = 0;
        while (u_i < 12) {
            const eid = std.fmt.allocPrint(alloc, "entity:{d}", .{u_i}) catch return error.OutOfMemory;
            defer alloc.free(eid);
            const ename = std.fmt.allocPrint(alloc, "Knowledge Node #{d} for {s}", .{ u_i, tid }) catch return error.OutOfMemory;
            defer alloc.free(ename);
            let res = src.upsertEntity(alloc, EntityInput {
                tenant_id: tid,
                entity_id: eid,
                entity_type: if (u_i % 2 == 0) "agent" else "memory_topic",
                name: ename,
                summary: "Persistent multi-tenant episodic knowledge node with bi-temporal lineage",
                confidence_bps: 9_600,
                now_ms: 1_000 + @as(i64, @intCast(u_i * 10)),
            })?;
            res.deinit();
            u_i += 1;
        }

        // Chain relations & functional supersessions
        let k: usize = 0;
        while (k < 10) {
            const s_id = std.fmt.allocPrint(alloc, "entity:{d}", .{k}) catch return error.OutOfMemory;
            defer alloc.free(s_id);
            const d_id = std.fmt.allocPrint(alloc, "entity:{d}", .{k + 1}) catch return error.OutOfMemory;
            defer alloc.free(d_id);
            const d2_id = std.fmt.allocPrint(alloc, "entity:{d}", .{k + 2}) catch return error.OutOfMemory;
            defer alloc.free(d2_id);

            let f_old = src.assertFunctionalFact(alloc, RelationInput {
                tenant_id: tid,
                source_id: s_id,
                relation: "primary_dependency",
                target_id: d_id,
                fact_text: "Initial dependency recorded during phase 1 onboarding",
                source_episode_id: "ep-phase-1",
                confidence_bps: 9_000,
                valid_from_ms: 2_000,
            })?;
            f_old.deinit();

            let f_new = src.assertFunctionalFact(alloc, RelationInput {
                tenant_id: tid,
                source_id: s_id,
                relation: "primary_dependency",
                target_id: d2_id,
                fact_text: "Migrated dependency during phase 2 architecture upgrade",
                source_episode_id: "ep-phase-2",
                confidence_bps: 9_900,
                valid_from_ms: 5_000,
            })?;
            f_new.deinit();
            k += 1;
        }
        t_i += 1;
    }

    // Export full archive
    const full_archive = src.exportArchive(alloc)?;
    defer alloc.free(full_archive);

    const hdr = inspectArchiveHeader(full_archive)?;
    expect_eq(hdr.tenant_count, 2);
    expect(hdr.raw_len > 0);
    expect(hdr.compressed_len > 0);
    expect(full_archive.len < @as(usize, hdr.raw_len));
    std.debug.print(
        "[MGR1] full_archive: raw={d}B compressed={d}B (frame={d}B, ratio={d}bps)\n",
        .{ hdr.raw_len, hdr.compressed_len, full_archive.len, hdr.compressionRatioBps() },
    );

    // Single-bit tamper detection -> ChecksumMismatch
    let tampered = alloc.dupe(u8, full_archive) catch return error.OutOfMemory;
    defer alloc.free(tampered);
    tampered[MGR_HEADER_SIZE + (tampered.len - MGR_HEADER_SIZE) / 2] ^= 0x01;
    expect(inspectArchiveHeader(tampered) == error.ChecksumMismatch);

    // Full cross-instance lossless cold restore
    let restored = MemoryGraphHub.init(alloc)?;
    defer restored.deinit();
    const imp = restored.importArchive(full_archive, true)?;
    expect_eq(imp.tenants_imported, 2);
    expect_eq(imp.entities_imported, 24);
    expect_eq(imp.edges_imported, 40);

    // Verify bi-temporal time-travel lineage survived cold restore intact
    let hist = restored.getFactHistory(alloc, "tenant-enterprise-a", "entity:0", "primary_dependency")?;
    defer hist.deinit();
    expect_eq(hist.len(), 2);
    expect(hist.items[0].status == .Superseded);
    expect_eq(hist.items[0].valid_until_ms, 5_000);
    expect(std.mem.eql(u8, hist.items[0].superseded_by_edge_id, hist.items[1].edge_id));
    expect(hist.items[1].status == .Active);

    // Single-tenant privacy-isolated export & restore
    const single_archive = src.exportTenantArchive(alloc, "tenant-enterprise-b")?;
    defer alloc.free(single_archive);
    const single_hdr = inspectArchiveHeader(single_archive)?;
    expect_eq(single_hdr.tenant_count, 1);

    let iso = MemoryGraphHub.init(alloc)?;
    defer iso.deinit();
    const iso_imp = iso.importArchive(single_archive, true)?;
    expect_eq(iso_imp.tenants_imported, 1);
    expect_eq(iso_imp.entities_imported, 12);
    expect_eq(iso_imp.edges_imported, 20);
    expect(iso.hasTenant("tenant-enterprise-b"));
    expect(!iso.hasTenant("tenant-enterprise-a"));
});
