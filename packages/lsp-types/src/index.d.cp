// Type definitions for CP

export error UriError { EmptyUri, InvalidScheme, InvalidPercentEncoding, InvalidPath, InvalidFileUri, OutOfMemory }

export class Uri {
    raw: &[]u8,
    fn parse(s: &[]u8): !Uri;
    fn fromStr(s: &[]u8): !Uri;
    fn fromUnchecked(s: &[]u8): Uri;
    fn validate(s: &[]u8): bool;
    fn fromFilePath(allocator: std.mem.Allocator, file_path: &[]u8): !Uri;
    fn toFilePath(allocator: std.mem.Allocator): ![]u8;
    fn asStr(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn scheme(): &[]u8;
    fn authority(): (&[]u8)?;
    fn path(): &[]u8;
    fn query(): (&[]u8)?;
    fn fragment(): (&[]u8)?;
    fn eql(other: Uri): bool;
    fn cmp(other: Uri): std.math.Order;
    fn hash(): u64;
    fn toJson(): JsonValue;
    fn fromJson(val: JsonValue): !Uri;
}

export fn errorCodeName(code: i64): &[]u8;
export fn isServerErrorCode(code: i64): bool;
export fn isLspReservedErrorCode(code: i64): bool;
export error LspJsonError { ExpectedObject, ExpectedArray, ExpectedString, ExpectedNumber, ExpectedBool, MissingField, InvalidVariant, InvalidHeader, IncompleteFrame, OutOfMemory }

export fn jsonNull(): JsonValue;
export fn jsonBool(b: bool): JsonValue;
export fn jsonInt(n: i64): JsonValue;
export fn jsonU32(n: u32): JsonValue;
export fn jsonI32(n: i32): JsonValue;
export fn jsonFloat(n: f64): JsonValue;
export fn jsonStr(s: &[]u8): JsonValue;
export fn jsonArray(items: []JsonValue): JsonValue;
export fn jsonObject(fields: []JsonField): JsonValue;
export class JsonObjectBuilder {
    allocator: std.mem.Allocator,
    fields: std.ArrayListUnmanaged(JsonField),
    fn init(allocator: std.mem.Allocator): JsonObjectBuilder;
    fn deinit(_: auto);
    fn put(_: auto, key: &[]u8, val: JsonValue): !void;
    fn putStr(_: auto, key: &[]u8, val: &[]u8): !void;
    fn putOptStr(_: auto, key: &[]u8, val: (&[]u8)?): !void;
    fn putBool(_: auto, key: &[]u8, val: bool): !void;
    fn putOptBool(_: auto, key: &[]u8, val: bool?): !void;
    fn putI32(_: auto, key: &[]u8, val: i32): !void;
    fn putOptI32(_: auto, key: &[]u8, val: i32?): !void;
    fn putU32(_: auto, key: &[]u8, val: u32): !void;
    fn putOptU32(_: auto, key: &[]u8, val: u32?): !void;
    fn putI64(_: auto, key: &[]u8, val: i64): !void;
    fn putF64(_: auto, key: &[]u8, val: f64): !void;
    fn putOptJson(_: auto, key: &[]u8, val: JsonValue?): !void;
    fn putStrSlice(_: auto, key: &[]u8, items: &[]&[]u8): !void;
    fn putOptStrSlice(_: auto, key: &[]u8, items: (&[]&[]u8)?): !void;
    fn build(_: auto): !JsonValue;
}

export fn getRequiredStr(obj: JsonValue, key: &[]u8): !&[]u8;
export fn getOptStr(obj: JsonValue, key: &[]u8): (&[]u8)?;
export fn getRequiredU32(obj: JsonValue, key: &[]u8): !u32;
export fn getOptU32(obj: JsonValue, key: &[]u8): u32?;
export fn getRequiredI32(obj: JsonValue, key: &[]u8): !i32;
export fn getOptI32(obj: JsonValue, key: &[]u8): i32?;
export fn getRequiredI64(obj: JsonValue, key: &[]u8): !i64;
export fn getRequiredF64(obj: JsonValue, key: &[]u8): !f64;
export fn getRequiredBool(obj: JsonValue, key: &[]u8): !bool;
export fn getOptBool(obj: JsonValue, key: &[]u8): bool?;
export fn getOptStrSlice(allocator: std.mem.Allocator, obj: JsonValue, key: &[]u8): !(&[]&[]u8)?;
export fn stringifyLspJson(allocator: std.mem.Allocator, val: JsonValue): ![]u8;
export fn parseLspJson(allocator: std.mem.Allocator, src: &[]u8): !JsonValue;
export union JsonRpcId {
    Number: i64,
    String: &[]u8,
    fn toJson(): JsonValue;
    fn fromJson(val: JsonValue): !JsonRpcId;
    fn eql(other: JsonRpcId): bool;
}

export class JsonRpcError {
    code: i64,
    message: &[]u8,
    data: JsonValue?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !JsonRpcError;
}

export class JsonRpcRequest {
    jsonrpc: &[]u8,
    id: JsonRpcId,
    method: &[]u8,
    params: JsonValue?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !JsonRpcRequest;
}

export class JsonRpcNotification {
    jsonrpc: &[]u8,
    method: &[]u8,
    params: JsonValue?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !JsonRpcNotification;
}

export class JsonRpcResponse {
    jsonrpc: &[]u8,
    id: JsonRpcId?,
    result: JsonValue?,
    err_obj: JsonRpcError?,
    fn isError(): bool;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !JsonRpcResponse;
}

export fn encodeLspFrame(allocator: std.mem.Allocator, body: &[]u8): ![]u8;
export class DecodedLspFrame {
    body: &[]u8,
    consumed: usize,
}

export fn decodeLspFrame(buf: &[]u8): !DecodedLspFrame;
export fn OneOf(comptime A: type, comptime B: type): type;
export fn TagSupport(comptime T: type): type;
export union NumberOrString {
    Number: i32,
    String: &[]u8,
    fn eql(other: NumberOrString): bool;
    fn toJson(): JsonValue;
    fn fromJson(val: JsonValue): !NumberOrString;
}

export class CancelParams {
    id: NumberOrString,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !CancelParams;
}

export class Position {
    line: u32,
    character: u32,
    fn new(line: u32, character: u32): Position;
    fn eql(other: Position): bool;
    fn cmp(other: Position): std.math.Order;
    fn isBefore(other: Position): bool;
    fn isAfter(other: Position): bool;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !Position;
}

export class Range {
    start: Position,
    end: Position,
    fn new(start: Position, end: Position): Range;
    fn eql(other: Range): bool;
    fn isEmpty(): bool;
    fn isSingleLine(): bool;
    fn contains(pos: Position): bool;
    fn overlaps(other: Range): bool;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !Range;
}

export class Location {
    uri: Uri,
    range: Range,
    fn new(uri: Uri, range: Range): Location;
    fn eql(other: Location): bool;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !Location;
}

export class LocationLink {
    origin_selection_range: Range?,
    target_uri: Uri,
    target_range: Range,
    target_selection_range: Range,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !LocationLink;
}

export class PositionEncodingKind {
    value: &[]u8,
    fn new(tag: &[]u8): PositionEncodingKind;
    fn asStr(): &[]u8;
    fn eql(other: PositionEncodingKind): bool;
    fn toJson(): JsonValue;
    fn fromJson(val: JsonValue): !PositionEncodingKind;
}

export class DiagnosticSeverity {
    value: i32,
    fn eql(other: DiagnosticSeverity): bool;
    fn toJson(): JsonValue;
    fn fromJson(val: JsonValue): !DiagnosticSeverity;
}

export class DiagnosticTag {
    value: i32,
    fn eql(other: DiagnosticTag): bool;
    fn toJson(): JsonValue;
    fn fromJson(val: JsonValue): !DiagnosticTag;
}

export class CodeDescription {
    href: Uri,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !CodeDescription;
}

export class DiagnosticRelatedInformation {
    location: Location,
    message: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !DiagnosticRelatedInformation;
}

export class Diagnostic {
    range: Range,
    severity: DiagnosticSeverity?,
    code: NumberOrString?,
    code_description: CodeDescription?,
    source: (&[]u8)?,
    message: &[]u8,
    related_information: (&[]DiagnosticRelatedInformation)?,
    tags: (&[]DiagnosticTag)?,
    data: JsonValue?,
    fn new(range: Range, severity: DiagnosticSeverity?, code: NumberOrString?, source: (&[]u8)?, message: &[]u8, related_information: (&[]DiagnosticRelatedInformation)?, tags: (&[]DiagnosticTag)?): Diagnostic;
    fn newSimple(range: Range, message: &[]u8): Diagnostic;
    fn newWithCodeNumber(range: Range, severity: DiagnosticSeverity, code_number: i32, source: (&[]u8)?, message: &[]u8): Diagnostic;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(allocator: std.mem.Allocator, val: JsonValue): !Diagnostic;
}

export class Command {
    title: &[]u8,
    command: &[]u8,
    arguments: (&[]JsonValue)?,
    fn new(title: &[]u8, command: &[]u8, arguments: (&[]JsonValue)?): Command;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !Command;
}

export class TextEdit {
    range: Range,
    new_text: &[]u8,
    fn new(range: Range, new_text: &[]u8): TextEdit;
    fn eql(other: TextEdit): bool;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !TextEdit;
}

export class AnnotatedTextEdit {
    text_edit: TextEdit,
    annotation_id: ChangeAnnotationIdentifier,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !AnnotatedTextEdit;
}

export union TextEditOrAnnotated {
    TextEdit: TextEdit,
    AnnotatedTextEdit: AnnotatedTextEdit,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class ChangeAnnotation {
    label: &[]u8,
    needs_confirmation: bool?,
    description: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !ChangeAnnotation;
}

export class ChangeAnnotationEntry {
    id: ChangeAnnotationIdentifier,
    annotation: ChangeAnnotation,
}

export class TextDocumentIdentifier {
    uri: Uri,
    fn new(uri: Uri): TextDocumentIdentifier;
    fn eql(other: TextDocumentIdentifier): bool;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !TextDocumentIdentifier;
}

export class TextDocumentItem {
    uri: Uri,
    language_id: &[]u8,
    version: i32,
    text: &[]u8,
    fn new(uri: Uri, language_id: &[]u8, version: i32, text: &[]u8): TextDocumentItem;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !TextDocumentItem;
}

export class VersionedTextDocumentIdentifier {
    uri: Uri,
    version: i32,
    fn new(uri: Uri, version: i32): VersionedTextDocumentIdentifier;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !VersionedTextDocumentIdentifier;
}

export class OptionalVersionedTextDocumentIdentifier {
    uri: Uri,
    version: i32?,
    fn new(uri: Uri, version: i32): OptionalVersionedTextDocumentIdentifier;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !OptionalVersionedTextDocumentIdentifier;
}

export class TextDocumentPositionParams {
    text_document: TextDocumentIdentifier,
    position: Position,
    fn new(text_document: TextDocumentIdentifier, position: Position): TextDocumentPositionParams;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !TextDocumentPositionParams;
}

export class TextDocumentEdit {
    text_document: OptionalVersionedTextDocumentIdentifier,
    edits: &[]TextEditOrAnnotated,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class CreateFileOptions {
    overwrite: bool?,
    ignore_if_exists: bool?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class CreateFile {
    uri: Uri,
    options: CreateFileOptions?,
    annotation_id: ChangeAnnotationIdentifier?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class RenameFileOptions {
    overwrite: bool?,
    ignore_if_exists: bool?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class RenameFile {
    old_uri: Uri,
    new_uri: Uri,
    options: RenameFileOptions?,
    annotation_id: ChangeAnnotationIdentifier?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class DeleteFileOptions {
    recursive: bool?,
    ignore_if_not_exists: bool?,
    annotation_id: ChangeAnnotationIdentifier?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class DeleteFile {
    uri: Uri,
    options: DeleteFileOptions?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export union ResourceOp {
    Create: CreateFile,
    Rename: RenameFile,
    Delete: DeleteFile,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export union DocumentChangeOperation {
    Op: ResourceOp,
    Edit: TextDocumentEdit,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export union DocumentChanges {
    Edits: &[]TextDocumentEdit,
    Operations: &[]DocumentChangeOperation,
}

export class WorkspaceEditChangeEntry {
    uri: Uri,
    edits: &[]TextEdit,
}

export class WorkspaceEdit {
    changes: (&[]WorkspaceEditChangeEntry)?,
    document_changes: DocumentChanges?,
    change_annotations: (&[]ChangeAnnotationEntry)?,
    fn new(changes: &[]WorkspaceEditChangeEntry): WorkspaceEdit;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class DocumentFilter {
    language: (&[]u8)?,
    scheme: (&[]u8)?,
    pattern: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export enum MarkupKind {
    PlainText,
    Markdown
}

export class MarkupContent {
    kind: MarkupKind,
    value: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !MarkupContent;
}

export union Documentation {
    String: &[]u8,
    MarkupContent: MarkupContent,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class LanguageString {
    language: &[]u8,
    value: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export union MarkedString {
    String: &[]u8,
    LanguageString: LanguageString,
    fn fromMarkdown(markdown: &[]u8): MarkedString;
    fn fromLanguageCode(language: &[]u8, code_block: &[]u8): MarkedString;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class SymbolKind {
    value: i32,
    fn eql(other: SymbolKind): bool;
    fn toJson(): JsonValue;
    fn fromJson(val: JsonValue): !SymbolKind;
}

export class SymbolTag {
    value: i32,
    fn eql(other: SymbolTag): bool;
    fn toJson(): JsonValue;
}

export class SymbolKindCapability {
    value_set: (&[]SymbolKind)?,
}

export class PartialResultParams {
    partial_result_token: NumberOrString?,
}

export class DynamicRegistrationClientCapabilities {
    dynamic_registration: bool?,
}

export class StaticRegistrationOptions {
    id: (&[]u8)?,
}

export class TextDocumentRegistrationOptions {
    document_selector: DocumentSelector?,
}

export class WorkDoneProgressOptions {
    work_done_progress: bool?,
}

export class WorkDoneProgressParams {
    work_done_token: NumberOrString?,
}

export class StaticTextDocumentRegistrationOptions {
    document_selector: DocumentSelector?,
    id: (&[]u8)?,
}

export fn utf8OffsetToUtf16(line_text: &[]u8, byte_offset: usize): u32;
export fn utf16OffsetToUtf8(line_text: &[]u8, utf16_offset: u32): usize;
export enum TraceValue {
    Off,
    Messages,
    Verbose
}

export class SetTraceParams {
    value: TraceValue,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !SetTraceParams;
}

export class LogTraceParams {
    message: &[]u8,
    verbose: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !LogTraceParams;
}

export class ProgressParams {
    token: ProgressToken,
    value: ProgressParamsValue,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !ProgressParams;
}

export union ProgressParamsValue {
    WorkDone: WorkDoneProgress,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class WorkDoneProgressCreateParams {
    token: ProgressToken,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !WorkDoneProgressCreateParams;
}

export class WorkDoneProgressCancelParams {
    token: ProgressToken,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !WorkDoneProgressCancelParams;
}

export class WorkDoneProgressBegin {
    title: &[]u8,
    cancellable: bool?,
    message: (&[]u8)?,
    percentage: u32?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !WorkDoneProgressBegin;
}

export class WorkDoneProgressReport {
    cancellable: bool?,
    message: (&[]u8)?,
    percentage: u32?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !WorkDoneProgressReport;
}

export class WorkDoneProgressEnd {
    message: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !WorkDoneProgressEnd;
}

export union WorkDoneProgress {
    Begin: WorkDoneProgressBegin,
    Report: WorkDoneProgressReport,
    End: WorkDoneProgressEnd,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !WorkDoneProgress;
}

export class MessageType {
    value: i32,
    fn eql(other: MessageType): bool;
    fn toJson(): JsonValue;
}

export class WindowClientCapabilities {
    work_done_progress: bool?,
    show_message: ShowMessageRequestClientCapabilities?,
    show_document: ShowDocumentClientCapabilities?,
}

export class ShowMessageRequestClientCapabilities {
    message_action_item: MessageActionItemCapabilities?,
}

export class MessageActionItemCapabilities {
    additional_properties_support: bool?,
}

export union MessageActionItemProperty {
    String: &[]u8,
    Boolean: bool,
    Integer: i32,
    Object: JsonValue,
    fn toJson(): JsonValue;
}

export class MessageActionItemPropEntry {
    key: &[]u8,
    value: MessageActionItemProperty,
}

export class MessageActionItem {
    title: &[]u8,
    properties: &[]MessageActionItemPropEntry,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class LogMessageParams {
    typ: MessageType,
    message: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !LogMessageParams;
}

export class ShowMessageParams {
    typ: MessageType,
    message: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !ShowMessageParams;
}

export class ShowMessageRequestParams {
    typ: MessageType,
    message: &[]u8,
    actions: (&[]MessageActionItem)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class ShowDocumentClientCapabilities {
    support: bool,
}

export class ShowDocumentParams {
    uri: Uri,
    external: bool?,
    take_focus: bool?,
    selection: Range?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !ShowDocumentParams;
}

export class ShowDocumentResult {
    success: bool,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !ShowDocumentResult;
}

export class WorkspaceFoldersServerCapabilities {
    supported: bool?,
    change_notifications: OneOf(bool, []const u8)?,
}

export class WorkspaceFolder {
    uri: Uri,
    name: &[]u8,
    fn eql(other: WorkspaceFolder): bool;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !WorkspaceFolder;
}

export class WorkspaceFoldersChangeEvent {
    added: &[]WorkspaceFolder,
    removed: &[]WorkspaceFolder,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class DidChangeWorkspaceFoldersParams {
    event: WorkspaceFoldersChangeEvent,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class WorkspaceFileOperationsClientCapabilities {
    dynamic_registration: bool?,
    did_create: bool?,
    will_create: bool?,
    did_rename: bool?,
    will_rename: bool?,
    did_delete: bool?,
    will_delete: bool?,
}

export class WorkspaceFileOperationsServerCapabilities {
    did_create: FileOperationRegistrationOptions?,
    will_create: FileOperationRegistrationOptions?,
    did_rename: FileOperationRegistrationOptions?,
    will_rename: FileOperationRegistrationOptions?,
    did_delete: FileOperationRegistrationOptions?,
    will_delete: FileOperationRegistrationOptions?,
}

export class FileOperationRegistrationOptions {
    filters: &[]FileOperationFilter,
}

export class FileOperationFilter {
    scheme: (&[]u8)?,
    pattern: FileOperationPattern,
}

export enum FileOperationPatternKind {
    File,
    Folder
}

export class FileOperationPatternOptions {
    ignore_case: bool?,
}

export class FileOperationPattern {
    glob: &[]u8,
    matches: FileOperationPatternKind?,
    options: FileOperationPatternOptions?,
}

export class FileCreate {
    uri: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !FileCreate;
}

export class CreateFilesParams {
    files: &[]FileCreate,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class FileRename {
    old_uri: &[]u8,
    new_uri: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !FileRename;
}

export class RenameFilesParams {
    files: &[]FileRename,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class FileDelete {
    uri: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !FileDelete;
}

export class DeleteFilesParams {
    files: &[]FileDelete,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class TextDocumentSyncKind {
    value: i32,
    fn eql(other: TextDocumentSyncKind): bool;
    fn toJson(): JsonValue;
}

export class TextDocumentSyncClientCapabilities {
    dynamic_registration: bool?,
    will_save: bool?,
    will_save_wait_until: bool?,
    did_save: bool?,
}

export class SaveOptions {
    include_text: bool?,
}

export union TextDocumentSyncSaveOptions {
    Supported: bool,
    SaveOptions: SaveOptions,
}

export class TextDocumentSyncOptions {
    open_close: bool?,
    change: TextDocumentSyncKind?,
    will_save: bool?,
    will_save_wait_until: bool?,
    save: TextDocumentSyncSaveOptions?,
}

export union TextDocumentSyncCapability {
    Kind: TextDocumentSyncKind,
    Options: TextDocumentSyncOptions,
}

export class DidOpenTextDocumentParams {
    text_document: TextDocumentItem,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !DidOpenTextDocumentParams;
}

export class TextDocumentContentChangeEvent {
    range: Range?,
    range_length: u32?,
    text: &[]u8,
    fn isFullSync(): bool;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !TextDocumentContentChangeEvent;
}

export class DidChangeTextDocumentParams {
    text_document: VersionedTextDocumentIdentifier,
    content_changes: &[]TextDocumentContentChangeEvent,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class TextDocumentChangeRegistrationOptions {
    document_selector: DocumentSelector?,
    sync_kind: i32,
}

export class TextDocumentSaveReason {
    value: i32,
    fn eql(other: TextDocumentSaveReason): bool;
    fn toJson(): JsonValue;
}

export class WillSaveTextDocumentParams {
    text_document: TextDocumentIdentifier,
    reason: TextDocumentSaveReason,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class DidCloseTextDocumentParams {
    text_document: TextDocumentIdentifier,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class DidSaveTextDocumentParams {
    text_document: TextDocumentIdentifier,
    text: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class TextDocumentSaveRegistrationOptions {
    include_text: bool?,
    document_selector: DocumentSelector?,
}

export class PublishDiagnosticsClientCapabilities {
    related_information: bool?,
    tag_support: TagSupport(DiagnosticTag)?,
    version_support: bool?,
    code_description_support: bool?,
    data_support: bool?,
}

export class PublishDiagnosticsParams {
    uri: Uri,
    diagnostics: &[]Diagnostic,
    version: i32?,
    fn new(uri: Uri, diagnostics: &[]Diagnostic, version: i32?): PublishDiagnosticsParams;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(allocator: std.mem.Allocator, val: JsonValue): !PublishDiagnosticsParams;
}

export class InsertTextFormat {
    value: i32,
    fn eql(other: InsertTextFormat): bool;
    fn toJson(): JsonValue;
    fn fromJson(val: JsonValue): !InsertTextFormat;
}

export class CompletionItemKind {
    value: i32,
    fn eql(other: CompletionItemKind): bool;
    fn name(): &[]u8;
    fn toJson(): JsonValue;
    fn fromJson(val: JsonValue): !CompletionItemKind;
}

export class InsertTextMode {
    value: i32,
    fn eql(other: InsertTextMode): bool;
    fn toJson(): JsonValue;
}

export class CompletionItemTag {
    value: i32,
    fn eql(other: CompletionItemTag): bool;
    fn toJson(): JsonValue;
}

export class CompletionItemCapabilityResolveSupport {
    properties: &[]&[]u8,
}

export class InsertTextModeSupport {
    value_set: &[]InsertTextMode,
}

export class CompletionItemCapability {
    snippet_support: bool?,
    commit_characters_support: bool?,
    documentation_format: (&[]MarkupKind)?,
    deprecated_support: bool?,
    preselect_support: bool?,
    tag_support: TagSupport(CompletionItemTag)?,
    insert_replace_support: bool?,
    resolve_support: CompletionItemCapabilityResolveSupport?,
    insert_text_mode_support: InsertTextModeSupport?,
    label_details_support: bool?,
}

export class CompletionItemKindCapability {
    value_set: (&[]CompletionItemKind)?,
}

export class CompletionListCapability {
    item_defaults: (&[]&[]u8)?,
}

export class CompletionClientCapabilities {
    dynamic_registration: bool?,
    completion_item: CompletionItemCapability?,
    completion_item_kind: CompletionItemKindCapability?,
    context_support: bool?,
    insert_text_mode: InsertTextMode?,
    completion_list: CompletionListCapability?,
}

export class InsertReplaceEdit {
    new_text: &[]u8,
    insert: Range,
    replace: Range,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !InsertReplaceEdit;
}

export union CompletionTextEdit {
    Edit: TextEdit,
    InsertAndReplace: InsertReplaceEdit,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class CompletionOptionsCompletionItem {
    label_details_support: bool?,
}

export class CompletionOptions {
    resolve_provider: bool?,
    trigger_characters: (&[]&[]u8)?,
    all_commit_characters: (&[]&[]u8)?,
    work_done_progress_options: WorkDoneProgressOptions,
    completion_item: CompletionOptionsCompletionItem?,
}

export class CompletionRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions,
    completion_options: CompletionOptions,
}

export class CompletionTriggerKind {
    value: i32,
    fn eql(other: CompletionTriggerKind): bool;
    fn toJson(): JsonValue;
}

export class CompletionContext {
    trigger_kind: CompletionTriggerKind,
    trigger_character: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class CompletionParams {
    text_document_position: TextDocumentPositionParams,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
    context: CompletionContext?,
}

export class CompletionItemLabelDetails {
    detail: (&[]u8)?,
    description: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): CompletionItemLabelDetails;
}

export class CompletionItem {
    label: &[]u8,
    label_details: CompletionItemLabelDetails?,
    kind: CompletionItemKind?,
    detail: (&[]u8)?,
    documentation: Documentation?,
    deprecated: bool?,
    preselect: bool?,
    sort_text: (&[]u8)?,
    filter_text: (&[]u8)?,
    insert_text: (&[]u8)?,
    insert_text_format: InsertTextFormat?,
    insert_text_mode: InsertTextMode?,
    text_edit: CompletionTextEdit?,
    additional_text_edits: (&[]TextEdit)?,
    command: Command?,
    commit_characters: (&[]&[]u8)?,
    data: JsonValue?,
    tags: (&[]CompletionItemTag)?,
    fn newSimple(label: &[]u8, detail: &[]u8): CompletionItem;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !CompletionItem;
}

export class CompletionList {
    is_incomplete: bool,
    items: &[]CompletionItem,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export union CompletionResponse {
    Array: &[]CompletionItem,
    List: CompletionList,
}

export class HoverClientCapabilities {
    dynamic_registration: bool?,
    content_format: (&[]MarkupKind)?,
}

export class HoverOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export class HoverRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions,
    hover_options: HoverOptions,
}

export union HoverProviderCapability {
    Simple: bool,
    Options: HoverOptions,
}

export class HoverParams {
    text_document_position_params: TextDocumentPositionParams,
    work_done_progress_params: WorkDoneProgressParams,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export union HoverContents {
    Scalar: MarkedString,
    Array: &[]MarkedString,
    Markup: MarkupContent,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class Hover {
    contents: HoverContents,
    range: Range?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class ParameterInformationSettings {
    label_offset_support: bool?,
}

export class SignatureInformationSettings {
    documentation_format: (&[]MarkupKind)?,
    parameter_information: ParameterInformationSettings?,
    active_parameter_support: bool?,
}

export class SignatureHelpClientCapabilities {
    dynamic_registration: bool?,
    signature_information: SignatureInformationSettings?,
    context_support: bool?,
}

export class SignatureHelpOptions {
    trigger_characters: (&[]&[]u8)?,
    retrigger_characters: (&[]&[]u8)?,
    work_done_progress_options: WorkDoneProgressOptions,
}

export class SignatureHelpRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions,
}

export class SignatureHelpTriggerKind {
    value: i32,
    fn eql(other: SignatureHelpTriggerKind): bool;
    fn toJson(): JsonValue;
}

export union ParameterLabel {
    Simple: &[]u8,
    LabelOffsets: [2]u32,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class ParameterInformation {
    label: ParameterLabel,
    documentation: Documentation?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class SignatureInformation {
    label: &[]u8,
    documentation: Documentation?,
    parameters: (&[]ParameterInformation)?,
    active_parameter: u32?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class SignatureHelp {
    signatures: &[]SignatureInformation,
    active_signature: u32?,
    active_parameter: u32?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class SignatureHelpContext {
    trigger_kind: SignatureHelpTriggerKind,
    trigger_character: (&[]u8)?,
    is_retrigger: bool,
    active_signature_help: SignatureHelp?,
}

export class SignatureHelpParams {
    context: SignatureHelpContext?,
    text_document_position_params: TextDocumentPositionParams,
    work_done_progress_params: WorkDoneProgressParams,
}

export class DocumentHighlightParams {
    text_document_position_params: TextDocumentPositionParams,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class DocumentHighlightKind {
    value: i32,
    fn eql(other: DocumentHighlightKind): bool;
    fn toJson(): JsonValue;
    fn fromJson(val: JsonValue): !DocumentHighlightKind;
}

export class DocumentHighlight {
    range: Range,
    kind: DocumentHighlightKind?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !DocumentHighlight;
}

export class DocumentSymbolClientCapabilities {
    dynamic_registration: bool?,
    symbol_kind: SymbolKindCapability?,
    hierarchical_document_symbol_support: bool?,
    tag_support: TagSupport(SymbolTag)?,
}

export class DocumentSymbolParams {
    text_document: TextDocumentIdentifier,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class DocumentSymbol {
    name: &[]u8,
    detail: (&[]u8)?,
    kind: SymbolKind,
    tags: (&[]SymbolTag)?,
    deprecated: bool?,
    range: Range,
    selection_range: Range,
    children: (&[]DocumentSymbol)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class SymbolInformation {
    name: &[]u8,
    kind: SymbolKind,
    tags: (&[]SymbolTag)?,
    deprecated: bool?,
    location: Location,
    container_name: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !SymbolInformation;
}

export union DocumentSymbolResponse {
    Flat: &[]SymbolInformation,
    Nested: &[]DocumentSymbol,
}

export class WorkspaceSymbolResolveSupportCapability {
    properties: &[]&[]u8,
}

export class WorkspaceSymbolClientCapabilities {
    dynamic_registration: bool?,
    symbol_kind: SymbolKindCapability?,
    tag_support: TagSupport(SymbolTag)?,
    resolve_support: WorkspaceSymbolResolveSupportCapability?,
}

export class WorkspaceSymbolParams {
    partial_result_params: PartialResultParams,
    work_done_progress_params: WorkDoneProgressParams,
    query: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class WorkspaceLocation {
    uri: Uri,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !WorkspaceLocation;
}

export class WorkspaceSymbol {
    name: &[]u8,
    kind: SymbolKind,
    tags: (&[]SymbolTag)?,
    container_name: (&[]u8)?,
    location: OneOf(Location, WorkspaceLocation),
    data: LSPAny?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export union WorkspaceSymbolResponse {
    Flat: &[]SymbolInformation,
    Nested: &[]WorkspaceSymbol,
}

export class CodeActionKind {
    value: &[]u8,
    fn new(tag: &[]u8): CodeActionKind;
    fn asStr(): &[]u8;
    fn eql(other: CodeActionKind): bool;
    fn toJson(): JsonValue;
}

export class CodeActionCapabilityResolveSupport {
    properties: &[]&[]u8,
}

export class CodeActionKindLiteralSupport {
    value_set: &[]&[]u8,
}

export class CodeActionLiteralSupport {
    code_action_kind: CodeActionKindLiteralSupport,
}

export class CodeActionClientCapabilities {
    dynamic_registration: bool?,
    code_action_literal_support: CodeActionLiteralSupport?,
    is_preferred_support: bool?,
    disabled_support: bool?,
    data_support: bool?,
    resolve_support: CodeActionCapabilityResolveSupport?,
    honors_change_annotations: bool?,
}

export class CodeActionOptions {
    code_action_kinds: (&[]CodeActionKind)?,
    work_done_progress_options: WorkDoneProgressOptions,
    resolve_provider: bool?,
}

export union CodeActionProviderCapability {
    Simple: bool,
    Options: CodeActionOptions,
}

export class CodeActionDisabled {
    reason: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !CodeActionDisabled;
}

export class CodeActionTriggerKind {
    value: i32,
    fn eql(other: CodeActionTriggerKind): bool;
    fn toJson(): JsonValue;
}

export class CodeActionContext {
    diagnostics: &[]Diagnostic,
    only: (&[]CodeActionKind)?,
    trigger_kind: CodeActionTriggerKind?,
}

export class CodeActionParams {
    text_document: TextDocumentIdentifier,
    range: Range,
    context: CodeActionContext,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class CodeAction {
    title: &[]u8,
    kind: CodeActionKind?,
    diagnostics: (&[]Diagnostic)?,
    edit: WorkspaceEdit?,
    command: Command?,
    is_preferred: bool?,
    disabled: CodeActionDisabled?,
    data: JsonValue?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export union CodeActionOrCommand {
    Command: Command,
    CodeAction: CodeAction,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class CodeLensOptions {
    resolve_provider: bool?,
}

export class CodeLensParams {
    text_document: TextDocumentIdentifier,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class CodeLens {
    range: Range,
    command: Command?,
    data: JsonValue?,
    fn isResolved(): bool;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !CodeLens;
}

export class CodeLensWorkspaceClientCapabilities {
    refresh_support: bool?,
}

export class DocumentLinkClientCapabilities {
    dynamic_registration: bool?,
    tooltip_support: bool?,
}

export class DocumentLinkOptions {
    resolve_provider: bool?,
    work_done_progress_options: WorkDoneProgressOptions,
}

export class DocumentLinkParams {
    text_document: TextDocumentIdentifier,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class DocumentLink {
    range: Range,
    target: Uri?,
    tooltip: (&[]u8)?,
    data: JsonValue?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !DocumentLink;
}

export class ColorProviderOptions {
}

export class StaticTextDocumentColorProviderOptions {
    document_selector: DocumentSelector?,
    id: (&[]u8)?,
}

export union ColorProviderCapability {
    Simple: bool,
    ColorProvider: ColorProviderOptions,
    Options: StaticTextDocumentColorProviderOptions,
}

export class DocumentColorParams {
    text_document: TextDocumentIdentifier,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class Color {
    red: f32,
    green: f32,
    blue: f32,
    alpha: f32,
    fn rgba(r: f32, g: f32, b: f32, a: f32): Color;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !Color;
}

export class ColorInformation {
    range: Range,
    color: Color,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !ColorInformation;
}

export class ColorPresentationParams {
    text_document: TextDocumentIdentifier,
    color: Color,
    range: Range,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class ColorPresentation {
    label: &[]u8,
    text_edit: TextEdit?,
    additional_text_edits: (&[]TextEdit)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !ColorPresentation;
}

export class DocumentOnTypeFormattingOptions {
    first_trigger_character: &[]u8,
    more_trigger_character: (&[]&[]u8)?,
}

export union FormattingProperty {
    Bool: bool,
    Number: i32,
    String: &[]u8,
    fn toJson(): JsonValue;
}

export class FormattingPropertyEntry {
    key: &[]u8,
    value: FormattingProperty,
}

export class FormattingOptions {
    tab_size: u32,
    insert_spaces: bool,
    properties: &[]FormattingPropertyEntry,
    trim_trailing_whitespace: bool?,
    insert_final_newline: bool?,
    trim_final_newlines: bool?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !FormattingOptions;
}

export class DocumentFormattingParams {
    text_document: TextDocumentIdentifier,
    options: FormattingOptions,
    work_done_progress_params: WorkDoneProgressParams,
}

export class DocumentRangeFormattingParams {
    text_document: TextDocumentIdentifier,
    range: Range,
    options: FormattingOptions,
    work_done_progress_params: WorkDoneProgressParams,
}

export class DocumentOnTypeFormattingParams {
    text_document_position: TextDocumentPositionParams,
    ch: &[]u8,
    options: FormattingOptions,
}

export class DocumentOnTypeFormattingRegistrationOptions {
    document_selector: DocumentSelector?,
    first_trigger_character: &[]u8,
    more_trigger_character: (&[]&[]u8)?,
}

export class RenameParams {
    text_document_position: TextDocumentPositionParams,
    new_name: &[]u8,
    work_done_progress_params: WorkDoneProgressParams,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class RenameOptions {
    prepare_provider: bool?,
    work_done_progress_options: WorkDoneProgressOptions,
}

export class PrepareSupportDefaultBehavior {
    value: i32,
    fn eql(other: PrepareSupportDefaultBehavior): bool;
    fn toJson(): JsonValue;
}

export class RenameClientCapabilities {
    dynamic_registration: bool?,
    prepare_support: bool?,
    prepare_support_default_behavior: PrepareSupportDefaultBehavior?,
    honors_change_annotations: bool?,
}

export class RangeWithPlaceholder {
    range: Range,
    placeholder: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class PrepareRenameDefaultBehavior {
    default_behavior: bool,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export union PrepareRenameResponse {
    Range: Range,
    RangeWithPlaceholder: RangeWithPlaceholder,
    DefaultBehavior: PrepareRenameDefaultBehavior,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class FoldingRangeParams {
    text_document: TextDocumentIdentifier,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class FoldingProviderOptions {
}

export union FoldingRangeProviderCapability {
    Simple: bool,
    FoldingProvider: FoldingProviderOptions,
    Options: StaticTextDocumentColorProviderOptions,
}

export enum FoldingRangeKind {
    Comment,
    Imports,
    Region
}

export class FoldingRangeKindCapability {
    value_set: (&[]FoldingRangeKind)?,
}

export class FoldingRangeCapability {
    collapsed_text: bool?,
}

export class FoldingRangeClientCapabilities {
    dynamic_registration: bool?,
    range_limit: u32?,
    line_folding_only: bool?,
    folding_range_kind: FoldingRangeKindCapability?,
    folding_range: FoldingRangeCapability?,
}

export class FoldingRange {
    start_line: u32,
    start_character: u32?,
    end_line: u32,
    end_character: u32?,
    kind: FoldingRangeKind?,
    collapsed_text: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !FoldingRange;
}

export class SelectionRangeClientCapabilities {
    dynamic_registration: bool?,
}

export class SelectionRangeOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export class SelectionRangeRegistrationOptions {
    selection_range_options: SelectionRangeOptions,
    registration_options: StaticTextDocumentRegistrationOptions,
}

export union SelectionRangeProviderCapability {
    Simple: bool,
    Options: SelectionRangeOptions,
    RegistrationOptions: SelectionRangeRegistrationOptions,
}

export class SelectionRangeParams {
    text_document: TextDocumentIdentifier,
    positions: &[]Position,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class SelectionRange {
    range: Range,
    parent: (&SelectionRange)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn depth(): usize;
}

export class CallHierarchyOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export union CallHierarchyServerCapability {
    Simple: bool,
    Options: CallHierarchyOptions,
}

export class CallHierarchyPrepareParams {
    text_document_position_params: TextDocumentPositionParams,
    work_done_progress_params: WorkDoneProgressParams,
}

export class CallHierarchyItem {
    name: &[]u8,
    kind: SymbolKind,
    tags: (&[]SymbolTag)?,
    detail: (&[]u8)?,
    uri: Uri,
    range: Range,
    selection_range: Range,
    data: JsonValue?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !CallHierarchyItem;
}

export class CallHierarchyIncomingCallsParams {
    item: CallHierarchyItem,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class CallHierarchyIncomingCall {
    from: CallHierarchyItem,
    from_ranges: &[]Range,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class CallHierarchyOutgoingCallsParams {
    item: CallHierarchyItem,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class CallHierarchyOutgoingCall {
    to: CallHierarchyItem,
    from_ranges: &[]Range,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class TypeHierarchyOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export class TypeHierarchyRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions,
    type_hierarchy_options: TypeHierarchyOptions,
    static_registration_options: StaticRegistrationOptions,
}

export union TypeHierarchyProviderCapability {
    Simple: bool,
    Options: TypeHierarchyOptions,
    RegistrationOptions: TypeHierarchyRegistrationOptions,
}

export class TypeHierarchyPrepareParams {
    text_document_position_params: TextDocumentPositionParams,
    work_done_progress_params: WorkDoneProgressParams,
}

export class TypeHierarchyItem {
    name: &[]u8,
    kind: SymbolKind,
    tags: SymbolTag?,
    detail: (&[]u8)?,
    uri: Uri,
    range: Range,
    selection_range: Range,
    data: LSPAny?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !TypeHierarchyItem;
}

export class TypeHierarchySupertypesParams {
    item: TypeHierarchyItem,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class TypeHierarchySubtypesParams {
    item: TypeHierarchyItem,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class SemanticTokenType {
    value: &[]u8,
    fn new(tag: &[]u8): SemanticTokenType;
    fn asStr(): &[]u8;
    fn eql(other: SemanticTokenType): bool;
    fn toJson(): JsonValue;
}

export class SemanticTokenModifier {
    value: &[]u8,
    fn new(tag: &[]u8): SemanticTokenModifier;
    fn asStr(): &[]u8;
    fn eql(other: SemanticTokenModifier): bool;
    fn toJson(): JsonValue;
}

export class TokenFormat {
    value: &[]u8,
    fn new(tag: &[]u8): TokenFormat;
    fn asStr(): &[]u8;
}

export class SemanticTokensLegend {
    token_types: &[]SemanticTokenType,
    token_modifiers: &[]SemanticTokenModifier,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class SemanticToken {
    delta_line: u32,
    delta_start: u32,
    length: u32,
    token_type: u32,
    token_modifiers_bitset: u32,
    fn eql(other: SemanticToken): bool;
}

export class AbsoluteSemanticToken {
    line: u32,
    start: u32,
    length: u32,
    token_type: u32,
    token_modifiers_bitset: u32,
}

export fn encodeSemanticTokensFlat(allocator: std.mem.Allocator, tokens: &[]SemanticToken): ![]u32;
export fn decodeSemanticTokensFlat(allocator: std.mem.Allocator, data: &[]u32): ![]SemanticToken;
export fn deltaEncodeSemanticTokens(allocator: std.mem.Allocator, abs_tokens: &[]AbsoluteSemanticToken): ![]SemanticToken;
export fn deltaDecodeSemanticTokens(allocator: std.mem.Allocator, rel_tokens: &[]SemanticToken): ![]AbsoluteSemanticToken;
export class SemanticTokens {
    result_id: (&[]u8)?,
    data: &[]SemanticToken,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(allocator: std.mem.Allocator, val: JsonValue): !SemanticTokens;
}

export class SemanticTokensPartialResult {
    data: &[]SemanticToken,
}

export union SemanticTokensResult {
    Tokens: SemanticTokens,
    Partial: SemanticTokensPartialResult,
}

export class SemanticTokensEdit {
    start: u32,
    delete_count: u32,
    data: (&[]SemanticToken)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class SemanticTokensDelta {
    result_id: (&[]u8)?,
    edits: &[]SemanticTokensEdit,
}

export class SemanticTokensDeltaPartialResult {
    edits: &[]SemanticTokensEdit,
}

export union SemanticTokensFullDeltaResult {
    Tokens: SemanticTokens,
    TokensDelta: SemanticTokensDelta,
    PartialTokensDelta: SemanticTokensDeltaPartialResult,
}

export class SemanticTokensFullDeltaOption {
    delta: bool?,
}

export union SemanticTokensFullOptions {
    Bool: bool,
    Delta: SemanticTokensFullDeltaOption,
}

export class SemanticTokensClientCapabilitiesRequests {
    range: bool?,
    full: SemanticTokensFullOptions?,
}

export class SemanticTokensClientCapabilities {
    dynamic_registration: bool?,
    requests: SemanticTokensClientCapabilitiesRequests,
    token_types: &[]SemanticTokenType,
    token_modifiers: &[]SemanticTokenModifier,
    formats: &[]TokenFormat,
    overlapping_token_support: bool?,
    multiline_token_support: bool?,
    server_cancel_support: bool?,
    augments_syntax_tokens: bool?,
}

export class SemanticTokensOptions {
    work_done_progress_options: WorkDoneProgressOptions,
    legend: SemanticTokensLegend,
    range: bool?,
    full: SemanticTokensFullOptions?,
}

export class SemanticTokensRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions,
    semantic_tokens_options: SemanticTokensOptions,
    static_registration_options: StaticRegistrationOptions,
}

export union SemanticTokensServerCapabilities {
    SemanticTokensOptions: SemanticTokensOptions,
    SemanticTokensRegistrationOptions: SemanticTokensRegistrationOptions,
}

export class SemanticTokensWorkspaceClientCapabilities {
    refresh_support: bool?,
}

export class SemanticTokensParams {
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
    text_document: TextDocumentIdentifier,
}

export class SemanticTokensDeltaParams {
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
    text_document: TextDocumentIdentifier,
    previous_result_id: &[]u8,
}

export class SemanticTokensRangeParams {
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
    text_document: TextDocumentIdentifier,
    range: Range,
}

export union SemanticTokensRangeResult {
    Tokens: SemanticTokens,
    Partial: SemanticTokensPartialResult,
}

export class InlayHintResolveClientCapabilities {
    properties: &[]&[]u8,
}

export class InlayHintClientCapabilities {
    dynamic_registration: bool?,
    resolve_support: InlayHintResolveClientCapabilities?,
}

export class InlayHintWorkspaceClientCapabilities {
    refresh_support: bool?,
}

export class InlayHintOptions {
    work_done_progress_options: WorkDoneProgressOptions,
    resolve_provider: bool?,
}

export class InlayHintRegistrationOptions {
    inlay_hint_options: InlayHintOptions,
    text_document_registration_options: TextDocumentRegistrationOptions,
    static_registration_options: StaticRegistrationOptions,
}

export union InlayHintServerCapabilities {
    Options: InlayHintOptions,
    RegistrationOptions: InlayHintRegistrationOptions,
}

export class InlayHintParams {
    work_done_progress_params: WorkDoneProgressParams,
    text_document: TextDocumentIdentifier,
    range: Range,
}

export class InlayHintKind {
    value: i32,
    fn eql(other: InlayHintKind): bool;
    fn toJson(): JsonValue;
}

export union InlayHintTooltip {
    String: &[]u8,
    MarkupContent: MarkupContent,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class InlayHintLabelPart {
    value: &[]u8,
    tooltip: InlayHintLabelPartTooltip?,
    location: Location?,
    command: Command?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export union InlayHintLabel {
    String: &[]u8,
    LabelParts: &[]InlayHintLabelPart,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class InlayHint {
    position: Position,
    label: InlayHintLabel,
    kind: InlayHintKind?,
    text_edits: (&[]TextEdit)?,
    tooltip: InlayHintTooltip?,
    padding_left: bool?,
    padding_right: bool?,
    data: LSPAny?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class InlineValueOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export class InlineValueRegistrationOptions {
    inline_value_options: InlineValueOptions,
    text_document_registration_options: TextDocumentRegistrationOptions,
    static_registration_options: StaticRegistrationOptions,
}

export union InlineValueServerCapabilities {
    Options: InlineValueOptions,
    RegistrationOptions: InlineValueRegistrationOptions,
}

export class InlineValueContext {
    frame_id: i32,
    stopped_location: Range,
}

export class InlineValueParams {
    work_done_progress_params: WorkDoneProgressParams,
    text_document: TextDocumentIdentifier,
    range: Range,
    context: InlineValueContext,
}

export class InlineValueText {
    range: Range,
    text: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !InlineValueText;
}

export class InlineValueVariableLookup {
    range: Range,
    variable_name: (&[]u8)?,
    case_sensitive_lookup: bool,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !InlineValueVariableLookup;
}

export class InlineValueEvaluatableExpression {
    range: Range,
    expression: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !InlineValueEvaluatableExpression;
}

export union InlineValue {
    Text: InlineValueText,
    VariableLookup: InlineValueVariableLookup,
    EvaluatableExpression: InlineValueEvaluatableExpression,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class InlineValueWorkspaceClientCapabilities {
    refresh_support: bool?,
}

export class InlineCompletionClientCapabilities {
    dynamic_registration: bool?,
}

export class InlineCompletionOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export class InlineCompletionRegistrationOptions {
    inline_completion_options: InlineCompletionOptions,
    text_document_registration_options: TextDocumentRegistrationOptions,
    static_registration_options: StaticRegistrationOptions,
}

export class InlineCompletionTriggerKind {
    value: i32,
    fn eql(other: InlineCompletionTriggerKind): bool;
    fn toJson(): JsonValue;
}

export class SelectedCompletionInfo {
    range: Range,
    text: &[]u8,
}

export class InlineCompletionContext {
    trigger_kind: InlineCompletionTriggerKind,
    selected_completion_info: SelectedCompletionInfo?,
}

export class InlineCompletionParams {
    work_done_progress_params: WorkDoneProgressParams,
    text_document_position: TextDocumentPositionParams,
    context: InlineCompletionContext,
}

export class InlineCompletionItem {
    insert_text: &[]u8,
    filter_text: (&[]u8)?,
    range: Range?,
    command: Command?,
    insert_text_format: InsertTextFormat?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !InlineCompletionItem;
}

export class InlineCompletionList {
    items: &[]InlineCompletionItem,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export union InlineCompletionResponse {
    Array: &[]InlineCompletionItem,
    List: InlineCompletionList,
}

export class LinkedEditingRangeOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export class LinkedEditingRangeRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions,
    linked_editing_range_options: LinkedEditingRangeOptions,
    static_registration_options: StaticRegistrationOptions,
}

export union LinkedEditingRangeServerCapabilities {
    Simple: bool,
    Options: LinkedEditingRangeOptions,
    RegistrationOptions: LinkedEditingRangeRegistrationOptions,
}

export class LinkedEditingRangeParams {
    text_document_position_params: TextDocumentPositionParams,
    work_done_progress_params: WorkDoneProgressParams,
}

export class LinkedEditingRanges {
    ranges: &[]Range,
    word_pattern: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(allocator: std.mem.Allocator, val: JsonValue): !LinkedEditingRanges;
}

export class MonikerOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export class MonikerRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions,
    moniker_options: MonikerOptions,
}

export union MonikerServerCapabilities {
    Options: MonikerOptions,
    RegistrationOptions: MonikerRegistrationOptions,
}

export enum UniquenessLevel {
    Document,
    Project,
    Group,
    Scheme,
    Global
}

export enum MonikerKind {
    Import,
    Export,
    Local
}

export class MonikerParams {
    text_document_position_params: TextDocumentPositionParams,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class Moniker {
    scheme: &[]u8,
    identifier: &[]u8,
    unique: UniquenessLevel,
    kind: MonikerKind?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !Moniker;
}

export class ReferenceContext {
    include_declaration: bool,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !ReferenceContext;
}

export class ReferenceParams {
    text_document_position: TextDocumentPositionParams,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
    context: ReferenceContext,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class DiagnosticClientCapabilities {
    dynamic_registration: bool?,
    related_document_support: bool?,
}

export class DiagnosticOptions {
    identifier: (&[]u8)?,
    inter_file_dependencies: bool,
    workspace_diagnostics: bool,
    work_done_progress_options: WorkDoneProgressOptions,
}

export class DiagnosticRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions,
    diagnostic_options: DiagnosticOptions,
    static_registration_options: StaticRegistrationOptions,
}

export union DiagnosticServerCapabilities {
    Options: DiagnosticOptions,
    RegistrationOptions: DiagnosticRegistrationOptions,
}

export class DocumentDiagnosticParams {
    text_document: TextDocumentIdentifier,
    identifier: (&[]u8)?,
    previous_result_id: (&[]u8)?,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class FullDocumentDiagnosticReport {
    result_id: (&[]u8)?,
    items: &[]Diagnostic,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class UnchangedDocumentDiagnosticReport {
    result_id: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export union DocumentDiagnosticReportKind {
    Full: FullDocumentDiagnosticReport,
    Unchanged: UnchangedDocumentDiagnosticReport,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class RelatedDocumentDiagnosticEntry {
    uri: Uri,
    report: DocumentDiagnosticReportKind,
}

export class RelatedFullDocumentDiagnosticReport {
    related_documents: (&[]RelatedDocumentDiagnosticEntry)?,
    full_document_diagnostic_report: FullDocumentDiagnosticReport,
}

export class RelatedUnchangedDocumentDiagnosticReport {
    related_documents: (&[]RelatedDocumentDiagnosticEntry)?,
    unchanged_document_diagnostic_report: UnchangedDocumentDiagnosticReport,
}

export union DocumentDiagnosticReport {
    Full: RelatedFullDocumentDiagnosticReport,
    Unchanged: RelatedUnchangedDocumentDiagnosticReport,
}

export class DocumentDiagnosticReportPartialResult {
    related_documents: (&[]RelatedDocumentDiagnosticEntry)?,
}

export union DocumentDiagnosticReportResult {
    Report: DocumentDiagnosticReport,
    Partial: DocumentDiagnosticReportPartialResult,
}

export class DiagnosticServerCancellationData {
    retrigger_request: bool,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class DiagnosticWorkspaceClientCapabilities {
    refresh_support: bool?,
}

export class PreviousResultId {
    uri: Uri,
    value: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !PreviousResultId;
}

export class WorkspaceDiagnosticParams {
    identifier: (&[]u8)?,
    previous_result_ids: &[]PreviousResultId,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class WorkspaceFullDocumentDiagnosticReport {
    uri: Uri,
    version: i64?,
    full_document_diagnostic_report: FullDocumentDiagnosticReport,
}

export class WorkspaceUnchangedDocumentDiagnosticReport {
    uri: Uri,
    version: i64?,
    unchanged_document_diagnostic_report: UnchangedDocumentDiagnosticReport,
}

export union WorkspaceDocumentDiagnosticReport {
    Full: WorkspaceFullDocumentDiagnosticReport,
    Unchanged: WorkspaceUnchangedDocumentDiagnosticReport,
}

export class WorkspaceDiagnosticReport {
    items: &[]WorkspaceDocumentDiagnosticReport,
}

export class WorkspaceDiagnosticReportPartialResult {
    items: &[]WorkspaceDocumentDiagnosticReport,
}

export union WorkspaceDiagnosticReportResult {
    Report: WorkspaceDiagnosticReport,
    Partial: WorkspaceDiagnosticReportPartialResult,
}

export enum NotebookCellKind {
    Markup = 1,
    Code = 2
}

export class ExecutionSummary {
    execution_order: u32,
    success: bool?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !ExecutionSummary;
}

export class NotebookCell {
    kind: NotebookCellKind,
    document: Uri,
    metadata: LSPObject?,
    execution_summary: ExecutionSummary?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class NotebookDocument {
    uri: Uri,
    notebook_type: &[]u8,
    version: i32,
    metadata: LSPObject?,
    cells: &[]NotebookCell,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class NotebookDocumentSyncClientCapabilities {
    dynamic_registration: bool?,
    execution_summary_report: bool?,
}

export class NotebookDocumentClientCapabilities {
    synchronization: NotebookDocumentSyncClientCapabilities,
}

export class NotebookCellSelector {
    language: &[]u8,
}

export class NotebookDocumentFilterByType {
    notebook_type: &[]u8,
    scheme: (&[]u8)?,
    pattern: (&[]u8)?,
}

export class NotebookDocumentFilterByScheme {
    notebook_type: (&[]u8)?,
    scheme: &[]u8,
    pattern: (&[]u8)?,
}

export class NotebookDocumentFilterByPattern {
    notebook_type: (&[]u8)?,
    scheme: (&[]u8)?,
    pattern: &[]u8,
}

export union NotebookDocumentFilter {
    ByType: NotebookDocumentFilterByType,
    ByScheme: NotebookDocumentFilterByScheme,
    ByPattern: NotebookDocumentFilterByPattern,
}

export union Notebook {
    String: &[]u8,
    NotebookDocumentFilter: NotebookDocumentFilter,
}

export class NotebookSelectorByNotebook {
    notebook: Notebook,
    cells: (&[]NotebookCellSelector)?,
}

export class NotebookSelectorByCells {
    notebook: Notebook?,
    cells: &[]NotebookCellSelector,
}

export union NotebookSelector {
    ByNotebook: NotebookSelectorByNotebook,
    ByCells: NotebookSelectorByCells,
}

export class NotebookDocumentSyncOptions {
    notebook_selector: &[]NotebookSelector,
    save: bool?,
}

export class NotebookDocumentSyncRegistrationOptions {
    notebook_selector: &[]NotebookSelector,
    save: bool?,
    id: (&[]u8)?,
}

export class NotebookCellTextDocumentFilter {
    notebook: Notebook,
    language: (&[]u8)?,
}

export class NotebookDocumentIdentifier {
    uri: Uri,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class VersionedNotebookDocumentIdentifier {
    version: i32,
    uri: Uri,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !VersionedNotebookDocumentIdentifier;
}

export class DidOpenNotebookDocumentParams {
    notebook_document: NotebookDocument,
    cell_text_documents: &[]TextDocumentItem,
}

export class NotebookCellArrayChange {
    start: u32,
    delete_count: u32,
    cells: (&[]NotebookCell)?,
}

export class NotebookDocumentCellChangeStructure {
    array: NotebookCellArrayChange,
    did_open: (&[]TextDocumentItem)?,
    did_close: (&[]TextDocumentIdentifier)?,
}

export class NotebookDocumentChangeTextContent {
    document: VersionedTextDocumentIdentifier,
    changes: &[]TextDocumentContentChangeEvent,
}

export class NotebookDocumentCellChange {
    structure: NotebookDocumentCellChangeStructure?,
    data: (&[]NotebookCell)?,
    text_content: (&[]NotebookDocumentChangeTextContent)?,
}

export class NotebookDocumentChangeEvent {
    metadata: LSPObject?,
    cells: NotebookDocumentCellChange?,
}

export class DidChangeNotebookDocumentParams {
    notebook_document: VersionedNotebookDocumentIdentifier,
    change: NotebookDocumentChangeEvent,
}

export class DidSaveNotebookDocumentParams {
    notebook_document: NotebookDocumentIdentifier,
}

export class DidCloseNotebookDocumentParams {
    notebook_document: NotebookDocumentIdentifier,
    cell_text_documents: &[]TextDocumentIdentifier,
}

export class ClientInfo {
    name: &[]u8,
    version: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !ClientInfo;
}

export class ServerInfo {
    name: &[]u8,
    version: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !ServerInfo;
}

export class InitializedParams {
}

export class InitializeError {
    retry: bool,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class GenericOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export class GenericRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions,
    options: GenericOptions,
    static_registration_options: StaticRegistrationOptions,
}

export class GenericParams {
    text_document_position_params: TextDocumentPositionParams,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export class GotoCapability {
    dynamic_registration: bool?,
    link_support: bool?,
}

export enum ResourceOperationKind {
    Create,
    Rename,
    Delete
}

export enum FailureHandlingKind {
    Abort,
    Transactional,
    TextOnlyTransactional,
    Undo
}

export class ChangeAnnotationWorkspaceEditClientCapabilities {
    groups_on_label: bool?,
}

export class WorkspaceEditClientCapabilities {
    document_changes: bool?,
    resource_operations: (&[]ResourceOperationKind)?,
    failure_handling: FailureHandlingKind?,
    normalizes_line_endings: bool?,
    change_annotation_support: ChangeAnnotationWorkspaceEditClientCapabilities?,
}

export class DidChangeWatchedFilesClientCapabilities {
    dynamic_registration: bool?,
    relative_pattern_support: bool?,
}

export class WorkspaceClientCapabilities {
    apply_edit: bool?,
    workspace_edit: WorkspaceEditClientCapabilities?,
    did_change_configuration: DidChangeConfigurationClientCapabilities?,
    did_change_watched_files: DidChangeWatchedFilesClientCapabilities?,
    symbol: WorkspaceSymbolClientCapabilities?,
    execute_command: ExecuteCommandClientCapabilities?,
    workspace_folders: bool?,
    configuration: bool?,
    semantic_tokens: SemanticTokensWorkspaceClientCapabilities?,
    code_lens: CodeLensWorkspaceClientCapabilities?,
    file_operations: WorkspaceFileOperationsClientCapabilities?,
    inline_value: InlineValueWorkspaceClientCapabilities?,
    inlay_hint: InlayHintWorkspaceClientCapabilities?,
    diagnostic: DiagnosticWorkspaceClientCapabilities?,
}

export class TextDocumentClientCapabilities {
    synchronization: TextDocumentSyncClientCapabilities?,
    completion: CompletionClientCapabilities?,
    hover: HoverClientCapabilities?,
    signature_help: SignatureHelpClientCapabilities?,
    references: ReferenceClientCapabilities?,
    document_highlight: DocumentHighlightClientCapabilities?,
    document_symbol: DocumentSymbolClientCapabilities?,
    formatting: DocumentFormattingClientCapabilities?,
    range_formatting: DocumentRangeFormattingClientCapabilities?,
    on_type_formatting: DocumentOnTypeFormattingClientCapabilities?,
    declaration: GotoCapability?,
    definition: GotoCapability?,
    type_definition: GotoCapability?,
    implementation: GotoCapability?,
    code_action: CodeActionClientCapabilities?,
    code_lens: CodeLensClientCapabilities?,
    document_link: DocumentLinkClientCapabilities?,
    color_provider: DocumentColorClientCapabilities?,
    rename: RenameClientCapabilities?,
    publish_diagnostics: PublishDiagnosticsClientCapabilities?,
    folding_range: FoldingRangeClientCapabilities?,
    selection_range: SelectionRangeClientCapabilities?,
    linked_editing_range: LinkedEditingRangeClientCapabilities?,
    call_hierarchy: CallHierarchyClientCapabilities?,
    semantic_tokens: SemanticTokensClientCapabilities?,
    moniker: MonikerClientCapabilities?,
    type_hierarchy: TypeHierarchyClientCapabilities?,
    inline_value: InlineValueClientCapabilities?,
    inlay_hint: InlayHintClientCapabilities?,
    diagnostic: DiagnosticClientCapabilities?,
    inline_completion: InlineCompletionClientCapabilities?,
}

export class RegularExpressionsClientCapabilities {
    engine: &[]u8,
    version: (&[]u8)?,
}

export class MarkdownClientCapabilities {
    parser: &[]u8,
    version: (&[]u8)?,
    allowed_tags: (&[]&[]u8)?,
}

export class StaleRequestSupportClientCapabilities {
    cancel: bool,
    retry_on_content_modified: &[]&[]u8,
}

export class GeneralClientCapabilities {
    regular_expressions: RegularExpressionsClientCapabilities?,
    markdown: MarkdownClientCapabilities?,
    stale_request_support: StaleRequestSupportClientCapabilities?,
    position_encodings: (&[]PositionEncodingKind)?,
}

export class ClientCapabilities {
    workspace: WorkspaceClientCapabilities?,
    text_document: TextDocumentClientCapabilities?,
    notebook_document: NotebookDocumentClientCapabilities?,
    window: WindowClientCapabilities?,
    general: GeneralClientCapabilities?,
    offset_encoding: (&[]&[]u8)?,
    experimental: JsonValue?,
}

export class InitializeParams {
    process_id: u32?,
    root_path: (&[]u8)?,
    root_uri: Uri?,
    initialization_options: JsonValue?,
    capabilities: ClientCapabilities,
    trace: TraceValue?,
    workspace_folders: (&[]WorkspaceFolder)?,
    client_info: ClientInfo?,
    locale: (&[]u8)?,
    work_done_progress_params: WorkDoneProgressParams,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class ExecuteCommandOptions {
    commands: &[]&[]u8,
    work_done_progress_options: WorkDoneProgressOptions,
}

export class ExecuteCommandRegistrationOptions {
    commands: &[]&[]u8,
    execute_command_options: ExecuteCommandOptions,
}

export union ImplementationProviderCapability {
    Simple: bool,
    Options: StaticTextDocumentRegistrationOptions,
}

export union TypeDefinitionProviderCapability {
    Simple: bool,
    Options: StaticTextDocumentRegistrationOptions,
}

export class DeclarationOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export class DeclarationRegistrationOptions {
    declaration_options: DeclarationOptions,
    text_document_registration_options: TextDocumentRegistrationOptions,
    static_registration_options: StaticRegistrationOptions,
}

export union DeclarationCapability {
    Simple: bool,
    RegistrationOptions: DeclarationRegistrationOptions,
    Options: DeclarationOptions,
}

export class DocumentFormattingOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export class DocumentRangeFormattingOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export class DefinitionOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export class DocumentSymbolOptions {
    label: (&[]u8)?,
    work_done_progress_options: WorkDoneProgressOptions,
}

export class ReferencesOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export class DocumentHighlightOptions {
    work_done_progress_options: WorkDoneProgressOptions,
}

export class WorkspaceSymbolOptions {
    work_done_progress_options: WorkDoneProgressOptions,
    resolve_provider: bool?,
}

export class WorkspaceServerCapabilities {
    workspace_folders: WorkspaceFoldersServerCapabilities?,
    file_operations: WorkspaceFileOperationsServerCapabilities?,
}

export class ServerCapabilities {
    position_encoding: PositionEncodingKind?,
    text_document_sync: TextDocumentSyncCapability?,
    notebook_document_sync: OneOf(NotebookDocumentSyncOptions, NotebookDocumentSyncRegistrationOptions)?,
    selection_range_provider: SelectionRangeProviderCapability?,
    hover_provider: HoverProviderCapability?,
    completion_provider: CompletionOptions?,
    signature_help_provider: SignatureHelpOptions?,
    definition_provider: OneOf(bool, DefinitionOptions)?,
    type_definition_provider: TypeDefinitionProviderCapability?,
    implementation_provider: ImplementationProviderCapability?,
    references_provider: OneOf(bool, ReferencesOptions)?,
    document_highlight_provider: OneOf(bool, DocumentHighlightOptions)?,
    document_symbol_provider: OneOf(bool, DocumentSymbolOptions)?,
    workspace_symbol_provider: OneOf(bool, WorkspaceSymbolOptions)?,
    code_action_provider: CodeActionProviderCapability?,
    code_lens_provider: CodeLensOptions?,
    document_formatting_provider: OneOf(bool, DocumentFormattingOptions)?,
    document_range_formatting_provider: OneOf(bool, DocumentRangeFormattingOptions)?,
    document_on_type_formatting_provider: DocumentOnTypeFormattingOptions?,
    rename_provider: OneOf(bool, RenameOptions)?,
    document_link_provider: DocumentLinkOptions?,
    color_provider: ColorProviderCapability?,
    folding_range_provider: FoldingRangeProviderCapability?,
    declaration_provider: DeclarationCapability?,
    execute_command_provider: ExecuteCommandOptions?,
    workspace: WorkspaceServerCapabilities?,
    call_hierarchy_provider: CallHierarchyServerCapability?,
    semantic_tokens_provider: SemanticTokensServerCapabilities?,
    moniker_provider: OneOf(bool, MonikerServerCapabilities)?,
    linked_editing_range_provider: LinkedEditingRangeServerCapabilities?,
    inline_value_provider: OneOf(bool, InlineValueServerCapabilities)?,
    inlay_hint_provider: OneOf(bool, InlayHintServerCapabilities)?,
    diagnostic_provider: DiagnosticServerCapabilities?,
    inline_completion_provider: OneOf(bool, InlineCompletionOptions)?,
    experimental: JsonValue?,
}

export class InitializeResult {
    capabilities: ServerCapabilities,
    server_info: ServerInfo?,
    offset_encoding: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class Registration {
    id: &[]u8,
    method: &[]u8,
    register_options: JsonValue?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class RegistrationParams {
    registrations: &[]Registration,
}

export class Unregistration {
    id: &[]u8,
    method: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class UnregistrationParams {
    unregisterations: &[]Unregistration,
}

export class DidChangeConfigurationParams {
    settings: JsonValue,
}

export class ConfigurationItem {
    scope_uri: Uri?,
    section: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class ConfigurationParams {
    items: &[]ConfigurationItem,
}

export class FileChangeType {
    value: i32,
    fn eql(other: FileChangeType): bool;
    fn toJson(): JsonValue;
}

export class FileEvent {
    uri: Uri,
    typ: FileChangeType,
    fn new(uri: Uri, typ: FileChangeType): FileEvent;
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class DidChangeWatchedFilesParams {
    changes: &[]FileEvent,
}

export class WatchKind {
    bits: u8,
    fn fromBits(b: u8): WatchKind?;
    fn contains(other: WatchKind): bool;
    fn unionWith(other: WatchKind): WatchKind;
}

export class RelativePattern {
    base_uri: OneOf(WorkspaceFolder, Uri),
    pattern: Pattern,
}

export union GlobPattern {
    String: Pattern,
    Relative: RelativePattern,
}

export class FileSystemWatcher {
    glob_pattern: GlobPattern,
    kind: WatchKind?,
}

export class DidChangeWatchedFilesRegistrationOptions {
    watchers: &[]FileSystemWatcher,
}

export class GotoDefinitionParams {
    text_document_position_params: TextDocumentPositionParams,
    work_done_progress_params: WorkDoneProgressParams,
    partial_result_params: PartialResultParams,
}

export union GotoDefinitionResponse {
    Scalar: Location,
    Array: &[]Location,
    Link: &[]LocationLink,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class ExecuteCommandParams {
    command: &[]u8,
    arguments: &[]JsonValue,
    work_done_progress_params: WorkDoneProgressParams,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class ApplyWorkspaceEditParams {
    label: (&[]u8)?,
    edit: WorkspaceEdit,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class ApplyWorkspaceEditResponse {
    applied: bool,
    failure_reason: (&[]u8)?,
    failed_change: u32?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
    fn fromJson(val: JsonValue): !ApplyWorkspaceEditResponse;
}

export union LocationOrRangeId {
    Location: Location,
    RangeId: Id,
}

export class ToolInfo {
    name: &[]u8,
    args: &[]&[]u8,
    version: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export enum Encoding {
    Utf16
}

export class RangeBasedDocumentSymbol {
    id: Id,
    children: &[]RangeBasedDocumentSymbol,
}

export union DocumentSymbolOrRangeBasedVec {
    DocumentSymbol: &[]DocumentSymbol,
    RangeBased: &[]RangeBasedDocumentSymbol,
}

export class DefinitionTag {
    text: &[]u8,
    kind: SymbolKind,
    deprecated: bool,
    full_range: Range,
    detail: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class DeclarationTag {
    text: &[]u8,
    kind: SymbolKind,
    deprecated: bool,
    full_range: Range,
    detail: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class ReferenceTag {
    text: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class UnknownTag {
    text: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export union RangeTag {
    Definition: DefinitionTag,
    Declaration: DeclarationTag,
    Reference: ReferenceTag,
    Unknown: UnknownTag,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class RangeVertex {
    range: Range,
    tag: RangeTag?,
}

export enum EventKind {
    Begin,
    End
}

export enum EventScope {
    Document,
    Project
}

export class Event {
    kind: EventKind,
    scope: EventScope,
    data: Id,
}

export class Document {
    uri: Uri,
    language_id: &[]u8,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class ResultSet {
    key: (&[]u8)?,
}

export class Project {
    resource: Uri?,
    content: (&[]u8)?,
    kind: &[]u8,
}

export class MetaData {
    version: &[]u8,
    project_root: Uri,
    position_encoding: Encoding,
    tool_info: ToolInfo?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class Repository {
    kind: &[]u8,
    url: &[]u8,
    commit_id: (&[]u8)?,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class PackageInformation {
    name: &[]u8,
    manager: &[]u8,
    uri: Uri?,
    content: (&[]u8)?,
    repository: Repository?,
    version: (&[]u8)?,
}

export union Vertex {
    MetaData: MetaData,
    Project: Project,
    Document: Document,
    Range: RangeVertex,
    ResultSet: ResultSet,
    Moniker: Moniker,
    PackageInformation: PackageInformation,
    Event: Event,
    DefinitionResult: void,
    DeclarationResult: void,
    TypeDefinitionResult: void,
    ReferenceResult: void,
    ImplementationResult: void,
    FoldingRangeResult: &[]FoldingRange,
    HoverResult: Hover,
    DocumentSymbolResult: DocumentSymbolOrRangeBasedVec,
    DocumentLinkResult: &[]DocumentLink,
    DiagnosticResult: &[]Diagnostic,
    fn label(): &[]u8;
}

export class EdgeData {
    in_v: Id,
    out_v: Id,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export class EdgeDataMultiIn {
    in_vs: &[]Id,
    out_v: Id,
    fn toJson(allocator: std.mem.Allocator): !JsonValue;
}

export enum ItemKind {
    Declarations,
    Definitions,
    References,
    ReferenceResults,
    ImplementationResults
}

export class Item {
    document: Id,
    property: ItemKind?,
    edge_data: EdgeDataMultiIn,
}

export union Edge {
    Contains: EdgeDataMultiIn,
    Moniker: EdgeData,
    NextMoniker: EdgeData,
    Next: EdgeData,
    PackageInformation: EdgeData,
    Item: Item,
    Definition: EdgeData,
    Declaration: EdgeData,
    Hover: EdgeData,
    References: EdgeData,
    Implementation: EdgeData,
    TypeDefinition: EdgeData,
    FoldingRange: EdgeData,
    DocumentLink: EdgeData,
    DocumentSymbol: EdgeData,
    Diagnostic: EdgeData,
    fn label(): &[]u8;
}

export union Element {
    Vertex: Vertex,
    Edge: Edge,
}

export class Entry {
    id: Id,
    data: Element,
}

export union DefinitionResultType {
    Scalar: LocationOrRangeId,
    Array: &[]LocationOrRangeId,
}

export enum MessageDirection {
    ClientToServer,
    ServerToClient,
    Bidirectional
}

export enum RequestKind {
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
    TypeHierarchySubtypes
}

export class RequestSpec {
    kind: RequestKind,
    method: &[]u8,
    direction: MessageDirection,
}

export fn lookupRequest(method: &[]u8): RequestSpec?;
export enum NotificationKind {
    Cancel,
    SetTrace,
    LogTrace,
    Initialized,
    Exit,
    ShowMessage,
    LogMessage,
    TelemetryEvent,
    DidChangeConfiguration,
    DidOpenTextDocument,
    DidChangeTextDocument,
    WillSaveTextDocument,
    DidCloseTextDocument,
    DidSaveTextDocument,
    DidOpenNotebookDocument,
    DidChangeNotebookDocument,
    DidSaveNotebookDocument,
    DidCloseNotebookDocument,
    DidChangeWatchedFiles,
    DidChangeWorkspaceFolders,
    PublishDiagnostics,
    Progress,
    WorkDoneProgressCancel,
    DidCreateFiles,
    DidRenameFiles,
    DidDeleteFiles
}

export class NotificationSpec {
    kind: NotificationKind,
    method: &[]u8,
    direction: MessageDirection,
}

export fn lookupNotification(method: &[]u8): NotificationSpec?;
