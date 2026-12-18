// packages/chumsky/src/parser_core.cp — Core ParserEngine, ParseResult, Packrat MemoTable, and fluent Parser API
// Faithful port of chumsky@0.14.2 src/lib.rs core Parser trait, ParseResult, and execution engine.

const std = @import("std");
import { isSpace, isAlpha, isDigit, isAlnum } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";
import { startsWithBytes, bytesEq } from "cap:bin";
import { SimpleSpan } from "./span.cp";
import { ParseMode, ParserExtra, ParseValue } from "./extra.cp";
import { Rich, RichPattern, ErrorBag } from "./error.cp";
import { LabelConfig } from "./label.cp";
import { DebugNode, DebugNodeKind, TraceEvent } from "./debug.cp";
import { Input, InputRef, Cursor, Checkpoint, MapExtra, Emitter } from "./input.cp";
import { RepeatBounds, ContainerKind, ContainerAccumulator, Seq } from "./container.cp";

/// Result of running a parser on an input (mirrors `chumsky::ParseResult<T, E>`).
/// May contain an output even when non-fatal recovered errors were emitted.
pub struct ParseResult {
    output: ParseValue? = null,
    errors: std.ArrayListUnmanaged(Rich) = .empty,

    static fn ok(val: ParseValue): ParseResult {
        return ParseResult{
            output: val,
            errors: .empty,
        };
    }

    static fn fail(alloc: std.mem.Allocator, err_val: *Rich): ParseResult! {
        let list: std.ArrayListUnmanaged(Rich) = .empty;
        try list.append(alloc, err_val.*);
        err_val.* = Rich{};
        return ParseResult{
            output: null,
            errors: list,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (*v := _.output) {
            v.deinit(alloc);
            _.output = null;
        }
        let i: usize = 0;
        while (i < _.errors.items.len) : (i += 1) {
            _.errors.items[i].deinit(alloc);
        }
        _.errors.deinit(alloc);
    }

    fn hasOutput(): bool {
        return _.output != null;
    }

    fn hasErrors(): bool {
        return _.errors.items.len > 0;
    }

    fn isOk(): bool {
        return _.output != null && _.errors.items.len == 0;
    }

    fn errorCount(): usize {
        return _.errors.items.len;
    }

    fn getOutput(): ParseValue? {
        return _.output;
    }

    fn getErrors(): []const Rich {
        return _.errors.items;
    }

    /// Return the output only if there are zero errors (mirrors `ParseResult::into_result`).
    fn intoOutputIfClean(): ParseValue? {
        if (_.errors.items.len > 0) return null;
        return _.output;
    }

    /// Panic if no output was produced, otherwise return the output.
    fn unwrap(): ParseValue {
        if (v := _.output) return v;
        @panic("ParseResult.unwrap called on failed parse");
    }

    /// Format all errors in this `ParseResult` into a single diagnostic string.
    fn formatErrors(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.errors.items.len) : (i += 1) {
            if (i > 0) try out.append(alloc, '\n');
            const s = try _.errors.items[i].format(alloc);
            defer alloc.free(s);
            try out.appendSlice(alloc, s);
        }
        return out.toOwnedSlice(alloc);
    }
}

/// Optional `ParseValue` wrapper for fallible callback return types (`T?!`).
pub struct OptParseValue {
    val: ParseValue? = null,

    static fn some(v: ParseValue): OptParseValue {
        return OptParseValue{ val: v };
    }

    static fn none(): OptParseValue {
        return OptParseValue{ val: null };
    }
}

/// Callback signatures supported by combinator nodes.
pub type MapCallback = fn (std.mem.Allocator, ParseValue) ParseValue ! anyerror;
pub type MapWithCallback = fn (std.mem.Allocator, ParseValue, MapExtra) ParseValue ! anyerror;
pub type TryMapCallback = fn (std.mem.Allocator, ParseValue, SimpleSpan) OptParseValue ! anyerror;
pub type FilterCallback = fn (ParseValue) bool;
pub type ValidateCallback = fn (std.mem.Allocator, ParseValue, MapExtra, Emitter) ParseValue ! anyerror;
pub type FoldCallback = fn (std.mem.Allocator, ParseValue, ParseValue) ParseValue ! anyerror;
pub type CustomCallback = fn (*InputRef) OptParseValue ! anyerror;
pub type SelectCallback = fn (std.mem.Allocator, u32) OptParseValue ! anyerror;
pub type MapCtxCallback = fn (usize) usize;
pub type StateCallback = fn (i64) i64;
pub type PrattInfixCallback = fn (std.mem.Allocator, ParseValue, ParseValue, ParseValue) ParseValue ! anyerror;
pub type PrattUnaryCallback = fn (std.mem.Allocator, ParseValue, ParseValue) ParseValue ! anyerror;
pub type RecoverFallbackCallback = fn (std.mem.Allocator, SimpleSpan) ParseValue ! anyerror;

/// Packrat memoization key `(parser_id, offset)`.
pub struct MemoKey {
    parser_id: usize,
    offset: usize,

    fn eq(other: MemoKey): bool {
        return _.parser_id == other.parser_id && _.offset == other.offset;
    }

    fn hash(): u64 {
        let h: u64 = 14695981039346656037;
        h = (h ^ u64(_.parser_id)) *% 1099511628211;
        h = (h ^ u64(_.offset)) *% 1099511628211;
        return h;
    }
}

/// Cached outcome stored in a `MemoTable`.
pub struct MemoEntry {
    key: MemoKey,
    succeeded: bool,
    end_offset: usize,
    value: ParseValue,
}

/// Packrat memoization table accelerating left/backtracking recursive grammars to O(N).
pub struct MemoTable {
    entries: std.ArrayListUnmanaged(MemoEntry) = .empty,
    hits: usize = 0,
    misses: usize = 0,

    static fn init(): MemoTable {
        return MemoTable{};
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].value.deinit(alloc);
        }
        _.entries.deinit(alloc);
    }

    fn lookup(*_, parser_id: usize, offset: usize): MemoEntry? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (e.key.parser_id == parser_id && e.key.offset == offset) {
                _.hits += 1;
                return e;
            }
        }
        _.misses += 1;
        return null;
    }

    fn store(*_, alloc: std.mem.Allocator, parser_id: usize, offset: usize, succeeded: bool, end_offset: usize, val: ParseValue)! {
        const cloned = try val.clone(alloc);
        try _.entries.append(alloc, MemoEntry{
            key: MemoKey{ parser_id: parser_id, offset: offset },
            succeeded: succeeded,
            end_offset: end_offset,
            value: cloned,
        });
    }

    fn clear(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].value.deinit(alloc);
        }
        _.entries.clearRetainingCapacity();
        _.hits = 0;
        _.misses = 0;
    }
}

/// Pratt operator binding-power entry stored inside `ParserEngine`.
pub enum PrattOpKind {
    InfixLeft,
    InfixRight,
    InfixNone,
    Prefix,
    Postfix,
}

/// Pratt operator specification attached to a Pratt node.
pub struct PrattOpEntry {
    kind: PrattOpKind,
    precedence: u16,
    op_parser_id: usize,
    infix_cb: PrattInfixCallback? = null,
    unary_cb: PrattUnaryCallback? = null,
    tag: string = "",
}

/// Recovery mode attached to a `RecoverWith` node.
pub enum RecoveryKind {
    ViaParser,
    SkipThenRetryUntil,
    SkipUntil,
    NestedDelimiters,
}

/// Delimiter pair used by `nested_delimiters` recovery.
pub struct DelimPair {
    open: u8,
    close: u8,
}

/// Binary endianness for `Number` parser nodes.
pub enum BinaryEndian {
    Big,
    Little,
    Native,
}

/// Binary numeric format for `Number` parser nodes.
pub enum BinaryNumKind {
    U8,
    I8,
    U16,
    I16,
    U32,
    I32,
    U64,
    I64,
    F32,
    F64,
}

/// All node kinds supported by `ParserEngine`.
pub enum ParserKind {
    // Primitives
    End,
    Empty,
    Any,
    Todo,
    JustBytes,
    JustByte,
    JustTokenTag,
    OneOf,
    NoneOf,
    Custom,
    Select,
    Choice,
    Group,
    MapCtx,
    SetState,
    // Combinators: mapping & filtering
    Map,
    MapWith,
    TryMap,
    To,
    Ignored,
    Filter,
    Validate,
    Slice,
    ToSlice,
    Spanned,
    Foldl,
    Foldr,
    // Combinators: sequencing & branching
    Then,
    ThenIgnore,
    IgnoreThen,
    DelimitedBy,
    PaddedBy,
    SeparatedBy,
    Repeated,
    Or,
    OrNot,
    AndIs,
    Not,
    Rewind,
    // Combinators: control, labels, memo, recovery, recursion, pratt
    Labelled,
    Boxed,
    Memoised,
    RecoverWith,
    RecursiveRef,
    Pratt,
    // Built-in text, number, regex
    Whitespace,
    InlineWhitespace,
    Newline,
    AsciiIdent,
    UnicodeIdent,
    Keyword,
    Digits,
    IntLiteral,
    SemanticIndent,
    BinaryNumber,
    RegexMatch,
}

