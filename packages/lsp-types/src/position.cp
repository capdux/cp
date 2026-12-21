// Core LSP primitives: Position, Range, Location, Diagnostic, Command, TextEdit, WorkspaceEdit,
// TextDocument*, DocumentFilter, MarkupContent, SymbolKind, SymbolTag, and OneOf helpers.

const std = @import("std");
import { JsonValue, JsonField, JsonTag } from "cap:json";
import { Uri } from "./uri.cp";
import {
    JsonObjectBuilder,
    jsonStr,
    jsonI32,
    jsonU32,
    jsonBool,
    jsonNull,
    jsonArray,
    getRequiredStr,
    getOptStr,
    getRequiredU32,
    getOptU32,
    getRequiredI32,
    getOptI32,
    getOptBool,
} from "./json_helpers.cp";

/// Generic two-variant untagged union mirroring `lsp_types::OneOf<A, B>`.
pub fn OneOf(comptime A: type, comptime B: type): type {
    return union(enum) {
        Left: A,
        Right: B,
    };
}

/// Generic tag support wrapper mirroring `lsp_types::TagSupport<T>`.
pub fn TagSupport(comptime T: type): type {
    return struct {
        value_set: []const T = &.{},
    };
}

/// Either an `i32` number or a string (`lsp_types::NumberOrString`).
pub union(enum) NumberOrString {
    Number: i32,
    String: []const u8,

    pub fn eql(other: NumberOrString): bool {
        return switch (_) {
            .Number a => switch (other) {
                .Number b => a == b,
                .String => false,
            },
            .String a => switch (other) {
                .Number => false,
                .String b => std.mem.eql(u8, a, b),
            },
        };
    }

    pub fn toJson(): JsonValue {
        return switch (_) {
            .Number n => jsonI32(n),
            .String s => jsonStr(s),
        };
    }

    pub static fn fromJson(val: JsonValue): NumberOrString! {
        if (s := val.asString()) return NumberOrString{ String: s };
        if (n := val.asNumber()) return NumberOrString{ Number: @intFromFloat(n) };
        return error.InvalidVariant;
    }
}

/// Parameters for `$/cancelRequest`.
pub struct CancelParams {
    id: NumberOrString = .{ Number: 0 },

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("id", _.id.toJson());
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): CancelParams! {
        const id_v = val.get("id") ?? return error.MissingField;
        return CancelParams{ id: try NumberOrString.fromJson(id_v) };
    }
}

/// The LSP any type (@since 3.17.0).
pub type LSPAny = JsonValue;

/// LSP object definition (@since 3.17.0).
pub type LSPObject = []const JsonField;

/// LSP array definition (@since 3.17.0).
pub type LSPArray = []const JsonValue;

/// Position in a text document expressed as zero-based line and character offset.
pub struct Position {
    line: u32 = 0,
    character: u32 = 0,

    pub static fn new(line: u32, character: u32): Position {
        return Position{ line: line, character: character };
    }

    pub fn eql(other: Position): bool {
        return _.line == other.line && _.character == other.character;
    }

    pub fn cmp(other: Position): std.math.Order {
        if (_.line < other.line) return .lt;
        if (_.line > other.line) return .gt;
        if (_.character < other.character) return .lt;
        if (_.character > other.character) return .gt;
        return .eq;
    }

    pub fn isBefore(other: Position): bool {
        return _.cmp(other) == .lt;
    }

    pub fn isAfter(other: Position): bool {
        return _.cmp(other) == .gt;
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putU32("line", _.line);
        try b.putU32("character", _.character);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): Position! {
        return Position{
            line: try getRequiredU32(val, "line"),
            character: try getRequiredU32(val, "character"),
        };
    }
}

/// A range in a text document expressed as zero-based start and exclusive end positions.
pub struct Range {
    start: Position = .{},
    end: Position = .{},

    pub static fn new(start: Position, end: Position): Range {
        return Range{ start: start, end: end };
    }

    pub fn eql(other: Range): bool {
        return _.start.eql(other.start) && _.end.eql(other.end);
    }

    pub fn isEmpty(): bool {
        return _.start.eql(_.end);
    }

    pub fn isSingleLine(): bool {
        return _.start.line == _.end.line;
    }

    pub fn contains(pos: Position): bool {
        return _.start.cmp(pos) != .gt && pos.cmp(_.end) != .gt;
    }

