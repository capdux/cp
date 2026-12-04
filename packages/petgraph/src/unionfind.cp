// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Disjoint-set (Union-Find) data structures: standard UnionFind with path halving &
// union-by-rank, WeightedUnionFind (potential/difference constraints), and
// RollbackUnionFind (undoable DSU for offline dynamic connectivity)
// (petgraph::unionfind).

const FEATURE_STD: bool = true;

/// `UnionFind` is a disjoint-set data structure (`petgraph::unionfind::UnionFind<K>`).
///
/// It tracks set membership of `n` elements indexed from `0` to `n - 1`.
/// Uses path halving on `find_mut` and union-by-rank for `O(alpha(n))` amortized operations.
@[Clone, Debug, PartialEq, Eq]
pub struct UnionFind {
    /// Parent pointer for each element (`parent[x] == x` iff `x` is a set representative).
    pub parent: []usize;
    /// Upper bound on tree height (rank) for each representative.
    pub rank: []u8;
    /// Size of each component (maintained on root representatives).
    pub comp_size: []usize;

    /// Create a new `UnionFind` of `n` disjoint singleton elements `0..n`.
    pub static fn new(n: usize): UnionFind {
        let p: []usize = [];
        let r: []u8 = [];
        let sz: []usize = [];
        let i: usize = 0;
        while (i < n) {
            p.push(i);
            r.push(0 as u8);
            sz.push(1);
            i += 1;
        }
        return UnionFind{ parent: p, rank: r, comp_size: sz };
    }

    /// Return the total number of tracked elements.
    pub fn len(): usize {
        return _.parent.len;
    }

    /// Return `true` if `UnionFind` tracks zero elements.
    pub fn is_empty(): bool {
        return _.parent.len == 0;
    }

    /// Return the representative of the set containing `x` without mutating parent pointers.
    pub fn find(x: usize): usize {
        if (x >= _.parent.len) {
            return x;
        }
        let cur = x;
        while (_.parent[cur] != cur) {
            cur = _.parent[cur];
        }
        return cur;
    }

    /// Return the representative of the set containing `x` with path halving.
    pub fn find_mut(*_, x: usize): usize {
        if (x >= _.parent.len) {
            return x;
        }
        let cur = x;
        while (_.parent[cur] != cur) {
            let grand = _.parent[_.parent[cur]];
            _.parent[cur] = grand;
            cur = grand;
        }
        return cur;
    }

    /// Return `true` if `x` and `y` belong to the same set (`UnionFind::equiv`).
    pub fn equiv(x: usize, y: usize): bool {
        return _.find(x) == _.find(y);
    }

    /// Return the size of the connected component containing `x`.
    pub fn component_size(x: usize): usize {
        if (x >= _.parent.len) {
            return 0;
        }
        return _.comp_size[_.find(x)];
    }

    /// Unify the two sets containing `x` and `y` using union-by-rank (`UnionFind::union`).
    ///
    /// Return `false` if they were already in the same set, `true` if a merge occurred.
    pub fn union_sets(*_, x: usize, y: usize): bool {
        if (x >= _.parent.len || y >= _.parent.len) {
            return false;
        }
        let rx = _.find_mut(x);
        let ry = _.find_mut(y);
        if (rx == ry) {
            return false;
        }
        let rank_x = _.rank[rx];
        let rank_y = _.rank[ry];
        if (rank_x < rank_y) {
            _.parent[rx] = ry;
            _.comp_size[ry] += _.comp_size[rx];
        } else if (rank_x > rank_y) {
            _.parent[ry] = rx;
            _.comp_size[rx] += _.comp_size[ry];
        } else {
            _.parent[ry] = rx;
            _.comp_size[rx] += _.comp_size[ry];
            _.rank[rx] += 1;
        }
        return true;
    }

    /// Return a vector of canonical representative labels for every element `0..len()`
    /// (`UnionFind::into_labeling`).
    pub fn into_labeling(*_): []usize {
        let out: []usize = [];
        let i: usize = 0;
        while (i < _.parent.len) {
            out.push(_.find_mut(i));
            i += 1;
        }
        return out;
    }

    /// Partition all elements into lists grouped by their disjoint set component.
    pub fn components(*_): [][]usize {
        let n = _.parent.len;
        let root_to_idx: []usize = [];
        let SENTINEL: usize = 0xffffffffffffffff;
        let i: usize = 0;
        while (i < n) {
            root_to_idx.push(SENTINEL);
            i += 1;
        }
        let groups: [][]usize = [];
        let x: usize = 0;
        while (x < n) {
            let r = _.find_mut(x);
            if (root_to_idx[r] == SENTINEL) {
                root_to_idx[r] = groups.len;
                groups.push([]);
            }
            groups[root_to_idx[r]].push(x);
            x += 1;
        }
        return groups;
    }

