// R*-tree configuration parameters mirroring `rstar/src/params.rs`.

/// Insertion strategy for R-tree node splitting and reinsertion.
pub enum InsertionStrategy {
    /// Full Beckmann et al. (1990) R*-tree strategy with forced reinsertion and margin/overlap split.
    RStar,
    /// Simpler area-minimizing split without forced reinsertion.
    AreaOnly,
}

/// Configuration parameters for `RTree2` and `RTree3`, mirroring `rstar::RTreeParams`.
pub struct RTreeParams {
    /// Minimum number of entries in any non-root node (`m`, must satisfy `2 <= min_size <= max_size / 2`).
    pub min_size: usize = 3,
    /// Maximum number of entries in a node before splitting (`M`, must satisfy `max_size >= 4`).
    pub max_size: usize = 6,
    /// Number of farthest entries to remove and reinsert on first overflow at a level (`p`).
    pub reinsertion_count: usize = 2,
    /// Insertion & split strategy.
    pub strategy: InsertionStrategy = .RStar,

    /// Default R*-tree parameters (`min_size = 3, max_size = 6, reinsertion_count = 2`),
    /// matching upstream `rstar::DefaultParams`.
    pub static fn defaultParams(): RTreeParams {
        return RTreeParams {
            min_size: 3,
            max_size: 6,
            reinsertion_count: 2,
            strategy: .RStar,
        };
    }

    /// Higher-fanout parameters (`min_size = 6, max_size = 16, reinsertion_count = 5`)
    /// suited for large static/bulk-loaded spatial datasets.
    pub static fn largeNodeParams(): RTreeParams {
        return RTreeParams {
            min_size: 6,
            max_size: 16,
            reinsertion_count: 5,
            strategy: .RStar,
        };
    }

    /// Compact parameters (`min_size = 2, max_size = 4, reinsertion_count = 1`) useful for unit tests.
    pub static fn smallNodeParams(): RTreeParams {
        return RTreeParams {
            min_size: 2,
            max_size: 4,
            reinsertion_count: 1,
            strategy: .RStar,
        };
    }

    /// Validates parameter invariants (`min_size >= 2`, `max_size >= 2 * min_size`,
    /// `reinsertion_count <= max_size - min_size`).
    pub fn isValid(): bool {
        if (_.min_size < 2) return false;
        if (_.max_size < _.min_size * 2) return false;
        if (_.reinsertion_count > _.max_size - _.min_size) return false;
        return true;
    }

    /// Clamps invalid parameter fields into valid R*-tree bounds.
    pub fn sanitized(): RTreeParams {
        let min_s = if (_.min_size < 2) @as(usize, 2) else _.min_size;
        let max_s = if (_.max_size < min_s * 2) min_s * 2 else _.max_size;
        let reinsert = if (_.reinsertion_count > max_s - min_s) max_s - min_s else _.reinsertion_count;
        return RTreeParams {
            min_size: min_s,
            max_size: max_s,
            reinsertion_count: reinsert,
            strategy: _.strategy,
        };
    }
}
