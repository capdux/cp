// Source: crates.io/cranelift-entity@0.138.1 (https://github.com/bytecodealliance/wasmtime, Apache-2.0 WITH LLVM-exception) | Upstream LOC: 2621 -> CP LOC: 2689 (102.6%)
//
// Array-based data structures using densely numbered entity references as mapping keys.
// Ported 1:1 from `cranelift-entity@0.138.1`:
// - `EntityRef`, `ReservedValue`, `EntityType`, `Entity32`, `EntityRange`, `IterEntityRange`, `iterEntityRange`
// - `PackedOption`
// - `Keys`, `Iter`, `IterMut`, `IntoIter`
// - `BoxedSlice`
// - `PrimaryMap`, `SecondaryMap`
// - `CompoundBitSet`, `EntitySet`, `SetIter`
// - `SparseMapValue`, `SparseMap`, `SparseSet`
// - `EntityList`, `ListPool`

export {
    ENTITY_MAX_INDEX,
    ENTITY_RESERVED_BITS,
    OutOfMemory,
    GetDisjointMutError,
    EntityRef,
    ReservedValue,
    EntityRange,
    SizeHint,
    IterEntityRange,
    iterEntityRange,
    EntityType,
    Entity32,
} from "./entity_ref.cp";

export {
    PackedOption,
} from "./packed_option.cp";

export {
    Keys,
} from "./keys.cp";

export {
    KeyValue,
    KeyValueRef,
    KeyValueMut,
    Iter,
    IterMut,
    IntoIter,
} from "./iter.cp";

export {
    BoxedSlice,
} from "./boxed_slice.cp";

export {
    BinarySearchResult,
    DisjointMutResult,
    PrimaryMap,
} from "./primary.cp";

export {
    SecondaryMap,
} from "./map.cp";

export {
    BitSetIter,
    CompoundBitSet,
    SetIter,
    EntitySet,
} from "./set.cp";

export {
    SparseMapValue,
    SparseMap,
    SparseSet,
} from "./sparse.cp";

export {
    SizeClass,
    sclassSize,
    sclassForLength,
    isSclassMinLength,
    ListPool,
    EntityList,
} from "./list.cp";
