// Constraint manager (port of find-my-way lib/constrainer.js)
const std = @import("std");
import {
    ConstraintStrategy,
    StrategyKind,
    StrategyError,
    defaultHostStrategy,
    defaultVersionStrategy,
    defaultHttpMethodStrategy,
} from "./strategies.cp";

pub struct ConstraintPair {
    pub name: []const u8,
    pub value: []const u8,
}

pub struct Constrainer {
    pub alloc: std.mem.Allocator,
    pub strategies: std.StringHashMap(ConstraintStrategy),
    pub strategy_names_owned: std.ArrayList([]u8),
    pub used_strategies: std.StringHashMap(bool),
    pub has_used_constraints: bool = false,

    pub static fn init(alloc: std.mem.Allocator): !Constrainer {
        let c = Constrainer {
            alloc: alloc,
            strategies: std.StringHashMap(ConstraintStrategy).init(alloc),
            strategy_names_owned: std.ArrayList([]u8).empty,
            used_strategies: std.StringHashMap(bool).init(alloc),
        };
        errdefer c.deinit();
        try c.addStrategy(defaultVersionStrategy());
        try c.addStrategy(defaultHostStrategy());
        try c.addStrategy(defaultHttpMethodStrategy());
        return c;
    }

    pub fn deinit(*_) {
        _.strategies.deinit();
        for (s of _.strategy_names_owned.items) unsafe { _.alloc.free(s); }
        _.strategy_names_owned.deinit(_.alloc);
        let it = _.used_strategies.keyIterator();
        while (k := it.next()) unsafe { _.alloc.free(k.*); }
        _.used_strategies.deinit();
    }

    pub fn addStrategy(*_, strategy: ConstraintStrategy): !void {
        if (strategy.name.len == 0) return StrategyError.InvalidConstraintValue;
        const name_dup = try unsafe { _.alloc.dupe(u8, strategy.name) };
        errdefer { unsafe { _.alloc.free(name_dup); } }
        try _.strategy_names_owned.append(_.alloc, name_dup);
        const copy = ConstraintStrategy {
            name: name_dup,
            kind: strategy.kind,
            must_match_when_derived: strategy.must_match_when_derived,
            validate_fn: strategy.validate_fn,
        };
        try _.strategies.put(name_dup, copy);
    }

    pub fn hasStrategy(name: []const u8): bool {
        return _.strategies.contains(name);
    }

    pub fn getStrategy(name: []const u8): ConstraintStrategy? {
        return _.strategies.get(name);
    }

    pub fn validateConstraints(constraints: []const ConstraintPair): StrategyError!void {
        for (pair of constraints) {
            const strat = _.strategies.get(pair.name) ?? return StrategyError.UnknownStrategy;
            if (vf := strat.validate_fn) {
                if (!vf(pair.value)) return StrategyError.InvalidConstraintValue;
            }
        }
    }

    pub fn noteUsage(*_, constraints: []const ConstraintPair): !void {
        for (pair of constraints) {
            if (!_.used_strategies.contains(pair.name)) {
                const dup = try unsafe { _.alloc.dupe(u8, pair.name) };
                errdefer { unsafe { _.alloc.free(dup); } }
                try _.used_strategies.put(dup, true);
            }
            _.has_used_constraints = true;
        }
    }

    pub fn hasConstraintUsage(name: []const u8): bool {
        return _.used_strategies.contains(name);
    }

    pub fn hasAnyConstraints(): bool {
        return _.has_used_constraints;
    }

    pub fn resetUsage(*_) {
        let it = _.used_strategies.keyIterator();
        while (k := it.next()) unsafe { _.alloc.free(k.*); }
        _.used_strategies.clearRetainingCapacity();
        _.has_used_constraints = false;
    }
}

/// Looks up a constraint value by name inside a slice of `ConstraintPair`.
pub fn findConstraintValue(constraints: []const ConstraintPair, name: []const u8): ([]const u8)? {
    for (c of constraints) {
        if (std.mem.eql(u8, c.name, name)) return c.value;
    }
    return null;
}

/// Checks if two constraint lists contain identical `(name, value)` pairs regardless of order.
pub fn constraintsEqual(a: []const ConstraintPair, b: []const ConstraintPair): bool {
    if (a.len != b.len) return false;
    for (ca of a) {
        const vb = findConstraintValue(b, ca.name) ?? return false;
        if (!std.mem.eql(u8, ca.value, vb)) return false;
    }
    return true;
}
