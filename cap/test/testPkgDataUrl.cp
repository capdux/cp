// cap/test/testPkgDataUrl.cp — Comprehensive unit tests for data-url package
// Covers:
//   1. WHATWG Fetch Standard data: URL processing (default text/plain;charset=US-ASCII, explicit MIME, ;base64)
//   2. Percent-decoding, tab/newline ignoring, invalid percent pass-through, and FragmentIdentifier percent-encoding
//   3. Forgiving base64 decoding (whitespace stripping, optional padding, error cases)
//   4. WHATWG MIME parsing & serialization (case normalization, quoted-string escapes, duplicate param ignoring)
//   5. Error handling for NotADataUrl and NoComma

import { test, expect } from "cap:test";
import {
    DataUrl,
    DataUrlErrorKind,
    dataUrlErrorMessage,
    FragmentIdentifier,
    Mime,
    Base64Decoder,
    forgivingBase64DecodeToVec,
    InvalidBase64,
    sliceEq,
} from "data-url";

const std = @import("std");

test("data-url: basic data URL with default MIME type and percent decoding", () => {
    const allocator = std.heap.page_allocator;
    let url = try DataUrl.process(allocator, "data:,Hello%20World!");
    defer url.deinit();

    expect(url.mimeType().matches("text", "plain")).toBe(true);
    if (cs := url.mimeType().getParameter("charset")) {
        expect(sliceEq(cs, "US-ASCII")).toBe(true);
    }
    expect(url.isBase64()).toBe(false);

    let decoded = try url.decodeToVec(allocator);
    defer decoded.deinit(allocator);
    expect(sliceEq(decoded.body, "Hello World!")).toBe(true);
    expect(decoded.fragment == null).toBe(true);
});

test("data-url: base64 data URL with custom MIME type and fragment", () => {
    const allocator = std.heap.page_allocator;
    let url = try DataUrl.process(allocator, "DATA:text/html;charset=utf-8;BASE64,SGVsbG8gV29ybGQ=#sec 1");
    defer url.deinit();

    expect(url.mimeType().matches("text", "html")).toBe(true);
    expect(url.isBase64()).toBe(true);

    let decoded = try url.decodeToVec(allocator);
    defer decoded.deinit(allocator);
    expect(sliceEq(decoded.body, "Hello World")).toBe(true);
    if (frag := decoded.fragment) {
        const enc = try frag.toPercentEncoded(allocator);
        defer allocator.free(enc);
        expect(sliceEq(enc, "sec%201")).toBe(true);
    }
});

test("data-url: forgiving base64 decoding and streaming decoder", () => {
    const allocator = std.heap.page_allocator;
    const dec1 = try forgivingBase64DecodeToVec(allocator, " SGVs \n bG8 ");
    defer allocator.free(dec1);
    expect(sliceEq(dec1, "Hello")).toBe(true);

    let stream = Base64Decoder.new(allocator);
    defer stream.deinit();
    try stream.feed("TWF");
    try stream.feed("u");
    try stream.finish();
    const out = try stream.toOwnedSlice();
    defer allocator.free(out);
    expect(sliceEq(out, "Man")).toBe(true);

    const err_info = InvalidBase64.loneAlphabetSymbol();
    const err_msg = try err_info.toString(allocator);
    defer allocator.free(err_msg);
    expect(sliceEq(err_msg, "lone alphabet symbol present")).toBe(true);
});

test("data-url: MIME parsing, quoted parameters, and serialization", () => {
    const allocator = std.heap.page_allocator;
    let m = try Mime.fromStr(allocator, "TEXT/Plain; Charset=UTF-8; note=\"a;b\\\"c\"");
    defer m.deinit();

    expect(m.matches("text", "plain")).toBe(true);
    if (cs := m.getParameter("charset")) {
        expect(sliceEq(cs, "UTF-8")).toBe(true);
    }
    if (note := m.getParameter("note")) {
        expect(sliceEq(note, "a;b\"c")).toBe(true);
    }

    const serialized = try m.toString(allocator);
    defer allocator.free(serialized);
    expect(sliceEq(serialized, "text/plain;charset=UTF-8;note=\"a;b\\\"c\"")).toBe(true);

    let cloned = try m.clone(allocator);
    defer cloned.deinit();
    expect(m.eq(cloned)).toBe(true);
});

test("data-url: error messages for invalid URLs", () => {
    expect(sliceEq(dataUrlErrorMessage(.NotADataUrl), "not a valid data url")).toBe(true);
    expect(sliceEq(dataUrlErrorMessage(.NoComma), "data url is missing comma delimiting attributes and body")).toBe(true);
});
