// Tests for encoding-sniffer (npm/encoding-sniffer@1.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    getEncoding,
    decodeBuffer,
    labelToName,
    Sniffer,
    SnifferOptions,
    DecodeStream,
    ResultType,
} from "encoding-sniffer";

test("encoding-sniffer: BOM detection (UTF-8, UTF-16LE, UTF-16BE)", () => {
    const alloc = std.testing.allocator;

    const utf8_bom: [8]u8 = [0xef, 0xbb, 0xbf, 'h', 'e', 'l', 'l', 'o'];
    expect(std.mem.eql(u8, getEncoding(alloc, &utf8_bom, SnifferOptions {}), "UTF-8")).toBe(true);

    const utf16le_bom: [6]u8 = [0xff, 0xfe, 'h', 0x00, 'i', 0x00];
    expect(std.mem.eql(u8, getEncoding(alloc, &utf16le_bom, SnifferOptions {}), "UTF-16LE")).toBe(true);

    const utf16be_bom: [6]u8 = [0xfe, 0xff, 0x00, 'h', 0x00, 'i'];
    expect(std.mem.eql(u8, getEncoding(alloc, &utf16be_bom, SnifferOptions {}), "UTF-16BE")).toBe(true);
});

test("encoding-sniffer: meta charset, http-equiv content-type, XML declaration, and defaults", () => {
    const alloc = std.testing.allocator;

    const meta_charset = "<html><head><meta charset=\"utf-8\"></head></html>";
    expect(std.mem.eql(u8, getEncoding(alloc, meta_charset, SnifferOptions {}), "UTF-8")).toBe(true);

    const meta_http_equiv = "<html><head><meta http-equiv=\"Content-Type\" content=\"text/html; charset=koi8-r\"></head></html>";
    expect(std.mem.eql(u8, getEncoding(alloc, meta_http_equiv, SnifferOptions {}), "KOI8-R")).toBe(true);

    const meta_utf16 = "<meta charset=\"utf-16le\">";
    // WHATWG rule: UTF-16 in meta tag maps to UTF-8
    expect(std.mem.eql(u8, getEncoding(alloc, meta_utf16, SnifferOptions {}), "UTF-8")).toBe(true);

    const meta_x_user = "<meta charset=\"x-user-defined\">";
    // WHATWG rule: x-user-defined in meta tag maps to windows-1252
    expect(std.mem.eql(u8, getEncoding(alloc, meta_x_user, SnifferOptions {}), "windows-1252")).toBe(true);

    const xml_decl = "<?xml version=\"1.0\" encoding=\"iso-8859-2\"?><root/>";
    expect(std.mem.eql(u8, getEncoding(alloc, xml_decl, SnifferOptions {}), "ISO-8859-2")).toBe(true);

    const plain = "<html><body>No charset</body></html>";
    expect(std.mem.eql(u8, getEncoding(alloc, plain, SnifferOptions {}), "windows-1252")).toBe(true);

    const opts = SnifferOptions { default_encoding: "utf-8" };
    expect(std.mem.eql(u8, getEncoding(alloc, plain, opts), "UTF-8")).toBe(true);
});

test("encoding-sniffer: decodeBuffer, DecodeStream, labelToName, and Sniffer incremental write", () => {
    const alloc = std.testing.allocator;

    expect(std.mem.eql(u8, labelToName("  UTF8 ").?, "UTF-8")).toBe(true);
    expect(std.mem.eql(u8, labelToName("latin1").?, "windows-1252")).toBe(true);
    expect(std.mem.eql(u8, labelToName("tis-620").?, "windows-874")).toBe(true);
    expect(labelToName("unknown-encoding-xyz") == null).toBe(true);

    const utf8_with_bom: [8]u8 = [0xef, 0xbb, 0xbf, 'H', 'e', 'l', 'l', 'o'];
    const decoded = try decodeBuffer(alloc, &utf8_with_bom, SnifferOptions {});
    defer alloc.free(decoded);
    expect(std.mem.eql(u8, decoded, "Hello")).toBe(true);

    let stream = DecodeStream.init(alloc, SnifferOptions {});
    defer stream.deinit();
    try stream.write("<html><head><meta ");
    try stream.write("charset='utf-8'></head><body>Hi</body></html>");
    const streamed = try stream.flush();
    defer alloc.free(streamed);
    expect(std.mem.eql(u8, stream.currentEncoding(), "UTF-8")).toBe(true);
    expect(std.mem.indexOf(u8, streamed, "<body>Hi</body>") != null).toBe(true);

    let sniffer = Sniffer.init(alloc, SnifferOptions {});
    defer sniffer.deinit();
    sniffer.write("<!-- comment --><meta charset=utf-8>");
    expect(sniffer.result_type == ResultType.META_TAG).toBe(true);
    expect(std.mem.eql(u8, sniffer.encoding, "UTF-8")).toBe(true);
});
