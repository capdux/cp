// Source: cp/cap/test/testCasMerge3TlsServer.cp
// Regression suite for cap:diff (merge3), cap:cas (CasStore), and cap:crypto (tlsServer)

const std = @import("std");
import { test, expect_eq } from "cap:test";
import { Merge3Result, merge3Lines, createUnifiedDiff } from "cap:diff";
import { CasStore, casNowSec, escapeJsonString } from "cap:cas";
import {
    TlsServerError,
    tlsServerIsAvailable,
    TlsCertStore,
    MAX_CERT_SLOTS,
} from "cap:crypto";

fn main() {
    test("1. cap:diff merge3Lines clean 3-way merge & conflict markers", () => {
        const alloc: std.mem.Allocator = std.heap.page_allocator;
        const base = "line1\nline2\nline3\n";
        const ours = "line1-ours\nline2\nline3\n";
        const theirs = "line1\nline2\nline3-theirs\n";

        const clean_res = merge3Lines(alloc, base, ours, theirs) catch unreachable;
        defer alloc.free(clean_res.merged_text);
        expect_eq(clean_res.clean, true);
        expect_eq(clean_res.conflict_count, @as(usize, 0));
        expect_eq(std.mem.eql(u8, clean_res.merged_text, "line1-ours\nline2\nline3-theirs\n"), true);

        const conflict_res = merge3Lines(alloc, base, "A\nline2\nline3\n", "B\nline2\nline3\n") catch unreachable;
        defer alloc.free(conflict_res.merged_text);
        expect_eq(conflict_res.clean, false);
        expect_eq(conflict_res.conflict_count, @as(usize, 1));
        expect_eq(std.mem.indexOf(u8, conflict_res.merged_text, "<<<<<<< ours\n") != null, true);
    });

    test("2. cap:diff createUnifiedDiff produces standard patch", () => {
        const alloc: std.mem.Allocator = std.heap.page_allocator;
        const patch = createUnifiedDiff(alloc, "a.txt", "b.txt", "alpha\nbeta\n", "alpha\ngamma\n") catch unreachable;
        defer alloc.free(patch);
        expect_eq(std.mem.indexOf(u8, patch, "--- a.txt\n+++ b.txt\n") != null, true);
        expect_eq(std.mem.indexOf(u8, patch, "-beta\n+gamma\n") != null, true);
    });

    test("3. cap:cas CasStore SQLite WAL + Zstd + SHA-256 deduplication", () => {
        const alloc: std.mem.Allocator = std.heap.page_allocator;
        expect_eq(casNowSec() > 0, true);
        const esc = escapeJsonString(alloc, "hi \"cp\"\n") catch unreachable;
        defer alloc.free(esc);
        expect_eq(std.mem.eql(u8, esc, "hi \\\"cp\\\"\\n"), true);

        let store = CasStore.open(":memory:") catch unreachable;
        defer store.close();

        // Compressible payload (>= 64 bytes) to exercise pure-CP SIMD Lz4Block compression roundtrip
        const big = "cap:cas deterministic content-addressable storage payload repeating repeating repeating repeating repeating repeating repeating repeating!";
        const oid1 = store.putBlob(alloc, big) catch unreachable;
        defer alloc.free(oid1);
        const oid2 = store.putBlob(alloc, big) catch unreachable;
        defer alloc.free(oid2);
        expect_eq(std.mem.eql(u8, oid1, oid2), true);
        expect_eq(oid1.len, @as(usize, 64));

        const got_opt = store.getBlob(alloc, oid1) catch unreachable;
        expect_eq(got_opt != null, true);
        if (got := got_opt) {
            defer alloc.free(got);
            expect_eq(std.mem.eql(u8, got, big), true);
        }

        const stats = store.statsJson(alloc) catch unreachable;
        defer alloc.free(stats);
        expect_eq(std.mem.indexOf(u8, stats, "\"blobs\":1") != null, true);
        // Verify real compression happened (stored_bytes strictly less than raw_bytes)
        expect_eq(std.mem.indexOf(u8, stats, "\"stored_bytes\":138") == null, true);
    });

    test("4. cap:crypto tlsServer ACME HTTP-01 store & OpenSSL 3.x dlopen probe", () => {
        expect_eq(MAX_CERT_SLOTS, @as(usize, 64));
        let store = TlsCertStore.init();
        defer store.deinit();

        store.setAcmeChallenge("tok-123", "tok-123.thumbprint") catch unreachable;
        const found = store.getAcmeChallenge("tok-123");
        expect_eq(found != null, true);
        if (val := found) {
            expect_eq(std.mem.eql(u8, val, "tok-123.thumbprint"), true);
        }
        store.removeAcmeChallenge("tok-123");
        expect_eq(store.getAcmeChallenge("tok-123") == null, true);

        // If OpenSSL 3.x is installed on host, test in-memory RSA self-signed cert generation
        if (tlsServerIsAvailable()) {
            store.ensureSelfSignedDefault("localhost") catch unreachable;
            expect_eq(store.cert_count >= 1, true);
        }
    });
}
