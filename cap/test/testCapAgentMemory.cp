// End-to-end test suite for @cap/agent-memory
// Covers: BM25 keyword retrieval, strict tenant isolation, TTL expiration pruning,
// dense vector cosine similarity & hybrid RRF fusion, recency/importance weighting,
// namespace/remove filtering, lossless Zstd 0B-hibernation snapshot round-trip,
// and zero-leak DebugAllocator RAII (~init() / deinit()).

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    AGENT_MEMORY_SCHEMA_VERSION,
    AgentMemoryError,
    MemoryKind,
    MemoryItem,
    SearchOptions,
    MemoryHit,
    MemoryStore,
    cosineSimilarity,
    computeRecencyDecay,
    memoryKindToString,
    memoryKindFromString,
} from "@cap/agent-memory";

const NO_EMB_BUF: [1]f32 = [0.0; 1];
const NO_EMB: []const f32 = NO_EMB_BUF[0..0];

test("1. @cap/agent-memory — BM25 keyword retrieval, strict tenant isolation & TTL expiration pruning", () => {
    const alloc = std.heap.page_allocator;
    let store = MemoryStore.init(alloc);
    defer store.deinit();

    expect_eq(AGENT_MEMORY_SCHEMA_VERSION, 1 as u32);
    expect(std.mem.eql(u8, memoryKindToString(MemoryKind.ToolSummary), "tool_summary")).toBe(true);
    expect(memoryKindFromString("procedural")? == MemoryKind.Procedural).toBe(true);

    // Tenant A memories
    const a1 = store.add(
        "tenant_alpha",
        "coding",
        MemoryKind.Fact,
        "CP compiler transpiles source code into Zig native state machines with deterministic RAII.",
        "compiler,zig,raii",
        NO_EMB,
        0.9,
        1000,
        0, // never expires
    )?;
    const a2 = store.add(
        "tenant_alpha",
        "coding",
        MemoryKind.Procedural,
        "Always run cap test -m after editing compiler or standard library modules.",
        "testing,workflow",
        NO_EMB,
        0.7,
        1000,
        0,
    )?;
    const a3_ephemeral = store.add(
        "tenant_alpha",
        "coding",
        MemoryKind.ToolSummary,
        "Temporary Zig RAII build cache token expired soon.",
        "zig,raii,temp",
        NO_EMB,
        0.5,
        1000,
        300, // expires at t=1300
    )?;

    // Tenant B memories with identical high-BM25 keywords (must NEVER leak to Tenant A!)
    const b1 = store.add(
        "tenant_beta",
        "coding",
        MemoryKind.Fact,
        "SECRET TENANT BETA: Zig RAII Zig RAII Zig RAII compiler state machines.",
        "zig,raii,secret",
        NO_EMB,
        1.0,
        1000,
        0,
    )?;

    expect_eq(store.tenantCount("tenant_alpha"), 3 as usize);
    expect_eq(store.tenantCount("tenant_beta"), 1 as usize);
    expect_eq(store.count(), 4 as usize);

    // Before TTL expiration (now_sec = 1200): a1 and a3_ephemeral match "zig raii", never b1
    const hits_before = store.searchHybrid(alloc, SearchOptions {
        tenant_id: "tenant_alpha",
        query_text: "Zig RAII compiler",
        top_k: 5,
        now_sec: 1200,
    })?;
    defer alloc.free(hits_before);

    expect_eq(hits_before.len, 3 as usize);
    expect_eq(hits_before[0].id, a1);
    expect(hits_before[0].bm25_score > 0.0).toBe(true);
    expect_eq(hits_before[0].bm25_rank, 1 as usize);

    // Verify strict tenant isolation: zero Tenant B records in Tenant A hits
    let idx: usize = 0;
    while (idx < hits_before.len) {
        expect(std.mem.eql(u8, hits_before[idx].item.tenant_id, "tenant_alpha")).toBe(true);
        expect(hits_before[idx].id != b1).toBe(true);
        idx += 1;
    }

    // Tenant B only sees its own memory
    const hits_beta = store.searchHybrid(alloc, SearchOptions {
        tenant_id: "tenant_beta",
        query_text: "Zig RAII",
        top_k: 5,
        now_sec: 1200,
    })?;
    defer alloc.free(hits_beta);
    expect_eq(hits_beta.len, 1 as usize);
    expect_eq(hits_beta[0].id, b1);

    // After TTL expiration (now_sec = 1500): a3_ephemeral is excluded from search even before pruneExpired
    const hits_after = store.searchHybrid(alloc, SearchOptions {
        tenant_id: "tenant_alpha",
        query_text: "Zig RAII compiler",
        top_k: 5,
        now_sec: 1500,
    })?;
    defer alloc.free(hits_after);
    expect_eq(hits_after.len, 2 as usize);
    expect_eq(hits_after[0].id, a1);
    expect_eq(hits_after[1].id, a2);

    // Explicit pruneExpired physically removes a3_ephemeral
    const pruned = store.pruneExpired(1500);
    expect_eq(pruned, 1 as usize);
    expect(store.get(a3_ephemeral) == null).toBe(true);
    expect_eq(store.tenantCount("tenant_alpha"), 2 as usize);
    expect_eq(store.tenantCount("tenant_beta"), 1 as usize);
});

