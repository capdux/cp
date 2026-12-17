// End-to-end test suite for @cap/mcp-client — MCP 2024-11-05 / 2025-03-26
// JSON-RPC 2.0 client, transport framing, response parsers, and multi-server tool catalog.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    MCP_JSONRPC_VERSION,
    MCP_PROTOCOL_VERSION,
    McpError,
    McpStdioScanner,
    McpInitializeResult,
    McpToolDef,
    McpToolsListResult,
    McpToolCallResult,
    McpToolCatalog,
    encodeStdioFrame,
    parseSseJsonRpcEvent,
    parseSseJsonRpcEventAlloc,
    buildInitializeRequest,
    buildInitializedNotification,
    buildPingRequest,
    buildToolsListRequest,
    buildToolsCallRequest,
    buildResourcesListRequest,
    buildResourcesReadRequest,
    buildPromptsListRequest,
    buildPromptsGetRequest,
    parseInitializeResult,
    parseToolsListResult,
    parseToolsCallResult,
} from "@cap/mcp-client";

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn expectNextFrameError(scanner: *McpStdioScanner, alloc: std.mem.Allocator, expected: McpError): bool {
    const res = scanner.nextFrame(alloc) catch |e| {
        return e == expected;
    };
    if (res != null) {
        alloc.free(res ?? "");
    }
    return false;
}

test("1. @cap/mcp-client — McpStdioScanner (split, multi-frame, blank lines, DoS guard) + SSE parser", () => {
    const alloc = std.heap.page_allocator;
    expect(std.mem.eql(u8, MCP_JSONRPC_VERSION, "2.0")).toBe(true);
    expect(std.mem.eql(u8, MCP_PROTOCOL_VERSION, "2025-03-26")).toBe(true);

    // 1a. encodeStdioFrame appends '\n'
    const body1 = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"ping\",\"params\":{}}";
    const wire1 = encodeStdioFrame(alloc, body1)?;
    defer alloc.free(wire1);
    expect(std.mem.eql(u8, wire1, "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"ping\",\"params\":{}}\n")).toBe(true);

    // 1b. Split-chunk delivery (byte-by-byte)
    let scanner = McpStdioScanner.init(alloc);
    defer scanner.deinit();

    let i: usize = 0;
    while (i + 1 < wire1.len) {
        scanner.feed(wire1[i .. i + 1])?;
        const partial = scanner.nextFrame(alloc)?;
        expect(partial == null).toBe(true);
        i += 1;
    }
    scanner.feed(wire1[wire1.len - 1 .. wire1.len])?;
    const decoded1 = (scanner.nextFrame(alloc)?) ?? return error.TestUnexpectedResult;
    defer alloc.free(decoded1);
    expect(std.mem.eql(u8, decoded1, body1)).toBe(true);
    expect_eq(scanner.pendingBytes(), 0 as usize);

    // 1c. Multi-frame chunk with \r\n, blank lines, and trailing partial frame
    const body2 = "{\"jsonrpc\":\"2.0\",\"id\":2,\"result\":{}}";
    const body3 = "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\",\"params\":{}}";
    const chunk_a = "\n\r\n   \t\r\n" ++ body2 ++ "\r\n\n" ++ body3[0..25];
    const chunk_b = body3[25..] ++ "\n";

    scanner.feed(chunk_a)?;
    const decoded2 = (scanner.nextFrame(alloc)?) ?? return error.TestUnexpectedResult;
    defer alloc.free(decoded2);
    expect(std.mem.eql(u8, decoded2, body2)).toBe(true);

    const not_ready = scanner.nextFrame(alloc)?;
    expect(not_ready == null).toBe(true);
    expect(scanner.pendingBytes() > 0).toBe(true);

    scanner.feed(chunk_b)?;
    const decoded3 = (scanner.nextFrame(alloc)?) ?? return error.TestUnexpectedResult;
    defer alloc.free(decoded3);
    expect(std.mem.eql(u8, decoded3, body3)).toBe(true);
    expect_eq(scanner.pendingBytes(), 0 as usize);

    // 1d. Max-line DoS guard (both unterminated and terminated oversized lines)
    let guarded = McpStdioScanner.initWithLimit(alloc, 32);
    defer guarded.deinit();
    guarded.feed("{\"jsonrpc\":\"2.0\",\"id\":1,\"params\":\"0123456789abcdef\"}")?;
    expect(expectNextFrameError(&guarded, alloc, McpError.LineTooLong)).toBe(true);

    let guarded2 = McpStdioScanner.initWithLimit(alloc, 16);
    defer guarded2.deinit();
    guarded2.feed("0123456789abcdefX\n{\"ok\":true}\n")?;
    expect(expectNextFrameError(&guarded2, alloc, McpError.LineTooLong)).toBe(true);
    // Subsequent valid line after rejected oversized line still decodes cleanly
    const recovered = (guarded2.nextFrame(alloc)?) ?? return error.TestUnexpectedResult;
    defer alloc.free(recovered);
    expect(std.mem.eql(u8, recovered, "{\"ok\":true}")).toBe(true);

    // 1e. Streamable HTTP SSE event parser (zero-copy + multi-line alloc)
    const sse_block =
        ": keepalive comment\r\n" ++
        "event: message\r\n" ++
        "id: evt-42\r\n" ++
        "data: {\"jsonrpc\":\"2.0\",\"id\":7,\"result\":{\"tools\":[]}}\r\n\r\n";
    const sse_payload = parseSseJsonRpcEvent(sse_block) ?? return error.TestUnexpectedResult;
    expect(std.mem.eql(u8, sse_payload, "{\"jsonrpc\":\"2.0\",\"id\":7,\"result\":{\"tools\":[]}}")).toBe(true);

    // Comment-only SSE block returns null
    expect(parseSseJsonRpcEvent(": heartbeat\n\n") == null).toBe(true);

    // Multi-line data: concatenation via parseSseJsonRpcEventAlloc
    const sse_multi = "event: message\ndata: {\"a\":\ndata: 123}\n\n";
    const multi_payload = (parseSseJsonRpcEventAlloc(alloc, sse_multi)?) ?? return error.TestUnexpectedResult;
    defer alloc.free(multi_payload);
    expect(std.mem.eql(u8, multi_payload, "{\"a\":\n123}")).toBe(true);
});

