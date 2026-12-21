// LSP Client/Server Capabilities, Initialize, Registration, Watched Files, Goto & Workspace Params

const std = @import("std");
import { JsonValue } from "cap:json";
import { Uri } from "./uri.cp";
import {
    DocumentSelector,
    DynamicRegistrationClientCapabilities,
    Location,
    LocationLink,
    OneOf,
    PartialResultParams,
    PositionEncodingKind,
    StaticRegistrationOptions,
    StaticTextDocumentRegistrationOptions,
    TextDocumentPositionParams,
    TextDocumentRegistrationOptions,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
    WorkspaceEdit,
} from "./position.cp";
import { TraceValue } from "./trace.cp";
import { WindowClientCapabilities } from "./window.cp";
import { WorkspaceFolder, WorkspaceFoldersServerCapabilities } from "./workspace_folders.cp";
import {
    WorkspaceFileOperationsClientCapabilities,
    WorkspaceFileOperationsServerCapabilities,
} from "./file_operations.cp";
import { CompletionClientCapabilities, CompletionOptions } from "./completion.cp";
import { HoverClientCapabilities, HoverProviderCapability } from "./hover.cp";
import { SignatureHelpClientCapabilities, SignatureHelpOptions } from "./signature_help.cp";
import { DocumentHighlightClientCapabilities } from "./document_highlight.cp";
import { DocumentSymbolClientCapabilities } from "./document_symbols.cp";
import { WorkspaceSymbolClientCapabilities } from "./workspace_symbols.cp";
import { CodeActionClientCapabilities, CodeActionProviderCapability } from "./code_action.cp";
import {
    CodeLensClientCapabilities,
    CodeLensOptions,
    CodeLensWorkspaceClientCapabilities,
} from "./code_lens.cp";
import { DocumentLinkClientCapabilities, DocumentLinkOptions } from "./document_link.cp";
import { ColorProviderCapability, DocumentColorClientCapabilities } from "./color.cp";
import {
    DocumentFormattingClientCapabilities,
    DocumentOnTypeFormattingClientCapabilities,
    DocumentOnTypeFormattingOptions,
    DocumentRangeFormattingClientCapabilities,
} from "./formatting.cp";
import { RenameClientCapabilities, RenameOptions } from "./rename.cp";
import { FoldingRangeClientCapabilities, FoldingRangeProviderCapability } from "./folding_range.cp";
import {
    SelectionRangeClientCapabilities,
    SelectionRangeProviderCapability,
} from "./selection_range.cp";
import {
    CallHierarchyClientCapabilities,
    CallHierarchyServerCapability,
} from "./call_hierarchy.cp";
import { TypeHierarchyClientCapabilities } from "./type_hierarchy.cp";
import {
    SemanticTokensClientCapabilities,
    SemanticTokensServerCapabilities,
    SemanticTokensWorkspaceClientCapabilities,
} from "./semantic_tokens.cp";
import {
    InlayHintClientCapabilities,
    InlayHintServerCapabilities,
    InlayHintWorkspaceClientCapabilities,
} from "./inlay_hint.cp";
import {
    InlineValueClientCapabilities,
    InlineValueServerCapabilities,
    InlineValueWorkspaceClientCapabilities,
} from "./inline_value.cp";
import {
    InlineCompletionClientCapabilities,
    InlineCompletionOptions,
} from "./inline_completion.cp";
import {
    LinkedEditingRangeClientCapabilities,
    LinkedEditingRangeServerCapabilities,
} from "./linked_editing.cp";
import { MonikerClientCapabilities, MonikerServerCapabilities } from "./moniker.cp";
import { ReferenceClientCapabilities } from "./references.cp";
import {
    DiagnosticClientCapabilities,
    DiagnosticServerCapabilities,
} from "./document_diagnostic.cp";
import { DiagnosticWorkspaceClientCapabilities } from "./workspace_diagnostic.cp";
import {
    NotebookDocumentClientCapabilities,
    NotebookDocumentSyncOptions,
    NotebookDocumentSyncRegistrationOptions,
} from "./notebook.cp";
import {
    PublishDiagnosticsClientCapabilities,
    TextDocumentSyncCapability,
    TextDocumentSyncClientCapabilities,
} from "./text_sync.cp";
import {
    JsonObjectBuilder,
    jsonI32,
    jsonU32,
    jsonStr,
    jsonBool,
    jsonArray,
    getRequiredStr,
    getOptStr,
    getOptU32,
    getRequiredBool,
    getOptBool,
} from "./json_helpers.cp";

