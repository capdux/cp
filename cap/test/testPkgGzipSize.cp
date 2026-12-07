// Tests for gzip-size (npm/gzip-size@7.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { writeFileSync, remove } from "cap:fs";
import {
    GzipSizeOptions,
    GzipSizeStream,
    gzipSize,
    gzipSizeSync,
    gzipSizeFromFile,
    gzipSizeFromFileSync,
} from "gzip-size";

test("gzip-size: string, repetitive payload, and options", () => {
    const alloc = std.testing.allocator;

    // Empty input: gzipSize returns 0, gzipSizeSync returns valid empty gzip frame size (>= 20)
    expect(try gzipSize(alloc, "", null)).toBe(0);
    const empty_sync = try gzipSizeSync(alloc, "", null);
    expect(empty_sync >= 20).toBe(true);

    // Highly repetitive text compresses smaller than original
    const sample = "Lorem ipsum dolor sit amet, consectetur adipiscing elit. " ++
        "Lorem ipsum dolor sit amet, consectetur adipiscing elit. " ++
        "Lorem ipsum dolor sit amet, consectetur adipiscing elit. " ++
        "Lorem ipsum dolor sit amet, consectetur adipiscing elit. ";
    const best_sz = try gzipSizeSync(alloc, sample, null);
    const none_sz = try gzipSizeSync(alloc, sample, GzipSizeOptions { level: 0 });
    expect(best_sz > 0).toBe(true);
    expect(best_sz < sample.len).toBe(true);
    expect(best_sz < none_sz).toBe(true);
    expect(try gzipSize(alloc, sample, null)).toBe(best_sz);
});

test("gzip-size: stream accumulator and file helpers", () => {
    const alloc = std.testing.allocator;

    let st = GzipSizeStream.init(alloc, null);
    defer st.deinit();
    try st.write("hello world ");
    try st.write("hello world ");
    try st.write("hello world ");
    const streamed = try st.finish();
    const direct = try gzipSizeSync(alloc, "hello world hello world hello world ", null);
    expect(streamed).toBe(direct);
    expect(st.gzip_size).toBe(direct);

    const tmp_path = "/tmp/cp_test_gzip_size_fixture.txt";
    writeFileSync(tmp_path, "hello world hello world hello world ");
    defer remove(tmp_path);
    const file_sz = try gzipSizeFromFileSync(alloc, tmp_path, null);
    expect(file_sz).toBe(direct);
    const file_sz2 = try gzipSizeFromFile(alloc, tmp_path, null);
    expect(file_sz2).toBe(direct);
});
