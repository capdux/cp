// End-to-end test suite for @cap/session-tree
// Covers: branching message DAG, token-budgeted compaction, RFC 8259 JSON snapshot,
// Zstd 0B-hibernation round-trip & compression ratio, and DebugAllocator zero-leak RAII.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    SESSION_TREE_SCHEMA_VERSION,
    SessionTreeError,
    MessageRole,
    SessionNode,
    CompactionResult,
    SessionTree,
    estTokens,
    messageRoleToString,
    messageRoleFromString,
} from "@cap/session-tree";

test("1. @cap/session-tree — Linear append, appendTool, forkFrom multi-branch DAG, checkout, listLeaves & linearizePath", () => {
    const alloc = std.heap.page_allocator;
    let tree = SessionTree.init(alloc);
    defer tree.deinit();

    expect_eq(SESSION_TREE_SCHEMA_VERSION, 1 as u32);

    // Build main branch: sys -> u1 -> a1 -> tool1 -> a2
    const sys_id = tree.append(MessageRole.System, "You are CapCode, a precision coding agent.", true, 1000)?;
    const u1_id = tree.append(MessageRole.User, "Inspect src/main.cp and fix the parser bug.", false, 2000)?;
    const a1_id = tree.append(MessageRole.Assistant, "Let me read src/main.cp first.", false, 3000)?;
    const t1_id = tree.appendTool("read_file", "call_001", "fn main() { return 0; }", 4000)?;
    const a2_id = tree.append(MessageRole.Assistant, "Found the bug in main(); applying patch A.", false, 5000)?;

    expect_eq(tree.active_head_id, a2_id);
    expect_eq(tree.nodeCount(), 5 as usize);

    // Verify tool node metadata
    const t1 = tree.getNode(t1_id).?;
    expect(t1.role == MessageRole.Tool).toBe(true);
    expect(std.mem.eql(u8, t1.tool_name, "read_file")).toBe(true);
    expect(std.mem.eql(u8, t1.tool_call_id, "call_001")).toBe(true);
    expect(t1.est_tokens > 0).toBe(true);

    // Fork from a1_id to explore alternative branch B: a1 -> b_u1 -> b_a1
    tree.forkFrom(a1_id)?;
    expect_eq(tree.active_head_id, a1_id);
    const b_u1_id = tree.append(MessageRole.User, "Actually, try a regex-free tokenizer instead.", false, 6000)?;
    const b_a1_id = tree.append(MessageRole.Assistant, "Switching to state-machine tokenizer (branch B).", false, 7000)?;

    // Fork again from u1_id to create branch C: u1 -> c_a1
    tree.forkFrom(u1_id)?;
    const c_a1_id = tree.append(MessageRole.Assistant, "Directly rewriting parser from scratch (branch C).", false, 8000)?;

    // Verify all 3 branch leaves exist
    const leaves = tree.listLeaves(alloc)?;
    defer alloc.free(leaves);
    expect_eq(leaves.len, 3 as usize);
    expect_eq(leaves[0], a2_id);
    expect_eq(leaves[1], b_a1_id);
    expect_eq(leaves[2], c_a1_id);

    // Linearize branch A explicitly while active head is branch C
    const path_a = tree.linearizePath(alloc, a2_id)?;
    defer alloc.free(path_a);
    expect_eq(path_a.len, 5 as usize);
    expect_eq(path_a[0].id, sys_id);
    expect_eq(path_a[1].id, u1_id);
    expect_eq(path_a[2].id, a1_id);
    expect_eq(path_a[3].id, t1_id);
    expect_eq(path_a[4].id, a2_id);

    // Linearize branch B
    const path_b = tree.linearizePath(alloc, b_a1_id)?;
    defer alloc.free(path_b);
    expect_eq(path_b.len, 5 as usize);
    expect_eq(path_b[0].id, sys_id);
    expect_eq(path_b[1].id, u1_id);
    expect_eq(path_b[2].id, a1_id);
    expect_eq(path_b[3].id, b_u1_id);
    expect_eq(path_b[4].id, b_a1_id);

    // Checkout branch B and verify linearizeActivePath matches path_b
    tree.checkout(b_a1_id)?;
    expect_eq(tree.active_head_id, b_a1_id);
    const active_path = tree.linearizeActivePath(alloc)?;
    defer alloc.free(active_path);
    expect_eq(active_path.len, 5 as usize);
    expect_eq(active_path[4].id, b_a1_id);

    // Unknown node checkout/fork must fail with NodeNotFound
    let bad_checkout = false;
    tree.checkout(9999) catch |e| {
        if (e == SessionTreeError.NodeNotFound) {
            bad_checkout = true;
        }
    };
    expect(bad_checkout).toBe(true);
});

