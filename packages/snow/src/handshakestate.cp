// HandshakeState implementation for the Noise Protocol Framework handshake phase (spec §5.3).
// Ported 1:1 from `snow/src/handshakestate.rs`.

const std = @import("std");
import {
    CIPHERKEYLEN,
    MAXDHLEN,
    MAXHASHLEN,
    MAXMSGLEN,
    MAX_HANDSHAKE_MESSAGES,
    MAX_PSKS,
    PSKLEN,
    TAGLEN,
} from "./constants.cp";
import { CipherState, CipherStates } from "./cipherstate.cp";
import { HashImpl, NoiseRng } from "./crypto.cp";
import { SnowError, InitStage, StateProblem, SizeResult } from "./error.cp";
import { DhToken, HandshakeTokens, NoiseParams, Token, TokenList } from "./params.cp";
import { StatelessTransportState, StatelessTransportStateResult } from "./stateless_transportstate.cp";
import { SymmetricState, SymmetricStateCheckpoint } from "./symmetricstate.cp";
import { TransportState, TransportStateResult } from "./transportstate.cp";
import { ToggleDh, ToggleKeyBuf, zeroize } from "./utils.cp";

/// Stored pre-shared key slot.
pub struct PskSlot {
    pub present: bool = false,
    pub key: [PSKLEN]u8 = [0; PSKLEN],

    pub static fn empty(): PskSlot {
        return PskSlot { present: false, key: [0; PSKLEN] };
    }

    pub static fn fromSlice(data: []const u8): PskSlot {
        let slot = PskSlot { present: true, key: [0; PSKLEN] };
        const n = @min(data.len, PSKLEN);
        @memcpy(slot.key[0..n], data[0..n]);
        return slot;
    }
}

/// Snapshot of mutable `HandshakeState` fields for atomic rollback on read/write error.
pub struct HandshakeCheckpoint {
    pub rs: ToggleKeyBuf = ToggleKeyBuf {},
    pub re: ToggleKeyBuf = ToggleKeyBuf {},
    pub symmetric_state: SymmetricStateCheckpoint = SymmetricStateCheckpoint {},
}

/// Raw split keys returned by `HandshakeState.dangerouslyGetRawSplit`.
pub struct RawSplitKeys {
    pub initiator_to_responder: [CIPHERKEYLEN]u8 = [0; CIPHERKEYLEN],
    pub responder_to_initiator: [CIPHERKEYLEN]u8 = [0; CIPHERKEYLEN],
}

/// Result of a Diffie-Hellman computation inside `HandshakeState`.
pub struct DhOutResult {
    pub ok: bool = false,
    pub bytes: [MAXDHLEN]u8 = [0; MAXDHLEN],
    pub err: SnowError = SnowError.ok(),
}

/// A state machine encompassing the handshake phase of a Noise session.
///
/// Construct via `Builder.buildInitiator()` or `Builder.buildResponder()`.
///
/// See: <https://noiseprotocol.org/noise.html#the-handshakestate-object>.
pub struct HandshakeState {
    pub rng: NoiseRng = NoiseRng {},
    pub symmetricstate: SymmetricState = SymmetricState {},
    pub cipherstates: CipherStates = CipherStates {},
    pub s: ToggleDh = ToggleDh {},
    pub e: ToggleDh = ToggleDh {},
    pub fixed_ephemeral: bool = false,
    pub rs: ToggleKeyBuf = ToggleKeyBuf {},
    pub re: ToggleKeyBuf = ToggleKeyBuf {},
    pub initiator: bool = false,
    pub params: NoiseParams = NoiseParams {},
    pub psks: [MAX_PSKS]PskSlot = [PskSlot {}; MAX_PSKS],
    pub my_turn: bool = false,
    pub message_patterns: [MAX_HANDSHAKE_MESSAGES]TokenList = [TokenList {}; MAX_HANDSHAKE_MESSAGES],
    pub msg_count: usize = 0,
    pub pattern_position: usize = 0,

