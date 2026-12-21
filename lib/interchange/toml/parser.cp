// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_parser::parser` (`EventKind`, `Event`, `EventReceiver`, `VecEventReceiver`, `RecursionCheck`, `Parser`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Source, SourceSpan, Encoding } from "./source.cp";
import { ParseError, Expected, VecErrorSink } from "./error.cp";
import { Token, TokenKind, Lexer, TokenStream } from "./lexer.cp";
import { decodeWhitespace, decodeComment, decodeNewline } from "./decoder_string.cp";

/// Compile-time feature gate for `toml_parser` event-stream parser.
const FEATURE_TOML_PARSER: bool = true;

/// Default maximum nesting depth for arrays and inline tables (matches `toml_parser` default of 128).
pub const TOML_PARSER_DEFAULT_MAX_DEPTH: usize = 128;

/// Event kind emitted by the lossless TOML event-stream parser (`toml_parser::parser::EventKind`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EventKind: u8 {
    /// `[` opening a standard `[table]` header.
    StdTableOpen = 0,
    /// `]` closing a standard `[table]` header.
    StdTableClose = 1,
    /// `[[` opening an `[[array.of.tables]]` header.
    ArrayTableOpen = 2,
    /// `]]` closing an `[[array.of.tables]]` header.
    ArrayTableClose = 3,
    /// `{` opening an inline table.
    InlineTableOpen = 4,
    /// `}` closing an inline table.
    InlineTableClose = 5,
    /// `[` opening an array.
    ArrayOpen = 6,
    /// `]` closing an array.
    ArrayClose = 7,
    /// A single key segment (bare or quoted).
    SimpleKey = 8,
    /// `.` separating segments in a dotted key.
    KeySep = 9,
    /// `=` separating key and value.
    KeyValSep = 10,
    /// Scalar value token (string, integer, float, boolean, or datetime).
    Scalar = 11,
    /// `,` separating items in an array or inline table.
    ValueSep = 12,
    /// Horizontal whitespace (`' '` or `'\t'`).
    Whitespace = 13,
    /// `# ...` comment.
    Comment = 14,
    /// `\n` or `\r\n` newline.
    Newline = 15,
    /// Syntax error placeholder token skipped during recovery.
    Error = 16,

    /// Returns a human-readable description of this event kind.
    pub fn description(): []const u8 {
        switch (_) {
            .StdTableOpen => return "std table open",
            .StdTableClose => return "std table close",
            .ArrayTableOpen => return "array table open",
            .ArrayTableClose => return "array table close",
            .InlineTableOpen => return "inline table open",
            .InlineTableClose => return "inline table close",
            .ArrayOpen => return "array open",
            .ArrayClose => return "array close",
            .SimpleKey => return "simple key",
            .KeySep => return "key separator",
            .KeyValSep => return "key-value separator",
            .Scalar => return "scalar",
            .ValueSep => return "value separator",
            .Whitespace => return "whitespace",
            .Comment => return "comment",
            .Newline => return "newline",
            .Error => return "error",
        }
    }

    /// Returns `true` if this event is a trivia event (whitespace, comment, or newline).
    pub fn isTrivia(): bool {
        return _ == .Whitespace or _ == .Comment or _ == .Newline;
    }
}

/// A single lossless parser event carrying kind, source span, and optional string encoding (`toml_parser::parser::Event`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Event {
    /// Semantic event kind.
    pub kind: EventKind = .Error,
    /// Optional string encoding for `SimpleKey` and `Scalar` events.
    pub encoding: Encoding? = null,
    /// Byte span in the original TOML `Source`.
    pub span: SourceSpan = SourceSpan{},

    /// Constructs a new `Event`.
    pub static fn new(kind: EventKind, encoding: Encoding?, span: SourceSpan): Event {
        return Event{ kind: kind, encoding: encoding, span: span };
    }

    /// Constructs an unencoded `Event`.
    pub static fn simple(kind: EventKind, span: SourceSpan): Event {
        return Event{ kind: kind, encoding: null, span: span };
    }
}

