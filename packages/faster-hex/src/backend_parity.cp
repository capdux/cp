// faster-hex/src/backend_parity.cp — Safe multi-backend dispatch & parity verification adapters.
// Ported 1:1 from crates.io/faster-hex@2.1.0 `src/fuzzing.rs` so scalar, 16-lane, 32-lane,
// and 64-lane SIMD backends can be tested and cross-verified identically.

import { HexError } from "./error.cp";
import { CheckCase } from "./tables.cp";
import {
    SimdAppendStatus,
    simdEncodeSlice,
    simdCheckWithCase,
    simdCheckMixed,
    simdDecodeCheckedSlice,
    simdDecodeStreamOwned,
} from "./simd.cp";
import {
    simdEncodeWideSlice,
    simdCheckWide64WithCase,
    simdCheckMixedWide,
    simdDecodeWide32Checked,
    simdDecodeWide128Owned,
} from "./wide_simd.cp";
import {
    EncodeSliceResult,
    hexEncodeCustomCaseFallback,
    hexEncodePairs,
} from "./encode.cp";
import {
    DecodeSliceResult,
    hexCheckFallbackWithCase,
    hexDecodeFallback,
    hexDecodeShortScalar,
    decodeDiagnosed,
    diagnoseAppendError,
} from "./decode.cp";

/// Selectable implementation backend for differential testing and explicit dispatch.
pub enum HexBackend {
    /// Portable scalar pair/nibble lookup fallback.
    Scalar,
    /// 16-lane (128-bit SSE4.1/NEON-width) portable SIMD.
    Simd16,
    /// 32-lane (256-bit AVX2-width) portable SIMD.
    Simd32,
    /// 64-lane (512-bit AVX-512BW-width) portable SIMD.
    Simd64,
}

/// Encodes `src` into `dst` using the explicitly selected `HexBackend`.
pub fn encodeWithBackend(
    backend: HexBackend,
    src: []const u8,
    dst: []u8,
    upper_case: bool,
): EncodeSliceResult {
    const mul_res = @mulWithOverflow(src.len, 2);
    if (mul_res[1] != 0) {
        return EncodeSliceResult.failure(dst, HexError.overflow());
    }
    const req = mul_res[0];
    if (dst.len < req) {
        return EncodeSliceResult.failure(dst, HexError.outputTooSmall(req));
    }
    const out = dst[0..req];
    switch (backend) {
        .Scalar => hexEncodeCustomCaseFallback(src, out, upper_case),
        .Simd16 => simdEncodeSlice(src, out, upper_case),
        .Simd32 => simdEncodeWideSlice(src, out, upper_case),
        .Simd64 => simdEncodeWideSlice(src, out, upper_case),
    }
    return EncodeSliceResult.success(out);
}

/// Checks whether `src` contains only valid hex digits under `check_case` using `backend`.
pub fn checkWithBackend(backend: HexBackend, src: []const u8, check_case: CheckCase): bool {
    return switch (backend) {
        .Scalar => hexCheckFallbackWithCase(src, check_case),
        .Simd16 => simdCheckWithCase(src, check_case),
        .Simd32 => simdCheckWithCase(src, check_case),
        .Simd64 => simdCheckWide64WithCase(src, check_case),
    };
}

/// Validates mixed-case hex characters using `backend` (`fuzz_check_mixed_*`).
pub fn checkMixedWithBackend(backend: HexBackend, src: []const u8): bool {
    return switch (backend) {
        .Scalar => hexCheckFallbackWithCase(src, CheckCase.None),
        .Simd16 => simdCheckMixed(src),
        .Simd32 => simdCheckMixed(src),
        .Simd64 => simdCheckMixedWide(src),
    };
}

/// Checked slice decode using `backend`, preserving `dst` completely on any error.
pub fn decodeWithBackend(
    backend: HexBackend,
    src: []const u8,
    dst: []u8,
    check_case: CheckCase,
): DecodeSliceResult {
    if ((src.len & 1) != 0) {
        return DecodeSliceResult {
            ok: false,
            bytes: dst[0..0],
            err: HexError.oddLength(),
        };
    }
    const req = src.len / 2;
    if (dst.len < req) {
        return DecodeSliceResult {
            ok: false,
            bytes: dst[0..0],
            err: HexError.outputTooSmall(req),
        };
    }
    let out = dst[0..req];
    let ok: bool = false;
    if (req < 8) {
        ok = hexDecodeShortScalar(src, out, check_case);
    } else {
        ok = switch (backend) {
            .Scalar => blk: {
                if (!hexCheckFallbackWithCase(src, check_case)) {
                    break :blk false;
                }
                hexDecodeFallback(src, out);
                break :blk true;
            },
            .Simd16 => simdDecodeCheckedSlice(src, out, check_case),
            .Simd32 => simdDecodeWide32Checked(src, out, check_case),
            .Simd64 => simdDecodeWide32Checked(src, out, check_case),
        };
    }
    if (!ok) {
        if (e := decodeDiagnosed(src, out, check_case)) {
            return DecodeSliceResult {
                ok: false,
                bytes: dst[0..0],
                err: e,
            };
        }
    }
    return DecodeSliceResult {
        ok: true,
        bytes: out,
        err: HexError.oddLength(),
    };
}

