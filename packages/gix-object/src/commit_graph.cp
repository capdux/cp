// Commit ancestry traversal, reachability, and history walking over MemoryObjectStore (crates.io/gix-object@0.67.0)
const std = @import("std");
import { ObjectId } from "gix-hash";
import { ObjList } from "./list.cp";
import { ObjectKind } from "./kind.cp";
import { CommitRefIter, CommitTokenKind } from "./commit.cp";
import { CommitFastSummary, extractCommitParents } from "./commit_extra.cp";
import { MemoryObjectStore } from "./find.cp";

/// Entry produced while walking commit ancestry.
pub struct CommitWalkItem {
    pub oid: ObjectId,
    pub depth: usize,
    pub parent_count: usize,
    pub tree: ObjectId,
    pub committer_seconds: i64,
}

/// Checks whether `oid` is already present in `visited`.
fn containsOid(visited: []const ObjectId, oid: ObjectId): bool {
    let i: usize = 0;
    while (i < visited.len) {
        if (visited[i].eql(oid)) return true;
        i += 1;
    }
    return false;
}

/// Breadth-first commit ancestry walker over a `MemoryObjectStore`.
pub struct CommitAncestryWalker {
    pub store: *const MemoryObjectStore,
    pub max_commits: usize,

    pub static fn new(store: *const MemoryObjectStore, max_commits: usize): CommitAncestryWalker {
        return CommitAncestryWalker{
            store: store,
            max_commits: if (max_commits == 0) 1024 else max_commits,
        };
    }

    /// Collect reachable commits starting from `tip` in BFS order into `out`.
    pub fn walk(tip: ObjectId, out: *ObjList<CommitWalkItem>): usize {
        out.clear();
        let visited = ObjList<ObjectId>.new();
        defer visited.deinit();
        let queue_oids = ObjList<ObjectId>.new();
        defer queue_oids.deinit();
        let queue_depths = ObjList<usize>.new();
        defer queue_depths.deinit();

        visited.push(tip);
        queue_oids.push(tip);
        queue_depths.push(0);

        let head: usize = 0;
        while (head < queue_oids.len && out.len < _.max_commits) {
            const cur_oid = queue_oids.ptr[head];
            const cur_depth = queue_depths.ptr[head];
            head += 1;

            const found = _.store.find(cur_oid);
            if (!found.ok || found.data.kind != ObjectKind.Commit) continue;

            const sum = CommitFastSummary.extract(found.data.data);
            if (!sum.ok) continue;

            out.push(CommitWalkItem{
                oid: cur_oid,
                depth: cur_depth,
                parent_count: sum.parent_count,
                tree: sum.tree,
                committer_seconds: sum.committer.seconds(),
            });

            let parents = ObjList<ObjectId>.new();
            defer parents.deinit();
            if (extractCommitParents(found.data.data, &parents)) {
                let p: usize = 0;
                while (p < parents.len) {
                    const poid = parents.ptr[p];
                    if (!containsOid(visited.asSlice(), poid)) {
                        visited.push(poid);
                        queue_oids.push(poid);
                        queue_depths.push(cur_depth + 1);
                    }
                    p += 1;
                }
            }
        }
        return out.len;
    }

    /// Walk strictly along first-parent links (linear mainline history) from `tip`.
    pub fn walkFirstParent(tip: ObjectId, out: *ObjList<ObjectId>): usize {
        out.clear();
        let cur: ObjectId? = tip;
        while (oid := cur) {
            if (out.len >= _.max_commits) break;
            if (containsOid(out.asSlice(), oid)) break;
            const found = _.store.find(oid);
            if (!found.ok || found.data.kind != ObjectKind.Commit) break;
            out.push(oid);
            const sum = CommitFastSummary.extract(found.data.data);
            if (!sum.ok) break;
            cur = sum.first_parent;
        }
        return out.len;
    }

    /// Return true if `ancestor` is reachable from `descendant`.
    pub fn isAncestor(ancestor: ObjectId, descendant: ObjectId): bool {
        if (ancestor.eql(descendant)) return true;
        let items = ObjList<CommitWalkItem>.new();
        defer items.deinit();
        * = _.walk(descendant, &items);
        let i: usize = 0;
        while (i < items.len) {
            if (items.ptr[i].oid.eql(ancestor)) return true;
            i += 1;
        }
        return false;
    }

    /// Find the closest common ancestor (merge-base) of `a` and `b`, or `null` if disjoint.
    pub fn findMergeBase(a: ObjectId, b: ObjectId): ObjectId? {
        let hist_a = ObjList<CommitWalkItem>.new();
        defer hist_a.deinit();
        * = _.walk(a, &hist_a);

        let hist_b = ObjList<CommitWalkItem>.new();
        defer hist_b.deinit();
        * = _.walk(b, &hist_b);

        let i: usize = 0;
        while (i < hist_a.len) {
            let j: usize = 0;
            while (j < hist_b.len) {
                if (hist_a.ptr[i].oid.eql(hist_b.ptr[j].oid)) {
                    return hist_a.ptr[i].oid;
                }
                j += 1;
            }
            i += 1;
        }
        return null;
    }

    /// Count total reachable commits from `tip` (up to `max_commits`).
    pub fn countReachable(tip: ObjectId): usize {
        let items = ObjList<CommitWalkItem>.new();
        defer items.deinit();
        return _.walk(tip, &items);
    }
}
