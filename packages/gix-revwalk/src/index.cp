// Source: crates.io/gix-revwalk@0.39.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 782 -> CP LOC: 797 (101.9%)
//
// Utility types for traversing the git commit-graph (`PriorityQueue`, `Graph`, `LazyCommit`, `Commit`).
// Ported 1:1 from Rust `gix-revwalk` 0.39.0 to pure CP.

export {
    QueueItem,
    PriorityQueue,
} from "./queue.cp";

export {
    SecondsSinceUnixEpoch,
    Generation,
    RevwalkError,
    Commit,
    TimestampResult,
    CorrectedDateResult,
    GenerationAndTimestamp,
    GenerationAndTimestampResult,
    ParentIdResult,
    CacheEntry,
    LazyBacking,
    parseRawCommitterTimestamp,
    RawParentsIter,
    GraphParentsIter,
    ParentsBacking,
    Parents,
    LazyCommit,
} from "./commit.cp";

export {
    ObjectKind,
    FoundObject,
    FindObjectFn,
    ObjectFinder,
    ObjectIdContext,
    IdMap,
    TryLookupResult,
    LookupResult,
    Graph,
} from "./graph.cp";
