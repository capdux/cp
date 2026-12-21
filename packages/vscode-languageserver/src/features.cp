// Language Server Features, Remote Facades, Bulk Registration & Node Files Utilities
// Ported from vscode-languageserver@11.0.2 (lib/common/configuration.js, workspaceFolder.js,
// callHierarchy.js, typeHierarchy.js, foldingRange.js, inlayHint.js, inlineValue.js,
// inlineCompletion.js, linkedEditingRange.js, moniker.js, diagnostic.js, fileOperations.js,
// showDocument.js, textDocumentContent.js, node/files.js)

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase } from "cap:ascii";
import {
    MessageType,
    TraceValue,
    Registration,
    Unregistration,
    ShowMessageParams,
    LogMessageParams,
    ShowMessageNotification,
    LogMessageNotification,
    TelemetryEventNotification,
    LogTraceNotification,
    ShowDocumentRequest,
    ConfigurationRequest,
    ConfigurationItem,
    WorkspaceFoldersRequest,
    ApplyWorkspaceEditRequest,
    RegistrationRequest,
    UnregistrationRequest,
    CodeLensRefreshRequest,
    SemanticTokensRefreshRequest,
    InlineValueRefreshRequest,
    InlayHintRefreshRequest,
    DiagnosticRefreshRequest,
    FoldingRangeRefreshRequest,
    TextDocumentContentRefreshRequest,
    encodeLspNotification,
    encodeLspRequest,
    writeJsonEscaped,
    listWriter,
} from "../../vscode-languageserver-protocol/src/index.cp";

// ============================================================================
// Outgoing Message Sink (Shared Queue for Remote Facades & Connection)
// ============================================================================

pub struct OutgoingMessage {
    method: []u8;
    frame: []u8;
    is_request: bool;
    request_id: i64? = null;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.method); }
        unsafe { _.allocator.free(_.frame); }
    }
}

pub struct MessageQueue {
    allocator: std.mem.Allocator;
    next_id: i64 = 1;
    messages: std.ArrayList(OutgoingMessage);

    pub static fn init(allocator: std.mem.Allocator): MessageQueue {
        return MessageQueue{
            .allocator = allocator,
            .messages = std.ArrayList(OutgoingMessage).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.messages.items.len) : (i += 1) {
            _.messages.items[i].deinit();
        }
        _.messages.deinit(_.allocator);
    }

    pub fn sendNotification(*_, method: []const u8, params_json: ([]const u8)?): void! {
        const frame = try encodeLspNotification(_.allocator, method, params_json);
        errdefer { unsafe { _.allocator.free(frame); } }
        const m_copy = try unsafe { _.allocator.dupe(u8, method) };
        errdefer { unsafe { _.allocator.free(m_copy); } }
        try _.messages.append(_.allocator, OutgoingMessage{
            .method = m_copy,
            .frame = frame,
            .is_request = false,
            .request_id = null,
            .allocator = _.allocator,
        });
    }

    pub fn sendRequest(*_, method: []const u8, params_json: ([]const u8)?): i64! {
        const id = _.next_id;
        _.next_id += 1;
        const frame = try encodeLspRequest(_.allocator, id, method, params_json);
        errdefer { unsafe { _.allocator.free(frame); } }
        const m_copy = try unsafe { _.allocator.dupe(u8, method) };
        errdefer { unsafe { _.allocator.free(m_copy); } }
        try _.messages.append(_.allocator, OutgoingMessage{
            .method = m_copy,
            .frame = frame,
            .is_request = true,
            .request_id = id,
            .allocator = _.allocator,
        });
        return id;
    }

    pub fn count(): usize {
        return _.messages.items.len;
    }

    pub fn last(*_): (*const OutgoingMessage)? {
        if (_.messages.items.len == 0) { return null; }
        return &_.messages.items[_.messages.items.len - 1];
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.messages.items.len) : (i += 1) {
            _.messages.items[i].deinit();
        }
        _.messages.clearRetainingCapacity();
    }
}

// ============================================================================
// ErrorMessageTracker (Deduplicated Error Reporting)
// ============================================================================

pub struct TrackedError {
    message: []u8;
    count: u32;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.message); }
    }
}

pub struct ErrorMessageTracker {
    allocator: std.mem.Allocator;
    entries: std.ArrayList(TrackedError);

    pub static fn init(allocator: std.mem.Allocator): ErrorMessageTracker {
        return ErrorMessageTracker{
            .allocator = allocator,
            .entries = std.ArrayList(TrackedError).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit();
        }
        _.entries.deinit(_.allocator);
    }

