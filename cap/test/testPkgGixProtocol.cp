// cap/test/testPkgGixProtocol.cp — Comprehensive tests for gix-protocol@0.69.0
import { test, expect } from "cap:test";
import { ObjectId, Kind as HashKind } from "gix-hash";
import { UpdateKind } from "gix-shallow";
import {
    SliceReader,
    ByteBufferWriter,
    StreamingPeekableIter,
    textToBuf,
    flushToBuf,
    delimToBuf,
} from "gix-packetline";
import {
    Protocol,
    Service,
    Capabilities,
    ConnectMode,
    GitConnection,
    ExtendedPacketReader,
    V1_STOP_DELIMITERS,
} from "gix-transport";
import {
    ProtocolErrorKind,
    Command,
    Feature,
    agent,
    ProgressId,
    RemoteProgress,
    ProgressSink,
    RefKind,
    Ref,
    symrefsFromCapabilities,
    parseV1RefLine,
    parseV2RefLine,
    fromV1Refs,
    fromV2Refs,
    performHandshake,
    RefPrefixes,
    LsRefsCommand,
    Arguments,
    AcknowledgementKind,
    Acknowledgement,
    shallowUpdateFromLine,
    WantedRef,
    Response,
    ShallowKind,
    Shallow,
    Tags,
    Source,
    SpecIndex,
    Mapping,
    extractObjectHash,
    explicitFetchRefspecsRequireMatch,
    RefMap,
    OneRoundState,
} from "gix-protocol";

const std = @import("std");

test("gix-protocol: Command feature selection, validation, and agent formatting", () => {
    const alloc = std.testing.allocator;

    const a1 = agent(alloc, "oxide-0.69.0").?;
    defer alloc.free(a1);
    expect(std.mem.eql(u8, a1, "git/oxide-0.69.0")).toBe(true);

    const a2 = agent(alloc, "git/custom-1.0").?;
    defer alloc.free(a2);
    expect(std.mem.eql(u8, a2, "git/custom-1.0")).toBe(true);

    // V2 default features + object-format echo
    let caps = Capabilities.fromLines(alloc, "version 2\nagent=git/2.45.0\nls-refs=unborn\nfetch=shallow filter sideband-all\nobject-format=sha256\n");
    expect(caps.ok).toBe(true);
    defer caps.capabilities.deinit(alloc);

    let feats = Command.Fetch.defaultFeatures(alloc, Protocol.V2, caps.capabilities);
    defer feats.deinit(alloc);
    expect(feats.contains("shallow")).toBe(true);
    expect(feats.contains("filter")).toBe(true);
    expect(feats.contains("sideband-all")).toBe(true);
    expect(!feats.contains("ref-in-want")).toBe(true);
    expect(std.mem.eql(u8, feats.valueOf("object-format").?, "sha256")).toBe(true);

    let init_args = Command.Fetch.initialV2Arguments(alloc, feats.items.items);
    defer init_args.deinit(alloc);
    expect(init_args.contains("thin-pack")).toBe(true);
    expect(init_args.contains("ofs-delta")).toBe(true);
    expect(init_args.contains("sideband-all")).toBe(true);

    // Argument prefix validation
    const ok_args: [2][]const u8 = ["thin-pack", "want 0123456789012345678901234567890123456789"];
    const val_ok = Command.Fetch.validateArgumentPrefixes(Protocol.V2, caps.capabilities, &ok_args, feats.items.items);
    expect(val_ok.ok).toBe(true);

    const bad_args: [1][]const u8 = ["unknown-arg"];
    const val_bad = Command.Fetch.validateArgumentPrefixes(Protocol.V2, caps.capabilities, &bad_args, feats.items.items);
    expect(!val_bad.ok && val_bad.err.isValidation()).toBe(true);
});