    pub fn overlaps(other: Range): bool {
        return _.start.cmp(other.end) != .gt && other.start.cmp(_.end) != .gt;
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("start", try _.start.toJson(allocator));
        try b.put("end", try _.end.toJson(allocator));
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): Range! {
        const s_v = val.get("start") ?? return error.MissingField;
        const e_v = val.get("end") ?? return error.MissingField;
        return Range{
            start: try Position.fromJson(s_v),
            end: try Position.fromJson(e_v),
        };
    }
}

/// Represents a location inside a resource, such as a line inside a text file.
pub struct Location {
    uri: Uri = .{},
    range: Range = .{},

    pub static fn new(uri: Uri, range: Range): Location {
        return Location{ uri: uri, range: range };
    }

    pub fn eql(other: Location): bool {
        return _.uri.eql(other.uri) && _.range.eql(other.range);
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("uri", _.uri.toJson());
        try b.put("range", try _.range.toJson(allocator));
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): Location! {
        const u_v = val.get("uri") ?? return error.MissingField;
        const r_v = val.get("range") ?? return error.MissingField;
        return Location{
            uri: try Uri.fromJson(u_v),
            range: try Range.fromJson(r_v),
        };
    }
}

/// Represents a link between a source and a target location.
pub struct LocationLink {
    origin_selection_range: Range? = null,
    target_uri: Uri = .{},
    target_range: Range = .{},
    target_selection_range: Range = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        if (osr := _.origin_selection_range) {
            try b.put("originSelectionRange", try osr.toJson(allocator));
        }
        try b.put("targetUri", _.target_uri.toJson());
        try b.put("targetRange", try _.target_range.toJson(allocator));
        try b.put("targetSelectionRange", try _.target_selection_range.toJson(allocator));
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): LocationLink! {
        let osr: Range? = null;
        if (ov := val.get("originSelectionRange")) {
            osr = try Range.fromJson(ov);
        }
        const tu = val.get("targetUri") ?? return error.MissingField;
        const tr = val.get("targetRange") ?? return error.MissingField;
        const tsr = val.get("targetSelectionRange") ?? return error.MissingField;
        return LocationLink{
            origin_selection_range: osr,
            target_uri: try Uri.fromJson(tu),
            target_range: try Range.fromJson(tr),
            target_selection_range: try Range.fromJson(tsr),
        };
    }
}

/// A type indicating how positions are encoded (@since 3.17.0).
pub struct PositionEncodingKind {
    value: []const u8 = "utf-16",

    pub const UTF8: PositionEncodingKind = .{ value: "utf-8" };
    pub const UTF16: PositionEncodingKind = .{ value: "utf-16" };
    pub const UTF32: PositionEncodingKind = .{ value: "utf-32" };

    pub static fn new(tag: []const u8): PositionEncodingKind {
        return PositionEncodingKind{ value: tag };
    }

    pub fn asStr(): []const u8 {
        return _.value;
    }

    pub fn eql(other: PositionEncodingKind): bool {
        return std.mem.eql(u8, _.value, other.value);
    }

    pub fn toJson(): JsonValue {
        return jsonStr(_.value);
    }

    pub static fn fromJson(val: JsonValue): PositionEncodingKind! {
        const s = val.asString() ?? return error.ExpectedString;
        return PositionEncodingKind{ value: s };
    }
}

/// Diagnostic severity levels.
pub struct DiagnosticSeverity {
    value: i32 = 1,

    pub const ERROR: DiagnosticSeverity = .{ value: 1 };
    pub const WARNING: DiagnosticSeverity = .{ value: 2 };
    pub const INFORMATION: DiagnosticSeverity = .{ value: 3 };
    pub const HINT: DiagnosticSeverity = .{ value: 4 };

    pub fn eql(other: DiagnosticSeverity): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }

    pub static fn fromJson(val: JsonValue): DiagnosticSeverity! {
        const n = val.asNumber() ?? return error.ExpectedNumber;
        return DiagnosticSeverity{ value: @intFromFloat(n) };
    }
}

/// Diagnostic tags.
pub struct DiagnosticTag {
    value: i32 = 1,

    pub const UNNECESSARY: DiagnosticTag = .{ value: 1 };
    pub const DEPRECATED: DiagnosticTag = .{ value: 2 };

