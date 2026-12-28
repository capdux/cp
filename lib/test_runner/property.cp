// Origin: Absorbed from _ref/blood/pkg/verify (MIT, anomalyco/blood)
// ============================================================================
// lib/test_runner/property.cp — Property-Based Testing, ShortLex Tape Shrinking
// & `cp1_` Deterministic Replay Tokens (Pure Safe CP Strict-RAII)
// ============================================================================

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

/// Deterministic SplitMix64 step updating `state` in place and returning the mixed `u64`.
pub fn splitMix64Next(state: *u64): u64 {
    state.* +%= 0x9e3779b97f4a7c15;
    let z: u64 = state.*;
    z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

/// Derives a reproducible per-trial 64-bit seed from `(base_seed, trial_idx)`.
pub fn deriveTrialSeed(base_seed: u64, trial_idx: u64): u64 {
    let s: u64 = if (base_seed == 0) 0x9e3779b97f4a7c15 else base_seed;
    const mixed = splitMix64Next(*s);
    let t: u64 = mixed +% (trial_idx *% 0x9e3779b97f4a7c15);
    return splitMix64Next(*t);
}

/// Deterministic SplitMix64-seeded choice stream that records every drawn `u64` decision
/// into `choices: ManagedVec<u64>` and supports strict replay and assumption rejection.
pub struct ChoiceTape {
    pub alloc: std.mem.Allocator,
    pub seed: u64 = 1,
    pub rng_state: u64 = 0x9e3779b97f4a7c15,
    pub choices: ManagedVec<u64>,
    pub replay_mode: bool = false,
    pub cursor: usize = 0,
    pub max_draws: usize = 4096,
    pub rejected: bool = false,
    pub draw_limit_hit: bool = false,
    pub replay_exhausted: bool = false,

    pub static fn init(alloc: std.mem.Allocator, seed: u64): ChoiceTape {
        return ChoiceTape.initWithLimit(alloc, seed, 4096);
    }

    pub static fn initWithLimit(alloc: std.mem.Allocator, seed: u64, max_draws: usize): ChoiceTape {
        const init_rng: u64 = if (seed == 0) 0x9e3779b97f4a7c15 else seed;
        return ChoiceTape{
            alloc: alloc,
            seed: seed,
            rng_state: init_rng,
            choices: ManagedVec<u64>.init(alloc),
            replay_mode: false,
            cursor: 0,
            max_draws: max_draws,
            rejected: false,
            draw_limit_hit: false,
            replay_exhausted: false,
        };
    }

    pub static fn fromChoices(alloc: std.mem.Allocator, seed: u64, recorded: []const u64): ChoiceTape {
        let vec = ManagedVec<u64>.init(alloc);
        let init_rejected = false;
        if (recorded.len > 0) {
            vec.appendSlice(recorded) catch {
                init_rejected = true;
            };
        }
        const init_rng: u64 = if (seed == 0) 0x9e3779b97f4a7c15 else seed;
        return ChoiceTape{
            alloc: alloc,
            seed: seed,
            rng_state: init_rng,
            choices: move vec,
            replay_mode: true,
            cursor: 0,
            max_draws: if (recorded.len > 0) recorded.len else 1,
            rejected: init_rejected,
            draw_limit_hit: false,
            replay_exhausted: false,
        };
    }

    /// Marks the current trial rejected if `cond` is false and returns `cond`.
    pub fn assume(*_, cond: bool): bool {
        if (!cond) {
            _.rejected = true;
            return false;
        }
        return true;
    }

    pub fn isRejected(): bool {
        return _.rejected;
    }

    pub fn drawCount(): usize {
        if (_.replay_mode) {
            const total = _.choices.length();
            return if (_.cursor <= total) _.cursor else total;
        }
        return _.choices.length();
    }

    pub fn drawnSlice(): []const u64 {
        return _.recordedChoices();
    }

    pub fn recordedChoices(): []const u64 {
        const all = _.choices.asSlice();
        if (_.replay_mode) {
            const count = if (_.cursor <= all.len) _.cursor else all.len;
            return all[0..count];
        }
        return all;
    }

    fn drawBoundedInternal(*_, bound: u64): u64 {
        if (_.rejected) return 0;
        if (_.replay_mode) {
            const all = _.choices.asSlice();
            if (_.cursor < all.len) {
                const raw = all[_.cursor];
                _.cursor += 1;
                if (bound > 0 && raw >= bound) {
                    return raw % bound;
                }
                return raw;
            }
            _.replay_exhausted = true;
            _.rejected = true;
            return 0;
        }
        if (_.choices.length() >= _.max_draws) {
            _.draw_limit_hit = true;
            _.rejected = true;
            return 0;
        }
        const raw = splitMix64Next(*_.rng_state);
        const val: u64 = if (bound == 0) raw else (raw % bound);
        _.choices.push(val) catch {
            _.rejected = true;
            return 0;
        };
        return val;
    }

    /// Draws an unconstrained 64-bit unsigned integer.
    pub fn drawU64(*_): u64 {
        return _.drawBoundedInternal(0);
    }

    /// Draws a boolean (`false` encoded as `0`, `true` encoded as `1`).
    pub fn drawBool(*_): bool {
        return _.drawBoundedInternal(2) != 0;
    }

    /// Draws a uniform integer in `[0, n)` (returns `0` when `n <= 1`).
    pub fn pick(*_, n: u64): u64 {
        if (n <= 1) return 0;
        return _.drawBoundedInternal(n);
    }

    /// Draws an unsigned integer in the inclusive range `[lo, hi]`.
    pub fn uintSpan(*_, lo: u64, hi: u64): u64 {
        if (hi <= lo) return lo;
        const span: u64 = hi - lo;
        if (span == std.math.maxInt(u64)) {
            return _.drawU64();
        }
        return lo + _.drawBoundedInternal(span + 1);
    }

    /// Draws a signed integer in the inclusive range `[lo, hi]`.
    pub fn intSpan(*_, lo: i64, hi: i64): i64 {
        if (hi <= lo) return lo;
        const diff: i128 = (hi as i128) - (lo as i128);
        const span: u64 = diff as u64;
        const offset: u64 = if (span == std.math.maxInt(u64)) _.drawU64() else _.drawBoundedInternal(span + 1);
        const res: i128 = (lo as i128) + (offset as i128);
        return res as i64;
    }

    /// Draws a byte buffer of length in `[0, max_len]`.
    pub fn drawBytes(*_, max_len: usize): OwnedBytes {
        let out = OwnedBytes.init(_.alloc);
        const target_len: usize = _.pick((max_len as u64) + 1) as usize;
        if (_.rejected || target_len == 0) return out;
        out.reserve(target_len) catch {
            _.rejected = true;
            return out;
        };
        let i: usize = 0;
        while (i < target_len) : (i += 1) {
            const b: u8 = _.drawBoundedInternal(256) as u8;
            if (_.rejected) break;
            out.appendByte(b) catch {
                _.rejected = true;
                break;
            };
        }
        return out;
    }

    /// Draws a printable ASCII string (`0x20..=0x7e`) of length in `[0, max_len]`.
    pub fn drawAscii(*_, max_len: usize): OwnedBytes {
        let out = OwnedBytes.init(_.alloc);
        const target_len: usize = _.pick((max_len as u64) + 1) as usize;
        if (_.rejected || target_len == 0) return out;
        out.reserve(target_len) catch {
            _.rejected = true;
            return out;
        };
        let i: usize = 0;
        while (i < target_len) : (i += 1) {
            const b: u8 = (32 + _.drawBoundedInternal(95)) as u8;
            if (_.rejected) break;
            out.appendByte(b) catch {
                _.rejected = true;
                break;
            };
        }
        return out;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.choices.deinit();
    }
}

/// Decoded `cp1_` replay token containing the original seed and choice vector.
pub struct DecodedReplay {
    pub seed: u64 = 0,
    pub choices: ManagedVec<u64>,

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.choices.deinit();
    }
}

