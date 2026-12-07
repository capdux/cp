// Type definitions for CP

import { Point2, Point3, Point2I, Point3I } from "./point.cp";
import { AABB2, AABB3, AABB2I } from "./aabb.cp";
import { InsertionStrategy, RTreeParams } from "./params.cp";
import { Line2, Line3, Rectangle2, PointWithData, Point3WithData, GeomWithData, CachedEnvelope, ObjectRef2, PointObject2, PointObject3 } from "./primitives.cp";
import { NULL_NODE, NodeKind, Node2, NodePool2, Node3, NodePool3 } from "./node.cp";
import { SelectAll, SelectInEnvelope2, SelectInEnvelope2Intersecting, SelectAtPoint2, SelectWithinDistance2, SelectInEnvelope3, SelectInEnvelope3Intersecting, SelectWithinDistance3 } from "./selection.cp";
import { SplitEntry2, SplitPlan2, sortSplitEntries, chooseSubtree2, computeRStarSplit2, splitLeafNode2, splitParentNode2, extractFarthestLeafItems2 } from "./rstar_algo.cp";
import { RemovalResult2, collectAndFreeSubtree2, removeAtPointRecursive2, removeByEnvelopeRecursive2, drainIntersectingRecursive2 } from "./removal.cp";
import { NearestResult2, HeapEntryKind, NnHeapEntry2, NnMinHeap2, NearestNeighborIter2, nearestNeighborDfs2, kNearestNeighbors2 } from "./nearest_neighbor.cp";
import { computeClusterCount, ClusterSlice, clusterSliceBounds, BulkItem2, buildBulkSubtree2, bulkLoadSequential2 } from "./bulk_load.cp";
import { IntersectionPair, collectIntersectionsWithOtherTree2, collectInEnvelope2, collectIntersectingEnvelope2, collectWithinDistance2, collectAtPoint2, collectAll2 } from "./intersection_iter.cp";
import { RTree2 } from "./rtree.cp";
import { SplitEntry3, computeRStarSplit3, RTree3 } from "./rtree3.cp";
import { RTreeIter2, LocateInEnvelopeIter2, LocateIntersectingIter2, LocateWithinDistanceIter2, LocateAtPointIter2 } from "./iterators.cp";
import { BulkItem3, buildBulkSubtree3, bulkLoadSequential3, collectInEnvelope3, collectWithinDistance3, NearestResult3 } from "./bulk_load3.cp";
