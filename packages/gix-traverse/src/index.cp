// Source: crates.io/gix-traverse@0.65.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 2125 -> CP LOC: 2209 (104.0%)
//
// Commit graph (`Simple`, `Topo`) and tree (`breadthfirst`, `depthfirst`, `Recorder`)
// traversal algorithms for Git. Ported 1:1 from crates.io/gix-traverse@0.65.0 to pure CP.

export {
    SecondsSinceUnixEpoch,
    Generation,
    GENERATION_NUMBER_INFINITY,
    GENERATION_NUMBER_MAX,
    ObjectKind,
    FoundObject,
    FindObjectFn,
    ObjectFinder,
    ObjectIdContext,
    parseRawCommitterTimestamp,
    TraverseError,
    Parents,
    CommitInfo,
    HeapItemI64,
    PriorityQueueI64,
    HeapItemI128,
    PriorityQueueI128,
    PredicateFn,
    CommitPredicate,
    ParsedCommitMeta,
    IdSet,
    findCommitMeta,
    findTreeBytes,
    compareObjectId,
    binarySearchObjectId,
    sortObjectIds,
} from "./commit_common.cp";

export {
    VisitAction,
    Location,
    RecordedEntry,
    VisitVTable,
    DynVisit,
    Recorder,
    BreadthFirstState,
    breadthfirst,
    DepthFirstState,
    depthfirst,
} from "./tree.cp";

export {
    CommitTimeOrder,
    SimpleSorting,
    PAINT_VISIBLE,
    PAINT_HIDDEN,
    PAINT_STALE,
    computeHiddenFrontier,
    SimpleState,
    Simple,
} from "./commit_simple.cp";

export {
    WALK_SEEN,
    WALK_EXPLORED,
    WALK_IN_DEGREE,
    WALK_UNINTERESTING,
    WALK_BOTTOM,
    WALK_ADDED,
    WALK_PRUNED,
    WALK_SELECTED,
    WALK_REJECTED,
    TopoSorting,
    TopoBuilder,
    Topo,
} from "./commit_topo.cp";
