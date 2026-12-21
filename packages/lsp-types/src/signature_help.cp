// LSP Signature Help types (`lsp-types::signature_help`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    Documentation,
    MarkupKind,
    TextDocumentPositionParams,
    TextDocumentRegistrationOptions,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import {
    JsonObjectBuilder,
    jsonI32,
    jsonU32,
    jsonStr,
    jsonArray,
    getRequiredStr,
    getOptU32,
} from "./json_helpers.cp";

/// Client settings for `ParameterInformation`.
pub struct ParameterInformationSettings {
    label_offset_support: bool? = null,
}

/// Client settings for `SignatureInformation`.
pub struct SignatureInformationSettings {
    documentation_format: ([]const MarkupKind)? = null,
    parameter_information: ParameterInformationSettings? = null,
    active_parameter_support: bool? = null,
}

/// Client capabilities for `textDocument/signatureHelp`.
pub struct SignatureHelpClientCapabilities {
    dynamic_registration: bool? = null,
    signature_information: SignatureInformationSettings? = null,
    context_support: bool? = null,
}

/// Server options for signature help.
pub struct SignatureHelpOptions {
    trigger_characters: ([]const []const u8)? = null,
    retrigger_characters: ([]const []const u8)? = null,
    work_done_progress_options: WorkDoneProgressOptions = .{},
}

/// Registration options for signature help.
pub struct SignatureHelpRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions = .{},
}

/// How signature help was triggered.
pub struct SignatureHelpTriggerKind {
    value: i32 = 1,

    pub const INVOKED: SignatureHelpTriggerKind = .{ value: 1 };
    pub const TRIGGER_CHARACTER: SignatureHelpTriggerKind = .{ value: 2 };
    pub const CONTENT_CHANGE: SignatureHelpTriggerKind = .{ value: 3 };

    pub fn eql(other: SignatureHelpTriggerKind): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }
}

/// Label of a parameter: either substring or `[start, end]` UTF-16 offsets.
pub union(enum) ParameterLabel {
    Simple: []const u8,
    LabelOffsets: [2]u32,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .Simple s => jsonStr(s),
            .LabelOffsets off => {
                let arr = try unsafe { allocator.alloc(JsonValue, 2) };
                arr[0] = jsonU32(off[0]);
                arr[1] = jsonU32(off[1]);
                return jsonArray(arr);
            },
        };
    }
}

/// Represents a parameter of a callable signature.
pub struct ParameterInformation {
    label: ParameterLabel = .{ Simple: "" },
    documentation: Documentation? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("label", try _.label.toJson(allocator));
        if (doc := _.documentation) {
            try b.put("documentation", try doc.toJson(allocator));
        }
        return b.build();
    }
}

/// Represents the signature of something callable.
pub struct SignatureInformation {
    label: []const u8 = "",
    documentation: Documentation? = null,
    parameters: ([]const ParameterInformation)? = null,
    active_parameter: u32? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("label", _.label);
        if (doc := _.documentation) {
            try b.put("documentation", try doc.toJson(allocator));
        }
        if (params := _.parameters) {
            let arr = try unsafe { allocator.alloc(JsonValue, params.len) };
            let i: usize = 0;
            while (i < params.len) {
                arr[i] = try params[i].toJson(allocator);
                i += 1;
            }
            try b.put("parameters", jsonArray(arr));
        }
        try b.putOptU32("activeParameter", _.active_parameter);
        return b.build();
    }
}

/// Signature help result.
pub struct SignatureHelp {
    signatures: []const SignatureInformation = &.{},
    active_signature: u32? = null,
    active_parameter: u32? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        let arr = try unsafe { allocator.alloc(JsonValue, _.signatures.len) };
        let i: usize = 0;
        while (i < _.signatures.len) {
            arr[i] = try _.signatures[i].toJson(allocator);
            i += 1;
        }
        try b.put("signatures", jsonArray(arr));
        try b.putOptU32("activeSignature", _.active_signature);
        try b.putOptU32("activeParameter", _.active_parameter);
        return b.build();
    }
}

/// Context for `textDocument/signatureHelp`.
pub struct SignatureHelpContext {
    trigger_kind: SignatureHelpTriggerKind = SignatureHelpTriggerKind.INVOKED,
    trigger_character: ([]const u8)? = null,
    is_retrigger: bool = false,
    active_signature_help: SignatureHelp? = null,
}

/// Parameters for `textDocument/signatureHelp`.
pub struct SignatureHelpParams {
    context: SignatureHelpContext? = null,
    text_document_position_params: TextDocumentPositionParams = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
}