test("2. @cap/session-tree — compactActivePath preserves pinned prompts & recent turns within max_tokens without mutating siblings", () => {
    const alloc = std.heap.page_allocator;
    let tree = SessionTree.init(alloc);
    defer tree.deinit();

    // Pinned system prompt
    const sys_id = tree.append(MessageRole.System, "SYSTEM: Follow strict CP memory safety rules.", true, 100)?;
    const user1_id = tree.append(MessageRole.User, "Turn 1: Explain how the allocator works across module boundaries in detail with examples.", false, 200)?;
    const a1 = tree.append(MessageRole.Assistant, "Answer 1: CP uses explicit std.mem.Allocator passing with deterministic ~init() RAII destructors.", false, 300)?;

    // Create a sibling branch off a1 BEFORE compaction to verify it stays 100% untouched
    tree.forkFrom(a1)?;
    const sib_u = tree.append(MessageRole.User, "Sibling branch question about Zig interop.", false, 350)?;
    const sib_a = tree.append(MessageRole.Assistant, "Sibling branch answer about Zig comptime.", false, 360)?;

    // Switch back to a1 and continue the main active branch with several verbose turns
    tree.checkout(a1)?;
    * = tree.append(MessageRole.User, "Turn 2: Now explain how Zstd frame compression works in cap:pack with hash chains and Huffman tables.", false, 400)?;
    * = tree.append(MessageRole.Assistant, "Answer 2: cap:pack implements RFC 8878 Zstd with FSE, Huffman literals, and XXH64 frame checksums.", false, 500)?;
    * = tree.append(MessageRole.User, "Turn 3: What about JSON escaping for surrogate pairs and control bytes?", false, 600)?;
    * = tree.append(MessageRole.Assistant, "Answer 3: Control bytes < 0x20 use \\u00XX and UTF-16 surrogate pairs decode into 4-byte UTF-8.", false, 700)?;
    const recent_u = tree.append(MessageRole.User, "Recent turn: summarize next steps.", false, 800)?;
    const recent_a = tree.append(MessageRole.Assistant, "Next steps: run cap test -m and verify zero leaks.", false, 900)?;

    // Compact with explicit summary text and max_tokens = 90, keeping 2 recent turns
    const res = tree.compactActivePath(alloc, 90, 2, "Discussed CP RAII allocators, Zstd compression, and JSON escaping.")?;
    expect(res.compacted).toBe(true);
    expect(res.original_tokens > 90).toBe(true);
    expect(res.compacted_tokens <= 90).toBe(true);
    expect_eq(res.removed_nodes, 6 as usize);
    expect(res.summary_node_id > 0).toBe(true);

    // Inspect compacted active path: [System (pinned), Summary, Recent User, Recent Assistant]
    const compacted_path = tree.linearizeActivePath(alloc)?;
    defer alloc.free(compacted_path);
    expect_eq(compacted_path.len, 4 as usize);
    expect_eq(compacted_path[0].id, sys_id);
    expect(compacted_path[0].pinned).toBe(true);
    expect(compacted_path[1].role == MessageRole.Summary).toBe(true);
    expect_eq(compacted_path[1].id, res.summary_node_id);
    expect(std.mem.eql(u8, compacted_path[1].content, "Discussed CP RAII allocators, Zstd compression, and JSON escaping.")).toBe(true);
    expect(std.mem.eql(u8, compacted_path[2].content, "Recent turn: summarize next steps.")).toBe(true);
    expect(std.mem.eql(u8, compacted_path[3].content, "Next steps: run cap test -m and verify zero leaks.")).toBe(true);

    // Verify sibling branch is completely untouched
    const sib_path = tree.linearizePath(alloc, sib_a)?;
    defer alloc.free(sib_path);
    expect_eq(sib_path.len, 5 as usize);
    expect_eq(sib_path[0].id, sys_id);
    expect_eq(sib_path[1].id, user1_id);
    expect_eq(sib_path[2].id, a1);
    expect_eq(sib_path[3].id, sib_u);
    expect_eq(sib_path[4].id, sib_a);

    // Verify original uncompacted leaf is also preserved in the immutable DAG
    const orig_path = tree.linearizePath(alloc, recent_a)?;
    defer alloc.free(orig_path);
    expect_eq(orig_path.len, 9 as usize);
    expect_eq(orig_path[7].id, recent_u);

    // Test auto-generated deterministic summary (empty summary_text) on the original branch
    tree.checkout(recent_a)?;
    const auto_res = tree.compactActivePath(alloc, 85, 1, "")?;
    expect(auto_res.compacted).toBe(true);
    expect(auto_res.compacted_tokens <= 85).toBe(true);
    const auto_path = tree.linearizeActivePath(alloc)?;
    defer alloc.free(auto_path);
    expect_eq(auto_path.len, 3 as usize);
    expect(auto_path[1].role == MessageRole.Summary).toBe(true);
    expect(std.mem.startsWith(u8, auto_path[1].content, "[Compacted ")).toBe(true);
});

