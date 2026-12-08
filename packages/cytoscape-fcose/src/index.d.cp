// Type definitions for CP

import { RectangleD, SeededRandom } from "layout-base";
import { VERSION, FcoseQuality, FcoseStep, FcoseNodeInput, FcoseEdgeInput, FixedNodeConstraint, AlignmentGroup, AlignmentConstraint, RelativePlacementConstraint, FcoseOptions, FcoseNodePosition, FcoseLayoutResult, findNodeIndex, getTopMostNodes, findConnectedComponents, calcBoundingBox, packComponentPositions, applyCoordinateTransformation } from "./auxiliary.cp";
import { SpectralResult, spectralLayout } from "./spectral.cp";
import { CoseStats, enforceConstraints, updateCompoundBounds, coseLayout } from "./cose.cp";
export class FcoseLayout {
    options: FcoseOptions,
    fn init(options: FcoseOptions): FcoseLayout;
    fn run(allocator: std.mem.Allocator, nodes: &[]FcoseNodeInput, edges: &[]FcoseEdgeInput): !FcoseLayoutResult;
}

export fn runFcoseLayout(allocator: std.mem.Allocator, nodes: &[]FcoseNodeInput, edges: &[]FcoseEdgeInput, options: FcoseOptions): !FcoseLayoutResult;
