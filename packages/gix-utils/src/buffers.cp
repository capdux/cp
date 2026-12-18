// packages/gix-utils/src/buffers.cp — Double-buffering utilities (mirrors gix_utils::buffers)

const std = @import("std");
import { CpVec } from "cap:col";

/// A utility to do buffer-swapping with.
/// Use `src` to read from and `dest` to write to, and after changing data, call `swap()`.
pub struct Buffers {
    pub src: CpVec<u8> = CpVec<u8>.new();
    pub dest: CpVec<u8> = CpVec<u8>.new();

    pub static fn init(): Buffers {
        return Buffers {
            src: .{},
            dest: .{},
        };
    }

    pub fn deinit(*_) {
        _.src.deinit();
        _.dest.deinit();
    }

    /// Clear all buffers, which should be called once processing is done.
    pub fn clear(*_) {
        _.src.clear();
        _.dest.clear();
    }

    /// Swap `src` and `dest` after `dest` has been written.
    pub fn swap(*_) {
        const tmp = _.src;
        _.src = _.dest;
        _.dest = tmp;
    }

    /// Append bytes into `src`.
    pub fn setSrc(*_, data: []const u8) {
        _.src.clear();
        for (i of 0..data.len) {
            _.src.push(data[i]);
        }
    }

    /// Append bytes into `dest`.
    pub fn writeDest(*_, data: []const u8) {
        for (i of 0..data.len) {
            _.dest.push(data[i]);
        }
    }

    /// Use an external read-only input slice `ro` as the initial source before the first swap.
    pub fn useForeignSrc(*_, ro: []const u8): WithForeignSource {
        _.clear();
        return WithForeignSource {
            ro_src: ro,
            src: &_.src,
            dest: &_.dest,
        };
    }
}

/// Pair of `(source_slice, dest_buffer_ptr)` returned by `WithForeignSource.srcAndDest()`.
pub struct SrcAndDest {
    pub src: []const u8;
    pub dest: *CpVec<u8>;
}

/// Buffer-swapping helper supporting a read-only one-time external source buffer.
pub struct WithForeignSource {
    pub ro_src: ([]const u8)? = null;
    pub src: *CpVec<u8>;
    dest: *CpVec<u8>;

    /// Must be called after every change (when `dest` was written).
    pub fn swap(*_) {
        _.ro_src = null;
        const tmp = _.src;
        _.src = _.dest;
        _.dest = tmp;
        _.dest.clear();
    }

    /// Obtain `(source, destination)`, reading from `ro_src` exactly once before the first swap.
    pub fn srcAndDest(*_): SrcAndDest {
        if (ro := _.ro_src) {
            return SrcAndDest { src: ro, dest: _.dest };
        }
        return SrcAndDest { src: _.src.asSlice(), dest: _.dest };
    }
}
