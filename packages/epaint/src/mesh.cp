// packages/epaint/src/mesh.cp — 2D textured triangle meshes, Vertex, Mesh16, TextureId, WHITE_UV (epaint::mesh)
const std = @import("std");
import { Pos2, pos2, Rect, Rot2, TSTransform, Vec2 } from "../../emath/src/index.cp";
import { Color32 } from "../../ecolor/src/index.cp";
import { OwnedList } from "./util.cp";

/// The UV coordinate of a white region of the texture mesh.
///
/// The default egui/epaint texture has the top-left corner pixel fully white.
pub const WHITE_UV: Pos2 = Pos2{ x: 0.0, y: 0.0 };

/// What texture to use in a `Mesh`.
///
/// If you don't want to use a texture, use `TextureId.default()` (`Managed(0)`) and `WHITE_UV`.
pub enum TextureId {
    /// Textures allocated using `TextureManager`.
    /// The first texture (`Managed(0)`) is used for the font atlas.
    Managed(u64),
    /// User-defined texture ID managed by the backend renderer.
    User(u64),

    /// The default epaint font texture (`Managed(0)`).
    pub static fn default(): TextureId {
        return TextureId{ Managed: 0 };
    }

    /// Create a managed texture ID.
    pub static fn managed(id: u64): TextureId {
        return TextureId{ Managed: id };
    }

    /// Create a user texture ID.
    pub static fn user(id: u64): TextureId {
        return TextureId{ User: id };
    }

    /// Equality comparison.
    pub fn eq(other: TextureId): bool {
        switch (_) {
            .Managed a => {
                switch (other) {
                    .Managed b => return a == b,
                    .User => return false,
                }
            },
            .User a => {
                switch (other) {
                    .User b => return a == b,
                    .Managed => return false,
                }
            },
        }
    }

    /// Ordering comparison (`Managed` < `User`, then by id).
    pub fn cmp(other: TextureId): std.math.Order {
        switch (_) {
            .Managed a => {
                switch (other) {
                    .Managed b => return std.math.order(a, b),
                    .User => return .lt,
                }
            },
            .User a => {
                switch (other) {
                    .Managed => return .gt,
                    .User b => return std.math.order(a, b),
                }
            },
        }
    }

    /// Compute a 64-bit hash key for map lookups.
    pub fn hash(): u64 {
        switch (_) {
            .Managed id => return id *% 0x9E3779B97F4A7C15,
            .User id => return (id *% 0x9E3779B97F4A7C15) ^ 0xA5A5A5A5A5A5A5A5,
        }
    }
}

/// The 2D vertex type, GPU-friendly layout.
pub struct Vertex {
    /// Logical pixel coordinates (points). `(0, 0)` is top-left.
    pos: Pos2 = Pos2.ZERO,
    /// Normalized texture coordinates. `(0, 0)` is top-left, `(1, 1)` is bottom-right.
    uv: Pos2 = Pos2.ZERO,
    /// sRGBA with premultiplied alpha.
    color: Color32 = Color32.TRANSPARENT,

    /// An untextured vertex using `WHITE_UV`.
    pub static fn untextured(pos: Pos2, color: Color32): Vertex {
        return Vertex{
            pos: pos,
            uv: WHITE_UV,
            color: color,
        };
    }

    /// Construct a vertex with explicit pos, uv, color.
    pub static fn init(pos: Pos2, uv: Pos2, color: Color32): Vertex {
        return Vertex{
            pos: pos,
            uv: uv,
            color: color,
        };
    }

    /// Default zeroed vertex.
    pub static fn default(): Vertex {
        return Vertex{
            pos: Pos2.ZERO,
            uv: Pos2.ZERO,
            color: Color32.TRANSPARENT,
        };
    }

    /// Equality comparison.
    pub fn eq(other: Vertex): bool {
        return _.pos.eq(other.pos) && _.uv.eq(other.uv) && _.color.eql(other.color);
    }
}

