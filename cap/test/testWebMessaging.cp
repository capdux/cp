// ============================================================================
// cap/test/testWebMessaging.cp — Comprehensive Unit Tests for cap:web/messaging
// Covers:
//   1. StorageKey (moli-storage-key parity): Origin, SchemefulSite, Nonce,
//      AncestorChainBit, partitioning, serialization round-trip & rejection
//   2. BroadcastChannelRegistry (moli-broadcast-channel parity): routing by
//      (StorageKey, channelName), self-exclusion, partition & opaque isolation,
//      wake callback cleanup, close semantics
//   3. MessagePortRegistry & Wake Primitives (moli-message-port parity):
//      entangled pair, worker task attachment/queue gating, start()/poll(),
//      transfer detach/attach, close() peer wake & queue cancellation,
//      discardMessagePortChannel, disconnected port ConnectionError, WakeSignal
// ============================================================================

import std from "std";
import { test, expect_eq } from "cap:test";
import {
    STORAGE_KEY_SERIALIZATION_PREFIX,
    StorageKeyError,
    OpaqueOriginNonce,
    StoragePartitionRelation,
    AncestorChainBit,
    OriginKind,
    WebOrigin,
    SchemefulSite,
    TopLevelSite,
    StorageKey,
    originAsciiSerialization,
    urlNeedsOpaqueNonce,
    siteForUrl,
    storageKeyForOriginAndTopLevelSite,
    storageKeyPrefixForOrigin,
    partitionedStorageKey,
    serializedStorageKeyHasOpaqueOrigin,
    deserializeSerializedStorageKey,
    BroadcastChannelId,
    BroadcastChannelOwnerId,
    BroadcastChannelRegistry,
    MessagePortId,
    MessagePortOwnerId,
    MessagePortError,
    MessagePortCloseKind,
    MessagePortTask,
    MessagePortWake,
    WakeSignal,
    MessagePortPollKind,
    MessagePortRegistry,
} from "cap:web/messaging";
import {
    StorageKey as WebStorageKey,
    BroadcastChannelRegistry as WebBroadcastChannelRegistry,
    MessagePortRegistry as WebMessagePortRegistry,
} from "cap:web";

fn expectTrue(cond: bool) {
    if (!cond) {
        std.debug.panic("expectTrue failed", .{});
    }
}

fn expectStrEq(actual: []const u8, expected: []const u8) {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.panic("expectStrEq failed: got '{s}', expected '{s}'", .{ actual, expected });
    }
}

fn wakeAlwaysFail(owner: BroadcastChannelOwnerId, cid: BroadcastChannelId): bool {
    * = owner;
    * = cid;
    return false;
}

fn wakeAlwaysSucceed(owner: BroadcastChannelOwnerId, cid: BroadcastChannelId): bool {
    * = owner;
    * = cid;
    return true;
}

// ============================================================================
// 1. StorageKey Tests
// ============================================================================

fn testStorageKeyFirstPartyAndPartitioned(): void! {
    const alloc = std.testing.allocator;

    // first_party_key_uses_url_origin_and_site
    let key = StorageKey.firstPartyFromUrl(alloc, "https://example.test/a", null) catch unreachable;
    expectStrEq(key.origin(), "https://example.test");
    expectStrEq(key.topLevelSite(), "https://example.test");
    expectTrue(key.partitionRelation() == StoragePartitionRelation.FirstParty);
    expectTrue(!key.isThirdPartyPartitioned());
    expectTrue(!key.hasCrossSiteAncestor());
    expectTrue(key.ancestorChainBit() == AncestorChainBit.SameSite);
    let ser = key.serializedStorageKey(alloc) catch unreachable;
    expectStrEq(
        ser.asSlice(),
        "storage-key:v1;origin=https://example.test;top-level-site=https://example.test",
    );

    // partitioned_key_tracks_top_level_site
    let other_site = siteForUrl(alloc, "https://app.other.test/page.html") catch unreachable;
    let pkey = StorageKey.fromUrlAndTopLevelSite(
        alloc,
        "https://cdn.example.test/worker.js",
        other_site.asSlice(),
        null,
    ) catch unreachable;
    expectStrEq(pkey.origin(), "https://cdn.example.test");
    expectStrEq(pkey.topLevelSite(), "https://other.test");
    expectTrue(pkey.partitionRelation() == StoragePartitionRelation.ThirdParty);
    expectTrue(pkey.isThirdPartyPartitioned());
    expectTrue(pkey.hasCrossSiteAncestor());
    expectTrue(pkey.ancestorChainBit() == AncestorChainBit.CrossSite);
    let pser = pkey.serializedStorageKey(alloc) catch unreachable;
    expectStrEq(
        pser.asSlice(),
        "storage-key:v1;origin=https://cdn.example.test;top-level-site=https://other.test",
    );
}

