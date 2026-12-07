// Type definitions for CP

import { readU32Le, readU64Le, writeU32Le, writeU64Le, appendU32Le, appendU64Le, packSize, packUint, packUintIn, unpackUint, packDelta, packDeltaIn, packDeltaSize, unpackDelta, cmpBytes, commonPrefixLen } from "./bytes.cp";
import { FstError, ErrorKind, ErrorDetail } from "./error.cp";
import { crc32cUpdate, maskChecksum, unmaskChecksum, CheckSummer, maskedCrc32c } from "./crc32.cp";
import { COMMON_INPUTS, COMMON_INPUTS_INV, commonIdx, commonInput } from "./common_inputs.cp";
import { VERSION, EMPTY_ADDRESS, NONE_ADDRESS, CompiledAddr, FstType, Output, Transition, BoundKind, Bound, StreamItem } from "./types.cp";
import { TRANS_INDEX_THRESHOLD, BuilderNode, PackSizes, StateKind, State, Node, Transitions, compileBuilderNode } from "./node.cp";
import { RegistryCell, RegistryEntryKind, RegistryEntry, Registry } from "./registry.cp";
import { CountingWriter, RawBuilder } from "./builder.cp";
import { MAX_LEVENSHTEIN_DISTANCE, MAX_LEVENSHTEIN_STATES, AlwaysMatch, StrAutomaton, StartsWithAutomaton, SubsequenceAutomaton, LengthAutomaton, DfaState, LevenshteinAutomaton, AutomatonKind, Automaton } from "./automaton.cp";
import { MIN_FST_BYTES, emptyFstBytes, FstMeta, RawFst, RawStream, RawStreamBuilder } from "./raw_fst.cp";
import { IndexedValue, OpItem, Union, Intersection, Difference, SymmetricDifference, OpBuilder } from "./ops.cp";
import { Set, SetBuilder, SetStream, SetStreamBuilder, SetUnion, SetIntersection, SetDifference, SetSymmetricDifference, SetOpBuilder } from "./set.cp";
import { MapEntry, Map, MapBuilder, MapStream, MapKeys, MapValues, MapStreamBuilder, MapOpBuilder } from "./map.cp";
import { TABLE0, buildSlice0Table, buildNextSliceTable, buildSlice16Tables, crc32cSlice16 } from "./crc32_table.cp";
import { StateStreamItem, SetStateItem, MapStateItem, RawStreamWithState, RawStreamWithStateBuilder, SetStreamWithState, SetStreamWithStateBuilder, MapStreamWithState, MapStreamWithStateBuilder } from "./stream_state.cp";
import { PairState, UnionAutomaton, IntersectionAutomaton, ComplementAutomaton, StartsWithState, StartsWithCombinator, CaseInsensitiveStr, GlobAutomaton, searchFstGlob, searchFstUnion, searchFstIntersection, searchFstComplement } from "./automaton_ext.cp";
import { FstStats, computeStats, minKey, maxKey, longestCommonPrefix, countWithPrefix, validateIntegrity, exportDot } from "./inspect.cp";
import { MAX_REGEX_STATES, RegexError, ByteClass, NfaNodeKind, RegexAutomaton, searchFstRegex } from "./regex_automaton.cp";
import { ValueCombine, mergeSetsUnion, mergeSetsIntersection, mergeSetsDifference, mergeSetsSymmetricDifference, mergeMapsUnion, mergeMapsIntersection, filterSetByAutomaton, filterMapByAutomaton, stripPrefixMap, setFromUnsorted, mapFromUnsorted, batchContains, batchLookup } from "./trie_merge.cp";
import { TopKEntry, freeTopK, topKByPrefix, topKByLevenshtein, ceilKey, floorKey, rankOfKey, kthKey } from "./prefix_index.cp";
import { levenshteinDistance, damerauDistance, FuzzyMatch, freeFuzzyMatches, searchFstDamerau, closestFuzzyKey } from "./fuzzy_utf8.cp";
import { ARCHIVE_MAGIC, ARCHIVE_VERSION, ArchiveEntry, FstArchiveBuilder, FstArchive, FrontCodeEncoder, FrontCodeItem, FrontCodeDecoder } from "./streaming_codec.cp";
