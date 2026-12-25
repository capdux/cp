// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-{storage-key,broadcast-channel,message-port} | Synced: 2026-12-25
// Public entrypoint for cap:web/messaging (WHATWG StorageKey, BroadcastChannel & MessagePort).

export {
    STORAGE_KEY_SERIALIZATION_PREFIX,
    StorageKeyError,
    OpaqueOriginNonce,
    StoragePartitionRelation,
    AncestorChainBit,
    OriginKind,
    WebOrigin,
    SchemefulSite,
    TopLevelSite,
    MoliSite,
    StorageKey,
    MoliStorageKey,
    originAsciiSerialization,
    urlNeedsOpaqueNonce,
    siteForUrl,
    storageKeyForOriginAndTopLevelSite,
    storageKeyPrefixForOrigin,
    partitionedStorageKey,
    serializedStorageKeyHasOpaqueOrigin,
    deserializeSerializedStorageKey,
} from "./storageKey.cp";

export {
    BroadcastChannelId,
    BroadcastChannelOwnerId,
    BroadcastChannelError,
    BroadcastChannelEventKind,
    BroadcastChannelEvent,
    BroadcastChannelRegistry,
} from "./broadcastChannel.cp";

export {
    MessagePortId,
    MessagePortOwnerId,
    MessagePortError,
    MessagePortCloseKind,
    MessagePortPair,
    MessagePortTask,
    MessagePortWake,
    WakeSignal,
    MessagePortPollKind,
    MessagePortPoll,
    MessagePortCloseResult,
    DiscardedMessagePort,
    DiscardedChannelResult,
    MessagePortRegistry,
} from "./messagePort.cp";
