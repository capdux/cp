// packages/blake2b-simd/src/blake2bp.cp
// 1:1 port of blake2b_simd 1.0.5 `src/blake2bp.rs` (4-way parallel tree hash BLAKE2bp).

const std = @import("std");
import {
            WORD_BYTES,
    OUTBYTES,
    KEYBYTES,
    BLOCKBYTES,
    BLAKE2BP_DEGREE,
    writeLeU64,
    stateWordsToBytes,
    copyBytes,
} from "./constants.cp";
import {
    Finalize,
    LastNode,
    Stride,
    Job,
    wrappingAddCount,
    saturatingSub,
    minUsize,
} from "./guts.cp";
import { Implementation, compressMany } from "./dispatch.cp";
import { Hash, Params } from "./state.cp";

/// Leaf and root initial chaining words for BLAKE2bp.
pub struct Blake2bpWords {
    pub leaf_words: [4][8]u64,
    pub root_words: [8]u64,
}

/// Compress the 4 finalized leaf hashes into `root_words` and return the final `Hash`.
fn finalizeRootWords(
    leaf_words: *const [4][8]u64,
    root_words: *[8]u64,
    hash_length: u8,
    imp: Implementation,
): Hash {
    let block: [BLAKE2BP_DEGREE * OUTBYTES]u8 = [0; BLAKE2BP_DEGREE * OUTBYTES];
    let leaf_i: usize = 0;
    while (leaf_i < BLAKE2BP_DEGREE) {
        let w: usize = 0;
        while (w < 8) {
            const off = (leaf_i * 8 + w) * WORD_BYTES;
            writeLeU64(block[0..], off, leaf_words[leaf_i][w]);
            w += 1;
        }
        leaf_i += 1;
    }
    imp.compress1Loop(
        block[0..],
        root_words,
        0,
        LastNode.Yes,
        Finalize.Yes,
        Stride.Serial,
    );
    return Hash.fromRaw(stateWordsToBytes(root_words), hash_length);
}

/// A parameter builder for BLAKE2bp (supports `hashLength` and `key`).
pub struct Blake2bpParams {
    pub hash_length_val: u8,
    pub key_length_val: u8,
    pub key_bytes: [KEYBYTES]u8,
    pub implementation: Implementation,

    /// Equivalent to `Blake2bpParams.defaultParams()`.
    pub static fn init(): Blake2bpParams {
        return Blake2bpParams {
            hash_length_val: @as(u8, @intCast(OUTBYTES)),
            key_length_val: 0,
            key_bytes: [0; KEYBYTES],
            implementation: Implementation.detect(),
        };
    }

    pub static fn defaultParams(): Blake2bpParams {
        return Blake2bpParams.init();
    }

    /// Compute the 4 leaf word arrays and the root word array.
    pub fn toWords(): Blake2bpWords {
        let base = Params.init();
        * = base.hashLength(@as(usize, @intCast(_.hash_length_val)));
        * = base.key(_.key_bytes[0..@as(usize, @intCast(_.key_length_val))]);
        * = base.fanout(@as(u8, @intCast(BLAKE2BP_DEGREE)));
        * = base.maxDepth(2);
        * = base.maxLeafLength(0);
        * = base.innerHashLength(OUTBYTES);

        let leaves: [4][8]u64 = [[0; 8]; 4];
        let i: usize = 0;
        while (i < BLAKE2BP_DEGREE) {
            let lp = base;
            * = lp.nodeOffset(@as(u64, @intCast(i)));
            * = lp.nodeDepth(0);
            leaves[i] = lp.toWords();
            i += 1;
        }

        let rp = base;
        * = rp.nodeOffset(0);
        * = rp.nodeDepth(1);
        const root = rp.toWords();

        return Blake2bpWords {
            leaf_words: leaves,
            root_words: root,
        };
    }

    /// Hash an input all at once with these BLAKE2bp parameters.
    pub fn hash(input: []const u8): Hash {
        if (_.key_length_val > 0) {
            let st = _.toState();
            * = st.update(input);
            return st.finalize();
        }
        let w = _.toWords();
        let jobs: [4]Job = [
            Job.init(input[minUsize(input.len, 0 * BLOCKBYTES)..], &w.leaf_words[0], 0, LastNode.No),
            Job.init(input[minUsize(input.len, 1 * BLOCKBYTES)..], &w.leaf_words[1], 0, LastNode.No),
            Job.init(input[minUsize(input.len, 2 * BLOCKBYTES)..], &w.leaf_words[2], 0, LastNode.No),
            Job.init(input[minUsize(input.len, 3 * BLOCKBYTES)..], &w.leaf_words[3], 0, LastNode.Yes),
        ];
        compressMany(jobs[0..], _.implementation, Finalize.Yes, Stride.Parallel);
        return finalizeRootWords(&w.leaf_words, &w.root_words, _.hash_length_val, _.implementation);
    }