fn testStorageKeySchemefulSiteAndPublicSuffix(): void! {
    const alloc = std.testing.allocator;

    // schemeful_site_uses_registrable_domain_for_partition_relation
    let top_com = siteForUrl(alloc, "https://app.example.com/page.html") catch unreachable;
    let key_com = StorageKey.fromUrlAndTopLevelSite(
        alloc,
        "https://cdn.example.com/worker.js",
        top_com.asSlice(),
        null,
    ) catch unreachable;
    expectStrEq(key_com.origin(), "https://cdn.example.com");
    expectStrEq(key_com.topLevelSite(), "https://example.com");
    expectTrue(key_com.partitionRelation() == StoragePartitionRelation.FirstParty);
    expectTrue(!key_com.isThirdPartyPartitioned());
    let ser_com = key_com.serializedStorageKey(alloc) catch unreachable;
    expectStrEq(
        ser_com.asSlice(),
        "storage-key:v1;origin=https://cdn.example.com;top-level-site=https://example.com",
    );

    // schemeful_site_keeps_public_suffix_siblings_partitioned
    let top_gh = siteForUrl(alloc, "https://bar.github.io/page.html") catch unreachable;
    let key_gh = StorageKey.fromUrlAndTopLevelSite(
        alloc,
        "https://foo.github.io/worker.js",
        top_gh.asSlice(),
        null,
    ) catch unreachable;
    expectStrEq(key_gh.origin(), "https://foo.github.io");
    expectStrEq(key_gh.topLevelSite(), "https://bar.github.io");
    expectTrue(key_gh.partitionRelation() == StoragePartitionRelation.ThirdParty);
    expectTrue(key_gh.isThirdPartyPartitioned());
    let ser_gh = key_gh.serializedStorageKey(alloc) catch unreachable;
    expectStrEq(
        ser_gh.asSlice(),
        "storage-key:v1;origin=https://foo.github.io;top-level-site=https://bar.github.io",
    );
}

fn testStorageKeyOpaqueAndNonceIsolation(): void! {
    const alloc = std.testing.allocator;

    // unknown_partition_relation_is_not_reported_as_third_party
    let key = StorageKey.init(
        alloc,
        "null",
        "https://example.test",
        OpaqueOriginNonce.new(1),
        StoragePartitionRelation.Unknown,
    ) catch unreachable;
    expectTrue(key.partitionRelation() == StoragePartitionRelation.Unknown);
    expectTrue(!key.isThirdPartyPartitioned());
    expectTrue(key.isOpaque());
    let ser = key.serializedStorageKey(alloc) catch unreachable;
    expectStrEq(
        ser.asSlice(),
        "storage-key:v1;origin=null;top-level-site=https://example.test;opaque-nonce=1",
    );
    expectTrue(serializedStorageKeyHasOpaqueOrigin(ser.asSlice()));
    expectTrue(serializedStorageKeyHasOpaqueOrigin("null"));

    // opaque_nonce_keeps_null_origins_distinct
    let left = StorageKey.opaqueWithNonce(alloc, OpaqueOriginNonce.new(1)) catch unreachable;
    let right = StorageKey.opaqueWithNonce(alloc, OpaqueOriginNonce.new(2)) catch unreachable;
    expectTrue(!left.eql(right));
    expectTrue(!left.isSameOrigin(right));
    expectStrEq(left.origin(), "null");
    let left_ser = left.serializedStorageKey(alloc) catch unreachable;
    expectTrue(serializedStorageKeyHasOpaqueOrigin(left_ser.asSlice()));

    // data_urls_need_opaque_nonce + blob + default ports
    expectTrue(urlNeedsOpaqueNonce("data:text/html,hello"));
    expectTrue(urlNeedsOpaqueNonce("about:blank"));
    expectTrue(urlNeedsOpaqueNonce("blob:data:text/plain,abc"));
    expectTrue(!urlNeedsOpaqueNonce("https://example.test/"));
    expectTrue(!urlNeedsOpaqueNonce("blob:https://example.test/uuid-1"));

    let orig_default_port = originAsciiSerialization(alloc, "https://Example.Test:443/path") catch unreachable;
    expectStrEq(orig_default_port.asSlice(), "https://example.test");
    let orig_custom_port = originAsciiSerialization(alloc, "https://example.test:8443/path") catch unreachable;
    expectStrEq(orig_custom_port.asSlice(), "https://example.test:8443");
    let orig_blob = originAsciiSerialization(alloc, "blob:https://example.test/abc") catch unreachable;
    expectStrEq(orig_blob.asSlice(), "https://example.test");

    // WebOrigin tuple vs opaque
    let o1 = WebOrigin.fromUrl(alloc, "https://a.test/1") catch unreachable;
    let o2 = WebOrigin.fromUrl(alloc, "https://a.test:443/2") catch unreachable;
    let o3 = WebOrigin.opaqueOrigin(alloc) catch unreachable;
    let o4 = WebOrigin.fromUrl(alloc, "data:text/plain,hi") catch unreachable;
    expectTrue(!o1.isOpaque());
    expectTrue(o1.sameOrigin(o2));
    expectTrue(o3.isOpaque());
    expectTrue(o4.isOpaque());
    expectTrue(!o3.sameOrigin(o4));
    expectStrEq(o3.asciiSerialization(), "null");

    // SchemefulSite / TopLevelSite
    let s1 = TopLevelSite.fromUrl(alloc, "https://sub.example.com/a") catch unreachable;
    let s2 = SchemefulSite.init(alloc, "https://example.com") catch unreachable;
    expectTrue(s1.eql(s2));
}

