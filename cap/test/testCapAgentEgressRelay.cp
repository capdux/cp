// End-to-end test suite for @cap/agent-egress-relay
// Covers:
//   1. ChaCha20-Poly1305 AEAD tunnel frame encode/decode round-trip + tamper detection (header AAD & ciphertext -> AuthFailed)
//   2. Strict multi-tenant isolation + region preference + EWMA latency ranking
//   3. Stream capacity saturation, 3-strike circuit breaker trip + cooldown recovery, stale heartbeat eviction & failover chain
//   4. Zstd-compressed audit log export/import round-trip & compression ratio measurement
//   5. Zero memory leaks verified under `std.heap.DebugAllocator(.{})` (`deinit() == .ok`)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    FRAME_MAGIC,
    FRAME_VERSION,
    FRAME_HEADER_LEN,
    FRAME_OVERHEAD,
    RelayError,
    EdgeKind,
    RelayFrameKind,
    RouteDecision,
    RelayConfig,
    EgressRelayHub,
    encodeEncryptedFrame,
    decodeEncryptedFrame,
} from "@cap/agent-egress-relay";

fn makeSecret(seed: u8): [32]u8 {
    let out: [32]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        out[i] = seed +% (i as u8);
        i += 1;
    }
    return out;
}

fn makeNonce(seed: u8): [12]u8 {
    let out: [12]u8 = undefined;
    let i: usize = 0;
    while (i < 12) {
        out[i] = seed +% ((i * 7) as u8);
        i += 1;
    }
    return out;
}

test("1. @cap/agent-egress-relay — ChaCha20-Poly1305 AEAD tunnel framing & AAD/ciphertext tamper rejection", () => {
    const alloc = std.heap.page_allocator;
    const key = makeSecret(0x5A);
    const wrong_key = makeSecret(0xA5);
    const nonce = makeNonce(0x11);
    const payload = "{\"authorization\":\"Bearer sk-tenant-secret-token\",\"model\":\"claude-sonnet-4\",\"stream\":true,\"messages\":[{\"role\":\"user\",\"content\":\"hello edge\"}]}";

    // Round-trip encrypt -> decrypt
    const frame = encodeEncryptedFrame(alloc, key, .HttpRequest, 0x0102_0304_0506_0708, 42, nonce, payload)?;
    defer alloc.free(frame);

    expect_eq(frame.len, FRAME_OVERHEAD + payload.len);
    expect(std.mem.eql(u8, frame[0..4], "CRLY")).toBe(true);
    expect_eq(frame[4], FRAME_VERSION);
    expect_eq(frame[5], @intFromEnum(RelayFrameKind.HttpRequest));

    // Ciphertext must not contain plaintext token
    expect(std.mem.indexOf(u8, frame, "sk-tenant-secret-token") == null).toBe(true);

    let decoded = decodeEncryptedFrame(alloc, key, frame)?;
    defer decoded.deinit(alloc);
    expect_eq(decoded.version, FRAME_VERSION);
    expect(decoded.kind == .HttpRequest).toBe(true);
    expect_eq(decoded.stream_id, 0x0102_0304_0506_0708 as u64);
    expect_eq(decoded.seq, 42 as u32);
    expect(std.mem.eql(u8, &decoded.nonce, &nonce)).toBe(true);
    expect(std.mem.eql(u8, decoded.payload, payload)).toBe(true);

    // Empty payload (e.g. Heartbeat / SseDone) round-trip
    const hb_frame = encodeEncryptedFrame(alloc, key, .SseDone, 99, 7, nonce, "")?;
    defer alloc.free(hb_frame);
    let hb_dec = decodeEncryptedFrame(alloc, key, hb_frame)?;
    defer hb_dec.deinit(alloc);
    expect(hb_dec.kind == .SseDone).toBe(true);
    expect_eq(hb_dec.payload.len, 0 as usize);

    // Tamper test 1: bit-flip in header AAD (stream_id byte at offset 10) -> must fail with AuthFailed
    let hdr_tampered = alloc.dupe(u8, frame)?;
    defer alloc.free(hdr_tampered);
    hdr_tampered[10] ^= 0x01;
    let hdr_auth_failed = false;
    * = decodeEncryptedFrame(alloc, key, hdr_tampered) catch |e| {
        if (e == RelayError.AuthFailed) hdr_auth_failed = true;
    };
    expect(hdr_auth_failed).toBe(true);

    // Tamper test 2: bit-flip in ciphertext body -> must fail with AuthFailed
    let ct_tampered = alloc.dupe(u8, frame)?;
    defer alloc.free(ct_tampered);
    ct_tampered[FRAME_HEADER_LEN + 5] ^= 0x80;
    let ct_auth_failed = false;
    * = decodeEncryptedFrame(alloc, key, ct_tampered) catch |e| {
        if (e == RelayError.AuthFailed) ct_auth_failed = true;
    };
    expect(ct_auth_failed).toBe(true);

    // Tamper test 3: wrong tenant key -> must fail with AuthFailed
    let wrong_key_failed = false;
    * = decodeEncryptedFrame(alloc, wrong_key, frame) catch |e| {
        if (e == RelayError.AuthFailed) wrong_key_failed = true;
    };
    expect(wrong_key_failed).toBe(true);

    // Malformed magic -> InvalidFrame
    let bad_magic = alloc.dupe(u8, frame)?;
    defer alloc.free(bad_magic);
    bad_magic[0] = 'X';
    let bad_magic_err = false;
    * = decodeEncryptedFrame(alloc, key, bad_magic) catch |e| {
        if (e == RelayError.InvalidFrame) bad_magic_err = true;
    };
    expect(bad_magic_err).toBe(true);
});

