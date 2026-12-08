// Binary serialization and deserialization for OpenEXR header attributes.
// Ported from crates.io/exr@1.74.3 `src/meta/attribute.rs`.

const std = @import("std");
import {
    ExrError,
    i32ToUsize,
    usizeToI32,
    usizeToU32,
    u32ToUsize,
    checkedMulUsize,
    validateAllocSize,
} from "../error.cp";
import { Vec2Usize, Vec2I32, Vec2F32 } from "../math.cp";
import { SliceReader, BufferWriter } from "../io.cp";
import {
    Text,
    TextVector,
    Rational,
    IntegerBounds,
    FloatRect,
    SampleType,
    ChannelDescription,
    ChannelList,
    Compression,
    LineOrder,
    TileDescription,
    Chromaticities,
    EnvironmentMap,
    KeyCode,
    TimeCode,
    Preview,
    Matrix3x3,
    Matrix4x4,
    BlockType,
    CustomBytes,
    AttributeValue,
    NamedAttribute,
    MAX_TEXT_LEN_SHORT,
    MAX_TEXT_LEN_LONG,
    TYPE_NAME_I32,
    TYPE_NAME_F32,
    TYPE_NAME_F64,
    TYPE_NAME_RATIONAL,
    TYPE_NAME_TEXT,
    TYPE_NAME_TEXT_VECTOR,
    TYPE_NAME_INT_RECT,
    TYPE_NAME_FLOAT_RECT,
    TYPE_NAME_INT_VEC2,
    TYPE_NAME_FLOAT_VEC2,
    TYPE_NAME_CHANNEL_LIST,
    TYPE_NAME_CHROMATICITIES,
    TYPE_NAME_COMPRESSION,
    TYPE_NAME_ENV_MAP,
    TYPE_NAME_KEY_CODE,
    TYPE_NAME_LINE_ORDER,
    TYPE_NAME_MATRIX3X3,
    TYPE_NAME_MATRIX4X4,
    TYPE_NAME_PREVIEW,
    TYPE_NAME_TILE_DESC,
    TYPE_NAME_TIME_CODE,
} from "./attribute.cp";

/// Maximum byte size permitted for a single attribute payload (16 MiB) to prevent OOM on malformed files.
pub const MAX_ATTRIBUTE_BYTE_SIZE: usize = 16 * 1024 * 1024;

/// Compute the serialized byte size of an `AttributeValue` payload (excluding name, type_name, and 4-byte length).
pub fn attributeValueByteSize(value: AttributeValue): usize {
    return switch (value) {
        .i32_val => 4,
        .f32_val => 4,
        .f64_val => 8,
        .rational => 8,
        .text => |t| t.len(),
        .text_vector => |tv| {
            let total: usize = 0;
            for (item of tv.items) {
                total += 4 + item.len();
            }
            return total;
        },
        .int_rect => 16,
        .float_rect => 16,
        .int_vec2 => 8,
        .float_vec2 => 8,
        .channel_list => |cl| cl.serializedByteSize(),
        .chromaticities => 32,
        .compression => 1,
        .environment_map => 1,
        .key_code => 28,
        .line_order => 1,
        .matrix3x3 => 36,
        .matrix4x4 => 64,
        .preview => |p| 8 + p.pixel_data.len,
        .tile_description => 9,
        .time_code => 8,
        .block_type => |bt| bt.toWireName().len,
        .custom => |c| c.bytes.len,
    };
}

/// Compute total serialized byte size of a named attribute (`name\0 + type\0 + i32_len + payload`).
pub fn attributeByteSize(name: []const u8, value: AttributeValue): usize {
    return name.len + 1 + value.kindName().len + 1 + 4 + attributeValueByteSize(value);
}

