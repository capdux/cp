// LSP Selection Range types (`lsp-types::selection_range`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    PartialResultParams,
    Position,
    Range,
    StaticTextDocumentRegistrationOptions,
    TextDocumentIdentifier,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder, jsonArray } from "./json_helpers.cp";

/// Client capabilities for `textDocument/selectionRange`.
pub struct SelectionRangeClientCapabilities {
    dynamic_registration: bool? = null,
}

/// Selection range server options.
pub struct SelectionRangeOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Selection range registration options.
pub struct SelectionRangeRegistrationOptions {
    selection_range_options: SelectionRangeOptions = .{},
    registration_options: StaticTextDocumentRegistrationOptions = .{},
}

/// Server capability for selection range provider.
pub union(enum) SelectionRangeProviderCapability {
    Simple: bool,
    Options: SelectionRangeOptions,
    RegistrationOptions: SelectionRangeRegistrationOptions,
}

/// Parameters for `textDocument/selectionRange`.
pub struct SelectionRangeParams {
    text_document: TextDocumentIdentifier = .{},
    positions: []const Position = &.{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("textDocument", try _.text_document.toJson(allocator));
        let arr = try unsafe { allocator.alloc(JsonValue, _.positions.len) };
        let i: usize = 0;
        while (i < _.positions.len) {
            arr[i] = try _.positions[i].toJson(allocator);
            i += 1;
        }
        try b.put("positions", jsonArray(arr));
        return b.build();
    }
}

/// Represents a nested selection range.
pub struct SelectionRange {
    range: Range = .{},
    parent: (*const SelectionRange)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("range", try _.range.toJson(allocator));
        if (p := _.parent) {
            try b.put("parent", try p.toJson(allocator));
        }
        return b.build();
    }

    pub fn depth(): usize {
        let count: usize = 1;
        let cur = _.parent;
        while (p := cur) {
            count += 1;
            cur = p.parent;
        }
        return count;
    }
}
