// Language Server Connection & Request/Notification Dispatch Engine
// Ported from vscode-languageserver@11.0.2 (lib/common/server.js, lib/node/main.js, lib/browser/main.js)

const std = @import("std");
import {
    LSPErrorCodes,
    ServerCapabilities,
    ClientCapabilities,
    InitializeParams,
    InitializeResult,
    ServerInfo,
    Diagnostic,
    PublishDiagnosticsParams,
    PublishDiagnosticsNotification,
    InitializeRequest,
    InitializedNotification,
    ShutdownRequest,
    ExitNotification,
    SetTraceNotification,
    CancelNotification,
    CompletionRequest,
    HoverRequest,
    DefinitionRequest,
    ReferencesRequest,
    DocumentSymbolRequest,
    CodeActionRequest,
    DocumentFormattingRequest,
    RenameRequest,
    FoldingRangeRequest,
    InlayHintRequest,
    SemanticTokensRequest,
    DocumentDiagnosticRequest,
    InlineCompletionRequest,
    CallHierarchyPrepareRequest,
    TypeHierarchyPrepareRequest,
    LinkedEditingRangeRequest,
    MonikerRequest,
    InlineValueRequest,
    ExecuteCommandRequest,
    WorkspaceSymbolRequest,
    encodeLspResponse,
    encodeLspErrorResponse,
    decodeLspFrame,
    lookupLspMethod,
    listWriter,
} from "../../vscode-languageserver-protocol/src/index.cp";
import {
    MessageQueue,
    ErrorMessageTracker,
    BulkRegistration,
    RemoteConsole,
    RemoteWindow,
    RemoteTelemetry,
    RemoteTracer,
    RemoteClient,
    RemoteWorkspace,
} from "./features.cp";
import { ProgressManager } from "./progress.cp";

pub enum ConnectionState {
    uninitialized,
    initializing,
    initialized,
    shuttingDown,
    exited,
}

pub enum TransportKind {
    stdio,
    ipc,
    pipe,
    socket,
    browserMessageReader,
}

pub struct ConnectionOptions {
    transport: TransportKind = .stdio;
    server_name: []const u8 = "cp-language-server";
    server_version: []const u8 = "1.0.0";
    proposed_features: bool = false;
}

pub struct RegisteredHandler {
    method: []u8;
    is_request: bool;
    response_json: []u8;
    invocations: u32 = 0;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.method); }
        unsafe { _.allocator.free(_.response_json); }
    }
}

pub struct DispatchResult {
    response_frame: ([]u8)? = null;
    handled: bool = false;
    error_code: i32? = null;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        if (f := _.response_frame) {
            unsafe { _.allocator.free(f); }
        }
    }
}

pub struct Connection {
    allocator: std.mem.Allocator;
    options: ConnectionOptions;
    state: ConnectionState = .uninitialized;
    capabilities: ServerCapabilities = ServerCapabilities{},
    client_capabilities: ClientCapabilities = ClientCapabilities{},
    queue: MessageQueue;
    progress: ProgressManager;
    handlers: std.ArrayList(RegisteredHandler);
    listening: bool = false;
    disposed: bool = false;
    received_requests: u64 = 0;
    received_notifications: u64 = 0;

    pub static fn create(allocator: std.mem.Allocator, options: ConnectionOptions): Connection {
        return Connection{
            .allocator = allocator,
            .options = options,
            .queue = MessageQueue.init(allocator),
            .progress = ProgressManager.init(allocator),
            .handlers = std.ArrayList(RegisteredHandler).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.handlers.items.len) : (i += 1) {
            _.handlers.items[i].deinit();
        }
        _.handlers.deinit(_.allocator);
        _.progress.deinit();
        _.queue.deinit();
    }

    pub fn listen(*_) {
        _.listening = true;
    }

    pub fn dispose(*_) {
        _.listening = false;
        _.disposed = true;
    }

    // ---- Remote Facades ----

    pub fn console(*_): RemoteConsole {
        return RemoteConsole.init(_.allocator, &_.queue);
    }

    pub fn window(*_): RemoteWindow {
        return RemoteWindow.init(_.allocator, &_.queue);
    }

    pub fn telemetry(*_): RemoteTelemetry {
        return RemoteTelemetry.init(&_.queue);
    }

