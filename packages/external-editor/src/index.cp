// Source: npm/external-editor@3.1.0 (https://github.com/mrkmg/node-external-editor, MIT) | Upstream LOC: 349 -> CP LOC: 370 (106.0%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isValidUtf8 } from "cap:utf8";
import { startsWithBytes } from "cap:bin";

pub error ExternalEditorError {
    CreateFileError,
    LaunchEditorError,
    ReadFileError,
    RemoveFileError,
    OutOfMemory,
}

pub enum ErrorKind {
    CreateFile,
    LaunchEditor,
    ReadFile,
    RemoveFile,
}

pub struct ErrorDetail {
    pub kind: ErrorKind,
    pub message: []const u8,
    pub original_message: []const u8,

    pub static fn createFile(original_message: []const u8): ErrorDetail {
        return ErrorDetail{
            kind: ErrorKind.CreateFile,
            message: "Failed to create temporary file for editor",
            original_message: original_message,
        };
    }

    pub static fn launchEditor(original_message: []const u8): ErrorDetail {
        return ErrorDetail{
            kind: ErrorKind.LaunchEditor,
            message: "Failed to launch editor",
            original_message: original_message,
        };
    }

    pub static fn readFile(original_message: []const u8): ErrorDetail {
        return ErrorDetail{
            kind: ErrorKind.ReadFile,
            message: "Failed to read temporary file",
            original_message: original_message,
        };
    }

    pub static fn removeFile(original_message: []const u8): ErrorDetail {
        return ErrorDetail{
            kind: ErrorKind.RemoveFile,
            message: "Failed to remove temporary file",
            original_message: original_message,
        };
    }
}

pub struct FileOptions {
    pub dir: ([]const u8)? = null,
    pub prefix: ([]const u8)? = null,
    pub postfix: ([]const u8)? = null,
    pub mode: u32? = null,
    pub editor_override: ([]const u8)? = null,
}

pub struct EditorCommand {
    pub bin: []u8,
    pub args: [][]u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.bin.len > 0) {
            unsafe { alloc.free(_.bin); }
        }
        for (i of 0.._.args.len) {
            unsafe { alloc.free(_.args[i]); }
        }
        if (_.args.len > 0) {
            unsafe { alloc.free(_.args); }
        }
        _.bin = "";
        _.args = &.{};
    }
}

fn getEnvSlice(key: [*:0]const u8): ([]const u8)? {
    if (ptr := std.c.getenv(key)) {
        const s = std.mem.span(ptr);
        if (s.len > 0) return s;
    }
    return null;
}

pub fn splitStringBySpace(alloc: std.mem.Allocator, input: []const u8): ([][]u8)!ExternalEditorError {
    let pieces: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (i of 0..pieces.items.len) {
            unsafe { alloc.free(pieces.items[i]); }
        }
        pieces.deinit(alloc);
    }

    let current = OwnedBytes.init(alloc);

    for (i of 0..input.len) {
        const ch = input[i];
        if (i > 0 && ch == ' ' && input[i - 1] != '\\' && current.items.len > 0) {
            const owned = current.toOwnedSlice() catch return ExternalEditorError.OutOfMemory;
            pieces.append(alloc, owned) catch return ExternalEditorError.OutOfMemory;
        } else {
            current.appendByte(ch) catch return ExternalEditorError.OutOfMemory;
        }
    }
    if (current.items.len > 0) {
        const owned = current.toOwnedSlice() catch return ExternalEditorError.OutOfMemory;
        pieces.append(alloc, owned) catch return ExternalEditorError.OutOfMemory;
    }
    return pieces.toOwnedSlice(alloc) catch return ExternalEditorError.OutOfMemory;
}

pub fn unescapeSpaces(alloc: std.mem.Allocator, piece: []const u8): ([]u8)!ExternalEditorError {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < piece.len) {
        if (i + 1 < piece.len && piece[i] == '\\' && piece[i + 1] == ' ') {
            out.appendByte(' ') catch return ExternalEditorError.OutOfMemory;
            i += 2;
        } else {
            out.appendByte(piece[i]) catch return ExternalEditorError.OutOfMemory;
            i += 1;
        }
    }
    return out.toOwnedSlice() catch return ExternalEditorError.OutOfMemory;
}