test("2. @cap/agent-memory — Dense vector cosine similarity & hybrid RRF fusion outranking single-signal matches", () => {
    const alloc = std.heap.page_allocator;
    let store = MemoryStore.init(alloc);
    defer store.deinit();

    // Unit-level cosineSimilarity sanity checks
    const va: [3]f32 = [ 1.0, 0.0, 0.0 ];
    const vb: [3]f32 = [ 0.0, 1.0, 0.0 ];
    const vc: [3]f32 = [ 1.0, 0.0, 0.0 ];
    const vd: [2]f32 = [ 1.0, 0.0 ];
    expect(cosineSimilarity(va[0..], vc[0..]) > 0.9999).toBe(true);
    expect(cosineSimilarity(va[0..], vb[0..]) == 0.0).toBe(true);
    expect(cosineSimilarity(va[0..], vd[0..]) == 0.0).toBe(true); // dimension mismatch -> 0.0

    // Doc 1: Strong BM25-only match ("database sharding" repeated), orthogonal vector [0, 1, 0, 0]
    const emb_bm25_only: [4]f32 = [ 0.0, 1.0, 0.0, 0.0 ];
    const id_bm25_only = store.add(
        "t1",
        "infra",
        MemoryKind.Fact,
        "Database sharding database sharding database sharding partition key.",
        "db",
        emb_bm25_only[0..],
        0.5,
        2000,
        0,
    )?;

    // Doc 2: Strong vector-only match (near-identical to query [1, 0, 0, 0]), zero lexical overlap
    const emb_vec_only: [4]f32 = [ 0.99, 0.14, 0.0, 0.0 ];
    const id_vec_only = store.add(
        "t1",
        "infra",
        MemoryKind.Fact,
        "Horizontal storage partitioning across distributed nodes.",
        "storage",
        emb_vec_only[0..],
        0.5,
        2000,
        0,
    )?;

    // Doc 3: Dual-signal match — rank #2 in BM25 AND rank #2 in dense vector
    // RRF(2) + RRF(2) = 2 / 62 = 0.03226 > RRF(1) = 1 / 61 = 0.01639
    const emb_hybrid: [4]f32 = [ 0.92, 0.39, 0.0, 0.0 ];
    const id_hybrid = store.add(
        "t1",
        "infra",
        MemoryKind.Fact,
        "Consistent hash database sharding guide for agent memory clusters.",
        "cluster",
        emb_hybrid[0..],
        0.5,
        2000,
        0,
    )?;

    // Vector-only query: id_vec_only must rank #1
    const q_emb: [4]f32 = [ 1.0, 0.0, 0.0, 0.0 ];
    const vec_hits = store.searchHybrid(alloc, SearchOptions {
        tenant_id: "t1",
        query_embedding: q_emb[0..],
        top_k: 5,
        now_sec: 2000,
    })?;
    defer alloc.free(vec_hits);
    expect_eq(vec_hits.len, 2 as usize); // emb_bm25_only has cosine 0.0 -> excluded
    expect_eq(vec_hits[0].id, id_vec_only);
    expect_eq(vec_hits[1].id, id_hybrid);
    expect(vec_hits[0].vector_score > vec_hits[1].vector_score).toBe(true);

    // Hybrid query (text + embedding): id_hybrid MUST outrank both single-signal #1 hits via RRF!
    const hybrid_hits = store.searchHybrid(alloc, SearchOptions {
        tenant_id: "t1",
        query_text: "database sharding",
        query_embedding: q_emb[0..],
        top_k: 5,
        now_sec: 2000,
        rrf_k: 60.0,
    })?;
    defer alloc.free(hybrid_hits);

    expect_eq(hybrid_hits.len, 3 as usize);
    expect_eq(hybrid_hits[0].id, id_hybrid);
    expect_eq(hybrid_hits[0].bm25_rank, 2 as usize);
    expect_eq(hybrid_hits[0].vector_rank, 2 as usize);
    expect(hybrid_hits[0].score > hybrid_hits[1].score).toBe(true);
    expect(hybrid_hits[0].score > (1.0 / 61.0)).toBe(true);
    // Verify the two single-signal docs are still returned below id_hybrid
    expect((hybrid_hits[1].id == id_bm25_only) || (hybrid_hits[1].id == id_vec_only)).toBe(true);
    expect((hybrid_hits[2].id == id_bm25_only) || (hybrid_hits[2].id == id_vec_only)).toBe(true);
});

