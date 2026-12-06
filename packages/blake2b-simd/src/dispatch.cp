// packages/blake2b-simd/src/dispatch.cp
// Implementation selector and multi-job SIMD dispatcher (4-way -> 2-way -> 1-way).

import { MAX_DEGREE, Platform, Finalize, LastNode, Stride, Job } from "./guts.cp";
import { compress1Loop as portableCompress1Loop } from "./portable.cp";
import { DEGREE as SSE41_DEGREE, compress2Loop as sse41Compress2Loop } from "./sse41.cp";
import {
    DEGREE as AVX2_DEGREE,
    compress1Loop as avx2Compress1Loop,
    compress4Loop as avx2Compress4Loop,
} from "./avx2.cp";

/// Dynamic implementation selector mirroring `blake2b_simd::guts::Implementation`.
pub struct Implementation {
    pub platform: Platform,

    /// Detects the best available implementation (defaults to 4-way AVX2-style vector backend).
    pub static fn detect(): Implementation {
        return Implementation { platform: Platform.AVX2 };
    }

    /// Forces the portable 1-way scalar implementation.
    pub static fn portable(): Implementation {
        return Implementation { platform: Platform.Portable };
    }

    /// Returns the 2-way SSE4.1-style implementation.
    pub static fn sse41IfSupported(): Implementation? {
        return Implementation { platform: Platform.SSE41 };
    }

    /// Returns the 4-way AVX2-style implementation.
    pub static fn avx2IfSupported(): Implementation? {
        return Implementation { platform: Platform.AVX2 };
    }

    /// Returns the parallelism degree (1, 2, or 4) of this implementation.
    pub fn degree(): usize {
        if (_.platform == Platform.AVX2) return AVX2_DEGREE;
        if (_.platform == Platform.SSE41) return SSE41_DEGREE;
        return 1;
    }

    /// Runs 1-way compression loop using the selected backend.
    pub fn compress1Loop(
        input: []const u8,
        words: *[8]u64,
        count: u128,
        last_node: LastNode,
        finalize: Finalize,
        stride: Stride,
    ) {
        if (_.platform == Platform.AVX2) {
            avx2Compress1Loop(input, words, count, last_node, finalize, stride);
        } else {
            portableCompress1Loop(input, words, count, last_node, finalize, stride);
        }
    }

    /// Runs 2-way SIMD compression loop.
    pub fn compress2Loop(jobs: *[2]Job, finalize: Finalize, stride: Stride) {
        sse41Compress2Loop(jobs, finalize, stride);
    }

    /// Runs 4-way SIMD compression loop.
    pub fn compress4Loop(jobs: *[4]Job, finalize: Finalize, stride: Stride) {
        avx2Compress4Loop(jobs, finalize, stride);
    }
}

/// Remove finished jobs (empty remaining input) from the working set `vec[0..active_len]`.
fn evictFinished(vec: *[4]Job, active_len: *usize, num_jobs: usize) {
    let i: usize = num_jobs;
    while (i > 0) {
        i -= 1;
        if (i < active_len.* && vec[i].input.len == 0) {
            let k = i;
            while (k + 1 < active_len.*) {
                vec[k] = vec[k + 1];
                k += 1;
            }
            active_len.* -= 1;
        }
    }
}

/// Run an arbitrary slice of `Job`s using the widest available SIMD width (4-way -> 2-way -> 1-way),
/// dynamically refilling lanes as shorter inputs finish.
pub fn compressMany(
    jobs: []Job,
    imp: Implementation,
    finalize: Finalize,
    stride: Stride,
) {
    if (jobs.len == 0) return;

    let dummy_words: [8]u64 = [0; 8];
    let dummy_job = Job.init("", &dummy_words, 0, LastNode.No);
    let working: [4]Job = [ dummy_job, dummy_job, dummy_job, dummy_job ];
    let active_len: usize = 0;
    let next_idx: usize = 0;

    if (imp.degree() >= 4) {
        while (true) {
            while (active_len < 4 && next_idx < jobs.len) {
                working[active_len] = jobs[next_idx];
                active_len += 1;
                next_idx += 1;
            }
            if (active_len < 4) break;
            let batch4: [4]Job = [ working[0], working[1], working[2], working[3] ];
            imp.compress4Loop(&batch4, finalize, stride);
            working[0] = batch4[0];
            working[1] = batch4[1];
            working[2] = batch4[2];
            working[3] = batch4[3];
            evictFinished(&working, &active_len, 4);
        }
    }

    if (imp.degree() >= 2) {
        while (true) {
            while (active_len < 2 && next_idx < jobs.len) {
                working[active_len] = jobs[next_idx];
                active_len += 1;
                next_idx += 1;
            }
            if (active_len < 2) break;
            let batch2: [2]Job = [ working[0], working[1] ];
            imp.compress2Loop(&batch2, finalize, stride);
            working[0] = batch2[0];
            working[1] = batch2[1];
            evictFinished(&working, &active_len, 2);
        }
    }

    let w_idx: usize = 0;
    while (w_idx < active_len) {
        const job = working[w_idx];
        imp.compress1Loop(job.input, job.words, job.count, job.last_node, finalize, stride);
        w_idx += 1;
    }

    while (next_idx < jobs.len) {
        const job = jobs[next_idx];
        imp.compress1Loop(job.input, job.words, job.count, job.last_node, finalize, stride);
        next_idx += 1;
    }
}
