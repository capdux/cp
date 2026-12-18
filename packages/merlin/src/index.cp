// Source: crates.io/merlin@3.0.0 (https://github.com/zkcrypto/merlin, MIT) | Upstream LOC: 587 -> CP LOC: 501 (85.3%)
//
// Composable proof transcripts for public-coin arguments of knowledge,
// implementing the Merlin v1.0 protocol over STROBE-128 (Keccak-f[1600]).
const std = @import("std");
import { Strobe128, keccakF1600, STROBE_R } from "./strobe.cp";

pub const Strobe = Strobe128;
pub const f1600 = keccakF1600;
pub const STROBE_RATE: u8 = STROBE_R;

/// Domain separation label to initialize the STROBE context.
///
/// This is not to be confused with the crate's semver string:
/// the latter applies to the API, while this label defines the protocol.
pub const MERLIN_PROTOCOL_LABEL: []const u8 = "Merlin v1.0";

/// Encode a `u64` into an 8-byte little-endian array.
pub fn encodeU64(x: u64): [8]u8 {
    let buf: [8]u8 = undefined;
    std.mem.writeInt(u64, &buf, x, .little);
    return buf;
}

/// Encode a `usize` (asserted <= u32 max) into a 4-byte little-endian array.
pub fn encodeUsizeAsU32(x: usize): [4]u8 {
    std.debug.assert(x <= std.math.maxInt(u32));
    let buf: [4]u8 = undefined;
    std.mem.writeInt(u32, &buf, @intCast(x), .little);
    return buf;
}

/// A transcript of a public-coin argument.
///
/// The prover's messages are added to the transcript using `appendMessage`,
/// and the verifier's challenges can be computed using `challengeBytes`.
///
/// To create a Merlin transcript, call `Transcript.new(label)` with an
/// application-specific domain separation label.
pub struct Transcript {
    pub strobe: Strobe128;

    /// Initialize a new transcript with the supplied `label`, which
    /// is used as a domain separator.
    pub static fn new(label: []const u8): Transcript {
        let transcript = Transcript {
            strobe: Strobe128.new(MERLIN_PROTOCOL_LABEL),
        };
        transcript.appendMessage("dom-sep", label);
        return transcript;
    }

    /// Return a copy of this transcript at its current state.
    pub fn clone(): Transcript {
        return Transcript {
            strobe: _.strobe.clone(),
        };
    }

    /// Securely zeroize the internal STROBE state.
    pub fn zeroize(*_) {
        _.strobe.zeroize();
    }

    /// Append a prover's `message` to the transcript.
    ///
    /// The `label` parameter is metadata about the message, and is
    /// also appended to the transcript with a 4-byte little-endian length.
    pub fn appendMessage(*_, label: []const u8, message: []const u8) {
        const data_len = encodeUsizeAsU32(message.len);
        _.strobe.metaAd(label, false);
        _.strobe.metaAd(&data_len, true);
        _.strobe.ad(message, false);
    }

    /// Deprecated alias for `appendMessage` (retained for Merlin 1.x API parity).
    pub fn commitBytes(*_, label: []const u8, message: []const u8) {
        _.appendMessage(label, message);
    }

    /// Convenience method for appending a `u64` to the transcript.
    ///
    /// Calls `appendMessage` with the 8-byte little-endian encoding of `x`.
    pub fn appendU64(*_, label: []const u8, x: u64) {
        const encoded = encodeU64(x);
        _.appendMessage(label, &encoded);
    }

    /// Deprecated alias for `appendU64` (retained for Merlin 1.x API parity).
    pub fn commitU64(*_, label: []const u8, x: u64) {
        _.appendU64(label, x);
    }

    /// Fill the supplied buffer `dest` with the verifier's challenge bytes.
    ///
    /// The `label` parameter is metadata about the challenge, and is
    /// also appended to the transcript along with `dest.len`.
    pub fn challengeBytes(*_, label: []const u8, dest: []u8) {
        const data_len = encodeUsizeAsU32(dest.len);
        _.strobe.metaAd(label, false);
        _.strobe.metaAd(&data_len, true);
        _.strobe.prf(dest, false);
    }

    /// Fork the current `Transcript` to construct an RNG whose output is bound
    /// to the current transcript state as well as prover's secrets.
    pub fn buildRng(): TranscriptRngBuilder {
        return TranscriptRngBuilder {
            strobe: _.strobe.clone(),
        };
    }
}

