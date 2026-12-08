// Builder for validating prerequisites and constructing a Noise `HandshakeState`.
// Ported 1:1 from `snow/src/builder.rs`.

const std = @import("std");
import { MAXDHLEN, MAX_PSKS, PSKLEN } from "./constants.cp";
import { CipherState, CipherStates } from "./cipherstate.cp";
import { DefaultResolver, DhState, Keypair, KeypairResult } from "./crypto.cp";
import { SnowError, InitStage, Prerequisite } from "./error.cp";
import { HandshakeState, HandshakeStateResult, PskSlot } from "./handshakestate.cp";
import { NoiseParams } from "./params.cp";
import {
    ToggleDh,
    ToggleKeyBuf,
    constantTimeEq,
    patternNeedsKnownRemotePubkey,
    patternNeedsLocalStaticKey,
} from "./utils.cp";

/// Generates a `HandshakeState` and validates that all prerequisites for the chosen
/// `NoiseParams` are satisfied.
///
/// Mirrors `snow::Builder`.
pub struct Builder {
    pub params: NoiseParams = NoiseParams {},
    pub resolver: DefaultResolver = DefaultResolver.default(),
    pub has_s: bool = false,
    pub s_buf: [MAXDHLEN]u8 = [0; MAXDHLEN],
    pub s_len: usize = 0,
    pub has_e_fixed: bool = false,
    pub e_fixed_buf: [MAXDHLEN]u8 = [0; MAXDHLEN],
    pub e_fixed_len: usize = 0,
    pub has_rs: bool = false,
    pub rs_buf: [MAXDHLEN]u8 = [0; MAXDHLEN],
    pub rs_len: usize = 0,
    pub psks: [MAX_PSKS]PskSlot = [PskSlot {}; MAX_PSKS],
    pub has_plog: bool = false,
    pub plog_buf: [256]u8 = [0; 256],
    pub plog_len: usize = 0,
    pub plog_slice: ([]const u8)? = null,

    /// Create a `Builder` with the default crypto resolver.
    pub static fn new(params: NoiseParams): Builder {
        return Builder.withResolver(params, DefaultResolver.default());
    }

    /// Create a `Builder` by parsing a Noise protocol name string directly.
    pub static fn fromPatternStr(pattern_str: []const u8): BuilderResult {
        const pr = NoiseParams.parse(pattern_str);
        if (!pr.ok) {
            return BuilderResult { ok: false, err: pr.err };
        }
        return BuilderResult {
            ok: true,
            value: Builder.new(pr.value),
            err: SnowError.ok(),
        };
    }

    /// Create a `Builder` with a custom `DefaultResolver` (e.g. deterministic seeded RNG).
    pub static fn withResolver(params: NoiseParams, resolver: DefaultResolver): Builder {
        return Builder {
            params: params,
            resolver: resolver,
        };
    }

    /// Specify a 32-byte pre-shared key at slot `location` (`0..MAX_PSKS`).
    ///
    /// Errors:
    /// - `InitStage.ValidatePskPosition` if `location >= MAX_PSKS`.
    /// - `InitStage.ValidatePskLengths` if `key.len != PSKLEN`.
    /// - `InitStage.ParameterOverwrite` if this slot was already set.
    pub fn psk(*_, location: u8, key: []const u8): SnowError {
        const idx: usize = @intCast(location);
        if (idx >= MAX_PSKS) {
            return SnowError.fromInit(InitStage.ValidatePskPosition);
        }
        if (key.len != PSKLEN) {
            return SnowError.fromInit(InitStage.ValidatePskLengths);
        }
        if (_.psks[idx].present) {
            return SnowError.fromInit(InitStage.ParameterOverwrite);
        }
        _.psks[idx] = PskSlot.fromSlice(key);
        return SnowError.ok();
    }