test("3. @cap/session-tree — exportJson / importJson lossless round-trip (quotes, newlines, control chars, unicode)", () => {
    const alloc = std.heap.page_allocator;
    let tree = SessionTree.init(alloc);
    defer tree.deinit();

    const special_content = "Line 1: \"quoted\" & \\backslash\\\nLine 2:\tTabbed\r\nUnicode: 你好世界 🚀 CapCode\x01\x1f";
    const sys_id = tree.append(MessageRole.System, "System \"prompt\"\nwith newline", true, 1700000000001)?;
    const u1_id = tree.append(MessageRole.User, special_content, false, 1700000000002)?;
    const t1_id = tree.appendTool("run_cmd", "tc_\"42\"", "exit=0\nstdout: \"ok\" ✅", 1700000000003)?;

    // Fork a sibling branch
    tree.forkFrom(sys_id)?;
    const alt_id = tree.append(MessageRole.Summary, "Alt branch summary", false, -42)?;

    const json = tree.exportJson(alloc)?;
    defer alloc.free(json);

    let restored = SessionTree.importJson(alloc, json)?;
    defer restored.deinit();

    expect_eq(restored.nodeCount(), tree.nodeCount());
    expect_eq(restored.active_head_id, alt_id);
    expect_eq(restored.next_node_id, tree.next_node_id);

    const n_u1 = restored.getNode(u1_id).?;
    expect(std.mem.eql(u8, n_u1.content, special_content)).toBe(true);
    expect_eq(n_u1.parent_id, sys_id);
    expect_eq(n_u1.created_at_ms, 1700000000002 as i64);

    const n_t1 = restored.getNode(t1_id).?;
    expect(n_t1.role == MessageRole.Tool).toBe(true);
    expect(std.mem.eql(u8, n_t1.tool_name, "run_cmd")).toBe(true);
    expect(std.mem.eql(u8, n_t1.tool_call_id, "tc_\"42\"")).toBe(true);
    expect(std.mem.eql(u8, n_t1.content, "exit=0\nstdout: \"ok\" ✅")).toBe(true);

    const n_alt = restored.getNode(alt_id).?;
    expect(n_alt.role == MessageRole.Summary).toBe(true);
    expect_eq(n_alt.created_at_ms, -42 as i64);

    // Also verify RFC 8259 \uD83D\uDE80 UTF-16 surrogate pair unescaping on import
    const surrogate_json = "{\"version\":1,\"active_head_id\":1,\"next_node_id\":2,\"nodes\":[{\"id\":1,\"parent_id\":0,\"role\":\"user\",\"content\":\"Rocket \\uD83D\\uDE80 \\u4F60\\u597D\",\"tool_name\":\"\",\"tool_call_id\":\"\",\"pinned\":false,\"est_tokens\":8,\"created_at_ms\":1}]}";
    let sur_tree = SessionTree.importJson(alloc, surrogate_json)?;
    defer sur_tree.deinit();
    const sur_node = sur_tree.getNode(1).?;
    expect(std.mem.eql(u8, sur_node.content, "Rocket 🚀 你好")).toBe(true);

    // Role helpers & invalid JSON rejection
    expect(std.mem.eql(u8, messageRoleToString(MessageRole.Summary), "summary")).toBe(true);
    expect((messageRoleFromString("tool")?) == MessageRole.Tool).toBe(true);

    let rejected = false;
    * = SessionTree.importJson(alloc, "{\"version\":1,\"nodes\":[{\"id\":1,\"role\":\"user\"") catch {
        rejected = true;
    };
    expect(rejected).toBe(true);
});

