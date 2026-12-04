// Source: crates.io/tinytemplate (https://github.com/bheisler/TinyTemplate)
// Bytecode template parser & compiler (1:1 parity with `tinytemplate-1.2.1/src/compiler.rs`).
//
// Parses TinyTemplate syntax:
// - Comments: `{# comment #}`, `{#- trim -#}`
// - Conditionals: `{{ if [not] path }} ... {{ else }} ... {{ endif }}`
// - Loops: `{{ for item in list.path }} ... {{ endfor }}`
// - Scoped bindings: `{{ with path as alias }} ... {{ endwith }}`
// - Sub-template calls: `{{ call tpl_name with path }}`
// - Values & formatters: `{ path }`, `{ path | formatter }`, `{- path -}`
// - Escaped braces: `\{`

import { isSpace, findByte } from "cap:ascii";
import { bytesEq, indexOfBytes } from "cap:bin";
import {
    TinyError,
    TinyErrorKind,
    makeParseError,
} from "./error.cp";
import {
    PathStep,
    LookupPath,
    InstructionKind,
    Instruction,
} from "./instruction.cp";

/// Sentinel target index indicating an unresolved branch or goto jump target.
pub const UNKNOWN_TARGET: usize = 0xFFFFFFFF;
/// Maximum number of compiled bytecode instructions per template.
pub const MAX_INSTRUCTIONS: usize = 256;
/// Maximum nesting depth of open blocks (`if`, `for`, `with`) during compilation.
pub const MAX_COMPILER_BLOCK_DEPTH: usize = 32;

/// Kind of open control-flow block tracked on the compiler's block stack.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CompilerBlockKind {
    /// An `if` or `else` branch recording the index of its `Branch` or `Goto` instruction.
    Branch,
    /// A `for` loop recording the index of its `Iterate` instruction.
    For,
    /// A `with` scoped binding block.
    With,
}

/// Entry on the compiler's open block stack.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct OpenBlock {
    /// Block kind (`Branch`, `For`, or `With`).
    pub kind: CompilerBlockKind = CompilerBlockKind.Branch,
    /// Instruction index to backpatch when the block closes.
    pub instruction_index: usize = 0,
    /// Source byte offset of the opening discriminant keyword for diagnostics.
    pub source_offset: usize = 0,
}

/// Span of a slice within `original_text` (start byte offset and length).
@[Copy, Clone, PartialEq, Eq, Debug, Default]
struct TextSpan {
    start: usize = 0,
    end: usize = 0,
}

/// Returns true if `text` is one of TinyTemplate's four built-in `@`-keywords:
/// `"@index"`, `"@first"`, `"@last"`, or `"@root"`.
pub fn isKnownKeyword(text: []const u8): bool {
    return bytesEq(text, "@index")
        || bytesEq(text, "@first")
        || bytesEq(text, "@last")
        || bytesEq(text, "@root");
}

/// Attempts to parse `seg` as a base-10 non-negative integer `usize`.
/// Returns `null` if `seg` is empty, contains non-digits, or overflows.
pub fn parseUsizeStep(seg: []const u8): usize? {
    if (seg.len == 0) {
        return null;
    }
    let acc: usize = 0;
    let i: usize = 0;
    while (i < seg.len) : (i += 1) {
        const b = seg[i];
        if (b < ('0' as u8) || b > ('9' as u8)) {
            return null;
        }
        const digit = (b - ('0' as u8)) as usize;
        if (acc > 100000000000000000) {
            return null;
        }
        acc = (acc * 10) + digit;
    }
    return acc;
}

/// Trims leading ASCII whitespace from `source[start..end]` and returns the adjusted span.
fn trimLeftSpan(source: []const u8, start: usize, end: usize): TextSpan {
    let s = start;
    while (s < end && isSpace(source[s])) {
        s += 1;
    }
    return TextSpan{ start: s, end: end };
}

