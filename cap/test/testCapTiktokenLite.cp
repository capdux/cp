// End-to-end test suite for @cap/tiktoken-lite
// Covers:
// 1. English prose, code/JSON, CJK, and emoji UTF-8 token estimation calibration & encoding differences
// 2. estimateMessageTokens & estimateMessagesTokens chat framing & empty input edge cases
// 3. PromptBudgetPacker priority ordering (System > Diagnostics > RepoMap > Memory > History)
//    & KeepFullOrDrop vs TailTrim vs HeadTrim vs MiddleOut truncation modes
// 4. Strict UTF-8 boundary safety when truncating multi-byte Chinese/Japanese/Korean/emoji text
// 5. Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    MESSAGE_OVERHEAD_TOKENS,
    REPLY_PRIMING_TOKENS,
    TiktokenError,
    ModelEncoding,
    TruncationMode,
    ChatMessage,
    BudgetSection,
    PackedPrompt,
    PromptBudgetPacker,
    estimateTokens,
    estimateMessageTokens,
    estimateMessagesTokens,
    utf8FloorBoundary,
    utf8CeilBoundary,
} from "@cap/tiktoken-lite";

test("1. @cap/tiktoken-lite — Multi-language token estimation calibration & encoding differences", () => {
    // 1a. English prose: "The quick brown fox jumps over the lazy dog." (~10 tokens in cl100k_base)
    const prose = "The quick brown fox jumps over the lazy dog.";
    const prose_cl100k = estimateTokens(ModelEncoding.Cl100kBase, prose);
    const prose_o200k = estimateTokens(ModelEncoding.O200kBase, prose);
    const prose_claude = estimateTokens(ModelEncoding.ClaudeApprox, prose);
    expect(prose_cl100k >= 9 && prose_cl100k <= 12).toBe(true);
    expect(prose_o200k <= prose_cl100k).toBe(true);
    expect(prose_claude >= prose_cl100k).toBe(true);

    // 1b. Code & JSON: camelCase, snake_case, digits (1..3 per token), punctuation clusters
    const camel = "estimateMessageTokens";
    const snake = "max_context_tokens";
    expect_eq(estimateTokens(ModelEncoding.Cl100kBase, camel), 3 as usize);
    expect_eq(estimateTokens(ModelEncoding.Cl100kBase, snake), 3 as usize);

    // Digits: 1..3 digits = 1 token, 4..6 digits = 2 tokens, 7..9 digits = 3 tokens
    expect_eq(estimateTokens(ModelEncoding.Cl100kBase, "123"), 1 as usize);
    expect_eq(estimateTokens(ModelEncoding.Cl100kBase, "123456"), 2 as usize);
    expect_eq(estimateTokens(ModelEncoding.Cl100kBase, "123456789"), 3 as usize);

    // JSON object with punctuation clusters (`{"`, `": "`, `", `, `}`)
    const json_str = "{\"name\": \"alice\", \"age\": 30, \"ok\": true}";
    const json_toks = estimateTokens(ModelEncoding.Cl100kBase, json_str);
    expect(json_toks >= 10 && json_toks <= 16).toBe(true);

    // 1c. CJK calibration: 12 Chinese characters (36 UTF-8 bytes)
    // Naive bytes/4 would estimate 9 tokens (severe undercount!).
    // Calibrated cl100k_base must be ~18 tokens (1.5x), o200k_base ~14 tokens (1.15x),
    // DeepSeek ~12 tokens (1.0x), Claude ~17 tokens (1.4x).
    const cjk = "人工智能代理系统架构设计"; // 12 CJK ideographs, 36 bytes
    const naive_bytes_div4 = cjk.len / 4; // 9
    const cjk_cl100k = estimateTokens(ModelEncoding.Cl100kBase, cjk);
    const cjk_claude = estimateTokens(ModelEncoding.ClaudeApprox, cjk);
    const cjk_o200k = estimateTokens(ModelEncoding.O200kBase, cjk);
    const cjk_deepseek = estimateTokens(ModelEncoding.DeepSeekApprox, cjk);

    expect(cjk_cl100k > naive_bytes_div4).toBe(true);
    expect(cjk_cl100k >= 16 && cjk_cl100k <= 20).toBe(true);
    expect(cjk_cl100k > cjk_o200k).toBe(true);
    expect(cjk_claude > cjk_o200k).toBe(true);
    expect(cjk_o200k >= cjk_deepseek).toBe(true);
    expect(cjk_deepseek >= 12).toBe(true);

    // 1d. Emoji (4-byte UTF-8): ~2 tokens per codepoint
    const emojis = "🚀🔥🧠"; // 3 x 4-byte emoji = 12 bytes
    const emoji_cl100k = estimateTokens(ModelEncoding.Cl100kBase, emojis);
    expect_eq(emoji_cl100k, 6 as usize);
    const emoji_o200k = estimateTokens(ModelEncoding.O200kBase, emojis);
    expect(emoji_o200k >= 5 && emoji_o200k <= 6).toBe(true);
});

