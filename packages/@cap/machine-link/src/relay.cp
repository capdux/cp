// Origin: _ref/orca/cloud/packages/relay-contract/src/{host-proof-transcript,control-messages,close-codes,protocol-limits,admission-budgets}.ts & cloud/apps/relay (stablyai/orca MIT, absorbed 2026-12-27)
// Pure Safe Strict-RAII CP Orca Relay core for @cap/machine-link:
// - X25519 Host Proof & Pairing Handshake with domain-separated transcript MAC and 24h session keys
// - Binary Relay Wire Frame Codec ([u32 BE payload_len][u8 kind][u64 BE seq][payload])
// - Critical-Frame-Preserving Disconnect Ring Buffer
// - Bidirectional Splice Session State Machine with Admission Rate Budgets & Hibernation Detection

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";
import { X25519KeyPair, hmacSha256Raw, sha256Raw } from "cap:crypto";
import { ctEqual, readU32BE, readU64BE, writeU32BE, writeU64BE } from "cap:bin";

// ============================================================================
// 1. Constants, Errors & Close Codes
// ============================================================================

pub const RELAY_MAX_FRAME_PAYLOAD_BYTES: usize = 16 * 1024 * 1024;
pub const RELAY_DEFAULT_RING_CAPACITY: usize = 256 * 1024;
pub const RELAY_MAX_RING_CAPACITY: usize = 4 * 1024 * 1024;
pub const RELAY_SESSION_TTL_MS: i64 = 24 * 60 * 60 * 1000;

pub const RELAY_FRAME_HEADER_LEN: usize = 13;
pub const RELAY_DEFAULT_CHALLENGE_TTL_MS: i64 = 30 * 1000;
pub const RELAY_DEFAULT_MAX_FRAMES_PER_SEC: u64 = 4096;
pub const RELAY_DEFAULT_MAX_BYTES_PER_SEC: u64 = 16 * 1024 * 1024;
pub const RELAY_MAX_HOST_ID_LEN: usize = 128;

pub const RELAY_PROOF_TRANSCRIPT_DOMAIN: []const u8 = "capdux-orca-relay-proof-v1|";
pub const RELAY_SESSION_KEY_DOMAIN: []const u8 = "capdux-orca-relay-session-key-v1|";

pub err RelayError {
    OutOfMemory,
    InvalidArgument,
    InvalidState,
    ChallengeExpired,
    InvalidPublicKey,
    InvalidProof,
    KeyDerivationFailed,
    FrameTooShort,
    FrameTooLarge,
    InvalidFrameKind,
    TruncatedPayload,
    BufferCapacityExceeded,
    CriticalBufferFull,
    RateLimitExceeded,
    SessionClosed,
    PeerDisconnected,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RelayCloseCode: u16 {
    Normal = 1000,
    PolicyViolation = 1008,
    MessageTooBig = 1009,
    HostOffline = 4001,
    AuthFailed = 4003,
    SessionSuperseded = 4009,
    RateLimited = 4029,

    fn code(): u16 {
        return _ as u16;
    }

    fn isRetryable(): bool {
        return _ == .HostOffline || _ == .RateLimited;
    }

    static fn parseCode(raw: u16): RelayCloseCode? {
        switch (raw) {
            1000 => return .Normal,
            1008 => return .PolicyViolation,
            1009 => return .MessageTooBig,
            4001 => return .HostOffline,
            4003 => return .AuthFailed,
            4009 => return .SessionSuperseded,
            4029 => return .RateLimited,
            else => return null,
        }
    }
}

// ============================================================================
// Internal Zero-Allocation Stack Utilities
// ============================================================================

fn copyFixedBytes(dst: []u8, src: []const u8): usize {
    const n = if (src.len < dst.len) src.len else dst.len;
    if (n > 0) @memcpy(dst[0..n], src[0..n]);
    return n;
}

fn hasControlBytes(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == 0 || c == '\r' || c == '\n') return true;
    }
    return false;
}