const HEX_LOWER: []const u8 = "0123456789abcdef";

fn appendHexU64(out: *OwnedBytes, val: u64) {
    let shift: u6 = 60;
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        const nib: usize = ((val >> shift) & 0x0f) as usize;
        out.appendByte(HEX_LOWER[nib]) catch return;
        if (shift >= 4) {
            shift -= 4;
        }
    }
}

fn appendUsizeDecimal(out: *OwnedBytes, val: usize) {
    let tmp: [32]u8 = undefined;
    let n: usize = val;
    if (n == 0) {
        out.appendByte('0') catch return;
        return;
    }
    let idx: usize = 0;
    while (n > 0) {
        tmp[idx] = ('0' as usize + (n % 10)) as u8;
        n /= 10;
        idx += 1;
    }
    while (idx > 0) {
        idx -= 1;
        out.appendByte(tmp[idx]) catch return;
    }
}

fn hexNibble(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

fn parseHexU64Exact(slice: []const u8): u64? {
    if (slice.len != 16) return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        const nib = hexNibble(slice[i]) orelse return null;
        acc = (acc << 4) | (nib as u64);
    }
    return acc;
}

/// Encodes `(seed, choices)` into compact hex format `cp1_<16hex_seed>_<len>_<choices_hex>`.
pub fn encodeReplayToken(alloc: std.mem.Allocator, seed: u64, choices: []const u64): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.reserve(32 + choices.len * 16) catch return out;
    out.appendSlice("cp1_") catch return out;
    appendHexU64(*out, seed);
    out.appendByte('_') catch return out;
    appendUsizeDecimal(*out, choices.len);
    out.appendByte('_') catch return out;
    let i: usize = 0;
    while (i < choices.len) : (i += 1) {
        appendHexU64(*out, choices[i]);
    }
    return out;
}