/// Flat combinator IR node owned by `ParserEngine`.
pub struct ParserNode {
    kind: ParserKind,
    name: string = "",
    // Child parser IDs
    child_a: usize = 0,
    child_b: usize = 0,
    child_c: usize = 0,
    children_start: usize = 0,
    children_len: usize = 0,
    // Literal / sequence / pattern payloads
    text: string = "",
    byte_val: u8 = 0,
    token_tag: u32 = 0,
    seq: Seq = Seq{},
    // Repetition / container settings
    bounds: RepeatBounds = RepeatBounds{},
    container: ContainerKind = .List,
    // Label / recovery / recursion / pratt metadata
    label_cfg: LabelConfig = LabelConfig.expected(""),
    recovery_kind: RecoveryKind = .ViaParser,
    delim_open: u8 = '(',
    delim_close: u8 = ')',
    recursive_slot: usize = 0,
    pratt_ops_start: usize = 0,
    pratt_ops_len: usize = 0,
    // Text / numeric / constant metadata
    radix: u32 = 10,
    min_indent: usize = 0,
    const_val: ParseValue = .Unit,
    endian: BinaryEndian = .Big,
    num_kind: BinaryNumKind = .U32,
    // Callbacks
    map_cb: MapCallback? = null,
    map_with_cb: MapWithCallback? = null,
    try_map_cb: TryMapCallback? = null,
    filter_cb: FilterCallback? = null,
    validate_cb: ValidateCallback? = null,
    fold_cb: FoldCallback? = null,
    custom_cb: CustomCallback? = null,
    select_cb: SelectCallback? = null,
    map_ctx_cb: MapCtxCallback? = null,
    state_cb: StateCallback? = null,
    fallback_cb: RecoverFallbackCallback? = null,
}

/// Handle to a compiled parser node inside a `ParserEngine` with fluent combinator chaining.
pub struct Parser {
    engine: *ParserEngine!,
    id: usize,

    static fn init(engine: *ParserEngine!, id: usize): Parser {
        return Parser{ engine: engine, id: id };
    }

    fn getId(): usize {
        return _.id;
    }

    /// Parse a UTF-8 string input to completion (requires full consumption unless partial).
    fn parse(source: string): ParseResult! {
        return unsafe { _.engine.parseStr(_.id, source) };
    }

    /// Parse a UTF-8 string input with custom `ParserExtra` configuration.
    fn parseWithExtra(source: string, extra: ParserExtra): ParseResult! {
        return unsafe { _.engine.parseInput(_.id, Input.fromStr(source), extra) };
    }

    /// Parse a raw byte slice input.
    fn parseBytes(bytes: []const u8): ParseResult! {
        return unsafe { _.engine.parseInput(_.id, Input.fromBytes(bytes), ParserExtra.defaultExtra()) };
    }

    /// Parse any `Input` (string, bytes, token stream, mapped).
    fn parseInput(input: Input, extra: ParserExtra): ParseResult! {
        return unsafe { _.engine.parseInput(_.id, input, extra) };
    }

    /// Validate input in zero-output `Check` mode (mirrors `Parser::check`).
    fn check(source: string): ParseResult! {
        return unsafe { _.engine.checkInput(_.id, Input.fromStr(source), ParserExtra.defaultExtra()) };
    }

    // --- Fluent combinator methods mirroring `chumsky::Parser` ---

    fn map(cb: MapCallback): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .Map, name: "map", child_a: _.id, map_cb: cb }) };
        return Parser.init(_.engine, nid);
    }

    fn mapWith(cb: MapWithCallback): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .MapWith, name: "map_with", child_a: _.id, map_with_cb: cb }) };
        return Parser.init(_.engine, nid);
    }

    fn tryMap(cb: TryMapCallback): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .TryMap, name: "try_map", child_a: _.id, try_map_cb: cb }) };
        return Parser.init(_.engine, nid);
    }

    fn to(val: ParseValue): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .To, name: "to", child_a: _.id, const_val: val }) };
        return Parser.init(_.engine, nid);
    }

    fn ignored(): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .Ignored, name: "ignored", child_a: _.id }) };
        return Parser.init(_.engine, nid);
    }

    fn then(other: Parser): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .Then, name: "then", child_a: _.id, child_b: other.id }) };
        return Parser.init(_.engine, nid);
    }

    fn thenIgnore(other: Parser): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .ThenIgnore, name: "then_ignore", child_a: _.id, child_b: other.id }) };
        return Parser.init(_.engine, nid);
    }

    fn ignoreThen(other: Parser): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .IgnoreThen, name: "ignore_then", child_a: _.id, child_b: other.id }) };
        return Parser.init(_.engine, nid);
    }

    fn delimitedBy(open_p: Parser, close_p: Parser): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .DelimitedBy, name: "delimited_by", child_a: _.id, child_b: open_p.id, child_c: close_p.id }) };
        return Parser.init(_.engine, nid);
    }

    fn paddedBy(pad_p: Parser): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .PaddedBy, name: "padded_by", child_a: _.id, child_b: pad_p.id }) };
        return Parser.init(_.engine, nid);
    }

    fn padded(): Parser! {
        const ws = try unsafe { _.engine.addNode(ParserNode{ kind: .Whitespace, name: "whitespace" }) };
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .PaddedBy, name: "padded", child_a: _.id, child_b: ws }) };
        return Parser.init(_.engine, nid);
    }

    fn separatedBy(sep_p: Parser, bounds: RepeatBounds, container: ContainerKind): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{
            kind: .SeparatedBy,
            name: "separated_by",
            child_a: _.id,
            child_b: sep_p.id,
            bounds: bounds,
            container: container,
        }) };
        return Parser.init(_.engine, nid);
    }

    fn repeated(bounds: RepeatBounds, container: ContainerKind): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{
            kind: .Repeated,
            name: "repeated",
            child_a: _.id,
            bounds: bounds,
            container: container,
        }) };
        return Parser.init(_.engine, nid);
    }

    fn orElse(other: Parser): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .Or, name: "or", child_a: _.id, child_b: other.id }) };
        return Parser.init(_.engine, nid);
    }

    fn orNot(): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .OrNot, name: "or_not", child_a: _.id }) };
        return Parser.init(_.engine, nid);
    }

    fn andIs(other: Parser): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .AndIs, name: "and_is", child_a: _.id, child_b: other.id }) };
        return Parser.init(_.engine, nid);
    }

    fn notParser(): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .Not, name: "not", child_a: _.id }) };
        return Parser.init(_.engine, nid);
    }

    fn rewind(): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .Rewind, name: "rewind", child_a: _.id }) };
        return Parser.init(_.engine, nid);
    }

    fn filter(cb: FilterCallback): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .Filter, name: "filter", child_a: _.id, filter_cb: cb }) };
        return Parser.init(_.engine, nid);
    }

    fn validate(cb: ValidateCallback): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .Validate, name: "validate", child_a: _.id, validate_cb: cb }) };
        return Parser.init(_.engine, nid);
    }

    fn foldl(rhs: Parser, cb: FoldCallback): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .Foldl, name: "foldl", child_a: _.id, child_b: rhs.id, fold_cb: cb }) };
        return Parser.init(_.engine, nid);
    }

    fn foldr(lhs: Parser, cb: FoldCallback): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .Foldr, name: "foldr", child_a: lhs.id, child_b: _.id, fold_cb: cb }) };
        return Parser.init(_.engine, nid);
    }

    fn slice(): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .Slice, name: "slice", child_a: _.id }) };
        return Parser.init(_.engine, nid);
    }

    fn toSlice(): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .ToSlice, name: "to_slice", child_a: _.id }) };
        return Parser.init(_.engine, nid);
    }

    fn spanned(): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .Spanned, name: "spanned", child_a: _.id }) };
        return Parser.init(_.engine, nid);
    }

    fn labelled(label_name: string): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{
            kind: .Labelled,
            name: label_name,
            child_a: _.id,
            label_cfg: LabelConfig.expected(label_name),
        }) };
        return Parser.init(_.engine, nid);
    }

    fn asContext(label_name: string): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{
            kind: .Labelled,
            name: label_name,
            child_a: _.id,
            label_cfg: LabelConfig.expectedAndContext(label_name),
        }) };
        return Parser.init(_.engine, nid);
    }

    fn boxed(): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .Boxed, name: "boxed", child_a: _.id }) };
        return Parser.init(_.engine, nid);
    }

    fn memoised(): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .Memoised, name: "memoised", child_a: _.id }) };
        return Parser.init(_.engine, nid);
    }

    fn recoverVia(fallback_parser: Parser): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{
            kind: .RecoverWith,
            name: "recover_via",
            child_a: _.id,
            child_b: fallback_parser.id,
            recovery_kind: .ViaParser,
        }) };
        return Parser.init(_.engine, nid);
    }

    fn recoverSkipUntil(skip_p: Parser, until_p: Parser, fallback: RecoverFallbackCallback?): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{
            kind: .RecoverWith,
            name: "recover_skip_until",
            child_a: _.id,
            child_b: skip_p.id,
            child_c: until_p.id,
            recovery_kind: .SkipUntil,
            fallback_cb: fallback,
        }) };
        return Parser.init(_.engine, nid);
    }

    fn recoverSkipRetryUntil(skip_p: Parser, until_p: Parser): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{
            kind: .RecoverWith,
            name: "recover_skip_retry",
            child_a: _.id,
            child_b: skip_p.id,
            child_c: until_p.id,
            recovery_kind: .SkipThenRetryUntil,
        }) };
        return Parser.init(_.engine, nid);
    }

    fn recoverNestedDelims(open_b: u8, close_b: u8, fallback: RecoverFallbackCallback?): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{
            kind: .RecoverWith,
            name: "recover_nested_delimiters",
            child_a: _.id,
            recovery_kind: .NestedDelimiters,
            delim_open: open_b,
            delim_close: close_b,
            fallback_cb: fallback,
        }) };
        return Parser.init(_.engine, nid);
    }

    fn mapCtx(cb: MapCtxCallback): Parser! {
        const nid = try unsafe { _.engine.addNode(ParserNode{ kind: .MapCtx, name: "map_ctx", child_a: _.id, map_ctx_cb: cb }) };
        return Parser.init(_.engine, nid);
    }

    fn toDebugNode(alloc: std.mem.Allocator): DebugNode! {
        return unsafe { _.engine.buildDebugNode(alloc, _.id, 0) };
    }
}

