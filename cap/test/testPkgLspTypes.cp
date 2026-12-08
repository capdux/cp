// cap/test/testPkgLspTypes.cp — Comprehensive unit tests for pure-CP `lsp-types@0.97.0` package

const std = @import("std");
import { test, expect } from "cap:test";
import { JSON, JsonValue } from "cap:json";
import {
    // URI & Error Codes
    Uri,
    PARSE_ERROR,
    SERVER_NOT_INITIALIZED,
    REQUEST_CANCELLED,
    CONTENT_MODIFIED,
    REQUEST_FAILED,
    errorCodeName,
    isServerErrorCode,
    isLspReservedErrorCode,
    // JSON helpers & JSON-RPC 2.0 framing
    jsonStr,
    jsonInt,
    stringifyLspJson,
    parseLspJson,
    JsonRpcId,
    JsonRpcError,
    JsonRpcRequest,
    JsonRpcNotification,
    JsonRpcResponse,
    encodeLspFrame,
    decodeLspFrame,
    // Core primitives
    NumberOrString,
    CancelParams,
    Position,
    Range,
    Location,
    LocationLink,
    PositionEncodingKind,
    DiagnosticSeverity,
    DiagnosticTag,
    CodeDescription,
    DiagnosticRelatedInformation,
    Diagnostic,
    Command,
    TextEdit,
    AnnotatedTextEdit,
    TextEditOrAnnotated,
    ChangeAnnotation,
    TextDocumentIdentifier,
    TextDocumentItem,
    VersionedTextDocumentIdentifier,
    OptionalVersionedTextDocumentIdentifier,
    TextDocumentPositionParams,
    TextDocumentEdit,
    CreateFile,
    RenameFile,
    DeleteFile,
    ResourceOp,
    DocumentChangeOperation,
    DocumentChanges,
    WorkspaceEditChangeEntry,
    WorkspaceEdit,
    MarkupKind,
    MarkupContent,
    Documentation,
    MarkedString,
    SymbolKind,
    SymbolTag,
    utf8OffsetToUtf16,
    utf16OffsetToUtf8,
    // Trace, Progress, Window, Workspace Folders, File Ops
    TraceValue,
    SetTraceParams,
    LogTraceParams,
    ProgressParams,
    WorkDoneProgress,
    WorkDoneProgressBegin,
    WorkDoneProgressReport,
    WorkDoneProgressEnd,
    MessageType,
    LogMessageParams,
    ShowMessageParams,
    ShowDocumentParams,
    ShowDocumentResult,
    WorkspaceFolder,
    WorkspaceFoldersChangeEvent,
    FileOperationPatternKind,
    FileCreate,
    CreateFilesParams,
    FileRename,
    RenameFilesParams,
    // Text Sync
    TextDocumentSyncKind,
    DidOpenTextDocumentParams,
    TextDocumentContentChangeEvent,
    DidChangeTextDocumentParams,
    TextDocumentSaveReason,
    PublishDiagnosticsParams,
    // Completion, Hover, SignatureHelp, Highlight, Symbols
    InsertTextFormat,
    CompletionItemKind,
    InsertTextMode,
    CompletionTriggerKind,
    InsertReplaceEdit,
    CompletionItem,
    CompletionItemLabelDetails,
    CompletionList,
    Hover,
    HoverContents,
    SignatureHelpTriggerKind,
    ParameterLabel,
    ParameterInformation,
    SignatureInformation,
    SignatureHelp,
    DocumentHighlightKind,
    DocumentHighlight,
    DocumentSymbol,
    SymbolInformation,
    WorkspaceLocation,
    WorkspaceSymbol,
    // Code Action, Code Lens, Document Link, Color, Formatting, Rename
    CodeActionKind,
    CodeActionTriggerKind,
    CodeActionDisabled,
    CodeAction,
    CodeActionOrCommand,
    CodeLens,
    DocumentLink,
    Color,
    ColorInformation,
    ColorPresentation,
    FormattingProperty,
    FormattingPropertyEntry,
    FormattingOptions,
    PrepareSupportDefaultBehavior,
    PrepareRenameResponse,
    RangeWithPlaceholder,
    // Folding, Selection, Hierarchies, Semantic Tokens, Hints, Inline, Moniker
    FoldingRangeKind,
    FoldingRange,
    SelectionRange,
    CallHierarchyItem,
    CallHierarchyIncomingCall,
    TypeHierarchyItem,
    SemanticTokenType,
    SemanticTokenModifier,
    SemanticTokensLegend,
    SemanticToken,
    AbsoluteSemanticToken,
    encodeSemanticTokensFlat,
    decodeSemanticTokensFlat,
    deltaEncodeSemanticTokens,
    deltaDecodeSemanticTokens,
    SemanticTokens,
    InlayHintKind,
    InlayHint,
    InlayHintLabelPart,
    InlineValue,
    InlineValueText,
    InlineValueVariableLookup,
    InlineCompletionTriggerKind,
    InlineCompletionItem,
    LinkedEditingRanges,
    UniquenessLevel,
    MonikerKind,
    Moniker,
    ReferenceContext,
    // Pull Diagnostics, Notebooks, Capabilities
    FullDocumentDiagnosticReport,
    UnchangedDocumentDiagnosticReport,
    DiagnosticServerCancellationData,
    PreviousResultId,
    NotebookCellKind,
    ExecutionSummary,
    NotebookCell,
    NotebookDocument,
    VersionedNotebookDocumentIdentifier,
    ClientInfo,
    ServerInfo,
    InitializeParams,
    InitializeResult,
    ServerCapabilities,
    ResourceOperationKind,
    FailureHandlingKind,
    FileChangeType,
    FileEvent,
    WatchKind,
    GotoDefinitionResponse,
    ApplyWorkspaceEditResponse,
    // LSIF
    LsifMetaData,
    LsifToolInfo,
    LsifDocument,
    LsifVertex,
    LsifEdge,
    LsifEdgeData,
    LsifDefinitionTag,
    // Requests & Notifications
    MessageDirection,
    RequestKind,
    METHOD_INITIALIZE,
    METHOD_HOVER,
    METHOD_COMPLETION,
    METHOD_SEMANTIC_TOKENS_FULL,
    ALL_REQUESTS,
    lookupRequest,
    NotificationKind,
    NOTIF_DID_OPEN_TEXT_DOCUMENT,
    NOTIF_PUBLISH_DIAGNOSTICS,
    NOTIF_PROGRESS,
    ALL_NOTIFICATIONS,
    lookupNotification,
} from "lsp-types";

