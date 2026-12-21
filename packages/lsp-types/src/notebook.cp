// LSP Notebook Document Synchronization types (`lsp-types::notebook`, @since 3.17.0)

const std = @import("std");
import { JsonValue } from "cap:json";
import { Uri } from "./uri.cp";
import {
    LSPObject,
    TextDocumentIdentifier,
    TextDocumentItem,
    VersionedTextDocumentIdentifier,
} from "./position.cp";
import { TextDocumentContentChangeEvent } from "./text_sync.cp";
import {
    JsonObjectBuilder,
    jsonI32,
    jsonArray,
    getRequiredStr,
    getRequiredU32,
    getRequiredI32,
    getOptBool,
} from "./json_helpers.cp";

/// A notebook cell's kind (@since 3.17.0).
pub enum NotebookCellKind: u8 {
    /// A markup-cell is formatted source that is used for display.
    Markup = 1,
    /// A code-cell is source code.
    Code = 2,

    pub fn toInt(): i32 {
        return switch (_) {
            .Markup => 1,
            .Code => 2,
        };
    }

    pub static fn fromInt(v: i32): NotebookCellKind! {
        return switch (v) {
            1 => .Markup,
            2 => .Code,
            else => error.InvalidVariant,
        };
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.toInt());
    }
}

/// Execution summary for a notebook cell (@since 3.17.0).
pub struct ExecutionSummary {
    execution_order: u32 = 0,
    success: bool? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putU32("executionOrder", _.execution_order);
        try b.putOptBool("success", _.success);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): ExecutionSummary! {
        return ExecutionSummary{
            execution_order: try getRequiredU32(val, "executionOrder"),
            success: getOptBool(val, "success"),
        };
    }
}

/// A notebook cell (@since 3.17.0).
pub struct NotebookCell {
    kind: NotebookCellKind = .Code,
    document: Uri = .{},
    metadata: LSPObject? = null,
    execution_summary: ExecutionSummary? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("kind", _.kind.toJson());
        try b.put("document", _.document.toJson());
        if (es := _.execution_summary) {
            try b.put("executionSummary", try es.toJson(allocator));
        }
        return b.build();
    }
}

/// A notebook document (@since 3.17.0).
pub struct NotebookDocument {
    uri: Uri = .{},
    notebook_type: []const u8 = "",
    version: i32 = 0,
    metadata: LSPObject? = null,
    cells: []const NotebookCell = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("uri", _.uri.toJson());
        try b.putStr("notebookType", _.notebook_type);
        try b.putI32("version", _.version);
        let arr = try unsafe { allocator.alloc(JsonValue, _.cells.len) };
        let i: usize = 0;
        while (i < _.cells.len) {
            arr[i] = try _.cells[i].toJson(allocator);
            i += 1;
        }
        try b.put("cells", jsonArray(arr));
        return b.build();
    }
}

/// Notebook document synchronization client capabilities (@since 3.17.0).
pub struct NotebookDocumentSyncClientCapabilities {
    dynamic_registration: bool? = null,
    execution_summary_report: bool? = null,
}

/// Capabilities specific to notebook document support (@since 3.17.0).
pub struct NotebookDocumentClientCapabilities {
    synchronization: NotebookDocumentSyncClientCapabilities = .{},
}

/// Notebook cell language selector.
pub struct NotebookCellSelector {
    language: []const u8 = "",
}

/// Notebook document filter by type, scheme, or pattern (@since 3.17.0).
pub struct NotebookDocumentFilterByType {
    notebook_type: []const u8 = "",
    scheme: ([]const u8)? = null,
    pattern: ([]const u8)? = null,
}

pub struct NotebookDocumentFilterByScheme {
    notebook_type: ([]const u8)? = null,
    scheme: []const u8 = "",
    pattern: ([]const u8)? = null,
}

pub struct NotebookDocumentFilterByPattern {
    notebook_type: ([]const u8)? = null,
    scheme: ([]const u8)? = null,
    pattern: []const u8 = "",
}

pub union(enum) NotebookDocumentFilter {
    ByType: NotebookDocumentFilterByType,
    ByScheme: NotebookDocumentFilterByScheme,
    ByPattern: NotebookDocumentFilterByPattern,
}

