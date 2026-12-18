// Tests for vscode-languageserver-protocol (npm vscode-languageserver-protocol@3.18.7 pure-CP port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    MessageDirection,
    ParameterStructures,
    LSPErrorCodes,
    InitializeErrorCodes,
    RegistrationType,
    ProtocolRequestType,
    ProtocolNotificationType,
    CM,
    ProgressToken,
    listWriter,
    CancellationTokenSource,
    Is,
    encodeLspFrame,
    encodeLspRequest,
    encodeLspNotification,
    encodeLspResponse,
    encodeLspErrorResponse,
    decodeLspFrame,
    Position,
    Range,
    Location,
    TextEdit,
    MarkupContent,
    MarkupKind,
    Diagnostic,
    DiagnosticSeverity,
    CompletionItem,
    CompletionItemKind,
    Hover,
    TextDocumentFilter,
    GlobPattern,
    ServerCapabilities,
    InitializeResult,
    ServerInfo,
    TextDocumentSyncKind,
    PositionEncodingKind,
    InitializeRequest,
    ShutdownRequest,
    DidOpenTextDocumentNotification,
    PublishDiagnosticsParams,
    PublishDiagnosticsNotification,
    CompletionRequest,
    HoverRequest,
    DefinitionRequest,
    WorkDoneProgress,
    WorkDoneProgressBegin,
    WorkDoneProgressReport,
    WorkDoneProgressEnd,
    SemanticTokensRequest,
    SemanticTokensRegistrationType,
    InlayHintRequest,
    InlayHintKind,
    InlayHint,
    DocumentDiagnosticRequest,
    NotebookCellKind,
    ExecutionSummary,
    NotebookCell,
    InlineCompletionRequest,
    TextDocumentContentRequest,
    lookupLspMethod,
    ALL_LSP_METHODS,
} from "../../packages/vscode-languageserver-protocol/src/index.cp";

test("LSP MessageDirection, ErrorCodes, ProgressToken & Cancellation", () => {
    expect(std.mem.eql(u8, MessageDirection.clientToServer.asStr(), "clientToServer"));
    expect(std.mem.eql(u8, MessageDirection.serverToClient.asStr(), "serverToClient"));
    expect(MessageDirection.fromStr("both").? == MessageDirection.both);
    expect(MessageDirection.fromStr("invalid") == null);

    expect(LSPErrorCodes.isLspReserved(LSPErrorCodes.RequestCancelled));
    expect(LSPErrorCodes.isLspReserved(LSPErrorCodes.ContentModified));
    expect(LSPErrorCodes.isJsonRpcReserved(LSPErrorCodes.ServerNotInitialized));
    expect(InitializeErrorCodes.unknownProtocolVersion == 1);

    const cm = CM.create("textDocument.hover", "hoverProvider");
    expect(std.mem.eql(u8, cm.client, "textDocument.hover"));
    expect(std.mem.eql(u8, cm.server, "hoverProvider"));

    const t1 = ProgressToken.fromInt(42);
    const t2 = ProgressToken.fromInt(42);
    const t3 = ProgressToken.fromStr("tok-1");
    expect(t1.eql(t2));
    expect(!t1.eql(t3));

    let cts = CancellationTokenSource.init();
    expect(!cts.isCancelled());
    cts.cancel();
    expect(cts.isCancelled());
    cts.dispose();

    expect(Is.isValidUri("file:///workspace/main.cp"));
    expect(!Is.isValidUri("no-scheme"));
    expect(Is.isWhitespace("  \t\r\n "));
});

test("LSP Content-Length wire framing encode & decode", () => {
    const alloc = std.testing.allocator;
    const req_frame = try encodeLspRequest(alloc, 1, InitializeRequest.method, "{\"processId\":123}");
    defer alloc.free(req_frame);
    const dec_req = try decodeLspFrame(req_frame);
    expect(dec_req.consumed == req_frame.len);
    expect(std.mem.indexOf(u8, dec_req.payload, "\"method\":\"initialize\"") != null);
    expect(std.mem.indexOf(u8, dec_req.payload, "\"id\":1") != null);

    const notif_frame = try encodeLspNotification(alloc, DidOpenTextDocumentNotification.method, "{}");
    defer alloc.free(notif_frame);
    const dec_notif = try decodeLspFrame(notif_frame);
    expect(std.mem.indexOf(u8, dec_notif.payload, "textDocument/didOpen") != null);

    const resp_frame = try encodeLspResponse(alloc, 1, "{\"capabilities\":{}}");
    defer alloc.free(resp_frame);
    const dec_resp = try decodeLspFrame(resp_frame);
    expect(std.mem.indexOf(u8, dec_resp.payload, "\"result\":") != null);

    const err_frame = try encodeLspErrorResponse(alloc, 2, LSPErrorCodes.RequestCancelled, "cancelled");
    defer alloc.free(err_frame);
    const dec_err = try decodeLspFrame(err_frame);
    expect(std.mem.indexOf(u8, dec_err.payload, "-32800") != null);
});

