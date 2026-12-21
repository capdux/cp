// LSP Code Action types (`lsp-types::code_action`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    Command,
    Diagnostic,
    PartialResultParams,
    Range,
    TextDocumentIdentifier,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
    WorkspaceEdit,
} from "./position.cp";
import {
    JsonObjectBuilder,
    jsonI32,
    jsonStr,
    jsonArray,
    getRequiredStr,
} from "./json_helpers.cp";

/// Code action kind string newtype with predefined standard LSP kinds.
pub struct CodeActionKind {
    value: []const u8 = "",

    pub const EMPTY: CodeActionKind = .{ value: "" };
    pub const QUICKFIX: CodeActionKind = .{ value: "quickfix" };
    pub const REFACTOR: CodeActionKind = .{ value: "refactor" };
    pub const REFACTOR_EXTRACT: CodeActionKind = .{ value: "refactor.extract" };
    pub const REFACTOR_INLINE: CodeActionKind = .{ value: "refactor.inline" };
    pub const REFACTOR_REWRITE: CodeActionKind = .{ value: "refactor.rewrite" };
    pub const SOURCE: CodeActionKind = .{ value: "source" };
    pub const SOURCE_ORGANIZE_IMPORTS: CodeActionKind = .{ value: "source.organizeImports" };
    pub const SOURCE_FIX_ALL: CodeActionKind = .{ value: "source.fixAll" };

    pub static fn new(tag: []const u8): CodeActionKind {
        return CodeActionKind{ value: tag };
    }

    pub fn asStr(): []const u8 {
        return _.value;
    }

    pub fn eql(other: CodeActionKind): bool {
        return std.mem.eql(u8, _.value, other.value);
    }

    pub fn toJson(): JsonValue {
        return jsonStr(_.value);
    }
}

/// Client capability for resolving code action properties lazily (@since 3.16.0).
pub struct CodeActionCapabilityResolveSupport {
    properties: []const []const u8 = &.{},
}

/// Supported code action kind values.
pub struct CodeActionKindLiteralSupport {
    value_set: []const []const u8 = &.{},
}

/// Code action literal support capability.
pub struct CodeActionLiteralSupport {
    code_action_kind: CodeActionKindLiteralSupport = .{},
}

/// Client capabilities for `textDocument/codeAction`.
pub struct CodeActionClientCapabilities {
    dynamic_registration: bool? = null,
    code_action_literal_support: CodeActionLiteralSupport? = null,
    is_preferred_support: bool? = null,
    disabled_support: bool? = null,
    data_support: bool? = null,
    resolve_support: CodeActionCapabilityResolveSupport? = null,
    honors_change_annotations: bool? = null,
}

/// Server options for code actions.
pub struct CodeActionOptions {
    code_action_kinds: ([]const CodeActionKind)? = null,
    work_done_progress_options: WorkDoneProgressOptions = .{},
    resolve_provider: bool? = null,
}

/// Server capability for code action provider.
pub union(enum) CodeActionProviderCapability {
    Simple: bool,
    Options: CodeActionOptions,
}

/// Reason why a code action is currently disabled (@since 3.16.0).
pub struct CodeActionDisabled {
    reason: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("reason", _.reason);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): CodeActionDisabled! {
        return CodeActionDisabled{ reason: try getRequiredStr(val, "reason") };
    }
}

/// The reason why code actions were requested (@since 3.17.0).
pub struct CodeActionTriggerKind {
    value: i32 = 1,

    pub const INVOKED: CodeActionTriggerKind = .{ value: 1 };
    pub const AUTOMATIC: CodeActionTriggerKind = .{ value: 2 };

    pub fn eql(other: CodeActionTriggerKind): bool {
        return _.value == other.value;
    }

    pub fn toJson(): JsonValue {
        return jsonI32(_.value);
    }
}

/// Context carrying additional diagnostic information for a code action request.
pub struct CodeActionContext {
    diagnostics: []const Diagnostic = &.{},
    only: ([]const CodeActionKind)? = null,
    trigger_kind: CodeActionTriggerKind? = null,
}

/// Parameters for `textDocument/codeAction`.
pub struct CodeActionParams {
    text_document: TextDocumentIdentifier = .{},
    range: Range = .{},
    context: CodeActionContext = .{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// A code action represents a change that can be performed in code.
pub struct CodeAction {
    title: []const u8 = "",
    kind: CodeActionKind? = null,
    diagnostics: ([]const Diagnostic)? = null,
    edit: WorkspaceEdit? = null,
    command: Command? = null,
    is_preferred: bool? = null,
    disabled: CodeActionDisabled? = null,
    data: JsonValue? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("title", _.title);
        if (k := _.kind) {
            try b.put("kind", k.toJson());
        }
        if (diags := _.diagnostics) {
            let arr = try unsafe { allocator.alloc(JsonValue, diags.len) };
            let i: usize = 0;
            while (i < diags.len) {
                arr[i] = try diags[i].toJson(allocator);
                i += 1;
            }
            try b.put("diagnostics", jsonArray(arr));
        }
        if (ed := _.edit) {
            try b.put("edit", try ed.toJson(allocator));
        }
        if (cmd := _.command) {
            try b.put("command", try cmd.toJson(allocator));
        }
        try b.putOptBool("isPreferred", _.is_preferred);
        if (dis := _.disabled) {
            try b.put("disabled", try dis.toJson(allocator));
        }
        try b.putOptJson("data", _.data);
        return b.build();
    }
}

/// Element of `CodeActionResponse`: either a `Command` or a `CodeAction`.
pub union(enum) CodeActionOrCommand {
    Command: Command,
    CodeAction: CodeAction,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .Command cmd => cmd.toJson(allocator),
            .CodeAction act => act.toJson(allocator),
        };
    }
}

/// Response for `textDocument/codeAction`.
pub type CodeActionResponse = []const CodeActionOrCommand;
