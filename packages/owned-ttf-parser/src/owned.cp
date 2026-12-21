// Owned version of `Face` (`OwnedFace`) mirroring `owned_ttf_parser::owned`.

const std = @import("std");
import { Tag } from "font-types";
import { Face, FaceParsingError } from "./convert.cp";

pub struct OwnedFaceResult {
    pub ok: bool,
    pub value: OwnedFace,
    pub err: FaceParsingError,
}

/// An owned version of font `Face` that owns its heap-allocated font byte buffer.
pub struct OwnedFace {
    alloc: std.mem.Allocator,
    data: []u8,
    pub face: Face,
    owns_data: bool,

    pub static fn empty(alloc: std.mem.Allocator): OwnedFace {
        return OwnedFace { alloc: alloc, data: &.{}, face: Face.empty(), owns_data: false };
    }

    pub static fn fromOwnedSlice(alloc: std.mem.Allocator, data: []u8, index: u32): OwnedFaceResult {
        const res = Face.parse(data, index);
        if (res.ok) {
            return OwnedFaceResult {
                ok: true,
                value: OwnedFace { alloc: alloc, data: data, face: res.value, owns_data: true },
                err: FaceParsingError.MalformedFont,
            };
        }
        unsafe { alloc.free(data); }
        return OwnedFaceResult { ok: false, value: OwnedFace.empty(alloc), err: res.err };
    }

    pub static fn fromVec(alloc: std.mem.Allocator, list: *std.ArrayList(u8), index: u32): OwnedFaceResult {
        const owned = list.toOwnedSlice(alloc) catch return OwnedFaceResult { ok: false, value: OwnedFace.empty(alloc), err: FaceParsingError.MalformedFont };
        return OwnedFace.fromOwnedSlice(alloc, owned, index);
    }

    pub static fn fromSliceCopy(alloc: std.mem.Allocator, src: []const u8, index: u32): OwnedFaceResult {
        const dup = unsafe { alloc.dupe(u8, src) } catch return OwnedFaceResult { ok: false, value: OwnedFace.empty(alloc), err: FaceParsingError.MalformedFont };
        return OwnedFace.fromOwnedSlice(alloc, dup, index);
    }

    pub fn asFaceRef(*_): *const Face { return &_.face; }
    pub fn asFaceMut(*_): *Face { return &_.face; }
    pub fn asSlice(): []const u8 { return _.data; }

    pub fn intoVec(*_): []u8 {
        const out = _.data;
        _.data = _.data[0..0];
        _.owns_data = false;
        return out;
    }

    pub fn setVariation(*_, axis: Tag, value: f32): bool {
        return _.face.setVariation(axis, value);
    }

    pub fn deinit(*_) {
        if (_.owns_data and _.data.len > 0) {
            unsafe { _.alloc.free(_.data); }
            _.data = _.data[0..0];
            _.owns_data = false;
        }
    }
}
