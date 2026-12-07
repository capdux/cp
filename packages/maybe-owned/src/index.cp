// Source: crates.io/maybe-owned@0.3.4 (https://github.com/rustonaut/maybe-owned, MIT OR Apache-2.0) | Upstream LOC: 622 -> CP LOC: 784 (126.0%)
//
// Provides `MaybeOwned<T>` and `MaybeOwnedMut<T>` types similar to `std::borrow::Cow`,
// supporting owned or borrowed values without requiring `ToOwned`, plus full transitive
// operator helpers and serde-compatible helpers.

export {
    OwnershipKind,
    Ordering,
    CowValue,
    MaybeOwned,
    MaybeOwnedMut,
} from "./types.cp";

export {
    addMaybeOwned,
    subMaybeOwned,
    mulMaybeOwned,
    divMaybeOwned,
    shlMaybeOwned,
    shrMaybeOwned,
    bitandMaybeOwned,
    bitorMaybeOwned,
    bitxorMaybeOwned,
    negMaybeOwned,
    bitnotMaybeOwned,
    notMaybeOwnedBool,
    addMaybeOwnedMut,
    subMaybeOwnedMut,
    mulMaybeOwnedMut,
    divMaybeOwnedMut,
    shlMaybeOwnedMut,
    shrMaybeOwnedMut,
    bitandMaybeOwnedMut,
    bitorMaybeOwnedMut,
    bitxorMaybeOwnedMut,
    negMaybeOwnedMut,
    bitnotMaybeOwnedMut,
    notMaybeOwnedMutBool,
    addAssignMaybeOwned,
    subAssignMaybeOwned,
    mulAssignMaybeOwned,
    divAssignMaybeOwned,
    shlAssignMaybeOwned,
    shrAssignMaybeOwned,
    bitandAssignMaybeOwned,
    bitorAssignMaybeOwned,
    bitxorAssignMaybeOwned,
    addAssignMaybeOwnedMut,
    subAssignMaybeOwnedMut,
    mulAssignMaybeOwnedMut,
    divAssignMaybeOwnedMut,
    shlAssignMaybeOwnedMut,
    shrAssignMaybeOwnedMut,
    bitandAssignMaybeOwnedMut,
    bitorAssignMaybeOwnedMut,
    bitxorAssignMaybeOwnedMut,
} from "./transitive_impl.cp";

export {
    serializeRef,
    serializeRefMut,
    deserializeOwned,
    deserializeOwnedMut,
} from "./serde_impls.cp";