fn buildProofTranscriptHash(
    host_id: []const u8,
    relay_pk: [32]u8,
    host_pk: [32]u8,
    nonce: [32]u8,
    issued_ms: i64,
): [32]u8 {
    // Max size: 27 (domain) + 128 (host_id) + 32 + 32 + 32 + 8 = 259 bytes.
    let buf: [320]u8 = [0; 320];
    let pos: usize = 0;

    @memcpy(buf[pos .. pos + RELAY_PROOF_TRANSCRIPT_DOMAIN.len], RELAY_PROOF_TRANSCRIPT_DOMAIN);
    pos += RELAY_PROOF_TRANSCRIPT_DOMAIN.len;

    const hid_len = if (host_id.len <= RELAY_MAX_HOST_ID_LEN) host_id.len else RELAY_MAX_HOST_ID_LEN;
    if (hid_len > 0) {
        @memcpy(buf[pos .. pos + hid_len], host_id[0..hid_len]);
        pos += hid_len;
    }

    @memcpy(buf[pos .. pos + 32], relay_pk[0..32]);
    pos += 32;

    @memcpy(buf[pos .. pos + 32], host_pk[0..32]);
    pos += 32;

    @memcpy(buf[pos .. pos + 32], nonce[0..32]);
    pos += 32;

    const issued_bits: u64 = @bitCast(issued_ms);
    * = writeU64BE(buf[0..], pos, issued_bits);
    pos += 8;

    let digest: [32]u8 = [0; 32];
    sha256Raw(&digest, buf[0..pos]);
    return digest;
}

fn deriveSessionKeyBytes(shared_secret: [32]u8, transcript_hash: [32]u8): [32]u8 {
    let msg: [96]u8 = [0; 96];
    let pos: usize = 0;
    @memcpy(msg[pos .. pos + RELAY_SESSION_KEY_DOMAIN.len], RELAY_SESSION_KEY_DOMAIN);
    pos += RELAY_SESSION_KEY_DOMAIN.len;
    @memcpy(msg[pos .. pos + 32], transcript_hash[0..32]);
    pos += 32;

    let out_key: [32]u8 = [0; 32];
    hmacSha256Raw(&out_key, shared_secret[0..32], msg[0..pos]);
    return out_key;
}

// ============================================================================
// 2. X25519 Host Proof & Pairing Handshake
// ============================================================================

pub struct RelayHostChallenge {
    pub host_id_buf: [128]u8 = [0; 128],
    pub host_id_len: usize = 0,
    pub relay_pk: [32]u8 = [0; 32],
    pub nonce: [32]u8 = [0; 32],
    pub issued_ms: i64 = 0,
    pub expires_ms: i64 = 0,

    pub fn hostIdSlice(): []const u8 {
        return _.host_id_buf[0.._.host_id_len];
    }

    pub fn isExpired(now_ms: i64): bool {
        return now_ms > _.expires_ms || now_ms < _.issued_ms;
    }
}

pub struct RelayIssuedChallenge {
    pub challenge: RelayHostChallenge,
    pub relay_kp: X25519KeyPair,
}

pub struct RelayHostProof {
    pub host_pk: [32]u8 = [0; 32],
    pub proof_mac: [32]u8 = [0; 32],
    pub transcript_hash: [32]u8 = [0; 32],
    pub session_key: [32]u8 = [0; 32],
}

pub struct RelaySessionKey {
    pub key: [32]u8 = [0; 32],
    pub host_id_buf: [128]u8 = [0; 128],
    pub host_id_len: usize = 0,
    pub host_pk: [32]u8 = [0; 32],
    pub minted_ms: i64 = 0,
    pub expires_ms: i64 = 0,

    pub fn hostIdSlice(): []const u8 {
        return _.host_id_buf[0.._.host_id_len];
    }

    pub fn isExpired(now_ms: i64): bool {
        return now_ms > _.expires_ms || now_ms < _.minted_ms;
    }

    pub fn isValid(now_ms: i64): bool {
        return !_.isExpired(now_ms);
    }
}

pub struct X25519RelayPairing {
    /// Issues a host pairing challenge backed by a freshly generated ephemeral X25519 keypair.
    pub static fn issueChallenge(
        host_id: []const u8,
        nonce_32: []const u8,
        now_ms: i64,
        ttl_ms: i64,
    ): RelayIssuedChallenge ! RelayError {
        const relay_kp = X25519KeyPair.generate();
        const challenge = X25519RelayPairing.issueChallengeWithKeyPair(
            relay_kp,
            host_id,
            nonce_32,
            now_ms,
            ttl_ms,
        )?;
        return RelayIssuedChallenge{
            challenge: challenge,
            relay_kp: relay_kp,
        };
    }

