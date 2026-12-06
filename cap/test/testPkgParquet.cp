// Integration tests for @cap/parquet — Apache Arrow Parquet native Rust C-ABI wrapper

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    inspectFile,
    readRowsJson,
    writeSampleFile,
} from "@cap/parquet";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/parquet — version, writeSampleFile, inspectFile & readRowsJson round-trip", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "parquet-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const sample_path = "temp/test_pkg_parquet_sample.parquet";
    cwd.deleteFile(io, sample_path) catch {};
    defer cwd.deleteFile(io, sample_path) catch {};

    writeSampleFile(sample_path)?;

    const meta_json = inspectFile(alloc, sample_path)?;
    defer alloc.free(meta_json);

    expect(std.mem.indexOf(u8, meta_json, "\"num_rows\":3") != null).toBe(true);
    expect(std.mem.indexOf(u8, meta_json, "\"num_row_groups\":1") != null).toBe(true);
    expect(std.mem.indexOf(u8, meta_json, "\"name\":\"id\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, meta_json, "\"name\":\"score\"") != null).toBe(true);

    const rows_json = readRowsJson(alloc, sample_path, 0)?;
    defer alloc.free(rows_json);

    expect(std.mem.indexOf(u8, rows_json, "\"alice\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, rows_json, "\"bob\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, rows_json, "\"carol\"") != null).toBe(true);

    const limited_json = readRowsJson(alloc, sample_path, 1)?;
    defer alloc.free(limited_json);

    expect(std.mem.indexOf(u8, limited_json, "\"alice\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, limited_json, "\"bob\"") == null).toBe(true);
});
