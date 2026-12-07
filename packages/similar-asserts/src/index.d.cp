// Type definitions for CP

import { AnsiColor, AnsiStyle } from "cap:ansi";
import { DIFF_DELETE, DIFF_EQUAL, DIFF_INSERT, DiffOp, diffLines } from "similar";
import { PrintMode, printObject } from "./print.cp";
import { formatSerdeDebug } from "./serde_impl.cp";
export error AssertError { AssertionFailed }

export class DiffConfig {
    max_string_length: usize,
    context_size: usize,
    colored: bool,
    fn default(): DiffConfig;
}

export class TruncateResult {
    slice: &[]u8,
    truncated: bool,
}

export fn truncateStr(s: &[]u8, max_chars: usize): TruncateResult;
export fn trailingNewline(s: &[]u8): &[]u8;
export class NewlineKinds {
    cr: bool,
    crlf: bool,
    lf: bool,
}

export fn detectNewlines(s: &[]u8): NewlineKinds;
export fn newlinesMatter(left: &[]u8, right: &[]u8): bool;
export fn renderVisibleNewlines(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn countUtf8Chars(s: &[]u8): usize;
export fn appendStyled(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), style: AnsiStyle, text: &[]u8, colored: bool): !void;
export fn splitLinesRaw(alloc: std.mem.Allocator, text: &[]u8): ![]&[]u8;
export class SimpleDiff {
    left_short: &[]u8,
    right_short: &[]u8,
    left_expanded: (&[]u8)?,
    right_expanded: (&[]u8)?,
    left_label: &[]u8,
    right_label: &[]u8,
    fn fromStr(left_val: &[]u8, right_val: &[]u8, left_label: &[]u8, right_label: &[]u8): SimpleDiff;
    fn fromFormatted(left_short: (&[]u8)?, right_short: (&[]u8)?, left_expanded: (&[]u8)?, right_expanded: (&[]u8)?, left_label: &[]u8, right_label: &[]u8): SimpleDiff;
    fn left(): &[]u8;
    fn right(): &[]u8;
    fn labelPadding(): usize;
    fn formatDiff(alloc: std.mem.Allocator, config: DiffConfig): ![]u8;
    fn formatFailureMessage(alloc: std.mem.Allocator, hint: &[]u8, config: DiffConfig): ![]u8;
}

export fn checkEqLabeled(comptime T: type, alloc: std.mem.Allocator, left_label: &[]u8, left_val: T, right_label: &[]u8, right_val: T, hint: &[]u8, config: DiffConfig): !([]u8)?;
export fn checkEq(comptime T: type, alloc: std.mem.Allocator, left_val: T, right_val: T, config: DiffConfig): !([]u8)?;
export fn checkStrEq(alloc: std.mem.Allocator, left_label: &[]u8, left_str: &[]u8, right_label: &[]u8, right_str: &[]u8, hint: &[]u8, config: DiffConfig): !([]u8)?;
export fn checkSerdeEq(comptime T: type, alloc: std.mem.Allocator, left_label: &[]u8, left_val: T, right_label: &[]u8, right_val: T, hint: &[]u8, config: DiffConfig): !([]u8)?;