test("2. @cap/tiktoken-lite — estimateMessageTokens chat framing & empty input edge cases", () => {
    // Empty text has 0 tokens
    expect_eq(estimateTokens(ModelEncoding.Cl100kBase, ""), 0 as usize);
    expect_eq(estimateTokens(ModelEncoding.O200kBase, ""), 0 as usize);

    // Empty message still carries chat framing overhead (+4 per message + 3 reply priming = 7)
    const empty_msg = estimateMessageTokens(ModelEncoding.Cl100kBase, "", "", null);
    expect_eq(empty_msg, MESSAGE_OVERHEAD_TOKENS + REPLY_PRIMING_TOKENS);

    // Standard user message without name
    const base_content = "Hello world";
    const msg_no_name = estimateMessageTokens(ModelEncoding.Cl100kBase, "user", base_content, null);
    const expected_no_name = MESSAGE_OVERHEAD_TOKENS + REPLY_PRIMING_TOKENS +
        estimateTokens(ModelEncoding.Cl100kBase, "user") +
        estimateTokens(ModelEncoding.Cl100kBase, base_content);
    expect_eq(msg_no_name, expected_no_name);

    // With non-empty name adds +1 + estimateTokens(name)
    const msg_with_name = estimateMessageTokens(ModelEncoding.Cl100kBase, "user", base_content, "alice");
    expect_eq(msg_with_name, msg_no_name + 1 + estimateTokens(ModelEncoding.Cl100kBase, "alice"));

    // With empty name string adds 0 extra tokens
    const msg_empty_name = estimateMessageTokens(ModelEncoding.Cl100kBase, "user", base_content, "");
    expect_eq(msg_empty_name, msg_no_name);

    // Multi-message conversation: +4 per message, +3 reply priming once
    const conv: [2]ChatMessage = [
        ChatMessage { role: "system", content: "You are helpful." },
        ChatMessage { role: "user", content: "Hi!", name: "bob" },
    ];
    expect_eq(estimateMessagesTokens(ModelEncoding.O200kBase, conv[0..0]), 0 as usize);
    const conv_tokens = estimateMessagesTokens(ModelEncoding.O200kBase, &conv);
    const manual_conv = REPLY_PRIMING_TOKENS +
        (MESSAGE_OVERHEAD_TOKENS + estimateTokens(ModelEncoding.O200kBase, "system") + estimateTokens(ModelEncoding.O200kBase, "You are helpful.")) +
        (MESSAGE_OVERHEAD_TOKENS + estimateTokens(ModelEncoding.O200kBase, "user") + estimateTokens(ModelEncoding.O200kBase, "Hi!") + 1 + estimateTokens(ModelEncoding.O200kBase, "bob"));
    expect_eq(conv_tokens, manual_conv);
});

