// Source: npm/youch-core@0.3.3 (https://github.com/poppinss/youch-core, MIT) | Upstream LOC: 316 -> CP LOC: 364 (115.2%)
const std = @import("std");
import { exists, readFileSync } from "cap:fs";
import { startsWith, strEq, trim } from "cap:ascii";
import { parseStack } from "../../error-stack-parser/src/index.cp";

pub const DEFAULT_HELP_HINT: []const u8 = "To get as much information as possible from your errors, make sure to throw Error objects. See <a href=\"https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Global_Objects/Error\">https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Global_Objects/Error</a> for more information.";

pub enum FrameType { native, module, app }
pub enum FileType { fs, http, https }

pub struct Chunk {
    pub chunk: []const u8,
    pub line_number: usize,
}

pub struct SourceContent {
    pub contents: []const u8,
    pub owned: bool,
}

pub struct SourceFile {
    pub contents: ([]const u8)? = null,
    pub owned: bool = false,

    pub static fn init(contents: ([]const u8)?, owned: bool): SourceFile {
        return SourceFile{ contents: contents, owned: owned };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            if (c := _.contents) allocator.free(c);
        }
        _.contents = null;
        _.owned = false;
    }

    // Slice the file contents for buffer_size lines around line_number (1-based).
    pub fn slice(allocator: std.mem.Allocator, line_number: usize, buffer_size: usize): !([]Chunk)? {
        const raw = _.contents orelse return null;
        let lines: std.ArrayList([]const u8) = .empty;
        defer lines.deinit(allocator);

        let pos: usize = 0;
        while (pos <= raw.len) {
            let end = pos;
            while (end < raw.len && raw[end] != '\n') {
                end += 1;
            }
            const line_end = if (end > pos && raw[end - 1] == '\r') end - 1 else end;
            try lines.append(allocator, raw[pos..line_end]);
            if (end >= raw.len) break;
            pos = end + 1;
        }

        const content_size = lines.items.len;
        if (content_size == 0 || buffer_size == 0) return null;
        const safe_line = if (line_number == 0) 1 else line_number;
        const chunk_size: usize = buffer_size / 2;

        let start_index: usize = if (chunk_size >= safe_line) 0 else safe_line - chunk_size - 1;
        if (content_size >= safe_line && (content_size - safe_line) < chunk_size) {
            const adjust = chunk_size - (content_size - safe_line);
            start_index = if (start_index > adjust) start_index - adjust else 0;
        }

        const source_index = safe_line - 1;
        const raw_end = start_index + buffer_size;
        const start_rem = if (start_index + chunk_size >= source_index) (start_index + chunk_size - source_index) else 0;
        const calc_end = start_rem + chunk_size + safe_line;
        let end_index = if (calc_end < raw_end) calc_end else raw_end;
        if (end_index > content_size) end_index = content_size;
        if (start_index > end_index) start_index = end_index;

        let out: std.ArrayList(Chunk) = .empty;
        errdefer out.deinit(allocator);
        let idx: usize = start_index;
        while (idx < end_index) {
            try out.append(allocator, Chunk{
                chunk: lines.items[idx],
                line_number: idx + 1,
            });
            idx += 1;
        }
        return try out.toOwnedSlice(allocator);
    }
}

pub struct StackFrame {
    pub file_name: ([]const u8)? = null,
    pub function_name: ([]const u8)? = null,
    pub line_number: usize? = null,
    pub column_number: usize? = null,
    pub raw: ([]const u8)? = null,
    pub source: ([]Chunk)? = null,
    pub frame_type: FrameType? = null,
    pub file_type: FileType? = null,
    pub owned_file_name: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned_file_name) {
            if (f := _.file_name) allocator.free(f);
        }
        if (src := _.source) allocator.free(src);
    }
}

pub struct ErrorInput {
    pub name: []const u8 = "Error",
    pub message: []const u8 = "",
    pub stack: ([]const u8)? = null,
    pub hint: ([]const u8)? = null,
    pub help: ([]const u8)? = null,
    pub code: ([]const u8)? = null,
    pub cause: ([]const u8)? = null,
    pub is_syntax_error: bool = false,
    pub is_non_error: bool = false,
}