/// Alias for `Event` avoiding builtin `Event` name shadowing in downstream imports.
pub const TomlEvent = Event;

/// Receiver trait for streaming TOML parser events (`toml_parser::parser::EventReceiver`).
pub trait EventReceiver {
    /// Called for every event emitted by `Parser`.
    fn onEvent(*_, event: Event);

    /// Returns the total number of events received.
    fn eventCount(): usize;
}

/// Concrete `EventReceiver` collecting all events into a `ManagedVec<Event>`.
pub struct VecEventReceiver {
    /// Allocator owning `events`.
    pub allocator: std.mem.Allocator,
    /// Collected events in source order.
    pub events: ManagedVec<Event> = ManagedVec<Event>.init(std.heap.page_allocator),

    /// Creates a new `VecEventReceiver`.
    pub static fn init(allocator: std.mem.Allocator): VecEventReceiver {
        return VecEventReceiver{
            allocator: allocator,
            events: ManagedVec<Event>.init(allocator),
        };
    }

    /// Releases the event buffer.
    pub fn deinit(*_) {
        _.events.deinit();
    }

    /// Clears collected events without freeing capacity.
    pub fn clear(*_) {
        _.events.clearRetainingCapacity();
    }

    /// Returns the collected event slice.
    pub fn items(): []const Event {
        return _.events.items;
    }

    /// Appends an event.
    pub fn push(*_, event: Event) {
        _.events.push(event) catch {};
    }
}

impl EventReceiver for VecEventReceiver {
    pub fn onEvent(*_, event: Event) {
        _.push(event);
    }

    pub fn eventCount(): usize {
        return _.events.items.len;
    }
}

/// Recursion depth guard mirroring `toml_parser::parser::RecursionCheck`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct RecursionCheck {
    /// Current nesting depth.
    pub current: usize = 0,
    /// Maximum allowed nesting depth.
    pub max_depth: usize = TOML_PARSER_DEFAULT_MAX_DEPTH,

    /// Creates a new `RecursionCheck` with `max_depth`.
    pub static fn new(max_depth: usize): RecursionCheck {
        return RecursionCheck{ current: 0, max_depth: max_depth };
    }

    /// Enters a nested construct, returning `false` if depth exceeds `max_depth`.
    pub fn enter(*_): bool {
        if (_.current >= _.max_depth) {
            return false;
        }
        _.current += 1;
        return true;
    }

    /// Exits a nested construct.
    pub fn exit(*_) {
        if (_.current > 0) {
            _.current -= 1;
        }
    }
}

/// Validates all whitespace, comment, and newline events in an event stream against `source`.
pub fn validateTriviaEvents(source: Source, events: []const Event, errors: *VecErrorSink) {
    let i: usize = 0;
    while (i < events.len) {
        let ev = events[i];
        if (raw_opt := source.getSpan(ev.span)) {
            if (ev.kind == .Whitespace) {
                decodeWhitespace(raw_opt.asStr(), ev.span.start, errors);
            } else if (ev.kind == .Comment) {
                decodeComment(raw_opt.asStr(), ev.span.start, errors);
            } else if (ev.kind == .Newline) {
                decodeNewline(raw_opt.asStr(), ev.span.start, errors);
            }
        }
        i += 1;
    }
}

/// Full recursive-descent, error-recovering TOML 1.0/1.1 event-stream parser (`toml_parser::parser::parse_document`).
pub struct Parser {
    /// Token stream being parsed.
    pub stream: TokenStream,
    /// Output event receiver.
    pub receiver: *VecEventReceiver,
    /// Error recovery sink.
    pub errors: *VecErrorSink,
    /// Nesting depth guard.
    pub recursion: RecursionCheck = RecursionCheck{},
    /// Whether TOML 1.1 features (e.g. multiline/trailing-comma inline tables) are enabled.
    pub allow_toml_1_1: bool = true,

    /// Constructs a `Parser` over `tokens`.
    pub static fn new(
        tokens: []const Token,
        receiver: *VecEventReceiver,
        errors: *VecErrorSink,
    ): Parser {
        return Parser{
            stream: TokenStream.new(tokens),
            receiver: receiver,
            errors: errors,
            recursion: RecursionCheck.new(TOML_PARSER_DEFAULT_MAX_DEPTH),
            allow_toml_1_1: true,
        };
    }