test("2. @cap/agent-egress-relay — Strict multi-tenant isolation, region preference & EWMA latency ranking", () => {
    const alloc = std.heap.page_allocator;
    let hub = EgressRelayHub.init(alloc);
    defer hub.deinit();

    const now: i64 = 100_000;
    // Tenant B has an ultra-low-latency node in us-west
    hub.registerNode("tenant-b", "b-home-1", .HomeRouter, "us-west", makeSecret(1), 16, now)?;
    hub.heartbeat("tenant-b", "b-home-1", 4.0, now + 100)?;

    // Tenant A has NO nodes yet: strict mode must return NoAvailableRoute (NEVER routes to tenant-b!)
    let isolated = false;
    * = hub.selectRoute("tenant-a", "us-west", now + 200, false) catch |e| {
        if (e == RelayError.NoAvailableRoute) isolated = true;
    };
    expect(isolated).toBe(true);
    expect(hub.getNode("tenant-a", "b-home-1") == null).toBe(true);

    // Register 3 edge nodes for tenant-a across regions
    hub.registerNode("tenant-a", "a-eu-fast", .DesktopDaemon, "eu-central", makeSecret(2), 8, now)?;
    hub.registerNode("tenant-a", "a-us-slow", .HomeRouter, "us-west", makeSecret(3), 8, now)?;
    hub.registerNode("tenant-a", "a-us-fast", .BrowserExtension, "us-west", makeSecret(4), 8, now)?;

    // Seed EWMA latencies:
    // a-eu-fast: 10ms
    // a-us-slow: 100ms -> then 100ms (EWMA = 100ms)
    // a-us-fast: 60ms -> then 20ms (EWMA = 0.3*20 + 0.7*60 = 48ms)
    hub.heartbeat("tenant-a", "a-eu-fast", 10.0, now + 500)?;
    hub.heartbeat("tenant-a", "a-us-slow", 100.0, now + 500)?;
    hub.heartbeat("tenant-a", "a-us-fast", 60.0, now + 500)?;
    hub.heartbeat("tenant-a", "a-us-fast", 20.0, now + 600)?;

    const fast_node = hub.getNode("tenant-a", "a-us-fast").?;
    expect(@abs(fast_node.ewma_latency_ms - 48.0) < 0.001).toBe(true);

    // Requesting preferred_region = "us-west" picks a-us-fast over a-us-slow (lower EWMA) AND over a-eu-fast (region match)
    const r1 = hub.selectRoute("tenant-a", "us-west", now + 700, false)?;
    expect(r1.decision == .EdgeNode).toBe(true);
    expect(std.mem.eql(u8, r1.node_id, "a-us-fast")).toBe(true);
    expect(r1.region_matched).toBe(true);
    expect_eq(r1.active_streams, 1 as u32);
    hub.recordSuccess("tenant-a", "a-us-fast", 18.0, now + 750)?;

    // Requesting preferred_region = "" (any region) picks globally lowest EWMA -> a-eu-fast (10ms)
    const r2 = hub.selectRoute("tenant-a", "", now + 800, false)?;
    expect(r2.decision == .EdgeNode).toBe(true);
    expect(std.mem.eql(u8, r2.node_id, "a-eu-fast")).toBe(true);
    hub.recordSuccess("tenant-a", "a-eu-fast", 12.0, now + 820)?;

    // Tenant B still routes exclusively to b-home-1
    const rb = hub.selectRoute("tenant-b", "us-west", now + 850, false)?;
    expect(std.mem.eql(u8, rb.node_id, "b-home-1")).toBe(true);
    hub.recordSuccess("tenant-b", "b-home-1", 5.0, now + 860)?;

    // Evicting tenant-a removes only tenant-a's 3 nodes; tenant-b remains untouched
    expect_eq(hub.evictTenant("tenant-a"), 3 as usize);
    expect_eq(hub.tenantNodeCount("tenant-a"), 0 as usize);
    expect_eq(hub.tenantNodeCount("tenant-b"), 1 as usize);
});

