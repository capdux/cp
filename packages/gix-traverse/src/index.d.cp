// Type definitions for CP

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
    fn find(id: Oid, buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): FoundObject?;
}

export class ObjectIdContext {
    fn hash(key: ObjectId): u64;
    fn eql(a: ObjectId, b: ObjectId): bool;
}

export fn parseRawCommitterTimestamp(sig: &[]u8): SecondsSinceUnixEpoch?;
export enum TraverseError {
    ObjectNotFound,
    NotACommit,
    NotATree,
    CorruptObject,
    Cancelled,
    MissingIndegree,
    MissingState,
    OutOfMemory
}

export enum Parents {
    All,
    First
}

export class CommitInfo {
    id: ObjectId,
    parent_ids: std.ArrayList(ObjectId),
    generation: Generation?,
    commit_time: SecondsSinceUnixEpoch?,
    fn init(id: ObjectId, generation: Generation?, commit_time: SecondsSinceUnixEpoch?): CommitInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !CommitInfo;
}

export class HeapItemI64 {
    key: i64,
    value: ObjectId,
}

export class PriorityQueueI64 {
    items: std.ArrayList(HeapItemI64),
    fn new(): PriorityQueueI64;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn isEmpty(): bool;
    fn insert(_: auto, alloc: std.mem.Allocator, key: i64, value: ObjectId): !void;
    fn pop(_: auto): HeapItemI64?;
}

export class HeapItemI128 {
    key: i128,
    value: ObjectId,
}

export class PriorityQueueI128 {
    items: std.ArrayList(HeapItemI128),
    fn new(): PriorityQueueI128;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isEmpty(): bool;
    fn peek(): HeapItemI128?;
    fn insert(_: auto, alloc: std.mem.Allocator, key: i128, value: ObjectId): !void;
    fn pop(_: auto): HeapItemI128?;
}

export class CommitPredicate {
    ctx: &mut anyopaque,
    func: PredicateFn,
    fn acceptAll(): CommitPredicate;
    fn eval(id: Oid): bool;
}

