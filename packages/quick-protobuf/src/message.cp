// quick-protobuf/src/message.cp
// Message metadata, unknown-field representation, and dynamic message hooks
// matching crates.io/quick-protobuf@0.8.1 (src/message.rs).

const std = @import("std");
import {
    WIRE_TYPE_VARINT,
    WIRE_TYPE_FIXED64,
    WIRE_TYPE_LENGTH_DELIMITED,
    WIRE_TYPE_FIXED32,
    makeTag,
    sizeofTag,
    sizeofVarint,
    sizeofLen,
} from "./sizeofs.cp";

/// Metadata descriptor for a protobuf message (`MessageInfo::PATH`).
pub struct MessageInfo {
    pub path: []const u8,
    pub package_name: []const u8,
    pub message_name: []const u8,

    pub static fn init(path: []const u8): MessageInfo {
        let pkg: []const u8 = "";
        let name: []const u8 = path;
        let i: usize = path.len;
        while (i > 0) {
            i -= 1;
            if (path[i] == '.') {
                pkg = path[0..i];
                name = path[i + 1 ..];
                break;
            }
        }
        return MessageInfo {
            path: path,
            package_name: pkg,
            message_name: name,
        };
    }
}

/// Decoded protobuf field header (field number + wire type + raw tag).
pub struct FieldHeader {
    pub tag: u32,
    pub field_number: u32,
    pub wire_type: u8,

    pub static fn fromTag(tag: u32): FieldHeader {
        return FieldHeader {
            tag: tag,
            field_number: tag >> 3,
            wire_type: (tag & 0x7) as u8,
        };
    }
}

/// Kind of value stored in a captured unknown field.
pub enum UnknownValueKind: u8 {
    Varint = 0,
    Fixed64 = 1,
    LengthDelimited = 2,
    Fixed32 = 5,
}

/// A single preserved unknown protobuf field (for roundtrip fidelity).
pub struct UnknownField {
    pub field_number: u32,
    pub kind: UnknownValueKind,
    pub varint_val: u64,
    pub fixed64_val: u64,
    pub fixed32_val: u32,
    pub bytes_val: []const u8,

    pub static fn fromVarint(field_number: u32, v: u64): UnknownField {
        return UnknownField {
            field_number: field_number,
            kind: UnknownValueKind.Varint,
            varint_val: v,
            fixed64_val: 0,
            fixed32_val: 0,
            bytes_val: "",
        };
    }

    pub static fn fromFixed64(field_number: u32, v: u64): UnknownField {
        return UnknownField {
            field_number: field_number,
            kind: UnknownValueKind.Fixed64,
            varint_val: 0,
            fixed64_val: v,
            fixed32_val: 0,
            bytes_val: "",
        };
    }

    pub static fn fromFixed32(field_number: u32, v: u32): UnknownField {
        return UnknownField {
            field_number: field_number,
            kind: UnknownValueKind.Fixed32,
            varint_val: 0,
            fixed64_val: 0,
            fixed32_val: v,
            bytes_val: "",
        };
    }

    pub static fn fromBytes(field_number: u32, data: []const u8): UnknownField {
        return UnknownField {
            field_number: field_number,
            kind: UnknownValueKind.LengthDelimited,
            varint_val: 0,
            fixed64_val: 0,
            fixed32_val: 0,
            bytes_val: data,
        };
    }

    pub fn wireType(): u8 {
        return switch (_.kind) {
            UnknownValueKind.Varint => WIRE_TYPE_VARINT,
            UnknownValueKind.Fixed64 => WIRE_TYPE_FIXED64,
            UnknownValueKind.LengthDelimited => WIRE_TYPE_LENGTH_DELIMITED,
            UnknownValueKind.Fixed32 => WIRE_TYPE_FIXED32,
        };
    }

    pub fn tag(): u32 {
        return makeTag(_.field_number, _.wireType());
    }

    pub fn encodedSize(): usize {
        const tag_sz = sizeofTag(_.tag());
        return switch (_.kind) {
            UnknownValueKind.Varint => tag_sz + sizeofVarint(_.varint_val),
            UnknownValueKind.Fixed64 => tag_sz + 8,
            UnknownValueKind.Fixed32 => tag_sz + 4,
            UnknownValueKind.LengthDelimited => tag_sz + sizeofLen(_.bytes_val.len),
        };
    }
}

/// Collection of unknown fields preserved during message parsing.
pub struct UnknownFields {
    pub allocator: std.mem.Allocator,
    pub fields: std.ArrayList(UnknownField),

    pub static fn init(allocator: std.mem.Allocator): UnknownFields {
        return UnknownFields {
            allocator: allocator,
            fields: .empty,
        };
    }

    pub fn deinit(*_) {
        _.fields.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.fields.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.fields.items.len;
    }

    pub fn isEmpty(): bool {
        return _.fields.items.len == 0;
    }

    pub fn push(*_, f: UnknownField): !void {
        try _.fields.append(_.allocator, f);
    }

    pub fn encodedSize(): usize {
        let total: usize = 0;
        for (f of _.fields.items) {
            total += f.encodedSize();
        }
        return total;
    }
}

export {
    MessageInfo,
    FieldHeader,
    UnknownValueKind,
    UnknownField,
    UnknownFields,
};
