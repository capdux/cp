// Type definitions for CP

import { JsonValue } from "cap:json";
import { MAX_INLINE, SmartStringMode, Discriminant, Marker, SmartStringError, DecodedChar, isCharBoundary, utf8CharLen, decodeUtf8At, prevCharBoundary, nextCharBoundary, validateUtf8, encodeUtf8Char } from "./marker";
import { InlineString, BoxedString } from "./storage";
import { StrOrder, CharIndex, CharsIter, CharIndicesIter, SplitByteIter, LinesIter, strCmp, strEql, eqIgnoreAsciiCase, strStartsWith, strEndsWith, strFind, strRfind, strContains, isAsciiWhitespace, strTrimStart, strTrimEnd, strTrim, countChars, hashFnv1a64, SplitPair, strStripPrefix, strStripSuffix, strSplitOnce, strRsplitOnce, strCountMatches, isAscii, strReplaceAlloc, strJoinAlloc } from "./ops";
export union SmartStorage {
    Inline: InlineString,
    Boxed: BoxedString,
}

export fn SmartString(comptime mode_val: SmartStringMode): type;
export fn Drain(comptime mode_val: SmartStringMode): type;
