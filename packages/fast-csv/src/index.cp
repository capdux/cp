// Source: npm/fast-csv@5.0.8 (https://github.com/C2FO/fast-csv, MIT) | Upstream LOC: 19 -> CP LOC: 22 (115.8%)
const std = @import("std");
import { readFileSync, writeFileSync } from "cap:fs";
import { CsvOptions, CsvRow, CsvParser, StreamingCsvReader, CsvWriteOptions, CsvWriter } from "cap:csv";
export { CsvOptions, CsvRow, CsvParser, StreamingCsvReader, CsvWriteOptions, CsvWriter } from "cap:csv";
pub type FormatterOptions = CsvWriteOptions;
pub type CsvFormatterStream = CsvWriter;
pub type ParserOptions = CsvOptions;
pub type CsvParserStream = StreamingCsvReader;
pub fn format(alloc: std.mem.Allocator, opts: FormatterOptions): CsvFormatterStream { return CsvWriter.init(alloc, opts); }
pub fn write(alloc: std.mem.Allocator, rows: []const []const []const u8, opts: FormatterOptions): ([]u8)! {
    let w = CsvWriter.init(alloc, opts); defer w.deinit();
    for (r of rows) try w.writeRow(r); return w.toOwnedSlice();
}
pub fn writeToStream(alloc: std.mem.Allocator, rows: []const []const []const u8, opts: FormatterOptions): ([]u8)! { return write(alloc, rows, opts); }
pub fn writeToBuffer(alloc: std.mem.Allocator, rows: []const []const []const u8, opts: FormatterOptions): ([]u8)! { return write(alloc, rows, opts); }
pub fn writeToString(alloc: std.mem.Allocator, rows: []const []const []const u8, opts: FormatterOptions): ([]u8)! { return write(alloc, rows, opts); }
pub fn writeToPath(alloc: std.mem.Allocator, path: []const u8, rows: []const []const []const u8, opts: FormatterOptions): !void { const out = try write(alloc, rows, opts); defer unsafe { alloc.free(out); } writeFileSync(path, out); }
pub fn parse(alloc: std.mem.Allocator, opts: ParserOptions): CsvParserStream { return StreamingCsvReader.init(alloc, opts); }
pub fn parseString(alloc: std.mem.Allocator, input: []const u8, opts: ParserOptions): ([]CsvRow)! { return CsvParser.parseAll(alloc, input, opts); }
pub fn parseStream(alloc: std.mem.Allocator, input: []const u8, opts: ParserOptions): ([]CsvRow)! { return CsvParser.parseAll(alloc, input, opts); }
pub fn parseFile(alloc: std.mem.Allocator, path: []const u8, opts: ParserOptions): ([]CsvRow)! { const data = readFileSync(path); return CsvParser.parseAll(alloc, data, opts); }