pub fn parseEditorCommand(alloc: std.mem.Allocator, raw_editor: []const u8): EditorCommand!ExternalEditorError {
    const raw_pieces = try splitStringBySpace(alloc, raw_editor);
    defer {
        for (i of 0..raw_pieces.len) {
            unsafe { alloc.free(raw_pieces[i]); }
        }
        unsafe { alloc.free(raw_pieces); }
    }

    if (raw_pieces.len == 0) {
        const fallback = unsafe { alloc.dupe(u8, "vim") } catch return ExternalEditorError.OutOfMemory;
        return EditorCommand{ bin: fallback, args: &.{} };
    }

    const bin = try unescapeSpaces(alloc, raw_pieces[0]);
    errdefer { unsafe { alloc.free(bin); } }

    let args = unsafe { alloc.alloc([]u8, raw_pieces.len - 1) } catch return ExternalEditorError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        for (j of 0..built) {
            unsafe { alloc.free(args[j]); }
        }
        unsafe { alloc.free(args); }
    }

    for (i of 1..raw_pieces.len) {
        args[i - 1] = try unescapeSpaces(alloc, raw_pieces[i]);
        built += 1;
    }
    return EditorCommand{ bin: bin, args: args };
}

pub fn decodeFileBuffer(alloc: std.mem.Allocator, raw: []const u8): ([]u8)!ExternalEditorError {
    if (raw.len == 0) {
        return unsafe { alloc.alloc(u8, 0) } catch return ExternalEditorError.OutOfMemory;
    }
    // Strip UTF-8 BOM if present
    if (startsWithBytes(raw, "\xEF\xBB\xBF")) {
        return unsafe { alloc.dupe(u8, raw[3..]) } catch return ExternalEditorError.OutOfMemory;
    }
    // UTF-16LE BOM -> transcode to UTF-8
    if (raw.len >= 2 && raw[0] == 0xFF && raw[1] == 0xFE) {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        defer out.deinit(alloc);
        let i: usize = 2;
        while (i + 1 < raw.len) : (i += 2) {
            const unit: u21 = (raw[i] as u21) | ((raw[i + 1] as u21) << 8);
            let enc: [4]u8 = [ 0, 0, 0, 0 ];
            const n = std.unicode.utf8Encode(unit, &enc) catch 0;
            if (n > 0) {
                out.appendSlice(alloc, enc[0..n]) catch return ExternalEditorError.OutOfMemory;
            }
        }
        return out.toOwnedSlice(alloc) catch return ExternalEditorError.OutOfMemory;
    }
    if (isValidUtf8(raw)) {
        return unsafe { alloc.dupe(u8, raw) } catch return ExternalEditorError.OutOfMemory;
    }
    // Fallback Latin-1 -> UTF-8 widening so non-UTF8 bytes never crash
    let out: std.ArrayListUnmanaged(u8) = .empty;
    defer out.deinit(alloc);
    for (i of 0..raw.len) {
        const b = raw[i];
        if (b < 0x80) {
            out.append(alloc, b) catch return ExternalEditorError.OutOfMemory;
        } else {
            out.append(alloc, 0xC0 | (b >> 6)) catch return ExternalEditorError.OutOfMemory;
            out.append(alloc, 0x80 | (b & 0x3F)) catch return ExternalEditorError.OutOfMemory;
        }
    }
    return out.toOwnedSlice(alloc) catch return ExternalEditorError.OutOfMemory;
}

let tmp_seq_counter: u64 = 1;

pub struct ExternalEditor {
    pub alloc: std.mem.Allocator,
    pub text: []u8,
    pub temp_file: []u8,
    pub editor: EditorCommand,
    pub file_options: FileOptions,
    pub last_exit_status: i32? = null,
    pub last_error_detail: ErrorDetail? = null,

    pub static fn init(alloc: std.mem.Allocator, initial_text: []const u8, file_options: FileOptions): ExternalEditor!ExternalEditorError {
        const owned_text = unsafe { alloc.dupe(u8, initial_text) } catch return ExternalEditorError.OutOfMemory;
        let inst = ExternalEditor{
            alloc: alloc,
            text: owned_text,
            temp_file: "",
            editor: EditorCommand{ bin: "", args: &.{} },
            file_options: file_options,
            last_exit_status: null,
            last_error_detail: null,
        };
        errdefer inst.deinit();
        try inst.determineEditor();
        try inst.createTemporaryFile();
        return inst;
    }

    pub fn deinit(*_) {
        if (_.text.len > 0) {
            unsafe { _.alloc.free(_.text); }
            _.text = "";
        }
        if (_.temp_file.len > 0) {
            unsafe { _.alloc.free(_.temp_file); }
            _.temp_file = "";
        }
        _.editor.deinit(_.alloc);
    }

    pub fn determineEditor(*_): void!ExternalEditorError {
        const chosen: []const u8 = _.file_options.editor_override
            orelse getEnvSlice("VISUAL")
            orelse getEnvSlice("EDITOR")
            orelse "vim";
        _.editor.deinit(_.alloc);
        _.editor = try parseEditorCommand(_.alloc, chosen);
    }

