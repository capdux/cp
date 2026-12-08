// Crypto resolvers (`RingResolver`, `FallbackResolver`, `CryptoResolver`) and high-level
// Noise session helpers (`Session`, `PatternInfo`, `NoiseSessionState`).
// Ported from `snow/src/resolvers/mod.rs`, `snow/src/resolvers/ring.rs`, and `snow/src/lib.rs`.

const std = @import("std");
import { CIPHERKEYLEN, MAXDHLEN, MAXHASHLEN, MAXMSGLEN, TAGLEN } from "./constants.cp";
import { CipherImpl, DefaultResolver, DhState, DhStateResult, HashImpl, NoiseRng } from "./crypto.cp";
import { SnowError, InitStage, StateProblem, SizeResult } from "./error.cp";
import { HandshakeState } from "./handshakestate.cp";
import {
    CipherChoice,
    DHChoice,
    HandshakeChoice,
    HandshakePattern,
    HandshakeTokens,
    HashChoice,
    NoiseParams,
    SUPPORTED_HANDSHAKE_PATTERNS,
} from "./params.cp";
import { StatelessTransportState } from "./stateless_transportstate.cp";
import { TransportState } from "./transportstate.cp";
import { patternNeedsKnownRemotePubkey, patternNeedsLocalStaticKey } from "./utils.cp";

/// Resolver implementation backend selector.
pub enum ResolverKind {
    Default,
    Ring,
    Fallback,
    Deterministic,

    pub fn name(): []const u8 {
        return switch (_) {
            .Default => "default",
            .Ring => "ring",
            .Fallback => "fallback",
            .Deterministic => "deterministic",
        };
    }
}

/// Hardware-accelerated / `ring`-compatible crypto resolver mirroring `snow::resolvers::RingResolver`.
///
/// Supports `Curve25519`, `ChaChaPoly`, `AESGCM`, `SHA256`, `SHA512`; rejects `BLAKE2s`/`BLAKE2b`
/// (which `FallbackResolver` delegates to `DefaultResolver`, matching upstream `snow/src/resolvers/ring.rs`).
pub struct RingResolver {
    pub rng_seed: u64? = null,

    pub static fn default(): RingResolver {
        return RingResolver { rng_seed: null };
    }

    pub static fn deterministic(seed: u64): RingResolver {
        return RingResolver { rng_seed: seed };
    }

    pub fn resolveRng(): NoiseRng {
        if (s := _.rng_seed) return NoiseRng.seeded(s);
        return NoiseRng.system();
    }

    pub fn resolveDh(choice: DHChoice): DhStateResult {
        return switch (choice) {
            .Curve25519 => DhState.init(DHChoice.Curve25519),
            .Curve448 => DhStateResult {
                ok: false,
                err: SnowError.fromInit(InitStage.GetDhImpl),
            },
        };
    }

    pub fn resolveHash(choice: HashChoice): HashImpl? {
        return switch (choice) {
            .SHA256 => HashImpl.init(HashChoice.SHA256),
            .SHA512 => HashImpl.init(HashChoice.SHA512),
            .Blake2s, .Blake2b => null,
        };
    }

    pub fn resolveCipher(choice: CipherChoice): CipherImpl? {
        return switch (choice) {
            .ChaChaPoly => CipherImpl.init(CipherChoice.ChaChaPoly),
            .AESGCM => CipherImpl.init(CipherChoice.AESGCM),
        };
    }

    pub fn supportsHash(choice: HashChoice): bool {
        return choice == HashChoice.SHA256 || choice == HashChoice.SHA512;
    }

    pub fn supportsDh(choice: DHChoice): bool {
        return choice == DHChoice.Curve25519;
    }
}

/// Composite resolver trying `RingResolver` first and falling back to `DefaultResolver`,
/// mirroring `snow::resolvers::FallbackResolver`.
pub struct FallbackResolver {
    pub primary: RingResolver = RingResolver.default(),
    pub fallback: DefaultResolver = DefaultResolver.default(),

    pub static fn new(primary: RingResolver, fallback: DefaultResolver): FallbackResolver {
        return FallbackResolver {
            primary: primary,
            fallback: fallback,
        };
    }

    pub static fn default(): FallbackResolver {
        return FallbackResolver.new(RingResolver.default(), DefaultResolver.default());
    }

    pub fn resolveRng(): NoiseRng {
        return _.primary.resolveRng();
    }

    pub fn resolveDh(choice: DHChoice): DhStateResult {
        const res = _.primary.resolveDh(choice);
        if (res.ok) return res;
        return _.fallback.resolveDh(choice);
    }

    pub fn resolveHash(choice: HashChoice): HashImpl {
        if (h := _.primary.resolveHash(choice)) {
            return h;
        }
        return _.fallback.resolveHash(choice);
    }

    pub fn resolveCipher(choice: CipherChoice): CipherImpl {
        if (c := _.primary.resolveCipher(choice)) {
            return c;
        }
        return _.fallback.resolveCipher(choice);
    }

    pub fn toDefaultResolver(): DefaultResolver {
        return _.fallback;
    }
}

/// Static descriptor summarizing security and key requirements of a Noise `HandshakePattern`.
pub struct PatternInfo {
    pub pattern: HandshakePattern = HandshakePattern.XX,
    pub name: []const u8 = "XX",
    pub is_one_way: bool = false,
    pub initiator_needs_static: bool = true,
    pub responder_needs_static: bool = true,
    pub initiator_needs_remote_static: bool = false,
    pub responder_needs_remote_static: bool = false,
    pub message_count: usize = 3,