/// A version of `Mesh` that uses 16-bit indices for legacy render backends.
pub struct Mesh16 {
    /// Triangle indices (length is always a multiple of 3).
    indices: OwnedList<u16> = OwnedList<u16>.init(),
    /// Vertex data indexed by `indices`.
    vertices: OwnedList<Vertex> = OwnedList<Vertex>.init(),
    /// The texture to use when drawing these triangles.
    texture_id: TextureId = TextureId{ Managed: 0 },

    /// Release heap memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.indices.deinit(alloc);
        _.vertices.deinit(alloc);
    }

    /// Are all indices within the bounds of the contained vertices?
    pub fn isValid(): bool {
        if (_.vertices.items.len > 65535) {
            return false;
        }
        const n: u16 = u16(_.vertices.items.len);
        for (idx of _.indices.items) {
            if (idx >= n) return false;
        }
        return true;
    }

    /// True if both indices and vertices are empty.
    pub fn isEmpty(): bool {
        return _.indices.items.len == 0 && _.vertices.items.len == 0;
    }
}

/// Textured triangles in two dimensions.
pub struct Mesh {
    /// Draw as triangles (length is always a multiple of 3).
    indices: OwnedList<u32> = OwnedList<u32>.init(),
    /// Vertex data indexed by `indices`.
    vertices: OwnedList<Vertex> = OwnedList<Vertex>.init(),
    /// The texture to use when drawing these triangles.
    texture_id: TextureId = TextureId{ Managed: 0 },

    /// Default empty mesh using `TextureId.default()`.
    pub static fn default(): Mesh {
        return Mesh{
            indices: OwnedList<u32>.init(),
            vertices: OwnedList<Vertex>.init(),
            texture_id: TextureId.default(),
        };
    }

    /// Create an empty mesh bound to a specific texture.
    pub static fn withTexture(texture_id: TextureId): Mesh {
        return Mesh{
            indices: OwnedList<u32>.init(),
            vertices: OwnedList<Vertex>.init(),
            texture_id: texture_id,
        };
    }

