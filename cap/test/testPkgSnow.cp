const std = @import("std");
import {
    Builder,
    DefaultResolver,
    FallbackResolver,
    HandshakePattern,
    HashChoice,
    NoiseParams,
    NoiseSession,
    PatternInfo,
    RingResolver,
    SnowErrorKind,
    StateProblem,
    TAGLEN,
    validatePatternName,
} from "snow";

fn assert(cond: bool, msg: []const u8): !void {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        return error.AssertionFailed;
    }
}

fn testPatternParsing(): !void {
    const p1 = NoiseParams.parse("Noise_XX_25519_ChaChaPoly_BLAKE2s");
    try assert(p1.ok, "parse XX ChaChaPoly BLAKE2s");
    try assert(p1.value.handshake.pattern == HandshakePattern.XX, "XX pattern");
    try assert(!p1.value.handshake.isOneWay(), "XX is interactive");

    const p2 = NoiseParams.parse("Noise_IKpsk2_25519_AESGCM_SHA256");
    try assert(p2.ok, "parse IKpsk2 AESGCM SHA256");
    try assert(p2.value.handshake.hasPsk(), "IKpsk2 has PSK");

    const p3 = NoiseParams.parse("Noise_N_25519_ChaChaPoly_SHA512");
    try assert(p3.ok, "parse N ChaChaPoly SHA512");
    try assert(p3.value.handshake.isOneWay(), "N is one-way");

    const bad = NoiseParams.parse("Noise_ZZ_25519_ChaChaPoly_SHA256");
    try assert(!bad.ok && bad.err.kind == SnowErrorKind.Pattern, "invalid pattern rejected");

    try assert(validatePatternName("Noise_XXfallback_25519_ChaChaPoly_BLAKE2b").isOk(), "XXfallback valid");
    try assert(validatePatternName("Noise_Nfallback_25519_ChaChaPoly_SHA256").isErr(), "Nfallback invalid");
}

