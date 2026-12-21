// Source: cp/lib/onnx/codec.cp (ONNX Protobuf encoder/decoder & DAG cycle validator)
const std = @import("std");
import { ManagedVec, ManagedStringMap } from "cap:col";
import { OnnxError, PbWireReader, PbWireWriter } from "./wire.cp";
import {
    OnnxDataType,
    OnnxDim,
    OnnxValueInfo,
    OnnxAttrType,
    OnnxAttribute,
    OnnxNode,
    OnnxTensor,
    OnnxOpsetImport,
    OnnxGraph,
    OnnxModel,
} from "./ir.cp";

// --- Helpers ---

fn dupeSlice(alloc: std.mem.Allocator, src: []const u8): ![]const u8 {
    if (src.len == 0) {
        return "";
    }
    const dst = try unsafe { alloc.alloc(u8, src.len) };
    @memcpy(dst, src);
    return dst;
}

fn vecToOwned(comptime T: type, alloc: std.mem.Allocator, vec: *ManagedVec<T>): ![]T {
    const out = try unsafe { alloc.alloc(T, vec.items.len) };
    if (vec.items.len > 0) {
        @memcpy(out, vec.items);
    }
    vec.deinit();
    return out;
}

// --- Encoder ---

fn encodeDim(alloc: std.mem.Allocator, dim: OnnxDim): ![]u8 {
    let w = PbWireWriter.init(alloc);
    errdefer w.deinit();
    switch (dim) {
        .dim_value => |v| try w.writeI64Field(1, v),
        .dim_param => |s| {
            if (s.len > 0) {
                try w.writeString(2, s);
            }
        },
    }
    return w.toOwnedSlice();
}

fn encodeTensorShape(alloc: std.mem.Allocator, dims: []const OnnxDim): ![]u8 {
    let w = PbWireWriter.init(alloc);
    errdefer w.deinit();
    for (d of dims) {
        const d_bytes = try encodeDim(alloc, d);
        defer unsafe { alloc.free(d_bytes); }
        try w.writeBytes(1, d_bytes);
    }
    return w.toOwnedSlice();
}

fn encodeTypeProtoTensor(alloc: std.mem.Allocator, elem_type: OnnxDataType, dims: []const OnnxDim): ![]u8 {
    let w = PbWireWriter.init(alloc);
    errdefer w.deinit();
    if (elem_type != .UNDEFINED) {
        try w.writeI64Field(1, @intFromEnum(elem_type));
    }
    if (dims.len > 0) {
        const shape_bytes = try encodeTensorShape(alloc, dims);
        defer unsafe { alloc.free(shape_bytes); }
        try w.writeBytes(2, shape_bytes);
    }
    return w.toOwnedSlice();
}

fn encodeTypeProto(alloc: std.mem.Allocator, elem_type: OnnxDataType, dims: []const OnnxDim): ![]u8 {
    let w = PbWireWriter.init(alloc);
    errdefer w.deinit();
    const tt_bytes = try encodeTypeProtoTensor(alloc, elem_type, dims);
    defer unsafe { alloc.free(tt_bytes); }
    try w.writeBytes(1, tt_bytes);
    return w.toOwnedSlice();
}

fn encodeValueInfo(alloc: std.mem.Allocator, vi: *const OnnxValueInfo): ![]u8 {
    let w = PbWireWriter.init(alloc);
    errdefer w.deinit();
    if (vi.name.len > 0) {
        try w.writeString(1, vi.name);
    }
    if (vi.elem_type != .UNDEFINED or vi.dims.len > 0) {
        const tp_bytes = try encodeTypeProto(alloc, vi.elem_type, vi.dims);
        defer unsafe { alloc.free(tp_bytes); }
        try w.writeBytes(2, tp_bytes);
    }
    if (vi.doc_string.len > 0) {
        try w.writeString(3, vi.doc_string);
    }
    return w.toOwnedSlice();
}