pub type DidChangeConfigurationClientCapabilities = DynamicRegistrationClientCapabilities;
pub type ExecuteCommandClientCapabilities = DynamicRegistrationClientCapabilities;
pub type Pattern = []const u8;

/// Information about the client.
pub struct ClientInfo {
    name: []const u8 = "",
    version: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("name", _.name);
        try b.putOptStr("version", _.version);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): ClientInfo! {
        return ClientInfo{
            name: try getRequiredStr(val, "name"),
            version: getOptStr(val, "version"),
        };
    }
}

/// Information about the server.
pub struct ServerInfo {
    name: []const u8 = "",
    version: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("name", _.name);
        try b.putOptStr("version", _.version);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): ServerInfo! {
        return ServerInfo{
            name: try getRequiredStr(val, "name"),
            version: getOptStr(val, "version"),
        };
    }
}

/// Parameters for the `initialized` notification.
pub struct InitializedParams {}

/// Error payload for `initialize` request failure.
pub struct InitializeError {
    retry: bool = false,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putBool("retry", _.retry);
        return b.build();
    }
}

/// Generic options with work done progress.
pub struct GenericOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Generic registration options.
pub struct GenericRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions = .{},
    options: GenericOptions = .{},
    static_registration_options: StaticRegistrationOptions = .{},
}

/// Generic request parameters.
pub struct GenericParams {
    text_document_position_params: TextDocumentPositionParams = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// Goto capability (declaration, definition, typeDefinition, implementation).
pub struct GotoCapability {
    dynamic_registration: bool? = null,
    link_support: bool? = null,
}

/// Resource operation kinds supported by the client.
pub enum ResourceOperationKind {
    Create,
    Rename,
    Delete,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Create => "create",
            .Rename => "rename",
            .Delete => "delete",
        };
    }

    pub static fn fromStr(s: []const u8): ResourceOperationKind! {
        if (std.mem.eql(u8, s, "create")) return .Create;
        if (std.mem.eql(u8, s, "rename")) return .Rename;
        if (std.mem.eql(u8, s, "delete")) return .Delete;
        return error.InvalidVariant;
    }
}

/// Failure handling strategy for workspace edits.
pub enum FailureHandlingKind {
    Abort,
    Transactional,
    TextOnlyTransactional,
    Undo,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Abort => "abort",
            .Transactional => "transactional",
            .TextOnlyTransactional => "textOnlyTransactional",
            .Undo => "undo",
        };
    }
}

/// Change annotation support inside `WorkspaceEditClientCapabilities`.
pub struct ChangeAnnotationWorkspaceEditClientCapabilities {
    groups_on_label: bool? = null,
}

/// Capabilities specific to `WorkspaceEdit`.
pub struct WorkspaceEditClientCapabilities {
    document_changes: bool? = null,
    resource_operations: ([]const ResourceOperationKind)? = null,
    failure_handling: FailureHandlingKind? = null,
    normalizes_line_endings: bool? = null,
    change_annotation_support: ChangeAnnotationWorkspaceEditClientCapabilities? = null,
}

/// Client capabilities for `workspace/didChangeWatchedFiles`.
pub struct DidChangeWatchedFilesClientCapabilities {
    dynamic_registration: bool? = null,
    relative_pattern_support: bool? = null,
}

/// Workspace specific client capabilities.
pub struct WorkspaceClientCapabilities {
    apply_edit: bool? = null,
    workspace_edit: WorkspaceEditClientCapabilities? = null,
    did_change_configuration: DidChangeConfigurationClientCapabilities? = null,
    did_change_watched_files: DidChangeWatchedFilesClientCapabilities? = null,
    symbol: WorkspaceSymbolClientCapabilities? = null,
    execute_command: ExecuteCommandClientCapabilities? = null,
    workspace_folders: bool? = null,
    configuration: bool? = null,
    semantic_tokens: SemanticTokensWorkspaceClientCapabilities? = null,
    code_lens: CodeLensWorkspaceClientCapabilities? = null,
    file_operations: WorkspaceFileOperationsClientCapabilities? = null,
    inline_value: InlineValueWorkspaceClientCapabilities? = null,
    inlay_hint: InlayHintWorkspaceClientCapabilities? = null,
    diagnostic: DiagnosticWorkspaceClientCapabilities? = null,
}

