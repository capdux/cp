// A double-ended iterator over entity references.
// Ported 1:1 from `cranelift-entity@0.138.1/src/keys.rs`.

import { SizeHint } from "./entity_ref.cp";

/// Iterate over all keys `0..len` in order (front-to-back or back-to-front).
///
/// Mirrors Rust `cranelift_entity::Keys<K>`.
pub fn Keys(comptime K: type): type {
    return struct {
        const Self = @This();

        pos: usize,
        rev_pos: usize,

        /// Create a `Keys` iterator that visits `count` entities starting from 0.
        pub static fn withLen(count: usize): Self {
            return Self {
                pos: 0,
                rev_pos: count,
            };
        }

        /// Advance from the front and return the next key, or `null` if exhausted.
        pub fn next(*_): K? {
            if (_.pos < _.rev_pos) {
                const k = K.new(_.pos);
                _.pos += 1;
                return k;
            }
            return null;
        }

        /// Advance from the back and return the previous key, or `null` if exhausted.
        pub fn nextBack(*_): K? {
            if (_.rev_pos > _.pos) {
                const k = K.new(_.rev_pos - 1);
                _.rev_pos -= 1;
                return k;
            }
            return null;
        }

        /// Return the exact number of remaining keys.
        pub fn len(): usize {
            return _.rev_pos - _.pos;
        }

        /// Return `true` if no keys remain.
        pub fn isEmpty(): bool {
            return _.pos >= _.rev_pos;
        }

        /// Return the exact size hint `(remaining, Some(remaining))`.
        pub fn sizeHint(): SizeHint {
            const size = _.rev_pos - _.pos;
            return SizeHint.exact(size);
        }
    };
}