    pub fn tracer(*_): RemoteTracer {
        return RemoteTracer.init(_.allocator, &_.queue);
    }

    pub fn client(*_): RemoteClient {
        return RemoteClient.init(_.allocator, &_.queue);
    }

    pub fn workspace(*_): RemoteWorkspace {
        return RemoteWorkspace.init(_.allocator, &_.queue);
    }

    // ---- Handler Registration ----

    pub fn onRequest(*_, method: []const u8, static_response_json: []const u8): void! {
        let i: usize = 0;
        while (i < _.handlers.items.len) : (i += 1) {
            if (_.handlers.items[i].is_request and std.mem.eql(u8, _.handlers.items[i].method, method)) {
                unsafe { _.allocator.free(_.handlers.items[i].response_json); }
                _.handlers.items[i].response_json = try unsafe { _.allocator.dupe(u8, static_response_json) };
                return;
            }
        }
        const m = try unsafe { _.allocator.dupe(u8, method) };
        errdefer { unsafe { _.allocator.free(m); } }
        const r = try unsafe { _.allocator.dupe(u8, static_response_json) };
        errdefer { unsafe { _.allocator.free(r); } }
        try _.handlers.append(_.allocator, RegisteredHandler{
            .method = m,
            .is_request = true,
            .response_json = r,
            .allocator = _.allocator,
        });
    }

    pub fn onNotification(*_, method: []const u8): void! {
        let i: usize = 0;
        while (i < _.handlers.items.len) : (i += 1) {
            if (!_.handlers.items[i].is_request and std.mem.eql(u8, _.handlers.items[i].method, method)) {
                return;
            }
        }
        const m = try unsafe { _.allocator.dupe(u8, method) };
        errdefer { unsafe { _.allocator.free(m); } }
        const r = try unsafe { _.allocator.dupe(u8, "null") };
        errdefer { unsafe { _.allocator.free(r); } }
        try _.handlers.append(_.allocator, RegisteredHandler{
            .method = m,
            .is_request = false,
            .response_json = r,
            .allocator = _.allocator,
        });
    }

    pub fn onHover(*_, response_json: []const u8): void! {
        _.capabilities.hoverProvider = true;
        try _.onRequest(HoverRequest.method, response_json);
    }

    pub fn onCompletion(*_, response_json: []const u8): void! {
        _.capabilities.completionProvider = true;
        try _.onRequest(CompletionRequest.method, response_json);
    }

    pub fn onDefinition(*_, response_json: []const u8): void! {
        _.capabilities.definitionProvider = true;
        try _.onRequest(DefinitionRequest.method, response_json);
    }

    pub fn onReferences(*_, response_json: []const u8): void! {
        _.capabilities.referencesProvider = true;
        try _.onRequest(ReferencesRequest.method, response_json);
    }

    pub fn onDocumentSymbol(*_, response_json: []const u8): void! {
        _.capabilities.documentSymbolProvider = true;
        try _.onRequest(DocumentSymbolRequest.method, response_json);
    }

    pub fn onCodeAction(*_, response_json: []const u8): void! {
        _.capabilities.codeActionProvider = true;
        try _.onRequest(CodeActionRequest.method, response_json);
    }

    pub fn onDocumentFormatting(*_, response_json: []const u8): void! {
        _.capabilities.documentFormattingProvider = true;
        try _.onRequest(DocumentFormattingRequest.method, response_json);
    }

    pub fn onRenameRequest(*_, response_json: []const u8): void! {
        _.capabilities.renameProvider = true;
        try _.onRequest(RenameRequest.method, response_json);
    }

    pub fn onFoldingRanges(*_, response_json: []const u8): void! {
        _.capabilities.foldingRangeProvider = true;
        try _.onRequest(FoldingRangeRequest.method, response_json);
    }

    pub fn onInlayHint(*_, response_json: []const u8): void! {
        _.capabilities.inlayHintProvider = true;
        try _.onRequest(InlayHintRequest.method, response_json);
    }

    pub fn onSemanticTokens(*_, response_json: []const u8): void! {
        _.capabilities.semanticTokensProvider = true;
        try _.onRequest(SemanticTokensRequest.method, response_json);
    }

