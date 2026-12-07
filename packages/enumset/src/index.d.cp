// Type definitions for CP

import { primitiveMaskForCount, primitiveSingleBit, PrimitiveIter, PrimitiveRepr, ReprU8, ReprU16, ReprU32, ReprU64, ReprU128 } from "./repr_primitive.cp";
import { ArrayIter4, ArrayRepr4, ArrayIter8, ArrayRepr8 } from "./repr_array.cp";
import { ArrayIter2, ArrayRepr2, ArrayIter16, ArrayRepr16 } from "./repr_array_ext.cp";
import { SelectRepr, EnumMeta } from "./traits.cp";
import { EnumSetIter, EnumSet } from "./impl_set.cp";
import { MixedValueKind, MixedValue, MixedEnumSetIter, MixedEnumSet } from "./impl_set_mixed.cp";
import { parseEnumSet, hammingDistance, jaccardSimilarity, unionAll, intersectionAll, arePairwiseDisjoint, enumSet2, enumSet3, enumSet4, enumSetRange, SubsetIter64, variantRank, xorAll, PartitionResult, partitionSet } from "./impl_set_common.cp";
import { SerdeMode, SerdeError, toJsonArray, fromJsonArray, toJsonMask, fromJsonMask, toHex, fromHex, toBinaryStr, fromBinaryStr, serializeWithMode, deserializeWithMode, toCompactBytesLe, fromCompactBytesLe } from "./serde_codec.cp";
