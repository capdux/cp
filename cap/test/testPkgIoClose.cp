// Tests for io-close (crates.io/io-close@0.3.7)
const std = @import("std");
import { test, expect } from "cap:test";
import { exists, remove } from "cap:fs";
import {
    CloseError,
    ClosableFile,
    ClosableBufWriter,
    ClosableLineWriter,
    SinkCloser,
    closeRawFd,
    closeWriter,
    fs,
} from "io-close";

test("io-close: ClosableFile write, close, and double-close error", () => {
    const path = "/tmp/cp_test_io_close_file.txt";
    let f = try ClosableFile.create(path);
    try f.writeAll("hello io-close\n");
    try f.flush();
    expect(f.isClosed()).toBe(false);
    try f.close();
    expect(f.isClosed()).toBe(true);

    // Double close must report AlreadyClosed
    const second = f.close();
    expect(second == CloseError.AlreadyClosed).toBe(true);

    // Closing an invalid fd must report BadFileDescriptor
    const bad = closeRawFd(-1);
    expect(bad == CloseError.BadFileDescriptor).toBe(true);

    // Clean up temp file
    if (exists(path)) remove(path);
});

test("io-close: ClosableBufWriter, ClosableLineWriter, SinkCloser, and fs.write", () => {
    const path = "/tmp/cp_test_io_close_buf.txt";
    const file = try ClosableFile.create(path);
    let bw = ClosableBufWriter(ClosableFile, 32).init(file);
    try bw.writeAll("buffered ");
    try bw.writeAll("payload");
    expect(bw.buffered().len).toBe(16);
    try closeWriter(&bw);

    const path2 = "/tmp/cp_test_io_close_fs.txt";
    try fs.write(path2, "written via io-close fs.write");

    let sink = SinkCloser.init();
    let lw = ClosableLineWriter(SinkCloser, 64).init(sink);
    try lw.writeAll("line 1\nline 2");
    try lw.close();
    expect(lw.buf_writer.inner.closed).toBe(true);
    expect(lw.buf_writer.inner.bytes_written).toBe(13);

    if (exists(path)) remove(path);
    if (exists(path2)) remove(path2);
});