/// Decodes a `cp1_<16hex_seed>_<len>_<choices_hex>` token into `DecodedReplay`.
pub fn decodeReplayToken(alloc: std.mem.Allocator, token: []const u8): DecodedReplay? {
    // Minimum valid token: "cp1_" (4) + 16 hex + "_" (1) + "0" (1) + "_" (1) = 23 bytes
    if (token.len < 23) return null;
    if (!std.mem.eql(u8, token[0..4], "cp1_")) return null;
    const seed = parseHexU64Exact(token[4..20]) orelse return null;
    if (token[20] != '_') return null;

    let pos: usize = 21;
    let len_val: usize = 0;
    let len_digits: usize = 0;
    while (pos < token.len && token[pos] != '_') : (pos += 1) {
        const c = token[pos];
        if (c < '0' || c > '9') return null;
        if (len_val > 65536) return null;
        len_val = len_val * 10 + ((c - '0') as usize);
        len_digits += 1;
    }
    if (len_digits == 0 || pos >= token.len || token[pos] != '_') return null;
    pos += 1;

    if (len_val > 65536) return null;
    const expected_hex_bytes = len_val * 16;
    if (token.len - pos != expected_hex_bytes) return null;

    let vec = ManagedVec<u64>.init(alloc);
    if (len_val > 0) {
        vec.reserve(len_val) catch return null;
        let i: usize = 0;
        while (i < len_val) : (i += 1) {
            const start = pos + i * 16;
            const parsed = parseHexU64Exact(token[start .. start + 16]) orelse return null;
            vec.push(parsed) catch return null;
        }
    }
    return DecodedReplay{
        seed: seed,
        choices: move vec,
    };
}

/// Reads the `CAP_TEST_REPLAY` environment variable if set and non-empty.
pub fn getEnvReplayToken(): ([]const u8)? {
    if (raw_ptr := std.c.getenv("CAP_TEST_REPLAY")) {
        const s = std.mem.span(raw_ptr);
        if (s.len > 0) return s;
    }
    return null;
}

/// Metrics produced by ShortLex choice-tape shrinking.
pub struct ShrinkStats {
    pub replays: usize = 0,
    pub accepted_shrinks: usize = 0,
    pub original_draws: usize = 0,
    pub shrunk_draws: usize = 0,
    pub exhausted: bool = false,
}

/// Result of `shrinkChoices`: minimal failing choice vector and shrink telemetry.
pub struct ShrinkResult {
    pub choices: ManagedVec<u64>,
    pub stats: ShrinkStats = ShrinkStats{},

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.choices.deinit();
    }
}

fn copySliceInto(dst: *ManagedVec<u64>, src: []const u64) {
    dst.clearRetainingCapacity();
    if (src.len > 0) {
        dst.appendSlice(src) catch return;
    }
}

fn buildWithoutRange(dst: *ManagedVec<u64>, src: []const u64, rm_start: usize, rm_end: usize) {
    dst.clearRetainingCapacity();
    if (rm_start > 0) {
        dst.appendSlice(src[0..rm_start]) catch return;
    }
    if (rm_end < src.len) {
        dst.appendSlice(src[rm_end..src.len]) catch return;
    }
}

