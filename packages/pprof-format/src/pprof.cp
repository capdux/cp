// Google pprof profile.proto encoder/decoder (dist/esm/index.js 1:1 port)
const std = @import("std");
import {
    K_TYPE_VARINT,
    K_TYPE_LENGTH_DELIM,
    EncodeContext,
    FieldReader,
    decodeVarintU64,
    decodeVarintI64,
    decodePackedU64,
    decodePackedI64,
    measureU64Field,
    encodeU64Field,
    measureI64Field,
    encodeI64Field,
    measureBoolField,
    encodeBoolField,
    measurePackedU64Field,
    encodePackedU64Field,
    measurePackedI64Field,
    encodePackedI64Field,
    measureSubmessage,
    encodeSubmessageHeader,
    verifyEncodedLength,
} from "./protobuf.cp";
import { StringTable, PPROF_STRING_TABLE_FIELD } from "./string_table.cp";

/// `ValueType` (pprof `profile.proto` message).
pub struct ValueType {
    pub type_idx: i64 = 0,
    pub unit_idx: i64 = 0,

    pub static fn init(type_idx: i64, unit_idx: i64): ValueType {
        return ValueType { type_idx: type_idx, unit_idx: unit_idx };
    }

    pub fn measure(): usize {
        return measureI64Field(1, _.type_idx, false) + measureI64Field(2, _.unit_idx, false);
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize): usize {
        let pos = encodeI64Field(buf, offset, 1, _.type_idx, false);
        pos = encodeI64Field(buf, pos, 2, _.unit_idx, false);
        return pos;
    }

    pub fn encode(alloc: std.mem.Allocator): ![]u8 {
        const len = _.measure();
        let buf = try unsafe { alloc.alloc(u8, len) };
        const end = _.encodeToBuffer(buf, 0);
        try verifyEncodedLength(end, len);
        return buf;
    }

    pub static fn decode(buf: []const u8, start: usize, end: usize): !ValueType {
        let vt = ValueType {};
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.wire_type != K_TYPE_VARINT) continue;
            if (span.field == 1) {
                vt.type_idx = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 2) {
                vt.unit_idx = try decodeVarintI64(buf, span.start, span.end);
            }
        }
        return vt;
    }
}

/// `Label` (pprof `profile.proto` message).
pub struct Label {
    pub key: i64 = 0,
    pub str: i64 = 0,
    pub num: i64 = 0,
    pub num_unit: i64 = 0,

    pub static fn strLabel(key: i64, str_idx: i64): Label {
        return Label { key: key, str: str_idx };
    }

    pub static fn numLabel(key: i64, num: i64, num_unit: i64): Label {
        return Label { key: key, num: num, num_unit: num_unit };
    }

    pub fn measure(): usize {
        return measureI64Field(1, _.key, false) +
            measureI64Field(2, _.str, false) +
            measureI64Field(3, _.num, false) +
            measureI64Field(4, _.num_unit, false);
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize): usize {
        let pos = encodeI64Field(buf, offset, 1, _.key, false);
        pos = encodeI64Field(buf, pos, 2, _.str, false);
        pos = encodeI64Field(buf, pos, 3, _.num, false);
        pos = encodeI64Field(buf, pos, 4, _.num_unit, false);
        return pos;
    }

    pub static fn decode(buf: []const u8, start: usize, end: usize): !Label {
        let lbl = Label {};
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.wire_type != K_TYPE_VARINT) continue;
            if (span.field == 1) {
                lbl.key = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 2) {
                lbl.str = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 3) {
                lbl.num = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 4) {
                lbl.num_unit = try decodeVarintI64(buf, span.start, span.end);
            }
        }
        return lbl;
    }
}

/// `Sample` (pprof `profile.proto` message).
pub struct Sample {
    pub location_id: std.ArrayListUnmanaged(u64),
    pub value: std.ArrayListUnmanaged(i64),
    pub label: std.ArrayListUnmanaged(Label),