/// Text document specific client capabilities.
pub struct TextDocumentClientCapabilities {
    synchronization: TextDocumentSyncClientCapabilities? = null,
    completion: CompletionClientCapabilities? = null,
    hover: HoverClientCapabilities? = null,
    signature_help: SignatureHelpClientCapabilities? = null,
    references: ReferenceClientCapabilities? = null,
    document_highlight: DocumentHighlightClientCapabilities? = null,
    document_symbol: DocumentSymbolClientCapabilities? = null,
    formatting: DocumentFormattingClientCapabilities? = null,
    range_formatting: DocumentRangeFormattingClientCapabilities? = null,
    on_type_formatting: DocumentOnTypeFormattingClientCapabilities? = null,
    declaration: GotoCapability? = null,
    definition: GotoCapability? = null,
    type_definition: GotoCapability? = null,
    implementation: GotoCapability? = null,
    code_action: CodeActionClientCapabilities? = null,
    code_lens: CodeLensClientCapabilities? = null,
    document_link: DocumentLinkClientCapabilities? = null,
    color_provider: DocumentColorClientCapabilities? = null,
    rename: RenameClientCapabilities? = null,
    publish_diagnostics: PublishDiagnosticsClientCapabilities? = null,
    folding_range: FoldingRangeClientCapabilities? = null,
    selection_range: SelectionRangeClientCapabilities? = null,
    linked_editing_range: LinkedEditingRangeClientCapabilities? = null,
    call_hierarchy: CallHierarchyClientCapabilities? = null,
    semantic_tokens: SemanticTokensClientCapabilities? = null,
    moniker: MonikerClientCapabilities? = null,
    type_hierarchy: TypeHierarchyClientCapabilities? = null,
    inline_value: InlineValueClientCapabilities? = null,
    inlay_hint: InlayHintClientCapabilities? = null,
    diagnostic: DiagnosticClientCapabilities? = null,
    inline_completion: InlineCompletionClientCapabilities? = null,
}

/// Regular expressions client capabilities (@since 3.16.0).
pub struct RegularExpressionsClientCapabilities {
    engine: []const u8 = "",
    version: ([]const u8)? = null,
}

/// Markdown parser client capabilities (@since 3.16.0).
pub struct MarkdownClientCapabilities {
    parser: []const u8 = "",
    version: ([]const u8)? = null,
    allowed_tags: ([]const []const u8)? = null,
}

/// Stale request support client capabilities (@since 3.17.0).
pub struct StaleRequestSupportClientCapabilities {
    cancel: bool = false,
    retry_on_content_modified: []const []const u8 = &.{},
}

/// General client capabilities.
pub struct GeneralClientCapabilities {
    regular_expressions: RegularExpressionsClientCapabilities? = null,
    markdown: MarkdownClientCapabilities? = null,
    stale_request_support: StaleRequestSupportClientCapabilities? = null,
    position_encodings: ([]const PositionEncodingKind)? = null,
}

/// Top-level client capabilities.
pub struct ClientCapabilities {
    workspace: WorkspaceClientCapabilities? = null,
    text_document: TextDocumentClientCapabilities? = null,
    notebook_document: NotebookDocumentClientCapabilities? = null,
    window: WindowClientCapabilities? = null,
    general: GeneralClientCapabilities? = null,
    offset_encoding: ([]const []const u8)? = null,
    experimental: JsonValue? = null,
}

/// Parameters for `initialize` request.
pub struct InitializeParams {
    process_id: u32? = null,
    root_path: ([]const u8)? = null,
    root_uri: Uri? = null,
    initialization_options: JsonValue? = null,
    capabilities: ClientCapabilities = .{},
    trace: TraceValue? = null,
    workspace_folders: ([]const WorkspaceFolder)? = null,
    client_info: ClientInfo? = null,
    locale: ([]const u8)? = null,
    work_done_progress_params: WorkDoneProgressParams = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putOptU32("processId", _.process_id);
        try b.putOptStr("rootPath", _.root_path);
        if (ru := _.root_uri) {
            try b.put("rootUri", ru.toJson());
        }
        try b.putOptJson("initializationOptions", _.initialization_options);
        let caps_b = JsonObjectBuilder.init(allocator);
        try b.put("capabilities", try caps_b.build());
        if (tr := _.trace) {
            try b.put("trace", tr.toJson());
        }
        if (wfs := _.workspace_folders) {
            let arr = try unsafe { allocator.alloc(JsonValue, wfs.len) };
            let i: usize = 0;
            while (i < wfs.len) {
                arr[i] = try wfs[i].toJson(allocator);
                i += 1;
            }
            try b.put("workspaceFolders", jsonArray(arr));
        }
        if (ci := _.client_info) {
            try b.put("clientInfo", try ci.toJson(allocator));
        }
        try b.putOptStr("locale", _.locale);
        return b.build();
    }
}