pub struct ParsedError {
    pub name: []const u8,
    pub message: []const u8,
    pub frames: []StackFrame,
    pub hint: ([]const u8)? = null,
    pub code: ([]const u8)? = null,
    pub cause: ([]const u8)? = null,
    pub stack: ([]const u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.frames.len) _.frames[i].deinit(allocator);
        allocator.free(_.frames);
    }
}

pub struct YouchParserOptions {
    pub offset: usize = 0,
    pub frame_source_buffer: usize = 11,
}

pub type SourceLoaderFn = fn (std.mem.Allocator, StackFrame) SourceContent?;
pub type ParserFn = fn (ErrorInput) ErrorInput;
pub type TransformerFn = fn (*ParsedError, ErrorInput) void;

pub fn fsSourceLoader(allocator: std.mem.Allocator, frame: StackFrame): SourceContent? {
    const file_name = frame.file_name orelse return null;
    if (frame.file_type != .fs || frame.frame_type == .native) return null;
    if (!exists(file_name)) return null;
    const contents = readFileSync(file_name);
    const dup = allocator.dupe(u8, contents) catch return null;
    return SourceContent{ contents: dup, owned: true };
}

pub fn toUnixSlash(allocator: std.mem.Allocator, file_name: []const u8): ![]u8 {
    if (startsWith(file_name, "\\\\?\\")) {
        return try allocator.dupe(u8, file_name);
    }
    let out = try allocator.alloc(u8, file_name.len);
    for (i of 0..file_name.len) {
        out[i] = if (file_name[i] == '\\') '/' else file_name[i];
    }
    return out;
}

