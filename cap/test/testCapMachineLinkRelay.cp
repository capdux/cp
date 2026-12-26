// Regression tests for @cap/machine-link v0.2.0 Orca Relay X25519 pairing,
// bidirectional splice + disconnect ring buffer, fail-closed caller admission,
// pty-bridge-v1 live daemon handover, and atomic endpoint ownership (0B leaks).

const std = @import("std");
import { test, expect, expectError } from "cap:test";
import { X25519KeyPair } from "cap:crypto";
import {
    // Relay (relay.cp)
    RelayError,
    RelayCloseCode,
    RelayFrameKind,
    RelaySpliceState,
    RelayAdmissionBudget,
    X25519RelayPairing,
    DisconnectRingBuffer,
    RelaySpliceSession,
    encodeRelayFrame,
    decodeRelayFrame,
    isCriticalControlKind,
    // Callers (callers.cp)
    CallerRole,
    RpcPermissionScope,
    AdmissionResult,
    CallerPolicyRegistry,
    // PTY Handover (ptyHandover.cp)
    PtyHandoverError,
    HandoverState,
    EndpointProbeResult,
    EndpointOwnershipDecision,
    PtyHandoverController,
    KIND_CMD_WRITE,
    KIND_EVT_DATA,
    encodePtyFrame,
    decodePtyFrame,
    encodePtyWrite,
    decodePtyWrite,
    encodePtyFencedWrite,
    decodePtyFencedWrite,
    encodePtyEvtData,
    decodePtyEvtData,
    evaluateEndpointTakeover,
    formatScratchEndpointName,
    isValidScratchEndpointName,
} from "../../packages/@cap/machine-link/src/index.cp";

test("machine-link relay: X25519 host proof pairing, tamper & expiry rejection", () => {
    const relay_kp = X25519KeyPair.generate();
    const host_kp = X25519KeyPair.generate();
    const wrong_kp = X25519KeyPair.generate();
    const nonce: [32]u8 = [0x42; 32];
    const now_ms: i64 = 1_700_000_000_000;

    const challenge = X25519RelayPairing.issueChallengeWithKeyPair(
        relay_kp,
        "office-mac-01",
        nonce[0..],
        now_ms,
        30_000,
    )?;
    const proof = X25519RelayPairing.answerChallenge(host_kp, challenge)?;
    const session = X25519RelayPairing.verifyProof(
        relay_kp.secret_key[0..],
        host_kp.public_key[0..],
        challenge,
        proof,
        now_ms + 1_000,
    )?;
    expect(session.isValid(now_ms + 1_000)).toBe(true);
    expect(session.hostIdSlice()).toEqual("office-mac-01");
    expect(std.mem.eql(u8, session.key[0..], proof.session_key[0..])).toBe(true);

    // Wrong host public key fails auth
    expectError(
        X25519RelayPairing.verifyProof(
            relay_kp.secret_key[0..],
            wrong_kp.public_key[0..],
            challenge,
            proof,
            now_ms + 1_000,
        ),
        RelayError.InvalidPublicKey,
    );

    // Expired challenge fails
    expectError(
        X25519RelayPairing.verifyProof(
            relay_kp.secret_key[0..],
            host_kp.public_key[0..],
            challenge,
            proof,
            now_ms + 60_000,
        ),
        RelayError.ChallengeExpired,
    );
});

