// Tests for vscode-languageserver (npm vscode-languageserver@11.0.2 pure-CP port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Position as DocPosition,
    Range as DocRange,
    TextDocumentContentChangeEvent as DocChangeEvent,
} from "../../packages/vscode-languageserver-textdocument/src/index.cp";
import {
    TextDocuments,
    TextDocumentEventKind,
    SemanticTokensBuilder,
    WorkDoneProgressReporter,
    ProgressManager,
    ProgressState,
    NotebookDocuments,
    NotebookCellChangeSpec,
    MessageQueue,
    ErrorMessageTracker,
    BulkRegistration,
    Files,
    Connection,
    ConnectionState,
    TransportKind,
    createConnection,
    WorkspaceFolderStore,
    ConfigurationCache,
    matchFileOperationFilter,
    parseTransportArgs,
    TextDocumentItem,
    TextDocumentSaveReason,
    NotebookCell,
    NotebookCellKind,
    WorkspaceFolder,
    FileOperationFilter,
    FileOperationPattern,
    FileOperationPatternKind,
    Diagnostic,
    DiagnosticSeverity,
    Range,
    LSPErrorCodes,
    ProgressToken,
    encodeLspRequest,
    encodeLspNotification,
    decodeLspFrame,
    HoverRequest,
    InitializeRequest,
    InitializedNotification,
    ShutdownRequest,
    ExitNotification,
} from "../../packages/vscode-languageserver/src/index.cp";

test("TextDocuments open, incremental change, save, close", () => {
    const alloc = std.testing.allocator;
    let docs = TextDocuments.init(alloc);
    defer docs.deinit();

    try docs.didOpen(TextDocumentItem.create("file:///a.cp", "cp", 1, "let x = 1;\nlet y = 2;"));
    expect(docs.count() == 1);
    expect(docs.contains("file:///a.cp"));

    const ch: [1]DocChangeEvent = [
        DocChangeEvent.incremental(
            DocRange.init(DocPosition.init(0, 8), DocPosition.init(0, 9)),
            "42",
        ),
    ];
    try docs.didChange("file:///a.cp", 2, &ch);
    const d = docs.get("file:///a.cp").?;
    expect(d.version() == 2);
    expect(std.mem.eql(u8, try d.getText(null), "let x = 42;\nlet y = 2;"));

    try docs.willSave("file:///a.cp", TextDocumentSaveReason.Manual);
    try docs.didSave("file:///a.cp", null);
    try docs.didClose("file:///a.cp");
    expect(docs.count() == 0);
    expect(docs.eventCount() == 6);
});

test("SemanticTokensBuilder full build and delta edits", () => {
    const alloc = std.testing.allocator;
    let builder = SemanticTokensBuilder.init(alloc);
    defer builder.deinit();

    try builder.push(0, 0, 3, 1, 0);
    try builder.push(0, 4, 5, 2, 1);
    try builder.push(2, 2, 4, 3, 0);
    expect(builder.tokenCount() == 3);

    let full = try builder.build();
    defer full.deinit();
    expect(full.data.len == 15);
    expect(full.data[0] == 0 and full.data[1] == 0 and full.data[2] == 3);
    expect(full.data[5] == 0 and full.data[6] == 4 and full.data[7] == 5);
    expect(full.data[10] == 2 and full.data[11] == 2 and full.data[12] == 4);

    // Push modified second token and compute delta
    try builder.previousResult(full.resultId);
    try builder.push(0, 0, 3, 1, 0);
    try builder.push(0, 4, 7, 2, 1);
    try builder.push(2, 2, 4, 3, 0);

    let res = try builder.buildEdits();
    defer res.deinit();
    switch (res) {
        .delta => |d| {
            expect(d.edits.len == 1);
            expect(d.edits[0].start == 7);
            expect(d.edits[0].deleteCount == 1);
            expect(d.edits[0].data.len == 1 and d.edits[0].data[0] == 7);
        },
        .full => expect(false),
    }
});

test("ProgressManager, WorkDoneProgressReporter & NotebookDocuments", () => {
    const alloc = std.testing.allocator;
    let pm = ProgressManager.init(alloc);
    defer pm.deinit();

    let rep = try pm.createWorkDoneProgress();
    try rep.begin("Analyzing", 0, "Starting", true);
    expect(pm.activeCount() == 1);
    try rep.report(50, "Halfway", null);
    try rep.done("Finished");
    expect(pm.activeCount() == 0);
    expect(rep.notificationCount() == 3);

    let nb = NotebookDocuments.init(alloc);
    defer nb.deinit();
    const cells: [1]NotebookCell = [NotebookCell.create(NotebookCellKind.Code, "cell:///1")];
    const docs: [1]TextDocumentItem = [TextDocumentItem.create("cell:///1", "cp", 1, "let a = 1;")];
    try nb.open("file:///demo.ipynb", "jupyter-notebook", 1, &cells, &docs);
    expect(nb.notebookCount() == 1);
    expect(nb.cellDocumentCount() == 1);
    expect(nb.findNotebookDocumentForCell("cell:///1") != null);

    const new_cells: [1]NotebookCell = [NotebookCell.create(NotebookCellKind.Markup, "cell:///2")];
    const new_docs: [1]TextDocumentItem = [TextDocumentItem.create("cell:///2", "markdown", 1, "# Title")];
    try nb.applyCellStructureChange("file:///demo.ipynb", 2, NotebookCellChangeSpec{
        .start = 1,
        .delete_count = 0,
        .added_cells = &new_cells,
        .added_docs = &new_docs,
    });
    expect(nb.getNotebookDocument("file:///demo.ipynb").?.cellCount() == 2);
    expect(nb.cellDocumentCount() == 2);

    try nb.save("file:///demo.ipynb");
    try nb.close("file:///demo.ipynb");
    expect(nb.notebookCount() == 0);
    expect(nb.cellDocumentCount() == 0);
});

