// Bytewise incremental streaming Rapidhash V3 hasher.
// Guarantees incremental inputs produce the exact same hash as bulk `rapidhashV3Seeded`.
// 1:1 port of `rapidhash/src/v3/rapid_stream_hasher.rs`.

import {
    DEFAULT_SECRETS,
    rapidMix,
    rapidMum,
    readU32,
    readU64,
} from "./util.cp";
import { RapidSecrets, rapidhashV3Finish } from "./v3.cp";

/// The size of a single rapidhash V3 processing chunk (112 bytes).
pub const STREAM_CHUNK_SIZE: usize = 112;

/// The minimum tail kept in the buffer for reading the final 16 bytes.
pub const STREAM_CHUNK_PREV: usize = 16;

/// Intermediate hasher state for full 112-byte chunks.
/// Mirrors `RapidStreamChunkState`.
pub struct RapidStreamChunkState {
    pub seeds: [7]u64 = [0, 0, 0, 0, 0, 0, 0];
    pub buffer_len: usize = 0;
    pub processed: bool = false;
    pub protected: bool = false;

    pub static fn init(seed: u64, protected: bool): RapidStreamChunkState {
        return RapidStreamChunkState {
            seeds: [seed, seed, seed, seed, seed, seed, seed],
            buffer_len: 0,
            processed: false,
            protected: protected,
        };
    }

    /// Write a 112-byte chunk into the 7 independent seed lanes.
    pub fn chunkWrite(*_, secrets: [7]u64, chunk: []const u8) {
        _.seeds[0] = rapidMix(readU64(chunk, 0) ^ secrets[0], readU64(chunk, 8) ^ _.seeds[0], _.protected);
        _.seeds[1] = rapidMix(readU64(chunk, 16) ^ secrets[1], readU64(chunk, 24) ^ _.seeds[1], _.protected);
        _.seeds[2] = rapidMix(readU64(chunk, 32) ^ secrets[2], readU64(chunk, 40) ^ _.seeds[2], _.protected);
        _.seeds[3] = rapidMix(readU64(chunk, 48) ^ secrets[3], readU64(chunk, 56) ^ _.seeds[3], _.protected);
        _.seeds[4] = rapidMix(readU64(chunk, 64) ^ secrets[4], readU64(chunk, 72) ^ _.seeds[4], _.protected);
        _.seeds[5] = rapidMix(readU64(chunk, 80) ^ secrets[5], readU64(chunk, 88) ^ _.seeds[5], _.protected);
        _.seeds[6] = rapidMix(readU64(chunk, 96) ^ secrets[6], readU64(chunk, 104) ^ _.seeds[6], _.protected);
        _.processed = true;
    }

    /// Reset the chunk state to a fresh seed.
    pub fn reset(*_, seed: u64) {
        _.seeds = [seed, seed, seed, seed, seed, seed, seed];
        _.processed = false;
        _.buffer_len = 0;
    }
}

fn copyBytes(dst: []u8, src: []const u8) {
    let i: usize = 0;
    while (i < src.len && i < dst.len) {
        dst[i] = src[i];
        i += 1;
    }
}

/// Configurable bytewise incremental Rapidhash V3 hasher.
/// Mirrors `RapidStreamHasherInlineV3<'a, AVALANCHE, PROTECTED>` and `RapidStreamHasherV3`.
pub struct RapidStreamHasherV3 {
    pub seed: u64 = 0;
    pub secrets: [7]u64 = DEFAULT_SECRETS;
    pub avalanche: bool = true;
    pub protected: bool = false;
    pub state: RapidStreamChunkState = RapidStreamChunkState {};
    /// `[CHUNK_PREV (16)] + [CHUNK_SIZE (112)]` = 128 bytes.
    pub buffer: [128]u8 = [0; 128];

    /// Create a new `RapidStreamHasherV3` with default `avalanche=true, protected=false`.
    pub static fn init(secrets: RapidSecrets): RapidStreamHasherV3 {
        return RapidStreamHasherV3.initWithOptions(secrets, true, false);
    }

    /// Create a new `RapidStreamHasherV3` with default C++ V3 secrets.
    pub static fn defaultHasher(): RapidStreamHasherV3 {
        return RapidStreamHasherV3.init(RapidSecrets.defaultSecrets());
    }

    /// Create a new `RapidStreamHasherV3` with explicit `avalanche` and `protected` options.
    pub static fn initWithOptions(
        secrets: RapidSecrets,
        avalanche: bool,
        protected: bool,
    ): RapidStreamHasherV3 {
        return RapidStreamHasherV3 {
            seed: secrets.seed,
            secrets: secrets.secrets,
            avalanche: avalanche,
            protected: protected,
            state: RapidStreamChunkState.init(secrets.seed, protected),
            buffer: [0; 128],
        };
    }

    /// Write data to the stream hasher.
    pub fn write(*_, data: []const u8) {
        if (STREAM_CHUNK_SIZE < _.state.buffer_len + data.len) {
            _.writeInner(data);
            return;
        }
        const start = STREAM_CHUNK_PREV + _.state.buffer_len;
        const end = start + data.len;
        copyBytes(_.buffer[start..end], data);
        _.state.buffer_len += data.len;
    }