    /// Convenience helper: lexes and parses a complete TOML document from `source`.
    pub static fn parseDocument(
        allocator: std.mem.Allocator,
        source: Source,
        receiver: *VecEventReceiver,
        errors: *VecErrorSink,
    ): !void {
        let tokens = ManagedVec<Token>.init(allocator);
        defer tokens.deinit();
        let lex = Lexer.new(source);
        while (tok := lex.nextToken()) {
            tokens.push(tok) catch return error.OutOfMemory;
        }
        let p = Parser.new(tokens.items, receiver, errors);
        p.parseDocumentStream();
        validateTriviaEvents(source, receiver.items(), errors);
    }

    /// Convenience helper: parses a single standalone TOML value from `source`.
    pub static fn parseValueOnly(
        allocator: std.mem.Allocator,
        source: Source,
        receiver: *VecEventReceiver,
        errors: *VecErrorSink,
    ): !void {
        let tokens = ManagedVec<Token>.init(allocator);
        defer tokens.deinit();
        let lex = Lexer.new(source);
        while (tok := lex.nextToken()) {
            tokens.push(tok) catch return error.OutOfMemory;
        }
        let p = Parser.new(tokens.items, receiver, errors);
        p.emitWs();
        p.parseValue();
        p.emitWs();
        if (tok := p.stream.peek()) {
            p.errors.push(ParseError.new("unexpected trailing token after value")
                .withUnexpected(tok.span));
        }
    }

    /// Convenience helper: parses a single simple or dotted key from `source`.
    pub static fn parseKeyOnly(
        allocator: std.mem.Allocator,
        source: Source,
        receiver: *VecEventReceiver,
        errors: *VecErrorSink,
    ): !void {
        let tokens = ManagedVec<Token>.init(allocator);
        defer tokens.deinit();
        let lex = Lexer.new(source);
        while (tok := lex.nextToken()) {
            tokens.push(tok) catch return error.OutOfMemory;
        }
        let p = Parser.new(tokens.items, receiver, errors);
        p.emitWs();
        * = p.parseKey();
        p.emitWs();
        if (tok := p.stream.peek()) {
            p.errors.push(ParseError.new("unexpected trailing token after key")
                .withUnexpected(tok.span));
        }
    }

    /// Parses a full TOML document from `_.stream`.
    pub fn parseDocumentStream(*_) {
        while (!_.stream.isEmpty()) {
            _.emitWs();
            let tok_opt = _.stream.peek();
            if (tok := tok_opt) {
                if (tok.kind == .Newline) {
                    _.stream.bump();
                    _.receiver.push(Event.simple(.Newline, tok.span));
                    continue;
                }
                if (tok.kind == .Comment) {
                    _.stream.bump();
                    _.receiver.push(Event.simple(.Comment, tok.span));
                    _.consumeEolOrEof();
                    continue;
                }
                if (tok.kind == .LeftSquareBracket) {
                    _.parseTableHeader();
                    _.consumeEolOrEof();
                    continue;
                }
                if (_.isKeyToken(tok.kind)) {
                    _.parseKeyVal();
                    _.consumeEolOrEof();
                    continue;
                }
                // Unexpected token at top level: report error and recover to end of line
                _.errors.push(ParseError.new("unexpected token at top level")
                    .withUnexpected(tok.span)
                    .withExpectedPair(Expected.description("key"), Expected.literal("[")));
                _.recoverToNewline();
            } else {
                break;
            }
        }
    }

