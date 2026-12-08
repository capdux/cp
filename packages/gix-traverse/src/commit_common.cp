// Shared commit traversal types, error enums, priority queues, and commit/tree lookup helpers.

const std = @import("std");
import { Kind as HashKind, Oid, ObjectId } from "gix-hash";
import { CommitRefIter, CommitTokenKind } from "gix-object";

/// Timestamp in seconds since Unix epoch.
pub type SecondsSinceUnixEpoch = i64;
/// Commit-graph generation number.
pub type Generation = u32;

/// Infinite generation sentinel matching `gix_commitgraph::GENERATION_NUMBER_INFINITY`.
pub const GENERATION_NUMBER_INFINITY: u32 = 0xFFFFFFFF;
/// Maximum valid computed generation number.
pub const GENERATION_NUMBER_MAX: u32 = 0x3FFFFFFF;

/// Kind of Git object returned by `ObjectFinder`.
pub enum ObjectKind {
    Commit,
    Tree,
    Blob,
    Tag,
}

/// Metadata returned when an object is located in the object database.
pub struct FoundObject {
    pub kind: ObjectKind,
    pub object_hash: HashKind,
}

/// Callback type for finding objects by `Oid` and writing raw bytes into `buf`.
pub type FindObjectFn = *const fn (*anyopaque, Oid, *std.ArrayList(u8), std.mem.Allocator) FoundObject?;

/// Handle to an object database lookup callback.
pub struct ObjectFinder {
    pub ctx: *anyopaque,
    pub find_fn: FindObjectFn,

    pub fn find(id: Oid, buf: *std.ArrayList(u8), alloc: std.mem.Allocator): FoundObject? {
        return _.find_fn(_.ctx, id, buf, alloc);
    }
}

/// HashMap context for `ObjectId` keys.
pub struct ObjectIdContext {
    pub fn hash(key: ObjectId): u64 {
        const s = key.asSlice();
        if (s.len >= 8) {
            return std.mem.readInt(u64, s[0..8], .little);
        }
        return std.hash.Wyhash.hash(0, s);
    }

    pub fn eql(a: ObjectId, b: ObjectId): bool {
        return a.eql(b);
    }
}

/// Parses the unix timestamp from a raw Git committer signature line (`Name <email> 12345 +0000`).
pub fn parseRawCommitterTimestamp(sig: []const u8): SecondsSinceUnixEpoch? {
    const gt = std.mem.lastIndexOfScalar(u8, sig, '>') orelse return null;
    let i = gt + 1;
    while (i < sig.len && sig[i] == ' ') {
        i += 1;
    }
    const start = i;
    if (i < sig.len && sig[i] == '-') {
        i += 1;
    }
    while (i < sig.len && sig[i] >= '0' && sig[i] <= '9') {
        i += 1;
    }
    if (i == start) return null;
    return std.fmt.parseInt(SecondsSinceUnixEpoch, sig[start..i], 10) catch null;
}

/// Errors produced during commit or tree traversal.
pub enum TraverseError {
    ObjectNotFound,
    NotACommit,
    NotATree,
    CorruptObject,
    Cancelled,
    MissingIndegree,
    MissingState,
    OutOfMemory,
}

/// Specify how to handle commit parents during traversal.
pub enum Parents {
    /// Traverse all parents, useful for traversing the entire ancestry.
    All,
    /// Only traverse along the first parent, ignoring merged side branches.
    First,

    pub static fn defaultValue(): Parents {
        return Parents.All;
    }
}

/// Information about a commit obtained during traversal.
pub struct CommitInfo {
    /// The id of the commit.
    pub id: ObjectId,
    /// All encountered parent ids (truncated to at most 1 when `Parents.First` is used).
    pub parent_ids: std.ArrayList(ObjectId),
    /// Generation number if available from a commit-graph.
    pub generation: Generation?,
    /// Commit timestamp in seconds since Unix epoch, if computed during traversal.
    pub commit_time: SecondsSinceUnixEpoch?,