/// Contiguous index slice `(start, len)` inside `ParserEngine` flat tables.
pub struct IndexRange {
    start: usize = 0,
    len: usize = 0,
}

/// Core parser combinator graph & virtual machine executing all `chumsky` parsers.
pub struct ParserEngine {
    alloc: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(ParserNode) = .empty,
    child_ids: std.ArrayListUnmanaged(usize) = .empty,
    recursive_targets: std.ArrayListUnmanaged(usize?) = .empty,
    pratt_ops: std.ArrayListUnmanaged(PrattOpEntry) = .empty,
    memo: MemoTable = MemoTable{},

    static fn init(alloc: std.mem.Allocator): ParserEngine {
        return ParserEngine{
            alloc: alloc,
            nodes: .empty,
            child_ids: .empty,
            recursive_targets: .empty,
            pratt_ops: .empty,
            memo: MemoTable.init(),
        };
    }

    fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            _.nodes.items[i].const_val.deinit(_.alloc);
        }
        _.nodes.deinit(_.alloc);
        _.child_ids.deinit(_.alloc);
        _.recursive_targets.deinit(_.alloc);
        _.pratt_ops.deinit(_.alloc);
        _.memo.deinit(_.alloc);
    }

    fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    fn addNode(*_, node: ParserNode): usize! {
        const id = _.nodes.items.len;
        try _.nodes.append(_.alloc, node);
        return id;
    }

    fn appendChildIds(*_, ids: []const usize): IndexRange! {
        const start = _.child_ids.items.len;
        try _.child_ids.appendSlice(_.alloc, ids);
        return IndexRange{ start: start, len: ids.len };
    }

    fn appendPrattOps(*_, ops: []const PrattOpEntry): IndexRange! {
        const start = _.pratt_ops.items.len;
        try _.pratt_ops.appendSlice(_.alloc, ops);
        return IndexRange{ start: start, len: ops.len };
    }

    fn allocRecursiveSlot(*_): usize! {
        const slot = _.recursive_targets.items.len;
        try _.recursive_targets.append(_.alloc, null);
        return slot;
    }

    fn defineRecursiveSlot(*_, slot: usize, target_id: usize) {
        if (slot < _.recursive_targets.items.len) {
            _.recursive_targets.items[slot] = target_id;
        }
    }

    fn parserOf(*_, id: usize): Parser {
        return Parser.init(unsafe { _ as *ParserEngine! }, id);
    }

    // --- Top-level execution entry points ---

    fn parseStr(*_, root_id: usize, source: string): ParseResult! {
        return _.parseInput(root_id, Input.fromStr(source), ParserExtra.defaultExtra());
    }

    fn parseInput(*_, root_id: usize, input: Input, extra: ParserExtra): ParseResult! {
        _.memo.clear(_.alloc);
        let inp = InputRef.init(_.alloc, input, extra);
        defer inp.deinit();
        inp.mode = .Emit;
        return _.finishParse(root_id, *inp);
    }

    fn checkInput(*_, root_id: usize, input: Input, extra: ParserExtra): ParseResult! {
        _.memo.clear(_.alloc);
        let inp = InputRef.init(_.alloc, input, extra);
        defer inp.deinit();
        inp.mode = .Check;
        return _.finishParse(root_id, *inp);
    }

    fn finishParse(*_, root_id: usize, inp: *InputRef): ParseResult! {
        const res_opt = try _.evalNode(root_id, inp);
        let out_val: ParseValue? = res_opt;
        if (!inp.isAtEnd()) {
            if (*v := out_val) {
                // Trailing unconsumed input: record expected EOI error (chumsky `parse` semantics)
                try inp.addExpectedError(RichPattern.endOfInput());
                v.deinit(_.alloc);
                out_val = null;
            }
        }
        let errs: std.ArrayListUnmanaged(Rich) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < errs.items.len) : (k += 1) {
                errs.items[k].deinit(_.alloc);
            }
            errs.deinit(_.alloc);
        }
        // Transfer emitted errors
        let i: usize = 0;
        while (i < inp.errors.items.items.len) : (i += 1) {
            try errs.append(_.alloc, try inp.errors.items.items[i].clone(_.alloc));
        }
        // If failed with no explicit emitted error, attach alt_error
        if (out_val == null && errs.items.len == 0) {
            if (alt := inp.errors.takeAlt()) {
                try errs.append(_.alloc, alt);
            } else {
                const sp = inp.currentTokenSpan();
                try errs.append(_.alloc, Rich.custom(sp, "parse failed"));
            }
        }
        return ParseResult{
            output: out_val,
            errors: errs,
        };
    }

    /// Execute a single parser node without requiring EOF (useful for partial / incremental parsing).
    fn evalNode(*_, node_id: usize, inp: *InputRef): ParseValue?! {
        if (node_id >= _.nodes.items.len) return null;
        if (inp.recursion_depth >= inp.extra.max_recursion_depth) {
            try inp.emitCustomError(inp.currentTokenSpan(), "maximum recursion depth exceeded");
            return null;
        }
        const node = _.nodes.items[node_id];
        const start_offset = inp.offset();

        if (inp.trace.enabled) {
            try inp.trace.record(_.alloc, TraceEvent.enter(node_id, node.name, inp.recursion_depth, start_offset));
        }

        // Packrat memoization lookup
        const use_memo = (node.kind == .Memoised) || inp.extra.enable_memo;
        if (use_memo && node.kind == .Memoised) {
            if (cached := _.memo.lookup(node_id, start_offset)) {
                if (inp.trace.enabled) {
                    try inp.trace.record(_.alloc, TraceEvent.memoHit(node_id, node.name, inp.recursion_depth, start_offset));
                }
                if (!cached.succeeded) return null;
                inp.cursor.offset = cached.end_offset;
                inp.cursor.token_index = cached.end_offset;
                return try cached.value.clone(_.alloc);
            }
        }

        inp.recursion_depth += 1;
        defer {
            inp.recursion_depth -= 1;
        }

        const result = try _.evalNodeInner(node_id, node, inp);

        if (node.kind == .Memoised) {
            if (val := result) {
                try _.memo.store(_.alloc, node_id, start_offset, true, inp.offset(), val);
            } else {
                try _.memo.store(_.alloc, node_id, start_offset, false, start_offset, .Unit);
            }
        }

        if (inp.trace.enabled) {
            if (result != null) {
                try inp.trace.record(_.alloc, TraceEvent.exitOk(node_id, node.name, inp.recursion_depth, SimpleSpan.new(start_offset, inp.offset())));
            } else {
                try inp.trace.record(_.alloc, TraceEvent.exitErr(node_id, node.name, inp.recursion_depth, inp.offset()));
            }
        }
        return result;
    }

    fn evalNodeInner(*_, node_id: usize, node: ParserNode, inp: *InputRef): ParseValue?! {
        * = node_id;
        return switch (node.kind) {
            .End => {
                if (inp.isAtEnd()) return .Unit;
                try inp.addExpectedError(RichPattern.endOfInput());
                return null;
            },
            .Empty => .Unit,
            .Todo => @panic("chumsky: reached unimplemented todo() parser"),
            .Any => {
                if (inp.input.kind == .SpannedTokens) {
                    if (tok := inp.nextToken()) {
                        return if (inp.mode == .Check) .Unit else .Str(tok.text);
                    }
                    try inp.addExpectedError(RichPattern.somethingElse());
                    return null;
                }
                if (inp.input.kind == .Str) {
                    const ch_opt = try inp.nextChar();
                    if (ch := ch_opt) {
                        return if (inp.mode == .Check) .Unit else .Char(ch);
                    }
                    try inp.addExpectedError(RichPattern.somethingElse());
                    return null;
                }
                const b_opt = try inp.nextByte();
                if (b := b_opt) {
                    return if (inp.mode == .Check) .Unit else .Byte(b);
                }
                try inp.addExpectedError(RichPattern.somethingElse());
                return null;
            },
            .JustByte => {
                if (b := inp.peekByte()) {
                    if (b == node.byte_val) {
                        * = try inp.nextByte();
                        return if (inp.mode == .Check) .Unit else .Byte(b);
                    }
                }
                try inp.addExpectedError(RichPattern.byte(node.byte_val));
                return null;
            },
            .JustBytes => {
                if (inp.input.kind == .SpannedTokens) {
                    if (tok := inp.peekToken()) {
                        if (bytesEq(tok.text, node.text)) {
                            * = inp.nextToken();
                            return if (inp.mode == .Check) .Unit else .Str(tok.text);
                        }
                    }
                    try inp.addExpectedError(RichPattern.token(node.text));
                    return null;
                }
                const rem = inp.remaining();
                if (startsWithBytes(rem, node.text)) {
                    const start_off = inp.offset();
                    inp.skip(node.text.len);
                    return if (inp.mode == .Check) .Unit else .Str(inp.input.slice(start_off, inp.offset()));
                }
                try inp.addExpectedError(RichPattern.token(node.text));
                return null;
            },
            .JustTokenTag => {
                if (tok := inp.peekToken()) {
                    if (tok.tag == node.token_tag) {
                        * = inp.nextToken();
                        return if (inp.mode == .Check) .Unit else .Str(tok.text);
                    }
                }
                try inp.addExpectedError(RichPattern.label(node.name));
                return null;
            },
            .OneOf => {
                if (inp.input.kind == .Str) {
                    if (ch := inp.peekChar()) {
                        if (node.seq.containsChar(ch)) {
                            * = try inp.nextChar();
                            return if (inp.mode == .Check) .Unit else .Char(ch);
                        }
                    }
                } else if (b := inp.peekByte()) {
                    if (node.seq.containsByte(b)) {
                        * = try inp.nextByte();
                        return if (inp.mode == .Check) .Unit else .Byte(b);
                    }
                }
                try inp.addExpectedError(RichPattern.label(if (node.name.len > 0) node.name else "one_of"));
                return null;
            },
            .NoneOf => {
                if (inp.input.kind == .Str) {
                    if (ch := inp.peekChar()) {
                        if (!node.seq.containsChar(ch)) {
                            * = try inp.nextChar();
                            return if (inp.mode == .Check) .Unit else .Char(ch);
                        }
                    }
                } else if (b := inp.peekByte()) {
                    if (!node.seq.containsByte(b)) {
                        * = try inp.nextByte();
                        return if (inp.mode == .Check) .Unit else .Byte(b);
                    }
                }
                try inp.addExpectedError(RichPattern.somethingElse());
                return null;
            },
            .Custom => {
                if (cb := node.custom_cb) {
                    const res = try cb(inp);
                    return res.val;
                }
                return null;
            },
            .Select => {
                if (cb := node.select_cb) {
                    const cp = try inp.save();
                    const ch_opt = try inp.nextChar();
                    if (ch := ch_opt) {
                        const res = try cb(_.alloc, ch);
                        if (mapped := res.val) {
                            return if (inp.mode == .Check) .Unit else mapped;
                        }
                    }
                    try inp.rewind(cp);
                }
                try inp.addExpectedError(RichPattern.somethingElse());
                return null;
            },
            .Choice => try _.evalChoice(node, inp),
            .Group => try _.evalGroup(node, inp),
            .MapCtx => {
                const prev_ctx = inp.extra.context_id;
                if (cb := node.map_ctx_cb) {
                    inp.extra.context_id = cb(prev_ctx);
                }
                defer {
                    inp.extra.context_id = prev_ctx;
                }
                return try _.evalNode(node.child_a, inp);
            },
            .SetState => {
                if (cb := node.state_cb) {
                    inp.state.int_val = cb(inp.state.int_val);
                }
                return .Unit;
            },
            .Map => {
                const v_opt = try _.evalNode(node.child_a, inp);
                if (v := v_opt) {
                    if (inp.mode == .Check) return .Unit;
                    if (cb := node.map_cb) {
                        return try cb(_.alloc, v);
                    }
                    return v;
                }
                return null;
            },
            .MapWith => {
                const start_c = inp.cursor;
                const v_opt = try _.evalNode(node.child_a, inp);
                if (v := v_opt) {
                    if (inp.mode == .Check) return .Unit;
                    if (cb := node.map_with_cb) {
                        const extra = inp.makeMapExtra(start_c);
                        return try cb(_.alloc, v, extra);
                    }
                    return v;
                }
                return null;
            },
            .TryMap => {
                const start_c = inp.cursor;
                const cp = try inp.save();
                const v_opt = try _.evalNode(node.child_a, inp);
                if (v := v_opt) {
                    if (cb := node.try_map_cb) {
                        const sp = inp.spanSince(start_c);
                        const res = try cb(_.alloc, v, sp);
                        if (ok_v := res.val) {
                            return if (inp.mode == .Check) .Unit else ok_v;
                        }
                        try inp.emitCustomError(sp, "try_map failed");
                        try inp.rewind(cp);
                        return null;
                    }
                    return v;
                }
                return null;
            },
            .To => {
                const v_opt = try _.evalNode(node.child_a, inp);
                if (v := v_opt) {
                    let tmp = v;
                    tmp.deinit(_.alloc);
                    if (inp.mode == .Check) return .Unit;
                    return try node.const_val.clone(_.alloc);
                }
                return null;
            },
            .Ignored => {
                const prev_mode = inp.mode;
                inp.mode = .Check;
                defer {
                    inp.mode = prev_mode;
                }
                const v_opt = try _.evalNode(node.child_a, inp);
                if (v := v_opt) {
                    let tmp = v;
                    tmp.deinit(_.alloc);
                    return .Unit;
                }
                return null;
            },
            .Filter => {
                const cp = try inp.save();
                const v_opt = try _.evalNode(node.child_a, inp);
                if (v := v_opt) {
                    if (cb := node.filter_cb) {
                        if (cb(v)) return v;
                        let tmp = v;
                        tmp.deinit(_.alloc);
                        try inp.rewind(cp);
                        try inp.addExpectedError(RichPattern.somethingElse());
                        return null;
                    }
                    return v;
                }
                return null;
            },
            .Validate => {
                const start_c = inp.cursor;
                const v_opt = try _.evalNode(node.child_a, inp);
                if (v := v_opt) {
                    if (cb := node.validate_cb) {
                        const extra = inp.makeMapExtra(start_c);
                        const emitter = Emitter.init(_.alloc, unsafe { *inp.errors! });
                        return try cb(_.alloc, v, extra, emitter);
                    }
                    return v;
                }
                return null;
            },
            .Slice => {
                const start_c = inp.cursor;
                const v_opt = try _.evalNode(node.child_a, inp);
                if (v := v_opt) {
                    let tmp = v;
                    tmp.deinit(_.alloc);
                    if (inp.mode == .Check) return .Unit;
                    return .Str(inp.sliceSince(start_c));
                }
                return null;
            },
            .ToSlice => {
                const start_c = inp.cursor;
                const v_opt = try _.evalNode(node.child_a, inp);
                if (v := v_opt) {
                    if (inp.mode == .Check) {
                        let tmp = v;
                        tmp.deinit(_.alloc);
                        return .Unit;
                    }
                    return try ParseValue.makePair(_.alloc, v, .Str(inp.sliceSince(start_c)));
                }
                return null;
            },
            .Spanned => {
                const start_c = inp.cursor;
                const v_opt = try _.evalNode(node.child_a, inp);
                if (v := v_opt) {
                    if (inp.mode == .Check) {
                        let tmp = v;
                        tmp.deinit(_.alloc);
                        return .Unit;
                    }
                    return try ParseValue.makeSpanned(_.alloc, v, inp.spanSince(start_c));
                }
                return null;
            },
            .Foldl => try _.evalFoldl(node, inp),
            .Foldr => try _.evalFoldr(node, inp),
            .Then => try _.evalThen(node, inp),
            .ThenIgnore => try _.evalThenIgnore(node, inp),
            .IgnoreThen => try _.evalIgnoreThen(node, inp),
            .DelimitedBy => try _.evalDelimitedBy(node, inp),
            .PaddedBy => try _.evalPaddedBy(node, inp),
            .SeparatedBy => try _.evalSeparatedBy(node, inp),
            .Repeated => try _.evalRepeated(node, inp),
            .Or => try _.evalOr(node, inp),
            .OrNot => try _.evalOrNot(node, inp),
            .AndIs => try _.evalAndIs(node, inp),
            .Not => try _.evalNot(node, inp),
            .Rewind => {
                const cp = try inp.save();
                const v_opt = try _.evalNode(node.child_a, inp);
                if (v := v_opt) {
                    inp.rewindCursorOnly(cp);
                    return v;
                }
                try inp.rewind(cp);
                return null;
            },
            .Labelled => try _.evalLabelled(node, inp),
            .Boxed => try _.evalNode(node.child_a, inp),
            .Memoised => try _.evalNode(node.child_a, inp),
            .RecoverWith => try _.evalRecoverWith(node, inp),
            .RecursiveRef => try _.evalRecursiveRef(node, inp),
            .Pratt => try _.evalPratt(node, inp, 0),
            .Whitespace => try _.evalWhitespace(inp, false),
            .InlineWhitespace => try _.evalWhitespace(inp, true),
            .Newline => try _.evalNewline(inp),
            .AsciiIdent => try _.evalAsciiIdent(inp),
            .UnicodeIdent => try _.evalUnicodeIdent(inp),
            .Keyword => try _.evalKeyword(node.text, inp),
            .Digits => try _.evalDigits(node.radix, node.bounds, inp),
            .IntLiteral => try _.evalIntLiteral(node.radix, inp),
            .SemanticIndent => try _.evalSemanticIndent(node.min_indent, inp),
            .BinaryNumber => try _.evalBinaryNumber(node.endian, node.num_kind, inp),
            .RegexMatch => try _.evalSimpleRegex(node.text, inp),
        };
    }

    // --- Helper evaluators for composite nodes ---

    fn evalRecursiveRef(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        if (node.recursive_slot < _.recursive_targets.items.len) {
            if (target := _.recursive_targets.items[node.recursive_slot]) {
                return try _.evalNode(target, inp);
            }
        }
        @panic("chumsky: recursive parser slot used before define()");
    }

    fn evalChoice(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        let i: usize = 0;
        while (i < node.children_len) : (i += 1) {
            const cid = _.child_ids.items[node.children_start + i];
            const res = try _.evalNode(cid, inp);
            if (res != null) return res;
            try inp.rewind(cp);
        }
        return null;
    }

    fn evalGroup(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        let acc = try ContainerAccumulator.withCapacity(_.alloc, .List, node.children_len);
        errdefer acc.deinit(_.alloc);
        let i: usize = 0;
        while (i < node.children_len) : (i += 1) {
            const cid = _.child_ids.items[node.children_start + i];
            const res = try _.evalNode(cid, inp);
            if (val := res) {
                try acc.push(_.alloc, val);
            } else {
                acc.deinit(_.alloc);
                try inp.rewind(cp);
                return null;
            }
        }
        return try acc.finish(_.alloc);
    }

    fn evalThen(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        const a_opt = try _.evalNode(node.child_a, inp);
        if (a := a_opt) {
            const b_opt = try _.evalNode(node.child_b, inp);
            if (b := b_opt) {
                if (inp.mode == .Check) {
                    let ta = a;
                    let tb = b;
                    ta.deinit(_.alloc);
                    tb.deinit(_.alloc);
                    return .Unit;
                }
                return try ParseValue.makePair(_.alloc, a, b);
            }
            let ta = a;
            ta.deinit(_.alloc);
        }
        try inp.rewind(cp);
        return null;
    }

    fn evalThenIgnore(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        const a_opt = try _.evalNode(node.child_a, inp);
        if (a := a_opt) {
            const prev_mode = inp.mode;
            inp.mode = .Check;
            const b_opt = try _.evalNode(node.child_b, inp);
            inp.mode = prev_mode;
            if (b := b_opt) {
                let tb = b;
                tb.deinit(_.alloc);
                return a;
            }
            let ta = a;
            ta.deinit(_.alloc);
        }
        try inp.rewind(cp);
        return null;
    }

    fn evalIgnoreThen(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        const prev_mode = inp.mode;
        inp.mode = .Check;
        const a_opt = try _.evalNode(node.child_a, inp);
        inp.mode = prev_mode;
        if (a := a_opt) {
            let ta = a;
            ta.deinit(_.alloc);
            const b_opt = try _.evalNode(node.child_b, inp);
            if (b_opt != null) return b_opt;
        }
        try inp.rewind(cp);
        return null;
    }

    fn evalDelimitedBy(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        const open_opt = try _.evalNode(node.child_b, inp);
        if (ov := open_opt) {
            let to = ov;
            to.deinit(_.alloc);
            const inner_opt = try _.evalNode(node.child_a, inp);
            if (iv := inner_opt) {
                const close_opt = try _.evalNode(node.child_c, inp);
                if (cv := close_opt) {
                    let tc = cv;
                    tc.deinit(_.alloc);
                    return iv;
                }
                let ti = iv;
                ti.deinit(_.alloc);
            }
        }
        try inp.rewind(cp);
        return null;
    }

    fn evalPaddedBy(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        const p1 = try _.evalNode(node.child_b, inp);
        if (v1 := p1) {
            let t1 = v1;
            t1.deinit(_.alloc);
            const inner_opt = try _.evalNode(node.child_a, inp);
            if (iv := inner_opt) {
                const p2 = try _.evalNode(node.child_b, inp);
                if (v2 := p2) {
                    let t2 = v2;
                    t2.deinit(_.alloc);
                    return iv;
                }
                let ti = iv;
                ti.deinit(_.alloc);
            }
        }
        try inp.rewind(cp);
        return null;
    }

    fn evalRepeated(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const start_cp = try inp.save();
        let acc = ContainerAccumulator.init(if (inp.mode == .Check) .Discard else node.container);
        errdefer acc.deinit(_.alloc);
        let count: usize = 0;
        while (!node.bounds.hasReachedMax(count)) {
            const iter_cp = try inp.save();
            const before_off = inp.offset();
            const item_opt = try _.evalNode(node.child_a, inp);
            if (item := item_opt) {
                try acc.push(_.alloc, item);
                count += 1;
                // Guard against infinite zero-width loop when unbounded
                if (inp.offset() == before_off && node.bounds.max == null && count >= node.bounds.min) {
                    break;
                }
            } else {
                try inp.rewind(iter_cp);
                break;
            }
        }
        if (!node.bounds.satisfiesMin(count)) {
            acc.deinit(_.alloc);
            try inp.rewind(start_cp);
            return null;
        }
        return try acc.finish(_.alloc);
    }

    fn evalSeparatedBy(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const start_cp = try inp.save();
        let acc = ContainerAccumulator.init(if (inp.mode == .Check) .Discard else node.container);
        errdefer acc.deinit(_.alloc);
        let count: usize = 0;

        if (node.bounds.allow_leading) {
            const lead_cp = try inp.save();
            if (lv := try _.evalNode(node.child_b, inp)) {
                let tl = lv;
                tl.deinit(_.alloc);
            } else {
                try inp.rewind(lead_cp);
            }
        }

        while (!node.bounds.hasReachedMax(count)) {
            if (count > 0) {
                const sep_cp = try inp.save();
                if (sv := try _.evalNode(node.child_b, inp)) {
                    let ts = sv;
                    ts.deinit(_.alloc);
                } else {
                    try inp.rewind(sep_cp);
                    break;
                }
            }
            const item_cp = try inp.save();
            const item_opt = try _.evalNode(node.child_a, inp);
            if (item := item_opt) {
                try acc.push(_.alloc, item);
                count += 1;
            } else {
                try inp.rewind(item_cp);
                if (count > 0 && !node.bounds.allow_trailing) {
                    // Trailing separator disallowed: rewind before separator? Keep minimal error behavior
                    acc.deinit(_.alloc);
                    try inp.rewind(start_cp);
                    return null;
                }
                break;
            }
        }

        if (count > 0 && node.bounds.allow_trailing) {
            const trail_cp = try inp.save();
            if (tv := try _.evalNode(node.child_b, inp)) {
                let tt = tv;
                tt.deinit(_.alloc);
            } else {
                try inp.rewind(trail_cp);
            }
        }

        if (!node.bounds.satisfiesMin(count)) {
            acc.deinit(_.alloc);
            try inp.rewind(start_cp);
            return null;
        }
        return try acc.finish(_.alloc);
    }

    fn evalOr(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        if (a := try _.evalNode(node.child_a, inp)) {
            return a;
        }
        try inp.rewind(cp);
        return try _.evalNode(node.child_b, inp);
    }

    fn evalOrNot(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        if (a := try _.evalNode(node.child_a, inp)) {
            if (inp.mode == .Check) {
                let ta = a;
                ta.deinit(_.alloc);
                return .Unit;
            }
            return try ParseValue.makeOptional(_.alloc, a);
        }
        try inp.rewind(cp);
        return if (inp.mode == .Check) .Unit else .Optional(null);
    }

    fn evalAndIs(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        const a_opt = try _.evalNode(node.child_a, inp);
        if (a := a_opt) {
            const after_a = inp.cursor;
            inp.rewindCursorOnly(cp);
            const b_opt = try _.evalNode(node.child_b, inp);
            if (b := b_opt) {
                let tb = b;
                tb.deinit(_.alloc);
                inp.cursor = after_a;
                return a;
            }
            let ta = a;
            ta.deinit(_.alloc);
        }
        try inp.rewind(cp);
        return null;
    }

    fn evalNot(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        const prev_mode = inp.mode;
        inp.mode = .Check;
        const res = try _.evalNode(node.child_a, inp);
        inp.mode = prev_mode;
        try inp.rewind(cp);
        if (r := res) {
            let tr = r;
            tr.deinit(_.alloc);
            try inp.addExpectedError(RichPattern.somethingElse());
            return null;
        }
        return .Unit;
    }

    fn evalFoldl(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const start_cp = try inp.save();
        const init_opt = try _.evalNode(node.child_a, inp);
        if (init_v := init_opt) {
            let acc = init_v;
            while (true) {
                const iter_cp = try inp.save();
                const rhs_opt = try _.evalNode(node.child_b, inp);
                if (rhs_v := rhs_opt) {
                    if (cb := node.fold_cb) {
                        acc = try cb(_.alloc, acc, rhs_v);
                    } else {
                        acc = try ParseValue.makePair(_.alloc, acc, rhs_v);
                    }
                } else {
                    try inp.rewind(iter_cp);
                    break;
                }
            }
            return acc;
        }
        try inp.rewind(start_cp);
        return null;
    }

    fn evalFoldr(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const start_cp = try inp.save();
        let prefixes: std.ArrayListUnmanaged(ParseValue) = .empty;
        defer {
            let k: usize = 0;
            while (k < prefixes.items.len) : (k += 1) {
                prefixes.items[k].deinit(_.alloc);
            }
            prefixes.deinit(_.alloc);
        }
        while (true) {
            const iter_cp = try inp.save();
            const before = inp.offset();
            const p_opt = try _.evalNode(node.child_a, inp);
            if (pv := p_opt) {
                try prefixes.append(_.alloc, pv);
                if (inp.offset() == before) break;
            } else {
                try inp.rewind(iter_cp);
                break;
            }
        }
        const base_opt = try _.evalNode(node.child_b, inp);
        if (base_v := base_opt) {
            let acc = base_v;
            while (prefixes.items.len > 0) {
                const lhs = prefixes.pop().?;
                if (cb := node.fold_cb) {
                    acc = try cb(_.alloc, lhs, acc);
                } else {
                    acc = try ParseValue.makePair(_.alloc, lhs, acc);
                }
            }
            return acc;
        }
        try inp.rewind(start_cp);
        return null;
    }

    fn evalLabelled(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const start_off = inp.offset();
        try inp.labels.push(_.alloc, node.label_cfg, start_off, inp.extra.context_id);
        const res = try _.evalNode(node.child_a, inp);
        * = inp.labels.pop();
        if (res == null) {
            if (*alt := inp.errors.alt_error) {
                const sp = SimpleSpan.init(inp.extra.context_id, start_off, inp.offset());
                try node.label_cfg.applyToError(_.alloc, *alt, sp);
            }
        }
        return res;
    }

    fn evalRecoverWith(*_, node: ParserNode, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        if (ok_v := try _.evalNode(node.child_a, inp)) {
            return ok_v;
        }
        if (!inp.extra.enable_recovery) {
            try inp.rewind(cp);
            return null;
        }
        // Emit the failure error before attempting recovery
        const saved_alt = inp.errors.takeAlt();
        try inp.rewind(cp);
        if (alt := saved_alt) {
            let mut_alt = alt;
            try inp.errors.emit(_.alloc, *mut_alt);
        } else {
            try inp.emitCustomError(inp.currentTokenSpan(), "syntax error (recovered)");
        }

        const rec_start = inp.offset();
        switch (node.recovery_kind) {
            .ViaParser => {
                const r = try _.evalNode(node.child_b, inp);
                if (r != null && inp.trace.enabled) {
                    try inp.trace.record(_.alloc, TraceEvent.recover(node.child_a, node.name, inp.recursion_depth, SimpleSpan.new(rec_start, inp.offset())));
                }
                return r;
            },
            .SkipUntil => {
                while (!inp.isAtEnd()) {
                    const u_cp = try inp.save();
                    if (uv := try _.evalNode(node.child_c, inp)) {
                        let tu = uv;
                        tu.deinit(_.alloc);
                        try inp.rewind(u_cp);
                        break;
                    }
                    try inp.rewind(u_cp);
                    const s_cp = try inp.save();
                    const before = inp.offset();
                    if (sv := try _.evalNode(node.child_b, inp)) {
                        let ts = sv;
                        ts.deinit(_.alloc);
                        if (inp.offset() == before) inp.skip(1);
                    } else {
                        try inp.rewind(s_cp);
                        inp.skip(1);
                    }
                }
                const sp = SimpleSpan.init(inp.extra.context_id, rec_start, inp.offset());
                if (fb := node.fallback_cb) {
                    return try fb(_.alloc, sp);
                }
                return .ErrorPlaceholder("recovered");
            },
            .SkipThenRetryUntil => {
                while (!inp.isAtEnd()) {
                    const u_cp = try inp.save();
                    if (uv := try _.evalNode(node.child_c, inp)) {
                        let tu = uv;
                        tu.deinit(_.alloc);
                        try inp.rewind(u_cp);
                        return null;
                    }
                    try inp.rewind(u_cp);
                    const s_cp = try inp.save();
                    const before = inp.offset();
                    if (sv := try _.evalNode(node.child_b, inp)) {
                        let ts = sv;
                        ts.deinit(_.alloc);
                        if (inp.offset() == before) inp.skip(1);
                    } else {
                        try inp.rewind(s_cp);
                        inp.skip(1);
                    }
                    const retry_cp = try inp.save();
                    if (rv := try _.evalNode(node.child_a, inp)) {
                        return rv;
                    }
                    try inp.rewind(retry_cp);
                }
                return null;
            },
            .NestedDelimiters => {
                let depth: usize = 0;
                if (b := inp.peekByte()) {
                    if (b == node.delim_open) {
                        * = try inp.nextByte();
                        depth = 1;
                    }
                }
                if (depth == 0) return null;
                while (!inp.isAtEnd() && depth > 0) {
                    if (b := try inp.nextByte()) {
                        if (b == node.delim_open) {
                            depth += 1;
                        } else if (b == node.delim_close) {
                            depth -= 1;
                        }
                    }
                }
                const sp = SimpleSpan.init(inp.extra.context_id, rec_start, inp.offset());
                if (fb := node.fallback_cb) {
                    return try fb(_.alloc, sp);
                }
                return .ErrorPlaceholder("nested_delimiters");
            },
        }
    }

    fn evalPratt(*_, node: ParserNode, inp: *InputRef, min_bp: u16): ParseValue?! {
        const ops = _.pratt_ops.items[node.pratt_ops_start .. node.pratt_ops_start + node.pratt_ops_len];
        // 1. Parse prefix operator or atom
        let lhs_opt: ParseValue? = null;
        let i: usize = 0;
        while (i < ops.len) : (i += 1) {
            const op = ops[i];
            if (op.kind != .Prefix) continue;
            const op_cp = try inp.save();
            if (op_val := try _.evalNode(op.op_parser_id, inp)) {
                const rhs_opt = try _.evalPratt(node, inp, op.precedence);
                if (rhs_v := rhs_opt) {
                    if (cb := op.unary_cb) {
                        lhs_opt = try cb(_.alloc, op_val, rhs_v);
                    } else {
                        const pair_arr: [2]ParseValue = [op_val, rhs_v];
                        lhs_opt = try ParseValue.makeTagged(_.alloc, if (op.tag.len > 0) op.tag else "prefix", pair_arr[0..2]);
                    }
                    break;
                }
                let to = op_val;
                to.deinit(_.alloc);
                try inp.rewind(op_cp);
            } else {
                try inp.rewind(op_cp);
            }
        }
        if (lhs_opt == null) {
            lhs_opt = try _.evalNode(node.child_a, inp);
        }
        let lhs = lhs_opt ?? return null;

        // 2. Pratt climbing loop for postfix & infix operators
        while (true) {
            let matched_op = false;
            // Postfix operators first
            let j: usize = 0;
            while (j < ops.len) : (j += 1) {
                const op = ops[j];
                if (op.kind != .Postfix) continue;
                if (op.precedence < min_bp) continue;
                const op_cp = try inp.save();
                if (op_val := try _.evalNode(op.op_parser_id, inp)) {
                    if (cb := op.unary_cb) {
                        lhs = try cb(_.alloc, lhs, op_val);
                    } else {
                        const pair_arr: [2]ParseValue = [lhs, op_val];
                        lhs = try ParseValue.makeTagged(_.alloc, if (op.tag.len > 0) op.tag else "postfix", pair_arr[0..2]);
                    }
                    matched_op = true;
                    break;
                }
                try inp.rewind(op_cp);
            }
            if (matched_op) continue;

            // Infix operators
            let k: usize = 0;
            while (k < ops.len) : (k += 1) {
                const op = ops[k];
                if (op.kind != .InfixLeft && op.kind != .InfixRight && op.kind != .InfixNone) continue;
                if (op.precedence < min_bp) continue;
                const op_cp = try inp.save();
                if (op_val := try _.evalNode(op.op_parser_id, inp)) {
                    const next_min: u16 = switch (op.kind) {
                        .InfixLeft => op.precedence +| 1,
                        .InfixRight => op.precedence,
                        .InfixNone => op.precedence +| 1,
                        else => op.precedence +| 1,
                    };
                    const rhs_opt = try _.evalPratt(node, inp, next_min);
                    if (rhs_v := rhs_opt) {
                        if (cb := op.infix_cb) {
                            lhs = try cb(_.alloc, lhs, op_val, rhs_v);
                        } else {
                            const tri: [3]ParseValue = [lhs, op_val, rhs_v];
                            lhs = try ParseValue.makeTagged(_.alloc, if (op.tag.len > 0) op.tag else "infix", tri[0..3]);
                        }
                        matched_op = true;
                        break;
                    }
                    let to = op_val;
                    to.deinit(_.alloc);
                    try inp.rewind(op_cp);
                } else {
                    try inp.rewind(op_cp);
                }
            }
            if (!matched_op) break;
        }
        return lhs;
    }

    // --- Built-in text, binary number, and regex evaluators ---

    fn evalWhitespace(*_, inp: *InputRef, inline_only: bool): ParseValue?! {
        while (b := inp.peekByte()) {
            const ok = if (inline_only) (b == ' ' || b == '\t') else isSpace(b);
            if (!ok) break;
            * = try inp.nextByte();
        }
        return .Unit;
    }

    fn evalNewline(*_, inp: *InputRef): ParseValue?! {
        if (b := inp.peekByte()) {
            if (b == '\r') {
                * = try inp.nextByte();
                if (b2 := inp.peekByte()) {
                    if (b2 == '\n') {
                        * = try inp.nextByte();
                    }
                }
                return .Unit;
            }
            if (b == '\n') {
                * = try inp.nextByte();
                return .Unit;
            }
        }
        try inp.addExpectedError(RichPattern.label("newline"));
        return null;
    }

    fn evalAsciiIdent(*_, inp: *InputRef): ParseValue?! {
        const start_c = inp.cursor;
        if (b := inp.peekByte()) {
            if (isAlpha(b) || b == '_') {
                * = try inp.nextByte();
                while (b2 := inp.peekByte()) {
                    if (isAlnum(b2) || b2 == '_') {
                        * = try inp.nextByte();
                    } else {
                        break;
                    }
                }
                return if (inp.mode == .Check) .Unit else .Str(inp.sliceSince(start_c));
            }
        }
        try inp.addExpectedError(RichPattern.label("identifier"));
        return null;
    }

    fn evalUnicodeIdent(*_, inp: *InputRef): ParseValue?! {
        const start_c = inp.cursor;
        if (cp := inp.peekChar()) {
            const valid_start = (cp < 0x80 && (isAlpha(cp as u8) || cp == '_')) || (cp >= 0x80 && cp != 0xFFFD);
            if (valid_start) {
                * = try inp.nextChar();
                while (cp2 := inp.peekChar()) {
                    const valid_cont = (cp2 < 0x80 && (isAlnum(cp2 as u8) || cp2 == '_')) || (cp2 >= 0x80 && cp2 != 0xFFFD);
                    if (valid_cont) {
                        * = try inp.nextChar();
                    } else {
                        break;
                    }
                }
                return if (inp.mode == .Check) .Unit else .Str(inp.sliceSince(start_c));
            }
        }
        try inp.addExpectedError(RichPattern.label("unicode identifier"));
        return null;
    }

    fn evalKeyword(*_, kw: string, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        const id_opt = try _.evalAsciiIdent(inp);
        if (id_val := id_opt) {
            if (s := id_val.asStr()) {
                if (bytesEq(s, kw)) {
                    return if (inp.mode == .Check) .Unit else .Str(s);
                }
            }
        }
        try inp.rewind(cp);
        try inp.addExpectedError(RichPattern.identifier(kw));
        return null;
    }

    fn evalDigits(*_, radix: u32, bounds: RepeatBounds, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        const start_c = inp.cursor;
        let count: usize = 0;
        while (!bounds.hasReachedMax(count)) {
            if (b := inp.peekByte()) {
                if (isDigitInRadix(b, radix)) {
                    * = try inp.nextByte();
                    count += 1;
                    continue;
                }
            }
            break;
        }
        if (!bounds.satisfiesMin(count)) {
            try inp.rewind(cp);
            try inp.addExpectedError(RichPattern.label("digit"));
            return null;
        }
        return if (inp.mode == .Check) .Unit else .Str(inp.sliceSince(start_c));
    }

    fn evalIntLiteral(*_, radix: u32, inp: *InputRef): ParseValue?! {
        const start_c = inp.cursor;
        if (b := inp.peekByte()) {
            if (b == '0') {
                * = try inp.nextByte();
                return if (inp.mode == .Check) .Unit else .Str(inp.sliceSince(start_c));
            }
            if (isNonZeroDigitInRadix(b, radix)) {
                * = try inp.nextByte();
                while (b2 := inp.peekByte()) {
                    if (isDigitInRadix(b2, radix)) {
                        * = try inp.nextByte();
                    } else {
                        break;
                    }
                }
                return if (inp.mode == .Check) .Unit else .Str(inp.sliceSince(start_c));
            }
        }
        try inp.addExpectedError(RichPattern.label("integer"));
        return null;
    }

    fn evalSemanticIndent(*_, min_indent: usize, inp: *InputRef): ParseValue?! {
        const cp = try inp.save();
        let spaces: usize = 0;
        while (b := inp.peekByte()) {
            if (b == ' ') {
                * = try inp.nextByte();
                spaces += 1;
            } else if (b == '\t') {
                * = try inp.nextByte();
                spaces += 4;
            } else {
                break;
            }
        }
        if (spaces < min_indent) {
            try inp.rewind(cp);
            try inp.addExpectedError(RichPattern.label("indentation"));
            return null;
        }
        inp.state.indent_level = spaces;
        return .UInt(u64(spaces));
    }

    fn evalBinaryNumber(*_, endian: BinaryEndian, num_kind: BinaryNumKind, inp: *InputRef): ParseValue?! {
        const width: usize = switch (num_kind) {
            .U8, .I8 => 1,
            .U16, .I16 => 2,
            .U32, .I32, .F32 => 4,
            .U64, .I64, .F64 => 8,
        };
        if (inp.remainingLen() < width) {
            try inp.addExpectedError(RichPattern.label("number"));
            return null;
        }
        const slice = inp.remaining()[0..width];
        inp.skip(width);
        if (inp.mode == .Check) return .Unit;
        const is_be = (endian == .Big);
        return switch (num_kind) {
            .U8 => .UInt(u64(slice[0])),
            .I8 => .Int(i64(@as(i8, @bitCast(slice[0])))),
            .U16 => .UInt(u64(readU16(slice, is_be))),
            .I16 => .Int(i64(@as(i16, @bitCast(readU16(slice, is_be))))),
            .U32 => .UInt(u64(readU32(slice, is_be))),
            .I32 => .Int(i64(@as(i32, @bitCast(readU32(slice, is_be))))),
            .U64 => .UInt(readU64(slice, is_be)),
            .I64 => .Int(@as(i64, @bitCast(readU64(slice, is_be)))),
            .F32 => .Float(f64(@as(f32, @bitCast(readU32(slice, is_be))))),
            .F64 => .Float(@as(f64, @bitCast(readU64(slice, is_be)))),
        };
    }

    fn evalSimpleRegex(*_, pattern: string, inp: *InputRef): ParseValue?! {
        const start_off = inp.offset();
        const rem = inp.remaining();
        const matched = matchRegexPrefix(pattern, rem);
        if (m_len := matched) {
            inp.skip(m_len);
            return if (inp.mode == .Check) .Unit else .Str(inp.input.slice(start_off, inp.offset()));
        }
        try inp.addExpectedError(RichPattern.label(pattern));
        return null;
    }

    /// Build a `DebugNode` EBNF tree for `node_id`.
    fn buildDebugNode(alloc: std.mem.Allocator, node_id: usize, depth: usize): DebugNode! {
        if (node_id >= _.nodes.items.len || depth > 24) {
            return DebugNode.custom("...");
        }
        const node = _.nodes.items[node_id];
        return switch (node.kind) {
            .End => DebugNode.endNode(),
            .Empty => DebugNode.emptyNode(),
            .Any => DebugNode.anyNode(),
            .JustBytes => DebugNode.token(node.text),
            .RegexMatch => DebugNode.regexNode(node.text),
            .RecursiveRef => DebugNode{ kind: .Recursive, label: node.name },
            .Pratt => DebugNode{ kind: .Pratt, label: node.name },
            .Labelled => {
                let dn = DebugNode.labelNode(node.name);
                try dn.addChild(alloc, try _.buildDebugNode(alloc, node.child_a, depth + 1));
                return dn;
            },
            .Then => {
                let dn = DebugNode{ kind: .Seq };
                try dn.addChild(alloc, try _.buildDebugNode(alloc, node.child_a, depth + 1));
                try dn.addChild(alloc, try _.buildDebugNode(alloc, node.child_b, depth + 1));
                return dn;
            },
            .Or => {
                let dn = DebugNode{ kind: .Choice };
                try dn.addChild(alloc, try _.buildDebugNode(alloc, node.child_a, depth + 1));
                try dn.addChild(alloc, try _.buildDebugNode(alloc, node.child_b, depth + 1));
                return dn;
            },
            .OrNot => {
                let dn = DebugNode{ kind: .Optional };
                try dn.addChild(alloc, try _.buildDebugNode(alloc, node.child_a, depth + 1));
                return dn;
            },
            .Repeated => {
                let dn = DebugNode{ kind: .Repeat, min_rep: node.bounds.min, max_rep: node.bounds.max };
                try dn.addChild(alloc, try _.buildDebugNode(alloc, node.child_a, depth + 1));
                return dn;
            },
            .Not => {
                let dn = DebugNode{ kind: .Negated };
                try dn.addChild(alloc, try _.buildDebugNode(alloc, node.child_a, depth + 1));
                return dn;
            },
            else => DebugNode.custom(if (node.name.len > 0) node.name else "parser"),
        };
    }
}