test("3. @cap/agent-memory — Recency & importance weighting + remove & namespace filtering", () => {
    const alloc = std.heap.page_allocator;
    let store = MemoryStore.init(alloc);
    defer store.deinit();

    // Verify half-life recency decay math
    const half_decay = computeRecencyDecay(1000, 1000 + 3600, 3600.0);
    expect(half_decay > 0.499 && half_decay < 0.501).toBe(true);

    // Three identical-text records in "prefs" namespace differing by recency & importance
    const old_low = store.add(
        "tenant_u",
        "prefs",
        MemoryKind.Preference,
        "User prefers concise Rust and Zig explanations.",
        "style",
        NO_EMB,
        0.2,
        1000, // very old
        0,
    )?;
    const recent_high = store.add(
        "tenant_u",
        "prefs",
        MemoryKind.Preference,
        "User prefers concise Rust and Zig explanations.",
        "style",
        NO_EMB,
        0.95,
        100000, // fresh
        0,
    )?;
    const other_ns = store.add(
        "tenant_u",
        "archive",
        MemoryKind.Preference,
        "User prefers concise Rust and Zig explanations.",
        "style",
        NO_EMB,
        1.0,
        100000,
        0,
    )?;

    // Namespace filter restricts strictly to "prefs"
    const ns_hits = store.searchHybrid(alloc, SearchOptions {
        tenant_id: "tenant_u",
        namespace: "prefs",
        query_text: "concise Rust Zig",
        top_k: 5,
        now_sec: 100000,
        recency_weight: 0.6,
        importance_weight: 0.4,
        recency_half_life_sec: 3600.0,
    })?;
    defer alloc.free(ns_hits);

    expect_eq(ns_hits.len, 2 as usize);
    expect_eq(ns_hits[0].id, recent_high);
    expect_eq(ns_hits[1].id, old_low);
    expect(ns_hits[0].recency_score > 0.99).toBe(true);
    expect(ns_hits[1].recency_score < 0.01).toBe(true);
    expect(ns_hits[0].score > ns_hits[1].score).toBe(true);

    // Removing recent_high leaves only old_low in "prefs", while "archive" stays intact
    expect(store.remove(recent_high)).toBe(true);
    expect(store.remove(recent_high)).toBe(false); // already removed
    expect(store.get(recent_high) == null).toBe(true);
    expect(store.get(other_ns) != null).toBe(true);

    const after_remove = store.searchHybrid(alloc, SearchOptions {
        tenant_id: "tenant_u",
        namespace: "prefs",
        query_text: "concise Rust Zig",
        top_k: 5,
        now_sec: 100000,
    })?;
    defer alloc.free(after_remove);
    expect_eq(after_remove.len, 1 as usize);
    expect_eq(after_remove[0].id, old_low);
});

