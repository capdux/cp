// End-to-end test suite for @cap/lsp-client — LSP 3.17 framing, document sync, and diagnostics engine.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    LspError,
    LspFrameCodec,
    LspFrameScanner,
    LspSeverity,
    LspDiagnostic,
    LspDiagnosticStore,
    encodeFrame,
    severityLabel,
    buildInitializeRequest,
    buildInitializedNotification,
    buildDidOpenNotification,
    buildDidChangeFullNotification,
    buildDidSaveNotification,
    buildDidCloseNotification,
    buildPositionRequest,
    buildShutdownRequest,
    buildExitNotification,
} from "@cap/lsp-client";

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

fn indexOfSubstr(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (needle.len > haystack.len) return null;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return i;
        }
        i += 1;
    }
    return null;
}

fn expectNextFrameError(scanner: *LspFrameScanner, alloc: std.mem.Allocator, expected: LspError): bool {
    const res = scanner.nextFrame(alloc) catch |e| {
        return e == expected;
    };
    if (res != null) {
        alloc.free(res ?? "");
    }
    return false;
}

test("1. @cap/lsp-client — LspFrameCodec & LspFrameScanner (byte-by-byte, split, multi-frame, DoS guard)", () => {
    const alloc = std.heap.page_allocator;

    // 1a. Standard encodeFrame + exact wire format
    const body1 = "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":null}";
    const wire1 = encodeFrame(alloc, body1)?;
    defer alloc.free(wire1);
    expect(std.mem.eql(u8, wire1, "Content-Length: 38\r\n\r\n{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":null}")).toBe(true);

    // 1b. Byte-by-byte streaming delivery
    let scanner = LspFrameScanner.init(alloc);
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

    // 1c. Multiple frames concatenated in a single chunk + case-insensitive Content-Length + Content-Type
    const body2 = "{\"jsonrpc\":\"2.0\",\"method\":\"initialized\",\"params\":{}}";
    const body3 = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"shutdown\",\"params\":null}";
    const wire2 = LspFrameCodec.encodeWithContentType(alloc, body2, "application/vscode-jsonrpc; charset=utf-8")?;
    defer alloc.free(wire2);
    const custom_wire3 = "content-length: 58\r\nX-Custom: ignore-me\r\nContent-Type: application/json\r\n\r\n" ++ body3;

    let combined: std.ArrayListUnmanaged(u8) = .empty;
    defer combined.deinit(alloc);
    combined.appendSlice(alloc, wire2) catch return error.OutOfMemory;
    combined.appendSlice(alloc, custom_wire3) catch return error.OutOfMemory;

    // Split right in the middle of the second frame's header
    const split_at = wire2.len + 12;
    scanner.feed(combined.items[0..split_at])?;

    const out2 = (scanner.nextFrame(alloc)?) ?? return error.TestUnexpectedResult;
    defer alloc.free(out2);
    expect(std.mem.eql(u8, out2, body2)).toBe(true);
    expect(std.mem.eql(u8, scanner.lastContentType(), "application/vscode-jsonrpc; charset=utf-8")).toBe(true);

    // Second frame not complete yet
    const not_yet = scanner.nextFrame(alloc)?;
    expect(not_yet == null).toBe(true);

    scanner.feed(combined.items[split_at..])?;
    const out3 = (scanner.nextFrame(alloc)?) ?? return error.TestUnexpectedResult;
    defer alloc.free(out3);
    expect(std.mem.eql(u8, out3, body3)).toBe(true);
    expect(std.mem.eql(u8, scanner.lastContentType(), "application/json")).toBe(true);
    expect_eq(scanner.pendingBytes(), 0 as usize);

    // 1d. Oversized frame DoS guard
    let guarded = LspFrameScanner.initWithLimit(alloc, 64);
    defer guarded.deinit();
    guarded.feed("Content-Length: 1048576\r\n\r\n{}")?;
    expect(expectNextFrameError(*guarded, alloc, LspError.FrameTooLarge)).toBe(true);

    // 1e. Missing Content-Length rejected cleanly
    let bad_hdr = LspFrameScanner.init(alloc);
    defer bad_hdr.deinit();
    bad_hdr.feed("Content-Type: application/json\r\n\r\n{}")?;
    expect(expectNextFrameError(*bad_hdr, alloc, LspError.MissingContentLength)).toBe(true);
});

