// LSP Code Lens types (`lsp-types::code_lens`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    Command,
    DynamicRegistrationClientCapabilities,
    PartialResultParams,
    Range,
    TextDocumentIdentifier,
    WorkDoneProgressParams,
} from "./position.cp";
import { JsonObjectBuilder } from "./json_helpers.cp";

pub type CodeLensClientCapabilities = DynamicRegistrationClientCapabilities;

/// Code Lens server options.
pub struct CodeLensOptions {
    resolve_provider: bool? = null,
}

/// Parameters for `textDocument/codeLens`.
pub struct CodeLensParams {
    text_document: TextDocumentIdentifier = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// A code lens represents a command that should be shown along with source text.
pub struct CodeLens {
    range: Range = .{},
    command: Command? = null,
    data: JsonValue? = null,

    pub fn isResolved(): bool {
        return _.command != null;
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("range", try _.range.toJson(allocator));
        if (cmd := _.command) {
            try b.put("command", try cmd.toJson(allocator));
        }
        try b.putOptJson("data", _.data);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): CodeLens! {
        const rv = val.get("range") ?? return error.MissingField;
        let cmd: Command? = null;
        if (cv := val.get("command")) {
            cmd = try Command.fromJson(cv);
        }
        return CodeLens{
            range: try Range.fromJson(rv),
            command: cmd,
            data: val.get("data"),
        };
    }
}

/// Workspace client capabilities for code lens refresh.
pub struct CodeLensWorkspaceClientCapabilities {
    refresh_support: bool? = null,
}
