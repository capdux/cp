// End-to-end verification + 1,000-concurrent-Agent memory & Zstd compression benchmark for cap:agent
// Tests both Standalone Local mode (LocalSqliteSessionStore + ZstdWarmPool) and Capdux Actor Hosted mode (ExternalStoreHooks, 0B idle RAM).

const std = @import("std");
import { test } from "cap:test";
import { mkdir, remove, rmdir } from "cap:fs";
import {
    LlmProviderKind,
    LlmDeltaKind,
    LlmRequestConfig,
    parseGeminiSseData,
    buildProviderRequestJson,
    parseSseStreamBytes,
    ToolRegistry,
    toolReadFile,
    toolWriteFile,
    toolApplyPatch,
    toolGrepSearch,
    toolExecShell,
    ExternalStoreHooks,
    AgentRole,
    AgentRuntime,
    AgentProfile,
    AgentProfileError,
    parseAgentProfileJson,
    validateAgentProfile,
    mergeWorkspaceMarkdown,
} from "cap:agent";

// Mock Capdux Actor KV store for Mode B verification (0B idle RAM in AgentRuntime)
let g_capdux_put_count: usize = 0;
let g_capdux_get_count: usize = 0;
let g_capdux_last_blob: [4096]u8 = [0; 4096];
let g_capdux_last_len: usize = 0;

fn mockCapduxPut(userdata: usize, key: []const u8, blob: []const u8, raw_len: usize, updated_at: i64): bool {
    * = userdata;
    * = key;
    * = raw_len;
    * = updated_at;
    if (blob.len > g_capdux_last_blob.len) return false;
    @memcpy(g_capdux_last_blob[0..blob.len], blob);
    g_capdux_last_len = blob.len;
    g_capdux_put_count += 1;
    return true;
}

fn mockCapduxGet(userdata: usize, alloc: std.mem.Allocator, key: []const u8): ([]u8)? {
    * = userdata;
    * = key;
    g_capdux_get_count += 1;
    if (g_capdux_last_len == 0) return null;
    let out = alloc.alloc(u8, g_capdux_last_len) catch return null;
    @memcpy(out, g_capdux_last_blob[0..g_capdux_last_len]);
    return out;
}

fn mockCapduxDel(userdata: usize, key: []const u8): bool {
    * = userdata;
    * = key;
    g_capdux_last_len = 0;
    return true;
}

let g_delta_chunks: usize = 0;
fn onTestDelta(userdata: usize, delta_text: []const u8, is_tool_call: bool) {
    * = userdata;
    * = is_tool_call;
    if (delta_text.len > 0) {
        g_delta_chunks += 1;
    }
}

test("1. httpLlm: OpenAI & Anthropic SSE streaming delta parser + request builder", () => {
    let alloc = std.heap.page_allocator;
    let cfg = LlmRequestConfig{
        base_url: "https://api.deepseek.com/v1/chat/completions",
        api_key: "sk-test",
        model: "deepseek-chat",
        max_tokens: 1024,
        temperature_x100: 20,
        timeout_ms: 10000,
        provider: LlmProviderKind.DeepSeek,
    };
    let req_json = buildProviderRequestJson(alloc, cfg, "[{\"role\":\"user\",\"content\":\"hi\"}]", "") catch unreachable;
    defer alloc.free(req_json);
    std.debug.assert(std.mem.indexOf(u8, req_json, "\"stream\":true") != null);
    std.debug.assert(std.mem.indexOf(u8, req_json, "\"deepseek-chat\"") != null);

    let sse_payload =
        "data: {\"choices\":[{\"delta\":{\"content\":\"Hello \"}}]}\n\n" ++
        "data: {\"choices\":[{\"delta\":{\"content\":\"Capdux!\"}}]}\n\n" ++
        "data: {\"choices\":[],\"usage\":{\"prompt_tokens\":12,\"completion_tokens\":5}}\n\n" ++
        "data: [DONE]\n\n";
    let out_text: [256]u8 = [0; 256];
    let out_tools: [256]u8 = [0; 256];
    g_delta_chunks = 0;
    let res = parseSseStreamBytes(LlmProviderKind.OpenAiCompat, sse_payload, onTestDelta, 0, out_text[0..], out_tools[0..]) catch unreachable;
    std.debug.assert(std.mem.eql(u8, out_text[0..res.text_len], "Hello Capdux!"));
    std.debug.assert(g_delta_chunks == 2);
    std.debug.assert(res.prompt_tokens == 12);
    std.debug.assert(res.completion_tokens == 5);
});

