// LSP 3.18 Core Data Types, Enums, Capabilities & Filters
// Ported from vscode-languageserver-protocol@3.18.7

const std = @import("std");
import { writeJsonEscaped } from "./messages.cp";

pub type DocumentUri = []const u8;
pub type URI = []const u8;
pub type uinteger = u32;
pub type integer = i32;
pub type ChangeAnnotationIdentifier = []const u8;

// Core Geometry & TextDocument Types

pub struct Position {
    line: u32 = 0;
    character: u32 = 0;

    pub static fn create(line: u32, character: u32): Position {
        return Position{ .line = line, .character = character };
    }

    pub fn eql(other: Position): bool {
        return _.line == other.line and _.character == other.character;
    }

    pub fn isBefore(other: Position): bool {
        if (_.line != other.line) { return _.line < other.line; }
        return _.character < other.character;
    }

    pub fn isAfter(other: Position): bool {
        if (_.line != other.line) { return _.line > other.line; }
        return _.character > other.character;
    }

    pub fn writeJson(writer: anytype): !void {
        try writer.print("{{\"line\":{d},\"character\":{d}}}", .{ _.line, _.character });
    }
}

pub struct Range {
    start: Position = Position{},
    end: Position = Position{},

    pub static fn create(start_line: u32, start_char: u32, end_line: u32, end_char: u32): Range {
        return Range{
            .start = Position.create(start_line, start_char),
            .end = Position.create(end_line, end_char),
        };
    }

    pub static fn fromPositions(start: Position, end: Position): Range {
        return Range{ .start = start, .end = end };
    }

    pub fn isEmpty(): bool {
        return _.start.eql(_.end);
    }

    pub fn contains(pos: Position): bool {
        return !pos.isBefore(_.start) and !pos.isAfter(_.end);
    }

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"start\":");
        try _.start.writeJson(writer);
        try writer.writeAll(",\"end\":");
        try _.end.writeJson(writer);
        try writer.writeByte('}');
    }
}

pub struct Location {
    uri: DocumentUri;
    range: Range;

    pub static fn create(uri: DocumentUri, range: Range): Location {
        return Location{ .uri = uri, .range = range };
    }

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"uri\":\"");
        try writeJsonEscaped(writer, _.uri);
        try writer.writeAll("\",\"range\":");
        try _.range.writeJson(writer);
        try writer.writeByte('}');
    }
}

pub struct LocationLink {
    originSelectionRange: Range? = null;
    targetUri: DocumentUri;
    targetRange: Range;
    targetSelectionRange: Range;

    pub static fn create(
        targetUri: DocumentUri,
        targetRange: Range,
        targetSelectionRange: Range,
        originSelectionRange: Range?,
    ): LocationLink {
        return LocationLink{
            .originSelectionRange = originSelectionRange,
            .targetUri = targetUri,
            .targetRange = targetRange,
            .targetSelectionRange = targetSelectionRange,
        };
    }
}

pub struct TextEdit {
    range: Range;
    newText: []const u8;

    pub static fn replace(range: Range, newText: []const u8): TextEdit {
        return TextEdit{ .range = range, .newText = newText };
    }

    pub static fn insert(position: Position, newText: []const u8): TextEdit {
        return TextEdit{ .range = Range.fromPositions(position, position), .newText = newText };
    }

    pub static fn del(range: Range): TextEdit {
        return TextEdit{ .range = range, .newText = "" };
    }

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"range\":");
        try _.range.writeJson(writer);
        try writer.writeAll(",\"newText\":\"");
        try writeJsonEscaped(writer, _.newText);
        try writer.writeAll("\"}");
    }
}

pub struct ChangeAnnotation {
    label: []const u8;
    needsConfirmation: bool? = null;
    description: ([]const u8)? = null;
}

pub struct AnnotatedTextEdit {
    range: Range;
    newText: []const u8;
    annotationId: ChangeAnnotationIdentifier;
}

