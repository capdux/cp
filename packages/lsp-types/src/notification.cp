// LSP Notification Method Registry, Descriptors & Envelopes (`lsp-types::notification`)

const std = @import("std");
import { JsonValue } from "cap:json";
import { JsonRpcNotification } from "./json_helpers.cp";
import { MessageDirection } from "./request.cp";

/// Complete enumeration of all 26 LSP 3.17 notification methods.
pub enum NotificationKind {
    Cancel,
    SetTrace,
    LogTrace,
    Initialized,
    Exit,
    ShowMessage,
    LogMessage,
    TelemetryEvent,
    DidChangeConfiguration,
    DidOpenTextDocument,
    DidChangeTextDocument,
    WillSaveTextDocument,
    DidCloseTextDocument,
    DidSaveTextDocument,
    DidOpenNotebookDocument,
    DidChangeNotebookDocument,
    DidSaveNotebookDocument,
    DidCloseNotebookDocument,
    DidChangeWatchedFiles,
    DidChangeWorkspaceFolders,
    PublishDiagnostics,
    Progress,
    WorkDoneProgressCancel,
    DidCreateFiles,
    DidRenameFiles,
    DidDeleteFiles,

    pub fn method(): []const u8 {
        return switch (_) {
            .Cancel => NOTIF_CANCEL,
            .SetTrace => NOTIF_SET_TRACE,
            .LogTrace => NOTIF_LOG_TRACE,
            .Initialized => NOTIF_INITIALIZED,
            .Exit => NOTIF_EXIT,
            .ShowMessage => NOTIF_SHOW_MESSAGE,
            .LogMessage => NOTIF_LOG_MESSAGE,
            .TelemetryEvent => NOTIF_TELEMETRY_EVENT,
            .DidChangeConfiguration => NOTIF_DID_CHANGE_CONFIGURATION,
            .DidOpenTextDocument => NOTIF_DID_OPEN_TEXT_DOCUMENT,
            .DidChangeTextDocument => NOTIF_DID_CHANGE_TEXT_DOCUMENT,
            .WillSaveTextDocument => NOTIF_WILL_SAVE_TEXT_DOCUMENT,
            .DidCloseTextDocument => NOTIF_DID_CLOSE_TEXT_DOCUMENT,
            .DidSaveTextDocument => NOTIF_DID_SAVE_TEXT_DOCUMENT,
            .DidOpenNotebookDocument => NOTIF_DID_OPEN_NOTEBOOK_DOCUMENT,
            .DidChangeNotebookDocument => NOTIF_DID_CHANGE_NOTEBOOK_DOCUMENT,
            .DidSaveNotebookDocument => NOTIF_DID_SAVE_NOTEBOOK_DOCUMENT,
            .DidCloseNotebookDocument => NOTIF_DID_CLOSE_NOTEBOOK_DOCUMENT,
            .DidChangeWatchedFiles => NOTIF_DID_CHANGE_WATCHED_FILES,
            .DidChangeWorkspaceFolders => NOTIF_DID_CHANGE_WORKSPACE_FOLDERS,
            .PublishDiagnostics => NOTIF_PUBLISH_DIAGNOSTICS,
            .Progress => NOTIF_PROGRESS,
            .WorkDoneProgressCancel => NOTIF_WORK_DONE_PROGRESS_CANCEL,
            .DidCreateFiles => NOTIF_DID_CREATE_FILES,
            .DidRenameFiles => NOTIF_DID_RENAME_FILES,
            .DidDeleteFiles => NOTIF_DID_DELETE_FILES,
        };
    }

    pub fn direction(): MessageDirection {
        return switch (_) {
            .Cancel, .Progress => .Bidirectional,
            .LogTrace, .ShowMessage, .LogMessage, .TelemetryEvent, .PublishDiagnostics => .ServerToClient,
            else => .ClientToServer,
        };
    }

    pub fn buildNotification(params: JsonValue?): JsonRpcNotification {
        return JsonRpcNotification{
            jsonrpc: "2.0",
            method: _.method(),
            params: params,
        };
    }
}

/// Notification method string constants matching `lsp_types::notification::*::METHOD`.
pub const NOTIF_CANCEL: []const u8 = "$/cancelRequest";
pub const NOTIF_SET_TRACE: []const u8 = "$/setTrace";
pub const NOTIF_LOG_TRACE: []const u8 = "$/logTrace";
pub const NOTIF_INITIALIZED: []const u8 = "initialized";
pub const NOTIF_EXIT: []const u8 = "exit";
pub const NOTIF_SHOW_MESSAGE: []const u8 = "window/showMessage";
pub const NOTIF_LOG_MESSAGE: []const u8 = "window/logMessage";
pub const NOTIF_TELEMETRY_EVENT: []const u8 = "telemetry/event";
pub const NOTIF_DID_CHANGE_CONFIGURATION: []const u8 = "workspace/didChangeConfiguration";
pub const NOTIF_DID_OPEN_TEXT_DOCUMENT: []const u8 = "textDocument/didOpen";
pub const NOTIF_DID_CHANGE_TEXT_DOCUMENT: []const u8 = "textDocument/didChange";
pub const NOTIF_WILL_SAVE_TEXT_DOCUMENT: []const u8 = "textDocument/willSave";
pub const NOTIF_DID_CLOSE_TEXT_DOCUMENT: []const u8 = "textDocument/didClose";
pub const NOTIF_DID_SAVE_TEXT_DOCUMENT: []const u8 = "textDocument/didSave";
pub const NOTIF_DID_OPEN_NOTEBOOK_DOCUMENT: []const u8 = "notebookDocument/didOpen";
pub const NOTIF_DID_CHANGE_NOTEBOOK_DOCUMENT: []const u8 = "notebookDocument/didChange";
pub const NOTIF_DID_SAVE_NOTEBOOK_DOCUMENT: []const u8 = "notebookDocument/didSave";
pub const NOTIF_DID_CLOSE_NOTEBOOK_DOCUMENT: []const u8 = "notebookDocument/didClose";
pub const NOTIF_DID_CHANGE_WATCHED_FILES: []const u8 = "workspace/didChangeWatchedFiles";
pub const NOTIF_DID_CHANGE_WORKSPACE_FOLDERS: []const u8 = "workspace/didChangeWorkspaceFolders";
pub const NOTIF_PUBLISH_DIAGNOSTICS: []const u8 = "textDocument/publishDiagnostics";
pub const NOTIF_PROGRESS: []const u8 = "$/progress";
pub const NOTIF_WORK_DONE_PROGRESS_CANCEL: []const u8 = "window/workDoneProgress/cancel";
pub const NOTIF_DID_CREATE_FILES: []const u8 = "workspace/didCreateFiles";
pub const NOTIF_DID_RENAME_FILES: []const u8 = "workspace/didRenameFiles";
pub const NOTIF_DID_DELETE_FILES: []const u8 = "workspace/didDeleteFiles";

