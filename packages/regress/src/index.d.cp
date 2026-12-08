// Type definitions for CP

import { MAX_CODEPOINT, EmojiSeq, Interval, FoldRange, intervalsContain, foldWithTable, CodePointSet } from "./codepointset.cp";
import { foldsTable, toUppercaseTable, lookupUnicodeProperty } from "./unicodetables.cp";
import { MAX_CAPTURES, Flags, Range, NamedGroupEntry, Match, CompileErrorKind, CompileError } from "./types.cp";
import { DecodedChar, decodeUtf8At, decodeUtf8Prev, foldCodePoint, charsEqualICase, isLineTerminator, isAsciiWordChar, isWordChar, isAsciiDigitCp, isWhitespaceCp, codePointHasUnicodeProperty, UnicodeStringProperty, matchesUnicodeStringProperty } from "./unicode.cp";
import { IrId, IrKind, BuiltinClassKind, AnchorKind, LookaroundKind, BracketClass, IrNode, IrArena } from "./ir.cp";
import { ParseRegexResult, parseRegex } from "./parse.cp";
import { MAX_BACKTRACK_STEPS, MAX_LOOP_SLOTS, Opcode, Insn, Regex, RegexCompileResult } from "./vm.cp";
import { findByte, findByte2, findByte3, findLiteral, findLiteralAsciiICase, ByteBitmap, MatchesIter, escapeRegexLiteral, expandReplacement } from "./bytesearch.cp";
