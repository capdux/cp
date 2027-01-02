// Cytoscape Computed Style Hashing, Selector Rule Index, and Zoom-LOD Style Evaluator
const std = @import("std");
import { ManagedVec } from "cap:col";
import { ComputedStyle, StyleSheet } from "./styleSheet.cp";
import { GroupFilter } from "./selector.cp";
import { hashInt, hashF64, hashString } from "./hash.cp";

/// Compute a 32-bit visual fingerprint hash of a `ComputedStyle` for O(1) texture cache lookup keys.
pub fn hashComputedStyle(st: *const ComputedStyle): u32 {
    let h: u32 = 0x811c9dc5;
    h = hashF64(st.width, h);
    h = hashF64(st.height, h);
    h = hashString(st.shape, h);
    h = hashInt(@as(u32, st.backgroundColor.r) | (@as(u32, st.backgroundColor.g) << 8) | (@as(u32, st.backgroundColor.b) << 16), h);
    h = hashF64(st.backgroundOpacity, h);
    h = hashF64(st.borderWidth, h);
    h = hashInt(@as(u32, st.borderColor.r) | (@as(u32, st.borderColor.g) << 8) | (@as(u32, st.borderColor.b) << 16), h);
    h = hashString(st.curveStyle, h);
    h = hashInt(@as(u32, st.lineColor.r) | (@as(u32, st.lineColor.g) << 8) | (@as(u32, st.lineColor.b) << 16), h);
    h = hashF64(st.lineWidth, h);
    h = hashString(st.sourceArrowShape, h);
    h = hashString(st.targetArrowShape, h);
    h = hashString(st.label, h);
    h = hashF64(st.fontSize, h);
    h = hashF64(st.opacity, h);
    h = hashInt(@as(u32, @bitCast(st.zIndex)), h);
    return h;
}

/// Pre-indexed stylesheet buckets partitioning rules by node-only, edge-only, or universal targets.
pub struct StyleRuleIndex {
    pub nodeRuleIndices: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    pub edgeRuleIndices: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

    pub static fn build(allocator: std.mem.Allocator, sheet: *const StyleSheet): !StyleRuleIndex {
        let idx = StyleRuleIndex{
            nodeRuleIndices: ManagedVec<usize>.init(allocator),
            edgeRuleIndices: ManagedVec<usize>.init(allocator),
        };
        errdefer idx.deinit(allocator);

        let ri: usize = 0;
        while (ri < sheet.rules.items.len) {
            const sel = &sheet.rules.items[ri].selector;
            let mayMatchNode = sel.isUniversal;
            let mayMatchEdge = sel.isUniversal;
            for (comp of sel.compounds.items) {
                if (comp.segments.items.len == 0) continue;
                const subj = &comp.segments.items[comp.subjectIndex];
                if (subj.group == GroupFilter.Any) {
                    mayMatchNode = true;
                    mayMatchEdge = true;
                } else if (subj.group == GroupFilter.Node) {
                    mayMatchNode = true;
                } else if (subj.group == GroupFilter.Edge) {
                    mayMatchEdge = true;
                }
            }
            if (mayMatchNode) try idx.nodeRuleIndices.push(ri);
            if (mayMatchEdge) try idx.edgeRuleIndices.push(ri);
            ri += 1;
        }
        return idx;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.nodeRuleIndices.deinit();
        _.edgeRuleIndices.deinit();
    }
}

/// Level-of-Detail (LOD) visibility thresholds based on current viewport zoom.
pub struct ZoomLodConfig {
    pub minLabelZoom: f64 = 0.35,
    pub minArrowZoom: f64 = 0.25,
    pub minBorderZoom: f64 = 0.2,
    pub minEdgeZoom: f64 = 0.05,

    pub fn shouldDrawLabels(zoom: f64): bool {
        return zoom >= _.minLabelZoom;
    }

    pub fn shouldDrawArrows(zoom: f64): bool {
        return zoom >= _.minArrowZoom;
    }

    pub fn shouldDrawBorders(zoom: f64): bool {
        return zoom >= _.minBorderZoom;
    }

    pub fn shouldDrawEdges(zoom: f64): bool {
        return zoom >= _.minEdgeZoom;
    }
}