pub struct TextDocumentIdentifier {
    uri: DocumentUri;

    pub static fn create(uri: DocumentUri): TextDocumentIdentifier {
        return TextDocumentIdentifier{ .uri = uri };
    }

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"uri\":\"");
        try writeJsonEscaped(writer, _.uri);
        try writer.writeAll("\"}");
    }
}

pub struct VersionedTextDocumentIdentifier {
    uri: DocumentUri;
    version: i32;

    pub static fn create(uri: DocumentUri, version: i32): VersionedTextDocumentIdentifier {
        return VersionedTextDocumentIdentifier{ .uri = uri, .version = version };
    }
}

pub struct OptionalVersionedTextDocumentIdentifier {
    uri: DocumentUri;
    version: i32? = null;

    pub static fn create(uri: DocumentUri, version: i32?): OptionalVersionedTextDocumentIdentifier {
        return OptionalVersionedTextDocumentIdentifier{ .uri = uri, .version = version };
    }
}

pub struct TextDocumentItem {
    uri: DocumentUri;
    languageId: []const u8;
    version: i32;
    text: []const u8;

    pub static fn create(uri: DocumentUri, languageId: []const u8, version: i32, text: []const u8): TextDocumentItem {
        return TextDocumentItem{
            .uri = uri,
            .languageId = languageId,
            .version = version,
            .text = text,
        };
    }
}

pub struct TextDocumentPositionParams {
    textDocument: TextDocumentIdentifier;
    position: Position;

    pub static fn create(uri: DocumentUri, position: Position): TextDocumentPositionParams {
        return TextDocumentPositionParams{
            .textDocument = TextDocumentIdentifier.create(uri),
            .position = position,
        };
    }

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"textDocument\":");
        try _.textDocument.writeJson(writer);
        try writer.writeAll(",\"position\":");
        try _.position.writeJson(writer);
        try writer.writeByte('}');
    }
}

// LSP Standard Enumerations

pub const PositionEncodingKind = struct {
    pub const UTF8: []const u8 = "utf-8";
    pub const UTF16: []const u8 = "utf-16";
    pub const UTF32: []const u8 = "utf-32";
};

pub const RegularExpressionEngineKind = struct {
    pub const ECMAScript: []const u8 = "ECMAScript";
};

pub const ResourceOperationKind = struct {
    pub const Create: []const u8 = "create";
    pub const Rename: []const u8 = "rename";
    pub const Delete: []const u8 = "delete";
};

pub const FailureHandlingKind = struct {
    pub const Abort: []const u8 = "abort";
    pub const Transactional: []const u8 = "transactional";
    pub const TextOnlyTransactional: []const u8 = "textOnlyTransactional";
    pub const Undo: []const u8 = "undo";
};

pub const MarkupKind = struct {
    pub const PlainText: []const u8 = "plaintext";
    pub const Markdown: []const u8 = "markdown";
};

pub struct MarkupContent {
    kind: []const u8 = MarkupKind.PlainText;
    value: []const u8 = "";

    pub static fn plain(value: []const u8): MarkupContent {
        return MarkupContent{ .kind = MarkupKind.PlainText, .value = value };
    }

    pub static fn markdown(value: []const u8): MarkupContent {
        return MarkupContent{ .kind = MarkupKind.Markdown, .value = value };
    }

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"kind\":\"");
        try writeJsonEscaped(writer, _.kind);
        try writer.writeAll("\",\"value\":\"");
        try writeJsonEscaped(writer, _.value);
        try writer.writeAll("\"}");
    }
}

pub const MessageType = struct {
    pub const Error: u8 = 1;
    pub const Warning: u8 = 2;
    pub const Info: u8 = 3;
    pub const Log: u8 = 4;
    pub const Debug: u8 = 5;
};

pub const TextDocumentSyncKind = struct {
    pub const None: u8 = 0;
    pub const Full: u8 = 1;
    pub const Incremental: u8 = 2;
};

