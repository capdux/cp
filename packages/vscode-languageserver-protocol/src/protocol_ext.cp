// LSP 3.17 / 3.18 Extended Protocol Modules & Method Registry
// Ported from vscode-languageserver-protocol@3.18.7 (progress, callHierarchy, typeHierarchy,
// semanticTokens, linkedEditingRange, fileOperations, moniker, inlineValue, inlayHint,
// diagnostic, notebook, inlineCompletion, textDocumentContent)

const std = @import("std");
import {
    MessageDirection,
    ProtocolRequestType,
    ProtocolRequestType0,
    ProtocolNotificationType,
    ProtocolNotificationType0,
    RegistrationType,
    ProgressToken,
    writeJsonEscaped,
} from "./messages.cp";
import {
    DocumentUri,
    URI,
    Position,
    Range,
    TextDocumentIdentifier,
    TextDocumentItem,
    VersionedTextDocumentIdentifier,
    TextDocumentContentChangeEvent,
    Diagnostic,
    MarkupContent,
    Command,
    TextEdit,
} from "./types.cp";

// Work Done Progress (protocol.progress.js)

pub struct WorkDoneProgressBegin {
    kind: []const u8 = "begin";
    title: []const u8;
    cancellable: bool? = null;
    message: ([]const u8)? = null;
    percentage: u32? = null;

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"kind\":\"begin\",\"title\":\"");
        try writeJsonEscaped(writer, _.title);
        try writer.writeByte('"');
        if (c := _.cancellable) {
            try writer.writeAll(if (c) ",\"cancellable\":true" else ",\"cancellable\":false");
        }
        if (m := _.message) {
            try writer.writeAll(",\"message\":\"");
            try writeJsonEscaped(writer, m);
            try writer.writeByte('"');
        }
        if (p := _.percentage) {
            try writer.print(",\"percentage\":{d}", .{p});
        }
        try writer.writeByte('}');
    }
}

pub struct WorkDoneProgressReport {
    kind: []const u8 = "report";
    cancellable: bool? = null;
    message: ([]const u8)? = null;
    percentage: u32? = null;

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"kind\":\"report\"");
        if (c := _.cancellable) {
            try writer.writeAll(if (c) ",\"cancellable\":true" else ",\"cancellable\":false");
        }
        if (m := _.message) {
            try writer.writeAll(",\"message\":\"");
            try writeJsonEscaped(writer, m);
            try writer.writeByte('"');
        }
        if (p := _.percentage) {
            try writer.print(",\"percentage\":{d}", .{p});
        }
        try writer.writeByte('}');
    }
}

pub struct WorkDoneProgressEnd {
    kind: []const u8 = "end";
    message: ([]const u8)? = null;

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"kind\":\"end\"");
        if (m := _.message) {
            try writer.writeAll(",\"message\":\"");
            try writeJsonEscaped(writer, m);
            try writer.writeByte('"');
        }
        try writer.writeByte('}');
    }
}

pub const WorkDoneProgress = struct {
    pub const method: []const u8 = "$/progress";
    pub const kind = ProtocolNotificationType.withDirection(method, .both);

    pub static fn isBegin(kind_str: []const u8): bool {
        return std.mem.eql(u8, kind_str, "begin");
    }

    pub static fn isReport(kind_str: []const u8): bool {
        return std.mem.eql(u8, kind_str, "report");
    }

    pub static fn isEnd(kind_str: []const u8): bool {
        return std.mem.eql(u8, kind_str, "end");
    }
};

