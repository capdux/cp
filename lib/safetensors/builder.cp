// Source: cp/lib/safetensors/builder.cp (Safetensors binary serializer and builder)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { Dtype, dtypeSize, dtypeName, computeShapeElements } from "./dtype.cp";
import { f32ToBf16, f32ToF16 } from "./float16.cp";
import { MetadataEntry } from "./parser.cp";

struct BuilderTensor {
    name: []const u8,
    dtype: Dtype,
    shape: []usize,
    data_begin: usize,
    data_end: usize,
}

fn appendJsonString(buf: *OwnedBytes, s: []const u8): !void {
    try buf.appendByte('"');
    for (ch of s) {
        if (ch == '"') {
            try buf.appendSlice("\\\"");
        } else if (ch == '\\') {
            try buf.appendSlice("\\\\");
        } else if (ch == '\n') {
            try buf.appendSlice("\\n");
        } else if (ch == '\r') {
            try buf.appendSlice("\\r");
        } else if (ch == '\t') {
            try buf.appendSlice("\\t");
        } else {
            try buf.appendByte(ch);
        }
    }
    try buf.appendByte('"');
}

fn appendUsize(buf: *OwnedBytes, val: usize): !void {
    let tmp: [32]u8 = undefined;
    const str = try std.fmt.bufPrint(&tmp, "{d}", .{val});
    try buf.appendSlice(str);
}

