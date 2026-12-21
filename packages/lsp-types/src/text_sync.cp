// LSP Text Document Synchronization, Save & PublishDiagnostics types

const std = @import("std");
import { JsonValue } from "cap:json";
import { Uri } from "./uri.cp";
import {
    Diagnostic,
    DiagnosticTag,
    DocumentSelector,
    Range,
    TagSupport,
    TextDocumentIdentifier,
    TextDocumentItem,
    VersionedTextDocumentIdentifier,
} from "./position.cp";
import {
    JsonObjectBuilder,
    jsonI32,
    jsonArray,
    getRequiredStr,
    getOptU32,
    getOptI32,
} from "./json_helpers.cp";

/// Defines how the host (editor) should sync document changes to the language server.
pub struct TextDocumentSyncKind {
    value: i32 = 0,

    /// Documents should not be synced at all.
    pub const NONE: TextDocumentSyncKind = .{ value: 0 };
    /// Documents are synced by always sending the full content of the document.
    pub const FULL: TextDocumentSyncKind = .{ value: 1 };
    /// Documents are synced by sending incremental updates to the document.
    pub const INCREMENTAL: TextDocumentSyncKind = .{ value: 2 };

    pub fn eql(other: TextDocumentSyncKind): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }
}

/// Client capabilities for text document synchronization.
pub struct TextDocumentSyncClientCapabilities {
    dynamic_registration: bool? = null,
    will_save: bool? = null,
    will_save_wait_until: bool? = null,
    did_save: bool? = null,
}

/// Save options for text document synchronization.
pub struct SaveOptions {
    include_text: bool? = null,
}

/// Save options capability: either boolean or `SaveOptions`.
pub union(enum) TextDocumentSyncSaveOptions {
    Supported: bool,
    SaveOptions: SaveOptions,
}

/// Text document synchronization options.
pub struct TextDocumentSyncOptions {
    open_close: bool? = null,
    change: TextDocumentSyncKind? = null,
    will_save: bool? = null,
    will_save_wait_until: bool? = null,
    save: TextDocumentSyncSaveOptions? = null,
}

/// Server capability for text document sync.
pub union(enum) TextDocumentSyncCapability {
    Kind: TextDocumentSyncKind,
    Options: TextDocumentSyncOptions,
}

/// Parameters for `textDocument/didOpen`.
pub struct DidOpenTextDocumentParams {
    text_document: TextDocumentItem = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("textDocument", try _.text_document.toJson(allocator));
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): DidOpenTextDocumentParams! {
        const td = val.get("textDocument") ?? return error.MissingField;
        return DidOpenTextDocumentParams{
            text_document: try TextDocumentItem.fromJson(td),
        };
    }
}

/// An event describing a change to a text document.
/// If `range` is omitted, `text` is the full content of the document.
pub struct TextDocumentContentChangeEvent {
    range: Range? = null,
    range_length: u32? = null,
    text: []const u8 = "",

    pub fn isFullSync(): bool {
        return _.range == null;
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        if (r := _.range) {
            try b.put("range", try r.toJson(allocator));
        }
        try b.putOptU32("rangeLength", _.range_length);
        try b.putStr("text", _.text);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): TextDocumentContentChangeEvent! {
        let range: Range? = null;
        if (rv := val.get("range")) {
            range = try Range.fromJson(rv);
        }
        return TextDocumentContentChangeEvent{
            range: range,
            range_length: getOptU32(val, "rangeLength"),
            text: try getRequiredStr(val, "text"),
        };
    }
}

/// Parameters for `textDocument/didChange`.
pub struct DidChangeTextDocumentParams {
    text_document: VersionedTextDocumentIdentifier = .{},
    content_changes: []const TextDocumentContentChangeEvent = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("textDocument", try _.text_document.toJson(allocator));
        let arr = try unsafe { allocator.alloc(JsonValue, _.content_changes.len) };
        let i: usize = 0;
        while (i < _.content_changes.len) {
            arr[i] = try _.content_changes[i].toJson(allocator);
            i += 1;
        }
        try b.put("contentChanges", jsonArray(arr));
        return b.build();
    }
}