pub const TextDocumentSaveReason = struct {
    pub const Manual: u8 = 1;
    pub const AfterDelay: u8 = 2;
    pub const FocusOut: u8 = 3;
};

pub const FileChangeType = struct {
    pub const Created: u8 = 1;
    pub const Changed: u8 = 2;
    pub const Deleted: u8 = 3;
};

pub const WatchKind = struct {
    pub const Create: u8 = 1;
    pub const Change: u8 = 2;
    pub const Delete: u8 = 4;
    pub const All: u8 = 7;
};

pub const DiagnosticSeverity = struct {
    pub const Error: u8 = 1;
    pub const Warning: u8 = 2;
    pub const Information: u8 = 3;
    pub const Hint: u8 = 4;
};

pub const DiagnosticTag = struct {
    pub const Unnecessary: u8 = 1;
    pub const Deprecated: u8 = 2;
};

pub const CompletionTriggerKind = struct {
    pub const Invoked: u8 = 1;
    pub const TriggerCharacter: u8 = 2;
    pub const TriggerForIncompleteCompletions: u8 = 3;
};

pub const CompletionItemKind = struct {
    pub const Text: u8 = 1;
    pub const Method: u8 = 2;
    pub const Function: u8 = 3;
    pub const Constructor: u8 = 4;
    pub const Field: u8 = 5;
    pub const Variable: u8 = 6;
    pub const Class: u8 = 7;
    pub const Interface: u8 = 8;
    pub const Module: u8 = 9;
    pub const Property: u8 = 10;
    pub const Unit: u8 = 11;
    pub const Value: u8 = 12;
    pub const Enum: u8 = 13;
    pub const Keyword: u8 = 14;
    pub const Snippet: u8 = 15;
    pub const Color: u8 = 16;
    pub const File: u8 = 17;
    pub const Reference: u8 = 18;
    pub const Folder: u8 = 19;
    pub const EnumMember: u8 = 20;
    pub const Constant: u8 = 21;
    pub const Struct: u8 = 22;
    pub const Event: u8 = 23;
    pub const Operator: u8 = 24;
    pub const TypeParameter: u8 = 25;
};

pub const CompletionItemTag = struct {
    pub const Deprecated: u8 = 1;
};

pub const InsertTextFormat = struct {
    pub const PlainText: u8 = 1;
    pub const Snippet: u8 = 2;
};

pub const InsertTextMode = struct {
    pub const asIs: u8 = 1;
    pub const adjustIndentation: u8 = 2;
};

pub const SignatureHelpTriggerKind = struct {
    pub const Invoked: u8 = 1;
    pub const TriggerCharacter: u8 = 2;
    pub const ContentChange: u8 = 3;
};

pub const DocumentHighlightKind = struct {
    pub const Text: u8 = 1;
    pub const Read: u8 = 2;
    pub const Write: u8 = 3;
};

pub const SymbolKind = struct {
    pub const File: u8 = 1;
    pub const Module: u8 = 2;
    pub const Namespace: u8 = 3;
    pub const Package: u8 = 4;
    pub const Class: u8 = 5;
    pub const Method: u8 = 6;
    pub const Property: u8 = 7;
    pub const Field: u8 = 8;
    pub const Constructor: u8 = 9;
    pub const Enum: u8 = 10;
    pub const Interface: u8 = 11;
    pub const Function: u8 = 12;
    pub const Variable: u8 = 13;
    pub const Constant: u8 = 14;
    pub const String: u8 = 15;
    pub const Number: u8 = 16;
    pub const Boolean: u8 = 17;
    pub const Array: u8 = 18;
    pub const Object: u8 = 19;
    pub const Key: u8 = 20;
    pub const Null: u8 = 21;
    pub const EnumMember: u8 = 22;
    pub const Struct: u8 = 23;
    pub const Event: u8 = 24;
    pub const Operator: u8 = 25;
    pub const TypeParameter: u8 = 26;
};

