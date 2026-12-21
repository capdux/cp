// Autohinter topological analysis: segment extraction, stem/serif linking,
// edge merging, and blue-zone attachment (`Segment`, `Edge`, `AxisHints`).
//
// Ported from `skrifa::outline::autohint::topo::{mod, segments, edges}`
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import { mulFix } from "../glyf/hint/math.cp";
import { Direction, AutohintPoint, AutohintPointFlags, AutohintOutline } from "./outline.cp";
import { ScaledStyleMetrics, ScaledAxisMetrics } from "./metrics.cp";

// ============================================================================
// Constants & Feature Flags
// ============================================================================

pub const SEGMENT_FLAG_ROUND: u8 = 1 << 0;
pub const SEGMENT_FLAG_SERIF: u8 = 1 << 1;
pub const SEGMENT_FLAG_DONE: u8 = 1 << 2;

pub const INVALID_INDEX: u16 = 0xFFFF;

// ============================================================================
// Segment
// ============================================================================

/// A sequence of consecutive points sharing the same major cardinal direction
/// along one axis (e.g. a vertical stem side or horizontal crossbar edge).
pub struct Segment {
    /// Flags (`ROUND`, `SERIF`, `DONE`).
    flags: u8,
    /// Cardinal direction of the segment.
    dir: Direction,
    /// Average position on the major axis (unscaled font units).
    pos: i16,
    /// Minimum coordinate on the orthogonal axis (unscaled font units).
    minCoord: i16,
    /// Maximum coordinate on the orthogonal axis (unscaled font units).
    maxCoord: i16,
    /// Index of first point in `AutohintOutline.points`.
    firstIdx: u16,
    /// Index of last point in `AutohintOutline.points`.
    lastIdx: u16,
    /// Index of paired opposite-direction stem segment (`INVALID_INDEX` if none).
    linkIdx: u16,
    /// Index of base segment if this segment is a serif (`INVALID_INDEX` if none).
    serifIdx: u16,
    /// Index of the owning `Edge` (`INVALID_INDEX` if unassigned).
    edgeIdx: u16,
    /// Best pairing score (lower is better).
    score: i32,
    /// Approximate orthogonal span (`maxCoord - minCoord`).
    lenVal: i32,

    pub fn isRound(): bool {
        return (_.flags & SEGMENT_FLAG_ROUND) != 0;
    }

    pub fn hasLink(): bool {
        return _.linkIdx != INVALID_INDEX;
    }
}

// ============================================================================
// Edge
// ============================================================================

/// A merged group of segments sharing nearly identical major-axis coordinates.
pub struct Edge {
    /// Average unscaled position (font units).
    fpos: i16,
    /// Original scaled position (`F26Dot6`).
    opos: i32,
    /// Grid-fitted / hinted position (`F26Dot6`).
    pos: i32,
    /// Dominant direction of segments in this edge.
    dir: Direction,
    /// Edge flags (`ROUND`, `SERIF`, `DONE`).
    flags: u8,
    /// Index of paired stem edge (`INVALID_INDEX` if none).
    linkIdx: u16,
    /// Index of serif base edge (`INVALID_INDEX` if none).
    serifIdx: u16,
    /// Blue zone snapped position (`F26Dot6`), or `null` if not attached to a blue zone.
    blueEdgePos: i32?,
    /// Index of first segment in this edge (linked via `edgeNext`).
    firstSegIdx: u16,
    /// Number of segments belonging to this edge.
    segCount: u16,

    pub fn isDone(): bool {
        return (_.flags & SEGMENT_FLAG_DONE) != 0;
    }

    pub fn markDone(*_) {
        _.flags |= SEGMENT_FLAG_DONE;
    }

    pub fn isRound(): bool {
        return (_.flags & SEGMENT_FLAG_ROUND) != 0;
    }

    pub fn hasBlue(): bool {
        return _.blueEdgePos != null;
    }

    pub fn hasLink(): bool {
        return _.linkIdx != INVALID_INDEX;
    }

    pub fn hasSerif(): bool {
        return _.serifIdx != INVALID_INDEX;
    }
}

// ============================================================================
// AxisHints — Segments & Edges for One Axis (0 = X, 1 = Y)
// ============================================================================

/// Topological segments and edges extracted along a single axis (`0` = horizontal
/// / vertical stems, `1` = vertical / horizontal stems).
pub struct AxisHints {
    allocator: std.mem.Allocator,
    /// `0` = X-axis (vertical stems), `1` = Y-axis (horizontal stems).
    dim: u8,
    majorDir: Direction,
    segments: std.ArrayListUnmanaged(Segment),
    edges: std.ArrayListUnmanaged(Edge),

    pub static fn init(allocator: std.mem.Allocator, dim: u8): AxisHints {
        return AxisHints {
            .allocator = allocator,
            .dim = dim,
            .majorDir = if (dim == 0) .up else .right,
            .segments = std.ArrayListUnmanaged(Segment).empty,
            .edges = std.ArrayListUnmanaged(Edge).empty,
        };
    }

