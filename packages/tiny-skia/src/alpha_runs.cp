// Ported 1:1 from tiny-skia@0.12.0 `src/alpha_runs.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { AlphaU8 } from "./color.cp";

/// 0 indicates end-of-runs (equivalent to Rust `Option<NonZeroU16>`).
pub type AlphaRun = u16;

/// Sparse array of run-length-encoded alpha (supersampling coverage) values.
pub struct AlphaRuns {
    pub runs: std.ArrayListUnmanaged(u16),
    pub alpha: std.ArrayListUnmanaged(u8),

    pub static fn init(allocator: std.mem.Allocator, width: u32): AlphaRuns! {
        const len: usize = @as(usize, width) + 1;
        let runs = std.ArrayListUnmanaged(u16).empty;
        let alpha = std.ArrayListUnmanaged(u8).empty;
        try runs.resize(allocator, len);
        try alpha.resize(allocator, len);
        @memset(runs.items, 0);
        @memset(alpha.items, 0);
        let self_val = AlphaRuns { runs: runs, alpha: alpha };
        self_val.reset(width);
        return self_val;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.runs.deinit(allocator);
        _.alpha.deinit(allocator);
    }

    /// Returns 0..=255 given 0..=256.
    pub static fn catchOverflow(alpha_val: u16): u8 {
        return @intCast(alpha_val - (alpha_val >> 8));
    }

    /// Returns true if the scanline contains only a single run of alpha value 0.
    pub fn isEmpty(): bool {
        const run = _.runs.items[0];
        if (run == 0) return true;
        return _.alpha.items[0] == 0 && _.runs.items[@as(usize, run)] == 0;
    }

    /// Reinitialize for a new scanline.
    pub fn reset(*_, width: u32) {
        _.runs.items[0] = @intCast(width);
        _.runs.items[@as(usize, width)] = 0;
        _.alpha.items[0] = 0;
    }

    /// Insert into the buffer a run starting at `x - offset_x`.
    /// Returns the new `offset_x` to pass on the next call on the same scanline.
    pub fn add(
        *_,
        x_in: u32,
        start_alpha: u8,
        middle_count_in: usize,
        stop_alpha: u8,
        max_value: u8,
        offset_x: usize,
    ): usize {
        let x: usize = @as(usize, x_in);
        let middle_count = middle_count_in;
        let runs_offset = offset_x;
        let alpha_offset = offset_x;
        let last_alpha_offset = offset_x;
        x -= offset_x;

        if (start_alpha != 0) {
            breakRun(_.runs.items[runs_offset..], _.alpha.items[alpha_offset..], x, 1);
            const tmp: u16 = @as(u16, _.alpha.items[alpha_offset + x]) + @as(u16, start_alpha);
            _.alpha.items[alpha_offset + x] = @intCast(tmp - (tmp >> 8));
            runs_offset += x + 1;
            alpha_offset += x + 1;
            x = 0;
        }

        if (middle_count != 0) {
            breakRun(_.runs.items[runs_offset..], _.alpha.items[alpha_offset..], x, middle_count);
            alpha_offset += x;
            runs_offset += x;
            x = 0;
            while (true) {
                const a = AlphaRuns.catchOverflow(@as(u16, _.alpha.items[alpha_offset]) + @as(u16, max_value));
                _.alpha.items[alpha_offset] = a;
                const n: usize = @as(usize, _.runs.items[runs_offset]);
                alpha_offset += n;
                runs_offset += n;
                middle_count -= n;
                if (middle_count == 0) break;
            }
            last_alpha_offset = alpha_offset;
        }

        if (stop_alpha != 0) {
            breakRun(_.runs.items[runs_offset..], _.alpha.items[alpha_offset..], x, 1);
            alpha_offset += x;
            _.alpha.items[alpha_offset] = _.alpha.items[alpha_offset] +% stop_alpha;
            last_alpha_offset = alpha_offset;
        }

        return last_alpha_offset;
    }

    pub static fn breakAt(alpha_slice: []u8, runs_slice: []u16, x_in: i32) {
        let x = x_in;
        let alpha_i: usize = 0;
        let run_i: usize = 0;
        while (x > 0) {
            const n = runs_slice[run_i];
            const n_usize: usize = @as(usize, n);
            const n_i32: i32 = @as(i32, n);
            if (x < n_i32) {
                const xu: usize = @intCast(x);
                alpha_slice[alpha_i + xu] = alpha_slice[alpha_i];
                runs_slice[run_i] = @intCast(x);
                runs_slice[run_i + xu] = @intCast(n_i32 - x);
                break;
            }
            run_i += n_usize;
            alpha_i += n_usize;
            x -= n_i32;
        }
    }
}

fn breakRun(runs: []u16, alpha: []u8, x_in: usize, count: usize) {
    const orig_x = x_in;
    let x = x_in;
    let runs_offset: usize = 0;
    let alpha_offset: usize = 0;

    while (x > 0) {
        const n: usize = @as(usize, runs[runs_offset]);
        if (x < n) {
            alpha[alpha_offset + x] = alpha[alpha_offset];
            runs[runs_offset] = @intCast(x);
            runs[runs_offset + x] = @intCast(n - x);
            break;
        }
        runs_offset += n;
        alpha_offset += n;
        x -= n;
    }

    runs_offset = orig_x;
    alpha_offset = orig_x;
    x = count;

    while (true) {
        const n: usize = @as(usize, runs[runs_offset]);
        if (x < n) {
            alpha[alpha_offset + x] = alpha[alpha_offset];
            runs[runs_offset] = @intCast(x);
            runs[runs_offset + x] = @intCast(n - x);
            break;
        }
        x -= n;
        if (x == 0) break;
        runs_offset += n;
        alpha_offset += n;
    }
}