fn testStorageKeySerializationRoundTripAndRejection(): void! {
    const alloc = std.testing.allocator;

    // Round-trip first-party
    let fp = StorageKey.firstPartyFromUrl(alloc, "https://example.test", null) catch unreachable;
    let fp_ser = fp.serializedStorageKey(alloc) catch unreachable;
    let fp_parsed = (deserializeSerializedStorageKey(alloc, fp_ser.asSlice()) catch unreachable).?;
    expectTrue(fp_parsed.eql(fp));

    // Round-trip partitioned
    let part = StorageKey.fromUrlAndTopLevelSite(
        alloc,
        "https://cdn.example/script.js",
        "https://app.example",
        null,
    ) catch unreachable;
    let part_ser = part.serializedStorageKey(alloc) catch unreachable;
    let part_parsed = (deserializeSerializedStorageKey(alloc, part_ser.asSlice()) catch unreachable).?;
    expectTrue(part_parsed.eql(part));

    // cross_site_ancestor_distinguishes_nested_first_party_storage
    let nested = fp.withCrossSiteAncestor(alloc) catch unreachable;
    expectTrue(!nested.eql(fp));
    expectTrue(!nested.isThirdPartyPartitioned());
    expectTrue(nested.hasCrossSiteAncestor());
    let nested_ser = nested.serializedStorageKey(alloc) catch unreachable;
    expectStrEq(
        nested_ser.asSlice(),
        "storage-key:v1;origin=https://example.test;top-level-site=https://example.test;cross-site-ancestor=1",
    );
    let nested_parsed = (deserializeSerializedStorageKey(alloc, nested_ser.asSlice()) catch unreachable).?;
    expectTrue(nested_parsed.eql(nested));

    // Prefix & helper functions
    let prefix = storageKeyPrefixForOrigin(alloc, "https://example.test") catch unreachable;
    expectStrEq(prefix.asSlice(), "storage-key:v1;origin=https://example.test;top-level-site=");
    let direct = partitionedStorageKey(alloc, "https://a.test", "https://b.test") catch unreachable;
    let direct2 = storageKeyForOriginAndTopLevelSite(alloc, "https://a.test", "https://b.test") catch unreachable;
    expectStrEq(direct.asSlice(), direct2.asSlice());
    expectStrEq(STORAGE_KEY_SERIALIZATION_PREFIX, "storage-key:v1;origin=");

    // Reject non-origin URLs
    expectTrue((deserializeSerializedStorageKey(alloc, "https://example.test") catch unreachable) == null);
    expectTrue((deserializeSerializedStorageKey(alloc, "https://example.test/path") catch unreachable) == null);
    expectTrue((deserializeSerializedStorageKey(alloc, "not a storage key") catch unreachable) == null);

    // Reject noncanonical component ordering / duplicates
    expectTrue(
        (deserializeSerializedStorageKey(
            alloc,
            "storage-key:v1;origin=https://example.test;top-level-site=https://example.test;opaque-nonce=1;cross-site-ancestor=1",
        ) catch unreachable) == null,
    );
    expectTrue(
        (deserializeSerializedStorageKey(
            alloc,
            "storage-key:v1;origin=https://example.test;top-level-site=https://example.test;cross-site-ancestor=1;cross-site-ancestor=1",
        ) catch unreachable) == null,
    );
    expectTrue(
        (deserializeSerializedStorageKey(
            alloc,
            "storage-key:v1;origin=https://example.test;top-level-site=https://example.test;opaque-nonce=1;opaque-nonce=2",
        ) catch unreachable) == null,
    );
}