    pub fn add(*_, message: []const u8): void! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].message, message)) {
                _.entries.items[i].count += 1;
                return;
            }
        }
        const dup = try unsafe { _.allocator.dupe(u8, message) };
        try _.entries.append(_.allocator, TrackedError{
            .message = dup,
            .count = 1,
            .allocator = _.allocator,
        });
    }

    pub fn uniqueCount(): usize {
        return _.entries.items.len;
    }

    pub fn occurrenceCount(message: []const u8): u32 {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].message, message)) {
                return _.entries.items[i].count;
            }
        }
        return 0;
    }

    pub fn sendErrors(*_, queue: *MessageQueue): void! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const p = ShowMessageParams{
                .type = MessageType.Error,
                .message = _.entries.items[i].message,
            };
            let buf = std.ArrayList(u8).empty;
            defer buf.deinit(_.allocator);
            try p.writeJson(listWriter(&buf, _.allocator));
            try queue.sendNotification(ShowMessageNotification.method, buf.items);
        }
    }
}

// ============================================================================
// BulkRegistration & BulkUnregistration
// ============================================================================

pub struct BulkRegistrationEntry {
    id: []u8;
    method: []u8;
    options_json: ([]u8)? = null;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.id); }
        unsafe { _.allocator.free(_.method); }
        if (o := _.options_json) {
            unsafe { _.allocator.free(o); }
        }
    }
}

pub struct BulkRegistration {
    allocator: std.mem.Allocator;
    entries: std.ArrayList(BulkRegistrationEntry);
    seq: u64 = 0;

    pub static fn create(allocator: std.mem.Allocator): BulkRegistration {
        return BulkRegistration{
            .allocator = allocator,
            .entries = std.ArrayList(BulkRegistrationEntry).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit();
        }
        _.entries.deinit(_.allocator);
    }

    pub fn add(*_, method: []const u8, options_json: ([]const u8)?): ([]const u8)! {
        _.seq += 1;
        const id = try std.fmt.allocPrint(_.allocator, "reg-{d}", .{_.seq});
        errdefer { unsafe { _.allocator.free(id); } }
        const m_copy = try unsafe { _.allocator.dupe(u8, method) };
        errdefer { unsafe { _.allocator.free(m_copy); } }
        let opt_copy: ([]u8)? = null;
        if (o := options_json) {
            opt_copy = try unsafe { _.allocator.dupe(u8, o) };
        }
        try _.entries.append(_.allocator, BulkRegistrationEntry{
            .id = id,
            .method = m_copy,
            .options_json = opt_copy,
            .allocator = _.allocator,
        });
        return _.entries.items[_.entries.items.len - 1].id;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn toRegisterParamsJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        let w = listWriter(&buf, alloc);
        try w.writeAll("{\"registrations\":[");
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (i > 0) { try w.writeByte(','); }
            const e = _.entries.items[i];
            try w.writeAll("{\"id\":\"");
            try writeJsonEscaped(w, e.id);
            try w.writeAll("\",\"method\":\"");
            try writeJsonEscaped(w, e.method);
            try w.writeByte('"');
            if (o := e.options_json) {
                try w.writeAll(",\"registerOptions\":");
                try w.writeAll(o);
            }
            try w.writeByte('}');
        }
        try w.writeAll("]}");
        return try buf.toOwnedSlice(alloc);
    }

    pub fn toUnregisterParamsJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        let w = listWriter(&buf, alloc);
        try w.writeAll("{\"unregisterations\":[");
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (i > 0) { try w.writeByte(','); }
            const e = _.entries.items[i];
            try w.writeAll("{\"id\":\"");
            try writeJsonEscaped(w, e.id);
            try w.writeAll("\",\"method\":\"");
            try writeJsonEscaped(w, e.method);
            try w.writeAll("\"}");
        }
        try w.writeAll("]}");
        return try buf.toOwnedSlice(alloc);
    }
}

// ============================================================================
// Remote Console, Window, Telemetry, Tracer, Client & Workspace Facades
// ============================================================================

pub struct RemoteConsole {
    allocator: std.mem.Allocator;
    queue: *MessageQueue;

    pub static fn init(allocator: std.mem.Allocator, queue: *MessageQueue): RemoteConsole {
        return RemoteConsole{ .allocator = allocator, .queue = queue };
    }

    fn send(*_, msg_type: u8, message: []const u8): void! {
        const params = LogMessageParams{ .type = msg_type, .message = message };
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(_.allocator);
        try params.writeJson(listWriter(&buf, _.allocator));
        try _.queue.sendNotification(LogMessageNotification.method, buf.items);
    }