/// Trims trailing ASCII whitespace from `source[start..end]` and returns the adjusted span.
fn trimRightSpan(source: []const u8, start: usize, end: usize): TextSpan {
    let e = end;
    while (e > start && isSpace(source[e - 1])) {
        e -= 1;
    }
    return TextSpan{ start: start, end: e };
}

/// Trims both leading and trailing ASCII whitespace from `source[start..end]`.
fn trimSpan(source: []const u8, start: usize, end: usize): TextSpan {
    const left = trimLeftSpan(source, start, end);
    return trimRightSpan(source, left.start, left.end);
}

/// Result of compiling a template into a fixed-capacity bytecode program.
@[Copy, Clone, Debug]
pub struct CompileResult {
    /// Compiled instruction buffer.
    pub instructions: [256]Instruction = undefined,
    /// Number of valid instructions in `instructions[0..instruction_len]`.
    pub instruction_len: usize = 0,
    /// Error status (`err.kind == TinyErrorKind.None` on success).
    pub err: TinyError = TinyError{},
}

/// Hand-written non-recursive bytecode compiler for TinyTemplate templates.
/// Mirrors `tinytemplate::compiler::TemplateCompiler`.
@[Copy, Clone, Debug]
pub struct TemplateCompiler {
    /// Full original template source string.
    pub original_text: []const u8 = "",
    /// Current byte cursor into `original_text`.
    pub cursor: usize = 0,
    /// Accumulated bytecode instructions.
    pub instructions: [256]Instruction = undefined,
    /// Number of emitted instructions.
    pub instruction_len: usize = 0,
    /// Stack of currently open control-flow blocks.
    pub block_stack: [32]OpenBlock = undefined,
    /// Current depth of `block_stack`.
    pub block_depth: usize = 0,
    /// When true, left-trims the next literal text chunk encountered.
    pub trim_next: bool = false,
    /// Last parse error encountered (`kind == None` while valid).
    pub err: TinyError = TinyError{},

    /// Creates a new `TemplateCompiler` positioned at the start of `text`.
    pub static fn new(text: []const u8): TemplateCompiler {
        return TemplateCompiler{
            original_text: text,
            cursor: 0,
            instructions: undefined,
            instruction_len: 0,
            block_stack: undefined,
            block_depth: 0,
            trim_next: false,
            err: TinyError{},
        };
    }