fn encodeAttribute(alloc: std.mem.Allocator, attr: *const OnnxAttribute): ![]u8 {
    let w = PbWireWriter.init(alloc);
    errdefer w.deinit();
    if (attr.name.len > 0) {
        try w.writeString(1, attr.name);
    }
    if (attr.doc_string.len > 0) {
        try w.writeString(13, attr.doc_string);
    }
    switch (attr.value) {
        .none => {},
        .float_val => |f| try w.writeF32Field(2, f),
        .int_val => |i| try w.writeI64Field(3, i),
        .string_val => |s| try w.writeBytes(4, s),
        .floats => |fs| {
            for (f of fs) {
                try w.writeF32Field(7, f);
            }
        },
        .ints => |is| {
            for (i of is) {
                try w.writeI64Field(8, i);
            }
        },
        .strings => |ss| {
            for (s of ss) {
                try w.writeBytes(9, s);
            }
        },
    }
    const at = attr.attrType();
    if (at != .UNDEFINED) {
        try w.writeI64Field(20, @intFromEnum(at));
    }
    return w.toOwnedSlice();
}

fn encodeNode(alloc: std.mem.Allocator, node: *const OnnxNode): ![]u8 {
    let w = PbWireWriter.init(alloc);
    errdefer w.deinit();
    for (inp of node.inputs) {
        try w.writeString(1, inp);
    }
    for (out of node.outputs) {
        try w.writeString(2, out);
    }
    if (node.name.len > 0) {
        try w.writeString(3, node.name);
    }
    if (node.op_type.len > 0) {
        try w.writeString(4, node.op_type);
    }
    for (attr of node.attributes) {
        const ab = try encodeAttribute(alloc, &attr);
        defer unsafe { alloc.free(ab); }
        try w.writeBytes(5, ab);
    }
    if (node.doc_string.len > 0) {
        try w.writeString(6, node.doc_string);
    }
    if (node.domain.len > 0) {
        try w.writeString(7, node.domain);
    }
    return w.toOwnedSlice();
}

fn encodeTensor(alloc: std.mem.Allocator, t: *const OnnxTensor): ![]u8 {
    let w = PbWireWriter.init(alloc);
    errdefer w.deinit();
    for (d of t.dims) {
        try w.writeI64Field(1, d);
    }
    if (t.data_type != .UNDEFINED) {
        try w.writeI64Field(2, @intFromEnum(t.data_type));
    }
    for (f of t.float_data) {
        try w.writeF32Field(4, f);
    }
    for (i of t.int32_data) {
        try w.writeI64Field(5, @intCast(i));
    }
    if (t.int64_data.len > 0) {
        for (i of t.int64_data) {
            try w.writeI64Field(7, i);
        }
    }
    if (t.name.len > 0) {
        try w.writeString(8, t.name);
    }
    if (t.raw_data.len > 0) {
        try w.writeBytes(9, t.raw_data);
    }
    if (t.doc_string.len > 0) {
        try w.writeString(12, t.doc_string);
    }
    return w.toOwnedSlice();
}

fn encodeGraph(alloc: std.mem.Allocator, g: *const OnnxGraph): ![]u8 {
    let w = PbWireWriter.init(alloc);
    errdefer w.deinit();
    for (n of g.nodes) {
        const nb = try encodeNode(alloc, &n);
        defer unsafe { alloc.free(nb); }
        try w.writeBytes(1, nb);
    }
    if (g.name.len > 0) {
        try w.writeString(2, g.name);
    }
    for (t of g.initializers) {
        const tb = try encodeTensor(alloc, &t);
        defer unsafe { alloc.free(tb); }
        try w.writeBytes(5, tb);
    }
    if (g.doc_string.len > 0) {
        try w.writeString(10, g.doc_string);
    }
    for (vi of g.inputs) {
        const vib = try encodeValueInfo(alloc, &vi);
        defer unsafe { alloc.free(vib); }
        try w.writeBytes(11, vib);
    }
    for (vo of g.outputs) {
        const vob = try encodeValueInfo(alloc, &vo);
        defer unsafe { alloc.free(vob); }
        try w.writeBytes(12, vob);
    }
    return w.toOwnedSlice();
}

fn encodeOpsetImport(alloc: std.mem.Allocator, op: *const OnnxOpsetImport): ![]u8 {
    let w = PbWireWriter.init(alloc);
    errdefer w.deinit();
    if (op.domain.len > 0) {
        try w.writeString(1, op.domain);
    }
    if (op.version != 0) {
        try w.writeI64Field(2, op.version);
    }
    return w.toOwnedSlice();
}

