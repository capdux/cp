// Port of `parse-zoneinfo/src/transitions.rs` — Calculating UTC transition
// timestamps and optimised `FixedTimespanSet` schedules from a `Table`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Table, ZoneInfo, RuleInfo, Saving } from "./table.cp";

/// An individual timespan with a fixed UTC offset, DST offset, and abbreviation.
export struct FixedTimespan {
    /// Standard offset from UTC in seconds.
    utc_offset: i64,
    /// Additional daylight-saving offset in seconds.
    dst_offset: i64,
    /// Owned abbreviation active during this timespan (e.g. `"EST"`, `"EDT"`).
    name: []u8,

    /// Returns the total offset from UTC (`utc_offset + dst_offset`).
    pub fn totalOffset() -> i64 {
        return _.utc_offset + _.dst_offset;
    }

    /// Returns whether daylight saving time is active (`dst_offset != 0`).
    pub fn isDst() -> bool {
        return _.dst_offset != 0;
    }

    pub fn clone(alloc: std.mem.Allocator) -> !FixedTimespan {
        return FixedTimespan {
            utc_offset: _.utc_offset,
            dst_offset: _.dst_offset,
            name: try unsafe { alloc.dupe(u8, _.name) },
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
    }

    pub fn eql(other: FixedTimespan) -> bool {
        return _.utc_offset == other.utc_offset
            and _.dst_offset == other.dst_offset
            and std.mem.eql(u8, _.name, other.name);
    }
}

/// A single transition instant (Unix epoch seconds) and the `FixedTimespan`
/// that takes effect starting at that instant.
export struct Transition {
    timestamp: i64,
    timespan: FixedTimespan,

    pub fn deinit(alloc: std.mem.Allocator) {
        _.timespan.deinit(alloc);
    }
}

/// Complete sorted and optimised set of fixed timespans for a single time zone.
export struct FixedTimespanSet {
    alloc: std.mem.Allocator,
    /// Initial timespan in effect prior to the first transition (or forever if `rest` is empty).
    first: FixedTimespan,
    /// Chronologically sorted transitions `(utc_timestamp, timespan)`.
    rest: std.ArrayListUnmanaged(Transition),

    pub fn deinit(*_) {
        _.first.deinit(_.alloc);
        for (i of 0.._.rest.items.len) {
            _.rest.items[i].deinit(_.alloc);
        }
        _.rest.deinit(_.alloc);
    }

    /// Returns the number of transitions after `first`.
    pub fn transitionCount() -> usize {
        return _.rest.items.len;
    }

    /// Looks up the active `FixedTimespan` at a given Unix epoch `timestamp` (UTC seconds)
    /// using binary search over `rest`.
    pub fn timespanAt(timestamp: i64) -> FixedTimespan {
        const items = _.rest.items;
        if (items.len == 0 or timestamp < items[0].timestamp) {
            return _.first;
        }
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo + 1 < hi) {
            const mid = lo + (hi - lo) / 2;
            if (items[mid].timestamp <= timestamp) {
                lo = mid;
            } else {
                hi = mid;
            }
        }
        return items[lo].timespan;
    }

    /// Returns the total UTC offset (in seconds) active at `timestamp`.
    pub fn offsetAt(timestamp: i64) -> i64 {
        return _.timespanAt(timestamp).totalOffset();
    }
}

/// Computes the complete, optimised `FixedTimespanSet` for `zone_name` in `table`.
/// Returns `null` if `zone_name` does not exist in `table` (including links).
export fn computeTimespans(
    alloc: std.mem.Allocator,
    table: *const Table,
    zone_name: []const u8,
) -> !FixedTimespanSet? {
    const zoneset = table.getZoneset(zone_name) orelse return null;
    if (zoneset.len == 0) return null;

    let builder = FixedTimespanSetBuilder.init(alloc);
    errdefer builder.deinit();

    for (i of 0..zoneset.len) {
        const zone_info = &zoneset[i];
        let dst_offset: i64 = 0;
        const use_until = (i != zoneset.len - 1);
        const utc_offset = zone_info.offset;

        let insert_start_transition = (i > 0);
        let start_zone_id: ([]u8)? = null;
        defer {
            if (sz := start_zone_id) unsafe { alloc.free(sz); }
        }
        let start_utc_offset: i64 = zone_info.offset;
        let start_dst_offset: i64 = 0;

        switch (zone_info.saving) {
            .NoSaving => {
                try builder.addFixedSaving(
                    zone_info,
                    0,
                    &dst_offset,
                    utc_offset,
                    &insert_start_transition,
                    &start_zone_id,
                );
            },
            .OneOff => |amount| {
                try builder.addFixedSaving(
                    zone_info,
                    amount,
                    &dst_offset,
                    utc_offset,
                    &insert_start_transition,
                    &start_zone_id,
                );
            },
            .Multiple => |ruleset_name| {
                const empty_rules: [0]RuleInfo = [];
                const rules = table.getRuleset(ruleset_name) orelse empty_rules[0..];
                try builder.addMultipleSaving(
                    zone_info,
                    rules,
                    &dst_offset,
                    use_until,
                    utc_offset,
                    &insert_start_transition,
                    &start_zone_id,
                    &start_utc_offset,
                    &start_dst_offset,
                );
            },
        }

        if (insert_start_transition) {
            if (sz := start_zone_id) {
                if (st := builder.start_time) {
                    const name_copy = try unsafe { alloc.dupe(u8, sz) };
                    errdefer { unsafe { alloc.free(name_copy); } }
                    try builder.rest.append(alloc, Transition {
                        timestamp: st,
                        timespan: FixedTimespan {
                            utc_offset: start_utc_offset,
                            dst_offset: start_dst_offset,
                            name: name_copy,
                        },
                    });
                }
            }
        }

        if (use_until) {
            if (et := zone_info.end_time) {
                builder.start_time = et.toTimestamp(utc_offset, dst_offset);
            }
        }
    }

    return try builder.build();
}