/// Execute command server options.
pub struct ExecuteCommandOptions {
    commands: []const []const u8 = &.{},
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Execute command registration options.
pub struct ExecuteCommandRegistrationOptions {
    commands: []const []const u8 = &.{},
    execute_command_options: ExecuteCommandOptions = .{},
}

/// Server capability for `textDocument/implementation`.
pub union(enum) ImplementationProviderCapability {
    Simple: bool,
    Options: StaticTextDocumentRegistrationOptions,
}

/// Server capability for `textDocument/typeDefinition`.
pub union(enum) TypeDefinitionProviderCapability {
    Simple: bool,
    Options: StaticTextDocumentRegistrationOptions,
}

/// Declaration options.
pub struct DeclarationOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Declaration registration options.
pub struct DeclarationRegistrationOptions {
    declaration_options: DeclarationOptions = .{},
    text_document_registration_options: TextDocumentRegistrationOptions = .{},
    static_registration_options: StaticRegistrationOptions = .{},
}

/// Server capability for `textDocument/declaration`.
pub union(enum) DeclarationCapability {
    Simple: bool,
    RegistrationOptions: DeclarationRegistrationOptions,
    Options: DeclarationOptions,
}

/// Document formatting server options.
pub struct DocumentFormattingOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Document range formatting server options.
pub struct DocumentRangeFormattingOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Goto definition server options.
pub struct DefinitionOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Document symbol server options.
pub struct DocumentSymbolOptions {
    label: ([]const u8)? = null,
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// References server options.
pub struct ReferencesOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Document highlight server options.
pub struct DocumentHighlightOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Workspace symbol server options.
pub struct WorkspaceSymbolOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
    resolve_provider: bool? = null,
}

/// Workspace specific server capabilities.
pub struct WorkspaceServerCapabilities {
    workspace_folders: WorkspaceFoldersServerCapabilities? = null,
    file_operations: WorkspaceFileOperationsServerCapabilities? = null,
}

/// Top-level server capabilities returned in `InitializeResult`.
pub struct ServerCapabilities {
    position_encoding: PositionEncodingKind? = null,
    text_document_sync: TextDocumentSyncCapability? = null,
    notebook_document_sync: OneOf(NotebookDocumentSyncOptions, NotebookDocumentSyncRegistrationOptions)? = null,
    selection_range_provider: SelectionRangeProviderCapability? = null,
    hover_provider: HoverProviderCapability? = null,
    completion_provider: CompletionOptions? = null,
    signature_help_provider: SignatureHelpOptions? = null,
    definition_provider: OneOf(bool, DefinitionOptions)? = null,
    type_definition_provider: TypeDefinitionProviderCapability? = null,
    implementation_provider: ImplementationProviderCapability? = null,
    references_provider: OneOf(bool, ReferencesOptions)? = null,
    document_highlight_provider: OneOf(bool, DocumentHighlightOptions)? = null,
    document_symbol_provider: OneOf(bool, DocumentSymbolOptions)? = null,
    workspace_symbol_provider: OneOf(bool, WorkspaceSymbolOptions)? = null,
    code_action_provider: CodeActionProviderCapability? = null,
    code_lens_provider: CodeLensOptions? = null,
    document_formatting_provider: OneOf(bool, DocumentFormattingOptions)? = null,
    document_range_formatting_provider: OneOf(bool, DocumentRangeFormattingOptions)? = null,
    document_on_type_formatting_provider: DocumentOnTypeFormattingOptions? = null,
    rename_provider: OneOf(bool, RenameOptions)? = null,
    document_link_provider: DocumentLinkOptions? = null,
    color_provider: ColorProviderCapability? = null,
    folding_range_provider: FoldingRangeProviderCapability? = null,
    declaration_provider: DeclarationCapability? = null,
    execute_command_provider: ExecuteCommandOptions? = null,
    workspace: WorkspaceServerCapabilities? = null,
    call_hierarchy_provider: CallHierarchyServerCapability? = null,
    semantic_tokens_provider: SemanticTokensServerCapabilities? = null,
    moniker_provider: OneOf(bool, MonikerServerCapabilities)? = null,
    linked_editing_range_provider: LinkedEditingRangeServerCapabilities? = null,
    inline_value_provider: OneOf(bool, InlineValueServerCapabilities)? = null,
    inlay_hint_provider: OneOf(bool, InlayHintServerCapabilities)? = null,
    diagnostic_provider: DiagnosticServerCapabilities? = null,
    inline_completion_provider: OneOf(bool, InlineCompletionOptions)? = null,
    experimental: JsonValue? = null,
}

/// Result of the `initialize` request.
pub struct InitializeResult {
    capabilities: ServerCapabilities = .{},
    server_info: ServerInfo? = null,
    offset_encoding: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        let cb = JsonObjectBuilder.init(allocator);
        if (pe := _.capabilities.position_encoding) {
            try cb.put("positionEncoding", pe.toJson());
        }
        if (hp := _.capabilities.hover_provider) {
            switch (hp) {
                .Simple s => try cb.putBool("hoverProvider", s),
                .Options => {
                    let ob = JsonObjectBuilder.init(allocator);
                    try cb.put("hoverProvider", try ob.build());
                },
            }
        }
        if (dp := _.capabilities.definition_provider) {
            switch (dp) {
                .Left s => try cb.putBool("definitionProvider", s),
                .Right => {
                    let ob = JsonObjectBuilder.init(allocator);
                    try cb.put("definitionProvider", try ob.build());
                },
            }
        }
        try b.put("capabilities", try cb.build());
        if (si := _.server_info) {
            try b.put("serverInfo", try si.toJson(allocator));
        }
        try b.putOptStr("offsetEncoding", _.offset_encoding);
        return b.build();
    }
}

