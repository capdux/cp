// Type definitions for CP

import { PearErr, ParserInfo, SpanContext, ExpectedKind, Expected, ParseError } from "./error.cp";
import { Extent, LineCol, StrCursor, ByteCursor } from "./cursor.cp";
import { Span, Text, TextFile } from "./text.cp";
import { TraceStatus, TraceNode, TreeDebugger } from "./debug.cp";
import { PearOptions, PearStr, PearBytes } from "./pear.cp";
import { eat, eatIf, eatAny, skipAny, eatSlice, peek, peekIfCopy, peekIf, peekSlice, peekSliceIf, peekAny, skipWhile, takeWhile, none, takeSomeWhile, takeWhileUntil, takeSomeWhileUntil, takeUntilSlice, takeWhileWindow, takeSomeWhileWindow, takeN, takeNWhile, takeNIf, delimited, delimitedSome, enclosed, eof, eatByte, eatByteIf, eatAnyByte, eatBytes, takeWhileBytes, takeSomeWhileBytes, takeNBytes, eofBytes, takeUntilBytes, readU16Be, readU16Le, readU32Be, readU32Le, readU64Be, readU64Le, readLenPrefixedBytes16, parseEscapedString, parseLine } from "./parsers.cp";
import { isAsciiAlpha, isAsciiDigit, isAsciiAlnum, isAsciiHex, isAsciiWhitespace, isInlineWhitespace, isNewline, isIdentStart, isIdentContinue, isAnyChar, isNotNewline, ok, succeeds, optional, surrounded, lastOfMany, collect, collectSome, tryCollect, series, trailingSeries, delimitedCollect, alt2, parseInt, parseIdent, parseAll, parseU64, parseHexU64, parseBool, parseFloat, skipWhitespace, wsSurrounded } from "./combinators.cp";