    pub fn onDocumentDiagnostic(*_, response_json: []const u8): void! {
        _.capabilities.diagnosticProvider = true;
        try _.onRequest(DocumentDiagnosticRequest.method, response_json);
    }

    pub fn onInlineCompletion(*_, response_json: []const u8): void! {
        _.capabilities.inlineCompletionProvider = true;
        try _.onRequest(InlineCompletionRequest.method, response_json);
    }

    pub fn onCallHierarchyPrepare(*_, response_json: []const u8): void! {
        _.capabilities.callHierarchyProvider = true;
        try _.onRequest(CallHierarchyPrepareRequest.method, response_json);
    }

    pub fn onTypeHierarchyPrepare(*_, response_json: []const u8): void! {
        _.capabilities.typeHierarchyProvider = true;
        try _.onRequest(TypeHierarchyPrepareRequest.method, response_json);
    }

    pub fn onLinkedEditingRange(*_, response_json: []const u8): void! {
        _.capabilities.linkedEditingRangeProvider = true;
        try _.onRequest(LinkedEditingRangeRequest.method, response_json);
    }

    pub fn onMoniker(*_, response_json: []const u8): void! {
        _.capabilities.monikerProvider = true;
        try _.onRequest(MonikerRequest.method, response_json);
    }

    pub fn onInlineValue(*_, response_json: []const u8): void! {
        _.capabilities.inlineValueProvider = true;
        try _.onRequest(InlineValueRequest.method, response_json);
    }

    pub fn onExecuteCommand(*_, response_json: []const u8): void! {
        _.capabilities.executeCommandProvider = true;
        try _.onRequest(ExecuteCommandRequest.method, response_json);
    }

    pub fn onWorkspaceSymbol(*_, response_json: []const u8): void! {
        _.capabilities.workspaceSymbolProvider = true;
        try _.onRequest(WorkspaceSymbolRequest.method, response_json);
    }

