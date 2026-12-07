// Source: crates.io/enumset@1.1.15 (https://github.com/Lymia/enumset, MIT/Apache-2.0) | Upstream LOC: 2810 -> CP LOC: 2367 (84.2%)
/*!
 * `enumset` provides compact, zero-allocation bitset-backed sets of enum values,
 * mirroring `crates.io/enumset@1.1.15`:
 *
 * - `EnumSet<T>`: Compact bitset automatically backed by `u8`, `u16`, `u32`, `u64`, `u128`,
 *   `ArrayRepr4` (256-bit), or `ArrayRepr8` (512-bit) based on the variant count of `T`.
 * - `EnumSetIter<T>`: Double-ended iterator (`next()` / `nextBack()`) over set variants.
 * - `MixedEnumSet<T>` & `MixedValue<T>`: Preserves unknown/future protocol bits alongside known variants.
 * - `PrimitiveRepr<Int>` / `ArrayRepr2` / `ArrayRepr4` / `ArrayRepr8` / `ArrayRepr16`: Bitset storage primitives.
 * - `EnumMeta<T>`: Comptime enum reflection (`VARIANT_COUNT`, `toBitIndex`, `fromBitIndex`, `fromName`).
 * - Set algebra, combinatorics & serde codecs: `unionWith`, `intersection`, `difference`,
 *   `symmetricDifference`, `complement`, `parseEnumSet`, `toJsonArray`/`fromJsonArray`, `toHex`/`fromHex`.
 */

import {
    primitiveMaskForCount,
    primitiveSingleBit,
    PrimitiveIter,
    PrimitiveRepr,
    ReprU8,
    ReprU16,
    ReprU32,
    ReprU64,
    ReprU128,
} from "./repr_primitive.cp";
import {
    ArrayIter4,
    ArrayRepr4,
    ArrayIter8,
    ArrayRepr8,
} from "./repr_array.cp";
import {
    ArrayIter2,
    ArrayRepr2,
    ArrayIter16,
    ArrayRepr16,
} from "./repr_array_ext.cp";
import { SelectRepr, EnumMeta } from "./traits.cp";
import { EnumSetIter, EnumSet } from "./impl_set.cp";
import {
    MixedValueKind,
    MixedValue,
    MixedEnumSetIter,
    MixedEnumSet,
} from "./impl_set_mixed.cp";
import {
    parseEnumSet,
    hammingDistance,
    jaccardSimilarity,
    unionAll,
    intersectionAll,
    arePairwiseDisjoint,
    enumSet2,
    enumSet3,
    enumSet4,
    enumSetRange,
    SubsetIter64,
    variantRank,
    xorAll,
    PartitionResult,
    partitionSet,
} from "./impl_set_common.cp";
import {
    SerdeMode,
    SerdeError,
    toJsonArray,
    fromJsonArray,
    toJsonMask,
    fromJsonMask,
    toHex,
    fromHex,
    toBinaryStr,
    fromBinaryStr,
    serializeWithMode,
    deserializeWithMode,
    toCompactBytesLe,
    fromCompactBytesLe,
} from "./serde_codec.cp";

export {
    primitiveMaskForCount,
    primitiveSingleBit,
    PrimitiveIter,
    PrimitiveRepr,
    ReprU8,
    ReprU16,
    ReprU32,
    ReprU64,
    ReprU128,
    ArrayIter4,
    ArrayRepr4,
    ArrayIter8,
    ArrayRepr8,
    ArrayIter2,
    ArrayRepr2,
    ArrayIter16,
    ArrayRepr16,
    SelectRepr,
    EnumMeta,
    EnumSetIter,
    EnumSet,
    MixedValueKind,
    MixedValue,
    MixedEnumSetIter,
    MixedEnumSet,
    parseEnumSet,
    hammingDistance,
    jaccardSimilarity,
    unionAll,
    intersectionAll,
    arePairwiseDisjoint,
    enumSet2,
    enumSet3,
    enumSet4,
    enumSetRange,
    SubsetIter64,
    variantRank,
    xorAll,
    PartitionResult,
    partitionSet,
    SerdeMode,
    SerdeError,
    toJsonArray,
    fromJsonArray,
    toJsonMask,
    fromJsonMask,
    toHex,
    fromHex,
    toBinaryStr,
    fromBinaryStr,
    serializeWithMode,
    deserializeWithMode,
    toCompactBytesLe,
    fromCompactBytesLe,
};
