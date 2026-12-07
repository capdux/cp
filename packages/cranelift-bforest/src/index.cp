// Source: crates.io/cranelift-bforest@0.138.1 (https://github.com/bytecodealliance/wasmtime, Apache-2.0 WITH LLVM-exception) | Upstream LOC: 2716 -> CP LOC: 2445 (90.0%)
//
// A forest of B+-trees all allocating nodes out of a shared node pool.
// Ported 1:1 from `cranelift-bforest@0.138.1`:
// - `MapForest`, `Map`, `MapCursor`, `MapCursorMut`, `MapIter`, `MapIntoIter`, `MapRange`
// - `SetForest`, `Set`, `SetCursor`, `SetIter`
// - `DefaultComparator`, `Bound`, `BoundKind`, `KeyValue`, `SearchResult`, `binarySearchWith`
// - Internal building blocks: `Node`, `PackedNode`, `NodeData`, `NodePool`, `Path`, `Removed`

export {
    INNER_SIZE,
    INNER_KEYS,
    MAP_LEAF_SIZE,
    SET_LEAF_SIZE,
    MAX_PATH,
    NODE_RESERVED_BITS,
    Node,
    PackedNode,
    SetValue,
    SearchResult,
    KeyValue,
    BoundKind,
    Bound,
    DefaultComparator,
    binarySearchWith,
    sliceInsert,
    sliceShift,
} from "./common.cp";

export {
    Removed,
    removedStatus,
    splitPos,
    NodeKind,
    InnerSlices,
    LeafSlices,
    LeafSlicesMut,
    SplitOff,
    NodeData,
} from "./node.cp";

export {
    NodePool,
} from "./pool.cp";

export {
    LeafPos,
    RightSibling,
    Path,
} from "./path.cp";

export {
    RangeDirection,
    MapForest,
    MapCursorRaw,
    MapCursor,
    MapCursorMut,
    MapIter,
    MapIntoIter,
    MapRange,
    Map,
} from "./map.cp";

export {
    SetForest,
    SetCursor,
    SetIter,
    Set,
} from "./set.cp";
