// packages/actix-router/src/router.cp — ResourceId, Router<T, U>, and RouterBuilder<T, U>
// Ported 1:1 from actix-router 0.5.6 `src/router.rs`

import { Path } from "./path.cp";
import { ResourceDef } from "./resource.cp";

/// Maximum number of routes stored inline in a `Router` / `RouterBuilder`.
pub const MAX_ROUTES: usize = 32;

/// Numeric identifier of a matched route resource (`ResourceDef.id()`).
pub struct ResourceId {
    /// Underlying `u16` resource identifier.
    pub id: u16,

    /// Construct a `ResourceId`.
    pub static fn new(id_val: u16): ResourceId {
        return ResourceId { id: id_val };
    }

    /// Structural equality.
    pub fn eq(other: ResourceId): bool {
        return _.id == other.id;
    }
}

/// A single registered route entry pairing a `ResourceDef`, route value, and context data.
pub struct RouteEntry<T, U> {
    /// Resource path matcher definition.
    pub rdef: ResourceDef,
    /// Route handler / value.
    pub value: T,
    /// Optional context data passed to predicate checks in `recognizeFn`.
    pub context: U,
}

/// Result returned by `Router.recognize` and `Router.recognizeFn`.
pub struct RouteMatch<T> {
    /// Matched route value.
    pub value: T,
    /// Resource ID of the matched `ResourceDef`.
    pub resource_id: ResourceId,
    /// Index of the matched route in the router's ordered list.
    pub route_index: usize,
}

/// Ordered resource router matching a `Path` against registered `ResourceDef` routes.
///
/// Each route stores:
/// 1. A `ResourceDef` pattern matcher
/// 2. A route value of type `T`
/// 3. Optional context data of type `U` passed to predicate functions in `recognizeFn`
pub struct Router<T, U> {
    /// Ordered list of registered routes.
    routes: [MAX_ROUTES]RouteEntry<T, U>,
    /// Active number of routes.
    count: usize,

    /// Construct a new empty `RouterBuilder<T, U>`.
    pub static fn build(): RouterBuilder<T, U> {
        return RouterBuilder<T, U>.new();
    }

    /// Returns the number of registered routes.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns `true` if the router has no registered routes.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Find the first route matching `path`, capturing dynamic segments into `path`.
    pub fn recognize(path: *Path): RouteMatch<T>? {
        let i: usize = 0;
        while (i < _.count) {
            if (_.routes[i].rdef.captureMatchInfo(path)) {
                return RouteMatch<T> {
                    value: _.routes[i].value,
                    resource_id: ResourceId.new(_.routes[i].rdef.id()),
                    route_index: i,
                };
            }
            i += 1;
        }
        return null;
    }

    /// Find the first route matching `path` that also satisfies `check_fn(path, ctx)`.
    pub fn recognizeFn(path: *Path, check_fn: fn(Path, U): bool): RouteMatch<T>? {
        let i: usize = 0;
        while (i < _.count) {
            const ctx = _.routes[i].context;
            let probe = path.*;
            if (_.routes[i].rdef.captureMatchInfo(*probe)) {
                if (check_fn(path.*, ctx)) {
                    path.* = probe;
                    return RouteMatch<T> {
                        value: _.routes[i].value,
                        resource_id: ResourceId.new(_.routes[i].rdef.id()),
                        route_index: i,
                    };
                }
            }
            i += 1;
        }
        return null;
    }
}

/// Builder for an ordered `Router<T, U>`.
pub struct RouterBuilder<T, U> {
    routes: [MAX_ROUTES]RouteEntry<T, U>,
    count: usize,

    /// Create an empty `RouterBuilder`.
    pub static fn new(): RouterBuilder<T, U> {
        let rb: RouterBuilder<T, U> = undefined;
        rb.count = 0;
        return rb;
    }

    /// Push a route with explicit `ResourceDef`, value `val`, and context `ctx`.
    ///
    /// Returns the index of the newly added route, or `null` if capacity (`MAX_ROUTES`) is reached.
    pub fn push(*_, rdef: ResourceDef, val: T, ctx: U): usize? {
        if (_.count >= MAX_ROUTES) return null;
        const idx = _.count;
        _.routes[idx] = RouteEntry<T, U> {
            rdef: rdef,
            value: val,
            context: ctx,
        };
        _.count += 1;
        return idx;
    }

    /// Register an exact-match route for `pat` with value `val` and context `ctx`.
    pub fn path(*_, pat: []const u8, val: T, ctx: U): usize? {
        return _.push(ResourceDef.new(pat), val, ctx);
    }

    /// Register a prefix-match route for `pfx` with value `val` and context `ctx`.
    pub fn prefix(*_, pfx: []const u8, val: T, ctx: U): usize? {
        return _.push(ResourceDef.prefix(pfx), val, ctx);
    }

    /// Set the numeric resource ID on the route at `idx`.
    pub fn setRouteId(*_, idx: usize, id_val: u16) {
        if (idx < _.count) {
            _.routes[idx].rdef.setId(id_val);
        }
    }

    /// Set the resource name on the route at `idx`.
    pub fn setRouteName(*_, idx: usize, name_val: []const u8) {
        if (idx < _.count) {
            _.routes[idx].rdef.setName(name_val);
        }
    }

    /// Finalize configuration and construct the `Router<T, U>`.
    pub fn finish(): Router<T, U> {
        return Router<T, U> {
            routes: _.routes,
            count: _.count,
        };
    }
}