    pub fn createTemporaryFile(*_): void!ExternalEditorError {
        const base_dir = _.file_options.dir orelse getEnvSlice("TMPDIR") orelse "/tmp";
        const prefix = _.file_options.prefix orelse "tmp-";
        const postfix = _.file_options.postfix orelse ".tmp";
        const pid_val = std.os.linux.getpid();
        tmp_seq_counter += 1;

        const name = std.fmt.allocPrint(_.alloc, "{s}{d}-{d}{s}", .{ prefix, pid_val, tmp_seq_counter, postfix }) catch {
            _.last_error_detail = ErrorDetail.createFile("OutOfMemory");
            return ExternalEditorError.CreateFileError;
        };
        defer { unsafe { _.alloc.free(name); } }

        const full_path = std.fs.path.join(_.alloc, &.{ base_dir, name }) catch {
            _.last_error_detail = ErrorDetail.createFile("OutOfMemory");
            return ExternalEditorError.CreateFileError;
        };
        if (_.temp_file.len > 0) {
            unsafe { _.alloc.free(_.temp_file); }
        }
        _.temp_file = full_path;

        const io = std.Io.Threaded.global_single_threaded.io();
        const file = std.Io.Dir.createFile(.cwd(), io, _.temp_file, .{ .truncate = true }) catch {
            _.last_error_detail = ErrorDetail.createFile("Unable to create temp file");
            return ExternalEditorError.CreateFileError;
        };
        defer file.close(io);
        file.writeStreamingAll(io, _.text) catch {
            _.last_error_detail = ErrorDetail.createFile("Unable to write temp file");
            return ExternalEditorError.CreateFileError;
        };
    }

    pub fn launchEditor(*_): void!ExternalEditorError {
        let argv = unsafe { _.alloc.alloc([]const u8, _.editor.args.len + 2) } catch return ExternalEditorError.OutOfMemory;
        defer { unsafe { _.alloc.free(argv); } }

        argv[0] = _.editor.bin;
        for (i of 0.._.editor.args.len) {
            argv[i + 1] = _.editor.args[i];
        }
        argv[_.editor.args.len + 1] = _.temp_file;

        let threaded = std.Io.Threaded.init(_.alloc, .{});
        defer threaded.deinit();
        const io = threaded.io();
        const res = std.process.run(_.alloc, io, .{ .argv = argv }) catch {
            _.last_error_detail = ErrorDetail.launchEditor("Spawn failed");
            return ExternalEditorError.LaunchEditorError;
        };
        defer { unsafe { _.alloc.free(res.stdout); } }
        defer { unsafe { _.alloc.free(res.stderr); } }

        switch (res.term) {
            .exited => |code| {
                _.last_exit_status = code as i32;
            },
            else => {
                _.last_exit_status = -1;
            },
        }
    }

    pub fn readTemporaryFile(*_): void!ExternalEditorError {
        const io = std.Io.Threaded.global_single_threaded.io();
        const raw = std.Io.Dir.cwd().readFileAlloc(io, _.temp_file, _.alloc, @enumFromInt(16 * 1024 * 1024)) catch {
            _.last_error_detail = ErrorDetail.readFile("Unable to read temp file");
            return ExternalEditorError.ReadFileError;
        };
        defer { unsafe { _.alloc.free(raw); } }

        const decoded = decodeFileBuffer(_.alloc, raw) catch {
            _.last_error_detail = ErrorDetail.readFile("Decode failed");
            return ExternalEditorError.ReadFileError;
        };
        if (_.text.len > 0) {
            unsafe { _.alloc.free(_.text); }
        }
        _.text = decoded;
    }

    pub fn removeTemporaryFile(*_): void!ExternalEditorError {
        const io = std.Io.Threaded.global_single_threaded.io();
        std.Io.Dir.cwd().deleteFile(io, _.temp_file) catch {
            _.last_error_detail = ErrorDetail.removeFile("Unable to unlink temp file");
            return ExternalEditorError.RemoveFileError;
        };
    }

    pub fn run(*_): ([]const u8)!ExternalEditorError {
        try _.launchEditor();
        try _.readTemporaryFile();
        return _.text;
    }

    pub fn cleanup(*_): void!ExternalEditorError {
        try _.removeTemporaryFile();
    }
}

pub fn edit(alloc: std.mem.Allocator, initial_text: []const u8, file_options: FileOptions): ([]u8)!ExternalEditorError {
    let ed = try ExternalEditor.init(alloc, initial_text, file_options);
    defer ed.deinit();
    const edited = try ed.run();
    const out = unsafe { alloc.dupe(u8, edited) } catch return ExternalEditorError.OutOfMemory;
    errdefer { unsafe { alloc.free(out); } }
    try ed.cleanup();
    return out;
}
