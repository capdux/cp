// Right-to-left group separator iterator (crates.io/thousands/src/helpers.rs).

import { SeparatorPolicy } from "./policies.cp";

pub struct CeilDivMod {
    pub quot: usize,
    pub rem: usize,
}

/// Computes `(ceil(n / m), ((n - 1) % m) + 1)` for `n > 0` and `m > 0`.
pub fn ceilDivMod(n: usize, m: usize): CeilDivMod {
    const round_up = n + m - 1;
    return CeilDivMod {
        quot: round_up / m,
        rem: (round_up % m) + 1,
    };
}

/// Yields a boolean for each digit (left to right) indicating whether a separator
/// should be inserted immediately after that digit.
pub struct SeparatorIterator {
    groups: []const u8,
    repeat_groups_remaining: usize,
    current_group_index: usize,
    current_group_size: usize,
    remaining_len: usize,

    pub static fn init(policy: SeparatorPolicy, count: usize): SeparatorIterator {
        const groups = policy.groups;
        let sum: usize = 0;

        for (index of 0..groups.len) {
            const g: usize = usize(groups[index]);
            sum += g;
            if (count <= sum) {
                return SeparatorIterator {
                    groups: groups,
                    repeat_groups_remaining: 0,
                    current_group_index: index,
                    current_group_size: count - (sum - g),
                    remaining_len: count,
                };
            }
        }

        if (groups.len == 0) {
            return SeparatorIterator {
                groups: groups,
                repeat_groups_remaining: 0,
                current_group_index: 0,
                current_group_size: 0,
                remaining_len: count,
            };
        }

        const repeat_group_len: usize = usize(groups[groups.len - 1]);
        if (repeat_group_len == 0) {
            return SeparatorIterator {
                groups: groups,
                repeat_groups_remaining: 0,
                current_group_index: 0,
                current_group_size: 0,
                remaining_len: count,
            };
        }

        const len_remaining = count - sum;
        const cdm = ceilDivMod(len_remaining, repeat_group_len);

        return SeparatorIterator {
            groups: groups,
            repeat_groups_remaining: cdm.quot,
            current_group_index: groups.len - 1,
            current_group_size: cdm.rem,
            remaining_len: count,
        };
    }

    /// Returns how many separators remain to be emitted.
    pub fn sepLen(): usize {
        return _.current_group_index + _.repeat_groups_remaining;
    }

    /// Returns how many digits remain in the iterator.
    pub fn len(): usize {
        return _.remaining_len;
    }

    /// Advances by one digit and returns `true` if a separator follows this digit,
    /// `false` if not, or `null` when all digits have been consumed.
    pub fn next(*_): bool? {
        if (_.remaining_len == 0) {
            return null;
        }
        _.remaining_len -= 1;

        if (_.current_group_size > 0) {
            _.current_group_size -= 1;
        }
        if (_.current_group_size > 0) {
            return false;
        }

        if (_.repeat_groups_remaining > 0) {
            _.repeat_groups_remaining -= 1;
        } else if (_.current_group_index > 0) {
            _.current_group_index -= 1;
        } else {
            return false;
        }

        _.current_group_size = usize(_.groups[_.current_group_index]);
        return true;
    }
}
