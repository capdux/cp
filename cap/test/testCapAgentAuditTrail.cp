// End-to-end test suite for @cap/agent-audit-trail
// Covers 5 deep scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Multi-tenant independent SHA-256 hash chains: ingestion, genesis linkage,
//      cross-tenant isolation, head hash progression, and full chain verification
//   2. Single-byte tamper injection & sequence gap detection: exact `TamperDetected`
//      rejection and `VerifyReport` diagnostics (`failed_index`, `failed_seq`, `reason`)
//   3. Automatic secret redaction pipeline (`redactSecrets` & `auto_redact`):
//      `sk-...`, `sk-ant-...`, `Bearer ...`, `ghp_...`, `AKIA...`, `AIza...`, and
//      `api_key=` / `x-api-key:` scrubbing with exact `redacted_count` tracking
//   4. Multi-dimensional query filtering (`category`, `actor_id`, `action_prefix`,
//      `[from_ts_ms, to_ts_ms]`, `limit`) & RFC-compliant NDJSON export with escaping
//   5. RFC 8878 Zstd ("AUD1") 100-event compliance cold archive: compression ratio
//      measurement, corruption/tenant-mismatch rejection, and cross-instance
//      auto-verified SHA-256 chain restore

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    AUD_MAGIC,
    GENESIS_HASH,
    REDACTED_MARKER,
    AuditError,
    AuditCategory,
    VerifyFailureReason,
    AuditEventInput,
    AuditQuery,
    AuditTrailHub,
    redactSecrets,
    hashEql,
    hashToHex,
    inspectArchiveHeader,
} from "@cap/agent-audit-trail";

