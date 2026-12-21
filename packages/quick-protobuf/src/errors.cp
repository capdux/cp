// quick-protobuf/src/errors.cp
// Error types and formatting helpers matching crates.io/quick-protobuf@0.8.1 (src/errors.rs).

const std = @import("std");

pub enum PbErrorKind: u8 {
    Ok = 0,
    Io = 1,
    Utf8 = 2,
    Deprecated = 3,
    UnknownWireType = 4,
    Varint = 5,
    Message = 6,
    Map = 7,
    UnexpectedEndOfBuffer = 8,
    OutputBufferTooSmall = 9,
}

pub const PbErrorSet = error {
    Io,
    Utf8,
    Deprecated,
    UnknownWireType,
    Varint,
    Message,
    Map,
    UnexpectedEndOfBuffer,
    OutputBufferTooSmall,
    OutOfMemory,
};

pub struct PbError {
    pub kind: PbErrorKind,
    pub wire_type: u8,
    pub map_tag: u8,
    pub detail: []const u8,

    pub static fn ok(): PbError { return PbError { kind: PbErrorKind.Ok, wire_type: 0, map_tag: 0, detail: "" }; }
    pub static fn io(msg: []const u8): PbError { return PbError { kind: PbErrorKind.Io, wire_type: 0, map_tag: 0, detail: msg }; }
    pub static fn utf8(): PbError { return PbError { kind: PbErrorKind.Utf8, wire_type: 0, map_tag: 0, detail: "invalid UTF-8 sequence" }; }
    pub static fn deprecated(feature: []const u8): PbError { return PbError { kind: PbErrorKind.Deprecated, wire_type: 0, map_tag: 0, detail: feature }; }
    pub static fn unknownWireType(wt: u8): PbError { return PbError { kind: PbErrorKind.UnknownWireType, wire_type: wt, map_tag: 0, detail: "unknown wire type" }; }
    pub static fn varint(): PbError { return PbError { kind: PbErrorKind.Varint, wire_type: 0, map_tag: 0, detail: "cannot decode varint" }; }
    pub static fn message(msg: []const u8): PbError { return PbError { kind: PbErrorKind.Message, wire_type: 0, map_tag: 0, detail: msg }; }
    pub static fn mapTag(tag: u8): PbError { return PbError { kind: PbErrorKind.Map, wire_type: 0, map_tag: tag, detail: "unexpected map tag" }; }
    pub static fn unexpectedEndOfBuffer(): PbError { return PbError { kind: PbErrorKind.UnexpectedEndOfBuffer, wire_type: 0, map_tag: 0, detail: "unexpected end of buffer" }; }
    pub static fn outputBufferTooSmall(): PbError { return PbError { kind: PbErrorKind.OutputBufferTooSmall, wire_type: 0, map_tag: 0, detail: "output buffer too small" }; }
    pub fn isOk(): bool { return _.kind == PbErrorKind.Ok; }

    pub fn toErrorSet(): PbErrorSet {
        return switch (_.kind) {
            PbErrorKind.Ok => PbErrorSet.Message,
            PbErrorKind.Io => PbErrorSet.Io,
            PbErrorKind.Utf8 => PbErrorSet.Utf8,
            PbErrorKind.Deprecated => PbErrorSet.Deprecated,
            PbErrorKind.UnknownWireType => PbErrorSet.UnknownWireType,
            PbErrorKind.Varint => PbErrorSet.Varint,
            PbErrorKind.Message => PbErrorSet.Message,
            PbErrorKind.Map => PbErrorSet.Map,
            PbErrorKind.UnexpectedEndOfBuffer => PbErrorSet.UnexpectedEndOfBuffer,
            PbErrorKind.OutputBufferTooSmall => PbErrorSet.OutputBufferTooSmall,
        };
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            PbErrorKind.Ok => try unsafe { allocator.dupe(u8, "ok") },
            PbErrorKind.Io => try std.fmt.allocPrint(allocator, "IO error: {s}", .{ _.detail }),
            PbErrorKind.Utf8 => try unsafe { allocator.dupe(u8, "UTF-8 error: invalid UTF-8 sequence") },
            PbErrorKind.Deprecated => try std.fmt.allocPrint(allocator, "Feature '{s}' has been deprecated", .{ _.detail }),
            PbErrorKind.UnknownWireType => try std.fmt.allocPrint(allocator, "Unknown wire type '{d}', must be less than 6", .{ _.wire_type }),
            PbErrorKind.Varint => try unsafe { allocator.dupe(u8, "Cannot decode varint") },
            PbErrorKind.Message => try std.fmt.allocPrint(allocator, "Error while parsing message: {s}", .{ _.detail }),
            PbErrorKind.Map => try std.fmt.allocPrint(allocator, "Unexpected map tag: '{d}', expecting 1 or 2", .{ _.map_tag }),
            PbErrorKind.UnexpectedEndOfBuffer => try unsafe { allocator.dupe(u8, "Unexpected end of buffer") },
            PbErrorKind.OutputBufferTooSmall => try unsafe { allocator.dupe(u8, "Output buffer too small") },
        };
    }
}

export { PbErrorKind, PbErrorSet, PbError };