/// Write a complete named attribute (`name\0`, `type_name\0`, `payload_len: i32`, `payload`) to `writer`.
pub fn writeAttribute(writer: *BufferWriter, name: []const u8, value: AttributeValue): void ! ExrError {
    writer.writeNullTerminated(name) catch |e| return e;
    writer.writeNullTerminated(value.kindName()) catch |e| return e;
    const payload_size = attributeValueByteSize(value);
    const len_i32 = usizeToI32(payload_size) catch return ExrError.IntegerOverflow;
    writer.writeI32Le(len_i32) catch |e| return e;
    return writeAttributePayload(writer, value);
}

/// Write only the binary payload of an `AttributeValue`.
pub fn writeAttributePayload(writer: *BufferWriter, value: AttributeValue): void ! ExrError {
    switch (value) {
        .i32_val => |v| return writer.writeI32Le(v),
        .f32_val => |v| return writer.writeF32Le(v),
        .f64_val => |v| return writer.writeF64Le(v),
        .rational => |r| {
            writer.writeI32Le(r.numerator) catch |e| return e;
            return writer.writeU32Le(r.denominator);
        },
        .text => |t| return writer.writeSlice(t.slice()),
        .text_vector => |tv| {
            for (item of tv.items) {
                const l = usizeToI32(item.len()) catch return ExrError.IntegerOverflow;
                writer.writeI32Le(l) catch |e| return e;
                writer.writeSlice(item.slice()) catch |e| return e;
            }
            return;
        },
        .int_rect => |rect| return writeIntRect(writer, rect),
        .float_rect => |rect| {
            writer.writeF32Le(rect.min.x) catch |e| return e;
            writer.writeF32Le(rect.min.y) catch |e| return e;
            writer.writeF32Le(rect.max.x) catch |e| return e;
            return writer.writeF32Le(rect.max.y);
        },
        .int_vec2 => |v| {
            writer.writeI32Le(v.x) catch |e| return e;
            return writer.writeI32Le(v.y);
        },
        .float_vec2 => |v| {
            writer.writeF32Le(v.x) catch |e| return e;
            return writer.writeF32Le(v.y);
        },
        .channel_list => |cl| return writeChannelList(writer, cl),
        .chromaticities => |c| {
            writer.writeF32Le(c.red.x) catch |e| return e;
            writer.writeF32Le(c.red.y) catch |e| return e;
            writer.writeF32Le(c.green.x) catch |e| return e;
            writer.writeF32Le(c.green.y) catch |e| return e;
            writer.writeF32Le(c.blue.x) catch |e| return e;
            writer.writeF32Le(c.blue.y) catch |e| return e;
            writer.writeF32Le(c.white.x) catch |e| return e;
            return writer.writeF32Le(c.white.y);
        },
        .compression => |c| return writer.writeU8(c.toWire()),
        .environment_map => |e| return writer.writeU8(e.toWire()),
        .key_code => |kc| {
            writer.writeI32Le(kc.film_manufacturer_code) catch |e| return e;
            writer.writeI32Le(kc.film_type) catch |e| return e;
            writer.writeI32Le(kc.film_roll_prefix) catch |e| return e;
            writer.writeI32Le(kc.count) catch |e| return e;
            writer.writeI32Le(kc.perforation_offset) catch |e| return e;
            writer.writeI32Le(kc.perforations_per_frame) catch |e| return e;
            return writer.writeI32Le(kc.perforations_per_count);
        },
        .line_order => |lo| return writer.writeU8(lo.toWire()),
        .matrix3x3 => |m| {
            let i: usize = 0;
            while (i < 9) : (i += 1) {
                writer.writeF32Le(m.data[i]) catch |e| return e;
            }
            return;
        },
        .matrix4x4 => |m| {
            let i: usize = 0;
            while (i < 16) : (i += 1) {
                writer.writeF32Le(m.data[i]) catch |e| return e;
            }
            return;
        },
        .preview => |p| {
            const w = usizeToU32(p.size.x) catch return ExrError.IntegerOverflow;
            const h = usizeToU32(p.size.y) catch return ExrError.IntegerOverflow;
            writer.writeU32Le(w) catch |e| return e;
            writer.writeU32Le(h) catch |e| return e;
            return writer.writeSlice(p.pixel_data);
        },
        .tile_description => |td| {
            const tx = usizeToU32(td.tile_size.x) catch return ExrError.IntegerOverflow;
            const ty = usizeToU32(td.tile_size.y) catch return ExrError.IntegerOverflow;
            writer.writeU32Le(tx) catch |e| return e;
            writer.writeU32Le(ty) catch |e| return e;
            return writer.writeU8(td.encodeModeByte());
        },
        .time_code => |tc| {
            writer.writeU32Le(tc.packTimeAndFlags()) catch |e| return e;
            return writer.writeU32Le(tc.packUserData());
        },
        .block_type => |bt| return writer.writeSlice(bt.toWireName()),
        .custom => |c| return writer.writeSlice(c.bytes),
    }
}