test("2. @cap/lsp-client — LSP 3.17 lifecycle request & notification builders with JSON escaping", () => {
    const alloc = std.heap.page_allocator;

    // initialize
    const init_req = buildInitializeRequest(alloc, 1, 4242, "file:///workspace/app", "CapCode \"Agent\"\\v1")?;
    defer alloc.free(init_req);
    expect(containsSubstr(init_req, "\"jsonrpc\":\"2.0\"")).toBe(true);
    expect(containsSubstr(init_req, "\"id\":1")).toBe(true);
    expect(containsSubstr(init_req, "\"method\":\"initialize\"")).toBe(true);
    expect(containsSubstr(init_req, "\"processId\":4242")).toBe(true);
    expect(containsSubstr(init_req, "\"rootUri\":\"file:///workspace/app\"")).toBe(true);
    expect(containsSubstr(init_req, "\"name\":\"CapCode \\\"Agent\\\"\\\\v1\"")).toBe(true);

    // initialize with null processId and null rootUri
    const init_null = buildInitializeRequest(alloc, 2, null, null, "CapClaw")?;
    defer alloc.free(init_null);
    expect(containsSubstr(init_null, "\"processId\":null")).toBe(true);
    expect(containsSubstr(init_null, "\"rootUri\":null")).toBe(true);

    // initialized
    const initd = buildInitializedNotification(alloc)?;
    defer alloc.free(initd);
    expect(std.mem.eql(u8, initd, "{\"jsonrpc\":\"2.0\",\"method\":\"initialized\",\"params\":{}}")).toBe(true);

    // didOpen with newlines, quotes, tabs, backslashes
    const open_text = "pub fn greet(): void {\n\tprint(\"hi\\n\");\n}\n";
    const did_open = buildDidOpenNotification(alloc, "file:///workspace/src/main.cp", "cp", 1, open_text)?;
    defer alloc.free(did_open);
    expect(containsSubstr(did_open, "\"method\":\"textDocument/didOpen\"")).toBe(true);
    expect(containsSubstr(did_open, "\"languageId\":\"cp\"")).toBe(true);
    expect(containsSubstr(did_open, "\"version\":1")).toBe(true);
    expect(containsSubstr(did_open, "\\n\\tprint(\\\"hi\\\\n\\\");\\n")).toBe(true);

    // didChange (full)
    const did_change = buildDidChangeFullNotification(alloc, "file:///workspace/src/main.cp", 2, "const x = 42;")?;
    defer alloc.free(did_change);
    expect(containsSubstr(did_change, "\"method\":\"textDocument/didChange\"")).toBe(true);
    expect(containsSubstr(did_change, "\"version\":2")).toBe(true);
    expect(containsSubstr(did_change, "\"contentChanges\":[{\"text\":\"const x = 42;\"}]")).toBe(true);

    // didSave with text and without text
    const did_save_with = buildDidSaveNotification(alloc, "file:///workspace/src/main.cp", "const x = 42;")?;
    defer alloc.free(did_save_with);
    expect(containsSubstr(did_save_with, "\"method\":\"textDocument/didSave\"")).toBe(true);
    expect(containsSubstr(did_save_with, "\"text\":\"const x = 42;\"")).toBe(true);

    const did_save_no_text = buildDidSaveNotification(alloc, "file:///workspace/src/main.cp", null)?;
    defer alloc.free(did_save_no_text);
    expect(containsSubstr(did_save_no_text, "\"text\":")).toBe(false);

    // didClose
    const did_close = buildDidCloseNotification(alloc, "file:///workspace/src/main.cp")?;
    defer alloc.free(did_close);
    expect(containsSubstr(did_close, "\"method\":\"textDocument/didClose\"")).toBe(true);

    // position requests (definition, hover, references, completion)
    const def_req = buildPositionRequest(alloc, 7, "textDocument/definition", "file:///workspace/src/main.cp", 41, 9)?;
    defer alloc.free(def_req);
    expect(containsSubstr(def_req, "\"id\":7")).toBe(true);
    expect(containsSubstr(def_req, "\"method\":\"textDocument/definition\"")).toBe(true);
    expect(containsSubstr(def_req, "\"position\":{\"line\":41,\"character\":9}")).toBe(true);

    const hover_req = buildPositionRequest(alloc, 8, "textDocument/hover", "file:///workspace/src/main.cp", 10, 4)?;
    defer alloc.free(hover_req);
    expect(containsSubstr(hover_req, "\"method\":\"textDocument/hover\"")).toBe(true);

    // shutdown & exit
    const shutdown_req = buildShutdownRequest(alloc, 99)?;
    defer alloc.free(shutdown_req);
    expect(std.mem.eql(u8, shutdown_req, "{\"jsonrpc\":\"2.0\",\"id\":99,\"method\":\"shutdown\",\"params\":null}")).toBe(true);

    const exit_notif = buildExitNotification(alloc)?;
    defer alloc.free(exit_notif);
    expect(std.mem.eql(u8, exit_notif, "{\"jsonrpc\":\"2.0\",\"method\":\"exit\",\"params\":null}")).toBe(true);

    // Round-trip a built request through encodeFrame + LspFrameScanner
    const framed = encodeFrame(alloc, def_req)?;
    defer alloc.free(framed);
    let sc = LspFrameScanner.init(alloc);
    defer sc.deinit();
    sc.feed(framed)?;
    const unpacked = (sc.nextFrame(alloc)?) ?? return error.TestUnexpectedResult;
    defer alloc.free(unpacked);
    expect(std.mem.eql(u8, unpacked, def_req)).toBe(true);
});

