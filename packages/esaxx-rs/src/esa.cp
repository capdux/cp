// Enhanced Suffix Array (ESA) and Suffix Tree internal-node interval builder.
// Uses Karkkainen's linear-time Permuted LCP (PLCP) algorithm and a monotone
// stack to enumerate all internal branching nodes (L, R, D).

const std = @import("std");
import { ManagedVec } from "cap:col";

import { saisxx } from "./sais.cp";

struct StackEntry {
    left: i64,
    depth: i64,
}

pub fn computeLcpArray(
    allocator: std.mem.Allocator,
    seq: []const u32,
    suffix_array: []const usize,
    lcp_out: []usize,
): !void {
    const n: usize = seq.len;
    if (suffix_array.len != n || lcp_out.len != n) {
        return error.InvalidLength;
    }
    if (n == 0) return;

    let phi = unsafe { allocator.alloc(usize, n) } catch return error.OutOfMemory;
    defer { unsafe { allocator.free(phi); } }
    let plcp = unsafe { allocator.alloc(usize, n) } catch return error.OutOfMemory;
    defer { unsafe { allocator.free(plcp); } }

    phi[suffix_array[0]] = suffix_array[n - 1];
    for (i of 1..n) {
        phi[suffix_array[i]] = suffix_array[i - 1];
    }

    let h: usize = 0;
    let pi: usize = 0;
    while (pi < n) {
        const j: usize = phi[pi];
        while (pi + h < n && j + h < n && seq[pi + h] == seq[j + h]) {
            h += 1;
        }
        plcp[pi] = h;
        if (h > 0) h -= 1;
        pi += 1;
    }

    for (i of 0..n) {
        lcp_out[i] = plcp[suffix_array[i]];
    }
}

pub fn suffixTree(
    allocator: std.mem.Allocator,
    seq: []const u32,
    suffix_array: []usize,
    left: []usize,
    right: []usize,
    depth: []usize,
    n: usize,
): !usize {
    if (n == 0) return 0;
    if (n > seq.len || n > suffix_array.len || n > left.len || n > right.len || n > depth.len) {
        return error.InvalidLength;
    }

    // Psi = left
    left[suffix_array[0]] = suffix_array[n - 1];
    for (i of 1..n) {
        left[suffix_array[i]] = suffix_array[i - 1];
    }

    // PLCP = right
    let h: usize = 0;
    let pi: usize = 0;
    while (pi < n) {
        const j: usize = left[pi];
        while (pi + h < n && j + h < n && seq[pi + h] == seq[j + h]) {
            h += 1;
        }
        right[pi] = h;
        if (h > 0) h -= 1;
        pi += 1;
    }

    // H (LCP) = left
    for (i of 0..n) {
        left[i] = right[suffix_array[i]];
    }

    let stack = ManagedVec<StackEntry>.init(allocator);
    stack.push(StackEntry{ left: -1, depth: -1 }) catch return error.OutOfMemory;

    let node_num: usize = 0;
    let i: usize = 0;
    while (true) {
        let cur_left: i64 = i64(i);
        const cur_depth: i64 = if (i == n) -1 else i64(left[i]);
        let cand: StackEntry = stack.items[stack.items.len - 1];

        while (cand.depth > cur_depth) {
            if (i64(i) - cand.left > 1) {
                left[node_num] = usize(cand.left);
                right[node_num] = i;
                depth[node_num] = usize(cand.depth);
                node_num += 1;
                if (node_num >= n) break;
            }
            cur_left = cand.left;
            * = stack.pop();
            cand = stack.items[stack.items.len - 1];
        }

        if (cand.depth < cur_depth) {
            stack.push(StackEntry{ left: cur_left, depth: cur_depth }) catch return error.OutOfMemory;
        }
        if (i == n) break;

        const leaf_depth: i64 = i64(n - suffix_array[i] + 1);
        stack.push(StackEntry{ left: i64(i), depth: leaf_depth }) catch return error.OutOfMemory;
        i += 1;
    }

    return node_num;
}

pub fn esaxxRs(
    allocator: std.mem.Allocator,
    seq: []const u32,
    suffix_array: []usize,
    left: []usize,
    right: []usize,
    depth: []usize,
    k: usize,
): !usize {
    const n: usize = seq.len;
    if (suffix_array.len != n || left.len != n || right.len != n || depth.len != n) {
        return error.InvalidLength;
    }
    try saisxx(allocator, seq, suffix_array, n, k);
    return try suffixTree(allocator, seq, suffix_array, left, right, depth, n);
}
