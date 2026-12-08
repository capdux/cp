// cap/test/testPkgQuickProtobuf.cp — Comprehensive tests for quick-protobuf package
import {
    PbErrorKind,
    PbErrorSet,
    PbError,
    WIRE_TYPE_VARINT,
    WIRE_TYPE_FIXED64,
    WIRE_TYPE_LENGTH_DELIMITED,
    WIRE_TYPE_FIXED32,
    makeTag,
    tagFieldNumber,
    tagWireType,
    zigzagEncode32,
    zigzagDecode32,
    zigzagEncode64,
    zigzagDecode64,
    sizeofVarint,
    sizeofLen,
    sizeofInt32,
    sizeofInt64,
    sizeofUint32,
    sizeofUint64,
    sizeofSint32,
    sizeofSint64,
    sizeofBool,
    sizeofEnum,
    MessageInfo,
    UnknownField,
    UnknownFields,
    BytesReader,
    Reader,
    deserializeFromSlice,
    BytesWriter,
    VecWriter,
    Writer,
    serializeIntoVec,
    serializeIntoSlice,
} from "quick-protobuf";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

struct PersonMsg {
    id: i32,
    score: i64,
    delta: i32,
    active: bool,
    rating: f32,
    ratio: f64,
    name: []const u8,
    raw: []const u8,
}

fn personGetSize(ctx: *const anyopaque): usize {
    const p: *const PersonMsg = unsafe { @ptrCast(@alignCast(ctx)) };
    let sz: usize = 0;
    sz += 1 + sizeofInt32(p.id);
    sz += 1 + sizeofInt64(p.score);
    sz += 1 + sizeofSint32(p.delta);
    sz += 1 + sizeofBool(p.active);
    sz += 1 + 4; // float
    sz += 1 + 8; // double
    sz += 1 + sizeofLen(p.name.len);
    sz += 1 + sizeofLen(p.raw.len);
    return sz;
}

fn personWrite(ctx: *const anyopaque, w: *Writer): !void {
    const p: *const PersonMsg = unsafe { @ptrCast(@alignCast(ctx)) };
    try w.writeTag(makeTag(1, WIRE_TYPE_VARINT));
    try w.writeInt32(p.id);
    try w.writeTag(makeTag(2, WIRE_TYPE_VARINT));
    try w.writeInt64(p.score);
    try w.writeTag(makeTag(3, WIRE_TYPE_VARINT));
    try w.writeSint32(p.delta);
    try w.writeTag(makeTag(4, WIRE_TYPE_VARINT));
    try w.writeBool(p.active);
    try w.writeTag(makeTag(5, WIRE_TYPE_FIXED32));
    try w.writeFloat(p.rating);
    try w.writeTag(makeTag(6, WIRE_TYPE_FIXED64));
    try w.writeDouble(p.ratio);
    try w.writeStringWithTag(makeTag(7, WIRE_TYPE_LENGTH_DELIMITED), p.name);
    try w.writeBytesWithTag(makeTag(8, WIRE_TYPE_LENGTH_DELIMITED), p.raw);
}