test("2. builtinTools: writeFile -> applyPatch -> readFile -> grepSearch -> execShell + ToolRegistry", () => {
    let alloc = std.heap.page_allocator;
    let root = "/tmp/cp_agent_tools_e2e";
    mkdir(root);
    let fpath = "/tmp/cp_agent_tools_e2e/sample.cp";
    defer {
        remove(fpath);
        rmdir(root);
    }

    toolWriteFile(fpath, "pub fn answer(): i32 {\n    return 41;\n}\n") catch unreachable;
    toolApplyPatch(alloc, fpath, "return 41;", "return 42;") catch unreachable;

    let read_out = toolReadFile(alloc, fpath, 1, 10, 4096) catch unreachable;
    defer alloc.free(read_out);
    std.debug.assert(std.mem.indexOf(u8, read_out, "return 42;") != null);

    let grep_out = toolGrepSearch(alloc, root, "return 42", 20, 4096) catch unreachable;
    defer alloc.free(grep_out);
    std.debug.assert(std.mem.indexOf(u8, grep_out, "sample.cp") != null);

    let sh_res = toolExecShell(alloc, "echo cap-agent-ok", root, 5000, 4096) catch unreachable;
    defer alloc.free(sh_res.output);
    std.debug.assert(sh_res.exit_code == 0);
    std.debug.assert(std.mem.indexOf(u8, sh_res.output, "cap-agent-ok") != null);

    let reg = ToolRegistry.init();
    let disp_buf: [4096]u8 = [0; 4096];
    let n = reg.dispatch(alloc, "read_file", "{\"path\":\"/tmp/cp_agent_tools_e2e/sample.cp\",\"start_line\":1,\"end_line\":5}", disp_buf[0..]) catch unreachable;
    std.debug.assert(std.mem.indexOf(u8, disp_buf[0..n], "return 42;") != null);
});

test("3. Dual-Mode AgentRuntime: Mode A (Local SQLite + Zstd) & Mode B (Capdux Actor 0B idle RAM)", () => {
    let alloc = std.heap.page_allocator;
    const shared_prompt = "You are CapCode, an ultra-low-memory CP AI coding agent.";
    const shared_tools = "[{\"name\":\"read_file\"},{\"name\":\"apply_patch\"}]";

    // Mode A: Local standalone user (no Capdux needed)
    let rt_local = AgentRuntime.initLocalMemorySqlite(shared_prompt, shared_tools) catch unreachable;
    defer rt_local.deinit(alloc);
    {
        let sess = rt_local.createSession(alloc, "local-user-1", 1000) catch unreachable;
        sess.pushMessage(alloc, AgentRole.User, "Explain zero-copy CP slices in detail.", "", "") catch unreachable;
        sess.pushMessage(alloc, AgentRole.Assistant, "CP slices are fat pointers (ptr + len) enabling zero-copy views.", "", "") catch unreachable;
        let comp_bytes = rt_local.hibernate(alloc, "local-user-1", 2000) catch unreachable;
        std.debug.assert(comp_bytes > 0);
        std.debug.assert(rt_local.activeCount() == 0);
        std.debug.assert(rt_local.warmCount() == 1);

        let woken = rt_local.wake(alloc, "local-user-1") catch unreachable;
        std.debug.assert(woken.messageCount() == 2);
        std.debug.assert(std.mem.eql(u8, woken.messageSlice()[1].contentStr(), "CP slices are fat pointers (ptr + len) enabling zero-copy views."));
    }

    // Mode B: Capdux Hosted Actor (ExternalStoreHooks -> 0B warm RAM in AgentRuntime!)
    g_capdux_put_count = 0;
    g_capdux_get_count = 0;
    let hooks = ExternalStoreHooks{
        userdata: 0,
        putFn: mockCapduxPut,
        getFn: mockCapduxGet,
        delFn: mockCapduxDel,
    };
    let rt_capdux = AgentRuntime.initCapduxActor(hooks, shared_prompt, shared_tools) catch unreachable;
    defer rt_capdux.deinit(alloc);
    {
        let sess = rt_capdux.createSession(alloc, "tenant-42", 1000) catch unreachable;
        sess.pushMessage(alloc, AgentRole.User, "Run my daily cron summary.", "", "") catch unreachable;
        sess.pushMessage(alloc, AgentRole.Assistant, "Summary completed and archived to Capdux 3-node cluster.", "", "") catch unreachable;
        let comp_bytes = rt_capdux.hibernate(alloc, "tenant-42", 2000) catch unreachable;
        std.debug.assert(comp_bytes > 0);
        std.debug.assert(g_capdux_put_count == 1);
        std.debug.assert(rt_capdux.activeCount() == 0);
        std.debug.assert(rt_capdux.warmCount() == 0); // 0B idle RAM in AgentRuntime!

        let woken = rt_capdux.wake(alloc, "tenant-42") catch unreachable;
        std.debug.assert(g_capdux_get_count == 1);
        std.debug.assert(woken.messageCount() == 2);
        std.debug.assert(std.mem.eql(u8, woken.messageSlice()[0].contentStr(), "Run my daily cron summary."));
    }
});

