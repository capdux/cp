// packages/blake2b-simd/src/many.cp
// 1:1 port of blake2b_simd 1.0.5 `src/many.rs` (parallel multi-input BLAKE2b hashing).

const std = @import("std");
import {
            BLOCKBYTES,
    stateWordsToBytes,
    copyBytes,
} from "./constants.cp";
import {
    MAX_DEGREE,
    Finalize,
    LastNode,
    Stride,
    Job,
    lastNodeYes,
    wrappingAddCount,
} from "./guts.cp";
import { Implementation, compressMany } from "./dispatch.cp";
import { Hash, Params, State } from "./state.cp";

/// The largest possible value of `degree()` on this platform (4).
pub const MANY_MAX_DEGREE: usize = MAX_DEGREE;

/// The parallelism degree of the implementation, detected at runtime.
pub fn degree(): usize {
    return Implementation.detect().degree();
}

/// A `(state, input)` pair for `updateMany`.
pub struct UpdatePair {
    pub state: *State,
    pub input: []const u8,

    pub static fn init(state: *State, input: []const u8): UpdatePair {
        return UpdatePair {
            state: state,
            input: input,
        };
    }
}

/// Update any number of `State` objects at once using SIMD parallelism.
///
/// Allocates a temporary job list via `alloc` and dispatches through `compressMany`.
pub fn updateMany(alloc: std.mem.Allocator, pairs: []UpdatePair): !usize {
    if (pairs.len == 0) return 0;

    const imp = pairs[0].state.implementation;
    let jobs = std.ArrayListUnmanaged(Job).empty;
    defer jobs.deinit(alloc);

    let i: usize = 0;
    while (i < pairs.len) {
        let st = pairs[i].state;
        let input = pairs[i].input;
        st.compressBufferIfPossible(&input);
        if (input.len > 0) {
            let last_block_start = input.len - 1;
            last_block_start -= last_block_start % BLOCKBYTES;
            const blocks = input[0..last_block_start];
            const last_block = input[last_block_start..];
            copyBytes(st.buf[0..last_block.len], last_block);
            st.buflen = @as(u8, @intCast(last_block.len));
            if (blocks.len > 0) {
                const start_count = st.count_val;
                st.count_val = wrappingAddCount(st.count_val, @as(u128, @intCast(blocks.len)));
                try jobs.append(alloc, Job.init(blocks, &st.words, start_count, st.last_node));
            }
        }
        i += 1;
    }

    if (jobs.items.len > 0) {
        compressMany(jobs.items, imp, Finalize.No, Stride.Serial);
    }
    return jobs.items.len;
}

/// A job for the `hashMany` function. After calling `hashMany` on a slice of `HashManyJob`
/// objects, call `toHash()` on each job to retrieve its finalized `Hash`.
pub struct HashManyJob {
    pub words: [8]u64,
    pub count: u128,
    pub last_node: LastNode,
    pub hash_length: u8,
    pub input: []const u8,
    pub finished: bool,
    pub implementation: Implementation,

    /// Construct a new `HashManyJob` from hashing `params` and an `input` slice.
    pub static fn init(params: *const Params, input: []const u8): HashManyJob {
        let words = params.toWords();
        let count: u128 = 0;
        let finished = false;
        if (params.key_length_val > 0) {
            let fin = Finalize.No;
            if (input.len == 0) {
                fin = Finalize.Yes;
                finished = true;
            }
            params.implementation.compress1Loop(
                params.key_block[0..BLOCKBYTES],
                &words,
                0,
                params.last_node_val,
                fin,
                Stride.Serial,
            );
            count = @as(u128, @intCast(BLOCKBYTES));
        }
        return HashManyJob {
            words: words,
            count: count,
            last_node: params.last_node_val,
            hash_length: params.hash_length_val,
            input: input,
            finished: finished,
            implementation: params.implementation,
        };
    }

    /// Get the finalized `Hash` from a finished job.
    pub fn toHash(): Hash {
        const w = _.words;
        return Hash.fromRaw(stateWordsToBytes(&w), _.hash_length);
    }

    /// Format debug string (does not leak internal state words).
    pub fn toDebugString(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            alloc,
            "HashManyJob {{ count: {d}, hash_length: {d}, last_node: {}, input_len: {d} }}",
            .{ _.count, _.hash_length, lastNodeYes(_.last_node), _.input.len },
        );
    }
}

/// Hash any number of complete inputs all at once using SIMD parallelism.
///
/// Running `hashMany` on the same `HashManyJob` more than once has no effect.
pub fn hashMany(alloc: std.mem.Allocator, hash_many_jobs: []HashManyJob): !usize {
    if (hash_many_jobs.len == 0) return 0;

    const imp = hash_many_jobs[0].implementation;
    let jobs = std.ArrayListUnmanaged(Job).empty;
    defer jobs.deinit(alloc);

    let jobs_mut: []HashManyJob = unsafe { hash_many_jobs.ptr[0..hash_many_jobs.len] };
    let i: usize = 0;
    while (i < jobs_mut.len) {
        if (!jobs_mut[i].finished) {
            jobs_mut[i].finished = true;
            try jobs.append(alloc, Job.init(
                jobs_mut[i].input,
                &jobs_mut[i].words,
                jobs_mut[i].count,
                jobs_mut[i].last_node,
            ));
        }
        i += 1;
    }

    if (jobs.items.len > 0) {
        compressMany(jobs.items, imp, Finalize.Yes, Stride.Serial);
    }
    return jobs.items.len;
}