    /// Count the number of distinct disjoint components currently in the structure.
    pub fn component_count(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.parent.len) {
            if (_.parent[i] == i) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    /// Reset all elements to be individual singleton sets.
    pub fn reset(*_) {
        let i: usize = 0;
        while (i < _.parent.len) {
            _.parent[i] = i;
            _.rank[i] = 0 as u8;
            _.comp_size[i] = 1;
            i += 1;
        }
    }

    /// Grow the structure to hold `new_len` elements (new elements start as singletons).
    pub fn resize(*_, new_len: usize) {
        while (_.parent.len < new_len) {
            let idx = _.parent.len;
            _.parent.push(idx);
            _.rank.push(0 as u8);
            _.comp_size.push(1);
        }
    }
}

/// Potential-weighted Union-Find tracking relative offsets `potential[y] - potential[x] = w`.
@[Clone, Debug]
pub struct WeightedUnionFind {
    /// Parent pointer per element.
    pub parent: []usize;
    /// Rank per representative.
    pub rank: []u8;
    /// Difference `weight_to_parent[x] = potential(x) - potential(parent[x])`.
    pub diff_weight: []f64;

    /// Create a new `WeightedUnionFind` with `n` singleton elements.
    pub static fn new(n: usize): WeightedUnionFind {
        let p: []usize = [];
        let r: []u8 = [];
        let dw: []f64 = [];
        let i: usize = 0;
        while (i < n) {
            p.push(i);
            r.push(0 as u8);
            dw.push(0.0);
            i += 1;
        }
        return WeightedUnionFind{ parent: p, rank: r, diff_weight: dw };
    }

    /// Find root of `x` with full path compression updating `diff_weight`.
    pub fn find_mut(*_, x: usize): usize {
        if (_.parent[x] == x) {
            return x;
        }
        let r = _.find_mut(_.parent[x]);
        _.diff_weight[x] += _.diff_weight[_.parent[x]];
        _.parent[x] = r;
        return r;
    }

    /// Return the potential of `x` relative to its component root.
    pub fn potential(*_, x: usize): f64 {
        * = _.find_mut(x);
        return _.diff_weight[x];
    }

    /// Return `potential(y) - potential(x)` if `x` and `y` are in the same component, else `null`.
    pub fn diff(*_, x: usize, y: usize): f64? {
        if (_.find_mut(x) != _.find_mut(y)) {
            return null;
        }
        return _.potential(y) - _.potential(x);
    }

    /// Enforce constraint `potential(y) - potential(x) = w`.
    /// Returns `true` if consistent (or newly merged), `false` if it contradicts existing constraints.
    pub fn unite_with_diff(*_, x: usize, y: usize, w: f64): bool {
        let rx = _.find_mut(x);
        let ry = _.find_mut(y);
        let adjusted_w = w + _.diff_weight[x] - _.diff_weight[y];
        if (rx == ry) {
            let err = adjusted_w;
            if (err < 0.0) {
                err = -err;
            }
            return err < 1.0e-9;
        }
        if (_.rank[rx] < _.rank[ry]) {
            _.parent[rx] = ry;
            _.diff_weight[rx] = -adjusted_w;
        } else {
            _.parent[ry] = rx;
            _.diff_weight[ry] = adjusted_w;
            if (_.rank[rx] == _.rank[ry]) {
                _.rank[rx] += 1;
            }
        }
        return true;
    }
}

/// Undo history record for `RollbackUnionFind`.
@[Copy, Clone, Debug]
pub struct DsuHistoryEntry {
    /// Child representative that was attached.
    pub child: usize;
    /// Parent representative that absorbed `child`.
    pub parent: usize;
    /// Previous size of `parent` before merge.
    pub prev_parent_size: usize;
}

/// Union-Find with O(1) snapshot and rollback (union-by-size without path compression).
@[Clone, Debug]
pub struct RollbackUnionFind {
    /// Parent pointer per element.
    pub parent: []usize;
    /// Component size per representative.
    pub size: []usize;
    /// Stack of merge operations for rollback.
    pub history: []DsuHistoryEntry;
    /// Current number of disjoint components.
    pub components: usize = 0;

    /// Create a new `RollbackUnionFind` of `n` elements.
    pub static fn new(n: usize): RollbackUnionFind {
        let p: []usize = [];
        let sz: []usize = [];
        let i: usize = 0;
        while (i < n) {
            p.push(i);
            sz.push(1);
            i += 1;
        }
        return RollbackUnionFind{ parent: p, size: sz, history: [], components: n };
    }

    /// Find root of `x` in O(log n) without path compression.
    pub fn find(x: usize): usize {
        let cur = x;
        while (_.parent[cur] != cur) {
            cur = _.parent[cur];
        }
        return cur;
    }

    /// Capture a checkpoint token for later `rollback_to`.
    pub fn snapshot(): usize {
        return _.history.len;
    }

    /// Merge sets containing `x` and `y`, recording an undo entry if merged.
    pub fn union_sets(*_, x: usize, y: usize): bool {
        let rx = _.find(x);
        let ry = _.find(y);
        if (rx == ry) {
            return false;
        }
        let big = rx;
        let small = ry;
        if (_.size[big] < _.size[small]) {
            big = ry;
            small = rx;
        }
        _.history.push(DsuHistoryEntry{
            child: small,
            parent: big,
            prev_parent_size: _.size[big],
        });
        _.parent[small] = big;
        _.size[big] += _.size[small];
        _.components -= 1;
        return true;
    }

    /// Undo all unions performed after `snap`.
    pub fn rollback_to(*_, snap: usize) {
        while (_.history.len > snap) {
            if (entry := _.history.pop()) {
                _.parent[entry.child] = entry.child;
                _.size[entry.parent] = entry.prev_parent_size;
                _.components += 1;
            }
        }
    }
}
