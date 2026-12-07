// Type definitions for CP

import { ArcStrError, Range, Ordering, PackedFlagUint, ThinInner, THIN_INNER_ALIGN, isCharBoundary, cmpBytes, hashBytes, subsliceRange, isAsciiWhitespace } from "./packed.cp";
import { SplitPair, SplitRangePair, LineIter, SplitIter, CharIter, startsWith, endsWith, contains, find, rfind, findByte, rfindByte, countMatches, trimSlice, trimStartSlice, trimEndSlice, isAscii, eqIgnoreAsciiCase, charCount, isValidUtf8, decodeUtf8Lossy } from "./ops.cp";
import { ArcStr, Substr, SubstrPair } from "./arc_str.cp";
import { literal, literalSubstr, literal_substr, literalSubstrRange, format, formatSubstr, join, joinArcStrs, concatAll, sliceOf } from "./mac.cp";
import { StrVisitor, serializeJsonSlice, deserializeJsonSlice, serializeArcStr, deserializeArcStr, serializeSubstr, deserializeSubstr } from "./serde.cp";
import { ArcStrBuilder, ArcStrPool } from "./builder.cp";