    pub static fn init(): Sample {
        return Sample {
            location_id: std.ArrayListUnmanaged(u64).empty,
            value: std.ArrayListUnmanaged(i64).empty,
            label: std.ArrayListUnmanaged(Label).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.location_id.deinit(alloc);
        _.value.deinit(alloc);
        _.label.deinit(alloc);
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        let total = try measurePackedU64Field(1, _.location_id.items, ctx);
        total += try measurePackedI64Field(2, _.value.items, ctx);
        for (lbl of _.label.items) {
            total += try measureSubmessage(3, lbl.measure(), ctx);
        }
        return total;
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize, ctx: *EncodeContext): !usize {
        let pos = try encodePackedU64Field(buf, offset, 1, _.location_id.items, ctx);
        pos = try encodePackedI64Field(buf, pos, 2, _.value.items, ctx);
        for (lbl of _.label.items) {
            pos = try encodeSubmessageHeader(buf, pos, 3, ctx);
            pos = lbl.encodeToBuffer(buf, pos);
        }
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !Sample {
        let s = Sample.init();
        errdefer s.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.field == 1) {
                if (span.wire_type == K_TYPE_LENGTH_DELIM) {
                    try decodePackedU64(alloc, buf, span.start, span.end, &s.location_id);
                } else if (span.wire_type == K_TYPE_VARINT) {
                    const dv = try decodeVarintU64(buf, span.start, span.end);
                    try s.location_id.append(alloc, dv.value);
                }
            } else if (span.field == 2) {
                if (span.wire_type == K_TYPE_LENGTH_DELIM) {
                    try decodePackedI64(alloc, buf, span.start, span.end, &s.value);
                } else if (span.wire_type == K_TYPE_VARINT) {
                    const v = try decodeVarintI64(buf, span.start, span.end);
                    try s.value.append(alloc, v);
                }
            } else if (span.field == 3 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                const lbl = try Label.decode(buf, span.start, span.end);
                try s.label.append(alloc, lbl);
            }
        }
        return s;
    }
}

/// `Mapping` (pprof `profile.proto` message).
pub struct Mapping {
    pub id: u64 = 0,
    pub memory_start: u64 = 0,
    pub memory_limit: u64 = 0,
    pub file_offset: u64 = 0,
    pub filename: i64 = 0,
    pub build_id: i64 = 0,
    pub has_functions: bool = false,
    pub has_filenames: bool = false,
    pub has_line_numbers: bool = false,
    pub has_inline_frames: bool = false,

    pub fn measure(): usize {
        return measureU64Field(1, _.id, false) +
            measureU64Field(2, _.memory_start, false) +
            measureU64Field(3, _.memory_limit, false) +
            measureU64Field(4, _.file_offset, false) +
            measureI64Field(5, _.filename, false) +
            measureI64Field(6, _.build_id, false) +
            measureBoolField(7, _.has_functions, false) +
            measureBoolField(8, _.has_filenames, false) +
            measureBoolField(9, _.has_line_numbers, false) +
            measureBoolField(10, _.has_inline_frames, false);
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize): usize {
        let pos = encodeU64Field(buf, offset, 1, _.id, false);
        pos = encodeU64Field(buf, pos, 2, _.memory_start, false);
        pos = encodeU64Field(buf, pos, 3, _.memory_limit, false);
        pos = encodeU64Field(buf, pos, 4, _.file_offset, false);
        pos = encodeI64Field(buf, pos, 5, _.filename, false);
        pos = encodeI64Field(buf, pos, 6, _.build_id, false);
        pos = encodeBoolField(buf, pos, 7, _.has_functions, false);
        pos = encodeBoolField(buf, pos, 8, _.has_filenames, false);
        pos = encodeBoolField(buf, pos, 9, _.has_line_numbers, false);
        pos = encodeBoolField(buf, pos, 10, _.has_inline_frames, false);
        return pos;
    }