/// Metadata descriptor for an LSP notification method.
pub struct NotificationSpec {
    kind: NotificationKind,
    method: []const u8,
    direction: MessageDirection,
}

/// All 26 standard LSP notification descriptors.
pub const ALL_NOTIFICATIONS: [26]NotificationSpec = .{
    .{ kind: .Cancel, method: NOTIF_CANCEL, direction: .Bidirectional },
    .{ kind: .SetTrace, method: NOTIF_SET_TRACE, direction: .ClientToServer },
    .{ kind: .LogTrace, method: NOTIF_LOG_TRACE, direction: .ServerToClient },
    .{ kind: .Initialized, method: NOTIF_INITIALIZED, direction: .ClientToServer },
    .{ kind: .Exit, method: NOTIF_EXIT, direction: .ClientToServer },
    .{ kind: .ShowMessage, method: NOTIF_SHOW_MESSAGE, direction: .ServerToClient },
    .{ kind: .LogMessage, method: NOTIF_LOG_MESSAGE, direction: .ServerToClient },
    .{ kind: .TelemetryEvent, method: NOTIF_TELEMETRY_EVENT, direction: .ServerToClient },
    .{ kind: .DidChangeConfiguration, method: NOTIF_DID_CHANGE_CONFIGURATION, direction: .ClientToServer },
    .{ kind: .DidOpenTextDocument, method: NOTIF_DID_OPEN_TEXT_DOCUMENT, direction: .ClientToServer },
    .{ kind: .DidChangeTextDocument, method: NOTIF_DID_CHANGE_TEXT_DOCUMENT, direction: .ClientToServer },
    .{ kind: .WillSaveTextDocument, method: NOTIF_WILL_SAVE_TEXT_DOCUMENT, direction: .ClientToServer },
    .{ kind: .DidCloseTextDocument, method: NOTIF_DID_CLOSE_TEXT_DOCUMENT, direction: .ClientToServer },
    .{ kind: .DidSaveTextDocument, method: NOTIF_DID_SAVE_TEXT_DOCUMENT, direction: .ClientToServer },
    .{ kind: .DidOpenNotebookDocument, method: NOTIF_DID_OPEN_NOTEBOOK_DOCUMENT, direction: .ClientToServer },
    .{ kind: .DidChangeNotebookDocument, method: NOTIF_DID_CHANGE_NOTEBOOK_DOCUMENT, direction: .ClientToServer },
    .{ kind: .DidSaveNotebookDocument, method: NOTIF_DID_SAVE_NOTEBOOK_DOCUMENT, direction: .ClientToServer },
    .{ kind: .DidCloseNotebookDocument, method: NOTIF_DID_CLOSE_NOTEBOOK_DOCUMENT, direction: .ClientToServer },
    .{ kind: .DidChangeWatchedFiles, method: NOTIF_DID_CHANGE_WATCHED_FILES, direction: .ClientToServer },
    .{ kind: .DidChangeWorkspaceFolders, method: NOTIF_DID_CHANGE_WORKSPACE_FOLDERS, direction: .ClientToServer },
    .{ kind: .PublishDiagnostics, method: NOTIF_PUBLISH_DIAGNOSTICS, direction: .ServerToClient },
    .{ kind: .Progress, method: NOTIF_PROGRESS, direction: .Bidirectional },
    .{ kind: .WorkDoneProgressCancel, method: NOTIF_WORK_DONE_PROGRESS_CANCEL, direction: .ClientToServer },
    .{ kind: .DidCreateFiles, method: NOTIF_DID_CREATE_FILES, direction: .ClientToServer },
    .{ kind: .DidRenameFiles, method: NOTIF_DID_RENAME_FILES, direction: .ClientToServer },
    .{ kind: .DidDeleteFiles, method: NOTIF_DID_DELETE_FILES, direction: .ClientToServer },
};

/// Looks up a standard LSP notification descriptor by its JSON-RPC method string.
pub fn lookupNotification(method: []const u8): NotificationSpec? {
    for (spec of ALL_NOTIFICATIONS) {
        if (std.mem.eql(u8, spec.method, method)) return spec;
    }
    return null;
}