    pub fn deinit(*_) {
        _.segments.deinit(_.allocator);
        _.edges.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.segments.clearRetainingCapacity();
        _.edges.clearRetainingCapacity();
    }

    /// Extracts all segments along `_.dim` from `outline`.
    ///
    /// For `dim == 0` (X-axis), extracts vertical segments (direction `.up` or `.down`),
    /// whose major position is `x` and orthogonal span is `[minY, maxY]`.
    /// For `dim == 1` (Y-axis), extracts horizontal segments (direction `.left` or `.right`),
    /// whose major position is `y` and orthogonal span is `[minX, maxX]`.
    pub fn computeSegments(*_, outline: AutohintOutline): void! {
        _.segments.clearRetainingCapacity();
        const pts = outline.points.items;

        for (c of outline.contours.items) {
            const n = c.end - c.start;
            if (n < 2) continue;

            // Find a point whose `inDir != outDir` so we don't split a segment across contour start
            let startOffset: usize = 0;
            let k: usize = 0;
            while (k < n) : (k += 1) {
                const p = pts[c.start + k];
                if (p.inDir != p.outDir) {
                    startOffset = k;
                    break;
                }
            }

            let inSeg = false;
            let segDir: Direction = .none;
            let segFirst: usize = 0;
            let segLast: usize = 0;
            let minMajor: i32 = 0;
            let maxMajor: i32 = 0;
            let minOrtho: i32 = 0;
            let maxOrtho: i32 = 0;
            let isRound = false;

            let step: usize = 0;
            while (step <= n) : (step += 1) {
                const idx = c.start + ((startOffset + step) % n);
                const p = pts[idx];
                const major = if (_.dim == 0) p.fx else p.fy;
                const ortho = if (_.dim == 0) p.fy else p.fx;
                const matchesAxis = if (_.dim == 0) p.outDir.isVertical() else p.outDir.isHorizontal();

                if (inSeg) {
                    if (major < minMajor) minMajor = major;
                    if (major > maxMajor) maxMajor = major;
                    if (ortho < minOrtho) minOrtho = ortho;
                    if (ortho > maxOrtho) maxOrtho = ortho;
                    if (p.flags.isOffCurve()) isRound = true;
                    segLast = idx;

                    if (step == n or p.outDir != segDir) {
                        // Emit completed segment
                        const avgMajor = @divTrunc(minMajor + maxMajor, 2);
                        const segLen = maxOrtho -% minOrtho;
                        if (segLen > 0) {
                            try _.segments.append(_.allocator, Segment {
                                .flags = if (isRound) SEGMENT_FLAG_ROUND else 0,
                                .dir = segDir,
                                .pos = @intCast(std.math.clamp(avgMajor, std.math.minInt(i16), std.math.maxInt(i16))),
                                .minCoord = @intCast(std.math.clamp(minOrtho, std.math.minInt(i16), std.math.maxInt(i16))),
                                .maxCoord = @intCast(std.math.clamp(maxOrtho, std.math.minInt(i16), std.math.maxInt(i16))),
                                .firstIdx = @intCast(segFirst),
                                .lastIdx = @intCast(segLast),
                                .linkIdx = INVALID_INDEX,
                                .serifIdx = INVALID_INDEX,
                                .edgeIdx = INVALID_INDEX,
                                .score = std.math.maxInt(i32),
                                .lenVal = segLen,
                            });
                        }
                        inSeg = false;
                    }
                }

                if (!inSeg and step < n and matchesAxis) {
                    inSeg = true;
                    segDir = p.outDir;
                    segFirst = idx;
                    segLast = idx;
                    minMajor = major;
                    maxMajor = major;
                    minOrtho = ortho;
                    maxOrtho = ortho;
                    isRound = p.flags.isOffCurve();
                }
            }
        }
    }

    /// Pairs opposite-direction segments into stem links and detects serifs,
    /// matching FreeType's `af_latin_hints_link_segments`.
    pub fn linkSegments(*_, maxWidth: i32) {
        let segs = _.segments.items;
        const n = segs.len;
        if (n < 2) return;

        let i: usize = 0;
        while (i < n) : (i += 1) {
            let j = i + 1;
            while (j < n) : (j += 1) {
                if (!segs[i].dir.isOpposite(segs[j].dir)) continue;

                // Check orthogonal overlap
                const overlapMin = @max(@as(i32, segs[i].minCoord), @as(i32, segs[j].minCoord));
                const overlapMax = @min(@as(i32, segs[i].maxCoord), @as(i32, segs[j].maxCoord));
                const overlap = overlapMax -% overlapMin;
                if (overlap <= 0) continue;

                // Distance between segment major positions
                const rawDist = @as(i32, segs[j].pos) -% @as(i32, segs[i].pos);
                const absDist = if (rawDist < 0) -rawDist else rawDist;
                if (absDist == 0 or absDist > maxWidth) continue;

                // Score favors small distance and large orthogonal overlap
                const score = absDist *% 64 -% @divTrunc(overlap *% 16, @max(1, absDist));
                if (score < segs[i].score) {
                    segs[i].score = score;
                    segs[i].linkIdx = @intCast(j);
                }
                if (score < segs[j].score) {
                    segs[j].score = score;
                    segs[j].linkIdx = @intCast(i);
                }
            }
        }

        // Convert one-way links into serif links
        let k: usize = 0;
        while (k < n) : (k += 1) {
            const link = segs[k].linkIdx;
            if (link == INVALID_INDEX) continue;
            if (segs[link].linkIdx != @as(u16, @intCast(k))) {
                segs[k].serifIdx = link;
                segs[k].linkIdx = INVALID_INDEX;
            }
        }
    }