pub const SymbolTag = struct {
    pub const Deprecated: u8 = 1;
};

pub const CodeActionKind = struct {
    pub const Empty: []const u8 = "";
    pub const QuickFix: []const u8 = "quickfix";
    pub const Refactor: []const u8 = "refactor";
    pub const RefactorExtract: []const u8 = "refactor.extract";
    pub const RefactorInline: []const u8 = "refactor.inline";
    pub const RefactorRewrite: []const u8 = "refactor.rewrite";
    pub const Source: []const u8 = "source";
    pub const SourceOrganizeImports: []const u8 = "source.organizeImports";
    pub const SourceFixAll: []const u8 = "source.fixAll";
};

pub const CodeActionTriggerKind = struct {
    pub const Invoked: u8 = 1;
    pub const Automatic: u8 = 2;
};

pub const FoldingRangeKind = struct {
    pub const Comment: []const u8 = "comment";
    pub const Imports: []const u8 = "imports";
    pub const Region: []const u8 = "region";
};

pub const PrepareSupportDefaultBehavior = struct {
    pub const Identifier: u8 = 1;
};

pub const TraceValue = struct {
    pub const Off: []const u8 = "off";
    pub const Messages: []const u8 = "messages";
    pub const Compact: []const u8 = "compact";
    pub const Verbose: []const u8 = "verbose";
};

// Filters, Selectors & Glob Patterns

pub struct RelativePattern {
    baseUri: URI;
    pattern: []const u8;

    pub fn isValid(): bool {
        return _.baseUri.len > 0 and _.pattern.len > 0;
    }
}

pub union(enum) GlobPattern {
    pattern: []const u8,
    relative: RelativePattern,

    pub static fn fromString(pattern: []const u8): GlobPattern {
        return GlobPattern{ .pattern = pattern };
    }

    pub static fn fromRelative(baseUri: URI, pattern: []const u8): GlobPattern {
        return GlobPattern{ .relative = RelativePattern{ .baseUri = baseUri, .pattern = pattern } };
    }

    pub fn isValid(): bool {
        return switch (_) {
            .pattern => |p| p.len > 0,
            .relative => |r| r.isValid(),
        };
    }
}

pub struct TextDocumentFilter {
    language: ([]const u8)? = null;
    scheme: ([]const u8)? = null;
    pattern: GlobPattern? = null;

    pub fn isValid(): bool {
        if (_.language != null) { return true; }
        if (_.scheme != null) { return true; }
        if (p := _.pattern) { return p.isValid(); }
        return false;
    }

    pub fn matches(language_id: []const u8, uri: DocumentUri): bool {
        if (lang := _.language) {
            if (!std.mem.eql(u8, lang, language_id)) { return false; }
        }
        if (sch := _.scheme) {
            if (!std.mem.startsWith(u8, uri, sch)) { return false; }
            if (uri.len <= sch.len or uri[sch.len] != ':') { return false; }
        }
        return true;
    }
}

pub struct NotebookDocumentFilter {
    notebookType: ([]const u8)? = null;
    scheme: ([]const u8)? = null;
    pattern: GlobPattern? = null;

    pub fn isValid(): bool {
        if (_.notebookType != null) { return true; }
        if (_.scheme != null) { return true; }
        if (p := _.pattern) { return p.isValid(); }
        return false;
    }
}

pub struct NotebookCellTextDocumentFilter {
    notebook: NotebookDocumentFilter;
    language: ([]const u8)? = null;

    pub fn isValid(): bool {
        return _.notebook.isValid();
    }
}

pub struct TextDocumentContentChangeEvent {
    range: Range? = null;
    rangeLength: u32? = null;
    text: []const u8;

    pub fn isIncremental(): bool {
        return _.range != null;
    }

    pub fn isFull(): bool {
        return _.range == null;
    }
}