    /// Internal constructor matching `snow::HandshakeState::new`.
    pub static fn new(
        rng: NoiseRng,
        cipherstate: CipherState,
        hasher: HashImpl,
        s: ToggleDh,
        e: ToggleDh,
        fixed_ephemeral: bool,
        rs: ToggleKeyBuf,
        re: ToggleKeyBuf,
        initiator: bool,
        params: NoiseParams,
        psks: [MAX_PSKS]PskSlot,
        prologue: []const u8,
        cipherstates: CipherStates,
    ): HandshakeStateResult {
        if ((s.isOn() && e.isOn() && s.pubLen() != e.pubLen()) ||
            (s.isOn() && rs.isOn() && s.pubLen() > MAXDHLEN) ||
            (s.isOn() && re.isOn() && s.pubLen() > MAXDHLEN))
        {
            return HandshakeStateResult {
                ok: false,
                err: SnowError.fromInit(InitStage.ValidateKeyLengths),
            };
        }

        const tokens_res = HandshakeTokens.fromChoice(params.handshake);
        if (!tokens_res.ok) {
            return HandshakeStateResult { ok: false, err: tokens_res.err };
        }
        const tokens = tokens_res.value;

        let symmetricstate = SymmetricState.new(cipherstate, hasher);
        symmetricstate.initialize(params.name());
        symmetricstate.mixHash(prologue);

        const pub_len = s.pubLen();

        if (initiator) {
            for (i of 0..tokens.premsg_pattern_i.len) {
                const tok = tokens.premsg_pattern_i.items[i];
                switch (tok) {
                    .S => {
                        if (!s.isOn()) {
                            return HandshakeStateResult {
                                ok: false,
                                err: SnowError.fromState(StateProblem.MissingKeyMaterial),
                            };
                        }
                        symmetricstate.mixHash(s.pubkey());
                    },
                    .E => {
                        if (!e.isOn()) {
                            return HandshakeStateResult {
                                ok: false,
                                err: SnowError.fromState(StateProblem.MissingKeyMaterial),
                            };
                        }
                        symmetricstate.mixHash(e.pubkey());
                    },
                    else => {
                        return HandshakeStateResult {
                            ok: false,
                            err: SnowError.fromState(StateProblem.MissingKeyMaterial),
                        };
                    },
                }
            }
            for (i of 0..tokens.premsg_pattern_r.len) {
                const tok = tokens.premsg_pattern_r.items[i];
                switch (tok) {
                    .S => {
                        if (key := rs.slice(pub_len)) {
                            symmetricstate.mixHash(key);
                        } else {
                            return HandshakeStateResult {
                                ok: false,
                                err: SnowError.fromState(StateProblem.MissingKeyMaterial),
                            };
                        }
                    },
                    .E => {
                        if (key := re.slice(pub_len)) {
                            symmetricstate.mixHash(key);
                        } else {
                            return HandshakeStateResult {
                                ok: false,
                                err: SnowError.fromState(StateProblem.MissingKeyMaterial),
                            };
                        }
                    },
                    else => {
                        return HandshakeStateResult {
                            ok: false,
                            err: SnowError.fromState(StateProblem.MissingKeyMaterial),
                        };
                    },
                }
            }
        } else {
            for (i of 0..tokens.premsg_pattern_i.len) {
                const tok = tokens.premsg_pattern_i.items[i];
                switch (tok) {
                    .S => {
                        if (key := rs.slice(pub_len)) {
                            symmetricstate.mixHash(key);
                        } else {
                            return HandshakeStateResult {
                                ok: false,
                                err: SnowError.fromState(StateProblem.MissingKeyMaterial),
                            };
                        }
                    },
                    .E => {
                        if (key := re.slice(pub_len)) {
                            symmetricstate.mixHash(key);
                        } else {
                            return HandshakeStateResult {
                                ok: false,
                                err: SnowError.fromState(StateProblem.MissingKeyMaterial),
                            };
                        }
                    },
                    else => {
                        return HandshakeStateResult {
                            ok: false,
                            err: SnowError.fromState(StateProblem.MissingKeyMaterial),
                        };
                    },
                }
            }
            for (i of 0..tokens.premsg_pattern_r.len) {
                const tok = tokens.premsg_pattern_r.items[i];
                switch (tok) {
                    .S => {
                        if (!s.isOn()) {
                            return HandshakeStateResult {
                                ok: false,
                                err: SnowError.fromState(StateProblem.MissingKeyMaterial),
                            };
                        }
                        symmetricstate.mixHash(s.pubkey());
                    },
                    .E => {
                        if (!e.isOn()) {
                            return HandshakeStateResult {
                                ok: false,
                                err: SnowError.fromState(StateProblem.MissingKeyMaterial),
                            };
                        }
                        symmetricstate.mixHash(e.pubkey());
                    },
                    else => {
                        return HandshakeStateResult {
                            ok: false,
                            err: SnowError.fromState(StateProblem.MissingKeyMaterial),
                        };
                    },
                }
            }
        }

        let hs = HandshakeState {
            rng: rng,
            symmetricstate: symmetricstate,
            cipherstates: cipherstates,
            s: s,
            e: e,
            fixed_ephemeral: fixed_ephemeral,
            rs: rs,
            re: re,
            initiator: initiator,
            params: params,
            psks: psks,
            my_turn: initiator,
            msg_count: tokens.msg_count,
            pattern_position: 0,
        };
        for (i of 0..tokens.msg_count) {
            hs.message_patterns[i] = tokens.msg_patterns[i];
        }

        return HandshakeStateResult {
            ok: true,
            value: hs,
            err: SnowError.ok(),
        };
    }

