// LSP Rename types (`lsp-types::rename`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    Range,
    TextDocumentPositionParams,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder, jsonI32, getRequiredStr } from "./json_helpers.cp";

/// Parameters for `textDocument/rename`.
pub struct RenameParams {
    text_document_position: TextDocumentPositionParams = .{},
    new_name: []const u8 = "",
    work_done_progress_params: WorkDoneProgressParams = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("textDocument", try _.text_document_position.text_document.toJson(allocator));
        try b.put("position", try _.text_document_position.position.toJson(allocator));
        try b.putStr("newName", _.new_name);
        if (tok := _.work_done_progress_params.work_done_token) {
            try b.put("workDoneToken", tok.toJson());
        }
        return b.build();
    }
}

/// Rename server options.
pub struct RenameOptions {
    prepare_provider: bool? = null,
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Default behavior for `textDocument/prepareRename` (@since 3.16.0).
pub struct PrepareSupportDefaultBehavior {
    value: i32 = 1,

    pub const IDENTIFIER: PrepareSupportDefaultBehavior = .{ value: 1 };

    pub fn eql(other: PrepareSupportDefaultBehavior): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }
}

/// Client capabilities for `textDocument/rename`.
pub struct RenameClientCapabilities {
    dynamic_registration: bool? = null,
    prepare_support: bool? = null,
    prepare_support_default_behavior: PrepareSupportDefaultBehavior? = null,
    honors_change_annotations: bool? = null,
}

/// Range + placeholder variant of `PrepareRenameResponse`.
pub struct RangeWithPlaceholder {
    range: Range = .{},
    placeholder: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("range", try _.range.toJson(allocator));
        try b.putStr("placeholder", _.placeholder);
        return b.build();
    }
}

/// Default behavior variant of `PrepareRenameResponse`.
pub struct PrepareRenameDefaultBehavior {
    default_behavior: bool = true,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putBool("defaultBehavior", _.default_behavior);
        return b.build();
    }
}

/// Response for `textDocument/prepareRename`.
pub union(enum) PrepareRenameResponse {
    Range: Range,
    RangeWithPlaceholder: RangeWithPlaceholder,
    DefaultBehavior: PrepareRenameDefaultBehavior,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .Range r => r.toJson(allocator),
            .RangeWithPlaceholder rwp => rwp.toJson(allocator),
            .DefaultBehavior db => db.toJson(allocator),
        };
    }
}