test("Connection lifecycle, hover dispatch, diagnostics & remote facades", () => {
    const alloc = std.testing.allocator;
    let conn = createConnection(alloc);
    defer conn.deinit();

    try conn.onHover("{\"contents\":{\"kind\":\"markdown\",\"value\":\"**hi**\"}}");
    conn.listen();

    // Before initialize -> ServerNotInitialized
    let pre = try conn.dispatchRequest(1, HoverRequest.method);
    defer pre.deinit();
    expect(pre.error_code.? == LSPErrorCodes.ServerNotInitialized);

    // Initialize + initialized
    const init_frame = try encodeLspRequest(alloc, 2, InitializeRequest.method, "{}");
    defer alloc.free(init_frame);
    let init_res = try conn.dispatchRawFrame(init_frame);
    defer init_res.deinit();
    expect(init_res.handled);
    expect(conn.state == ConnectionState.initializing);

    const inited_frame = try encodeLspNotification(alloc, InitializedNotification.method, "{}");
    defer alloc.free(inited_frame);
    let inited_res = try conn.dispatchRawFrame(inited_frame);
    defer inited_res.deinit();
    expect(conn.state == ConnectionState.initialized);

    // Dispatch hover
    const hover_frame = try encodeLspRequest(alloc, 3, HoverRequest.method, "{}");
    defer alloc.free(hover_frame);
    let hover_res = try conn.dispatchRawFrame(hover_frame);
    defer hover_res.deinit();
    expect(hover_res.handled);
    expect(conn.handlerInvocationCount(HoverRequest.method) == 1);
    const decoded = try decodeLspFrame(hover_res.response_frame.?);
    expect(std.mem.indexOf(u8, decoded.payload, "**hi**") != null);

    // Remote facades & diagnostics
    let con = conn.console();
    try con.info("server ready");
    let win = conn.window();
    try win.showInformationMessage("hello");
    const diags: [1]Diagnostic = [
        Diagnostic.create(Range.create(0, 0, 0, 5), "warn", DiagnosticSeverity.Warning, "W1", "cp"),
    ];
    try conn.sendDiagnostics("file:///a.cp", 1, &diags);
    expect(conn.queue.count() == 3);

    // Shutdown + exit
    let shut = try conn.dispatchRequest(4, ShutdownRequest.method);
    defer shut.deinit();
    expect(conn.state == ConnectionState.shuttingDown);
    expect(conn.dispatchNotification(ExitNotification.method));
    expect(conn.state == ConnectionState.exited);
});

test("ErrorMessageTracker, BulkRegistration, WorkspaceFolderStore, Config, Files & CLI args", () => {
    const alloc = std.testing.allocator;

    let tracker = ErrorMessageTracker.init(alloc);
    defer tracker.deinit();
    try tracker.add("syntax error");
    try tracker.add("syntax error");
    try tracker.add("type error");
    expect(tracker.uniqueCount() == 2);
    expect(tracker.occurrenceCount("syntax error") == 2);

    let bulk = BulkRegistration.create(alloc);
    defer bulk.deinit();
    * = try bulk.add("textDocument/hover", null);
    * = try bulk.add("textDocument/completion", "{\"triggerCharacters\":[\".\"]}");
    expect(bulk.count() == 2);
    const reg_json = try bulk.toRegisterParamsJson(alloc);
    defer alloc.free(reg_json);
    expect(std.mem.indexOf(u8, reg_json, "textDocument/completion") != null);

    let ws = WorkspaceFolderStore.init(alloc);
    defer ws.deinit();
    try ws.addFolder("file:///ws", "root");
    try ws.addFolder("file:///ws/sub", "sub");
    const found = ws.findFolderForUri("file:///ws/sub/a.cp").?;
    expect(std.mem.eql(u8, found.name, "sub"));

    let cfg = ConfigurationCache.init(alloc);
    defer cfg.deinit();
    try cfg.set("", "cp.tabSize", "4");
    try cfg.set("file:///ws/sub", "cp.tabSize", "2");
    expect(std.mem.eql(u8, cfg.get("file:///ws/sub", "cp.tabSize").?, "2"));
    expect(std.mem.eql(u8, cfg.get("file:///ws/other", "cp.tabSize").?, "4"));

    const uri = try Files.filePathToUri(alloc, "/tmp/my file.cp");
    defer alloc.free(uri);
    expect(std.mem.eql(u8, uri, "file:///tmp/my%20file.cp"));
    const path = Files.uriToFilePath(alloc, uri).?;
    defer alloc.free(path);
    expect(std.mem.eql(u8, path, "/tmp/my file.cp"));

    const filt = FileOperationFilter{
        .scheme = "file",
        .pattern = FileOperationPattern{ .glob = "**/*.cp", .matches = FileOperationPatternKind.file },
    };
    expect(matchFileOperationFilter(filt, "file:///ws/main.cp", false));
    expect(!matchFileOperationFilter(filt, "file:///ws/main.cp", true));

    const argv: [3][]const u8 = ["--socket=9000", "--clientProcessId=4242", "--extra"];
    const parsed = parseTransportArgs(&argv);
    expect(parsed.transport == TransportKind.socket);
    expect(parsed.socket_port.? == 9000);
    expect(parsed.client_process_id.? == 4242);
});