    pub static fn decode(buf: []const u8, start: usize, end: usize): !Mapping {
        let m = Mapping {};
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.wire_type != K_TYPE_VARINT) continue;
            const dv = try decodeVarintU64(buf, span.start, span.end);
            if (span.field == 1) m.id = dv.value
            else if (span.field == 2) m.memory_start = dv.value
            else if (span.field == 3) m.memory_limit = dv.value
            else if (span.field == 4) m.file_offset = dv.value
            else if (span.field == 5) m.filename = @bitCast(dv.value)
            else if (span.field == 6) m.build_id = @bitCast(dv.value)
            else if (span.field == 7) m.has_functions = dv.value != 0
            else if (span.field == 8) m.has_filenames = dv.value != 0
            else if (span.field == 9) m.has_line_numbers = dv.value != 0
            else if (span.field == 10) m.has_inline_frames = dv.value != 0;
        }
        return m;
    }
}

/// `Line` (pprof `profile.proto` message).
pub struct Line {
    pub function_id: u64 = 0,
    pub line: i64 = 0,
    pub column: i64 = 0,

    pub static fn init(function_id: u64, line: i64, column: i64): Line {
        return Line { function_id: function_id, line: line, column: column };
    }

    pub fn measure(): usize {
        return measureU64Field(1, _.function_id, false) +
            measureI64Field(2, _.line, false) +
            measureI64Field(3, _.column, false);
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize): usize {
        let pos = encodeU64Field(buf, offset, 1, _.function_id, false);
        pos = encodeI64Field(buf, pos, 2, _.line, false);
        pos = encodeI64Field(buf, pos, 3, _.column, false);
        return pos;
    }

    pub static fn decode(buf: []const u8, start: usize, end: usize): !Line {
        let ln = Line {};
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.wire_type != K_TYPE_VARINT) continue;
            const dv = try decodeVarintU64(buf, span.start, span.end);
            if (span.field == 1) ln.function_id = dv.value
            else if (span.field == 2) ln.line = @bitCast(dv.value)
            else if (span.field == 3) ln.column = @bitCast(dv.value);
        }
        return ln;
    }
}

/// `Location` (pprof `profile.proto` message).
pub struct Location {
    pub id: u64 = 0,
    pub mapping_id: u64 = 0,
    pub address: u64 = 0,
    pub line: std.ArrayListUnmanaged(Line),
    pub is_folded: bool = false,

    pub static fn init(id: u64, mapping_id: u64, address: u64): Location {
        return Location {
            id: id,
            mapping_id: mapping_id,
            address: address,
            line: std.ArrayListUnmanaged(Line).empty,
            is_folded: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.line.deinit(alloc);
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        let total = measureU64Field(1, _.id, false) +
            measureU64Field(2, _.mapping_id, false) +
            measureU64Field(3, _.address, false);
        for (ln of _.line.items) {
            total += try measureSubmessage(4, ln.measure(), ctx);
        }
        total += measureBoolField(5, _.is_folded, false);
        return total;
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize, ctx: *EncodeContext): !usize {
        let pos = encodeU64Field(buf, offset, 1, _.id, false);
        pos = encodeU64Field(buf, pos, 2, _.mapping_id, false);
        pos = encodeU64Field(buf, pos, 3, _.address, false);
        for (ln of _.line.items) {
            pos = try encodeSubmessageHeader(buf, pos, 4, ctx);
            pos = ln.encodeToBuffer(buf, pos);
        }
        pos = encodeBoolField(buf, pos, 5, _.is_folded, false);
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !Location {
        let loc = Location.init(0, 0, 0);
        errdefer loc.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.wire_type == K_TYPE_VARINT) {
                const dv = try decodeVarintU64(buf, span.start, span.end);
                if (span.field == 1) loc.id = dv.value
                else if (span.field == 2) loc.mapping_id = dv.value
                else if (span.field == 3) loc.address = dv.value
                else if (span.field == 5) loc.is_folded = dv.value != 0;
            } else if (span.field == 4 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                try loc.line.append(alloc, try Line.decode(buf, span.start, span.end));
            }
        }
        return loc;
    }
}