/// Constructs a `TranscriptRng` by rekeying the `Transcript` with
/// prover secrets and an external RNG.
///
/// The resulting `TranscriptRng` is a PRF of the entire public transcript,
/// all secret witness data, and 32 bytes of external randomness.
pub struct TranscriptRngBuilder {
    pub strobe: Strobe128;

    /// Rekey the transcript using the provided witness data.
    ///
    /// The `label` parameter is metadata about `witness`.
    pub fn rekeyWithWitnessBytes(*_, label: []const u8, witness: []const u8): TranscriptRngBuilder {
        const witness_len = encodeUsizeAsU32(witness.len);
        _.strobe.metaAd(label, false);
        _.strobe.metaAd(&witness_len, true);
        _.strobe.key(witness, false);
        return _.*;
    }

    /// Deprecated alias for `rekeyWithWitnessBytes`.
    pub fn commitWitnessBytes(*_, label: []const u8, witness: []const u8): TranscriptRngBuilder {
        return _.rekeyWithWitnessBytes(label, witness);
    }

    /// Finalize the builder using a 32-byte external randomness seed directly.
    pub fn finalizeWithBytes(*_, random_bytes: [32]u8): TranscriptRng {
        _.strobe.metaAd("rng", false);
        _.strobe.key(&random_bytes, false);
        return TranscriptRng {
            strobe: _.strobe,
        };
    }

    /// Use the supplied external `std.Random` to rekey the transcript with 32 random bytes.
    pub fn finalize(*_, rng: std.Random): TranscriptRng {
        let random_bytes = std.mem.zeroes([32]u8);
        rng.bytes(&random_bytes);
        return _.finalizeWithBytes(random_bytes);
    }

    /// Finalize using the operating system's cryptographically secure RNG (`std.crypto.random`).
    pub fn finalizeWithOsRng(*_): TranscriptRng {
        return _.finalize(std.crypto.random);
    }

    /// Rekey with a little-endian `u64` witness value.
    pub fn rekeyWithWitnessU64(*_, label: []const u8, x: u64): TranscriptRngBuilder {
        const encoded = encodeU64(x);
        return _.rekeyWithWitnessBytes(label, &encoded);
    }

    /// Return a copy of the builder at its current rekeyed state.
    pub fn clone(): TranscriptRngBuilder {
        return TranscriptRngBuilder {
            strobe: _.strobe.clone(),
        };
    }

    /// Securely zeroize the builder's internal state.
    pub fn zeroize(*_) {
        _.strobe.zeroize();
    }
}

/// An RNG providing synthetic randomness to the prover.
///
/// Constructed from a `Transcript` via `TranscriptRngBuilder`.
pub struct TranscriptRng {
    pub strobe: Strobe128;

    /// Fill `dest` with pseudorandom bytes bound to the transcript and witnesses.
    pub fn fillBytes(*_, dest: []u8) {
        const dest_len = encodeUsizeAsU32(dest.len);
        _.strobe.metaAd(&dest_len, false);
        _.strobe.prf(dest, false);
    }

    /// Fill `dest` and return void (infallible parity with `rand_core::RngCore::try_fill_bytes`).
    pub fn tryFillBytes(*_, dest: []u8): !void {
        _.fillBytes(dest);
    }

    /// Generate a fixed 32-byte random array.
    pub fn nextBytes32(*_): [32]u8 {
        let out = std.mem.zeroes([32]u8);
        _.fillBytes(&out);
        return out;
    }

    /// Return a copy of this RNG at its current state.
    pub fn clone(): TranscriptRng {
        return TranscriptRng {
            strobe: _.strobe.clone(),
        };
    }

    /// Generate the next little-endian `u32`.
    pub fn nextU32(*_): u32 {
        let buf: [4]u8 = undefined;
        _.fillBytes(&buf);
        return std.mem.readInt(u32, &buf, .little);
    }

    /// Generate the next little-endian `u64`.
    pub fn nextU64(*_): u64 {
        let buf: [8]u8 = undefined;
        _.fillBytes(&buf);
        return std.mem.readInt(u64, &buf, .little);
    }

    /// Expose this `TranscriptRng` as a standard `std.Random` interface.
    pub fn random(*_): std.Random {
        return std.Random.init(_, fillRandomCallback);
    }

    static fn fillRandomCallback(ptr: *TranscriptRng, buf: []u8) {
        ptr.fillBytes(buf);
    }

    /// Securely zeroize the RNG's internal state.
    pub fn zeroize(*_) {
        _.strobe.zeroize();
    }
}
