// packages/blake2b-simd/src/state.cp
// 1:1 port of blake2b_simd 1.0.5 `Params`, `State`, `Hash`, and `blake2b()` from `src/lib.rs`.

const std = @import("std");
import {
            OUTBYTES,
    KEYBYTES,
    SALTBYTES,
    PERSONALBYTES,
    BLOCKBYTES,
    IV,
    readLeU64,
    stateWordsToBytes,
    constantTimeEq,
    copyBytes,
    HexString,
} from "./constants.cp";
import {
    Finalize,
    LastNode,
    Stride,
    lastNodeYes,
    wrappingAddCount,
    saturatingSub,
    minUsize,
} from "./guts.cp";
import { Implementation } from "./dispatch.cp";

/// A finalized BLAKE2b / BLAKE2bp hash, with constant-time equality.
pub struct Hash {
    pub bytes: [OUTBYTES]u8,
    pub len_bytes: u8,

    /// Construct a full-length 64-byte `Hash` from a `[OUTBYTES]u8` array.
    pub static fn fromArray(raw: [OUTBYTES]u8): Hash {
        return Hash {
            bytes: raw,
            len_bytes: @as(u8, @intCast(OUTBYTES)),
        };
    }

    /// Construct a `Hash` from raw bytes and explicit output length (`1..=OUTBYTES`).
    pub static fn fromRaw(raw: [OUTBYTES]u8, length: u8): Hash {
        return Hash {
            bytes: raw,
            len_bytes: length,
        };
    }

    /// Convert the hash to a byte slice of length `hash_length`.
    /// Note that if you're using BLAKE2 as a MAC, use `eq()` / `eqBytes()` for constant-time comparison.
    pub fn asBytes(): []const u8 {
        return _.bytes[0..@as(usize, @intCast(_.len_bytes))];
    }

    /// Convert the hash to a full 64-byte array.
    pub fn asArray(): [OUTBYTES]u8 {
        return _.bytes;
    }

    /// Returns the length of this hash in bytes.
    pub fn len(): usize {
        return @as(usize, @intCast(_.len_bytes));
    }

    /// Convert the hash to a lowercase hexadecimal stack `HexString`.
    pub fn toHex(): HexString {
        return HexString.fromBytes(_.asBytes());
    }

    /// Constant-time equality comparison against another `Hash`.
    pub fn eq(other: Hash): bool {
        return constantTimeEq(_.asBytes(), other.asBytes());
    }

    /// Constant-time equality comparison against an arbitrary byte slice.
    pub fn eqBytes(other: []const u8): bool {
        return constantTimeEq(_.asBytes(), other);
    }

    /// Format debug representation `Hash(0x...)`.
    pub fn toDebugString(alloc: std.mem.Allocator): ![]u8 {
        const hex = _.toHex();
        return std.fmt.allocPrint(alloc, "Hash(0x{s})", .{hex.asStr()});
    }
}

/// A parameter builder that exposes all the non-default BLAKE2b features.
///
/// Apart from `hash_length`, which controls the length of the final `Hash`,
/// all of these parameters are associated data mixed with the input.
pub struct Params {
    pub hash_length_val: u8,
    pub key_length_val: u8,
    pub key_block: [BLOCKBYTES]u8,
    pub salt_bytes: [SALTBYTES]u8,
    pub personal_bytes: [PERSONALBYTES]u8,
    pub fanout_val: u8,
    pub max_depth_val: u8,
    pub max_leaf_length_val: u32,
    pub node_offset_val: u64,
    pub node_depth_val: u8,
    pub inner_hash_length_val: u8,
    pub last_node_val: LastNode,
    pub implementation: Implementation,

    /// Equivalent to `Params.defaultParams()`.
    pub static fn init(): Params {
        return Params {
            hash_length_val: @as(u8, @intCast(OUTBYTES)),
            key_length_val: 0,
            key_block: [0; BLOCKBYTES],
            salt_bytes: [0; SALTBYTES],
            personal_bytes: [0; PERSONALBYTES],
            // NOTE: fanout and max_depth default to 1 (sequential), not 0!
            fanout_val: 1,
            max_depth_val: 1,
            max_leaf_length_val: 0,
            node_offset_val: 0,
            node_depth_val: 0,
            inner_hash_length_val: 0,
            last_node_val: LastNode.No,
            implementation: Implementation.detect(),
        };
    }

    /// Default BLAKE2b parameters (64-byte unkeyed sequential hash).
    pub static fn defaultParams(): Params {
        return Params.init();
    }