test("3. @cap/lsp-client — LspDiagnosticStore ingest, stale replacement, counts, and clearUri", () => {
    const alloc = std.heap.page_allocator;
    let store = LspDiagnosticStore.init(alloc);
    defer store.deinit();

    const notif_a1 =
        "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{" ++
        "\"uri\":\"file:///src/foo.cp\"," ++
        "\"diagnostics\":[" ++
        "{\"range\":{\"start\":{\"line\":41,\"character\":9},\"end\":{\"line\":41,\"character\":18}},\"severity\":1,\"code\":\"E0105\",\"source\":\"cpc\",\"message\":\"undefined identifier \\\"bar\\\"\"}," ++
        "{\"range\":{\"start\":{\"line\":12,\"character\":4},\"end\":{\"line\":12,\"character\":10}},\"severity\":2,\"code\":2001,\"source\":\"cpc\",\"message\":\"unused variable 'tmp'\"}" ++
        "]}}";

    const notif_b1 =
        "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{" ++
        "\"uri\":\"file:///src/net.cp\"," ++
        "\"diagnostics\":[" ++
        "{\"range\":{\"start\":{\"line\":5,\"character\":0},\"end\":{\"line\":5,\"character\":12}},\"severity\":1,\"source\":\"cpc\",\"message\":\"type mismatch: expected i32\"}," ++
        "{\"range\":{\"start\":{\"line\":8,\"character\":2},\"end\":{\"line\":8,\"character\":6}},\"severity\":3,\"message\":\"consider using const\"}," ++
        "{\"range\":{\"start\":{\"line\":9,\"character\":0},\"end\":{\"line\":9,\"character\":4}},\"severity\":4,\"message\":\"inline hint\"}" ++
        "]}}";

    const n1 = store.ingestPublishDiagnostics(alloc, notif_a1)?;
    expect_eq(n1, 2 as usize);
    const n2 = store.ingestPublishDiagnostics(alloc, notif_b1)?;
    expect_eq(n2, 3 as usize);

    expect_eq(store.uriCount(), 2 as usize);
    expect_eq(store.totalCount(), 5 as usize);
    expect_eq(store.errorCount(), 2 as usize);
    expect_eq(store.warningCount(), 1 as usize);

    const foo_diags = store.getDiagnostics("file:///src/foo.cp");
    expect_eq(foo_diags.len, 2 as usize);
    expect_eq(foo_diags[0].line, 41 as u32);
    expect_eq(foo_diags[0].character, 9 as u32);
    expect_eq(foo_diags[0].end_line, 41 as u32);
    expect_eq(foo_diags[0].end_character, 18 as u32);
    expect(foo_diags[0].severity == LspSeverity.Error).toBe(true);
    expect(std.mem.eql(u8, foo_diags[0].code, "E0105")).toBe(true);
    expect(std.mem.eql(u8, foo_diags[0].source, "cpc")).toBe(true);
    expect(std.mem.eql(u8, foo_diags[0].message, "undefined identifier \"bar\"")).toBe(true);
    expect(std.mem.eql(u8, foo_diags[1].code, "2001")).toBe(true);

    // Re-publish for file:///src/foo.cp replaces stale diagnostics cleanly
    const notif_a2 =
        "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{" ++
        "\"uri\":\"file:///src/foo.cp\"," ++
        "\"diagnostics\":[" ++
        "{\"range\":{\"start\":{\"line\":41,\"character\":9},\"end\":{\"line\":41,\"character\":15}},\"severity\":2,\"code\":\"W001\",\"source\":\"cpc\",\"message\":\"shadowed binding\"}" ++
        "]}}";

    const n3 = store.ingestPublishDiagnostics(alloc, notif_a2)?;
    expect_eq(n3, 1 as usize);
    expect_eq(store.errorCount(), 1 as usize);
    expect_eq(store.warningCount(), 1 as usize);
    expect_eq(store.totalCount(), 4 as usize);

    // Re-publish empty list clears URI cleanly
    const notif_a3 =
        "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{" ++
        "\"uri\":\"file:///src/foo.cp\",\"diagnostics\":[]}}";
    const n4 = store.ingestPublishDiagnostics(alloc, notif_a3)?;
    expect_eq(n4, 0 as usize);
    expect_eq(store.uriCount(), 1 as usize);
    expect_eq(store.warningCount(), 0 as usize);
    expect_eq(store.errorCount(), 1 as usize);

    // clearUri removes remaining URI
    expect(store.clearUri("file:///src/net.cp")).toBe(true);
    expect(store.clearUri("file:///src/net.cp")).toBe(false);
    expect_eq(store.uriCount(), 0 as usize);
    expect_eq(store.totalCount(), 0 as usize);
});