    /// Cold write path: flushes the 112-byte buffer chunk and processes full chunks from `data`.
    fn writeInner(*_, data: []const u8) {
        const copy_bytes = STREAM_CHUNK_SIZE - _.state.buffer_len;
        const start = STREAM_CHUNK_PREV + _.state.buffer_len;
        copyBytes(_.buffer[start..STREAM_CHUNK_PREV + STREAM_CHUNK_SIZE], data[0..copy_bytes]);

        // Process the filled buffer chunk
        _.state.chunkWrite(_.secrets, _.buffer[STREAM_CHUNK_PREV..STREAM_CHUNK_PREV + STREAM_CHUNK_SIZE]);

        // Process full chunks directly from remaining_data while keeping at least 1 byte for finish()
        const remaining = data[copy_bytes..data.len];
        const stop: usize = if (remaining.len > 0) ((remaining.len - 1) / STREAM_CHUNK_SIZE) * STREAM_CHUNK_SIZE else 0;

        let pos: usize = 0;
        let has_chunk_last = false;
        let last_chunk_start: usize = 0;
        while (pos < stop) {
            _.state.chunkWrite(_.secrets, remaining[pos..pos + STREAM_CHUNK_SIZE]);
            has_chunk_last = true;
            last_chunk_start = pos;
            pos += STREAM_CHUNK_SIZE;
        }

        // Preserve final 16 bytes of the last processed chunk in buffer[0..16]
        if (has_chunk_last) {
            const tail_start = last_chunk_start + STREAM_CHUNK_SIZE - STREAM_CHUNK_PREV;
            copyBytes(_.buffer[0..STREAM_CHUNK_PREV], remaining[tail_start..tail_start + STREAM_CHUNK_PREV]);
        } else {
            const buf_tail_start = STREAM_CHUNK_PREV + STREAM_CHUNK_SIZE - STREAM_CHUNK_PREV;
            let tmp: [16]u8 = [0; 16];
            copyBytes(tmp[0..16], _.buffer[buf_tail_start..buf_tail_start + STREAM_CHUNK_PREV]);
            copyBytes(_.buffer[0..STREAM_CHUNK_PREV], tmp[0..16]);
        }

        // Copy remaining unprocessed bytes into buffer[16..]
        const unprocessed = remaining[pos..remaining.len];
        copyBytes(_.buffer[STREAM_CHUNK_PREV..STREAM_CHUNK_PREV + unprocessed.len], unprocessed);
        _.state.buffer_len = unprocessed.len;
    }

    /// Finalize and return the 64-bit Rapidhash V3 digest without mutating state.
    pub fn finish(): u64 {
        let seed = _.seed;
        let a: u64 = 0;
        let b: u64 = 0;
        let remainder: u64 = 0;

        if (!_.state.processed && _.state.buffer_len <= 16) {
            const data = _.buffer[STREAM_CHUNK_PREV..STREAM_CHUNK_PREV + _.state.buffer_len];
            if (data.len >= 4) {
                seed ^= @as(u64, data.len);
                if (data.len >= 8) {
                    const plast = data.len - 8;
                    a = readU64(data, 0);
                    b = readU64(data, plast);
                } else {
                    const plast = data.len - 4;
                    a = @as(u64, readU32(data, 0));
                    b = @as(u64, readU32(data, plast));
                }
            } else if (data.len > 0) {
                a = (@as(u64, data[0]) << 45) | @as(u64, data[data.len - 1]);
                b = @as(u64, data[data.len >> 1]);
            }
            remainder = @as(u64, data.len);
        } else {
            if (_.state.processed) {
                seed = _.state.seeds[0]
                    ^ _.state.seeds[1]
                    ^ _.state.seeds[2]
                    ^ _.state.seeds[3]
                    ^ _.state.seeds[4]
                    ^ _.state.seeds[5]
                    ^ _.state.seeds[6];
            }

            const slice = _.buffer[STREAM_CHUNK_PREV..STREAM_CHUNK_PREV + _.state.buffer_len];
            if (slice.len > 16) {
                seed = rapidMix(readU64(slice, 0) ^ _.secrets[2], readU64(slice, 8) ^ seed, _.protected);
                if (slice.len > 32) {
                    seed = rapidMix(readU64(slice, 16) ^ _.secrets[2], readU64(slice, 24) ^ seed, _.protected);
                    if (slice.len > 48) {
                        seed = rapidMix(readU64(slice, 32) ^ _.secrets[1], readU64(slice, 40) ^ seed, _.protected);
                        if (slice.len > 64) {
                            seed = rapidMix(readU64(slice, 48) ^ _.secrets[1], readU64(slice, 56) ^ seed, _.protected);
                            if (slice.len > 80) {
                                seed = rapidMix(readU64(slice, 64) ^ _.secrets[2], readU64(slice, 72) ^ seed, _.protected);
                                if (slice.len > 96) {
                                    seed = rapidMix(readU64(slice, 80) ^ _.secrets[1], readU64(slice, 88) ^ seed, _.protected);
                                }
                            }
                        }
                    }
                }
            }

            const full_buf = _.buffer[0..STREAM_CHUNK_PREV + _.state.buffer_len];
            a = readU64(full_buf, full_buf.len - 16) ^ @as(u64, slice.len);
            b = readU64(full_buf, full_buf.len - 8);
            remainder = @as(u64, _.state.buffer_len);
        }

        a ^= _.secrets[1];
        b ^= seed;

        const m = rapidMum(a, b, _.protected);
        a = m.lo;
        b = m.hi;

        if (_.avalanche) {
            return rapidhashV3Finish(a, b, remainder, _.secrets, _.protected);
        }
        return a ^ b;
    }

    /// Reset the stream hasher so its buffer can be reused.
    pub fn reset(*_) {
        _.state.reset(_.seed);
    }
}