/// Check if byte `b` is a valid digit in base `radix` (2..=36).
pub fn isDigitInRadix(b: u8, radix: u32): bool {
    if (radix < 2 || radix > 36) return false;
    if (b >= '0' && b <= '9') {
        return u32(b - '0') < radix;
    }
    if (b >= 'a' && b <= 'z') {
        return u32(b - 'a') + 10 < radix;
    }
    if (b >= 'A' && b <= 'Z') {
        return u32(b - 'A') + 10 < radix;
    }
    return false;
}

/// Check if byte `b` is a non-zero digit in base `radix`.
pub fn isNonZeroDigitInRadix(b: u8, radix: u32): bool {
    return b != '0' && isDigitInRadix(b, radix);
}

fn readU16(s: []const u8, is_be: bool): u16 {
    if (is_be) {
        return (u16(s[0]) << 8) | u16(s[1]);
    }
    return u16(s[0]) | (u16(s[1]) << 8);
}

fn readU32(s: []const u8, is_be: bool): u32 {
    if (is_be) {
        return (u32(s[0]) << 24) | (u32(s[1]) << 16) | (u32(s[2]) << 8) | u32(s[3]);
    }
    return u32(s[0]) | (u32(s[1]) << 8) | (u32(s[2]) << 16) | (u32(s[3]) << 24);
}

