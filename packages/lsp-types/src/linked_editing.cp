// LSP Linked Editing Range types (`lsp-types::linked_editing`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    DynamicRegistrationClientCapabilities,
    Range,
    StaticRegistrationOptions,
    TextDocumentPositionParams,
    TextDocumentRegistrationOptions,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder, jsonArray, getOptStr } from "./json_helpers.cp";

pub type LinkedEditingRangeClientCapabilities = DynamicRegistrationClientCapabilities;

/// Linked editing range server options.
pub struct LinkedEditingRangeOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Linked editing range registration options.
pub struct LinkedEditingRangeRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions = .{},
    linked_editing_range_options: LinkedEditingRangeOptions = .{},
    static_registration_options: StaticRegistrationOptions = .{},
}

/// Server capability for linked editing range provider.
pub union(enum) LinkedEditingRangeServerCapabilities {
    Simple: bool,
    Options: LinkedEditingRangeOptions,
    RegistrationOptions: LinkedEditingRangeRegistrationOptions,
}

/// Parameters for `textDocument/linkedEditingRange`.
pub struct LinkedEditingRangeParams {
    text_document_position_params: TextDocumentPositionParams = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
}

/// Result of `textDocument/linkedEditingRange`.
pub struct LinkedEditingRanges {
    ranges: []const Range = &.{},
    word_pattern: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        let arr = try unsafe { allocator.alloc(JsonValue, _.ranges.len) };
        let i: usize = 0;
        while (i < _.ranges.len) {
            arr[i] = try _.ranges[i].toJson(allocator);
            i += 1;
        }
        try b.put("ranges", jsonArray(arr));
        try b.putOptStr("wordPattern", _.word_pattern);
        return b.build();
    }

    pub static fn fromJson(allocator: std.mem.Allocator, val: JsonValue): LinkedEditingRanges! {
        const rv = val.get("ranges") ?? return error.MissingField;
        const arr = rv.asArray() ?? return error.ExpectedArray;
        let out = try unsafe { allocator.alloc(Range, arr.len) };
        let i: usize = 0;
        while (i < arr.len) {
            out[i] = try Range.fromJson(arr[i]);
            i += 1;
        }
        return LinkedEditingRanges{
            ranges: out,
            word_pattern: getOptStr(val, "wordPattern"),
        };
    }
}
