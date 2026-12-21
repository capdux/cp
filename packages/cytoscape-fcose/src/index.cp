// Source: npm/cytoscape-fcose@2.2.0 (https://github.com/iVis-at-Bilkent/cytoscape.js-fcose, MIT) | Upstream LOC: 1392 -> CP LOC: 1224 (87.9%)
// Main fCoSE layout orchestrator combining spectral initialization, constraint transformation,
// CoSE refinement, compound bounding boxes, and disconnected component packing.

const std = @import("std");
import { RectangleD, SeededRandom } from "layout-base";
import {
    VERSION,
    FcoseQuality,
    FcoseStep,
    FcoseNodeInput,
    FcoseEdgeInput,
    FixedNodeConstraint,
    AlignmentGroup,
    AlignmentConstraint,
    RelativePlacementConstraint,
    FcoseOptions,
    FcoseNodePosition,
    FcoseLayoutResult,
    findNodeIndex,
    getTopMostNodes,
    findConnectedComponents,
    calcBoundingBox,
    packComponentPositions,
    applyCoordinateTransformation,
} from "./auxiliary.cp";
import { SpectralResult, spectralLayout } from "./spectral.cp";
import { CoseStats, enforceConstraints, updateCompoundBounds, coseLayout } from "./cose.cp";

export {
    VERSION,
    FcoseQuality,
    FcoseStep,
    FcoseNodeInput,
    FcoseEdgeInput,
    FixedNodeConstraint,
    AlignmentGroup,
    AlignmentConstraint,
    RelativePlacementConstraint,
    FcoseOptions,
    FcoseNodePosition,
    FcoseLayoutResult,
    findNodeIndex,
    getTopMostNodes,
    findConnectedComponents,
    calcBoundingBox,
    packComponentPositions,
    applyCoordinateTransformation,
    SpectralResult,
    spectralLayout,
    CoseStats,
    enforceConstraints,
    updateCompoundBounds,
    coseLayout,
};

pub struct FcoseLayout {
    pub options: FcoseOptions = FcoseOptions{};

    pub static fn init(options: FcoseOptions): FcoseLayout {
        return FcoseLayout{ options: options };
    }

    /// Execute the full fCoSE layout pipeline:
    /// 1) Identify compound nodes & connected components
    /// 2) Spectral initialization (when `randomize == true`)
    /// 3) Optimal similarity transform to fixed constraints & constraint enforcement
    /// 4) CoSE force-directed refinement (for `Default` and `Proof` quality)
    /// 5) Disconnected component packing & bounding box computation
    pub fn run(
        allocator: std.mem.Allocator,
        nodes: []const FcoseNodeInput,
        edges: []const FcoseEdgeInput,
    ): FcoseLayoutResult! {
        const n = nodes.len;
        if (n == 0) {
            return FcoseLayoutResult{};
        }

        let is_compound = try unsafe { allocator.alloc(bool, n) };
        defer { unsafe { allocator.free(is_compound); } }
        @memset(is_compound, false);
        for (nd of nodes) {
            if (pid := nd.parent_id) {
                if (pidx := findNodeIndex(nodes, pid)) {
                    is_compound[pidx] = true;
                }
            }
        }

        let ws = try unsafe { allocator.alloc(f64, n) };
        defer { unsafe { allocator.free(ws); } }
        let hs = try unsafe { allocator.alloc(f64, n) };
        defer { unsafe { allocator.free(hs); } }
        let i: usize = 0;
        while (i < n) : (i += 1) {
            ws[i] = if (_.options.uniform_node_dimensions && !is_compound[i]) 30.0 else nodes[i].width;
            hs[i] = if (_.options.uniform_node_dimensions && !is_compound[i]) 30.0 else nodes[i].height;
        }

        const components = try findConnectedComponents(allocator, nodes, edges);
        defer {
            for (c of components) unsafe { allocator.free(c); }
            unsafe { allocator.free(components); }
        }

        let xs: []f64 = undefined;
        let ys: []f64 = undefined;
        let spectral_iters: usize = 0;

        if (_.options.randomize) {
            const spec = try spectralLayout(allocator, nodes, edges, _.options);
            xs = spec.xs;
            ys = spec.ys;
            spectral_iters = spec.iterations;
        } else {
            xs = try unsafe { allocator.alloc(f64, n) };
            ys = try unsafe { allocator.alloc(f64, n) };
            i = 0;
            while (i < n) : (i += 1) {
                xs[i] = nodes[i].x;
                ys[i] = nodes[i].y;
            }
        }
        defer { unsafe { allocator.free(xs); } }
        defer { unsafe { allocator.free(ys); } }

        // Step 2: Transform spectral coordinates to best align with fixed constraints
        if (_.options.fixed_node_constraints.len > 0) {
            applyCoordinateTransformation(nodes, xs, ys, _.options.fixed_node_constraints);
        }

        // Step 3: Enforce constraints before CoSE refinement
        if (_.options.step != FcoseStep.Transformed) {
            enforceConstraints(nodes, xs, ys, _.options);
        }

        // Step 4: CoSE force-directed refinement
        let cose_iters: usize = 0;
        if (_.options.quality != FcoseQuality.Draft && _.options.step != FcoseStep.Transformed && _.options.step != FcoseStep.Enforced) {
            const cose_stats = try coseLayout(allocator, nodes, edges, is_compound, xs, ys, ws, hs, _.options);
            cose_iters = cose_stats.iterations;
        } else {
            updateCompoundBounds(nodes, is_compound, xs, ys, ws, hs, 10.0);
        }

        // Step 5: Pack disconnected components if requested and no fixed constraints pin positions
        if (_.options.pack_components && _.options.randomize && _.options.fixed_node_constraints.len == 0 && components.len > 1) {
            packComponentPositions(xs, ys, ws, hs, components, _.options.padding);
            updateCompoundBounds(nodes, is_compound, xs, ys, ws, hs, 10.0);
        }

        // Compute final bounding box & output positions
        let all_idx = try unsafe { allocator.alloc(usize, n) };
        defer { unsafe { allocator.free(all_idx); } }
        i = 0;
        while (i < n) : (i += 1) all_idx[i] = i;
        const bb = calcBoundingBox(xs, ys, ws, hs, all_idx);

        let positions = try unsafe { allocator.alloc(FcoseNodePosition, n) };
        i = 0;
        while (i < n) : (i += 1) {
            positions[i] = FcoseNodePosition{
                id: nodes[i].id,
                x: xs[i],
                y: ys[i],
                width: ws[i],
                height: hs[i],
                is_compound: is_compound[i],
            };
        }

        return FcoseLayoutResult{
            positions: positions,
            bounding_box: bb,
            spectral_iterations: spectral_iters,
            cose_iterations: cose_iters,
            component_count: components.len,
        };
    }
}

/// Convenience helper to execute fCoSE layout in one call.
pub fn runFcoseLayout(
    allocator: std.mem.Allocator,
    nodes: []const FcoseNodeInput,
    edges: []const FcoseEdgeInput,
    options: FcoseOptions,
): FcoseLayoutResult! {
    const layout = FcoseLayout.init(options);
    return layout.run(allocator, nodes, edges);
}
