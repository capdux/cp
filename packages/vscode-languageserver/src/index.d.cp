// Type definitions for CP

import { Position, Range, TextEdit, TextDocumentContentChangeEvent as DocChangeEvent, TextDocument } from "../../vscode-languageserver-textdocument/src/index.cp";
import { DocumentUri, TextDocumentItem, TextDocumentSyncKind, TextDocumentSaveReason } from "../../vscode-languageserver-protocol/src/index.cp";
export error TextDocumentsError { DocumentNotFound, DocumentAlreadyOpen, OutOfMemory }

export enum TextDocumentEventKind {
    didOpen,
    didChangeContent,
    willSave,
    didSave,
    didClose
}

export class TextDocumentChangeEvent {
    uri: DocumentUri,
    version: i32,
    kind: TextDocumentEventKind,
    reason: u8?,
}

export class StoredDocument {
    uri_owned: []u8,
    doc: TextDocument,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export class TextDocuments {
    allocator: std.mem.Allocator,
    entries: std.ArrayList(StoredDocument),
    events: std.ArrayList(TextDocumentChangeEvent),
    sync_kind: u8,
    record_events: bool,
    fn init(allocator: std.mem.Allocator): TextDocuments;
    fn initWithSyncKind(allocator: std.mem.Allocator, sync_kind: u8): TextDocuments;
    fn deinit(_: auto);
    fn count(): usize;
    fn findIndex(uri: DocumentUri): usize?;
    fn get(_: auto, uri: DocumentUri): (&mut TextDocument)?;
    fn contains(uri: DocumentUri): bool;
    fn keys(alloc: std.mem.Allocator): ![]&[]u8;
    fn didOpen(_: auto, item: TextDocumentItem): !void;
    fn didChange(_: auto, uri: DocumentUri, version: i32, changes: &[]DocChangeEvent): !void;
    fn willSave(_: auto, uri: DocumentUri, reason: u8): !void;
    fn didSave(_: auto, uri: DocumentUri, saved_text: (&[]u8)?): !void;
    fn didClose(_: auto, uri: DocumentUri): !void;
    fn eventCount(): usize;
    fn clearEvents(_: auto);
    fn applyEditsToDocument(_: auto, alloc: std.mem.Allocator, uri: DocumentUri, edits: &[]TextEdit): ![]u8;
}

import { SemanticTokens, SemanticTokensEdit, SemanticTokensDelta } from "../../vscode-languageserver-protocol/src/index.cp";
export class OwnedSemanticTokens {
    resultId: []u8,
    data: []u32,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn asProtocol(): SemanticTokens;
}

export class OwnedSemanticTokensEdit {
    start: u32,
    deleteCount: u32,
    data: []u32,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn asProtocol(): SemanticTokensEdit;
}

export class OwnedSemanticTokensDelta {
    resultId: []u8,
    edits: []OwnedSemanticTokensEdit,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export union SemanticTokensBuildResult {
    full: OwnedSemanticTokens,
    delta: OwnedSemanticTokensDelta,
    fn deinit(_: auto);
}

export class SemanticTokensBuilder {
    allocator: std.mem.Allocator,
    id_counter: u64,
    prev_line: u32,
    prev_char: u32,
    data: std.ArrayList(u32),
    prev_result_id: ([]u8)?,
    prev_data: ([]u32)?,
    fn init(allocator: std.mem.Allocator): SemanticTokensBuilder;
    fn deinit(_: auto);
    fn initialize(_: auto);
    fn push(_: auto, line: u32, char: u32, length: u32, token_type: u32, token_modifiers: u32): !void;
    fn pushEncoded(_: auto, encoded: &[]u32): !void;
    fn tokenCount(): usize;
    fn previousResult(_: auto, id: &[]u8): !void;
    fn nextId(_: auto): ![]u8;
    fn build(_: auto): !OwnedSemanticTokens;
    fn canBuildEdits(): bool;
    fn buildEdits(_: auto): !SemanticTokensBuildResult;
}

import { ProgressToken, CancellationToken, CancellationTokenSource, WorkDoneProgress, WorkDoneProgressBegin, WorkDoneProgressReport, WorkDoneProgressEnd, encodeLspNotification, writeJsonEscaped } from "../../vscode-languageserver-protocol/src/index.cp";
export enum ProgressState {
    idle,
    active,
    ended,
    cancelled
}

export class ProgressNotificationRecord {
    token: ProgressToken,
    payload_json: []u8,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export class WorkDoneProgressReporter {
    allocator: std.mem.Allocator,
    token: ProgressToken,
    state: ProgressState,
    cancellable: bool,
    last_percentage: u32?,
    cancellation: CancellationTokenSource,
    notifications: std.ArrayList(ProgressNotificationRecord),
    fn init(allocator: std.mem.Allocator, token: ProgressToken): WorkDoneProgressReporter;
    fn deinit(_: auto);
    fn recordProgress(_: auto, value_json: &[]u8): !void;
    fn begin(_: auto, title: &[]u8, percentage: u32?, message: (&[]u8)?, cancellable: bool?): !void;
    fn report(_: auto, percentage: u32?, message: (&[]u8)?, cancellable: bool?): !void;
    fn done(_: auto, message: (&[]u8)?): !void;
    fn cancel(_: auto);
    fn isCancelled(): bool;
    fn notificationCount(): usize;
    fn encodeLastFrame(alloc: std.mem.Allocator): ([]u8)?;
}

export class ResultProgressReporter {
    allocator: std.mem.Allocator,
    token: ProgressToken,
    chunks: std.ArrayList([]u8),
    fn init(allocator: std.mem.Allocator, token: ProgressToken): ResultProgressReporter;
    fn deinit(_: auto);
    fn report(_: auto, value_json: &[]u8): !void;
    fn count(): usize;
}

export class ProgressManager {
    allocator: std.mem.Allocator,
    next_token_id: i64,
    reporters: std.ArrayList(WorkDoneProgressReporter),
    fn init(allocator: std.mem.Allocator): ProgressManager;
    fn deinit(_: auto);
    fn createWorkDoneProgress(_: auto): !&mut WorkDoneProgressReporter;
    fn attachWorkDoneProgress(_: auto, token: ProgressToken): !&mut WorkDoneProgressReporter;
    fn cancelByToken(_: auto, token: ProgressToken): bool;
    fn activeCount(): usize;
}

import { TextDocument, TextDocumentContentChangeEvent as DocChangeEvent } from "../../vscode-languageserver-textdocument/src/index.cp";
import { URI, DocumentUri, NotebookCell, NotebookCellKind, NotebookDocument, ExecutionSummary, TextDocumentItem } from "../../vscode-languageserver-protocol/src/index.cp";
export error NotebookError { NotebookNotFound, CellNotFound, OutOfMemory }

export enum NotebookEventKind {
    didOpen,
    didChange,
    didSave,
    didClose
}

export class NotebookEvent {
    uri: URI,
    version: i32,
    kind: NotebookEventKind,
}

export class StoredNotebookCell {
    kind: u8,
    document_uri: []u8,
    execution_summary: ExecutionSummary?,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn asProtocol(): NotebookCell;
}

export class StoredNotebook {
    uri: []u8,
    notebook_type: []u8,
    version: i32,
    cells: std.ArrayList(StoredNotebookCell),
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn cellCount(): usize;
    fn findCellIndex(cell_doc_uri: DocumentUri): usize?;
}

export class StoredCellTextDocument {
    uri: []u8,
    notebook_uri: []u8,
    doc: TextDocument,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export class NotebookCellChangeSpec {
    start: u32,
    delete_count: u32,
    added_cells: &[]NotebookCell,
    added_docs: &[]TextDocumentItem,
    closed_uris: &[]DocumentUri,
}

export class NotebookDocuments {
    allocator: std.mem.Allocator,
    notebooks: std.ArrayList(StoredNotebook),
    cell_docs: std.ArrayList(StoredCellTextDocument),
    events: std.ArrayList(NotebookEvent),
    fn init(allocator: std.mem.Allocator): NotebookDocuments;
    fn deinit(_: auto);
    fn notebookCount(): usize;
    fn cellDocumentCount(): usize;
    fn findNotebookIndex(uri: URI): usize?;
    fn findCellDocIndex(cell_uri: DocumentUri): usize?;
    fn getNotebookDocument(_: auto, uri: URI): (&mut StoredNotebook)?;
    fn getCellTextDocument(_: auto, cell_uri: DocumentUri): (&mut TextDocument)?;
    fn findNotebookDocumentForCell(_: auto, cell_uri: DocumentUri): (&mut StoredNotebook)?;
    fn open(_: auto, uri: URI, notebook_type: &[]u8, version: i32, cells: &[]NotebookCell, cell_text_docs: &[]TextDocumentItem): !void;
    fn applyCellStructureChange(_: auto, uri: URI, version: i32, spec: NotebookCellChangeSpec): !void;
    fn updateCellText(_: auto, cell_uri: DocumentUri, version: i32, changes: &[]DocChangeEvent): !void;
    fn save(_: auto, uri: URI): !void;
    fn close(_: auto, uri: URI): !void;
    fn eventCount(): usize;
}

import { eqIgnoreCase } from "cap:ascii";
import { MessageType, TraceValue, Registration, Unregistration, ShowMessageParams, LogMessageParams, ShowMessageNotification, LogMessageNotification, TelemetryEventNotification, LogTraceNotification, ShowDocumentRequest, ConfigurationRequest, ConfigurationItem, WorkspaceFoldersRequest, ApplyWorkspaceEditRequest, RegistrationRequest, UnregistrationRequest, CodeLensRefreshRequest, SemanticTokensRefreshRequest, InlineValueRefreshRequest, InlayHintRefreshRequest, DiagnosticRefreshRequest, FoldingRangeRefreshRequest, TextDocumentContentRefreshRequest, encodeLspNotification, encodeLspRequest, writeJsonEscaped } from "../../vscode-languageserver-protocol/src/index.cp";
export class OutgoingMessage {
    method: []u8,
    frame: []u8,
    is_request: bool,
    request_id: i64?,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export class MessageQueue {
    allocator: std.mem.Allocator,
    next_id: i64,
    messages: std.ArrayList(OutgoingMessage),
    fn init(allocator: std.mem.Allocator): MessageQueue;
    fn deinit(_: auto);
    fn sendNotification(_: auto, method: &[]u8, params_json: (&[]u8)?): !void;
    fn sendRequest(_: auto, method: &[]u8, params_json: (&[]u8)?): !i64;
    fn count(): usize;
    fn last(_: auto): (&OutgoingMessage)?;
    fn clear(_: auto);
}

export class TrackedError {
    message: []u8,
    count: u32,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export class ErrorMessageTracker {
    allocator: std.mem.Allocator,
    entries: std.ArrayList(TrackedError),
    fn init(allocator: std.mem.Allocator): ErrorMessageTracker;
    fn deinit(_: auto);
    fn add(_: auto, message: &[]u8): !void;
    fn uniqueCount(): usize;
    fn occurrenceCount(message: &[]u8): u32;
    fn sendErrors(_: auto, queue: &mut MessageQueue): !void;
}

export class BulkRegistrationEntry {
    id: []u8,
    method: []u8,
    options_json: ([]u8)?,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export class BulkRegistration {
    allocator: std.mem.Allocator,
    entries: std.ArrayList(BulkRegistrationEntry),
    seq: u64,
    fn create(allocator: std.mem.Allocator): BulkRegistration;
    fn deinit(_: auto);
    fn add(_: auto, method: &[]u8, options_json: (&[]u8)?): !&[]u8;
    fn count(): usize;
    fn toRegisterParamsJson(alloc: std.mem.Allocator): ![]u8;
    fn toUnregisterParamsJson(alloc: std.mem.Allocator): ![]u8;
}

export class RemoteConsole {
    allocator: std.mem.Allocator,
    queue: &mut MessageQueue,
    fn init(allocator: std.mem.Allocator, queue: &mut MessageQueue): RemoteConsole;
    fn send(_: auto, msg_type: u8, message: &[]u8): !void;
    fn errLog(_: auto, message: &[]u8): !void;
    fn warn(_: auto, message: &[]u8): !void;
    fn info(_: auto, message: &[]u8): !void;
    fn log(_: auto, message: &[]u8): !void;
    fn debug(_: auto, message: &[]u8): !void;
}

export class RemoteWindow {
    allocator: std.mem.Allocator,
    queue: &mut MessageQueue,
    fn init(allocator: std.mem.Allocator, queue: &mut MessageQueue): RemoteWindow;
    fn sendShow(_: auto, msg_type: u8, message: &[]u8): !void;
    fn showErrorMessage(_: auto, message: &[]u8): !void;
    fn showWarningMessage(_: auto, message: &[]u8): !void;
    fn showInformationMessage(_: auto, message: &[]u8): !void;
    fn showDocument(_: auto, uri: &[]u8, external: bool, take_focus: bool): !i64;
}

export class RemoteTelemetry {
    queue: &mut MessageQueue,
    fn init(queue: &mut MessageQueue): RemoteTelemetry;
    fn logEvent(_: auto, payload_json: &[]u8): !void;
}

export class RemoteTracer {
    allocator: std.mem.Allocator,
    queue: &mut MessageQueue,
    trace_level: &[]u8,
    fn init(allocator: std.mem.Allocator, queue: &mut MessageQueue): RemoteTracer;
    fn setTrace(_: auto, value: &[]u8);
    fn log(_: auto, message: &[]u8, verbose: (&[]u8)?): !void;
}

export class RemoteClient {
    allocator: std.mem.Allocator,
    queue: &mut MessageQueue,
    fn init(allocator: std.mem.Allocator, queue: &mut MessageQueue): RemoteClient;
    fn register(_: auto, bulk: &BulkRegistration): !i64;
    fn unregister(_: auto, bulk: &BulkRegistration): !i64;
}

export class RemoteWorkspace {
    allocator: std.mem.Allocator,
    queue: &mut MessageQueue,
    fn init(allocator: std.mem.Allocator, queue: &mut MessageQueue): RemoteWorkspace;
    fn getWorkspaceFolders(_: auto): !i64;
    fn getConfiguration(_: auto, items: &[]ConfigurationItem): !i64;
    fn applyEdit(_: auto, edit_json: &[]u8): !i64;
    fn refreshCodeLenses(_: auto): !i64;
    fn refreshSemanticTokens(_: auto): !i64;
    fn refreshInlineValues(_: auto): !i64;
    fn refreshInlayHints(_: auto): !i64;
    fn refreshDiagnostics(_: auto): !i64;
    fn refreshFoldingRanges(_: auto): !i64;
    fn refreshTextDocumentContent(_: auto, uri: &[]u8): !i64;
}

import { LSPErrorCodes, ServerCapabilities, ClientCapabilities, InitializeParams, InitializeResult, ServerInfo, Diagnostic, PublishDiagnosticsParams, PublishDiagnosticsNotification, InitializeRequest, InitializedNotification, ShutdownRequest, ExitNotification, SetTraceNotification, CancelNotification, CompletionRequest, HoverRequest, DefinitionRequest, ReferencesRequest, DocumentSymbolRequest, CodeActionRequest, DocumentFormattingRequest, RenameRequest, FoldingRangeRequest, InlayHintRequest, SemanticTokensRequest, DocumentDiagnosticRequest, InlineCompletionRequest, CallHierarchyPrepareRequest, TypeHierarchyPrepareRequest, LinkedEditingRangeRequest, MonikerRequest, InlineValueRequest, ExecuteCommandRequest, WorkspaceSymbolRequest, encodeLspResponse, encodeLspErrorResponse, decodeLspFrame, lookupLspMethod } from "../../vscode-languageserver-protocol/src/index.cp";
import { MessageQueue, ErrorMessageTracker, BulkRegistration, RemoteConsole, RemoteWindow, RemoteTelemetry, RemoteTracer, RemoteClient, RemoteWorkspace } from "./features.cp";
import { ProgressManager } from "./progress.cp";
export enum ConnectionState {
    uninitialized,
    initializing,
    initialized,
    shuttingDown,
    exited
}

export enum TransportKind {
    stdio,
    ipc,
    pipe,
    socket,
    browserMessageReader
}

export class ConnectionOptions {
    transport: TransportKind,
    server_name: &[]u8,
    server_version: &[]u8,
    proposed_features: bool,
}

export class RegisteredHandler {
    method: []u8,
    is_request: bool,
    response_json: []u8,
    invocations: u32,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export class DispatchResult {
    response_frame: ([]u8)?,
    handled: bool,
    error_code: i32?,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export class Connection {
    allocator: std.mem.Allocator,
    options: ConnectionOptions,
    state: ConnectionState,
    capabilities: ServerCapabilities,
    client_capabilities: ClientCapabilities,
    queue: MessageQueue,
    progress: ProgressManager,
    handlers: std.ArrayList(RegisteredHandler),
    listening: bool,
    disposed: bool,
    received_requests: u64,
    received_notifications: u64,
    fn create(allocator: std.mem.Allocator, options: ConnectionOptions): Connection;
    fn deinit(_: auto);
    fn listen(_: auto);
    fn dispose(_: auto);
    fn console(_: auto): RemoteConsole;
    fn window(_: auto): RemoteWindow;
    fn telemetry(_: auto): RemoteTelemetry;
    fn tracer(_: auto): RemoteTracer;
    fn client(_: auto): RemoteClient;
    fn workspace(_: auto): RemoteWorkspace;
    fn onRequest(_: auto, method: &[]u8, static_response_json: &[]u8): !void;
    fn onNotification(_: auto, method: &[]u8): !void;
    fn onHover(_: auto, response_json: &[]u8): !void;
    fn onCompletion(_: auto, response_json: &[]u8): !void;
    fn onDefinition(_: auto, response_json: &[]u8): !void;
    fn onReferences(_: auto, response_json: &[]u8): !void;
    fn onDocumentSymbol(_: auto, response_json: &[]u8): !void;
    fn onCodeAction(_: auto, response_json: &[]u8): !void;
    fn onDocumentFormatting(_: auto, response_json: &[]u8): !void;
    fn onRenameRequest(_: auto, response_json: &[]u8): !void;
    fn onFoldingRanges(_: auto, response_json: &[]u8): !void;
    fn onInlayHint(_: auto, response_json: &[]u8): !void;
    fn onSemanticTokens(_: auto, response_json: &[]u8): !void;
    fn onDocumentDiagnostic(_: auto, response_json: &[]u8): !void;
    fn onInlineCompletion(_: auto, response_json: &[]u8): !void;
    fn onCallHierarchyPrepare(_: auto, response_json: &[]u8): !void;
    fn onTypeHierarchyPrepare(_: auto, response_json: &[]u8): !void;
    fn onLinkedEditingRange(_: auto, response_json: &[]u8): !void;
    fn onMoniker(_: auto, response_json: &[]u8): !void;
    fn onInlineValue(_: auto, response_json: &[]u8): !void;
    fn onExecuteCommand(_: auto, response_json: &[]u8): !void;
    fn onWorkspaceSymbol(_: auto, response_json: &[]u8): !void;
    fn handlerInvocationCount(method: &[]u8): u32;
    fn sendDiagnostics(_: auto, uri: &[]u8, version: i32?, diagnostics: &[]Diagnostic): !void;
    fn sendNotification(_: auto, method: &[]u8, params_json: (&[]u8)?): !void;
    fn sendRequest(_: auto, method: &[]u8, params_json: (&[]u8)?): !i64;
    fn dispatchRequest(_: auto, id: i64, method: &[]u8): !DispatchResult;
    fn dispatchNotification(_: auto, method: &[]u8): bool;
    fn dispatchRawFrame(_: auto, raw_frame: &[]u8): !DispatchResult;
}

export fn createConnection(allocator: std.mem.Allocator): Connection;
export fn createConnectionWithOptions(allocator: std.mem.Allocator, options: ConnectionOptions): Connection;
export fn extractJsonStringField(json: &[]u8, needle: &[]u8): (&[]u8)?;
export fn extractJsonIntField(json: &[]u8, needle: &[]u8): i64?;
import { eqIgnoreCase } from "cap:ascii";
import { URI, WorkspaceFolder, FileOperationPatternKind, FileOperationFilter } from "../../vscode-languageserver-protocol/src/index.cp";
import { TransportKind } from "./server.cp";
export class OwnedWorkspaceFolder {
    uri: []u8,
    name: []u8,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn asProtocol(): WorkspaceFolder;
}

export class WorkspaceFolderStore {
    allocator: std.mem.Allocator,
    folders: std.ArrayList(OwnedWorkspaceFolder),
    fn init(allocator: std.mem.Allocator): WorkspaceFolderStore;
    fn deinit(_: auto);
    fn count(): usize;
    fn findIndex(uri: URI): usize?;
    fn addFolder(_: auto, uri: URI, name: &[]u8): !void;
    fn removeFolder(_: auto, uri: URI): bool;
    fn applyChange(_: auto, added: &[]WorkspaceFolder, removed: &[]WorkspaceFolder): !void;
    fn findFolderForUri(_: auto, document_uri: URI): (&OwnedWorkspaceFolder)?;
}

export class ConfigEntry {
    scope_uri: []u8,
    section: []u8,
    value_json: []u8,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export class ConfigurationCache {
    allocator: std.mem.Allocator,
    entries: std.ArrayList(ConfigEntry),
    fn init(allocator: std.mem.Allocator): ConfigurationCache;
    fn deinit(_: auto);
    fn set(_: auto, scope_uri: &[]u8, section: &[]u8, value_json: &[]u8): !void;
    fn get(scope_uri: &[]u8, section: &[]u8): (&[]u8)?;
    fn clear(_: auto);
    fn count(): usize;
}

export fn matchFileOperationFilter(filter: FileOperationFilter, uri: URI, is_folder: bool): bool;
export fn simpleGlobMatch(pattern: &[]u8, text: &[]u8, ignore_case: bool): bool;
export fn charEq(a: u8, b: u8, ignore_case: bool): bool;
export class ParsedTransportArgs {
    transport: TransportKind,
    pipe_name: (&[]u8)?,
    socket_port: u16?,
    client_process_id: i64?,
}

export fn parseTransportArgs(args: &[]&[]u8): ParsedTransportArgs;
import { JsonRpcId, JsonRpcError, JsonRpcRequest, JsonRpcResponse, JsonRpcCodec, ContentLengthFramer, ERR_PARSE, ERR_INVALID_REQUEST, ERR_METHOD_NOT_FOUND, ERR_INVALID_PARAMS, ERR_INTERNAL } from "cap:rpc";
import { eqIgnoreCase, trim } from "cap:ascii";
export enum MessageDirection {
    clientToServer,
    serverToClient,
    both
}

export enum ParameterStructures {
    auto,
    byName,
    byPosition
}

export enum ProtocolMessageKind {
    request,
    notification,
    response
}

export class RegistrationType {
    method: &[]u8,
    fn init(method: &[]u8): RegistrationType;
}

export class ProtocolRequestType0 {
    method: &[]u8,
    direction: MessageDirection,
    parameterStructures: ParameterStructures,
    fn init(method: &[]u8): ProtocolRequestType0;
    fn withDirection(method: &[]u8, dir: MessageDirection): ProtocolRequestType0;
}

export class ProtocolRequestType {
    method: &[]u8,
    direction: MessageDirection,
    parameterStructures: ParameterStructures,
    fn init(method: &[]u8): ProtocolRequestType;
    fn withDirection(method: &[]u8, dir: MessageDirection): ProtocolRequestType;
}

export class ProtocolNotificationType0 {
    method: &[]u8,
    direction: MessageDirection,
    parameterStructures: ParameterStructures,
    fn init(method: &[]u8): ProtocolNotificationType0;
    fn withDirection(method: &[]u8, dir: MessageDirection): ProtocolNotificationType0;
}

export class ProtocolNotificationType {
    method: &[]u8,
    direction: MessageDirection,
    parameterStructures: ParameterStructures,
    fn init(method: &[]u8): ProtocolNotificationType;
    fn withDirection(method: &[]u8, dir: MessageDirection): ProtocolNotificationType;
}

export class CapabilityMapping {
    client: &[]u8,
    server: &[]u8,
    fn create(client: &[]u8, server: &[]u8): CapabilityMapping;
}

export union ProgressToken {
    integer: i64,
    string: &[]u8,
    fn fromInt(v: i64): ProgressToken;
    fn fromStr(s: &[]u8): ProgressToken;
    fn eql(other: ProgressToken): bool;
    fn formatJson(writer: auto): !void;
}

export class CancellationToken {
    cancelled: bool,
    fn init(): CancellationToken;
    fn cancel(_: auto);
    fn isCancellationRequested(): bool;
}

export class CancellationTokenSource {
    token: CancellationToken,
    disposed: bool,
    fn init(): CancellationTokenSource;
    fn cancel(_: auto);
    fn dispose(_: auto);
    fn isCancelled(): bool;
}

export fn writeJsonEscaped(writer: auto, s: &[]u8): !void;
export error ProtocolWireError { InvalidHeader, IncompleteFrame, InvalidJson, OutOfMemory }

export class ProtocolMessageFrame {
    payload: []u8,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export fn encodeLspFrame(alloc: std.mem.Allocator, json_payload: &[]u8): ![]u8;
export fn encodeLspRequest(alloc: std.mem.Allocator, id: i64, method: &[]u8, params_json: (&[]u8)?): ![]u8;
export fn encodeLspNotification(alloc: std.mem.Allocator, method: &[]u8, params_json: (&[]u8)?): ![]u8;
export fn encodeLspResponse(alloc: std.mem.Allocator, id: i64, result_json: &[]u8): ![]u8;
export fn encodeLspErrorResponse(alloc: std.mem.Allocator, id: i64, code: i32, message: &[]u8): ![]u8;
export class DecodedFrame {
    payload: &[]u8,
    consumed: usize,
}

export fn decodeLspFrame(input: &[]u8): DecodedFrame ! ProtocolWireError;
import { writeJsonEscaped } from "./messages.cp";
export class Position {
    line: u32,
    character: u32,
    fn create(line: u32, character: u32): Position;
    fn eql(other: Position): bool;
    fn isBefore(other: Position): bool;
    fn isAfter(other: Position): bool;
    fn writeJson(writer: auto): !void;
}

export class Range {
    start: Position,
    end: Position,
    fn create(start_line: u32, start_char: u32, end_line: u32, end_char: u32): Range;
    fn fromPositions(start: Position, end: Position): Range;
    fn isEmpty(): bool;
    fn contains(pos: Position): bool;
    fn writeJson(writer: auto): !void;
}

export class Location {
    uri: DocumentUri,
    range: Range,
    fn create(uri: DocumentUri, range: Range): Location;
    fn writeJson(writer: auto): !void;
}

export class LocationLink {
    originSelectionRange: Range?,
    targetUri: DocumentUri,
    targetRange: Range,
    targetSelectionRange: Range,
    fn create(targetUri: DocumentUri, targetRange: Range, targetSelectionRange: Range, originSelectionRange: Range?): LocationLink;
}

export class TextEdit {
    range: Range,
    newText: &[]u8,
    fn replace(range: Range, newText: &[]u8): TextEdit;
    fn insert(position: Position, newText: &[]u8): TextEdit;
    fn del(range: Range): TextEdit;
    fn writeJson(writer: auto): !void;
}

export class ChangeAnnotation {
    label: &[]u8,
    needsConfirmation: bool?,
    description: (&[]u8)?,
}

export class AnnotatedTextEdit {
    range: Range,
    newText: &[]u8,
    annotationId: ChangeAnnotationIdentifier,
}

export class TextDocumentIdentifier {
    uri: DocumentUri,
    fn create(uri: DocumentUri): TextDocumentIdentifier;
    fn writeJson(writer: auto): !void;
}

export class VersionedTextDocumentIdentifier {
    uri: DocumentUri,
    version: i32,
    fn create(uri: DocumentUri, version: i32): VersionedTextDocumentIdentifier;
}

export class OptionalVersionedTextDocumentIdentifier {
    uri: DocumentUri,
    version: i32?,
    fn create(uri: DocumentUri, version: i32?): OptionalVersionedTextDocumentIdentifier;
}

export class TextDocumentItem {
    uri: DocumentUri,
    languageId: &[]u8,
    version: i32,
    text: &[]u8,
    fn create(uri: DocumentUri, languageId: &[]u8, version: i32, text: &[]u8): TextDocumentItem;
}

export class TextDocumentPositionParams {
    textDocument: TextDocumentIdentifier,
    position: Position,
    fn create(uri: DocumentUri, position: Position): TextDocumentPositionParams;
    fn writeJson(writer: auto): !void;
}

export class MarkupContent {
    kind: &[]u8,
    value: &[]u8,
    fn plain(value: &[]u8): MarkupContent;
    fn markdown(value: &[]u8): MarkupContent;
    fn writeJson(writer: auto): !void;
}

export class RelativePattern {
    baseUri: URI,
    pattern: &[]u8,
    fn isValid(): bool;
}

export union GlobPattern {
    pattern: &[]u8,
    relative: RelativePattern,
    fn fromString(pattern: &[]u8): GlobPattern;
    fn fromRelative(baseUri: URI, pattern: &[]u8): GlobPattern;
    fn isValid(): bool;
}

export class TextDocumentFilter {
    language: (&[]u8)?,
    scheme: (&[]u8)?,
    pattern: GlobPattern?,
    fn isValid(): bool;
    fn matches(language_id: &[]u8, uri: DocumentUri): bool;
}

export class NotebookDocumentFilter {
    notebookType: (&[]u8)?,
    scheme: (&[]u8)?,
    pattern: GlobPattern?,
    fn isValid(): bool;
}

export class NotebookCellTextDocumentFilter {
    notebook: NotebookDocumentFilter,
    language: (&[]u8)?,
    fn isValid(): bool;
}

export class TextDocumentContentChangeEvent {
    range: Range?,
    rangeLength: u32?,
    text: &[]u8,
    fn isIncremental(): bool;
    fn isFull(): bool;
}

export class DiagnosticRelatedInformation {
    location: Location,
    message: &[]u8,
}

export class Diagnostic {
    range: Range,
    severity: u8?,
    code: (&[]u8)?,
    source: (&[]u8)?,
    message: &[]u8,
    tags: &[]u8,
    relatedInformation: &[]DiagnosticRelatedInformation,
    fn create(range: Range, message: &[]u8, severity: u8?, code: (&[]u8)?, source: (&[]u8)?): Diagnostic;
    fn writeJson(writer: auto): !void;
}

export class Command {
    title: &[]u8,
    command: &[]u8,
    argumentsJson: (&[]u8)?,
    fn create(title: &[]u8, command: &[]u8): Command;
}

export class CompletionItem {
    label: &[]u8,
    kind: u8?,
    detail: (&[]u8)?,
    documentation: MarkupContent?,
    deprecated: bool?,
    preselect: bool?,
    sortText: (&[]u8)?,
    filterText: (&[]u8)?,
    insertText: (&[]u8)?,
    insertTextFormat: u8?,
    insertTextMode: u8?,
    textEdit: TextEdit?,
    command: Command?,
    fn create(label: &[]u8): CompletionItem;
    fn writeJson(writer: auto): !void;
}

export class CompletionList {
    isIncomplete: bool,
    items: &[]CompletionItem,
    fn create(items: &[]CompletionItem, isIncomplete: bool): CompletionList;
}

export class Hover {
    contents: MarkupContent,
    range: Range?,
    fn create(contents: MarkupContent, range: Range?): Hover;
    fn writeJson(writer: auto): !void;
}

export class ParameterInformation {
    label: &[]u8,
    documentation: MarkupContent?,
}

export class SignatureInformation {
    label: &[]u8,
    documentation: MarkupContent?,
    parameters: &[]ParameterInformation,
    activeParameter: u32?,
}

export class SignatureHelp {
    signatures: &[]SignatureInformation,
    activeSignature: u32?,
    activeParameter: u32?,
}

export class DocumentHighlight {
    range: Range,
    kind: u8?,
    fn create(range: Range, kind: u8?): DocumentHighlight;
}

export class DocumentSymbol {
    name: &[]u8,
    detail: (&[]u8)?,
    kind: u8,
    deprecated: bool?,
    range: Range,
    selectionRange: Range,
    children: &[]DocumentSymbol,
}

export class SymbolInformation {
    name: &[]u8,
    kind: u8,
    deprecated: bool?,
    location: Location,
    containerName: (&[]u8)?,
}

export class CodeAction {
    title: &[]u8,
    kind: (&[]u8)?,
    isPreferred: bool?,
    command: Command?,
}

export class CodeLens {
    range: Range,
    command: Command?,
    dataJson: (&[]u8)?,
}

export class DocumentLink {
    range: Range,
    target: URI?,
    tooltip: (&[]u8)?,
}

export class Color {
    red: f64,
    green: f64,
    blue: f64,
    alpha: f64,
    fn create(red: f64, green: f64, blue: f64, alpha: f64): Color;
}

export class ColorInformation {
    range: Range,
    color: Color,
}

export class ColorPresentation {
    label: &[]u8,
    textEdit: TextEdit?,
    additionalTextEdits: &[]TextEdit,
}

export class FormattingOptions {
    tabSize: u32,
    insertSpaces: bool,
    trimTrailingWhitespace: bool?,
    insertFinalNewline: bool?,
    trimFinalNewlines: bool?,
}

export class FoldingRange {
    startLine: u32,
    startCharacter: u32?,
    endLine: u32,
    endCharacter: u32?,
    kind: (&[]u8)?,
    collapsedText: (&[]u8)?,
}

export class SelectionRange {
    range: Range,
    parent: (&SelectionRange)?,
}

export class WorkspaceFolder {
    uri: URI,
    name: &[]u8,
}

export class Registration {
    id: &[]u8,
    method: &[]u8,
    registerOptionsJson: (&[]u8)?,
}

export class Unregistration {
    id: &[]u8,
    method: &[]u8,
}

export class StaticRegistrationOptions {
    id: (&[]u8)?,
    fn hasId(): bool;
}

export class WorkDoneProgressOptions {
    workDoneProgress: bool?,
    fn isSupported(): bool;
}

export class ClientInfo {
    name: &[]u8,
    version: (&[]u8)?,
}

export class ServerInfo {
    name: &[]u8,
    version: (&[]u8)?,
}

export class ClientCapabilities {
    workspaceFolders: bool,
    configuration: bool,
    workDoneProgress: bool,
    showDocument: bool,
    semanticTokens: bool,
    inlayHint: bool,
    diagnostic: bool,
    positionEncodings: &[]&[]u8,
}

export class ServerCapabilities {
    positionEncoding: &[]u8,
    textDocumentSync: u8,
    hoverProvider: bool,
    completionProvider: bool,
    signatureHelpProvider: bool,
    declarationProvider: bool,
    definitionProvider: bool,
    typeDefinitionProvider: bool,
    implementationProvider: bool,
    referencesProvider: bool,
    documentHighlightProvider: bool,
    documentSymbolProvider: bool,
    codeActionProvider: bool,
    codeLensProvider: bool,
    documentLinkProvider: bool,
    colorProvider: bool,
    documentFormattingProvider: bool,
    documentRangeFormattingProvider: bool,
    documentOnTypeFormattingProvider: bool,
    renameProvider: bool,
    foldingRangeProvider: bool,
    selectionRangeProvider: bool,
    executeCommandProvider: bool,
    callHierarchyProvider: bool,
    linkedEditingRangeProvider: bool,
    semanticTokensProvider: bool,
    monikerProvider: bool,
    typeHierarchyProvider: bool,
    inlineValueProvider: bool,
    inlayHintProvider: bool,
    diagnosticProvider: bool,
    workspaceSymbolProvider: bool,
    inlineCompletionProvider: bool,
    fn writeJson(writer: auto): !void;
}

export class InitializeParams {
    processId: i64?,
    clientInfo: ClientInfo?,
    locale: (&[]u8)?,
    rootPath: (&[]u8)?,
    rootUri: DocumentUri?,
    trace: &[]u8,
    capabilities: ClientCapabilities,
    workspaceFolders: &[]WorkspaceFolder,
}

export class InitializeResult {
    capabilities: ServerCapabilities,
    serverInfo: ServerInfo?,
    fn writeJson(writer: auto): !void;
}

import { MessageDirection, ProtocolRequestType, ProtocolRequestType0, ProtocolNotificationType, ProtocolNotificationType0, RegistrationType, writeJsonEscaped } from "./messages.cp";
import { DocumentUri, URI, Position, Range, TextDocumentIdentifier, VersionedTextDocumentIdentifier, TextDocumentItem, TextDocumentContentChangeEvent, Diagnostic, FormattingOptions, Registration, Unregistration, WorkspaceFolder } from "./types.cp";
export class ShowMessageParams {
    type: u8,
    message: &[]u8,
    fn writeJson(writer: auto): !void;
}

export class MessageActionItem {
    title: &[]u8,
}

export class ShowMessageRequestParams {
    type: u8,
    message: &[]u8,
    actions: &[]MessageActionItem,
}

export class LogMessageParams {
    type: u8,
    message: &[]u8,
    fn writeJson(writer: auto): !void;
}

export class FileEvent {
    uri: DocumentUri,
    type: u8,
}

export class DidChangeWatchedFilesParams {
    changes: &[]FileEvent,
}

export class WorkspaceFoldersChangeEvent {
    added: &[]WorkspaceFolder,
    removed: &[]WorkspaceFolder,
}

export class DidChangeWorkspaceFoldersParams {
    event: WorkspaceFoldersChangeEvent,
}

export class ConfigurationItem {
    scopeUri: URI?,
    section: (&[]u8)?,
}

export class ConfigurationParams {
    items: &[]ConfigurationItem,
}

export class WorkspaceSymbolParams {
    query: &[]u8,
}

export class ExecuteCommandParams {
    command: &[]u8,
    argumentsJson: (&[]u8)?,
}

export class DidOpenTextDocumentParams {
    textDocument: TextDocumentItem,
}

export class DidChangeTextDocumentParams {
    textDocument: VersionedTextDocumentIdentifier,
    contentChanges: &[]TextDocumentContentChangeEvent,
}

export class WillSaveTextDocumentParams {
    textDocument: TextDocumentIdentifier,
    reason: u8,
}

export class DidSaveTextDocumentParams {
    textDocument: TextDocumentIdentifier,
    text: (&[]u8)?,
}

export class DidCloseTextDocumentParams {
    textDocument: TextDocumentIdentifier,
}

export class PublishDiagnosticsParams {
    uri: DocumentUri,
    version: i32?,
    diagnostics: &[]Diagnostic,
    fn writeJson(writer: auto): !void;
}

export class CompletionContext {
    triggerKind: u8,
    triggerCharacter: (&[]u8)?,
}

export class CompletionParams {
    textDocument: TextDocumentIdentifier,
    position: Position,
    context: CompletionContext?,
}

export class HoverParams {
    textDocument: TextDocumentIdentifier,
    position: Position,
}

export class SignatureHelpContext {
    triggerKind: u8,
    triggerCharacter: (&[]u8)?,
    isRetrigger: bool,
}

export class SignatureHelpParams {
    textDocument: TextDocumentIdentifier,
    position: Position,
    context: SignatureHelpContext?,
}

export class ReferenceContext {
    includeDeclaration: bool,
}

export class ReferenceParams {
    textDocument: TextDocumentIdentifier,
    position: Position,
    context: ReferenceContext,
}

export class DocumentSymbolParams {
    textDocument: TextDocumentIdentifier,
}

export class CodeActionContext {
    diagnostics: &[]Diagnostic,
    only: &[]&[]u8,
    triggerKind: u8?,
}

export class CodeActionParams {
    textDocument: TextDocumentIdentifier,
    range: Range,
    context: CodeActionContext,
}

export class CodeLensParams {
    textDocument: TextDocumentIdentifier,
}

export class DocumentLinkParams {
    textDocument: TextDocumentIdentifier,
}

export class DocumentColorParams {
    textDocument: TextDocumentIdentifier,
}

export class DocumentFormattingParams {
    textDocument: TextDocumentIdentifier,
    options: FormattingOptions,
}

export class DocumentRangeFormattingParams {
    textDocument: TextDocumentIdentifier,
    range: Range,
    options: FormattingOptions,
}

export class DocumentOnTypeFormattingParams {
    textDocument: TextDocumentIdentifier,
    position: Position,
    ch: &[]u8,
    options: FormattingOptions,
}

export class RenameParams {
    textDocument: TextDocumentIdentifier,
    position: Position,
    newName: &[]u8,
}

export class PrepareRenameParams {
    textDocument: TextDocumentIdentifier,
    position: Position,
}

export class FoldingRangeParams {
    textDocument: TextDocumentIdentifier,
}

export class SelectionRangeParams {
    textDocument: TextDocumentIdentifier,
    positions: &[]Position,
}

import { MessageDirection, ProtocolRequestType, ProtocolRequestType0, ProtocolNotificationType, ProtocolNotificationType0, RegistrationType, ProgressToken, writeJsonEscaped } from "./messages.cp";
import { DocumentUri, URI, Position, Range, TextDocumentIdentifier, TextDocumentItem, VersionedTextDocumentIdentifier, TextDocumentContentChangeEvent, Diagnostic, MarkupContent, Command, TextEdit } from "./types.cp";
export class WorkDoneProgressBegin {
    kind: &[]u8,
    title: &[]u8,
    cancellable: bool?,
    message: (&[]u8)?,
    percentage: u32?,
    fn writeJson(writer: auto): !void;
}

export class WorkDoneProgressReport {
    kind: &[]u8,
    cancellable: bool?,
    message: (&[]u8)?,
    percentage: u32?,
    fn writeJson(writer: auto): !void;
}

export class WorkDoneProgressEnd {
    kind: &[]u8,
    message: (&[]u8)?,
    fn writeJson(writer: auto): !void;
}

export class CallHierarchyItem {
    name: &[]u8,
    kind: u8,
    detail: (&[]u8)?,
    uri: DocumentUri,
    range: Range,
    selectionRange: Range,
}

export class CallHierarchyIncomingCall {
    from: CallHierarchyItem,
    fromRanges: &[]Range,
}

export class CallHierarchyOutgoingCall {
    to: CallHierarchyItem,
    fromRanges: &[]Range,
}

export class TypeHierarchyItem {
    name: &[]u8,
    kind: u8,
    detail: (&[]u8)?,
    uri: DocumentUri,
    range: Range,
    selectionRange: Range,
}

export class SemanticTokensLegend {
    tokenTypes: &[]&[]u8,
    tokenModifiers: &[]&[]u8,
}

export class SemanticTokens {
    resultId: (&[]u8)?,
    data: &[]u32,
}

export class SemanticTokensEdit {
    start: u32,
    deleteCount: u32,
    data: &[]u32,
}

export class SemanticTokensDelta {
    resultId: (&[]u8)?,
    edits: &[]SemanticTokensEdit,
}

export class LinkedEditingRanges {
    ranges: &[]Range,
    wordPattern: (&[]u8)?,
}

export class FileOperationPatternOptions {
    ignoreCase: bool?,
}

export class FileOperationPattern {
    glob: &[]u8,
    matches: (&[]u8)?,
    options: FileOperationPatternOptions?,
}

export class FileOperationFilter {
    scheme: (&[]u8)?,
    pattern: FileOperationPattern,
}

export class FileCreate {
    uri: URI,
}

export class FileRename {
    oldUri: URI,
    newUri: URI,
}

export class FileDelete {
    uri: URI,
}

export class Moniker {
    scheme: &[]u8,
    identifier: &[]u8,
    unique: &[]u8,
    kind: (&[]u8)?,
}

export class InlineValueText {
    range: Range,
    text: &[]u8,
}

export class InlineValueVariableLookup {
    range: Range,
    variableName: (&[]u8)?,
    caseSensitiveLookup: bool,
}

export class InlineValueEvaluatableExpression {
    range: Range,
    expression: (&[]u8)?,
}

export class InlayHintLabelPart {
    value: &[]u8,
    tooltip: MarkupContent?,
    command: Command?,
}

export class InlayHint {
    position: Position,
    label: &[]u8,
    kind: u8?,
    textEdits: &[]TextEdit,
    tooltip: MarkupContent?,
    paddingLeft: bool?,
    paddingRight: bool?,
    fn create(position: Position, label: &[]u8, kind: u8?): InlayHint;
}

export class DiagnosticServerCancellationData {
    retriggerRequest: bool,
    fn isValid(_: DiagnosticServerCancellationData): bool;
}

export class FullDocumentDiagnosticReport {
    kind: &[]u8,
    resultId: (&[]u8)?,
    items: &[]Diagnostic,
}

export class UnchangedDocumentDiagnosticReport {
    kind: &[]u8,
    resultId: &[]u8,
}

export class ExecutionSummary {
    executionOrder: u32,
    success: bool?,
    fn create(executionOrder: u32, success: bool?): ExecutionSummary;
    fn equals(a: ExecutionSummary?, b: ExecutionSummary?): bool;
}

export class NotebookCell {
    kind: u8,
    document: DocumentUri,
    executionSummary: ExecutionSummary?,
    fn create(kind: u8, document: DocumentUri): NotebookCell;
    fn equals(a: NotebookCell, b: NotebookCell): bool;
}

export class NotebookDocument {
    uri: URI,
    notebookType: &[]u8,
    version: i32,
    cells: &[]NotebookCell,
    fn create(uri: URI, notebookType: &[]u8, version: i32, cells: &[]NotebookCell): NotebookDocument;
}

export class NotebookCellArrayChange {
    start: u32,
    deleteCount: u32,
    cells: &[]NotebookCell,
    fn create(start: u32, deleteCount: u32, cells: &[]NotebookCell): NotebookCellArrayChange;
}

export class InlineCompletionItem {
    insertText: &[]u8,
    filterText: (&[]u8)?,
    range: Range?,
    command: Command?,
}

export class InlineCompletionList {
    items: &[]InlineCompletionItem,
}

export class MethodDescriptor {
    method: &[]u8,
    direction: MessageDirection,
    is_request: bool,
}

export fn lookupLspMethod(method: &[]u8): MethodDescriptor?;
