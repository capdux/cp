// Bitmask-accelerated HandlerStorage per radix-tree leaf (port of find-my-way lib/handler-storage.js)
const std = @import("std");
import {
    HostStorage,
    SemVerStore,
    GenericConstraintStore,
    StrategyKind,
} from "./strategies.cp";
import {
    ConstraintPair,
    Constrainer,
    findConstraintValue,
    constraintsEqual,
} from "./constrainer.cp";

pub const MAX_CONSTRAINED_HANDLERS: usize = 31;

pub const StorageError = error {
    TooManyConstrainedHandlers,
    DuplicateRoute,
};

pub type RouteHandlerFn = *const fn (
    ctx: (*anyopaque)?,
    handler_id: usize,
    params: []const ParamValue,
) void;

pub struct ParamValue {
    pub key: []const u8,
    pub value: []const u8,
}

pub struct OwnedConstraint {
    pub name: []u8,
    pub value: []u8,
}

pub struct RouteHandler {
    pub id: usize,
    pub handler_fn: RouteHandlerFn? = null,
    pub store: (*anyopaque)? = null,
    pub method: []u8,
    pub path: []u8,
    pub params: std.ArrayList([]u8),
    pub constraints: std.ArrayList(OwnedConstraint),
    pub meta_label: ([]u8)? = null,

    pub static fn init(
        alloc: std.mem.Allocator,
        id: usize,
        handler_fn: RouteHandlerFn?,
        store: (*anyopaque)?,
        method: []const u8,
        path: []const u8,
        param_names: []const []const u8,
        constraints: []const ConstraintPair,
        meta_label: ([]const u8)?,
    ): !*RouteHandler {
        let rh = try alloc.create(RouteHandler);
        errdefer alloc.destroy(rh);

        const m_dup = try alloc.dupe(u8, method);
        errdefer alloc.free(m_dup);
        const p_dup = try alloc.dupe(u8, path);
        errdefer alloc.free(p_dup);

        let params = std.ArrayList([]u8).empty;
        errdefer {
            for (pn of params.items) alloc.free(pn);
            params.deinit(alloc);
        }
        for (pn of param_names) {
            try params.append(alloc, try alloc.dupe(u8, pn));
        }

        let owned_c = std.ArrayList(OwnedConstraint).empty;
        errdefer {
            for (oc of owned_c.items) {
                alloc.free(oc.name);
                alloc.free(oc.value);
            }
            owned_c.deinit(alloc);
        }
        for (c of constraints) {
            const cn = try alloc.dupe(u8, c.name);
            errdefer alloc.free(cn);
            const cv = try alloc.dupe(u8, c.value);
            errdefer alloc.free(cv);
            try owned_c.append(alloc, OwnedConstraint { name: cn, value: cv });
        }

        const ml_dup: ([]u8)? = if (ml := meta_label) try alloc.dupe(u8, ml) else null;

        rh.* = RouteHandler {
            id: id,
            handler_fn: handler_fn,
            store: store,
            method: m_dup,
            path: p_dup,
            params: params,
            constraints: owned_c,
            meta_label: ml_dup,
        };
        return rh;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.method);
        alloc.free(_.path);
        for (pn of _.params.items) alloc.free(pn);
        _.params.deinit(alloc);
        for (oc of _.constraints.items) {
            alloc.free(oc.name);
            alloc.free(oc.value);
        }
        _.constraints.deinit(alloc);
        if (ml := _.meta_label) alloc.free(ml);
        alloc.destroy(_);
    }

    pub fn getConstraint(name: []const u8): ([]const u8)? {
        for (c of _.constraints.items) {
            if (std.mem.eql(u8, c.name, name)) return c.value;
        }
        return null;
    }

    pub fn matchesConstraintPairs(pairs: []const ConstraintPair): bool {
        if (_.constraints.items.len != pairs.len) return false;
        for (c of _.constraints.items) {
            const v = findConstraintValue(pairs, c.name) ?? return false;
            if (!std.mem.eql(u8, c.value, v)) return false;
        }
        return true;
    }
}