test("2. @cap/mcp-client — All MCP JSON-RPC 2.0 request & notification builders", () => {
    const alloc = std.heap.page_allocator;

    // initialize
    const init_req = buildInitializeRequest(alloc, 1, "CapClaw", "1.2.0")?;
    defer alloc.free(init_req);
    expect(std.mem.eql(
        u8,
        init_req,
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-03-26\",\"capabilities\":{},\"clientInfo\":{\"name\":\"CapClaw\",\"version\":\"1.2.0\"}}}",
    )).toBe(true);

    // notifications/initialized
    const init_notif = buildInitializedNotification(alloc)?;
    defer alloc.free(init_notif);
    expect(std.mem.eql(
        u8,
        init_notif,
        "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\",\"params\":{}}",
    )).toBe(true);

    // ping
    const ping_req = buildPingRequest(alloc, 2)?;
    defer alloc.free(ping_req);
    expect(std.mem.eql(
        u8,
        ping_req,
        "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"ping\",\"params\":{}}",
    )).toBe(true);

    // tools/list without & with cursor
    const tl_no_cur = buildToolsListRequest(alloc, 3, null)?;
    defer alloc.free(tl_no_cur);
    expect(std.mem.eql(
        u8,
        tl_no_cur,
        "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/list\",\"params\":{}}",
    )).toBe(true);

    const tl_cur = buildToolsListRequest(alloc, 4, "page_2")?;
    defer alloc.free(tl_cur);
    expect(std.mem.eql(
        u8,
        tl_cur,
        "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/list\",\"params\":{\"cursor\":\"page_2\"}}",
    )).toBe(true);

    // tools/call with args & empty args
    const tc_req = buildToolsCallRequest(alloc, 5, "read_file", "{\"path\":\"src/main.cp\"}")?;
    defer alloc.free(tc_req);
    expect(std.mem.eql(
        u8,
        tc_req,
        "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"tools/call\",\"params\":{\"name\":\"read_file\",\"arguments\":{\"path\":\"src/main.cp\"}}}",
    )).toBe(true);

    const tc_empty = buildToolsCallRequest(alloc, 6, "list_cwd", "")?;
    defer alloc.free(tc_empty);
    expect(std.mem.eql(
        u8,
        tc_empty,
        "{\"jsonrpc\":\"2.0\",\"id\":6,\"method\":\"tools/call\",\"params\":{\"name\":\"list_cwd\",\"arguments\":{}}}",
    )).toBe(true);

    // resources/list & resources/read
    const rl_req = buildResourcesListRequest(alloc, 7, "res_next")?;
    defer alloc.free(rl_req);
    expect(std.mem.eql(
        u8,
        rl_req,
        "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"resources/list\",\"params\":{\"cursor\":\"res_next\"}}",
    )).toBe(true);

    const rr_req = buildResourcesReadRequest(alloc, 8, "file:///workspace/README.md")?;
    defer alloc.free(rr_req);
    expect(std.mem.eql(
        u8,
        rr_req,
        "{\"jsonrpc\":\"2.0\",\"id\":8,\"method\":\"resources/read\",\"params\":{\"uri\":\"file:///workspace/README.md\"}}",
    )).toBe(true);

    // prompts/list & prompts/get
    const pl_req = buildPromptsListRequest(alloc, 9, null)?;
    defer alloc.free(pl_req);
    expect(std.mem.eql(
        u8,
        pl_req,
        "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"prompts/list\",\"params\":{}}",
    )).toBe(true);

    const pg_req = buildPromptsGetRequest(alloc, 10, "code_review", "{\"lang\":\"cp\"}")?;
    defer alloc.free(pg_req);
    expect(std.mem.eql(
        u8,
        pg_req,
        "{\"jsonrpc\":\"2.0\",\"id\":10,\"method\":\"prompts/get\",\"params\":{\"name\":\"code_review\",\"arguments\":{\"lang\":\"cp\"}}}",
    )).toBe(true);

    const pg_no_args = buildPromptsGetRequest(alloc, 11, "summarize", null)?;
    defer alloc.free(pg_no_args);
    expect(std.mem.eql(
        u8,
        pg_no_args,
        "{\"jsonrpc\":\"2.0\",\"id\":11,\"method\":\"prompts/get\",\"params\":{\"name\":\"summarize\"}}",
    )).toBe(true);

    // Round-trip built request through encodeStdioFrame + McpStdioScanner
    const framed = encodeStdioFrame(alloc, tc_req)?;
    defer alloc.free(framed);
    let sc = McpStdioScanner.init(alloc);
    defer sc.deinit();
    sc.feed(framed)?;
    const unpacked = (sc.nextFrame(alloc)?) ?? return error.TestUnexpectedResult;
    defer alloc.free(unpacked);
    expect(std.mem.eql(u8, unpacked, tc_req)).toBe(true);
});