pub struct SafetensorsBuilder {
    alloc: std.mem.Allocator,
    tensors: ManagedVec<BuilderTensor>,
    metadata: ManagedVec<MetadataEntry>,
    data_buf: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): SafetensorsBuilder {
        return SafetensorsBuilder{
            .alloc = alloc,
            .tensors = ManagedVec<BuilderTensor>.init(alloc),
            .metadata = ManagedVec<MetadataEntry>.init(alloc),
            .data_buf = OwnedBytes.init(alloc),
        };
    }

    pub fn deinit(*_) {
        for (t of _.tensors.asSlice()) {
            unsafe {
                _.alloc.free(t.name);
                _.alloc.free(t.shape);
            }
        }
        _.tensors.deinit();
        for (m of _.metadata.asSlice()) {
            unsafe {
                _.alloc.free(m.key);
                _.alloc.free(m.value);
            }
        }
        _.metadata.deinit();
        _.data_buf.deinit();
    }

    pub fn addMetadata(*_, key: []const u8, value: []const u8): !void {
        const k_copy = try unsafe { _.alloc.dupe(u8, key) };
        errdefer unsafe { _.alloc.free(k_copy); }
        const v_copy = try unsafe { _.alloc.dupe(u8, value) };
        errdefer unsafe { _.alloc.free(v_copy); }
        try _.metadata.push(MetadataEntry{
            .key = k_copy,
            .value = v_copy,
        });
    }

    pub fn addTensorRaw(*_, name: []const u8, dtype: Dtype, shape: []const usize, raw_data: []const u8): !void {
        for (existing of _.tensors.asSlice()) {
            if (std.mem.eql(u8, existing.name, name)) {
                return error.DuplicateTensorName;
            }
        }
        const elem_count = try computeShapeElements(shape);
        const expected_mul = @mulWithOverflow(elem_count, dtypeSize(dtype));
        if (expected_mul[1] != 0 or expected_mul[0] != raw_data.len) {
            return error.ShapeSizeMismatch;
        }

        const name_copy = try unsafe { _.alloc.dupe(u8, name) };
        errdefer unsafe { _.alloc.free(name_copy); }
        const shape_copy = try unsafe { _.alloc.dupe(usize, shape) };
        errdefer unsafe { _.alloc.free(shape_copy); }

        const begin = _.data_buf.length();
        try _.data_buf.appendSlice(raw_data);
        const end = _.data_buf.length();

        try _.tensors.push(BuilderTensor{
            .name = name_copy,
            .dtype = dtype,
            .shape = shape_copy,
            .data_begin = begin,
            .data_end = end,
        });
    }

    pub fn addTensorF32(*_, name: []const u8, shape: []const usize, data: []const f32): !void {
        const elem_count = try computeShapeElements(shape);
        if (elem_count != data.len) {
            return error.ShapeSizeMismatch;
        }
        const byte_len = data.len * 4;
        let tmp = OwnedBytes.init(_.alloc);
        defer tmp.deinit();
        try tmp.reserve(byte_len);
        for (v of data) {
            let chunk: [4]u8 = undefined;
            const bits: u32 = @bitCast(v);
            std.mem.writeInt(u32, &chunk, bits, .little);
            try tmp.appendSlice(&chunk);
        }
        try _.addTensorRaw(name, .F32, shape, tmp.asSlice());
    }

    pub fn addTensorBF16FromF32(*_, name: []const u8, shape: []const usize, data: []const f32): !void {
        const elem_count = try computeShapeElements(shape);
        if (elem_count != data.len) {
            return error.ShapeSizeMismatch;
        }
        const byte_len = data.len * 2;
        let tmp = OwnedBytes.init(_.alloc);
        defer tmp.deinit();
        try tmp.reserve(byte_len);
        for (v of data) {
            let chunk: [2]u8 = undefined;
            const bits = f32ToBf16(v);
            std.mem.writeInt(u16, &chunk, bits, .little);
            try tmp.appendSlice(&chunk);
        }
        try _.addTensorRaw(name, .BF16, shape, tmp.asSlice());
    }

    pub fn addTensorF16FromF32(*_, name: []const u8, shape: []const usize, data: []const f32): !void {
        const elem_count = try computeShapeElements(shape);
        if (elem_count != data.len) {
            return error.ShapeSizeMismatch;
        }
        const byte_len = data.len * 2;
        let tmp = OwnedBytes.init(_.alloc);
        defer tmp.deinit();
        try tmp.reserve(byte_len);
        for (v of data) {
            let chunk: [2]u8 = undefined;
            const bits = f32ToF16(v);
            std.mem.writeInt(u16, &chunk, bits, .little);
            try tmp.appendSlice(&chunk);
        }
        try _.addTensorRaw(name, .F16, shape, tmp.asSlice());
    }

    pub fn addTensorI32(*_, name: []const u8, shape: []const usize, data: []const i32): !void {
        const elem_count = try computeShapeElements(shape);
        if (elem_count != data.len) {
            return error.ShapeSizeMismatch;
        }
        const byte_len = data.len * 4;
        let tmp = OwnedBytes.init(_.alloc);
        defer tmp.deinit();
        try tmp.reserve(byte_len);
        for (v of data) {
            let chunk: [4]u8 = undefined;
            std.mem.writeInt(i32, &chunk, v, .little);
            try tmp.appendSlice(&chunk);
        }
        try _.addTensorRaw(name, .I32, shape, tmp.asSlice());
    }

    pub fn build(alloc: std.mem.Allocator): ![]u8 {
        let header = OwnedBytes.init(alloc);
        defer header.deinit();

        try header.appendByte('{');
        let need_comma = false;

        if (_.metadata.length() > 0) {
            try header.appendSlice("\"__metadata__\":{");
            let idx: usize = 0;
            for (m of _.metadata.asSlice()) {
                if (idx > 0) {
                    try header.appendByte(',');
                }
                try appendJsonString(&header, m.key);
                try header.appendByte(':');
                try appendJsonString(&header, m.value);
                idx += 1;
            }
            try header.appendByte('}');
            need_comma = true;
        }

        for (t of _.tensors.asSlice()) {
            if (need_comma) {
                try header.appendByte(',');
            }
            need_comma = true;

            try appendJsonString(&header, t.name);
            try header.appendSlice(":{\"dtype\":\"");
            try header.appendSlice(dtypeName(t.dtype));
            try header.appendSlice("\",\"shape\":[");
            let idx: usize = 0;
            for (dim of t.shape) {
                if (idx > 0) {
                    try header.appendByte(',');
                }
                try appendUsize(&header, dim);
                idx += 1;
            }
            try header.appendSlice("],\"data_offsets\":[");
            try appendUsize(&header, t.data_begin);
            try header.appendByte(',');
            try appendUsize(&header, t.data_end);
            try header.appendSlice("]}");
        }
        try header.appendByte('}');

        // Pad header to 8-byte alignment with ASCII spaces
        const unpadded_len = header.length();
        const pad_len = (8 - (unpadded_len % 8)) % 8;
        let p: usize = 0;
        while (p < pad_len) {
            try header.appendByte(' ');
            p += 1;
        }

        const header_len = header.length();
        const total_len = 8 + header_len + _.data_buf.length();
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        try out.reserve(total_len);
        let len_buf: [8]u8 = undefined;
        std.mem.writeInt(u64, &len_buf, @as(u64, header_len), .little);
        try out.appendSlice(&len_buf);
        try out.appendSlice(header.asSlice());
        try out.appendSlice(_.data_buf.asSlice());
        return try out.toOwnedSlice();
    }
}
