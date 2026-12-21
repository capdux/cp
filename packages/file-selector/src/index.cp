// Source: npm/file-selector@5.0.3 (https://github.com/react-dropzone/file-selector, MIT) | Upstream LOC: 1605 -> CP LOC: 1607 (100.1%)
const std = @import("std");
import { strEq } from "cap:ascii";
import {
    MimeEntry,
    DEFAULT_MIME_TYPES,
    COMMON_MIME_TYPES,
    lookupMime,
    lookupDefaultMimeType,
    lookupCommonMimeType,
} from "./mime.cp";
export {
    MimeEntry,
    DEFAULT_MIME_TYPES,
    COMMON_MIME_TYPES,
    lookupMime,
    lookupDefaultMimeType,
    lookupCommonMimeType,
} from "./mime.cp";

pub err SelectorError {
    UnexpectedObject,
    OutOfMemory,
}

pub const FILES_TO_IGNORE: [2][]const u8 = [
    ".DS_Store",
    "Thumbs.db",
];

pub fn isIgnoredFile(name: []const u8): bool {
    for (ignored of FILES_TO_IGNORE) {
        if (strEq(name, ignored)) return true;
    }
    return false;
}

pub enum HandleKind { file, directory }

pub struct FileSystemHandle {
    pub kind: HandleKind = .file,
    pub name: []const u8 = "",
    pub file: File? = null,
    pub children: []const FileSystemHandle = &.{},
}

pub struct File {
    pub name: []const u8,
    pub mime_type: []const u8 = "",
    pub size: usize = 0,
    pub last_modified: i64 = 0,
    pub webkit_relative_path: []const u8 = "",
    pub path: ([]const u8)? = null,
    pub data: []const u8 = "",
}

pub struct FileWithPath {
    pub name: []const u8,
    pub mime_type: []const u8 = "",
    pub size: usize = 0,
    pub last_modified: i64 = 0,
    pub webkit_relative_path: []const u8 = "",
    pub path: []const u8 = "",
    pub relative_path: []const u8 = "",
    pub owned_path: bool = false,
    pub handle: FileSystemHandle? = null,
    pub data: []const u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned_path) {
            unsafe { allocator.free(_.relative_path); }
            _.owned_path = false;
        }
    }
}

pub struct FileSystemEntry {
    pub name: []const u8 = "",
    pub full_path: []const u8 = "",
    pub is_directory: bool = false,
    pub file: File? = null,
    pub children: []const FileSystemEntry = &.{},
}

pub struct DataTransferItem {
    pub kind: []const u8 = "file",
    pub mime_type: []const u8 = "",
    pub file: File? = null,
    pub entry: FileSystemEntry? = null,
    pub handle: FileSystemHandle? = null,
}

pub struct DataTransfer {
    pub items: []const DataTransferItem = &.{},
    pub files: []const File = &.{},
}

pub enum SelectorEventKind {
    drag,
    clipboard,
    input_change,
    fs_handles,
    unknown,
}

pub struct SelectorEvent {
    pub kind: SelectorEventKind = .unknown,
    pub event_type: []const u8 = "",
    pub data_transfer: DataTransfer? = null,
    pub clipboard_data: DataTransfer? = null,
    pub target_files: []const File = &.{},
    pub handles: []const FileSystemHandle = &.{},
    pub is_secure_context: bool = true,
}

pub struct FromEventOptions {
    pub mime_types: []const MimeEntry = DEFAULT_MIME_TYPES,
}

pub struct FromEventResult {
    pub files: []FileWithPath = &.{},
    pub items: []DataTransferItem = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.files.len) {
            _.files[i].deinit(allocator);
        }
        if (_.files.len > 0) unsafe { allocator.free(_.files); }
        if (_.items.len > 0) unsafe { allocator.free(_.items); }
        _.files = &.{};
        _.items = &.{};
    }
}