pub fn encodeOnnxModel(alloc: std.mem.Allocator, model: *const OnnxModel): ![]u8 {
    let w = PbWireWriter.init(alloc);
    errdefer w.deinit();
    if (model.ir_version != 0) {
        try w.writeI64Field(1, model.ir_version);
    }
    if (model.producer_name.len > 0) {
        try w.writeString(2, model.producer_name);
    }
    if (model.producer_version.len > 0) {
        try w.writeString(3, model.producer_version);
    }
    if (model.domain.len > 0) {
        try w.writeString(4, model.domain);
    }
    if (model.model_version != 0) {
        try w.writeI64Field(5, model.model_version);
    }
    if (model.doc_string.len > 0) {
        try w.writeString(6, model.doc_string);
    }
    if (g := model.graph) {
        const gb = try encodeGraph(alloc, &g);
        defer unsafe { alloc.free(gb); }
        try w.writeBytes(7, gb);
    }
    for (op of model.opset_import) {
        const opb = try encodeOpsetImport(alloc, &op);
        defer unsafe { alloc.free(opb); }
        try w.writeBytes(8, opb);
    }
    return w.toOwnedSlice();
}

// --- Decoder ---

fn decodeDim(alloc: std.mem.Allocator, reader: *PbWireReader, depth: usize): !OnnxDim {
    let dim: OnnxDim = .{ .dim_value = 0 };
    errdefer {
        switch (dim) {
            .dim_param => |s| {
                if (s.len > 0) {
                    unsafe { alloc.free(s); }
                }
            },
            .dim_value => {},
        }
    }
    while (tag := try reader.readTag()) {
        switch (tag.field_number) {
            1 => {
                if (tag.wire_type != .varint) {
                    return OnnxError.InvalidWireType;
                }
                dim = .{ .dim_value = try reader.readI64() };
            },
            2 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                const s = try reader.readBytes();
                dim = .{ .dim_param = try dupeSlice(alloc, s) };
            },
            else => try reader.skipField(tag.wire_type, depth + 1),
        }
    }
    return dim;
}

fn decodeTensorShape(alloc: std.mem.Allocator, reader: *PbWireReader, depth: usize): ![]OnnxDim {
    let dims = ManagedVec<OnnxDim>.init(alloc);
    errdefer {
        for (d of dims.items) {
            switch (d) {
                .dim_param => |s| {
                    if (s.len > 0) {
                        unsafe { alloc.free(s); }
                    }
                },
                .dim_value => {},
            }
        }
        dims.deinit();
    }
    while (tag := try reader.readTag()) {
        switch (tag.field_number) {
            1 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                let sub = try reader.enterSubmessage(depth);
                const d = try decodeDim(alloc, &sub, depth + 1);
                dims.push(d) catch return OnnxError.OutOfMemory;
            },
            else => try reader.skipField(tag.wire_type, depth + 1),
        }
    }
    return vecToOwned(OnnxDim, alloc, &dims);
}

fn decodeTypeProtoTensor(
    alloc: std.mem.Allocator,
    reader: *PbWireReader,
    depth: usize,
    vi: *OnnxValueInfo,
): !void {
    while (tag := try reader.readTag()) {
        switch (tag.field_number) {
            1 => {
                if (tag.wire_type != .varint) {
                    return OnnxError.InvalidWireType;
                }
                vi.elem_type = OnnxDataType.fromI32(try reader.readI32());
            },
            2 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                let sub = try reader.enterSubmessage(depth);
                vi.dims = try decodeTensorShape(alloc, &sub, depth + 1);
            },
            else => try reader.skipField(tag.wire_type, depth + 1),
        }
    }
}

fn decodeTypeProto(
    alloc: std.mem.Allocator,
    reader: *PbWireReader,
    depth: usize,
    vi: *OnnxValueInfo,
): !void {
    while (tag := try reader.readTag()) {
        switch (tag.field_number) {
            1 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                let sub = try reader.enterSubmessage(depth);
                try decodeTypeProtoTensor(alloc, &sub, depth + 1, vi);
            },
            else => try reader.skipField(tag.wire_type, depth + 1),
        }
    }
}

