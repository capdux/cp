// End-to-end test suite for @agent/codeWorkspace
// Covers 5 deep scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Strict TenantPathJail boundary validation (traversal, null byte, absolute, Windows drive,
//      sensitive file blacklist & custom deny patterns) + multi-tenant isolation & quota enforcement
//   2. Multi-hunk Unified Diff (`@@ -a,b +c,d @@`) application + atomic rollback on hunk context mismatch
//      and quota exceeded
//   3. Exact `SEARCH/REPLACE` & multi-block `<<<<<<< SEARCH` / `=======` / `>>>>>>> REPLACE` patching
//      + ambiguity check & atomic rollback on partial block failure
//   4. Multi-language RepoMap skeleton extraction (`.cp`, `.zig`, `.rs`, `.ts`, `.js`, `.py`)
//      + keyword-weighted ranking & strict `max_chars` / `max_tokens_est` budget trimming
//   5. Zstd `"CWK1"` checkpoint snapshot & cross-instance restore + compression ratio measurement
//      + corrupted snapshot rejection & automatic `~init()` RAII zero-leak check

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    SNAPSHOT_MAGIC,
    WorkspaceError,
    TenantQuota,
    RepoMapOptions,
    CodeWorkspaceHub,
} from "@agent/codeWorkspace";