// ============================================================================
// 2. BroadcastChannelRegistry Tests
// ============================================================================

fn testBroadcastChannelRoutingAndIsolation(): void! {
    const alloc = std.testing.allocator;
    let registry = BroadcastChannelRegistry.init(alloc);

    let k1 = StorageKey.firstPartyFromUrl(alloc, "https://example.test/", null) catch unreachable;
    let k2 = StorageKey.firstPartyFromUrl(alloc, "https://example.test/page2", null) catch unreachable;

    const src = registry.createBroadcastChannel(k1, "chat", 1) catch unreachable;
    const dst1 = registry.createBroadcastChannel(k2, "chat", 2) catch unreachable;
    const dst2 = registry.createBroadcastChannel(k2, "chat", 3) catch unreachable;
    const other_name = registry.createBroadcastChannel(k2, "other", 4) catch unreachable;

    let recipients = registry.postBroadcastChannelMessage(src, "hello") catch unreachable;
    expect_eq(recipients.length(), 2 as usize);
    expect_eq(recipients.items[0], dst1);
    expect_eq(recipients.items[1], dst2);

    // Source never receives its own message; different channel name is isolated
    expectTrue(registry.takePendingBroadcastChannelEvent(src) == null);
    expectTrue(registry.takePendingBroadcastChannelEvent(other_name) == null);

    let ev1 = registry.takePendingBroadcastChannelEvent(dst1).?;
    expectStrEq(ev1.asBytes(), "hello");
    let ev2 = registry.takePendingBroadcastChannelEvent(dst2).?;
    expectStrEq(ev2.asBytes(), "hello");
    expectTrue(registry.takePendingBroadcastChannelEvent(dst1) == null);

    // Close removes channel and stops future routing
    registry.closeBroadcastChannel(dst1);
    expectTrue(!registry.containsBroadcastChannel(dst1));
    let recipients2 = registry.postBroadcastChannelMessage(src, "world") catch unreachable;
    expect_eq(recipients2.length(), 1 as usize);
    expect_eq(recipients2.items[0], dst2);
    let ev3 = registry.takePendingBroadcastChannelEvent(dst2).?;
    expectStrEq(ev3.asBytes(), "world");
}