test("lsp-types: Uri parsing, components, ordering, and file path round-trip", () => {
    const alloc = std.heap.page_allocator;
    const u = try Uri.parse("https://example.com:8080/src/main.cp?line=10#top");
    expect(std.mem.eql(u8, u.scheme(), "https")).toBe(true);
    expect(std.mem.eql(u8, u.authority().?, "example.com:8080")).toBe(true);
    expect(std.mem.eql(u8, u.path(), "/src/main.cp")).toBe(true);
    expect(std.mem.eql(u8, u.query().?, "line=10")).toBe(true);
    expect(std.mem.eql(u8, u.fragment().?, "top")).toBe(true);

    const file_uri = try Uri.fromFilePath(alloc, "/data/dev/my project/hello.cp");
    expect(std.mem.eql(u8, file_uri.asStr(), "file:///data/dev/my%20project/hello.cp")).toBe(true);
    const decoded = try file_uri.toFilePath(alloc);
    expect(std.mem.eql(u8, decoded, "/data/dev/my project/hello.cp")).toBe(true);

    const u2 = try Uri.parse("file:///a.cp");
    const u3 = try Uri.parse("file:///b.cp");
    expect(u2.cmp(u3) == .lt).toBe(true);
    expect(u2.eql(u2)).toBe(true);
    expect(Uri.validate("not a valid uri")).toBe(false);
    expect(Uri.validate("file:///ok.cp")).toBe(true);
});

