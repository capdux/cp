// Type definitions for CP

export enum RevisionErrorKind {
    None,
    Validation,
    NotFound,
    DelegateFailed,
    UnconsumedInput,
    UnclosedBrace,
    InvalidNumber,
    NegativeZero,
    UnknownPeelTarget,
    DuplicateSpecKind,
    OutOfMemory,
    GraphError
}

export class RevisionError {
    kind: RevisionErrorKind,
    message: &[]u8,
    input: &[]u8,
    fn ok(): RevisionError;
    fn validation(msg: &[]u8): RevisionError;
    fn validationWithInput(msg: &[]u8, inp: &[]u8): RevisionError;
    fn withKind(k: RevisionErrorKind, msg: &[]u8, inp: &[]u8): RevisionError;
    fn notFound(msg: &[]u8): RevisionError;
    fn outOfMemory(): RevisionError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export enum SpecKind {
    IncludeReachable,
    ExcludeReachable,
    RangeBetween,
    ReachableToMergeBase,
    IncludeReachableFromParents,
    ExcludeReachableFromParents
}

export enum SpecTag {
    Include,
    Exclude,
    Range,
    Merge,
    IncludeOnlyParents,
    ExcludeParents
}

export class SpecRange {
    from: ObjectId,
    to: ObjectId,
}

export class SpecMerge {
    theirs: ObjectId,
    ours: ObjectId,
}

export fn appendOidHex(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), oid: ObjectId): !void;
export class GitTime {
    seconds: i64,
    offset: i32,
    fn new(seconds: i64, offset: i32): GitTime;
    fn eql(other: GitTime): bool;
}

export class HexPrefix {
    bytes: ObjectId,
    hex_len: usize,
    fn fromHex(value: &[]u8): HexPrefix?;
}

export class DescribeAnchor {
    ref_name: &[]u8,
    generation: usize,
}

export enum PrefixHintTag {
    MustBeCommit,
    DescribeAnchor
}

export class PrefixHintOwned {
    is_describe: bool,
    ref_name: []u8,
    generation: usize,
    fn fromHint(alloc: std.mem.Allocator, hint: PrefixHint): !PrefixHintOwned;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toRef(): PrefixHint;
}

export enum ReflogLookupTag {
    Entry,
    Date
}

export enum TraversalTag {
    NthParent,
    NthAncestor
}

export enum PeelToTag {
    ObjectKind,
    ValidObject,
    RecursiveTagObject,
    Path
}

export enum SiblingBranch {
    Upstream,
    Push
}

export class Delegate {
    ctx: &mut anyopaque,
    find_ref_fn: (&mut anyopaque, &[]u8) => RevisionError,
    disambiguate_prefix_fn: (&mut anyopaque, HexPrefix, PrefixHint?) => RevisionError,
    reflog_fn: (&mut anyopaque, ReflogLookup) => RevisionError,
    nth_checked_out_branch_fn: (&mut anyopaque, usize) => RevisionError,
    sibling_branch_fn: (&mut anyopaque, SiblingBranch) => RevisionError,
    kind_fn: (&mut anyopaque, SpecKind) => RevisionError,
    traverse_fn: (&mut anyopaque, Traversal) => RevisionError,
    peel_until_fn: (&mut anyopaque, PeelTo) => RevisionError,
    find_fn: (&mut anyopaque, &[]u8, bool) => RevisionError,
    index_lookup_fn: (&mut anyopaque, &[]u8, u8) => RevisionError,
    done_fn: (&mut anyopaque) => RevisionError,
    fn findRef(name: &[]u8): RevisionError;
    fn disambiguatePrefix(prefix: HexPrefix, hint: PrefixHint?): RevisionError;
    fn reflog(query: ReflogLookup): RevisionError;
    fn nthCheckedOutBranch(branch_no: usize): RevisionError;
    fn siblingBranch(kind_val: SiblingBranch): RevisionError;
    fn setKind(kind_val: SpecKind): RevisionError;
    fn traverse(traversal: Traversal): RevisionError;
    fn peelUntil(target: PeelTo): RevisionError;
    fn find(regex: &[]u8, negated: bool): RevisionError;
    fn indexLookup(path: &[]u8, stage: u8): RevisionError;
    fn done(): RevisionError;
}

export enum DelegateEventKind {
    FindRef,
    DisambiguatePrefix,
    Reflog,
    NthCheckedOutBranch,
    SiblingBranch,
    Kind,
    Traverse,
    PeelUntil,
    Find,
    IndexLookup,
    Done
}

