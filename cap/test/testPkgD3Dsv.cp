// Tests for d3-dsv (npm d3-dsv@3.0.2 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    IsoDate,
    AutoValue,
    pad,
    formatYear,
    formatDate,
    dsvFormat,
    csvParse,
    csvParseRows,
    csvFormat,
    csvFormatBody,
    csvFormatRows,
    csvFormatRow,
    csvFormatValue,
    tsvParse,
    tsvFormat,
    autoType,
    autoTypeValue,
} from "../../packages/d3-dsv/src/index.cp";

test("1. d3-dsv — csvParse & csvParseRows with quotes, escaped quotes & CRLF", () => {
    let alloc = std.testing.allocator;
    const text = "name,note,score\r\nAlice,\"hello, \"\"world\"\"\",95\r\nBob,\"line1\nline2\",88\r\n";

    let table = try csvParse(alloc, text);
    defer table.deinit();

    expect(table.columns.len).toBe(3);
    expect(std.mem.eql(u8, table.columns[0], "name")).toBe(true);
    expect(table.rows.len).toBe(2);
    expect(std.mem.eql(u8, table.rows[0].get("name") ?? "", "Alice")).toBe(true);
    expect(std.mem.eql(u8, table.rows[0].get("note") ?? "", "hello, \"world\"")).toBe(true);
    expect(std.mem.eql(u8, table.rows[1].get("note") ?? "", "line1\nline2")).toBe(true);

    let rows = try csvParseRows(alloc, "a,b\n1,2\n");
    defer rows.deinit();
    expect(rows.rows.len).toBe(2);
    expect(std.mem.eql(u8, rows.rows[1][1], "2")).toBe(true);
});

test("2. d3-dsv — csvFormat, csvFormatBody, tsvParse & custom delimiter", () => {
    let alloc = std.testing.allocator;

    let table = try csvParse(alloc, "k,v\na,\"x,y\"\nb,\"q\"\"z\"");
    defer table.deinit();

    let formatted = try csvFormat(alloc, table.rows, null);
    defer alloc.free(formatted);
    expect(std.mem.eql(u8, formatted, "k,v\na,\"x,y\"\nb,\"q\"\"z\"")).toBe(true);

    let body = try csvFormatBody(alloc, table.rows, null);
    defer alloc.free(body);
    expect(std.mem.eql(u8, body, "a,\"x,y\"\nb,\"q\"\"z\"")).toBe(true);

    let tsv_tbl = try tsvParse(alloc, "x\ty\n1\t2");
    defer tsv_tbl.deinit();
    let tsv_out = try tsvFormat(alloc, tsv_tbl.rows, null);
    defer alloc.free(tsv_out);
    expect(std.mem.eql(u8, tsv_out, "x\ty\n1\t2")).toBe(true);

    let psv = dsvFormat('|');
    let psv_val = try psv.formatValue(alloc, "a|b");
    defer alloc.free(psv_val);
    expect(std.mem.eql(u8, psv_val, "\"a|b\"")).toBe(true);
});

test("3. d3-dsv — formatDate, formatYear, pad & autoType", () => {
    let alloc = std.testing.allocator;

    let d1 = try formatDate(alloc, IsoDate{ .year = 2024, .month = 3, .day = 5 });
    defer alloc.free(d1);
    expect(std.mem.eql(u8, d1, "2024-03-05")).toBe(true);

    let d2 = try formatDate(alloc, IsoDate{
        .year = 2024,
        .month = 3,
        .day = 5,
        .hours = 9,
        .minutes = 4,
        .seconds = 7,
        .milliseconds = 12,
    });
    defer alloc.free(d2);
    expect(std.mem.eql(u8, d2, "2024-03-05T09:04:07.012Z")).toBe(true);

    let neg_y = try formatYear(alloc, -44);
    defer alloc.free(neg_y);
    expect(std.mem.eql(u8, neg_y, "-000044")).toBe(true);

    expect(autoTypeValue("") == .null_val).toBe(true);
    expect(autoTypeValue("true") == .boolean).toBe(true);
    expect(autoTypeValue("3.14") == .number).toBe(true);
    expect(autoTypeValue("NaN") == .nan_val).toBe(true);
    expect(autoTypeValue("2024-05-01T12:30Z") == .date).toBe(true);
    expect(autoTypeValue("hello") == .str).toBe(true);

    let tbl = try csvParse(alloc, "a,b,c\n42,true,");
    defer tbl.deinit();
    let typed = try autoType(alloc, tbl.rows[0]);
    defer alloc.free(typed);
    expect(typed.len).toBe(3);
    expect(typed[0].value == .number).toBe(true);
    expect(typed[1].value == .boolean).toBe(true);
    expect(typed[2].value == .null_val).toBe(true);
});