test("3. @cap/agent-egress-relay — Capacity saturation, 3-strike circuit breaker + cooldown, stale eviction & failover chain", () => {
    const alloc = std.heap.page_allocator;
    let hub = EgressRelayHub.initWithConfig(alloc, RelayConfig {
        heartbeat_stale_ms: 10_000,
        circuit_fail_threshold: 3,
        circuit_cooldown_ms: 15_000,
        ewma_alpha: 0.3,
        zstd_level: 3,
        record_audit: true,
    });
    defer hub.deinit();

    const t0: i64 = 50_000;
    hub.registerNode("t1", "edge-1", .HomeRouter, "ap-east", makeSecret(10), 2, t0)?;
    hub.registerNode("t1", "proxy-1", .ByoProxy, "ap-east", makeSecret(11), 2, t0)?;
    hub.heartbeat("t1", "edge-1", 15.0, t0 + 100)?;
    hub.heartbeat("t1", "proxy-1", 25.0, t0 + 100)?;

    // Saturate edge-1 capacity (max_streams = 2)
    const s1 = hub.selectRoute("t1", "ap-east", t0 + 200, false)?;
    const s2 = hub.selectRoute("t1", "ap-east", t0 + 210, false)?;
    expect(s1.decision == .EdgeNode && std.mem.eql(u8, s1.node_id, "edge-1")).toBe(true);
    expect(s2.decision == .EdgeNode && std.mem.eql(u8, s2.node_id, "edge-1")).toBe(true);
    expect_eq(hub.getNode("t1", "edge-1").?.active_streams, 2 as u32);

    // 3rd concurrent stream automatically spills over to TenantByoProxy!
    const s3 = hub.selectRoute("t1", "ap-east", t0 + 220, false)?;
    expect(s3.decision == .TenantByoProxy).toBe(true);
    expect(std.mem.eql(u8, s3.node_id, "proxy-1")).toBe(true);

    // Release streams
    hub.recordSuccess("t1", "edge-1", 16.0, t0 + 300)?;
    hub.recordSuccess("t1", "edge-1", 14.0, t0 + 310)?;
    hub.recordSuccess("t1", "proxy-1", 22.0, t0 + 320)?;

    // Trip 3-strike circuit breaker on edge-1
    let strike: u32 = 0;
    while (strike < 3) {
        const r = hub.selectRoute("t1", "ap-east", t0 + 400 + ((strike as i64) * 10), false)?;
        expect(std.mem.eql(u8, r.node_id, "edge-1")).toBe(true);
        hub.recordFailure("t1", "edge-1", t0 + 405 + ((strike as i64) * 10))?;
        strike += 1;
    }

    const cb_node = hub.getNode("t1", "edge-1").?;
    expect_eq(cb_node.consecutive_failures, 3 as u32);
    expect(cb_node.isCircuitOpen(t0 + 500)).toBe(true);

    // While circuit is open on edge-1, selectRoute fails over to proxy-1
    const cb_failover = hub.selectRoute("t1", "ap-east", t0 + 500, false)?;
    expect(cb_failover.decision == .TenantByoProxy).toBe(true);
    expect(std.mem.eql(u8, cb_failover.node_id, "proxy-1")).toBe(true);
    hub.recordSuccess("t1", "proxy-1", 24.0, t0 + 510)?;

    // Revoke proxy-1 -> now edge-1 is circuit-open and proxy-1 is revoked
    hub.revokeNode("t1", "proxy-1")?;
    // Strict mode -> NoAvailableRoute
    let strict_err = false;
    * = hub.selectRoute("t1", "ap-east", t0 + 600, false) catch |e| {
        if (e == RelayError.NoAvailableRoute) strict_err = true;
    };
    expect(strict_err).toBe(true);
    // Allow direct fallback -> DirectFallback
    const direct = hub.selectRoute("t1", "ap-east", t0 + 610, true)?;
    expect(direct.decision == .DirectFallback).toBe(true);

    // Advance past circuit cooldown (15_000ms) & refresh edge-1 heartbeat -> edge-1 recovers!
    const t_recovered = t0 + 16_000;
    hub.heartbeat("t1", "edge-1", 19.0, t_recovered)?;
    const recovered = hub.selectRoute("t1", "ap-east", t_recovered + 10, false)?;
    expect(recovered.decision == .EdgeNode).toBe(true);
    expect(std.mem.eql(u8, recovered.node_id, "edge-1")).toBe(true);
    hub.recordSuccess("t1", "edge-1", 18.0, t_recovered + 20)?;

    // Stale heartbeat eviction: jump +20_000ms (> 10_000ms stale window) -> both nodes evicted
    const evicted = hub.evictStaleNodes(t_recovered + 20_000);
    expect_eq(evicted, 2 as usize);
    expect_eq(hub.nodeCount(), 0 as usize);
});