fn readU64(s: []const u8, is_be: bool): u64 {
    if (is_be) {
        return (u64(readU32(s[0..4], true)) << 32) | u64(readU32(s[4..8], true));
    }
    return u64(readU32(s[0..4], false)) | (u64(readU32(s[4..8], false)) << 32);
}

/// Lightweight anchored prefix regex matcher supporting `.`, `[a-z]`, `[^...]`, `\d`, `\w`, `\s`, `*`, `+`, `?`.
pub fn matchRegexPrefix(pattern: string, text: []const u8): usize? {
    return matchRegexAt(pattern, 0, text, 0);
}

fn matchRegexAt(pat: string, pi: usize, text: []const u8, ti: usize): usize? {
    if (pi >= pat.len) return ti;
    // Parse one atom from pat[pi..]
    let next_pi: usize = pi;
    let atom_start: usize = pi;
    let atom_end: usize = pi;
    if (pat[pi] == '\\' && pi + 1 < pat.len) {
        atom_end = pi + 2;
        next_pi = pi + 2;
    } else if (pat[pi] == '[') {
        let j = pi + 1;
        if (j < pat.len && pat[j] == '^') j += 1;
        while (j < pat.len && pat[j] != ']') : (j += 1) {}
        if (j < pat.len) {
            atom_end = j + 1;
            next_pi = j + 1;
        } else {
            atom_end = pi + 1;
            next_pi = pi + 1;
        }
    } else {
        atom_end = pi + 1;
        next_pi = pi + 1;
    }

    const quant: u8 = if (next_pi < pat.len && (pat[next_pi] == '*' || pat[next_pi] == '+' || pat[next_pi] == '?')) pat[next_pi] else 0;
    const after_quant = if (quant != 0) next_pi + 1 else next_pi;
    const atom = pat[atom_start..atom_end];

    if (quant == 0) {
        if (ti < text.len && matchRegexAtom(atom, text[ti])) {
            return matchRegexAt(pat, after_quant, text, ti + 1);
        }
        return null;
    }
    if (quant == '?') {
        if (ti < text.len && matchRegexAtom(atom, text[ti])) {
            if (res := matchRegexAt(pat, after_quant, text, ti + 1)) return res;
        }
        return matchRegexAt(pat, after_quant, text, ti);
    }
    // Greedy '*' or '+'
    let max_t = ti;
    while (max_t < text.len && matchRegexAtom(atom, text[max_t])) {
        max_t += 1;
    }
    const min_t = if (quant == '+') ti + 1 else ti;
    if (max_t < min_t) return null;
    let cur = max_t;
    while (true) {
        if (res := matchRegexAt(pat, after_quant, text, cur)) return res;
        if (cur == min_t) break;
        cur -= 1;
    }
    return null;
}