    /// Free allocated vertex and index buffers.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.indices.deinit(alloc);
        _.vertices.deinit(alloc);
    }

    /// Deep-clone this mesh into a newly allocated `Mesh`.
    pub fn clone(alloc: std.mem.Allocator): Mesh! {
        let out = Mesh.withTexture(_.texture_id);
        errdefer out.deinit(alloc);
        out.indices.appendSlice(alloc, _.indices.items)?;
        out.vertices.appendSlice(alloc, _.vertices.items)?;
        return out;
    }

    /// Restore to empty state without releasing backing capacity.
    pub fn clear(*_) {
        _.indices.clearRetainingCapacity();
        _.vertices.clearRetainingCapacity();
    }

    /// Returns the amount of memory used by the mesh struct, vertices, and indices.
    pub fn bytesUsed(): usize {
        return @sizeOf(Mesh)
            + _.vertices.items.len * @sizeOf(Vertex)
            + _.indices.items.len * @sizeOf(u32);
    }

    /// Are all indices within the bounds of the contained vertices?
    pub fn isValid(): bool {
        if (_.vertices.items.len > std.math.maxInt(u32)) {
            return false;
        }
        const n: u32 = u32(_.vertices.items.len);
        for (idx of _.indices.items) {
            if (idx >= n) return false;
        }
        return true;
    }

    /// True if both indices and vertices are empty.
    pub fn isEmpty(): bool {
        return _.indices.items.len == 0 && _.vertices.items.len == 0;
    }

    /// Number of complete triangles in this mesh.
    pub fn triangleCount(): usize {
        return _.indices.items.len / 3;
    }

    /// Retrieve the `tri_idx`-th triangle as `[a, b, c]` vertex indices.
    pub fn triangleAt(tri_idx: usize): [3]u32 {
        const base = tri_idx * 3;
        const tri: [3]u32 = [_.indices.items[base], _.indices.items[base + 1], _.indices.items[base + 2]];
        return tri;
    }

    /// Calculate the axis-aligned bounding rectangle of all vertices.
    pub fn calcBounds(): Rect {
        let bounds = Rect.NOTHING;
        for (v of _.vertices.items) {
            bounds.extendWith(v.pos);
        }
        return bounds;
    }

    /// Append all indices and vertices of `other` into self.
    /// Returns `err.TextureMismatch` if both meshes are non-empty and use different textures.
    pub fn appendRef(*_, alloc: std.mem.Allocator, other: *const Mesh): ! {
        if (_.isEmpty()) {
            _.texture_id = other.texture_id;
        } else if (!other.isEmpty() && !_.texture_id.eq(other.texture_id)) {
            return err.TextureMismatch;
        }

        const index_offset: u32 = u32(_.vertices.items.len);
        _.indices.ensureUnusedCapacity(alloc, other.indices.items.len)?;
        for (idx of other.indices.items) {
            _.indices.appendAssumeCapacity(idx + index_offset);
        }
        _.vertices.appendSlice(alloc, other.vertices.items)?;
    }

    /// Add an untextured colored vertex.
    pub fn coloredVertex(*_, alloc: std.mem.Allocator, pos: Pos2, color: Color32): ! {
        _.vertices.append(alloc, Vertex.untextured(pos, color))?;
    }

    /// Add a vertex with explicit pos, uv, and color.
    pub fn addVertex(*_, alloc: std.mem.Allocator, v: Vertex): ! {
        _.vertices.append(alloc, v)?;
    }

    /// Add a triangle given three vertex indices.
    pub fn addTriangle(*_, alloc: std.mem.Allocator, a: u32, b: u32, c: u32): ! {
        _.indices.ensureUnusedCapacity(alloc, 3)?;
        _.indices.appendAssumeCapacity(a);
        _.indices.appendAssumeCapacity(b);
        _.indices.appendAssumeCapacity(c);
    }

    /// Reserve capacity for additional triangles (3x indices).
    pub fn reserveTriangles(*_, alloc: std.mem.Allocator, additional_triangles: usize): ! {
        _.indices.ensureUnusedCapacity(alloc, 3 * additional_triangles)?;
    }

    /// Reserve capacity for additional vertices.
    pub fn reserveVertices(*_, alloc: std.mem.Allocator, additional: usize): ! {
        _.vertices.ensureUnusedCapacity(alloc, additional)?;
    }

    /// Append a textured, colored axis-aligned rectangle (2 triangles, 4 vertices).
    pub fn addRectWithUv(*_, alloc: std.mem.Allocator, rect: Rect, uv: Rect, color: Color32): ! {
        const idx: u32 = u32(_.vertices.items.len);
        _.indices.ensureUnusedCapacity(alloc, 6)?;
        _.indices.appendAssumeCapacity(idx + 0);
        _.indices.appendAssumeCapacity(idx + 1);
        _.indices.appendAssumeCapacity(idx + 2);
        _.indices.appendAssumeCapacity(idx + 2);
        _.indices.appendAssumeCapacity(idx + 1);
        _.indices.appendAssumeCapacity(idx + 3);

        _.vertices.ensureUnusedCapacity(alloc, 4)?;
        _.vertices.appendAssumeCapacity(Vertex{ pos: rect.leftTop(), uv: uv.leftTop(), color: color });
        _.vertices.appendAssumeCapacity(Vertex{ pos: rect.rightTop(), uv: uv.rightTop(), color: color });
        _.vertices.appendAssumeCapacity(Vertex{ pos: rect.leftBottom(), uv: uv.leftBottom(), color: color });
        _.vertices.appendAssumeCapacity(Vertex{ pos: rect.rightBottom(), uv: uv.rightBottom(), color: color });
    }

    /// Append a uniformly colored untextured rectangle.
    pub fn addColoredRect(*_, alloc: std.mem.Allocator, rect: Rect, color: Color32): ! {
        const uv = Rect.fromMinMax(WHITE_UV, WHITE_UV);
        _.addRectWithUv(alloc, rect, uv, color)?;
    }

    /// Split this mesh into one or more `Mesh16` meshes with 16-bit indices.
    pub fn splitToU16(alloc: std.mem.Allocator): OwnedList<Mesh16>! {
        const MAX_SIZE: u32 = 65535;
        let output = OwnedList<Mesh16>.init();
        errdefer {
            for (*m of output.items) m.deinit(alloc);
            output.deinit(alloc);
        }

        if (_.vertices.items.len <= usize(MAX_SIZE)) {
            let m = Mesh16{
                indices: OwnedList<u16>.init(),
                vertices: OwnedList<Vertex>.init(),
                texture_id: _.texture_id,
            };
            errdefer m.deinit(alloc);
            m.indices.ensureTotalCapacity(alloc, _.indices.items.len)?;
            for (i of _.indices.items) {
                m.indices.appendAssumeCapacity(u16(i));
            }
            m.vertices.appendSlice(alloc, _.vertices.items)?;
            output.append(alloc, m)?;
            return output;
        }

        let index_cursor: usize = 0;
        while (index_cursor < _.indices.items.len) {
            const span_start = index_cursor;
            let min_vindex = _.indices.items[index_cursor];
            let max_vindex = _.indices.items[index_cursor];

            while (index_cursor + 2 < _.indices.items.len) {
                let new_min = min_vindex;
                let new_max = max_vindex;
                for (k of 0..3) {
                    const idx = _.indices.items[index_cursor + k];
                    if (idx < new_min) new_min = idx;
                    if (idx > new_max) new_max = idx;
                }
                const new_span_size = new_max - new_min + 1;
                if (new_span_size <= MAX_SIZE) {
                    min_vindex = new_min;
                    max_vindex = new_max;
                    index_cursor += 3;
                } else {
                    break;
                }
            }

            if (index_cursor == span_start) {
                return err.TriangleSpanTooLarge;
            }

            let m = Mesh16{
                indices: OwnedList<u16>.init(),
                vertices: OwnedList<Vertex>.init(),
                texture_id: _.texture_id,
            };
            errdefer m.deinit(alloc);
            const count = index_cursor - span_start;
            m.indices.ensureTotalCapacity(alloc, count)?;
            for (k of span_start..index_cursor) {
                m.indices.appendAssumeCapacity(u16(_.indices.items[k] - min_vindex));
            }
            m.vertices.appendSlice(alloc, _.vertices.items[usize(min_vindex)..usize(max_vindex) + 1])?;
            output.append(alloc, m)?;
        }
        return output;
    }

    /// Translate all vertex positions by `delta` in-place.
    pub fn translate(*_, delta: Vec2) {
        for (*v of _.vertices.items) {
            v.pos = v.pos.addVec(delta);
        }
    }

    /// Transform all vertex positions by `xform` in-place.
    pub fn transform(*_, xform: TSTransform) {
        for (*v of _.vertices.items) {
            v.pos = xform.mulPos(v.pos);
        }
    }

    /// Rotate all vertex positions by `rot` around `origin` in-place.
    pub fn rotate(*_, rot: Rot2, origin: Pos2) {
        for (*v of _.vertices.items) {
            const rel = v.pos.subPos(origin);
            v.pos = origin.addVec(rot.mulVec(rel));
        }
    }

    /// Equality comparison against another `Mesh`.
    pub fn eq(other: *const Mesh): bool {
        if (!_.texture_id.eq(other.texture_id)) return false;
        if (_.indices.items.len != other.indices.items.len) return false;
        if (_.vertices.items.len != other.vertices.items.len) return false;
        for (i of 0.._.indices.items.len) {
            if (_.indices.items[i] != other.indices.items[i]) return false;
        }
        for (i of 0.._.vertices.items.len) {
            if (!_.vertices.items[i].eq(other.vertices.items[i])) return false;
        }
        return true;
    }
}
