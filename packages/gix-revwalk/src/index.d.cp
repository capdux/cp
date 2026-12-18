// Type definitions for CP

export fn QueueItem(comptime K: type, comptime T: type): type;
export fn PriorityQueue(comptime K: type, comptime T: type): type;
export enum RevwalkError {
    None,
    NotFound,
    CorruptCommit,
    CorruptCommitGraph,
    TimestampOverflow,
    LookupFailed,
    OutOfMemory
}

export fn Commit(comptime T: type): type;
export union(enum) TimestampResult {
    ok: SecondsSinceUnixEpoch,
    err: RevwalkError,
}

export union(enum) CorrectedDateResult {
    ok: u64?,
    err: RevwalkError,
}

export class GenerationAndTimestamp {
    generation: Generation?,
    commit_time: SecondsSinceUnixEpoch,
}

export union(enum) GenerationAndTimestampResult {
    ok: GenerationAndTimestamp,
    err: RevwalkError,
}

export union(enum) ParentIdResult {
    ok: ObjectId,
    err: RevwalkError,
}

export class CacheEntry {
    cache: &mut CommitGraph,
    pos: CommitGraphPosition,
}

export union(enum) LazyBacking {
    raw_bytes: &[]u8,
    commit_graph: CacheEntry,
}

export fn parseRawCommitterTimestamp(buf: &[]u8): TimestampResult;
export class RawParentsIter {
    buf: &[]u8,
    pos: usize,
    done: bool,
}

export class GraphParentsIter {
    cache: &mut CommitGraph,
    inner: CommitGraphParents,
}

export union(enum) ParentsBacking {
    raw: RawParentsIter,
    graph: GraphParentsIter,
}

export class Parents {
    backing: ParentsBacking,
    fn next(_: auto): ParentIdResult?;
}

export class LazyCommit {
    object_hash: HashKind,
    backing: LazyBacking,
    fn iterParents(): Parents;
    fn committerTimestamp(): TimestampResult;
    fn generation(): Generation?;
    fn correctedCommitDate(): CorrectedDateResult;
    fn generationAndTimestamp(): GenerationAndTimestampResult;
    fn toOwned(comptime T: type, alloc: std.mem.Allocator, data: T): !Commit(T);
}

export enum ObjectKind {
    Commit,
    Tree,
    Blob,
    Tag
}

export class FoundObject {
    kind: ObjectKind,
    object_hash: HashKind,
}

export class ObjectFinder {
    ctx: &mut anyopaque,
    find_fn: FindObjectFn,
    fn empty(): ObjectFinder;
    fn tryFind(id: Oid, buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): FoundObject?;
}

export class ObjectIdContext {
    fn hash(_: ObjectIdContext, key: ObjectId): u64;
    fn eql(_: ObjectIdContext, a: ObjectId, b: ObjectId): bool;
}

export fn IdMap(comptime T: type): type;
export union(enum) TryLookupResult {
    ok: LazyCommit?,
    err: RevwalkError,
}

export union(enum) LookupResult {
    ok: LazyCommit,
    err: RevwalkError,
}

export fn Graph(comptime T: type): type;