test("4. @cap/agent-egress-relay — Zstd-compressed audit log export/import round-trip & compression ratio", () => {
    const alloc = std.heap.page_allocator;
    let hub = EgressRelayHub.init(alloc);
    defer hub.deinit();

    const base_ms: i64 = 1_700_000_000_000;
    let t: usize = 0;
    while (t < 8) {
        let tid_buf: [24]u8 = undefined;
        let nid_buf: [24]u8 = undefined;
        const tid = std.fmt.bufPrint(&tid_buf, "tenant-{d:0>3}", .{t}) catch unreachable;
        const nid = std.fmt.bufPrint(&nid_buf, "edge-home-{d:0>2}", .{t}) catch unreachable;
        hub.registerNode(tid, nid, .HomeRouter, "us-east-1", makeSecret((t + 1) as u8), 32, base_ms)?;
        hub.heartbeat(tid, nid, 14.5 + (t as f64), base_ms + 50)?;
        t += 1;
    }

    // Generate 240 routing audit entries across 8 tenants
    let i: usize = 0;
    while (i < 240) {
        let tid_buf: [24]u8 = undefined;
        const tid = std.fmt.bufPrint(&tid_buf, "tenant-{d:0>3}", .{i % 8}) catch unreachable;
        const ts = base_ms + 100 + ((i as i64) * 25);
        const sel = hub.selectRoute(tid, "us-east-1", ts, true)?;
        hub.recordSuccess(tid, sel.node_id, 15.0 + ((i % 7) as f64), ts + 10)?;
        i += 1;
    }

    expect_eq(hub.auditCount(), 240 as usize);
    const raw_bytes = hub.rawAuditSize();
    const blob = hub.exportAuditZstd(alloc)?;
    defer alloc.free(blob);

    expect(raw_bytes > 10_000).toBe(true);
    expect(blob.len > 0).toBe(true);
    // Zstd level 3 compresses structured multi-tenant relay audit logs (> 3x even with unique f64 EWMA & i64 timestamps)
    expect(blob.len * 3 < raw_bytes).toBe(true);
    const ratio = (raw_bytes as f64) / (blob.len as f64);
    std.debug.print(
        "[EgressRelay Zstd Audit] entries={} raw={}B compressed={}B ratio={d:.2}x\n",
        .{ hub.auditCount(), raw_bytes, blob.len, ratio },
    );

    // Import into a brand-new hub and verify exact fidelity
    let restored = EgressRelayHub.init(alloc);
    defer restored.deinit();
    const count = restored.importAuditZstd(blob)?;
    expect_eq(count, 240 as usize);
    expect_eq(restored.auditCount(), 240 as usize);

    const orig_first = hub.getAuditEntry(0).?;
    const rest_first = restored.getAuditEntry(0).?;
    expect(std.mem.eql(u8, orig_first.tenant_id, rest_first.tenant_id)).toBe(true);
    expect(std.mem.eql(u8, orig_first.node_id, rest_first.node_id)).toBe(true);
    expect(orig_first.decision == rest_first.decision).toBe(true);
    expect_eq(orig_first.timestamp_ms, rest_first.timestamp_ms);
    expect(@abs(orig_first.latency_ms - rest_first.latency_ms) < 0.0001).toBe(true);

    const orig_last = hub.getAuditEntry(239).?;
    const rest_last = restored.getAuditEntry(239).?;
    expect(std.mem.eql(u8, orig_last.tenant_id, rest_last.tenant_id)).toBe(true);
    expect(std.mem.eql(u8, orig_last.node_id, rest_last.node_id)).toBe(true);
    expect_eq(orig_last.timestamp_ms, rest_last.timestamp_ms);
});