    /// Set the local static private key (can be generated via `generateKeypair()`).
    ///
    /// Errors:
    /// - `InitStage.ParameterOverwrite` if called more than once.
    /// - `InitStage.ValidateKeyLengths` if `key.len > MAXDHLEN`.
    pub fn localPrivateKey(*_, key: []const u8): SnowError {
        if (_.has_s) {
            return SnowError.fromInit(InitStage.ParameterOverwrite);
        }
        if (key.len > MAXDHLEN) {
            return SnowError.fromInit(InitStage.ValidateKeyLengths);
        }
        @memcpy(_.s_buf[0..key.len], key);
        _.s_len = key.len;
        _.has_s = true;
        return SnowError.ok();
    }

    /// Set a fixed ephemeral private key (for deterministic Noise test vectors ONLY).
    pub fn fixedEphemeralKeyForTestingOnly(*_, key: []const u8): SnowError {
        if (key.len > MAXDHLEN) {
            return SnowError.fromInit(InitStage.ValidateKeyLengths);
        }
        @memcpy(_.e_fixed_buf[0..key.len], key);
        _.e_fixed_len = key.len;
        _.has_e_fixed = true;
        return SnowError.ok();
    }

    /// Set arbitrary prologue data to be mixed into the handshake hash before any messages.
    ///
    /// Errors:
    /// - `InitStage.ParameterOverwrite` if called more than once.
    pub fn prologue(*_, data: []const u8): SnowError {
        if (_.has_plog) {
            return SnowError.fromInit(InitStage.ParameterOverwrite);
        }
        _.has_plog = true;
        if (data.len <= _.plog_buf.len) {
            @memcpy(_.plog_buf[0..data.len], data);
            _.plog_len = data.len;
            _.plog_slice = null;
        } else {
            _.plog_len = 0;
            _.plog_slice = data;
        }
        return SnowError.ok();
    }

    /// Set the remote party's static public key.
    ///
    /// Errors:
    /// - `InitStage.ParameterOverwrite` if called more than once.
    /// - `InitStage.ValidateKeyLengths` if `pub_key.len > MAXDHLEN`.
    pub fn remotePublicKey(*_, pub_key: []const u8): SnowError {
        if (_.has_rs) {
            return SnowError.fromInit(InitStage.ParameterOverwrite);
        }
        if (pub_key.len > MAXDHLEN) {
            return SnowError.fromInit(InitStage.ValidateKeyLengths);
        }
        @memcpy(_.rs_buf[0..pub_key.len], pub_key);
        _.rs_len = pub_key.len;
        _.has_rs = true;
        return SnowError.ok();
    }

    /// Generate a new asymmetric Diffie-Hellman keypair for use as a static key.
    pub fn generateKeypair(): KeypairResult {
        let rng = _.resolver.resolveRng();
        const dh_res = _.resolver.resolveDh(_.params.dh);
        if (!dh_res.ok) {
            return KeypairResult { ok: false, err: dh_res.err };
        }
        let dh = dh_res.value;
        const gerr = dh.generate(&rng);
        if (gerr.isErr()) {
            return KeypairResult { ok: false, err: gerr };
        }
        let kp = Keypair { len: dh.pubLen() };
        @memcpy(kp.priv_bytes[0..dh.privLen()], dh.privkey());
        @memcpy(kp.pub_bytes[0..dh.pubLen()], dh.pubkey());
        return KeypairResult { ok: true, value: kp, err: SnowError.ok() };
    }

    /// Build a `HandshakeState` for the initiator role (sends the first message).
    pub fn buildInitiator(): HandshakeStateResult {
        return _.build(true);
    }

    /// Build a `HandshakeState` for the responder role (receives the first message).
    pub fn buildResponder(): HandshakeStateResult {
        return _.build(false);
    }