/// Notebook matcher: either type string or `NotebookDocumentFilter`.
pub union(enum) Notebook {
    String: []const u8,
    NotebookDocumentFilter: NotebookDocumentFilter,
}

/// Notebook selector by notebook or by cells.
pub struct NotebookSelectorByNotebook {
    notebook: Notebook = .{ String: "*" },
    cells: ([]const NotebookCellSelector)? = null,
}

pub struct NotebookSelectorByCells {
    notebook: Notebook? = null,
    cells: []const NotebookCellSelector = &.{},
}

pub union(enum) NotebookSelector {
    ByNotebook: NotebookSelectorByNotebook,
    ByCells: NotebookSelectorByCells,
}

/// Options specific to a notebook plus its cells to be synced (@since 3.17.0).
pub struct NotebookDocumentSyncOptions {
    notebook_selector: []const NotebookSelector = &.{},
    save: bool? = null,
}

/// Registration options specific to a notebook (@since 3.17.0).
pub struct NotebookDocumentSyncRegistrationOptions {
    notebook_selector: []const NotebookSelector = &.{},
    save: bool? = null,
    id: ([]const u8)? = null,
}

/// A notebook cell text document filter (@since 3.17.0).
pub struct NotebookCellTextDocumentFilter {
    notebook: Notebook = .{ String: "*" },
    language: ([]const u8)? = null,
}

/// A literal to identify a notebook document (@since 3.17.0).
pub struct NotebookDocumentIdentifier {
    uri: Uri = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("uri", _.uri.toJson());
        return b.build();
    }
}

/// A versioned notebook document identifier (@since 3.17.0).
pub struct VersionedNotebookDocumentIdentifier {
    version: i32 = 0,
    uri: Uri = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putI32("version", _.version);
        try b.put("uri", _.uri.toJson());
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): VersionedNotebookDocumentIdentifier! {
        const uv = val.get("uri") ?? return error.MissingField;
        return VersionedNotebookDocumentIdentifier{
            version: try getRequiredI32(val, "version"),
            uri: try Uri.fromJson(uv),
        };
    }
}

/// Parameters for `notebookDocument/didOpen` (@since 3.17.0).
pub struct DidOpenNotebookDocumentParams {
    notebook_document: NotebookDocument = .{},
    cell_text_documents: []const TextDocumentItem = &.{},
}

/// A change describing how to move a `NotebookCell` array from state S to S' (@since 3.17.0).
pub struct NotebookCellArrayChange {
    start: u32 = 0,
    delete_count: u32 = 0,
    cells: ([]const NotebookCell)? = null,
}

/// Changes to the cell structure of a notebook.
pub struct NotebookDocumentCellChangeStructure {
    array: NotebookCellArrayChange = .{},
    did_open: ([]const TextDocumentItem)? = null,
    did_close: ([]const TextDocumentIdentifier)? = null,
}

/// Changes to the text content of a notebook cell.
pub struct NotebookDocumentChangeTextContent {
    document: VersionedTextDocumentIdentifier = .{},
    changes: []const TextDocumentContentChangeEvent = &.{},
}

/// Changes to cells of a notebook document.
pub struct NotebookDocumentCellChange {
    structure: NotebookDocumentCellChangeStructure? = null,
    data: ([]const NotebookCell)? = null,
    text_content: ([]const NotebookDocumentChangeTextContent)? = null,
}

/// A change event for a notebook document (@since 3.17.0).
pub struct NotebookDocumentChangeEvent {
    metadata: LSPObject? = null,
    cells: NotebookDocumentCellChange? = null,
}

/// Parameters for `notebookDocument/didChange` (@since 3.17.0).
pub struct DidChangeNotebookDocumentParams {
    notebook_document: VersionedNotebookDocumentIdentifier = .{},
    change: NotebookDocumentChangeEvent = .{},
}

/// Parameters for `notebookDocument/didSave` (@since 3.17.0).
pub struct DidSaveNotebookDocumentParams {
    notebook_document: NotebookDocumentIdentifier = .{},
}

/// Parameters for `notebookDocument/didClose` (@since 3.17.0).
pub struct DidCloseNotebookDocumentParams {
    notebook_document: NotebookDocumentIdentifier = .{},
    cell_text_documents: []const TextDocumentIdentifier = &.{},
}
