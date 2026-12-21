// TextDocuments Synchronization Manager
// Ported from vscode-languageserver@11.0.2 (lib/common/textDocuments.js)

const std = @import("std");
import {
    Position,
    Range,
    TextEdit,
    TextDocumentContentChangeEvent as DocChangeEvent,
    TextDocument,
} from "../../vscode-languageserver-textdocument/src/index.cp";
import {
    DocumentUri,
    TextDocumentItem,
    TextDocumentSyncKind,
    TextDocumentSaveReason,
} from "../../vscode-languageserver-protocol/src/index.cp";

pub err TextDocumentsError {
    DocumentNotFound,
    DocumentAlreadyOpen,
    OutOfMemory,
}

pub enum TextDocumentEventKind {
    didOpen,
    didChangeContent,
    willSave,
    didSave,
    didClose,
}

pub struct TextDocumentChangeEvent {
    uri: DocumentUri;
    version: i64;
    kind: TextDocumentEventKind;
    reason: u8? = null;
}

pub struct StoredDocument {
    uri_owned: []u8;
    doc: TextDocument;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        _.doc.deinit();
        unsafe { _.allocator.free(_.uri_owned); }
    }
}

pub struct TextDocuments {
    allocator: std.mem.Allocator;
    entries: std.ArrayList(StoredDocument);
    events: std.ArrayList(TextDocumentChangeEvent);
    sync_kind: u8 = TextDocumentSyncKind.Incremental;
    record_events: bool = true;

    pub static fn init(allocator: std.mem.Allocator): TextDocuments {
        return TextDocuments{
            .allocator = allocator,
            .entries = std.ArrayList(StoredDocument).empty,
            .events = std.ArrayList(TextDocumentChangeEvent).empty,
            .sync_kind = TextDocumentSyncKind.Incremental,
            .record_events = true,
        };
    }

    pub static fn initWithSyncKind(allocator: std.mem.Allocator, sync_kind: u8): TextDocuments {
        return TextDocuments{
            .allocator = allocator,
            .entries = std.ArrayList(StoredDocument).empty,
            .events = std.ArrayList(TextDocumentChangeEvent).empty,
            .sync_kind = sync_kind,
            .record_events = true,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit();
        }
        _.entries.deinit(_.allocator);
        _.events.deinit(_.allocator);
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn findIndex(uri: DocumentUri): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].uri_owned, uri)) {
                return i;
            }
        }
        return null;
    }

    pub fn get(*_, uri: DocumentUri): (*TextDocument)? {
        if (idx := _.findIndex(uri)) {
            return &_.entries.items[idx].doc;
        }
        return null;
    }

    pub fn contains(uri: DocumentUri): bool {
        return _.findIndex(uri) != null;
    }

    pub fn keys(alloc: std.mem.Allocator): ([][]const u8)! {
        let out = try unsafe { alloc.alloc([]const u8, _.entries.items.len) };
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            out[i] = _.entries.items[i].uri_owned;
        }
        return out;
    }

    pub fn didOpen(*_, item: TextDocumentItem): void! {
        if (idx := _.findIndex(item.uri)) {
            _.entries.items[idx].deinit();
            * = _.entries.orderedRemove(idx);
        }
        const uri_copy = try unsafe { _.allocator.dupe(u8, item.uri) };
        errdefer { unsafe { _.allocator.free(uri_copy); } }
        let doc = try TextDocument.create(_.allocator, item.uri, item.languageId, item.version, item.text);
        errdefer doc.deinit();
        try _.entries.append(_.allocator, StoredDocument{
            .uri_owned = uri_copy,
            .doc = doc,
            .allocator = _.allocator,
        });
        if (_.record_events) {
            try _.events.append(_.allocator, TextDocumentChangeEvent{
                .uri = uri_copy,
                .version = item.version,
                .kind = .didOpen,
            });
            try _.events.append(_.allocator, TextDocumentChangeEvent{
                .uri = uri_copy,
                .version = item.version,
                .kind = .didChangeContent,
            });
        }
    }

    pub fn didChange(*_, uri: DocumentUri, version: i32, changes: []const DocChangeEvent): void! {
        const idx = _.findIndex(uri) orelse return TextDocumentsError.DocumentNotFound;
        try _.entries.items[idx].doc.update(changes, version);
        if (_.record_events) {
            try _.events.append(_.allocator, TextDocumentChangeEvent{
                .uri = _.entries.items[idx].uri_owned,
                .version = version,
                .kind = .didChangeContent,
            });
        }
    }

    pub fn willSave(*_, uri: DocumentUri, reason: u8): void! {
        const idx = _.findIndex(uri) orelse return TextDocumentsError.DocumentNotFound;
        if (_.record_events) {
            try _.events.append(_.allocator, TextDocumentChangeEvent{
                .uri = _.entries.items[idx].uri_owned,
                .version = _.entries.items[idx].doc.version(),
                .kind = .willSave,
                .reason = reason,
            });
        }
    }

    pub fn didSave(*_, uri: DocumentUri, saved_text: ([]const u8)?): void! {
        const idx = _.findIndex(uri) orelse return TextDocumentsError.DocumentNotFound;
        if (txt := saved_text) {
            const full_change: [1]DocChangeEvent = [DocChangeEvent.full(txt)];
            try _.entries.items[idx].doc.update(&full_change, _.entries.items[idx].doc.version());
        }
        if (_.record_events) {
            try _.events.append(_.allocator, TextDocumentChangeEvent{
                .uri = _.entries.items[idx].uri_owned,
                .version = _.entries.items[idx].doc.version(),
                .kind = .didSave,
            });
        }
    }

    pub fn didClose(*_, uri: DocumentUri): void! {
        const idx = _.findIndex(uri) orelse return TextDocumentsError.DocumentNotFound;
        const ver = _.entries.items[idx].doc.version();
        if (_.record_events) {
            try _.events.append(_.allocator, TextDocumentChangeEvent{
                .uri = uri,
                .version = ver,
                .kind = .didClose,
            });
        }
        _.entries.items[idx].deinit();
        * = _.entries.orderedRemove(idx);
    }

    pub fn eventCount(): usize {
        return _.events.items.len;
    }

    pub fn clearEvents(*_) {
        _.events.clearRetainingCapacity();
    }

    pub fn applyEditsToDocument(*_, alloc: std.mem.Allocator, uri: DocumentUri, edits: []const TextEdit): ([]u8)! {
        const idx = _.findIndex(uri) orelse return TextDocumentsError.DocumentNotFound;
        return try TextDocument.applyEdits(alloc, &_.entries.items[idx].doc, edits);
    }
}
