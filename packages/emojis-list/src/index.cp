// Source: npm/emojis-list@3.0.0 (https://github.com/kikobeats/emojis-list, MIT) | Upstream LOC: 3076 -> CP LOC: 3119 (101.4%)
const std = @import("std");
import { EMOJIS_A } from "./data_a.cp";
import { EMOJIS_B } from "./data_b.cp";

pub const EMOJI_COUNT: usize = EMOJIS_A.len + EMOJIS_B.len;

pub fn len(): usize {
    return EMOJI_COUNT;
}

pub fn get(index: usize): string? {
    if (index < EMOJIS_A.len) return EMOJIS_A[index];
    const b_idx = index - EMOJIS_A.len;
    if (b_idx < EMOJIS_B.len) return EMOJIS_B[b_idx];
    return null;
}

pub fn indexOf(emoji: string): usize? {
    for (i of 0..EMOJIS_A.len) {
        if (std.mem.eql(u8, EMOJIS_A[i], emoji)) return i;
    }
    for (i of 0..EMOJIS_B.len) {
        if (std.mem.eql(u8, EMOJIS_B[i], emoji)) return EMOJIS_A.len + i;
    }
    return null;
}

pub fn isEmoji(s: string): bool {
    return indexOf(s) != null;
}

pub fn countMatchingPrefix(prefix: string): usize {
    let n: usize = 0;
    for (e of EMOJIS_A) { if (std.mem.startsWith(u8, e, prefix)) n += 1; }
    for (e of EMOJIS_B) { if (std.mem.startsWith(u8, e, prefix)) n += 1; }
    return n;
}