test("4. @cap/agent-memory — Lossless Zstd 0B-hibernation snapshot round-trip (with embeddings) & compression ratio", () => {
    const alloc = std.heap.page_allocator;
    let store = MemoryStore.init(alloc);
    defer store.deinit();

    // Populate a realistic multi-tenant memory store with dense embeddings, escapes & Unicode
    let i: usize = 0;
    while (i < 24) {
        const tenant = if (i % 2 == 0) "tenant_prod_a" else "tenant_prod_b";
        const ns = if (i % 3 == 0) "episodic_logs" else "facts";
        const kind = if (i % 3 == 0) MemoryKind.Episodic else MemoryKind.Fact;
        const emb: [8]f32 = [
            0.125 * ((i % 4) as f32 + 1.0),
            -0.25,
            0.5,
            0.75,
            -0.125,
            0.0625,
            0.875,
            -0.5,
        ];
        * = store.add(
            tenant,
            ns,
            kind,
            "Hibernated agent memory entry with \"quotes\", newlines\nand UTF-8 🚀 — hybrid BM25 + dense vector RRF index.",
            "hibernation,zstd,capdux,memory",
            emb[0..],
            0.85,
            (1700000000 + i * 60) as i64,
            if (i % 5 == 0) 86400 else 0,
        )?;
        i += 1;
    }

    const raw_json = store.exportJson(alloc)?;
    defer alloc.free(raw_json);

    const zstd_blob = store.exportZstdSnapshot(alloc, 3)?;
    defer alloc.free(zstd_blob);

    // Repetitive structured memory snapshots must compress strongly (> 3x)
    expect(zstd_blob.len < raw_json.len / 3).toBe(true);
    std.debug.print(
        "\n[@cap/agent-memory] Zstd hibernation snapshot: raw={d}B -> zstd={d}B (ratio={d:.2}x)\n",
        .{
            raw_json.len,
            zstd_blob.len,
            (raw_json.len as f64) / (zstd_blob.len as f64),
        },
    );

    // Full lossless restore from Zstd snapshot
    let restored = MemoryStore.importZstdSnapshot(alloc, zstd_blob)?;
    defer restored.deinit();

    expect_eq(restored.count(), store.count());
    expect_eq(restored.tenantCount("tenant_prod_a"), 12 as usize);
    expect_eq(restored.tenantCount("tenant_prod_b"), 12 as usize);

    // Verify exact field & embedding fidelity on restored record #1
    const orig_first = store.get(1).?;
    const rest_first = restored.get(1).?;
    expect(std.mem.eql(u8, rest_first.tenant_id, orig_first.tenant_id)).toBe(true);
    expect(std.mem.eql(u8, rest_first.namespace, orig_first.namespace)).toBe(true);
    expect(rest_first.kind == orig_first.kind).toBe(true);
    expect(std.mem.eql(u8, rest_first.text, orig_first.text)).toBe(true);
    expect(std.mem.eql(u8, rest_first.tags, orig_first.tags)).toBe(true);
    expect_eq(rest_first.embedding.len, orig_first.embedding.len);
    expect_eq(rest_first.created_at_sec, orig_first.created_at_sec);
    expect_eq(rest_first.ttl_sec, orig_first.ttl_sec);

    let ei: usize = 0;
    while (ei < orig_first.embedding.len) {
        const diff = @abs(rest_first.embedding[ei] - orig_first.embedding[ei]);
        expect(diff < 1e-6).toBe(true);
        ei += 1;
    }

    // Verify hybrid search works identically on the restored store
    const q_emb: [8]f32 = [ 0.125, -0.25, 0.5, 0.75, -0.125, 0.0625, 0.875, -0.5 ];
    const restored_hits = restored.searchHybrid(alloc, SearchOptions {
        tenant_id: "tenant_prod_a",
        query_text: "hibernation zstd RRF",
        query_embedding: q_emb[0..],
        top_k: 3,
        now_sec: 1700001000,
    })?;
    defer alloc.free(restored_hits);
    expect_eq(restored_hits.len, 3 as usize);
    expect(restored_hits[0].bm25_score > 0.0).toBe(true);
    expect(restored_hits[0].vector_score > 0.99).toBe(true);
});

