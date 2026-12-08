// SelfCell: container pairing an owned backing value with a derived parsed representation
// (port of symbolic-common/src/cell.rs).
const std = @import("std");
import { ByteView } from "./byteview.cp";

/// A container that stores an owner `O` alongside a value `D` derived from `O`.
///
/// Mirrors `symbolic_common::SelfCell<O, D>` for ergonomic ownership of binary buffers
/// paired with their parsed headers or symbol tables.
pub struct SelfCell<O, D> {
    owner_val: O,
    derived_val: D,

    /// Construct a `SelfCell` from an owner and its already-derived view.
    pub static fn init(owner_val: O, derived_val: D): SelfCell<O, D> {
        return SelfCell<O, D> {
            owner_val: owner_val,
            derived_val: derived_val,
        };
    }

    /// Return a copy/read-only view of the owner.
    pub fn owner(): O {
        return _.owner_val;
    }

    /// Return a mutable pointer to the owner.
    pub fn ownerMut(*_): *O {
        return &_.owner_val;
    }

    /// Return a copy/read-only view of the derived value.
    pub fn get(): D {
        return _.derived_val;
    }

    /// Return a mutable pointer to the derived value.
    pub fn getMut(*_): *D {
        return &_.derived_val;
    }

    /// Consume and return the owner value.
    pub fn intoOwner(): O {
        return _.owner_val;
    }
}

/// Metadata summary derived from a `ByteView` for `ByteViewCell`.
pub struct ByteViewHeader {
    magic: [4]u8,
    size: usize,
    checksum: u32,

    pub static fn parse(data: []const u8): ByteViewHeader {
        let m: [4]u8 = [0, 0, 0, 0];
        const copy_n = if (data.len < 4) data.len else 4;
        for (i of 0..copy_n) {
            m[i] = data[i];
        }
        // Simple FNV-1a 32-bit checksum for fast integrity tagging
        let h: u32 = 2166136261;
        for (b of data) {
            h ^= @as(u32, b);
            h *%= 16777619;
        }
        return ByteViewHeader {
            magic: m,
            size: data.len,
            checksum: h,
        };
    }
}

/// Convenience `SelfCell` pairing a `ByteView` owner with a parsed `ByteViewHeader`.
pub struct ByteViewCell {
    cell: SelfCell<ByteView, ByteViewHeader>,

    pub static fn init(view: ByteView): ByteViewCell {
        const hdr = ByteViewHeader.parse(view.asSlice());
        return ByteViewCell {
            cell: SelfCell<ByteView, ByteViewHeader>.init(view, hdr),
        };
    }

    pub fn owner(): ByteView {
        return _.cell.owner();
    }

    pub fn get(): ByteViewHeader {
        return _.cell.get();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.cell.ownerMut().deinit(alloc);
    }
}