    /// Compiles `original_text` into bytecode instructions, returning a `CompileResult`.
    pub fn compile(*_): CompileResult {
        while (_.cursor < _.original_text.len) {
            if (_.startsWith("{#")) {
                _.trim_next = false;
                const tag_opt = _.consumeTag("#}");
                if (tag_opt == null) {
                    return _.finishErr();
                }
                const tag = tag_opt.?;
                const comment = trimSpan(_.original_text, tag.start + 2, tag.end - 2);
                if (comment.end > comment.start && _.original_text[comment.start] == ('-' as u8)) {
                    _.trimLastWhitespace();
                }
                if (comment.end > comment.start && _.original_text[comment.end - 1] == ('-' as u8)) {
                    _.trimNextWhitespace();
                }
            } else if (_.startsWith("{{")) {
                _.trim_next = false;
                const block_opt = _.consumeBlock();
                if (block_opt == null) {
                    return _.finishErr();
                }
                const block_span = block_opt.?;

                // Split discriminant word and remaining text
                let word_end = block_span.start;
                while (word_end < block_span.end && !isSpace(_.original_text[word_end])) {
                    word_end += 1;
                }
                const disc = _.original_text[block_span.start..word_end];
                const rest_span = trimSpan(_.original_text, word_end, block_span.end);

                if (bytesEq(disc, "if")) {
                    let negated = false;
                    let path_span = rest_span;
                    const rest_len = rest_span.end - rest_span.start;
                    if (rest_len >= 4
                        && bytesEq(_.original_text[rest_span.start..(rest_span.start + 3)], "not")
                        && isSpace(_.original_text[rest_span.start + 3]))
                    {
                        negated = true;
                        path_span = trimSpan(_.original_text, rest_span.start + 4, rest_span.end);
                    }
                    const path_opt = _.parsePath(path_span);
                    if (path_opt == null) {
                        return _.finishErr();
                    }
                    if (!_.pushBlock(OpenBlock{
                        kind: CompilerBlockKind.Branch,
                        instruction_index: _.instruction_len,
                        source_offset: block_span.start,
                    })) {
                        return _.finishErr();
                    }
                    if (!_.pushInstruction(Instruction.branch(path_opt.?, !negated, UNKNOWN_TARGET), block_span.start)) {
                        return _.finishErr();
                    }
                } else if (bytesEq(disc, "else")) {
                    if (!_.expectEmpty(rest_span)) {
                        return _.finishErr();
                    }
                    const next_target = _.instruction_len + 1;
                    if (!_.closeBranch(next_target, block_span.start)) {
                        return _.finishErr();
                    }
                    if (!_.pushBlock(OpenBlock{
                        kind: CompilerBlockKind.Branch,
                        instruction_index: _.instruction_len,
                        source_offset: block_span.start,
                    })) {
                        return _.finishErr();
                    }
                    if (!_.pushInstruction(Instruction.gotoTarget(UNKNOWN_TARGET), block_span.start)) {
                        return _.finishErr();
                    }
                } else if (bytesEq(disc, "endif")) {
                    if (!_.expectEmpty(rest_span)) {
                        return _.finishErr();
                    }
                    const target = _.instruction_len;
                    if (!_.closeBranch(target, block_span.start)) {
                        return _.finishErr();
                    }
                } else if (bytesEq(disc, "with")) {
                    if (!_.compileWith(rest_span, block_span.start)) {
                        return _.finishErr();
                    }
                } else if (bytesEq(disc, "endwith")) {
                    if (!_.expectEmpty(rest_span)) {
                        return _.finishErr();
                    }
                    if (_.block_depth == 0 || _.block_stack[_.block_depth - 1].kind != CompilerBlockKind.With) {
                        _.err = makeParseError(
                            _.original_text,
                            block_span.start,
                            "Found a closing endwith that doesn't match with a preceding with.",
                        );
                        return _.finishErr();
                    }
                    _.block_depth -= 1;
                    if (!_.pushInstruction(Instruction.popContext(), block_span.start)) {
                        return _.finishErr();
                    }
                } else if (bytesEq(disc, "for")) {
                    if (!_.compileFor(rest_span, block_span.start)) {
                        return _.finishErr();
                    }
                } else if (bytesEq(disc, "endfor")) {
                    if (!_.expectEmpty(rest_span)) {
                        return _.finishErr();
                    }
                    const exit_target = _.instruction_len + 1;
                    const goto_opt = _.closeFor(exit_target, block_span.start);
                    if (goto_opt == null) {
                        return _.finishErr();
                    }
                    if (!_.pushInstruction(Instruction.gotoTarget(goto_opt.?), block_span.start)) {
                        return _.finishErr();
                    }
                    if (!_.pushInstruction(Instruction.popContext(), block_span.start)) {
                        return _.finishErr();
                    }
                } else if (bytesEq(disc, "call")) {
                    if (!_.compileCall(rest_span, block_span.start)) {
                        return _.finishErr();
                    }
                } else {
                    _.err = makeParseError(_.original_text, block_span.start, "Unknown block type.");
                    return _.finishErr();
                }
            } else if (_.startsWith("{")) {
                _.trim_next = false;
                if (!_.compileValue()) {
                    return _.finishErr();
                }
            } else {
                let escaped = false;
                while (true) {
                    let span = _.consumeText(escaped);
                    if (_.trim_next) {
                        span = trimLeftSpan(_.original_text, span.start, span.end);
                        _.trim_next = false;
                    }
                    escaped = span.end > span.start && _.original_text[span.end - 1] == ('\\' as u8);
                    if (escaped) {
                        span.end -= 1;
                    }
                    if (!_.pushInstruction(Instruction.literal(_.original_text[span.start..span.end]), span.start)) {
                        return _.finishErr();
                    }
                    if (!escaped || _.cursor >= _.original_text.len) {
                        break;
                    }
                }
            }
        }

        if (_.block_depth > 0) {
            const unclosed = _.block_stack[_.block_depth - 1];
            _.err = makeParseError(
                _.original_text,
                unclosed.source_offset,
                "Expected block-closing tag, but reached the end of input.",
            );
            return _.finishErr();
        }

        return CompileResult{
            instructions: _.instructions,
            instruction_len: _.instruction_len,
            err: TinyError{},
        };
    }

