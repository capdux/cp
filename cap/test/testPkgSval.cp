// cap/test/testPkgSval.cp — Tests for sval package
import {
    Tag,
    Label,
    Index,
    RUST_OPTION_SOME,
    RUST_OPTION_NONE,
    RUST_UNIT,
    NUMBER,
    CONSTANT_SIZE,
    VALUE_IDENT,
    VALUE_OFFSET,
    isValidNumber,
    TokenKind,
    TokenBuf,
    StreamCaps,
    tokenBufStream,
    SvalValue,
    MapEntry,
    RecordField,
    StreamValidator,
    TextAccumulator,
    BinaryAccumulator,
    OwnedTokenBuf,
    stream,
    streamComputed,
    streamDuration,
    streamIpv4,
    streamOptionI64,
    streamResultStr,
    streamRangeI64,
    streamChar,
} from "sval";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Tag, Label, Index semantics
    const custom_tag = Tag.init("MY_CUSTOM_TAG");
    assertTrue(custom_tag.eql(Tag.init("MY_CUSTOM_TAG")));
    assertTrue(!custom_tag.eql(NUMBER));
    assertTrue(RUST_OPTION_SOME.eql(RUST_OPTION_SOME));

    const lbl = Label.ident("field_a");
    assertTrue(lbl.eqlStr("field_a"));
    assertTrue(lbl.asStaticStr() != null);
    assertTrue(lbl.tag() != null && lbl.tag().?.eql(VALUE_IDENT));

    const idx = Index.offset(3);
    assertTrue(idx.toUsize().? == 3);
    assertTrue(idx.tag() != null && idx.tag().?.eql(VALUE_OFFSET));

    // 2. Number grammar validation
    assertTrue(isValidNumber("42"));
    assertTrue(isValidNumber("-123.456e+7"));
    assertTrue(isValidNumber("+0.5E-2"));
    assertTrue(!isValidNumber(""));
    assertTrue(!isValidNumber("12."));
    assertTrue(!isValidNumber("abc"));

    // 3. Full stream recording + StreamValidator
    let buf = TokenBuf.init(alloc);
    defer buf.deinit();
    let raw_stream = tokenBufStream(&buf, StreamCaps.full());
    let validator = StreamValidator.init(&raw_stream);
    let vs = validator.asStream();

    const v_age = SvalValue.makeI64(30);
    const v_name = SvalValue.makeText("Alice");
    const fields: [2]RecordField = [
        RecordField { tag: null, label: Label.ident("name"), value: &v_name },
        RecordField { tag: null, label: Label.ident("age"), value: &v_age },
    ];
    const rec = SvalValue.makeRecord(Label.ident("User"), fields[0..]);
    const r1 = stream(&vs, rec);
    assertTrue(r1.ok);
    assertTrue(validator.isComplete());
    assertTrue(buf.len() > 5);

    // 4. Minimal stream fallback (record -> map -> seq of 2-tuples)
    let min_buf = TokenBuf.init(alloc);
    defer min_buf.deinit();
    let min_stream = tokenBufStream(&min_buf, StreamCaps.minimal());
    const r2 = streamComputed(&min_stream, rec);
    assertTrue(r2.ok);
    assertTrue(min_buf.asSlice()[0].kind == TokenKind.SeqBegin);

    // 5. OwnedTokenBuf + replay + primitive adapters
    let owned = OwnedTokenBuf.init(alloc);
    defer owned.deinit();
    let os = owned.asStream();
    assertTrue(streamDuration(&os, 12, 345_000_000).ok);
    assertTrue(owned.len() > 4);

    let ip_buf = TokenBuf.init(alloc);
    defer ip_buf.deinit();
    let ip_s = tokenBufStream(&ip_buf, StreamCaps.full());
    const lo_ip: [4]u8 = [127, 0, 0, 1];
    assertTrue(streamIpv4(&ip_s, lo_ip).ok);

    let opt_buf = TokenBuf.init(alloc);
    defer opt_buf.deinit();
    let opt_s = tokenBufStream(&opt_buf, StreamCaps.full());
    assertTrue(streamOptionI64(&opt_s, 99).ok);
    assertTrue(streamOptionI64(&opt_s, null).ok);
    assertTrue(streamResultStr(&opt_s, true, "ok").ok);
    assertTrue(streamRangeI64(&opt_s, 0, 10).ok);
    assertTrue(streamChar(&opt_s, 'A').ok);

    // 6. Text & Binary accumulators
    let ta = TextAccumulator.init(alloc);
    defer ta.deinit();
    assertTrue(ta.begin(10).ok);
    assertTrue(ta.pushFragment("hello ").ok);
    assertTrue(ta.pushFragment("sval").ok);
    assertTrue(ta.end().ok);
    assertTrue(std.mem.eql(u8, ta.asStr(), "hello sval"));

    let ba = BinaryAccumulator.init(alloc);
    defer ba.deinit();
    assertTrue(ba.begin(4).ok);
    const b1: [2]u8 = [1, 2];
    const b2: [2]u8 = [3, 4];
    assertTrue(ba.pushFragment(b1[0..]).ok);
    assertTrue(ba.pushFragment(b2[0..]).ok);
    assertTrue(ba.end().ok);
    assertTrue(ba.len() == 4);

    std.debug.print("testPkgSval: ALL PASS\n", .{});
}
