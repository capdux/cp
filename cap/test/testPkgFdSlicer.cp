// Tests for fd-slicer (npm/fd-slicer@1.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { open, close, O_RDWR, O_CREAT, O_TRUNC } from "cap:sys";
import {
    FdSlicerError,
    SlicerOptions,
    StreamOptions,
    createFromFd,
    createFromBuffer,
} from "fd-slicer";

test("fd-slicer: BufferSlicer read/write and chunked streams", () => {
    let raw: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let slicer = createFromBuffer(&raw, SlicerOptions{ max_chunk_size: 4 });

    let ws = slicer.createWriteStream(StreamOptions{ start: 2, end: 12 });
    const w1 = try ws.writeChunk("hello");
    const w2 = try ws.writeChunk("world");
    expect(w1).toBe(5);
    expect(w2).toBe(5);
    expect(ws.bytes_written).toBe(10);
    expect(ws.progress_count).toBe(2);

    let overflow_err = false;
    * = ws.writeChunk("!") catch { overflow_err = true; };
    expect(overflow_err).toBe(true);
    expect(ws.destroyed).toBe(true);

    let rs = slicer.createReadStream(StreamOptions{ start: 2, end: 12 });
    const c1 = rs.readChunk().?;
    const c2 = rs.readChunk().?;
    const c3 = rs.readChunk().?;
    expect(std.mem.eql(u8, c1, "hell")).toBe(true);
    expect(std.mem.eql(u8, c2, "owor")).toBe(true);
    expect(std.mem.eql(u8, c3, "ld")).toBe(true);
    expect(rs.readChunk() == null).toBe(true);

    slicer.ref();
    try slicer.unref();
    let bad_unref = false;
    slicer.unref() catch { bad_unref = true; };
    expect(bad_unref).toBe(true);
});

test("fd-slicer: FdSlicer byte-range read/write with autoClose refcount", () => {
    const alloc = std.testing.allocator;
    const tmp_path = "/tmp/cp_test_fd_slicer_b35n.bin";
    const fd = try open(tmp_path, O_RDWR | O_CREAT | O_TRUNC, 0o644);
    let slicer = createFromFd(fd, SlicerOptions{ auto_close: true });

    let ws = slicer.createWriteStream(StreamOptions{ start: 0, end: 11 });
    expect(slicer.ref_count).toBe(1);
    const written = try ws.writeChunk("0123456789!");
    expect(written).toBe(11);

    let rs = slicer.createReadStream(StreamOptions{ start: 3, end: 8, high_water_mark: 3 });
    expect(slicer.ref_count).toBe(2);
    const data = try rs.readAll(alloc);
    defer alloc.free(data);
    expect(std.mem.eql(u8, data, "34567")).toBe(true);
    expect(slicer.ref_count).toBe(1);
    expect(slicer.closed).toBe(false);

    ws.finish();
    expect(slicer.ref_count).toBe(0);
    expect(slicer.closed).toBe(true);
});