    /// Deterministic variant of `issueChallenge` accepting a caller-provided relay X25519 keypair.
    pub static fn issueChallengeWithKeyPair(
        relay_kp: X25519KeyPair,
        host_id: []const u8,
        nonce_32: []const u8,
        now_ms: i64,
        ttl_ms: i64,
    ): RelayHostChallenge ! RelayError {
        if (host_id.len == 0 || host_id.len > RELAY_MAX_HOST_ID_LEN || hasControlBytes(host_id)) {
            return RelayError.InvalidArgument;
        }
        if (nonce_32.len != 32) {
            return RelayError.InvalidArgument;
        }
        const effective_ttl = if (ttl_ms > 0) ttl_ms else RELAY_DEFAULT_CHALLENGE_TTL_MS;
        let challenge = RelayHostChallenge{
            relay_pk: relay_kp.public_key,
            issued_ms: now_ms,
            expires_ms: now_ms + effective_ttl,
        };
        challenge.host_id_len = copyFixedBytes(challenge.host_id_buf[0..], host_id);
        @memcpy(challenge.nonce[0..32], nonce_32[0..32]);
        return challenge;
    }

    /// Host answers a relay challenge by computing X25519 ECDH shared secret,
    /// domain-separated SHA-256 transcript digest, HMAC-SHA256 proof MAC, and 32-byte session key.
    pub static fn answerChallenge(
        host_kp: X25519KeyPair,
        challenge: RelayHostChallenge,
    ): RelayHostProof ! RelayError {
        if (challenge.host_id_len == 0 || challenge.host_id_len > RELAY_MAX_HOST_ID_LEN) {
            return RelayError.InvalidArgument;
        }
        const shared_opt = X25519KeyPair.sharedSecret(
            host_kp.secret_key[0..32],
            challenge.relay_pk[0..32],
        );
        const shared_secret = shared_opt ?? return RelayError.KeyDerivationFailed;

        const transcript_hash = buildProofTranscriptHash(
            challenge.hostIdSlice(),
            challenge.relay_pk,
            host_kp.public_key,
            challenge.nonce,
            challenge.issued_ms,
        );

        let proof_mac: [32]u8 = [0; 32];
        hmacSha256Raw(&proof_mac, shared_secret[0..32], transcript_hash[0..32]);

        const session_key = deriveSessionKeyBytes(shared_secret, transcript_hash);

        return RelayHostProof{
            host_pk: host_kp.public_key,
            proof_mac: proof_mac,
            transcript_hash: transcript_hash,
            session_key: session_key,
        };
    }

    /// Relay verifies the host's challenge proof in constant time and mints a 24-hour session key.
    pub static fn verifyProof(
        relay_sk: []const u8,
        expected_host_pk: []const u8,
        challenge: RelayHostChallenge,
        proof: RelayHostProof,
        now_ms: i64,
    ): RelaySessionKey ! RelayError {
        if (relay_sk.len != 32 || expected_host_pk.len != 32) {
            return RelayError.InvalidArgument;
        }
        if (challenge.host_id_len == 0 || challenge.host_id_len > RELAY_MAX_HOST_ID_LEN) {
            return RelayError.InvalidArgument;
        }
        if (challenge.isExpired(now_ms)) {
            return RelayError.ChallengeExpired;
        }
        if (!ctEqual(expected_host_pk, proof.host_pk[0..32])) {
            return RelayError.InvalidPublicKey;
        }

        const shared_opt = X25519KeyPair.sharedSecret(relay_sk, expected_host_pk);
        const shared_secret = shared_opt ?? return RelayError.KeyDerivationFailed;

        let host_pk_arr: [32]u8 = [0; 32];
        @memcpy(host_pk_arr[0..32], expected_host_pk[0..32]);

        const transcript_hash = buildProofTranscriptHash(
            challenge.hostIdSlice(),
            challenge.relay_pk,
            host_pk_arr,
            challenge.nonce,
            challenge.issued_ms,
        );

        let expected_mac: [32]u8 = [0; 32];
        hmacSha256Raw(&expected_mac, shared_secret[0..32], transcript_hash[0..32]);

        if (!ctEqual(expected_mac[0..32], proof.proof_mac[0..32])) {
            return RelayError.InvalidProof;
        }

        const session_key_bytes = deriveSessionKeyBytes(shared_secret, transcript_hash);

        let minted = RelaySessionKey{
            key: session_key_bytes,
            host_pk: host_pk_arr,
            minted_ms: now_ms,
            expires_ms: now_ms + RELAY_SESSION_TTL_MS,
        };
        minted.host_id_len = copyFixedBytes(minted.host_id_buf[0..], challenge.hostIdSlice());
        return minted;
    }
}

