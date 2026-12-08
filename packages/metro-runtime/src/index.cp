// Source: npm/metro-runtime@0.88.1 (https://github.com/react/metro, MIT) | Upstream LOC: 1149 -> CP LOC: 993 (86.4%)

export {
    EventHandler,
    ListenerRecord,
    EventEmitter3,
} from "./eventemitter.cp";

export {
    HEARTBEAT_INTERVAL_MS,
    HEARTBEAT_PAYLOAD,
    HmrState,
    HmrMessageKind,
    HmrModuleItem,
    HmrUpdate,
    mergeUpdates,
    parseHmrMessageKind,
    HMRClient,
} from "./hmr.cp";

export {
    ID_MASK_SHIFT,
    LOCAL_ID_MASK,
    MetroError,
    UnpackedModuleId,
    unpackModuleId,
    packModuleId,
    ModuleFactory,
    SegmentDefiner,
    HotCallback,
    HotReloadObject,
    ModuleObject,
    ModuleRecord,
    InverseEdge,
    HotUpdateOutcome,
    topologicalSort,
    MetroRuntime,
} from "./require.cp";

export {
    BundleLoaderFn,
    RequireCycleFilter,
    RefreshRegistry,
    AsyncRequire,
} from "./async_require.cp";

/// Empty module sentinel matching metro-runtime/src/modules/empty-module.js.
pub struct EmptyModule {}

/// Null module sentinel matching metro-runtime/src/modules/null-module.js.
pub fn nullModule(): i64? {
    return null;
}
