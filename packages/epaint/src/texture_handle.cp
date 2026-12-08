// packages/epaint/src/texture_handle.cp — Ref-counted handle to a managed texture (epaint::TextureHandle)
const std = @import("std");
import { Vec2 } from "../../emath/src/index.cp";
import { TextureId } from "./mesh.cp";
import { ImageData, ImageDelta, TextureOptions } from "./image.cp";
import { TextureManager } from "./textures.cp";

/// Handle to a GPU texture managed by a `TextureManager`.
///
/// Cloning calls `retain` on the manager; releasing calls `free`.
pub struct TextureHandle {
    tex_mngr: *TextureManager,
    id: TextureId,

    /// Create a new handle wrapping an already-allocated `TextureId`.
    pub static fn new(tex_mngr: *TextureManager, id: TextureId): TextureHandle {
        return TextureHandle{
            tex_mngr: tex_mngr,
            id: id,
        };
    }

    /// Return the underlying `TextureId`.
    pub fn getId(): TextureId {
        return _.id;
    }

    /// Clone this handle, incrementing the texture's retain count.
    pub fn clone(): TextureHandle! {
        _.tex_mngr.retain(_.id)?;
        return TextureHandle{
            tex_mngr: _.tex_mngr,
            id: _.id,
        };
    }

    /// Release this handle, decrementing the texture's retain count.
    pub fn release(*_, alloc: std.mem.Allocator): ! {
        _.tex_mngr.free(alloc, _.id)?;
    }

    /// Assign a new full image to this texture.
    pub fn set(*_, alloc: std.mem.Allocator, image: ImageData, options: TextureOptions): ! {
        _.tex_mngr.set(alloc, _.id, ImageDelta.full(image, options))?;
    }

    /// Assign a new image to a sub-region of this texture.
    pub fn setPartial(*_, alloc: std.mem.Allocator, pos: [2]usize, image: ImageData, options: TextureOptions): ! {
        _.tex_mngr.set(alloc, _.id, ImageDelta.partial(pos, image, options))?;
    }

    /// Resolution `[width, height]` in texels, or `[0, 0]` if not found.
    pub fn resolution(): [2]usize {
        if (m := _.tex_mngr.meta(_.id)) {
            return m.resolution;
        }
        return [0, 0];
    }

    /// Resolution as `Vec2`.
    pub fn resolutionVec2(): Vec2 {
        const res = _.resolution();
        return Vec2.new(f32(res[0]), f32(res[1]));
    }

    /// `width * height * bytes_per_pixel`.
    pub fn byteSize(): usize {
        if (m := _.tex_mngr.meta(_.id)) {
            return m.bytesUsed();
        }
        return 0;
    }

    /// `width / max(height, 1)`.
    pub fn aspectRatio(): f32 {
        const res = _.resolution();
        const h: usize = if (res[1] < 1) 1 else res[1];
        return f32(res[0]) / f32(h);
    }

    /// Debug name of this texture.
    pub fn name(): []const u8 {
        if (m := _.tex_mngr.meta(_.id)) {
            return m.name;
        }
        return "<none>";
    }

    /// Equality comparison by `TextureId`.
    pub fn eq(other: TextureHandle): bool {
        return _.id.eq(other.id);
    }
}