// ============================================================================
// 3. Binary Relay Wire Frame Codec
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RelayFrameKind: u8 {
    Control = 0x01,
    Data = 0x02,
    PtyData = 0x03,
    AgUiEvent = 0x04,
    Ack = 0x05,
    Heartbeat = 0x06,
    CriticalExit = 0x81,
    CriticalInputClosed = 0x82,
    CriticalApproval = 0x83,
    CriticalClose = 0x84,

    fn tag(): u8 {
        return _ as u8;
    }

    static fn parseTag(raw: u8): RelayFrameKind? {
        switch (raw) {
            0x01 => return .Control,
            0x02 => return .Data,
            0x03 => return .PtyData,
            0x04 => return .AgUiEvent,
            0x05 => return .Ack,
            0x06 => return .Heartbeat,
            0x81 => return .CriticalExit,
            0x82 => return .CriticalInputClosed,
            0x83 => return .CriticalApproval,
            0x84 => return .CriticalClose,
            else => return null,
        }
    }
}

/// Returns true iff `kind` is a critical control frame that must never be evicted on overflow.
pub fn isCriticalControlKind(kind: RelayFrameKind): bool {
    switch (kind) {
        .CriticalExit | .CriticalInputClosed | .CriticalApproval | .CriticalClose => return true,
        else => return false,
    }
}

pub struct DecodedRelayFrame {
    pub kind: RelayFrameKind = RelayFrameKind.Control,
    pub seq: u64 = 0,
    pub payload: []const u8 = &.{},
    pub frame_len: usize = 0,
}

/// Encodes a relay wire frame with 13-byte header:
/// `[u32 BE payload_len][u8 kind][u64 BE seq][payload]`.
pub fn encodeRelayFrame(
    alloc: std.mem.Allocator,
    kind: RelayFrameKind,
    seq: u64,
    payload: []const u8,
): OwnedBytes ! RelayError {
    if (payload.len > RELAY_MAX_FRAME_PAYLOAD_BYTES) {
        return RelayError.FrameTooLarge;
    }
    let out = OwnedBytes.init(alloc);
    out.reserve(RELAY_FRAME_HEADER_LEN + payload.len) catch return RelayError.OutOfMemory;

    let hdr: [13]u8 = [0; 13];
    * = writeU32BE(hdr[0..], 0, payload.len as u32);
    hdr[4] = kind.tag();
    * = writeU64BE(hdr[0..], 5, seq);

    out.appendSlice(hdr[0..13]) catch return RelayError.OutOfMemory;
    if (payload.len > 0) {
        out.appendSlice(payload) catch return RelayError.OutOfMemory;
    }
    return out;
}

/// Decodes a single relay wire frame from `raw`, returning a zero-copy payload view.
pub fn decodeRelayFrame(raw: []const u8): DecodedRelayFrame ! RelayError {
    if (raw.len < RELAY_FRAME_HEADER_LEN) {
        return RelayError.FrameTooShort;
    }
    const payload_len_u32 = readU32BE(raw, 0) ?? return RelayError.FrameTooShort;
    const payload_len: usize = payload_len_u32 as usize;
    if (payload_len > RELAY_MAX_FRAME_PAYLOAD_BYTES) {
        return RelayError.FrameTooLarge;
    }
    const kind = RelayFrameKind.parseTag(raw[4]) ?? return RelayError.InvalidFrameKind;
    const seq = readU64BE(raw, 5) ?? return RelayError.FrameTooShort;

    if (raw.len - RELAY_FRAME_HEADER_LEN < payload_len) {
        return RelayError.TruncatedPayload;
    }
    const total_len = RELAY_FRAME_HEADER_LEN + payload_len;
    return DecodedRelayFrame{
        kind: kind,
        seq: seq,
        payload: raw[RELAY_FRAME_HEADER_LEN..total_len],
        frame_len: total_len,
    };
}

// ============================================================================
// 4. Disconnect Ring Buffer (Critical-Frame-Preserving RAII)
// ============================================================================

pub struct BufferedRelayFrame {
    pub kind: RelayFrameKind = RelayFrameKind.Data,
    pub seq: u64 = 0,
    pub payload: OwnedBytes,
    pub wire_bytes: usize = 0,
    pub active: bool = true,

    pub fn payloadSlice(): []const u8 {
        return _.payload.asSlice();
    }

    pub fn isCritical(): bool {
        return isCriticalControlKind(_.kind);
    }

    pub fn deinit(*_) {
        if (_.active) {
            _.payload.deinit();
            _.active = false;
        }
    }
}