/// `Function` (pprof `profile.proto` message).
pub struct PprofFunction {
    pub id: u64 = 0,
    pub name: i64 = 0,
    pub system_name: i64 = 0,
    pub filename: i64 = 0,
    pub start_line: i64 = 0,

    pub fn measure(): usize {
        return measureU64Field(1, _.id, false) +
            measureI64Field(2, _.name, false) +
            measureI64Field(3, _.system_name, false) +
            measureI64Field(4, _.filename, false) +
            measureI64Field(5, _.start_line, false);
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize): usize {
        let pos = encodeU64Field(buf, offset, 1, _.id, false);
        pos = encodeI64Field(buf, pos, 2, _.name, false);
        pos = encodeI64Field(buf, pos, 3, _.system_name, false);
        pos = encodeI64Field(buf, pos, 4, _.filename, false);
        pos = encodeI64Field(buf, pos, 5, _.start_line, false);
        return pos;
    }

    pub static fn decode(buf: []const u8, start: usize, end: usize): !PprofFunction {
        let f = PprofFunction {};
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.wire_type != K_TYPE_VARINT) continue;
            const dv = try decodeVarintU64(buf, span.start, span.end);
            if (span.field == 1) f.id = dv.value
            else if (span.field == 2) f.name = @bitCast(dv.value)
            else if (span.field == 3) f.system_name = @bitCast(dv.value)
            else if (span.field == 4) f.filename = @bitCast(dv.value)
            else if (span.field == 5) f.start_line = @bitCast(dv.value);
        }
        return f;
    }
}

/// Top-level Google pprof `Profile` message (fields 1..15).
pub struct Profile {
    pub alloc: std.mem.Allocator,
    pub sample_type: std.ArrayListUnmanaged(ValueType),
    pub sample: std.ArrayListUnmanaged(Sample),
    pub mapping: std.ArrayListUnmanaged(Mapping),
    pub location: std.ArrayListUnmanaged(Location),
    pub function: std.ArrayListUnmanaged(PprofFunction),
    pub string_table: StringTable,
    pub drop_frames: i64,
    pub keep_frames: i64,
    pub time_nanos: i64,
    pub duration_nanos: i64,
    pub period_type: ValueType?,
    pub period: i64,
    pub comment: std.ArrayListUnmanaged(i64),
    pub default_sample_type: i64,
    pub doc_url: i64,

    pub static fn init(alloc: std.mem.Allocator): !Profile {
        return Profile {
            alloc: alloc,
            sample_type: std.ArrayListUnmanaged(ValueType).empty,
            sample: std.ArrayListUnmanaged(Sample).empty,
            mapping: std.ArrayListUnmanaged(Mapping).empty,
            location: std.ArrayListUnmanaged(Location).empty,
            function: std.ArrayListUnmanaged(PprofFunction).empty,
            string_table: try StringTable.init(alloc),
            drop_frames: 0,
            keep_frames: 0,
            time_nanos: 0,
            duration_nanos: 0,
            period_type: null,
            period: 0,
            comment: std.ArrayListUnmanaged(i64).empty,
            default_sample_type: 0,
            doc_url: 0,
        };
    }