pub const WorkDoneProgressCreateRequest = struct {
    pub const method: []const u8 = "window/workDoneProgress/create";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const WorkDoneProgressCancelNotification = struct {
    pub const method: []const u8 = "window/workDoneProgress/cancel";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

// Call Hierarchy (protocol.callHierarchy.js)

pub struct CallHierarchyItem {
    name: []const u8;
    kind: u8;
    detail: ([]const u8)? = null;
    uri: DocumentUri;
    range: Range;
    selectionRange: Range;
}

pub struct CallHierarchyIncomingCall {
    from: CallHierarchyItem;
    fromRanges: []const Range = &.{};
}

pub struct CallHierarchyOutgoingCall {
    to: CallHierarchyItem;
    fromRanges: []const Range = &.{};
}

pub const CallHierarchyPrepareRequest = struct {
    pub const method: []const u8 = "textDocument/prepareCallHierarchy";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const CallHierarchyIncomingCallsRequest = struct {
    pub const method: []const u8 = "callHierarchy/incomingCalls";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const CallHierarchyOutgoingCallsRequest = struct {
    pub const method: []const u8 = "callHierarchy/outgoingCalls";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

// Type Hierarchy (protocol.typeHierarchy.js)

pub struct TypeHierarchyItem {
    name: []const u8;
    kind: u8;
    detail: ([]const u8)? = null;
    uri: DocumentUri;
    range: Range;
    selectionRange: Range;
}

pub const TypeHierarchyPrepareRequest = struct {
    pub const method: []const u8 = "textDocument/prepareTypeHierarchy";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const TypeHierarchySupertypesRequest = struct {
    pub const method: []const u8 = "typeHierarchy/supertypes";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const TypeHierarchySubtypesRequest = struct {
    pub const method: []const u8 = "typeHierarchy/subtypes";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

// Semantic Tokens (protocol.semanticTokens.js)

pub const TokenFormat = struct {
    pub const Relative: []const u8 = "relative";
};

pub const SemanticTokenTypes = struct {
    pub const namespace: []const u8 = "namespace";
    pub const type_: []const u8 = "type";
    pub const class_: []const u8 = "class";
    pub const enum_: []const u8 = "enum";
    pub const interface_: []const u8 = "interface";
    pub const struct_: []const u8 = "struct";
    pub const typeParameter: []const u8 = "typeParameter";
    pub const parameter: []const u8 = "parameter";
    pub const variable: []const u8 = "variable";
    pub const property: []const u8 = "property";
    pub const enumMember: []const u8 = "enumMember";
    pub const event: []const u8 = "event";
    pub const function: []const u8 = "function";
    pub const method: []const u8 = "method";
    pub const macro: []const u8 = "macro";
    pub const keyword: []const u8 = "keyword";
    pub const modifier: []const u8 = "modifier";
    pub const comment: []const u8 = "comment";
    pub const string: []const u8 = "string";
    pub const number: []const u8 = "number";
    pub const regexp: []const u8 = "regexp";
    pub const operator: []const u8 = "operator";
    pub const decorator: []const u8 = "decorator";
};

pub const SemanticTokenModifiers = struct {
    pub const declaration: []const u8 = "declaration";
    pub const definition: []const u8 = "definition";
    pub const readonly: []const u8 = "readonly";
    pub const static_: []const u8 = "static";
    pub const deprecated: []const u8 = "deprecated";
    pub const abstract: []const u8 = "abstract";
    pub const async_: []const u8 = "async";
    pub const modification: []const u8 = "modification";
    pub const documentation: []const u8 = "documentation";
    pub const defaultLibrary: []const u8 = "defaultLibrary";
};

pub struct SemanticTokensLegend {
    tokenTypes: []const []const u8 = &.{};
    tokenModifiers: []const []const u8 = &.{};
}

pub struct SemanticTokens {
    resultId: ([]const u8)? = null;
    data: []const u32 = &.{};
}

pub struct SemanticTokensEdit {
    start: u32;
    deleteCount: u32;
    data: []const u32 = &.{};
}

pub struct SemanticTokensDelta {
    resultId: ([]const u8)? = null;
    edits: []const SemanticTokensEdit = &.{};
}

pub const SemanticTokensRegistrationType = struct {
    pub const method: []const u8 = "textDocument/semanticTokens";
    pub const registration = RegistrationType.init(method);
};

pub const SemanticTokensRequest = struct {
    pub const method: []const u8 = "textDocument/semanticTokens/full";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const SemanticTokensDeltaRequest = struct {
    pub const method: []const u8 = "textDocument/semanticTokens/full/delta";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const SemanticTokensRangeRequest = struct {
    pub const method: []const u8 = "textDocument/semanticTokens/range";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const SemanticTokensRefreshRequest = struct {
    pub const method: []const u8 = "workspace/semanticTokens/refresh";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType0.withDirection(method, messageDirection);
};

// Linked Editing Range (protocol.linkedEditingRange.js)

pub struct LinkedEditingRanges {
    ranges: []const Range = &.{};
    wordPattern: ([]const u8)? = null;
}

pub const LinkedEditingRangeRequest = struct {
    pub const method: []const u8 = "textDocument/linkedEditingRange";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

// File Operations (protocol.fileOperations.js)

pub const FileOperationPatternKind = struct {
    pub const file: []const u8 = "file";
    pub const folder: []const u8 = "folder";
};

pub struct FileOperationPatternOptions {
    ignoreCase: bool? = null;
}

pub struct FileOperationPattern {
    glob: []const u8;
    matches: ([]const u8)? = null;
    options: FileOperationPatternOptions? = null;
}

pub struct FileOperationFilter {
    scheme: ([]const u8)? = null;
    pattern: FileOperationPattern;
}

pub struct FileCreate {
    uri: URI;
}

pub struct FileRename {
    oldUri: URI;
    newUri: URI;
}

pub struct FileDelete {
    uri: URI;
}

pub const DidCreateFilesNotification = struct {
    pub const method: []const u8 = "workspace/didCreateFiles";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const WillCreateFilesRequest = struct {
    pub const method: []const u8 = "workspace/willCreateFiles";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DidRenameFilesNotification = struct {
    pub const method: []const u8 = "workspace/didRenameFiles";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const WillRenameFilesRequest = struct {
    pub const method: []const u8 = "workspace/willRenameFiles";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DidDeleteFilesNotification = struct {
    pub const method: []const u8 = "workspace/didDeleteFiles";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const WillDeleteFilesRequest = struct {
    pub const method: []const u8 = "workspace/willDeleteFiles";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

// Moniker (protocol.moniker.js)

pub const UniquenessLevel = struct {
    pub const document: []const u8 = "document";
    pub const project: []const u8 = "project";
    pub const group: []const u8 = "group";
    pub const scheme: []const u8 = "scheme";
    pub const global: []const u8 = "global";
};

pub const MonikerKind = struct {
    pub const import_: []const u8 = "import";
    pub const export_: []const u8 = "export";
    pub const local: []const u8 = "local";
};

pub struct Moniker {
    scheme: []const u8;
    identifier: []const u8;
    unique: []const u8;
    kind: ([]const u8)? = null;
}

pub const MonikerRequest = struct {
    pub const method: []const u8 = "textDocument/moniker";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

// Inline Value & Inlay Hint (protocol.inlineValue.js, protocol.inlayHint.js)

pub struct InlineValueText {
    range: Range;
    text: []const u8;
}

pub struct InlineValueVariableLookup {
    range: Range;
    variableName: ([]const u8)? = null;
    caseSensitiveLookup: bool = true;
}

pub struct InlineValueEvaluatableExpression {
    range: Range;
    expression: ([]const u8)? = null;
}

pub const InlineValueRequest = struct {
    pub const method: []const u8 = "textDocument/inlineValue";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const InlineValueRefreshRequest = struct {
    pub const method: []const u8 = "workspace/inlineValue/refresh";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType0.withDirection(method, messageDirection);
};

pub const InlayHintKind = struct {
    pub const Type: u8 = 1;
    pub const Parameter: u8 = 2;
};

pub struct InlayHintLabelPart {
    value: []const u8;
    tooltip: MarkupContent? = null;
    command: Command? = null;
}

pub struct InlayHint {
    position: Position;
    label: []const u8;
    kind: u8? = null;
    textEdits: []const TextEdit = &.{};
    tooltip: MarkupContent? = null;
    paddingLeft: bool? = null;
    paddingRight: bool? = null;

    pub static fn create(position: Position, label: []const u8, kind: u8?): InlayHint {
        return InlayHint{ .position = position, .label = label, .kind = kind };
    }
}

pub const InlayHintRequest = struct {
    pub const method: []const u8 = "textDocument/inlayHint";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const InlayHintResolveRequest = struct {
    pub const method: []const u8 = "inlayHint/resolve";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const InlayHintRefreshRequest = struct {
    pub const method: []const u8 = "workspace/inlayHint/refresh";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType0.withDirection(method, messageDirection);
};

// Pull Diagnostics (protocol.diagnostic.js)

pub struct DiagnosticServerCancellationData {
    retriggerRequest: bool = false;

    pub fn isValid(*_: DiagnosticServerCancellationData): bool {
        
        return true;
    }
}

pub const DocumentDiagnosticReportKind = struct {
    pub const Full: []const u8 = "full";
    pub const Unchanged: []const u8 = "unchanged";
};

pub struct FullDocumentDiagnosticReport {
    kind: []const u8 = DocumentDiagnosticReportKind.Full;
    resultId: ([]const u8)? = null;
    items: []const Diagnostic = &.{};
}

pub struct UnchangedDocumentDiagnosticReport {
    kind: []const u8 = DocumentDiagnosticReportKind.Unchanged;
    resultId: []const u8;
}

pub const DocumentDiagnosticRequest = struct {
    pub const method: []const u8 = "textDocument/diagnostic";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const WorkspaceDiagnosticRequest = struct {
    pub const method: []const u8 = "workspace/diagnostic";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DiagnosticRefreshRequest = struct {
    pub const method: []const u8 = "workspace/diagnostic/refresh";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType0.withDirection(method, messageDirection);
};

// Notebook Document Sync (protocol.notebook.js)

pub const NotebookCellKind = struct {
    pub const Markup: u8 = 1;
    pub const Code: u8 = 2;

    pub static fn is(value: u8): bool {
        return value == Markup or value == Code;
    }
};

pub struct ExecutionSummary {
    executionOrder: u32;
    success: bool? = null;

    pub static fn create(executionOrder: u32, success: bool?): ExecutionSummary {
        return ExecutionSummary{ .executionOrder = executionOrder, .success = success };
    }

    pub static fn equals(a: ExecutionSummary?, b: ExecutionSummary?): bool {
        if (a == null and b == null) { return true; }
        if (a == null or b == null) { return false; }
        const av = a.?;
        const bv = b.?;
        if (av.executionOrder != bv.executionOrder) { return false; }
        if (av.success == null and bv.success == null) { return true; }
        if (av.success == null or bv.success == null) { return false; }
        return av.success.? == bv.success.?;
    }
}

pub struct NotebookCell {
    kind: u8;
    document: DocumentUri;
    executionSummary: ExecutionSummary? = null;

    pub static fn create(kind: u8, document: DocumentUri): NotebookCell {
        return NotebookCell{ .kind = kind, .document = document };
    }

    pub static fn equals(a: NotebookCell, b: NotebookCell): bool {
        return a.kind == b.kind and
            std.mem.eql(u8, a.document, b.document) and
            ExecutionSummary.equals(a.executionSummary, b.executionSummary);
    }
}

pub struct NotebookDocument {
    uri: URI;
    notebookType: []const u8;
    version: i32;
    cells: []const NotebookCell = &.{};

    pub static fn create(uri: URI, notebookType: []const u8, version: i32, cells: []const NotebookCell): NotebookDocument {
        return NotebookDocument{
            .uri = uri,
            .notebookType = notebookType,
            .version = version,
            .cells = cells,
        };
    }
}

pub struct NotebookCellArrayChange {
    start: u32;
    deleteCount: u32;
    cells: []const NotebookCell = &.{};

    pub static fn create(start: u32, deleteCount: u32, cells: []const NotebookCell): NotebookCellArrayChange {
        return NotebookCellArrayChange{
            .start = start,
            .deleteCount = deleteCount,
            .cells = cells,
        };
    }
}

pub const NotebookDocumentSyncRegistrationType = struct {
    pub const method: []const u8 = "notebookDocument/sync";
    pub const registration = RegistrationType.init(method);
};

pub const DidOpenNotebookDocumentNotification = struct {
    pub const method: []const u8 = "notebookDocument/didOpen";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const DidChangeNotebookDocumentNotification = struct {
    pub const method: []const u8 = "notebookDocument/didChange";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const DidSaveNotebookDocumentNotification = struct {
    pub const method: []const u8 = "notebookDocument/didSave";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const DidCloseNotebookDocumentNotification = struct {
    pub const method: []const u8 = "notebookDocument/didClose";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

// Inline Completion & Text Document Content (LSP 3.18)

pub const InlineCompletionTriggerKind = struct {
    pub const Invoked: u8 = 0;
    pub const Automatic: u8 = 1;
};

pub struct InlineCompletionItem {
    insertText: []const u8;
    filterText: ([]const u8)? = null;
    range: Range? = null;
    command: Command? = null;
}

pub struct InlineCompletionList {
    items: []const InlineCompletionItem = &.{};
}

pub const InlineCompletionRequest = struct {
    pub const method: []const u8 = "textDocument/inlineCompletion";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const TextDocumentContentRequest = struct {
    pub const method: []const u8 = "workspace/textDocumentContent";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const TextDocumentContentRefreshRequest = struct {
    pub const method: []const u8 = "workspace/textDocumentContent/refresh";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

// Protocol Method Metadata & Lookup Table

pub struct MethodDescriptor {
    method: []const u8;
    direction: MessageDirection;
    is_request: bool;
}

pub const ALL_LSP_METHODS: [95]MethodDescriptor = [
    MethodDescriptor{ .method = "initialize", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "initialized", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "shutdown", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "exit", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "$/cancelRequest", .direction = .both, .is_request = false },
    MethodDescriptor{ .method = "$/progress", .direction = .both, .is_request = false },
    MethodDescriptor{ .method = "$/setTrace", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "$/logTrace", .direction = .serverToClient, .is_request = false },
    MethodDescriptor{ .method = "client/registerCapability", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "client/unregisterCapability", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "window/showMessage", .direction = .serverToClient, .is_request = false },
    MethodDescriptor{ .method = "window/showMessageRequest", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "window/logMessage", .direction = .serverToClient, .is_request = false },
    MethodDescriptor{ .method = "window/showDocument", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "window/workDoneProgress/create", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "window/workDoneProgress/cancel", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "telemetry/event", .direction = .serverToClient, .is_request = false },
    MethodDescriptor{ .method = "workspace/didChangeConfiguration", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "workspace/configuration", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "workspace/didChangeWatchedFiles", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "workspace/workspaceFolders", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "workspace/didChangeWorkspaceFolders", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "workspace/symbol", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "workspaceSymbol/resolve", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "workspace/executeCommand", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "workspace/applyEdit", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "workspace/codeLens/refresh", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "workspace/semanticTokens/refresh", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "workspace/inlineValue/refresh", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "workspace/inlayHint/refresh", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "workspace/diagnostic", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "workspace/diagnostic/refresh", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "workspace/foldingRange/refresh", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "workspace/didCreateFiles", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "workspace/willCreateFiles", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "workspace/didRenameFiles", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "workspace/willRenameFiles", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "workspace/didDeleteFiles", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "workspace/willDeleteFiles", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "workspace/textDocumentContent", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "workspace/textDocumentContent/refresh", .direction = .serverToClient, .is_request = true },
    MethodDescriptor{ .method = "textDocument/didOpen", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "textDocument/didChange", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "textDocument/willSave", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "textDocument/willSaveWaitUntil", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/didSave", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "textDocument/didClose", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "textDocument/publishDiagnostics", .direction = .serverToClient, .is_request = false },
    MethodDescriptor{ .method = "textDocument/completion", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "completionItem/resolve", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/hover", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/signatureHelp", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/declaration", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/definition", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/typeDefinition", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/implementation", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/references", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/documentHighlight", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/documentSymbol", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/codeAction", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "codeAction/resolve", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/codeLens", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "codeLens/resolve", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/documentLink", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "documentLink/resolve", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/documentColor", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/colorPresentation", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/formatting", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/rangeFormatting", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/rangesFormatting", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/onTypeFormatting", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/rename", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/prepareRename", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/foldingRange", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/selectionRange", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/prepareCallHierarchy", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "callHierarchy/incomingCalls", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "callHierarchy/outgoingCalls", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/semanticTokens/full", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/semanticTokens/full/delta", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/semanticTokens/range", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/linkedEditingRange", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/moniker", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/prepareTypeHierarchy", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "typeHierarchy/supertypes", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "typeHierarchy/subtypes", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/inlineValue", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/inlayHint", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "inlayHint/resolve", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/diagnostic", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "textDocument/inlineCompletion", .direction = .clientToServer, .is_request = true },
    MethodDescriptor{ .method = "notebookDocument/didOpen", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "notebookDocument/didChange", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "notebookDocument/didSave", .direction = .clientToServer, .is_request = false },
    MethodDescriptor{ .method = "notebookDocument/didClose", .direction = .clientToServer, .is_request = false },
];

pub fn lookupLspMethod(method: []const u8): MethodDescriptor? {
    for (entry of ALL_LSP_METHODS) {
        if (std.mem.eql(u8, entry.method, method)) {
            return entry;
        }
    }
    return null;
}