    /// Parses a `[std.table]` or `[[array.of.tables]]` header.
    fn parseTableHeader(*_) {
        let first_opt = _.stream.nextToken();
        let first_tok = Token{};
        if (t := first_opt) {
            first_tok = t;
        } else {
            return;
        }

        let is_array_table = false;
        if (next := _.stream.peek()) {
            if (next.kind == .LeftSquareBracket) {
                _.stream.bump();
                is_array_table = true;
                _.receiver.push(Event.simple(.ArrayTableOpen, first_tok.span.append(next.span)));
            } else {
                _.receiver.push(Event.simple(.StdTableOpen, first_tok.span));
            }
        } else {
            _.receiver.push(Event.simple(.StdTableOpen, first_tok.span));
        }

        _.emitWs();
        let key_ok = _.parseKey();
        if (!key_ok) {
            let err_span = first_tok.span.after();
            _.errors.push(ParseError.new("expected table header key")
                .withContext(first_tok.span)
                .withUnexpected(err_span)
                .withExpected(Expected.description("key")));
        }
        _.emitWs();

        if (is_array_table) {
            let c1 = _.stream.peek();
            let c2 = _.stream.peekN(1);
            if (t1 := c1) {
                if (t2 := c2) {
                    if (t1.kind == .RightSquareBracket and t2.kind == .RightSquareBracket) {
                        _.stream.bump();
                        _.stream.bump();
                        _.receiver.push(Event.simple(.ArrayTableClose, t1.span.append(t2.span)));
                        return;
                    }
                }
            }
            let sp = if (t := c1) { t.span } else { first_tok.span.after() };
            _.errors.push(ParseError.new("unclosed array-of-tables header")
                .withContext(first_tok.span)
                .withUnexpected(sp)
                .withExpected(Expected.literal("]]")));
            _.recoverToNewline();
        } else {
            if (t1 := _.stream.peek()) {
                if (t1.kind == .RightSquareBracket) {
                    _.stream.bump();
                    _.receiver.push(Event.simple(.StdTableClose, t1.span));
                    return;
                }
                _.errors.push(ParseError.new("unclosed table header")
                    .withContext(first_tok.span)
                    .withUnexpected(t1.span)
                    .withExpected(Expected.literal("]")));
            } else {
                _.errors.push(ParseError.new("unclosed table header at end of input")
                    .withContext(first_tok.span)
                    .withUnexpected(first_tok.span.after())
                    .withExpected(Expected.literal("]")));
            }
            _.recoverToNewline();
        }
    }

    /// Parses a `key = value` expression.
    fn parseKeyVal(*_) {
        let ok = _.parseKey();
        if (!ok) {
            return;
        }
        _.emitWs();
        if (tok := _.stream.peek()) {
            if (tok.kind == .Equals) {
                _.stream.bump();
                _.receiver.push(Event.simple(.KeyValSep, tok.span));
                _.emitWs();
                _.parseValue();
                return;
            }
            _.errors.push(ParseError.new("expected `=` after key")
                .withUnexpected(tok.span)
                .withExpected(Expected.literal("=")));
        } else {
            _.errors.push(ParseError.new("expected `=` after key at end of input")
                .withExpected(Expected.literal("=")));
        }
    }

    /// Parses a simple or dotted key (`a.b."c"`). Returns `true` if at least one key segment was parsed.
    pub fn parseKey(*_): bool {
        let parsed_any = false;
        while (true) {
            let tok_opt = _.stream.peek();
            if (tok := tok_opt) {
                if (_.isKeyToken(tok.kind)) {
                    _.stream.bump();
                    _.receiver.push(Event.new(.SimpleKey, tok.kind.encoding(), tok.span));
                    parsed_any = true;
                } else {
                    if (parsed_any) {
                        _.errors.push(ParseError.new("expected key segment after `.`")
                            .withUnexpected(tok.span)
                            .withExpected(Expected.description("key")));
                    }
                    break;
                }
            } else {
                if (parsed_any) {
                    _.errors.push(ParseError.new("expected key segment after `.` at end of input")
                        .withExpected(Expected.description("key")));
                }
                break;
            }

            // Look ahead past optional horizontal whitespace for `.`
            let cp = _.stream.checkpoint();
            let ws_tok: Token? = null;
            if (next := _.stream.peek()) {
                if (next.kind == .Whitespace) {
                    ws_tok = next;
                    _.stream.bump();
                }
            }
            if (dot := _.stream.peek()) {
                if (dot.kind == .Dot) {
                    if (w := ws_tok) {
                        _.receiver.push(Event.simple(.Whitespace, w.span));
                    }
                    _.stream.bump();
                    _.receiver.push(Event.simple(.KeySep, dot.span));
                    _.emitWs();
                    continue;
                }
            }
            _.stream.reset(cp);
            break;
        }
        return parsed_any;
    }

