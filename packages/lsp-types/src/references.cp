// LSP References types (`lsp-types::references`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    DynamicRegistrationClientCapabilities,
    PartialResultParams,
    TextDocumentPositionParams,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder, getRequiredBool } from "./json_helpers.cp";

pub type ReferenceClientCapabilities = DynamicRegistrationClientCapabilities;

/// Context for `textDocument/references`.
pub struct ReferenceContext {
    include_declaration: bool = true,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putBool("includeDeclaration", _.include_declaration);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): ReferenceContext! {
        return ReferenceContext{
            include_declaration: try getRequiredBool(val, "includeDeclaration"),
        };
    }
}

/// Parameters for `textDocument/references`.
pub struct ReferenceParams {
    text_document_position: TextDocumentPositionParams = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
    context: ReferenceContext = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("textDocument", try _.text_document_position.text_document.toJson(allocator));
        try b.put("position", try _.text_document_position.position.toJson(allocator));
        try b.put("context", try _.context.toJson(allocator));
        return b.build();
    }
}