export class DelegateEvent {
    event_kind: DelegateEventKind,
    text: []u8,
    number: usize,
    flag: bool,
    stage: u8,
    spec_kind: SpecKind,
    sibling: SiblingBranch,
    peel_tag: PeelToTag,
    object_kind: ObjectKind,
    prefix_val: HexPrefix?,
    has_hint: bool,
    hint_is_describe: bool,
    reflog_is_date: bool,
    reflog_time: GitTime,
    traversal_is_parent: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RecordingDelegate {
    alloc: std.mem.Allocator,
    events: std.ArrayList(DelegateEvent),
    reject_prefixes: bool,
    reject_refs: bool,
    done_calls: usize,
    fn init(alloc: std.mem.Allocator): RecordingDelegate;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn asDelegate(_: auto): Delegate;
}

export fn parse(alloc: std.mem.Allocator, raw_input: &[]u8, delegate: &mut Delegate): RevisionError;
export fn longDescribePrefix(name: &[]u8): DescribePrefixMatch?;
export fn shortDescribePrefix(name: &[]u8): (&[]u8)?;
export enum GraphObjectKind {
    Commit,
    Tree,
    Blob,
    Tag
}

export class FoundObject {
    kind: GraphObjectKind,
    data: &[]u8,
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

export fn IdMap(comptime T: type): type;
export class ParsedCommitInfo {
    parents: std.ArrayList(ObjectId),
    commit_time: SecondsSinceUnixEpoch,
}

export fn parseRawCommit(alloc: std.mem.Allocator, raw: &[]u8): !ParsedCommitInfo;
export fn CommitNode(comptime T: type): type;
export fn RevGraph(comptime T: type): type;
export class Flags {
    bits: u8,
    fn empty(): Flags;
    fn fromBits(b: u8): Flags;
    fn isEmpty(): bool;
    fn contains(mask: u8): bool;
    fn insert(_: auto, mask: u8);
    fn remove(_: auto, mask: u8);
    fn masked(mask: u8): u8;
    fn eql(other: Flags): bool;
}

export class GenThenTime {
    generation: Generation,
    time: SecondsSinceUnixEpoch,
    fn fromCommit(c: FlaggedCommit): GenThenTime;
    fn isOutsideCommitGraph(): bool;
    fn hasReliableGeneration(): bool;
    fn cmp(other: GenThenTime): Ordering;
    fn gt(other: GenThenTime): bool;
    fn lt(other: GenThenTime): bool;
}

export fn getOrInsertFullCommit(alloc: std.mem.Allocator, graph: &mut MergeBaseGraph, id: ObjectId): !(&mut FlaggedCommit)?;
export fn clearCommitFlags(graph: &mut MergeBaseGraph);
export fn deinitMergeBaseGraph(alloc: std.mem.Allocator, graph: &mut MergeBaseGraph);
export class MergeBaseResult {
    bases: std.ArrayList(ObjectId),
    err: RevisionError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isOk(): bool;
    fn isEmpty(): bool;
    fn first(): ObjectId?;
}

export fn mergeBase(alloc: std.mem.Allocator, first: ObjectId, others: &[]ObjectId, graph: &mut MergeBaseGraph): MergeBaseResult;
export class IsAncestorResult {
    is_ancestor: bool,
    err: RevisionError,
    fn isOk(): bool;
}

export fn isAncestor(alloc: std.mem.Allocator, ancestor_commit_id: ObjectId, descendant_commit_id: ObjectId, graph: &mut MergeBaseGraph): IsAncestorResult;
export class OctopusResult {
    base: ObjectId?,
    err: RevisionError,
    fn isOk(): bool;
}

export fn octopus(alloc: std.mem.Allocator, first_in: ObjectId, others: &[]ObjectId, graph: &mut MergeBaseGraph): OctopusResult;
export class AheadBehindOutcome {
    ahead: usize,
    behind: usize,
    err: RevisionError,
    fn isOk(): bool;
}

export fn aheadBehindCounts(alloc: std.mem.Allocator, tip_commit_id: ObjectId, base_commit_id: ObjectId, graph: &mut MergeBaseGraph): AheadBehindOutcome;
export class DescribeFormat {
    name: (&[]u8)?,
    id: ObjectId,
    hex_len: usize,
    depth: u32,
    long: bool,
    dirty_suffix: (&[]u8)?,
    fn isExactMatch(): bool;
    fn setLong(_: auto, long_val: bool): &mut DescribeFormat;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export class DescribeOutcome {
    name: (&[]u8)?,
    id: ObjectId,
    depth: u32,
    commits_seen: u32,
    fn intoFormat(hex_len: usize): DescribeFormat;
}

export class DescribeOptions {
    name_by_oid: &NameByOidMap,
    max_candidates: usize,
    fallback_to_oid: bool,
    first_parent: bool,
}

export class DescribeResult {
    outcome: DescribeOutcome?,
    err: RevisionError,
    fn isOk(): bool;
}

export fn describe(alloc: std.mem.Allocator, commit_oid: Oid, graph: &mut DescribeGraph, options: DescribeOptions): DescribeResult;