pub struct CompiledConstraintSlot {
    pub name: []u8,
    pub kind: StrategyKind,
    pub must_match_when_derived: bool,
    pub unconstrained_mask: u32,
    pub host_store: HostStorage?,
    pub version_store: SemVerStore?,
    pub generic_store: GenericConstraintStore?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.name);
        if (hs := &_.host_store) {
            if (hs.* != null) hs.*.?.deinit();
        }
        if (vs := &_.version_store) {
            if (vs.* != null) vs.*.?.deinit();
        }
        if (gs := &_.generic_store) {
            if (gs.* != null) gs.*.?.deinit();
        }
    }
}

fn handlerConstraintCountLess(_ctx: void, a: *RouteHandler, b: *RouteHandler): bool {
    return a.constraints.items.len < b.constraints.items.len;
}

/// Manages unconstrained + constrained route handlers at a single radix-tree leaf node.
/// Uses 31-bit bitmask intersection across constraint stores matching upstream `HandlerStorage`.
pub struct HandlerStorage {
    pub alloc: std.mem.Allocator,
    pub unconstrained_handler: (*RouteHandler)? = null,
    pub handlers: std.ArrayList(*RouteHandler),
    pub constraint_names: std.ArrayList([]u8),
    pub slots: std.ArrayList(CompiledConstraintSlot),

    pub static fn init(alloc: std.mem.Allocator): HandlerStorage {
        return HandlerStorage {
            alloc: alloc,
            handlers: std.ArrayList(*RouteHandler).empty,
            constraint_names: std.ArrayList([]u8).empty,
            slots: std.ArrayList(CompiledConstraintSlot).empty,
        };
    }

    pub fn deinit(*_) {
        for (h of _.handlers.items) h.deinit(_.alloc);
        _.handlers.deinit(_.alloc);
        for (cn of _.constraint_names.items) _.alloc.free(cn);
        _.constraint_names.deinit(_.alloc);
        for (i of 0.._.slots.items.len) {
            _.slots.items[i].deinit(_.alloc);
        }
        _.slots.deinit(_.alloc);
    }

    fn clearSlots(*_) {
        for (i of 0.._.slots.items.len) {
            _.slots.items[i].deinit(_.alloc);
        }
        _.slots.clearRetainingCapacity();
    }

    pub fn hasExactHandler(constraints: []const ConstraintPair): bool {
        for (h of _.handlers.items) {
            if (h.matchesConstraintPairs(constraints)) return true;
        }
        return false;
    }

    pub fn addHandler(*_, constrainer: *const Constrainer, handler: *RouteHandler): !void {
        if (_.handlers.items.len >= MAX_CONSTRAINED_HANDLERS) {
            return StorageError.TooManyConstrainedHandlers;
        }

        if (handler.constraints.items.len == 0) {
            _.unconstrained_handler = handler;
        }

        for (c of handler.constraints.items) {
            let exists = false;
            for (existing of _.constraint_names.items) {
                if (std.mem.eql(u8, existing, c.name)) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                const dup = try _.alloc.dupe(u8, c.name);
                errdefer _.alloc.free(dup);
                if (std.mem.eql(u8, c.name, "version")) {
                    try _.constraint_names.insert(_.alloc, 0, dup);
                } else {
                    try _.constraint_names.append(_.alloc, dup);
                }
            }
        }

        try _.handlers.append(_.alloc, handler);
        // Sort ascending by constraint count so the highest bit (most constrained) wins on match
        std.mem.sort(*RouteHandler, _.handlers.items, {}, handlerConstraintCountLess);
        try _.rebuildBitmaskSlots(constrainer);
    }

