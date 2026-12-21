// NotebookDocuments Synchronization Manager
// Ported from vscode-languageserver@11.0.2 (lib/common/notebook.js)

const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    TextDocument,
    TextDocumentContentChangeEvent as DocChangeEvent,
} from "../../vscode-languageserver-textdocument/src/index.cp";
import {
    URI,
    DocumentUri,
    NotebookCell,
    NotebookCellKind,
    NotebookDocument,
    ExecutionSummary,
    TextDocumentItem,
} from "../../vscode-languageserver-protocol/src/index.cp";

pub err NotebookError {
    NotebookNotFound,
    CellNotFound,
    OutOfMemory,
}

pub enum NotebookEventKind {
    didOpen,
    didChange,
    didSave,
    didClose,
}

pub struct NotebookEvent {
    uri: URI;
    version: i32;
    kind: NotebookEventKind;
}

pub struct StoredNotebookCell {
    kind: u8;
    document_uri: []u8;
    execution_summary: ExecutionSummary? = null;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.document_uri); }
    }

    pub fn asProtocol(): NotebookCell {
        return NotebookCell{
            .kind = _.kind,
            .document = _.document_uri,
            .executionSummary = _.execution_summary,
        };
    }
}

pub struct StoredNotebook {
    uri: []u8;
    notebook_type: []u8;
    version: i32;
    cells: std.ArrayList(StoredNotebookCell);
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.cells.items.len) : (i += 1) {
            _.cells.items[i].deinit();
        }
        _.cells.deinit(_.allocator);
        unsafe { _.allocator.free(_.uri); }
        unsafe { _.allocator.free(_.notebook_type); }
    }

    pub fn cellCount(): usize {
        return _.cells.items.len;
    }

    pub fn findCellIndex(cell_doc_uri: DocumentUri): usize? {
        let i: usize = 0;
        while (i < _.cells.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.cells.items[i].document_uri, cell_doc_uri)) {
                return i;
            }
        }
        return null;
    }
}

pub struct StoredCellTextDocument {
    uri: []u8;
    notebook_uri: []u8;
    doc: TextDocument;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        _.doc.deinit();
        unsafe { _.allocator.free(_.uri); }
        unsafe { _.allocator.free(_.notebook_uri); }
    }
}

pub struct NotebookCellChangeSpec {
    start: u32;
    delete_count: u32;
    added_cells: []const NotebookCell = &.{};
    added_docs: []const TextDocumentItem = &.{};
    closed_uris: []const DocumentUri = &.{};
}

pub struct NotebookDocuments {
    allocator: std.mem.Allocator;
    notebooks: std.ArrayList(StoredNotebook);
    cell_docs: std.ArrayList(StoredCellTextDocument);
    events: std.ArrayList(NotebookEvent);

    pub static fn init(allocator: std.mem.Allocator): NotebookDocuments {
        return NotebookDocuments{
            .allocator = allocator,
            .notebooks = std.ArrayList(StoredNotebook).empty,
            .cell_docs = std.ArrayList(StoredCellTextDocument).empty,
            .events = std.ArrayList(NotebookEvent).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.notebooks.items.len) : (i += 1) {
            _.notebooks.items[i].deinit();
        }
        _.notebooks.deinit(_.allocator);
        i = 0;
        while (i < _.cell_docs.items.len) : (i += 1) {
            _.cell_docs.items[i].deinit();
        }
        _.cell_docs.deinit(_.allocator);
        _.events.deinit(_.allocator);
    }

    pub fn notebookCount(): usize {
        return _.notebooks.items.len;
    }

    pub fn cellDocumentCount(): usize {
        return _.cell_docs.items.len;
    }

