// LSP Workspace Diagnostic Pull types (`lsp-types::workspace_diagnostic`, @since 3.17.0)

const std = @import("std");
import { JsonValue } from "cap:json";
import { Uri } from "./uri.cp";
import { PartialResultParams, WorkDoneProgressParams } from "./position.cp";
import {
    FullDocumentDiagnosticReport,
    UnchangedDocumentDiagnosticReport,
} from "./document_diagnostic.cp";
import { JsonObjectBuilder, jsonNull, getRequiredStr } from "./json_helpers.cp";

/// Workspace client capabilities specific to diagnostic pull requests (@since 3.17.0).
pub struct DiagnosticWorkspaceClientCapabilities {
    refresh_support: bool? = null,
}

/// A previous result ID in a workspace pull request (@since 3.17.0).
pub struct PreviousResultId {
    uri: Uri = .{},
    value: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("uri", _.uri.toJson());
        try b.putStr("value", _.value);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): PreviousResultId! {
        const uv = val.get("uri") ?? return error.MissingField;
        return PreviousResultId{
            uri: try Uri.fromJson(uv),
            value: try getRequiredStr(val, "value"),
        };
    }
}

/// Parameters of `workspace/diagnostic` (@since 3.17.0).
pub struct WorkspaceDiagnosticParams {
    identifier: ([]const u8)? = null,
    previous_result_ids: []const PreviousResultId = &.{},
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
}

/// A full document diagnostic report for a workspace diagnostic result (@since 3.17.0).
pub struct WorkspaceFullDocumentDiagnosticReport {
    uri: Uri = .{},
    version: i64? = null,
    full_document_diagnostic_report: FullDocumentDiagnosticReport = .{},
}

/// An unchanged document diagnostic report for a workspace diagnostic result (@since 3.17.0).
pub struct WorkspaceUnchangedDocumentDiagnosticReport {
    uri: Uri = .{},
    version: i64? = null,
    unchanged_document_diagnostic_report: UnchangedDocumentDiagnosticReport = .{},
}

/// A workspace diagnostic document report (`"full"` | `"unchanged"`, @since 3.17.0).
pub union(enum) WorkspaceDocumentDiagnosticReport {
    Full: WorkspaceFullDocumentDiagnosticReport,
    Unchanged: WorkspaceUnchangedDocumentDiagnosticReport,
}

/// A workspace diagnostic report (@since 3.17.0).
pub struct WorkspaceDiagnosticReport {
    items: []const WorkspaceDocumentDiagnosticReport = &.{},
}

/// A partial result for a workspace diagnostic report (@since 3.17.0).
pub struct WorkspaceDiagnosticReportPartialResult {
    items: []const WorkspaceDocumentDiagnosticReport = &.{},
}

/// Combined result or partial result for `workspace/diagnostic`.
pub union(enum) WorkspaceDiagnosticReportResult {
    Report: WorkspaceDiagnosticReport,
    Partial: WorkspaceDiagnosticReportPartialResult,
}