/// Registration options for `textDocument/didChange`.
pub struct TextDocumentChangeRegistrationOptions {
    document_selector: DocumentSelector? = null,
    sync_kind: i32 = 1,
}

/// Represents reasons why a text document is saved.
pub struct TextDocumentSaveReason {
    value: i32 = 1,

    /// Manually triggered, e.g. by the user pressing save.
    pub const MANUAL: TextDocumentSaveReason = .{ value: 1 };
    /// Automatic after a delay.
    pub const AFTER_DELAY: TextDocumentSaveReason = .{ value: 2 };
    /// When the editor lost focus.
    pub const FOCUS_OUT: TextDocumentSaveReason = .{ value: 3 };

    pub fn eql(other: TextDocumentSaveReason): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }
}

/// Parameters for `textDocument/willSave` and `textDocument/willSaveWaitUntil`.
pub struct WillSaveTextDocumentParams {
    text_document: TextDocumentIdentifier = .{},
    reason: TextDocumentSaveReason = TextDocumentSaveReason.MANUAL,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("textDocument", try _.text_document.toJson(allocator));
        try b.put("reason", _.reason.toJson());
        return b.build();
    }
}

/// Parameters for `textDocument/didClose`.
pub struct DidCloseTextDocumentParams {
    text_document: TextDocumentIdentifier = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("textDocument", try _.text_document.toJson(allocator));
        return b.build();
    }
}

/// Parameters for `textDocument/didSave`.
pub struct DidSaveTextDocumentParams {
    text_document: TextDocumentIdentifier = .{},
    text: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("textDocument", try _.text_document.toJson(allocator));
        try b.putOptStr("text", _.text);
        return b.build();
    }
}

/// Registration options for `textDocument/didSave`.
pub struct TextDocumentSaveRegistrationOptions {
    include_text: bool? = null,
    document_selector: DocumentSelector? = null,
}

/// Client capabilities for `textDocument/publishDiagnostics`.
pub struct PublishDiagnosticsClientCapabilities {
    related_information: bool? = null,
    tag_support: TagSupport(DiagnosticTag)? = null,
    version_support: bool? = null,
    code_description_support: bool? = null,
    data_support: bool? = null,
}

/// Parameters for `textDocument/publishDiagnostics`.
pub struct PublishDiagnosticsParams {
    uri: Uri = .{},
    diagnostics: []const Diagnostic = &.{},
    version: i32? = null,

    pub static fn new(uri: Uri, diagnostics: []const Diagnostic, version: i32?): PublishDiagnosticsParams {
        return PublishDiagnosticsParams{
            uri: uri,
            diagnostics: diagnostics,
            version: version,
        };
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("uri", _.uri.toJson());
        let arr = try unsafe { allocator.alloc(JsonValue, _.diagnostics.len) };
        let i: usize = 0;
        while (i < _.diagnostics.len) {
            arr[i] = try _.diagnostics[i].toJson(allocator);
            i += 1;
        }
        try b.put("diagnostics", jsonArray(arr));
        try b.putOptI32("version", _.version);
        return b.build();
    }

    pub static fn fromJson(allocator: std.mem.Allocator, val: JsonValue): PublishDiagnosticsParams! {
        const uv = val.get("uri") ?? return error.MissingField;
        const dv = val.get("diagnostics") ?? return error.MissingField;
        const arr = dv.asArray() ?? return error.ExpectedArray;
        let diags = try unsafe { allocator.alloc(Diagnostic, arr.len) };
        let i: usize = 0;
        while (i < arr.len) {
            diags[i] = try Diagnostic.fromJson(allocator, arr[i]);
            i += 1;
        }
        return PublishDiagnosticsParams{
            uri: try Uri.fromJson(uv),
            diagnostics: diags,
            version: getOptI32(val, "version"),
        };
    }
}
