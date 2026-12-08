// Type definitions for CP

import { isValidUtf8 } from "cap:utf8";
import { startsWithBytes } from "cap:bin";
export error ExternalEditorError { CreateFileError, LaunchEditorError, ReadFileError, RemoveFileError, OutOfMemory }

export enum ErrorKind {
    CreateFile,
    LaunchEditor,
    ReadFile,
    RemoveFile
}

export class ErrorDetail {
    kind: ErrorKind,
    message: &[]u8,
    original_message: &[]u8,
    fn createFile(original_message: &[]u8): ErrorDetail;
    fn launchEditor(original_message: &[]u8): ErrorDetail;
    fn readFile(original_message: &[]u8): ErrorDetail;
    fn removeFile(original_message: &[]u8): ErrorDetail;
}

export class FileOptions {
    dir: (&[]u8)?,
    prefix: (&[]u8)?,
    postfix: (&[]u8)?,
    mode: u32?,
    editor_override: (&[]u8)?,
}

export class EditorCommand {
    bin: []u8,
    args: [][]u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;
export fn splitStringBySpace(alloc: std.mem.Allocator, input: &[]u8): [][]u8 ! ExternalEditorError;
export fn unescapeSpaces(alloc: std.mem.Allocator, piece: &[]u8): []u8 ! ExternalEditorError;
export fn parseEditorCommand(alloc: std.mem.Allocator, raw_editor: &[]u8): EditorCommand ! ExternalEditorError;
export fn decodeFileBuffer(alloc: std.mem.Allocator, raw: &[]u8): []u8 ! ExternalEditorError;
export class ExternalEditor {
    alloc: std.mem.Allocator,
    text: []u8,
    temp_file: []u8,
    editor: EditorCommand,
    file_options: FileOptions,
    last_exit_status: i32?,
    last_error_detail: ErrorDetail?,
    fn init(alloc: std.mem.Allocator, initial_text: &[]u8, file_options: FileOptions): ExternalEditor ! ExternalEditorError;
    fn deinit(_: auto);
    fn determineEditor(_: auto): void ! ExternalEditorError;
    fn createTemporaryFile(_: auto): void ! ExternalEditorError;
    fn launchEditor(_: auto): void ! ExternalEditorError;
    fn readTemporaryFile(_: auto): void ! ExternalEditorError;
    fn removeTemporaryFile(_: auto): void ! ExternalEditorError;
    fn run(_: auto): &[]u8 ! ExternalEditorError;
    fn cleanup(_: auto): void ! ExternalEditorError;
}

export fn edit(alloc: std.mem.Allocator, initial_text: &[]u8, file_options: FileOptions): []u8 ! ExternalEditorError;
