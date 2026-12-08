// Type definitions for CP

import { readFileSync, writeFileSync } from "cap:fs";
import { CsvOptions, CsvRow, CsvParser, StreamingCsvReader, CsvWriteOptions, CsvWriter } from "cap:csv";
export fn format(alloc: std.mem.Allocator, opts: FormatterOptions): CsvFormatterStream;
export fn write(alloc: std.mem.Allocator, rows: &[]&[]&[]u8, opts: FormatterOptions): ![]u8;
export fn writeToStream(alloc: std.mem.Allocator, rows: &[]&[]&[]u8, opts: FormatterOptions): ![]u8;
export fn writeToBuffer(alloc: std.mem.Allocator, rows: &[]&[]&[]u8, opts: FormatterOptions): ![]u8;
export fn writeToString(alloc: std.mem.Allocator, rows: &[]&[]&[]u8, opts: FormatterOptions): ![]u8;
export fn writeToPath(alloc: std.mem.Allocator, path: &[]u8, rows: &[]&[]&[]u8, opts: FormatterOptions): !void;
export fn parse(alloc: std.mem.Allocator, opts: ParserOptions): CsvParserStream;
export fn parseString(alloc: std.mem.Allocator, input: &[]u8, opts: ParserOptions): ![]CsvRow;
export fn parseStream(alloc: std.mem.Allocator, input: &[]u8, opts: ParserOptions): ![]CsvRow;
export fn parseFile(alloc: std.mem.Allocator, path: &[]u8, opts: ParserOptions): ![]CsvRow;