fn testXxHandshakeAndTransport(): !void {
    const params = NoiseParams.parse("Noise_XX_25519_ChaChaPoly_BLAKE2s").value;
    let b_init = Builder.withResolver(params, DefaultResolver.deterministic(101));
    let b_resp = Builder.withResolver(params, DefaultResolver.deterministic(202));

    const kp_i = b_init.generateKeypair();
    const kp_r = b_resp.generateKeypair();
    try assert(kp_i.ok && kp_r.ok, "keypair generation");
    try assert(!Builder.keypairEql(kp_i.value, kp_r.value), "distinct keypairs");

    try assert(b_init.localPrivateKey(kp_i.value.privateSlice()).isOk(), "init local key");
    try assert(b_init.prologue("cap-snow-test").isOk(), "init prologue");
    try assert(b_resp.localPrivateKey(kp_r.value.privateSlice()).isOk(), "resp local key");
    try assert(b_resp.prologue("cap-snow-test").isOk(), "resp prologue");

    let hs_i = b_init.buildInitiator().value;
    let hs_r = b_resp.buildResponder().value;

    let buf: [256]u8 = [0; 256];
    let out: [256]u8 = [0; 256];

    // -> e
    const w1 = hs_i.writeMessage("hello-1", &buf);
    try assert(w1.isOk(), "XX msg1 write");
    const r1 = hs_r.readMessage(buf[0..w1.value], &out);
    try assert(r1.isOk(), "XX msg1 read");
    try assert(std.mem.eql(u8, out[0..r1.value], "hello-1"), "XX msg1 payload");

    // <- e, ee, s, es
    const w2 = hs_r.writeMessage("hello-2", &buf);
    try assert(w2.isOk(), "XX msg2 write");
    const r2 = hs_i.readMessage(buf[0..w2.value], &out);
    try assert(r2.isOk(), "XX msg2 read");
    try assert(std.mem.eql(u8, out[0..r2.value], "hello-2"), "XX msg2 payload");

    // -> s, se
    const w3 = hs_i.writeMessage("hello-3", &buf);
    try assert(w3.isOk(), "XX msg3 write");
    const r3 = hs_r.readMessage(buf[0..w3.value], &out);
    try assert(r3.isOk(), "XX msg3 read");
    try assert(std.mem.eql(u8, out[0..r3.value], "hello-3"), "XX msg3 payload");

    try assert(hs_i.isHandshakeFinished() && hs_r.isHandshakeFinished(), "XX handshake finished");
    try assert(std.mem.eql(u8, hs_i.getHandshakeHash(), hs_r.getHandshakeHash()), "handshake hashes match");

    const rs_i = hs_i.getRemoteStatic() orelse return error.MissingRemoteStatic;
    const rs_r = hs_r.getRemoteStatic() orelse return error.MissingRemoteStatic;
    try assert(std.mem.eql(u8, rs_i, kp_r.value.publicSlice()), "initiator sees responder static");
    try assert(std.mem.eql(u8, rs_r, kp_i.value.publicSlice()), "responder sees initiator static");

    let tr_i = hs_i.intoTransportMode().value;
    let tr_r = hs_r.intoTransportMode().value;

    // Bidirectional transport with AAD
    const tw1 = tr_i.writeMessageWithAdditionalData("hdr-1", "secret payload", &buf);
    try assert(tw1.isOk() && tw1.value == "secret payload".len + TAGLEN, "transport write i->r");
    const tr1 = tr_r.readMessageWithAdditionalData("hdr-1", buf[0..tw1.value], &out);
    try assert(tr1.isOk() && std.mem.eql(u8, out[0..tr1.value], "secret payload"), "transport read i->r");

    // Wrong AAD must fail decryption
    const tw2 = tr_r.writeMessageWithAdditionalData("hdr-2", "reply", &buf);
    try assert(tw2.isOk(), "transport write r->i");
    const bad_aad = tr_i.readMessageWithAdditionalData("wrong", buf[0..tw2.value], &out);
    try assert(bad_aad.isErr() && bad_aad.err.kind == SnowErrorKind.Decrypt, "wrong AAD rejected");
    const ok_aad = tr_i.readMessageWithAdditionalData("hdr-2", buf[0..tw2.value], &out);
    try assert(ok_aad.isOk() && std.mem.eql(u8, out[0..ok_aad.value], "reply"), "correct AAD succeeds");

    // Rekey both sides in sync
    tr_i.rekeyOutgoing();
    tr_r.rekeyIncoming();
    const tw3 = tr_i.writeMessage("post-rekey", &buf);
    try assert(tw3.isOk(), "post-rekey write");
    const tr3 = tr_r.readMessage(buf[0..tw3.value], &out);
    try assert(tr3.isOk() && std.mem.eql(u8, out[0..tr3.value], "post-rekey"), "post-rekey read");
}

