// LSP Call Hierarchy types (`lsp-types::call_hierarchy`)

const std = @import("std");
import { JsonValue } from "cap:json";
import { Uri } from "./uri.cp";
import {
    DynamicRegistrationClientCapabilities,
    PartialResultParams,
    Range,
    SymbolKind,
    SymbolTag,
    TextDocumentPositionParams,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder, jsonArray, getRequiredStr, getOptStr } from "./json_helpers.cp";

pub type CallHierarchyClientCapabilities = DynamicRegistrationClientCapabilities;

/// Call hierarchy server options.
pub struct CallHierarchyOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Server capability for call hierarchy provider.
pub union(enum) CallHierarchyServerCapability {
    Simple: bool,
    Options: CallHierarchyOptions,
}

/// Parameters for `textDocument/prepareCallHierarchy`.
pub struct CallHierarchyPrepareParams {
    text_document_position_params: TextDocumentPositionParams = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
}

/// Represents programming constructs like functions or constructors in a call hierarchy.
pub struct CallHierarchyItem {
    name: []const u8 = "",
    kind: SymbolKind = SymbolKind.FUNCTION,
    tags: ([]const SymbolTag)? = null,
    detail: ([]const u8)? = null,
    uri: Uri = .{},
    range: Range = .{},
    selection_range: Range = .{},
    data: JsonValue? = null,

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
        try b.putOptStr("detail", _.detail);
        try b.put("uri", _.uri.toJson());
        try b.put("range", try _.range.toJson(allocator));
        try b.put("selectionRange", try _.selection_range.toJson(allocator));
        try b.putOptJson("data", _.data);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): CallHierarchyItem! {
        const kv = val.get("kind") ?? return error.MissingField;
        const uv = val.get("uri") ?? return error.MissingField;
        const rv = val.get("range") ?? return error.MissingField;
        const srv = val.get("selectionRange") ?? return error.MissingField;
        return CallHierarchyItem{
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

/// Parameters for `callHierarchy/incomingCalls`.
pub struct CallHierarchyIncomingCallsParams {
    item: CallHierarchyItem = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// Represents an incoming call.
pub struct CallHierarchyIncomingCall {
    from: CallHierarchyItem = .{},
    from_ranges: []const Range = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("from", try _.from.toJson(allocator));
        let arr = try unsafe { allocator.alloc(JsonValue, _.from_ranges.len) };
        let i: usize = 0;
        while (i < _.from_ranges.len) {
            arr[i] = try _.from_ranges[i].toJson(allocator);
            i += 1;
        }
        try b.put("fromRanges", jsonArray(arr));
        return b.build();
    }
}

/// Parameters for `callHierarchy/outgoingCalls`.
pub struct CallHierarchyOutgoingCallsParams {
    item: CallHierarchyItem = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// Represents an outgoing call.
pub struct CallHierarchyOutgoingCall {
    to: CallHierarchyItem = .{},
    from_ranges: []const Range = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("to", try _.to.toJson(allocator));
        let arr = try unsafe { allocator.alloc(JsonValue, _.from_ranges.len) };
        let i: usize = 0;
        while (i < _.from_ranges.len) {
            arr[i] = try _.from_ranges[i].toJson(allocator);
            i += 1;
        }
        try b.put("fromRanges", jsonArray(arr));
        return b.build();
    }
}