    pub fn eql(other: DiagnosticTag): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }

    pub static fn fromJson(val: JsonValue): DiagnosticTag! {
        const n = val.asNumber() ?? return error.ExpectedNumber;
        return DiagnosticTag{ value: @intFromFloat(n) };
    }
}

/// Structure to capture a description for an error code (@since 3.16.0).
pub struct CodeDescription {
    href: Uri = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("href", _.href.toJson());
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): CodeDescription! {
        const h = val.get("href") ?? return error.MissingField;
        return CodeDescription{ href: try Uri.fromJson(h) };
    }
}

/// Represents a related message and source code location for a diagnostic.
pub struct DiagnosticRelatedInformation {
    location: Location = .{},
    message: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("location", try _.location.toJson(allocator));
        try b.putStr("message", _.message);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): DiagnosticRelatedInformation! {
        const loc = val.get("location") ?? return error.MissingField;
        return DiagnosticRelatedInformation{
            location: try Location.fromJson(loc),
            message: try getRequiredStr(val, "message"),
        };
    }
}

/// Represents a diagnostic, such as a compiler error or warning.
pub struct Diagnostic {
    range: Range = .{},
    severity: DiagnosticSeverity? = null,
    code: NumberOrString? = null,
    code_description: CodeDescription? = null,
    source: ([]const u8)? = null,
    message: []const u8 = "",
    related_information: ([]const DiagnosticRelatedInformation)? = null,
    tags: ([]const DiagnosticTag)? = null,
    data: JsonValue? = null,

    pub static fn new(
        range: Range,
        severity: DiagnosticSeverity?,
        code: NumberOrString?,
        source: ([]const u8)?,
        message: []const u8,
        related_information: ([]const DiagnosticRelatedInformation)?,
        tags: ([]const DiagnosticTag)?,
    ): Diagnostic {
        return Diagnostic{
            range: range,
            severity: severity,
            code: code,
            source: source,
            message: message,
            related_information: related_information,
            tags: tags,
        };
    }

    pub static fn newSimple(range: Range, message: []const u8): Diagnostic {
        return Diagnostic{ range: range, message: message };
    }

    pub static fn newWithCodeNumber(
        range: Range,
        severity: DiagnosticSeverity,
        code_number: i32,
        source: ([]const u8)?,
        message: []const u8,
    ): Diagnostic {
        return Diagnostic{
            range: range,
            severity: severity,
            code: NumberOrString{ Number: code_number },
            source: source,
            message: message,
        };
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("range", try _.range.toJson(allocator));
        if (sev := _.severity) {
            try b.put("severity", sev.toJson());
        }
        if (c := _.code) {
            try b.put("code", c.toJson());
        }
        if (cd := _.code_description) {
            try b.put("codeDescription", try cd.toJson(allocator));
        }
        try b.putOptStr("source", _.source);
        try b.putStr("message", _.message);
        if (ri := _.related_information) {
            let arr = try unsafe { allocator.alloc(JsonValue, ri.len) };
            let i: usize = 0;
            while (i < ri.len) {
                arr[i] = try ri[i].toJson(allocator);
                i += 1;
            }
            try b.put("relatedInformation", jsonArray(arr));
        }
        if (tg := _.tags) {
            let arr = try unsafe { allocator.alloc(JsonValue, tg.len) };
            let i: usize = 0;
            while (i < tg.len) {
                arr[i] = tg[i].toJson();
                i += 1;
            }
            try b.put("tags", jsonArray(arr));
        }
        try b.putOptJson("data", _.data);
        return b.build();
    }