    pub fn errLog(*_, message: []const u8): void! { try _.send(MessageType.Error, message); }
    pub fn warn(*_, message: []const u8): void! { try _.send(MessageType.Warning, message); }
    pub fn info(*_, message: []const u8): void! { try _.send(MessageType.Info, message); }
    pub fn log(*_, message: []const u8): void! { try _.send(MessageType.Log, message); }
    pub fn debug(*_, message: []const u8): void! { try _.send(MessageType.Debug, message); }
}

pub struct RemoteWindow {
    allocator: std.mem.Allocator;
    queue: *MessageQueue;

    pub static fn init(allocator: std.mem.Allocator, queue: *MessageQueue): RemoteWindow {
        return RemoteWindow{ .allocator = allocator, .queue = queue };
    }

    fn sendShow(*_, msg_type: u8, message: []const u8): void! {
        const params = ShowMessageParams{ .type = msg_type, .message = message };
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(_.allocator);
        try params.writeJson(listWriter(&buf, _.allocator));
        try _.queue.sendNotification(ShowMessageNotification.method, buf.items);
    }

    pub fn showErrorMessage(*_, message: []const u8): void! { try _.sendShow(MessageType.Error, message); }
    pub fn showWarningMessage(*_, message: []const u8): void! { try _.sendShow(MessageType.Warning, message); }
    pub fn showInformationMessage(*_, message: []const u8): void! { try _.sendShow(MessageType.Info, message); }

    pub fn showDocument(*_, uri: []const u8, external: bool, take_focus: bool): i64! {
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(_.allocator);
        let w = listWriter(&buf, _.allocator);
        try w.writeAll("{\"uri\":\"");
        try writeJsonEscaped(w, uri);
        try w.writeAll("\",\"external\":");
        try w.writeAll(if (external) "true" else "false");
        try w.writeAll(",\"takeFocus\":");
        try w.writeAll(if (take_focus) "true" else "false");
        try w.writeByte('}');
        return try _.queue.sendRequest(ShowDocumentRequest.method, buf.items);
    }
}

pub struct RemoteTelemetry {
    queue: *MessageQueue;

    pub static fn init(queue: *MessageQueue): RemoteTelemetry {
        return RemoteTelemetry{ .queue = queue };
    }

    pub fn logEvent(*_, payload_json: []const u8): void! {
        try _.queue.sendNotification(TelemetryEventNotification.method, payload_json);
    }
}

pub struct RemoteTracer {
    allocator: std.mem.Allocator;
    queue: *MessageQueue;
    trace_level: []const u8 = TraceValue.Off;

    pub static fn init(allocator: std.mem.Allocator, queue: *MessageQueue): RemoteTracer {
        return RemoteTracer{ .allocator = allocator, .queue = queue };
    }

    pub fn setTrace(*_, value: []const u8) {
        _.trace_level = value;
    }

    pub fn log(*_, message: []const u8, verbose: ([]const u8)?): void! {
        if (std.mem.eql(u8, _.trace_level, TraceValue.Off)) { return; }
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(_.allocator);
        let w = listWriter(&buf, _.allocator);
        try w.writeAll("{\"message\":\"");
        try writeJsonEscaped(w, message);
        try w.writeByte('"');
        if (std.mem.eql(u8, _.trace_level, TraceValue.Verbose)) {
            if (v := verbose) {
                try w.writeAll(",\"verbose\":\"");
                try writeJsonEscaped(w, v);
                try w.writeByte('"');
            }
        }
        try w.writeByte('}');
        try _.queue.sendNotification(LogTraceNotification.method, buf.items);
    }
}

pub struct RemoteClient {
    allocator: std.mem.Allocator;
    queue: *MessageQueue;

    pub static fn init(allocator: std.mem.Allocator, queue: *MessageQueue): RemoteClient {
        return RemoteClient{ .allocator = allocator, .queue = queue };
    }

    pub fn register(*_, bulk: *const BulkRegistration): i64! {
        const json = try bulk.toRegisterParamsJson(_.allocator);
        defer { unsafe { _.allocator.free(json); } }
        return try _.queue.sendRequest(RegistrationRequest.method, json);
    }

    pub fn unregister(*_, bulk: *const BulkRegistration): i64! {
        const json = try bulk.toUnregisterParamsJson(_.allocator);
        defer { unsafe { _.allocator.free(json); } }
        return try _.queue.sendRequest(UnregistrationRequest.method, json);
    }
}

pub struct RemoteWorkspace {
    allocator: std.mem.Allocator;
    queue: *MessageQueue;