test("3. @cap/mcp-client — parseInitializeResult, parseToolsListResult (with nextCursor), and parseToolsCallResult", () => {
    const alloc = std.heap.page_allocator;

    // 3a. parseInitializeResult
    const init_resp =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{" ++
        "\"protocolVersion\":\"2025-03-26\"," ++
        "\"capabilities\":{\"tools\":{\"listChanged\":true},\"resources\":{},\"prompts\":null}," ++
        "\"serverInfo\":{\"name\":\"github-mcp\",\"version\":\"0.9.4\"}" ++
        "}}";
    let init_res = parseInitializeResult(alloc, init_resp)?;
    defer init_res.deinit();
    expect(std.mem.eql(u8, init_res.protocol_version, "2025-03-26")).toBe(true);
    expect(std.mem.eql(u8, init_res.server_name, "github-mcp")).toBe(true);
    expect(std.mem.eql(u8, init_res.server_version, "0.9.4")).toBe(true);
    expect(init_res.has_tools).toBe(true);
    expect(init_res.has_resources).toBe(true);
    expect(init_res.has_prompts).toBe(false);

    // 3b. parseToolsListResult with nextCursor and escaped description
    const tools_resp =
        "{\"jsonrpc\":\"2.0\",\"id\":2,\"result\":{" ++
        "\"tools\":[" ++
        "{\"name\":\"search_code\",\"description\":\"Search \\\"repositories\\\"\\nfast\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"query\":{\"type\":\"string\"}},\"required\":[\"query\"]}}," ++
        "{\"name\":\"ping_server\",\"description\":\"Health check\"}" ++
        "]," ++
        "\"nextCursor\":\"cursor_abc_123\"" ++
        "}}";
    let list_res = parseToolsListResult(alloc, tools_resp, "github")?;
    defer list_res.deinit();
    expect_eq(list_res.tools.items.len, 2 as usize);
    expect(std.mem.eql(u8, list_res.tools.items[0].name, "search_code")).toBe(true);
    expect(std.mem.eql(u8, list_res.tools.items[0].server_name, "github")).toBe(true);
    expect(std.mem.eql(u8, list_res.tools.items[0].description, "Search \"repositories\"\nfast")).toBe(true);
    expect(containsSubstr(list_res.tools.items[0].input_schema_json, "\"required\":[\"query\"]")).toBe(true);
    // Missing inputSchema defaults to empty object schema
    expect(std.mem.eql(u8, list_res.tools.items[1].input_schema_json, "{\"type\":\"object\",\"properties\":{}}")).toBe(true);
    expect(list_res.next_cursor != null).toBe(true);
    expect(std.mem.eql(u8, list_res.next_cursor ?? "", "cursor_abc_123")).toBe(true);

    // 3c. parseToolsCallResult — multi-item text concatenation + non-text item skipped
    const call_ok =
        "{\"jsonrpc\":\"2.0\",\"id\":3,\"result\":{" ++
        "\"isError\":false," ++
        "\"content\":[" ++
        "{\"type\":\"text\",\"text\":\"line 1\"}," ++
        "{\"type\":\"image\",\"data\":\"iVBORw0KGgo=\",\"mimeType\":\"image/png\"}," ++
        "{\"type\":\"text\",\"text\":\"line 2 \\\"quoted\\\"\"}" ++
        "]}}";
    let res_ok = parseToolsCallResult(alloc, call_ok)?;
    defer res_ok.deinit();
    expect(res_ok.is_error).toBe(false);
    expect(std.mem.eql(u8, res_ok.text_content, "line 1\nline 2 \"quoted\"")).toBe(true);
    expect(containsSubstr(res_ok.raw_json, "\"isError\":false")).toBe(true);

    // 3d. parseToolsCallResult — isError: true
    const call_err =
        "{\"jsonrpc\":\"2.0\",\"id\":4,\"result\":{" ++
        "\"isError\":true," ++
        "\"content\":[{\"type\":\"text\",\"text\":\"Permission denied: /etc/shadow\"}]" ++
        "}}";
    let res_err = parseToolsCallResult(alloc, call_err)?;
    defer res_err.deinit();
    expect(res_err.is_error).toBe(true);
    expect(std.mem.eql(u8, res_err.text_content, "Permission denied: /etc/shadow")).toBe(true);

    // 3e. JSON-RPC error envelope returns McpError.JsonRpcError
    let got_rpc_err = false;
    let _bad = parseToolsCallResult(alloc, "{\"jsonrpc\":\"2.0\",\"id\":5,\"error\":{\"code\":-32602,\"message\":\"bad params\"}}") catch |e| {
        if (e == McpError.JsonRpcError) {
            got_rpc_err = true;
        }
        McpToolCallResult { alloc: alloc, active: false }
    };
    expect(got_rpc_err).toBe(true);
});

test("4. @cap/mcp-client — McpToolCatalog multi-server registration, collision namespacing, lookup & OpenAI flat JSON", () => {
    const alloc = std.heap.page_allocator;
    let catalog = McpToolCatalog.init(alloc);
    defer catalog.deinit();

    const fs_tools_json =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"tools\":[" ++
        "{\"name\":\"read_file\",\"description\":\"Read a file from disk\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"}},\"required\":[\"path\"]}}," ++
        "{\"name\":\"search\",\"description\":\"Search local workspace\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"pattern\":{\"type\":\"string\"}}}}" ++
        "]}}";

    const gh_tools_json =
        "{\"jsonrpc\":\"2.0\",\"id\":2,\"result\":{\"tools\":[" ++
        "{\"name\":\"search\",\"description\":\"Search GitHub repos\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"q\":{\"type\":\"string\"}}}}," ++
        "{\"name\":\"create_issue\",\"description\":\"Open an issue\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"title\":{\"type\":\"string\"}}}}" ++
        "]}}";

    const n1 = catalog.ingestToolsListJson("fs", fs_tools_json)?;
    expect_eq(n1, 2 as usize);
    // Before collision, "search" is un-prefixed
    expect(catalog.lookup("search") != null).toBe(true);

    const n2 = catalog.ingestToolsListJson("github", gh_tools_json)?;
    expect_eq(n2, 2 as usize);
    expect_eq(catalog.count(), 4 as usize);

    // Non-colliding tools retain plain names
    const rf = catalog.lookup("read_file") ?? return error.TestUnexpectedResult;
    expect(std.mem.eql(u8, rf.server_name, "fs")).toBe(true);
    const ci = catalog.lookup("create_issue") ?? return error.TestUnexpectedResult;
    expect(std.mem.eql(u8, ci.server_name, "github")).toBe(true);

    // Colliding "search" tools are disambiguated as server__tool
    expect(catalog.lookup("search") == null).toBe(true);
    const fs_search = catalog.lookup("fs__search") ?? return error.TestUnexpectedResult;
    expect(std.mem.eql(u8, fs_search.server_name, "fs")).toBe(true);
    expect(std.mem.eql(u8, fs_search.original_name, "search")).toBe(true);
    const gh_search = catalog.lookup("github__search") ?? return error.TestUnexpectedResult;
    expect(std.mem.eql(u8, gh_search.server_name, "github")).toBe(true);
    expect(std.mem.eql(u8, gh_search.original_name, "search")).toBe(true);

    // lookupByServer resolves via original_name
    const by_srv = catalog.lookupByServer("github", "search") ?? return error.TestUnexpectedResult;
    expect(std.mem.eql(u8, by_srv.name, "github__search")).toBe(true);

    // Export OpenAI Responses API / cap:agent flat tools JSON array
    const flat_json = catalog.toOpenAiFlatToolsJson(alloc)?;
    defer alloc.free(flat_json);
    expect(flat_json.len > 2 && flat_json[0] == '[' && flat_json[flat_json.len - 1] == ']').toBe(true);
    expect(containsSubstr(flat_json, "{\"type\":\"function\",\"name\":\"read_file\",\"description\":\"Read a file from disk\",\"parameters\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"}},\"required\":[\"path\"]}}")).toBe(true);
    expect(containsSubstr(flat_json, "{\"type\":\"function\",\"name\":\"fs__search\",\"description\":\"Search local workspace\",\"parameters\":")).toBe(true);
    expect(containsSubstr(flat_json, "{\"type\":\"function\",\"name\":\"github__search\",\"description\":\"Search GitHub repos\",\"parameters\":")).toBe(true);
    expect(containsSubstr(flat_json, "{\"type\":\"function\",\"name\":\"create_issue\",\"description\":\"Open an issue\",\"parameters\":")).toBe(true);

    // removeServer cleans up only the targeted server's tools
    const removed = catalog.removeServer("github");
    expect_eq(removed, 2 as usize);
    expect_eq(catalog.count(), 2 as usize);
    expect(catalog.lookup("create_issue") == null).toBe(true);
    expect(catalog.lookup("read_file") != null).toBe(true);
});