    pub static fn fromJson(allocator: std.mem.Allocator, val: JsonValue): Diagnostic! {
        const rv = val.get("range") ?? return error.MissingField;
        let sev: DiagnosticSeverity? = null;
        if (sv := val.get("severity")) {
            sev = try DiagnosticSeverity.fromJson(sv);
        }
        let code: NumberOrString? = null;
        if (cv := val.get("code")) {
            code = try NumberOrString.fromJson(cv);
        }
        let cd: CodeDescription? = null;
        if (cdv := val.get("codeDescription")) {
            cd = try CodeDescription.fromJson(cdv);
        }
        let ri_slice: ([]const DiagnosticRelatedInformation)? = null;
        if (riv := val.get("relatedInformation")) {
            if (arr := riv.asArray()) {
                let out = try unsafe { allocator.alloc(DiagnosticRelatedInformation, arr.len) };
                let i: usize = 0;
                while (i < arr.len) {
                    out[i] = try DiagnosticRelatedInformation.fromJson(arr[i]);
                    i += 1;
                }
                ri_slice = out;
            }
        }
        let tags_slice: ([]const DiagnosticTag)? = null;
        if (tv := val.get("tags")) {
            if (arr := tv.asArray()) {
                let out = try unsafe { allocator.alloc(DiagnosticTag, arr.len) };
                let i: usize = 0;
                while (i < arr.len) {
                    out[i] = try DiagnosticTag.fromJson(arr[i]);
                    i += 1;
                }
                tags_slice = out;
            }
        }
        return Diagnostic{
            range: try Range.fromJson(rv),
            severity: sev,
            code: code,
            code_description: cd,
            source: getOptStr(val, "source"),
            message: try getRequiredStr(val, "message"),
            related_information: ri_slice,
            tags: tags_slice,
            data: val.get("data"),
        };
    }
}

/// Represents a reference to a command.
pub struct Command {
    title: []const u8 = "",
    command: []const u8 = "",
    arguments: ([]const JsonValue)? = null,

    pub static fn new(title: []const u8, command: []const u8, arguments: ([]const JsonValue)?): Command {
        return Command{ title: title, command: command, arguments: arguments };
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("title", _.title);
        try b.putStr("command", _.command);
        if (args := _.arguments) {
            let arr = try unsafe { allocator.alloc(JsonValue, args.len) };
            let i: usize = 0;
            while (i < args.len) {
                arr[i] = args[i];
                i += 1;
            }
            try b.put("arguments", jsonArray(arr));
        }
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): Command! {
        let args: ([]const JsonValue)? = null;
        if (av := val.get("arguments")) {
            if (arr := av.asArray()) {
                args = arr;
            }
        }
        return Command{
            title: try getRequiredStr(val, "title"),
            command: try getRequiredStr(val, "command"),
            arguments: args,
        };
    }
}

/// A textual edit applicable to a text document.
pub struct TextEdit {
    range: Range = .{},
    new_text: []const u8 = "",

    pub static fn new(range: Range, new_text: []const u8): TextEdit {
        return TextEdit{ range: range, new_text: new_text };
    }

    pub fn eql(other: TextEdit): bool {
        return _.range.eql(other.range) && std.mem.eql(u8, _.new_text, other.new_text);
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("range", try _.range.toJson(allocator));
        try b.putStr("newText", _.new_text);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): TextEdit! {
        const rv = val.get("range") ?? return error.MissingField;
        return TextEdit{
            range: try Range.fromJson(rv),
            new_text: try getRequiredStr(val, "newText"),
        };
    }
}

/// An identifier referring to a change annotation managed by a workspace edit (@since 3.16.0).
pub type ChangeAnnotationIdentifier = []const u8;

/// A special text edit with an additional change annotation (@since 3.16.0).
pub struct AnnotatedTextEdit {
    text_edit: TextEdit = .{},
    annotation_id: ChangeAnnotationIdentifier = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("range", try _.text_edit.range.toJson(allocator));
        try b.putStr("newText", _.text_edit.new_text);
        try b.putStr("annotationId", _.annotation_id);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): AnnotatedTextEdit! {
        return AnnotatedTextEdit{
            text_edit: try TextEdit.fromJson(val),
            annotation_id: try getRequiredStr(val, "annotationId"),
        };
    }
}

/// Either a plain `TextEdit` or an `AnnotatedTextEdit`.
pub union(enum) TextEditOrAnnotated {
    TextEdit: TextEdit,
    AnnotatedTextEdit: AnnotatedTextEdit,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .TextEdit te => te.toJson(allocator),
            .AnnotatedTextEdit ate => ate.toJson(allocator),
        };
    }
}

/// Additional information that describes document changes (@since 3.16.0).
pub struct ChangeAnnotation {
    label: []const u8 = "",
    needs_confirmation: bool? = null,
    description: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("label", _.label);
        try b.putOptBool("needsConfirmation", _.needs_confirmation);
        try b.putOptStr("description", _.description);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): ChangeAnnotation! {
        return ChangeAnnotation{
            label: try getRequiredStr(val, "label"),
            needs_confirmation: getOptBool(val, "needsConfirmation"),
            description: getOptStr(val, "description"),
        };
    }
}