test("3. @cap/tiktoken-lite — PromptBudgetPacker priority ordering & KeepFullOrDrop / TailTrim / HeadTrim / MiddleOut", () => {
    const alloc = std.heap.page_allocator;
    let packer = PromptBudgetPacker.init(alloc, ModelEncoding.Cl100kBase)?;
    defer packer.deinit();

    // Add out of priority order to verify deterministic priority sorting
    packer.addSection(
        "history",
        40,
        "Turn 1: alpha beta gamma delta epsilon zeta eta theta iota kappa lambda mu nu xi omicron pi rho sigma tau upsilon phi chi psi omega. Turn 2: final important user question.",
        TruncationMode.HeadTrim,
        4,
    )?;
    packer.addSection(
        "memory",
        30,
        "Memory entry that is intentionally very long and must either be kept completely intact or dropped completely when remaining budget is insufficient for all of these words.",
        TruncationMode.KeepFullOrDrop,
        1,
    )?;
    packer.addSection(
        "repomap",
        20,
        "HEAD_MARKER function initRepoMap() { const a = 1; const b = 2; const c = 3; const d = 4; const e = 5; const f = 6; const g = 7; const h = 8; const i = 9; const j = 10; const k = 11; const l = 12; } TAIL_MARKER",
        TruncationMode.MiddleOut,
        10,
    )?;
    packer.addSection(
        "diagnostics",
        10,
        "DIAG: error[E0105] at src/main.cp:42",
        TruncationMode.KeepFullOrDrop,
        1,
    )?;
    packer.addSection(
        "system",
        0,
        "SYSTEM: You are a senior systems engineer.",
        TruncationMode.KeepFullOrDrop,
        1,
    )?;

    expect_eq(packer.sectionCount(), 5 as usize);

    // Budget = 100 - 40 = 60 tokens:
    // - system (prio 0, ~10 tok): included full
    // - diagnostics (prio 10, ~11 tok): included full
    // - repomap (prio 20, ~55 tok, MiddleOut): truncated to fit remaining ~37 tokens!
    // - memory (prio 30, KeepFullOrDrop): dropped
    // - history (prio 40): dropped (budget exhausted)
    let result = packer.pack(alloc, 100, 40)?;
    defer result.deinit();

    expect(result.total_tokens <= 60).toBe(true);
    expect(result.total_tokens > 0).toBe(true);
    expect_eq(result.included_count, 3 as usize);
    expect_eq(result.truncated_count, 1 as usize);
    expect_eq(result.dropped_count, 2 as usize);

    // Verify priority ordering: SYSTEM appears before DIAG, which appears before HEAD_MARKER
    const pos_sys = std.mem.indexOf(u8, result.text, "SYSTEM:") orelse 999999;
    const pos_diag = std.mem.indexOf(u8, result.text, "DIAG:") orelse 999999;
    const pos_head = std.mem.indexOf(u8, result.text, "HEAD_MARKER") orelse 999999;
    const pos_marker = std.mem.indexOf(u8, result.text, "... [truncated ") orelse 999999;
    const pos_tail = std.mem.indexOf(u8, result.text, "TAIL_MARKER") orelse 999999;
    expect(pos_sys < pos_diag).toBe(true);
    expect(pos_diag < pos_head).toBe(true);
    expect(pos_head < pos_marker).toBe(true);
    expect(pos_marker < pos_tail).toBe(true);

    // Verify TailTrim and HeadTrim specifically
    let trim_packer = PromptBudgetPacker.init(alloc, ModelEncoding.O200kBase)?;
    defer trim_packer.deinit();
    trim_packer.addSection(
        "tail_sec",
        0,
        "BEGIN_KEEP one two three four five six seven eight nine ten eleven twelve END_DROP",
        TruncationMode.TailTrim,
        3,
    )?;
    let tail_res = trim_packer.pack(alloc, 20, 10)?; // budget = 10
    defer tail_res.deinit();
    expect(tail_res.total_tokens <= 10).toBe(true);
    expect_eq(tail_res.truncated_count, 1 as usize);
    expect(std.mem.indexOf(u8, tail_res.text, "BEGIN_KEEP") != null).toBe(true);
    expect(std.mem.indexOf(u8, tail_res.text, "END_DROP") == null).toBe(true);

    let head_packer = PromptBudgetPacker.init(alloc, ModelEncoding.O200kBase)?;
    defer head_packer.deinit();
    head_packer.addSection(
        "head_sec",
        0,
        "BEGIN_DROP one two three four five six seven eight nine ten eleven twelve END_KEEP",
        TruncationMode.HeadTrim,
        3,
    )?;
    let head_res = head_packer.pack(alloc, 20, 10)?; // budget = 10
    defer head_res.deinit();
    expect(head_res.total_tokens <= 10).toBe(true);
    expect_eq(head_res.truncated_count, 1 as usize);
    expect(std.mem.indexOf(u8, head_res.text, "END_KEEP") != null).toBe(true);
    expect(std.mem.indexOf(u8, head_res.text, "BEGIN_DROP") == null).toBe(true);

    // Verify reserve_output_tokens >= max_context_tokens yields 0 tokens & all dropped
    let zero_res = packer.pack(alloc, 50, 100)?;
    defer zero_res.deinit();
    expect_eq(zero_res.total_tokens, 0 as usize);
    expect_eq(zero_res.included_count, 0 as usize);
    expect_eq(zero_res.dropped_count, 5 as usize);
});

