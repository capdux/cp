// Source: Absorbed from /data/dev/capsurf/vendor/taffy/src/tree/cache.rs | Synced: 2026-12-03
// 9-slot layout cache (final_layout_entry + 9-slot measure_entries) with KnownDimensions/AvailableSpace matching and dirty invalidation.
//
// A cache for storing the results of layout computation

import { Size, AvailableSpace, AvailableSpaceKind, f32Max, f32Min } from "./geometry.cp";

// The number of cache entries for each node in the tree
pub const CACHE_SIZE: usize = 9;

// Whether we are performing a full layout, or we merely need to size the node
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RunMode {
    // A full layout for this node and all children should be computed
    PerformLayout,
    // The layout algorithm should be executed such that an accurate container size for the node can be determined.
    // Layout steps that aren't necessary for determining the container size of the current node can be skipped.
    ComputeSize,
}

// Whether styles should be taken into account when computing size
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SizingMode {
    // Inherent size styles should be taken into account in addition to content contributions
    InherentSize,
    // Only content contributions should be taken into account
    ContentSize,
}

/// CSS collapsible vertical margin pair (tracks max positive and min negative separately).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CollapsibleMarginSet {
    // The largest positive margin
    positive: f32 = 0.0;
    // The smallest negative margin (with largest absolute value)
    negative: f32 = 0.0;

    // A default margin set with no collapsible margins
    static fn zero(): CollapsibleMarginSet {
        return CollapsibleMarginSet{ positive: 0.0, negative: 0.0 };
    }

    // Create a set from a single margin
    static fn fromMargin(margin: f32): CollapsibleMarginSet {
        if (margin >= 0.0) {
            return CollapsibleMarginSet{ positive: margin, negative: 0.0 };
        }
        return CollapsibleMarginSet{ positive: 0.0, negative: margin };
    }

    // Collapse a single margin with this set
    fn collapseWithMargin(margin: f32): CollapsibleMarginSet {
        if (margin >= 0.0) {
            return CollapsibleMarginSet{
                positive: f32Max(_.positive, margin),
                negative: _.negative,
            };
        }
        return CollapsibleMarginSet{
            positive: _.positive,
            negative: f32Min(_.negative, margin),
        };
    }

    // Collapse another margin set with this set
    fn collapseWithSet(other: CollapsibleMarginSet): CollapsibleMarginSet {
        return CollapsibleMarginSet{
            positive: f32Max(_.positive, other.positive),
            negative: f32Min(_.negative, other.negative),
        };
    }

    // Resolve the resultant margin from this set once all collapsible margins
    // have been collapsed into it
    fn resolve(): f32 {
        return _.positive + _.negative;
    }
}

// A struct containing the inputs constraints/hints for laying out a node, which are passed in by the parent
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LayoutInput {
    // Whether we only need to know the Node's size, or whether we need to perform a full layout
    run_mode: RunMode = .PerformLayout;
    // Whether a Node's style sizes should be taken into account or ignored
    sizing_mode: SizingMode = .InherentSize;
    // Known dimensions represent dimensions (width/height) which should be taken as fixed when performing layout.
    // For example, if known_dimensions.width is set to Some(WIDTH) then this means something like:
    //
    //    "What would the height of this node be, assuming the width is WIDTH"
    //
    // Layout functions will be called with both known_dimensions set for final layout. Where the meaning is:
    //
    //   "The exact size of this node is WIDTHxHEIGHT. Please lay out your children"
    known_width: f32? = null;
    known_height: f32? = null;
    // Parent size dimensions are intended to be used for percentage resolution.
    parent_width: f32? = null;
    parent_height: f32? = null;
    // Available space represents an amount of space to layout into, and is used as a soft constraint
    // for wrapping.
    //
    // In CSS terms, available space is the "available space" as defined in CSS Sizing 3.
    avail_width: AvailableSpace = AvailableSpace.maxContent();
    avail_height: AvailableSpace = AvailableSpace.maxContent();
    // Specific to CSS Block layout. Used for correctly computing margin collapsing. You probably want to set this to `Line::FALSE`.
    vertical_margins_collapsible_start: bool = false;
    vertical_margins_collapsible_end: bool = false;
}

