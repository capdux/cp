// Type definitions for CP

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