test("4. @cap/tiktoken-lite — Strict UTF-8 boundary safety on multi-byte CJK & emoji truncation", () => {
    const alloc = std.heap.page_allocator;
    const multibyte_text = "🚀中文测试开始：人工智能大模型在边缘计算和分布式集群中的高效调度与内存管理🧠🔥日本語テストおよび한국어테스트終了🎉";

    // Sanity-check boundary helpers on every byte index of multibyte_text
    let pos: usize = 0;
    while (pos <= multibyte_text.len) {
        const fl = utf8FloorBoundary(multibyte_text, pos);
        const ce = utf8CeilBoundary(multibyte_text, pos);
        expect(fl <= pos).toBe(true);
        expect(ce >= pos).toBe(true);
        expect(std.unicode.utf8ValidateSlice(multibyte_text[0..fl])).toBe(true);
        expect(std.unicode.utf8ValidateSlice(multibyte_text[ce..multibyte_text.len])).toBe(true);
        pos += 1;
    }

    // Sweep budgets from 2..45 across TailTrim, HeadTrim, and MiddleOut
    const modes: [3]TruncationMode = [
        TruncationMode.TailTrim,
        TruncationMode.HeadTrim,
        TruncationMode.MiddleOut,
    ];

    let m_idx: usize = 0;
    while (m_idx < modes.len) {
        let packer = PromptBudgetPacker.init(alloc, ModelEncoding.Cl100kBase)?;
        defer packer.deinit();
        packer.addSection("cjk_emoji", 0, multibyte_text, modes[m_idx], 1)?;

        let budget: usize = 2;
        while (budget <= 45) {
            let res = packer.pack(alloc, budget + 10, 10)?;
            defer res.deinit();
            expect(res.total_tokens <= budget).toBe(true);
            expect(std.unicode.utf8ValidateSlice(res.text)).toBe(true);
            budget += 3;
        }
        m_idx += 1;
    }
});

test("5. @cap/tiktoken-lite — Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        // 5a. Automatic `~init()` RAII on scope exit (no explicit `defer deinit()`)
        let auto_packer = PromptBudgetPacker.init(alloc, ModelEncoding.O200kBase)?;
        auto_packer.addSection("sys", 0, "System prompt for RAII test.", TruncationMode.KeepFullOrDrop, 1)?;
        auto_packer.addSection("ctx", 10, "Context section with 中文字 and 🚀 emoji for MiddleOut truncation testing across a tight budget window.", TruncationMode.MiddleOut, 4)?;
        let auto_packed = auto_packer.pack(alloc, 40, 10)?;
        expect(auto_packed.total_tokens <= 30).toBe(true);
        expect(std.unicode.utf8ValidateSlice(auto_packed.text)).toBe(true);

        // 5b. Explicit `defer deinit()` + idempotent `~init()` at scope exit + clear() reuse
        let exp_packer = PromptBudgetPacker.initWithSeparator(alloc, ModelEncoding.DeepSeekApprox, "\n---\n")?;
        defer exp_packer.deinit();
        exp_packer.addSection("a", 1, "First section content", TruncationMode.TailTrim, 1)?;
        exp_packer.addSection("b", 2, "Second section content", TruncationMode.HeadTrim, 1)?;
        let p1 = exp_packer.pack(alloc, 50, 10)?;
        defer p1.deinit();
        expect_eq(p1.included_count, 2 as usize);

        exp_packer.clear();
        expect_eq(exp_packer.sectionCount(), 0 as usize);
        exp_packer.addSection("a", 0, "Re-added after clear", TruncationMode.KeepFullOrDrop, 1)?;

        // 5c. Error paths must leak zero bytes
        let invalid_id_err = false;
        exp_packer.addSection("", 0, "bad", TruncationMode.KeepFullOrDrop, 1) catch |e| {
            if (e == TiktokenError.InvalidSectionId) {
                invalid_id_err = true;
            }
        };
        expect(invalid_id_err).toBe(true);

        let dup_id_err = false;
        exp_packer.addSection("a", 5, "duplicate", TruncationMode.KeepFullOrDrop, 1) catch |e| {
            if (e == TiktokenError.DuplicateSectionId) {
                dup_id_err = true;
            }
        };
        expect(dup_id_err).toBe(true);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