    /// Return the Diffie-Hellman shared-secret length in bytes.
    pub fn dhLen(): usize {
        return _.s.pubLen();
    }

    /// Return the Diffie-Hellman public key length in bytes.
    pub fn pubLen(): usize {
        return _.s.pubLen();
    }

    /// Execute a Diffie-Hellman token (`ee`, `es`, `se`, `ss`) based on initiator/responder role.
    fn performDh(token: DhToken): DhOutResult {
        let dh_out: [MAXDHLEN]u8 = [0; MAXDHLEN];
        let use_local_s = false;
        let use_remote_s = false;

        switch (token) {
            .Ee => {
                use_local_s = false;
                use_remote_s = false;
            },
            .Ss => {
                use_local_s = true;
                use_remote_s = true;
            },
            .Se => {
                if (_.initiator) {
                    use_local_s = true;
                    use_remote_s = false;
                } else {
                    use_local_s = false;
                    use_remote_s = true;
                }
            },
            .Es => {
                if (_.initiator) {
                    use_local_s = false;
                    use_remote_s = true;
                } else {
                    use_local_s = true;
                    use_remote_s = false;
                }
            },
        }

        const local_on = if (use_local_s) _.s.isOn() else _.e.isOn();
        const remote_on = if (use_remote_s) _.rs.isOn() else _.re.isOn();
        if (!(local_on && remote_on)) {
            return DhOutResult {
                ok: false,
                err: SnowError.fromState(StateProblem.MissingKeyMaterial),
            };
        }

        const pub_len = _.pubLen();
        const remote_slice = if (use_remote_s) _.rs.inner[0..pub_len] else _.re.inner[0..pub_len];
        const err = if (use_local_s)
            _.s.dh(remote_slice, dh_out[0..pub_len])
        else
            _.e.dh(remote_slice, dh_out[0..pub_len]);

        if (err.isErr()) {
            return DhOutResult { ok: false, err: err };
        }
        return DhOutResult { ok: true, bytes: dh_out, err: SnowError.ok() };
    }

    /// Return `true` if the previous write payload was encrypted (i.e. symmetric key is set).
    pub fn wasWritePayloadEncrypted(): bool {
        return _.symmetricstate.hasKey();
    }

    /// Construct a handshake message from `payload` and write it into `message`.
    ///
    /// On error, the `HandshakeState` is atomically rolled back to its pre-call checkpoint.
    pub fn writeMessage(*_, payload: []const u8, message: []u8): SizeResult {
        const cp = _.checkpoint();
        const res = _.writeMessageInner(payload, message);
        if (res.isOk()) {
            _.pattern_position += 1;
            _.my_turn = false;
            return res;
        }
        _.restore(cp);
        return res;
    }