    pub static fn init(
        id: ObjectId,
        generation: Generation?,
        commit_time: SecondsSinceUnixEpoch?,
    ): CommitInfo {
        return CommitInfo {
            id: id,
            parent_ids: std.ArrayList(ObjectId).empty,
            generation: generation,
            commit_time: commit_time,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.parent_ids.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !CommitInfo {
        let out = CommitInfo.init(_.id, _.generation, _.commit_time);
        errdefer out.deinit(alloc);
        try out.parent_ids.appendSlice(alloc, _.parent_ids.items);
        return out;
    }
}

/// Max-heap item with `i64` priority key and `ObjectId` value.
pub struct HeapItemI64 {
    pub key: i64,
    pub value: ObjectId,
}

/// Max-heap priority queue (`i64` -> `ObjectId`).
pub struct PriorityQueueI64 {
    pub items: std.ArrayList(HeapItemI64),

    pub static fn new(): PriorityQueueI64 {
        return PriorityQueueI64 { items: std.ArrayList(HeapItemI64).empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.items.deinit(alloc);
    }

    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn insert(*_, alloc: std.mem.Allocator, key: i64, value: ObjectId): !void {
        try _.items.append(alloc, HeapItemI64 { key: key, value: value });
        let idx = _.items.items.len - 1;
        while (idx > 0) {
            const parent = (idx - 1) / 2;
            if (_.items.items[idx].key > _.items.items[parent].key) {
                const tmp = _.items.items[idx];
                _.items.items[idx] = _.items.items[parent];
                _.items.items[parent] = tmp;
                idx = parent;
            } else {
                break;
            }
        }
    }

    pub fn pop(*_): HeapItemI64? {
        if (_.items.items.len == 0) return null;
        const top = _.items.items[0];
        const last = _.items.pop().?;
        if (_.items.items.len > 0) {
            _.items.items[0] = last;
            let idx: usize = 0;
            const n = _.items.items.len;
            while (true) {
                const left = 2 * idx + 1;
                const right = 2 * idx + 2;
                let largest = idx;
                if (left < n && _.items.items[left].key > _.items.items[largest].key) {
                    largest = left;
                }
                if (right < n && _.items.items[right].key > _.items.items[largest].key) {
                    largest = right;
                }
                if (largest == idx) break;
                const tmp = _.items.items[idx];
                _.items.items[idx] = _.items.items[largest];
                _.items.items[largest] = tmp;
                idx = largest;
            }
        }
        return top;
    }
}

/// Max-heap item with `i128` priority key and `ObjectId` value.
pub struct HeapItemI128 {
    pub key: i128,
    pub value: ObjectId,
}

/// Max-heap priority queue (`i128` -> `ObjectId`).
pub struct PriorityQueueI128 {
    pub items: std.ArrayList(HeapItemI128),

    pub static fn new(): PriorityQueueI128 {
        return PriorityQueueI128 { items: std.ArrayList(HeapItemI128).empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.items.deinit(alloc);
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn peek(): HeapItemI128? {
        if (_.items.items.len == 0) return null;
        return _.items.items[0];
    }

    pub fn insert(*_, alloc: std.mem.Allocator, key: i128, value: ObjectId): !void {
        try _.items.append(alloc, HeapItemI128 { key: key, value: value });
        let idx = _.items.items.len - 1;
        while (idx > 0) {
            const parent = (idx - 1) / 2;
            if (_.items.items[idx].key > _.items.items[parent].key) {
                const tmp = _.items.items[idx];
                _.items.items[idx] = _.items.items[parent];
                _.items.items[parent] = tmp;
                idx = parent;
            } else {
                break;
            }
        }
    }

    pub fn pop(*_): HeapItemI128? {
        if (_.items.items.len == 0) return null;
        const top = _.items.items[0];
        const last = _.items.pop().?;
        if (_.items.items.len > 0) {
            _.items.items[0] = last;
            let idx: usize = 0;
            const n = _.items.items.len;
            while (true) {
                const left = 2 * idx + 1;
                const right = 2 * idx + 2;
                let largest = idx;
                if (left < n && _.items.items[left].key > _.items.items[largest].key) {
                    largest = left;
                }
                if (right < n && _.items.items[right].key > _.items.items[largest].key) {
                    largest = right;
                }
                if (largest == idx) break;
                const tmp = _.items.items[idx];
                _.items.items[idx] = _.items.items[largest];
                _.items.items[largest] = tmp;
                idx = largest;
            }
        }
        return top;
    }
}

/// Predicate callback used to filter visible commits before lookup.
pub type PredicateFn = *const fn (*anyopaque, Oid) bool;

pub struct CommitPredicate {
    pub ctx: *anyopaque,
    pub func: PredicateFn,

    pub static fn acceptAll(): CommitPredicate {
        return CommitPredicate {
            ctx: unsafe { @ptrFromInt(8) },
            func: defaultAcceptAll,
        };
    }

    pub fn eval(id: Oid): bool {
        return _.func(_.ctx, id);
    }
}

fn defaultAcceptAll(_ctx: *anyopaque, _id: Oid): bool {
    return true;
}

/// Parsed metadata for a single commit loaded from the object database.
pub struct ParsedCommitMeta {
    pub tree_id: ObjectId,
    pub parents: std.ArrayList(ObjectId),
    pub commit_time: SecondsSinceUnixEpoch,
    pub generation: u32,
    pub object_hash: HashKind,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.parents.deinit(alloc);
    }
}

/// Looks up a commit via `finder` into `buf` and parses its tree id, parents, and committer timestamp.
pub fn findCommitMeta(
    alloc: std.mem.Allocator,
    finder: ObjectFinder,
    id: Oid,
    buf: *std.ArrayList(u8),
): !ParsedCommitMeta {
    buf.clearRetainingCapacity();
    const found = finder.find(id, buf, alloc) orelse return error.ObjectNotFound;
    if (found.kind != ObjectKind.Commit) {
        return error.NotACommit;
    }

    let iter = CommitRefIter.fromBytes(buf.items);
    let tree_id = ObjectId.nullId(found.object_hash);
    let saw_tree = false;
    let parents = std.ArrayList(ObjectId).empty;
    errdefer parents.deinit(alloc);
    let commit_time: SecondsSinceUnixEpoch = 0;

    while (tok := iter.next()) {
        switch (tok.kind) {
            CommitTokenKind.Tree => {
                const parsed = ObjectId.fromHex(tok.value);
                if (!parsed.ok) return error.CorruptObject;
                tree_id = parsed.value;
                saw_tree = true;
            },
            CommitTokenKind.Parent => {
                const parsed = ObjectId.fromHex(tok.value);
                if (!parsed.ok) return error.CorruptObject;
                try parents.append(alloc, parsed.value);
            },
            CommitTokenKind.Committer => {
                commit_time = parseRawCommitterTimestamp(tok.value) orelse 0;
            },
            else => {},
        }
    }

    if (!saw_tree) {
        return error.CorruptObject;
    }

    return ParsedCommitMeta {
        tree_id: tree_id,
        parents: parents,
        commit_time: commit_time,
        generation: GENERATION_NUMBER_INFINITY,
        object_hash: found.object_hash,
    };
}

/// Looks up a tree object via `finder`, writing its raw bytes into `buf`.
pub fn findTreeBytes(
    alloc: std.mem.Allocator,
    finder: ObjectFinder,
    id: Oid,
    buf: *std.ArrayList(u8),
): !HashKind {
    buf.clearRetainingCapacity();
    const found = finder.find(id, buf, alloc) orelse return error.ObjectNotFound;
    if (found.kind != ObjectKind.Tree) {
        return error.NotATree;
    }
    return found.object_hash;
}

/// Hash set of `ObjectId` backed by `std.HashMapUnmanaged`.
pub struct IdSet {
    pub map: std.HashMapUnmanaged(ObjectId, u8, ObjectIdContext, 80),

    pub static fn init(): IdSet {
        return IdSet { map: .{} };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.map.deinit(alloc);
    }

    pub fn clear(*_) {
        _.map.clearRetainingCapacity();
    }

    pub fn contains(id: ObjectId): bool {
        return _.map.contains(id);
    }

    /// Inserts `id`. Returns `true` if newly inserted, `false` if already present.
    pub fn insert(*_, alloc: std.mem.Allocator, id: ObjectId): !bool {
        if (_.map.contains(id)) return false;
        try _.map.put(alloc, id, 1);
        return true;
    }

    pub fn remove(*_, id: ObjectId): bool {
        return _.map.remove(id);
    }

    pub fn count(): usize {
        return _.map.count();
    }

    pub fn isEmpty(): bool {
        return _.map.count() == 0;
    }
}

/// Lexicographically compares two `ObjectId`s for sorting and binary search.
pub fn compareObjectId(a: ObjectId, b: ObjectId): i8 {
    const a_slice = a.asSlice();
    const b_slice = b.asSlice();
    const n = if (a_slice.len < b_slice.len) a_slice.len else b_slice.len;
    let i: usize = 0;
    while (i < n) {
        if (a_slice[i] < b_slice[i]) return -1;
        if (a_slice[i] > b_slice[i]) return 1;
        i += 1;
    }
    if (a_slice.len < b_slice.len) return -1;
    if (a_slice.len > b_slice.len) return 1;
    return 0;
}

/// Binary searches a sorted slice of `ObjectId`s.
pub fn binarySearchObjectId(sorted: []const ObjectId, target: ObjectId): bool {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cmp = compareObjectId(sorted[mid], target);
        if (cmp == 0) return true;
        if (cmp < 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return false;
}

/// Sorts an `ObjectId` slice in-place.
pub fn sortObjectIds(items: []ObjectId) {
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j = i;
        while (j > 0 && compareObjectId(items[j - 1], key) > 0) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}
