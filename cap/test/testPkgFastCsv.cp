import { remove } from "cap:fs";
import {
    format,
    write,
    writeToString,
    writeToBuffer,
    writeToPath,
    parse,
    parseString,
    parseFile,
    CsvRow,
    FormatterOptions,
    ParserOptions,
} from "../../packages/fast-csv/src/index.cp";
const std = @import("std");

fn testFormatAndWrite(alloc: std.mem.Allocator): !void {
    let f = format(alloc, FormatterOptions{ use_crlf: false });
    defer f.deinit();
    const r1: [2][]const u8 = ["name", "city"];
    const r2: [2][]const u8 = ["Alice", "New York, NY"];
    try f.writeRow(&r1);
    try f.writeRow(&r2);
    try std.testing.expectEqualStrings("name,city\nAlice,\"New York, NY\"\n", f.slice());

    const a1: [2][]const u8 = ["a", "b"];
    const a2: [2][]const u8 = ["1", "2"];
    const rows: [2][]const []const u8 = [&a1, &a2];
    const s = try writeToString(alloc, &rows, FormatterOptions{ use_crlf: false });
    defer alloc.free(s);
    try std.testing.expectEqualStrings("a,b\n1,2\n", s);

    const buf = try writeToBuffer(alloc, &rows, FormatterOptions{ use_crlf: false });
    defer alloc.free(buf);
    try std.testing.expectEqualStrings(s, buf);

    const w = try write(alloc, &rows, FormatterOptions{ use_crlf: false });
    defer alloc.free(w);
    try std.testing.expectEqualStrings(s, w);

    const parsed = try parseString(alloc, s, ParserOptions.defaults());
    defer CsvRow.freeRows(alloc, parsed);
    try std.testing.expectEqual(@as(usize, 2), parsed.len);
    try std.testing.expectEqualStrings("a", parsed[0].get(0).?);
    try std.testing.expectEqualStrings("2", parsed[1].get(1).?);
}

fn testFileAndStream(alloc: std.mem.Allocator): !void {
    const path = "/tmp/test_fast_csv_demo.csv";
    const f1: [2][]const u8 = ["k", "v"];
    const f2: [2][]const u8 = ["hello", "world"];
    const rows: [2][]const []const u8 = [&f1, &f2];
    try writeToPath(alloc, path, &rows, FormatterOptions{ use_crlf: false });
    defer remove(path);

    const parsed = try parseFile(alloc, path, ParserOptions.defaults());
    defer CsvRow.freeRows(alloc, parsed);
    try std.testing.expectEqual(@as(usize, 2), parsed.len);
    try std.testing.expectEqualStrings("world", parsed[1].get(1).?);

    let p = parse(alloc, ParserOptions.defaults());
    defer p.deinit();
    const s1 = try p.feed("x,y\n10,");
    defer CsvRow.freeRows(alloc, s1);
    const s2 = try p.feed("20\n");
    defer CsvRow.freeRows(alloc, s2);
    const s3 = try p.finish();
    defer CsvRow.freeRows(alloc, s3);
    try std.testing.expectEqual(@as(usize, 1), s1.len);
    try std.testing.expectEqual(@as(usize, 1), s2.len);
    try std.testing.expectEqualStrings("20", s2[0].get(1).?);
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testFormatAndWrite(alloc);
    try testFileAndStream(alloc);
}