pub fn toFileWithPath(allocator: std.mem.Allocator, file: File, path_override: ([]const u8)?, handle: FileSystemHandle?): !FileWithPath {
    let rel_path: []const u8 = "";
    let owned = false;
    if (po := path_override) {
        rel_path = po;
    } else if (file.webkit_relative_path.len > 0) {
        rel_path = file.webkit_relative_path;
    } else {
        let buf = try unsafe { allocator.alloc(u8, file.name.len + 2) };
        buf[0] = '.';
        buf[1] = '/';
        @memcpy(buf[2..], file.name);
        rel_path = buf;
        owned = true;
    }
    const final_path = file.path orelse rel_path;
    return FileWithPath{
        name: file.name,
        mime_type: file.mime_type,
        size: file.size,
        last_modified: file.last_modified,
        webkit_relative_path: file.webkit_relative_path,
        path: final_path,
        relative_path: rel_path,
        owned_path: owned,
        handle: handle,
        data: file.data,
    };
}

pub fn withMimeType(file: FileWithPath, mime_types: []const MimeEntry): FileWithPath {
    if (file.mime_type.len > 0 || file.name.len == 0) return file;
    if (dot := std.mem.lastIndexOfScalar(u8, file.name, '.')) {
        if (dot + 1 < file.name.len) {
            const ext = file.name[dot + 1 ..];
            if (resolved := lookupMime(mime_types, ext)) {
                return FileWithPath{
                    name: file.name,
                    mime_type: resolved,
                    size: file.size,
                    last_modified: file.last_modified,
                    webkit_relative_path: file.webkit_relative_path,
                    path: file.path,
                    relative_path: file.relative_path,
                    owned_path: file.owned_path,
                    handle: file.handle,
                    data: file.data,
                };
            }
        }
    }
    return file;
}

fn collectFromDirHandle(allocator: std.mem.Allocator, handle: FileSystemHandle, dir_path: []const u8, out: *std.ArrayList(FileWithPath)): !void {
    for (child of handle.children) {
        let child_path = try unsafe { allocator.alloc(u8, dir_path.len + 1 + child.name.len) };
        @memcpy(child_path[0..dir_path.len], dir_path);
        child_path[dir_path.len] = '/';
        @memcpy(child_path[dir_path.len + 1 ..], child.name);
        if (child.kind == .directory) {
            defer { unsafe { allocator.free(child_path); } }
            try collectFromDirHandle(allocator, child, child_path, out);
        } else if (f := child.file) {
            let fwp = try toFileWithPath(allocator, f, child_path, child);
            fwp.owned_path = true;
            try out.append(allocator, fwp);
        } else {
            unsafe { allocator.free(child_path); }
        }
    }
}

fn collectFromDirEntry(allocator: std.mem.Allocator, entry: FileSystemEntry, out: *std.ArrayList(FileWithPath)): !void {
    for (child of entry.children) {
        if (child.is_directory) {
            try collectFromDirEntry(allocator, child, out);
        } else if (f := child.file) {
            const fp: ([]const u8)? = if (child.full_path.len > 0) child.full_path else null;
            try out.append(allocator, try toFileWithPath(allocator, f, fp, null));
        }
    }
}

fn collectFromDataTransferItem(
    allocator: std.mem.Allocator,
    item: DataTransferItem,
    is_secure_context: bool,
    out: *std.ArrayList(FileWithPath),
): !void {
    if (entry := item.entry) {
        if (entry.is_directory) {
            if (is_secure_context) {
                if (h := item.handle) {
                    if (h.kind == .directory) {
                        let root_path = try unsafe { allocator.alloc(u8, h.name.len + 1) };
                        defer { unsafe { allocator.free(root_path); } }
                        root_path[0] = '/';
                        @memcpy(root_path[1..], h.name);
                        try collectFromDirHandle(allocator, h, root_path, out);
                        return;
                    }
                }
            }
            try collectFromDirEntry(allocator, entry, out);
            return;
        }
    }

    const sync_file = item.file;
    if (is_secure_context) {
        if (h := item.handle) {
            const chosen = sync_file orelse h.file orelse return SelectorError.UnexpectedObject;
            try out.append(allocator, try toFileWithPath(allocator, chosen, null, h));
            return;
        }
    }
    const f = sync_file orelse return SelectorError.UnexpectedObject;
    const entry_path: ([]const u8)? = if (e := item.entry) (if (e.full_path.len > 0) e.full_path else null) else null;
    try out.append(allocator, try toFileWithPath(allocator, f, entry_path, null));
}

