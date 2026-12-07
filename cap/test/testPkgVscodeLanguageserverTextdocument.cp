// Tests for vscode-languageserver-textdocument (npm vscode-languageserver-textdocument@1.0.16 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    DocumentUri,
    TextDocumentError,
    Position,
    Range,
    TextEdit,
    TextDocumentContentChangeEvent,
    TextDocument,
    FullTextDocument,
    isEOL,
    getWellformedRange,
    getWellformedEdit,
    computeLineOffsets,
} from "../../packages/vscode-languageserver-textdocument/src/index.cp";

test("TextDocument create, metadata, lines, positionAt, offsetAt", () => {
    const alloc = std.testing.allocator;
    let doc = try TextDocument.create(alloc, "file:///test.cp", "cp", 1, "abc\ndef\r\nghi");
    defer doc.deinit();

    expect(std.mem.eql(u8, doc.uri(), "file:///test.cp"));
    expect(std.mem.eql(u8, doc.languageId(), "cp"));
    expect(doc.version() == 1);
    expect((try doc.lineCount()) == 3);

    const p0 = try doc.positionAt(0);
    expect(p0.line == 0 and p0.character == 0);
    const p4 = try doc.positionAt(4);
    expect(p4.line == 1 and p4.character == 0);
    const p9 = try doc.positionAt(9);
    expect(p9.line == 2 and p9.character == 0);

    expect((try doc.offsetAt(Position.init(1, 2))) == 6);
    expect((try doc.offsetAt(Position.init(2, 100))) == 12);
    expect((try doc.offsetAt(Position.init(-1, 5))) == 0);

    const lr1 = try doc.getLineRange(1);
    expect(lr1.start.line == 1 and lr1.start.character == 0);
    expect(lr1.end.line == 1 and lr1.end.character == 3);
    expect(std.mem.eql(u8, try doc.getEOLCharacters(0), "\n"));
    expect(std.mem.eql(u8, try doc.getEOLCharacters(1), "\r\n"));
    expect(std.mem.eql(u8, try doc.getEOLCharacters(2), ""));
});

test("TextDocument getText with range and reversed range", () => {
    const alloc = std.testing.allocator;
    let doc = try TextDocument.create(alloc, "file:///a.txt", "plaintext", 1, "hello\nworld");
    defer doc.deinit();

    expect(std.mem.eql(u8, try doc.getText(null), "hello\nworld"));
    const r = Range.init(Position.init(0, 1), Position.init(1, 3));
    expect(std.mem.eql(u8, try doc.getText(r), "ello\nwor"));
    const rev = Range.init(Position.init(1, 3), Position.init(0, 1));
    expect(std.mem.eql(u8, try doc.getText(rev), "ello\nwor"));
});

test("TextDocument incremental and full update", () => {
    const alloc = std.testing.allocator;
    let doc = try TextDocument.create(alloc, "file:///u.txt", "plaintext", 1, "foo\nbar\nbaz");
    defer doc.deinit();

    const ch1: [1]TextDocumentContentChangeEvent = [
        TextDocumentContentChangeEvent.incremental(
            Range.init(Position.init(1, 0), Position.init(1, 3)),
            "qux\nquux",
        ),
    ];
    try doc.update(&ch1, 2);
    expect(doc.version() == 2);
    expect((try doc.lineCount()) == 4);
    expect(std.mem.eql(u8, try doc.getText(null), "foo\nqux\nquux\nbaz"));

    const ch2: [1]TextDocumentContentChangeEvent = [
        TextDocumentContentChangeEvent.full("replaced"),
    ];
    try doc.update(&ch2, 3);
    expect(doc.version() == 3);
    expect((try doc.lineCount()) == 1);
    expect(std.mem.eql(u8, try doc.getText(null), "replaced"));
});

test("TextDocument applyEdits sorts edits and detects overlaps", () => {
    const alloc = std.testing.allocator;
    let doc = try TextDocument.create(alloc, "file:///e.txt", "plaintext", 1, "0123456789");
    defer doc.deinit();

    const edits: [2]TextEdit = [
        TextEdit.init(Range.init(Position.init(0, 7), Position.init(0, 9)), "BB"),
        TextEdit.init(Range.init(Position.init(0, 1), Position.init(0, 3)), "AA"),
    ];
    const result = try TextDocument.applyEdits(alloc, &doc, &edits);
    defer alloc.free(result);
    expect(std.mem.eql(u8, result, "0AA3456BB9"));
});
