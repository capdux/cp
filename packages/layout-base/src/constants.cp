// packages/layout-base/src/constants.cp
// LayoutConstants, FDLayoutConstants, Integer limits, and LayoutError definitions
// Faithful port of layout-base@2.0.1 LayoutConstants.js, FDLayoutConstants.js, Integer.js

const std = @import("std");

pub const LayoutError = error{
    OutOfMemory,
    AssertFailed,
    InvalidNode,
    InvalidEdge,
    InvalidGraph,
    InvalidIndex,
    NodeAlreadyInGraph,
    NodeNotInGraph,
    EdgeAlreadyInList,
    EdgeNotInList,
    GraphAlreadyInManager,
    GraphNotInManager,
    AlreadyHasParent,
    AlreadyHasChild,
    ParentNodeIsNull,
    GraphHasNoManager,
    InvalidOwnerGraph,
    NotInterGraphEdge,
    NodeNotIncidentWithEdge,
    IncorrectIncidency,
    InvalidMatrixDimensions,
    SingularOrEmptyMatrix,
    EmptyList,
};

/// Integer bounds matching Java / layout-base util/Integer.js
pub struct Integer {
    pub const MAX_VALUE: i32 = 2147483647;
    pub const MIN_VALUE: i32 = -2147483648;
    pub const MAX_VALUE_F64: f64 = 2147483647.0;
    pub const MIN_VALUE_F64: f64 = -2147483648.0;

    pub static fn clampToI32(val: f64): i32 {
        if (val >= MAX_VALUE_F64) return MAX_VALUE;
        if (val <= MIN_VALUE_F64) return MIN_VALUE;
        return @intFromFloat(val);
    }

    pub static fn maxI32(a: i32, b: i32): i32 {
        return if (a > b) a else b;
    }

    pub static fn minI32(a: i32, b: i32): i32 {
        return if (a < b) a else b;
    }
}

/// Layout Quality levels: 0: draft, 1: default, 2: proof
pub enum LayoutQuality {
    Draft = 0,
    Default = 1,
    Proof = 2,
}

/// General layout constants matching src/LayoutConstants.js
pub struct LayoutConstants {
    /// Layout Quality: 0:draft, 1:default, 2:proof
    pub const QUALITY: i32 = 1;

    /// Default parameters
    pub const DEFAULT_CREATE_BENDS_AS_NEEDED: bool = false;
    pub const DEFAULT_INCREMENTAL: bool = false;
    pub const DEFAULT_ANIMATION_ON_LAYOUT: bool = true;
    pub const DEFAULT_ANIMATION_DURING_LAYOUT: bool = false;
    pub const DEFAULT_ANIMATION_PERIOD: usize = 50;
    pub const DEFAULT_UNIFORM_LEAF_NODE_SIZES: bool = false;

    /// Margins of a graph to be applied on bounding rectangle of its contents.
    /// Assumes margins on all four sides to be uniform.
    pub const DEFAULT_GRAPH_MARGIN: f64 = 15.0;

    /// Whether to consider labels in node dimensions or not
    pub const NODE_DIMENSIONS_INCLUDE_LABELS: bool = false;

    /// Default dimension of a non-compound node.
    pub const SIMPLE_NODE_SIZE: f64 = 40.0;

    /// Half default dimension of a non-compound node.
    pub const SIMPLE_NODE_HALF_SIZE: f64 = 20.0;

    /// Empty compound node size. When a compound node is empty, its both
    /// dimensions should be of this value.
    pub const EMPTY_COMPOUND_NODE_SIZE: f64 = 40.0;

    /// Minimum length that an edge should take during layout
    pub const MIN_EDGE_LENGTH: f64 = 1.0;

    /// World boundaries that layout operates on
    pub const WORLD_BOUNDARY: f64 = 1000000.0;

    /// World boundaries that random positioning can be performed with
    pub const INITIAL_WORLD_BOUNDARY: f64 = 1000.0;

    /// Coordinates of the world center
    pub const WORLD_CENTER_X: f64 = 1200.0;
    pub const WORLD_CENTER_Y: f64 = 900.0;
}

/// Force-directed layout constants matching src/fd/FDLayoutConstants.js
/// Inherits all LayoutConstants values plus force-directed specific parameters.
pub struct FDLayoutConstants {
    // Inherited LayoutConstants
    pub const QUALITY: i32 = LayoutConstants.QUALITY;
    pub const DEFAULT_CREATE_BENDS_AS_NEEDED: bool = LayoutConstants.DEFAULT_CREATE_BENDS_AS_NEEDED;
    pub const DEFAULT_INCREMENTAL: bool = LayoutConstants.DEFAULT_INCREMENTAL;
    pub const DEFAULT_ANIMATION_ON_LAYOUT: bool = LayoutConstants.DEFAULT_ANIMATION_ON_LAYOUT;
    pub const DEFAULT_ANIMATION_DURING_LAYOUT: bool = LayoutConstants.DEFAULT_ANIMATION_DURING_LAYOUT;
    pub const DEFAULT_ANIMATION_PERIOD: usize = LayoutConstants.DEFAULT_ANIMATION_PERIOD;
    pub const DEFAULT_UNIFORM_LEAF_NODE_SIZES: bool = LayoutConstants.DEFAULT_UNIFORM_LEAF_NODE_SIZES;
    pub const DEFAULT_GRAPH_MARGIN: f64 = LayoutConstants.DEFAULT_GRAPH_MARGIN;
    pub const NODE_DIMENSIONS_INCLUDE_LABELS: bool = LayoutConstants.NODE_DIMENSIONS_INCLUDE_LABELS;
    pub const SIMPLE_NODE_SIZE: f64 = LayoutConstants.SIMPLE_NODE_SIZE;
    pub const SIMPLE_NODE_HALF_SIZE: f64 = LayoutConstants.SIMPLE_NODE_HALF_SIZE;
    pub const EMPTY_COMPOUND_NODE_SIZE: f64 = LayoutConstants.EMPTY_COMPOUND_NODE_SIZE;
    pub const WORLD_BOUNDARY: f64 = LayoutConstants.WORLD_BOUNDARY;
    pub const INITIAL_WORLD_BOUNDARY: f64 = LayoutConstants.INITIAL_WORLD_BOUNDARY;
    pub const WORLD_CENTER_X: f64 = LayoutConstants.WORLD_CENTER_X;
    pub const WORLD_CENTER_Y: f64 = LayoutConstants.WORLD_CENTER_Y;