    pub fn deinit(*_) {
        _.sample_type.deinit(_.alloc);
        for (i of 0.._.sample.items.len) _.sample.items[i].deinit(_.alloc);
        _.sample.deinit(_.alloc);
        _.mapping.deinit(_.alloc);
        for (i of 0.._.location.items.len) _.location.items[i].deinit(_.alloc);
        _.location.deinit(_.alloc);
        _.function.deinit(_.alloc);
        _.string_table.deinit();
        _.comment.deinit(_.alloc);
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        let total: usize = 0;
        for (st of _.sample_type.items) {
            total += try measureSubmessage(1, st.measure(), ctx);
        }
        for (i of 0.._.sample.items.len) {
            const sub_len = try _.sample.items[i].measure(ctx);
            total += try measureSubmessage(2, sub_len, ctx);
        }
        for (m of _.mapping.items) {
            total += try measureSubmessage(3, m.measure(), ctx);
        }
        for (i of 0.._.location.items.len) {
            const sub_len = try _.location.items[i].measure(ctx);
            total += try measureSubmessage(4, sub_len, ctx);
        }
        for (f of _.function.items) {
            total += try measureSubmessage(5, f.measure(), ctx);
        }
        total += _.string_table.measure(PPROF_STRING_TABLE_FIELD);
        total += measureI64Field(7, _.drop_frames, false);
        total += measureI64Field(8, _.keep_frames, false);
        total += measureI64Field(9, _.time_nanos, false);
        total += measureI64Field(10, _.duration_nanos, false);
        if (pt := _.period_type) {
            total += try measureSubmessage(11, pt.measure(), ctx);
        }
        total += measureI64Field(12, _.period, false);
        total += try measurePackedI64Field(13, _.comment.items, ctx);
        total += measureI64Field(14, _.default_sample_type, false);
        total += measureI64Field(15, _.doc_url, false);
        return total;
    }