fn testIkStatelessAndPskAndOneWay(): !void {
    // 1. IK with AESGCM + SHA256 + StatelessTransportState
    const ik_params = NoiseParams.parse("Noise_IK_25519_AESGCM_SHA256").value;
    let bi = Builder.withResolver(ik_params, DefaultResolver.deterministic(303));
    let br = Builder.withResolver(ik_params, DefaultResolver.deterministic(404));
    const kpi = bi.generateKeypair().value;
    const kpr = br.generateKeypair().value;

    try assert(bi.localPrivateKey(kpi.privateSlice()).isOk(), "IK init s");
    try assert(bi.remotePublicKey(kpr.publicSlice()).isOk(), "IK init rs");
    try assert(br.localPrivateKey(kpr.privateSlice()).isOk(), "IK resp s");

    let hi = bi.buildInitiator().value;
    let hr = br.buildResponder().value;

    let buf: [256]u8 = [0; 256];
    let out: [256]u8 = [0; 256];

    const m1 = hi.writeMessage("ik-1", &buf);
    try assert(m1.isOk(), "IK m1 write");
    const d1 = hr.readMessage(buf[0..m1.value], &out);
    try assert(d1.isOk() && std.mem.eql(u8, out[0..d1.value], "ik-1"), "IK m1 read");

    const m2 = hr.writeMessage("ik-2", &buf);
    try assert(m2.isOk(), "IK m2 write");
    const d2 = hi.readMessage(buf[0..m2.value], &out);
    try assert(d2.isOk() && std.mem.eql(u8, out[0..d2.value], "ik-2"), "IK m2 read");

    const st_i = hi.intoStatelessTransportMode().value;
    const st_r = hr.intoStatelessTransportMode().value;

    // Out-of-order nonces (nonce 42 then nonce 7)
    const sw42 = st_i.writeMessage(42, "packet-42", &buf);
    try assert(sw42.isOk(), "stateless write 42");
    const sr42 = st_r.readMessage(42, buf[0..sw42.value], &out);
    try assert(sr42.isOk() && std.mem.eql(u8, out[0..sr42.value], "packet-42"), "stateless read 42");

    const sw7 = st_r.writeMessage(7, "packet-7", &buf);
    try assert(sw7.isOk(), "stateless write 7");
    const sr7 = st_i.readMessage(7, buf[0..sw7.value], &out);
    try assert(sr7.isOk() && std.mem.eql(u8, out[0..sr7.value], "packet-7"), "stateless read 7");

    // 2. NNpsk0 with PSK
    const psk_params = NoiseParams.parse("Noise_NNpsk0_25519_ChaChaPoly_SHA256").value;
    const psk_bytes: [32]u8 = [0x5a; 32];
    let pi = Builder.withResolver(psk_params, DefaultResolver.deterministic(505));
    let pr = Builder.withResolver(psk_params, DefaultResolver.deterministic(606));
    try assert(pi.psk(0, &psk_bytes).isOk(), "psk0 init");
    try assert(pr.psk(0, &psk_bytes).isOk(), "psk0 resp");

    let psi = NoiseSession.fromHandshake(pi.buildInitiator().value);
    let psr = NoiseSession.fromHandshake(pr.buildResponder().value);
    const pw1 = psi.writeMessage("psk-m1", &buf);
    try assert(pw1.isOk(), "NNpsk0 write 1");
    const pd1 = psr.readMessage(buf[0..pw1.value], &out);
    try assert(pd1.isOk() && std.mem.eql(u8, out[0..pd1.value], "psk-m1"), "NNpsk0 read 1");
    const pw2 = psr.writeMessage("psk-m2", &buf);
    try assert(pw2.isOk(), "NNpsk0 write 2");
    const pd2 = psi.readMessage(buf[0..pw2.value], &out);
    try assert(pd2.isOk() && std.mem.eql(u8, out[0..pd2.value], "psk-m2"), "NNpsk0 read 2");
    try assert(psi.intoTransportMode().isOk() && psr.intoTransportMode().isOk(), "session -> transport");

    // 3. One-way N pattern
    const n_params = NoiseParams.parse("Noise_N_25519_ChaChaPoly_BLAKE2b").value;
    let ni = Builder.withResolver(n_params, DefaultResolver.deterministic(707));
    let nr = Builder.withResolver(n_params, DefaultResolver.deterministic(808));
    const nkpr = nr.generateKeypair().value;
    try assert(ni.remotePublicKey(nkpr.publicSlice()).isOk(), "N init rs");
    try assert(nr.localPrivateKey(nkpr.privateSlice()).isOk(), "N resp s");
    let nhi = ni.buildInitiator().value;
    let nhr = nr.buildResponder().value;
    const nw = nhi.writeMessage("one-way", &buf);
    try assert(nw.isOk(), "N write");
    const nd = nhr.readMessage(buf[0..nw.value], &out);
    try assert(nd.isOk() && std.mem.eql(u8, out[0..nd.value], "one-way"), "N read");
    let ntr = nhr.intoTransportMode().value;
    const oneway_err = ntr.writeMessage("illegal", &buf);
    try assert(oneway_err.isErr() && oneway_err.err.state == StateProblem.OneWay, "one-way responder write blocked");

    // 4. Resolvers & PatternInfo
    const ring = RingResolver.default();
    try assert(ring.supportsHash(HashChoice.SHA256) && !ring.supportsHash(HashChoice.Blake2s), "ring hash support");
    const fb = FallbackResolver.default();
    try assert(fb.resolveHash(HashChoice.Blake2s).hashLen() == 32, "fallback resolves BLAKE2s");
    const info = PatternInfo.of(HandshakePattern.XX);
    try assert(info.message_count == 3 && info.initiator_needs_static && !info.initiator_needs_remote_static, "PatternInfo XX");
}

pub fn main(): !void {
    try testPatternParsing();
    try testXxHandshakeAndTransport();
    try testIkStatelessAndPskAndOneWay();
    std.debug.print("PASS testPkgSnow\n", .{});
}