test("5. @cap/agent-egress-relay — Zero-leak std.heap.DebugAllocator(.{}) RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 5a. Automatic scope-exit `~init()` without explicit deinit()
        let auto_hub = EgressRelayHub.init(alloc);
        const key = makeSecret(0x77);
        const nonce = makeNonce(0x33);

        auto_hub.registerNode("tenant-x", "node-1", .DesktopDaemon, "us-west", key, 4, 1_000)?;
        auto_hub.registerNode("tenant-x", "proxy-1", .ByoProxy, "us-west", makeSecret(0x88), 4, 1_000)?;
        auto_hub.heartbeat("tenant-x", "node-1", 22.0, 1_100)?;
        const route = auto_hub.selectRoute("tenant-x", "us-west", 1_200, false)?;
        expect(route.decision == .EdgeNode).toBe(true);
        auto_hub.recordSuccess("tenant-x", "node-1", 20.0, 1_220)?;

        // 5b. AEAD frame encode/decode + tamper error path under DebugAllocator
        let wire = encodeEncryptedFrame(alloc, key, .SseChunk, 7, 1, nonce, "data: {\"delta\":\"ok\"}\n\n")?;
        defer alloc.free(wire);
        let decoded = decodeEncryptedFrame(alloc, key, wire)?;
        decoded.deinit(alloc);

        wire[FRAME_HEADER_LEN] ^= 0xFF;
        let tampered_ok = false;
        * = decodeEncryptedFrame(alloc, key, wire) catch |e| {
            if (e == RelayError.AuthFailed) tampered_ok = true;
        };
        expect(tampered_ok).toBe(true);

        // 5c. Zstd audit export/import + error path under DebugAllocator with explicit deinit()
        const blob = auto_hub.exportAuditZstd(alloc)?;
        defer alloc.free(blob);

        let restored = EgressRelayHub.init(alloc);
        defer restored.deinit();
        expect_eq(restored.importAuditZstd(blob)?, 1 as usize);

        let bad_blob = false;
        * = restored.importAuditZstd("corrupted-zstd-payload") catch |e| {
            if (e == RelayError.DecompressionFailed) bad_blob = true;
        };
        expect(bad_blob).toBe(true);

        auto_hub.revokeNode("tenant-x", "proxy-1")?;
        expect_eq(auto_hub.evictTenant("tenant-x"), 2 as usize);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