/// ShortLex choice-vector shrinker:
///   (1) Chunk/suffix deletion (empty, binary-chop chunks, single-element deletion)
///   (2) Zeroing & binary-search value minimization toward `0`
///   (3) Adjacent out-of-order swap minimization
/// `predicate(candidate: []const u64): bool` must return `true` when `candidate` STILL FAILS.
pub fn shrinkChoices(
    alloc: std.mem.Allocator,
    initial_choices: []const u64,
    max_replays: usize,
    predicate: auto,
): ShrinkResult {
    let best = ManagedVec<u64>.init(alloc);
    let cand = ManagedVec<u64>.init(alloc);
    if (initial_choices.len > 0) {
        best.appendSlice(initial_choices) catch {};
    }

    let stats = ShrinkStats{
        replays: 0,
        accepted_shrinks: 0,
        original_draws: initial_choices.len,
        shrunk_draws: best.length(),
        exhausted: false,
    };

    if (max_replays > 0 && best.length() > 0) {
        let improved = true;
        while (improved && stats.replays < max_replays && best.length() > 0) {
            improved = false;

            // Pass 1a: Try empty choice tape first.
            if (best.length() > 0 && stats.replays < max_replays) {
                cand.clearRetainingCapacity();
                stats.replays += 1;
                if (predicate(cand.asSlice())) {
                    best.clearRetainingCapacity();
                    stats.accepted_shrinks += 1;
                    improved = true;
                    break;
                }
            }

            // Pass 1b: Binary-chop chunk & suffix deletion.
            let chunk: usize = best.length() / 2;
            while (chunk > 0 && stats.replays < max_replays && best.length() > 0) {
                // Try suffix chop of size `chunk` first.
                if (chunk < best.length()) {
                    const keep_len = best.length() - chunk;
                    copySliceInto(*cand, best.asSlice()[0..keep_len]);
                    stats.replays += 1;
                    if (predicate(cand.asSlice())) {
                        copySliceInto(*best, cand.asSlice());
                        stats.accepted_shrinks += 1;
                        improved = true;
                        if (chunk > best.length() / 2) {
                            chunk = best.length() / 2;
                        }
                        continue;
                    }
                }

                // Try removing chunks of size `chunk` across the tape.
                let pos: usize = 0;
                let deleted_any = false;
                while (pos < best.length() && stats.replays < max_replays) {
                    const end_pos = if (pos + chunk <= best.length()) pos + chunk else best.length();
                    if (end_pos - pos < best.length()) {
                        buildWithoutRange(*cand, best.asSlice(), pos, end_pos);
                        stats.replays += 1;
                        if (predicate(cand.asSlice())) {
                            copySliceInto(*best, cand.asSlice());
                            stats.accepted_shrinks += 1;
                            improved = true;
                            deleted_any = true;
                            continue;
                        }
                    }
                    pos += chunk;
                }
                if (deleted_any && chunk > best.length() / 2) {
                    chunk = best.length() / 2;
                } else {
                    chunk /= 2;
                }
            }

            // Pass 1c: Single-element deletion (right-to-left).
            if (best.length() > 0 && stats.replays < max_replays) {
                let idx: usize = best.length();
                while (idx > 0 && stats.replays < max_replays) {
                    idx -= 1;
                    buildWithoutRange(*cand, best.asSlice(), idx, idx + 1);
                    stats.replays += 1;
                    if (predicate(cand.asSlice())) {
                        copySliceInto(*best, cand.asSlice());
                        stats.accepted_shrinks += 1;
                        improved = true;
                    }
                }
            }

            // Pass 2: Zeroing and binary-search minimization toward 0 for every element.
            let elem_i: usize = 0;
            while (elem_i < best.length() && stats.replays < max_replays) : (elem_i += 1) {
                const cur_val = best.asSlice()[elem_i];
                if (cur_val == 0) continue;

                // Fast path: try zero directly.
                copySliceInto(*cand, best.asSlice());
                cand.asMutSlice()[elem_i] = 0;
                stats.replays += 1;
                if (predicate(cand.asSlice())) {
                    best.asMutSlice()[elem_i] = 0;
                    stats.accepted_shrinks += 1;
                    improved = true;
                    continue;
                }

                // Binary search in (lo, hi] where `lo` passes/rejects and `hi` still fails.
                let lo: u64 = 0;
                let hi: u64 = cur_val;
                while (lo + 1 < hi && stats.replays < max_replays) {
                    const mid: u64 = lo + (hi - lo) / 2;
                    copySliceInto(*cand, best.asSlice());
                    cand.asMutSlice()[elem_i] = mid;
                    stats.replays += 1;
                    if (predicate(cand.asSlice())) {
                        hi = mid;
                        best.asMutSlice()[elem_i] = mid;
                        stats.accepted_shrinks += 1;
                        improved = true;
                    } else {
                        lo = mid;
                    }
                }
            }

            // Pass 3: Adjacent swap minimization (ShortLex order).
            if (best.length() >= 2 && stats.replays < max_replays) {
                let sw_i: usize = 0;
                while (sw_i + 1 < best.length() && stats.replays < max_replays) : (sw_i += 1) {
                    const slice = best.asSlice();
                    if (slice[sw_i] > slice[sw_i + 1]) {
                        copySliceInto(*cand, slice);
                        let mut_s = cand.asMutSlice();
                        const tmp = mut_s[sw_i];
                        mut_s[sw_i] = mut_s[sw_i + 1];
                        mut_s[sw_i + 1] = tmp;
                        stats.replays += 1;
                        if (predicate(cand.asSlice())) {
                            copySliceInto(*best, cand.asSlice());
                            stats.accepted_shrinks += 1;
                            improved = true;
                        }
                    }
                }
            }
        }
        stats.exhausted = stats.replays >= max_replays && improved;
    }

    stats.shrunk_draws = best.length();
    return ShrinkResult{ choices: move best, stats: stats };
}