test("machine-link relay: binary wire codec, disconnect ring eviction & splice hibernation", () => {
    const alloc = std.testing.allocator;

    // 13-byte frame round-trip
    const encoded = encodeRelayFrame(alloc, RelayFrameKind.AgUiEvent, 42, "{\"type\":\"RUN_STARTED\"}")?;
    const decoded = decodeRelayFrame(encoded.asSlice())?;
    expect(decoded.kind == .AgUiEvent).toBe(true);
    expect(decoded.seq).toBe(42);
    expect(decoded.payload).toEqual("{\"type\":\"RUN_STARTED\"}");
    expect(isCriticalControlKind(RelayFrameKind.CriticalExit)).toBe(true);
    expect(isCriticalControlKind(RelayFrameKind.PtyData)).toBe(false);

    // DisconnectRingBuffer: evicts oldest non-critical frames, NEVER evicts critical control frames
    // (each framed entry counts 13B header + payload; 75B holds seq1+seq2+seq3=67B, then seq4 evicts seq1)
    let ring = DisconnectRingBuffer.init(alloc, 75);
    ring.enqueue(RelayFrameKind.PtyData, 1, "aaaaaaaaaa")?;         // 10B non-critical
    ring.enqueue(RelayFrameKind.CriticalApproval, 2, "APPROVE!")?;  // 8B CRITICAL
    ring.enqueue(RelayFrameKind.PtyData, 3, "bbbbbbbbbb")?;         // 10B non-critical
    ring.enqueue(RelayFrameKind.PtyData, 4, "ccccccccccccccc")?;    // 15B -> triggers eviction of seq 1
    expect(ring.criticalFrameCount()).toBe(1);
    expect(ring.evicted_frames >= 1).toBe(true);

    const replay = ring.replaySince(alloc, 0)?;
    expect(replay.length() >= 2).toBe(true);
    // Verify critical seq=2 survived eviction
    let found_critical = false;
    let ri: usize = 0;
    while (ri < replay.length()) : (ri += 1) {
        if (raw := replay.frameAt(ri)) {
            const df = decodeRelayFrame(raw)?;
            if (df.seq == 2 && df.kind == .CriticalApproval) found_critical = true;
        }
    }
    expect(found_critical).toBe(true);

    // Splice session lifecycle: attach -> forward -> detach -> buffer -> replay -> idle hibernate
    const budget = RelayAdmissionBudget.init(1000, 1024 * 1024);
    let sess = RelaySpliceSession.init(alloc, "home-linux", "tenant-1", "sess-99", 4096, budget, 1000)?;
    expect(sess.attachHost(1000)? == .AwaitingClient).toBe(true);
    expect(sess.attachClient(1100)? == .Spliced).toBe(true);

    const direct = sess.forwardHostToClient(RelayFrameKind.PtyData, "hello", 1200)?;
    expect(direct.delivered_directly).toBe(true);

    expect(sess.detachClient(1300)? == .ClientReconnecting).toBe(true);
    const buffered = sess.forwardHostToClient(RelayFrameKind.CriticalExit, "exit:0", 1400)?;
    expect(buffered.delivered_directly).toBe(false);
    expect(buffered.buffered).toBe(true);

    expect(sess.attachClient(1500)? == .Spliced).toBe(true);
    const client_replay = sess.replayForClient(alloc)?;
    expect(client_replay.length()).toBe(1);
    expect(sess.ackFromClient(buffered.seq)).toBe(1);
    expect(sess.detachClient(1600)? == .ClientReconnecting).toBe(true);
    expect(sess.detachHost(1700)? == .HostReconnecting).toBe(true);
    expect(sess.canHibernate(100_000, 60_000)).toBe(true);
    sess.close(RelayCloseCode.Normal);
    expect(sess.state == .Closed).toBe(true);
});

test("machine-link callers: default-deny fail-closed RPC admission matrix", () => {
    const alloc = std.testing.allocator;
    const reg = CallerPolicyRegistry.initDefault(alloc)?;

    // Unknown method -> fail-closed
    expect(reg.admit("evil.undeclared", .Owner, true, true) == .DeniedUnknownMethod).toBe(true);
    // Cross-tenant always denied
    expect(reg.admit("terminal.read", .Owner, false, true) == .DeniedCrossTenant).toBe(true);
    // Phone allowed on approval.respond & terminal.send, refused on account.switch / host.revoke
    expect(reg.admit("approval.respond", .Phone, true, true) == .Allowed).toBe(true);
    expect(reg.admit("terminal.send", .Phone, true, true) == .Allowed).toBe(true);
    expect(reg.admit("account.switch", .Phone, true, true) == .DeniedRoleRefused).toBe(true);
    expect(reg.admit("host.revoke", .Phone, true, true) == .DeniedRoleRefused).toBe(true);
    // Teammate scoped to same workspace on terminal.read, refused on terminal.send, accountWideRefused on account.switch
    expect(reg.admit("terminal.read", .Teammate, true, true) == .Allowed).toBe(true);
    expect(reg.admit("terminal.read", .Teammate, true, false) == .DeniedScopeMismatch).toBe(true);
    expect(reg.admit("terminal.send", .Teammate, true, true) == .DeniedRoleRefused).toBe(true);
    expect(reg.admit("account.switch", .Teammate, true, true) == .DeniedAccountWide).toBe(true);
    // Bot allowed on approval.list/respond, refused on host.pair
    expect(reg.admit("approval.respond", .Bot, true, true) == .Allowed).toBe(true);
    expect(reg.admit("host.pair", .Bot, true, true) == .DeniedRoleRefused).toBe(true);
    // Scope enforcement check
    expect(reg.admitWithScope("terminal.read", .WebWui, .TerminalRead, true, true) == .Allowed).toBe(true);
    expect(reg.admitWithScope("terminal.send", .WebWui, .TerminalRead, true, true) == .DeniedScopeMismatch).toBe(true);
});