test("LSP core geometry, diagnostics, hover, completion & capabilities JSON", () => {
    const alloc = std.testing.allocator;
    const p1 = Position.create(1, 5);
    const p2 = Position.create(1, 12);
    const r = Range.fromPositions(p1, p2);
    expect(!r.isEmpty());
    expect(r.contains(Position.create(1, 8)));
    expect(!r.contains(Position.create(2, 0)));

    const edit = TextEdit { .range = r, .newText = "hello" };
    expect(std.mem.eql(u8, edit.newText, "hello"));

    const filt = TextDocumentFilter{ .language = "cp", .scheme = "file" };
    expect(filt.isValid());
    expect(filt.matches("cp", "file:///a.cp"));
    expect(!filt.matches("rust", "file:///a.rs"));

    const diag = Diagnostic.create(r, "unused var", DiagnosticSeverity.Warning, "W001", "cpc");
    const diags: [1]Diagnostic = [diag];
    const pub_params = PublishDiagnosticsParams{
        .uri = "file:///a.cp",
        .version = 3,
        .diagnostics = &diags,
    };
    let buf = std.ArrayList(u8).empty;
    defer buf.deinit(alloc);
    try pub_params.writeJson(listWriter(&buf, alloc));
    expect(std.mem.indexOf(u8, buf.items, "\"severity\":2") != null);
    expect(std.mem.indexOf(u8, buf.items, "\"unused var\"") != null);

    const init_res = InitializeResult{
        .capabilities = ServerCapabilities{
            .positionEncoding = PositionEncodingKind.UTF8,
            .textDocumentSync = TextDocumentSyncKind.Incremental,
            .hoverProvider = true,
            .completionProvider = true,
            .inlayHintProvider = true,
        },
        .serverInfo = ServerInfo{ .name = "cp-lsp", .version = "1.0.0" },
    };
    buf.clearRetainingCapacity();
    try init_res.writeJson(listWriter(&buf, alloc));
    expect(std.mem.indexOf(u8, buf.items, "\"cp-lsp\"") != null);
    expect(std.mem.indexOf(u8, buf.items, "\"hoverProvider\":true") != null);
});

test("LSP 3.18 extended protocol requests, notebook & method registry", () => {
    const alloc = std.testing.allocator;
    expect(std.mem.eql(u8, CompletionRequest.method, "textDocument/completion"));
    expect(std.mem.eql(u8, HoverRequest.method, "textDocument/hover"));
    expect(std.mem.eql(u8, DefinitionRequest.method, "textDocument/definition"));
    expect(std.mem.eql(u8, SemanticTokensRequest.method, "textDocument/semanticTokens/full"));
    expect(std.mem.eql(u8, SemanticTokensRegistrationType.method, "textDocument/semanticTokens"));
    expect(std.mem.eql(u8, InlayHintRequest.method, "textDocument/inlayHint"));
    expect(std.mem.eql(u8, DocumentDiagnosticRequest.method, "textDocument/diagnostic"));
    expect(std.mem.eql(u8, InlineCompletionRequest.method, "textDocument/inlineCompletion"));
    expect(std.mem.eql(u8, TextDocumentContentRequest.method, "workspace/textDocumentContent"));

    expect(WorkDoneProgress.isBegin("begin"));
    expect(WorkDoneProgress.isReport("report"));
    expect(WorkDoneProgress.isEnd("end"));

    const begin = WorkDoneProgressBegin{ .title = "Indexing", .cancellable = true, .percentage = 0 };
    let buf = std.ArrayList(u8).empty;
    defer buf.deinit(alloc);
    try begin.writeJson(listWriter(&buf, alloc));
    expect(std.mem.indexOf(u8, buf.items, "\"Indexing\"") != null);

    expect(NotebookCellKind.is(NotebookCellKind.Code));
    expect(!NotebookCellKind.is(99));
    const c1 = NotebookCell.create(NotebookCellKind.Code, "file:///nb.ipynb#c1");
    const c2 = NotebookCell.create(NotebookCellKind.Code, "file:///nb.ipynb#c1");
    expect(NotebookCell.equals(c1, c2));

    expect(ALL_LSP_METHODS.len >= 90);
    const m = lookupLspMethod("textDocument/hover");
    expect(m != null);
    expect(m.?.is_request);
    expect(m.?.direction == MessageDirection.clientToServer);
    expect(lookupLspMethod("unknown/method") == null);
});