export class ParsedCommitMeta {
    tree_id: ObjectId,
    parents: std.ArrayList(ObjectId),
    commit_time: SecondsSinceUnixEpoch,
    generation: u32,
    object_hash: HashKind,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn findCommitMeta(alloc: std.mem.Allocator, finder: ObjectFinder, id: Oid, buf: &mut std.ArrayList(u8)): !ParsedCommitMeta;
export fn findTreeBytes(alloc: std.mem.Allocator, finder: ObjectFinder, id: Oid, buf: &mut std.ArrayList(u8)): !HashKind;
export class IdSet {
    map: std.HashMapUnmanaged(ObjectId, u8, ObjectIdContext, 80),
    fn init(): IdSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn contains(id: ObjectId): bool;
    fn insert(_: auto, alloc: std.mem.Allocator, id: ObjectId): !bool;
    fn remove(_: auto, id: ObjectId): bool;
    fn count(): usize;
    fn isEmpty(): bool;
}

export fn compareObjectId(a: ObjectId, b: ObjectId): i8;
export fn binarySearchObjectId(sorted: &[]ObjectId, target: ObjectId): bool;
export fn sortObjectIds(items: []ObjectId);
export enum VisitAction {
    ContinueDescend,
    ContinueSkip,
    Break
}

export enum Location {
    Path,
    FileName
}

export class RecordedEntry {
    mode: EntryMode,
    filepath: []u8,
    oid: ObjectId,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class VisitVTable {
    pop_back_tracked_path: &(&mut anyopaque, std.mem.Allocator) => void,
    pop_front_tracked_path: &(&mut anyopaque, std.mem.Allocator) => void,
    push_back_tracked_path: &(&mut anyopaque, std.mem.Allocator, &[]u8) => !void,
    push_path_component: &(&mut anyopaque, std.mem.Allocator, &[]u8) => !void,
    pop_path_component: &(&mut anyopaque) => void,
    visit_tree: &(&mut anyopaque, std.mem.Allocator, TreeEntryRef) => VisitAction,
    visit_nontree: &(&mut anyopaque, std.mem.Allocator, TreeEntryRef) => VisitAction,
}

export class DynVisit {
    ctx: &mut anyopaque,
    vtable: &VisitVTable,
    fn popBackTrackedPathAndSetCurrent(alloc: std.mem.Allocator);
    fn popFrontTrackedPathAndSetCurrent(alloc: std.mem.Allocator);
    fn pushBackTrackedPathComponent(alloc: std.mem.Allocator, component: &[]u8): !void;
    fn pushPathComponent(alloc: std.mem.Allocator, component: &[]u8): !void;
    fn popPathComponent();
    fn visitTree(alloc: std.mem.Allocator, entry: TreeEntryRef): VisitAction;
    fn visitNontree(alloc: std.mem.Allocator, entry: TreeEntryRef): VisitAction;
}

export class Recorder {
    path_deque: std.ArrayList([]u8),
    path_deque_head: usize,
    current_path: std.ArrayList(u8),
    location: Location?,
    records: std.ArrayList(RecordedEntry),
    fn init(): Recorder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn trackLocation(_: auto, loc: Location?);
    fn path(): &[]u8;
    fn pathClone(alloc: std.mem.Allocator): ![]u8;
    fn popElement(_: auto);
    fn pushElement(_: auto, alloc: std.mem.Allocator, component: &[]u8): !void;
    fn popBackTrackedPathAndSetCurrent(_: auto, alloc: std.mem.Allocator);
    fn popFrontTrackedPathAndSetCurrent(_: auto, alloc: std.mem.Allocator);
    fn pushBackTrackedPathComponent(_: auto, alloc: std.mem.Allocator, component: &[]u8): !void;
    fn pushPathComponent(_: auto, alloc: std.mem.Allocator, component: &[]u8): !void;
    fn popPathComponent(_: auto);
    fn recordEntry(_: auto, alloc: std.mem.Allocator, entry: TreeEntryRef): VisitAction;
    fn asVisit(_: auto): DynVisit;
}

export class BreadthFirstState {
    next: std.ArrayList(ObjectId),
    next_head: usize,
    buf: std.ArrayList(u8),
    fn init(): BreadthFirstState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn pushBack(_: auto, alloc: std.mem.Allocator, id: ObjectId): !void;
    fn popFront(_: auto): ObjectId?;
}

export fn breadthfirst(alloc: std.mem.Allocator, root: TreeRefIter, state: &mut BreadthFirstState, finder: ObjectFinder, delegate: DynVisit): !void;
export class DepthFirstState {
    freelist: std.ArrayList(std.ArrayList(u8)),
    fn init(): DepthFirstState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn popBuf(_: auto): std.ArrayList(u8);
    fn pushBuf(_: auto, alloc: std.mem.Allocator, b: std.ArrayList(u8));
}

export fn depthfirst(alloc: std.mem.Allocator, root: ObjectId, state: &mut DepthFirstState, finder: ObjectFinder, delegate: DynVisit): !void;
export enum CommitTimeOrder {
    NewestFirst,
    OldestFirst
}

export enum SimpleSorting {
    breadth_first,
    by_commit_time,
    by_commit_time_cutoff
}

export fn computeHiddenFrontier(alloc: std.mem.Allocator, visible_tips_sorted: &[]ObjectId, hidden_tips: &[]ObjectId, finder: ObjectFinder, parents_mode: Parents, predicate: CommitPredicate): !IdSet;
export class SimpleState {
    next: std.ArrayList(ObjectId),
    next_head: usize,
    queue: PriorityQueueI64,
    buf: std.ArrayList(u8),
    object_hash: HashKind,
    seen: IdSet,
    hidden: IdSet,
    hidden_tips: std.ArrayList(ObjectId),
    parents_buf: std.ArrayList(u8),
    fn init(): SimpleState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn pushNext(_: auto, alloc: std.mem.Allocator, id: ObjectId): !void;
    fn popNext(_: auto): ObjectId?;
}

export class Simple {
    finder: ObjectFinder,
    predicate: CommitPredicate,
    state: SimpleState,
    parents_mode: Parents,
    sorting_mode: SimpleSorting,
    hidden_initialized: bool,
    fn init(alloc: std.mem.Allocator, tips: &[]ObjectId, finder: ObjectFinder): !Simple;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withPredicate(_: auto, pred: CommitPredicate);
    fn setParents(_: auto, mode: Parents);
    fn setSorting(_: auto, alloc: std.mem.Allocator, sorting: SimpleSorting): !void;
    fn hide(_: auto, alloc: std.mem.Allocator, hidden_tips: &[]ObjectId): !void;
    fn ensureHiddenFrontier(_: auto, alloc: std.mem.Allocator): !void;
    fn next(_: auto, alloc: std.mem.Allocator): !CommitInfo?;
    fn nextByTopology(_: auto, alloc: std.mem.Allocator): !CommitInfo?;
    fn nextByCommitDate(_: auto, alloc: std.mem.Allocator, order: CommitTimeOrder, cutoff: SecondsSinceUnixEpoch?): !CommitInfo?;
    fn collectAll(_: auto, alloc: std.mem.Allocator): !std.ArrayList(CommitInfo);
}

export enum TopoSorting {
    DateOrder,
    TopoOrder
}

export class TopoBuilder {
    finder: ObjectFinder,
    predicate: CommitPredicate,
    sorting_mode: TopoSorting,
    parents_mode: Parents,
    tips: std.ArrayList(ObjectId),
    tips_seen: IdSet,
    ends: std.ArrayList(ObjectId),
    fn init(finder: ObjectFinder): TopoBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withPredicate(_: auto, pred: CommitPredicate);
    fn withTips(_: auto, alloc: std.mem.Allocator, tip_ids: &[]ObjectId): !void;
    fn withEnds(_: auto, alloc: std.mem.Allocator, end_ids: &[]ObjectId): !void;
    fn setSorting(_: auto, s: TopoSorting);
    fn setParents(_: auto, p: Parents);
    fn build(_: auto, alloc: std.mem.Allocator): !Topo;
}

export class Topo {
    finder: ObjectFinder,
    predicate: CommitPredicate,
    indegrees: std.HashMapUnmanaged(ObjectId, i32, ObjectIdContext, 80),
    states: std.HashMapUnmanaged(ObjectId, u16, ObjectIdContext, 80),
    explore_queue: PriorityQueueI128,
    indegree_queue: PriorityQueueI128,
    topo_queue: TopoQueue,
    parents_mode: Parents,
    min_gen: u32,
    buf: std.ArrayList(u8),
    parents_buf: std.ArrayList(u8),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn orState(_: auto, alloc: std.mem.Allocator, id: ObjectId, flags: u16): !void;
    fn collectParentsFiltered(_: auto, alloc: std.mem.Allocator, id: ObjectId, first_only: bool, ignore_predicate: bool): !std.ArrayList(TopoParent);
    fn collectParents(_: auto, alloc: std.mem.Allocator, id: ObjectId): !std.ArrayList(TopoParent);
    fn collectAllParents(_: auto, alloc: std.mem.Allocator, id: ObjectId): !std.ArrayList(TopoParent);
    fn computeIndegreesToDepth(_: auto, alloc: std.mem.Allocator, gen_cutoff: u32): !void;
    fn indegreeWalkStep(_: auto, alloc: std.mem.Allocator): !void;
    fn exploreToDepth(_: auto, alloc: std.mem.Allocator, gen_cutoff: u32): !void;
    fn exploreWalkStep(_: auto, alloc: std.mem.Allocator): !void;
    fn processParents(_: auto, alloc: std.mem.Allocator, id: ObjectId, parents: &[]TopoParent): !void;
    fn markUninteresting(_: auto, alloc: std.mem.Allocator, parent: TopoParent): !void;
    fn expandTopoWalk(_: auto, alloc: std.mem.Allocator, id: ObjectId): !void;
    fn next(_: auto, alloc: std.mem.Allocator): !CommitInfo?;
    fn collectAll(_: auto, alloc: std.mem.Allocator): !std.ArrayList(CommitInfo);
}