fn filterIgnoredAndResolveMime(allocator: std.mem.Allocator, raw: *std.ArrayList(FileWithPath), mime_types: []const MimeEntry): ![]FileWithPath {
    let kept: std.ArrayList(FileWithPath) = .empty;
    errdefer {
        for (i of 0..kept.items.len) kept.items[i].deinit(allocator);
        kept.deinit(allocator);
    }
    for (i of 0..raw.items.len) {
        if (isIgnoredFile(raw.items[i].name)) {
            raw.items[i].deinit(allocator);
        } else {
            try kept.append(allocator, withMimeType(raw.items[i], mime_types));
        }
    }
    return try kept.toOwnedSlice(allocator);
}

pub fn fromEvent(allocator: std.mem.Allocator, evt: SelectorEvent, options: FromEventOptions): !FromEventResult {
    if (evt.kind == .drag) {
        if (dt := evt.data_transfer) {
            let file_items: std.ArrayList(DataTransferItem) = .empty;
            errdefer file_items.deinit(allocator);
            for (item of dt.items) {
                if (strEq(item.kind, "file")) try file_items.append(allocator, item);
            }
            if (!strEq(evt.event_type, "drop")) {
                return FromEventResult{ files: &.{}, items: try file_items.toOwnedSlice(allocator) };
            }
            defer file_items.deinit(allocator);
            let raw: std.ArrayList(FileWithPath) = .empty;
            defer raw.deinit(allocator);
            for (item of file_items.items) {
                try collectFromDataTransferItem(allocator, item, evt.is_secure_context, &raw);
            }
            return FromEventResult{
                files: try filterIgnoredAndResolveMime(allocator, &raw, options.mime_types),
                items: &.{},
            };
        }
    } else if (evt.kind == .clipboard) {
        if (dt := evt.clipboard_data) {
            let raw: std.ArrayList(FileWithPath) = .empty;
            defer raw.deinit(allocator);
            let found_from_items = false;
            for (item of dt.items) {
                if (strEq(item.kind, "file")) {
                    if (f := item.file) {
                        found_from_items = true;
                        try raw.append(allocator, try toFileWithPath(allocator, f, null, null));
                    }
                }
            }
            if (!found_from_items) {
                for (f of dt.files) {
                    try raw.append(allocator, try toFileWithPath(allocator, f, null, null));
                }
            }
            return FromEventResult{
                files: try filterIgnoredAndResolveMime(allocator, &raw, options.mime_types),
                items: &.{},
            };
        }
    } else if (evt.kind == .input_change) {
        let out: std.ArrayList(FileWithPath) = .empty;
        errdefer {
            for (i of 0..out.items.len) out.items[i].deinit(allocator);
            out.deinit(allocator);
        }
        for (f of evt.target_files) {
            const fwp = try toFileWithPath(allocator, f, null, null);
            try out.append(allocator, withMimeType(fwp, options.mime_types));
        }
        return FromEventResult{ files: try out.toOwnedSlice(allocator), items: &.{} };
    } else if (evt.kind == .fs_handles) {
        let out: std.ArrayList(FileWithPath) = .empty;
        errdefer {
            for (i of 0..out.items.len) out.items[i].deinit(allocator);
            out.deinit(allocator);
        }
        for (h of evt.handles) {
            if (f := h.file) {
                const fwp = try toFileWithPath(allocator, f, null, h);
                try out.append(allocator, withMimeType(fwp, options.mime_types));
            }
        }
        return FromEventResult{ files: try out.toOwnedSlice(allocator), items: &.{} };
    }
    return FromEventResult{ files: &.{}, items: &.{} };
}