test("4. @cap/lsp-client — formatDiagnosticsForLlm compact output, priority, URI filter & max_chars", () => {
    const alloc = std.heap.page_allocator;
    let store = LspDiagnosticStore.init(alloc);
    defer store.deinit();

    const notif =
        "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{" ++
        "\"uri\":\"file://src/foo.cp\"," ++
        "\"diagnostics\":[" ++
        "{\"range\":{\"start\":{\"line\":10,\"character\":2},\"end\":{\"line\":10,\"character\":6}},\"severity\":2,\"source\":\"cpc\",\"code\":\"W10\",\"message\":\"unused import\"}," ++
        "{\"range\":{\"start\":{\"line\":41,\"character\":9},\"end\":{\"line\":41,\"character\":15}},\"severity\":1,\"source\":\"cpc\",\"code\":\"E0105\",\"message\":\"missing semicolon\\nnear return\"}," ++
        "{\"range\":{\"start\":{\"line\":2,\"character\":0},\"end\":{\"line\":2,\"character\":5}},\"severity\":3,\"message\":\"info note\"}" ++
        "]}}";
    let _c1 = store.ingestPublishDiagnostics(alloc, notif)?;

    const notif_other =
        "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{" ++
        "\"uri\":\"file://src/other.cp\"," ++
        "\"diagnostics\":[" ++
        "{\"range\":{\"start\":{\"line\":0,\"character\":0},\"end\":{\"line\":0,\"character\":4}},\"severity\":1,\"message\":\"other file error\"}" ++
        "]}}";
    let _c2 = store.ingestPublishDiagnostics(alloc, notif_other)?;

    // Full formatted output: Errors appear before Warnings before Info; 1-based line:col; newlines collapsed
    const full = store.formatDiagnosticsForLlm(alloc, null, 20, 4096)?;
    defer alloc.free(full);

    expect(containsSubstr(full, "src/foo.cp:42:10 [ERROR] (cpc E0105) missing semicolon near return")).toBe(true);
    expect(containsSubstr(full, "src/other.cp:1:1 [ERROR] other file error")).toBe(true);
    expect(containsSubstr(full, "src/foo.cp:11:3 [WARN] (cpc W10) unused import")).toBe(true);
    expect(containsSubstr(full, "src/foo.cp:3:1 [INFO] info note")).toBe(true);

    const err_pos = indexOfSubstr(full, "[ERROR]") ?? return error.TestUnexpectedResult;
    const warn_pos = indexOfSubstr(full, "[WARN]") ?? return error.TestUnexpectedResult;
    const info_pos = indexOfSubstr(full, "[INFO]") ?? return error.TestUnexpectedResult;
    expect(err_pos < warn_pos).toBe(true);
    expect(warn_pos < info_pos).toBe(true);

    // URI filter isolates only src/foo.cp
    const filtered = store.formatDiagnosticsForLlm(alloc, "src/foo.cp", 20, 4096)?;
    defer alloc.free(filtered);
    expect(containsSubstr(filtered, "src/foo.cp:42:10")).toBe(true);
    expect(containsSubstr(filtered, "src/other.cp")).toBe(false);

    // max_items = 1 keeps only the top-priority error
    const top1 = store.formatDiagnosticsForLlm(alloc, "src/foo.cp", 1, 4096)?;
    defer alloc.free(top1);
    expect(containsSubstr(top1, "[ERROR]")).toBe(true);
    expect(containsSubstr(top1, "[WARN]")).toBe(false);

    // Strict max_chars truncation across tight budgets
    const budgets: [6]usize = [0, 5, 24, 48, 80, 120];
    let i: usize = 0;
    while (i < budgets.len) {
        const cap_limit = budgets[i];
        const compact = store.formatDiagnosticsForLlm(alloc, null, 20, cap_limit)?;
        defer alloc.free(compact);
        expect(compact.len <= cap_limit).toBe(true);
        if (cap_limit == 0) {
            expect_eq(compact.len, 0 as usize);
        }
        i += 1;
    }

    expect(std.mem.eql(u8, severityLabel(LspSeverity.Hint), "HINT")).toBe(true);
});