/// Streaming owned decode using `backend` (`decode_owned_*` / `decode_*_uninit`).
pub fn decodeOwnedWithBackend(
    backend: HexBackend,
    src: []const u8,
    dst: []u8,
    check_case: CheckCase,
): DecodeSliceResult {
    if ((src.len & 1) != 0) {
        return DecodeSliceResult {
            ok: false,
            bytes: dst[0..0],
            err: HexError.oddLength(),
        };
    }
    const req = src.len / 2;
    if (dst.len < req) {
        return DecodeSliceResult {
            ok: false,
            bytes: dst[0..0],
            err: HexError.outputTooSmall(req),
        };
    }
    let out = dst[0..req];
    const st: SimdAppendStatus = switch (backend) {
        .Scalar => blk: {
            if (!hexCheckFallbackWithCase(src, check_case)) {
                break :blk SimdAppendStatus { ok: false, fail_offset: 0 };
            }
            hexDecodeFallback(src, out);
            break :blk SimdAppendStatus { ok: true, fail_offset: 0 };
        },
        .Simd16 => simdDecodeStreamOwned(src, out, check_case),
        .Simd32 => simdDecodeStreamOwned(src, out, check_case),
        .Simd64 => simdDecodeWide128Owned(src, out, check_case),
    };
    if (!st.ok) {
        if (check_case == CheckCase.None) {
            if (e := diagnoseAppendError(src, out, st.fail_offset)) {
                return DecodeSliceResult {
                    ok: false,
                    bytes: dst[0..0],
                    err: e,
                };
            }
        } else {
            if (e := decodeDiagnosed(src, out, check_case)) {
                return DecodeSliceResult {
                    ok: false,
                    bytes: dst[0..0],
                    err: e,
                };
            }
        }
    }
    return DecodeSliceResult {
        ok: true,
        bytes: out,
        err: HexError.oddLength(),
    };
}

/// Differential parity report returned by `verifyAllBackendsEncode` / `verifyAllBackendsDecode`.
pub struct ParityReport {
    /// `true` if Scalar, Simd16, Simd32, and Simd64 produced byte-identical results.
    pub all_match: bool,
    /// Number of backends checked (4).
    pub backends_checked: usize,
}

fn slicesEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

/// Verifies that Scalar, Simd16, Simd32, and Simd64 produce identical encoded output for `src`.
pub fn verifyAllBackendsEncode(
    allocator: std.mem.Allocator,
    src: []const u8,
    upper_case: bool,
): ParityReport {
    const req = src.len * 2;
    let ref_buf: std.ArrayList(u8) = .empty;
    defer ref_buf.deinit(allocator);
    ref_buf.resize(allocator, req) catch @panic("faster-hex out of memory");
    hexEncodePairs(src, ref_buf.items, upper_case);

    let tmp_buf: std.ArrayList(u8) = .empty;
    defer tmp_buf.deinit(allocator);
    tmp_buf.resize(allocator, req) catch @panic("faster-hex out of memory");

    const backends: [4]HexBackend = [
        HexBackend.Scalar,
        HexBackend.Simd16,
        HexBackend.Simd32,
        HexBackend.Simd64,
    ];
    let idx: usize = 0;
    while (idx < 4) {
        const res = encodeWithBackend(backends[idx], src, tmp_buf.items, upper_case);
        if (!res.ok || !slicesEqual(res.text, ref_buf.items)) {
            return ParityReport { all_match: false, backends_checked: idx + 1 };
        }
        idx += 1;
    }
    return ParityReport { all_match: true, backends_checked: 4 };
}

/// Verifies that Scalar, Simd16, Simd32, and Simd64 produce identical decode results and errors.
pub fn verifyAllBackendsDecode(
    allocator: std.mem.Allocator,
    src: []const u8,
    check_case: CheckCase,
): ParityReport {
    const req = src.len / 2;
    let ref_buf: std.ArrayList(u8) = .empty;
    defer ref_buf.deinit(allocator);
    ref_buf.resize(allocator, req) catch @panic("faster-hex out of memory");
    const ref_res = decodeWithBackend(HexBackend.Scalar, src, ref_buf.items, check_case);

    let tmp_buf: std.ArrayList(u8) = .empty;
    defer tmp_buf.deinit(allocator);
    tmp_buf.resize(allocator, req) catch @panic("faster-hex out of memory");

    const backends: [3]HexBackend = [
        HexBackend.Simd16,
        HexBackend.Simd32,
        HexBackend.Simd64,
    ];
    let idx: usize = 0;
    while (idx < 3) {
        const res = decodeWithBackend(backends[idx], src, tmp_buf.items, check_case);
        if (res.ok != ref_res.ok) {
            return ParityReport { all_match: false, backends_checked: idx + 2 };
        }
        if (res.ok) {
            if (!slicesEqual(res.bytes, ref_res.bytes)) {
                return ParityReport { all_match: false, backends_checked: idx + 2 };
            }
        } else {
            if (!res.err.eql(ref_res.err)) {
                return ParityReport { all_match: false, backends_checked: idx + 2 };
            }
        }
        idx += 1;
    }
    return ParityReport { all_match: true, backends_checked: 4 };
}