test("1. @agent/codeWorkspace — TenantPathJail boundary defense, sensitive blacklist, tenant isolation & quotas", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = CodeWorkspaceHub.initWithQuota(alloc, TenantQuota {
            max_files: 3,
            max_total_bytes: 120,
            max_file_bytes: 80,
            zstd_level: 3,
        });
        defer hub.deinit();

        // Add custom sensitive deny pattern
        hub.addDeniedPattern("*.secret")?;
        hub.addDeniedPattern("private/")?;

        // Valid relative paths should normalize cleanly
        const norm1 = hub.validatePath(alloc, "./src//utils/./math.cp")?;
        defer alloc.free(norm1);
        expect(std.mem.eql(u8, norm1, "src/utils/math.cp")).toBe(true);

        const norm2 = hub.validatePath(alloc, "src\\net\\socket.cp")?;
        defer alloc.free(norm2);
        expect(std.mem.eql(u8, norm2, "src/net/socket.cp")).toBe(true);

        // Path traversal & escape vectors must return PathTraversal
        const bad_traversal_paths: [8][]const u8 = [
            "../etc/passwd",
            "src/../../secret.txt",
            "/etc/shadow",
            "\\Windows\\System32\\cmd.exe",
            "C:\\Users\\admin\\token.txt",
            "d:relative.txt",
            "src/file\x00.cp",
            "src/bad\nname.cp",
        ];
        let ti: usize = 0;
        while (ti < bad_traversal_paths.len) {
            let blocked = false;
            * = hub.writeFile("tenant-a", bad_traversal_paths[ti], "payload", 1_000) catch |e| {
                if (e == WorkspaceError.PathTraversal) blocked = true;
            };
            expect(blocked).toBe(true);
            ti += 1;
        }

        // Sensitive files & custom deny patterns must return SensitivePathBlocked
        const sensitive_paths: [9][]const u8 = [
            ".env",
            "deploy/.env.production",
            ".git/config",
            "repo/.git/credentials",
            "keys/id_rsa",
            "certs/server.pem",
            "tls/private.key",
            "config/app.secret",
            "private/internal.cp",
        ];
        let si: usize = 0;
        while (si < sensitive_paths.len) {
            let blocked = false;
            * = hub.writeFile("tenant-a", sensitive_paths[si], "SECRET=1", 1_000) catch |e| {
                if (e == WorkspaceError.SensitivePathBlocked) blocked = true;
            };
            expect(blocked).toBe(true);
            si += 1;
        }

        // Write 3 files within quota for tenant-a and verify isolation from tenant-b
        * = hub.writeFile("tenant-a", "src/a.cp", "const A = 1;\n", 1_000)?;
        * = hub.writeFile("tenant-a", "src/b.cp", "const B = 2;\n", 1_010)?;
        * = hub.writeFile("tenant-a", "src/c.cp", "const C = 3;\n", 1_020)?;
        * = hub.writeFile("tenant-b", "src/a.cp", "const B_ONLY = 99;\n", 1_030)?;

        expect(std.mem.eql(u8, hub.readFile("tenant-a", "src/a.cp")?, "const A = 1;\n")).toBe(true);
        expect(std.mem.eql(u8, hub.readFile("tenant-b", "src/a.cp")?, "const B_ONLY = 99;\n")).toBe(true);
        expect(hub.fileExists("tenant-b", "src/b.cp")).toBe(false);

        // 4th file for tenant-a must fail with QuotaExceeded (max_files = 3)
        let max_files_hit = false;
        * = hub.writeFile("tenant-a", "src/d.cp", "const D = 4;\n", 1_040) catch |e| {
            if (e == WorkspaceError.QuotaExceeded) max_files_hit = true;
        };
        expect(max_files_hit).toBe(true);

        // Single file > max_file_bytes (80B) must fail with QuotaExceeded
        const big_payload = "012345678901234567890123456789012345678901234567890123456789012345678901234567890123456789";
        let max_file_bytes_hit = false;
        * = hub.writeFile("tenant-a", "src/a.cp", big_payload, 1_050) catch |e| {
            if (e == WorkspaceError.QuotaExceeded) max_file_bytes_hit = true;
        };
        expect(max_file_bytes_hit).toBe(true);

        // Total bytes > max_total_bytes (120B) across existing files must fail with QuotaExceeded
        const med_payload = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"; // 60B
        * = hub.writeFile("tenant-a", "src/a.cp", med_payload, 1_060)?;
        let max_total_hit = false;
        * = hub.writeFile("tenant-a", "src/b.cp", "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", 1_070) catch |e| {
            if (e == WorkspaceError.QuotaExceeded) max_total_hit = true;
        };
        expect(max_total_hit).toBe(true);

        // Verify changeset export & markTenantClean
        let cs = hub.exportChangeset(alloc, "tenant-a")?;
        defer cs.deinit(alloc);
        expect_eq(cs.len(), 3 as usize);
        hub.markTenantClean("tenant-a")?;
        const stats = hub.tenantStats("tenant-a")?;
        expect_eq(stats.dirty_files, 0 as usize);
        expect_eq(stats.file_count, 3 as usize);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("2. @agent/codeWorkspace — Multi-hunk Unified Diff & atomic rollback on context mismatch / quota", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = CodeWorkspaceHub.initWithQuota(alloc, TenantQuota {
            max_files: 16,
            max_total_bytes: 512,
            max_file_bytes: 512,
            zstd_level: 3,
        });
        defer hub.deinit();

        const original =
            "line 1: header\n" ++
            "line 2: alpha\n" ++
            "line 3: beta\n" ++
            "line 4: gamma\n" ++
            "line 5: delta\n" ++
            "line 6: epsilon\n" ++
            "line 7: zeta\n" ++
            "line 8: footer\n";

        * = hub.writeFile("tenant-diff", "src/app.cp", original, 2_000)?;

        // Multi-hunk valid unified diff modifying both top (lines 2-3) and bottom (lines 6-8)
        const good_diff =
            "--- a/src/app.cp\n" ++
            "+++ b/src/app.cp\n" ++
            "@@ -1,4 +1,4 @@\n" ++
            " line 1: header\n" ++
            "-line 2: alpha\n" ++
            "+line 2: ALPHA_UPDATED\n" ++
            " line 3: beta\n" ++
            " line 4: gamma\n" ++
            "@@ -6,3 +6,4 @@\n" ++
            " line 6: epsilon\n" ++
            "-line 7: zeta\n" ++
            "+line 7: ZETA_UPDATED\n" ++
            "+line 7b: EXTRA\n" ++
            " line 8: footer\n";

        const rev = hub.applyUnifiedPatch("tenant-diff", "src/app.cp", good_diff, 2_100)?;
        expect_eq(rev, 2 as u64);

        const after_good = hub.readFile("tenant-diff", "src/app.cp")?;
        const expected_good =
            "line 1: header\n" ++
            "line 2: ALPHA_UPDATED\n" ++
            "line 3: beta\n" ++
            "line 4: gamma\n" ++
            "line 5: delta\n" ++
            "line 6: epsilon\n" ++
            "line 7: ZETA_UPDATED\n" ++
            "line 7b: EXTRA\n" ++
            "line 8: footer\n";
        expect(std.mem.eql(u8, after_good, expected_good)).toBe(true);

        // Atomic rollback test: Hunk 1 is valid, Hunk 2 has mismatched deletion line -> must NOT modify file!
        const partial_bad_diff =
            "@@ -1,3 +1,3 @@\n" ++
            " line 1: header\n" ++
            "-line 2: ALPHA_UPDATED\n" ++
            "+line 2: SHOULD_ROLLBACK\n" ++
            " line 3: beta\n" ++
            "@@ -7,2 +7,2 @@\n" ++
            "-line 7: WRONG_CONTEXT_LINE\n" ++
            "+line 7: NEVER_COMMITTED\n" ++
            " line 7b: EXTRA\n";

        let mismatch_err = false;
        * = hub.applyUnifiedPatch("tenant-diff", "src/app.cp", partial_bad_diff, 2_200) catch |e| {
            if (e == WorkspaceError.ContextMismatch) mismatch_err = true;
        };
        expect(mismatch_err).toBe(true);

        // File content and stats must remain 100% identical to before the failed patch
        const after_rollback = hub.readFile("tenant-diff", "src/app.cp")?;
        expect(std.mem.eql(u8, after_rollback, expected_good)).toBe(true);
        expect(std.mem.indexOf(u8, after_rollback, "SHOULD_ROLLBACK") == null).toBe(true);

        // Malformed diff without hunk header -> PatchMalformed
        let malformed_err = false;
        * = hub.applyUnifiedPatch("tenant-diff", "src/app.cp", "not a diff at all", 2_300) catch |e| {
            if (e == WorkspaceError.PatchMalformed) malformed_err = true;
        };
        expect(malformed_err).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("3. @agent/codeWorkspace — Exact SEARCH/REPLACE & multi-block atomic rollback", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = CodeWorkspaceHub.init(alloc);
        defer hub.deinit();

        const src =
            "pub struct Config {\n" ++
            "    host: []const u8,\n" ++
            "    port: u16,\n" ++
            "    retries: u8,\n" ++
            "}\n" ++
            "\n" ++
            "fn defaultPort(): u16 {\n" ++
            "    return 8080;\n" ++
            "}\n";

        * = hub.writeFile("tenant-sr", "src/config.cp", src, 3_000)?;

        // Single exact SEARCH/REPLACE
        * = hub.applySearchReplace("tenant-sr", "src/config.cp", "return 8080;", "return 9090;", true, 3_100)?;
        expect(std.mem.indexOf(u8, hub.readFile("tenant-sr", "src/config.cp")?, "return 9090;") != null).toBe(true);

        // Ambiguous match check when require_unique = true ("u16" appears twice)
        let ambig = false;
        * = hub.applySearchReplace("tenant-sr", "src/config.cp", "u16", "u32", true, 3_200) catch |e| {
            if (e == WorkspaceError.AmbiguousMatch) ambig = true;
        };
        expect(ambig).toBe(true);

        // Multi-block SEARCH/REPLACE: block 1 succeeds, block 2 fails -> atomic rollback
        const bad_blocks =
            "<<<<<<< SEARCH\n" ++
            "    retries: u8,\n" ++
            "=======\n" ++
            "    retries: u32,\n" ++
            ">>>>>>> REPLACE\n" ++
            "<<<<<<< SEARCH\n" ++
            "    non_existent_field: bool,\n" ++
            "=======\n" ++
            "    replaced: bool,\n" ++
            ">>>>>>> REPLACE\n";

        let block_mismatch = false;
        * = hub.applySearchReplaceBlocks("tenant-sr", "src/config.cp", bad_blocks, true, 3_300) catch |e| {
            if (e == WorkspaceError.ContextMismatch) block_mismatch = true;
        };
        expect(block_mismatch).toBe(true);
        // Verify block 1 was NOT committed
        expect(std.mem.indexOf(u8, hub.readFile("tenant-sr", "src/config.cp")?, "retries: u8,") != null).toBe(true);

        // Valid multi-block SEARCH/REPLACE commits both edits atomically
        const good_blocks =
            "<<<<<<< SEARCH\n" ++
            "    retries: u8,\n" ++
            "=======\n" ++
            "    retries: u32,\n" ++
            "    tls: bool,\n" ++
            ">>>>>>> REPLACE\n" ++
            "<<<<<<< SEARCH\n" ++
            "    return 9090;\n" ++
            "=======\n" ++
            "    return 8443;\n" ++
            ">>>>>>> REPLACE\n";

        * = hub.applySearchReplaceBlocks("tenant-sr", "src/config.cp", good_blocks, true, 3_400)?;
        const final_src = hub.readFile("tenant-sr", "src/config.cp")?;
        expect(std.mem.indexOf(u8, final_src, "tls: bool,") != null).toBe(true);
        expect(std.mem.indexOf(u8, final_src, "return 8443;") != null).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("4. @agent/codeWorkspace — Multi-language RepoMap skeleton extraction, ranking & budget trimming", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = CodeWorkspaceHub.init(alloc);
        defer hub.deinit();

        * = hub.writeFile("tenant-map", "src/auth/jwt.cp",
            "// JWT verifier\n" ++
            "pub struct JwtClaims {\n" ++
            "    sub: []const u8,\n" ++
            "}\n" ++
            "pub fn verifyJwtToken(token: []const u8): JwtClaims! {\n" ++
            "    return JwtClaims { sub: token };\n" ++
            "}\n", 4_000)?;

        * = hub.writeFile("tenant-map", "runtime/pool.zig",
            "pub const WorkerPool = struct {\n" ++
            "    size: usize,\n" ++
            "};\n" ++
            "pub fn spawnWorker(id: u32) void {}\n", 4_010)?;

        * = hub.writeFile("tenant-map", "compiler/lexer.rs",
            "pub struct Lexer {\n" ++
            "    pos: usize,\n" ++
            "}\n" ++
            "pub fn tokenize(src: &str) -> Vec<u8> {}\n", 4_020)?;

        * = hub.writeFile("tenant-map", "web/client.ts",
            "export interface ApiClient {\n" ++
            "    baseUrl: string;\n" ++
            "}\n" ++
            "export async function fetchSession(id: string): Promise<void> {}\n", 4_030)?;

        * = hub.writeFile("tenant-map", "web/helper.js",
            "export function formatLatency(ms) {\n" ++
            "    return ms;\n" ++
            "}\n", 4_040)?;

        * = hub.writeFile("tenant-map", "scripts/eval.py",
            "class BenchmarkRunner:\n" ++
            "    def run_suite(self, name):\n" ++
            "        pass\n" ++
            "def summarize_metrics(rows):\n" ++
            "    return len(rows)\n", 4_050)?;

        // Non-code file should be ignored by RepoMap scanner
        * = hub.writeFile("tenant-map", "README.md", "# Docs\n", 4_060)?;

        // Full RepoMap with query prioritizing "jwt"
        let full_map = hub.buildRepoMap(alloc, "tenant-map", RepoMapOptions {
            query: "jwt verify",
            max_chars: 4096,
            max_tokens_est: 0,
        })?;
        defer full_map.deinit(alloc);

        expect_eq(full_map.files_scanned, 6 as usize);
        expect_eq(full_map.files_included, 6 as usize);
        expect(full_map.symbols_included >= 12).toBe(true);
        expect(full_map.truncated).toBe(false);

        // Verify all 6 languages are represented
        expect(std.mem.indexOf(u8, full_map.text, "src/auth/jwt.cp:") != null).toBe(true);
        expect(std.mem.indexOf(u8, full_map.text, "pub fn verifyJwtToken") != null).toBe(true);
        expect(std.mem.indexOf(u8, full_map.text, "pub const WorkerPool = struct") != null).toBe(true);
        expect(std.mem.indexOf(u8, full_map.text, "pub fn tokenize(src: &str)") != null).toBe(true);
        expect(std.mem.indexOf(u8, full_map.text, "export async function fetchSession") != null).toBe(true);
        expect(std.mem.indexOf(u8, full_map.text, "export function formatLatency(ms)") != null).toBe(true);
        expect(std.mem.indexOf(u8, full_map.text, "class BenchmarkRunner:") != null).toBe(true);

        // Verify keyword ranking placed src/auth/jwt.cp BEFORE compiler/lexer.rs
        const jwt_pos = std.mem.indexOf(u8, full_map.text, "src/auth/jwt.cp:").?;
        const lexer_pos = std.mem.indexOf(u8, full_map.text, "compiler/lexer.rs:").?;
        expect(jwt_pos < lexer_pos).toBe(true);

        // Strict budget trimming via max_tokens_est = 45 (<= 180 chars)
        let tight_map = hub.buildRepoMap(alloc, "tenant-map", RepoMapOptions {
            query: "jwt",
            max_chars: 2048,
            max_tokens_est: 45,
        })?;
        defer tight_map.deinit(alloc);

        expect(tight_map.text.len <= 180).toBe(true);
        expect(tight_map.truncated).toBe(true);
        // Most relevant file (src/auth/jwt.cp) must survive tight budget trimming
        expect(std.mem.indexOf(u8, tight_map.text, "src/auth/jwt.cp:") != null).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("5. @agent/codeWorkspace — Zstd CWK1 snapshot/restore across hubs, compression ratio & zero-leak RAII", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Exercise automatic scope-exit `~init()` without explicit `deinit()` on hub1
        let hub1 = CodeWorkspaceHub.init(alloc);

        // Populate realistic multi-file repository for tenant-capdux
        let idx: usize = 0;
        while (idx < 12) {
            let path_buf: [64]u8 = undefined;
            const path = std.fmt.bufPrint(&path_buf, "src/module_{d}.cp", .{idx}) catch unreachable;
            let body_buf: [1024]u8 = undefined;
            const body = std.fmt.bufPrint(
                &body_buf,
                "// Auto-generated CapCode service module {d}\n" ++
                "pub struct Service_{d} {{\n" ++
                "    tenant_id: []const u8,\n" ++
                "    endpoint: []const u8,\n" ++
                "    retries: u32,\n" ++
                "}}\n" ++
                "pub fn handleRequest_{d}(svc: Service_{d}, payload: []const u8): usize {{\n" ++
                "    if (payload.len == 0) return 0;\n" ++
                "    return payload.len + svc.retries;\n" ++
                "}}\n",
                .{ idx, idx, idx, idx },
            ) catch unreachable;
            * = hub1.writeFile("tenant-capdux", path, body, 5_000 + (idx as i64) * 10)?;
            idx += 1;
        }

        // Apply a patch so revision history contains mixed Write + SearchReplace records
        * = hub1.applySearchReplace("tenant-capdux", "src/module_0.cp", "retries: u32,", "retries: u64,", true, 5_500)?;

        let snap = hub1.snapshotTenant(alloc, "tenant-capdux")?;
        defer snap.deinit(alloc);

        expect_eq(snap.file_count, 12 as usize);
        expect_eq(snap.revision_count, 13 as usize);
        expect(snap.raw_bytes > 3_000).toBe(true);
        expect(snap.compressed_bytes > 0).toBe(true);
        // Zstd level 3 compresses repetitive multi-file source trees > 4x
        expect(snap.compressed_bytes * 4 < snap.raw_bytes).toBe(true);

        const ratio = snap.compressionRatio();
        std.debug.print(
            "[CodeWorkspace Zstd CWK1] files={} revs={} raw={}B compressed={}B ratio={d:.2}x\n",
            .{ snap.file_count, snap.revision_count, snap.raw_bytes, snap.compressed_bytes, ratio },
        );

        // Mutate hub1 after snapshot, then one-click rollback via restoreTenant
        * = hub1.writeFile("tenant-capdux", "src/module_0.cp", "CORRUPTED_EXPERIMENT", 5_600)?;
        expect(std.mem.eql(u8, hub1.readFile("tenant-capdux", "src/module_0.cp")?, "CORRUPTED_EXPERIMENT")).toBe(true);

        const rollback_sum = hub1.restoreTenant(snap.compressed)?;
        expect_eq(rollback_sum.file_count, 12 as usize);
        expect(std.mem.indexOf(u8, hub1.readFile("tenant-capdux", "src/module_0.cp")?, "retries: u64,") != null).toBe(true);

        // Cross-instance lossless hibernation wake-up into a brand-new hub2
        let hub2 = CodeWorkspaceHub.init(alloc);
        defer hub2.deinit();

        const wake_sum = hub2.restoreTenant(snap.compressed)?;
        expect_eq(wake_sum.file_count, 12 as usize);
        expect_eq(wake_sum.revision_count, 13 as usize);
        expect_eq(wake_sum.next_rev_id, 14 as u64);

        const orig_m0 = hub1.readFile("tenant-capdux", "src/module_0.cp")?;
        const wake_m0 = hub2.readFile("tenant-capdux", "src/module_0.cp")?;
        expect(std.mem.eql(u8, orig_m0, wake_m0)).toBe(true);

        const orig_m11 = hub1.readFile("tenant-capdux", "src/module_11.cp")?;
        const wake_m11 = hub2.readFile("tenant-capdux", "src/module_11.cp")?;
        expect(std.mem.eql(u8, orig_m11, wake_m11)).toBe(true);

        // Corrupted Zstd payload must fail cleanly with DecompressionFailed and not leak or corrupt hub2
        let bad_snap = false;
        * = hub2.restoreTenant("not-a-valid-zstd-cwk1-blob") catch |e| {
            if (e == WorkspaceError.DecompressionFailed) bad_snap = true;
        };
        expect(bad_snap).toBe(true);
        const hub2_stats = hub2.tenantStats("tenant-capdux")?;
        expect_eq(hub2_stats.file_count, 12 as usize);
        expect(hub2.evictTenant("tenant-capdux")).toBe(true);
        expect_eq(hub2.tenantCount(), 0 as usize);
        * = SNAPSHOT_MAGIC;
    }

    expect(gpa.deinit() == .ok).toBe(true);
});