test("5. @cap/mcp-client — Zero-leak DebugAllocator RAII (~init & deinit) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Scope-exit automatic `~init()` on McpStdioScanner (no explicit deinit)
        let auto_scanner = McpStdioScanner.init(alloc);
        const req = buildInitializeRequest(alloc, 1, "raii-client", "0.1.0")?;
        const framed = encodeStdioFrame(alloc, req)?;
        alloc.free(req);
        auto_scanner.feed(framed)?;
        alloc.free(framed);
        const extracted = (auto_scanner.nextFrame(alloc)?) ?? return error.TestUnexpectedResult;
        alloc.free(extracted);

        // Scope-exit automatic `~init()` on parseInitializeResult
        const init_json =
            "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"protocolVersion\":\"2025-03-26\",\"capabilities\":{\"tools\":{}},\"serverInfo\":{\"name\":\"srv\",\"version\":\"1.0\"}}}";
        let auto_init = parseInitializeResult(alloc, init_json)?;
        expect(auto_init.has_tools).toBe(true);

        // Explicit `deinit()` + automatic `~init()` idempotency on parseToolsCallResult
        const call_json =
            "{\"jsonrpc\":\"2.0\",\"id\":2,\"result\":{\"isError\":false,\"content\":[{\"type\":\"text\",\"text\":\"hello\"},{\"type\":\"text\",\"text\":\"world\"}]}}";
        let call_res = parseToolsCallResult(alloc, call_json)?;
        defer call_res.deinit();
        expect(std.mem.eql(u8, call_res.text_content, "hello\nworld")).toBe(true);

        // Explicit `deinit()` + automatic `~init()` idempotency on McpToolCatalog
        let catalog = McpToolCatalog.init(alloc);
        defer catalog.deinit();
        let _c1 = catalog.ingestToolsListJson(
            "s1",
            "{\"jsonrpc\":\"2.0\",\"id\":3,\"result\":{\"tools\":[{\"name\":\"ping\",\"description\":\"d1\"}],\"nextCursor\":\"c1\"}}",
        )?;
        let _c2 = catalog.ingestToolsListJson(
            "s2",
            "{\"jsonrpc\":\"2.0\",\"id\":4,\"result\":{\"tools\":[{\"name\":\"ping\",\"description\":\"d2\"}]}}",
        )?;
        // Update existing tool in place to verify old strings are freed without leak
        catalog.addTool("s1", "ping", "d1 updated", "{\"type\":\"object\"}")?;
        const exported = catalog.toOpenAiFlatToolsJson(alloc)?;
        alloc.free(exported);

        // Second catalog relying purely on scope-exit `~init()` without explicit `deinit()`
        let auto_catalog = McpToolCatalog.init(alloc);
        auto_catalog.addTool("s3", "echo", "Echo input", "{\"type\":\"object\"}")?;
        expect_eq(auto_catalog.count(), 1 as usize);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
