// Spatial selection predicates mirroring `rstar/src/algorithm/selection_functions.rs`.

import { Point2, Point3 } from "./point.cp";
import { AABB2, AABB3 } from "./aabb.cp";

/// Selects all nodes and all leaf objects in an R*-tree.
pub struct SelectAll {
    pub fn shouldUnpackParent2(env: AABB2): bool {
        * = env;
        return true;
    }

    pub fn shouldUnpackLeaf2(comptime T: type, item: T): bool {
        * = item;
        return true;
    }

    pub fn shouldUnpackParent3(env: AABB3): bool {
        * = env;
        return true;
    }
}

/// Selects 2D objects whose envelopes are completely contained within `target`.
pub struct SelectInEnvelope2 {
    pub target: AABB2,

    pub static fn new(target: AABB2): SelectInEnvelope2 {
        return SelectInEnvelope2 { target: target };
    }

    /// Parents must intersect `target` to potentially hold contained descendants.
    pub fn shouldUnpackParent(env: AABB2): bool {
        return _.target.intersects(env);
    }

    /// Leaf objects must be completely enclosed by `target`.
    pub fn shouldUnpackLeaf(comptime T: type, item: T): bool {
        return _.target.containsEnvelope(item.envelope());
    }
}

/// Selects 2D objects whose envelopes intersect `target`.
pub struct SelectInEnvelope2Intersecting {
    pub target: AABB2,

    pub static fn new(target: AABB2): SelectInEnvelope2Intersecting {
        return SelectInEnvelope2Intersecting { target: target };
    }

    pub fn shouldUnpackParent(env: AABB2): bool {
        return _.target.intersects(env);
    }

    pub fn shouldUnpackLeaf(comptime T: type, item: T): bool {
        return _.target.intersects(item.envelope());
    }
}

/// Selects 2D objects containing the exact query point `point`.
pub struct SelectAtPoint2 {
    pub point: Point2,

    pub static fn new(point: Point2): SelectAtPoint2 {
        return SelectAtPoint2 { point: point };
    }

    pub fn shouldUnpackParent(env: AABB2): bool {
        return env.containsPoint(_.point);
    }

    pub fn shouldUnpackLeaf(comptime T: type, item: T): bool {
        return item.containsPoint(_.point);
    }
}

/// Selects 2D objects within squared Euclidean distance `max_dist2` of `center`.
pub struct SelectWithinDistance2 {
    pub center: Point2,
    pub max_dist2: f64,

    pub static fn new(center: Point2, max_dist2: f64): SelectWithinDistance2 {
        return SelectWithinDistance2 { center: center, max_dist2: max_dist2 };
    }

    pub fn shouldUnpackParent(env: AABB2): bool {
        return env.distance2(_.center) <= _.max_dist2;
    }

    pub fn shouldUnpackLeaf(comptime T: type, item: T): bool {
        return item.distance2(_.center) <= _.max_dist2;
    }
}

/// Selects 3D objects whose envelopes are completely contained within `target`.
pub struct SelectInEnvelope3 {
    pub target: AABB3,

    pub static fn new(target: AABB3): SelectInEnvelope3 {
        return SelectInEnvelope3 { target: target };
    }

    pub fn shouldUnpackParent(env: AABB3): bool {
        return _.target.intersects(env);
    }

    pub fn shouldUnpackLeaf(comptime T: type, item: T): bool {
        return _.target.containsEnvelope(item.envelope());
    }
}

/// Selects 3D objects whose envelopes intersect `target`.
pub struct SelectInEnvelope3Intersecting {
    pub target: AABB3,

    pub static fn new(target: AABB3): SelectInEnvelope3Intersecting {
        return SelectInEnvelope3Intersecting { target: target };
    }

    pub fn shouldUnpackParent(env: AABB3): bool {
        return _.target.intersects(env);
    }

    pub fn shouldUnpackLeaf(comptime T: type, item: T): bool {
        return _.target.intersects(item.envelope());
    }
}

/// Selects 3D objects within squared Euclidean distance `max_dist2` of `center`.
pub struct SelectWithinDistance3 {
    pub center: Point3,
    pub max_dist2: f64,

    pub static fn new(center: Point3, max_dist2: f64): SelectWithinDistance3 {
        return SelectWithinDistance3 { center: center, max_dist2: max_dist2 };
    }

    pub fn shouldUnpackParent(env: AABB3): bool {
        return env.distance2(_.center) <= _.max_dist2;
    }

    pub fn shouldUnpackLeaf(comptime T: type, item: T): bool {
        return item.distance2(_.center) <= _.max_dist2;
    }
}