/// Configuration for `runProperty` and `checkProperty`.
pub struct PropConfig {
    pub seed: u64 = 1,
    pub trials: usize = 100,
    pub max_shrink_replays: usize = 256,
    pub max_draws: usize = 4096,
    pub replay_token: []const u8 = "",
    pub use_env_replay: bool = true,
}

/// Outcome verdict of a property-based test run.
pub enum PropVerdict: u8 {
    Passed = 0,
    Failed = 1,
    AllRejected = 2,
    NoTrials = 3,
}

/// Detailed property-based test report, including minimized `cp1_` replay token on failure.
pub struct PropReport {
    pub verdict: PropVerdict = PropVerdict.Passed,
    pub trials_passed: usize = 0,
    pub trials_rejected: usize = 0,
    pub failing_seed: u64 = 0,
    pub shrink_steps: usize = 0,
    pub original_draws: usize = 0,
    pub shrunk_draws: usize = 0,
    pub replay_token: OwnedBytes,

    pub fn isPassed(): bool {
        return _.verdict == PropVerdict.Passed;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.replay_token.deinit();
    }
}

fn runTapeTrial(
    alloc: std.mem.Allocator,
    seed: u64,
    choices: []const u64,
    prop_fn: auto,
    out_used: *usize,
): bool {
    let tape = ChoiceTape.fromChoices(alloc, seed, choices);
    const held = prop_fn(*tape);
    if (tape.isRejected()) return false;
    if (!held) {
        out_used.* = tape.drawCount();
        return true;
    }
    return false;
}

