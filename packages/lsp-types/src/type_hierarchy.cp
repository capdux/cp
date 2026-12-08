// LSP Type Hierarchy types (`lsp-types::type_hierarchy`)

const std = @import("std");
import { JsonValue } from "cap:json";
import { Uri } from "./uri.cp";
import {
    DynamicRegistrationClientCapabilities,
    LSPAny,
    PartialResultParams,
    Range,
    StaticRegistrationOptions,
    SymbolKind,
    SymbolTag,
    TextDocumentPositionParams,
    TextDocumentRegistrationOptions,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder, getRequiredStr, getOptStr } from "./json_helpers.cp";

pub type TypeHierarchyClientCapabilities = DynamicRegistrationClientCapabilities;

/// Type hierarchy server options.
pub struct TypeHierarchyOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Type hierarchy registration options.
pub struct TypeHierarchyRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions = .{},
    type_hierarchy_options: TypeHierarchyOptions = .{},
    static_registration_options: StaticRegistrationOptions = .{},
}

/// Server capability for type hierarchy provider.
pub union(enum) TypeHierarchyProviderCapability {
    Simple: bool,
    Options: TypeHierarchyOptions,
    RegistrationOptions: TypeHierarchyRegistrationOptions,
}

/// Parameters for `textDocument/prepareTypeHierarchy`.
pub struct TypeHierarchyPrepareParams {
    text_document_position_params: TextDocumentPositionParams = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
}

/// Represents a type hierarchy item (@since 3.17.0).
pub struct TypeHierarchyItem {
    name: []const u8 = "",
    kind: SymbolKind = SymbolKind.CLASS,
    tags: SymbolTag? = null,
    detail: ([]const u8)? = null,
    uri: Uri = .{},
    range: Range = .{},
    selection_range: Range = .{},
    data: LSPAny? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("name", _.name);
        try b.put("kind", _.kind.toJson());
        if (t := _.tags) {
            try b.put("tags", t.toJson());
        }
        try b.putOptStr("detail", _.detail);
        try b.put("uri", _.uri.toJson());
        try b.put("range", try _.range.toJson(allocator));
        try b.put("selectionRange", try _.selection_range.toJson(allocator));
        try b.putOptJson("data", _.data);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): TypeHierarchyItem! {
        const kv = val.get("kind") ?? return error.MissingField;
        const uv = val.get("uri") ?? return error.MissingField;
        const rv = val.get("range") ?? return error.MissingField;
        const srv = val.get("selectionRange") ?? return error.MissingField;
        return TypeHierarchyItem{
            name: try getRequiredStr(val, "name"),
            kind: try SymbolKind.fromJson(kv),
            detail: getOptStr(val, "detail"),
            uri: try Uri.fromJson(uv),
            range: try Range.fromJson(rv),
            selection_range: try Range.fromJson(srv),
            data: val.get("data"),
        };
    }
}

/// Parameters for `typeHierarchy/supertypes`.
pub struct TypeHierarchySupertypesParams {
    item: TypeHierarchyItem = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// Parameters for `typeHierarchy/subtypes`.
pub struct TypeHierarchySubtypesParams {
    item: TypeHierarchyItem = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}
