// Source: crates.io/rstar@0.14.0 (https://github.com/georust/rstar, MIT OR Apache-2.0) | Upstream LOC: 5189 -> CP LOC: 4191 (80.8%)
/*!
 * `rstar` — Pure-CP R*-tree spatial data structure mirroring `crates.io/rstar@0.14.0`:
 *
 * - **Points & AABBs**: `Point2`, `Point3`, `Point2I`, `Point3I`, `AABB2`, `AABB3`, `AABB2I`
 * - **Geometric Primitives**: `PointObject2`, `PointObject3`, `Line2`, `Line3`, `Rectangle2`,
 *   `PointWithData<D>`, `Point3WithData<D>`, `GeomWithData<G, D>`, `CachedEnvelope<G>`, `ObjectRef2`
 * - **R*-tree Parameters**: `RTreeParams`, `InsertionStrategy`
 * - **2D & 3D Spatial Indexes**: `RTree2<T>`, `RTree3<T>` with Beckmann et al. (1990) R*-tree
 *   chooseSubtree, margin/overlap-minimizing split, forced reinsertion, OMT/STR `bulkLoad`,
 *   underflow-condensing `removeAtPoint`/`removeByEnvelope`/`drainInEnvelopeIntersecting`,
 *   range queries (`locateInEnvelope`, `locateInEnvelopeIntersecting`, `locateWithinDistance`),
 *   best-first branch-and-bound k-NN (`nearestNeighbor`, `nearestNeighbors`, `popNearestNeighbor`,
 *   `NearestNeighborIter2`), and dual-tree spatial join (`intersectionCandidatesWithOtherTree`).
 */

import { Point2, Point3, Point2I, Point3I } from "./point.cp";
import { AABB2, AABB3, AABB2I } from "./aabb.cp";
import { InsertionStrategy, RTreeParams } from "./params.cp";
import {
    Line2,
    Line3,
    Rectangle2,
    PointWithData,
    Point3WithData,
    GeomWithData,
    CachedEnvelope,
    ObjectRef2,
    PointObject2,
    PointObject3,
} from "./primitives.cp";
import { NULL_NODE, NodeKind, Node2, NodePool2, Node3, NodePool3 } from "./node.cp";
import {
    SelectAll,
    SelectInEnvelope2,
    SelectInEnvelope2Intersecting,
    SelectAtPoint2,
    SelectWithinDistance2,
    SelectInEnvelope3,
    SelectInEnvelope3Intersecting,
    SelectWithinDistance3,
} from "./selection.cp";
import {
    SplitEntry2,
    SplitPlan2,
    sortSplitEntries,
    chooseSubtree2,
    computeRStarSplit2,
    splitLeafNode2,
    splitParentNode2,
    extractFarthestLeafItems2,
} from "./rstar_algo.cp";
import {
    RemovalResult2,
    collectAndFreeSubtree2,
    removeAtPointRecursive2,
    removeByEnvelopeRecursive2,
    drainIntersectingRecursive2,
} from "./removal.cp";
import {
    NearestResult2,
    HeapEntryKind,
    NnHeapEntry2,
    NnMinHeap2,
    NearestNeighborIter2,
    nearestNeighborDfs2,
    kNearestNeighbors2,
} from "./nearest_neighbor.cp";
import {
    computeClusterCount,
    ClusterSlice,
    clusterSliceBounds,
    BulkItem2,
    buildBulkSubtree2,
    bulkLoadSequential2,
} from "./bulk_load.cp";
import {
    IntersectionPair,
    collectIntersectionsWithOtherTree2,
    collectInEnvelope2,
    collectIntersectingEnvelope2,
    collectWithinDistance2,
    collectAtPoint2,
    collectAll2,
} from "./intersection_iter.cp";
import { RTree2 } from "./rtree.cp";
import { SplitEntry3, computeRStarSplit3, RTree3 } from "./rtree3.cp";
import {
    RTreeIter2,
    LocateInEnvelopeIter2,
    LocateIntersectingIter2,
    LocateWithinDistanceIter2,
    LocateAtPointIter2,
} from "./iterators.cp";
import {
    BulkItem3,
    buildBulkSubtree3,
    bulkLoadSequential3,
    collectInEnvelope3,
    collectWithinDistance3,
    NearestResult3,
} from "./bulk_load3.cp";

export {
    Point2,
    Point3,
    Point2I,
    Point3I,
    AABB2,
    AABB3,
    AABB2I,
    InsertionStrategy,
    RTreeParams,
    Line2,
    Line3,
    Rectangle2,
    PointWithData,
    Point3WithData,
    GeomWithData,
    CachedEnvelope,
    ObjectRef2,
    PointObject2,
    PointObject3,
    NULL_NODE,
    NodeKind,
    Node2,
    NodePool2,
    Node3,
    NodePool3,
    SelectAll,
    SelectInEnvelope2,
    SelectInEnvelope2Intersecting,
    SelectAtPoint2,
    SelectWithinDistance2,
    SelectInEnvelope3,
    SelectInEnvelope3Intersecting,
    SelectWithinDistance3,
    SplitEntry2,
    SplitPlan2,
    sortSplitEntries,
    chooseSubtree2,
    computeRStarSplit2,
    splitLeafNode2,
    splitParentNode2,
    extractFarthestLeafItems2,
    RemovalResult2,
    collectAndFreeSubtree2,
    removeAtPointRecursive2,
    removeByEnvelopeRecursive2,
    drainIntersectingRecursive2,
    NearestResult2,
    HeapEntryKind,
    NnHeapEntry2,
    NnMinHeap2,
    NearestNeighborIter2,
    nearestNeighborDfs2,
    kNearestNeighbors2,
    computeClusterCount,
    ClusterSlice,
    clusterSliceBounds,
    BulkItem2,
    buildBulkSubtree2,
    bulkLoadSequential2,
    IntersectionPair,
    collectIntersectionsWithOtherTree2,
    collectInEnvelope2,
    collectIntersectingEnvelope2,
    collectWithinDistance2,
    collectAtPoint2,
    collectAll2,
    RTree2,
    SplitEntry3,
    computeRStarSplit3,
    RTree3,
    RTreeIter2,
    LocateInEnvelopeIter2,
    LocateIntersectingIter2,
    LocateWithinDistanceIter2,
    LocateAtPointIter2,
    BulkItem3,
    buildBulkSubtree3,
    bulkLoadSequential3,
    collectInEnvelope3,
    collectWithinDistance3,
    NearestResult3,
};
