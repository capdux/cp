// packages/gix-utils/src/bstr.cp — Byte-string conversion utilities (mirrors gix_utils::bstr)

const std = @import("std");
import { Vec } from "cap:collections";

/// Borrowed byte-string view bridging `string`, `[]const u8`, and `Vec<u8>`.
pub struct BStrView {
    pub bytes: []const u8 = "";

    pub static fn fromSlice(data: []const u8): BStrView {
        return BStrView { bytes: data };
    }

    pub static fn fromString(s: string): BStrView {
        return BStrView { bytes: s };
    }

    pub static fn fromVec(v: *const Vec<u8>): BStrView {
        return BStrView { bytes: v.asSlice() };
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    pub fn asBytes(): []const u8 {
        return _.bytes;
    }

    pub fn eql(other: []const u8): bool {
        return std.mem.eql(u8, _.bytes, other);
    }
}

/// Convert a byte slice into a borrowed `BStrView`.
pub fn asBStr(data: []const u8): BStrView {
    return BStrView.fromSlice(data);
}

/// Convert an optional byte slice into an optional `BStrView`.
pub fn asBStrOpt(data: ([]const u8)?): BStrView? {
    if (d := data) {
        return BStrView.fromSlice(d);
    }
    return null;
}