test("lsp-types: error codes and classification helpers", () => {
    expect(PARSE_ERROR).toBe(-32700);
    expect(SERVER_NOT_INITIALIZED).toBe(-32002);
    expect(REQUEST_CANCELLED).toBe(-32800);
    expect(CONTENT_MODIFIED).toBe(-32801);
    expect(REQUEST_FAILED).toBe(-32803);
    expect(std.mem.eql(u8, errorCodeName(SERVER_NOT_INITIALIZED), "ServerNotInitialized")).toBe(true);
    expect(std.mem.eql(u8, errorCodeName(REQUEST_CANCELLED), "RequestCancelled")).toBe(true);
    expect(isServerErrorCode(SERVER_NOT_INITIALIZED)).toBe(true);
    expect(isServerErrorCode(REQUEST_CANCELLED)).toBe(false);
    expect(isLspReservedErrorCode(REQUEST_CANCELLED)).toBe(true);
    expect(isLspReservedErrorCode(PARSE_ERROR)).toBe(false);
});

test("lsp-types: JSON-RPC 2.0 envelopes and Content-Length base protocol framing", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const req = RequestKind.HoverRequest.buildRequest(
        JsonRpcId{ Number: 42 },
        jsonStr("dummy"),
    );
    const req_json = try req.toJson(alloc);
    const req_bytes = try stringifyLspJson(alloc, req_json);

    const framed = try encodeLspFrame(alloc, req_bytes);
    const decoded = try decodeLspFrame(framed);
    expect(decoded.consumed).toBe(framed.len);
    expect(std.mem.eql(u8, decoded.body, req_bytes)).toBe(true);

    const parsed_val = try parseLspJson(alloc, decoded.body);
    const parsed_req = try JsonRpcRequest.fromJson(parsed_val);
    expect(parsed_req.id.eql(JsonRpcId{ Number: 42 })).toBe(true);
    expect(std.mem.eql(u8, parsed_req.method, METHOD_HOVER)).toBe(true);

    const err_resp = JsonRpcResponse{
        id: JsonRpcId{ String: "req-1" },
        err_obj: JsonRpcError{
            code: REQUEST_CANCELLED,
            message: "Request was cancelled",
        },
    };
    expect(err_resp.isError()).toBe(true);
    const resp_bytes = try stringifyLspJson(alloc, try err_resp.toJson(alloc));
    const parsed_resp = try JsonRpcResponse.fromJson(try parseLspJson(alloc, resp_bytes));
    expect(parsed_resp.isError()).toBe(true);
    expect(parsed_resp.err_obj.?.code).toBe(REQUEST_CANCELLED);
});

test("lsp-types: Position, Range, Location, UTF-16 offset conversion, and JSON round-trip", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const p1 = Position.new(3, 5);
    const p2 = Position.new(3, 12);
    const p3 = Position.new(4, 0);
    expect(p1.isBefore(p2)).toBe(true);
    expect(p3.isAfter(p2)).toBe(true);

    const r1 = Range.new(p1, p2);
    expect(r1.isSingleLine()).toBe(true);
    expect(r1.isEmpty()).toBe(false);
    expect(r1.contains(Position.new(3, 8))).toBe(true);
    expect(r1.contains(p3)).toBe(false);

    const r2 = Range.new(Position.new(3, 10), p3);
    expect(r1.overlaps(r2)).toBe(true);

    // UTF-8 <-> UTF-16 conversion with 4-byte emoji (surrogate pair = 2 UTF-16 units)
    const line = "a😀b";
    expect(utf8OffsetToUtf16(line, 1)).toBe(1);
    expect(utf8OffsetToUtf16(line, 5)).toBe(3);
    expect(utf8OffsetToUtf16(line, 6)).toBe(4);
    expect(utf16OffsetToUtf8(line, 3)).toBe(5);
    expect(utf16OffsetToUtf8(line, 4)).toBe(6);

    const loc = Location.new(try Uri.parse("file:///test.cp"), r1);
    const loc_str = try stringifyLspJson(alloc, try loc.toJson(alloc));
    const loc_rt = try Location.fromJson(try parseLspJson(alloc, loc_str));
    expect(loc_rt.eql(loc)).toBe(true);

    expect(PositionEncodingKind.UTF16.eql(PositionEncodingKind.new("utf-16"))).toBe(true);
});