/// Write an `IntegerBounds` as OpenEXR inclusive `box2i` (`x_min, y_min, x_max, y_max`).
pub fn writeIntRect(writer: *BufferWriter, rect: IntegerBounds): void ! ExrError {
    const max_pt = rect.maxInclusive() catch |e| return e;
    writer.writeI32Le(rect.position.x) catch |e| return e;
    writer.writeI32Le(rect.position.y) catch |e| return e;
    writer.writeI32Le(max_pt.x) catch |e| return e;
    return writer.writeI32Le(max_pt.y);
}

/// Read an OpenEXR `box2i` (`x_min, y_min, x_max, y_max`) into `IntegerBounds`.
pub fn readIntRect(reader: *SliceReader): IntegerBounds ! ExrError {
    const min_x = reader.readI32Le() catch |e| return e;
    const min_y = reader.readI32Le() catch |e| return e;
    const max_x = reader.readI32Le() catch |e| return e;
    const max_y = reader.readI32Le() catch |e| return e;
    return IntegerBounds.fromBox2I(min_x, min_y, max_x, max_y);
}

/// Write a `ChannelList` (`chlist` attribute payload).
pub fn writeChannelList(writer: *BufferWriter, cl: ChannelList): void ! ExrError {
    for (ch of cl.list) {
        writer.writeNullTerminated(ch.name.slice()) catch |e| return e;
        writer.writeU32Le(ch.sample_type.toWire()) catch |e| return e;
        writer.writeU8(if (ch.quantize_linearly) 1 else 0) catch |e| return e;
        // 3 reserved zero bytes
        writer.writeU8(0) catch |e| return e;
        writer.writeU8(0) catch |e| return e;
        writer.writeU8(0) catch |e| return e;
        const sx = usizeToI32(ch.sampling.x) catch return ExrError.IntegerOverflow;
        const sy = usizeToI32(ch.sampling.y) catch return ExrError.IntegerOverflow;
        writer.writeI32Le(sx) catch |e| return e;
        writer.writeI32Le(sy) catch |e| return e;
    }
    return writer.writeU8(0); // terminating NUL byte
}

