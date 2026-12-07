// Tests for rw (npm/rw@1.3.3)
const std = @import("std");
import { exists, remove } from "cap:fs";
import {
    ReadOptions,
    WriteOptions,
    RwError,
    Decoder,
    encode,
    readFileSync,
    writeFileSync,
    readFile,
    writeFile,
    resolveDashRead,
    resolveDashWrite,
    dashReadFileSync,
    dashWriteFileSync,
} from "rw";

let read_cb_ok: bool = false;
let write_cb_ok: bool = false;

fn onRead(err_val: RwError?, data: ([]u8)?) {
    if (err_val == null) {
        if (d := data) {
            read_cb_ok = std.mem.eql(u8, d, "hello rw!");
            std.heap.page_allocator.free(d);
        }
    }
}

fn onWrite(err_val: RwError?) {
    write_cb_ok = err_val == null;
}

pub fn main(): !void {
    const allocator: std.mem.Allocator = std.heap.page_allocator;
    const tmp_path = "/tmp/cp_test_rw_file.txt";
    if (exists(tmp_path)) remove(tmp_path);

    // 1. Dash path resolution
    try std.testing.expectEqualStrings("/dev/stdin", resolveDashRead("-"));
    try std.testing.expectEqualStrings("/dev/stdout", resolveDashWrite("-"));
    try std.testing.expectEqualStrings("foo.txt", resolveDashRead("foo.txt"));
    try std.testing.expectEqualStrings("bar.txt", resolveDashWrite("bar.txt"));

    // 2. Decoder & encode helpers
    let decoder = Decoder.init(.Utf8);
    defer decoder.deinit(allocator);
    try decoder.push(allocator, "ab");
    try decoder.push(allocator, "cd");
    const joined = try decoder.value(allocator);
    defer allocator.free(joined);
    try std.testing.expectEqualStrings("abcd", joined);

    const enc = try encode(allocator, "xyz", WriteOptions{ encoding: .Utf8 });
    defer allocator.free(enc);
    try std.testing.expectEqualStrings("xyz", enc);

    // 3. writeFileSync & readFileSync + append mode
    try writeFileSync(tmp_path, "hello ", WriteOptions{ encoding: .Utf8 });
    try writeFileSync(tmp_path, "rw!", WriteOptions{ encoding: .Utf8, flag: "a" });
    const content = try readFileSync(allocator, tmp_path, ReadOptions{ encoding: .Utf8 });
    defer allocator.free(content);
    try std.testing.expectEqualStrings("hello rw!", content);

    // 4. dashReadFileSync & dashWriteFileSync on regular path
    const dash_content = try dashReadFileSync(allocator, tmp_path, ReadOptions{});
    defer allocator.free(dash_content);
    try std.testing.expectEqualStrings("hello rw!", dash_content);
    try dashWriteFileSync(tmp_path, "hello rw!", WriteOptions{});

    // 5. Callback wrappers
    write_cb_ok = false;
    read_cb_ok = false;
    writeFile(tmp_path, "hello rw!", WriteOptions{}, &onWrite);
    readFile(allocator, tmp_path, ReadOptions{}, &onRead);
    try std.testing.expect(write_cb_ok);
    try std.testing.expect(read_cb_ok);

    // 6. Error handling for missing file and directory
    try std.testing.expectError(RwError.FileNotFound, readFileSync(allocator, "/tmp/cp_test_rw_nonexistent_99999", ReadOptions{}));
    try std.testing.expectError(RwError.IsDir, readFileSync(allocator, "/tmp", ReadOptions{}));

    remove(tmp_path);
}