test("lsp-types: Diagnostic, PublishDiagnostics, TextEdit & WorkspaceEdit JSON serialization", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const uri = try Uri.parse("file:///app.cp");
    const diag = Diagnostic.newWithCodeNumber(
        Range.new(Position.new(10, 0), Position.new(10, 8)),
        DiagnosticSeverity.ERROR,
        105,
        "cpc",
        "unexpected token",
    );
    const diags: [1]Diagnostic = .{ diag };
    const pub_params = PublishDiagnosticsParams.new(uri, &diags, 7);
    const json_str = try stringifyLspJson(alloc, try pub_params.toJson(alloc));
    const rt = try PublishDiagnosticsParams.fromJson(alloc, try parseLspJson(alloc, json_str));
    expect(rt.uri.eql(uri)).toBe(true);
    expect(rt.version.?).toBe(7);
    expect(rt.diagnostics.len).toBe(1);
    expect(rt.diagnostics[0].severity.?.eql(DiagnosticSeverity.ERROR)).toBe(true);
    expect(std.mem.eql(u8, rt.diagnostics[0].message, "unexpected token")).toBe(true);

    const edit = TextEdit.new(Range.new(Position.new(0, 0), Position.new(0, 3)), "pub");
    const edits: [1]TextEdit = .{ edit };
    const entries: [1]WorkspaceEditChangeEntry = .{
        WorkspaceEditChangeEntry{ uri: uri, edits: &edits },
    };
    const ws_edit = WorkspaceEdit.new(&entries);
    const ws_str = try stringifyLspJson(alloc, try ws_edit.toJson(alloc));
    expect(std.mem.indexOf(u8, ws_str, "\"changes\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, ws_str, "\"newText\":\"pub\"") != null).toBe(true);
});

test("lsp-types: Completion, Hover, SignatureHelp, Symbols, CodeAction & Formatting", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let item = CompletionItem.newSimple("println", "fn(msg: []const u8)");
    item.kind = CompletionItemKind.FUNCTION;
    item.insert_text_format = InsertTextFormat.SNIPPET;
    item.label_details = CompletionItemLabelDetails{ detail: "(msg)", description: "cap:io" };

    const item_bytes = try stringifyLspJson(alloc, try item.toJson(alloc));
    const item_rt = try CompletionItem.fromJson(try parseLspJson(alloc, item_bytes));
    expect(std.mem.eql(u8, item_rt.label, "println")).toBe(true);
    expect(item_rt.kind.?.eql(CompletionItemKind.FUNCTION)).toBe(true);
    expect(std.mem.eql(u8, item_rt.kind.?.name(), "Function")).toBe(true);
    expect(item_rt.insert_text_format.?.eql(InsertTextFormat.SNIPPET)).toBe(true);

    const hover = Hover{
        contents: HoverContents{
            Markup: MarkupContent{ kind: .Markdown, value: "**bold**" },
        },
        range: Range.new(Position.new(1, 0), Position.new(1, 4)),
    };
    const hover_bytes = try stringifyLspJson(alloc, try hover.toJson(alloc));
    expect(std.mem.indexOf(u8, hover_bytes, "\"markdown\"") != null).toBe(true);

    const ca_items: [2]CodeActionOrCommand = .{
        CodeActionOrCommand{ Command: Command.new("Run", "cp.run", null) },
        CodeActionOrCommand{
            CodeAction: CodeAction{
                title: "Quick Fix",
                kind: CodeActionKind.QUICKFIX,
                is_preferred: true,
            },
        },
    };
    const ca0 = try stringifyLspJson(alloc, try ca_items[0].toJson(alloc));
    const ca1 = try stringifyLspJson(alloc, try ca_items[1].toJson(alloc));
    expect(std.mem.indexOf(u8, ca0, "\"cp.run\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, ca1, "\"quickfix\"") != null).toBe(true);

    const fmt_props: [1]FormattingPropertyEntry = .{
        FormattingPropertyEntry{ key: "indentStyle", value: FormattingProperty{ String: "space" } },
    };
    const fmt = FormattingOptions{
        tab_size: 4,
        insert_spaces: true,
        properties: &fmt_props,
        insert_final_newline: true,
    };
    const fmt_bytes = try stringifyLspJson(alloc, try fmt.toJson(alloc));
    const fmt_rt = try FormattingOptions.fromJson(try parseLspJson(alloc, fmt_bytes));
    expect(fmt_rt.tab_size).toBe(4);
    expect(fmt_rt.insert_spaces).toBe(true);
    expect(fmt_rt.insert_final_newline.?).toBe(true);
});