    // Force-directed specific constants
    pub const MAX_ITERATIONS: usize = 2500;
    pub const DEFAULT_EDGE_LENGTH: f64 = 50.0;
    pub const DEFAULT_SPRING_STRENGTH: f64 = 0.45;
    pub const DEFAULT_REPULSION_STRENGTH: f64 = 4500.0;
    pub const DEFAULT_GRAVITY_STRENGTH: f64 = 0.4;
    pub const DEFAULT_COMPOUND_GRAVITY_STRENGTH: f64 = 1.0;
    pub const DEFAULT_GRAVITY_RANGE_FACTOR: f64 = 3.8;
    pub const DEFAULT_COMPOUND_GRAVITY_RANGE_FACTOR: f64 = 1.5;
    pub const DEFAULT_USE_SMART_IDEAL_EDGE_LENGTH_CALCULATION: bool = true;
    pub const DEFAULT_USE_SMART_REPULSION_RANGE_CALCULATION: bool = true;
    pub const DEFAULT_COOLING_FACTOR_INCREMENTAL: f64 = 0.3;
    pub const COOLING_ADAPTATION_FACTOR: f64 = 0.33;
    pub const ADAPTATION_LOWER_NODE_LIMIT: usize = 1000;
    pub const ADAPTATION_UPPER_NODE_LIMIT: usize = 5000;
    pub const MAX_NODE_DISPLACEMENT_INCREMENTAL: f64 = 100.0;
    pub const MAX_NODE_DISPLACEMENT: f64 = 300.0;
    pub const MIN_REPULSION_DIST: f64 = 5.0;
    pub const CONVERGENCE_CHECK_PERIOD: usize = 100;
    pub const PER_LEVEL_IDEAL_EDGE_LENGTH_FACTOR: f64 = 0.1;
    pub const MIN_EDGE_LENGTH: f64 = 1.0;
    pub const GRID_CALCULATION_CHECK_PERIOD: usize = 10;
}

/// Mutable runtime configuration for Layout instances (mirrors dynamic JS property overrides)
pub struct LayoutOptions {
    pub quality: i32 = LayoutConstants.QUALITY,
    pub create_bends_as_needed: bool = LayoutConstants.DEFAULT_CREATE_BENDS_AS_NEEDED,
    pub incremental: bool = LayoutConstants.DEFAULT_INCREMENTAL,
    pub animation_on_layout: bool = LayoutConstants.DEFAULT_ANIMATION_ON_LAYOUT,
    pub animation_during_layout: bool = LayoutConstants.DEFAULT_ANIMATION_DURING_LAYOUT,
    pub animation_period: usize = LayoutConstants.DEFAULT_ANIMATION_PERIOD,
    pub uniform_leaf_node_sizes: bool = LayoutConstants.DEFAULT_UNIFORM_LEAF_NODE_SIZES,
    pub node_dimensions_include_labels: bool = LayoutConstants.NODE_DIMENSIONS_INCLUDE_LABELS,
    pub default_graph_margin: f64 = LayoutConstants.DEFAULT_GRAPH_MARGIN,
    pub animate_during: bool = false,

    pub static fn defaults(): LayoutOptions {
        return LayoutOptions{};
    }
}

/// Mutable runtime configuration for FDLayout instances
pub struct FDLayoutOptions {
    pub base: LayoutOptions = LayoutOptions{},
    pub max_iterations: usize = FDLayoutConstants.MAX_ITERATIONS,
    pub ideal_edge_length: f64 = FDLayoutConstants.DEFAULT_EDGE_LENGTH,
    pub spring_strength: f64 = FDLayoutConstants.DEFAULT_SPRING_STRENGTH,
    pub repulsion_strength: f64 = FDLayoutConstants.DEFAULT_REPULSION_STRENGTH,
    pub gravity_strength: f64 = FDLayoutConstants.DEFAULT_GRAVITY_STRENGTH,
    pub compound_gravity_strength: f64 = FDLayoutConstants.DEFAULT_COMPOUND_GRAVITY_STRENGTH,
    pub gravity_range_factor: f64 = FDLayoutConstants.DEFAULT_GRAVITY_RANGE_FACTOR,
    pub compound_gravity_range_factor: f64 = FDLayoutConstants.DEFAULT_COMPOUND_GRAVITY_RANGE_FACTOR,
    pub use_smart_ideal_edge_length: bool = FDLayoutConstants.DEFAULT_USE_SMART_IDEAL_EDGE_LENGTH_CALCULATION,
    pub use_fr_grid_variant: bool = FDLayoutConstants.DEFAULT_USE_SMART_REPULSION_RANGE_CALCULATION,
    pub cooling_factor_incremental: f64 = FDLayoutConstants.DEFAULT_COOLING_FACTOR_INCREMENTAL,

    pub static fn defaults(): FDLayoutOptions {
        return FDLayoutOptions{};
    }
}