/// Internal tape-aware ShortLex shrinker that trims trailing unused draws on each accepted shrink.
fn shrinkPropertyFailure(
    alloc: std.mem.Allocator,
    seed: u64,
    initial_choices: []const u64,
    max_replays: usize,
    prop_fn: auto,
): ShrinkResult {
    let best = ManagedVec<u64>.init(alloc);
    let cand = ManagedVec<u64>.init(alloc);
    if (initial_choices.len > 0) {
        best.appendSlice(initial_choices) catch {};
    }

    let stats = ShrinkStats{
        replays: 0,
        accepted_shrinks: 0,
        original_draws: initial_choices.len,
        shrunk_draws: best.length(),
        exhausted: false,
    };

    if (max_replays > 0 && best.length() > 0) {
        let improved = true;
        while (improved && stats.replays < max_replays && best.length() > 0) {
            improved = false;

            // Try empty tape first.
            if (best.length() > 0 && stats.replays < max_replays) {
                cand.clearRetainingCapacity();
                let used: usize = 0;
                stats.replays += 1;
                if (runTapeTrial(alloc, seed, cand.asSlice(), prop_fn, *used)) {
                    best.clearRetainingCapacity();
                    stats.accepted_shrinks += 1;
                    improved = true;
                    break;
                }
            }

            // Chunk & suffix deletion.
            let chunk: usize = best.length() / 2;
            while (chunk > 0 && stats.replays < max_replays && best.length() > 0) {
                if (chunk < best.length()) {
                    const keep_len = best.length() - chunk;
                    copySliceInto(*cand, best.asSlice()[0..keep_len]);
                    let used: usize = 0;
                    stats.replays += 1;
                    if (runTapeTrial(alloc, seed, cand.asSlice(), prop_fn, *used)) {
                        const take = if (used <= cand.length()) used else cand.length();
                        copySliceInto(*best, cand.asSlice()[0..take]);
                        stats.accepted_shrinks += 1;
                        improved = true;
                        if (chunk > best.length() / 2) {
                            chunk = best.length() / 2;
                        }
                        continue;
                    }
                }

                let pos: usize = 0;
                let deleted_any = false;
                while (pos < best.length() && stats.replays < max_replays) {
                    const end_pos = if (pos + chunk <= best.length()) pos + chunk else best.length();
                    if (end_pos - pos < best.length()) {
                        buildWithoutRange(*cand, best.asSlice(), pos, end_pos);
                        let used: usize = 0;
                        stats.replays += 1;
                        if (runTapeTrial(alloc, seed, cand.asSlice(), prop_fn, *used)) {
                            const take = if (used <= cand.length()) used else cand.length();
                            copySliceInto(*best, cand.asSlice()[0..take]);
                            stats.accepted_shrinks += 1;
                            improved = true;
                            deleted_any = true;
                            continue;
                        }
                    }
                    pos += chunk;
                }
                if (deleted_any && chunk > best.length() / 2) {
                    chunk = best.length() / 2;
                } else {
                    chunk /= 2;
                }
            }

            // Single-element deletion.
            if (best.length() > 0 && stats.replays < max_replays) {
                let idx: usize = best.length();
                while (idx > 0 && stats.replays < max_replays) {
                    idx -= 1;
                    buildWithoutRange(*cand, best.asSlice(), idx, idx + 1);
                    let used: usize = 0;
                    stats.replays += 1;
                    if (runTapeTrial(alloc, seed, cand.asSlice(), prop_fn, *used)) {
                        const take = if (used <= cand.length()) used else cand.length();
                        copySliceInto(*best, cand.asSlice()[0..take]);
                        stats.accepted_shrinks += 1;
                        improved = true;
                    }
                }
            }

            // Zeroing and binary-search minimization toward 0.
            let elem_i: usize = 0;
            while (elem_i < best.length() && stats.replays < max_replays) : (elem_i += 1) {
                const cur_val = best.asSlice()[elem_i];
                if (cur_val == 0) continue;

                copySliceInto(*cand, best.asSlice());
                cand.asMutSlice()[elem_i] = 0;
                let used_zero: usize = 0;
                stats.replays += 1;
                if (runTapeTrial(alloc, seed, cand.asSlice(), prop_fn, *used_zero)) {
                    const take = if (used_zero <= cand.length()) used_zero else cand.length();
                    copySliceInto(*best, cand.asSlice()[0..take]);
                    stats.accepted_shrinks += 1;
                    improved = true;
                    continue;
                }

                let lo: u64 = 0;
                let hi: u64 = cur_val;
                while (lo + 1 < hi && stats.replays < max_replays) {
                    const mid: u64 = lo + (hi - lo) / 2;
                    copySliceInto(*cand, best.asSlice());
                    cand.asMutSlice()[elem_i] = mid;
                    let used_mid: usize = 0;
                    stats.replays += 1;
                    if (runTapeTrial(alloc, seed, cand.asSlice(), prop_fn, *used_mid)) {
                        hi = mid;
                        const take = if (used_mid <= cand.length()) used_mid else cand.length();
                        copySliceInto(*best, cand.asSlice()[0..take]);
                        stats.accepted_shrinks += 1;
                        improved = true;
                        if (elem_i >= best.length()) break;
                    } else {
                        lo = mid;
                    }
                }
            }
        }
        stats.exhausted = stats.replays >= max_replays && improved;
    }

    stats.shrunk_draws = best.length();
    return ShrinkResult{ choices: move best, stats: stats };
}

