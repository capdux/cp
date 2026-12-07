// Type definitions for CP

import { DYNAMIC_TAG, INLINE_TAG, TAG_MASK, LEN_OFFSET, LEN_MASK, MAX_INLINE_LEN, TaggedValue, canInline } from "./tagged_value.cp";
import { TAG_CONT, TAG_TWO_B, TAG_THREE_B, TAG_FOUR_B, CONT_MASK, MAX_ONE_B, MAX_TWO_B, MAX_THREE_B, MAX_CODE_POINT, LEAD_SURROGATE_MIN, LEAD_SURROGATE_MAX, TRAIL_SURROGATE_MIN, TRAIL_SURROGATE_MAX, codePointLenUtf8, codePointLenUtf16, encodeUtf8Raw, encodeUtf16Raw, isContinuationByte, isCodePointBoundaryBytes, utf8FirstByte, utf8AccContByte, DecodedCodePoint, nextCodePointAt, decodeSurrogate, decodeSurrogatePair, isSurrogatePairAt, validateWtf8, validateUtf8, Utf16Decoded, DecodeUtf16, decodeUtf16 } from "./wtf8_codec.cp";
import { Wtf8Error, CodePoint, Wtf8CodePoints, IllFormedUtf16CodeUnits, Wtf8, Wtf8Buf } from "./wtf8.cp";
import { calcHash, AtomEntry, AtomStore, uninternedTagged, retainTagged, releaseTagged, taggedLen, taggedHash, taggedEql, taggedEqlBytes, taggedCmp } from "./store.cp";
import { Wtf8Atom } from "./wtf8_atom.cp";
import { inlineAtom, Atom, CachedAtom, storeAtom, storeWtf8Atom } from "./atom.cp";
import { initGlobalAtomStore, getGlobalAtomStore, globalAtom, globalWtf8Atom, globalWtf8AtomFromBytes, globalAtomStoreGc, dropGlobalAtomStore, globalAtomStoreLen, globalAtomStoreContains, StoreStats, storeStats } from "./global_store.cp";
import { AtomSet, AtomIntMap, internMany, freeAtoms } from "./atom_map.cp";