fn testBroadcastChannelPartitionsAndOpaqueNonces(): void! {
    const alloc = std.testing.allocator;
    let registry = BroadcastChannelRegistry.init(alloc);

    // does_not_route_across_top_level_site_partitions
    let site_a = siteForUrl(alloc, "https://app.example.test") catch unreachable;
    let site_b = siteForUrl(alloc, "https://app.other.test") catch unreachable;
    let pk1 = StorageKey.fromUrlAndTopLevelSite(alloc, "https://cdn.example.test/worker.js", site_a.asSlice(), null) catch unreachable;
    let pk2 = StorageKey.fromUrlAndTopLevelSite(alloc, "https://cdn.example.test/worker.js", site_b.asSlice(), null) catch unreachable;

    const p_src = registry.createBroadcastChannel(pk1, "n", 1) catch unreachable;
    const p_dst = registry.createBroadcastChannel(pk2, "n", 2) catch unreachable;
    let p_recs = registry.postBroadcastChannelMessage(p_src, "ping") catch unreachable;
    expect_eq(p_recs.length(), 0 as usize);
    expectTrue(registry.takePendingBroadcastChannelEvent(p_dst) == null);

    // does_not_route_across_opaque_nonces
    const n1 = registry.nextOpaqueContextNonce();
    const n2 = registry.nextOpaqueContextNonce();
    expectTrue(!n1.eql(n2));
    let ok1 = StorageKey.opaqueWithNonce(alloc, n1) catch unreachable;
    let ok2 = StorageKey.opaqueWithNonce(alloc, n2) catch unreachable;
    const o_src = registry.createBroadcastChannel(ok1, "n", 10) catch unreachable;
    const o_dst = registry.createBroadcastChannel(ok2, "n", 20) catch unreachable;
    expectStrEq(registry.broadcastChannelOrigin(o_src).?, "null");

    let o_recs = registry.postBroadcastChannelMessage(o_src, "secret") catch unreachable;
    expect_eq(o_recs.length(), 0 as usize);
    expectTrue(registry.takePendingBroadcastChannelEvent(o_dst) == null);

    // Same opaque nonce DOES route within same opaque realm
    let ok1_same = StorageKey.opaqueWithNonce(alloc, n1) catch unreachable;
    const o_same = registry.createBroadcastChannel(ok1_same, "n", 11) catch unreachable;
    let o_recs2 = registry.postBroadcastChannelMessage(o_src, "same-realm") catch unreachable;
    expect_eq(o_recs2.length(), 1 as usize);
    expect_eq(o_recs2.items[0], o_same);
    let ev = registry.takePendingBroadcastChannelEvent(o_same).?;
    expectStrEq(ev.asBytes(), "same-realm");
}

fn testBroadcastChannelWakeRemoval(): void! {
    const alloc = std.testing.allocator;
    let registry = BroadcastChannelRegistry.init(alloc);
    let k = StorageKey.firstPartyFromUrl(alloc, "https://example.test/", null) catch unreachable;
    const src = registry.createBroadcastChannel(k, "n", 1) catch unreachable;
    const target = registry.createBroadcastChannel(k, "n", 2) catch unreachable;

    // No pending events -> wake returns true without removing channel
    expectTrue(registry.wakeBroadcastChannelIfPending(target, wakeAlwaysFail));
    expectTrue(registry.containsBroadcastChannel(target));

    let recs = registry.postBroadcastChannelMessage(src, "msg") catch unreachable;
    expect_eq(recs.length(), 1 as usize);
    expect_eq(recs.items[0], target);

    // Successful wake preserves channel
    expectTrue(registry.wakeBroadcastChannelIfPending(target, wakeAlwaysSucceed));
    expectTrue(registry.containsBroadcastChannel(target));

    // Failed wake removes channel and drops its pending events
    expectTrue(!registry.wakeBroadcastChannelIfPending(target, wakeAlwaysFail));
    expectTrue(registry.broadcastChannelOrigin(target) == null);
    expectTrue(!registry.containsBroadcastChannel(target));
}

// ============================================================================
// 3. MessagePortRegistry & Wake Primitives Tests
// ============================================================================

fn testMessagePortWorkerTasksAndAttachment(): void! {
    const alloc = std.testing.allocator;
    let registry = MessagePortRegistry.init(alloc);

    const pair = registry.createEntangledMessagePortPair(1) catch unreachable;
    const sender = pair.port1;
    const receiver = pair.port2;
    expectTrue(registry.isEntangled(sender));
    expectTrue(registry.isEntangled(receiver));

    * = registry.enqueueMessageToMessagePort(sender, "1") catch unreachable;
    const first_wake = registry.wakeMessagePortIfPending(receiver).?;
    const first = first_wake.task();

    let p_wait = registry.pollMessagePortTask(receiver, false, first);
    expectTrue(p_wait.isWaitingForStart());

    let p_msg1 = registry.pollMessagePortTask(receiver, true, first);
    expectTrue(p_msg1.isMessage());
    expectStrEq(p_msg1.payloadBytes(), "1");

    * = registry.enqueueMessageToMessagePort(sender, "2") catch unreachable;
    // Task `first` only covered through_message == 1
    let p_idle = registry.pollMessagePortTask(receiver, true, first);
    expectTrue(p_idle.isIdle());

    const before_transfer = registry.wakeMessagePortIfPending(receiver).?.task();
    registry.detachMessagePortOwnerForTransfer(receiver);
    expectTrue(registry.wakeMessagePortIfPending(receiver) == null);

    const after_transfer_wake = registry.attachMessagePortOwner(receiver, 2).?;
    const after_transfer = after_transfer_wake.task();
    expect_eq(after_transfer_wake.owner, 2 as u64);

    // Stale attachment task is idle; new attachment task delivers message "2"
    let p_stale = registry.pollMessagePortTask(receiver, true, before_transfer);
    expectTrue(p_stale.isIdle());

    let p_msg2 = registry.pollMessagePortTask(receiver, true, after_transfer);
    expectTrue(p_msg2.isMessage());
    expectStrEq(p_msg2.payloadBytes(), "2");
}