/// Change annotation entry pairing identifier and `ChangeAnnotation`.
pub struct ChangeAnnotationEntry {
    id: ChangeAnnotationIdentifier = "",
    annotation: ChangeAnnotation = .{},
}

/// Text document identifier (URI only).
pub struct TextDocumentIdentifier {
    uri: Uri = .{},

    pub static fn new(uri: Uri): TextDocumentIdentifier {
        return TextDocumentIdentifier{ uri: uri };
    }

    pub fn eql(other: TextDocumentIdentifier): bool {
        return _.uri.eql(other.uri);
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("uri", _.uri.toJson());
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): TextDocumentIdentifier! {
        const uv = val.get("uri") ?? return error.MissingField;
        return TextDocumentIdentifier{ uri: try Uri.fromJson(uv) };
    }
}

/// An item to transfer a text document from the client to the server.
pub struct TextDocumentItem {
    uri: Uri = .{},
    language_id: []const u8 = "",
    version: i32 = 0,
    text: []const u8 = "",

    pub static fn new(uri: Uri, language_id: []const u8, version: i32, text: []const u8): TextDocumentItem {
        return TextDocumentItem{
            uri: uri,
            language_id: language_id,
            version: version,
            text: text,
        };
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("uri", _.uri.toJson());
        try b.putStr("languageId", _.language_id);
        try b.putI32("version", _.version);
        try b.putStr("text", _.text);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): TextDocumentItem! {
        const uv = val.get("uri") ?? return error.MissingField;
        return TextDocumentItem{
            uri: try Uri.fromJson(uv),
            language_id: try getRequiredStr(val, "languageId"),
            version: try getRequiredI32(val, "version"),
            text: try getRequiredStr(val, "text"),
        };
    }
}

/// An identifier to denote a specific version of a text document.
pub struct VersionedTextDocumentIdentifier {
    uri: Uri = .{},
    version: i32 = 0,

    pub static fn new(uri: Uri, version: i32): VersionedTextDocumentIdentifier {
        return VersionedTextDocumentIdentifier{ uri: uri, version: version };
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("uri", _.uri.toJson());
        try b.putI32("version", _.version);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): VersionedTextDocumentIdentifier! {
        const uv = val.get("uri") ?? return error.MissingField;
        return VersionedTextDocumentIdentifier{
            uri: try Uri.fromJson(uv),
            version: try getRequiredI32(val, "version"),
        };
    }
}

/// An identifier which optionally denotes a specific version of a text document.
pub struct OptionalVersionedTextDocumentIdentifier {
    uri: Uri = .{},
    version: i32? = null,

    pub static fn new(uri: Uri, version: i32): OptionalVersionedTextDocumentIdentifier {
        return OptionalVersionedTextDocumentIdentifier{ uri: uri, version: version };
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("uri", _.uri.toJson());
        if (v := _.version) {
            try b.putI32("version", v);
        } else {
            try b.put("version", jsonNull());
        }
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): OptionalVersionedTextDocumentIdentifier! {
        const uv = val.get("uri") ?? return error.MissingField;
        return OptionalVersionedTextDocumentIdentifier{
            uri: try Uri.fromJson(uv),
            version: getOptI32(val, "version"),
        };
    }
}

/// A parameter literal used in requests to pass a text document and a position inside that document.
pub struct TextDocumentPositionParams {
    text_document: TextDocumentIdentifier = .{},
    position: Position = .{},

    pub static fn new(text_document: TextDocumentIdentifier, position: Position): TextDocumentPositionParams {
        return TextDocumentPositionParams{
            text_document: text_document,
            position: position,
        };
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("textDocument", try _.text_document.toJson(allocator));
        try b.put("position", try _.position.toJson(allocator));
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): TextDocumentPositionParams! {
        const td = val.get("textDocument") ?? return error.MissingField;
        const pos = val.get("position") ?? return error.MissingField;
        return TextDocumentPositionParams{
            text_document: try TextDocumentIdentifier.fromJson(td),
            position: try Position.fromJson(pos),
        };
    }
}

/// Describes textual changes on a single text document.
pub struct TextDocumentEdit {
    text_document: OptionalVersionedTextDocumentIdentifier = .{},
    edits: []const TextEditOrAnnotated = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("textDocument", try _.text_document.toJson(allocator));
        let arr = try unsafe { allocator.alloc(JsonValue, _.edits.len) };
        let i: usize = 0;
        while (i < _.edits.len) {
            arr[i] = try _.edits[i].toJson(allocator);
            i += 1;
        }
        try b.put("edits", jsonArray(arr));
        return b.build();
    }
}