pub fn fileUrlToPath(allocator: std.mem.Allocator, raw_url: []const u8): ![]u8 {
    if (!startsWith(raw_url, "file://")) {
        return try toUnixSlash(allocator, raw_url);
    }
    let rest = raw_url[7..];
    if (startsWith(rest, "localhost/")) {
        rest = rest[9..];
    }
    // Decode percent-encoded bytes (e.g. %20 -> ' ')
    let buf: std.ArrayList(u8) = .empty;
    errdefer buf.deinit(allocator);
    let i: usize = 0;
    while (i < rest.len) {
        if (rest[i] == '%' && i + 2 < rest.len) {
            if (hi := hexVal(rest[i + 1])) {
                if (lo := hexVal(rest[i + 2])) {
                    try buf.append(allocator, (hi << 4) | lo);
                    i += 3;
                    continue;
                }
            }
        }
        try buf.append(allocator, if (rest[i] == '\\') '/' else rest[i]);
        i += 1;
    }
    return try buf.toOwnedSlice(allocator);
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

pub fn getFrameType(file_name: []const u8): FrameType {
    if (std.mem.indexOf(u8, file_name, "node:") != null ||
        std.mem.indexOf(u8, file_name, "ext:") != null ||
        strEq(file_name, "native"))
    {
        return .native;
    }
    if (std.mem.indexOf(u8, file_name, "node_modules/") != null) {
        return .module;
    }
    return .app;
}

pub fn getFrameSourceType(file_name: []const u8): FileType {
    if (startsWith(file_name, "http://")) return .http;
    if (startsWith(file_name, "https://")) return .https;
    return .fs;
}

pub struct ErrorParser {
    pub offset: usize,
    pub frame_source_buffer: usize,
    pub source_loader: SourceLoaderFn,
    pub parsers: std.ArrayList(ParserFn),
    pub transformers: std.ArrayList(TransformerFn),
    pub source_files: std.StringHashMap(SourceFile),

    pub static fn init(allocator: std.mem.Allocator, options: YouchParserOptions): ErrorParser {
        return ErrorParser{
            offset: options.offset,
            frame_source_buffer: if (options.frame_source_buffer == 0) 11 else options.frame_source_buffer,
            source_loader: fsSourceLoader,
            parsers: .empty,
            transformers: .empty,
            source_files: std.StringHashMap(SourceFile).init(allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.parsers.deinit(allocator);
        _.transformers.deinit(allocator);
        let it = _.source_files.iterator();
        while (entry := it.next()) {
            allocator.free(entry.key_ptr.*);
            entry.value_ptr.deinit(allocator);
        }
        _.source_files.deinit();
    }

    pub fn useParser(*_, allocator: std.mem.Allocator, parser: ParserFn): !void {
        try _.parsers.append(allocator, parser);
    }

    pub fn useTransformer(*_, allocator: std.mem.Allocator, transformer: TransformerFn): !void {
        try _.transformers.append(allocator, transformer);
    }

    pub fn defineSourceLoader(*_, loader: SourceLoaderFn) {
        _.source_loader = loader;
    }

    fn getSource(*_, allocator: std.mem.Allocator, frame: StackFrame): !([]Chunk)? {
        const file_name = frame.file_name orelse return null;
        const line_no = frame.line_number orelse 1;
        if (cached := _.source_files.getPtr(file_name)) {
            return try cached.slice(allocator, line_no, _.frame_source_buffer);
        }
        if (loaded := _.source_loader(allocator, frame)) {
            const key = try allocator.dupe(u8, file_name);
            const sf = SourceFile.init(loaded.contents, loaded.owned);
            try _.source_files.put(key, sf);
            if (inserted := _.source_files.getPtr(file_name)) {
                return try inserted.slice(allocator, line_no, _.frame_source_buffer);
            }
        }
        return null;
    }

    static fn parseSyntaxErrorFrame(stack: []const u8): StackFrame? {
        const nl = std.mem.indexOfScalar(u8, stack, '\n') orelse stack.len;
        const first_line = trim(stack[0..nl]);
        const colon = std.mem.lastIndexOfScalar(u8, first_line, ':') orelse return null;
        const file_part = first_line[0..colon];
        const line_part = first_line[(colon + 1)..];
        if (file_part.len == 0 || line_part.len == 0) return null;
        const line_num = std.fmt.parseInt(usize, line_part, 10) catch return null;
        return StackFrame{
            file_name: file_part,
            line_number: line_num,
            raw: first_line,
        };
    }

    pub fn parse(*_, allocator: std.mem.Allocator, input: ErrorInput): !ParsedError {
        let src = input;
        for (i of 0.._.parsers.items.len) {
            src = _.parsers.items[i](src);
        }
        const resolved_help = if (src.is_non_error && src.help == null && src.hint == null) DEFAULT_HELP_HINT else src.help;

        let raw_frames: std.ArrayList(StackFrame) = .empty;
        defer raw_frames.deinit(allocator);

        if (stack := src.stack) {
            if (src.is_syntax_error) {
                if (syn := ErrorParser.parseSyntaxErrorFrame(stack)) {
                    try raw_frames.append(allocator, syn);
                }
            }
            const parsed_stack = parseStack(stack);
            let fi: usize = 0;
            while (fi < parsed_stack.count) {
                const f = parsed_stack.frameAt(fi);
                try raw_frames.append(allocator, StackFrame{
                    file_name: if (f.file.len > 0) f.file else null,
                    function_name: if (f.func_name.len > 0) f.func_name else null,
                    line_number: if (f.line > 0) @as(usize, f.line) else null,
                    column_number: if (f.column > 0) @as(usize, f.column) else null,
                    raw: f.file,
                });
                fi += 1;
            }
        }

        const start_idx = if (_.offset < raw_frames.items.len) _.offset else raw_frames.items.len;
        let enhanced: std.ArrayList(StackFrame) = .empty;
        errdefer {
            for (i of 0..enhanced.items.len) enhanced.items[i].deinit(allocator);
            enhanced.deinit(allocator);
        }

        let ei: usize = start_idx;
        while (ei < raw_frames.items.len) {
            let sf = raw_frames.items[ei];
            if (fname := sf.file_name) {
                const norm = if (startsWith(fname, "file:"))
                    try fileUrlToPath(allocator, fname)
                else
                    try toUnixSlash(allocator, fname);
                sf.file_name = norm;
                sf.owned_file_name = true;
                sf.frame_type = getFrameType(norm);
                sf.file_type = getFrameSourceType(norm);
                sf.source = try _.getSource(allocator, sf);
            }
            try enhanced.append(allocator, sf);
            ei += 1;
        }

        const resolved_hint = src.hint orelse resolved_help;
        let result = ParsedError{
            name: src.name,
            message: src.message,
            frames: try enhanced.toOwnedSlice(allocator),
            hint: resolved_hint,
            code: src.code,
            cause: src.cause,
            stack: src.stack,
        };

        for (i of 0.._.transformers.items.len) {
            _.transformers.items[i](&result, src);
        }
        return result;
    }
}
