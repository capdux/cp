// LSP Hover types (`lsp-types::hover`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    MarkedString,
    MarkupContent,
    MarkupKind,
    Range,
    TextDocumentPositionParams,
    TextDocumentRegistrationOptions,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder, jsonArray } from "./json_helpers.cp";

/// Client capabilities for `textDocument/hover`.
pub struct HoverClientCapabilities {
    dynamic_registration: bool? = null,
    content_format: ([]const MarkupKind)? = null,
}

/// Hover server options.
pub struct HoverOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Hover registration options.
pub struct HoverRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions = .{},
    hover_options: HoverOptions = .{},
}

/// Server capability for hover provider.
pub union(enum) HoverProviderCapability {
    Simple: bool,
    Options: HoverOptions,
}

/// Parameters for `textDocument/hover`.
pub struct HoverParams {
    text_document_position_params: TextDocumentPositionParams = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("textDocument", try _.text_document_position_params.text_document.toJson(allocator));
        try b.put("position", try _.text_document_position_params.position.toJson(allocator));
        if (tok := _.work_done_progress_params.work_done_token) {
            try b.put("workDoneToken", tok.toJson());
        }
        return b.build();
    }
}

/// Hover contents: single `MarkedString`, array of `MarkedString`, or `MarkupContent`.
pub union(enum) HoverContents {
    Scalar: MarkedString,
    Array: []const MarkedString,
    Markup: MarkupContent,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .Scalar ms => ms.toJson(allocator),
            .Array list => {
                let arr = try unsafe { allocator.alloc(JsonValue, list.len) };
                let i: usize = 0;
                while (i < list.len) {
                    arr[i] = try list[i].toJson(allocator);
                    i += 1;
                }
                return jsonArray(arr);
            },
            .Markup mc => mc.toJson(allocator),
        };
    }
}

/// The result of a `textDocument/hover` request.
pub struct Hover {
    contents: HoverContents = .{ Markup: .{} },
    range: Range? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("contents", try _.contents.toJson(allocator));
        if (r := _.range) {
            try b.put("range", try r.toJson(allocator));
        }
        return b.build();
    }
}
