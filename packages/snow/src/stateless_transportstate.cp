// StatelessTransportState implementation for out-of-order / lossy Noise transports.
// Ported 1:1 from `snow/src/stateless_transportstate.rs`.

const std = @import("std");
import { CIPHERKEYLEN, MAXDHLEN, MAXMSGLEN, TAGLEN } from "./constants.cp";
import { CipherStates, StatelessCipherStates } from "./cipherstate.cp";
import { SnowError, StateProblem, SizeResult } from "./error.cp";
import { HandshakePattern } from "./params.cp";
import { ToggleKeyBuf } from "./utils.cp";

/// A state machine encompassing the transport phase of a Noise session without internally
/// managed nonces. The caller supplies an explicit 64-bit `nonce` on every read/write call,
/// enabling out-of-order, lossy, or concurrent packet processing.
///
/// See: <https://noiseprotocol.org/noise.html#the-handshakestate-object>.
pub struct StatelessTransportState {
    pub cipherstates: StatelessCipherStates = StatelessCipherStates {},
    pub pattern: HandshakePattern = HandshakePattern.XX,
    pub pub_len: usize = 32,
    pub rs: ToggleKeyBuf = ToggleKeyBuf {},
    pub initiator: bool = false,

    /// Internal constructor used by `HandshakeState.intoStatelessTransportMode`.
    pub static fn fromParts(
        cipherstates: CipherStates,
        pattern: HandshakePattern,
        pub_len: usize,
        rs: ToggleKeyBuf,
        initiator: bool,
    ): StatelessTransportState {
        return StatelessTransportState {
            cipherstates: StatelessCipherStates.fromCipherStates(cipherstates),
            pattern: pattern,
            pub_len: pub_len,
            rs: rs,
            initiator: initiator,
        };
    }

    /// Get the remote party's static public key, if available.
    pub fn getRemoteStatic(): ([]const u8)? {
        return _.rs.slice(_.pub_len);
    }

    /// Encrypt `payload` using explicit `nonce` and write ciphertext + tag to `message`.
    ///
    /// Returns the number of bytes written to `message`.
    pub fn writeMessage(nonce: u64, payload: []const u8, message: []u8): SizeResult {
        return _.writeMessageWithAdditionalData(nonce, "", payload, message);
    }

    /// Encrypt `plaintext` with explicit `nonce` and associated authenticated data `authtext`,
    /// writing ciphertext + tag to `message`.
    ///
    /// Errors:
    /// - `StateProblem.OneWay` if the responder attempts to write in a one-way pattern.
    /// - `SnowErrorKind.Input` if `plaintext.len + TAGLEN` exceeds `MAXMSGLEN` or `message.len`.
    /// - `StateProblem.Exhausted` if `nonce == MAX_NONCE`.
    pub fn writeMessageWithAdditionalData(
        nonce: u64,
        authtext: []const u8,
        plaintext: []const u8,
        message: []u8,
    ): SizeResult {
        if (!_.initiator && _.pattern.isOneWay()) {
            return SizeResult.fail(SnowError.fromState(StateProblem.OneWay));
        }
        if (plaintext.len + TAGLEN > MAXMSGLEN || plaintext.len + TAGLEN > message.len) {
            return SizeResult.fail(SnowError.input());
        }
        if (_.initiator) {
            return _.cipherstates.c0.encryptAd(nonce, authtext, plaintext, message);
        }
        return _.cipherstates.c1.encryptAd(nonce, authtext, plaintext, message);
    }

    /// Decrypt `ciphertext` using explicit `nonce` and write plaintext into `payload`.
    ///
    /// Returns the number of decrypted bytes written to `payload`.
    pub fn readMessage(nonce: u64, ciphertext: []const u8, payload: []u8): SizeResult {
        return _.readMessageWithAdditionalData(nonce, "", ciphertext, payload);
    }

    /// Decrypt `ciphertext` using explicit `nonce` and associated authenticated data `authtext`,
    /// writing plaintext into `payload`.
    ///
    /// Errors:
    /// - `SnowErrorKind.Input` if `ciphertext.len > MAXMSGLEN`.
    /// - `StateProblem.OneWay` if the initiator attempts to read in a one-way pattern.
    /// - `SnowErrorKind.Decrypt` if authentication fails or buffer is too small.
    /// - `StateProblem.Exhausted` if `nonce == MAX_NONCE`.
    pub fn readMessageWithAdditionalData(
        nonce: u64,
        authtext: []const u8,
        ciphertext: []const u8,
        payload: []u8,
    ): SizeResult {
        if (ciphertext.len > MAXMSGLEN) {
            return SizeResult.fail(SnowError.input());
        }
        if (_.initiator && _.pattern.isOneWay()) {
            return SizeResult.fail(SnowError.fromState(StateProblem.OneWay));
        }
        if (_.initiator) {
            return _.cipherstates.c1.decryptAd(nonce, authtext, ciphertext, payload);
        }
        return _.cipherstates.c0.decryptAd(nonce, authtext, ciphertext, payload);
    }

    /// Generate a new key for the egress symmetric cipher per Noise spec §4.2.
    pub fn rekeyOutgoing(*_) {
        if (_.initiator) {
            _.cipherstates.rekeyInitiator();
        } else {
            _.cipherstates.rekeyResponder();
        }
    }

    /// Generate a new key for the ingress symmetric cipher per Noise spec §4.2.
    pub fn rekeyIncoming(*_) {
        if (_.initiator) {
            _.cipherstates.rekeyResponder();
        } else {
            _.cipherstates.rekeyInitiator();
        }
    }

    /// Manually set new keys for one or both of the initiator-egress and responder-egress ciphers.
    pub fn rekeyManually(*_, initiator_key: ([]const u8)?, responder_key: ([]const u8)?) {
        if (k := initiator_key) {
            if (k.len == CIPHERKEYLEN) {
                _.rekeyInitiatorManually(k);
            }
        }
        if (k := responder_key) {
            if (k.len == CIPHERKEYLEN) {
                _.rekeyResponderManually(k);
            }
        }
    }

    /// Manually set a new 32-byte key for the initiator-egress symmetric cipher.
    pub fn rekeyInitiatorManually(*_, key: []const u8) {
        _.cipherstates.rekeyInitiatorManually(key);
    }

    /// Manually set a new 32-byte key for the responder-egress symmetric cipher.
    pub fn rekeyResponderManually(*_, key: []const u8) {
        _.cipherstates.rekeyResponderManually(key);
    }

    /// Check if this session was started with the initiator role.
    pub fn isInitiator(): bool {
        return _.initiator;
    }

    /// Return the underlying `HandshakePattern`.
    pub fn handshakePattern(): HandshakePattern {
        return _.pattern;
    }

    /// Return the maximum plaintext payload bytes that fit in a single Noise transport message.
    pub static fn maxPlaintextLen(): usize {
        return MAXMSGLEN - TAGLEN;
    }

    /// Zeroize all symmetric keys held by this stateless transport state.
    pub fn clear(*_) {
        _.cipherstates.clear();
    }
}

/// Result of transitioning a `HandshakeState` into a `StatelessTransportState`.
pub struct StatelessTransportStateResult {
    pub ok: bool = false,
    pub value: StatelessTransportState = StatelessTransportState {},
    pub err: SnowError = SnowError.ok(),

    pub fn isOk(): bool { return _.ok && _.err.isOk(); }
    pub fn isErr(): bool { return !_.ok || _.err.isErr(); }
}