/// General parameters to register for a capability.
pub struct Registration {
    id: []const u8 = "",
    method: []const u8 = "",
    register_options: JsonValue? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("id", _.id);
        try b.putStr("method", _.method);
        try b.putOptJson("registerOptions", _.register_options);
        return b.build();
    }
}

/// Parameters for `client/registerCapability`.
pub struct RegistrationParams {
    registrations: []const Registration = &.{},
}

/// General parameters to unregister a capability.
pub struct Unregistration {
    id: []const u8 = "",
    method: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("id", _.id);
        try b.putStr("method", _.method);
        return b.build();
    }
}

/// Parameters for `client/unregisterCapability`.
pub struct UnregistrationParams {
    unregisterations: []const Unregistration = &.{},
}

/// Parameters for `workspace/didChangeConfiguration`.
pub struct DidChangeConfigurationParams {
    settings: JsonValue = .{},
}

/// Configuration item for `workspace/configuration`.
pub struct ConfigurationItem {
    scope_uri: Uri? = null,
    section: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        if (su := _.scope_uri) {
            try b.put("scopeUri", su.toJson());
        }
        try b.putOptStr("section", _.section);
        return b.build();
    }
}

/// Parameters for `workspace/configuration`.
pub struct ConfigurationParams {
    items: []const ConfigurationItem = &.{},
}

/// The file event type.
pub struct FileChangeType {
    value: i32 = 1,

    pub const CREATED: FileChangeType = .{ value: 1 };
    pub const CHANGED: FileChangeType = .{ value: 2 };
    pub const DELETED: FileChangeType = .{ value: 3 };

    pub fn eql(other: FileChangeType): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }
}

/// An event describing a file change.
pub struct FileEvent {
    uri: Uri = .{},
    typ: FileChangeType = FileChangeType.CHANGED,

    pub static fn new(uri: Uri, typ: FileChangeType): FileEvent {
        return FileEvent{ uri: uri, typ: typ };
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("uri", _.uri.toJson());
        try b.put("type", _.typ.toJson());
        return b.build();
    }
}

/// Parameters for `workspace/didChangeWatchedFiles`.
pub struct DidChangeWatchedFilesParams {
    changes: []const FileEvent = &.{},
}