    pub fn findNotebookIndex(uri: URI): usize? {
        let i: usize = 0;
        while (i < _.notebooks.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.notebooks.items[i].uri, uri)) {
                return i;
            }
        }
        return null;
    }

    pub fn findCellDocIndex(cell_uri: DocumentUri): usize? {
        let i: usize = 0;
        while (i < _.cell_docs.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.cell_docs.items[i].uri, cell_uri)) {
                return i;
            }
        }
        return null;
    }

    pub fn getNotebookDocument(*_, uri: URI): (*StoredNotebook)? {
        if (idx := _.findNotebookIndex(uri)) {
            return &_.notebooks.items[idx];
        }
        return null;
    }

    pub fn getCellTextDocument(*_, cell_uri: DocumentUri): (*TextDocument)? {
        if (idx := _.findCellDocIndex(cell_uri)) {
            return &_.cell_docs.items[idx].doc;
        }
        return null;
    }

    pub fn findNotebookDocumentForCell(*_, cell_uri: DocumentUri): (*StoredNotebook)? {
        if (cidx := _.findCellDocIndex(cell_uri)) {
            const nb_uri = _.cell_docs.items[cidx].notebook_uri;
            return _.getNotebookDocument(nb_uri);
        }
        return null;
    }

    pub fn open(
        *_,
        uri: URI,
        notebook_type: []const u8,
        version: i32,
        cells: []const NotebookCell,
        cell_text_docs: []const TextDocumentItem,
    ): void! {
        if (existing := _.findNotebookIndex(uri)) {
            _.notebooks.items[existing].deinit();
            * = _.notebooks.orderedRemove(existing);
        }

        const uri_copy = try unsafe { _.allocator.dupe(u8, uri) };
        errdefer { unsafe { _.allocator.free(uri_copy); } }
        const type_copy = try unsafe { _.allocator.dupe(u8, notebook_type) };
        errdefer { unsafe { _.allocator.free(type_copy); } }

        let stored_cells = ManagedVec<StoredNotebookCell>.init(_.allocator);
        errdefer {
            let k: usize = 0;
            while (k < stored_cells.items.len) : (k += 1) {
                stored_cells.items[k].deinit();
            }
            stored_cells.deinit();
        }

        let i: usize = 0;
        while (i < cells.len) : (i += 1) {
            const c = cells[i];
            const c_uri = try unsafe { _.allocator.dupe(u8, c.document) };
            try stored_cells.push(StoredNotebookCell{
                .kind = c.kind,
                .document_uri = c_uri,
                .execution_summary = c.executionSummary,
                .allocator = _.allocator,
            });
        }

        try _.notebooks.append(_.allocator, StoredNotebook{
            .uri = uri_copy,
            .notebook_type = type_copy,
            .version = version,
            .cells = stored_cells,
            .allocator = _.allocator,
        });

        let j: usize = 0;
        while (j < cell_text_docs.len) : (j += 1) {
            const item = cell_text_docs[j];
            const c_uri = try unsafe { _.allocator.dupe(u8, item.uri) };
            errdefer { unsafe { _.allocator.free(c_uri); } }
            const nb_uri = try unsafe { _.allocator.dupe(u8, uri) };
            errdefer { unsafe { _.allocator.free(nb_uri); } }
            let doc = try TextDocument.create(_.allocator, item.uri, item.languageId, item.version, item.text);
            errdefer doc.deinit();
            try _.cell_docs.append(_.allocator, StoredCellTextDocument{
                .uri = c_uri,
                .notebook_uri = nb_uri,
                .doc = doc,
                .allocator = _.allocator,
            });
        }

        try _.events.append(_.allocator, NotebookEvent{
            .uri = uri_copy,
            .version = version,
            .kind = .didOpen,
        });
    }

    pub fn applyCellStructureChange(*_, uri: URI, version: i32, spec: NotebookCellChangeSpec): void! {
        const nb_idx = _.findNotebookIndex(uri) orelse return NotebookError.NotebookNotFound;
        let nb = &_.notebooks.items[nb_idx];
        nb.version = version;

        // Remove deleted cells
        let del: u32 = 0;
        while (del < spec.delete_count and spec.start < nb.cells.items.len) : (del += 1) {
            nb.cells.items[spec.start].deinit();
            * = nb.cells.orderedRemove(spec.start);
        }

        // Insert added cells
        let ins: usize = 0;
        while (ins < spec.added_cells.len) : (ins += 1) {
            const c = spec.added_cells[ins];
            const c_uri = try unsafe { _.allocator.dupe(u8, c.document) };
            const pos = @min((spec.start as usize) + ins, nb.cells.items.len);
            try nb.cells.insert(_.allocator, pos, StoredNotebookCell{
                .kind = c.kind,
                .document_uri = c_uri,
                .execution_summary = c.executionSummary,
                .allocator = _.allocator,
            });
        }

        // Close removed cell text documents
        let ci: usize = 0;
        while (ci < spec.closed_uris.len) : (ci += 1) {
            if (cd_idx := _.findCellDocIndex(spec.closed_uris[ci])) {
                _.cell_docs.items[cd_idx].deinit();
                * = _.cell_docs.orderedRemove(cd_idx);
            }
        }

        // Open added cell text documents
        let ai: usize = 0;
        while (ai < spec.added_docs.len) : (ai += 1) {
            const item = spec.added_docs[ai];
            const c_uri = try unsafe { _.allocator.dupe(u8, item.uri) };
            errdefer { unsafe { _.allocator.free(c_uri); } }
            const nb_uri = try unsafe { _.allocator.dupe(u8, uri) };
            errdefer { unsafe { _.allocator.free(nb_uri); } }
            let doc = try TextDocument.create(_.allocator, item.uri, item.languageId, item.version, item.text);
            errdefer doc.deinit();
            try _.cell_docs.append(_.allocator, StoredCellTextDocument{
                .uri = c_uri,
                .notebook_uri = nb_uri,
                .doc = doc,
                .allocator = _.allocator,
            });
        }

        try _.events.append(_.allocator, NotebookEvent{
            .uri = nb.uri,
            .version = version,
            .kind = .didChange,
        });
    }

    pub fn updateCellText(*_, cell_uri: DocumentUri, version: i32, changes: []const DocChangeEvent): void! {
        const idx = _.findCellDocIndex(cell_uri) orelse return NotebookError.CellNotFound;
        try _.cell_docs.items[idx].doc.update(changes, version);
    }

    pub fn save(*_, uri: URI): void! {
        const nb_idx = _.findNotebookIndex(uri) orelse return NotebookError.NotebookNotFound;
        try _.events.append(_.allocator, NotebookEvent{
            .uri = _.notebooks.items[nb_idx].uri,
            .version = _.notebooks.items[nb_idx].version,
            .kind = .didSave,
        });
    }

    pub fn close(*_, uri: URI): void! {
        const nb_idx = _.findNotebookIndex(uri) orelse return NotebookError.NotebookNotFound;
        const ver = _.notebooks.items[nb_idx].version;
        try _.events.append(_.allocator, NotebookEvent{
            .uri = uri,
            .version = ver,
            .kind = .didClose,
        });

        // Remove all cell text documents belonging to this notebook
        let i: usize = _.cell_docs.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.cell_docs.items[i].notebook_uri, uri)) {
                _.cell_docs.items[i].deinit();
                * = _.cell_docs.orderedRemove(i);
            }
        }

        _.notebooks.items[nb_idx].deinit();
        * = _.notebooks.orderedRemove(nb_idx);
    }

    pub fn eventCount(): usize {
        return _.events.items.len;
    }
}
