// packages/epaint/src/stats.cp — Allocation and paint statistics (epaint::stats)
const std = @import("std");
import { Mesh, Vertex } from "./mesh.cp";
import { Galley, PlacedRow, Glyph } from "./text/galley.cp";
import { Shape, ClippedShape, ClippedPrimitive } from "./shapes/shape.cp";
import { Pos2 } from "../../emath/src/index.cp";
import { BandPoint } from "./shapes/band_shape.cp";

/// Element size uniformity classification for `AllocInfo`.
pub enum ElementSize {
    Unknown,
    Homogeneous(usize),
    Heterogenous,

    pub fn eq(other: ElementSize): bool {
        switch (_) {
            .Unknown => {
                switch (other) {
                    .Unknown => return true,
                    else => return false,
                }
            },
            .Homogeneous a => {
                switch (other) {
                    .Homogeneous b => return a == b,
                    else => return false,
                }
            },
            .Heterogenous => {
                switch (other) {
                    .Heterogenous => return true,
                    else => return false,
                }
            },
        }
    }
}

/// Aggregate allocation statistics (count, elements, bytes).
pub struct AllocInfo {
    element_size: ElementSize = .Unknown,
    num_allocs: usize = 0,
    num_elements: usize = 0,
    num_bytes: usize = 0,

    pub static fn default(): AllocInfo {
        return AllocInfo{
            element_size: .Unknown,
            num_allocs: 0,
            num_elements: 0,
            num_bytes: 0,
        };
    }

    pub static fn fromCountAndSize(count: usize, elem_size: usize): AllocInfo {
        return AllocInfo{
            element_size: ElementSize{ Homogeneous: elem_size },
            num_allocs: 1,
            num_elements: count,
            num_bytes: count * elem_size,
        };
    }

    pub static fn fromMesh(mesh: *const Mesh): AllocInfo {
        const idx_info = AllocInfo.fromCountAndSize(mesh.indices.items.len, @sizeOf(u32));
        const vtx_info = AllocInfo.fromCountAndSize(mesh.vertices.items.len, @sizeOf(Vertex));
        return idx_info.add(vtx_info);
    }

    pub static fn fromGalleyRow(pr: *const PlacedRow): AllocInfo {
        const m_info = AllocInfo.fromMesh(&pr.row.visuals.mesh);
        const g_info = AllocInfo.fromCountAndSize(pr.row.glyphs.items.len, @sizeOf(Glyph));
        return m_info.add(g_info);
    }

    pub static fn fromGalley(galley: *const Galley): AllocInfo {
        let info = AllocInfo.fromCountAndSize(galley.text().len, 1);
        info.addAssign(AllocInfo.fromCountAndSize(galley.rows.items.len, @sizeOf(PlacedRow)));
        for (r of galley.rows.items) {
            info.addAssign(AllocInfo.fromGalleyRow(&r));
        }
        return info;
    }

    pub fn add(rhs: AllocInfo): AllocInfo {
        let es: ElementSize = .Heterogenous;
        switch (_.element_size) {
            .Heterogenous => es = .Heterogenous,
            .Unknown => es = rhs.element_size,
            .Homogeneous a => {
                switch (rhs.element_size) {
                    .Unknown => es = _.element_size,
                    .Homogeneous b => es = if (a == b) _.element_size else .Heterogenous,
                    .Heterogenous => es = .Heterogenous,
                }
            },
        }
        return AllocInfo{
            element_size: es,
            num_allocs: _.num_allocs + rhs.num_allocs,
            num_elements: _.num_elements + rhs.num_elements,
            num_bytes: _.num_bytes + rhs.num_bytes,
        };
    }

    pub fn addAssign(*_, rhs: AllocInfo) {
        const merged = _.add(rhs);
        _.element_size = merged.element_size;
        _.num_allocs = merged.num_allocs;
        _.num_elements = merged.num_elements;
        _.num_bytes = merged.num_bytes;
    }