struct FixedTimespanSetBuilder {
    alloc: std.mem.Allocator,
    first: FixedTimespan?,
    rest: std.ArrayListUnmanaged(Transition),
    start_time: i64?,
    until_time: i64?,

    pub static fn init(alloc: std.mem.Allocator) -> FixedTimespanSetBuilder {
        return FixedTimespanSetBuilder {
            alloc: alloc,
            first: null,
            rest: std.ArrayListUnmanaged(Transition).empty,
            start_time: null,
            until_time: null,
        };
    }

    pub fn deinit(*_) {
        if (f := _.first) {
            f.deinit(_.alloc);
            _.first = null;
        }
        for (i of 0.._.rest.items.len) {
            _.rest.items[i].deinit(_.alloc);
        }
        _.rest.deinit(_.alloc);
    }

    fn addFixedSaving(
        *_,
        timespan: *const ZoneInfo,
        amount: i64,
        dst_offset: *i64,
        utc_offset: i64,
        insert_start_transition: *bool,
        start_zone_id: *(([]u8)?),
    ) -> !void {
        dst_offset.* = amount;
        const formatted = try timespan.format.format(_.alloc, utc_offset, dst_offset.*, null);
        if (old := start_zone_id.*) {
            unsafe { _.alloc.free(old); }
        }
        start_zone_id.* = formatted;

        if (insert_start_transition.*) {
            const t = _.start_time orelse 0;
            const name_copy = try unsafe { _.alloc.dupe(u8, formatted) };
            errdefer { unsafe { _.alloc.free(name_copy); } }
            try _.rest.append(_.alloc, Transition {
                timestamp: t,
                timespan: FixedTimespan {
                    utc_offset: timespan.offset,
                    dst_offset: dst_offset.*,
                    name: name_copy,
                },
            });
            insert_start_transition.* = false;
        } else {
            const name_copy = try unsafe { _.alloc.dupe(u8, formatted) };
            errdefer { unsafe { _.alloc.free(name_copy); } }
            if (old_f := _.first) {
                old_f.deinit(_.alloc);
            }
            _.first = FixedTimespan {
                utc_offset: utc_offset,
                dst_offset: dst_offset.*,
                name: name_copy,
            };
        }
    }

