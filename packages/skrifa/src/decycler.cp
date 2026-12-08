// Support for cycle detection in DFS graph traversals.
//
// Ported from `skrifa::decycler` (crates.io/skrifa@0.50.0).
// Based on `hb_decycler_t` in HarfBuzz, extending Floyd's tortoise-and-hare
// algorithm to bounded-depth DFS traversals.

const std = @import("std");

// ============================================================================
// DecyclerError
// ============================================================================

/// Error returned when a DFS traversal hits a cycle or exceeds max depth.
pub const DecyclerError = error{
    DepthLimitExceeded,
    CycleDetected,
};

// ============================================================================
// Decycler<T, D>
// ============================================================================

/// Cycle detector for DFS traversal of a graph with unique node IDs of type `T`
/// and a compile-time maximum traversal depth `D`.
pub fn Decycler(comptime T: type, comptime D: usize): type {
    return struct {
        const Self = @This();

        nodeIds: [D]T,
        depth: usize,

        /// Creates a new empty `Decycler`.
        pub static fn new(): Self {
            return Self {
                .nodeIds = std.mem.zeroes([D]T),
                .depth = 0,
            };
        }

        /// Returns the current traversal depth.
        pub fn currentDepth(): usize {
            return _.depth;
        }

        /// Returns the maximum allowed traversal depth.
        pub fn maxDepth(): usize {
            return D;
        }

        /// Returns true if the decycler stack is empty.
        pub fn isEmpty(): bool {
            return _.depth == 0;
        }

        /// Enters a new graph node with `nodeId`.
        ///
        /// Returns `DecyclerError.CycleDetected` if Floyd's tortoise-and-hare
        /// check detects a cycle (`nodeIds[depth / 2] == nodeId`), or
        /// `DecyclerError.DepthLimitExceeded` if `depth >= D`.
        ///
        /// Callers MUST pair every successful `enter` with a matching `exit`
        /// (e.g. via `defer decycler.exit();`).
        pub fn enter(*_, nodeId: T): void! {
            if (_.depth >= D) {
                return DecyclerError.DepthLimitExceeded;
            }
            if (_.depth == 0 or !std.meta.eql(_.nodeIds[_.depth / 2], nodeId)) {
                _.nodeIds[_.depth] = nodeId;
                _.depth += 1;
                return;
            }
            return DecyclerError.CycleDetected;
        }

        /// Exits the current graph node, decreasing traversal depth by 1.
        pub fn exit(*_) {
            if (_.depth > 0) {
                _.depth -= 1;
            }
        }

        /// Resets the decycler to depth 0.
        pub fn reset(*_) {
            _.depth = 0;
        }

        /// Exact ancestor scan (O(depth)) for callers that require immediate
        /// detection of any repeated ancestor rather than amortized Floyd check.
        pub fn enterExact(*_, nodeId: T): void! {
            if (_.depth >= D) {
                return DecyclerError.DepthLimitExceeded;
            }
            let i: usize = 0;
            while (i < _.depth) : (i += 1) {
                if (std.meta.eql(_.nodeIds[i], nodeId)) {
                    return DecyclerError.CycleDetected;
                }
            }
            _.nodeIds[_.depth] = nodeId;
            _.depth += 1;
        }

        /// Returns true if `nodeId` is currently on the active traversal stack.
        pub fn contains(nodeId: T): bool {
            let i: usize = 0;
            while (i < _.depth) : (i += 1) {
                if (std.meta.eql(_.nodeIds[i], nodeId)) {
                    return true;
                }
            }
            return false;
        }
    };
}

/// Default decycler for `usize` node IDs with depth limit 64 (used by COLR/VARC).
pub const DefaultDecycler = Decycler(usize, 64);

/// Decycler for `u32` glyph IDs with depth limit 64.
pub const GlyphDecycler = Decycler(u32, 64);