test("5. @cap/agent-memory — Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 5a. Automatic scope-exit `~init()` without explicit `deinit()`
        let s_auto = MemoryStore.init(alloc);
        const e1: [3]f32 = [ 0.6, 0.8, 0.0 ];
        const e2: [3]f32 = [ 0.0, 1.0, 0.0 ];
        const id1 = s_auto.add("raii_t", "ns1", MemoryKind.Fact, "Auto RAII memory record alpha", "tag1", e1[0..], 0.8, 100, 50)?;
        * = s_auto.add("raii_t", "ns1", MemoryKind.Episodic, "Auto RAII memory record beta", "tag2", e2[0..], 0.6, 120, 0)?;

        const hits = s_auto.searchHybrid(alloc, SearchOptions {
            tenant_id: "raii_t",
            query_text: "RAII record",
            query_embedding: e1[0..],
            top_k: 5,
            now_sec: 130,
            recency_weight: 0.2,
            importance_weight: 0.2,
        })?;
        expect_eq(hits.len, 2 as usize);
        alloc.free(hits);

        expect_eq(s_auto.pruneExpired(200), 1 as usize);
        expect(s_auto.get(id1) == null).toBe(true);

        // 5b. Explicit `defer deinit()` + automatic `~init()` idempotency + Zstd round-trip
        let s_explicit = MemoryStore.init(alloc);
        defer s_explicit.deinit();
        const item_id = s_explicit.addItem(MemoryItem {
            tenant_id: "raii_t2",
            namespace: "default",
            kind: MemoryKind.Preference,
            text: "Explicit deinit with \"escapes\" and vector",
            tags: "raii,zstd",
            embedding: e1[0..],
            importance: 0.9,
            created_at_sec: 500,
            ttl_sec: 0,
        })?;
        expect_eq(item_id, 1 as u64);

        const blob = s_explicit.exportZstdSnapshot(alloc, 3)?;
        defer alloc.free(blob);

        // Restored store relies purely on automatic `~init()` at scope exit
        let s_restored = MemoryStore.importZstdSnapshot(alloc, blob)?;
        expect_eq(s_restored.count(), 1 as usize);

        // 5c. Error paths (empty tenant, invalid importance, malformed JSON) must leak zero bytes
        let empty_tenant_err = false;
        * = s_explicit.add("", "ns", MemoryKind.Fact, "bad", "", NO_EMB, 0.5, 0, 0) catch |e| {
            if (e == AgentMemoryError.EmptyTenantId) {
                empty_tenant_err = true;
            }
        };
        expect(empty_tenant_err).toBe(true);

        let bad_imp_err = false;
        * = s_explicit.add("raii_t2", "ns", MemoryKind.Fact, "bad", "", NO_EMB, 1.5, 0, 0) catch |e| {
            if (e == AgentMemoryError.InvalidImportance) {
                bad_imp_err = true;
            }
        };
        expect(bad_imp_err).toBe(true);

        let bad_json_err = false;
        * = MemoryStore.importJson(alloc, "{\"version\":1,\"items\":[{\"id\":1,\"tenant_id\":\"t\",\"text\":\"unterminated") catch {
            bad_json_err = true;
        };
        expect(bad_json_err).toBe(true);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
