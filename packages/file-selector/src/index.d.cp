// Type definitions for CP

import { strEq } from "cap:ascii";
import { MimeEntry, DEFAULT_MIME_TYPES, COMMON_MIME_TYPES, lookupMime, lookupDefaultMimeType, lookupCommonMimeType } from "./mime.cp";
export error SelectorError { UnexpectedObject, OutOfMemory }

export fn isIgnoredFile(name: &[]u8): bool;
export enum HandleKind {
    file,
    directory
}

export class FileSystemHandle {
    kind: HandleKind,
    name: &[]u8,
    file: File?,
    children: &[]FileSystemHandle,
}

export class File {
    name: &[]u8,
    mime_type: &[]u8,
    size: usize,
    last_modified: i64,
    webkit_relative_path: &[]u8,
    path: (&[]u8)?,
    data: &[]u8,
}

export class FileWithPath {
    name: &[]u8,
    mime_type: &[]u8,
    size: usize,
    last_modified: i64,
    webkit_relative_path: &[]u8,
    path: &[]u8,
    relative_path: &[]u8,
    owned_path: bool,
    handle: FileSystemHandle?,
    data: &[]u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class FileSystemEntry {
    name: &[]u8,
    full_path: &[]u8,
    is_directory: bool,
    file: File?,
    children: &[]FileSystemEntry,
}

export class DataTransferItem {
    kind: &[]u8,
    mime_type: &[]u8,
    file: File?,
    entry: FileSystemEntry?,
    handle: FileSystemHandle?,
}

export class DataTransfer {
    items: &[]DataTransferItem,
    files: &[]File,
}

export enum SelectorEventKind {
    drag,
    clipboard,
    input_change,
    fs_handles,
    unknown
}

export class SelectorEvent {
    kind: SelectorEventKind,
    event_type: &[]u8,
    data_transfer: DataTransfer?,
    clipboard_data: DataTransfer?,
    target_files: &[]File,
    handles: &[]FileSystemHandle,
    is_secure_context: bool,
}

export class FromEventOptions {
    mime_types: &[]MimeEntry,
}

export class FromEventResult {
    files: []FileWithPath,
    items: []DataTransferItem,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn toFileWithPath(allocator: std.mem.Allocator, file: File, path_override: (&[]u8)?, handle: FileSystemHandle?): !FileWithPath;
export fn withMimeType(file: FileWithPath, mime_types: &[]MimeEntry): FileWithPath;
export fn collectFromDirHandle(allocator: std.mem.Allocator, handle: FileSystemHandle, dir_path: &[]u8, out: &mut std.ArrayList(FileWithPath)): !void;
export fn collectFromDirEntry(allocator: std.mem.Allocator, entry: FileSystemEntry, out: &mut std.ArrayList(FileWithPath)): !void;
export fn collectFromDataTransferItem(allocator: std.mem.Allocator, item: DataTransferItem, is_secure_context: bool, out: &mut std.ArrayList(FileWithPath)): !void;
export fn filterIgnoredAndResolveMime(allocator: std.mem.Allocator, raw: &mut std.ArrayList(FileWithPath), mime_types: &[]MimeEntry): ![]FileWithPath;
export fn fromEvent(allocator: std.mem.Allocator, evt: SelectorEvent, options: FromEventOptions): !FromEventResult;