/// Read a `ChannelList` (`chlist` attribute payload) of length `byte_len`.
pub fn readChannelList(
    allocator: std.mem.Allocator,
    reader: *SliceReader,
    byte_len: usize,
    max_name_len: usize,
): ChannelList ! ExrError {
    const start_pos = reader.bytePosition();
    const end_pos = start_pos + byte_len;
    if (end_pos > reader.totalLen()) return ExrError.UnexpectedEof;

    let list = std.ArrayListUnmanaged(ChannelDescription).empty;
    errdefer {
        let i: usize = 0;
        while (i < list.items.len) : (i += 1) {
            list.items[i].deinit(allocator);
        }
        list.deinit(allocator);
    }

    while (reader.bytePosition() < end_pos) {
        const is_end = reader.skipIfEq(0) catch |e| return e;
        if (is_end) break;

        const name_slice = reader.readNullTerminated(max_name_len) catch |e| return e;
        const sample_raw = reader.readU32Le() catch |e| return e;
        const sample_type = SampleType.fromWire(sample_raw) catch |e| return e;
        const p_linear = reader.readU8() catch |e| return e;
        // 3 reserved bytes
        reader.skipBytes(3) catch |e| return e;
        const sx_i32 = reader.readI32Le() catch |e| return e;
        const sy_i32 = reader.readI32Le() catch |e| return e;
        const sx = i32ToUsize(sx_i32) catch return ExrError.InvalidChannelList;
        const sy = i32ToUsize(sy_i32) catch return ExrError.InvalidChannelList;

        const name_text = Text.fromSlice(allocator, name_slice) catch |e| return e;
        list.append(allocator, ChannelDescription {
            name: name_text,
            sample_type: sample_type,
            quantize_linearly: p_linear != 0,
            sampling: Vec2Usize.new(sx, sy),
        }) catch {
            let n_mut = name_text;
            n_mut.deinit(allocator);
            return ExrError.OutOfMemory;
        };
    }

    if (reader.bytePosition() != end_pos) {
        return ExrError.InvalidChannelList;
    }

    const owned = list.toOwnedSlice(allocator) catch return ExrError.OutOfMemory;
    return ChannelList.fromOwned(owned);
}

/// Read a single named attribute (`name\0`, `type_name\0`, `i32_len`, `payload`) from `reader`.
pub fn readAttribute(
    allocator: std.mem.Allocator,
    reader: *SliceReader,
    max_name_len: usize,
): NamedAttribute ! ExrError {
    const name_slice = reader.readNullTerminated(max_name_len) catch |e| return e;
    const type_slice = reader.readNullTerminated(max_name_len) catch |e| return e;
    const len_i32 = reader.readI32Le() catch |e| return e;
    const byte_len = i32ToUsize(len_i32) catch return ExrError.Invalid;
    if (byte_len > MAX_ATTRIBUTE_BYTE_SIZE || byte_len > reader.remaining()) {
        return ExrError.Invalid;
    }

    const name_text = Text.fromSlice(allocator, name_slice) catch |e| return e;
    const val = readAttributePayload(allocator, reader, name_slice, type_slice, byte_len, max_name_len) catch |e| {
        let n_mut = name_text;
        n_mut.deinit(allocator);
        return e;
    };

    return NamedAttribute {
        name: name_text,
        value: val,
    };
}

