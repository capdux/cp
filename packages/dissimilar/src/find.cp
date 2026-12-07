// packages/dissimilar/src/find.cp — Two-Way string-matching algorithm on `[]const u32`.
const std = @import("std");

pub struct MaximalSuffixResult { pub pos: usize = 0; pub period: usize = 1; }

pub fn charsSliceEqual(a: []const u32, b: []const u32): bool {
    return std.mem.eql(u32, a, b);
}

pub fn find(haystack: []const u32, needle: []const u32): usize? {
    if (needle.len == 0 || needle.len > haystack.len) return null;
    const res_false = maximalSuffix(needle, false);
    const res_true = maximalSuffix(needle, true);
    let crit_pos: usize = res_true.pos;
    let period: usize = res_true.period;
    if (res_false.pos > res_true.pos) { crit_pos = res_false.pos; period = res_false.period; }

    let byteset: u64 = 0;
    let memory: usize = 0;
    let long_period = true;
    if (period + crit_pos <= needle.len) {
        long_period = !charsSliceEqual(needle[0..crit_pos], needle[period..(period + crit_pos)]);
    }
    if (long_period) {
        const right_len = needle.len - crit_pos;
        period = (if (crit_pos > right_len) crit_pos else right_len) + 1;
        byteset = bytesetCreate(needle);
        memory = std.math.maxInt(usize);
    } else {
        byteset = bytesetCreate(needle[0..period]);
        memory = 0;
    }

    let position: usize = 0;
    const needle_last = needle.len - 1;
    while (position + needle_last < haystack.len) {
        if (!bytesetContains(byteset, haystack[position + needle_last])) {
            position += needle.len;
            if (!long_period) memory = 0;
            continue;
        }
        let right_start: usize = if (!long_period && memory > crit_pos) memory else crit_pos;
        let right_mismatch = false;
        let i: usize = right_start;
        while (i < needle.len) {
            if (needle[i] != haystack[position + i]) {
                position += i - crit_pos + 1;
                if (!long_period) memory = 0;
                right_mismatch = true;
                break;
            }
            i += 1;
        }
        if (right_mismatch) continue;

        const left_start: usize = if (long_period) 0 else memory;
        let left_mismatch = false;
        let j: usize = crit_pos;
        while (j > left_start) {
            j -= 1;
            if (needle[j] != haystack[position + j]) {
                position += period;
                if (!long_period) memory = needle.len - period;
                left_mismatch = true;
                break;
            }
        }
        if (left_mismatch) continue;
        return position;
    }
    return null;
}

pub fn bytesetCreate(chars: []const u32): u64 {
    let acc: u64 = 0;
    for (c of chars) acc |= (1 as u64) << @as(u6, @intCast(c & 0x3f));
    return acc;
}

pub fn bytesetContains(byteset: u64, ch: u32): bool {
    return ((byteset >> @as(u6, @intCast(ch & 0x3f))) & 1) != 0;
}

pub fn maximalSuffix(arr: []const u32, order_greater: bool): MaximalSuffixResult {
    let left: usize = 0;
    let right: usize = 1;
    let offset: usize = 0;
    let period: usize = 1;
    while (right + offset < arr.len) {
        const a = arr[right + offset];
        const b = arr[left + offset];
        if ((a < b && !order_greater) || (a > b && order_greater)) {
            right += offset + 1;
            offset = 0;
            period = right - left;
        } else if (a == b) {
            if (offset + 1 == period) { right += offset + 1; offset = 0; } else offset += 1;
        } else {
            left = right;
            right += 1;
            offset = 0;
            period = 1;
        }
    }
    return MaximalSuffixResult { pos: left, period: period };
}