/// Runs a property test (`prop_fn: fn(*ChoiceTape): bool`) with automatic ShortLex shrinking
/// and `cp1_` replay token generation (supporting explicit `cfg.replay_token` or `CAP_TEST_REPLAY`).
pub fn runProperty(alloc: std.mem.Allocator, cfg: PropConfig, prop_fn: auto): PropReport {
    let active_replay: []const u8 = cfg.replay_token;
    if (active_replay.len == 0 && cfg.use_env_replay) {
        if (env_tok := getEnvReplayToken()) {
            active_replay = env_tok;
        }
    }

    if (active_replay.len > 0) {
        const dec_opt = decodeReplayToken(alloc, active_replay);
        if (decoded := dec_opt) {
            let tape = ChoiceTape.fromChoices(alloc, decoded.seed, decoded.choices.asSlice());
            const held = prop_fn(*tape);
            if (tape.isRejected()) {
                return PropReport{
                    verdict: PropVerdict.AllRejected,
                    trials_passed: 0,
                    trials_rejected: 1,
                    failing_seed: decoded.seed,
                    shrink_steps: 0,
                    original_draws: decoded.choices.length(),
                    shrunk_draws: tape.drawCount(),
                    replay_token: OwnedBytes.init(alloc),
                };
            }
            if (held) {
                return PropReport{
                    verdict: PropVerdict.Passed,
                    trials_passed: 1,
                    trials_rejected: 0,
                    failing_seed: 0,
                    shrink_steps: 0,
                    original_draws: decoded.choices.length(),
                    shrunk_draws: tape.drawCount(),
                    replay_token: OwnedBytes.init(alloc),
                };
            }
            let tok = encodeReplayToken(alloc, decoded.seed, tape.recordedChoices());
            return PropReport{
                verdict: PropVerdict.Failed,
                trials_passed: 0,
                trials_rejected: 0,
                failing_seed: decoded.seed,
                shrink_steps: 0,
                original_draws: decoded.choices.length(),
                shrunk_draws: tape.drawCount(),
                replay_token: move tok,
            };
        } else {
            let bad_tok = OwnedBytes.init(alloc);
            bad_tok.appendSlice(active_replay) catch {};
            return PropReport{
                verdict: PropVerdict.Failed,
                trials_passed: 0,
                trials_rejected: 0,
                failing_seed: 0,
                shrink_steps: 0,
                original_draws: 0,
                shrunk_draws: 0,
                replay_token: move bad_tok,
            };
        }
    }

    if (cfg.trials == 0) {
        return PropReport{
            verdict: PropVerdict.NoTrials,
            trials_passed: 0,
            trials_rejected: 0,
            failing_seed: 0,
            shrink_steps: 0,
            original_draws: 0,
            shrunk_draws: 0,
            replay_token: OwnedBytes.init(alloc),
        };
    }

    let passed: usize = 0;
    let rejected: usize = 0;
    let t: usize = 0;
    while (t < cfg.trials) : (t += 1) {
        const trial_seed = deriveTrialSeed(cfg.seed, t as u64);
        let tape = ChoiceTape.initWithLimit(alloc, trial_seed, cfg.max_draws);
        const held = prop_fn(*tape);
        if (tape.isRejected()) {
            rejected += 1;
            continue;
        }
        if (held) {
            passed += 1;
            continue;
        }

        const orig_slice = tape.recordedChoices();
        let shrunk = shrinkPropertyFailure(alloc, trial_seed, orig_slice, cfg.max_shrink_replays, prop_fn);
        let tok = encodeReplayToken(alloc, trial_seed, shrunk.choices.asSlice());
        return PropReport{
            verdict: PropVerdict.Failed,
            trials_passed: passed,
            trials_rejected: rejected,
            failing_seed: trial_seed,
            shrink_steps: shrunk.stats.accepted_shrinks,
            original_draws: orig_slice.len,
            shrunk_draws: shrunk.choices.length(),
            replay_token: move tok,
        };
    }

    const final_verdict = if (passed == 0 && rejected > 0) PropVerdict.AllRejected else PropVerdict.Passed;
    return PropReport{
        verdict: final_verdict,
        trials_passed: passed,
        trials_rejected: rejected,
        failing_seed: 0,
        shrink_steps: 0,
        original_draws: 0,
        shrunk_draws: 0,
        replay_token: OwnedBytes.init(alloc),
    };
}

/// Convenience boolean wrapper around `runProperty` returning `true` iff `PropVerdict.Passed`.
pub fn checkProperty(alloc: std.mem.Allocator, cfg: PropConfig, prop_fn: auto): bool {
    const report = runProperty(alloc, cfg, prop_fn);
    return report.verdict == PropVerdict.Passed;
}