test("4. @cap/session-tree — exportZstdSnapshot / importZstdSnapshot round-trip & compression ratio check", () => {
    const alloc = std.heap.page_allocator;
    let tree = SessionTree.init(alloc);
    defer tree.deinit();

    const sys_id = tree.append(MessageRole.System, "You are CapCode, an autonomous pure-CP coding agent running on Capdux 0B hibernation.", true, 10000)?;
    let i: usize = 0;
    while (i < 24) {
        const u_id = tree.append(
            MessageRole.User,
            "Please inspect packages/@cap/session-tree/src/index.cp, check token compaction, and verify Zstd snapshot compression across all branches.",
            false,
            (10000 + i * 200) as i64,
        )?;
        * = tree.appendTool(
            "read_file",
            "call_session_inspect",
            "pub struct SessionTree { alloc: std.mem.Allocator, active_head_id: u64, next_node_id: u64 }",
            (10050 + i * 200) as i64,
        )?;
        * = tree.append(
            MessageRole.Assistant,
            "Verified SessionTree DAG integrity, token budget enforcement, and RFC 8259 JSON serialization with zero leaks.",
            false,
            (10100 + i * 200) as i64,
        )?;
        if (i == 10) {
            tree.forkFrom(u_id)?;
            * = tree.append(MessageRole.Assistant, "Forked speculative exploration branch for Zstd hibernation testing.", false, 15000)?;
            tree.checkout(u_id + 2)?;
        }
        i += 1;
    }

    const raw_json = tree.exportJson(alloc)?;
    defer alloc.free(raw_json);

    const zstd_blob = tree.exportZstdSnapshot(alloc, 3)?;
    defer alloc.free(zstd_blob);

    // Must achieve substantial compression on repetitive session transcripts (> 3x)
    expect(zstd_blob.len < raw_json.len / 3).toBe(true);
    std.debug.print(
        "\n[@cap/session-tree] Zstd hibernation snapshot: raw={d}B -> zstd={d}B (ratio={d:.2}x)\n",
        .{
            raw_json.len,
            zstd_blob.len,
            (raw_json.len as f64) / (zstd_blob.len as f64),
        },
    );

    // Full lossless restore from Zstd snapshot
    let restored = SessionTree.importZstdSnapshot(alloc, zstd_blob)?;
    defer restored.deinit();

    expect_eq(restored.nodeCount(), tree.nodeCount());
    expect_eq(restored.active_head_id, tree.active_head_id);

    const orig_active = tree.linearizeActivePath(alloc)?;
    defer alloc.free(orig_active);
    const rest_active = restored.linearizeActivePath(alloc)?;
    defer alloc.free(rest_active);
    expect_eq(rest_active.len, orig_active.len);
    expect_eq(rest_active[0].id, sys_id);
    expect(std.mem.eql(u8, rest_active[rest_active.len - 1].content, orig_active[orig_active.len - 1].content)).toBe(true);

    const leaves = restored.listLeaves(alloc)?;
    defer alloc.free(leaves);
    expect_eq(leaves.len, 2 as usize);
});

test("5. @cap/session-tree — Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 5a. Automatic scope-exit `~init()` without explicit `deinit()`
        let t_auto = SessionTree.init(alloc);
        const s = t_auto.append(MessageRole.System, "Auto RAII pinned prompt", true, 1)?;
        * = t_auto.append(MessageRole.User, "First message with plenty of text to trigger compaction later.", false, 2)?;
        * = t_auto.append(MessageRole.Assistant, "First reply with plenty of text to trigger compaction later.", false, 3)?;
        * = t_auto.appendTool("bash", "c1", "ok", 4)?;
        * = t_auto.append(MessageRole.User, "Recent user turn", false, 5)?;
        const c_res = t_auto.compactActivePath(alloc, 45, 1, "")?;
        expect(c_res.compacted).toBe(true);
        expect_eq(t_auto.getNode(s).?.id, s);

        // 5b. Explicit `defer deinit()` + automatic `~init()` idempotency + JSON/Zstd round-trip
        let t_explicit = SessionTree.init(alloc);
        defer t_explicit.deinit();
        const r1 = t_explicit.append(MessageRole.User, "Hello \"RAII\" 🌍", false, 10)?;
        * = t_explicit.append(MessageRole.Assistant, "World", false, 11)?;
        t_explicit.forkFrom(r1)?;
        * = t_explicit.append(MessageRole.Assistant, "Forked World", false, 12)?;

        const leaves = t_explicit.listLeaves(alloc)?;
        alloc.free(leaves);

        const path = t_explicit.linearizeActivePath(alloc)?;
        alloc.free(path);

        const blob = t_explicit.exportZstdSnapshot(alloc, 3)?;
        defer alloc.free(blob);

        // Restored tree relies on automatic `~init()` on scope exit
        let t_restored = SessionTree.importZstdSnapshot(alloc, blob)?;
        expect_eq(t_restored.nodeCount(), 3 as usize);

        // 5c. Malformed JSON error path must also leak zero bytes
        let err_hit = false;
        * = SessionTree.importJson(alloc, "{\"version\":1,\"nodes\":[{\"id\":1,\"role\":\"user\",\"content\":\"unterminated") catch {
            err_hit = true;
        };
        expect(err_hit).toBe(true);

        expect(estTokens("hello world") >= 4).toBe(true);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