/// Bitflag watch kind for `FileSystemWatcher`.
pub struct WatchKind {
    bits: u8 = 7,

    pub const CREATE: WatchKind = .{ bits: 1 };
    pub const CHANGE: WatchKind = .{ bits: 2 };
    pub const DELETE: WatchKind = .{ bits: 4 };
    pub const ALL: WatchKind = .{ bits: 7 };

    pub static fn fromBits(b: u8): WatchKind? {
        if ((b & ~@as(u8, 7)) != 0) return null;
        return WatchKind{ bits: b };
    }

    pub fn contains(other: WatchKind): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn unionWith(other: WatchKind): WatchKind {
        return WatchKind{ bits: _.bits | other.bits };
    }
}

/// Relative glob pattern (@since 3.17.0).
pub struct RelativePattern {
    base_uri: OneOf(WorkspaceFolder, Uri) = .{ Right: .{} },
    pattern: Pattern = "",
}

/// Glob pattern: either a plain pattern string or a `RelativePattern` (@since 3.17.0).
pub union(enum) GlobPattern {
    String: Pattern,
    Relative: RelativePattern,
}

/// File system watcher specification.
pub struct FileSystemWatcher {
    glob_pattern: GlobPattern = .{ String: "" },
    kind: WatchKind? = null,
}

/// Registration options for `workspace/didChangeWatchedFiles`.
pub struct DidChangeWatchedFilesRegistrationOptions {
    watchers: []const FileSystemWatcher = &.{},
}

/// Parameters for `textDocument/definition` (and declaration / typeDefinition / implementation).
pub struct GotoDefinitionParams {
    text_document_position_params: TextDocumentPositionParams = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

pub type GotoDeclarationParams = GotoDefinitionParams;
pub type GotoTypeDefinitionParams = GotoDefinitionParams;
pub type GotoImplementationParams = GotoDefinitionParams;

/// Response for goto definition / declaration / typeDefinition / implementation.
pub union(enum) GotoDefinitionResponse {
    Scalar: Location,
    Array: []const Location,
    Link: []const LocationLink,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .Scalar loc => loc.toJson(allocator),
            .Array locs => {
                let arr = try unsafe { allocator.alloc(JsonValue, locs.len) };
                let i: usize = 0;
                while (i < locs.len) {
                    arr[i] = try locs[i].toJson(allocator);
                    i += 1;
                }
                return jsonArray(arr);
            },
            .Link links => {
                let arr = try unsafe { allocator.alloc(JsonValue, links.len) };
                let i: usize = 0;
                while (i < links.len) {
                    arr[i] = try links[i].toJson(allocator);
                    i += 1;
                }
                return jsonArray(arr);
            },
        };
    }
}

pub type GotoDeclarationResponse = GotoDefinitionResponse;
pub type GotoTypeDefinitionResponse = GotoDefinitionResponse;
pub type GotoImplementationResponse = GotoDefinitionResponse;

/// Parameters for `workspace/executeCommand`.
pub struct ExecuteCommandParams {
    command: []const u8 = "",
    arguments: []const JsonValue = &.{},
    work_done_progress_params: WorkDoneProgressParams = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("command", _.command);
        let arr = try unsafe { allocator.alloc(JsonValue, _.arguments.len) };
        let i: usize = 0;
        while (i < _.arguments.len) {
            arr[i] = _.arguments[i];
            i += 1;
        }
        try b.put("arguments", jsonArray(arr));
        return b.build();
    }
}

/// Parameters for `workspace/applyEdit`.
pub struct ApplyWorkspaceEditParams {
    label: ([]const u8)? = null,
    edit: WorkspaceEdit = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putOptStr("label", _.label);
        try b.put("edit", try _.edit.toJson(allocator));
        return b.build();
    }
}

/// Response for `workspace/applyEdit`.
pub struct ApplyWorkspaceEditResponse {
    applied: bool = false,
    failure_reason: ([]const u8)? = null,
    failed_change: u32? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putBool("applied", _.applied);
        try b.putOptStr("failureReason", _.failure_reason);
        try b.putOptU32("failedChange", _.failed_change);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): ApplyWorkspaceEditResponse! {
        return ApplyWorkspaceEditResponse{
            applied: try getRequiredBool(val, "applied"),
            failure_reason: getOptStr(val, "failureReason"),
            failed_change: getOptU32(val, "failedChange"),
        };
    }
}