fn testMessagePortPollOrderAndCloseSemantics(): void! {
    const alloc = std.testing.allocator;
    let registry = MessagePortRegistry.init(alloc);

    const pair = registry.createChannel(7) catch unreachable;
    const sender = pair.port1;
    const receiver = pair.port2;

    let p0 = registry.pollMessagePort(receiver, true);
    expectTrue(p0.isIdle());

    * = registry.enqueueMessageToMessagePort(sender, "m1") catch unreachable;
    * = registry.enqueueMessageToMessagePort(sender, "m2") catch unreachable;
    let closed_sender = registry.closeMessagePort(sender) catch unreachable;
    expect_eq(closed_sender.discardedCount(), 0 as usize);
    expectTrue(closed_sender.peer_wake != null);
    expect_eq(closed_sender.peer_wake.?.port_id, receiver);

    // Unstarted queue stays idle without consuming
    let p_unstarted = registry.pollMessagePort(receiver, false);
    expectTrue(p_unstarted.isIdle());

    // Started queue delivers messages FIFO before close event
    let p1 = registry.pollMessagePort(receiver, true);
    expectTrue(p1.isMessage());
    expectStrEq(p1.payloadBytes(), "m1");

    let p2 = registry.pollMessagePort(receiver, true);
    expectTrue(p2.isMessage());
    expectStrEq(p2.payloadBytes(), "m2");

    let p_unstarted2 = registry.pollMessagePort(receiver, false);
    expectTrue(p_unstarted2.isIdle());

    let p_close = registry.pollMessagePort(receiver, true);
    expectTrue(p_close.isClose());
    expectTrue(p_close.close_kind == MessagePortCloseKind.PeerClosed);

    let p_done = registry.pollMessagePort(receiver, true);
    expectTrue(p_done.isIdle());

    // Closed sender reports Removed regardless of `started`
    let ps_f = registry.pollMessagePort(sender, false);
    expectTrue(ps_f.isRemoved());
    let ps_t = registry.pollMessagePort(sender, true);
    expectTrue(ps_t.isRemoved());

    // Discard receiver -> Removed
    let disc = registry.discardMessagePortChannel(receiver) catch unreachable;
    expect_eq(disc.len(), 1 as usize);
    let pr_rem = registry.pollMessagePort(receiver, false);
    expectTrue(pr_rem.isRemoved());

    // Disconnected port delivers ConnectionError when started
    const disconnected = registry.createDisconnectedMessagePort(7) catch unreachable;
    let pd_f = registry.pollMessagePort(disconnected, false);
    expectTrue(pd_f.isIdle());
    let pd_t = registry.pollMessagePort(disconnected, true);
    expectTrue(pd_t.isClose());
    expectTrue(pd_t.close_kind == MessagePortCloseKind.ConnectionError);
}