    pub fn numElements(): usize { return _.num_elements; }
    pub fn numAllocs(): usize { return _.num_allocs; }
    pub fn numBytes(): usize { return _.num_bytes; }

    pub fn megabytes(): f64 {
        return f64(_.num_bytes) / 1_000_000.0;
    }
}

/// Collected allocation and geometry statistics for shapes and tessellated meshes.
pub struct PaintStats {
    shapes: AllocInfo = AllocInfo.default(),
    shape_text: AllocInfo = AllocInfo.default(),
    shape_path: AllocInfo = AllocInfo.default(),
    shape_band: AllocInfo = AllocInfo.default(),
    shape_mesh: AllocInfo = AllocInfo.default(),
    shape_vec: AllocInfo = AllocInfo.default(),
    num_callbacks: usize = 0,
    text_shape_vertices: AllocInfo = AllocInfo.default(),
    text_shape_indices: AllocInfo = AllocInfo.default(),
    clipped_primitives: AllocInfo = AllocInfo.default(),
    vertices: AllocInfo = AllocInfo.default(),
    indices: AllocInfo = AllocInfo.default(),

    pub static fn default(): PaintStats {
        return PaintStats{};
    }

    /// Collect statistics from a slice of `ClippedShape`s.
    pub static fn fromShapes(clipped_shapes: []const ClippedShape): PaintStats {
        let stats = PaintStats.default();
        stats.shape_path.element_size = .Heterogenous;
        stats.shape_band.element_size = .Heterogenous;
        stats.shape_vec.element_size = .Heterogenous;
        stats.shapes = AllocInfo.fromCountAndSize(clipped_shapes.len, @sizeOf(ClippedShape));
        for (cs of clipped_shapes) {
            stats.addShape(&cs.shape);
        }
        return stats;
    }

    fn addShape(*_, shape: &Shape) {
        switch (shape.*) {
            .Vec list => {
                const info = AllocInfo.fromCountAndSize(list.items.len, @sizeOf(Shape));
                _.shapes.addAssign(info);
                _.shape_vec.addAssign(info);
                for (s of list.items) {
                    _.addShape(&s);
                }
            },
            .Path p => {
                _.shape_path.addAssign(AllocInfo.fromCountAndSize(p.points.items.len, @sizeOf(Pos2)));
            },
            .Band b => {
                _.shape_band.addAssign(AllocInfo.fromCountAndSize(b.points.items.len, @sizeOf(BandPoint)));
            },
            .Text t => {
                _.shape_text.addAssign(AllocInfo.fromGalley(&t.galley));
                for (pr of t.galley.rows.items) {
                    _.text_shape_indices.addAssign(AllocInfo.fromCountAndSize(pr.row.visuals.mesh.indices.items.len, @sizeOf(u32)));
                    _.text_shape_vertices.addAssign(AllocInfo.fromCountAndSize(pr.row.visuals.mesh.vertices.items.len, @sizeOf(Vertex)));
                }
            },
            .Mesh m => {
                _.shape_mesh.addAssign(AllocInfo.fromMesh(&m));
            },
            .Callback => {
                _.num_callbacks += 1;
            },
            else => {},
        }
    }

    /// Incorporate statistics from tessellated `ClippedPrimitive`s.
    pub fn withClippedPrimitives(*_, primitives: []const ClippedPrimitive) {
        _.clipped_primitives.addAssign(AllocInfo.fromCountAndSize(primitives.len, @sizeOf(ClippedPrimitive)));
        for (cp of primitives) {
            switch (cp.primitive) {
                .Mesh m => {
                    _.vertices.addAssign(AllocInfo.fromCountAndSize(m.vertices.items.len, @sizeOf(Vertex)));
                    _.indices.addAssign(AllocInfo.fromCountAndSize(m.indices.items.len, @sizeOf(u32)));
                },
                else => {},
            }
        }
    }
}
