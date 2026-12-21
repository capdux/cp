// LSP Document Symbols types (`lsp-types::document_symbols`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    Location,
    PartialResultParams,
    Range,
    SymbolKind,
    SymbolKindCapability,
    SymbolTag,
    TagSupport,
    TextDocumentIdentifier,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder, jsonArray, getRequiredStr, getOptStr, getOptBool } from "./json_helpers.cp";

/// Client capabilities for `textDocument/documentSymbol`.
pub struct DocumentSymbolClientCapabilities {
    dynamic_registration: bool? = null,
    symbol_kind: SymbolKindCapability? = null,
    hierarchical_document_symbol_support: bool? = null,
    tag_support: TagSupport(SymbolTag)? = null,
}

/// Parameters for `textDocument/documentSymbol`.
pub struct DocumentSymbolParams {
    text_document: TextDocumentIdentifier = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// Represents hierarchical programming constructs inside a document.
pub struct DocumentSymbol {
    name: []const u8 = "",
    detail: ([]const u8)? = null,
    kind: SymbolKind = SymbolKind.FUNCTION,
    tags: ([]const SymbolTag)? = null,
    deprecated: bool? = null,
    range: Range = .{},
    selection_range: Range = .{},
    children: ([]const DocumentSymbol)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("name", _.name);
        try b.putOptStr("detail", _.detail);
        try b.put("kind", _.kind.toJson());
        if (tgs := _.tags) {
            let arr = try unsafe { allocator.alloc(JsonValue, tgs.len) };
            let i: usize = 0;
            while (i < tgs.len) {
                arr[i] = tgs[i].toJson();
                i += 1;
            }
            try b.put("tags", jsonArray(arr));
        }
        try b.putOptBool("deprecated", _.deprecated);
        try b.put("range", try _.range.toJson(allocator));
        try b.put("selectionRange", try _.selection_range.toJson(allocator));
        if (ch := _.children) {
            let arr = try unsafe { allocator.alloc(JsonValue, ch.len) };
            let i: usize = 0;
            while (i < ch.len) {
                arr[i] = try ch[i].toJson(allocator);
                i += 1;
            }
            try b.put("children", jsonArray(arr));
        }
        return b.build();
    }
}

/// Represents flat symbol information inside a document or workspace.
pub struct SymbolInformation {
    name: []const u8 = "",
    kind: SymbolKind = SymbolKind.FUNCTION,
    tags: ([]const SymbolTag)? = null,
    deprecated: bool? = null,
    location: Location = .{},
    container_name: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("name", _.name);
        try b.put("kind", _.kind.toJson());
        if (tgs := _.tags) {
            let arr = try unsafe { allocator.alloc(JsonValue, tgs.len) };
            let i: usize = 0;
            while (i < tgs.len) {
                arr[i] = tgs[i].toJson();
                i += 1;
            }
            try b.put("tags", jsonArray(arr));
        }
        try b.putOptBool("deprecated", _.deprecated);
        try b.put("location", try _.location.toJson(allocator));
        try b.putOptStr("containerName", _.container_name);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): SymbolInformation! {
        const kv = val.get("kind") ?? return error.MissingField;
        const lv = val.get("location") ?? return error.MissingField;
        return SymbolInformation{
            name: try getRequiredStr(val, "name"),
            kind: try SymbolKind.fromJson(kv),
            deprecated: getOptBool(val, "deprecated"),
            location: try Location.fromJson(lv),
            container_name: getOptStr(val, "containerName"),
        };
    }
}

/// Response of `textDocument/documentSymbol`: either flat `SymbolInformation[]` or nested `DocumentSymbol[]`.
pub union(enum) DocumentSymbolResponse {
    Flat: []const SymbolInformation,
    Nested: []const DocumentSymbol,
}