/// Owning RAII batch of wire-encoded replay frames returned by `DisconnectRingBuffer.replaySince`.
pub struct RelayReplayBatch {
    pub frames: ManagedVec<OwnedBytes>,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): RelayReplayBatch {
        return RelayReplayBatch{
            frames: ManagedVec<OwnedBytes>.init(alloc),
            active: true,
        };
    }

    pub fn length(): usize {
        return _.frames.length();
    }

    pub fn isEmpty(): bool {
        return _.frames.isEmpty();
    }

    pub fn frameAt(idx: usize): ([]const u8)? {
        if (idx >= _.frames.length()) return null;
        return _.frames.asSlice()[idx].asSlice();
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.frames.length()) : (i += 1) {
                if (item := _.frames.atMut(i)) item.deinit();
            }
            _.frames.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

pub struct DisconnectRingBuffer {
    alloc: std.mem.Allocator,
    frames: ManagedVec<BufferedRelayFrame>,
    pub max_bytes: usize = RELAY_DEFAULT_RING_CAPACITY,
    pub buffered_bytes: usize = 0,
    pub evicted_frames: u64 = 0,
    pub dropped_bytes: u64 = 0,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, max_bytes: usize): DisconnectRingBuffer {
        const cap = if (max_bytes == 0)
            RELAY_DEFAULT_RING_CAPACITY
        else if (max_bytes > RELAY_MAX_RING_CAPACITY)
            RELAY_MAX_RING_CAPACITY
        else
            max_bytes;
        return DisconnectRingBuffer{
            alloc: alloc,
            frames: ManagedVec<BufferedRelayFrame>.init(alloc),
            max_bytes: cap,
            buffered_bytes: 0,
            evicted_frames: 0,
            dropped_bytes: 0,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.frames.length()) : (i += 1) {
                if (f := _.frames.atMut(i)) f.deinit();
            }
            _.frames.deinit();
            _.buffered_bytes = 0;
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn bufferedBytes(): usize {
        return _.buffered_bytes;
    }

    pub fn frameCount(): usize {
        return _.frames.length();
    }

    pub fn criticalFrameCount(): usize {
        let count: usize = 0;
        const slice = _.frames.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (isCriticalControlKind(slice[i].kind)) {
                count += 1;
            }
        }
        return count;
    }

    pub fn framesSlice(): []const BufferedRelayFrame {
        return _.frames.asSlice();
    }

    fn findOldestEvictableIndex(): usize? {
        const slice = _.frames.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (!isCriticalControlKind(slice[i].kind)) {
                return i;
            }
        }
        return null;
    }

    /// Enqueues a frame while enforcing `max_bytes`. When full, evicts oldest non-critical frames
    /// first and NEVER evicts critical control frames.
    pub fn enqueue(
        *_,
        kind: RelayFrameKind,
        seq: u64,
        payload: []const u8,
    ): void ! RelayError {
        if (payload.len > RELAY_MAX_FRAME_PAYLOAD_BYTES) {
            return RelayError.FrameTooLarge;
        }
        const frame_bytes = RELAY_FRAME_HEADER_LEN + payload.len;
        if (frame_bytes > _.max_bytes) {
            return if (isCriticalControlKind(kind))
                RelayError.CriticalBufferFull
            else
                RelayError.BufferCapacityExceeded;
        }

        while (_.buffered_bytes + frame_bytes > _.max_bytes) {
            const evict_idx = _.findOldestEvictableIndex() ?? {
                return RelayError.CriticalBufferFull;
            };
            if (victim := _.frames.atMut(evict_idx)) {
                const v_bytes = victim.wire_bytes;
                victim.deinit();
                _.buffered_bytes -= v_bytes;
                _.evicted_frames += 1;
                _.dropped_bytes += v_bytes as u64;
            }
            * = _.frames.orderedRemove(evict_idx);
        }

        _.frames.reserve(1) catch return RelayError.OutOfMemory;
        let copy = OwnedBytes.fromSlice(_.alloc, payload) catch return RelayError.OutOfMemory;
        let entry = BufferedRelayFrame{
            kind: kind,
            seq: seq,
            payload: move copy,
            wire_bytes: frame_bytes,
            active: true,
        };
        _.frames.appendAssumeCapacity(move entry);
        _.buffered_bytes += frame_bytes;
    }

    /// Prunes all buffered frames with `seq <= ack_seq` and returns the number of pruned frames.
    pub fn ackUpTo(*_, ack_seq: u64): usize {
        let pruned: usize = 0;
        let i: usize = 0;
        while (i < _.frames.length()) {
            const should_prune = _.frames.asSlice()[i].seq <= ack_seq;
            if (should_prune) {
                if (victim := _.frames.atMut(i)) {
                    _.buffered_bytes -= victim.wire_bytes;
                    victim.deinit();
                }
                * = _.frames.orderedRemove(i);
                pruned += 1;
            } else {
                i += 1;
            }
        }
        return pruned;
    }

    /// Encodes and returns all buffered frames with `seq > last_acked_seq` in FIFO order.
    pub fn replaySince(
        alloc: std.mem.Allocator,
        last_acked_seq: u64,
    ): RelayReplayBatch ! RelayError {
        let batch = RelayReplayBatch.init(alloc);
        const slice = _.frames.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (slice[i].seq > last_acked_seq) {
                batch.frames.reserve(1) catch return RelayError.OutOfMemory;
                let encoded = encodeRelayFrame(
                    alloc,
                    slice[i].kind,
                    slice[i].seq,
                    slice[i].payload.asSlice(),
                )?;
                batch.frames.appendAssumeCapacity(move encoded);
            }
        }
        return batch;
    }
}

