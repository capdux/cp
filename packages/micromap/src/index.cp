// Source: crates.io/micromap@0.3.0 (https://github.com/yegor256/micromap, MIT) | Upstream LOC: 3992 -> CP LOC: 3254 (81.5%)
//
// `micromap` provides fast, stack-allocated, fixed-capacity `Map(K, V, N)` and `Set(T, N)`
// collections using linear search — zero heap allocations, no hashing required, full Entry API,
// double-ended iterators, draining iterators, and lazy set-algebra operations.

export {
    MicroMapError,
    KeyValue,
    KeyValueRef,
    KeyValueMut,
    keyEql,
    valEql,
    appendDisplayValue,
    appendDebugValue,
    appendEscapedQuoted,
} from "./common.cp";

export {
    SizeHint,
    MapIter,
    MapIterMut,
    MapIntoIter,
    MapKeysIter,
    MapIntoKeysIter,
    MapValuesIter,
    MapValuesMutIter,
    MapIntoValuesIter,
    MapDrainIter,
} from "./map_iter.cp";

export {
    EntryKind,
    OccupiedEntry,
    VacantEntry,
    MapEntry,
} from "./map_entry.cp";

export { Map } from "./map.cp";

export {
    SetIter,
    SetIntoIter,
    SetDrainIter,
    SetDifferenceIter,
    SetIntersectionIter,
    SetUnionIter,
    SetSymmetricDifferenceIter,
} from "./set_ops.cp";

export { Set } from "./set.cp";

export {
    MicroMapSerdeError,
    serializeMapJson,
    serializeSetJson,
    deserializeStrIntMapJson,
    deserializeStrStrMapJson,
    deserializeStrBoolMapJson,
    deserializeIntIntMapJson,
    deserializeOwnedStrIntMapJson,
    deserializeIntSetJson,
    deserializeStrSetJson,
    deserializeBoolSetJson,
} from "./serde.cp";