    fn finishErr(): CompileResult {
        return CompileResult{
            instructions: _.instructions,
            instruction_len: 0,
            err: _.err,
        };
    }

    fn startsWith(prefix: []const u8): bool {
        if (_.cursor + prefix.len > _.original_text.len) {
            return false;
        }
        return bytesEq(_.original_text[_.cursor..(_.cursor + prefix.len)], prefix);
    }

    fn pushInstruction(*_, instr: Instruction, offset: usize): bool {
        if (_.instruction_len >= MAX_INSTRUCTIONS) {
            _.err = makeParseError(_.original_text, offset, "Template exceeds maximum instruction limit.");
            return false;
        }
        _.instructions[_.instruction_len] = instr;
        _.instruction_len += 1;
        return true;
    }

    fn pushBlock(*_, blk: OpenBlock): bool {
        if (_.block_depth >= MAX_COMPILER_BLOCK_DEPTH) {
            _.err = makeParseError(_.original_text, blk.source_offset, "Template block nesting depth exceeded.");
            return false;
        }
        _.block_stack[_.block_depth] = blk;
        _.block_depth += 1;
        return true;
    }

    /// Parses a dotted lookup path (e.g. `foo.0.bar` or `@root`) into a `LookupPath`.
    fn parsePath(*_, span: TextSpan): LookupPath? {
        if (span.start >= span.end) {
            _.err = makeParseError(_.original_text, span.start, "Expected non-empty lookup path.");
            return null;
        }
        const text = _.original_text[span.start..span.end];
        if (text[0] == ('@' as u8)) {
            if (isKnownKeyword(text)) {
                let p = LookupPath.empty();
                * = p.push(PathStep.name(text, span.start));
                return p;
            }
            _.err = makeParseError(_.original_text, span.start, "Invalid @-keyword name.");
            return null;
        }

        let path = LookupPath.empty();
        let seg_start = span.start;
        while (seg_start <= span.end) {
            let dot = seg_start;
            while (dot < span.end && _.original_text[dot] != ('.' as u8)) {
                dot += 1;
            }
            const seg = _.original_text[seg_start..dot];
            const idx_opt = parseUsizeStep(seg);
            const step = if (idx_opt != null)
                PathStep.indexed(seg, idx_opt.?, seg_start)
            else
                PathStep.name(seg, seg_start);
            if (!path.push(step)) {
                _.err = makeParseError(_.original_text, seg_start, "Lookup path exceeds maximum segment depth.");
                return null;
            }
            if (dot == span.end) {
                break;
            }
            seg_start = dot + 1;
        }
        return path;
    }

    fn expectEmpty(*_, span: TextSpan): bool {
        if (span.start < span.end) {
            _.err = makeParseError(_.original_text, span.start, "Unexpected trailing text in block tag.");
            return false;
        }
        return true;
    }

    fn closeBranch(*_, new_target: usize, offset: usize): bool {
        if (_.block_depth == 0 || _.block_stack[_.block_depth - 1].kind != CompilerBlockKind.Branch) {
            _.err = makeParseError(
                _.original_text,
                offset,
                "Found a closing endif or else which doesn't match with a preceding if.",
            );
            return false;
        }
        _.block_depth -= 1;
        const idx = _.block_stack[_.block_depth].instruction_index;
        _.instructions[idx].target = new_target;
        return true;
    }

