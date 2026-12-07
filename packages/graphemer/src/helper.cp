// UAX #29 3.1.1 Extended Grapheme Cluster Boundary Rules
// Mirror of npm/graphemer@1.4.0 lib/GraphemerHelper.js

import { decode_utf8_at, Utf8Char } from "unicode-segmentation";
import { ClusterBreak, BreakType, EXTENDED_PICTOGRAPHIC } from "./boundaries.cp";

pub struct GraphemerHelper {
    /// Returns true if UTF-16 code units at `pos` and `pos + 1` form a surrogate pair.
    pub static fn isSurrogate(units: []const u16, pos: usize): bool {
        if (pos + 1 >= units.len) return false;
        return 0xd800 <= units[pos] && units[pos] <= 0xdbff &&
            0xdc00 <= units[pos + 1] && units[pos + 1] <= 0xdfff;
    }

    /// Decode a Unicode code point from a UTF-16 code unit slice at `idx`,
    /// handling surrogate pairs identically to `String.prototype.codePointAt`.
    pub static fn codePointAtUtf16(units: []const u16, idx: usize): u32 {
        if (idx >= units.len) return 0;
        const code: u32 = units[idx] as u32;
        if (0xd800 <= code && code <= 0xdbff && idx + 1 < units.len) {
            const hi = code;
            const low: u32 = units[idx + 1] as u32;
            if (0xdc00 <= low && low <= 0xdfff) {
                return (hi - 0xd800) * 0x400 + (low - 0xdc00) + 0x10000;
            }
            return hi;
        }
        if (0xdc00 <= code && code <= 0xdfff && idx >= 1) {
            const hi: u32 = units[idx - 1] as u32;
            const low = code;
            if (0xd800 <= hi && hi <= 0xdbff) {
                return (hi - 0xd800) * 0x400 + (low - 0xdc00) + 0x10000;
            }
            return low;
        }
        return code;
    }

    /// Decode one UTF-8 scalar value at byte offset `idx` via `unicode-segmentation`.
    pub static fn decodeUtf8(str: []const u8, idx: usize): Utf8Char {
        return decode_utf8_at(str, idx);
    }

    /// Returns whether a break is allowed before `end` given the preceding cluster classes.
    /// Implements UAX #29 extended grapheme cluster boundary rules GB3 through GB13 & GB999.
    pub static fn shouldBreak(
        start: ClusterBreak,
        mid: []const ClusterBreak,
        end: ClusterBreak,
        start_emoji: u8,
        mid_emoji: []const u8,
        end_emoji: u8,
    ): BreakType {
        const total_len: usize = mid.len + 2;
        const previous: ClusterBreak = if (mid.len > 0) mid[mid.len - 1] else start;
        const next: ClusterBreak = end;
        const next_emoji: u8 = end_emoji;

        // Lookahead terminator for GB12/GB13 regional indicator pairs:
        // GB12. ^ (RI RI)* RI ÷ RI
        // GB13. [^RI] (RI RI)* RI ÷ RI
        let ri_index: usize? = null;
        if (end == .REGIONAL_INDICATOR) {
            ri_index = total_len - 1;
        } else {
            let k: usize = mid.len;
            while (k > 0) {
                k -= 1;
                if (mid[k] == .REGIONAL_INDICATOR) {
                    ri_index = k + 1;
                    break;
                }
            }
            if (ri_index == null && start == .REGIONAL_INDICATOR) {
                ri_index = 0;
            }
        }

        if (ri_idx := ri_index) {
            if (ri_idx > 0 && previous != .PREPEND && previous != .REGIONAL_INDICATOR) {
                let all_mid_ri = true;
                for (j of 1..ri_idx) {
                    const cls = if (j - 1 < mid.len) mid[j - 1] else end;
                    if (cls != .REGIONAL_INDICATOR) {
                        all_mid_ri = false;
                        break;
                    }
                }
                if (all_mid_ri) {
                    let ri_count: usize = 0;
                    if (start == .REGIONAL_INDICATOR) ri_count += 1;
                    for (j of 0..mid.len) {
                        if (mid[j] == .REGIONAL_INDICATOR) ri_count += 1;
                    }
                    if (end == .REGIONAL_INDICATOR) ri_count += 1;
                    if (ri_count % 2 == 1) return .BreakLastRegional;
                    return .BreakPenultimateRegional;
                }
            }
        }

        // GB3. CR × LF
        if (previous == .CR && next == .LF) {
            return .NotBreak;
        }
        // GB4. (Control|CR|LF) ÷
        if (previous == .CONTROL || previous == .CR || previous == .LF) {
            return .BreakStart;
        }
        // GB5. ÷ (Control|CR|LF)
        if (next == .CONTROL || next == .CR || next == .LF) {
            return .BreakStart;
        }
        // GB6. L × (L|V|LV|LVT)
        if (previous == .L && (next == .L || next == .V || next == .LV || next == .LVT)) {
            return .NotBreak;
        }
        // GB7. (LV|V) × (V|T)
        if ((previous == .LV || previous == .V) && (next == .V || next == .T)) {
            return .NotBreak;
        }
        // GB8. (LVT|T) × T
        if ((previous == .LVT || previous == .T) && next == .T) {
            return .NotBreak;
        }
        // GB9. × (Extend|ZWJ)
        if (next == .EXTEND || next == .ZWJ) {
            return .NotBreak;
        }
        // GB9a. × SpacingMark
        if (next == .SPACINGMARK) {
            return .NotBreak;
        }
        // GB9b. Prepend ×
        if (previous == .PREPEND) {
            return .NotBreak;
        }

        // GB11. \p{Extended_Pictographic} Extend* ZWJ × \p{Extended_Pictographic}
        if (previous == .ZWJ && next_emoji == EXTENDED_PICTOGRAPHIC) {
            let prev_ep_idx: usize? = null;
            let k: usize = mid_emoji.len;
            while (k > 0) {
                k -= 1;
                if (mid_emoji[k] == EXTENDED_PICTOGRAPHIC) {
                    prev_ep_idx = k + 1;
                    break;
                }
            }
            if (prev_ep_idx == null && start_emoji == EXTENDED_PICTOGRAPHIC) {
                prev_ep_idx = 0;
            }
            if (ep_idx := prev_ep_idx) {
                // Verify every element strictly between ep_idx and previous (total_len - 2) is EXTEND
                let all_extend = true;
                const stop_idx = total_len - 2;
                let j: usize = ep_idx + 1;
                while (j < stop_idx) {
                    const cls = mid[j - 1];
                    if (cls != .EXTEND) {
                        all_extend = false;
                        break;
                    }
                    j += 1;
                }
                if (all_extend) return .NotBreak;
            }
        }

        // GB12 / GB13. Regional Indicator pairs
        for (j of 0..mid.len) {
            if (mid[j] == .REGIONAL_INDICATOR) return .Break;
        }
        if (previous == .REGIONAL_INDICATOR && next == .REGIONAL_INDICATOR) {
            return .NotBreak;
        }

        // GB999. Any ÷ Any
        return .BreakStart;
    }
}
