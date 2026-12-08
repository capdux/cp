// LSP Request Method Registry, Descriptors & Envelopes (`lsp-types::request`)

const std = @import("std");
import { JsonValue } from "cap:json";
import { JsonRpcId, JsonRpcRequest } from "./json_helpers.cp";

/// Direction of an LSP request or notification.
pub enum MessageDirection {
    ClientToServer,
    ServerToClient,
    Bidirectional,
}

/// Complete enumeration of all 65 LSP 3.17/3.18 request methods.
pub enum RequestKind {
    Initialize,
    Shutdown,
    ShowMessageRequest,
    RegisterCapability,
    UnregisterCapability,
    Completion,
    ResolveCompletionItem,
    HoverRequest,
    SignatureHelpRequest,
    GotoDeclaration,
    GotoDefinition,
    References,
    GotoTypeDefinition,
    GotoImplementation,
    DocumentHighlightRequest,
    DocumentSymbolRequest,
    WorkspaceSymbolRequest,
    WorkspaceSymbolResolve,
    ExecuteCommand,
    WillSaveWaitUntil,
    ApplyWorkspaceEdit,
    WorkspaceConfiguration,
    CodeActionRequest,
    CodeActionResolveRequest,
    CodeLensRequest,
    CodeLensResolve,
    DocumentLinkRequest,
    DocumentLinkResolve,
    Formatting,
    RangeFormatting,
    OnTypeFormatting,
    LinkedEditingRange,
    Rename,
    DocumentColor,
    ColorPresentationRequest,
    FoldingRangeRequest,
    PrepareRenameRequest,
    InlineCompletionRequest,
    WorkspaceFoldersRequest,
    WorkDoneProgressCreate,
    SelectionRangeRequest,
    CallHierarchyPrepare,
    CallHierarchyIncomingCalls,
    CallHierarchyOutgoingCalls,
    SemanticTokensFullRequest,
    SemanticTokensFullDeltaRequest,
    SemanticTokensRangeRequest,
    SemanticTokensRefresh,
    CodeLensRefresh,
    WillCreateFiles,
    WillRenameFiles,
    WillDeleteFiles,
    ShowDocument,
    MonikerRequest,
    InlayHintRequest,
    InlayHintResolveRequest,
    InlayHintRefreshRequest,
    InlineValueRequest,
    InlineValueRefreshRequest,
    DocumentDiagnosticRequest,
    WorkspaceDiagnosticRequest,
    WorkspaceDiagnosticRefresh,
    TypeHierarchyPrepare,
    TypeHierarchySupertypes,
    TypeHierarchySubtypes,