    /// Parses any TOML value (scalar, array, or inline table).
    pub fn parseValue(*_) {
        let tok_opt = _.stream.peek();
        if (tok := tok_opt) {
            if (tok.kind == .LeftSquareBracket) {
                _.parseArray();
                return;
            }
            if (tok.kind == .LeftCurlyBracket) {
                _.parseInlineTable();
                return;
            }
            if (tok.kind == .Atom or tok.kind.isString()) {
                _.stream.bump();
                _.receiver.push(Event.new(.Scalar, tok.kind.encoding(), tok.span));
                return;
            }
            _.errors.push(ParseError.new("expected TOML value")
                .withUnexpected(tok.span)
                .withExpected(Expected.description("value")));
        } else {
            _.errors.push(ParseError.new("expected TOML value at end of input")
                .withExpected(Expected.description("value")));
        }
    }

    /// Parses a TOML array `[ v1, v2, ... ]`.
    fn parseArray(*_) {
        let open_tok = Token{};
        if (t := _.stream.nextToken()) {
            open_tok = t;
        } else {
            return;
        }
        _.receiver.push(Event.simple(.ArrayOpen, open_tok.span));

        if (!_.recursion.enter()) {
            _.errors.push(ParseError.new("maximum recursion depth exceeded in array")
                .withContext(open_tok.span)
                .withUnexpected(open_tok.span));
            return;
        }

        let expect_value = true;
        while (!_.stream.isEmpty()) {
            _.emitWsCommentsNewlines();
            let tok_opt = _.stream.peek();
            if (tok := tok_opt) {
                if (tok.kind == .RightSquareBracket) {
                    _.stream.bump();
                    _.receiver.push(Event.simple(.ArrayClose, tok.span));
                    _.recursion.exit();
                    return;
                }
                if (expect_value) {
                    _.parseValue();
                    expect_value = false;
                } else if (tok.kind == .Comma) {
                    _.stream.bump();
                    _.receiver.push(Event.simple(.ValueSep, tok.span));
                    expect_value = true;
                } else {
                    _.errors.push(ParseError.new("expected `,` or `]` in array")
                        .withContext(open_tok.span)
                        .withUnexpected(tok.span)
                        .withExpectedPair(Expected.literal(","), Expected.literal("]")));
                    _.stream.bump();
                    _.receiver.push(Event.simple(.Error, tok.span));
                }
            } else {
                break;
            }
        }

        _.errors.push(ParseError.new("unclosed array")
            .withContext(open_tok.span)
            .withUnexpected(open_tok.span.after())
            .withExpected(Expected.literal("]")));
        _.recursion.exit();
    }

