// LSP 3.18 Core Protocol Requests & Notifications
// Ported from vscode-languageserver-protocol@3.18.7 (lib/common/protocol.js, protocol.$.js, etc.)

const std = @import("std");
import {
    MessageDirection,
    ProtocolRequestType,
    ProtocolRequestType0,
    ProtocolNotificationType,
    ProtocolNotificationType0,
    RegistrationType,
    writeJsonEscaped,
} from "./messages.cp";
import {
    DocumentUri,
    URI,
    Position,
    Range,
    TextDocumentIdentifier,
    VersionedTextDocumentIdentifier,
    TextDocumentItem,
    TextDocumentContentChangeEvent,
    Diagnostic,
    FormattingOptions,
    Registration,
    Unregistration,
    WorkspaceFolder,
} from "./types.cp";

// Base Protocol Notifications ($/cancelRequest, $/setTrace, $/logTrace)

pub const CancelNotification = struct {
    pub const method: []const u8 = "$/cancelRequest";
    pub const messageDirection: MessageDirection = .both;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const SetTraceNotification = struct {
    pub const method: []const u8 = "$/setTrace";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const LogTraceNotification = struct {
    pub const method: []const u8 = "$/logTrace";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

// Lifecycle Messages (initialize, initialized, shutdown, exit)

pub const InitializeRequest = struct {
    pub const method: []const u8 = "initialize";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const InitializedNotification = struct {
    pub const method: []const u8 = "initialized";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const ShutdownRequest = struct {
    pub const method: []const u8 = "shutdown";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType0.withDirection(method, messageDirection);
};

pub const ExitNotification = struct {
    pub const method: []const u8 = "exit";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType0.withDirection(method, messageDirection);
};

// Client Dynamic Registration

pub const RegistrationRequest = struct {
    pub const method: []const u8 = "client/registerCapability";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const UnregistrationRequest = struct {
    pub const method: []const u8 = "client/unregisterCapability";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

// Window Messages (showMessage, showMessageRequest, logMessage, telemetry)

pub struct ShowMessageParams {
    type: u8;
    message: []const u8;

    pub fn writeJson(writer: anytype): !void {
        try writer.print("{{\"type\":{d},\"message\":\"", .{_.type});
        try writeJsonEscaped(writer, _.message);
        try writer.writeAll("\"}");
    }
}

pub struct MessageActionItem {
    title: []const u8;
}

pub struct ShowMessageRequestParams {
    type: u8;
    message: []const u8;
    actions: []const MessageActionItem = &.{};
}

pub struct LogMessageParams {
    type: u8;
    message: []const u8;

    pub fn writeJson(writer: anytype): !void {
        try writer.print("{{\"type\":{d},\"message\":\"", .{_.type});
        try writeJsonEscaped(writer, _.message);
        try writer.writeAll("\"}");
    }
}

pub const ShowMessageNotification = struct {
    pub const method: []const u8 = "window/showMessage";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const ShowMessageRequest = struct {
    pub const method: []const u8 = "window/showMessageRequest";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const LogMessageNotification = struct {
    pub const method: []const u8 = "window/logMessage";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const TelemetryEventNotification = struct {
    pub const method: []const u8 = "telemetry/event";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const ShowDocumentRequest = struct {
    pub const method: []const u8 = "window/showDocument";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

// Workspace Messages

pub struct FileEvent {
    uri: DocumentUri;
    type: u8;
}

pub struct DidChangeWatchedFilesParams {
    changes: []const FileEvent = &.{};
}

pub struct WorkspaceFoldersChangeEvent {
    added: []const WorkspaceFolder = &.{};
    removed: []const WorkspaceFolder = &.{};
}

pub struct DidChangeWorkspaceFoldersParams {
    event: WorkspaceFoldersChangeEvent = WorkspaceFoldersChangeEvent{},
}

pub struct ConfigurationItem {
    scopeUri: URI? = null;
    section: ([]const u8)? = null;
}

pub struct ConfigurationParams {
    items: []const ConfigurationItem = &.{};
}

pub struct WorkspaceSymbolParams {
    query: []const u8 = "";
}

pub struct ExecuteCommandParams {
    command: []const u8;
    argumentsJson: ([]const u8)? = null;
}

pub const DidChangeConfigurationNotification = struct {
    pub const method: []const u8 = "workspace/didChangeConfiguration";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const ConfigurationRequest = struct {
    pub const method: []const u8 = "workspace/configuration";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DidChangeWatchedFilesNotification = struct {
    pub const method: []const u8 = "workspace/didChangeWatchedFiles";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const WorkspaceFoldersRequest = struct {
    pub const method: []const u8 = "workspace/workspaceFolders";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType0.withDirection(method, messageDirection);
};

pub const DidChangeWorkspaceFoldersNotification = struct {
    pub const method: []const u8 = "workspace/didChangeWorkspaceFolders";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const WorkspaceSymbolRequest = struct {
    pub const method: []const u8 = "workspace/symbol";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const WorkspaceSymbolResolveRequest = struct {
    pub const method: []const u8 = "workspaceSymbol/resolve";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const ExecuteCommandRequest = struct {
    pub const method: []const u8 = "workspace/executeCommand";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const ApplyWorkspaceEditRequest = struct {
    pub const method: []const u8 = "workspace/applyEdit";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

// Text Document Synchronization

pub struct DidOpenTextDocumentParams {
    textDocument: TextDocumentItem;
}

pub struct DidChangeTextDocumentParams {
    textDocument: VersionedTextDocumentIdentifier;
    contentChanges: []const TextDocumentContentChangeEvent = &.{};
}

pub struct WillSaveTextDocumentParams {
    textDocument: TextDocumentIdentifier;
    reason: u8;
}

pub struct DidSaveTextDocumentParams {
    textDocument: TextDocumentIdentifier;
    text: ([]const u8)? = null;
}

pub struct DidCloseTextDocumentParams {
    textDocument: TextDocumentIdentifier;
}

pub const DidOpenTextDocumentNotification = struct {
    pub const method: []const u8 = "textDocument/didOpen";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const DidChangeTextDocumentNotification = struct {
    pub const method: []const u8 = "textDocument/didChange";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const WillSaveTextDocumentNotification = struct {
    pub const method: []const u8 = "textDocument/willSave";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const WillSaveTextDocumentWaitUntilRequest = struct {
    pub const method: []const u8 = "textDocument/willSaveWaitUntil";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DidSaveTextDocumentNotification = struct {
    pub const method: []const u8 = "textDocument/didSave";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

pub const DidCloseTextDocumentNotification = struct {
    pub const method: []const u8 = "textDocument/didClose";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

// Diagnostics

pub struct PublishDiagnosticsParams {
    uri: DocumentUri;
    version: i32? = null;
    diagnostics: []const Diagnostic = &.{};

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"uri\":\"");
        try writeJsonEscaped(writer, _.uri);
        try writer.writeByte('"');
        if (v := _.version) {
            try writer.print(",\"version\":{d}", .{v});
        }
        try writer.writeAll(",\"diagnostics\":[");
        let i: usize = 0;
        while (i < _.diagnostics.len) : (i += 1) {
            if (i > 0) { try writer.writeByte(','); }
            try _.diagnostics[i].writeJson(writer);
        }
        try writer.writeAll("]}");
    }
}

pub const PublishDiagnosticsNotification = struct {
    pub const method: []const u8 = "textDocument/publishDiagnostics";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolNotificationType.withDirection(method, messageDirection);
};

// Language Features (Completion, Hover, Definition, References, Formatting, etc.)

pub struct CompletionContext {
    triggerKind: u8;
    triggerCharacter: ([]const u8)? = null;
}

pub struct CompletionParams {
    textDocument: TextDocumentIdentifier;
    position: Position;
    context: CompletionContext? = null;
}

pub struct HoverParams {
    textDocument: TextDocumentIdentifier;
    position: Position;
}

pub struct SignatureHelpContext {
    triggerKind: u8;
    triggerCharacter: ([]const u8)? = null;
    isRetrigger: bool = false;
}

pub struct SignatureHelpParams {
    textDocument: TextDocumentIdentifier;
    position: Position;
    context: SignatureHelpContext? = null;
}

pub struct ReferenceContext {
    includeDeclaration: bool = true;
}

pub struct ReferenceParams {
    textDocument: TextDocumentIdentifier;
    position: Position;
    context: ReferenceContext = ReferenceContext{},
}

pub struct DocumentSymbolParams {
    textDocument: TextDocumentIdentifier;
}

pub struct CodeActionContext {
    diagnostics: []const Diagnostic = &.{};
    only: []const []const u8 = &.{};
    triggerKind: u8? = null;
}

pub struct CodeActionParams {
    textDocument: TextDocumentIdentifier;
    range: Range;
    context: CodeActionContext = CodeActionContext{},
}

pub struct CodeLensParams {
    textDocument: TextDocumentIdentifier;
}

pub struct DocumentLinkParams {
    textDocument: TextDocumentIdentifier;
}

pub struct DocumentColorParams {
    textDocument: TextDocumentIdentifier;
}

pub struct DocumentFormattingParams {
    textDocument: TextDocumentIdentifier;
    options: FormattingOptions = FormattingOptions{},
}

pub struct DocumentRangeFormattingParams {
    textDocument: TextDocumentIdentifier;
    range: Range;
    options: FormattingOptions = FormattingOptions{},
}

pub struct DocumentOnTypeFormattingParams {
    textDocument: TextDocumentIdentifier;
    position: Position;
    ch: []const u8;
    options: FormattingOptions = FormattingOptions{},
}

pub struct RenameParams {
    textDocument: TextDocumentIdentifier;
    position: Position;
    newName: []const u8;
}

pub struct PrepareRenameParams {
    textDocument: TextDocumentIdentifier;
    position: Position;
}

pub struct FoldingRangeParams {
    textDocument: TextDocumentIdentifier;
}

pub struct SelectionRangeParams {
    textDocument: TextDocumentIdentifier;
    positions: []const Position = &.{};
}

pub const CompletionRequest = struct {
    pub const method: []const u8 = "textDocument/completion";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const CompletionResolveRequest = struct {
    pub const method: []const u8 = "completionItem/resolve";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const HoverRequest = struct {
    pub const method: []const u8 = "textDocument/hover";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const SignatureHelpRequest = struct {
    pub const method: []const u8 = "textDocument/signatureHelp";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DeclarationRequest = struct {
    pub const method: []const u8 = "textDocument/declaration";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DefinitionRequest = struct {
    pub const method: []const u8 = "textDocument/definition";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const TypeDefinitionRequest = struct {
    pub const method: []const u8 = "textDocument/typeDefinition";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const ImplementationRequest = struct {
    pub const method: []const u8 = "textDocument/implementation";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const ReferencesRequest = struct {
    pub const method: []const u8 = "textDocument/references";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DocumentHighlightRequest = struct {
    pub const method: []const u8 = "textDocument/documentHighlight";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DocumentSymbolRequest = struct {
    pub const method: []const u8 = "textDocument/documentSymbol";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const CodeActionRequest = struct {
    pub const method: []const u8 = "textDocument/codeAction";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const CodeActionResolveRequest = struct {
    pub const method: []const u8 = "codeAction/resolve";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const CodeLensRequest = struct {
    pub const method: []const u8 = "textDocument/codeLens";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const CodeLensResolveRequest = struct {
    pub const method: []const u8 = "codeLens/resolve";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const CodeLensRefreshRequest = struct {
    pub const method: []const u8 = "workspace/codeLens/refresh";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType0.withDirection(method, messageDirection);
};

pub const DocumentLinkRequest = struct {
    pub const method: []const u8 = "textDocument/documentLink";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DocumentLinkResolveRequest = struct {
    pub const method: []const u8 = "documentLink/resolve";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DocumentColorRequest = struct {
    pub const method: []const u8 = "textDocument/documentColor";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const ColorPresentationRequest = struct {
    pub const method: []const u8 = "textDocument/colorPresentation";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DocumentFormattingRequest = struct {
    pub const method: []const u8 = "textDocument/formatting";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DocumentRangeFormattingRequest = struct {
    pub const method: []const u8 = "textDocument/rangeFormatting";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DocumentRangesFormattingRequest = struct {
    pub const method: []const u8 = "textDocument/rangesFormatting";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const DocumentOnTypeFormattingRequest = struct {
    pub const method: []const u8 = "textDocument/onTypeFormatting";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const RenameRequest = struct {
    pub const method: []const u8 = "textDocument/rename";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const PrepareRenameRequest = struct {
    pub const method: []const u8 = "textDocument/prepareRename";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const FoldingRangeRequest = struct {
    pub const method: []const u8 = "textDocument/foldingRange";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};

pub const FoldingRangeRefreshRequest = struct {
    pub const method: []const u8 = "workspace/foldingRange/refresh";
    pub const messageDirection: MessageDirection = .serverToClient;
    pub const kind = ProtocolRequestType0.withDirection(method, messageDirection);
};

pub const SelectionRangeRequest = struct {
    pub const method: []const u8 = "textDocument/selectionRange";
    pub const messageDirection: MessageDirection = .clientToServer;
    pub const kind = ProtocolRequestType.withDirection(method, messageDirection);
};