    fn writeMessageInner(*_, payload: []const u8, message: []u8): SizeResult {
        if (!_.my_turn) {
            return SizeResult.fail(SnowError.fromState(StateProblem.NotTurnToWrite));
        }
        if (_.pattern_position >= _.msg_count) {
            return SizeResult.fail(SnowError.fromState(StateProblem.HandshakeAlreadyFinished));
        }

        const pub_len = _.e.pubLen();
        const dh_len = _.dhLen();
        let byte_index: usize = 0;
        const msg_pat = _.message_patterns[_.pattern_position];

        for (i of 0..msg_pat.len) {
            const tok = msg_pat.items[i];
            switch (tok) {
                .E => {
                    if (byte_index + pub_len > message.len) {
                        return SizeResult.fail(SnowError.input());
                    }
                    if (!_.fixed_ephemeral) {
                        const gerr = _.e.inner.generate(&_.rng);
                        if (gerr.isErr()) return SizeResult.fail(gerr);
                    }
                    const pk = _.e.pubkey();
                    @memcpy(message[byte_index..(byte_index + pk.len)], pk);
                    byte_index += pk.len;
                    _.symmetricstate.mixHash(pk);
                    if (_.params.handshake.hasPsk()) {
                        _.symmetricstate.mixKey(pk);
                    }
                    _.e.enable();
                },
                .S => {
                    if (!_.s.isOn()) {
                        return SizeResult.fail(SnowError.fromState(StateProblem.MissingKeyMaterial));
                    }
                    const tag_len: usize = if (_.symmetricstate.hasKey()) TAGLEN else 0;
                    if (byte_index + _.s.pubLen() + tag_len > message.len) {
                        return SizeResult.fail(SnowError.input());
                    }
                    const enc = _.symmetricstate.encryptAndMixHash(_.s.pubkey(), message[byte_index..message.len]);
                    if (enc.isErr()) return enc;
                    byte_index += enc.value;
                },
                .Psk => |n| {
                    const idx: usize = @intCast(n);
                    if (idx >= MAX_PSKS || !_.psks[idx].present) {
                        return SizeResult.fail(SnowError.fromState(StateProblem.MissingPsk));
                    }
                    _.symmetricstate.mixKeyAndHash(&_.psks[idx].key);
                },
                .Dhee => {
                    const d = _.performDh(DhToken.Ee);
                    if (!d.ok) return SizeResult.fail(d.err);
                    _.symmetricstate.mixKey(d.bytes[0..dh_len]);
                },
                .Dhes => {
                    const d = _.performDh(DhToken.Es);
                    if (!d.ok) return SizeResult.fail(d.err);
                    _.symmetricstate.mixKey(d.bytes[0..dh_len]);
                },
                .Dhse => {
                    const d = _.performDh(DhToken.Se);
                    if (!d.ok) return SizeResult.fail(d.err);
                    _.symmetricstate.mixKey(d.bytes[0..dh_len]);
                },
                .Dhss => {
                    const d = _.performDh(DhToken.Ss);
                    if (!d.ok) return SizeResult.fail(d.err);
                    _.symmetricstate.mixKey(d.bytes[0..dh_len]);
                },
            }
        }

        const tag_len: usize = if (_.symmetricstate.hasKey()) TAGLEN else 0;
        const target_len = byte_index + payload.len + tag_len;
        if (target_len > message.len || target_len > MAXMSGLEN) {
            return SizeResult.fail(SnowError.input());
        }
        const pay_res = _.symmetricstate.encryptAndMixHash(payload, message[byte_index..message.len]);
        if (pay_res.isErr()) return pay_res;
        byte_index += pay_res.value;

        if (_.pattern_position == _.msg_count - 1) {
            _.symmetricstate.split(&_.cipherstates.c0, &_.cipherstates.c1);
        }
        return SizeResult.ok(byte_index);
    }

    /// Read a Noise handshake message from `message` and write its decrypted payload into `payload`.
    ///
    /// On error, the `HandshakeState` is atomically rolled back to its pre-call checkpoint.
    pub fn readMessage(*_, message: []const u8, payload: []u8): SizeResult {
        const cp = _.checkpoint();
        const res = _.readMessageInner(message, payload);
        if (res.isOk()) {
            _.pattern_position += 1;
            _.my_turn = true;
            return res;
        }
        _.restore(cp);
        return res;
    }