// Diagnostics, Completion, Hover, Symbols & Code Actions

pub struct DiagnosticRelatedInformation {
    location: Location;
    message: []const u8;
}

pub struct Diagnostic {
    range: Range;
    severity: u8? = null;
    code: ([]const u8)? = null;
    source: ([]const u8)? = null;
    message: []const u8;
    tags: []const u8 = &.{};
    relatedInformation: []const DiagnosticRelatedInformation = &.{};

    pub static fn create(range: Range, message: []const u8, severity: u8?, code: ([]const u8)?, source: ([]const u8)?): Diagnostic {
        return Diagnostic{
            .range = range,
            .message = message,
            .severity = severity,
            .code = code,
            .source = source,
        };
    }

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"range\":");
        try _.range.writeJson(writer);
        if (sev := _.severity) {
            try writer.print(",\"severity\":{d}", .{sev});
        }
        if (c := _.code) {
            try writer.writeAll(",\"code\":\"");
            try writeJsonEscaped(writer, c);
            try writer.writeByte('"');
        }
        if (src := _.source) {
            try writer.writeAll(",\"source\":\"");
            try writeJsonEscaped(writer, src);
            try writer.writeByte('"');
        }
        try writer.writeAll(",\"message\":\"");
        try writeJsonEscaped(writer, _.message);
        try writer.writeAll("\"}");
    }
}

pub struct Command {
    title: []const u8;
    command: []const u8;
    argumentsJson: ([]const u8)? = null;

    pub static fn create(title: []const u8, command: []const u8): Command {
        return Command{ .title = title, .command = command };
    }
}

pub struct CompletionItem {
    label: []const u8;
    kind: u8? = null;
    detail: ([]const u8)? = null;
    documentation: MarkupContent? = null;
    deprecated: bool? = null;
    preselect: bool? = null;
    sortText: ([]const u8)? = null;
    filterText: ([]const u8)? = null;
    insertText: ([]const u8)? = null;
    insertTextFormat: u8? = null;
    insertTextMode: u8? = null;
    textEdit: TextEdit? = null;
    command: Command? = null;

    pub static fn create(label: []const u8): CompletionItem {
        return CompletionItem{ .label = label };
    }

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"label\":\"");
        try writeJsonEscaped(writer, _.label);
        try writer.writeByte('"');
        if (k := _.kind) { try writer.print(",\"kind\":{d}", .{k}); }
        if (d := _.detail) {
            try writer.writeAll(",\"detail\":\"");
            try writeJsonEscaped(writer, d);
            try writer.writeByte('"');
        }
        if (it := _.insertText) {
            try writer.writeAll(",\"insertText\":\"");
            try writeJsonEscaped(writer, it);
            try writer.writeByte('"');
        }
        if (f := _.insertTextFormat) { try writer.print(",\"insertTextFormat\":{d}", .{f}); }
        try writer.writeByte('}');
    }
}

pub struct CompletionList {
    isIncomplete: bool = false;
    items: []const CompletionItem = &.{};

    pub static fn create(items: []const CompletionItem, isIncomplete: bool): CompletionList {
        return CompletionList{ .items = items, .isIncomplete = isIncomplete };
    }
}

pub struct Hover {
    contents: MarkupContent;
    range: Range? = null;

    pub static fn create(contents: MarkupContent, range: Range?): Hover {
        return Hover{ .contents = contents, .range = range };
    }

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"contents\":");
        try _.contents.writeJson(writer);
        if (r := _.range) {
            try writer.writeAll(",\"range\":");
            try r.writeJson(writer);
        }
        try writer.writeByte('}');
    }
}

pub struct ParameterInformation {
    label: []const u8;
    documentation: MarkupContent? = null;
}

pub struct SignatureInformation {
    label: []const u8;
    documentation: MarkupContent? = null;
    parameters: []const ParameterInformation = &.{};
    activeParameter: u32? = null;
}