    pub fn rebuildBitmaskSlots(*_, constrainer: *const Constrainer): !void {
        _.clearSlots();
        const count = _.handlers.items.len;
        const all_mask: u32 = if (count >= 32) 0xFFFFFFFF else (@as(u32, 1) << @as(u5, @intCast(count))) - 1;

        for (cname of _.constraint_names.items) {
            const strat = constrainer.getStrategy(cname);
            const kind = if (s := strat) s.kind else StrategyKind.Custom;
            const must_match = if (s := strat) s.must_match_when_derived else false;

            let constrained_mask: u32 = 0;
            for (i of 0..count) {
                if (_.handlers.items[i].getConstraint(cname) != null) {
                    constrained_mask |= (@as(u32, 1) << @as(u5, @intCast(i)));
                }
            }
            const unconstrained_mask = (~constrained_mask) & all_mask;

            const name_dup = try _.alloc.dupe(u8, cname);
            errdefer _.alloc.free(name_dup);

            let slot = CompiledConstraintSlot {
                name: name_dup,
                kind: kind,
                must_match_when_derived: must_match,
                unconstrained_mask: unconstrained_mask,
                host_store: null,
                version_store: null,
                generic_store: null,
            };

            if (kind == StrategyKind.Host) {
                let hs = HostStorage.init(_.alloc);
                errdefer hs.deinit();
                for (i of 0..count) {
                    if (val := _.handlers.items[i].getConstraint(cname)) {
                        const prev = hs.getExact(val);
                        try hs.set(val, prev | (@as(u32, 1) << @as(u5, @intCast(i))));
                    }
                }
                slot.host_store = hs;
            } else if (kind == StrategyKind.Version) {
                let vs = SemVerStore.init(_.alloc);
                errdefer vs.deinit();
                for (i of 0..count) {
                    if (val := _.handlers.items[i].getConstraint(cname)) {
                        const prev = vs.get(val);
                        try vs.set(val, prev | (@as(u32, 1) << @as(u5, @intCast(i))));
                    }
                }
                slot.version_store = vs;
            } else {
                let gs = GenericConstraintStore.init(_.alloc);
                errdefer gs.deinit();
                for (i of 0..count) {
                    if (val := _.handlers.items[i].getConstraint(cname)) {
                        const prev = gs.get(val);
                        try gs.set(val, prev | (@as(u32, 1) << @as(u5, @intCast(i))));
                    }
                }
                slot.generic_store = gs;
            }

            try _.slots.append(_.alloc, slot);
        }
    }

    /// Hot-path handler lookup: returns unconstrained handler immediately when no constraints
    /// are supplied, otherwise intersects per-constraint bitmasks and picks the most constrained match.
    pub fn getMatchingHandler(*_, derived: []const ConstraintPair): (*RouteHandler)? {
        if (derived.len == 0) {
            return _.unconstrained_handler;
        }
        const count = _.handlers.items.len;
        if (count == 0) return null;

        let mask: u32 = if (count >= 32) 0xFFFFFFFF else (@as(u32, 1) << @as(u5, @intCast(count))) - 1;

        for (i of 0.._.slots.items.len) {
            let slot = &_.slots.items[i];
            if (val := findConstraintValue(derived, slot.name)) {
                let matched: u32 = 0;
                if (slot.kind == StrategyKind.Host) {
                    if (hs := &slot.host_store) {
                        if (hs.* != null) matched = hs.*.?.get(val);
                    }
                } else if (slot.kind == StrategyKind.Version) {
                    if (vs := &slot.version_store) {
                        if (vs.* != null) matched = vs.*.?.get(val);
                    }
                } else {
                    if (gs := &slot.generic_store) {
                        if (gs.* != null) matched = gs.*.?.get(val);
                    }
                }
                if (slot.must_match_when_derived) {
                    mask &= matched;
                } else {
                    mask &= (matched | slot.unconstrained_mask);
                }
            } else {
                mask &= slot.unconstrained_mask;
            }
            if (mask == 0) return null;
        }

        // Highest set bit corresponds to the most-constrained matching handler
        let best_idx: usize? = null;
        for (i of 0..count) {
            if ((mask & (@as(u32, 1) << @as(u5, @intCast(i)))) != 0) {
                best_idx = i;
            }
        }
        if (idx := best_idx) return _.handlers.items[idx];
        return null;
    }

    pub fn removeMatching(*_, constrainer: *const Constrainer, constraints: []const ConstraintPair): !bool {
        let removed = false;
        let i: usize = 0;
        while (i < _.handlers.items.len) {
            if (_.handlers.items[i].matchesConstraintPairs(constraints)) {
                const h = _.handlers.orderedRemove(i);
                if (_.unconstrained_handler == h) _.unconstrained_handler = null;
                h.deinit(_.alloc);
                removed = true;
            } else {
                i += 1;
            }
        }
        if (removed) {
            try _.rebuildBitmaskSlots(constrainer);
        }
        return removed;
    }
}