/// Options to create a file.
pub struct CreateFileOptions {
    overwrite: bool? = null,
    ignore_if_exists: bool? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putOptBool("overwrite", _.overwrite);
        try b.putOptBool("ignoreIfExists", _.ignore_if_exists);
        return b.build();
    }
}

/// Create file operation.
pub struct CreateFile {
    uri: Uri = .{},
    options: CreateFileOptions? = null,
    annotation_id: ChangeAnnotationIdentifier? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("kind", "create");
        try b.put("uri", _.uri.toJson());
        if (opts := _.options) {
            try b.put("options", try opts.toJson(allocator));
        }
        try b.putOptStr("annotationId", _.annotation_id);
        return b.build();
    }
}

/// Rename file options.
pub struct RenameFileOptions {
    overwrite: bool? = null,
    ignore_if_exists: bool? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putOptBool("overwrite", _.overwrite);
        try b.putOptBool("ignoreIfExists", _.ignore_if_exists);
        return b.build();
    }
}

/// Rename file operation.
pub struct RenameFile {
    old_uri: Uri = .{},
    new_uri: Uri = .{},
    options: RenameFileOptions? = null,
    annotation_id: ChangeAnnotationIdentifier? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("kind", "rename");
        try b.put("oldUri", _.old_uri.toJson());
        try b.put("newUri", _.new_uri.toJson());
        if (opts := _.options) {
            try b.put("options", try opts.toJson(allocator));
        }
        try b.putOptStr("annotationId", _.annotation_id);
        return b.build();
    }
}

/// Delete file options.
pub struct DeleteFileOptions {
    recursive: bool? = null,
    ignore_if_not_exists: bool? = null,
    annotation_id: ChangeAnnotationIdentifier? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putOptBool("recursive", _.recursive);
        try b.putOptBool("ignoreIfNotExists", _.ignore_if_not_exists);
        try b.putOptStr("annotationId", _.annotation_id);
        return b.build();
    }
}

/// Delete file operation.
pub struct DeleteFile {
    uri: Uri = .{},
    options: DeleteFileOptions? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("kind", "delete");
        try b.put("uri", _.uri.toJson());
        if (opts := _.options) {
            try b.put("options", try opts.toJson(allocator));
        }
        return b.build();
    }
}

/// Resource operation union (create, rename, delete).
pub union(enum) ResourceOp {
    Create: CreateFile,
    Rename: RenameFile,
    Delete: DeleteFile,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .Create c => c.toJson(allocator),
            .Rename r => r.toJson(allocator),
            .Delete d => d.toJson(allocator),
        };
    }
}

/// Document change operation (resource op or text document edit).
pub union(enum) DocumentChangeOperation {
    Op: ResourceOp,
    Edit: TextDocumentEdit,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .Op op => op.toJson(allocator),
            .Edit ed => ed.toJson(allocator),
        };
    }
}

/// Document changes array in a `WorkspaceEdit`.
pub union(enum) DocumentChanges {
    Edits: []const TextDocumentEdit,
    Operations: []const DocumentChangeOperation,
}

/// A single URI -> `TextEdit[]` entry for `WorkspaceEdit.changes`.
pub struct WorkspaceEditChangeEntry {
    uri: Uri = .{},
    edits: []const TextEdit = &.{},
}

/// A workspace edit represents changes to many resources managed in the workspace.
pub struct WorkspaceEdit {
    changes: ([]const WorkspaceEditChangeEntry)? = null,
    document_changes: DocumentChanges? = null,
    change_annotations: ([]const ChangeAnnotationEntry)? = null,