test("lsp-types: SemanticTokens delta encode/decode and 5-tuple JSON wire format", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const abs_tokens: [3]AbsoluteSemanticToken = .{
        AbsoluteSemanticToken{ line: 2, start: 5, length: 3, token_type: 0, token_modifiers_bitset: 3 },
        AbsoluteSemanticToken{ line: 2, start: 10, length: 4, token_type: 1, token_modifiers_bitset: 0 },
        AbsoluteSemanticToken{ line: 5, start: 2, length: 7, token_type: 2, token_modifiers_bitset: 1 },
    };
    const rel = try deltaEncodeSemanticTokens(alloc, &abs_tokens);
    expect(rel.len).toBe(3);
    expect(rel[0].delta_line).toBe(2);
    expect(rel[0].delta_start).toBe(5);
    expect(rel[1].delta_line).toBe(0);
    expect(rel[1].delta_start).toBe(5);
    expect(rel[2].delta_line).toBe(3);
    expect(rel[2].delta_start).toBe(2);

    const flat = try encodeSemanticTokensFlat(alloc, rel);
    expect(flat.len).toBe(15);
    const unflat = try decodeSemanticTokensFlat(alloc, flat);
    expect(unflat.len).toBe(3);
    expect(unflat[2].eql(rel[2])).toBe(true);

    const decoded_abs = try deltaDecodeSemanticTokens(alloc, unflat);
    expect(decoded_abs[0].line).toBe(2);
    expect(decoded_abs[1].start).toBe(10);
    expect(decoded_abs[2].line).toBe(5);
    expect(decoded_abs[2].start).toBe(2);

    const st = SemanticTokens{ result_id: "v1", data: rel };
    const st_bytes = try stringifyLspJson(alloc, try st.toJson(alloc));
    const st_rt = try SemanticTokens.fromJson(alloc, try parseLspJson(alloc, st_bytes));
    expect(std.mem.eql(u8, st_rt.result_id.?, "v1")).toBe(true);
    expect(st_rt.data.len).toBe(3);
    expect(st_rt.data[1].delta_start).toBe(5);
});

