// packages/inferno/src/flamegraph/merge.cp
// Merges adjacent identical frames across sorted folded stack lines into TimedFrames,
// mirroring `inferno::flamegraph::merge`.

const std = @import("std");
import { isDigit } from "cap:ascii";
import { trimAscii, trimAsciiEnd, parseU64 } from "../collapse/common.cp";

pub struct Frame {
    pub function: []const u8,
    pub depth: usize,
}

pub struct TimedFrame {
    pub location: Frame,
    pub start_time: u64,
    pub end_time: u64,
    pub delta: isize?,
}

pub struct FrameTime {
    pub start_time: u64,
    pub delta: isize?,
}

pub struct MergeResult {
    pub frames: std.ArrayListUnmanaged(TimedFrame),
    pub time: u64,
    pub ignored: usize,
    pub delta_max: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.frames.deinit(alloc);
    }
}

pub struct RfindSamplesResult {
    pub samples_idx: usize,
    pub dot_idx: usize,
}

/// Tries to find a (possibly fractional) sample count at the end of `line`.
pub fn rfindSamples(line: []const u8): RfindSamplesResult? {
    const space_idx = std.mem.lastIndexOfScalar(u8, line, ' ') ?? return null;
    const samples_i = space_idx + 1;
    if (samples_i >= line.len) return null;
    const samples = line[samples_i..];

    if (dot_i := std.mem.indexOfScalar(u8, samples, '.')) {
        let i: usize = 0;
        while (i < samples.len) : (i += 1) {
            if (i != dot_i && !isDigit(samples[i])) {
                return null;
            }
        }
        return RfindSamplesResult {
            samples_idx: samples_i,
            dot_idx: dot_i,
        };
    }

    for (c of samples) {
        if (!isDigit(c)) return null;
    }
    return RfindSamplesResult {
        samples_idx: samples_i,
        dot_idx: line.len - samples_i,
    };
}

/// Parse and strip the trailing sample count from `line_ptr.*`.
fn parseNsamples(line_ptr: *[]const u8): u64? {
    const line = line_ptr.*;
    const found = rfindSamples(line) ?? return null;
    const samples = line[found.samples_idx .. found.samples_idx + found.dot_idx];
    const nsamples = parseU64(samples) ?? return null;
    line_ptr.* = trimAsciiEnd(line[0..found.samples_idx]);
    return nsamples;
}

/// Stack entry for tracking active frames by depth (equivalent to `HashMap<Frame, FrameTime>`).
struct ActiveFrame {
    function: []const u8,
    depth: usize,
    start_time: u64,
    delta: isize?,
}

/// Split a stack string into `["", frame0, frame1, ...]` (prepends empty root frame for `"all"`).
fn collectStackFrames(alloc: std.mem.Allocator, stack: []const u8, out: *std.ArrayListUnmanaged([]const u8))! {
    out.clearRetainingCapacity();
    if (stack.len == 0) return;
    try out.append(alloc, "");
    let it = std.mem.splitScalar(u8, stack, ';');
    while (part := it.next()) {
        try out.append(alloc, part);
    }
}

fn flowFrames(
    alloc: std.mem.Allocator,
    active: *std.ArrayListUnmanaged(ActiveFrame),
    frames: *std.ArrayListUnmanaged(TimedFrame),
    last_vec: []const []const u8,
    this_vec: []const []const u8,
    time: u64,
    delta: isize?,
)! {
    // Compute shared prefix depth.
    let shared_depth: usize = 0;
    while (shared_depth < last_vec.len && shared_depth < this_vec.len) {
        if (!std.mem.eql(u8, last_vec[shared_depth], this_vec[shared_depth])) {
            break;
        }
        shared_depth += 1;
    }

    // Close frames from `last_vec[shared_depth..]` in order.
    let i = shared_depth;
    while (i < last_vec.len) : (i += 1) {
        const func = last_vec[i];
        // Find matching active frame by (func, depth=i).
        let found_idx: usize? = null;
        let k: usize = active.items.len;
        while (k > 0) {
            k -= 1;
            if (active.items[k].depth == i && std.mem.eql(u8, active.items[k].function, func)) {
                found_idx = k;
                break;
            }
        }
        if (idx := found_idx) {
            const af = active.swapRemove(idx);
            try frames.append(alloc, TimedFrame {
                location: Frame { function: af.function, depth: af.depth },
                start_time: af.start_time,
                end_time: time,
                delta: af.delta,
            });
        }
    }

    // Open new frames from `this_vec[shared_depth..]`.
    let j = shared_depth;
    while (j < this_vec.len) : (j += 1) {
        const func = this_vec[j];
        const is_last = (j + 1 == this_vec.len);
        const frame_delta: isize? = if (delta != null && !is_last) 0 else delta;
        try active.append(alloc, ActiveFrame {
            function: func,
            depth: j,
            start_time: time,
            delta: frame_delta,
        });
    }
}

/// Merge folded stack lines into `TimedFrame` rectangles, returning total time, ignored count, and `delta_max`.
pub fn mergeFrames(
    alloc: std.mem.Allocator,
    lines: []const []const u8,
    suppress_sort_check: bool,
): MergeResult! {
    let time: u64 = 0;
    let ignored: usize = 0;
    let delta_max: usize = 1;
    let prev_line: ([]const u8)? = null;

    let active: std.ArrayListUnmanaged(ActiveFrame) = .empty;
    defer active.deinit(alloc);

    let frames: std.ArrayListUnmanaged(TimedFrame) = .empty;
    errdefer frames.deinit(alloc);

    let last_vec: std.ArrayListUnmanaged([]const u8) = .empty;
    defer last_vec.deinit(alloc);

    let this_vec: std.ArrayListUnmanaged([]const u8) = .empty;
    defer this_vec.deinit(alloc);

    let last_stack: []const u8 = "";

    for (raw_line of lines) {
        let line = trimAscii(raw_line);
        let delta: isize? = null;

        if (!suppress_sort_check) {
            if (prev := prev_line) {
                if (std.mem.order(u8, prev, line) == .gt) {
                    return error.InvalidData;
                }
            }
        }

        const samples_opt = parseNsamples(&line);
        if (samples_opt == null) {
            ignored += 1;
            continue;
        }
        const nsamples = samples_opt.?;

        // Check for optional second (original) samples column for differential flamegraphs.
        if (original_samples := parseNsamples(&line)) {
            const d: isize = (nsamples as isize) - (original_samples as isize);
            delta = d;
            const abs_d: usize = if (d < 0) ((-d) as usize) else (d as usize);
            if (abs_d > delta_max) {
                delta_max = abs_d;
            }
        }

        if (line.len == 0) {
            ignored += 1;
            continue;
        }
        const stack = line;

        try collectStackFrames(alloc, last_stack, &last_vec);
        try collectStackFrames(alloc, stack, &this_vec);
        try flowFrames(alloc, &active, &frames, last_vec.items, this_vec.items, time, delta);

        last_stack = stack;
        time += nsamples;
        prev_line = line;
    }

    if (last_stack.len > 0) {
        try collectStackFrames(alloc, last_stack, &last_vec);
        this_vec.clearRetainingCapacity();
        try flowFrames(alloc, &active, &frames, last_vec.items, this_vec.items, time, null);
    }

    return MergeResult {
        frames: frames,
        time: time,
        ignored: ignored,
        delta_max: delta_max,
    };
}