    fn readMessageInner(*_, message: []const u8, payload: []u8): SizeResult {
        if (message.len > MAXMSGLEN) {
            return SizeResult.fail(SnowError.input());
        }
        if (_.my_turn) {
            return SizeResult.fail(SnowError.fromState(StateProblem.NotTurnToRead));
        }
        if (_.pattern_position >= _.msg_count) {
            return SizeResult.fail(SnowError.fromState(StateProblem.HandshakeAlreadyFinished));
        }

        const is_last = _.pattern_position == (_.msg_count - 1);
        const pub_len = _.e.pubLen();
        const dh_len = _.dhLen();
        let ptr = message;
        const msg_pat = _.message_patterns[_.pattern_position];

        for (i of 0..msg_pat.len) {
            const tok = msg_pat.items[i];
            switch (tok) {
                .E => {
                    if (ptr.len < pub_len) {
                        return SizeResult.fail(SnowError.input());
                    }
                    @memcpy(_.re.inner[0..pub_len], ptr[0..pub_len]);
                    ptr = ptr[pub_len..ptr.len];
                    _.symmetricstate.mixHash(_.re.inner[0..pub_len]);
                    if (_.params.handshake.hasPsk()) {
                        _.symmetricstate.mixKey(_.re.inner[0..pub_len]);
                    }
                    _.re.enable();
                },
                .S => {
                    const need: usize = if (_.symmetricstate.hasKey()) pub_len + TAGLEN else pub_len;
                    if (ptr.len < need) {
                        return SizeResult.fail(SnowError.input());
                    }
                    const data = ptr[0..need];
                    ptr = ptr[need..ptr.len];
                    const dec_res = _.symmetricstate.decryptAndMixHash(data, _.rs.inner[0..pub_len]);
                    if (dec_res.isErr()) return dec_res;
                    _.rs.enable();
                },
                .Psk => |n| {
                    const idx: usize = @intCast(n);
                    if (idx >= MAX_PSKS || !_.psks[idx].present) {
                        return SizeResult.fail(SnowError.fromState(StateProblem.MissingPsk));
                    }
                    _.symmetricstate.mixKeyAndHash(&_.psks[idx].key);
                },
                .Dhee => {
                    const d = _.performDh(DhToken.Ee);
                    if (!d.ok) return SizeResult.fail(d.err);
                    _.symmetricstate.mixKey(d.bytes[0..dh_len]);
                },
                .Dhes => {
                    const d = _.performDh(DhToken.Es);
                    if (!d.ok) return SizeResult.fail(d.err);
                    _.symmetricstate.mixKey(d.bytes[0..dh_len]);
                },
                .Dhse => {
                    const d = _.performDh(DhToken.Se);
                    if (!d.ok) return SizeResult.fail(d.err);
                    _.symmetricstate.mixKey(d.bytes[0..dh_len]);
                },
                .Dhss => {
                    const d = _.performDh(DhToken.Ss);
                    if (!d.ok) return SizeResult.fail(d.err);
                    _.symmetricstate.mixKey(d.bytes[0..dh_len]);
                },
            }
        }

        const dec_pay = _.symmetricstate.decryptAndMixHash(ptr, payload);
        if (dec_pay.isErr()) return dec_pay;

        if (is_last) {
            _.symmetricstate.split(&_.cipherstates.c0, &_.cipherstates.c1);
        }

        return SizeResult.ok(dec_pay.value);
    }

    /// Set the pre-shared key at the specified slot `location` (`0..MAX_PSKS`).
    pub fn setPsk(*_, location: usize, key: []const u8): SnowError {
        if (key.len != PSKLEN || location >= MAX_PSKS) {
            return SnowError.input();
        }
        _.psks[location] = PskSlot.fromSlice(key);
        return SnowError.ok();
    }

    /// Get the remote party's static public key, if known.
    pub fn getRemoteStatic(): ([]const u8)? {
        return _.rs.slice(_.s.pubLen());
    }

    /// Get the remote party's ephemeral public key, if received.
    pub fn getRemoteEphemeral(): ([]const u8)? {
        return _.re.slice(_.e.pubLen());
    }

    /// Get the current handshake hash (`h[0..HASHLEN]`).
    pub fn getHandshakeHash(): []const u8 {
        return _.symmetricstate.handshakeHash();
    }

    /// Check if this session was started as the initiator.
    pub fn isInitiator(): bool {
        return _.initiator;
    }

    /// Check if the handshake has completed and can transition to transport mode.
    pub fn isHandshakeFinished(): bool {
        return _.pattern_position == _.msg_count;
    }

    /// Check if it is currently our turn to send a handshake message.
    pub fn isMyTurn(): bool {
        return _.my_turn;
    }

    /// Return the current message index in the handshake sequence.
    pub fn patternPosition(): usize {
        return _.pattern_position;
    }

    /// Return how many handshake messages remain before completion.
    pub fn remainingMessages(): usize {
        if (_.pattern_position >= _.msg_count) return 0;
        return _.msg_count - _.pattern_position;
    }

