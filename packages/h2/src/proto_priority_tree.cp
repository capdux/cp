// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 Stream Prioritization: RFC 7540 Section 5.3 Dependency Tree &
// RFC 9218 Extensible Prioritization Scheme (`u=0..=7, i`) scheduler.

import {
    StreamId,
} from "./frame_core.cp";
import {
    StreamDependency,
} from "./frame_control.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// RFC 9218 default urgency level (`3`, range `0` highest .. `7` lowest).
pub const RFC9218_DEFAULT_URGENCY: u8 = 3;
/// RFC 9218 highest urgency (`0`).
pub const RFC9218_MIN_URGENCY: u8 = 0;
/// RFC 9218 lowest urgency (`7`).
pub const RFC9218_MAX_URGENCY: u8 = 7;
/// Maximum number of active streams tracked in [`PriorityTree`] / [`ExtensibleScheduler`].
pub const PRIORITY_TREE_CAP: usize = 128;

/// RFC 9218 Extensible Priority parameters (`Priority` HTTP header field).
///
/// - `urgency`: integer `0..=7` (`0` = most urgent, `3` = default, `7` = least urgent).
/// - `incremental`: boolean (`false` = sequential delivery preferred, `true` = round-robin interleaved).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ExtensiblePriority {
    /// Urgency level (`0..=7`).
    pub urgency: u8 = RFC9218_DEFAULT_URGENCY;
    /// Incremental delivery flag (`i` boolean parameter).
    pub incremental: bool = false;

    /// Returns the RFC 9218 default priority (`u=3, i=?0`).
    pub static fn default(): ExtensiblePriority {
        return ExtensiblePriority{
            urgency: RFC9218_DEFAULT_URGENCY,
            incremental: false,
        };
    }

    /// Constructs an `ExtensiblePriority`, clamping `u` to `0..=7`.
    pub static fn new(u: u8, inc: bool): ExtensiblePriority {
        const clamped = if (u > RFC9218_MAX_URGENCY) RFC9218_MAX_URGENCY else u;
        return ExtensiblePriority{
            urgency: clamped,
            incremental: inc,
        };
    }

    /// Parses an RFC 9218 Structured Field Dictionary `Priority` header value (e.g. `"u=1, i"` or `"u=5, i=?0"`).
    pub static fn parseHeaderValue(val: []const u8): ExtensiblePriority {
        let result = ExtensiblePriority.default();
        let pos: usize = 0;
        while (pos < val.len) {
            // Skip whitespace and commas.
            while (pos < val.len && (val[pos] == 32 || val[pos] == 9 || val[pos] == 44)) {
                pos += 1;
            }
            if (pos >= val.len) {
                break;
            }
            const key = val[pos];
            pos += 1;

            if (key == 117) {
                // 'u' parameter: expect '=N'
                if (pos < val.len && val[pos] == 61) {
                    pos += 1;
                    if (pos < val.len && val[pos] >= 48 && val[pos] <= 55) {
                        result.urgency = val[pos] - 48;
                        pos += 1;
                    }
                }
            } else if (key == 105) {
                // 'i' parameter: bare 'i' means true; 'i=?1' means true; 'i=?0' means false.
                if (pos < val.len && val[pos] == 61) {
                    pos += 1;
                    if (pos + 1 < val.len && val[pos] == 63) {
                        if (val[pos + 1] == 49) {
                            result.incremental = true;
                        } else if (val[pos + 1] == 48) {
                            result.incremental = false;
                        }
                        pos += 2;
                    }
                } else if (pos >= val.len || val[pos] == 44 || val[pos] == 32 || val[pos] == 9) {
                    result.incremental = true;
                }
            }

            // Skip until next comma.
            while (pos < val.len && val[pos] != 44) {
                pos += 1;
            }
        }
        return result;
    }

    /// Serializes this `ExtensiblePriority` into RFC 9218 Structured Field format into `dst`.
    /// Returns number of bytes written (`0` if `dst` too small).
    pub fn formatInto(dst: []u8): usize {
        let pos: usize = 0;
        if (_.urgency != RFC9218_DEFAULT_URGENCY) {
            if (pos + 3 > dst.len) { return 0; }
            dst[pos + 0] = 117; // 'u'
            dst[pos + 1] = 61;  // '='
            dst[pos + 2] = 48 + _.urgency;
            pos += 3;
        }
        if (_.incremental) {
            if (pos > 0) {
                if (pos + 3 > dst.len) { return 0; }
                dst[pos + 0] = 44; // ','
                dst[pos + 1] = 32; // ' '
                dst[pos + 2] = 105; // 'i'
                pos += 3;
            } else {
                if (pos + 1 > dst.len) { return 0; }
                dst[pos] = 105; // 'i'
                pos += 1;
            }
        }
        return pos;
    }
}

