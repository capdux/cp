import { trim } from "cap:ascii";
import { Token, StreamValue, DEFAULT_MAX_DEPTH } from "./tokens.cp";
import { Parser, ParserOptions } from "./parser.cp";
import { Assembler, AssemblerOptions, Disassembler, DisassemblerOptions } from "./assembler.cp";
import { Stringer, StringerOptions } from "./stringer.cp";
const std = @import("std");

pub struct JsonlOptions {
    pub skip_empty_lines: bool = true,
    pub skip_invalid_lines: bool = false,
    pub max_depth: usize = DEFAULT_MAX_DEPTH,
    pub number_as_string: bool = false,
}

pub struct JsonlRecord {
    pub line_number: usize,
    pub value: StreamValue,
}

pub struct JsonlParseResult {
    pub records: []JsonlRecord,
    pub invalid_lines: usize,
    pub total_lines: usize,
}

pub fn parseJsonl(alloc: std.mem.Allocator, src: []const u8, opts: JsonlOptions): !JsonlParseResult {
    let records: std.ArrayList(JsonlRecord) = .empty;
    let invalid_lines: usize = 0;
    let total_lines: usize = 0;

    let it = std.mem.splitScalar(u8, src, '\n');
    while (raw_line := it.next()) {
        total_lines += 1;
        const line = trim(raw_line);
        if (line.len == 0) {
            if (opts.skip_empty_lines) continue;
        }
        let p = Parser.init(ParserOptions{ .max_depth = opts.max_depth });
        defer p.deinit(alloc);
        let toks: std.ArrayList(Token) = .empty;
        defer toks.deinit(alloc);

        let ok = true;
        p.write(alloc, line, &toks) catch {
            if (opts.skip_invalid_lines) {
                invalid_lines += 1;
                ok = false;
            } else {
                return error.InvalidJsonlLine;
            }
        };
        if (!ok) continue;
        p.end(alloc, &toks) catch {
            if (opts.skip_invalid_lines) {
                invalid_lines += 1;
                ok = false;
            } else {
                return error.InvalidJsonlLine;
            }
        };
        if (!ok) continue;
        let asm_inst = Assembler.init(AssemblerOptions{ .number_as_string = opts.number_as_string });
        defer asm_inst.deinit(alloc);
        let assembled: StreamValue? = null;
        for (t of toks.items) {
            const r = try asm_inst.consume(alloc, t);
            if (r != null) assembled = r;
        }
        if (assembled != null) {
            try records.append(alloc, JsonlRecord{
                .line_number = total_lines,
                .value = assembled.?,
            });
        }
    }

    return JsonlParseResult{
        .records = try records.toOwnedSlice(alloc),
        .invalid_lines = invalid_lines,
        .total_lines = total_lines,
    };
}

pub struct JsonlWriter {
    pub out: std.ArrayList(u8),
    pub count: usize = 0,
    pub trailing_newline: bool = true,

    pub static fn init(trailing_newline: bool): JsonlWriter {
        return JsonlWriter{
            .out = .empty,
            .trailing_newline = trailing_newline,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.out.deinit(alloc);
    }

    pub fn writeValue(*_, alloc: std.mem.Allocator, val: StreamValue): !void {
        if (_.count > 0) try _.out.append(alloc, '\n');
        let dis = Disassembler.init(DisassemblerOptions{});
        let toks: std.ArrayList(Token) = .empty;
        defer toks.deinit(alloc);
        try dis.disassemble(alloc, val, &toks);

        let str_inst = Stringer.init(StringerOptions{});
        defer str_inst.deinit(alloc);
        for (t of toks.items) try str_inst.consume(alloc, t);
        const line = try str_inst.finish(alloc);
        defer { unsafe { alloc.free(line); } }
        try _.out.appendSlice(alloc, line);
        _.count += 1;
    }

    pub fn finish(*_, alloc: std.mem.Allocator): ![]u8 {
        if (_.trailing_newline and _.count > 0) {
            try _.out.append(alloc, '\n');
        }
        return _.out.toOwnedSlice(alloc);
    }
}

pub fn stringifyJsonl(alloc: std.mem.Allocator, values: []const StreamValue): ![]u8 {
    let w = JsonlWriter.init(true);
    defer w.deinit(alloc);
    for (v of values) try w.writeValue(alloc, v);
    return w.finish(alloc);
}

pub fn parseTokensChunked(alloc: std.mem.Allocator, src: []const u8, chunk_size: usize, opts: ParserOptions): ![]Token {
    const step = if (chunk_size == 0) 1 else chunk_size;
    let p = Parser.init(opts);
    defer p.deinit(alloc);
    let toks: std.ArrayList(Token) = .empty;
    let pos: usize = 0;
    while (pos < src.len) {
        const end_pos = @min(pos + step, src.len);
        try p.write(alloc, src[pos..end_pos], &toks);
        pos = end_pos;
    }
    try p.end(alloc, &toks);
    return toks.toOwnedSlice(alloc);
}