test("4. 1,000-Concurrent-Agent Zstd Warm Pool Benchmark (compression ratio + RAM footprint)", () => {
    let alloc = std.heap.page_allocator;
    const shared_prompt = "Shared immutable system prompt for all 1,000 concurrent multi-tenant users (0B per-user duplication).";
    const shared_tools = "[{\"name\":\"read_file\"},{\"name\":\"write_file\"},{\"name\":\"apply_patch\"},{\"name\":\"grep_search\"}]";

    let rt = AgentRuntime.initInMemoryWarm(shared_prompt, shared_tools);
    defer rt.deinit(alloc);

    let total_compressed: usize = 0;
    let id_buf: [32]u8 = [0; 32];
    for (i of 0..1000) {
        let sid = std.fmt.bufPrint(id_buf[0..], "agent-user-{d}", .{i}) catch unreachable;
        let sess = rt.createSession(alloc, sid, @intCast(i)) catch unreachable;
        sess.pushMessage(alloc, AgentRole.User, "Please inspect src/router.cp and optimize HTTP/1.1 keep-alive parsing to eliminate heap allocations during header scanning.", "", "") catch unreachable;
        sess.pushMessage(alloc, AgentRole.Assistant, "I will read src/router.cp, inspect the header parser loop, and replace heap string splits with zero-copy slice scans.", "read_file", "call_1") catch unreachable;
        sess.pushMessage(alloc, AgentRole.Tool, "pub fn parseHeaders(buf: []const u8): HeaderView! { /* 4KB-style realistic code output repeated */ let pos: usize = 0; while (pos < buf.len) { pos += 1; } return HeaderView{}; }", "read_file", "call_1") catch unreachable;
        sess.pushMessage(alloc, AgentRole.Assistant, "Applied zero-copy slice scanner patch to src/router.cp. Verified all 24 HTTP/1.1 keep-alive unit tests pass with 0 heap allocations.", "", "") catch unreachable;
        let cbytes = rt.hibernate(alloc, sid, @intCast(1000 + i)) catch unreachable;
        total_compressed += cbytes;
    }

    std.debug.assert(rt.activeCount() == 0);
    std.debug.assert(rt.warmCount() == 1000);

    // Wake session #500 and verify exact lossless restoration
    let woken_500 = rt.wake(alloc, "agent-user-500") catch unreachable;
    std.debug.assert(woken_500.messageCount() == 4);
    std.debug.assert(std.mem.indexOf(u8, woken_500.messageSlice()[3].contentStr(), "zero-copy slice scanner") != null);

    let raw_total = rt.warm_pool.raw_bytes_total;
    let comp_total = rt.warm_pool.compressed_bytes_total;
    let ratio = rt.warm_pool.ratioPct();
    std.debug.print(
        "\n[BENCH 1,000 Agents] raw={d} KB -> Zstd warm={d} KB ({d}% of raw, avg {d} B/agent)\n",
        .{ raw_total / 1024, comp_total / 1024, ratio, total_compressed / 1000 }
    );
    // 1,000 warm Zstd-compressed agents must easily stay well under 2 MB (< 2 KB/agent)!
    std.debug.assert(total_compressed < 2 * 1024 * 1024);
});