test("machine-link ptyHandover: pty-bridge-v1 codec, lossless handover & atomic socket ownership", () => {
    const alloc = std.testing.allocator;

    // pty-bridge-v1 binary framing round-trips
    const raw_f = encodePtyFrame(alloc, KIND_CMD_WRITE, "abc")?;
    const dec_f = decodePtyFrame(raw_f.asSlice())?;
    expect(dec_f.kind).toBe(KIND_CMD_WRITE);
    expect(dec_f.payload).toEqual("abc");

    const raw_w = encodePtyWrite(alloc, 7, "ls -la\n")?;
    const dec_w = decodePtyWrite(raw_w.asSlice())?;
    expect(dec_w.pty_id).toBe(7);
    expect(dec_w.data).toEqual("ls -la\n");

    const raw_fw = encodePtyFencedWrite(alloc, 7, 12345, "echo ok\n")?;
    const dec_fw = decodePtyFencedWrite(raw_fw.asSlice())?;
    expect(dec_fw.pty_id).toBe(7);
    expect(dec_fw.expected_fg_pgid).toBe(12345);
    expect(dec_fw.data).toEqual("echo ok\n");

    const raw_ed = encodePtyEvtData(alloc, 7, 12345, "output")?;
    const dec_ed = decodePtyEvtData(raw_ed.asSlice())?;
    expect(dec_ed.pty_id).toBe(7);
    expect(dec_ed.fg_pgid).toBe(12345);
    expect(dec_ed.data).toEqual("output");

    // Live daemon handover: prepare -> buffer output + critical exit -> claim with bearer auth -> resume
    let ctrl = PtyHandoverController.init(alloc, "daemon-v1", "secret-bearer-token-32bytes!", 16)?;
    ctrl.registerLivePty(7)?;
    ctrl.prepareHandover("daemon-v1")?;
    expect(ctrl.currentState() == .HandoverPrepared).toBe(true);

    // Saturate 16B output buffer + record critical exit (must NEVER be dropped!)
    ctrl.bufferOutput(7, 100, "0123456789")?;
    ctrl.bufferOutput(7, 100, "abcdefghij")?;
    ctrl.bufferExit(7, 0, 0)?;
    ctrl.bufferInputClosed(7)?;
    expect(ctrl.pendingExitCount()).toBe(1);
    expect(ctrl.pendingInputClosedCount()).toBe(1);

    // Wrong bearer token rejected
    expectError(
        ctrl.claimController("daemon-v2", "wrong-token", true, true),
        PtyHandoverError.Unauthorized,
    );

    // Valid claim atomically evicts daemon-v1
    const receipt = ctrl.claimController("daemon-v2", "secret-bearer-token-32bytes!", true, true)?;
    expect(receipt.adopted_pty_count).toBe(1);
    expect(ctrl.activeControllerId()).toEqual("daemon-v2");
    expect(ctrl.evictedControllerId()).toEqual("daemon-v1");

    const summary = ctrl.resumeStream("daemon-v2")?;
    expect(summary.drained_exit_events).toBe(1);
    expect(summary.drained_input_closed_events).toBe(1);
    expect(ctrl.currentState() == .Active).toBe(true);

    // Atomic endpoint ownership invariants (Orca daemon/AGENTS.md)
    expect(evaluateEndpointTakeover(.Missing, false) == .PublishedByLink).toBe(true);
    expect(evaluateEndpointTakeover(.Refused, true) == .ReplaceDeadByAtomicRename).toBe(true);
    expect(evaluateEndpointTakeover(.Connected, true) == .DeclineLiveIncumbent).toBe(true);
    expect(evaluateEndpointTakeover(.Timeout, true) == .DeclineIndeterminate).toBe(true);
    expect(evaluateEndpointTakeover(.PermissionDenied, true) == .DeclineIndeterminate).toBe(true);

    let name_buf: [32]u8 = [0; 32];
    const scratch_len = formatScratchEndpointName("deadbeef01", name_buf[0..])?;
    const scratch = name_buf[0..scratch_len];
    expect(isValidScratchEndpointName(scratch)).toBe(true);
    expect(isValidScratchEndpointName(".bdeadbeef01")).toBe(false);
});