fn testMessagePortTransferAndDisconnectedLifecycle(): void! {
    const alloc = std.testing.allocator;
    let registry = MessagePortRegistry.init(alloc);

    // disconnected_transfer_keeps_its_connection_error_through_owner_changes
    const port = registry.createDisconnectedMessagePort(7) catch unreachable;
    expectTrue(registry.messagePortPeerId(port) == null);
    expect_eq(registry.endpointCount(), 1 as usize);

    registry.detachMessagePortOwnerForTransfer(port);
    expectTrue(registry.wakeMessagePortIfPending(port) == null);

    const wake = registry.attachMessagePortOwner(port, 8).?;
    expect_eq(wake.port_id, port);
    expect_eq(wake.owner, 8 as u64);
    expectTrue(registry.takePendingMessagePortClose(port).? == MessagePortCloseKind.ConnectionError);
    expectTrue(registry.takePendingMessagePortClose(port) == null);
    let closed = registry.closeMessagePort(port) catch unreachable;
    expectTrue(closed.peer_wake == null);
    expect_eq(registry.endpointCount(), 0 as usize);

    // attach_owner_returns_wake_for_pending_message
    const pair1 = registry.createEntangledMessagePortPair(1) catch unreachable;
    registry.detachMessagePortOwnerForTransfer(pair1.port2);
    const dst_id = registry.enqueueMessageToMessagePort(pair1.port1, "hello") catch unreachable;
    expect_eq(dst_id, pair1.port2);
    expectTrue(registry.wakeMessagePortIfPending(pair1.port2) == null);
    const w1 = registry.attachMessagePortOwner(pair1.port2, 2).?;
    expect_eq(w1.port_id, pair1.port2);
    expect_eq(w1.owner, 2 as u64);
    let got_msg = registry.takePendingMessagePortMessage(pair1.port2).?;
    expectStrEq(got_msg.asSlice(), "hello");

    // attach_owner_returns_wake_for_pending_close
    const pair2 = registry.createEntangledMessagePortPair(1) catch unreachable;
    registry.detachMessagePortOwnerForTransfer(pair2.port2);
    let c2 = registry.closeMessagePort(pair2.port1) catch unreachable;
    expectTrue(c2.peer_wake == null);
    expectTrue(registry.wakeMessagePortIfPending(pair2.port2) == null);
    const w2 = registry.attachMessagePortOwner(pair2.port2, 2).?;
    expect_eq(w2.port_id, pair2.port2);
    expect_eq(w2.owner, 2 as u64);
    expectTrue(registry.takePendingMessagePortClose(pair2.port2).? == MessagePortCloseKind.PeerClosed);
    expectTrue(registry.takePendingMessagePortClose(pair2.port2) == null);
}

fn testMessagePortCloseCancellationDiscardAndErrors(): void! {
    const alloc = std.testing.allocator;
    let registry = MessagePortRegistry.init(alloc);

    // close_during_delivery_cancels_the_remaining_receive_queue
    const pair = registry.createEntangledMessagePortPair(1) catch unreachable;
    const receiver = pair.port1;
    const sender = pair.port2;
    * = registry.enqueueMessageToMessagePort(sender, "first") catch unreachable;
    * = registry.enqueueMessageToMessagePort(sender, "second") catch unreachable;

    let m1 = registry.takePendingMessagePortMessage(receiver).?;
    expectStrEq(m1.asSlice(), "first");

    let closed_recv = registry.closeMessagePort(receiver) catch unreachable;
    expect_eq(closed_recv.discardedCount(), 1 as usize);
    expectStrEq(closed_recv.discardedMessageAt(0).?, "second");
    expectTrue(!registry.containsMessagePort(receiver));
    expectTrue(registry.takePendingMessagePortMessage(receiver) == null);
    expect_eq(registry.endpointCount(), 1 as usize);
    expectTrue(registry.takePendingMessagePortClose(sender).? == MessagePortCloseKind.PeerClosed);

    // failed_enqueue on closed receiver and disconnected sender
    let err_endpoint = false;
    registry.enqueueMessageToEndpoint(receiver, "captured") catch {
        err_endpoint = true;
    };
    expectTrue(err_endpoint);

    let err_peer = false;
    * = registry.enqueueMessageToMessagePort(sender, "disconnected") catch {
        err_peer = true;
        0;
    };
    expectTrue(err_peer);

    // discard_message_port_channel_removes_both_endpoints_without_a_close_wake
    const pair2 = registry.createEntangledMessagePortPair(7) catch unreachable;
    * = registry.enqueueMessageToMessagePort(pair2.port1, "queued") catch unreachable;
    let discarded = registry.discardMessagePortChannel(pair2.port2) catch unreachable;
    expect_eq(discarded.len(), 2 as usize);
    expect_eq(discarded.ports.items[0].port_id, pair2.port2);
    expect_eq(discarded.ports.items[0].discardedCount(), 1 as usize);
    expectStrEq(discarded.ports.items[0].discardedMessageAt(0).?, "queued");
    expect_eq(discarded.ports.items[0].owner.?, 7 as u64);
    expect_eq(discarded.ports.items[1].port_id, pair2.port1);
    expect_eq(discarded.ports.items[1].owner.?, 7 as u64);
    expectTrue(!registry.containsMessagePort(pair2.port1));
    expectTrue(!registry.containsMessagePort(pair2.port2));
}