    pub fn method(): []const u8 {
        return switch (_) {
            .Initialize => METHOD_INITIALIZE,
            .Shutdown => METHOD_SHUTDOWN,
            .ShowMessageRequest => METHOD_SHOW_MESSAGE_REQUEST,
            .RegisterCapability => METHOD_REGISTER_CAPABILITY,
            .UnregisterCapability => METHOD_UNREGISTER_CAPABILITY,
            .Completion => METHOD_COMPLETION,
            .ResolveCompletionItem => METHOD_RESOLVE_COMPLETION_ITEM,
            .HoverRequest => METHOD_HOVER,
            .SignatureHelpRequest => METHOD_SIGNATURE_HELP,
            .GotoDeclaration => METHOD_GOTO_DECLARATION,
            .GotoDefinition => METHOD_GOTO_DEFINITION,
            .References => METHOD_REFERENCES,
            .GotoTypeDefinition => METHOD_GOTO_TYPE_DEFINITION,
            .GotoImplementation => METHOD_GOTO_IMPLEMENTATION,
            .DocumentHighlightRequest => METHOD_DOCUMENT_HIGHLIGHT,
            .DocumentSymbolRequest => METHOD_DOCUMENT_SYMBOL,
            .WorkspaceSymbolRequest => METHOD_WORKSPACE_SYMBOL,
            .WorkspaceSymbolResolve => METHOD_WORKSPACE_SYMBOL_RESOLVE,
            .ExecuteCommand => METHOD_EXECUTE_COMMAND,
            .WillSaveWaitUntil => METHOD_WILL_SAVE_WAIT_UNTIL,
            .ApplyWorkspaceEdit => METHOD_APPLY_WORKSPACE_EDIT,
            .WorkspaceConfiguration => METHOD_WORKSPACE_CONFIGURATION,
            .CodeActionRequest => METHOD_CODE_ACTION,
            .CodeActionResolveRequest => METHOD_CODE_ACTION_RESOLVE,
            .CodeLensRequest => METHOD_CODE_LENS,
            .CodeLensResolve => METHOD_CODE_LENS_RESOLVE,
            .DocumentLinkRequest => METHOD_DOCUMENT_LINK,
            .DocumentLinkResolve => METHOD_DOCUMENT_LINK_RESOLVE,
            .Formatting => METHOD_FORMATTING,
            .RangeFormatting => METHOD_RANGE_FORMATTING,
            .OnTypeFormatting => METHOD_ON_TYPE_FORMATTING,
            .LinkedEditingRange => METHOD_LINKED_EDITING_RANGE,
            .Rename => METHOD_RENAME,
            .DocumentColor => METHOD_DOCUMENT_COLOR,
            .ColorPresentationRequest => METHOD_COLOR_PRESENTATION,
            .FoldingRangeRequest => METHOD_FOLDING_RANGE,
            .PrepareRenameRequest => METHOD_PREPARE_RENAME,
            .InlineCompletionRequest => METHOD_INLINE_COMPLETION,
            .WorkspaceFoldersRequest => METHOD_WORKSPACE_FOLDERS,
            .WorkDoneProgressCreate => METHOD_WORK_DONE_PROGRESS_CREATE,
            .SelectionRangeRequest => METHOD_SELECTION_RANGE,
            .CallHierarchyPrepare => METHOD_CALL_HIERARCHY_PREPARE,
            .CallHierarchyIncomingCalls => METHOD_CALL_HIERARCHY_INCOMING_CALLS,
            .CallHierarchyOutgoingCalls => METHOD_CALL_HIERARCHY_OUTGOING_CALLS,
            .SemanticTokensFullRequest => METHOD_SEMANTIC_TOKENS_FULL,
            .SemanticTokensFullDeltaRequest => METHOD_SEMANTIC_TOKENS_FULL_DELTA,
            .SemanticTokensRangeRequest => METHOD_SEMANTIC_TOKENS_RANGE,
            .SemanticTokensRefresh => METHOD_SEMANTIC_TOKENS_REFRESH,
            .CodeLensRefresh => METHOD_CODE_LENS_REFRESH,
            .WillCreateFiles => METHOD_WILL_CREATE_FILES,
            .WillRenameFiles => METHOD_WILL_RENAME_FILES,
            .WillDeleteFiles => METHOD_WILL_DELETE_FILES,
            .ShowDocument => METHOD_SHOW_DOCUMENT,
            .MonikerRequest => METHOD_MONIKER,
            .InlayHintRequest => METHOD_INLAY_HINT,
            .InlayHintResolveRequest => METHOD_INLAY_HINT_RESOLVE,
            .InlayHintRefreshRequest => METHOD_INLAY_HINT_REFRESH,
            .InlineValueRequest => METHOD_INLINE_VALUE,
            .InlineValueRefreshRequest => METHOD_INLINE_VALUE_REFRESH,
            .DocumentDiagnosticRequest => METHOD_DOCUMENT_DIAGNOSTIC,
            .WorkspaceDiagnosticRequest => METHOD_WORKSPACE_DIAGNOSTIC,
            .WorkspaceDiagnosticRefresh => METHOD_WORKSPACE_DIAGNOSTIC_REFRESH,
            .TypeHierarchyPrepare => METHOD_TYPE_HIERARCHY_PREPARE,
            .TypeHierarchySupertypes => METHOD_TYPE_HIERARCHY_SUPERTYPES,
            .TypeHierarchySubtypes => METHOD_TYPE_HIERARCHY_SUBTYPES,
        };
    }