test("gix-protocol: RemoteProgress parser and ProgressSink translation", () => {
    const alloc = std.testing.allocator;

    const p1 = RemoteProgress.fromBytes("Receiving objects:  42% (21/50)").?;
    expect(std.mem.eql(u8, p1.action, "Receiving objects")).toBe(true);
    expect(p1.percent.? == 42).toBe(true);
    expect(p1.step.? == 21).toBe(true);
    expect(p1.max.? == 50).toBe(true);

    const p2 = RemoteProgress.fromBytes("Resolving deltas: 21/50").?;
    expect(std.mem.eql(u8, p2.action, "Resolving deltas")).toBe(true);
    expect(p2.percent == null).toBe(true);
    expect(p2.step.? == 21).toBe(true);
    expect(p2.max.? == 50).toBe(true);

    const p3 = RemoteProgress.fromBytes("Counting objects: 100, done.").?;
    expect(p3.step.? == 100).toBe(true);
    expect(p3.max == null).toBe(true);

    expect(RemoteProgress.fromBytes("no colon here") == null).toBe(true);
    expect(RemoteProgress.fromBytes(": 10%") == null).toBe(true);
    expect(RemoteProgress.fromBytes("plain action: done") == null).toBe(true);

    expect(std.mem.eql(u8, &ProgressId.RemoteProgress.toBytes(), "FERP")).toBe(true);

    let sink = ProgressSink.init(alloc, "remote");
    defer sink.deinit(alloc);
    sink.translateToProgress(alloc, false, "Counting objects: 50% (10/20)");
    expect(sink.step == 10 && sink.max.? == 20).toBe(true);
    expect(std.mem.eql(u8, sink.name.?, "remote: Counting objects")).toBe(true);
    sink.translateToProgress(alloc, true, "remote abort");
    expect(sink.failed && std.mem.eql(u8, sink.fail_message.?, "remote abort")).toBe(true);
});

test("gix-protocol: V1/V2 ref advertisement parsing, symrefs, and Handshake", () => {
    const alloc = std.testing.allocator;

    // Extract symrefs from V1 capabilities
    let v1_caps_res = Capabilities.fromBytes(
        alloc,
        "\x00unrelated symref=HEAD:refs/heads/main symref=MISSING:(null) agent=git/2.28.0",
    );
    expect(v1_caps_res.ok).toBe(true);
    defer v1_caps_res.capabilities.deinit(alloc);

    let syms = symrefsFromCapabilities(alloc, v1_caps_res.capabilities);
    expect(syms.ok).toBe(true);
    defer syms.deinit(alloc);
    expect(syms.refs.items.len == 2).toBe(true);
    expect(std.mem.eql(u8, syms.refs.items[0].path, "HEAD")).toBe(true);
    expect(std.mem.eql(u8, syms.refs.items[0].target.?, "refs/heads/main")).toBe(true);
    expect(syms.refs.items[1].target == null).toBe(true);

    // V2 ref line parsing: direct, peeled, symbolic, unborn
    const oid1 = "1111111111111111111111111111111111111111";
    const oid2 = "2222222222222222222222222222222222222222";

    let r_direct = parseV2RefLine(alloc, oid1 ++ " refs/heads/main\n");
    expect(r_direct.ok && r_direct.ref_item.kind == RefKind.Direct).toBe(true);
    defer r_direct.deinit(alloc);
    expect(std.mem.eql(u8, r_direct.ref_item.full_ref_name, "refs/heads/main")).toBe(true);

    let r_peeled = parseV2RefLine(alloc, oid1 ++ " refs/tags/v1.0 peeled:" ++ oid2 ++ "\n");
    expect(r_peeled.ok && r_peeled.ref_item.kind == RefKind.Peeled).toBe(true);
    defer r_peeled.deinit(alloc);
    expect(r_peeled.ref_item.tag.?.eqStr(oid1)).toBe(true);
    expect(r_peeled.ref_item.object.?.eqStr(oid2)).toBe(true);

    let r_sym = parseV2RefLine(alloc, oid1 ++ " HEAD symref-target:refs/heads/main\n");
    expect(r_sym.ok && r_sym.ref_item.kind == RefKind.Symbolic).toBe(true);
    defer r_sym.deinit(alloc);
    expect(std.mem.eql(u8, r_sym.ref_item.symbolicTarget().?, "refs/heads/main")).toBe(true);

    let r_unborn = parseV2RefLine(alloc, "unborn HEAD symref-target:refs/heads/main\n");
    expect(r_unborn.ok && r_unborn.ref_item.kind == RefKind.Unborn).toBe(true);
    defer r_unborn.deinit(alloc);
    expect(r_unborn.ref_item.targetId() == null).toBe(true);

    // Full V1 handshake with refs & shallow boundary
    let wire = std.ArrayListUnmanaged(u8).empty;
    defer wire.deinit(alloc);
    let pb: [256]u8 = undefined;
    wire.appendSlice(alloc, textToBuf(oid1 ++ " HEAD\x00multi_ack_detailed side-band-64k symref=HEAD:refs/heads/main", &pb) catch unreachable) catch unreachable;
    wire.appendSlice(alloc, textToBuf(oid1 ++ " refs/heads/main", &pb) catch unreachable) catch unreachable;
    wire.appendSlice(alloc, textToBuf(oid1 ++ " refs/tags/v1", &pb) catch unreachable) catch unreachable;
    wire.appendSlice(alloc, textToBuf(oid2 ++ " refs/tags/v1^{}", &pb) catch unreachable) catch unreachable;
    wire.appendSlice(alloc, textToBuf("shallow " ++ oid2, &pb) catch unreachable) catch unreachable;
    wire.appendSlice(alloc, flushToBuf(&pb) catch unreachable) catch unreachable;

    let out_w = ByteBufferWriter.init(alloc);
    defer out_w.deinit();

    let conn = GitConnection(SliceReader, *ByteBufferWriter).init(
        alloc,
        SliceReader.init(wire.items),
        &out_w,
        Protocol.V1,
        "/repo.git",
        null,
        ConnectMode.Process,
        false,
    ).?;
    defer conn.deinit();

    let hs = performHandshake(SliceReader, *ByteBufferWriter, alloc, &conn, Service.UploadPack, &.{}, &.{});
    expect(hs.ok).toBe(true);
    defer hs.deinit(alloc);
    expect(hs.handshake.server_protocol_version.eql(Protocol.V1)).toBe(true);
    expect(hs.handshake.refs.?.items.len == 3).toBe(true);
    expect(hs.handshake.v1_shallow_updates.?.items.len == 1).toBe(true);
});

