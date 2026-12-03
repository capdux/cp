// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-structured-clone | Synced: 2026-12-03
// Public entrypoint for @cap/structured-clone (WHATWG Structured Clone binary codec).

export {
    StructuredCloneError,
    WIRE_MAGIC,
    WIRE_VERSION,
    MAX_CLONE_DEPTH,
    INVALID_NODE_ID,
    CloneTag,
    TypedArrayKind,
    CloneValueKind,
    ObjectProperty,
    MapEntry,
    CloneNode,
    CloneGraph,
    TransferredArrayBuffer,
    StructuredCloneBytes,
    SerializedScriptValue,
    DecodedClone,
} from "./types.cp";

export {
    structuredSerialize,
    structuredDeserialize,
    structuredClone,
} from "./codec.cp";