// ============================================================================
// 5. Bidirectional Splice Session State Machine & Admission Budgets
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RelaySpliceState: u8 {
    AwaitingHost = 0,
    AwaitingClient = 1,
    Spliced = 2,
    HostReconnecting = 3,
    ClientReconnecting = 4,
    Draining = 5,
    Closed = 6,
}

pub struct RelayAdmissionBudget {
    pub max_frames_per_sec: u64 = RELAY_DEFAULT_MAX_FRAMES_PER_SEC,
    pub max_bytes_per_sec: u64 = RELAY_DEFAULT_MAX_BYTES_PER_SEC,
    pub window_start_ms: i64 = 0,
    pub window_frames: u64 = 0,
    pub window_bytes: u64 = 0,

    pub static fn init(max_frames_per_sec: u64, max_bytes_per_sec: u64): RelayAdmissionBudget {
        return RelayAdmissionBudget{
            max_frames_per_sec: if (max_frames_per_sec > 0) max_frames_per_sec else RELAY_DEFAULT_MAX_FRAMES_PER_SEC,
            max_bytes_per_sec: if (max_bytes_per_sec > 0) max_bytes_per_sec else RELAY_DEFAULT_MAX_BYTES_PER_SEC,
            window_start_ms: 0,
            window_frames: 0,
            window_bytes: 0,
        };
    }

    pub fn admit(*_, byte_count: usize, now_ms: i64): bool {
        if (_.window_start_ms == 0 || now_ms < _.window_start_ms || (now_ms - _.window_start_ms) >= 1000) {
            _.window_start_ms = now_ms;
            _.window_frames = 0;
            _.window_bytes = 0;
        }
        const add_bytes = byte_count as u64;
        if (_.window_frames + 1 > _.max_frames_per_sec || _.window_bytes + add_bytes > _.max_bytes_per_sec) {
            return false;
        }
        _.window_frames += 1;
        _.window_bytes += add_bytes;
        return true;
    }
}

pub struct RelayForwardResult {
    pub seq: u64 = 0,
    pub delivered_directly: bool = false,
    pub buffered: bool = false,
    pub frame: OwnedBytes,
    pub active: bool = true,

    pub fn frameSlice(): []const u8 {
        return _.frame.asSlice();
    }