fn matchRegexAtom(atom: string, b: u8): bool {
    if (atom.len == 0) return false;
    if (atom.len == 1) {
        if (atom[0] == '.') return b != '\n';
        return atom[0] == b;
    }
    if (atom[0] == '\\' && atom.len == 2) {
        return switch (atom[1]) {
            'd' => isDigit(b),
            'D' => !isDigit(b),
            'w' => isAlnum(b) || b == '_',
            'W' => !(isAlnum(b) || b == '_'),
            's' => isSpace(b),
            'S' => !isSpace(b),
            'n' => b == '\n',
            'r' => b == '\r',
            't' => b == '\t',
            else => atom[1] == b,
        };
    }
    if (atom[0] == '[' && atom[atom.len - 1] == ']') {
        let negated = false;
        let idx: usize = 1;
        if (idx < atom.len - 1 && atom[idx] == '^') {
            negated = true;
            idx += 1;
        }
        let found = false;
        while (idx < atom.len - 1) {
            if (idx + 2 < atom.len - 1 && atom[idx + 1] == '-') {
                if (b >= atom[idx] && b <= atom[idx + 2]) {
                    found = true;
                    break;
                }
                idx += 3;
            } else {
                if (b == atom[idx]) {
                    found = true;
                    break;
                }
                idx += 1;
            }
        }
        return if (negated) !found else found;
    }
    return false;
}