    pub static fn init(allocator: std.mem.Allocator, queue: *MessageQueue): RemoteWorkspace {
        return RemoteWorkspace{ .allocator = allocator, .queue = queue };
    }

    pub fn getWorkspaceFolders(*_): i64! {
        return try _.queue.sendRequest(WorkspaceFoldersRequest.method, null);
    }

    pub fn getConfiguration(*_, items: []const ConfigurationItem): i64! {
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(_.allocator);
        let w = listWriter(&buf, _.allocator);
        try w.writeAll("{\"items\":[");
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (i > 0) { try w.writeByte(','); }
            try w.writeByte('{');
            let first = true;
            if (su := items[i].scopeUri) {
                try w.writeAll("\"scopeUri\":\"");
                try writeJsonEscaped(w, su);
                try w.writeByte('"');
                first = false;
            }
            if (sec := items[i].section) {
                if (!first) { try w.writeByte(','); }
                try w.writeAll("\"section\":\"");
                try writeJsonEscaped(w, sec);
                try w.writeByte('"');
            }
            try w.writeByte('}');
        }
        try w.writeAll("]}");
        return try _.queue.sendRequest(ConfigurationRequest.method, buf.items);
    }

    pub fn applyEdit(*_, edit_json: []const u8): i64! {
        return try _.queue.sendRequest(ApplyWorkspaceEditRequest.method, edit_json);
    }

    pub fn refreshCodeLenses(*_): i64! {
        return try _.queue.sendRequest(CodeLensRefreshRequest.method, null);
    }

    pub fn refreshSemanticTokens(*_): i64! {
        return try _.queue.sendRequest(SemanticTokensRefreshRequest.method, null);
    }

    pub fn refreshInlineValues(*_): i64! {
        return try _.queue.sendRequest(InlineValueRefreshRequest.method, null);
    }

    pub fn refreshInlayHints(*_): i64! {
        return try _.queue.sendRequest(InlayHintRefreshRequest.method, null);
    }

    pub fn refreshDiagnostics(*_): i64! {
        return try _.queue.sendRequest(DiagnosticRefreshRequest.method, null);
    }

    pub fn refreshFoldingRanges(*_): i64! {
        return try _.queue.sendRequest(FoldingRangeRefreshRequest.method, null);
    }

    pub fn refreshTextDocumentContent(*_, uri: []const u8): i64! {
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(_.allocator);
        let w = listWriter(&buf, _.allocator);
        try w.writeAll("{\"uri\":\"");
        try writeJsonEscaped(w, uri);
        try w.writeAll("\"}");
        return try _.queue.sendRequest(TextDocumentContentRefreshRequest.method, buf.items);
    }
}

// ============================================================================
// Node Files URI <-> Path Conversion Utilities (ported from lib/node/files.js)
// ============================================================================

pub const Files = struct {
    pub static fn uriToFilePath(alloc: std.mem.Allocator, uri: []const u8): ([]u8)? {
        if (!std.mem.startsWith(u8, uri, "file://")) {
            return null;
        }
        const rest = uri[7..];
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < rest.len) {
            if (rest[i] == '%' and i + 2 < rest.len) {
                const hi = hexVal(rest[i + 1]);
                const lo = hexVal(rest[i + 2]);
                if (hi != null and lo != null) {
                    const byte: u8 = (hi.? << 4) | lo.?;
                    out.appendByte(byte) catch return null;
                    i += 3;
                    continue;
                }
            }
            out.appendByte(rest[i]) catch return null;
            i += 1;
        }
        return out.toOwnedSlice() catch null;
    }

    pub static fn filePathToUri(alloc: std.mem.Allocator, path: []const u8): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("file://");
        if (path.len > 0 and path[0] != '/') {
            try out.appendByte('/');
        }
        const hex = "0123456789ABCDEF";
        let i: usize = 0;
        while (i < path.len) : (i += 1) {
            const c = path[i];
            if (c == ' ' or c == '#' or c == '?' or c == '%') {
                try out.appendByte('%');
                try out.appendByte(hex[(c >> 4) & 0x0f]);
                try out.appendByte(hex[c & 0x0f]);
            } else {
                try out.appendByte(c);
            }
        }
        return try out.toOwnedSlice();
    }

    static fn hexVal(c: u8): u8? {
        if (c >= '0' and c <= '9') { return c - '0'; }
        if (c >= 'a' and c <= 'f') { return c - 'a' + 10; }
        if (c >= 'A' and c <= 'F') { return c - 'A' + 10; }
        return null;
    }
};