test("gix-protocol: LsRefs RefPrefixes DWIM expansion, Fetch Arguments, and V2 Response parsing", () => {
    const alloc = std.testing.allocator;

    // RefPrefixes deduplication & DWIM expansion
    const specs: [4][]const u8 = [
        "HEAD",
        "dwim",
        "refs/tags/prefix*:refs/tags/prefix*",
        "refs/heads/main",
    ];
    let prefixes = RefPrefixes.fromRefspecStrs(alloc, &specs);
    defer prefixes.deinit(alloc);
    expect(prefixes.len() == 9).toBe(true);
    expect(std.mem.eql(u8, prefixes.get(0).?, "HEAD")).toBe(true);
    expect(std.mem.eql(u8, prefixes.get(1).?, "dwim")).toBe(true);
    expect(std.mem.eql(u8, prefixes.get(7).?, "refs/tags/prefix")).toBe(true);
    expect(std.mem.eql(u8, prefixes.get(8).?, "refs/heads/main")).toBe(true);

    // Fetch Arguments (V2)
    let v2_caps = Capabilities.fromLines(alloc, "version 2\nfetch=shallow filter ref-in-want sideband-all\n");
    expect(v2_caps.ok).toBe(true);
    defer v2_caps.capabilities.deinit(alloc);

    let feats = Command.Fetch.defaultFeatures(alloc, Protocol.V2, v2_caps.capabilities);
    defer feats.deinit(alloc);

    let args = Arguments.init(alloc, Protocol.V2, feats.items.items, false);
    defer args.deinit(alloc);
    expect(args.isEmpty()).toBe(true);
    expect(args.canUseFilter() && args.canUseShallow() && args.canUseRefInWant()).toBe(true);
    expect(args.isStateless(false)).toBe(true);

    const oid_a = ObjectId.fromHex("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa").value;
    const oid_b = ObjectId.fromHex("bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb").value;
    expect(args.want(alloc, oid_a)).toBe(true);
    expect(args.have(alloc, oid_b)).toBe(true);
    expect(args.deepen(alloc, 1)).toBe(true);
    expect(args.filter(alloc, "blob:none")).toBe(true);
    expect(!args.isEmpty()).toBe(true);

    // V2 Fetch Response parsing (acknowledgments + shallow-info + wanted-refs + packfile)
    let resp_wire = std.ArrayListUnmanaged(u8).empty;
    defer resp_wire.deinit(alloc);
    let pb: [256]u8 = undefined;
    resp_wire.appendSlice(alloc, textToBuf("acknowledgments", &pb) catch unreachable) catch unreachable;
    resp_wire.appendSlice(alloc, textToBuf("ACK aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa common", &pb) catch unreachable) catch unreachable;
    resp_wire.appendSlice(alloc, textToBuf("ready", &pb) catch unreachable) catch unreachable;
    resp_wire.appendSlice(alloc, delimToBuf(&pb) catch unreachable) catch unreachable;
    resp_wire.appendSlice(alloc, textToBuf("shallow-info", &pb) catch unreachable) catch unreachable;
    resp_wire.appendSlice(alloc, textToBuf("shallow bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", &pb) catch unreachable) catch unreachable;
    resp_wire.appendSlice(alloc, delimToBuf(&pb) catch unreachable) catch unreachable;
    resp_wire.appendSlice(alloc, textToBuf("wanted-refs", &pb) catch unreachable) catch unreachable;
    resp_wire.appendSlice(alloc, textToBuf("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa refs/heads/main", &pb) catch unreachable) catch unreachable;
    resp_wire.appendSlice(alloc, delimToBuf(&pb) catch unreachable) catch unreachable;
    resp_wire.appendSlice(alloc, textToBuf("packfile", &pb) catch unreachable) catch unreachable;

    let iter = try StreamingPeekableIter(SliceReader).init(alloc, SliceReader.init(resp_wire.items), &V1_STOP_DELIMITERS, false);
    defer iter.deinit();
    let reader = ExtendedPacketReader(SliceReader).init(&iter);
    defer reader.deinit();

    let parsed_resp = Response.fromLineReader(SliceReader, alloc, Protocol.V2, &reader, true, true);
    expect(parsed_resp.ok).toBe(true);
    defer parsed_resp.deinit(alloc);
    expect(parsed_resp.response.hasPack()).toBe(true);
    expect(parsed_resp.response.acknowledgements().len == 2).toBe(true);
    expect(parsed_resp.response.acknowledgements()[0].kind == AcknowledgementKind.Common).toBe(true);
    expect(parsed_resp.response.acknowledgements()[1].kind == AcknowledgementKind.Ready).toBe(true);
    expect(parsed_resp.response.shallowUpdates().len == 1).toBe(true);
    expect(parsed_resp.response.shallowUpdates()[0].kind == UpdateKind.Shallow).toBe(true);
    expect(parsed_resp.response.wantedRefs().len == 1).toBe(true);
    expect(std.mem.eql(u8, parsed_resp.response.wantedRefs()[0].path, "refs/heads/main")).toBe(true);

    // RefMap object-hash extraction, Tags, Shallow, and OneRoundState negotiation rounds
    const hash_res = extractObjectHash(v2_caps.capabilities);
    expect(hash_res.ok && hash_res.kind == HashKind.Sha1).toBe(true);

    expect(std.mem.eql(u8, Tags.Included.toRefspecStr().?, "refs/tags/*:refs/tags/*")).toBe(true);
    expect(Tags.None.toRefspecStr() == null).toBe(true);
    const undo_sh = Shallow.undo();
    expect(undo_sh.kind == ShallowKind.DepthAtRemote && undo_sh.depth == 2147483647).toBe(true);

    const exact_spec: [1][]const u8 = ["refs/heads/main"];
    expect(explicitFetchRefspecsRequireMatch(&exact_spec)).toBe(true);
    const glob_spec: [1][]const u8 = ["refs/heads/*:refs/remotes/origin/*"];
    expect(!explicitFetchRefspecsRequireMatch(&glob_spec)).toBe(true);

    let rstate = OneRoundState.init();
    expect(rstate.nextHavesToSend(true) == 16).toBe(true);
    expect(rstate.nextHavesToSend(true) == 32).toBe(true);
    const r1 = rstate.recordRound(32, &parsed_resp.response);
    expect(r1.round.previous_response_had_at_least_one_in_common).toBe(true);
    expect(r1.is_done).toBe(true);
});