fn decodeValueInfo(alloc: std.mem.Allocator, reader: *PbWireReader, depth: usize): !OnnxValueInfo {
    let vi = OnnxValueInfo{};
    errdefer vi.deinit(alloc);
    while (tag := try reader.readTag()) {
        switch (tag.field_number) {
            1 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                vi.name = try dupeSlice(alloc, try reader.readBytes());
            },
            2 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                let sub = try reader.enterSubmessage(depth);
                try decodeTypeProto(alloc, &sub, depth + 1, &vi);
            },
            3 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                vi.doc_string = try dupeSlice(alloc, try reader.readBytes());
            },
            else => try reader.skipField(tag.wire_type, depth + 1),
        }
    }
    return vi;
}

fn decodeAttribute(alloc: std.mem.Allocator, reader: *PbWireReader, depth: usize): !OnnxAttribute {
    let attr = OnnxAttribute{};
    errdefer attr.deinit(alloc);

    let floats_list = ManagedVec<f32>.init(alloc);
    errdefer floats_list.deinit();
    let ints_list = ManagedVec<i64>.init(alloc);
    errdefer ints_list.deinit();
    let strings_list = ManagedVec<string>.init(alloc);
    errdefer {
        for (s of strings_list.items) {
            if (s.len > 0) {
                unsafe { alloc.free(s); }
            }
        }
        strings_list.deinit();
    }

    let declared_type: i32 = 0;

    while (tag := try reader.readTag()) {
        switch (tag.field_number) {
            1 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                attr.name = try dupeSlice(alloc, try reader.readBytes());
            },
            2 => {
                if (tag.wire_type != .fixed32) {
                    return OnnxError.InvalidWireType;
                }
                attr.value = .{ .float_val = try reader.readF32() };
            },
            3 => {
                if (tag.wire_type != .varint) {
                    return OnnxError.InvalidWireType;
                }
                attr.value = .{ .int_val = try reader.readI64() };
            },
            4 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                attr.value = .{ .string_val = try dupeSlice(alloc, try reader.readBytes()) };
            },
            7 => {
                if (tag.wire_type == .fixed32) {
                    floats_list.push(try reader.readF32()) catch return OnnxError.OutOfMemory;
                } else if (tag.wire_type == .length_delimited) {
                    const packed_bytes = try reader.readBytes();
                    let pr = PbWireReader.init(packed_bytes);
                    while (!pr.isEof()) {
                        floats_list.push(try pr.readF32()) catch return OnnxError.OutOfMemory;
                    }
                } else {
                    return OnnxError.InvalidWireType;
                }
            },
            8 => {
                if (tag.wire_type == .varint) {
                    ints_list.push(try reader.readI64()) catch return OnnxError.OutOfMemory;
                } else if (tag.wire_type == .length_delimited) {
                    const packed_bytes = try reader.readBytes();
                    let pr = PbWireReader.init(packed_bytes);
                    while (!pr.isEof()) {
                        ints_list.push(try pr.readI64()) catch return OnnxError.OutOfMemory;
                    }
                } else {
                    return OnnxError.InvalidWireType;
                }
            },
            9 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                strings_list.push(try dupeSlice(alloc, try reader.readBytes())) catch return OnnxError.OutOfMemory;
            },
            13 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                attr.doc_string = try dupeSlice(alloc, try reader.readBytes());
            },
            20 => {
                if (tag.wire_type != .varint) {
                    return OnnxError.InvalidWireType;
                }
                declared_type = try reader.readI32();
            },
            else => try reader.skipField(tag.wire_type, depth + 1),
        }
    }

    if (floats_list.items.len > 0 or declared_type == @intFromEnum(OnnxAttrType.FLOATS)) {
        attr.value = .{ .floats = try vecToOwned(f32, alloc, &floats_list) };
    } else {
        floats_list.deinit();
    }

    if (ints_list.items.len > 0 or declared_type == @intFromEnum(OnnxAttrType.INTS)) {
        attr.value = .{ .ints = try vecToOwned(i64, alloc, &ints_list) };
    } else {
        ints_list.deinit();
    }

    if (strings_list.items.len > 0 or declared_type == @intFromEnum(OnnxAttrType.STRINGS)) {
        attr.value = .{ .strings = try vecToOwned(string, alloc, &strings_list) };
    } else {
        strings_list.deinit();
    }

    return attr;
}

