// Tests for file-uri-to-path (npm file-uri-to-path@2.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    fileUriToPath,
    fileUriToPathWithSep,
    decodeUri,
    FileUriError,
} from "../../packages/file-uri-to-path/src/index.cp";

test("1. file-uri-to-path — POSIX paths & percent decoding", () => {
    const alloc = std.testing.allocator;

    const p1 = try fileUriToPathWithSep(alloc, "file:///path/to/file.txt", '/');
    defer alloc.free(p1);
    expect(std.mem.eql(u8, p1, "/path/to/file.txt")).toBe(true);

    const p2 = try fileUriToPathWithSep(alloc, "file://localhost/path/to/my%20file.txt", '/');
    defer alloc.free(p2);
    expect(std.mem.eql(u8, p2, "/path/to/my file.txt")).toBe(true);

    const p3 = try fileUriToPathWithSep(alloc, "file://server/share/file.txt", '/');
    defer alloc.free(p3);
    expect(std.mem.eql(u8, p3, "//server/share/file.txt")).toBe(true);
});

test("2. file-uri-to-path — Windows drive letters, pipe notation & UNC", () => {
    const alloc = std.testing.allocator;

    const w1 = try fileUriToPathWithSep(alloc, "file:///C:/Users/test/file.txt", '\\');
    defer alloc.free(w1);
    expect(std.mem.eql(u8, w1, "C:\\Users\\test\\file.txt")).toBe(true);

    const w2 = try fileUriToPathWithSep(alloc, "file:///c|/tmp/test.txt", '\\');
    defer alloc.free(w2);
    expect(std.mem.eql(u8, w2, "c:\\tmp\\test.txt")).toBe(true);

    const w3 = try fileUriToPathWithSep(alloc, "file://host.example.com/share/a/b.txt", '\\');
    defer alloc.free(w3);
    expect(std.mem.eql(u8, w3, "\\\\host.example.com\\share\\a\\b.txt")).toBe(true);
});

test("3. file-uri-to-path — error handling & decodeUri reserved chars", () => {
    const alloc = std.testing.allocator;

    const err1 = fileUriToPath(alloc, "http://example.com/foo");
    expect(err1 == FileUriError.InvalidFileUri).toBe(true);

    const err2 = fileUriToPath(alloc, "file://");
    expect(err2 == FileUriError.InvalidFileUri).toBe(true);

    const err3 = fileUriToPath(alloc, "file:///bad%2");
    expect(err3 == FileUriError.MalformedUri).toBe(true);

    const decoded = try decodeUri(alloc, "a%20b%2Fc%3Fd");
    defer alloc.free(decoded);
    expect(std.mem.eql(u8, decoded, "a b%2Fc%3Fd")).toBe(true);
});