    fn addMultipleSaving(
        *_,
        timespan: *const ZoneInfo,
        rules: []const RuleInfo,
        dst_offset: *i64,
        use_until: bool,
        utc_offset: i64,
        insert_start_transition: *bool,
        start_zone_id: *(([]u8)?),
        start_utc_offset: *i64,
        start_dst_offset: *i64,
    ) -> !void {
        let activated = ManagedVec<*const RuleInfo>.init(_.alloc);

        let year: i64 = 1800;
        while (year < 2100) {
            if (use_until) {
                if (et := timespan.end_time) {
                    if (year > et.year()) break;
                }
            }

            activated.clearRetainingCapacity();
            for (r_idx of 0..rules.len) {
                if (rules[r_idx].appliesToYear(year)) {
                    try activated.push(&rules[r_idx]);
                }
            }

            while (activated.items.len > 0) {
                if (use_until) {
                    if (et := timespan.end_time) {
                        _.until_time = et.toTimestamp(utc_offset, dst_offset.*);
                    }
                }

                // Find rule with the earliest activation timestamp
                let best_pos: usize = 0;
                let best_time: i64 = activated.items[0].absoluteDatetime(year, utc_offset, dst_offset.*);
                for (j of 1..activated.items.len) {
                    const cand_time = activated.items[j].absoluteDatetime(year, utc_offset, dst_offset.*);
                    if (cand_time < best_time) {
                        best_time = cand_time;
                        best_pos = j;
                    }
                }

                const earliest_rule = activated.orderedRemove(best_pos);

                if (use_until) {
                    if (ut := _.until_time) {
                        if (best_time >= ut) break;
                    }
                }

                dst_offset.* = earliest_rule.time_to_add;

                if (insert_start_transition.*) {
                    if (st := _.start_time) {
                        if (best_time == st) {
                            insert_start_transition.* = false;
                        }
                    }
                }

                if (insert_start_transition.*) {
                    if (st := _.start_time) {
                        if (best_time < st) {
                            start_utc_offset.* = timespan.offset;
                            start_dst_offset.* = dst_offset.*;
                            const fmt_str = try timespan.format.format(
                                _.alloc,
                                utc_offset,
                                dst_offset.*,
                                earliest_rule.lettersSlice(),
                            );
                            if (old := start_zone_id.*) unsafe { _.alloc.free(old); }
                            start_zone_id.* = fmt_str;
                            continue;
                        }
                    }

                    if (start_zone_id.* == null and (start_utc_offset.* + start_dst_offset.*) == (timespan.offset + dst_offset.*)) {
                        start_zone_id.* = try timespan.format.format(
                            _.alloc,
                            utc_offset,
                            dst_offset.*,
                            earliest_rule.lettersSlice(),
                        );
                    }
                }

                const t_name = try timespan.format.format(
                    _.alloc,
                    timespan.offset,
                    earliest_rule.time_to_add,
                    earliest_rule.lettersSlice(),
                );
                errdefer { unsafe { _.alloc.free(t_name); } }

                try _.rest.append(_.alloc, Transition {
                    timestamp: best_time,
                    timespan: FixedTimespan {
                        utc_offset: timespan.offset,
                        dst_offset: earliest_rule.time_to_add,
                        name: t_name,
                    },
                });
            }

            year += 1;
        }
    }

    fn build(*_) -> !FixedTimespanSet {
        sortTransitionsByTimestamp(_.rest.items);

        let first_val: FixedTimespan = undefined;
        if (f := _.first) {
            first_val = f;
            _.first = null;
        } else {
            let found = false;
            for (i of 0.._.rest.items.len) {
                if (_.rest.items[i].timespan.dst_offset == 0) {
                    first_val = try _.rest.items[i].timespan.clone(_.alloc);
                    found = true;
                    break;
                }
            }
            if (!found) {
                if (_.rest.items.len > 0) {
                    first_val = try _.rest.items[0].timespan.clone(_.alloc);
                } else {
                    first_val = FixedTimespan {
                        utc_offset: 0,
                        dst_offset: 0,
                        name: try unsafe { _.alloc.dupe(u8, "UTC") },
                    };
                }
            }
        }

        let result = FixedTimespanSet {
            alloc: _.alloc,
            first: first_val,
            rest: _.rest,
        };
        _.rest = std.ArrayListUnmanaged(Transition).empty;
        optimise(&result);
        return result;
    }
}

/// Removes redundant or superseded transitions in-place (mirrors upstream `optimise`).
export fn optimise(transitions: *FixedTimespanSet) {
    const alloc = transitions.alloc;
    let items = transitions.rest.items;
    let from_i: usize = 0;
    let to_i: usize = 0;

    while (from_i < items.len) {
        if (to_i > 1) {
            const from_ts = items[from_i].timestamp;
            const to_ts = items[to_i - 1].timestamp;
            if (from_ts + items[to_i - 1].timespan.totalOffset() <= to_ts + items[to_i - 2].timespan.totalOffset()) {
                items[to_i - 1].timespan.deinit(alloc);
                items[to_i - 1].timespan = items[from_i].timespan;
                from_i += 1;
                continue;
            }
        }

        if (to_i == 0 or !items[to_i - 1].timespan.eql(items[from_i].timespan)) {
            if (to_i != from_i) {
                items[to_i] = items[from_i];
            }
            to_i += 1;
        } else {
            items[from_i].deinit(alloc);
        }
        from_i += 1;
    }

    transitions.rest.items.len = to_i;

    if (transitions.rest.items.len > 0 and transitions.first.eql(transitions.rest.items[0].timespan)) {
        let removed = transitions.rest.orderedRemove(0);
        removed.deinit(alloc);
    }
}

fn sortTransitionsByTimestamp(slice: []Transition) {
    if (slice.len < 2) return;
    // Merge/shell sort (stable-friendly insertion/shell hybrid for O(n log n) on 300-year spans)
    let gap: usize = slice.len / 2;
    while (gap > 0) {
        let i: usize = gap;
        while (i < slice.len) {
            const key = slice[i];
            let j = i;
            while (j >= gap and key.timestamp < slice[j - gap].timestamp) {
                slice[j] = slice[j - gap];
                j -= gap;
            }
            slice[j] = key;
            i += 1;
        }
        gap /= 2;
    }
}
