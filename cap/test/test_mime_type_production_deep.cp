// Source: cp/cap/test/test_mime_type_production_deep.cp
const std = @import("std");
import { test, expect_eq } from "cap:test";
import cap from "cap";
import { Category, classifyMime, byExtension, byPath } from "cap:mime";

test("mime_type: classifyMime with charset parameters & case insensitivity", () => {
    expect_eq(classifyMime("application/json; charset=utf-8") == .json, true);
    expect_eq(classifyMime("TEXT/HTML; charset=UTF-8") == .html, true);
    expect_eq(classifyMime("application/wasm") == .wasm, true);
    expect_eq(classifyMime("application/octet-stream") == .other, true);
    expect_eq(classifyMime("image/png") == .image, true);
    expect_eq(classifyMime("invalid") == .none, true);
});

test("mime_type: Category predicates (isCode, isTextLike, autosetFilename)", () => {
    expect_eq(Category.javascript.isCode(), true);
    expect_eq(Category.wasm.isCode(), true);
    expect_eq(Category.wasm.isTextLike(), false);
    expect_eq(Category.css.isTextLike(), true);
    expect_eq(Category.other.autosetFilename(), true);
    expect_eq(Category.image.autosetFilename(), false);
});

test("mime_type: byExtension handles leading dot & uppercase", () => {
    expect_eq(std.mem.eql(u8, byExtension(".JS").?, "text/javascript; charset=utf-8"), true);
    expect_eq(std.mem.eql(u8, byExtension("woff2").?, "font/woff2"), true);
    expect_eq(byExtension("unknown_ext_xyz") == null, true);
});

test("mime_type: byPath handles nested paths & dotless filenames", () => {
    expect_eq(std.mem.eql(u8, byPath("/v1.2/static/logo.svg").?, "image/svg+xml"), true);
    expect_eq(byPath("/v1.2/no_extension") == null, true);
});

test("mime_type: cap.mime_type dynamic mount", () => {
    const ct = cap.mime.byExtension("wasm").?;
    expect_eq(cap.mime.classifyMime(ct) == Category.wasm, true);
});