fn decodeNode(alloc: std.mem.Allocator, reader: *PbWireReader, depth: usize): !OnnxNode {
    let node = OnnxNode{};
    errdefer node.deinit(alloc);

    let inputs = ManagedVec<string>.init(alloc);
    errdefer {
        for (s of inputs.items) {
            if (s.len > 0) {
                unsafe { alloc.free(s); }
            }
        }
        inputs.deinit();
    }
    let outputs = ManagedVec<string>.init(alloc);
    errdefer {
        for (s of outputs.items) {
            if (s.len > 0) {
                unsafe { alloc.free(s); }
            }
        }
        outputs.deinit();
    }
    let attrs = ManagedVec<OnnxAttribute>.init(alloc);
    errdefer {
        for (*a of attrs.items) {
            a.deinit(alloc);
        }
        attrs.deinit();
    }

    while (tag := try reader.readTag()) {
        switch (tag.field_number) {
            1 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                inputs.push(try dupeSlice(alloc, try reader.readBytes())) catch return OnnxError.OutOfMemory;
            },
            2 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                outputs.push(try dupeSlice(alloc, try reader.readBytes())) catch return OnnxError.OutOfMemory;
            },
            3 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                node.name = try dupeSlice(alloc, try reader.readBytes());
            },
            4 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                node.op_type = try dupeSlice(alloc, try reader.readBytes());
            },
            5 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                let sub = try reader.enterSubmessage(depth);
                attrs.push(try decodeAttribute(alloc, &sub, depth + 1)) catch return OnnxError.OutOfMemory;
            },
            6 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                node.doc_string = try dupeSlice(alloc, try reader.readBytes());
            },
            7 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                node.domain = try dupeSlice(alloc, try reader.readBytes());
            },
            else => try reader.skipField(tag.wire_type, depth + 1),
        }
    }

    node.inputs = try vecToOwned(string, alloc, &inputs);
    node.outputs = try vecToOwned(string, alloc, &outputs);
    node.attributes = try vecToOwned(OnnxAttribute, alloc, &attrs);
    return node;
}

fn decodeTensor(alloc: std.mem.Allocator, reader: *PbWireReader, depth: usize): !OnnxTensor {
    let t = OnnxTensor{};
    errdefer t.deinit(alloc);

    let dims = ManagedVec<i64>.init(alloc);
    errdefer dims.deinit();
    let floats = ManagedVec<f32>.init(alloc);
    errdefer floats.deinit();
    let int32s = ManagedVec<i32>.init(alloc);
    errdefer int32s.deinit();
    let int64s = ManagedVec<i64>.init(alloc);
    errdefer int64s.deinit();

    while (tag := try reader.readTag()) {
        switch (tag.field_number) {
            1 => {
                if (tag.wire_type == .varint) {
                    dims.push(try reader.readI64()) catch return OnnxError.OutOfMemory;
                } else if (tag.wire_type == .length_delimited) {
                    let pr = PbWireReader.init(try reader.readBytes());
                    while (!pr.isEof()) {
                        dims.push(try pr.readI64()) catch return OnnxError.OutOfMemory;
                    }
                } else {
                    return OnnxError.InvalidWireType;
                }
            },
            2 => {
                if (tag.wire_type != .varint) {
                    return OnnxError.InvalidWireType;
                }
                t.data_type = OnnxDataType.fromI32(try reader.readI32());
            },
            4 => {
                if (tag.wire_type == .fixed32) {
                    floats.push(try reader.readF32()) catch return OnnxError.OutOfMemory;
                } else if (tag.wire_type == .length_delimited) {
                    let pr = PbWireReader.init(try reader.readBytes());
                    while (!pr.isEof()) {
                        floats.push(try pr.readF32()) catch return OnnxError.OutOfMemory;
                    }
                } else {
                    return OnnxError.InvalidWireType;
                }
            },
            5 => {
                if (tag.wire_type == .varint) {
                    int32s.push(try reader.readI32()) catch return OnnxError.OutOfMemory;
                } else if (tag.wire_type == .length_delimited) {
                    let pr = PbWireReader.init(try reader.readBytes());
                    while (!pr.isEof()) {
                        int32s.push(try pr.readI32()) catch return OnnxError.OutOfMemory;
                    }
                } else {
                    return OnnxError.InvalidWireType;
                }
            },
            7 => {
                if (tag.wire_type == .varint) {
                    int64s.push(try reader.readI64()) catch return OnnxError.OutOfMemory;
                } else if (tag.wire_type == .length_delimited) {
                    let pr = PbWireReader.init(try reader.readBytes());
                    while (!pr.isEof()) {
                        int64s.push(try pr.readI64()) catch return OnnxError.OutOfMemory;
                    }
                } else {
                    return OnnxError.InvalidWireType;
                }
            },
            8 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                t.name = try dupeSlice(alloc, try reader.readBytes());
            },
            9 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                t.raw_data = try dupeSlice(alloc, try reader.readBytes());
            },
            12 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                t.doc_string = try dupeSlice(alloc, try reader.readBytes());
            },
            else => try reader.skipField(tag.wire_type, depth + 1),
        }
    }

    t.dims = try vecToOwned(i64, alloc, &dims);
    t.float_data = try vecToOwned(f32, alloc, &floats);
    t.int32_data = try vecToOwned(i32, alloc, &int32s);
    t.int64_data = try vecToOwned(i64, alloc, &int64s);
    return t;
}

