// CipherState and StatelessCipherState implementations for Snow.
// Ported 1:1 from `snow/src/cipherstate.rs`.

const std = @import("std");
import { CIPHERKEYLEN, TAGLEN, MAX_NONCE } from "./constants.cp";
import { CipherImpl } from "./crypto.cp";
import { SnowError, InitStage, StateProblem, SizeResult } from "./error.cp";
import { CipherChoice } from "./params.cp";
import { validateNonce, zeroize } from "./utils.cp";

/// Stateful AEAD cipher state with a monotonically increasing 64-bit nonce.
/// Implements the Noise Protocol Framework `CipherState` object (spec §5.1).
pub struct CipherState {
    pub cipher: CipherImpl = CipherImpl {},
    pub n: u64 = 0,
    pub has_key: bool = false,

    /// Construct a new unkeyed `CipherState` wrapping `cipher`.
    pub static fn new(cipher: CipherImpl): CipherState {
        return CipherState {
            cipher: cipher,
            n: 0,
            has_key: false,
        };
    }

    /// Construct a new unkeyed `CipherState` for the specified `CipherChoice`.
    pub static fn fromChoice(c: CipherChoice): CipherState {
        return CipherState.new(CipherImpl.init(c));
    }

    /// Return the Noise cipher name (e.g. `"ChaChaPoly"`, `"AESGCM"`).
    pub fn name(): []const u8 {
        return _.cipher.name();
    }

    /// Return the underlying `CipherChoice`.
    pub fn choice(): CipherChoice {
        return _.cipher.choice;
    }

    /// Returns `true` if a symmetric key has been installed via `set`.
    pub fn hasKey(): bool {
        return _.has_key;
    }

    /// Install a 32-byte key and initial nonce value, marking this state as keyed.
    pub fn set(*_, key: []const u8, n: u64) {
        _.cipher.set(key);
        _.n = n;
        _.has_key = true;
    }

    /// Encrypt `plaintext` with associated data `authtext` into `out`, incrementing the nonce.
    ///
    /// Returns the total ciphertext + authentication tag length (`plaintext.len + TAGLEN`).
    pub fn encryptAd(*_, authtext: []const u8, plaintext: []const u8, out: []u8): SizeResult {
        if (!_.has_key) {
            return SizeResult.fail(SnowError.fromState(StateProblem.MissingKeyMaterial));
        }
        if (out.len < plaintext.len + TAGLEN) {
            return SizeResult.fail(SnowError.input());
        }
        const nerr = validateNonce(_.n);
        if (nerr.isErr()) {
            return SizeResult.fail(nerr);
        }
        const res = _.cipher.encrypt(_.n, authtext, plaintext, out);
        if (res.isErr()) return res;
        // Validated above that `_.n < MAX_NONCE`, so this will not overflow.
        _.n += 1;
        return res;
    }

    /// Decrypt `ciphertext` with associated data `authtext` into `out`, incrementing the nonce
    /// only upon successful authentication.
    ///
    /// Returns the decrypted plaintext length (`ciphertext.len - TAGLEN`).
    pub fn decryptAd(*_, authtext: []const u8, ciphertext: []const u8, out: []u8): SizeResult {
        if (ciphertext.len < TAGLEN || out.len < (ciphertext.len - TAGLEN)) {
            return SizeResult.fail(SnowError.decrypt());
        }
        if (!_.has_key) {
            return SizeResult.fail(SnowError.fromState(StateProblem.MissingKeyMaterial));
        }
        const nerr = validateNonce(_.n);
        if (nerr.isErr()) {
            return SizeResult.fail(nerr);
        }
        const res = _.cipher.decrypt(_.n, authtext, ciphertext, out);
        if (res.isErr()) return res;
        // Validated above that `_.n < MAX_NONCE`, so this will not overflow.
        _.n += 1;
        return res;
    }

    /// Rekey this cipher state in-place according to Noise spec §4.2 (`REKEY(k)`).
    /// Nonce `n` is intentionally preserved per spec.
    pub fn rekey(*_) {
        _.cipher.rekey();
    }

    /// Replace the cipher key manually without altering the nonce counter.
    pub fn rekeyManually(*_, key: []const u8) {
        _.cipher.set(key);
    }

    /// Return the current (next-to-be-used) 64-bit nonce value.
    pub fn nonce(): u64 {
        return _.n;
    }

    /// Manually override the 64-bit nonce counter (useful on lossy transports).
    pub fn setNonce(*_, n_val: u64) {
        _.n = n_val;
    }

    /// Convert this stateful `CipherState` into a `StatelessCipherState` (dropping the nonce).
    pub fn intoStateless(): StatelessCipherState {
        return StatelessCipherState {
            cipher: _.cipher,
            has_key: _.has_key,
        };
    }

    /// Zeroize the internal key material and mark the state unkeyed.
    pub fn clear(*_) {
        zeroize(&_.cipher.key);
        _.n = 0;
        _.has_key = false;
    }
}

/// Pair of `CipherState`s produced by `SymmetricState.split()` for initiator-to-responder (`c1`)
/// and responder-to-initiator (`c2`) transport directions.
pub struct CipherStates {
    pub c0: CipherState = CipherState {},
    pub c1: CipherState = CipherState {},

