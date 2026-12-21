// packages/v-frame/src/frame/index.cp
// YUV video frame container (`Frame<T>`) and validating `FrameBuilder`.
const std = @import("std");
import { ChromaSubsampling, ChromaDimensions } from "../chroma.cp";
import { assertPixelType, isValidBitDepth, matchesBitDepth, pixelByteWidth } from "../pixel.cp";
import { Plane, PlaneGeometry, CopyError } from "../plane/index.cp";
import { FrameError, describeFrameError } from "./error.cp";

export { FrameError, describeFrameError } from "./error.cp";

/// Contains the planes representing one YUV video frame (Y luma + optional U, V chroma).
pub fn Frame(comptime T: type): type {
    assertPixelType(T);
    return struct {
        const Self = @This();
        pub y_plane: Plane(T),
        pub u_plane: Plane(T)?,
        pub v_plane: Plane(T)?,
        pub subsampling: ChromaSubsampling,
        pub bit_depth: u8,

        /// Free all plane buffers owned by this frame.
        pub fn deinit(*_) {
            _.y_plane.deinit();
            if (_.u_plane != null) {
                _.u_plane.?.deinit();
            }
            if (_.v_plane != null) {
                _.v_plane.?.deinit();
            }
        }

        /// Deep-clone this frame and all of its planes.
        pub fn clone(): !Self {
            let y_copy = _.y_plane.clone()?;
            errdefer y_copy.deinit();
            let u_copy: Plane(T)? = if (u := _.u_plane) u.clone()? else null;
            errdefer { if (u_copy != null) { u_copy.?.deinit(); } }
            let v_copy: Plane(T)? = if (v := _.v_plane) v.clone()? else null;
            return Self{
                .y_plane = y_copy,
                .u_plane = u_copy,
                .v_plane = v_copy,
                .subsampling = _.subsampling,
                .bit_depth = _.bit_depth,
            };
        }

        /// Return an immutable pointer to plane `index` (0=Y, 1=U, 2=V), or `null`.
        pub fn plane(index: usize): (*const Plane(T))? {
            return switch (index) {
                0 => &_.y_plane,
                1 => if (_.u_plane != null) &_.u_plane.? else null,
                2 => if (_.v_plane != null) &_.v_plane.? else null,
                else => null,
            };
        }

        /// Return a mutable pointer to plane `index` (0=Y, 1=U, 2=V), or `null`.
        pub fn planeMut(*_, index: usize): (*Plane(T))? {
            return switch (index) {
                0 => &_.y_plane,
                1 => if (_.u_plane != null) &_.u_plane.? else null,
                2 => if (_.v_plane != null) &_.v_plane.? else null,
                else => null,
            };
        }

        pub fn width(): usize {
            return _.y_plane.width();
        }

        pub fn height(): usize {
            return _.y_plane.height();
        }

        pub fn chromaDimensions(): ChromaDimensions? {
            return _.subsampling.chromaDimensions(_.y_plane.width(), _.y_plane.height());
        }

        /// Total visible byte count across all present planes (little-endian packed).
        pub fn totalVisibleBytes(): usize {
            const bw = pixelByteWidth(T);
            let total = _.y_plane.geometry().visiblePixelCount() * bw;
            if (u := _.u_plane) total += u.geometry().visiblePixelCount() * bw;
            if (v := _.v_plane) total += v.geometry().visiblePixelCount() * bw;
            return total;
        }

        /// Extend border padding on all present planes.
        pub fn extendAllPadding(*_) {
            _.y_plane.extendPadding();
            if (_.u_plane != null) _.u_plane.?.extendPadding();
            if (_.v_plane != null) _.v_plane.?.extendPadding();
        }

        /// Pack all visible planes sequentially (Y, then U, then V) into a newly allocated byte buffer.
        pub fn toPackedYuvBytes(alloc: std.mem.Allocator): ![]u8 {
            const bw = pixelByteWidth(T);
            const y_bytes = _.y_plane.geometry().visiblePixelCount() * bw;
            const total = _.totalVisibleBytes();
            const out = unsafe { alloc.alloc(u8, total) }?;
            errdefer { unsafe { alloc.free(out); } }
            _.y_plane.copyToU8Slice(out[0..y_bytes])?;
            let off = y_bytes;
            if (u := _.u_plane) {
                const u_bytes = u.geometry().visiblePixelCount() * bw;
                u.copyToU8Slice(out[off .. off + u_bytes])?;
                off += u_bytes;
            }
            if (v := _.v_plane) {
                const v_bytes = v.geometry().visiblePixelCount() * bw;
                v.copyToU8Slice(out[off .. off + v_bytes])?;
            }
            return out;
        }

        pub fn eql(other: Self): bool {
            if (_.subsampling != other.subsampling or _.bit_depth != other.bit_depth) return false;
            if (!_.y_plane.eql(other.y_plane)) return false;
            if ((_.u_plane == null) != (other.u_plane == null)) return false;
            if (_.u_plane != null and !_.u_plane.?.eql(other.u_plane.?)) return false;
            if ((_.v_plane == null) != (other.v_plane == null)) return false;
            if (_.v_plane != null and !_.v_plane.?.eql(other.v_plane.?)) return false;
            return true;
        }
    };
}