    fn closeFor(*_, new_target: usize, offset: usize): usize? {
        if (_.block_depth == 0 || _.block_stack[_.block_depth - 1].kind != CompilerBlockKind.For) {
            _.err = makeParseError(
                _.original_text,
                offset,
                "Found a closing endfor which doesn't match with a preceding for.",
            );
            return null;
        }
        _.block_depth -= 1;
        const idx = _.block_stack[_.block_depth].instruction_index;
        _.instructions[idx].target = new_target;
        return idx;
    }

    fn consumeText(*_, escaped: bool): TextSpan {
        const start = _.cursor;
        const search_from = if (escaped && _.cursor < _.original_text.len) _.cursor + 1 else _.cursor;
        const found = findByte(_.original_text, '{' as u8, search_from);
        const end = if (found != null) found.? else _.original_text.len;
        _.cursor = end;
        return TextSpan{ start: start, end: end };
    }

    fn compileValue(*_): bool {
        const tag_opt = _.consumeTag("}");
        if (tag_opt == null) {
            return false;
        }
        const raw = tag_opt.?;
        let inner = trimSpan(_.original_text, raw.start + 1, raw.end - 1);
        if (inner.end > inner.start && _.original_text[inner.start] == ('-' as u8)) {
            inner = trimSpan(_.original_text, inner.start + 1, inner.end);
            _.trimLastWhitespace();
        }
        if (inner.end > inner.start && _.original_text[inner.end - 1] == ('-' as u8)) {
            inner = trimSpan(_.original_text, inner.start, inner.end - 1);
            _.trimNextWhitespace();
        }

        const slice = _.original_text[inner.start..inner.end];
        const pipe_opt = findByte(slice, '|' as u8, 0);
        if (pipe_opt != null) {
            const pipe_abs = inner.start + pipe_opt.?;
            const path_span = trimSpan(_.original_text, inner.start, pipe_abs);
            const name_span = trimSpan(_.original_text, pipe_abs + 1, inner.end);
            const path_opt = _.parsePath(path_span);
            if (path_opt == null) {
                return false;
            }
            const fname = _.original_text[name_span.start..name_span.end];
            return _.pushInstruction(
                Instruction.formattedValue(path_opt.?, fname, name_span.start),
                inner.start,
            );
        }
        const path_opt = _.parsePath(inner);
        if (path_opt == null) {
            return false;
        }
        return _.pushInstruction(Instruction.value(path_opt.?), inner.start);
    }

    fn trimLastWhitespace(*_) {
        if (_.instruction_len > 0) {
            const last_idx = _.instruction_len - 1;
            if (_.instructions[last_idx].kind == InstructionKind.Literal) {
                const txt = _.instructions[last_idx].text;
                let end = txt.len;
                while (end > 0 && isSpace(txt[end - 1])) {
                    end -= 1;
                }
                _.instructions[last_idx].text = txt[0..end];
            }
        }
    }

    fn trimNextWhitespace(*_) {
        _.trim_next = true;
    }

    fn consumeBlock(*_): TextSpan? {
        const tag_opt = _.consumeTag("}}");
        if (tag_opt == null) {
            return null;
        }
        const raw = tag_opt.?;
        let block = trimSpan(_.original_text, raw.start + 2, raw.end - 2);
        if (block.end > block.start && _.original_text[block.start] == ('-' as u8)) {
            block = trimSpan(_.original_text, block.start + 1, block.end);
            _.trimLastWhitespace();
        }
        if (block.end > block.start && _.original_text[block.end - 1] == ('-' as u8)) {
            block = trimSpan(_.original_text, block.start, block.end - 1);
            _.trimNextWhitespace();
        }
        return block;
    }