// A struct containing the result of laying a single node, which is returned up to the parent node
//
// A baseline is the line on which text sits. Your node likely has a baseline if it is a text node, or contains
// children that may be text nodes. See <https://www.w3.org/TR/css-writing-modes-3/#intro-baselines> for details.
// If your node does not have a baseline (or you are unsure how to compute it), then simply return `Baselines::NONE`
// for the baselines field
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LayoutOutput {
    // The size of the node
    size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    // The scrollable overflow size of the node (width and height of its content).
    content_size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    // The first baseline of the node in each dimension, if any (measured from border-box left/top).
    first_baseline_x: f32? = null;
    first_baseline_y: f32? = null;
    // The last baseline of the node in each dimension, if any (measured from border-box left/top).
    last_baseline_x: f32? = null;
    last_baseline_y: f32? = null;
    // Top margin that can be collapsed with. This is used for CSS block layout and can be set to
    // `CollapsibleMarginSet::ZERO` for other layout modes that don't support margin collapsing
    top_margin: CollapsibleMarginSet = CollapsibleMarginSet{ positive: 0.0, negative: 0.0 };
    // Bottom margin that can be collapsed with. This is used for CSS block layout and can be set to
    // `CollapsibleMarginSet::ZERO` for other layout modes that don't support margin collapsing
    bottom_margin: CollapsibleMarginSet = CollapsibleMarginSet{ positive: 0.0, negative: 0.0 };
    // Whether margins can be collapsed through this node. This is used for CSS block layout and can
    // be set to `false` for other layout modes that don't support margin collapsing
    margins_can_collapse_through: bool = false;

    // Construct a `LayoutOutput` from just the container's size.
    static fn fromSize(w: f32, h: f32): LayoutOutput {
        return LayoutOutput{
            size: Size<f32>{ width: w, height: h },
            content_size: Size<f32>{ width: w, height: h },
        };
    }

    // An all-zero `LayoutOutput` for hidden nodes
    static fn zero(): LayoutOutput {
        return LayoutOutput{};
    }
}

// Space-optimised cache key that packs bits into as small a size as possible
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CacheKey {
    known_width: f32? = null;
    known_height: f32? = null;
    avail_width: AvailableSpace = AvailableSpace.maxContent();
    avail_height: AvailableSpace = AvailableSpace.maxContent();
    parent_width: f32? = null;
    parent_height: f32? = null;
    sizing_mode: SizingMode = .InherentSize;
    collapsible_start: bool = false;
    collapsible_end: bool = false;

    static fn fromInput(input: LayoutInput): CacheKey {
        return CacheKey{
            known_width: input.known_width,
            known_height: input.known_height,
            avail_width: input.avail_width,
            avail_height: input.avail_height,
            parent_width: input.parent_width,
            parent_height: input.parent_height,
            sizing_mode: input.sizing_mode,
            collapsible_start: input.vertical_margins_collapsible_start,
            collapsible_end: input.vertical_margins_collapsible_end,
        };
    }
}

fn optF32Eq(a: f32?, b: f32?): bool {
    if (va := a) {
        if (vb := b) {
            return va == vb;
        }
        return false;
    }
    return b == null;
}

fn availEq(a: AvailableSpace, b: AvailableSpace): bool {
    if (a.kind != b.kind) {
        return false;
    }
    if (a.kind == .Definite) {
        return a.value == b.value;
    }
    return true;
}

// The `CacheKey` compares known_dimensions, available_space, parent_size, sizing_mode, and collapsible margin flags.
// Measure entries only store the size, and cache hits are reconstructed with `LayoutOutput::from_outer_size`.
fn cacheKeyEq(a: CacheKey, b: CacheKey): bool {
    if (a.sizing_mode != b.sizing_mode) {
        return false;
    }
    if (a.collapsible_start != b.collapsible_start || a.collapsible_end != b.collapsible_end) {
        return false;
    }
    if (!optF32Eq(a.known_width, b.known_width)) {
        return false;
    }
    if (!optF32Eq(a.known_height, b.known_height)) {
        return false;
    }
    // When a dimension is known, its available space does not affect the effective key on that axis.
    if (a.known_width == null && !availEq(a.avail_width, b.avail_width)) {
        return false;
    }
    if (a.known_height == null && !availEq(a.avail_height, b.avail_height)) {
        return false;
    }
    if (!optF32Eq(a.parent_width, b.parent_width)) {
        return false;
    }
    if (!optF32Eq(a.parent_height, b.parent_height)) {
        return false;
    }
    return true;
}

