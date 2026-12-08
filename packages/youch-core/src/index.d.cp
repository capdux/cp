// Type definitions for CP

import { exists, readFileSync } from "cap:fs";
import { startsWith, strEq, trim } from "cap:ascii";
import { parseStack } from "../../error-stack-parser/src/index.cp";
export enum FrameType {
    native,
    module,
    app
}

export enum FileType {
    fs,
    http,
    https
}

export class Chunk {
    chunk: &[]u8,
    line_number: usize,
}

export class SourceContent {
    contents: &[]u8,
    owned: bool,
}

export class SourceFile {
    contents: (&[]u8)?,
    owned: bool,
    fn init(contents: (&[]u8)?, owned: bool): SourceFile;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn slice(allocator: std.mem.Allocator, line_number: usize, buffer_size: usize): !([]Chunk)?;
}

export class StackFrame {
    file_name: (&[]u8)?,
    function_name: (&[]u8)?,
    line_number: usize?,
    column_number: usize?,
    raw: (&[]u8)?,
    source: ([]Chunk)?,
    frame_type: FrameType?,
    file_type: FileType?,
    owned_file_name: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ErrorInput {
    name: &[]u8,
    message: &[]u8,
    stack: (&[]u8)?,
    hint: (&[]u8)?,
    help: (&[]u8)?,
    code: (&[]u8)?,
    cause: (&[]u8)?,
    is_syntax_error: bool,
    is_non_error: bool,
}

export class ParsedError {
    name: &[]u8,
    message: &[]u8,
    frames: []StackFrame,
    hint: (&[]u8)?,
    code: (&[]u8)?,
    cause: (&[]u8)?,
    stack: (&[]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class YouchParserOptions {
    offset: usize,
    frame_source_buffer: usize,
}

export fn fsSourceLoader(allocator: std.mem.Allocator, frame: StackFrame): SourceContent?;
export fn toUnixSlash(allocator: std.mem.Allocator, file_name: &[]u8): ![]u8;
export fn fileUrlToPath(allocator: std.mem.Allocator, raw_url: &[]u8): ![]u8;
export fn hexVal(c: u8): u8?;
export fn getFrameType(file_name: &[]u8): FrameType;
export fn getFrameSourceType(file_name: &[]u8): FileType;
export class ErrorParser {
    offset: usize,
    frame_source_buffer: usize,
    source_loader: SourceLoaderFn,
    parsers: std.ArrayList(ParserFn),
    transformers: std.ArrayList(TransformerFn),
    source_files: std.StringHashMap(SourceFile),
    fn init(allocator: std.mem.Allocator, options: YouchParserOptions): ErrorParser;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn useParser(_: auto, allocator: std.mem.Allocator, parser: ParserFn): !void;
    fn useTransformer(_: auto, allocator: std.mem.Allocator, transformer: TransformerFn): !void;
    fn defineSourceLoader(_: auto, loader: SourceLoaderFn);
    fn getSource(_: auto, allocator: std.mem.Allocator, frame: StackFrame): !([]Chunk)?;
    fn parseSyntaxErrorFrame(stack: &[]u8): StackFrame?;
    fn parse(_: auto, allocator: std.mem.Allocator, input: ErrorInput): !ParsedError;
}