    /// Validate that both cipher states use the same cipher algorithm and pair them.
    pub static fn new(initiator: CipherState, responder: CipherState): CipherStatesResult {
        if (!std.mem.eql(u8, initiator.name(), responder.name())) {
            return CipherStatesResult {
                ok: false,
                err: SnowError.fromInit(InitStage.ValidateCipherTypes),
            };
        }
        return CipherStatesResult {
            ok: true,
            value: CipherStates { c0: initiator, c1: responder },
            err: SnowError.ok(),
        };
    }

    /// Rekey the initiator-to-responder cipher state.
    pub fn rekeyInitiator(*_) {
        _.c0.rekey();
    }

    /// Manually rekey the initiator-to-responder cipher state.
    pub fn rekeyInitiatorManually(*_, key: []const u8) {
        _.c0.rekeyManually(key);
    }

    /// Rekey the responder-to-initiator cipher state.
    pub fn rekeyResponder(*_) {
        _.c1.rekey();
    }

    /// Manually rekey the responder-to-initiator cipher state.
    pub fn rekeyResponderManually(*_, key: []const u8) {
        _.c1.rekeyManually(key);
    }

    /// Convert both cipher states into a `StatelessCipherStates` pair.
    pub fn intoStateless(): StatelessCipherStates {
        return StatelessCipherStates {
            c0: _.c0.intoStateless(),
            c1: _.c1.intoStateless(),
        };
    }

    /// Zeroize both cipher states.
    pub fn clear(*_) {
        _.c0.clear();
        _.c1.clear();
    }
}

/// Result of constructing a `CipherStates` pair.
pub struct CipherStatesResult {
    pub ok: bool = false,
    pub value: CipherStates = CipherStates {},
    pub err: SnowError = SnowError.ok(),

    pub fn isOk(): bool { return _.ok && _.err.isOk(); }
    pub fn isErr(): bool { return !_.ok || _.err.isErr(); }
}

/// Stateless AEAD cipher state requiring an explicit caller-supplied nonce on every operation.
/// Used by `StatelessTransportState` for out-of-order / lossy / concurrent transports.
pub struct StatelessCipherState {
    pub cipher: CipherImpl = CipherImpl {},
    pub has_key: bool = false,

    /// Construct a `StatelessCipherState` from an existing `CipherState`.
    pub static fn fromCipherState(other: CipherState): StatelessCipherState {
        return StatelessCipherState {
            cipher: other.cipher,
            has_key: other.has_key,
        };
    }

    /// Return the Noise cipher name.
    pub fn name(): []const u8 {
        return _.cipher.name();
    }

    /// Returns `true` if a symmetric key has been installed.
    pub fn hasKey(): bool {
        return _.has_key;
    }

    /// Encrypt `plaintext` with explicit `nonce` and associated data `authtext` into `out`.
    pub fn encryptAd(nonce: u64, authtext: []const u8, plaintext: []const u8, out: []u8): SizeResult {
        if (!_.has_key) {
            return SizeResult.fail(SnowError.fromState(StateProblem.MissingKeyMaterial));
        }
        if (out.len < plaintext.len + TAGLEN) {
            return SizeResult.fail(SnowError.input());
        }
        const nerr = validateNonce(nonce);
        if (nerr.isErr()) {
            return SizeResult.fail(nerr);
        }
        return _.cipher.encrypt(nonce, authtext, plaintext, out);
    }

    /// Decrypt `ciphertext` with explicit `nonce` and associated data `authtext` into `out`.
    pub fn decryptAd(nonce: u64, authtext: []const u8, ciphertext: []const u8, out: []u8): SizeResult {
        if (ciphertext.len < TAGLEN || out.len < (ciphertext.len - TAGLEN)) {
            return SizeResult.fail(SnowError.decrypt());
        }
        if (!_.has_key) {
            return SizeResult.fail(SnowError.fromState(StateProblem.MissingKeyMaterial));
        }
        const nerr = validateNonce(nonce);
        if (nerr.isErr()) {
            return SizeResult.fail(nerr);
        }
        return _.cipher.decrypt(nonce, authtext, ciphertext, out);
    }

    /// Rekey this stateless cipher state according to Noise spec §4.2.
    pub fn rekey(*_) {
        _.cipher.rekey();
    }

    /// Manually replace the symmetric key.
    pub fn rekeyManually(*_, key: []const u8) {
        _.cipher.set(key);
    }

    /// Zeroize the internal key material.
    pub fn clear(*_) {
        zeroize(&_.cipher.key);
        _.has_key = false;
    }
}

/// Pair of `StatelessCipherState`s for initiator-egress (`c0`) and responder-egress (`c1`).
pub struct StatelessCipherStates {
    pub c0: StatelessCipherState = StatelessCipherState {},
    pub c1: StatelessCipherState = StatelessCipherState {},

    pub static fn fromCipherStates(other: CipherStates): StatelessCipherStates {
        return StatelessCipherStates {
            c0: StatelessCipherState.fromCipherState(other.c0),
            c1: StatelessCipherState.fromCipherState(other.c1),
        };
    }

    pub fn rekeyInitiator(*_) {
        _.c0.rekey();
    }

    pub fn rekeyInitiatorManually(*_, key: []const u8) {
        _.c0.rekeyManually(key);
    }

    pub fn rekeyResponder(*_) {
        _.c1.rekey();
    }

    pub fn rekeyResponderManually(*_, key: []const u8) {
        _.c1.rekeyManually(key);
    }

    pub fn clear(*_) {
        _.c0.clear();
        _.c1.clear();
    }
}