/// 9-slot layout cache mirroring upstream Taffy's Cache (1 final_layout_entry + 9 measure_entries).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LayoutCache {
    // The cache entry for the node's final layout (RunMode::PerformLayout).
    has_final: bool = false;
    final_key: CacheKey = CacheKey{};
    final_output: LayoutOutput = LayoutOutput{};

    // The cache entries for the node's intermediate sizing computations (RunMode::ComputeSize).
    measure_valid: [9]bool = [false, false, false, false, false, false, false, false, false];
    measure_keys: [9]CacheKey = [
        CacheKey{}, CacheKey{}, CacheKey{},
        CacheKey{}, CacheKey{}, CacheKey{},
        CacheKey{}, CacheKey{}, CacheKey{},
    ];
    measure_outputs: [9]LayoutOutput = [
        LayoutOutput{}, LayoutOutput{}, LayoutOutput{},
        LayoutOutput{}, LayoutOutput{}, LayoutOutput{},
        LayoutOutput{}, LayoutOutput{}, LayoutOutput{},
    ];
    recently_used_mask: u16 = 0;
    next_measure_slot: usize = 0;
    // Tracks if all cache entries are empty
    is_empty: bool = true;

    // Create a new empty cache
    static fn init(): LayoutCache {
        return LayoutCache{};
    }

    // Clear all cache entries and reports clear operation outcome ([`ClearState`])
    fn clear(*_) {
        if (_.is_empty) {
            return;
        }
        _.has_final = false;
        let i: usize = 0;
        while (i < CACHE_SIZE) {
            _.measure_valid[i] = false;
            i += 1;
        }
        _.recently_used_mask = 0;
        _.next_measure_slot = 0;
        _.is_empty = true;
    }

    // Try to retrieve a cached result from the cache
    fn get(*_, input: LayoutInput): LayoutOutput? {
        if (_.is_empty) {
            return null;
        }
        const key = CacheKey.fromInput(input);
        if (input.run_mode == .PerformLayout) {
            if (_.has_final && cacheKeyEq(_.final_key, key)) {
                return _.final_output;
            }
            return null;
        }

        // ComputeSize: check final_layout_entry first (a full layout result also satisfies ComputeSize)
        if (_.has_final && cacheKeyEq(_.final_key, key)) {
            return _.final_output;
        }

        let i: usize = 0;
        while (i < CACHE_SIZE) {
            if (_.measure_valid[i] && cacheKeyEq(_.measure_keys[i], key)) {
                _.recently_used_mask = _.recently_used_mask | ((1 as u16) << (i as u4));
                return _.measure_outputs[i];
            }
            i += 1;
        }
        return null;
    }

    // Store a computed size in the cache
    fn store(*_, input: LayoutInput, output: LayoutOutput) {
        const key = CacheKey.fromInput(input);
        _.is_empty = false;

        if (input.run_mode == .PerformLayout) {
            _.has_final = true;
            _.final_key = key;
            _.final_output = output;
            return;
        }

        // ComputeSize: update existing slot if key already present
        let i: usize = 0;
        while (i < CACHE_SIZE) {
            if (_.measure_valid[i] && cacheKeyEq(_.measure_keys[i], key)) {
                _.measure_outputs[i] = output;
                _.recently_used_mask = _.recently_used_mask | ((1 as u16) << (i as u4));
                return;
            }
            i += 1;
        }

        // Find an empty slot first
        i = 0;
        while (i < CACHE_SIZE) {
            if (!_.measure_valid[i]) {
                _.measure_valid[i] = true;
                _.measure_keys[i] = key;
                _.measure_outputs[i] = output;
                _.recently_used_mask = _.recently_used_mask | ((1 as u16) << (i as u4));
                _.next_measure_slot = (i + 1) % CACHE_SIZE;
                return;
            }
            i += 1;
        }

        // Clock eviction across 9 slots
        let attempts: usize = 0;
        while (attempts < CACHE_SIZE * 2) {
            const slot = _.next_measure_slot;
            const bit: u16 = (1 as u16) << (slot as u4);
            if ((_.recently_used_mask & bit) == 0) {
                _.measure_valid[slot] = true;
                _.measure_keys[slot] = key;
                _.measure_outputs[slot] = output;
                _.recently_used_mask = _.recently_used_mask | bit;
                _.next_measure_slot = (slot + 1) % CACHE_SIZE;
                return;
            }
            _.recently_used_mask = _.recently_used_mask & (~bit);
            _.next_measure_slot = (slot + 1) % CACHE_SIZE;
            attempts += 1;
        }

        const fallback = _.next_measure_slot;
        _.measure_valid[fallback] = true;
        _.measure_keys[fallback] = key;
        _.measure_outputs[fallback] = output;
        _.next_measure_slot = (fallback + 1) % CACHE_SIZE;
    }
}