    /// Construct a BLAKE2bp `Blake2bpState` based on these parameters.
    pub fn toState(): Blake2bpState {
        const p = _;
        return Blake2bpState.withParams(&p);
    }

    /// Set the length of the final hash, from 1 to `OUTBYTES` (64).
    pub fn hashLength(*_, length: usize): *Blake2bpParams {
        if (length < 1 || length > OUTBYTES) {
            @panic("Bad hash length");
        }
        _.hash_length_val = @as(u8, @intCast(length));
        return _;
    }

    /// Use a secret key, so that BLAKE2bp acts as a MAC (max `KEYBYTES` = 64).
    pub fn key(*_, key_slice: []const u8): *Blake2bpParams {
        if (key_slice.len > KEYBYTES) {
            @panic("Bad key length");
        }
        _.key_length_val = @as(u8, @intCast(key_slice.len));
        _.key_bytes = [0; KEYBYTES];
        copyBytes(_.key_bytes[0..key_slice.len], key_slice);
        return _;
    }

    /// Force the portable scalar implementation.
    pub fn forcePortable(*_): *Blake2bpParams {
        _.implementation = Implementation.portable();
        return _;
    }

    /// Format debug string (does not leak secret key bytes).
    pub fn toDebugString(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            alloc,
            "Blake2bpParams {{ hash_length: {d}, key_length: {d} }}",
            .{ _.hash_length_val, _.key_length_val },
        );
    }
}

/// Buffer size for `Blake2bpState` (`2 * 4 * 128 = 1024` bytes).
pub const BLAKE2BP_BUF_LEN: usize = 1024;

/// An incremental hasher for BLAKE2bp.
pub struct Blake2bpState {
    pub leaf_words: [4][8]u64,
    pub root_words: [8]u64,
    pub buf: [BLAKE2BP_BUF_LEN]u8,
    pub buf_len: u16,
    /// Per-leaf byte counter.
    pub count_val: u128,
    pub hash_length: u8,
    pub implementation: Implementation,
    pub is_keyed: bool,

    /// Equivalent to `Blake2bpState.defaultState()` or `Blake2bpParams.init().toState()`.
    pub static fn init(): Blake2bpState {
        const p = Blake2bpParams.init();
        return Blake2bpState.withParams(&p);
    }

    pub static fn defaultState(): Blake2bpState {
        return Blake2bpState.init();
    }

    /// Construct a `Blake2bpState` from explicit `Blake2bpParams`.
    pub static fn withParams(params: *const Blake2bpParams): Blake2bpState {
        const w = params.toWords();
        let buf: [BLAKE2BP_BUF_LEN]u8 = [0; BLAKE2BP_BUF_LEN];
        let buf_len: usize = 0;
        if (params.key_length_val > 0) {
            const klen = @as(usize, @intCast(params.key_length_val));
            let i: usize = 0;
            while (i < BLAKE2BP_DEGREE) {
                copyBytes(buf[i * BLOCKBYTES..i * BLOCKBYTES + klen], params.key_bytes[0..klen]);
                i += 1;
            }
            buf_len = BLOCKBYTES * BLAKE2BP_DEGREE;
        }
        return Blake2bpState {
            leaf_words: w.leaf_words,
            root_words: w.root_words,
            buf: buf,
            buf_len: @as(u16, @intCast(buf_len)),
            count_val: 0,
            hash_length: params.hash_length_val,
            implementation: params.implementation,
            is_keyed: params.key_length_val > 0,
        };
    }

    fn fillBuf(*_, input: *[]const u8) {
        const blen = @as(usize, @intCast(_.buf_len));
        const take = minUsize(BLAKE2BP_BUF_LEN - blen, input.*.len);
        copyBytes(_.buf[blen..blen + take], input.*[0..take]);
        _.buf_len = @as(u16, @intCast(blen + take));
        input.* = input.*[take..];
    }