fn decodeGraph(alloc: std.mem.Allocator, reader: *PbWireReader, depth: usize): !OnnxGraph {
    let g = OnnxGraph{};
    errdefer g.deinit(alloc);

    let nodes = ManagedVec<OnnxNode>.init(alloc);
    errdefer {
        for (*n of nodes.items) {
            n.deinit(alloc);
        }
        nodes.deinit();
    }
    let inputs = ManagedVec<OnnxValueInfo>.init(alloc);
    errdefer {
        for (*vi of inputs.items) {
            vi.deinit(alloc);
        }
        inputs.deinit();
    }
    let outputs = ManagedVec<OnnxValueInfo>.init(alloc);
    errdefer {
        for (*vo of outputs.items) {
            vo.deinit(alloc);
        }
        outputs.deinit();
    }
    let inits = ManagedVec<OnnxTensor>.init(alloc);
    errdefer {
        for (*t of inits.items) {
            t.deinit(alloc);
        }
        inits.deinit();
    }

    while (tag := try reader.readTag()) {
        switch (tag.field_number) {
            1 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                let sub = try reader.enterSubmessage(depth);
                nodes.push(try decodeNode(alloc, &sub, depth + 1)) catch return OnnxError.OutOfMemory;
            },
            2 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                g.name = try dupeSlice(alloc, try reader.readBytes());
            },
            5 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                let sub = try reader.enterSubmessage(depth);
                inits.push(try decodeTensor(alloc, &sub, depth + 1)) catch return OnnxError.OutOfMemory;
            },
            10 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                g.doc_string = try dupeSlice(alloc, try reader.readBytes());
            },
            11 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                let sub = try reader.enterSubmessage(depth);
                inputs.push(try decodeValueInfo(alloc, &sub, depth + 1)) catch return OnnxError.OutOfMemory;
            },
            12 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                let sub = try reader.enterSubmessage(depth);
                outputs.push(try decodeValueInfo(alloc, &sub, depth + 1)) catch return OnnxError.OutOfMemory;
            },
            else => try reader.skipField(tag.wire_type, depth + 1),
        }
    }

    g.nodes = try vecToOwned(OnnxNode, alloc, &nodes);
    g.inputs = try vecToOwned(OnnxValueInfo, alloc, &inputs);
    g.outputs = try vecToOwned(OnnxValueInfo, alloc, &outputs);
    g.initializers = try vecToOwned(OnnxTensor, alloc, &inits);
    return g;
}