test("5. httpLlm + llmStream: Google Gemini request builder & SSE text/functionCall/usageMetadata parser", () => {
    let alloc = std.heap.page_allocator;
    let cfg = LlmRequestConfig{
        base_url: "https://generativelanguage.googleapis.com/v1beta",
        api_key: "AIza-test-key",
        model: "gemini-2.5-pro",
        max_tokens: 2048,
        temperature_x100: 35,
        timeout_ms: 15000,
        provider: LlmProviderKind.Gemini,
    };
    let req_json = buildProviderRequestJson(
        alloc,
        cfg,
        "[{\"role\":\"user\",\"parts\":[{\"text\":\"hello\"}]}]",
        ""
    ) catch unreachable;
    defer alloc.free(req_json);
    std.debug.assert(std.mem.indexOf(u8, req_json, "\"contents\":[") != null);
    std.debug.assert(std.mem.indexOf(u8, req_json, "\"generationConfig\":{\"maxOutputTokens\":2048,\"temperature\":0.35}") != null);

    // Direct parseGeminiSseData check for functionCall
    let scratch: [512]u8 = [0; 512];
    const fc_chunk = "data: {\"candidates\":[{\"content\":{\"parts\":[{\"functionCall\":{\"name\":\"read_file\",\"args\":{\"path\":\"lib/agent/profiles.cp\"}}}]}}]}";
    const fc_ev = parseGeminiSseData(fc_chunk, scratch[0..]) orelse unreachable;
    std.debug.assert(fc_ev.kind == LlmDeltaKind.ToolCallStart);
    std.debug.assert(std.mem.eql(u8, fc_ev.tool_name, "read_file"));
    std.debug.assert(std.mem.indexOf(u8, fc_ev.text, "profiles.cp") != null);

    // Full Gemini SSE stream via parseSseStreamBytes
    const gemini_sse =
        "data: {\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"Hello \"}]}}]}\n\n" ++
        "data: {\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"Gemini!\"}]}}]}\n\n" ++
        "data: {\"candidates\":[{\"content\":{\"parts\":[{\"functionCall\":{\"name\":\"grep_search\",\"args\":{\"pattern\":\"AgentProfile\"}}}]}}]}\n\n" ++
        "data: {\"candidates\":[{\"finishReason\":\"STOP\"}],\"usageMetadata\":{\"promptTokenCount\":42,\"candidatesTokenCount\":19}}\n\n";
    let out_text: [256]u8 = [0; 256];
    let out_tools: [512]u8 = [0; 512];
    g_delta_chunks = 0;
    let res = parseSseStreamBytes(LlmProviderKind.Gemini, gemini_sse, onTestDelta, 0, out_text[0..], out_tools[0..]) catch unreachable;
    std.debug.assert(std.mem.eql(u8, out_text[0..res.text_len], "Hello Gemini!"));
    std.debug.assert(res.tool_call_count == 1);
    std.debug.assert(std.mem.indexOf(u8, out_tools[0..res.tool_calls_len], "\"name\":\"grep_search\"") != null);
    std.debug.assert(std.mem.indexOf(u8, out_tools[0..res.tool_calls_len], "AgentProfile") != null);
    std.debug.assert(res.prompt_tokens == 42);
    std.debug.assert(res.completion_tokens == 19);
    std.debug.assert(g_delta_chunks == 3);
});