    /// Describe any of the 15 fundamental Noise handshake patterns.
    pub static fn of(pattern: HandshakePattern): PatternInfo {
        const msg_count: usize = switch (pattern) {
            .N, .K, .X => 1,
            .XN, .XK, .XX => 3,
            else => 2,
        };
        return PatternInfo {
            pattern: pattern,
            name: pattern.toStr(),
            is_one_way: pattern.isOneWay(),
            initiator_needs_static: patternNeedsLocalStaticKey(pattern, true),
            responder_needs_static: patternNeedsLocalStaticKey(pattern, false),
            initiator_needs_remote_static: patternNeedsKnownRemotePubkey(pattern, true),
            responder_needs_remote_static: patternNeedsKnownRemotePubkey(pattern, false),
            message_count: msg_count,
        };
    }

    /// Look up `PatternInfo` by pattern name string (e.g. `"XX"`, `"IK"`, `"N"`).
    pub static fn fromName(name: []const u8): PatternInfo? {
        if (p := HandshakePattern.parse(name)) {
            return PatternInfo.of(p);
        }
        return null;
    }
}

/// Phase tag for `NoiseSession`.
pub enum SessionPhase {
    Handshake,
    Transport,
    StatelessTransport,
}

/// Unified high-level Noise session wrapper that manages transitioning from `HandshakeState`
/// to `TransportState` or `StatelessTransportState` without manual type juggling.
pub struct NoiseSession {
    pub phase: SessionPhase = SessionPhase.Handshake,
    pub handshake: HandshakeState = HandshakeState {},
    pub transport: TransportState = TransportState {},
    pub stateless: StatelessTransportState = StatelessTransportState {},

    pub static fn fromHandshake(hs: HandshakeState): NoiseSession {
        return NoiseSession {
            phase: SessionPhase.Handshake,
            handshake: hs,
        };
    }

    pub fn isHandshake(): bool {
        return _.phase == SessionPhase.Handshake;
    }

    pub fn isTransport(): bool {
        return _.phase == SessionPhase.Transport;
    }

    pub fn isStatelessTransport(): bool {
        return _.phase == SessionPhase.StatelessTransport;
    }

    pub fn isHandshakeFinished(): bool {
        if (_.phase != SessionPhase.Handshake) return true;
        return _.handshake.isHandshakeFinished();
    }

    pub fn isInitiator(): bool {
        return switch (_.phase) {
            .Handshake => _.handshake.isInitiator(),
            .Transport => _.transport.isInitiator(),
            .StatelessTransport => _.stateless.isInitiator(),
        };
    }

    pub fn getRemoteStatic(): ([]const u8)? {
        return switch (_.phase) {
            .Handshake => _.handshake.getRemoteStatic(),
            .Transport => _.transport.getRemoteStatic(),
            .StatelessTransport => _.stateless.getRemoteStatic(),
        };
    }

    pub fn getHandshakeHash(): []const u8 {
        return _.handshake.getHandshakeHash();
    }

    /// Write a message in either `Handshake` or `Transport` phase.
    pub fn writeMessage(*_, payload: []const u8, out: []u8): SizeResult {
        return switch (_.phase) {
            .Handshake => _.handshake.writeMessage(payload, out),
            .Transport => _.transport.writeMessage(payload, out),
            .StatelessTransport => SizeResult.fail(SnowError.fromState(StateProblem.NotTurnToWrite)),
        };
    }

    /// Read a message in either `Handshake` or `Transport` phase.
    pub fn readMessage(*_, message: []const u8, out: []u8): SizeResult {
        return switch (_.phase) {
            .Handshake => _.handshake.readMessage(message, out),
            .Transport => _.transport.readMessage(message, out),
            .StatelessTransport => SizeResult.fail(SnowError.fromState(StateProblem.NotTurnToRead)),
        };
    }

    /// Transition from `Handshake` into stateful `Transport` phase once finished.
    pub fn intoTransportMode(*_): SnowError {
        if (_.phase != SessionPhase.Handshake) {
            return SnowError.fromState(StateProblem.HandshakeAlreadyFinished);
        }
        const tr = _.handshake.intoTransportMode();
        if (!tr.ok) return tr.err;
        _.transport = tr.value;
        _.phase = SessionPhase.Transport;
        return SnowError.ok();
    }

    /// Transition from `Handshake` into `StatelessTransport` phase once finished.
    pub fn intoStatelessTransportMode(*_): SnowError {
        if (_.phase != SessionPhase.Handshake) {
            return SnowError.fromState(StateProblem.HandshakeAlreadyFinished);
        }
        const st = _.handshake.intoStatelessTransportMode();
        if (!st.ok) return st.err;
        _.stateless = st.value;
        _.phase = SessionPhase.StatelessTransport;
        return SnowError.ok();
    }

    /// Zeroize all key material in whichever phase is active.
    pub fn clear(*_) {
        _.handshake.clear();
        _.transport.clear();
        _.stateless.clear();
    }
}

/// Validate a Noise protocol pattern string without constructing a `Builder`.
pub fn validatePatternName(s: []const u8): SnowError {
    const pr = NoiseParams.parse(s);
    if (!pr.ok) return pr.err;
    const tr = HandshakeTokens.fromChoice(pr.value.handshake);
    if (!tr.ok) return tr.err;
    return SnowError.ok();
}

/// Return all 15 fundamental Noise handshake patterns supported by Snow.
pub fn supportedPatterns(): []const HandshakePattern {
    return &SUPPORTED_HANDSHAKE_PATTERNS;
}