/// Node in an RFC 7540 Section 5.3 HTTP/2 stream dependency tree.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PriorityNode {
    /// Stream identifier (`0` for root node).
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// Parent stream identifier (`0` = root).
    pub parent_id: StreamId = StreamId{ raw: 0 };
    /// Weight in `[1, 256]` (wire byte + 1).
    pub weight: u16 = 16;
    /// Accumulated virtual deficit for weighted fair queuing.
    pub deficit: i64 = 0;
    /// True if this node has active data ready to send.
    pub active: bool = false;
    /// True if this slot is occupied.
    pub occupied: bool = false;
}

/// RFC 7540 Section 5.3 stream dependency tree with reparenting, cycle prevention,
/// and weighted fair-queuing selection.
@[Copy, Clone, Debug]
pub struct PriorityTree {
    /// Fixed-capacity array of stream priority nodes.
    pub nodes: [128]PriorityNode;
    /// Number of occupied stream nodes.
    pub count: usize = 0;

    /// Creates an empty `PriorityTree`.
    pub static fn new(): PriorityTree {
        const empty = PriorityNode{
            stream_id: StreamId.zero(),
            parent_id: StreamId.zero(),
            weight: 16,
            deficit: 0,
            active: false,
            occupied: false,
        };
        const arr: [128]PriorityNode = [empty; 128];
        return PriorityTree{ nodes: arr, count: 0 };
    }

