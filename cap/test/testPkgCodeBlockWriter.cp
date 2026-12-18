// Tests for code-block-writer (npm code-block-writer@13.0.3 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    CodeBlockWriter,
    Options,
    WriterError,
    escapeForWithinString,
    getSpacesAndTabsCount,
    isOnlySpacesOrTabs,
} from "../../packages/code-block-writer/src/index.cp";

fn writeBody(w: *CodeBlockWriter): !void {
    * = try w.writeLine("const x = 1;");
    * = try w.write("return x;");
}

fn writeHanging(w: *CodeBlockWriter): !void {
    * = try w.writeLine("const sum = a");
    * = try w.write("+ b;");
}

test("1. code-block-writer — write, writeLine, block & toString", () => {
    const alloc = std.testing.allocator;
    let writer = try CodeBlockWriter.init(alloc, Options{
        indentNumberOfSpaces: 2,
        useSingleQuote: true,
    });
    defer writer.deinit();

    * = try writer.write("function foo()");
    * = try writer.block(writeBody);

    const out = try CodeBlockWriter.toString(*writer);
    const expected = "function foo() {\n  const x = 1;\n  return x;\n}";
    expect(std.mem.eql(u8, out, expected)).toBe(true);
    expect(writer.getLength()).toBe(expected.len);
    expect(CodeBlockWriter.endsWith(writer, "}")).toBe(true);
});

test("2. code-block-writer — quote, comments, hangingIndent & unsafeInsert", () => {
    const alloc = std.testing.allocator;
    let writer = try CodeBlockWriter.init(alloc, Options{
        indentNumberOfSpaces: 4,
        useSingleQuote: false,
    });
    defer writer.deinit();

    * = try writer.write("/* hello");
    expect(writer.isInComment()).toBe(true);
    * = try writer.closeComment();
    expect(writer.isInComment()).toBe(false);
    expect(CodeBlockWriter.endsWith(writer, "*/")).toBe(true);

    * = try writer.newLine();
    * = try writer.write("const s = ");
    * = try writer.quote("a\"b\nc");
    * = try writer.write(";");
    expect(writer.isInString()).toBe(false);

    * = try writer.unsafeInsert(0, "// header\n");
    const out = try CodeBlockWriter.toString(*writer);
    expect(std.mem.startsWith(u8, out, "// header\n/* hello */")).toBe(true);

    let w2 = try CodeBlockWriter.init(alloc, Options{ indentNumberOfSpaces: 2 });
    defer w2.deinit();
    * = try w2.hangingIndent(writeHanging);
    const out2 = try CodeBlockWriter.toString(*w2);
    expect(std.mem.eql(u8, out2, "const sum = a\n  + b;")).toBe(true);
});

test("3. code-block-writer — indentation helpers, escapeForWithinString & errors", () => {
    const alloc = std.testing.allocator;

    const escaped = try escapeForWithinString(alloc, "hi'there\nline2", '\'');
    defer alloc.free(escaped);
    expect(std.mem.eql(u8, escaped, "hi\\'there\\n\\\nline2")).toBe(true);

    const counts = getSpacesAndTabsCount("  \t ");
    expect(counts.spaces_count).toBe(3);
    expect(counts.tabs_count).toBe(1);
    expect(isOnlySpacesOrTabs(" \t ")).toBe(true);
    expect(isOnlySpacesOrTabs(" a ")).toBe(false);

    let writer = try CodeBlockWriter.init(alloc, Options{});
    defer writer.deinit();
    const neg_err = writer.setIndentationLevel(-1.0);
    expect(neg_err == WriterError.NegativeIndentation).toBe(true);
    const str_err = writer.setIndentationLevelText("abc");
    expect(str_err == WriterError.InvalidIndentationString).toBe(true);
    const pos_err = writer.unsafeInsert(99, "x");
    expect(pos_err == WriterError.PositionOutOfBounds).toBe(true);
});