test("lsp-types: Trace, Progress, Window, Folding, Selection, Moniker, Notebook, Capabilities & LSIF", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // Trace
    const trace = SetTraceParams{ value: .Verbose };
    const trace_bytes = try stringifyLspJson(alloc, try trace.toJson(alloc));
    const trace_rt = try SetTraceParams.fromJson(try parseLspJson(alloc, trace_bytes));
    expect(trace_rt.value == .Verbose).toBe(true);

    // WorkDoneProgress
    const prog = WorkDoneProgress{
        Begin: WorkDoneProgressBegin{ title: "Indexing", cancellable: true, percentage: 25 },
    };
    const prog_bytes = try stringifyLspJson(alloc, try prog.toJson(alloc));
    const prog_rt = try WorkDoneProgress.fromJson(try parseLspJson(alloc, prog_bytes));
    switch (prog_rt) {
        .Begin b => {
            expect(std.mem.eql(u8, b.title, "Indexing")).toBe(true);
            expect(b.percentage.?).toBe(25);
        },
        else => expect(false).toBe(true),
    }

    // FoldingRange & SelectionRange
    const fold = FoldingRange{ start_line: 1, end_line: 20, kind: .Imports, collapsed_text: "..." };
    const fold_bytes = try stringifyLspJson(alloc, try fold.toJson(alloc));
    const fold_rt = try FoldingRange.fromJson(try parseLspJson(alloc, fold_bytes));
    expect(fold_rt.start_line).toBe(1);
    expect(fold_rt.end_line).toBe(20);
    expect(fold_rt.kind.? == .Imports).toBe(true);

    const outer = SelectionRange{ range: Range.new(Position.new(0, 0), Position.new(10, 0)) };
    const inner = SelectionRange{ range: Range.new(Position.new(2, 0), Position.new(2, 5)), parent: &outer };
    expect(inner.depth()).toBe(2);

    // Moniker
    const mk = Moniker{ scheme: "cp", identifier: "std::io::print", unique: .Global, kind: .Export };
    const mk_bytes = try stringifyLspJson(alloc, try mk.toJson(alloc));
    const mk_rt = try Moniker.fromJson(try parseLspJson(alloc, mk_bytes));
    expect(mk_rt.unique == .Global).toBe(true);
    expect(mk_rt.kind.? == .Export).toBe(true);

    // Notebook
    const nb_cell = NotebookCell{
        kind: .Code,
        document: try Uri.parse("vscode-notebook-cell:///nb.ipynb#c1"),
        execution_summary: ExecutionSummary{ execution_order: 1, success: true },
    };
    const cells: [1]NotebookCell = .{ nb_cell };
    const nb = NotebookDocument{
        uri: try Uri.parse("file:///nb.ipynb"),
        notebook_type: "jupyter-notebook",
        version: 1,
        cells: &cells,
    };
    const nb_bytes = try stringifyLspJson(alloc, try nb.toJson(alloc));
    expect(std.mem.indexOf(u8, nb_bytes, "\"jupyter-notebook\"") != null).toBe(true);

    // WatchKind bitflags & InitializeResult
    const wk = WatchKind.CREATE.unionWith(WatchKind.DELETE);
    expect(wk.contains(WatchKind.CREATE)).toBe(true);
    expect(wk.contains(WatchKind.CHANGE)).toBe(false);
    expect(wk.contains(WatchKind.DELETE)).toBe(true);
    expect(WatchKind.fromBits(8) == null).toBe(true);

    const init_res = InitializeResult{
        capabilities: ServerCapabilities{
            position_encoding: PositionEncodingKind.UTF8,
            hover_provider: .{ Simple: true },
            definition_provider: .{ Left: true },
        },
        server_info: ServerInfo{ name: "cp-lsp", version: "0.97.0" },
    };
    const ir_bytes = try stringifyLspJson(alloc, try init_res.toJson(alloc));
    expect(std.mem.indexOf(u8, ir_bytes, "\"cp-lsp\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, ir_bytes, "\"utf-8\"") != null).toBe(true);

    // LSIF
    const v_meta = LsifVertex{
        MetaData: LsifMetaData{
            version: "0.6.0",
            project_root: try Uri.parse("file:///workspace"),
            tool_info: LsifToolInfo{ name: "cp-lsif", version: "1.0.0" },
        },
    };
    expect(std.mem.eql(u8, v_meta.label(), "metaData")).toBe(true);
    const e_def = LsifEdge{
        Definition: LsifEdgeData{ in_v: .{ Number: 2 }, out_v: .{ Number: 1 } },
    };
    expect(std.mem.eql(u8, e_def.label(), "textDocument/definition")).toBe(true);
});

test("lsp-types: Request (65) and Notification (26) registries", () => {
    expect(ALL_REQUESTS.len).toBe(65);
    expect(ALL_NOTIFICATIONS.len).toBe(26);

    const req_init = lookupRequest(METHOD_INITIALIZE).?;
    expect(req_init.kind == .Initialize).toBe(true);
    expect(req_init.direction == .ClientToServer).toBe(true);

    const req_sem = lookupRequest(METHOD_SEMANTIC_TOKENS_FULL).?;
    expect(req_sem.kind == .SemanticTokensFullRequest).toBe(true);

    const req_apply = lookupRequest("workspace/applyEdit").?;
    expect(req_apply.direction == .ServerToClient).toBe(true);
    expect(lookupRequest("unknown/method") == null).toBe(true);

    const notif_open = lookupNotification(NOTIF_DID_OPEN_TEXT_DOCUMENT).?;
    expect(notif_open.kind == .DidOpenTextDocument).toBe(true);
    expect(notif_open.direction == .ClientToServer).toBe(true);

    const notif_diag = lookupNotification(NOTIF_PUBLISH_DIAGNOSTICS).?;
    expect(notif_diag.direction == .ServerToClient).toBe(true);

    const notif_prog = lookupNotification(NOTIF_PROGRESS).?;
    expect(notif_prog.direction == .Bidirectional).toBe(true);
    expect(lookupNotification("unknown/notif") == null).toBe(true);
});
