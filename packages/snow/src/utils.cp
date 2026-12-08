// Utility wrappers (`Toggle`, constant-time comparison, zeroization, pattern prerequisite checks).
// Ported from `snow/src/utils.rs` and `snow/src/params/patterns.rs`.

const std = @import("std");
import { MAXDHLEN, MAX_NONCE } from "./constants.cp";
import { DhState } from "./crypto.cp";
import { SnowError, StateProblem } from "./error.cp";
import { HandshakePattern } from "./params.cp";

/// Boolean-gated wrapper around a `DhState` matching `snow::utils::Toggle<Box<dyn Dh>>`.
pub struct ToggleDh {
    pub inner: DhState = DhState {},
    pub enabled: bool = false,

    pub static fn on(state: DhState): ToggleDh {
        return ToggleDh { inner: state, enabled: true };
    }

    pub static fn off(state: DhState): ToggleDh {
        return ToggleDh { inner: state, enabled: false };
    }

    pub fn isOn(): bool {
        return _.enabled;
    }

    pub fn enable(*_) {
        _.enabled = true;
    }

    pub fn disable(*_) {
        _.enabled = false;
    }

    pub fn get(*_): (*const DhState)? {
        if (_.enabled) return &_.inner;
        return null;
    }

    pub fn getMut(*_): (*DhState)? {
        if (_.enabled) return &_.inner;
        return null;
    }

    pub fn pubLen(): usize {
        return _.inner.pubLen();
    }

    pub fn privLen(): usize {
        return _.inner.privLen();
    }

    pub fn pubkey(): []const u8 {
        return _.inner.pubkey();
    }

    pub fn privkey(): []const u8 {
        return _.inner.privkey();
    }

    pub fn dh(remote_pub: []const u8, out: []u8): SnowError {
        return _.inner.dh(remote_pub, out);
    }
}

/// Boolean-gated wrapper around a fixed `[MAXDHLEN]u8` remote public key buffer,
/// matching `snow::utils::Toggle<[u8; MAXDHLEN]>`.
pub struct ToggleKeyBuf {
    pub inner: [MAXDHLEN]u8 = [0; MAXDHLEN],
    pub enabled: bool = false,

    pub static fn on(buf: [MAXDHLEN]u8): ToggleKeyBuf {
        return ToggleKeyBuf { inner: buf, enabled: true };
    }

    pub static fn off(buf: [MAXDHLEN]u8): ToggleKeyBuf {
        return ToggleKeyBuf { inner: buf, enabled: false };
    }

    pub static fn emptyOff(): ToggleKeyBuf {
        return ToggleKeyBuf { inner: [0; MAXDHLEN], enabled: false };
    }

    pub static fn fromSliceOn(data: []const u8): ToggleKeyBuf {
        let t = ToggleKeyBuf.emptyOff();
        const copy_len = @min(data.len, MAXDHLEN);
        @memcpy(t.inner[0..copy_len], data[0..copy_len]);
        t.enabled = true;
        return t;
    }

    pub fn isOn(): bool {
        return _.enabled;
    }

    pub fn enable(*_) {
        _.enabled = true;
    }

    pub fn disable(*_) {
        _.enabled = false;
    }

    pub fn slice(len: usize): ([]const u8)? {
        if (!_.enabled) return null;
        const clamped = @min(len, MAXDHLEN);
        return _.inner[0..clamped];
    }

    pub fn copyFrom(*_, src: []const u8) {
        const copy_len = @min(src.len, MAXDHLEN);
        @memcpy(_.inner[0..copy_len], src[0..copy_len]);
    }
}

/// Constant-time equality comparison over two byte slices.
pub fn constantTimeEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let diff: u8 = 0;
    for (i of 0..a.len) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

/// Securely zeroize a mutable byte slice in place.
pub fn zeroize(buf: []u8) {
    std.crypto.secureZero(u8, buf);
}

/// Copy `src` into `dst` (matching `snow`'s `copy_slices!` macro).
pub fn copySlices(src: []const u8, dst: []u8) {
    const n = @min(src.len, dst.len);
    @memcpy(dst[0..n], src[0..n]);
}

/// Validates that a nonce has not reached the reserved `MAX_NONCE` (`2^64 - 1`).
/// Per Noise spec §5.1, `2^64 - 1` is reserved for `REKEY()` and may not be used
/// for normal encryption or decryption.
pub fn validateNonce(current: u64): SnowError {
    if (current == MAX_NONCE) {
        return SnowError.fromState(StateProblem.Exhausted);
    }
    return SnowError.ok();
}

/// Returns `true` if `pattern` requires a local static private key for the given role.
/// Matches `HandshakePattern::needs_local_static_key`.
pub fn patternNeedsLocalStaticKey(pattern: HandshakePattern, initiator: bool): bool {
    if (initiator) {
        return switch (pattern) {
            .N, .NN, .NK, .NX => false,
            else => true,
        };
    }
    return switch (pattern) {
        .NN, .XN, .KN, .IN => false,
        else => true,
    };
}

/// Returns `true` if `pattern` requires a pre-known remote static public key for the given role.
/// Matches `HandshakePattern::need_known_remote_pubkey`.
pub fn patternNeedsKnownRemotePubkey(pattern: HandshakePattern, initiator: bool): bool {
    if (initiator) {
        return switch (pattern) {
            .N, .K, .X, .NK, .XK, .KK, .IK => true,
            else => false,
        };
    }
    return switch (pattern) {
        .K, .KN, .KK, .KX => true,
        else => false,
    };
}