    /// Compute the 8 initial state words XORed with the parameter block.
    pub fn toWords(): [8]u64 {
        const w0 = IV[0] ^
            @as(u64, @intCast(_.hash_length_val)) ^
            (@as(u64, @intCast(_.key_length_val)) << 8) ^
            (@as(u64, @intCast(_.fanout_val)) << 16) ^
            (@as(u64, @intCast(_.max_depth_val)) << 24) ^
            (@as(u64, @intCast(_.max_leaf_length_val)) << 32);
        const w1 = IV[1] ^ _.node_offset_val;
        const w2 = IV[2] ^
            @as(u64, @intCast(_.node_depth_val)) ^
            (@as(u64, @intCast(_.inner_hash_length_val)) << 8);
        const w3 = IV[3];
        const w4 = IV[4] ^ readLeU64(_.salt_bytes[0..], 0);
        const w5 = IV[5] ^ readLeU64(_.salt_bytes[0..], 8);
        const w6 = IV[6] ^ readLeU64(_.personal_bytes[0..], 0);
        const w7 = IV[7] ^ readLeU64(_.personal_bytes[0..], 8);
        return [ w0, w1, w2, w3, w4, w5, w6, w7 ];
    }

    /// Hash an input all at once with these parameters.
    pub fn hash(input: []const u8): Hash {
        if (_.key_length_val > 0) {
            let st = _.toState();
            * = st.update(input);
            return st.finalize();
        }
        let words = _.toWords();
        _.implementation.compress1Loop(
            input,
            &words,
            0,
            _.last_node_val,
            Finalize.Yes,
            Stride.Serial,
        );
        return Hash.fromRaw(stateWordsToBytes(&words), _.hash_length_val);
    }

    /// Construct a `State` object based on these parameters, for hashing incrementally.
    pub fn toState(): State {
        const p = _;
        return State.withParams(&p);
    }

    /// Set the length of the final hash in bytes, from 1 to `OUTBYTES` (64).
    pub fn hashLength(*_, length: usize): *Params {
        if (length < 1 || length > OUTBYTES) {
            @panic("Bad hash length");
        }
        _.hash_length_val = @as(u8, @intCast(length));
        return _;
    }

    /// Use a secret key, so that BLAKE2 acts as a MAC. Maximum key length is `KEYBYTES` (64).
    pub fn key(*_, key_slice: []const u8): *Params {
        if (key_slice.len > KEYBYTES) {
            @panic("Bad key length");
        }
        _.key_length_val = @as(u8, @intCast(key_slice.len));
        _.key_block = [0; BLOCKBYTES];
        copyBytes(_.key_block[0..key_slice.len], key_slice);
        return _;
    }

    /// At most `SALTBYTES` (16). Shorter salts are zero-padded.
    pub fn salt(*_, salt_slice: []const u8): *Params {
        if (salt_slice.len > SALTBYTES) {
            @panic("Bad salt length");
        }
        _.salt_bytes = [0; SALTBYTES];
        copyBytes(_.salt_bytes[0..salt_slice.len], salt_slice);
        return _;
    }

    /// At most `PERSONALBYTES` (16). Shorter personalizations are zero-padded.
    pub fn personal(*_, personalization: []const u8): *Params {
        if (personalization.len > PERSONALBYTES) {
            @panic("Bad personalization length");
        }
        _.personal_bytes = [0; PERSONALBYTES];
        copyBytes(_.personal_bytes[0..personalization.len], personalization);
        return _;
    }

    /// From 0 (unlimited) to 255. Default is 1 (sequential).
    pub fn fanout(*_, val: u8): *Params {
        _.fanout_val = val;
        return _;
    }

    /// From 0 (BLAKE2X) through 1 (default, sequential) to 255 (unlimited).
    pub fn maxDepth(*_, depth: u8): *Params {
        _.max_depth_val = depth;
        return _;
    }

    /// From 0 (default, unlimited or sequential) to `2^32 - 1`.
    pub fn maxLeafLength(*_, length: u32): *Params {
        _.max_leaf_length_val = length;
        return _;
    }

    /// From 0 (default) to `2^64 - 1`.
    pub fn nodeOffset(*_, offset: u64): *Params {
        _.node_offset_val = offset;
        return _;
    }

    /// From 0 (default, leaf or sequential) to 255.
    pub fn nodeDepth(*_, depth: u8): *Params {
        _.node_depth_val = depth;
        return _;
    }

    /// From 0 (default, sequential) to `OUTBYTES` (64).
    pub fn innerHashLength(*_, length: usize): *Params {
        if (length > OUTBYTES) {
            @panic("Bad inner hash length");
        }
        _.inner_hash_length_val = @as(u8, @intCast(length));
        return _;
    }

    /// Indicates the rightmost node in a row.
    pub fn lastNode(*_, flag: bool): *Params {
        _.last_node_val = if (flag) LastNode.Yes else LastNode.No;
        return _;
    }

    /// Force the portable scalar implementation (useful for cross-backend testing).
    pub fn forcePortable(*_): *Params {
        _.implementation = Implementation.portable();
        return _;
    }

    /// Force the 2-way SSE4.1-style implementation.
    pub fn forceSse41(*_): *Params {
        _.implementation = Implementation.sse41IfSupported() ?? Implementation.portable();
        return _;
    }

    /// Force the 4-way AVX2-style implementation.
    pub fn forceAvx2(*_): *Params {
        _.implementation = Implementation.avx2IfSupported() ?? Implementation.portable();
        return _;
    }

