// LSP Workspace Symbols types (`lsp-types::workspace_symbols`)

const std = @import("std");
import { JsonValue } from "cap:json";
import { Uri } from "./uri.cp";
import {
    LSPAny,
    Location,
    OneOf,
    PartialResultParams,
    SymbolKind,
    SymbolKindCapability,
    SymbolTag,
    TagSupport,
    WorkDoneProgressParams,
} from "./position.cp";
import { SymbolInformation } from "./document_symbols.cp";
import { JsonObjectBuilder, jsonArray, getRequiredStr } from "./json_helpers.cp";

/// Client capability for resolving workspace symbols lazily (@since 3.17.0).
pub struct WorkspaceSymbolResolveSupportCapability {
    properties: []const []const u8 = &.{},
}

/// Client capabilities for `workspace/symbol`.
pub struct WorkspaceSymbolClientCapabilities {
    dynamic_registration: bool? = null,
    symbol_kind: SymbolKindCapability? = null,
    tag_support: TagSupport(SymbolTag)? = null,
    resolve_support: WorkspaceSymbolResolveSupportCapability? = null,
}

/// Parameters for `workspace/symbol`.
pub struct WorkspaceSymbolParams {
    partial_result_params: PartialResultParams = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    query: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("query", _.query);
        if (tok := _.work_done_progress_params.work_done_token) {
            try b.put("workDoneToken", tok.toJson());
        }
        if (pt := _.partial_result_params.partial_result_token) {
            try b.put("partialResultToken", pt.toJson());
        }
        return b.build();
    }
}

/// URI-only workspace location (@since 3.17.0).
pub struct WorkspaceLocation {
    uri: Uri = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("uri", _.uri.toJson());
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): WorkspaceLocation! {
        const uv = val.get("uri") ?? return error.MissingField;
        return WorkspaceLocation{ uri: try Uri.fromJson(uv) };
    }
}

/// A special workspace symbol that supports locations without a range (@since 3.17.0).
pub struct WorkspaceSymbol {
    name: []const u8 = "",
    kind: SymbolKind = SymbolKind.FUNCTION,
    tags: ([]const SymbolTag)? = null,
    container_name: ([]const u8)? = null,
    location: OneOf(Location, WorkspaceLocation) = .{ Right: .{} },
    data: LSPAny? = null,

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
        try b.putOptStr("containerName", _.container_name);
        switch (_.location) {
            .Left loc => try b.put("location", try loc.toJson(allocator)),
            .Right wloc => try b.put("location", try wloc.toJson(allocator)),
        }
        try b.putOptJson("data", _.data);
        return b.build();
    }
}

/// Response of `workspace/symbol`.
pub union(enum) WorkspaceSymbolResponse {
    Flat: []const SymbolInformation,
    Nested: []const WorkspaceSymbol,
}
