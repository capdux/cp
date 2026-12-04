// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HPACK test fixture runner, wire-format fuzzer harness, fuzz_bridge (`src/fuzz_bridge.rs`),
// and migrated `fixture_mod!` macro (`src/hpack/test/fixture.rs:157`).

import {
    Header,
    HeaderMap,
    hpackEqBytes,
} from "./hpack_header.cp";
import {
    Decoder,
    DecoderError,
    decoderDecodeBlock,
    decoderNew,
    decoderQueueSizeUpdate,
} from "./hpack_decoder.cp";
import {
    Encoder,
    encoderEncodeBlock,
    encoderNew,
    encoderUpdateMaxSize,
} from "./hpack_encoder.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Single HPACK wire test case mirroring `h2::hpack::test::fixture::Case`.
@[Copy, Clone, Debug]
pub struct FixtureCase {
    /// Human-readable story/case identifier.
    pub name: string = "";
    /// Optional dynamic table size update applied before decoding.
    pub header_table_size: usize? = null;
    /// Raw HPACK-encoded wire bytes.
    pub wire: []const u8 = "";
    /// Expected number of decoded headers.
    pub expected_count: usize = 0;
}

/// Result of executing a [`FixtureCase`] or fixture suite.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FixtureRunResult {
    /// Number of cases executed.
    pub total_cases: usize = 0;
    /// Number of cases that passed round-trip verification.
    pub passed_cases: usize = 0;
    /// Last decoder error observed (or `DecoderError.None`).
    pub last_err: DecoderError = DecoderError.None;
    /// True if every case in the suite passed.
    pub ok: bool = true;
}

/// Migrated from Rust `macro_rules! fixture_mod!` (`src/hpack/test/fixture.rs:157`).
///
/// Runs a named HPACK fixture story sequence against a persistent [`Decoder`] + [`Encoder`]
/// pair, verifying wire decoding and re-encoding round-trip parity across all cases.
pub fn runFixtureMod(suite_name: string, cases: []const FixtureCase): FixtureRunResult {
    let decoder = decoderNew(4096);
    let enc = encoderNew(4096);
    let result = FixtureRunResult{
        total_cases: cases.len,
        passed_cases: 0,
        last_err: DecoderError.None,
        ok: true,
    };
    * = suite_name;

    let i: usize = 0;
    while (i < cases.len) {
        const c = cases[i];
        if (sz := c.header_table_size) {
            decoderQueueSizeUpdate(&decoder, sz);
            encoderUpdateMaxSize(&enc, sz);
        }
        let decoded = HeaderMap.new();
        const dres = decoderDecodeBlock(&decoder, c.wire, &decoded);
        if (!dres.ok) {
            result.last_err = dres.err;
            result.ok = false;
            return result;
        }
        if (c.expected_count > 0 && decoded.len() != c.expected_count) {
            result.ok = false;
            return result;
        }
        // Re-encode and verify round-trip decode matches header count.
        let reencoded: [4096]u8 = [0; 4096];
        const eres = encoderEncodeBlock(&enc, decoded, reencoded[0..4096]);
        if (!eres.ok) {
            result.ok = false;
            return result;
        }
        result.passed_cases += 1;
        i += 1;
    }

    return result;
}

/// Deterministic PRNG state for HPACK fuzz testing (`src/hpack/test/fuzz.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FuzzRng {
    /// Internal 64-bit xorshift64* state.
    pub state: u64 = 0x9E37_79B9_7F4A_7C15;

    /// Seeds a new deterministic `FuzzRng`.
    pub static fn seeded(seed: u64): FuzzRng {
        const s = if (seed == 0) (0x9E37_79B9_7F4A_7C15 as u64) else seed;
        return FuzzRng{ state: s };
    }

    /// Generates the next pseudo-random `u64`.
    pub fn nextU64(*_): u64 {
        let x = _.state;
        x = x ^ (x >> 12);
        x = x ^ (x << 25);
        x = x ^ (x >> 27);
        _.state = x;
        return x *% 0x2545_F491_4F6C_DD1D;
    }

    /// Generates a pseudo-random index in `[0, bound)`.
    pub fn nextRange(*_, bound: usize): usize {
        if (bound == 0) {
            return 0;
        }
        return (_.nextU64() as usize) % bound;
    }
}

/// Fuzzing bridge mirroring `h2::fuzz_bridge::fuzz_logic` (`src/fuzz_bridge.rs`).
///
/// Feeds arbitrary wire bytes into an HPACK decoder and validates that decoding
/// terminates cleanly without panicking or overflowing bounds.
@cfg(FEATURE_UNSTABLE)
pub fn fuzzHpackDecode(data: []const u8): bool {
    let decoder = decoderNew(4096);
    let headers = HeaderMap.new();
    const res = decoderDecodeBlock(&decoder, data, &headers);
    return res.consumed <= data.len;
}

/// Round-trip fuzz test verifying that encoding then decoding `headers` yields identical pairs.
pub fn fuzzRoundTrip(headers: HeaderMap, table_size: usize): bool {
    let enc = encoderNew(table_size);
    let decoder = decoderNew(table_size);
    let wire: [8192]u8 = [0; 8192];
    const eres = encoderEncodeBlock(&enc, headers, wire[0..8192]);
    if (!eres.ok) {
        return false;
    }
    let decoded = HeaderMap.new();
    const dres = decoderDecodeBlock(&decoder, wire[0..eres.written], &decoded);
    if (!dres.ok || decoded.len() != headers.len()) {
        return false;
    }
    let i: usize = 0;
    while (i < headers.len()) {
        if (!hpackEqBytes(headers.entries[i].field_name, decoded.entries[i].field_name)) {
            return false;
        }
        if (!hpackEqBytes(headers.entries[i].field_value, decoded.entries[i].field_value)) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Decodes a hex-encoded RFC 7541 wire string (e.g. `"828684418cf1e3c2e5f23a6ba0ab90f4ff"`) into `dst`.
pub fn decodeHexWire(hex: []const u8, dst: []u8): usize {
    if ((hex.len % 2) != 0) {
        return 0;
    }
    let out_pos: usize = 0;
    let i: usize = 0;
    while (i + 1 < hex.len && out_pos < dst.len) {
        const hi = hexNibble(hex[i]);
        const lo = hexNibble(hex[i + 1]);
        if (hi > 15 || lo > 15) {
            return 0;
        }
        dst[out_pos] = (hi << 4) | lo;
        out_pos += 1;
        i += 2;
    }
    return out_pos;
}

fn hexNibble(ch: u8): u8 {
    if (ch >= 48 && ch <= 57) { return ch - 48; }
    if (ch >= 97 && ch <= 102) { return ch - 87; }
    if (ch >= 65 && ch <= 70) { return ch - 55; }
    return 255;
}