    /// Merges nearby segments into sorted `Edge`s and transfers stem/serif links.
    pub fn computeEdges(*_, axisMetrics: ScaledAxisMetrics, styleMetrics: ScaledStyleMetrics): void! {
        _.edges.clearRetainingCapacity();
        let segs = _.segments.items;
        if (segs.len == 0) return;

        const scale = axisMetrics.scale;
        const mergeThreshold = @max(16, axisMetrics.edgeDistanceThreshold);

        let i: usize = 0;
        while (i < segs.len) : (i += 1) {
            const segPos = mulFix(@as(i32, segs[i].pos), scale);
            let foundEdge: usize? = null;
            let bestDist: i32 = mergeThreshold;

            let eIdx: usize = 0;
            while (eIdx < _.edges.items.len) : (eIdx += 1) {
                const edge = _.edges.items[eIdx];
                if (edge.dir != segs[i].dir) continue;
                const diff = segPos -% edge.opos;
                const dist = if (diff < 0) -diff else diff;
                if (dist < bestDist) {
                    bestDist = dist;
                    foundEdge = eIdx;
                }
            }

            if (idx := foundEdge) {
                segs[i].edgeIdx = @intCast(idx);
                _.edges.items[idx].segCount += 1;
                if (segs[i].isRound()) {
                    _.edges.items[idx].flags |= SEGMENT_FLAG_ROUND;
                }
            } else {
                const newEdgeIdx = _.edges.items.len;
                segs[i].edgeIdx = @intCast(newEdgeIdx);
                let bluePos: i32? = null;
                if (_.dim == 1) {
                    // Attach horizontal edges to vertical blue zones
                    const isTop = (segs[i].dir == .left);
                    bluePos = styleMetrics.snapToBlue(@as(i32, segs[i].pos), isTop);
                }
                try _.edges.append(_.allocator, Edge {
                    .fpos = segs[i].pos,
                    .opos = segPos,
                    .pos = segPos,
                    .dir = segs[i].dir,
                    .flags = segs[i].flags,
                    .linkIdx = INVALID_INDEX,
                    .serifIdx = INVALID_INDEX,
                    .blueEdgePos = bluePos,
                    .firstSegIdx = @intCast(i),
                    .segCount = 1,
                });
            }
        }

        // Sort edges by ascending `fpos` and remap segment edgeIdx
        const ne = _.edges.items.len;
        if (ne > 1) {
            let perm = unsafe { _.allocator.alloc(usize, ne) } catch return;
            defer { unsafe { _.allocator.free(perm); } }
            let p: usize = 0;
            while (p < ne) : (p += 1) perm[p] = p;

            // Insertion sort edges by ascending fpos
            let a: usize = 1;
            while (a < ne) : (a += 1) {
                const keyEdge = _.edges.items[a];
                const keyOrig = perm[a];
                let b = a;
                while (b > 0 and _.edges.items[b - 1].fpos > keyEdge.fpos) {
                    _.edges.items[b] = _.edges.items[b - 1];
                    perm[b] = perm[b - 1];
                    b -= 1;
                }
                _.edges.items[b] = keyEdge;
                perm[b] = keyOrig;
            }

            // Build inverse mapping oldIdx -> newIdx
            let inv = unsafe { _.allocator.alloc(u16, ne) } catch return;
            defer { unsafe { _.allocator.free(inv); } }
            let q: usize = 0;
            while (q < ne) : (q += 1) {
                inv[perm[q]] = @intCast(q);
            }
            let s: usize = 0;
            while (s < segs.len) : (s += 1) {
                if (segs[s].edgeIdx != INVALID_INDEX) {
                    segs[s].edgeIdx = inv[segs[s].edgeIdx];
                }
            }
        }

        // Transfer segment stem/serif links onto their owning edges
        let si: usize = 0;
        while (si < segs.len) : (si += 1) {
            const e1 = segs[si].edgeIdx;
            if (e1 == INVALID_INDEX) continue;
            if (segs[si].linkIdx != INVALID_INDEX) {
                const e2 = segs[segs[si].linkIdx].edgeIdx;
                if (e2 != INVALID_INDEX and e2 != e1 and _.edges.items[e1].linkIdx == INVALID_INDEX) {
                    _.edges.items[e1].linkIdx = e2;
                }
            }
            if (segs[si].serifIdx != INVALID_INDEX) {
                const e2 = segs[segs[si].serifIdx].edgeIdx;
                if (e2 != INVALID_INDEX and e2 != e1 and _.edges.items[e1].serifIdx == INVALID_INDEX) {
                    _.edges.items[e1].serifIdx = e2;
                }
            }
        }
    }
}
