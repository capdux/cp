// packages/unicode-normalization-alignments/src/recompose.cp — Canonical recomposition iterator (NFC / NFKC) with alignment tracking
const std = @import("std");
import { AlignedChar, Decompositions } from "./decompose.cp";
import { canonicalCombiningClass } from "./lookups.cp";
import { compose } from "./normalize.cp";

enum RecompositionPhase {
    Composing,
    Purging,
    Finished,
}

/// External iterator for NFC or NFKC recomposition yielding `AlignedChar` pairs.
pub struct Recompositions {
    allocator: std.mem.Allocator,
    iter: Decompositions,
    phase: RecompositionPhase,
    cursor: usize,
    buffer: std.ArrayListUnmanaged(AlignedChar),
    composee: AlignedChar?,
    last_ccc: u8?,

    pub static fn initCanonical(allocator: std.mem.Allocator, s: []const u8): Recompositions {
        return Recompositions {
            allocator: allocator,
            iter: Decompositions.initCanonical(allocator, s),
            phase: RecompositionPhase.Composing,
            cursor: 0,
            buffer: .empty,
            composee: null,
            last_ccc: null,
        };
    }

    pub static fn initCompatible(allocator: std.mem.Allocator, s: []const u8): Recompositions {
        return Recompositions {
            allocator: allocator,
            iter: Decompositions.initCompatible(allocator, s),
            phase: RecompositionPhase.Composing,
            cursor: 0,
            buffer: .empty,
            composee: null,
            last_ccc: null,
        };
    }

    pub static fn initStreamSafeCanonical(allocator: std.mem.Allocator, s: []const u8): Recompositions {
        return Recompositions {
            allocator: allocator,
            iter: Decompositions.initStreamSafeCanonical(allocator, s),
            phase: RecompositionPhase.Composing,
            cursor: 0,
            buffer: .empty,
            composee: null,
            last_ccc: null,
        };
    }

    pub fn deinit(*_) {
        _.iter.deinit();
        _.buffer.deinit(_.allocator);
    }

    /// Advances the iterator and returns the next `(ch, delta)` pair, or `null` when finished.
    pub fn next(*_): !AlignedChar? {
        while (true) {
            switch (_.phase) {
                .Composing => {
                    while (item := try _.iter.next()) {
                        const ch = item.ch;
                        const change = item.delta;
                        const ch_class = canonicalCombiningClass(ch);

                        if (_.composee == null) {
                            if (ch_class != 0) {
                                return AlignedChar { ch: ch, delta: change };
                            }
                            _.composee = AlignedChar { ch: ch, delta: change };
                            continue;
                        }
                        const k = _.composee.?;

                        if (l_class := _.last_ccc) {
                            if (l_class >= ch_class) {
                                // `ch` is blocked from `composee`
                                if (ch_class == 0) {
                                    _.composee = AlignedChar { ch: ch, delta: change };
                                    _.last_ccc = null;
                                    _.phase = RecompositionPhase.Purging;
                                    _.cursor = 0;
                                    return k;
                                }
                                try _.buffer.append(_.allocator, AlignedChar { ch: ch, delta: change });
                                _.last_ccc = ch_class;
                                continue;
                            }
                            if (r := compose(k.ch, ch)) {
                                _.composee = AlignedChar { ch: r, delta: k.delta + change - 1 };
                                continue;
                            }
                            try _.buffer.append(_.allocator, AlignedChar { ch: ch, delta: change });
                            _.last_ccc = ch_class;
                        } else {
                            if (r := compose(k.ch, ch)) {
                                _.composee = AlignedChar { ch: r, delta: k.delta + change - 1 };
                                continue;
                            }
                            if (ch_class == 0) {
                                _.composee = AlignedChar { ch: ch, delta: change };
                                return k;
                            }
                            try _.buffer.append(_.allocator, AlignedChar { ch: ch, delta: change });
                            _.last_ccc = ch_class;
                        }
                    }

                    _.phase = RecompositionPhase.Finished;
                    _.cursor = 0;
                    if (c := _.composee) {
                        _.composee = null;
                        return c;
                    }
                },
                .Purging => {
                    if (_.cursor < _.buffer.items.len) {
                        const out = _.buffer.items[_.cursor];
                        _.cursor += 1;
                        return out;
                    }
                    _.buffer.clearRetainingCapacity();
                    _.phase = RecompositionPhase.Composing;
                    _.cursor = 0;
                },
                .Finished => {
                    if (_.cursor < _.buffer.items.len) {
                        const out = _.buffer.items[_.cursor];
                        _.cursor += 1;
                        return out;
                    }
                    _.buffer.clearRetainingCapacity();
                    if (c := _.composee) {
                        _.composee = null;
                        return c;
                    }
                    return null;
                },
            }
        }
    }
}
