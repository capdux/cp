// LSP Document Link types (`lsp-types::document_link`)

const std = @import("std");
import { JsonValue } from "cap:json";
import { Uri } from "./uri.cp";
import {
    PartialResultParams,
    Range,
    TextDocumentIdentifier,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder, getOptStr } from "./json_helpers.cp";

/// Client capabilities for `textDocument/documentLink`.
pub struct DocumentLinkClientCapabilities {
    dynamic_registration: bool? = null,
    tooltip_support: bool? = null,
}

/// Server options for document links.
pub struct DocumentLinkOptions {
    resolve_provider: bool? = null,
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Parameters for `textDocument/documentLink`.
pub struct DocumentLinkParams {
    text_document: TextDocumentIdentifier = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// A document link is a range in a text document that links to an internal or external resource.
pub struct DocumentLink {
    range: Range = .{},
    target: Uri? = null,
    tooltip: ([]const u8)? = null,
    data: JsonValue? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("range", try _.range.toJson(allocator));
        if (t := _.target) {
            try b.put("target", t.toJson());
        }
        try b.putOptStr("tooltip", _.tooltip);
        try b.putOptJson("data", _.data);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): DocumentLink! {
        const rv = val.get("range") ?? return error.MissingField;
        let target: Uri? = null;
        if (tv := val.get("target")) {
            target = try Uri.fromJson(tv);
        }
        return DocumentLink{
            range: try Range.fromJson(rv),
            target: target,
            tooltip: getOptStr(val, "tooltip"),
            data: val.get("data"),
        };
    }
}