/// Read an attribute's binary payload given its `name`, `type_name`, and `byte_len`.
pub fn readAttributePayload(
    allocator: std.mem.Allocator,
    reader: *SliceReader,
    attr_name: []const u8,
    type_name: []const u8,
    byte_len: usize,
    max_name_len: usize,
): AttributeValue ! ExrError {
    const start_pos = reader.bytePosition();
    const expected_end = start_pos + byte_len;

    if (std.mem.eql(u8, type_name, TYPE_NAME_I32)) {
        if (byte_len != 4) return ExrError.Invalid;
        const v = reader.readI32Le() catch |e| return e;
        return AttributeValue { i32_val: v };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_F32)) {
        if (byte_len != 4) return ExrError.Invalid;
        const v = reader.readF32Le() catch |e| return e;
        return AttributeValue { f32_val: v };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_F64)) {
        if (byte_len != 8) return ExrError.Invalid;
        const v = reader.readF64Le() catch |e| return e;
        return AttributeValue { f64_val: v };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_RATIONAL)) {
        if (byte_len != 8) return ExrError.Invalid;
        const num = reader.readI32Le() catch |e| return e;
        const den = reader.readU32Le() catch |e| return e;
        return AttributeValue { rational: Rational.new(num, den) };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_TEXT)) {
        const s = reader.readSlice(byte_len) catch |e| return e;
        if (std.mem.eql(u8, attr_name, "type")) {
            if (bt := BlockType.fromWireName(s) catch null) {
                return AttributeValue { block_type: bt };
            }
        }
        const t = Text.fromSlice(allocator, s) catch |e| return e;
        return AttributeValue { text: t };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_TEXT_VECTOR)) {
        let items = std.ArrayListUnmanaged(Text).empty;
        errdefer {
            let i: usize = 0;
            while (i < items.items.len) : (i += 1) {
                items.items[i].deinit(allocator);
            }
            items.deinit(allocator);
        }
        while (reader.bytePosition() < expected_end) {
            const slen_i32 = reader.readI32Le() catch |e| return e;
            const slen = i32ToUsize(slen_i32) catch return ExrError.Invalid;
            if (reader.bytePosition() + slen > expected_end) return ExrError.Invalid;
            const s = reader.readSlice(slen) catch |e| return e;
            const t = Text.fromSlice(allocator, s) catch |e| return e;
            items.append(allocator, t) catch {
                let t_mut = t;
                t_mut.deinit(allocator);
                return ExrError.OutOfMemory;
            };
        }
        if (reader.bytePosition() != expected_end) return ExrError.Invalid;
        const owned = items.toOwnedSlice(allocator) catch return ExrError.OutOfMemory;
        return AttributeValue { text_vector: TextVector { items: owned } };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_INT_RECT)) {
        if (byte_len != 16) return ExrError.Invalid;
        const rect = readIntRect(reader) catch |e| return e;
        return AttributeValue { int_rect: rect };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_FLOAT_RECT)) {
        if (byte_len != 16) return ExrError.Invalid;
        const min_x = reader.readF32Le() catch |e| return e;
        const min_y = reader.readF32Le() catch |e| return e;
        const max_x = reader.readF32Le() catch |e| return e;
        const max_y = reader.readF32Le() catch |e| return e;
        return AttributeValue { float_rect: FloatRect.new(min_x, min_y, max_x, max_y) };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_INT_VEC2)) {
        if (byte_len != 8) return ExrError.Invalid;
        const x = reader.readI32Le() catch |e| return e;
        const y = reader.readI32Le() catch |e| return e;
        return AttributeValue { int_vec2: Vec2I32.new(x, y) };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_FLOAT_VEC2)) {
        if (byte_len != 8) return ExrError.Invalid;
        const x = reader.readF32Le() catch |e| return e;
        const y = reader.readF32Le() catch |e| return e;
        return AttributeValue { float_vec2: Vec2F32.new(x, y) };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_CHANNEL_LIST)) {
        const cl = readChannelList(allocator, reader, byte_len, max_name_len) catch |e| return e;
        return AttributeValue { channel_list: cl };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_CHROMATICITIES)) {
        if (byte_len != 32) return ExrError.Invalid;
        const rx = reader.readF32Le() catch |e| return e;
        const ry = reader.readF32Le() catch |e| return e;
        const gx = reader.readF32Le() catch |e| return e;
        const gy = reader.readF32Le() catch |e| return e;
        const bx = reader.readF32Le() catch |e| return e;
        const by = reader.readF32Le() catch |e| return e;
        const wx = reader.readF32Le() catch |e| return e;
        const wy = reader.readF32Le() catch |e| return e;
        return AttributeValue {
            chromaticities: Chromaticities {
                red: Vec2F32.new(rx, ry),
                green: Vec2F32.new(gx, gy),
                blue: Vec2F32.new(bx, by),
                white: Vec2F32.new(wx, wy),
            },
        };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_COMPRESSION)) {
        if (byte_len != 1) return ExrError.Invalid;
        const b = reader.readU8() catch |e| return e;
        const c = Compression.fromWire(b) catch |e| return e;
        return AttributeValue { compression: c };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_ENV_MAP)) {
        if (byte_len != 1) return ExrError.Invalid;
        const b = reader.readU8() catch |e| return e;
        const em = EnvironmentMap.fromWire(b) catch |e| return e;
        return AttributeValue { environment_map: em };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_KEY_CODE)) {
        if (byte_len != 28) return ExrError.Invalid;
        const kc = KeyCode {
            film_manufacturer_code: reader.readI32Le() catch |e| return e,
            film_type: reader.readI32Le() catch |e| return e,
            film_roll_prefix: reader.readI32Le() catch |e| return e,
            count: reader.readI32Le() catch |e| return e,
            perforation_offset: reader.readI32Le() catch |e| return e,
            perforations_per_frame: reader.readI32Le() catch |e| return e,
            perforations_per_count: reader.readI32Le() catch |e| return e,
        };
        return AttributeValue { key_code: kc };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_LINE_ORDER)) {
        if (byte_len != 1) return ExrError.Invalid;
        const b = reader.readU8() catch |e| return e;
        const lo = LineOrder.fromWire(b) catch |e| return e;
        return AttributeValue { line_order: lo };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_MATRIX3X3)) {
        if (byte_len != 36) return ExrError.Invalid;
        let data: [9]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 9) : (i += 1) {
            data[i] = reader.readF32Le() catch |e| return e;
        }
        return AttributeValue { matrix3x3: Matrix3x3 { data: data } };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_MATRIX4X4)) {
        if (byte_len != 64) return ExrError.Invalid;
        let data: [16]f32 = [
            0.0, 0.0, 0.0, 0.0,
            0.0, 0.0, 0.0, 0.0,
            0.0, 0.0, 0.0, 0.0,
            0.0, 0.0, 0.0, 0.0,
        ];
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            data[i] = reader.readF32Le() catch |e| return e;
        }
        return AttributeValue { matrix4x4: Matrix4x4 { data: data } };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_PREVIEW)) {
        if (byte_len < 8) return ExrError.Invalid;
        const w_u32 = reader.readU32Le() catch |e| return e;
        const h_u32 = reader.readU32Le() catch |e| return e;
        const w = u32ToUsize(w_u32) catch return ExrError.Invalid;
        const h = u32ToUsize(h_u32) catch return ExrError.Invalid;
        const area = checkedMulUsize(w, h) catch return ExrError.Invalid;
        const expected_pixels = validateAllocSize(area, 4, MAX_ATTRIBUTE_BYTE_SIZE) catch return ExrError.Invalid;
        if (byte_len != 8 + expected_pixels) return ExrError.Invalid;
        const pixels = reader.readAlloc(allocator, expected_pixels) catch |e| return e;
        return AttributeValue {
            preview: Preview {
                size: Vec2Usize.new(w, h),
                pixel_data: pixels,
            },
        };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_TILE_DESC)) {
        if (byte_len != 9) return ExrError.Invalid;
        const tx_u32 = reader.readU32Le() catch |e| return e;
        const ty_u32 = reader.readU32Le() catch |e| return e;
        const mode = reader.readU8() catch |e| return e;
        const tx = u32ToUsize(tx_u32) catch return ExrError.InvalidTileDescription;
        const ty = u32ToUsize(ty_u32) catch return ExrError.InvalidTileDescription;
        const td = TileDescription.decodeModeByte(mode, Vec2Usize.new(tx, ty)) catch |e| return e;
        return AttributeValue { tile_description: td };
    }

    if (std.mem.eql(u8, type_name, TYPE_NAME_TIME_CODE)) {
        if (byte_len != 8) return ExrError.Invalid;
        const taf = reader.readU32Le() catch |e| return e;
        const ud = reader.readU32Le() catch |e| return e;
        return AttributeValue { time_code: TimeCode.unpack(taf, ud) };
    }

    // Unknown or custom attribute type: preserve raw bytes verbatim
    const tn = Text.fromSlice(allocator, type_name) catch |e| return e;
    const raw = reader.readAlloc(allocator, byte_len) catch |e| {
        let tn_mut = tn;
        tn_mut.deinit(allocator);
        return e;
    };
    return AttributeValue {
        custom: CustomBytes {
            type_name: tn,
            bytes: raw,
        },
    };
}