    /// Estimate the handshake overhead (bytes excluding payload) of the next handshake message.
    pub fn nextMessageOverhead(): usize {
        if (_.pattern_position >= _.msg_count) return 0;
        let overhead: usize = 0;
        let has_key = _.symmetricstate.hasKey();
        const pub_len = _.pubLen();
        const msg_pat = _.message_patterns[_.pattern_position];
        for (i of 0..msg_pat.len) {
            switch (msg_pat.items[i]) {
                .E => {
                    overhead += pub_len;
                    if (_.params.handshake.hasPsk()) has_key = true;
                },
                .S => {
                    overhead += pub_len;
                    if (has_key) overhead += TAGLEN;
                },
                .Psk, .Dhee, .Dhes, .Dhse, .Dhss => {
                    has_key = true;
                },
            }
        }
        if (has_key) overhead += TAGLEN;
        return overhead;
    }

    /// Perform the raw HKDF split calculation and return the two 32-byte transport keys.
    /// Matches `snow`'s `dangerously_get_raw_split` (`risky-raw-split` feature).
    pub fn dangerouslyGetRawSplit(*_): RawSplitKeys {
        let out0: [MAXHASHLEN]u8 = [0; MAXHASHLEN];
        let out1: [MAXHASHLEN]u8 = [0; MAXHASHLEN];
        _.symmetricstate.splitRaw(&out0, &out1);
        let keys = RawSplitKeys {};
        @memcpy(&keys.initiator_to_responder, out0[0..CIPHERKEYLEN]);
        @memcpy(&keys.responder_to_initiator, out1[0..CIPHERKEYLEN]);
        zeroize(&out0);
        zeroize(&out1);
        return keys;
    }

    /// Convert this finished `HandshakeState` into a stateful `TransportState`.
    pub fn intoTransportMode(): TransportStateResult {
        if (!_.isHandshakeFinished()) {
            return TransportStateResult {
                ok: false,
                err: SnowError.fromState(StateProblem.HandshakeNotFinished),
            };
        }
        return TransportStateResult {
            ok: true,
            value: TransportState.fromParts(
                _.cipherstates,
                _.params.handshake.pattern,
                _.pubLen(),
                _.rs,
                _.initiator,
            ),
            err: SnowError.ok(),
        };
    }

    /// Convert this finished `HandshakeState` into a `StatelessTransportState`.
    pub fn intoStatelessTransportMode(): StatelessTransportStateResult {
        if (!_.isHandshakeFinished()) {
            return StatelessTransportStateResult {
                ok: false,
                err: SnowError.fromState(StateProblem.HandshakeNotFinished),
            };
        }
        return StatelessTransportStateResult {
            ok: true,
            value: StatelessTransportState.fromParts(
                _.cipherstates,
                _.params.handshake.pattern,
                _.pubLen(),
                _.rs,
                _.initiator,
            ),
            err: SnowError.ok(),
        };
    }

    /// Capture a checkpoint of the handshake state for atomic rollback.
    pub fn checkpoint(): HandshakeCheckpoint {
        return HandshakeCheckpoint {
            rs: _.rs,
            re: _.re,
            symmetric_state: _.symmetricstate.checkpoint(),
        };
    }

    /// Restore a previously captured `HandshakeCheckpoint`.
    pub fn restore(*_, cp: HandshakeCheckpoint) {
        _.rs = cp.rs;
        _.re = cp.re;
        _.symmetricstate.restore(cp.symmetric_state);
    }

    /// Zeroize sensitive key material held by this handshake state.
    pub fn clear(*_) {
        _.symmetricstate.clear();
        _.cipherstates.clear();
        zeroize(&_.s.inner.privkey_buf);
        zeroize(&_.e.inner.privkey_buf);
        for (i of 0..MAX_PSKS) {
            zeroize(&_.psks[i].key);
            _.psks[i].present = false;
        }
    }
}

/// Result of constructing a `HandshakeState`.
pub struct HandshakeStateResult {
    pub ok: bool = false,
    pub value: HandshakeState = HandshakeState {},
    pub err: SnowError = SnowError.ok(),

    pub fn isOk(): bool { return _.ok && _.err.isOk(); }
    pub fn isErr(): bool { return !_.ok || _.err.isErr(); }
}