    /// Finds the index of `sid` in `nodes`, or `null` if not present.
    pub fn findIndex(sid: StreamId): usize? {
        let i: usize = 0;
        while (i < PRIORITY_TREE_CAP) {
            if (_.nodes[i].occupied && _.nodes[i].stream_id.eq(sid)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Checks whether `candidate_ancestor` is an ancestor of `sid` (for RFC 7540 §5.3.3 cycle handling).
    pub fn isDescendantOf(sid: StreamId, candidate_ancestor: StreamId): bool {
        let cur = sid;
        let depth: usize = 0;
        while (!cur.isZero() && depth < PRIORITY_TREE_CAP) {
            if (cur.eq(candidate_ancestor)) {
                return true;
            }
            if (idx := _.findIndex(cur)) {
                cur = _.nodes[idx].parent_id;
            } else {
                break;
            }
            depth += 1;
        }
        return false;
    }

    /// Inserts or updates a stream's priority dependency (`StreamDependency`).
    ///
    /// Implements RFC 7540 Section 5.3.3:
    /// - Rejects self-dependency (`sid == dep.dependencyId()`).
    /// - If `dep.dependencyId()` is a descendant of `sid`, reparents `dep.dependencyId()` to `sid`'s old parent first.
    /// - If `dep.isExclusive()`, reparents existing children of `dep.dependencyId()` under `sid`.
    pub fn setDependency(*_, sid: StreamId, dep: StreamDependency): bool {
        if (sid.isZero() || sid.eq(dep.dependencyId())) {
            return false;
        }
        const target_parent = dep.dependencyId();
        const w: u16 = (dep.weight() as u16) + 1;

        let slot_idx: usize = PRIORITY_TREE_CAP;
        if (existing := _.findIndex(sid)) {
            slot_idx = existing;
            const old_parent = _.nodes[slot_idx].parent_id;
            // Prevent cycle: if target_parent is a descendant of sid, move target_parent to old_parent.
            if (!target_parent.isZero() && _.isDescendantOf(target_parent, sid)) {
                if (tidx := _.findIndex(target_parent)) {
                    _.nodes[tidx].parent_id = old_parent;
                }
            }
            _.nodes[slot_idx].parent_id = target_parent;
            _.nodes[slot_idx].weight = w;
        } else {
            // Allocate new node.
            let i: usize = 0;
            while (i < PRIORITY_TREE_CAP) {
                if (!_.nodes[i].occupied) {
                    slot_idx = i;
                    break;
                }
                i += 1;
            }
            if (slot_idx >= PRIORITY_TREE_CAP) {
                return false;
            }
            _.nodes[slot_idx] = PriorityNode{
                stream_id: sid,
                parent_id: target_parent,
                weight: w,
                deficit: 0,
                active: true,
                occupied: true,
            };
            _.count += 1;
        }

        // Exclusive flag: all other children of target_parent become children of sid.
        if (dep.isExclusive()) {
            let j: usize = 0;
            while (j < PRIORITY_TREE_CAP) {
                if (_.nodes[j].occupied && j != slot_idx && _.nodes[j].parent_id.eq(target_parent)) {
                    _.nodes[j].parent_id = sid;
                }
                j += 1;
            }
        }
        return true;
    }

    /// Marks stream `sid` active or inactive for scheduling.
    pub fn setActive(*_, sid: StreamId, is_active: bool) {
        if (idx := _.findIndex(sid)) {
            _.nodes[idx].active = is_active;
        }
    }

    /// Removes stream `sid`, reparenting its children to `sid`'s parent (RFC 7540 §5.3.4).
    pub fn remove(*_, sid: StreamId) {
        if (idx := _.findIndex(sid)) {
            const parent = _.nodes[idx].parent_id;
            _.nodes[idx].occupied = false;
            _.nodes[idx].active = false;
            if (_.count > 0) {
                _.count -= 1;
            }
            let i: usize = 0;
            while (i < PRIORITY_TREE_CAP) {
                if (_.nodes[i].occupied && _.nodes[i].parent_id.eq(sid)) {
                    _.nodes[i].parent_id = parent;
                }
                i += 1;
            }
        }
    }

    /// Selects the highest-priority active stream using deficit weighted round-robin.
    pub fn nextScheduled(*_, quantum_bytes: usize): StreamId? {
        let best_idx: usize = PRIORITY_TREE_CAP;
        let best_score: i64 = -9223372036854775807;

        let i: usize = 0;
        while (i < PRIORITY_TREE_CAP) {
            if (_.nodes[i].occupied && _.nodes[i].active) {
                const score = _.nodes[i].deficit + ((_.nodes[i].weight as i64) * 64);
                if (score > best_score) {
                    best_score = score;
                    best_idx = i;
                }
            }
            i += 1;
        }

        if (best_idx >= PRIORITY_TREE_CAP) {
            return null;
        }
        _.nodes[best_idx].deficit = best_score - (quantum_bytes as i64);
        return _.nodes[best_idx].stream_id;
    }
}

/// Entry in an RFC 9218 [`ExtensibleScheduler`] bucket.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ScheduledStreamEntry {
    /// Stream identifier.
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// RFC 9218 priority parameters.
    pub priority: ExtensiblePriority = ExtensiblePriority{ urgency: 3, incremental: false };
    /// Last round-robin turn sequence number.
    pub last_turn: u64 = 0;
    /// True if occupied and ready to send.
    pub occupied: bool = false;
}

/// RFC 9218 Extensible Priority stream scheduler (8 urgency buckets `0..=7`,
/// sequential for non-incremental streams and round-robin for incremental streams).
@[Copy, Clone, Debug]
pub struct ExtensibleScheduler {
    /// Registered active streams.
    pub entries: [128]ScheduledStreamEntry;
    /// Number of active streams.
    pub count: usize = 0;
    /// Monotonic scheduling tick counter.
    pub tick: u64 = 0;

    /// Creates an empty `ExtensibleScheduler`.
    pub static fn new(): ExtensibleScheduler {
        const empty = ScheduledStreamEntry{
            stream_id: StreamId.zero(),
            priority: ExtensiblePriority.default(),
            last_turn: 0,
            occupied: false,
        };
        const arr: [128]ScheduledStreamEntry = [empty; 128];
        return ExtensibleScheduler{
            entries: arr,
            count: 0,
            tick: 0,
        };
    }

    /// Registers or updates stream `sid` with RFC 9218 `prio`.
    pub fn upsert(*_, sid: StreamId, prio: ExtensiblePriority): bool {
        let i: usize = 0;
        while (i < PRIORITY_TREE_CAP) {
            if (_.entries[i].occupied && _.entries[i].stream_id.eq(sid)) {
                _.entries[i].priority = prio;
                return true;
            }
            i += 1;
        }
        let j: usize = 0;
        while (j < PRIORITY_TREE_CAP) {
            if (!_.entries[j].occupied) {
                _.entries[j] = ScheduledStreamEntry{
                    stream_id: sid,
                    priority: prio,
                    last_turn: 0,
                    occupied: true,
                };
                _.count += 1;
                return true;
            }
            j += 1;
        }
        return false;
    }

    /// Removes stream `sid` from the scheduler.
    pub fn remove(*_, sid: StreamId) {
        let i: usize = 0;
        while (i < PRIORITY_TREE_CAP) {
            if (_.entries[i].occupied && _.entries[i].stream_id.eq(sid)) {
                _.entries[i].occupied = false;
                if (_.count > 0) {
                    _.count -= 1;
                }
                return;
            }
            i += 1;
        }
    }

    /// Selects the next stream to transmit per RFC 9218 Section 10:
    /// lowest urgency value wins; within an urgency level, non-incremental streams run
    /// sequentially by lowest stream ID, while incremental streams interleave round-robin.
    pub fn nextStream(*_): StreamId? {
        let best_idx: usize = PRIORITY_TREE_CAP;
        let best_u: u8 = 255;

        let i: usize = 0;
        while (i < PRIORITY_TREE_CAP) {
            if (_.entries[i].occupied) {
                const u = _.entries[i].priority.urgency;
                if (u < best_u) {
                    best_u = u;
                    best_idx = i;
                } else if (u == best_u && best_idx < PRIORITY_TREE_CAP) {
                    const cur = _.entries[i];
                    const best = _.entries[best_idx];
                    if (!cur.priority.incremental && best.priority.incremental) {
                        best_idx = i;
                    } else if (!cur.priority.incremental && !best.priority.incremental) {
                        if (cur.stream_id.lt(best.stream_id)) {
                            best_idx = i;
                        }
                    } else if (cur.priority.incremental && best.priority.incremental) {
                        if (cur.last_turn < best.last_turn) {
                            best_idx = i;
                        }
                    }
                }
            }
            i += 1;
        }

        if (best_idx >= PRIORITY_TREE_CAP) {
            return null;
        }
        _.tick += 1;
        _.entries[best_idx].last_turn = _.tick;
        return _.entries[best_idx].stream_id;
    }
}