test("6. profiles: AgentProfile JSON parsing, validation & workspace markdown merger", () => {
    let alloc = std.heap.page_allocator;
    const raw_json =
        "{" ++
        "\"id\":\"coder-pro\"," ++
        "\"name\":\"CP Systems Coder\"," ++
        "\"model\":\"gemini-2.5-pro\"," ++
        "\"provider\":\"gemini\"," ++
        "\"system_prompt\":\"Be concise.\\nPrefer zero-copy.\"," ++
        "\"max_tokens\":8192," ++
        "\"temperature_x100\":45," ++
        "\"egress_mode\":\"allowlist\"," ++
        "\"allowed_tools\":[\"read_file\",\"apply_patch\"]," ++
        "\"denied_tools\":[\"exec_shell\"]," ++
        "\"sandbox_enabled\":true" ++
        "}";

    let prof = parseAgentProfileJson(alloc, raw_json) catch unreachable;
    defer prof.deinit(alloc);

    std.debug.assert(std.mem.eql(u8, prof.id, "coder-pro"));
    std.debug.assert(std.mem.eql(u8, prof.name, "CP Systems Coder"));
    std.debug.assert(std.mem.eql(u8, prof.model, "gemini-2.5-pro"));
    std.debug.assert(std.mem.eql(u8, prof.provider, "gemini"));
    std.debug.assert(std.mem.indexOf(u8, prof.system_prompt, "Prefer zero-copy.") != null);
    std.debug.assert(prof.max_tokens == 8192);
    std.debug.assert(prof.temperature_x100 == 45);
    std.debug.assert(std.mem.eql(u8, prof.egress_mode, "allowlist"));
    std.debug.assert(prof.allowed_tools.len == 2);
    std.debug.assert(std.mem.eql(u8, prof.allowed_tools[0], "read_file"));
    std.debug.assert(std.mem.eql(u8, prof.allowed_tools[1], "apply_patch"));
    std.debug.assert(prof.denied_tools.len == 1);
    std.debug.assert(std.mem.eql(u8, prof.denied_tools[0], "exec_shell"));
    std.debug.assert(prof.sandbox_enabled);
    validateAgentProfile(prof) catch unreachable;

    // Validation rejection cases: empty id, empty model, out-of-range temperature/tokens
    const bad_id = AgentProfile{ id: "   ", model: "gemini-2.5-pro" };
    let saw_empty_id = false;
    validateAgentProfile(bad_id) catch |e| {
        if (e == AgentProfileError.EmptyId) saw_empty_id = true;
    };
    std.debug.assert(saw_empty_id);

    const bad_model = AgentProfile{ id: "a1", model: "" };
    let saw_empty_model = false;
    validateAgentProfile(bad_model) catch |e| {
        if (e == AgentProfileError.EmptyModel) saw_empty_model = true;
    };
    std.debug.assert(saw_empty_model);

    const bad_temp = AgentProfile{ id: "a1", model: "m1", temperature_x100: 250 };
    let saw_bad_temp = false;
    validateAgentProfile(bad_temp) catch |e| {
        if (e == AgentProfileError.InvalidTemperature) saw_bad_temp = true;
    };
    std.debug.assert(saw_bad_temp);

    const bad_tok = AgentProfile{ id: "a1", model: "m1", max_tokens: 0 };
    let saw_bad_tok = false;
    validateAgentProfile(bad_tok) catch |e| {
        if (e == AgentProfileError.InvalidMaxTokens) saw_bad_tok = true;
    };
    std.debug.assert(saw_bad_tok);

    // Float temperature support + defaults
    let float_prof = parseAgentProfileJson(alloc, "{\"id\":\"f1\",\"model\":\"m1\",\"temperature\":0.65}") catch unreachable;
    defer float_prof.deinit(alloc);
    std.debug.assert(float_prof.temperature_x100 == 65);
    std.debug.assert(std.mem.eql(u8, float_prof.egress_mode, "restricted"));
    validateAgentProfile(float_prof) catch unreachable;

    // Workspace markdown merger (skips empty sections cleanly)
    let merged = mergeWorkspaceMarkdown(
        alloc,
        "  You are calm and thorough.  ",
        "User prefers concise answers.",
        "   \n\t  ",
        "- read_file\n- apply_patch"
    ) catch unreachable;
    defer alloc.free(merged);

    const expected =
        "# SOUL\n\nYou are calm and thorough.\n\n---\n\n" ++
        "# USER\n\nUser prefers concise answers.\n\n---\n\n" ++
        "# SKILLS\n\n- read_file\n- apply_patch";
    std.debug.assert(std.mem.eql(u8, merged, expected));
});