fn decodeOpsetImport(alloc: std.mem.Allocator, reader: *PbWireReader, depth: usize): !OnnxOpsetImport {
    let op = OnnxOpsetImport{};
    errdefer op.deinit(alloc);
    while (tag := try reader.readTag()) {
        switch (tag.field_number) {
            1 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                op.domain = try dupeSlice(alloc, try reader.readBytes());
            },
            2 => {
                if (tag.wire_type != .varint) {
                    return OnnxError.InvalidWireType;
                }
                op.version = try reader.readI64();
            },
            else => try reader.skipField(tag.wire_type, depth + 1),
        }
    }
    return op;
}

pub fn decodeOnnxModel(alloc: std.mem.Allocator, bytes: []const u8): !OnnxModel {
    let model = OnnxModel{ .ir_version = 0 };
    errdefer model.deinit(alloc);

    let opsets = ManagedVec<OnnxOpsetImport>.init(alloc);
    errdefer {
        for (*op of opsets.items) {
            op.deinit(alloc);
        }
        opsets.deinit();
    }

    let reader = PbWireReader.init(bytes);
    while (tag := try reader.readTag()) {
        switch (tag.field_number) {
            1 => {
                if (tag.wire_type != .varint) {
                    return OnnxError.InvalidWireType;
                }
                model.ir_version = try reader.readI64();
            },
            2 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                model.producer_name = try dupeSlice(alloc, try reader.readBytes());
            },
            3 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                model.producer_version = try dupeSlice(alloc, try reader.readBytes());
            },
            4 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                model.domain = try dupeSlice(alloc, try reader.readBytes());
            },
            5 => {
                if (tag.wire_type != .varint) {
                    return OnnxError.InvalidWireType;
                }
                model.model_version = try reader.readI64();
            },
            6 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                model.doc_string = try dupeSlice(alloc, try reader.readBytes());
            },
            7 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                let sub = try reader.enterSubmessage(0);
                model.graph = try decodeGraph(alloc, &sub, 1);
            },
            8 => {
                if (tag.wire_type != .length_delimited) {
                    return OnnxError.InvalidWireType;
                }
                let sub = try reader.enterSubmessage(0);
                opsets.push(try decodeOpsetImport(alloc, &sub, 1)) catch return OnnxError.OutOfMemory;
            },
            else => try reader.skipField(tag.wire_type, 1),
        }
    }

    model.opset_import = try vecToOwned(OnnxOpsetImport, alloc, &opsets);
    return model;
}

// --- Graph Validation (DAG Acyclic & Duplicate Output Check) ---

const VisitState = enum(u8) {
    unvisited = 0,
    visiting = 1,
    visited = 2,
};

fn dfsCheckCycle(
    node_idx: usize,
    nodes: []const OnnxNode,
    producer_map: *const ManagedStringMap<usize>,
    states: []VisitState,
): !void {
    states[node_idx] = .visiting;
    const node = &nodes[node_idx];
    for (inp of node.inputs) {
        if (inp.len == 0) {
            continue;
        }
        if (prod_idx := producer_map.get(inp)) {
            if (states[prod_idx] == .visiting) {
                return OnnxError.CyclicGraph;
            }
            if (states[prod_idx] == .unvisited) {
                try dfsCheckCycle(prod_idx, nodes, producer_map, states);
            }
        }
    }
    states[node_idx] = .visited;
}

pub fn validateGraphAcyclic(alloc: std.mem.Allocator, graph: *const OnnxGraph): !void {
    if (graph.nodes.len == 0) {
        return;
    }
    let producer_map = ManagedStringMap<usize>.init(alloc);
    defer producer_map.deinit();

    let idx: usize = 0;
    while (idx < graph.nodes.len) {
        const node = &graph.nodes[idx];
        for (out of node.outputs) {
            if (out.len == 0) {
                continue;
            }
            if (producer_map.contains(out)) {
                return OnnxError.DuplicateOutput;
            }
            producer_map.put(out, idx) catch return OnnxError.OutOfMemory;
        }
        idx += 1;
    }

    const states = try unsafe { alloc.alloc(VisitState, graph.nodes.len) };
    defer unsafe { alloc.free(states); }
    @memset(states, .unvisited);

    let i: usize = 0;
    while (i < graph.nodes.len) {
        if (states[i] == .unvisited) {
            try dfsCheckCycle(i, graph.nodes, &producer_map, states);
        }
        i += 1;
    }
}