    static fn compressToLeaves(
        leaves: *[4][8]u64,
        input: []const u8,
        cnt: *u128,
        imp: Implementation,
    ) {
        let jobs: [4]Job = [
            Job.init(input[0 * BLOCKBYTES..], &leaves[0], cnt.*, LastNode.No),
            Job.init(input[1 * BLOCKBYTES..], &leaves[1], cnt.*, LastNode.No),
            Job.init(input[2 * BLOCKBYTES..], &leaves[2], cnt.*, LastNode.No),
            Job.init(input[3 * BLOCKBYTES..], &leaves[3], cnt.*, LastNode.No),
        ];
        compressMany(jobs[0..], imp, Finalize.No, Stride.Parallel);
        cnt.* = wrappingAddCount(cnt.*, @as(u128, @intCast(input.len / BLAKE2BP_DEGREE)));
    }

    /// Add input to the BLAKE2bp hash. Can be called any number of times.
    pub fn update(*_, raw_input: []const u8): *Blake2bpState {
        let input = raw_input;
        const one_stride = BLAKE2BP_DEGREE * BLOCKBYTES;

        if (_.buf_len > 0) {
            _.fillBuf(&input);
            if (input.len > 0) {
                if (input.len > (BLAKE2BP_DEGREE - 1) * BLOCKBYTES) {
                    Blake2bpState.compressToLeaves(
                        &_.leaf_words,
                        _.buf[0..BLAKE2BP_BUF_LEN],
                        &_.count_val,
                        _.implementation,
                    );
                    _.buf_len = 0;
                } else {
                    Blake2bpState.compressToLeaves(
                        &_.leaf_words,
                        _.buf[0..one_stride],
                        &_.count_val,
                        _.implementation,
                    );
                    _.buf_len = @as(u16, @intCast(one_stride));
                    let k: usize = 0;
                    while (k < one_stride) {
                        _.buf[k] = _.buf[one_stride + k];
                        k += 1;
                    }
                }
            }
        }

        const needed_tail = (BLAKE2BP_DEGREE - 1) * BLOCKBYTES + 1;
        let bulk_bytes = saturatingSub(input.len, needed_tail);
        bulk_bytes -= bulk_bytes % one_stride;
        if (bulk_bytes > 0) {
            Blake2bpState.compressToLeaves(
                &_.leaf_words,
                input[0..bulk_bytes],
                &_.count_val,
                _.implementation,
            );
            input = input[bulk_bytes..];
        }

        _.fillBuf(&input);
        return _;
    }

    /// Finalize the state and return a `Hash`. Idempotent and allows further `update()` calls.
    pub fn finalize(): Hash {
        const blen = @as(usize, @intCast(_.buf_len));
        let leaves_copy: [4][8]u64 = _.leaf_words;
        let jobs: [4]Job = [
            Job.init(_.buf[minUsize(0 * BLOCKBYTES, blen)..blen], &leaves_copy[0], _.count_val, LastNode.No),
            Job.init(_.buf[minUsize(1 * BLOCKBYTES, blen)..blen], &leaves_copy[1], _.count_val, LastNode.No),
            Job.init(_.buf[minUsize(2 * BLOCKBYTES, blen)..blen], &leaves_copy[2], _.count_val, LastNode.No),
            Job.init(_.buf[minUsize(3 * BLOCKBYTES, blen)..blen], &leaves_copy[3], _.count_val, LastNode.Yes),
        ];
        compressMany(jobs[0..], _.implementation, Finalize.Yes, Stride.Parallel);

        let root_copy: [8]u64 = _.root_words;
        return finalizeRootWords(&leaves_copy, &root_copy, _.hash_length, _.implementation);
    }

    /// Return the total number of input bytes fed to `update` so far (excluding key blocks).
    pub fn count(): u128 {
        let ret = (_.count_val *% @as(u128, @intCast(BLAKE2BP_DEGREE))) +% @as(u128, @intCast(_.buf_len));
        if (_.is_keyed) {
            ret -= @as(u128, @intCast(BLAKE2BP_DEGREE * BLOCKBYTES));
        }
        return ret;
    }

    /// `Write`-style helper: updates state with `data` and returns `data.len`.
    pub fn write(*_, data: []const u8): usize {
        * = _.update(data);
        return data.len;
    }

    /// No-op flush.
    pub fn flush(*_) {
    }

    /// Format debug string.
    pub fn toDebugString(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            alloc,
            "Blake2bpState {{ count: {d}, hash_length: {d} }}",
            .{ _.count(), _.hash_length },
        );
    }
}

/// Compute the BLAKE2bp hash of a slice of bytes all at once, using default parameters.
pub fn blake2bp(input: []const u8): Hash {
    const p = Blake2bpParams.init();
    return p.hash(input);
}
