// TransportState implementation for the Noise Protocol Framework transport phase.
// Ported 1:1 from `snow/src/transportstate.rs`.

const std = @import("std");
import { CIPHERKEYLEN, MAXDHLEN, MAXMSGLEN, TAGLEN } from "./constants.cp";
import { CipherStates } from "./cipherstate.cp";
import { SnowError, StateProblem, SizeResult } from "./error.cp";
import { HandshakePattern } from "./params.cp";
import { ToggleKeyBuf } from "./utils.cp";

/// A state machine encompassing the transport phase of a Noise session, using the two
/// `CipherState`s (for sending and receiving) spawned from `SymmetricState.split()`
/// after a handshake has finished.
///
/// See: <https://noiseprotocol.org/noise.html#the-handshakestate-object>.
pub struct TransportState {
    pub cipherstates: CipherStates = CipherStates {},
    pub pattern: HandshakePattern = HandshakePattern.XX,
    pub pub_len: usize = 32,
    pub rs: ToggleKeyBuf = ToggleKeyBuf {},
    pub initiator: bool = false,

    /// Internal constructor used by `HandshakeState.intoTransportMode`.
    pub static fn fromParts(
        cipherstates: CipherStates,
        pattern: HandshakePattern,
        pub_len: usize,
        rs: ToggleKeyBuf,
        initiator: bool,
    ): TransportState {
        return TransportState {
            cipherstates: cipherstates,
            pattern: pattern,
            pub_len: pub_len,
            rs: rs,
            initiator: initiator,
        };
    }

    /// Get the remote party's static public key, if available.
    ///
    /// Returns `null` if the chosen Noise pattern does not transmit or pre-share
    /// a remote static public key.
    pub fn getRemoteStatic(): ([]const u8)? {
        return _.rs.slice(_.pub_len);
    }

    /// Construct a transport message from `payload` and write it to `message`.
    ///
    /// Returns the number of bytes written to `message` (`payload.len + TAGLEN`).
    pub fn writeMessage(*_, payload: []const u8, message: []u8): SizeResult {
        return _.writeMessageWithAdditionalData("", payload, message);
    }

    /// Construct a transport message from `plaintext` with associated authenticated data `authtext`,
    /// writing ciphertext + tag to `message`.
    ///
    /// Errors:
    /// - `StateProblem.OneWay` if the responder attempts to write in a one-way pattern (`N`, `K`, `X`).
    /// - `SnowErrorKind.Input` if `plaintext.len + TAGLEN` exceeds `MAXMSGLEN` or `message.len`.
    /// - `StateProblem.Exhausted` if the sending nonce has reached `MAX_NONCE`.
    pub fn writeMessageWithAdditionalData(
        *_,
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
            return _.cipherstates.c0.encryptAd(authtext, plaintext, message);
        }
        return _.cipherstates.c1.encryptAd(authtext, plaintext, message);
    }

    /// Read a Noise transport message from `message` and write the decrypted plaintext into `payload`.
    ///
    /// Returns the number of plaintext bytes written to `payload`.
    pub fn readMessage(*_, message: []const u8, payload: []u8): SizeResult {
        return _.readMessageWithAdditionalData("", message, payload);
    }

    /// Read a Noise transport message from `ciphertext` with associated authenticated data `authtext`,
    /// writing the decrypted plaintext into `payload`.
    ///
    /// Errors:
    /// - `SnowErrorKind.Input` if `ciphertext.len > MAXMSGLEN`.
    /// - `StateProblem.OneWay` if the initiator attempts to read in a one-way pattern.
    /// - `SnowErrorKind.Decrypt` if authentication fails or buffer is too small.
    /// - `StateProblem.Exhausted` if the receiving nonce has reached `MAX_NONCE`.
    pub fn readMessageWithAdditionalData(
        *_,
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
            return _.cipherstates.c1.decryptAd(authtext, ciphertext, payload);
        }
        return _.cipherstates.c0.decryptAd(authtext, ciphertext, payload);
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

    /// Override the forthcoming inbound nonce value (useful on lossy transports).
    pub fn setReceivingNonce(*_, nonce: u64) {
        if (_.initiator) {
            _.cipherstates.c1.setNonce(nonce);
        } else {
            _.cipherstates.c0.setNonce(nonce);
        }
    }

    /// Override the forthcoming outbound nonce value (primarily for testing / resync).
    pub fn setSendingNonce(*_, nonce: u64) {
        if (_.initiator) {
            _.cipherstates.c0.setNonce(nonce);
        } else {
            _.cipherstates.c1.setNonce(nonce);
        }
    }

    /// Get the forthcoming inbound nonce value.
    pub fn receivingNonce(): u64 {
        if (_.initiator) {
            return _.cipherstates.c1.nonce();
        }
        return _.cipherstates.c0.nonce();
    }

    /// Get the forthcoming outbound nonce value.
    pub fn sendingNonce(): u64 {
        if (_.initiator) {
            return _.cipherstates.c0.nonce();
        }
        return _.cipherstates.c1.nonce();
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

    /// Zeroize all symmetric keys held by this transport state.
    pub fn clear(*_) {
        _.cipherstates.clear();
    }
}

/// Result of transitioning a `HandshakeState` into a `TransportState`.
pub struct TransportStateResult {
    pub ok: bool = false,
    pub value: TransportState = TransportState {},
    pub err: SnowError = SnowError.ok(),

    pub fn isOk(): bool { return _.ok && _.err.isOk(); }
    pub fn isErr(): bool { return !_.ok || _.err.isErr(); }
}