    ~init() {
        if (_.active) {
            _.frame.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

pub struct RelaySpliceSession {
    alloc: std.mem.Allocator,
    pub host_id: OwnedStr,
    pub tenant_id: OwnedStr,
    pub session_id: OwnedStr,
    pub state: RelaySpliceState = RelaySpliceState.AwaitingHost,
    pub host_attached: bool = false,
    pub client_attached: bool = false,
    host_had_attached: bool = false,
    client_had_attached: bool = false,
    pub host_seq: u64 = 0,
    pub client_seq: u64 = 0,
    pub host_ack_seq: u64 = 0,
    pub client_ack_seq: u64 = 0,
    pub host_to_client_buf: DisconnectRingBuffer,
    pub client_to_host_buf: DisconnectRingBuffer,
    pub last_activity_ms: i64 = 0,
    pub admission_budget: RelayAdmissionBudget,
    pub close_code: RelayCloseCode? = null,
    pub active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        host_id: []const u8,
        tenant_id: []const u8,
        session_id: []const u8,
        ring_capacity: usize,
        budget: RelayAdmissionBudget,
        now_ms: i64,
    ): RelaySpliceSession ! RelayError {
        if (host_id.len == 0 || tenant_id.len == 0 || session_id.len == 0) {
            return RelayError.InvalidArgument;
        }
        if (hasControlBytes(host_id) || hasControlBytes(tenant_id) || hasControlBytes(session_id)) {
            return RelayError.InvalidArgument;
        }

        let owned_host = OwnedStr.fromSlice(alloc, host_id) catch return RelayError.OutOfMemory;
        let owned_tenant = OwnedStr.fromSlice(alloc, tenant_id) catch {
            owned_host.deinit();
            return RelayError.OutOfMemory;
        };
        let owned_session = OwnedStr.fromSlice(alloc, session_id) catch {
            owned_tenant.deinit();
            owned_host.deinit();
            return RelayError.OutOfMemory;
        };

        return RelaySpliceSession{
            alloc: alloc,
            host_id: move owned_host,
            tenant_id: move owned_tenant,
            session_id: move owned_session,
            state: RelaySpliceState.AwaitingHost,
            host_attached: false,
            client_attached: false,
            host_had_attached: false,
            client_had_attached: false,
            host_seq: 0,
            client_seq: 0,
            host_ack_seq: 0,
            client_ack_seq: 0,
            host_to_client_buf: DisconnectRingBuffer.init(alloc, ring_capacity),
            client_to_host_buf: DisconnectRingBuffer.init(alloc, ring_capacity),
            last_activity_ms: now_ms,
            admission_budget: budget,
            close_code: null,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.client_to_host_buf.deinit();
            _.host_to_client_buf.deinit();
            _.session_id.deinit();
            _.tenant_id.deinit();
            _.host_id.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn hostIdSlice(): []const u8 {
        return _.host_id.asSlice();
    }

    pub fn tenantIdSlice(): []const u8 {
        return _.tenant_id.asSlice();
    }

    pub fn sessionIdSlice(): []const u8 {
        return _.session_id.asSlice();
    }

    pub fn attachHost(*_, now_ms: i64): RelaySpliceState ! RelayError {
        if (_.state == .Closed) return RelayError.SessionClosed;
        _.host_attached = true;
        _.host_had_attached = true;
        _.last_activity_ms = now_ms;
        if (_.state != .Draining) {
            if (_.client_attached) {
                _.state = .Spliced;
            } else if (_.client_had_attached) {
                _.state = .ClientReconnecting;
            } else {
                _.state = .AwaitingClient;
            }
        }
        return _.state;
    }

    pub fn attachClient(*_, now_ms: i64): RelaySpliceState ! RelayError {
        if (_.state == .Closed) return RelayError.SessionClosed;
        _.client_attached = true;
        _.client_had_attached = true;
        _.last_activity_ms = now_ms;
        if (_.state != .Draining) {
            if (_.host_attached) {
                _.state = .Spliced;
            } else if (_.host_had_attached) {
                _.state = .HostReconnecting;
            } else {
                _.state = .AwaitingHost;
            }
        }
        return _.state;
    }

    pub fn detachHost(*_, now_ms: i64): RelaySpliceState ! RelayError {
        if (_.state == .Closed) return RelayError.SessionClosed;
        _.host_attached = false;
        _.last_activity_ms = now_ms;
        if (_.state != .Draining) {
            _.state = if (_.host_had_attached) .HostReconnecting else .AwaitingHost;
        }
        return _.state;
    }

    pub fn detachClient(*_, now_ms: i64): RelaySpliceState ! RelayError {
        if (_.state == .Closed) return RelayError.SessionClosed;
        _.client_attached = false;
        _.last_activity_ms = now_ms;
        if (_.state != .Draining) {
            _.state = if (_.client_had_attached) .ClientReconnecting else .AwaitingClient;
        }
        return _.state;
    }

    pub fn beginDrain(*_, now_ms: i64): void ! RelayError {
        if (_.state == .Closed) return RelayError.SessionClosed;
        _.state = .Draining;
        _.last_activity_ms = now_ms;
    }

    /// Forwards a host-originated frame to the client.
    /// Delivers directly as a wire-encoded frame when spliced; buffers in `host_to_client_buf`
    /// when the client is disconnected.
    pub fn forwardHostToClient(
        *_,
        kind: RelayFrameKind,
        payload: []const u8,
        now_ms: i64,
    ): RelayForwardResult ! RelayError {
        if (_.state == .Closed) return RelayError.SessionClosed;
        if (!_.host_attached) return RelayError.PeerDisconnected;
        if (payload.len > RELAY_MAX_FRAME_PAYLOAD_BYTES) return RelayError.FrameTooLarge;

        const wire_size = RELAY_FRAME_HEADER_LEN + payload.len;
        if (!_.admission_budget.admit(wire_size, now_ms)) {
            return RelayError.RateLimitExceeded;
        }

        const next_seq = _.host_seq + 1;
        if (_.state == .Spliced && _.client_attached) {
            let encoded = encodeRelayFrame(_.alloc, kind, next_seq, payload)?;
            _.host_seq = next_seq;
            _.last_activity_ms = now_ms;
            return RelayForwardResult{
                seq: next_seq,
                delivered_directly: true,
                buffered: false,
                frame: move encoded,
                active: true,
            };
        }

        _.host_to_client_buf.enqueue(kind, next_seq, payload)?;
        _.host_seq = next_seq;
        _.last_activity_ms = now_ms;
        return RelayForwardResult{
            seq: next_seq,
            delivered_directly: false,
            buffered: true,
            frame: OwnedBytes.init(_.alloc),
            active: true,
        };
    }

    /// Forwards a client-originated frame to the host.
    /// Delivers directly as a wire-encoded frame when spliced; buffers in `client_to_host_buf`
    /// when the host is disconnected.
    pub fn forwardClientToHost(
        *_,
        kind: RelayFrameKind,
        payload: []const u8,
        now_ms: i64,
    ): RelayForwardResult ! RelayError {
        if (_.state == .Closed) return RelayError.SessionClosed;
        if (!_.client_attached) return RelayError.PeerDisconnected;
        if (payload.len > RELAY_MAX_FRAME_PAYLOAD_BYTES) return RelayError.FrameTooLarge;

        const wire_size = RELAY_FRAME_HEADER_LEN + payload.len;
        if (!_.admission_budget.admit(wire_size, now_ms)) {
            return RelayError.RateLimitExceeded;
        }

        const next_seq = _.client_seq + 1;
        if (_.state == .Spliced && _.host_attached) {
            let encoded = encodeRelayFrame(_.alloc, kind, next_seq, payload)?;
            _.client_seq = next_seq;
            _.last_activity_ms = now_ms;
            return RelayForwardResult{
                seq: next_seq,
                delivered_directly: true,
                buffered: false,
                frame: move encoded,
                active: true,
            };
        }

        _.client_to_host_buf.enqueue(kind, next_seq, payload)?;
        _.client_seq = next_seq;
        _.last_activity_ms = now_ms;
        return RelayForwardResult{
            seq: next_seq,
            delivered_directly: false,
            buffered: true,
            frame: OwnedBytes.init(_.alloc),
            active: true,
        };
    }

    /// Records a client ACK and prunes acknowledged frames from `host_to_client_buf`.
    pub fn ackFromClient(*_, seq: u64): usize {
        if (seq > _.client_ack_seq) {
            _.client_ack_seq = seq;
        }
        return _.host_to_client_buf.ackUpTo(_.client_ack_seq);
    }

    /// Records a host ACK and prunes acknowledged frames from `client_to_host_buf`.
    pub fn ackFromHost(*_, seq: u64): usize {
        if (seq > _.host_ack_seq) {
            _.host_ack_seq = seq;
        }
        return _.client_to_host_buf.ackUpTo(_.host_ack_seq);
    }

    /// Replays all unacknowledged host-to-client frames for a reconnecting client.
    pub fn replayForClient(alloc: std.mem.Allocator): RelayReplayBatch ! RelayError {
        return _.host_to_client_buf.replaySince(alloc, _.client_ack_seq);
    }

    /// Replays all unacknowledged client-to-host frames for a reconnecting host.
    pub fn replayForHost(alloc: std.mem.Allocator): RelayReplayBatch ! RelayError {
        return _.client_to_host_buf.replaySince(alloc, _.host_ack_seq);
    }

    /// Returns true when the session is detached (not actively spliced or closed),
    /// has zero pending buffered frames in both directions, and has been idle for >= `idle_ms`.
    pub fn canHibernate(now_ms: i64, idle_ms: i64): bool {
        if (_.state == .Closed || _.state == .Spliced) return false;
        if (_.host_attached && _.client_attached) return false;
        if (_.host_to_client_buf.frameCount() != 0 || _.client_to_host_buf.frameCount() != 0) {
            return false;
        }
        if (now_ms < _.last_activity_ms) return false;
        return (now_ms - _.last_activity_ms) >= idle_ms;
    }

    pub fn close(*_, code: RelayCloseCode) {
        _.state = .Closed;
        _.close_code = code;
        _.host_attached = false;
        _.client_attached = false;
    }
}