    /// Parses a TOML inline table `{ k1 = v1, k2 = v2 }` (supporting TOML 1.1 newlines & trailing commas).
    fn parseInlineTable(*_) {
        let open_tok = Token{};
        if (t := _.stream.nextToken()) {
            open_tok = t;
        } else {
            return;
        }
        _.receiver.push(Event.simple(.InlineTableOpen, open_tok.span));

        if (!_.recursion.enter()) {
            _.errors.push(ParseError.new("maximum recursion depth exceeded in inline table")
                .withContext(open_tok.span)
                .withUnexpected(open_tok.span));
            return;
        }

        let expect_kv = true;
        let saw_comma = false;
        while (!_.stream.isEmpty()) {
            if (_.allow_toml_1_1) {
                _.emitWsCommentsNewlines();
            } else {
                _.emitWs();
            }
            let tok_opt = _.stream.peek();
            if (tok := tok_opt) {
                if (tok.kind == .RightCurlyBracket) {
                    if (saw_comma and !_.allow_toml_1_1) {
                        _.errors.push(ParseError.new("trailing comma is not allowed in TOML 1.0 inline table")
                            .withContext(open_tok.span)
                            .withUnexpected(tok.span));
                    }
                    _.stream.bump();
                    _.receiver.push(Event.simple(.InlineTableClose, tok.span));
                    _.recursion.exit();
                    return;
                }
                if (expect_kv) {
                    if (_.isKeyToken(tok.kind)) {
                        _.parseKeyVal();
                        expect_kv = false;
                        saw_comma = false;
                    } else {
                        _.errors.push(ParseError.new("expected key in inline table")
                            .withContext(open_tok.span)
                            .withUnexpected(tok.span)
                            .withExpected(Expected.description("key")));
                        _.stream.bump();
                        _.receiver.push(Event.simple(.Error, tok.span));
                    }
                } else if (tok.kind == .Comma) {
                    _.stream.bump();
                    _.receiver.push(Event.simple(.ValueSep, tok.span));
                    expect_kv = true;
                    saw_comma = true;
                } else {
                    _.errors.push(ParseError.new("expected `,` or `}` in inline table")
                        .withContext(open_tok.span)
                        .withUnexpected(tok.span)
                        .withExpectedPair(Expected.literal(","), Expected.literal("}")));
                    _.stream.bump();
                    _.receiver.push(Event.simple(.Error, tok.span));
                }
            } else {
                break;
            }
        }

        _.errors.push(ParseError.new("unclosed inline table")
            .withContext(open_tok.span)
            .withUnexpected(open_tok.span.after())
            .withExpected(Expected.literal("}")));
        _.recursion.exit();
    }

    /// Emits any contiguous horizontal whitespace tokens.
    fn emitWs(*_) {
        while (true) {
            if (tok := _.stream.peek()) {
                if (tok.kind == .Whitespace) {
                    _.stream.bump();
                    _.receiver.push(Event.simple(.Whitespace, tok.span));
                    continue;
                }
            }
            break;
        }
    }

    /// Emits any contiguous whitespace, comments, and newlines (used inside arrays and TOML 1.1 inline tables).
    fn emitWsCommentsNewlines(*_) {
        while (true) {
            if (tok := _.stream.peek()) {
                if (tok.kind == .Whitespace) {
                    _.stream.bump();
                    _.receiver.push(Event.simple(.Whitespace, tok.span));
                    continue;
                }
                if (tok.kind == .Comment) {
                    _.stream.bump();
                    _.receiver.push(Event.simple(.Comment, tok.span));
                    continue;
                }
                if (tok.kind == .Newline) {
                    _.stream.bump();
                    _.receiver.push(Event.simple(.Newline, tok.span));
                    continue;
                }
            }
            break;
        }
    }

    /// Consumes optional trailing whitespace, optional comment, and newline/EOF after a statement.
    fn consumeEolOrEof(*_) {
        _.emitWs();
        if (tok := _.stream.peek()) {
            if (tok.kind == .Comment) {
                _.stream.bump();
                _.receiver.push(Event.simple(.Comment, tok.span));
            }
        }
        if (tok := _.stream.peek()) {
            if (tok.kind == .Newline) {
                _.stream.bump();
                _.receiver.push(Event.simple(.Newline, tok.span));
                return;
            }
            _.errors.push(ParseError.new("expected newline or end of input")
                .withUnexpected(tok.span)
                .withExpected(Expected.description("newline")));
            _.recoverToNewline();
        }
    }

    /// Skips tokens as `EventKind.Error` until the next newline or EOF.
    fn recoverToNewline(*_) {
        while (true) {
            if (tok := _.stream.peek()) {
                if (tok.kind == .Newline) {
                    _.stream.bump();
                    _.receiver.push(Event.simple(.Newline, tok.span));
                    break;
                }
                _.stream.bump();
                _.receiver.push(Event.simple(.Error, tok.span));
            } else {
                break;
            }
        }
    }

    /// Returns `true` if `kind` can begin a TOML key segment.
    fn isKeyToken(kind: TokenKind): bool {
        return kind == .Atom or kind == .BasicString or kind == .LiteralString
            or kind == .MlBasicString or kind == .MlLiteralString;
    }
}
