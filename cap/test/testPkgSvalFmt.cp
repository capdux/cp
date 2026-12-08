// Regression test for packages/sval-fmt (1:1 port of crates.io/sval_fmt@2.22.0)

import {
    SvalValue,
    Token,
    TokenKind,
    Tag,
    Label,
    Index,
    RecordField,
    MapEntry,
    NUMBER,
} from "../../packages/sval/src/index.cp";
import {
    ATOM,
    PUNCT,
    IDENT,
    TEXT,
    WS,
    isFmtTag,
    fmtTagKindName,
    FmtResult,
    PlainWrite,
    RecordingTokenWrite,
    ToFmt,
    StreamTextWriter,
    streamToString,
    streamToBuf,
    streamTokensToString,
    streamTokensToTokenWrite,
    streamDebug,
    streamDisplay,
    streamDisplayStr,
    FmtWriter,
} from "../../packages/sval-fmt/src/index.cp";

const std = @import("std");

fn expectEq(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual=\"{s}\" expected=\"{s}\"\n", .{ actual, expected });
        return error.TestFailed;
    }
}

fn customDebugCb(ctx: *anyopaque, tw: *StreamTextWriter): FmtResult {
    * = ctx;
    const r1 = tw.writeStr("Point(");
    if (!r1.ok) return r1;
    const r2 = tw.writeStr("3, 4)");
    if (!r2.ok) return r2;
    return FmtResult.success();
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Tags verification
    if (!isFmtTag(ATOM) || !isFmtTag(PUNCT) || !isFmtTag(IDENT) || !isFmtTag(TEXT) || !isFmtTag(WS) || !isFmtTag(NUMBER)) {
        return error.TestFailed;
    }
    try expectEq(fmtTagKindName(ATOM), "atom");
    try expectEq(fmtTagKindName(PUNCT), "punct");
    try expectEq(fmtTagKindName(IDENT), "ident");
    try expectEq(fmtTagKindName(TEXT), "text");
    try expectEq(fmtTagKindName(WS), "ws");
    try expectEq(fmtTagKindName(NUMBER), "number");

    // 2. Primitives: null, bool, integers, text escaping
    {
        let r1 = streamToString(alloc, SvalValue.makeNull());
        defer r1.deinit();
        if (!r1.ok) return error.TestFailed;
        try expectEq(r1.asStr(), "()");

        let r2 = streamToString(alloc, SvalValue.makeBool(true));
        defer r2.deinit();
        try expectEq(r2.asStr(), "true");

        let r3 = streamToString(alloc, SvalValue.makeI32(-42));
        defer r3.deinit();
        try expectEq(r3.asStr(), "-42");

        let r4 = streamToString(alloc, SvalValue.makeU64(123456));
        defer r4.deinit();
        try expectEq(r4.asStr(), "123456");

        let r5 = streamToString(alloc, SvalValue.makeText("hello\n\"world\"\\t'x'"));
        defer r5.deinit();
        try expectEq(r5.asStr(), "\"hello\\n\\\"world\\\"\\\\t\\'x\\'\"");
    }

    // 3. ToFmt wrapper + streamToBuf
    {
        const tf = ToFmt.init(SvalValue.makeBool(false));
        let r = tf.toString(alloc);
        defer r.deinit();
        try expectEq(r.asStr(), "false");

        let buf: [64]u8 = undefined;
        const br = streamToBuf(alloc, SvalValue.makeText("abc"), &buf);
        if (!br.ok) return error.TestFailed;
        try expectEq(br.slice, "\"abc\"");
    }

    // 4. Structured SvalValues: Record, Seq, Map, Binary, Number
    {
        const v10 = SvalValue.makeI32(10);
        const v20 = SvalValue.makeI32(20);
        const fields: [2]RecordField = [
            RecordField { tag: null, label: Label.init("x"), value: &v10 },
            RecordField { tag: null, label: Label.init("y"), value: &v20 },
        ];
        const rec_val = SvalValue.makeRecord(Label.init("Point"), fields[0..2]);
        let r = streamToString(alloc, rec_val);
        defer r.deinit();
        if (!r.ok) return error.TestFailed;
        try expectEq(r.asStr(), "Point { x: 10, y: 20 }");
    }

    {
        const items: [2]SvalValue = [SvalValue.makeU8(1), SvalValue.makeU8(2)];
        let r = streamToString(alloc, SvalValue.makeSeq(items[0..2]));
        defer r.deinit();
        try expectEq(r.asStr(), "[1, 2]");
    }

    {
        const mk = SvalValue.makeText("k");
        const mv = SvalValue.makeI32(7);
        const entries: [1]MapEntry = [
            MapEntry { key: &mk, value: &mv },
        ];
        let r = streamToString(alloc, SvalValue.makeMap(entries[0..1]));
        defer r.deinit();
        try expectEq(r.asStr(), "{ \"k\": 7 }");
    }

    {
        const bin_bytes: [3]u8 = [10, 20, 30];
        let r = streamToString(alloc, SvalValue.makeBinary(bin_bytes[0..3]));
        defer r.deinit();
        try expectEq(r.asStr(), "[10, 20, 30]");
    }

    {
        // Tagged NUMBER text should format without quotes
        let r = streamToString(alloc, SvalValue.makeNumber("123.45"));
        defer r.deinit();
        try expectEq(r.asStr(), "123.45");
    }

    // 5. RecordingTokenWrite verifies token tags via token replay
    {
        let rec = RecordingTokenWrite.init(alloc);
        defer rec.deinit();
        const tup_tokens: [5]Token = [
            Token.makeContainer(TokenKind.TupleBegin, null, Label.init("Some"), null, 1),
            Token.makeTagged(TokenKind.TupleValueBegin, null, null, Index.init(0)),
            Token.makeI32(99),
            Token.makeTagged(TokenKind.TupleValueEnd, null, null, Index.init(0)),
            Token.makeTagged(TokenKind.TupleEnd, null, Label.init("Some"), null),
        ];
        const rr = streamTokensToTokenWrite(rec.asTokenWrite(), tup_tokens[0..5]);
        if (!rr.ok) return error.TestFailed;
        try expectEq(rec.asStr(), "Some(99)");
        if (rec.spans.items.len < 4) return error.TestFailed;
        if (!rec.spans.items[0].tag.eql(IDENT)) return error.TestFailed;
        try expectEq(rec.spanSlice(0), "Some");
        if (!rec.spans.items[2].tag.eql(NUMBER)) return error.TestFailed;
        try expectEq(rec.spanSlice(2), "99");
    }

    // 6. DebugToValue / DisplayToValue streaming into FmtWriter
    {
        let pw = PlainWrite.init(alloc);
        defer pw.deinit();
        let writer = FmtWriter.init(pw.asTokenWrite());
        let ds = writer.asStream();
        let dummy: u8 = 0;
        const sr = streamDebug(&ds, unsafe { @ptrCast(&dummy) }, customDebugCb);
        if (!sr.ok) return error.TestFailed;
        try expectEq(pw.asStr(), "\"Point(3, 4)\"");
    }

    {
        let pw = PlainWrite.init(alloc);
        defer pw.deinit();
        let writer = FmtWriter.init(pw.asTokenWrite());
        let ds = writer.asStream();
        const sr = streamDisplayStr(&ds, "hello display");
        if (!sr.ok) return error.TestFailed;
        try expectEq(pw.asStr(), "\"hello display\"");
    }

    std.debug.print("testPkgSvalFmt: ALL PASS\n", .{});
}
