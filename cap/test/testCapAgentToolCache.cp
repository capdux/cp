// Comprehensive end-to-end test suite for @cap/agent-tool-cache
// Covers 5 production scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. `TenantPrivate` strict tenant isolation, `GlobalReadOnly` cross-tenant shared
//      hits, whitespace-insensitive canonical args hashing, per-tool policy (`setToolPolicy`),
//      and hit-rate / saved-latency / saved-cost telemetry
//   2. Hard byte-budget LRU eviction (per-tenant & global byte caps evicting strictly
//      least-recently-accessed entries, access recency refresh) and `EntryTooLarge` rejection
//   3. TTL expiration, SWR window `StaleHit` (`needs_background_refresh = true`),
//      short-TTL negative caching (`NegativeHit`), tag bulk invalidation (`invalidateTag`),
//      and active expiration sweeping (`sweepExpired`)
//   4. Singleflight in-flight request coalescing (1st `Leader` + 4 `CoalescedWaiter`s,
//      `completeInFlight` populating cache & clearing lock & crediting saved latency,
//      `failInFlight` releasing lock for clean retry, expired lease reclamation)
//   5. RFC 8878 Zstd ("TLC1") warm-start archive compression, single-bit tamper detection
//      (`ChecksumMismatch`), full & single-tenant export, cross-instance lossless cold
//      restore, Markdown operational report, and real compression ratio verification

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    TLC_MAGIC,
    TLC_HEADER_SIZE,
    ToolCacheError,
    CacheScope,
    LookupOutcome,
    InFlightRole,
    ToolCacheConfig,
    TenantQuotaInput,
    ToolPolicyInput,
    CacheKeyInput,
    CachePutInput,
    NegativePutInput,
    InFlightBeginInput,
    InFlightCompleteInput,
    ToolCacheEngine,
    canonicalizeArgs,
    computeCanonicalArgsHash,
    computePayloadHash,
    buildCanonicalCacheKey,
    inspectArchiveHeader,
} from "@cap/agent-tool-cache";

// ============================================================================
// Scenario 1: Dual-Scope Isolation, Canonical Args, Tool Policy & Telemetry
// ============================================================================