test("5. @cap/lsp-client — Zero-leak DebugAllocator RAII (~init & deinit) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Scope-exit automatic `~init()` on LspFrameScanner
        let auto_scanner = LspFrameScanner.init(alloc);
        const req = buildDidOpenNotification(alloc, "file:///raii.cp", "cp", 1, "fn main() {}")?;
        const framed = encodeFrame(alloc, req)?;
        alloc.free(req);
        auto_scanner.feed(framed)?;
        alloc.free(framed);
        const extracted = (auto_scanner.nextFrame(alloc)?) ?? return error.TestUnexpectedResult;
        alloc.free(extracted);

        // Explicit `deinit()` + automatic `~init()` idempotency on LspDiagnosticStore
        let store = LspDiagnosticStore.init(alloc);
        defer store.deinit();

        const p1 =
            "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{" ++
            "\"uri\":\"file:///raii.cp\",\"diagnostics\":[" ++
            "{\"range\":{\"start\":{\"line\":1,\"character\":2},\"end\":{\"line\":1,\"character\":8}},\"severity\":1,\"code\":\"E1\",\"source\":\"cpc\",\"message\":\"first error\"}," ++
            "{\"range\":{\"start\":{\"line\":3,\"character\":0},\"end\":{\"line\":3,\"character\":4}},\"severity\":2,\"code\":99,\"source\":\"cpc\",\"message\":\"first warning\"}" ++
            "]}}";
        const p2 =
            "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{" ++
            "\"uri\":\"file:///raii.cp\",\"diagnostics\":[" ++
            "{\"range\":{\"start\":{\"line\":4,\"character\":1},\"end\":{\"line\":4,\"character\":5}},\"severity\":1,\"code\":\"E2\",\"source\":\"cpc\",\"message\":\"replaced error\"}" ++
            "]}}";

        let _n1 = store.ingestPublishDiagnostics(alloc, p1)?;
        let _n2 = store.ingestPublishDiagnostics(alloc, p2)?;
        const llm_text = store.formatDiagnosticsForLlm(alloc, null, 10, 200)?;
        alloc.free(llm_text);

        // Also test scope-exit automatic `~init()` without explicit `deinit()` on a second store
        let auto_store = LspDiagnosticStore.init(alloc);
        let _n3 = auto_store.ingestPublishDiagnostics(alloc, p1)?;
        expect_eq(auto_store.errorCount(), 1 as usize);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