pub struct SignatureHelp {
    signatures: []const SignatureInformation = &.{};
    activeSignature: u32? = null;
    activeParameter: u32? = null;
}

pub struct DocumentHighlight {
    range: Range;
    kind: u8? = null;

    pub static fn create(range: Range, kind: u8?): DocumentHighlight {
        return DocumentHighlight{ .range = range, .kind = kind };
    }
}

pub struct DocumentSymbol {
    name: []const u8;
    detail: ([]const u8)? = null;
    kind: u8;
    deprecated: bool? = null;
    range: Range;
    selectionRange: Range;
    children: []const DocumentSymbol = &.{};
}

pub struct SymbolInformation {
    name: []const u8;
    kind: u8;
    deprecated: bool? = null;
    location: Location;
    containerName: ([]const u8)? = null;
}

pub struct CodeAction {
    title: []const u8;
    kind: ([]const u8)? = null;
    isPreferred: bool? = null;
    command: Command? = null;
}

pub struct CodeLens {
    range: Range;
    command: Command? = null;
    dataJson: ([]const u8)? = null;
}

pub struct DocumentLink {
    range: Range;
    target: URI? = null;
    tooltip: ([]const u8)? = null;
}

pub struct Color {
    red: f64;
    green: f64;
    blue: f64;
    alpha: f64;

    pub static fn create(red: f64, green: f64, blue: f64, alpha: f64): Color {
        return Color{ .red = red, .green = green, .blue = blue, .alpha = alpha };
    }
}

pub struct ColorInformation {
    range: Range;
    color: Color;
}

pub struct ColorPresentation {
    label: []const u8;
    textEdit: TextEdit? = null;
    additionalTextEdits: []const TextEdit = &.{};
}

pub struct FormattingOptions {
    tabSize: u32 = 4;
    insertSpaces: bool = true;
    trimTrailingWhitespace: bool? = null;
    insertFinalNewline: bool? = null;
    trimFinalNewlines: bool? = null;
}

pub struct FoldingRange {
    startLine: u32;
    startCharacter: u32? = null;
    endLine: u32;
    endCharacter: u32? = null;
    kind: ([]const u8)? = null;
    collapsedText: ([]const u8)? = null;
}

pub struct SelectionRange {
    range: Range;
    parent: *const SelectionRange? = null;
}

pub struct WorkspaceFolder {
    uri: URI;
    name: []const u8;
}

// Registration, Initialization & Capabilities

pub struct Registration {
    id: []const u8;
    method: []const u8;
    registerOptionsJson: ([]const u8)? = null;
}

pub struct Unregistration {
    id: []const u8;
    method: []const u8;
}

pub struct StaticRegistrationOptions {
    id: ([]const u8)? = null;

    pub fn hasId(): bool {
        if (s := _.id) { return s.len > 0; }
        return false;
    }
}

pub struct WorkDoneProgressOptions {
    workDoneProgress: bool? = null;

    pub fn isSupported(): bool {
        return _.workDoneProgress orelse false;
    }
}

pub struct ClientInfo {
    name: []const u8;
    version: ([]const u8)? = null;
}

pub struct ServerInfo {
    name: []const u8;
    version: ([]const u8)? = null;
}

pub struct ClientCapabilities {
    workspaceFolders: bool = false;
    configuration: bool = false;
    workDoneProgress: bool = false;
    showDocument: bool = false;
    semanticTokens: bool = false;
    inlayHint: bool = false;
    diagnostic: bool = false;
    positionEncodings: []const []const u8 = &.{PositionEncodingKind.UTF16};
}