    pub static fn new(changes: []const WorkspaceEditChangeEntry): WorkspaceEdit {
        return WorkspaceEdit{ changes: changes };
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        if (ch := _.changes) {
            let cb = JsonObjectBuilder.init(allocator);
            for (entry of ch) {
                let arr = try unsafe { allocator.alloc(JsonValue, entry.edits.len) };
                let i: usize = 0;
                while (i < entry.edits.len) {
                    arr[i] = try entry.edits[i].toJson(allocator);
                    i += 1;
                }
                try cb.put(entry.uri.asStr(), jsonArray(arr));
            }
            try b.put("changes", try cb.build());
        }
        if (dc := _.document_changes) {
            switch (dc) {
                .Edits edits => {
                    let arr = try unsafe { allocator.alloc(JsonValue, edits.len) };
                    let i: usize = 0;
                    while (i < edits.len) {
                        arr[i] = try edits[i].toJson(allocator);
                        i += 1;
                    }
                    try b.put("documentChanges", jsonArray(arr));
                },
                .Operations ops => {
                    let arr = try unsafe { allocator.alloc(JsonValue, ops.len) };
                    let i: usize = 0;
                    while (i < ops.len) {
                        arr[i] = try ops[i].toJson(allocator);
                        i += 1;
                    }
                    try b.put("documentChanges", jsonArray(arr));
                },
            }
        }
        if (ca := _.change_annotations) {
            let ab = JsonObjectBuilder.init(allocator);
            for (entry of ca) {
                try ab.put(entry.id, try entry.annotation.toJson(allocator));
            }
            try b.put("changeAnnotations", try ab.build());
        }
        return b.build();
    }
}

/// A document filter denotes a document through properties like language, scheme or pattern.
pub struct DocumentFilter {
    language: ([]const u8)? = null,
    scheme: ([]const u8)? = null,
    pattern: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putOptStr("language", _.language);
        try b.putOptStr("scheme", _.scheme);
        try b.putOptStr("pattern", _.pattern);
        return b.build();
    }
}

/// A document selector is the combination of one or many document filters.
pub type DocumentSelector = []const DocumentFilter;

/// Describes the content type that a client supports in various result literals.
pub enum MarkupKind {
    PlainText,
    Markdown,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .PlainText => "plaintext",
            .Markdown => "markdown",
        };
    }

    pub static fn fromStr(s: []const u8): MarkupKind! {
        if (std.mem.eql(u8, s, "plaintext")) return .PlainText;
        if (std.mem.eql(u8, s, "markdown")) return .Markdown;
        return error.InvalidVariant;
    }

    pub fn toJson(): JsonValue {
        return jsonStr(_.asStr());
    }
}

/// A `MarkupContent` literal represents a string value in `plaintext` or `markdown` format.
pub struct MarkupContent {
    kind: MarkupKind = .PlainText,
    value: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("kind", _.kind.toJson());
        try b.putStr("value", _.value);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): MarkupContent! {
        const k = try getRequiredStr(val, "kind");
        return MarkupContent{
            kind: try MarkupKind.fromStr(k),
            value: try getRequiredStr(val, "value"),
        };
    }
}

/// Documentation field: either plain string or `MarkupContent`.
pub union(enum) Documentation {
    String: []const u8,
    MarkupContent: MarkupContent,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .String s => jsonStr(s),
            .MarkupContent mc => mc.toJson(allocator),
        };
    }
}

/// Language + code string pair used in `MarkedString`.
pub struct LanguageString {
    language: []const u8 = "",
    value: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("language", _.language);
        try b.putStr("value", _.value);
        return b.build();
    }
}

/// MarkedString can be used to render human readable text (deprecated in favor of `MarkupContent`).
pub union(enum) MarkedString {
    String: []const u8,
    LanguageString: LanguageString,

    pub static fn fromMarkdown(markdown: []const u8): MarkedString {
        return MarkedString{ String: markdown };
    }

    pub static fn fromLanguageCode(language: []const u8, code_block: []const u8): MarkedString {
        return MarkedString{
            LanguageString: LanguageString{ language: language, value: code_block },
        };
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .String s => jsonStr(s),
            .LanguageString ls => ls.toJson(allocator),
        };
    }
}

/// A symbol kind (1..26).
pub struct SymbolKind {
    value: i32 = 1,

