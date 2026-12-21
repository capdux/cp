// LSP Workspace File Operations types (`lsp-types::file_operations`)

const std = @import("std");
import { JsonValue } from "cap:json";
import { JsonObjectBuilder, jsonStr, jsonArray, getRequiredStr } from "./json_helpers.cp";

/// Client capabilities for workspace file operations (@since 3.16.0).
pub struct WorkspaceFileOperationsClientCapabilities {
    dynamic_registration: bool? = null,
    did_create: bool? = null,
    will_create: bool? = null,
    did_rename: bool? = null,
    will_rename: bool? = null,
    did_delete: bool? = null,
    will_delete: bool? = null,
}

/// Server capabilities for workspace file operations (@since 3.16.0).
pub struct WorkspaceFileOperationsServerCapabilities {
    did_create: FileOperationRegistrationOptions? = null,
    will_create: FileOperationRegistrationOptions? = null,
    did_rename: FileOperationRegistrationOptions? = null,
    will_rename: FileOperationRegistrationOptions? = null,
    did_delete: FileOperationRegistrationOptions? = null,
    will_delete: FileOperationRegistrationOptions? = null,
}

/// The options to register for file operations (@since 3.16.0).
pub struct FileOperationRegistrationOptions {
    filters: []const FileOperationFilter = &.{},
}

/// A filter to describe in which file operation requests/notifications the server is interested.
pub struct FileOperationFilter {
    scheme: ([]const u8)? = null,
    pattern: FileOperationPattern = .{},
}

/// A pattern kind describing if a glob pattern matches a file or a folder (@since 3.16.0).
pub enum FileOperationPatternKind {
    File,
    Folder,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .File => "file",
            .Folder => "folder",
        };
    }

    pub static fn fromStr(s: []const u8): FileOperationPatternKind! {
        if (std.mem.eql(u8, s, "file")) return .File;
        if (std.mem.eql(u8, s, "folder")) return .Folder;
        return error.InvalidVariant;
    }

    pub fn toJson(): JsonValue {
        return jsonStr(_.asStr());
    }
}

/// Matching options for the file operation pattern (@since 3.16.0).
pub struct FileOperationPatternOptions {
    ignore_case: bool? = null,
}

/// A pattern to describe in which file operation requests/notifications the server is interested.
pub struct FileOperationPattern {
    glob: []const u8 = "",
    matches: FileOperationPatternKind? = null,
    options: FileOperationPatternOptions? = null,
}

/// Represents information on a file/folder create (@since 3.16.0).
pub struct FileCreate {
    uri: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("uri", _.uri);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): FileCreate! {
        return FileCreate{ uri: try getRequiredStr(val, "uri") };
    }
}

/// Parameters for `workspace/willCreateFiles` and `workspace/didCreateFiles` (@since 3.16.0).
pub struct CreateFilesParams {
    files: []const FileCreate = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        let arr = try unsafe { allocator.alloc(JsonValue, _.files.len) };
        let i: usize = 0;
        while (i < _.files.len) {
            arr[i] = try _.files[i].toJson(allocator);
            i += 1;
        }
        try b.put("files", jsonArray(arr));
        return b.build();
    }
}

/// Represents information on a file/folder rename (@since 3.16.0).
pub struct FileRename {
    old_uri: []const u8 = "",
    new_uri: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("oldUri", _.old_uri);
        try b.putStr("newUri", _.new_uri);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): FileRename! {
        return FileRename{
            old_uri: try getRequiredStr(val, "oldUri"),
            new_uri: try getRequiredStr(val, "newUri"),
        };
    }
}

/// Parameters for `workspace/willRenameFiles` and `workspace/didRenameFiles` (@since 3.16.0).
pub struct RenameFilesParams {
    files: []const FileRename = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        let arr = try unsafe { allocator.alloc(JsonValue, _.files.len) };
        let i: usize = 0;
        while (i < _.files.len) {
            arr[i] = try _.files[i].toJson(allocator);
            i += 1;
        }
        try b.put("files", jsonArray(arr));
        return b.build();
    }
}

/// Represents information on a file/folder delete (@since 3.16.0).
pub struct FileDelete {
    uri: []const u8 = "",

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("uri", _.uri);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): FileDelete! {
        return FileDelete{ uri: try getRequiredStr(val, "uri") };
    }
}

/// Parameters for `workspace/willDeleteFiles` and `workspace/didDeleteFiles` (@since 3.16.0).
pub struct DeleteFilesParams {
    files: []const FileDelete = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        let arr = try unsafe { allocator.alloc(JsonValue, _.files.len) };
        let i: usize = 0;
        while (i < _.files.len) {
            arr[i] = try _.files[i].toJson(allocator);
            i += 1;
        }
        try b.put("files", jsonArray(arr));
        return b.build();
    }
}