/// Validating builder for constructing `Frame<T>` instances with optional luma/chroma padding.
pub struct FrameBuilder {
    width: usize,
    height: usize,
    subsampling: ChromaSubsampling,
    bit_depth: u8,
    pad_left: usize = 0,
    pad_right: usize = 0,
    pad_top: usize = 0,
    pad_bottom: usize = 0,

    pub static fn new(width: usize, height: usize, subsampling: ChromaSubsampling, bit_depth: u8): FrameBuilder {
        return FrameBuilder{
            .width = width,
            .height = height,
            .subsampling = subsampling,
            .bit_depth = bit_depth,
        };
    }

    pub fn lumaPaddingLeft(*_, pad: usize): *FrameBuilder {
        _.pad_left = pad;
        return _;
    }

    pub fn lumaPaddingRight(*_, pad: usize): *FrameBuilder {
        _.pad_right = pad;
        return _;
    }

    pub fn lumaPaddingTop(*_, pad: usize): *FrameBuilder {
        _.pad_top = pad;
        return _;
    }

    pub fn lumaPaddingBottom(*_, pad: usize): *FrameBuilder {
        _.pad_bottom = pad;
        return _;
    }

    /// Convenience helper to set uniform padding on all four sides of the luma plane.
    pub fn lumaPaddingAll(*_, pad: usize): *FrameBuilder {
        _.pad_left = pad;
        _.pad_right = pad;
        _.pad_top = pad;
        _.pad_bottom = pad;
        return _;
    }

    /// Construct a validated `Frame<T>` allocating all planes with 64-byte SIMD alignment.
    pub fn build(comptime T: type, alloc: std.mem.Allocator): !Frame(T) {
        assertPixelType(T);
        if (!isValidBitDepth(_.bit_depth)) {
            return error.UnsupportedBitDepth;
        }
        if (!matchesBitDepth(T, _.bit_depth)) {
            return error.DataTypeMismatch;
        }
        const luma_geom = PlaneGeometry.new(
            _.width,
            _.height,
            _.pad_left,
            _.pad_right,
            _.pad_top,
            _.pad_bottom,
            1,
            1,
        ) orelse return error.UnsupportedResolution;

        const chroma_geom_opt = luma_geom.forSubsampling(_.subsampling) catch {
            return error.UnsupportedResolution;
        };

        let y_plane = Plane(T).new(alloc, luma_geom) catch return error.OutOfMemory;
        errdefer y_plane.deinit();

        let u_plane: Plane(T)? = null;
        let v_plane: Plane(T)? = null;
        if (cg := chroma_geom_opt) {
            u_plane = Plane(T).new(alloc, cg) catch return error.OutOfMemory;
            errdefer { if (u_plane != null) { u_plane.?.deinit(); } }
            v_plane = Plane(T).new(alloc, cg) catch return error.OutOfMemory;
        }

        return Frame(T){
            .y_plane = y_plane,
            .u_plane = u_plane,
            .v_plane = v_plane,
            .subsampling = _.subsampling,
            .bit_depth = _.bit_depth,
        };
    }
}
