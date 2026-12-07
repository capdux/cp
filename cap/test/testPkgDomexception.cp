// Tests for domexception (npm/domexception@4.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DOMException,
    DOMExceptionName,
    GlobalScope,
    INDEX_SIZE_ERR,
    NOT_FOUND_ERR,
    SYNTAX_ERR,
    ABORT_ERR,
    DATA_CLONE_ERR,
    codeForName,
    nameForCode,
    constantNameForCode,
    descriptionForName,
    isStandardErrorName,
    isExposedIn,
    abortError,
    notFoundError,
    syntaxError,
    encodingError,
} from "domexception";

test("domexception: defaults and legacy code resolution", () => {
    const def = DOMException.init(null, null);
    expect(std.mem.eql(u8, def.name, "Error")).toBe(true);
    expect(std.mem.eql(u8, def.message, "")).toBe(true);
    expect(def.code).toBe(0);
    expect(def.hasLegacyCode()).toBe(false);
    expect(std.mem.eql(u8, def.toStringTag(), "DOMException")).toBe(true);

    const nf = DOMException.init("missing node", "NotFoundError");
    expect(nf.code).toBe(NOT_FOUND_ERR);
    expect(nf.hasLegacyCode()).toBe(true);
    expect(std.mem.eql(u8, nf.constantName().?, "NOT_FOUND_ERR")).toBe(true);

    expect(codeForName("IndexSizeError")).toBe(INDEX_SIZE_ERR);
    expect(codeForName("SyntaxError")).toBe(SYNTAX_ERR);
    expect(codeForName("AbortError")).toBe(ABORT_ERR);
    expect(codeForName("DataCloneError")).toBe(DATA_CLONE_ERR);
    expect(codeForName("EncodingError")).toBe(0);
    expect(codeForName("CustomError")).toBe(0);

    expect(std.mem.eql(u8, nameForCode(20).?, "AbortError")).toBe(true);
    expect(nameForCode(99) == null).toBe(true);
    expect(std.mem.eql(u8, constantNameForCode(16).?, "VALIDATION_ERR")).toBe(true);
    expect(isStandardErrorName("NotAllowedError")).toBe(true);
    expect(isStandardErrorName("MadeUpError")).toBe(false);
    expect(descriptionForName("TimeoutError") != null).toBe(true);
});

test("domexception: formatting, constructors, and WebIDL exposure", () => {
    const alloc = std.testing.allocator;

    const e1 = abortError("The operation was aborted");
    expect(e1.code).toBe(ABORT_ERR);
    const s1 = try e1.toString(alloc);
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "AbortError: The operation was aborted")).toBe(true);

    const e2 = notFoundError("");
    const s2 = try e2.toString(alloc);
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "NotFoundError")).toBe(true);

    const e3 = DOMException.fromCode(SYNTAX_ERR, "bad selector");
    expect(e3.eql(syntaxError("bad selector"))).toBe(true);

    const e4 = encodingError("invalid utf8");
    expect(e4.code).toBe(0);
    expect(std.mem.eql(u8, e4.name, "EncodingError")).toBe(true);

    const conv = try DOMException.conversionError(alloc, null);
    defer alloc.free(conv);
    expect(std.mem.eql(u8, conv, "The provided value is not of type 'DOMException'.")).toBe(true);

    const scopes_ok: [1]GlobalScope = [.Worker];
    const scopes_no: [1]GlobalScope = [.Other];
    expect(isExposedIn(&scopes_ok)).toBe(true);
    expect(isExposedIn(&scopes_no)).toBe(false);
});