    /// Encode this `Profile` into a freshly allocated protobuf binary slice.
    pub fn encode(alloc: std.mem.Allocator): ![]u8 {
        let ctx = EncodeContext.init(alloc);
        defer ctx.deinit();

        // Notice: submessages push their inner lengths before outer length, so we record outer lengths
        // in pre-order using a dedicated pre-order helper.
        let total: usize = 0;
        for (st of _.sample_type.items) total += try measureSubmessage(1, st.measure(), &ctx);
        for (i of 0.._.sample.items.len) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub_len = try _.sample.items[i].measure(&ctx);
            ctx.lengths.items[slot] = sub_len;
            total += 1 + @as(usize, @intCast(varintLen(sub_len))) + sub_len;
        }
        for (m of _.mapping.items) total += try measureSubmessage(3, m.measure(), &ctx);
        for (i of 0.._.location.items.len) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub_len = try _.location.items[i].measure(&ctx);
            ctx.lengths.items[slot] = sub_len;
            total += 1 + @as(usize, @intCast(varintLen(sub_len))) + sub_len;
        }
        for (f of _.function.items) total += try measureSubmessage(5, f.measure(), &ctx);
        total += _.string_table.measure(PPROF_STRING_TABLE_FIELD);
        total += measureI64Field(7, _.drop_frames, false);
        total += measureI64Field(8, _.keep_frames, false);
        total += measureI64Field(9, _.time_nanos, false);
        total += measureI64Field(10, _.duration_nanos, false);
        if (pt := _.period_type) total += try measureSubmessage(11, pt.measure(), &ctx);
        total += measureI64Field(12, _.period, false);
        total += try measurePackedI64Field(13, _.comment.items, &ctx);
        total += measureI64Field(14, _.default_sample_type, false);
        total += measureI64Field(15, _.doc_url, false);

        let buf = try unsafe { alloc.alloc(u8, total) };
        errdefer { unsafe { alloc.free(buf); } }
        ctx.resetCursor();

        let pos: usize = 0;
        for (st of _.sample_type.items) {
            pos = try encodeSubmessageHeader(buf, pos, 1, &ctx);
            pos = st.encodeToBuffer(buf, pos);
        }
        for (i of 0.._.sample.items.len) {
            pos = try encodeSubmessageHeader(buf, pos, 2, &ctx);
            pos = try _.sample.items[i].encodeToBuffer(buf, pos, &ctx);
        }
        for (m of _.mapping.items) {
            pos = try encodeSubmessageHeader(buf, pos, 3, &ctx);
            pos = m.encodeToBuffer(buf, pos);
        }
        for (i of 0.._.location.items.len) {
            pos = try encodeSubmessageHeader(buf, pos, 4, &ctx);
            pos = try _.location.items[i].encodeToBuffer(buf, pos, &ctx);
        }
        for (f of _.function.items) {
            pos = try encodeSubmessageHeader(buf, pos, 5, &ctx);
            pos = f.encodeToBuffer(buf, pos);
        }
        pos = _.string_table.encodeToBuffer(buf, pos, PPROF_STRING_TABLE_FIELD);
        pos = encodeI64Field(buf, pos, 7, _.drop_frames, false);
        pos = encodeI64Field(buf, pos, 8, _.keep_frames, false);
        pos = encodeI64Field(buf, pos, 9, _.time_nanos, false);
        pos = encodeI64Field(buf, pos, 10, _.duration_nanos, false);
        if (pt := _.period_type) {
            pos = try encodeSubmessageHeader(buf, pos, 11, &ctx);
            pos = pt.encodeToBuffer(buf, pos);
        }
        pos = encodeI64Field(buf, pos, 12, _.period, false);
        pos = try encodePackedI64Field(buf, pos, 13, _.comment.items, &ctx);
        pos = encodeI64Field(buf, pos, 14, _.default_sample_type, false);
        pos = encodeI64Field(buf, pos, 15, _.doc_url, false);

        try verifyEncodedLength(pos, total);
        return buf;
    }

    /// Decode a binary protobuf buffer into a `Profile` (`Profile.decode`).
    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8): !Profile {
        let p = Profile {
            alloc: alloc,
            sample_type: std.ArrayListUnmanaged(ValueType).empty,
            sample: std.ArrayListUnmanaged(Sample).empty,
            mapping: std.ArrayListUnmanaged(Mapping).empty,
            location: std.ArrayListUnmanaged(Location).empty,
            function: std.ArrayListUnmanaged(PprofFunction).empty,
            string_table: StringTable.initEmpty(alloc),
            drop_frames: 0,
            keep_frames: 0,
            time_nanos: 0,
            duration_nanos: 0,
            period_type: null,
            period: 0,
            comment: std.ArrayListUnmanaged(i64).empty,
            default_sample_type: 0,
            doc_url: 0,
        };
        errdefer p.deinit();

        let reader = FieldReader.init(buf, 0, buf.len);
        while (span := try reader.next()) {
            if (span.field == 1 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                try p.sample_type.append(alloc, try ValueType.decode(buf, span.start, span.end));
            } else if (span.field == 2 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                try p.sample.append(alloc, try Sample.decode(alloc, buf, span.start, span.end));
            } else if (span.field == 3 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                try p.mapping.append(alloc, try Mapping.decode(buf, span.start, span.end));
            } else if (span.field == 4 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                try p.location.append(alloc, try Location.decode(alloc, buf, span.start, span.end));
            } else if (span.field == 5 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                try p.function.append(alloc, try PprofFunction.decode(buf, span.start, span.end));
            } else if (span.field == 6 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                try p.string_table.appendRaw(buf[span.start..span.end]);
            } else if (span.field == 7 && span.wire_type == K_TYPE_VARINT) {
                p.drop_frames = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 8 && span.wire_type == K_TYPE_VARINT) {
                p.keep_frames = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 9 && span.wire_type == K_TYPE_VARINT) {
                p.time_nanos = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 10 && span.wire_type == K_TYPE_VARINT) {
                p.duration_nanos = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 11 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                p.period_type = try ValueType.decode(buf, span.start, span.end);
            } else if (span.field == 12 && span.wire_type == K_TYPE_VARINT) {
                p.period = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 13) {
                if (span.wire_type == K_TYPE_LENGTH_DELIM) {
                    try decodePackedI64(alloc, buf, span.start, span.end, &p.comment);
                } else if (span.wire_type == K_TYPE_VARINT) {
                    try p.comment.append(alloc, try decodeVarintI64(buf, span.start, span.end));
                }
            } else if (span.field == 14 && span.wire_type == K_TYPE_VARINT) {
                p.default_sample_type = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 15 && span.wire_type == K_TYPE_VARINT) {
                p.doc_url = try decodeVarintI64(buf, span.start, span.end);
            }
        }
        return p;
    }
}

fn varintLen(v: usize): usize {
    let x: u64 = @intCast(v);
    let n: usize = 1;
    while (x >= 0x80) {
        x >>= 7;
        n += 1;
    }
    return n;
}