fn testMessagePortExpandTasksWakeSignalAndCapWebReexport(): void! {
    const alloc = std.testing.allocator;
    let registry = MessagePortRegistry.init(alloc);

    const pair = registry.createEntangledMessagePortPair(42) catch unreachable;
    * = registry.enqueueMessageToMessagePort(pair.port1, "a") catch unreachable;
    * = registry.enqueueMessageToMessagePort(pair.port1, "b") catch unreachable;
    let closed = registry.closeMessagePort(pair.port1) catch unreachable;
    const wake = closed.peer_wake.?;

    // expandTasks yields 2 message tasks + 1 close task = 3 tasks
    let tasks = wake.expandTasks(alloc) catch unreachable;
    expect_eq(tasks.length(), 3 as usize);
    expect_eq(tasks.items[0].through_message, 1 as u64);
    expectTrue(!tasks.items[0].includes_close);
    expect_eq(tasks.items[1].through_message, 2 as u64);
    expectTrue(!tasks.items[1].includes_close);
    expect_eq(tasks.items[2].through_message, 2 as u64);
    expectTrue(tasks.items[2].includes_close);

    // clearMessagePortTaskOwner
    expect_eq(registry.messagePortTaskOwner(pair.port2, tasks.items[0]).?, 42 as u64);
    registry.clearMessagePortTaskOwner(pair.port2, tasks.items[0]);
    expectTrue(registry.messagePortTaskOwner(pair.port2, tasks.items[0]) == null);

    // WakeSignal primitive
    let sig = WakeSignal.init();
    expectTrue(!sig.isWoken());
    sig.notify(pair.port2);
    expectTrue(sig.isWoken());
    expect_eq(sig.count(), 1 as u64);
    expect_eq(sig.lastPortId(), pair.port2);
    expectTrue(sig.consume());
    expectTrue(!sig.isWoken());
    expectTrue(!sig.consume());

    // Verify `cap:web` root re-exports work identically
    let web_key = WebStorageKey.firstPartyFromUrl(alloc, "https://capsurf.test/", null) catch unreachable;
    expectStrEq(web_key.origin(), "https://capsurf.test");
    let web_bc = WebBroadcastChannelRegistry.init(alloc);
    const bc_id = web_bc.createBroadcastChannel(web_key, "sync", 1) catch unreachable;
    expectTrue(web_bc.containsBroadcastChannel(bc_id));
    let web_mp = WebMessagePortRegistry.init(alloc);
    const mp_id = web_mp.createMessagePort(9) catch unreachable;
    expectTrue(web_mp.containsMessagePort(mp_id));
}

test("webmessaging: StorageKey first-party & partitioned", testStorageKeyFirstPartyAndPartitioned);
test("webmessaging: StorageKey schemeful site & public suffix", testStorageKeySchemefulSiteAndPublicSuffix);
test("webmessaging: StorageKey opaque origin, nonce & WebOrigin", testStorageKeyOpaqueAndNonceIsolation);
test("webmessaging: StorageKey serialization round-trip & rejection", testStorageKeySerializationRoundTripAndRejection);
test("webmessaging: BroadcastChannel routing, self-exclusion & close", testBroadcastChannelRoutingAndIsolation);
test("webmessaging: BroadcastChannel partition & opaque nonce isolation", testBroadcastChannelPartitionsAndOpaqueNonces);
test("webmessaging: BroadcastChannel wake callback cleanup", testBroadcastChannelWakeRemoval);
test("webmessaging: MessagePort worker tasks & transfer attachment", testMessagePortWorkerTasksAndAttachment);
test("webmessaging: MessagePort poll ordering & close semantics", testMessagePortPollOrderAndCloseSemantics);
test("webmessaging: MessagePort transfer & disconnected lifecycle", testMessagePortTransferAndDisconnectedLifecycle);
test("webmessaging: MessagePort close cancellation, discard & error paths", testMessagePortCloseCancellationDiscardAndErrors);
test("webmessaging: MessagePort expandTasks, WakeSignal & cap:web re-exports", testMessagePortExpandTasksWakeSignalAndCapWebReexport);
