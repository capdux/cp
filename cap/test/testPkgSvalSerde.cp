// cap/test/testPkgSvalSerde.cp — Tests for sval-serde package
import {
    Label,
    Index,
    SvalValue,
    RecordField,
    MapEntry,
    Token,
    TokenKind,
    TokenBuf,
    StreamCaps,
    tokenBufStream,
} from "sval";
import {
    SerdeEventKind,
    SerdeEvent,
    SerdeEventLog,
    SerdeValue,
    SerdeField,
    SerdeMapEntry,
    ToSerialize,
    ToValue,
    serialize,
    serializeTokens,
    serializeToLog,
    stream,
    streamEvents,
    streamToTokenBuf,
    roundtripSerdeViaSval,
    serdeEventEql,
} from "sval-serde";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. sval -> serde primitives
    {
        let log = try serializeToLog(alloc, SvalValue.makeBool(true));
        defer log.deinit();
        assertTrue(log.len() == 1);
        assertTrue(serdeEventEql(log.items()[0], SerdeEvent.makeBool(true)));
    }
    {
        let log = try serializeToLog(alloc, SvalValue.makeI64(-42));
        defer log.deinit();
        assertTrue(log.len() == 1);
        assertTrue(log.items()[0].kind == SerdeEventKind.I64 and log.items()[0].i128_val == -42);
    }
    {
        let log = try serializeToLog(alloc, SvalValue.makeText("hello sval_serde"));
        defer log.deinit();
        assertTrue(log.len() == 1);
        assertTrue(log.items()[0].kind == SerdeEventKind.Str);
        assertTrue(std.mem.eql(u8, log.items()[0].str_val, "hello sval_serde"));
    }
    {
        let log = try serializeToLog(alloc, SvalValue.makeBinary("bin\x00\xff"));
        defer log.deinit();
        assertTrue(log.len() == 1);
        assertTrue(log.items()[0].kind == SerdeEventKind.Bytes);
        assertTrue(std.mem.eql(u8, log.items()[0].bytes_val, "bin\x00\xff"));
    }

    // 2. Multi-fragment text buffering & no-buffering rejection
    {
        const toks: [4]Token = [
            Token.makeTextBegin(5),
            Token.makeTextFragment("he"),
            Token.makeTextFragment("llo"),
            Token.empty(TokenKind.TextEnd),
        ];
        let log = SerdeEventLog.init(alloc);
        defer log.deinit();
        const err = serializeTokens(alloc, log.asSerializer(), toks[0..]);
        assertTrue(err.isOk());
        assertTrue(log.len() == 1);
        assertTrue(std.mem.eql(u8, log.items()[0].str_val, "hello"));

        let no_buf_ser = log.asSerializer();
        no_buf_ser.allow_buffering = false;
        const err2 = serializeTokens(alloc, no_buf_ser, toks[0..]);
        assertTrue(!err2.isOk());
    }

    // 3. sval Option::Some / Option::None / Unit / Record
    {
        const inner_v = SvalValue.makeU32(99);
        const some_v = SvalValue.makeSome(&inner_v);
        let log = try serializeToLog(alloc, some_v);
        defer log.deinit();
        assertTrue(log.len() == 3);
        assertTrue(log.items()[0].kind == SerdeEventKind.SomeBegin);
        assertTrue(log.items()[1].kind == SerdeEventKind.U32 and log.items()[1].u128_val == 99);
        assertTrue(log.items()[2].kind == SerdeEventKind.SomeEnd);
    }
    {
        const fv1 = SvalValue.makeI32(10);
        const fv2 = SvalValue.makeText("cp");
        const fields: [2]RecordField = [
            RecordField { tag: null, label: Label.init("x"), value: &fv1 },
            RecordField { tag: null, label: Label.init("name"), value: &fv2 },
        ];
        const rec = SvalValue.makeRecord(Label.init("Point"), fields[0..]);
        let log = try serializeToLog(alloc, rec);
        defer log.deinit();
        assertTrue(log.len() == 6);
        assertTrue(log.items()[0].kind == SerdeEventKind.StructBegin);
        assertTrue(std.mem.eql(u8, log.items()[0].name, "Point"));
        assertTrue(log.items()[1].kind == SerdeEventKind.StructField and std.mem.eql(u8, log.items()[1].field_name, "x"));
        assertTrue(log.items()[2].kind == SerdeEventKind.I32 and log.items()[2].i128_val == 10);
        assertTrue(log.items()[5].kind == SerdeEventKind.StructEnd);
    }

    // 4. serde -> sval -> serde roundtrip for Struct, Enum variants, Map, Tuple, Char
    {
        const a = SerdeValue.makeI32(7);
        const b = SerdeValue.makeChar('A');
        const fields: [2]SerdeField = [
            SerdeField { name: "id", value: &a },
            SerdeField { name: "ch", value: &b },
        ];
        const sv = SerdeValue.makeStructVariant("Msg", 2, "Data", fields[0..]);
        let log = try roundtripSerdeViaSval(alloc, sv);
        defer log.deinit();
        assertTrue(log.len() == 6);
        assertTrue(log.items()[0].kind == SerdeEventKind.StructVariantBegin);
        assertTrue(std.mem.eql(u8, log.items()[0].name, "Msg"));
        assertTrue(std.mem.eql(u8, log.items()[0].variant, "Data"));
        assertTrue(log.items()[0].variant_index == 2);
        assertTrue(log.items()[4].kind == SerdeEventKind.Str and std.mem.eql(u8, log.items()[4].str_val, "A"));
        assertTrue(log.items()[5].kind == SerdeEventKind.StructVariantEnd);
    }
    {
        const k1 = SerdeValue.makeStr("k");
        const v1 = SerdeValue.makeF64(3.5);
        const entries: [1]SerdeMapEntry = [
            SerdeMapEntry { key: &k1, value: &v1 },
        ];
        const mv = SerdeValue.makeMap(entries[0..]);
        let tbuf = try streamToTokenBuf(alloc, mv);
        defer tbuf.deinit();
        assertTrue(tbuf.asSlice().len >= 6);

        let log = SerdeEventLog.init(alloc);
        defer log.deinit();
        const err = serializeTokens(alloc, log.asSerializer(), tbuf.asSlice());
        assertTrue(err.isOk());
        assertTrue(log.items()[0].kind == SerdeEventKind.MapBegin);
        assertTrue(log.items()[log.len() - 1].kind == SerdeEventKind.MapEnd);

        // Replay SerdeEvent slice back to sval::TokenBuf
        let tbuf2 = TokenBuf.init(alloc);
        defer tbuf2.deinit();
        let ds2 = tokenBufStream(&tbuf2, StreamCaps.full());
        const sr = streamEvents(&ds2, log.items());
        assertTrue(sr.isOk());
        assertTrue(tbuf2.asSlice().len >= 6);
    }
    {
        const uv = SerdeValue.makeUnitVariant("Color", 1, "Green");
        let log = try roundtripSerdeViaSval(alloc, uv);
        defer log.deinit();
        assertTrue(log.len() == 1);
        assertTrue(log.items()[0].kind == SerdeEventKind.UnitVariant);
        assertTrue(std.mem.eql(u8, log.items()[0].name, "Color"));
        assertTrue(std.mem.eql(u8, log.items()[0].variant, "Green"));
        assertTrue(log.items()[0].variant_index == 1);
    }
}