    /// Validate all prerequisites, resolve crypto primitives, and construct a `HandshakeState`.
    pub fn build(initiator: bool): HandshakeStateResult {
        if (!_.has_s && patternNeedsLocalStaticKey(_.params.handshake.pattern, initiator)) {
            return HandshakeStateResult {
                ok: false,
                err: SnowError.fromPrereq(Prerequisite.LocalPrivateKey),
            };
        }
        if (!_.has_rs && patternNeedsKnownRemotePubkey(_.params.handshake.pattern, initiator)) {
            return HandshakeStateResult {
                ok: false,
                err: SnowError.fromPrereq(Prerequisite.RemotePublicKey),
            };
        }

        const rng = _.resolver.resolveRng();
        const hs_cipher = _.resolver.resolveCipher(_.params.cipher);
        const hash = _.resolver.resolveHash(_.params.hash);

        const s_dh_res = _.resolver.resolveDh(_.params.dh);
        if (!s_dh_res.ok) return HandshakeStateResult { ok: false, err: s_dh_res.err };
        let s_dh = s_dh_res.value;

        const e_dh_res = _.resolver.resolveDh(_.params.dh);
        if (!e_dh_res.ok) return HandshakeStateResult { ok: false, err: e_dh_res.err };
        let e_dh = e_dh_res.value;

        const c1 = _.resolver.resolveCipher(_.params.cipher);
        const c2 = _.resolver.resolveCipher(_.params.cipher);
        const hs_cs = CipherState.new(hs_cipher);
        const cs_res = CipherStates.new(CipherState.new(c1), CipherState.new(c2));
        if (!cs_res.ok) return HandshakeStateResult { ok: false, err: cs_res.err };

        if (_.has_s && _.s_len != s_dh.privLen()) {
            return HandshakeStateResult {
                ok: false,
                err: SnowError.fromInit(InitStage.ValidateKeyLengths),
            };
        }
        if (_.has_e_fixed && (_.e_fixed_len != e_dh.privLen() || _.e_fixed_len > MAXDHLEN)) {
            return HandshakeStateResult {
                ok: false,
                err: SnowError.fromInit(InitStage.ValidateKeyLengths),
            };
        }
        if (_.has_rs && _.rs_len != s_dh.pubLen()) {
            return HandshakeStateResult {
                ok: false,
                err: SnowError.fromInit(InitStage.ValidateKeyLengths),
            };
        }

        let s_toggle = ToggleDh.off(s_dh);
        if (_.has_s) {
            const serr = s_toggle.inner.set(_.s_buf[0.._.s_len]);
            if (serr.isErr()) return HandshakeStateResult { ok: false, err: serr };
            s_toggle.enable();
        }

        let e_toggle = ToggleDh.off(e_dh);
        if (_.has_e_fixed) {
            const eerr = e_toggle.inner.set(_.e_fixed_buf[0.._.e_fixed_len]);
            if (eerr.isErr()) return HandshakeStateResult { ok: false, err: eerr };
        }

        let rs_toggle = ToggleKeyBuf.emptyOff();
        if (_.has_rs) {
            rs_toggle = ToggleKeyBuf.fromSliceOn(_.rs_buf[0.._.rs_len]);
        }

        const re_toggle = ToggleKeyBuf.emptyOff();

        let plog: []const u8 = "";
        if (_.has_plog) {
            if (s := _.plog_slice) {
                plog = s;
            } else {
                plog = _.plog_buf[0.._.plog_len];
            }
        }

        return HandshakeState.new(
            rng,
            hs_cs,
            hash,
            s_toggle,
            e_toggle,
            _.has_e_fixed,
            rs_toggle,
            re_toggle,
            initiator,
            _.params,
            _.psks,
            plog,
            cs_res.value,
        );
    }

    /// Compare two `Keypair`s in constant time (matching `PartialEq for snow::Keypair`).
    pub static fn keypairEql(a: Keypair, b: Keypair): bool {
        return constantTimeEq(a.privateSlice(), b.privateSlice()) &&
            constantTimeEq(a.publicSlice(), b.publicSlice());
    }
}

/// Result of constructing a `Builder`.
pub struct BuilderResult {
    pub ok: bool = false,
    pub value: Builder = Builder {},
    pub err: SnowError = SnowError.ok(),

    pub fn isOk(): bool { return _.ok && _.err.isOk(); }
    pub fn isErr(): bool { return !_.ok || _.err.isErr(); }
}