fn personRead(ctx: *anyopaque, r: *BytesReader, bytes: []const u8): !void {
    const p: *PersonMsg = unsafe { @ptrCast(@alignCast(ctx)) };
    while (!r.isEof()) {
        const tag = try r.nextTag(bytes);
        const fnum = tagFieldNumber(tag);
        if (fnum == 1) {
            p.id = try r.readInt32(bytes);
        } else if (fnum == 2) {
            p.score = try r.readInt64(bytes);
        } else if (fnum == 3) {
            p.delta = try r.readSint32(bytes);
        } else if (fnum == 4) {
            p.active = try r.readBool(bytes);
        } else if (fnum == 5) {
            p.rating = try r.readFloat(bytes);
        } else if (fnum == 6) {
            p.ratio = try r.readDouble(bytes);
        } else if (fnum == 7) {
            p.name = try r.readString(bytes);
        } else if (fnum == 8) {
            p.raw = try r.readBytes(bytes);
        } else {
            try r.readUnknown(bytes, tag);
        }
    }
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. sizeofs & zigzag
    assertTrue(sizeofVarint(0) == 1);
    assertTrue(sizeofVarint(127) == 1);
    assertTrue(sizeofVarint(128) == 2);
    assertTrue(sizeofVarint(150) == 2);
    assertTrue(sizeofVarint(0xFFFFFFFFFFFFFFFF) == 10);
    assertTrue(sizeofInt32(-1) == 10);
    assertTrue(sizeofSint32(-1) == 1);
    assertTrue(sizeofSint64(-1) == 1);
    assertTrue(sizeofEnum(5) == 1);
    assertTrue(sizeofUint32(300) == 2);
    assertTrue(sizeofUint64(300) == 2);
    assertTrue(zigzagDecode32(zigzagEncode32(-123456)) == -123456);
    assertTrue(zigzagDecode64(zigzagEncode64(-9876543210123)) == -9876543210123);

    // 2. varint 150 canonical test
    {
        const data: [2]u8 = [0x96, 0x01];
        let r = BytesReader.fromBytes(data[0..]);
        const v = try r.readVarint32(data[0..]);
        assertTrue(v == 150);
        assertTrue(r.isEof());
    }

    // 3. Full message serializeIntoVec / deserializeFromSlice roundtrip
    {
        const src = PersonMsg {
            id: -42,
            score: 9007199254740991,
            delta: -999,
            active: true,
            rating: 3.5,
            ratio: 2.718281828,
            name: "quick-protobuf-cp",
            raw: "\x00\x01\xfe\xff",
        };
        const wire = try serializeIntoVec(alloc, unsafe { @ptrCast(&src) }, personGetSize, personWrite);
        defer alloc.free(wire);

        let dst = PersonMsg {
            id: 0,
            score: 0,
            delta: 0,
            active: false,
            rating: 0.0,
            ratio: 0.0,
            name: "",
            raw: "",
        };
        try deserializeFromSlice(wire, unsafe { @ptrCast(&dst) }, personRead);
        assertTrue(dst.id == -42);
        assertTrue(dst.score == 9007199254740991);
        assertTrue(dst.delta == -999);
        assertTrue(dst.active == true);
        assertTrue(dst.rating == 3.5);
        assertTrue(dst.ratio == 2.718281828);
        assertTrue(std.mem.eql(u8, dst.name, "quick-protobuf-cp"));
        assertTrue(std.mem.eql(u8, dst.raw, "\x00\x01\xfe\xff"));

        // serializeIntoSlice buffer-too-small check (issue 222)
        let small: [4]u8 = [0, 0, 0, 0];
        let saw_too_small = false;
        * = serializeIntoSlice(unsafe { @ptrCast(&src) }, personGetSize, personWrite, small[0..]) catch |e| {
            if (std.mem.eql(u8, @errorName(e), "OutputBufferTooSmall")) saw_too_small = true;
        };
        assertTrue(saw_too_small);

        let exact_buf = try alloc.alloc(u8, wire.len);
        defer alloc.free(exact_buf);
        const written = try serializeIntoSlice(unsafe { @ptrCast(&src) }, personGetSize, personWrite, exact_buf);
        assertTrue(written == wire.len);
        assertTrue(std.mem.eql(u8, exact_buf, wire));
    }

    // 4. Packed repeated fields roundtrip (sint32 + fixed64 + float)
    {
        let vw = VecWriter.init(alloc);
        defer vw.deinit();
        let w = Writer.init(vw.asBackend());
        const s32s: [4]i32 = [-10, 0, 1, -100000];
        const f64s: [2]u64 = [0x1122334455667788, 0xAABBCCDDEEFF0011];
        try w.writePackedSint32WithTag(makeTag(10, WIRE_TYPE_LENGTH_DELIMITED), s32s[0..]);
        try w.writePackedFixed64WithTag(makeTag(11, WIRE_TYPE_LENGTH_DELIMITED), f64s[0..]);

        let owned = try Reader.fromSlice(alloc, vw.items());
        defer owned.deinit();
        const buf = owned.buf;

        const t1 = try owned.inner_reader.nextTag(buf);
        assertTrue(tagFieldNumber(t1) == 10 and tagWireType(t1) == WIRE_TYPE_LENGTH_DELIMITED);
        const got_s32 = try owned.inner_reader.readPackedSint32(alloc, buf);
        defer alloc.free(got_s32);
        assertTrue(got_s32.len == 4 and got_s32[0] == -10 and got_s32[3] == -100000);

        const t2 = try owned.inner_reader.nextTag(buf);
        assertTrue(tagFieldNumber(t2) == 11);
        const got_f64 = try owned.inner_reader.readPackedFixed64(alloc, buf);
        defer alloc.free(got_f64);
        assertTrue(got_f64.len == 2 and got_f64[1] == 0xAABBCCDDEEFF0011);
        assertTrue(owned.inner_reader.isEof());
    }

    // 5. Unknown field overflow test (upstream read_size_overflowing_unknown) & captureUnknown
    {
        const bad: [19]u8 = [
            200, 250, 35, 47,
            250, 36, 255, 255, 255, 255, 255, 255, 255, 255, 255, 3,
            255, 255, 227,
        ];
        let r = BytesReader.fromBytes(bad[0..]);
        const t1 = try r.nextTag(bad[0..]);
        assertTrue(t1 == 589128);
        try r.readUnknown(bad[0..], t1);
        const t2 = try r.nextTag(bad[0..]);
        assertTrue(t2 == 4730);
        let got_varint_err = false;
        r.readUnknown(bad[0..], t2) catch |e| {
            if (std.mem.eql(u8, @errorName(e), "Varint")) got_varint_err = true;
        };
        assertTrue(got_varint_err);
        assertTrue(r.last_error.kind == PbErrorKind.Varint);
    }

    // 6. MessageInfo & UnknownFields roundtrip + UTF-8 rejection
    {
        const info = MessageInfo.init("acme.v1.Order");
        assertTrue(std.mem.eql(u8, info.package_name, "acme.v1"));
        assertTrue(std.mem.eql(u8, info.message_name, "Order"));

        let uf = UnknownFields.init(alloc);
        defer uf.deinit();
        try uf.push(UnknownField.fromVarint(99, 777));
        try uf.push(UnknownField.fromBytes(100, "extra"));
        let vw = VecWriter.init(alloc);
        defer vw.deinit();
        let w = Writer.init(vw.asBackend());
        try w.writeUnknownFields(&uf);
        assertTrue(vw.items().len == uf.encodedSize());

        // Invalid UTF-8 rejected by readString
        const bad_utf8: [3]u8 = [2, 0xFF, 0xFE];
        let r = BytesReader.fromBytes(bad_utf8[0..]);
        let got_utf8 = false;
        * = r.readString(bad_utf8[0..]) catch |e| {
            if (std.mem.eql(u8, @errorName(e), "Utf8")) got_utf8 = true;
        };
        assertTrue(got_utf8);
        const formatted = try PbError.unknownWireType(7).formatAlloc(alloc);
        defer alloc.free(formatted);
        assertTrue(formatted.len > 0);
    }

    std.debug.print("PASS testPkgQuickProtobuf\n", .{});
}