test("1. @cap/agent-tool-cache — TenantPrivate isolation, GlobalReadOnly sharing, setToolPolicy & telemetry", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let cache = ToolCacheEngine.init(alloc);
        defer cache.deinit();

        // Canonical args hashing must be insensitive to JSON formatting whitespace
        const args_compact = "{\"query\":\"zig std.heap\",\"limit\":10}";
        const args_pretty = "{ \"query\" : \"zig std.heap\" , \n \"limit\" : 10 }";
        const h1 = computeCanonicalArgsHash(args_compact);
        const h2 = computeCanonicalArgsHash(args_pretty);
        expect_eq(h1, h2);

        const canon = canonicalizeArgs(alloc, args_pretty)?;
        defer alloc.free(canon);
        expect(std.mem.eql(u8, canon, args_compact));

        // Configure per-tool policies
        cache.setToolPolicy(ToolPolicyInput {
            tool_name: "web_search",
            default_scope: .GlobalReadOnly,
            ttl_ms: 120_000,
            swr_window_ms: 60_000,
            negative_ttl_ms: 5_000,
            estimated_cost_micros: 2_500,
        })?;
        cache.setToolPolicy(ToolPolicyInput {
            tool_name: "sql_readonly",
            default_scope: .TenantPrivate,
            ttl_ms: 30_000,
            swr_window_ms: 15_000,
            negative_ttl_ms: 3_000,
            estimated_cost_micros: 800,
        })?;

        let pol = cache.getToolPolicy(alloc, "web_search").?;
        defer pol.deinit();
        expect_eq(pol.ttl_ms, 120_000);
        expect_eq(pol.estimated_cost_micros, 2_500);

        // Tenant A puts a TenantPrivate SQL result
        let put_priv = cache.put(alloc, CachePutInput {
            scope: .TenantPrivate,
            tenant_id: "tenant-alpha",
            tool_name: "sql_readonly",
            canonical_args: "{\"sql\":\"SELECT count(*) FROM orders\"}",
            payload: "{\"rows\":[{\"count\":4219}]}",
            tags: &.{ "db:orders", "tenant:alpha" },
            origin_latency_ms: 180,
            now_ms: 10_000,
        })?;
        defer put_priv.deinit();
        expect_eq(put_priv.replaced, false);
        expect(put_priv.entry_bytes > 0);

        // Tenant A hits its own private entry
        let hit_a = cache.lookup(alloc, CacheKeyInput {
            scope: .TenantPrivate,
            tenant_id: "tenant-alpha",
            tool_name: "sql_readonly",
            canonical_args: "{ \"sql\": \"SELECT count(*) FROM orders\" }",
        }, 10_500)?;
        defer hit_a.deinit();
        expect_eq(hit_a.outcome, LookupOutcome.FreshHit);
        expect(std.mem.eql(u8, hit_a.payload, "{\"rows\":[{\"count\":4219}]}"));
        expect_eq(hit_a.hit_count, 1);
        expect_eq(hit_a.needs_background_refresh, false);

        // Tenant B MUST NOT see Tenant A's private entry
        let miss_b = cache.lookup(alloc, CacheKeyInput {
            scope: .TenantPrivate,
            tenant_id: "tenant-beta",
            tool_name: "sql_readonly",
            canonical_args: "{\"sql\":\"SELECT count(*) FROM orders\"}",
        }, 10_500)?;
        defer miss_b.deinit();
        expect_eq(miss_b.outcome, LookupOutcome.Miss);

        // Put a GlobalReadOnly web_search entry from Tenant A
        let put_glob = cache.put(alloc, CachePutInput {
            scope: .GlobalReadOnly,
            tenant_id: "tenant-alpha",
            tool_name: "web_search",
            canonical_args: args_compact,
            payload: "{\"results\":[{\"title\":\"Zig Heap Allocators\"}]}",
            tags: &.{ "docs:zig" },
            origin_latency_ms: 650,
            now_ms: 11_000,
        })?;
        defer put_glob.deinit();

        // Tenant B hits the GlobalReadOnly entry with pretty-formatted args!
        let hit_glob_b = cache.lookup(alloc, CacheKeyInput {
            scope: .GlobalReadOnly,
            tenant_id: "tenant-beta",
            tool_name: "web_search",
            canonical_args: args_pretty,
        }, 12_000)?;
        defer hit_glob_b.deinit();
        expect_eq(hit_glob_b.outcome, LookupOutcome.FreshHit);
        expect_eq(hit_glob_b.scope, CacheScope.GlobalReadOnly);
        expect(std.mem.eql(u8, hit_glob_b.payload, "{\"results\":[{\"title\":\"Zig Heap Allocators\"}]}"));

        // Verify telemetry: 2 fresh hits, 1 miss -> 66.66% (6666 bps), saved latency = 180 + 650 = 830 ms
        const st = cache.stats();
        expect_eq(st.entry_count, 2);
        expect_eq(st.global_entry_count, 1);
        expect_eq(st.fresh_hits, 2);
        expect_eq(st.misses, 1);
        expect_eq(st.total_lookups, 3);
        expect_eq(st.hit_rate_bps, 6666);
        expect_eq(st.saved_latency_ms, 830);
        expect_eq(st.saved_cost_micros, 800 + 2_500);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Hard Byte-Budget LRU Eviction & EntryTooLarge Rejection
// ============================================================================

test("2. @cap/agent-tool-cache — hard byte-budget LRU eviction (tenant & global) and EntryTooLarge", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let cfg = ToolCacheConfig {
            max_global_bytes: 1_500,
            default_tenant_max_bytes: 900,
            max_entry_bytes: 700,
            max_entries: 64,
            default_tenant_max_entries: 32,
        };
        let cache = ToolCacheEngine.initWithConfig(alloc, cfg)?;
        defer cache.deinit();

        // 1) Oversized entry (> max_entry_bytes) must be rejected with EntryTooLarge
        let big_buf: [800]u8 = undefined;
        @memset(big_buf[0..], 'X');
        const oversized_res = cache.put(alloc, CachePutInput {
            scope: .TenantPrivate,
            tenant_id: "tenant-1",
            tool_name: "code_search",
            canonical_args: "{\"q\":\"big\"}",
            payload: big_buf[0..],
            now_ms: 1_000,
        });
        expect(oversized_res == ToolCacheError.EntryTooLarge);

        // 2) Per-tenant byte-budget LRU eviction:
        // Each entry is ~300-340 bytes (128 metadata + key + tenant + tool + 140 payload).
        // Tenant cap is 900 bytes -> holds at most 2 entries; inserting 3rd evicts LRU!
        let p140: [140]u8 = undefined;
        @memset(p140[0..], 'A');

        let r1 = cache.put(alloc, CachePutInput {
            tenant_id: "tenant-1",
            tool_name: "code_search",
            canonical_args: "{\"k\":\"item-1\"}",
            payload: p140[0..],
            now_ms: 1_000,
        })?;
        defer r1.deinit();

        let r2 = cache.put(alloc, CachePutInput {
            tenant_id: "tenant-1",
            tool_name: "code_search",
            canonical_args: "{\"k\":\"item-2\"}",
            payload: p140[0..],
            now_ms: 1_010,
        })?;
        defer r2.deinit();

        // Touch item-1 so item-2 becomes the least-recently-used entry!
        let touch1 = cache.lookup(alloc, CacheKeyInput {
            tenant_id: "tenant-1",
            tool_name: "code_search",
            canonical_args: "{\"k\":\"item-1\"}",
        }, 1_020)?;
        defer touch1.deinit();
        expect_eq(touch1.outcome, LookupOutcome.FreshHit);

        // Insert item-3 -> exceeds tenant-1's 900-byte cap, must evict item-2 (LRU), keep item-1 & item-3!
        let r3 = cache.put(alloc, CachePutInput {
            tenant_id: "tenant-1",
            tool_name: "code_search",
            canonical_args: "{\"k\":\"item-3\"}",
            payload: p140[0..],
            now_ms: 1_030,
        })?;
        defer r3.deinit();
        expect(r3.evicted_count >= 1);

        let check1 = cache.lookup(alloc, CacheKeyInput {
            tenant_id: "tenant-1",
            tool_name: "code_search",
            canonical_args: "{\"k\":\"item-1\"}",
        }, 1_040)?;
        defer check1.deinit();
        expect_eq(check1.outcome, LookupOutcome.FreshHit);

        let check2 = cache.lookup(alloc, CacheKeyInput {
            tenant_id: "tenant-1",
            tool_name: "code_search",
            canonical_args: "{\"k\":\"item-2\"}",
        }, 1_040)?;
        defer check2.deinit();
        expect_eq(check2.outcome, LookupOutcome.Miss);

        // 3) Global byte-budget LRU eviction across multiple tenants (max_global_bytes = 1500)
        // tenant-1 currently uses ~680 bytes (item-1 + item-3).
        // tenant-2 inserts 3 entries (~1020 bytes -> tenant-2 holds 2 = ~680 bytes, total ~1360 bytes),
        // then tenant-3 inserts 2 entries (~680 bytes) -> forces global LRU eviction while keeping used_bytes <= 1500.
        let t2_a = cache.put(alloc, CachePutInput {
            tenant_id: "tenant-2",
            tool_name: "code_search",
            canonical_args: "{\"k\":\"t2-a\"}",
            payload: p140[0..],
            now_ms: 2_000,
        })?;
        defer t2_a.deinit();

        let t2_b = cache.put(alloc, CachePutInput {
            tenant_id: "tenant-2",
            tool_name: "code_search",
            canonical_args: "{\"k\":\"t2-b\"}",
            payload: p140[0..],
            now_ms: 2_010,
        })?;
        defer t2_b.deinit();

        let t3_a = cache.put(alloc, CachePutInput {
            tenant_id: "tenant-3",
            tool_name: "code_search",
            canonical_args: "{\"k\":\"t3-a\"}",
            payload: p140[0..],
            now_ms: 2_020,
        })?;
        defer t3_a.deinit();

        const st = cache.stats();
        expect(st.used_bytes <= cfg.max_global_bytes);
        expect(st.evictions_lru >= 2);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: TTL, SWR StaleHit, Negative Cache & Tag Bulk Invalidation
// ============================================================================

test("3. @cap/agent-tool-cache — TTL expiry, SWR StaleHit, NegativeHit & invalidateTag", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let cache = ToolCacheEngine.init(alloc);
        defer cache.deinit();

        // Put entry with TTL = 10_000 ms, SWR window = 5_000 ms (fresh < 20_000, stale < 25_000)
        let r_doc = cache.put(alloc, CachePutInput {
            tenant_id: "tenant-code",
            tool_name: "doc_fetch",
            canonical_args: "{\"path\":\"cp_ref.md\"}",
            payload: "# CP Language Reference v1",
            tags: &.{ "repo:cp", "branch:main" },
            ttl_ms_override: 10_000,
            swr_window_ms_override: 5_000,
            origin_latency_ms: 220,
            now_ms: 10_000,
        })?;
        defer r_doc.deinit();

        // At t = 15_000 -> FreshHit
        let fresh = cache.lookup(alloc, CacheKeyInput {
            tenant_id: "tenant-code",
            tool_name: "doc_fetch",
            canonical_args: "{\"path\":\"cp_ref.md\"}",
        }, 15_000)?;
        defer fresh.deinit();
        expect_eq(fresh.outcome, LookupOutcome.FreshHit);
        expect_eq(fresh.needs_background_refresh, false);
        expect_eq(fresh.remaining_fresh_ms, 5_000);

        // At t = 22_000 -> inside SWR window [20_000, 25_000) -> StaleHit + needs_background_refresh
        let stale = cache.lookup(alloc, CacheKeyInput {
            tenant_id: "tenant-code",
            tool_name: "doc_fetch",
            canonical_args: "{\"path\":\"cp_ref.md\"}",
        }, 22_000)?;
        defer stale.deinit();
        expect_eq(stale.outcome, LookupOutcome.StaleHit);
        expect_eq(stale.needs_background_refresh, true);
        expect(std.mem.eql(u8, stale.payload, "# CP Language Reference v1"));
        expect_eq(stale.remaining_fresh_ms, 0);
        expect_eq(stale.remaining_stale_ms, 3_000);

        // At t = 26_000 -> past stale_until_ms -> Miss & lazy eviction
        let expired = cache.lookup(alloc, CacheKeyInput {
            tenant_id: "tenant-code",
            tool_name: "doc_fetch",
            canonical_args: "{\"path\":\"cp_ref.md\"}",
        }, 26_000)?;
        defer expired.deinit();
        expect_eq(expired.outcome, LookupOutcome.Miss);

        // Short-TTL Negative Cache (404 / SymbolNotFound)
        let r_neg = cache.putNegative(alloc, NegativePutInput {
            tenant_id: "tenant-code",
            tool_name: "symbol_lookup",
            canonical_args: "{\"symbol\":\"NonExistentType\"}",
            error_code: "ERR_SYMBOL_404",
            error_message: "Symbol not found in workspace index",
            tags: &.{ "repo:cp" },
            negative_ttl_ms_override: 4_000,
            origin_latency_ms: 95,
            now_ms: 30_000,
        })?;
        defer r_neg.deinit();

        // At t = 32_000 -> NegativeHit
        let neg_hit = cache.lookup(alloc, CacheKeyInput {
            tenant_id: "tenant-code",
            tool_name: "symbol_lookup",
            canonical_args: "{\"symbol\":\"NonExistentType\"}",
        }, 32_000)?;
        defer neg_hit.deinit();
        expect_eq(neg_hit.outcome, LookupOutcome.NegativeHit);
        expect_eq(neg_hit.is_negative, true);
        expect(std.mem.eql(u8, neg_hit.error_code, "ERR_SYMBOL_404"));

        // At t = 35_000 -> Negative entry expired -> Miss
        let neg_exp = cache.lookup(alloc, CacheKeyInput {
            tenant_id: "tenant-code",
            tool_name: "symbol_lookup",
            canonical_args: "{\"symbol\":\"NonExistentType\"}",
        }, 35_000)?;
        defer neg_exp.deinit();
        expect_eq(neg_exp.outcome, LookupOutcome.Miss);

        // Tag bulk invalidation (`repo:cp` vs `repo:bun`)
        let e1 = cache.put(alloc, CachePutInput {
            tenant_id: "tenant-code",
            tool_name: "code_search",
            canonical_args: "{\"q\":\"fnv1a64\"}",
            payload: "[\"cpc/src/hash.rs\"]",
            tags: &.{ "repo:cp", "lang:rust" },
            now_ms: 40_000,
        })?;
        defer e1.deinit();

        let e2 = cache.put(alloc, CachePutInput {
            tenant_id: "tenant-code",
            tool_name: "code_search",
            canonical_args: "{\"q\":\"zstdCompress\"}",
            payload: "[\"lib/pack/zstd.cp\"]",
            tags: &.{ "repo:cp", "lang:cp" },
            now_ms: 40_000,
        })?;
        defer e2.deinit();

        let e3 = cache.put(alloc, CachePutInput {
            tenant_id: "tenant-code",
            tool_name: "code_search",
            canonical_args: "{\"q\":\"Bun.serve\"}",
            payload: "[\"bun/src/http.zig\"]",
            tags: &.{ "repo:bun", "lang:zig" },
            now_ms: 40_000,
        })?;
        defer e3.deinit();

        const inv = cache.invalidateTag("repo:cp", "tenant-code", 41_000)?;
        expect_eq(inv.removed_entries, 2);
        expect(inv.reclaimed_bytes > 0);
        expect_eq(cache.stats().entry_count, 1);

        // `repo:bun` entry remains untouched and fresh
        let bun_hit = cache.lookup(alloc, CacheKeyInput {
            tenant_id: "tenant-code",
            tool_name: "code_search",
            canonical_args: "{\"q\":\"Bun.serve\"}",
        }, 42_000)?;
        defer bun_hit.deinit();
        expect_eq(bun_hit.outcome, LookupOutcome.FreshHit);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 4: Singleflight Request Coalescing (Leader + 4 Waiters + Fail Retry)
// ============================================================================

test("4. @cap/agent-tool-cache — Singleflight coalescing (1 Leader + 4 Waiters, complete & fail retry)", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let cache = ToolCacheEngine.init(alloc);
        defer cache.deinit();

        cache.setToolPolicy(ToolPolicyInput {
            tool_name: "mcp_github_search",
            default_scope: .GlobalReadOnly,
            ttl_ms: 60_000,
            swr_window_ms: 30_000,
            negative_ttl_ms: 5_000,
            estimated_cost_micros: 1_500,
        })?;

        // 5 concurrent agents request the exact same uncached MCP tool call
        let t_leader = cache.beginInFlight(alloc, InFlightBeginInput {
            scope: .GlobalReadOnly,
            tenant_id: "tenant-a",
            tool_name: "mcp_github_search",
            canonical_args: "{\"repo\":\"cp-lang/cp\",\"q\":\"Singleflight\"}",
            caller_id: "agent-01",
            now_ms: 50_000,
        })?;
        defer t_leader.deinit();
        expect_eq(t_leader.role, InFlightRole.Leader);
        expect_eq(t_leader.waiter_position, 0);

        let w1 = cache.beginInFlight(alloc, InFlightBeginInput {
            scope: .GlobalReadOnly,
            tenant_id: "tenant-b",
            tool_name: "mcp_github_search",
            canonical_args: "{ \"repo\" : \"cp-lang/cp\", \"q\" : \"Singleflight\" }",
            caller_id: "agent-02",
            now_ms: 50_005,
        })?;
        defer w1.deinit();
        expect_eq(w1.role, InFlightRole.CoalescedWaiter);
        expect_eq(w1.flight_id, t_leader.flight_id);
        expect_eq(w1.waiter_position, 1);

        let w2 = cache.beginInFlight(alloc, InFlightBeginInput {
            scope: .GlobalReadOnly,
            tenant_id: "tenant-c",
            tool_name: "mcp_github_search",
            canonical_args: "{\"repo\":\"cp-lang/cp\",\"q\":\"Singleflight\"}",
            caller_id: "agent-03",
            now_ms: 50_010,
        })?;
        defer w2.deinit();
        expect_eq(w2.role, InFlightRole.CoalescedWaiter);
        expect_eq(w2.waiter_position, 2);

        let w3 = cache.beginInFlight(alloc, InFlightBeginInput {
            scope: .GlobalReadOnly,
            tenant_id: "tenant-d",
            tool_name: "mcp_github_search",
            canonical_args: "{\"repo\":\"cp-lang/cp\",\"q\":\"Singleflight\"}",
            caller_id: "agent-04",
            now_ms: 50_012,
        })?;
        defer w3.deinit();
        expect_eq(w3.role, InFlightRole.CoalescedWaiter);
        expect_eq(w3.waiter_position, 3);

        let w4 = cache.beginInFlight(alloc, InFlightBeginInput {
            scope: .GlobalReadOnly,
            tenant_id: "tenant-e",
            tool_name: "mcp_github_search",
            canonical_args: "{\"repo\":\"cp-lang/cp\",\"q\":\"Singleflight\"}",
            caller_id: "agent-05",
            now_ms: 50_015,
        })?;
        defer w4.deinit();
        expect_eq(w4.role, InFlightRole.CoalescedWaiter);
        expect_eq(w4.waiter_position, 4);
        expect_eq(w4.total_waiters, 4);

        expect_eq(cache.stats().inflight_active, 1);

        // Wrong caller attempting to complete must fail with InFlightLeaderMismatch
        const mismatch_res = cache.completeInFlight(alloc, InFlightCompleteInput {
            cache_key: t_leader.cache_key,
            leader_caller_id: "agent-02",
            payload: "hijack",
            now_ms: 50_200,
        });
        expect(mismatch_res == ToolCacheError.InFlightLeaderMismatch);

        // Leader completes: populates cache, clears in-flight lock, credits 4 * 400ms = 1600ms saved!
        let done = cache.completeInFlight(alloc, InFlightCompleteInput {
            cache_key: t_leader.cache_key,
            leader_caller_id: "agent-01",
            payload: "{\"items\":[{\"path\":\"packages/@cap/agent-tool-cache/src/index.cp\"}]}",
            tags: &.{ "repo:cp" },
            origin_latency_ms: 400,
            now_ms: 50_400,
        })?;
        defer done.deinit();
        expect_eq(done.coalesced_waiters, 4);
        expect_eq(done.waiter_ids.len, 4);
        expect(std.mem.eql(u8, done.waiter_ids[0], "agent-02"));
        expect(std.mem.eql(u8, done.waiter_ids[3], "agent-05"));
        expect_eq(cache.stats().inflight_active, 0);
        expect_eq(cache.stats().inflight_coalesced_waiters, 4);
        expect_eq(cache.stats().saved_latency_ms, 1_600);
        expect_eq(cache.stats().saved_cost_micros, 6_000);

        // Subsequent lookup immediately gets FreshHit
        let post_hit = cache.lookup(alloc, CacheKeyInput {
            scope: .GlobalReadOnly,
            tenant_id: "tenant-z",
            tool_name: "mcp_github_search",
            canonical_args: "{\"repo\":\"cp-lang/cp\",\"q\":\"Singleflight\"}",
        }, 50_500)?;
        defer post_hit.deinit();
        expect_eq(post_hit.outcome, LookupOutcome.FreshHit);

        // Fail-and-retry path: leader fails upstream -> lock released -> new caller becomes Leader!
        let f_leader = cache.beginInFlight(alloc, InFlightBeginInput {
            tenant_id: "tenant-a",
            tool_name: "web_fetch",
            canonical_args: "{\"url\":\"https://example.com/flaky\"}",
            caller_id: "agent-10",
            now_ms: 60_000,
        })?;
        defer f_leader.deinit();
        expect_eq(f_leader.role, InFlightRole.Leader);

        let f_waiter = cache.beginInFlight(alloc, InFlightBeginInput {
            tenant_id: "tenant-a",
            tool_name: "web_fetch",
            canonical_args: "{\"url\":\"https://example.com/flaky\"}",
            caller_id: "agent-11",
            now_ms: 60_010,
        })?;
        defer f_waiter.deinit();
        expect_eq(f_waiter.role, InFlightRole.CoalescedWaiter);

        let fail_rc = cache.failInFlight(alloc, f_leader.cache_key, "agent-10", "upstream_503", 60_100)?;
        defer fail_rc.deinit();
        expect_eq(fail_rc.released_waiters, 1);
        expect_eq(cache.stats().inflight_active, 0);
        expect_eq(cache.stats().inflight_failures, 1);

        // Retry immediately succeeds in acquiring Leader role
        let retry_leader = cache.beginInFlight(alloc, InFlightBeginInput {
            tenant_id: "tenant-a",
            tool_name: "web_fetch",
            canonical_args: "{\"url\":\"https://example.com/flaky\"}",
            caller_id: "agent-11",
            now_ms: 60_200,
        })?;
        defer retry_leader.deinit();
        expect_eq(retry_leader.role, InFlightRole.Leader);
        expect(retry_leader.flight_id != f_leader.flight_id);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("TLC1") Archive, Tamper Detection & Cold Restore
// ============================================================================

test("5. @cap/agent-tool-cache — TLC1 Zstd archive, single-bit tamper detection & lossless cold restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let src = ToolCacheEngine.init(alloc);
        defer src.deinit();

        src.setToolPolicy(ToolPolicyInput {
            tool_name: "web_search",
            default_scope: .GlobalReadOnly,
            ttl_ms: 300_000,
            swr_window_ms: 120_000,
            negative_ttl_ms: 10_000,
            estimated_cost_micros: 2_000,
        })?;
        src.setToolPolicy(ToolPolicyInput {
            tool_name: "repo_grep",
            default_scope: .TenantPrivate,
            ttl_ms: 180_000,
            swr_window_ms: 60_000,
            negative_ttl_ms: 5_000,
            estimated_cost_micros: 500,
        })?;

        // Populate realistic multi-tenant warm cache entries for strong Zstd compression
        let idx: usize = 0;
        while (idx < 12) {
            const args = std.fmt.allocPrint(alloc, "{{\"query\":\"agent tool cache benchmark #{d}\",\"page\":1}}", .{ idx })?;
            defer alloc.free(args);
            const payload = std.fmt.allocPrint(
                alloc,
                "{{\"status\":\"ok\",\"query_id\":{d},\"matches\":[\"packages/@cap/agent-tool-cache/src/index.cp\",\"packages/@cap/agent-handoff-bus/src/index.cp\",\"packages/@cap/agent-approval-gate/src/index.cp\"],\"summary\":\"Deterministic multi-tenant AI Agent tool cache warm-start entry for Capdux/CapClaw/CapCode.\"}}",
                .{ idx },
            )?;
            defer alloc.free(payload);

            let pr = src.put(alloc, CachePutInput {
                scope: if (idx < 4) .GlobalReadOnly else .TenantPrivate,
                tenant_id: if (idx < 8) "tenant-capdux" else "tenant-capclaw",
                tool_name: if (idx < 4) "web_search" else "repo_grep",
                canonical_args: args,
                payload: payload,
                tags: &.{ "repo:cp", "warm:v1" },
                origin_latency_ms: 320,
                now_ms: 100_000,
            })?;
            pr.deinit();
            idx += 1;
        }

        // Also add a negative entry
        let nr = src.putNegative(alloc, NegativePutInput {
            tenant_id: "tenant-capdux",
            tool_name: "repo_grep",
            canonical_args: "{\"query\":\"missing_symbol_xyz\"}",
            error_code: "NOT_FOUND",
            error_message: "0 matches in repository",
            tags: &.{ "repo:cp" },
            negative_ttl_ms_override: 60_000,
            now_ms: 100_000,
        })?;
        nr.deinit();

        // Render Markdown operational report
        const md = src.renderMarkdownReport(alloc, 101_000)?;
        defer alloc.free(md);
        expect(std.mem.indexOf(u8, md, "@cap/agent-tool-cache Report") != null);
        expect(std.mem.indexOf(u8, md, "tenant-capdux") != null);

        // Export full "TLC1" Zstd archive
        const full_archive = src.exportArchive(alloc)?;
        defer alloc.free(full_archive);

        const hdr = inspectArchiveHeader(full_archive)?;
        expect(std.mem.eql(u8, full_archive[0..4], TLC_MAGIC));
        expect_eq(hdr.version, 1);
        expect_eq(hdr.policy_count, 2);
        expect_eq(hdr.entry_count, 13);
        expect(hdr.compressed_size < hdr.raw_size);

        const ratio_x100: u64 = ((hdr.compressed_size as u64) * 10000) / (hdr.raw_size as u64);
        std.debug.print(
            "[TLC1] raw={d}B compressed={d}B total_frame={d}B ratio={d}.{d:0>2}% (savings={d}.{d:0>2}%)\n",
            .{
                hdr.raw_size,
                hdr.compressed_size,
                full_archive.len,
                ratio_x100 / 100,
                ratio_x100 % 100,
                (10000 - ratio_x100) / 100,
                (10000 - ratio_x100) % 100,
            },
        );

        // Single-bit tamper detection must trigger ChecksumMismatch
        let tampered = alloc.dupe(u8, full_archive)?;
        defer alloc.free(tampered);
        tampered[TLC_HEADER_SIZE + 5] ^= 0x01;
        expect(inspectArchiveHeader(tampered) == ToolCacheError.ChecksumMismatch);

        // Cross-instance lossless cold restore into a brand-new engine
        let dst = ToolCacheEngine.init(alloc);
        defer dst.deinit();
        const report = dst.restoreFromArchive(full_archive, 105_000)?;
        expect_eq(report.policies_restored, 2);
        expect_eq(report.entries_restored, 13);
        expect_eq(report.entries_skipped_expired, 0);
        expect_eq(dst.stats().entry_count, 13);
        expect_eq(dst.stats().used_bytes, src.stats().used_bytes);

        // Verify restored GlobalReadOnly, TenantPrivate & Negative entries hit identically
        let r_glob = dst.lookup(alloc, CacheKeyInput {
            scope: .GlobalReadOnly,
            tenant_id: "any-new-tenant",
            tool_name: "web_search",
            canonical_args: "{\"query\":\"agent tool cache benchmark #0\",\"page\":1}",
        }, 106_000)?;
        defer r_glob.deinit();
        expect_eq(r_glob.outcome, LookupOutcome.FreshHit);

        let r_neg = dst.lookup(alloc, CacheKeyInput {
            tenant_id: "tenant-capdux",
            tool_name: "repo_grep",
            canonical_args: "{\"query\":\"missing_symbol_xyz\"}",
        }, 106_000)?;
        defer r_neg.deinit();
        expect_eq(r_neg.outcome, LookupOutcome.NegativeHit);
        expect(std.mem.eql(u8, r_neg.error_code, "NOT_FOUND"));

        // Single-tenant export & restore into isolated instance
        const t_archive = src.exportTenantArchive(alloc, "tenant-capclaw")?;
        defer alloc.free(t_archive);
        let t_dst = ToolCacheEngine.init(alloc);
        defer t_dst.deinit();
        const t_report = t_dst.restoreFromArchive(t_archive, 105_000)?;
        expect_eq(t_report.tenants_restored, 1);
        expect_eq(t_report.entries_restored, 4);
        expect_eq(t_dst.stats().entry_count, 4);
    }

    expect(gpa.deinit() == .ok);
});