    pub const FILE: SymbolKind = .{ value: 1 };
    pub const MODULE: SymbolKind = .{ value: 2 };
    pub const NAMESPACE: SymbolKind = .{ value: 3 };
    pub const PACKAGE: SymbolKind = .{ value: 4 };
    pub const CLASS: SymbolKind = .{ value: 5 };
    pub const METHOD: SymbolKind = .{ value: 6 };
    pub const PROPERTY: SymbolKind = .{ value: 7 };
    pub const FIELD: SymbolKind = .{ value: 8 };
    pub const CONSTRUCTOR: SymbolKind = .{ value: 9 };
    pub const ENUM: SymbolKind = .{ value: 10 };
    pub const INTERFACE: SymbolKind = .{ value: 11 };
    pub const FUNCTION: SymbolKind = .{ value: 12 };
    pub const VARIABLE: SymbolKind = .{ value: 13 };
    pub const CONSTANT: SymbolKind = .{ value: 14 };
    pub const STRING: SymbolKind = .{ value: 15 };
    pub const NUMBER: SymbolKind = .{ value: 16 };
    pub const BOOLEAN: SymbolKind = .{ value: 17 };
    pub const ARRAY: SymbolKind = .{ value: 18 };
    pub const OBJECT: SymbolKind = .{ value: 19 };
    pub const KEY: SymbolKind = .{ value: 20 };
    pub const NULL: SymbolKind = .{ value: 21 };
    pub const ENUM_MEMBER: SymbolKind = .{ value: 22 };
    pub const STRUCT: SymbolKind = .{ value: 23 };
    pub const EVENT: SymbolKind = .{ value: 24 };
    pub const OPERATOR: SymbolKind = .{ value: 25 };
    pub const TYPE_PARAMETER: SymbolKind = .{ value: 26 };

    pub fn eql(other: SymbolKind): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }

    pub static fn fromJson(val: JsonValue): SymbolKind! {
        const n = val.asNumber() ?? return error.ExpectedNumber;
        return SymbolKind{ value: @intFromFloat(n) };
    }
}

/// Symbol tags are extra annotations that tweak the rendering of a symbol (@since 3.16.0).
pub struct SymbolTag {
    value: i32 = 1,

    pub const DEPRECATED: SymbolTag = .{ value: 1 };

    pub fn eql(other: SymbolTag): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }
}

/// Specific capabilities for `SymbolKind`.
pub struct SymbolKindCapability {
    value_set: ([]const SymbolKind)? = null,
}

/// A parameter literal used to pass a partial result token.
pub struct PartialResultParams {
    partial_result_token: NumberOrString? = null,
}

/// Dynamic registration client capabilities.
pub struct DynamicRegistrationClientCapabilities {
    dynamic_registration: bool? = null,
}

/// Static registration options.
pub struct StaticRegistrationOptions {
    id: ([]const u8)? = null,
}

/// General text document registration options.
pub struct TextDocumentRegistrationOptions {
    document_selector: DocumentSelector? = null,
}

/// Options to signal work done progress support in server capabilities.
pub struct WorkDoneProgressOptions {
    work_done_progress: bool? = null,
}

/// An optional token that a server can use to report work done progress.
pub struct WorkDoneProgressParams {
    work_done_token: NumberOrString? = null,
}

/// Generic registration options combining text document + work done progress + static registration.
pub struct StaticTextDocumentRegistrationOptions {
    document_selector: DocumentSelector? = null,
    id: ([]const u8)? = null,
}

/// Computes the UTF-16 code unit offset for a UTF-8 byte offset within a single line of text.
pub fn utf8OffsetToUtf16(line_text: []const u8, byte_offset: usize): u32 {
    const limit = @min(byte_offset, line_text.len);
    let utf16_units: u32 = 0;
    let i: usize = 0;
    while (i < limit) {
        const b = line_text[i];
        if (b < 0x80) {
            utf16_units += 1;
            i += 1;
        } else if ((b & 0xE0) == 0xC0) {
            utf16_units += 1;
            i += 2;
        } else if ((b & 0xF0) == 0xE0) {
            utf16_units += 1;
            i += 3;
        } else {
            utf16_units += 2;
            i += 4;
        }
    }
    return utf16_units;
}

/// Computes the UTF-8 byte offset for a UTF-16 code unit offset within a single line of text.
pub fn utf16OffsetToUtf8(line_text: []const u8, utf16_offset: u32): usize {
    let units: u32 = 0;
    let i: usize = 0;
    while (i < line_text.len && units < utf16_offset) {
        const b = line_text[i];
        if (b < 0x80) {
            units += 1;
            i += 1;
        } else if ((b & 0xE0) == 0xC0) {
            units += 1;
            i += 2;
        } else if ((b & 0xF0) == 0xE0) {
            units += 1;
            i += 3;
        } else {
            units += 2;
            i += 4;
        }
    }
    return @min(i, line_text.len);
}