    /// Format debug string (does not leak secret key bytes).
    pub fn toDebugString(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            alloc,
            "Params {{ hash_length: {d}, key_length: {d}, fanout: {d}, max_depth: {d}, max_leaf_length: {d}, node_offset: {d}, node_depth: {d}, inner_hash_length: {d}, last_node: {} }}",
            .{
                _.hash_length_val,
                _.key_length_val,
                _.fanout_val,
                _.max_depth_val,
                _.max_leaf_length_val,
                _.node_offset_val,
                _.node_depth_val,
                _.inner_hash_length_val,
                lastNodeYes(_.last_node_val),
            },
        );
    }
}

/// An incremental hasher for BLAKE2b.
///
/// To construct a `State` with non-default parameters, see `Params.toState()`.
pub struct State {
    pub words: [8]u64,
    pub count_val: u128,
    pub buf: [BLOCKBYTES]u8,
    pub buflen: u8,
    pub last_node: LastNode,
    pub hash_length: u8,
    pub implementation: Implementation,
    pub is_keyed: bool,

    /// Equivalent to `State.defaultState()` or `Params.init().toState()`.
    pub static fn init(): State {
        const p = Params.init();
        return State.withParams(&p);
    }

    /// Default BLAKE2b incremental state.
    pub static fn defaultState(): State {
        return State.init();
    }

    /// Construct a `State` from explicit `Params`.
    pub static fn withParams(params: *const Params): State {
        let st = State {
            words: params.toWords(),
            count_val: 0,
            buf: [0; BLOCKBYTES],
            buflen: 0,
            last_node: params.last_node_val,
            hash_length: params.hash_length_val,
            implementation: params.implementation,
            is_keyed: params.key_length_val > 0,
        };
        if (st.is_keyed) {
            st.buf = params.key_block;
            st.buflen = @as(u8, @intCast(BLOCKBYTES));
        }
        return st;
    }

    /// Fill internal 128-byte buffer from `*input` and advance `*input`.
    pub fn fillBuf(*_, input: *[]const u8) {
        const blen = @as(usize, @intCast(_.buflen));
        const take = minUsize(BLOCKBYTES - blen, input.*.len);
        copyBytes(_.buf[blen..blen + take], input.*[0..take]);
        _.buflen = @as(u8, @intCast(blen + take));
        input.* = input.*[take..];
    }

    /// If the state has buffered input, try to complete the block and compress it only if more input remains.
    pub fn compressBufferIfPossible(*_, input: *[]const u8) {
        if (_.buflen > 0) {
            _.fillBuf(input);
            if (input.*.len > 0) {
                _.implementation.compress1Loop(
                    _.buf[0..BLOCKBYTES],
                    &_.words,
                    _.count_val,
                    _.last_node,
                    Finalize.No,
                    Stride.Serial,
                );
                _.count_val = wrappingAddCount(_.count_val, @as(u128, @intCast(BLOCKBYTES)));
                _.buflen = 0;
            }
        }
    }

    /// Add input to the hash. Can be called any number of times.
    pub fn update(*_, raw_input: []const u8): *State {
        let input = raw_input;
        _.compressBufferIfPossible(&input);

        let end = saturatingSub(input.len, 1);
        end -= end % BLOCKBYTES;
        if (end > 0) {
            _.implementation.compress1Loop(
                input[0..end],
                &_.words,
                _.count_val,
                _.last_node,
                Finalize.No,
                Stride.Serial,
            );
            _.count_val = wrappingAddCount(_.count_val, @as(u128, @intCast(end)));
            input = input[end..];
        }

        _.fillBuf(&input);
        return _;
    }

    /// Finalize the state and return a `Hash`.
    /// Idempotent: calling multiple times gives the same result and allows further `update()` calls.
    pub fn finalize(): Hash {
        let words_copy: [8]u64 = [
            _.words[0], _.words[1], _.words[2], _.words[3],
            _.words[4], _.words[5], _.words[6], _.words[7],
        ];
        const blen = @as(usize, @intCast(_.buflen));
        _.implementation.compress1Loop(
            _.buf[0..blen],
            &words_copy,
            _.count_val,
            _.last_node,
            Finalize.Yes,
            Stride.Serial,
        );
        return Hash.fromRaw(stateWordsToBytes(&words_copy), _.hash_length);
    }

    /// Set a flag indicating that this is the last node of its level in a tree hash.
    pub fn setLastNode(*_, flag: bool): *State {
        _.last_node = if (flag) LastNode.Yes else LastNode.No;
        return _;
    }

    /// Return the total number of input bytes fed to `update` so far (excluding key block).
    pub fn count(): u128 {
        let ret = wrappingAddCount(_.count_val, @as(u128, @intCast(_.buflen)));
        if (_.is_keyed) {
            ret -= @as(u128, @intCast(BLOCKBYTES));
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

    /// Format debug string (does not leak internal state words).
    pub fn toDebugString(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            alloc,
            "State {{ count: {d}, hash_length: {d}, last_node: {} }}",
            .{ _.count(), _.hash_length, lastNodeYes(_.last_node) },
        );
    }
}

/// Compute the BLAKE2b hash of a slice of bytes all at once, using default parameters.
pub fn blake2b(input: []const u8): Hash {
    const p = Params.init();
    return p.hash(input);
}