    pub fn direction(): MessageDirection {
        return switch (_) {
            .ShowMessageRequest,
            .RegisterCapability,
            .UnregisterCapability,
            .ApplyWorkspaceEdit,
            .WorkspaceConfiguration,
            .WorkspaceFoldersRequest,
            .WorkDoneProgressCreate,
            .SemanticTokensRefresh,
            .CodeLensRefresh,
            .ShowDocument,
            .InlayHintRefreshRequest,
            .InlineValueRefreshRequest,
            .WorkspaceDiagnosticRefresh,
            => .ServerToClient,
            else => .ClientToServer,
        };
    }

    pub fn buildRequest(id: JsonRpcId, params: JsonValue?): JsonRpcRequest {
        return JsonRpcRequest{
            jsonrpc: "2.0",
            id: id,
            method: _.method(),
            params: params,
        };
    }
}

/// Request method string constants matching `lsp_types::request::*::METHOD`.
pub const METHOD_INITIALIZE: []const u8 = "initialize";
pub const METHOD_SHUTDOWN: []const u8 = "shutdown";
pub const METHOD_SHOW_MESSAGE_REQUEST: []const u8 = "window/showMessageRequest";
pub const METHOD_REGISTER_CAPABILITY: []const u8 = "client/registerCapability";
pub const METHOD_UNREGISTER_CAPABILITY: []const u8 = "client/unregisterCapability";
pub const METHOD_COMPLETION: []const u8 = "textDocument/completion";
pub const METHOD_RESOLVE_COMPLETION_ITEM: []const u8 = "completionItem/resolve";
pub const METHOD_HOVER: []const u8 = "textDocument/hover";
pub const METHOD_SIGNATURE_HELP: []const u8 = "textDocument/signatureHelp";
pub const METHOD_GOTO_DECLARATION: []const u8 = "textDocument/declaration";
pub const METHOD_GOTO_DEFINITION: []const u8 = "textDocument/definition";
pub const METHOD_REFERENCES: []const u8 = "textDocument/references";
pub const METHOD_GOTO_TYPE_DEFINITION: []const u8 = "textDocument/typeDefinition";
pub const METHOD_GOTO_IMPLEMENTATION: []const u8 = "textDocument/implementation";
pub const METHOD_DOCUMENT_HIGHLIGHT: []const u8 = "textDocument/documentHighlight";
pub const METHOD_DOCUMENT_SYMBOL: []const u8 = "textDocument/documentSymbol";
pub const METHOD_WORKSPACE_SYMBOL: []const u8 = "workspace/symbol";
pub const METHOD_WORKSPACE_SYMBOL_RESOLVE: []const u8 = "workspaceSymbol/resolve";
pub const METHOD_EXECUTE_COMMAND: []const u8 = "workspace/executeCommand";
pub const METHOD_WILL_SAVE_WAIT_UNTIL: []const u8 = "textDocument/willSaveWaitUntil";
pub const METHOD_APPLY_WORKSPACE_EDIT: []const u8 = "workspace/applyEdit";
pub const METHOD_WORKSPACE_CONFIGURATION: []const u8 = "workspace/configuration";
pub const METHOD_CODE_ACTION: []const u8 = "textDocument/codeAction";
pub const METHOD_CODE_ACTION_RESOLVE: []const u8 = "codeAction/resolve";
pub const METHOD_CODE_LENS: []const u8 = "textDocument/codeLens";
pub const METHOD_CODE_LENS_RESOLVE: []const u8 = "codeLens/resolve";
pub const METHOD_DOCUMENT_LINK: []const u8 = "textDocument/documentLink";
pub const METHOD_DOCUMENT_LINK_RESOLVE: []const u8 = "documentLink/resolve";
pub const METHOD_FORMATTING: []const u8 = "textDocument/formatting";
pub const METHOD_RANGE_FORMATTING: []const u8 = "textDocument/rangeFormatting";
pub const METHOD_ON_TYPE_FORMATTING: []const u8 = "textDocument/onTypeFormatting";
pub const METHOD_LINKED_EDITING_RANGE: []const u8 = "textDocument/linkedEditingRange";
pub const METHOD_RENAME: []const u8 = "textDocument/rename";
pub const METHOD_DOCUMENT_COLOR: []const u8 = "textDocument/documentColor";
pub const METHOD_COLOR_PRESENTATION: []const u8 = "textDocument/colorPresentation";
pub const METHOD_FOLDING_RANGE: []const u8 = "textDocument/foldingRange";
pub const METHOD_PREPARE_RENAME: []const u8 = "textDocument/prepareRename";
pub const METHOD_INLINE_COMPLETION: []const u8 = "textDocument/inlineCompletion";
pub const METHOD_WORKSPACE_FOLDERS: []const u8 = "workspace/workspaceFolders";
pub const METHOD_WORK_DONE_PROGRESS_CREATE: []const u8 = "window/workDoneProgress/create";
pub const METHOD_SELECTION_RANGE: []const u8 = "textDocument/selectionRange";
pub const METHOD_CALL_HIERARCHY_PREPARE: []const u8 = "textDocument/prepareCallHierarchy";
pub const METHOD_CALL_HIERARCHY_INCOMING_CALLS: []const u8 = "callHierarchy/incomingCalls";
pub const METHOD_CALL_HIERARCHY_OUTGOING_CALLS: []const u8 = "callHierarchy/outgoingCalls";
pub const METHOD_SEMANTIC_TOKENS_FULL: []const u8 = "textDocument/semanticTokens/full";
pub const METHOD_SEMANTIC_TOKENS_FULL_DELTA: []const u8 = "textDocument/semanticTokens/full/delta";
pub const METHOD_SEMANTIC_TOKENS_RANGE: []const u8 = "textDocument/semanticTokens/range";
pub const METHOD_SEMANTIC_TOKENS_REFRESH: []const u8 = "workspace/semanticTokens/refresh";
pub const METHOD_CODE_LENS_REFRESH: []const u8 = "workspace/codeLens/refresh";
pub const METHOD_WILL_CREATE_FILES: []const u8 = "workspace/willCreateFiles";
pub const METHOD_WILL_RENAME_FILES: []const u8 = "workspace/willRenameFiles";
pub const METHOD_WILL_DELETE_FILES: []const u8 = "workspace/willDeleteFiles";
pub const METHOD_SHOW_DOCUMENT: []const u8 = "window/showDocument";
pub const METHOD_MONIKER: []const u8 = "textDocument/moniker";
pub const METHOD_INLAY_HINT: []const u8 = "textDocument/inlayHint";
pub const METHOD_INLAY_HINT_RESOLVE: []const u8 = "inlayHint/resolve";
pub const METHOD_INLAY_HINT_REFRESH: []const u8 = "workspace/inlayHint/refresh";
pub const METHOD_INLINE_VALUE: []const u8 = "textDocument/inlineValue";
pub const METHOD_INLINE_VALUE_REFRESH: []const u8 = "workspace/inlineValue/refresh";
pub const METHOD_DOCUMENT_DIAGNOSTIC: []const u8 = "textDocument/diagnostic";
pub const METHOD_WORKSPACE_DIAGNOSTIC: []const u8 = "workspace/diagnostic";
pub const METHOD_WORKSPACE_DIAGNOSTIC_REFRESH: []const u8 = "workspace/diagnostic/refresh";
pub const METHOD_TYPE_HIERARCHY_PREPARE: []const u8 = "textDocument/prepareTypeHierarchy";
pub const METHOD_TYPE_HIERARCHY_SUPERTYPES: []const u8 = "typeHierarchy/supertypes";
pub const METHOD_TYPE_HIERARCHY_SUBTYPES: []const u8 = "typeHierarchy/subtypes";