    fn consumeTag(*_, expected_close: []const u8): TextSpan? {
        if (_.cursor >= _.original_text.len) {
            _.err = makeParseError(_.original_text, _.cursor, "Expected closing tag but reached end-of-text.");
            return null;
        }
        // Scan only up to the next newline (TinyTemplate tags cannot span multiple lines)
        let line_end = _.cursor;
        while (line_end < _.original_text.len && _.original_text[line_end] != ('\n' as u8)) {
            line_end += 1;
        }
        const line_slice = _.original_text[_.cursor..line_end];
        const pos_opt = indexOfBytes(line_slice, expected_close, 0);
        if (pos_opt == null) {
            _.err = makeParseError(_.original_text, _.cursor, "Expected closing tag but found end-of-line.");
            return null;
        }
        const start = _.cursor;
        const end = _.cursor + pos_opt.? + expected_close.len;
        _.cursor = end;
        return TextSpan{ start: start, end: end };
    }

    fn compileWith(*_, rest_span: TextSpan, disc_offset: usize): bool {
        const text = _.original_text[rest_span.start..rest_span.end];
        const sep_opt = indexOfBytes(text, " as ", 0);
        if (sep_opt == null) {
            _.err = makeParseError(_.original_text, rest_span.start, "Expected 'as <name>' in with block.");
            return false;
        }
        const sep_abs = rest_span.start + sep_opt.?;
        const path_span = trimSpan(_.original_text, rest_span.start, sep_abs);
        const name_span = trimSpan(_.original_text, sep_abs + 4, rest_span.end);
        const path_opt = _.parsePath(path_span);
        if (path_opt == null) {
            return false;
        }
        const name = _.original_text[name_span.start..name_span.end];
        if (!_.pushInstruction(Instruction.pushNamedContext(path_opt.?, name, name_span.start), disc_offset)) {
            return false;
        }
        return _.pushBlock(OpenBlock{
            kind: CompilerBlockKind.With,
            instruction_index: 0,
            source_offset: disc_offset,
        });
    }

    fn compileFor(*_, rest_span: TextSpan, disc_offset: usize): bool {
        const text = _.original_text[rest_span.start..rest_span.end];
        const sep_opt = indexOfBytes(text, " in ", 0);
        if (sep_opt == null) {
            _.err = makeParseError(_.original_text, rest_span.start, "Unable to parse for block text.");
            return false;
        }
        const sep_abs = rest_span.start + sep_opt.?;
        const name_span = trimSpan(_.original_text, rest_span.start, sep_abs);
        const path_span = trimSpan(_.original_text, sep_abs + 4, rest_span.end);
        const path_opt = _.parsePath(path_span);
        if (path_opt == null) {
            return false;
        }
        const name = _.original_text[name_span.start..name_span.end];
        if (!_.pushInstruction(Instruction.pushIterationContext(path_opt.?, name, name_span.start), disc_offset)) {
            return false;
        }
        if (!_.pushBlock(OpenBlock{
            kind: CompilerBlockKind.For,
            instruction_index: _.instruction_len,
            source_offset: disc_offset,
        })) {
            return false;
        }
        return _.pushInstruction(Instruction.iterate(UNKNOWN_TARGET), disc_offset);
    }

    fn compileCall(*_, rest_span: TextSpan, disc_offset: usize): bool {
        const text = _.original_text[rest_span.start..rest_span.end];
        const sep_opt = indexOfBytes(text, " with ", 0);
        if (sep_opt == null) {
            _.err = makeParseError(_.original_text, rest_span.start, "Unable to parse call block text.");
            return false;
        }
        const sep_abs = rest_span.start + sep_opt.?;
        const name_span = trimSpan(_.original_text, rest_span.start, sep_abs);
        const path_span = trimSpan(_.original_text, sep_abs + 6, rest_span.end);
        const path_opt = _.parsePath(path_span);
        if (path_opt == null) {
            return false;
        }
        const tpl_name = _.original_text[name_span.start..name_span.end];
        return _.pushInstruction(
            Instruction.callTemplate(tpl_name, name_span.start, path_opt.?),
            disc_offset,
        );
    }
}