pub struct ServerCapabilities {
    positionEncoding: []const u8 = PositionEncodingKind.UTF16;
    textDocumentSync: u8 = TextDocumentSyncKind.None;
    hoverProvider: bool = false;
    completionProvider: bool = false;
    signatureHelpProvider: bool = false;
    declarationProvider: bool = false;
    definitionProvider: bool = false;
    typeDefinitionProvider: bool = false;
    implementationProvider: bool = false;
    referencesProvider: bool = false;
    documentHighlightProvider: bool = false;
    documentSymbolProvider: bool = false;
    codeActionProvider: bool = false;
    codeLensProvider: bool = false;
    documentLinkProvider: bool = false;
    colorProvider: bool = false;
    documentFormattingProvider: bool = false;
    documentRangeFormattingProvider: bool = false;
    documentOnTypeFormattingProvider: bool = false;
    renameProvider: bool = false;
    foldingRangeProvider: bool = false;
    selectionRangeProvider: bool = false;
    executeCommandProvider: bool = false;
    callHierarchyProvider: bool = false;
    linkedEditingRangeProvider: bool = false;
    semanticTokensProvider: bool = false;
    monikerProvider: bool = false;
    typeHierarchyProvider: bool = false;
    inlineValueProvider: bool = false;
    inlayHintProvider: bool = false;
    diagnosticProvider: bool = false;
    workspaceSymbolProvider: bool = false;
    inlineCompletionProvider: bool = false;

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"positionEncoding\":\"");
        try writeJsonEscaped(writer, _.positionEncoding);
        try writer.print("\",\"textDocumentSync\":{d}", .{_.textDocumentSync});
        if (_.hoverProvider) { try writer.writeAll(",\"hoverProvider\":true"); }
        if (_.completionProvider) { try writer.writeAll(",\"completionProvider\":{}"); }
        if (_.definitionProvider) { try writer.writeAll(",\"definitionProvider\":true"); }
        if (_.referencesProvider) { try writer.writeAll(",\"referencesProvider\":true"); }
        if (_.documentSymbolProvider) { try writer.writeAll(",\"documentSymbolProvider\":true"); }
        if (_.codeActionProvider) { try writer.writeAll(",\"codeActionProvider\":true"); }
        if (_.documentFormattingProvider) { try writer.writeAll(",\"documentFormattingProvider\":true"); }
        if (_.renameProvider) { try writer.writeAll(",\"renameProvider\":true"); }
        if (_.workspaceSymbolProvider) { try writer.writeAll(",\"workspaceSymbolProvider\":true"); }
        if (_.foldingRangeProvider) { try writer.writeAll(",\"foldingRangeProvider\":true"); }
        if (_.inlayHintProvider) { try writer.writeAll(",\"inlayHintProvider\":true"); }
        if (_.semanticTokensProvider) { try writer.writeAll(",\"semanticTokensProvider\":true"); }
        if (_.diagnosticProvider) { try writer.writeAll(",\"diagnosticProvider\":true"); }
        try writer.writeByte('}');
    }
}

pub struct InitializeParams {
    processId: i64? = null;
    clientInfo: ClientInfo? = null;
    locale: ([]const u8)? = null;
    rootPath: ([]const u8)? = null;
    rootUri: DocumentUri? = null;
    trace: []const u8 = TraceValue.Off;
    capabilities: ClientCapabilities = ClientCapabilities{},
    workspaceFolders: []const WorkspaceFolder = &.{};
}

pub struct InitializeResult {
    capabilities: ServerCapabilities = ServerCapabilities{},
    serverInfo: ServerInfo? = null;

    pub fn writeJson(writer: anytype): !void {
        try writer.writeAll("{\"capabilities\":");
        try _.capabilities.writeJson(writer);
        if (info := _.serverInfo) {
            try writer.writeAll(",\"serverInfo\":{\"name\":\"");
            try writeJsonEscaped(writer, info.name);
            try writer.writeByte('"');
            if (v := info.version) {
                try writer.writeAll(",\"version\":\"");
                try writeJsonEscaped(writer, v);
                try writer.writeByte('"');
            }
            try writer.writeByte('}');
        }
        try writer.writeByte('}');
    }
}