    pub fn handlerInvocationCount(method: []const u8): u32 {
        let i: usize = 0;
        while (i < _.handlers.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.handlers.items[i].method, method)) {
                return _.handlers.items[i].invocations;
            }
        }
        return 0;
    }

    // ---- Outgoing Server Helpers ----

    pub fn sendDiagnostics(*_, uri: []const u8, version: i32?, diagnostics: []const Diagnostic): void! {
        const params = PublishDiagnosticsParams{
            .uri = uri,
            .version = version,
            .diagnostics = diagnostics,
        };
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(_.allocator);
        try params.writeJson(listWriter(&buf, _.allocator));
        try _.queue.sendNotification(PublishDiagnosticsNotification.method, buf.items);
    }

    pub fn sendNotification(*_, method: []const u8, params_json: ([]const u8)?): void! {
        try _.queue.sendNotification(method, params_json);
    }

    pub fn sendRequest(*_, method: []const u8, params_json: ([]const u8)?): i64! {
        return try _.queue.sendRequest(method, params_json);
    }

    // ---- Incoming Request & Notification Dispatch ----

    pub fn dispatchRequest(*_, id: i64, method: []const u8): DispatchResult! {
        _.received_requests += 1;

        if (std.mem.eql(u8, method, InitializeRequest.method)) {
            _.state = .initializing;
            const res = InitializeResult{
                .capabilities = _.capabilities,
                .serverInfo = ServerInfo{
                    .name = _.options.server_name,
                    .version = _.options.server_version,
                },
            };
            let buf = std.ArrayList(u8).empty;
            defer buf.deinit(_.allocator);
            try res.writeJson(listWriter(&buf, _.allocator));
            const frame = try encodeLspResponse(_.allocator, id, buf.items);
            return DispatchResult{ .response_frame = frame, .handled = true, .allocator = _.allocator };
        }

        if (_.state == .uninitialized) {
            const frame = try encodeLspErrorResponse(
                _.allocator,
                id,
                LSPErrorCodes.ServerNotInitialized,
                "Server is not initialized",
            );
            return DispatchResult{
                .response_frame = frame,
                .handled = true,
                .error_code = LSPErrorCodes.ServerNotInitialized,
                .allocator = _.allocator,
            };
        }

        if (std.mem.eql(u8, method, ShutdownRequest.method)) {
            _.state = .shuttingDown;
            const frame = try encodeLspResponse(_.allocator, id, "null");
            return DispatchResult{ .response_frame = frame, .handled = true, .allocator = _.allocator };
        }

        if (_.state == .shuttingDown or _.state == .exited) {
            const frame = try encodeLspErrorResponse(
                _.allocator,
                id,
                LSPErrorCodes.InvalidRequest,
                "Server is shutting down",
            );
            return DispatchResult{
                .response_frame = frame,
                .handled = true,
                .error_code = LSPErrorCodes.InvalidRequest,
                .allocator = _.allocator,
            };
        }

        let i: usize = 0;
        while (i < _.handlers.items.len) : (i += 1) {
            if (_.handlers.items[i].is_request and std.mem.eql(u8, _.handlers.items[i].method, method)) {
                _.handlers.items[i].invocations += 1;
                const frame = try encodeLspResponse(_.allocator, id, _.handlers.items[i].response_json);
                return DispatchResult{ .response_frame = frame, .handled = true, .allocator = _.allocator };
            }
        }

        const frame = try encodeLspErrorResponse(
            _.allocator,
            id,
            LSPErrorCodes.MethodNotFound,
            "Unhandled method",
        );
        return DispatchResult{
            .response_frame = frame,
            .handled = false,
            .error_code = LSPErrorCodes.MethodNotFound,
            .allocator = _.allocator,
        };
    }

    pub fn dispatchNotification(*_, method: []const u8): bool {
        _.received_notifications += 1;
        if (std.mem.eql(u8, method, InitializedNotification.method)) {
            if (_.state == .initializing) {
                _.state = .initialized;
            }
            return true;
        }
        if (std.mem.eql(u8, method, ExitNotification.method)) {
            _.state = .exited;
            _.listening = false;
            return true;
        }
        if (std.mem.eql(u8, method, CancelNotification.method) or
            std.mem.eql(u8, method, SetTraceNotification.method))
        {
            return true;
        }
        let i: usize = 0;
        while (i < _.handlers.items.len) : (i += 1) {
            if (!_.handlers.items[i].is_request and std.mem.eql(u8, _.handlers.items[i].method, method)) {
                _.handlers.items[i].invocations += 1;
                return true;
            }
        }
        return false;
    }

    pub fn dispatchRawFrame(*_, raw_frame: []const u8): DispatchResult! {
        const decoded = try decodeLspFrame(raw_frame);
        const payload = decoded.payload;
        const method = extractJsonStringField(payload, "\"method\":\"") orelse {
            return DispatchResult{ .handled = false, .allocator = _.allocator };
        };
        if (id := extractJsonIntField(payload, "\"id\":")) {
            return try _.dispatchRequest(id, method);
        }
        const ok = _.dispatchNotification(method);
        return DispatchResult{ .handled = ok, .allocator = _.allocator };
    }
}

pub fn createConnection(allocator: std.mem.Allocator): Connection {
    return Connection.create(allocator, ConnectionOptions{});
}

pub fn createConnectionWithOptions(allocator: std.mem.Allocator, options: ConnectionOptions): Connection {
    return Connection.create(allocator, options);
}

pub const ProposedFeatures = struct {
    pub const all: ConnectionOptions = ConnectionOptions{ .proposed_features = true };
};

fn extractJsonStringField(json: []const u8, needle: []const u8): ([]const u8)? {
    const start_idx = std.mem.indexOf(u8, json, needle) orelse return null;
    const val_start = start_idx + needle.len;
    const end_rel = std.mem.indexOfScalar(u8, json[val_start..], '"') orelse return null;
    return json[val_start .. val_start + end_rel];
}

fn extractJsonIntField(json: []const u8, needle: []const u8): i64? {
    const start_idx = std.mem.indexOf(u8, json, needle) orelse return null;
    let i = start_idx + needle.len;
    while (i < json.len and (json[i] == ' ' or json[i] == '\t')) : (i += 1) {}
    const num_start = i;
    if (i < json.len and json[i] == '-') { i += 1; }
    while (i < json.len and json[i] >= '0' and json[i] <= '9') : (i += 1) {}
    if (i == num_start) { return null; }
    return std.fmt.parseInt(i64, json[num_start..i], 10) catch null;
}
