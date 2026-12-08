// packages/wezterm-bidi/src/bidi_lookup.cp
// O(log N) binary-search lookup of Unicode BidiClass across DerivedBidiClass tables

import { BidiClass, BidiClassRange } from "./bidi_class.cp";
import { BIDI_CLASS_PART_A } from "./bidi_class_a.cp";
import { BIDI_CLASS_PART_B } from "./bidi_class_b.cp";

fn binarySearchTable(table: []const BidiClassRange, cp: u32): BidiClass? {
    let lo: usize = 0;
    let hi: usize = table.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const r = table[mid];
        if (cp < r.start) {
            hi = mid;
        } else if (cp > r.end) {
            lo = mid + 1;
        } else {
            return r.class;
        }
    }
    return null;
}

/// Returns the Unicode UAX #9 BidiClass for scalar codepoint `cp`.
/// Unassigned codepoints default to LeftToRight per UAX #9 (with RTL ranges already present in DerivedBidiClass).
pub fn bidiClassForChar(cp: u32): BidiClass {
    if (BIDI_CLASS_PART_B.len > 0 && cp >= BIDI_CLASS_PART_B[0].start) {
        if (cls := binarySearchTable(&BIDI_CLASS_PART_B, cp)) {
            return cls;
        }
    } else {
        if (cls := binarySearchTable(&BIDI_CLASS_PART_A, cp)) {
            return cls;
        }
    }
    return BidiClass.LeftToRight;
}
