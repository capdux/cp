// LSP Workspace Folders types (`lsp-types::workspace_folders`)

const std = @import("std");
import { JsonValue } from "cap:json";
import { Uri } from "./uri.cp";
import { OneOf } from "./position.cp";
import { JsonObjectBuilder, jsonArray, getRequiredStr } from "./json_helpers.cp";

/// Workspace folders server capabilities.
pub struct WorkspaceFoldersServerCapabilities {
    supported: bool? = null,
    change_notifications: OneOf(bool, []const u8)? = null,
}

/// A workspace folder entry.
pub struct WorkspaceFolder {
    uri: Uri = .{},
    name: []const u8 = "",

    pub fn eql(other: WorkspaceFolder): bool {
        return _.uri.eql(other.uri) && std.mem.eql(u8, _.name, other.name);
    }

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("uri", _.uri.toJson());
        try b.putStr("name", _.name);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): WorkspaceFolder! {
        const uv = val.get("uri") ?? return error.MissingField;
        return WorkspaceFolder{
            uri: try Uri.fromJson(uv),
            name: try getRequiredStr(val, "name"),
        };
    }
}

/// The workspace folder change event.
pub struct WorkspaceFoldersChangeEvent {
    added: []const WorkspaceFolder = &.{},
    removed: []const WorkspaceFolder = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        let add_arr = try unsafe { allocator.alloc(JsonValue, _.added.len) };
        let i: usize = 0;
        while (i < _.added.len) {
            add_arr[i] = try _.added[i].toJson(allocator);
            i += 1;
        }
        try b.put("added", jsonArray(add_arr));

        let rem_arr = try unsafe { allocator.alloc(JsonValue, _.removed.len) };
        let j: usize = 0;
        while (j < _.removed.len) {
            rem_arr[j] = try _.removed[j].toJson(allocator);
            j += 1;
        }
        try b.put("removed", jsonArray(rem_arr));
        return b.build();
    }
}

/// Parameters for `workspace/didChangeWorkspaceFolders`.
pub struct DidChangeWorkspaceFoldersParams {
    event: WorkspaceFoldersChangeEvent = .{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("event", try _.event.toJson(allocator));
        return b.build();
    }
}