test("1. @cap/agent-audit-trail — Multi-tenant SHA-256 hash chains & full chain verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = AuditTrailHub.init(alloc);
        defer hub.deinit();

        // Validation guards
        const empty_tid = hub.recordEvent("", AuditEventInput {
            ts_ms: 1_000,
            category: .AuthEvent,
            actor_id: "sys",
            action: "login",
            summary: "ok",
        });
        expect(empty_tid == AuditError.EmptyTenantId).toBe(true);

        const empty_actor = hub.recordEvent("tenant-alpha", AuditEventInput {
            ts_ms: 1_000,
            category: .AuthEvent,
            actor_id: "",
            action: "login",
            summary: "ok",
        });
        expect(empty_actor == AuditError.EmptyActorId).toBe(true);

        // Tenant Alpha: 4 events across categories
        const s1 = hub.recordEvent("tenant-alpha", AuditEventInput {
            ts_ms: 1_700_000_001_000,
            category: .AuthEvent,
            actor_id: "user-alice",
            action: "session.start",
            summary: "Authenticated via OIDC SSO",
        })?;
        const s2 = hub.recordEvent("tenant-alpha", AuditEventInput {
            ts_ms: 1_700_000_002_000,
            category: .VaultAccess,
            actor_id: "agent-coder-1",
            action: "vault.lease",
            summary: "Leased ephemeral deploy credential id=lease_991",
        })?;
        const s3 = hub.recordEvent("tenant-alpha", AuditEventInput {
            ts_ms: 1_700_000_003_000,
            category: .CodePatch,
            actor_id: "agent-coder-1",
            action: "workspace.apply_diff",
            summary: "Applied unified diff to src/router.cp (+42/-11)",
        })?;
        const s4 = hub.recordEvent("tenant-alpha", AuditEventInput {
            ts_ms: 1_700_000_004_000,
            category: .HitlDecision,
            actor_id: "reviewer-bob",
            action: "hitl.approve",
            summary: "Approved production release candidate rc-14",
        })?;

        expect_eq(s1, 1 as u64);
        expect_eq(s2, 2 as u64);
        expect_eq(s3, 3 as u64);
        expect_eq(s4, 4 as u64);

        // Tenant Beta: independent chain with identical event content must produce distinct hashes
        const b1 = hub.recordEvent("tenant-beta", AuditEventInput {
            ts_ms: 1_700_000_001_000,
            category: .AuthEvent,
            actor_id: "user-alice",
            action: "session.start",
            summary: "Authenticated via OIDC SSO",
        })?;
        expect_eq(b1, 1 as u64);

        expect_eq(hub.totalTenants(), 2 as usize);
        expect_eq(hub.totalEvents(), 5 as usize);
        expect_eq(hub.tenantEventCount("tenant-alpha"), 4 as usize);
        expect_eq(hub.tenantEventCount("tenant-beta"), 1 as usize);

        // Verify genesis linkage and chained prev_hash -> entry_hash
        const a_ev0 = hub.getEvent("tenant-alpha", 0)?;
        const a_ev1 = hub.getEvent("tenant-alpha", 1)?;
        const a_ev2 = hub.getEvent("tenant-alpha", 2)?;
        const a_ev3 = hub.getEvent("tenant-alpha", 3)?;
        const b_ev0 = hub.getEvent("tenant-beta", 0)?;

        expect(hashEql(a_ev0.prev_hash, GENESIS_HASH)).toBe(true);
        expect(hashEql(a_ev1.prev_hash, a_ev0.entry_hash)).toBe(true);
        expect(hashEql(a_ev2.prev_hash, a_ev1.entry_hash)).toBe(true);
        expect(hashEql(a_ev3.prev_hash, a_ev2.entry_hash)).toBe(true);

        // Domain-separated by tenant_id: identical payload across tenants has different SHA-256
        expect(hashEql(a_ev0.entry_hash, b_ev0.entry_hash)).toBe(false);

        const rep_a = hub.verifyTenantChain("tenant-alpha")?;
        expect(rep_a.ok).toBe(true);
        expect_eq(rep_a.total_events, 4 as usize);
        expect_eq(rep_a.verified_events, 4 as usize);
        expect(rep_a.reason == .None).toBe(true);
        expect(hashEql(rep_a.head_hash, a_ev3.entry_hash)).toBe(true);

        const hex_head = hashToHex(rep_a.head_hash);
        expect_eq(hex_head.len, 64 as usize);

        const rep_b = hub.verifyTenantChain("tenant-beta")?;
        expect(rep_b.ok).toBe(true);
        expect_eq(rep_b.verified_events, 1 as usize);

        // Deleting tenant-beta leaves tenant-alpha intact
        expect(hub.deleteTenant("tenant-beta")).toBe(true);
        expect(hub.deleteTenant("tenant-beta")).toBe(false);
        expect_eq(hub.totalTenants(), 1 as usize);
        const rep_a2 = hub.verifyTenantChain("tenant-alpha")?;
        expect(rep_a2.ok).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("2. @cap/agent-audit-trail — Single-byte tamper injection & sequence break detection", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = AuditTrailHub.init(alloc);
        defer hub.deinit();

        let i: usize = 0;
        while (i < 6) {
            * = hub.recordEvent("tenant-sec", AuditEventInput {
                ts_ms: 1_700_000_010_000 + (i as i64) * 1000,
                category: .ToolExec,
                actor_id: "agent-ops",
                action: "shell.exec",
                summary: "Executed read-only diagnostic command cleanly",
            })?;
            i += 1;
        }

        // Baseline: valid
        const base_rep = hub.verifyTenantChain("tenant-sec")?;
        expect(base_rep.ok).toBe(true);
        expect_eq(base_rep.verified_events, 6 as usize);

        // Case A: Flip a single byte in event #3's summary (index 2, seq 3)
        let ev2 = hub.getEventMut("tenant-sec", 2)?;
        const orig_byte = ev2.summary[0];
        ev2.summary[0] = if (orig_byte == 'E') 'X' else 'E';

        const verify_err = hub.verifyTenantChain("tenant-sec");
        expect(verify_err == AuditError.TamperDetected).toBe(true);

        const detail = hub.inspectTenantChain("tenant-sec")?;
        expect(detail.ok).toBe(false);
        expect_eq(detail.verified_events, 2 as usize);
        expect(detail.failed_index != null).toBe(true);
        expect_eq(detail.failed_index.?, 2 as usize);
        expect(detail.failed_seq != null).toBe(true);
        expect_eq(detail.failed_seq.?, 3 as u64);
        expect(detail.reason == .EntryHashMismatch).toBe(true);

        // Export must also refuse to archive a tampered chain
        const exp_err = hub.exportArchive(alloc, "tenant-sec");
        expect(exp_err == AuditError.TamperDetected).toBe(true);

        // Restore byte -> chain becomes valid again
        ev2.summary[0] = orig_byte;
        expect((hub.verifyTenantChain("tenant-sec")?).ok).toBe(true);

        // Case B: Break prev_hash linkage on event #5 (index 4, seq 5)
        let ev4 = hub.getEventMut("tenant-sec", 4)?;
        ev4.prev_hash[31] ^= 0x01;
        expect(hub.verifyTenantChain("tenant-sec") == AuditError.TamperDetected).toBe(true);
        const detail_link = hub.inspectTenantChain("tenant-sec")?;
        expect(detail_link.reason == .PrevHashMismatch).toBe(true);
        expect_eq(detail_link.failed_index.?, 4 as usize);
        ev4.prev_hash[31] ^= 0x01;

        // Case C: Break monotonic sequence number on event #4 (index 3)
        let ev3 = hub.getEventMut("tenant-sec", 3)?;
        ev3.seq = 99;
        expect(hub.verifyTenantChain("tenant-sec") == AuditError.TamperDetected).toBe(true);
        const detail_seq = hub.inspectTenantChain("tenant-sec")?;
        expect(detail_seq.reason == .SequenceGap).toBe(true);
        expect_eq(detail_seq.failed_index.?, 3 as usize);
        expect_eq(detail_seq.failed_seq.?, 99 as u64);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("3. @cap/agent-audit-trail — Automatic secret redaction pipeline (LLM/GitHub/AWS/Bearer)", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Standalone redaction test covering all supported patterns
        const raw_text =
            "Calling OpenAI sk-proj-9a8b7c6d5e4f3a2b1c0d9e8f, " ++
            "Anthropic sk-ant-api03-ABCDEFGH1234567890xyz, " ++
            "header Authorization: Bearer eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.payload.sig, " ++
            "GitHub ghp_1234567890abcdef1234567890abcdef, " ++
            "AWS AKIAIOSFODNN7EXAMPLE, " ++
            "Gemini AIzaSyDaGmWKa4JsXZ-HjGw7ISLn_3namBGewQe, " ++
            "and query api_key=mySuperSecretKey998877 & x-api-key: topSecretVal1234.";

        let res = redactSecrets(alloc, raw_text)?;
        defer res.deinit(alloc);

        expect_eq(res.redacted_count, 8 as u32);
        expect(std.mem.indexOf(u8, res.text, "sk-proj-") == null).toBe(true);
        expect(std.mem.indexOf(u8, res.text, "sk-ant-") == null).toBe(true);
        expect(std.mem.indexOf(u8, res.text, "eyJhbGci") == null).toBe(true);
        expect(std.mem.indexOf(u8, res.text, "ghp_") == null).toBe(true);
        expect(std.mem.indexOf(u8, res.text, "AKIAIOSFODNN7EXAMPLE") == null).toBe(true);
        expect(std.mem.indexOf(u8, res.text, "AIzaSyDaGmWKa4JsXZ") == null).toBe(true);
        expect(std.mem.indexOf(u8, res.text, "mySuperSecretKey998877") == null).toBe(true);
        expect(std.mem.indexOf(u8, res.text, "topSecretVal1234") == null).toBe(true);
        expect(std.mem.indexOf(u8, res.text, REDACTED_MARKER) != null).toBe(true);

        // Integrated into AuditTrailHub (auto_redact enabled by default)
        let hub = AuditTrailHub.init(alloc);
        defer hub.deinit();
        expect(hub.isAutoRedact()).toBe(true);

        * = hub.recordEvent("tenant-vault", AuditEventInput {
            ts_ms: 1_700_000_100_000,
            category: .EgressRelay,
            actor_id: "agent-relay",
            action: "egress.llm_call",
            summary: "Forwarded request with Bearer sk-ant-api03-SECRET998877665544332211 and ghp_9876543210fedcba98765432",
        })?;

        const stored = hub.getEvent("tenant-vault", 0)?;
        expect_eq(stored.redacted_count, 2 as u32);
        expect(std.mem.indexOf(u8, stored.summary, "SECRET998877665544332211") == null).toBe(true);
        expect(std.mem.indexOf(u8, stored.summary, "ghp_9876543210") == null).toBe(true);
        expect(std.mem.indexOf(u8, stored.summary, "[REDACTED]") != null).toBe(true);

        // Chain must verify cleanly against the redacted payload
        const rep = hub.verifyTenantChain("tenant-vault")?;
        expect(rep.ok).toBe(true);

        // Stats track cumulative redacted_count
        const stats = hub.tenantStats("tenant-vault")?;
        expect_eq(stats.total_events, 1 as usize);
        expect_eq(stats.total_redacted, 2 as u64);

        // Optional disable auto_redact
        hub.setAutoRedact(false);
        expect(hub.isAutoRedact()).toBe(false);
        * = hub.recordEvent("tenant-vault", AuditEventInput {
            ts_ms: 1_700_000_101_000,
            category: .BudgetEvent,
            actor_id: "billing-bot",
            action: "budget.warn",
            summary: "Raw note without redaction: AKIAIOSFODNN7EXAMPLE",
        })?;
        const ev_raw = hub.getEvent("tenant-vault", 1)?;
        expect_eq(ev_raw.redacted_count, 0 as u32);
        expect(std.mem.indexOf(u8, ev_raw.summary, "AKIAIOSFODNN7EXAMPLE") != null).toBe(true);
        expect((hub.verifyTenantChain("tenant-vault")?).ok).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("4. @cap/agent-audit-trail — Multi-dimensional query filtering & NDJSON export", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = AuditTrailHub.init(alloc);
        defer hub.deinit();

        * = hub.recordEvent("tenant-q", AuditEventInput {
            ts_ms: 10_000,
            category: .ToolExec,
            actor_id: "agent-a",
            action: "tool.grep",
            summary: "Searched \"src/main.cp\"\nFound 3 matches",
        })?;
        * = hub.recordEvent("tenant-q", AuditEventInput {
            ts_ms: 20_000,
            category: .CodePatch,
            actor_id: "agent-a",
            action: "patch.apply",
            summary: "Updated line 42",
        })?;
        * = hub.recordEvent("tenant-q", AuditEventInput {
            ts_ms: 30_000,
            category: .ToolExec,
            actor_id: "agent-b",
            action: "tool.test",
            summary: "Ran unit tests: 12/12 passed",
        })?;
        * = hub.recordEvent("tenant-q", AuditEventInput {
            ts_ms: 40_000,
            category: .BudgetEvent,
            actor_id: "agent-a",
            action: "budget.consume",
            summary: "Consumed 4500 tokens",
        })?;
        * = hub.recordEvent("tenant-q", AuditEventInput {
            ts_ms: 50_000,
            category: .ToolExec,
            actor_id: "agent-a",
            action: "tool.build",
            summary: "Compiled release binary",
        })?;

        // Filter 1: category == ToolExec && actor_id == agent-a
        let q1 = hub.queryEvents(alloc, "tenant-q", AuditQuery {
            category: .ToolExec,
            actor_id: "agent-a",
        })?;
        defer q1.deinit(alloc);
        expect_eq(q1.events.items.len, 2 as usize);
        expect_eq(q1.events.items[0].seq, 1 as u64);
        expect_eq(q1.events.items[1].seq, 5 as u64);

        // Filter 2: time window [20_000, 40_000]
        let q2 = hub.queryEvents(alloc, "tenant-q", AuditQuery {
            from_ts_ms: 20_000,
            to_ts_ms: 40_000,
        })?;
        defer q2.deinit(alloc);
        expect_eq(q2.events.items.len, 3 as usize);
        expect_eq(q2.events.items[0].seq, 2 as u64);
        expect_eq(q2.events.items[2].seq, 4 as u64);

        // Filter 3: action_prefix == "tool." with limit == 2
        let q3 = hub.queryEvents(alloc, "tenant-q", AuditQuery {
            action_prefix: "tool.",
            limit: 2,
        })?;
        defer q3.deinit(alloc);
        expect_eq(q3.events.items.len, 2 as usize);
        expect_eq(q3.events.items[0].seq, 1 as u64);
        expect_eq(q3.events.items[1].seq, 3 as u64);

        // NDJSON export with JSON escaping check
        let ndjson = hub.exportNdjson(alloc, "tenant-q", AuditQuery {
            category: .ToolExec,
            actor_id: "agent-a",
        })?;
        defer alloc.free(ndjson);

        // Count newline-delimited JSON lines
        let line_count: usize = 0;
        let idx: usize = 0;
        while (idx < ndjson.len) {
            if (ndjson[idx] == '\n') {
                line_count += 1;
            }
            idx += 1;
        }
        expect_eq(line_count, 2 as usize);
        expect(std.mem.indexOf(u8, ndjson, "\"tenant_id\":\"tenant-q\"") != null).toBe(true);
        expect(std.mem.indexOf(u8, ndjson, "\"category\":\"tool_exec\"") != null).toBe(true);
        expect(std.mem.indexOf(u8, ndjson, "\\\"src/main.cp\\\"\\nFound 3 matches") != null).toBe(true);
        expect(std.mem.indexOf(u8, ndjson, "\"entry_hash\":\"") != null).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("5. @cap/agent-audit-trail — Zstd (AUD1) 100-event cold archive, ratio & cross-instance restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub1 = AuditTrailHub.initWithOptions(alloc, true, 3, 16 * 1024 * 1024)?;
        defer hub1.deinit();

        const cats: [7]AuditCategory = [
            .ToolExec,
            .CodePatch,
            .VaultAccess,
            .EgressRelay,
            .HitlDecision,
            .BudgetEvent,
            .AuthEvent,
        ];
        const actors: [4][]const u8 = [
            "agent-planner-01",
            "agent-coder-02",
            "agent-reviewer-03",
            "egress-gateway-01",
        ];

        // Record 100 realistic audit events (including embedded credentials that get auto-redacted)
        let i: usize = 0;
        while (i < 100) {
            const cat = cats[i % cats.len];
            const actor = actors[i % actors.len];
            const summary = if ((i % 5) == 0)
                "Dispatched LLM egress request to api.anthropic.com with Authorization: Bearer sk-ant-api03-11223344556677889900aabbccdd and workspace checkpoint synced"
            else if ((i % 3) == 0)
                "Applied deterministic SEARCH/REPLACE code patch to packages/@cap/agent-audit-trail/src/index.cp and verified zero AST diagnostics"
            else
                "Executed sandboxed tool invocation under strict multi-tenant budget & capability policy; exit_code=0, duration_ms=14";

            const seq = hub1.recordEvent("tenant-enterprise-99", AuditEventInput {
                ts_ms: 1_700_100_000_000 + (i as i64) * 500,
                category: cat,
                actor_id: actor,
                action: "agent.step.executed",
                summary: summary,
            })?;
            expect_eq(seq, (i + 1) as u64);
            i += 1;
        }

        const rep1 = hub1.verifyTenantChain("tenant-enterprise-99")?;
        expect(rep1.ok).toBe(true);
        expect_eq(rep1.verified_events, 100 as usize);

        // Export Zstd "AUD1" cold archive
        let archive = hub1.exportArchive(alloc, "tenant-enterprise-99")?;
        defer archive.deinit(alloc);

        expect(std.mem.eql(u8, archive.bytes[0..4], AUD_MAGIC)).toBe(true);
        expect_eq(archive.event_count, 100 as usize);
        expect(archive.raw_size > archive.bytes.len).toBe(true);
        expect(archive.compression_ratio > 2.0).toBe(true);

        const hdr = inspectArchiveHeader(archive.bytes)?;
        expect_eq(hdr.version, 1 as u8);
        expect_eq(hdr.raw_size as usize, archive.raw_size);
        expect_eq(hdr.compressed_size as usize, archive.compressed_size);

        std.debug.print(
            "\n[AUD1 Zstd Benchmark] 100 events: raw={d} bytes -> archive={d} bytes (payload={d} bytes), ratio={d:.2}x\n",
            .{ archive.raw_size, archive.bytes.len, archive.compressed_size, archive.compression_ratio },
        );

        // Tampered archive frame must be rejected with ChecksumMismatch
        let corrupt = alloc.alloc(u8, archive.bytes.len) catch return AuditError.OutOfMemory;
        defer alloc.free(corrupt);
        @memcpy(corrupt, archive.bytes);
        corrupt[corrupt.len - 1] ^= 0xFF;

        let hub2 = AuditTrailHub.init(alloc);
        defer hub2.deinit();

        const corrupt_res = hub2.importArchive("tenant-enterprise-99", corrupt, false);
        expect(corrupt_res == AuditError.ChecksumMismatch).toBe(true);

        // Wrong tenant_id binding must be rejected with TenantMismatch
        const wrong_tenant = hub2.importArchive("tenant-other", archive.bytes, false);
        expect(wrong_tenant == AuditError.TenantMismatch).toBe(true);
        expect_eq(hub2.totalTenants(), 0 as usize);

        // Cross-instance lossless restore + automatic full SHA-256 verification
        const restored_rep = hub2.importArchive("tenant-enterprise-99", archive.bytes, false)?;
        expect(restored_rep.ok).toBe(true);
        expect_eq(restored_rep.verified_events, 100 as usize);
        expect(hashEql(restored_rep.head_hash, rep1.head_hash)).toBe(true);

        // Duplicate import without overwrite rejected
        const dup_res = hub2.importArchive("tenant-enterprise-99", archive.bytes, false);
        expect(dup_res == AuditError.DuplicateTenant).toBe(true);

        // Verify restored stats & zero leaked credentials in restored events
        const stats2 = hub2.tenantStats("tenant-enterprise-99")?;
        expect_eq(stats2.total_events, 100 as usize);
        expect_eq(stats2.total_redacted, 20 as u64);
        expect(hashEql(stats2.head_hash, rep1.head_hash)).toBe(true);

        const ev0 = hub2.getEvent("tenant-enterprise-99", 0)?;
        expect(std.mem.indexOf(u8, ev0.summary, "11223344556677889900aabbccdd") == null).toBe(true);
        expect(std.mem.indexOf(u8, ev0.summary, "[REDACTED]") != null).toBe(true);

        // Can continue appending to the restored chain seamlessly
        const next_seq = hub2.recordEvent("tenant-enterprise-99", AuditEventInput {
            ts_ms: 1_700_100_999_000,
            category: .AuthEvent,
            actor_id: "auditor-01",
            action: "archive.verified",
            summary: "Cross-instance archive verified and reopened",
        })?;
        expect_eq(next_seq, 101 as u64);
        const rep2 = hub2.verifyTenantChain("tenant-enterprise-99")?;
        expect(rep2.ok).toBe(true);
        expect_eq(rep2.verified_events, 101 as usize);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});