/// Metadata descriptor for an LSP request method.
pub struct RequestSpec {
    kind: RequestKind,
    method: []const u8,
    direction: MessageDirection,
}

/// All 65 standard LSP request descriptors.
pub const ALL_REQUESTS: [65]RequestSpec = .{
    .{ kind: .Initialize, method: METHOD_INITIALIZE, direction: .ClientToServer },
    .{ kind: .Shutdown, method: METHOD_SHUTDOWN, direction: .ClientToServer },
    .{ kind: .ShowMessageRequest, method: METHOD_SHOW_MESSAGE_REQUEST, direction: .ServerToClient },
    .{ kind: .RegisterCapability, method: METHOD_REGISTER_CAPABILITY, direction: .ServerToClient },
    .{ kind: .UnregisterCapability, method: METHOD_UNREGISTER_CAPABILITY, direction: .ServerToClient },
    .{ kind: .Completion, method: METHOD_COMPLETION, direction: .ClientToServer },
    .{ kind: .ResolveCompletionItem, method: METHOD_RESOLVE_COMPLETION_ITEM, direction: .ClientToServer },
    .{ kind: .HoverRequest, method: METHOD_HOVER, direction: .ClientToServer },
    .{ kind: .SignatureHelpRequest, method: METHOD_SIGNATURE_HELP, direction: .ClientToServer },
    .{ kind: .GotoDeclaration, method: METHOD_GOTO_DECLARATION, direction: .ClientToServer },
    .{ kind: .GotoDefinition, method: METHOD_GOTO_DEFINITION, direction: .ClientToServer },
    .{ kind: .References, method: METHOD_REFERENCES, direction: .ClientToServer },
    .{ kind: .GotoTypeDefinition, method: METHOD_GOTO_TYPE_DEFINITION, direction: .ClientToServer },
    .{ kind: .GotoImplementation, method: METHOD_GOTO_IMPLEMENTATION, direction: .ClientToServer },
    .{ kind: .DocumentHighlightRequest, method: METHOD_DOCUMENT_HIGHLIGHT, direction: .ClientToServer },
    .{ kind: .DocumentSymbolRequest, method: METHOD_DOCUMENT_SYMBOL, direction: .ClientToServer },
    .{ kind: .WorkspaceSymbolRequest, method: METHOD_WORKSPACE_SYMBOL, direction: .ClientToServer },
    .{ kind: .WorkspaceSymbolResolve, method: METHOD_WORKSPACE_SYMBOL_RESOLVE, direction: .ClientToServer },
    .{ kind: .ExecuteCommand, method: METHOD_EXECUTE_COMMAND, direction: .ClientToServer },
    .{ kind: .WillSaveWaitUntil, method: METHOD_WILL_SAVE_WAIT_UNTIL, direction: .ClientToServer },
    .{ kind: .ApplyWorkspaceEdit, method: METHOD_APPLY_WORKSPACE_EDIT, direction: .ServerToClient },
    .{ kind: .WorkspaceConfiguration, method: METHOD_WORKSPACE_CONFIGURATION, direction: .ServerToClient },
    .{ kind: .CodeActionRequest, method: METHOD_CODE_ACTION, direction: .ClientToServer },
    .{ kind: .CodeActionResolveRequest, method: METHOD_CODE_ACTION_RESOLVE, direction: .ClientToServer },
    .{ kind: .CodeLensRequest, method: METHOD_CODE_LENS, direction: .ClientToServer },
    .{ kind: .CodeLensResolve, method: METHOD_CODE_LENS_RESOLVE, direction: .ClientToServer },
    .{ kind: .DocumentLinkRequest, method: METHOD_DOCUMENT_LINK, direction: .ClientToServer },
    .{ kind: .DocumentLinkResolve, method: METHOD_DOCUMENT_LINK_RESOLVE, direction: .ClientToServer },
    .{ kind: .Formatting, method: METHOD_FORMATTING, direction: .ClientToServer },
    .{ kind: .RangeFormatting, method: METHOD_RANGE_FORMATTING, direction: .ClientToServer },
    .{ kind: .OnTypeFormatting, method: METHOD_ON_TYPE_FORMATTING, direction: .ClientToServer },
    .{ kind: .LinkedEditingRange, method: METHOD_LINKED_EDITING_RANGE, direction: .ClientToServer },
    .{ kind: .Rename, method: METHOD_RENAME, direction: .ClientToServer },
    .{ kind: .DocumentColor, method: METHOD_DOCUMENT_COLOR, direction: .ClientToServer },
    .{ kind: .ColorPresentationRequest, method: METHOD_COLOR_PRESENTATION, direction: .ClientToServer },
    .{ kind: .FoldingRangeRequest, method: METHOD_FOLDING_RANGE, direction: .ClientToServer },
    .{ kind: .PrepareRenameRequest, method: METHOD_PREPARE_RENAME, direction: .ClientToServer },
    .{ kind: .InlineCompletionRequest, method: METHOD_INLINE_COMPLETION, direction: .ClientToServer },
    .{ kind: .WorkspaceFoldersRequest, method: METHOD_WORKSPACE_FOLDERS, direction: .ServerToClient },
    .{ kind: .WorkDoneProgressCreate, method: METHOD_WORK_DONE_PROGRESS_CREATE, direction: .ServerToClient },
    .{ kind: .SelectionRangeRequest, method: METHOD_SELECTION_RANGE, direction: .ClientToServer },
    .{ kind: .CallHierarchyPrepare, method: METHOD_CALL_HIERARCHY_PREPARE, direction: .ClientToServer },
    .{ kind: .CallHierarchyIncomingCalls, method: METHOD_CALL_HIERARCHY_INCOMING_CALLS, direction: .ClientToServer },
    .{ kind: .CallHierarchyOutgoingCalls, method: METHOD_CALL_HIERARCHY_OUTGOING_CALLS, direction: .ClientToServer },
    .{ kind: .SemanticTokensFullRequest, method: METHOD_SEMANTIC_TOKENS_FULL, direction: .ClientToServer },
    .{ kind: .SemanticTokensFullDeltaRequest, method: METHOD_SEMANTIC_TOKENS_FULL_DELTA, direction: .ClientToServer },
    .{ kind: .SemanticTokensRangeRequest, method: METHOD_SEMANTIC_TOKENS_RANGE, direction: .ClientToServer },
    .{ kind: .SemanticTokensRefresh, method: METHOD_SEMANTIC_TOKENS_REFRESH, direction: .ServerToClient },
    .{ kind: .CodeLensRefresh, method: METHOD_CODE_LENS_REFRESH, direction: .ServerToClient },
    .{ kind: .WillCreateFiles, method: METHOD_WILL_CREATE_FILES, direction: .ClientToServer },
    .{ kind: .WillRenameFiles, method: METHOD_WILL_RENAME_FILES, direction: .ClientToServer },
    .{ kind: .WillDeleteFiles, method: METHOD_WILL_DELETE_FILES, direction: .ClientToServer },
    .{ kind: .ShowDocument, method: METHOD_SHOW_DOCUMENT, direction: .ServerToClient },
    .{ kind: .MonikerRequest, method: METHOD_MONIKER, direction: .ClientToServer },
    .{ kind: .InlayHintRequest, method: METHOD_INLAY_HINT, direction: .ClientToServer },
    .{ kind: .InlayHintResolveRequest, method: METHOD_INLAY_HINT_RESOLVE, direction: .ClientToServer },
    .{ kind: .InlayHintRefreshRequest, method: METHOD_INLAY_HINT_REFRESH, direction: .ServerToClient },
    .{ kind: .InlineValueRequest, method: METHOD_INLINE_VALUE, direction: .ClientToServer },
    .{ kind: .InlineValueRefreshRequest, method: METHOD_INLINE_VALUE_REFRESH, direction: .ServerToClient },
    .{ kind: .DocumentDiagnosticRequest, method: METHOD_DOCUMENT_DIAGNOSTIC, direction: .ClientToServer },
    .{ kind: .WorkspaceDiagnosticRequest, method: METHOD_WORKSPACE_DIAGNOSTIC, direction: .ClientToServer },
    .{ kind: .WorkspaceDiagnosticRefresh, method: METHOD_WORKSPACE_DIAGNOSTIC_REFRESH, direction: .ServerToClient },
    .{ kind: .TypeHierarchyPrepare, method: METHOD_TYPE_HIERARCHY_PREPARE, direction: .ClientToServer },
    .{ kind: .TypeHierarchySupertypes, method: METHOD_TYPE_HIERARCHY_SUPERTYPES, direction: .ClientToServer },
    .{ kind: .TypeHierarchySubtypes, method: METHOD_TYPE_HIERARCHY_SUBTYPES, direction: .ClientToServer },
};

/// Looks up a standard LSP request descriptor by its JSON-RPC method string.
pub fn lookupRequest(method: []const u8): RequestSpec? {
    for (spec of ALL_REQUESTS) {
        if (std.mem.eql(u8, spec.method, method)) return spec;
    }
    return null;
}
