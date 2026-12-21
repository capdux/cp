// packages/gix-config/src/parse_bytes.cp
// 1:1 port of crates.io/gix-config@0.63.0 `src/parse/from_bytes/mod.rs` and `src/parse/events.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isAlpha, isAlnum } from "cap:ascii";
import { gitIsSpace, toAsciiLowerOwned } from "./value.cp";
import {
    MAX_SPAN_SIZE,
    Span,
    MaybeDecoded,
    Comment,
    HeaderData,
    EventKind,
    ParseEvent,
    EventRef,
    EventFilterFn,
    ParsedSectionData,
    ParseNode,
    ParseError,
    ParseErrorKind,
} from "./parse_event.cp";

/// Return the byte length of a leading Unicode BOM (UTF-8, UTF-16 LE/BE, UTF-32 LE/BE), or 0.
pub fn bomLen(input: []const u8): usize {
    if (input.len >= 4) {
        // UTF-32 BE: 00 00 FE FF
        if (input[0] == 0x00 && input[1] == 0x00 && input[2] == 0xFE && input[3] == 0xFF) return 4;
        // UTF-32 LE: FF FE 00 00
        if (input[0] == 0xFF && input[1] == 0xFE && input[2] == 0x00 && input[3] == 0x00) return 4;
    }
    if (input.len >= 3) {
        // UTF-8: EF BB BF
        if (input[0] == 0xEF && input[1] == 0xBB && input[2] == 0xBF) return 3;
    }
    if (input.len >= 2) {
        // UTF-16 BE: FE FF
        if (input[0] == 0xFE && input[1] == 0xFF) return 2;
        // UTF-16 LE: FF FE
        if (input[0] == 0xFF && input[1] == 0xFE) return 2;
    }
    return 0;
}

/// Count `\n` bytes in `input[0..pos]` (zero-based line offset for error reporting).
fn countNewlinesBefore(input: []const u8, pos: usize): usize {
    const end = if (pos <= input.len) pos else input.len;
    let count: usize = 0;
    for (i of 0..end) {
        if (input[i] == '\n') count += 1;
    }
    return count;
}

/// Return true if `c` is accepted in an unquoted section header name: ASCII alphanumeric, `-`, or `.`.
pub fn isSectionChar(c: u8): bool {
    return isAlnum(c) || c == '-' || c == '.';
}

/// Internal streaming state used during `parseFromBytes`.
struct ParserState {
    alloc: std.mem.Allocator,
    input: []const u8,
    pos: usize = 0,
    node: ParseNode = ParseNode.SectionHeader,
    filter: EventFilterFn? = null,
    has_header: bool = false,
    current_header: HeaderData = HeaderData {},
    current_events: std.ArrayList(ParseEvent) = std.ArrayList(ParseEvent).empty,
    frontmatter: std.ArrayList(ParseEvent) = std.ArrayList(ParseEvent).empty,
    sections: std.ArrayList(ParsedSectionData) = std.ArrayList(ParsedSectionData).empty,
    oom: bool = false,

    fn remaining(): []const u8 {
        return _.input[_.pos..];
    }

    fn isEof(): bool {
        return _.pos >= _.input.len;
    }

    fn makeSpan(start: usize, len: usize): Span {
        if (len == 0) return Span.empty();
        return Span {
            start: @as(u32, @intCast(start)),
            len: @as(u32, @intCast(len)),
        };
    }

    fn dispatch(*_, ev: ParseEvent): bool {
        if (ev.kind == EventKind.SectionHeader) {
            if (!_.has_header) {
                _.frontmatter = _.current_events;
                _.current_events = std.ArrayList(ParseEvent).empty;
            } else {
                _.sections.append(_.alloc, ParsedSectionData {
                    header: _.current_header,
                    events: _.current_events,
                }) catch {
                    _.oom = true;
                    return false;
                };
                _.current_events = std.ArrayList(ParseEvent).empty;
            }
            _.current_header = ev.header;
            _.has_header = true;
            return true;
        }

        if (flt := _.filter) {
            if (!flt(ev.asRefIn(_.input))) {
                return true;
            }
        }
        _.current_events.append(_.alloc, ev) catch {
            _.oom = true;
            return false;
        };
        return true;
    }

    fn finalize(*_): bool {
        if (!_.has_header) {
            _.frontmatter = _.current_events;
            _.current_events = std.ArrayList(ParseEvent).empty;
        } else {
            _.sections.append(_.alloc, ParsedSectionData {
                header: _.current_header,
                events: _.current_events,
            }) catch {
                _.oom = true;
                return false;
            };
            _.current_events = std.ArrayList(ParseEvent).empty;
            _.has_header = false;
        }
        return true;
    }

    fn deinitOnError(*_) {
        if (_.has_header) {
            _.current_header.deinit(_.alloc);
            _.has_header = false;
        }
        for (i of 0.._.current_events.items.len) {
            _.current_events.items[i].deinit(_.alloc);
        }
        _.current_events.deinit(_.alloc);
        for (i of 0.._.frontmatter.items.len) {
            _.frontmatter.items[i].deinit(_.alloc);
        }
        _.frontmatter.deinit(_.alloc);
        for (i of 0.._.sections.items.len) {
            _.sections.items[i].deinit(_.alloc);
        }
        _.sections.deinit(_.alloc);
    }

    /// Consume one or more `' '` or `'\t'` bytes. Returns span if >= 1 byte consumed.
    fn takeSpaces1(*_): Span? {
        const start = _.pos;
        while (_.pos < _.input.len) {
            const b = _.input[_.pos];
            if (b != ' ' && b != '\t') break;
            _.pos += 1;
        }
        if (_.pos == start) return null;
        return _.makeSpan(start, _.pos - start);
    }

    /// Consume one or more Git whitespace bytes without consuming LF or CRLF line endings.
    fn takeGitWhitespace1(*_): Span? {
        const start = _.pos;
        while (_.pos < _.input.len) {
            const b = _.input[_.pos];
            if (b == '\n') break;
            if (b == '\r' && _.pos + 1 < _.input.len && _.input[_.pos + 1] == '\n') break;
            if (!gitIsSpace(b)) break;
            _.pos += 1;
        }
        if (_.pos == start) return null;
        return _.makeSpan(start, _.pos - start);
    }

    /// Consume one or more `\n` or `\r\n` sequences.
    fn takeNewlines1(*_): Span? {
        const start = _.pos;
        while (_.pos < _.input.len) {
            if (_.pos + 1 < _.input.len && _.input[_.pos] == '\r' && _.input[_.pos + 1] == '\n') {
                _.pos += 2;
            } else if (_.input[_.pos] == '\n') {
                _.pos += 1;
            } else {
                break;
            }
        }
        if (_.pos == start) return null;
        return _.makeSpan(start, _.pos - start);
    }

    /// Parse a single comment starting with `;` or `#` up to (not including) `\n` or `\r\n` or EOF.
    fn parseComment(*_): Comment? {
        if (_.pos >= _.input.len) return null;
        const tag = _.input[_.pos];
        if (tag != ';' && tag != '#') return null;
        const text_start = _.pos + 1;
        let p = text_start;
        while (p < _.input.len && _.input[p] != '\n') {
            p += 1;
        }
        let text_end = p;
        if (p < _.input.len && text_end > text_start && _.input[text_end - 1] == '\r') {
            text_end -= 1;
        }
        _.pos = text_end;
        return Comment.init(tag, _.makeSpan(text_start, text_end - text_start));
    }

    /// Parse a quoted subsection body after the opening `"` and before the closing `"`.
    /// Rejects unescaped or escaped `\n`; allows NUL bytes.
    fn parseQuotedSubsection(*_): MaybeDecoded? {
        const raw_start = _.pos;
        let out = std.ArrayList(u8).empty;
        let has_decoded = false;

        while (_.pos < _.input.len) {
            const b = _.input[_.pos];
            if (b == '"') {
                break;
            }
            if (b == '\n') {
                if (has_decoded) out.deinit(_.alloc);
                return null;
            }
            if (b == '\\') {
                if (_.pos + 1 >= _.input.len) {
                    if (has_decoded) out.deinit(_.alloc);
                    return null;
                }
                const escaped = _.input[_.pos + 1];
                if (escaped == '\n') {
                    if (has_decoded) out.deinit(_.alloc);
                    return null;
                }
                if (!has_decoded) {
                    out.appendSlice(_.alloc, _.input[raw_start.._.pos]) catch {
                        _.oom = true;
                        out.deinit(_.alloc);
                        return null;
                    };
                    has_decoded = true;
                }
                out.append(_.alloc, escaped) catch {
                    _.oom = true;
                    out.deinit(_.alloc);
                    return null;
                };
                _.pos += 2;
            } else {
                if (has_decoded) {
                    out.append(_.alloc, b) catch {
                        _.oom = true;
                        out.deinit(_.alloc);
                        return null;
                    };
                }
                _.pos += 1;
            }
        }

        const raw_span = _.makeSpan(raw_start, _.pos - raw_start);
        if (has_decoded) {
            const owned = out.toOwnedSlice(_.alloc) catch {
                _.oom = true;
                out.deinit(_.alloc);
                return null;
            };
            return MaybeDecoded.fromDecoded(raw_span, owned);
        }
        return MaybeDecoded.fromRaw(raw_span);
    }

    /// Parse a section header: `[name]`, `[name.subsection]`, or `[name "subsection"]`.
    fn parseSectionHeader(*_): HeaderData? {
        const saved = _.pos;
        if (_.pos >= _.input.len || _.input[_.pos] != '[') {
            return null;
        }
        _.pos += 1;
        const name_start = _.pos;
        while (_.pos < _.input.len && isSectionChar(_.input[_.pos])) {
            _.pos += 1;
        }
        const name_len = _.pos - name_start;

        // Form 1 & 2: `[name]` or `[name.subsection]`
        if (_.pos < _.input.len && _.input[_.pos] == ']') {
            if (name_len == 0) {
                _.pos = saved;
                return null;
            }
            _.pos += 1;
            const name_slice = _.input[name_start .. name_start + name_len];
            let dot_idx: usize? = null;
            let k: usize = 0;
            while (k < name_slice.len) : (k += 1) {
                if (name_slice[k] == '.') {
                    dot_idx = k;
                    break;
                }
            }
            if (idx := dot_idx) {
                const sec_span = _.makeSpan(name_start, idx);
                const sep_span = _.makeSpan(name_start + idx, 1);
                const sub_start = name_start + idx + 1;
                const sub_len = name_len - idx - 1;
                const sub_raw = _.makeSpan(sub_start, sub_len);
                const sub_lower_opt = toAsciiLowerOwned(_.alloc, _.input[sub_start .. sub_start + sub_len]);
                if (sub_lower_opt == null) {
                    _.oom = true;
                    _.pos = saved;
                    return null;
                }
                const sub_lower = sub_lower_opt.?;
                return HeaderData {
                    name: sec_span,
                    separator: sep_span,
                    subsection_name: MaybeDecoded.fromDecoded(sub_raw, sub_lower),
                };
            }
            return HeaderData {
                name: _.makeSpan(name_start, name_len),
                separator: null,
                subsection_name: null,
            };
        }

        // Form 3: `[name "subsection"]`
        const ws_span_opt = _.takeSpaces1();
        if (ws_span_opt == null) {
            _.pos = saved;
            return null;
        }
        const ws_span = ws_span_opt.?;
        if (_.pos >= _.input.len || _.input[_.pos] != '"') {
            _.pos = saved;
            return null;
        }
        _.pos += 1;

        const sub_val_opt = _.parseQuotedSubsection();
        if (sub_val_opt == null) {
            _.pos = saved;
            return null;
        }
        let sub_val = sub_val_opt.?;
        if (_.pos + 1 >= _.input.len || _.input[_.pos] != '"' || _.input[_.pos + 1] != ']') {
            sub_val.deinit(_.alloc);
            _.pos = saved;
            return null;
        }
        _.pos += 2;
        return HeaderData {
            name: _.makeSpan(name_start, name_len),
            separator: ws_span,
            subsection_name: sub_val,
        };
    }

    /// Parse a config key name starting with ASCII alphabetic, continuing with alphanumeric or `-`.
    fn parseConfigName(*_): Span? {
        if (_.pos >= _.input.len || !isAlpha(_.input[_.pos])) {
            return null;
        }
        const start = _.pos;
        while (_.pos < _.input.len) {
            const b = _.input[_.pos];
            if (!isAlnum(b) && b != '-') break;
            _.pos += 1;
        }
        return _.makeSpan(start, _.pos - start);
    }

    /// Parse an optional key/value pair. Returns true on success (including when no key is present),
    /// or false on syntax/OOM error.
    fn parseKeyValuePair(*_): bool {
        _.node = ParseNode.Name;
        const name_span = _.parseConfigName() ?? return true;
        if (!_.dispatch(ParseEvent.makeSectionValueName(name_span))) return false;

        if (ws := _.takeSpaces1()) {
            if (!_.dispatch(ParseEvent.makeWhitespace(ws))) return false;
        }

        _.node = ParseNode.Value;
        return _.parseConfigValue();
    }

    /// Parse the `= value` or implicit boolean value portion of a key/value pair.
    fn parseConfigValue(*_): bool {
        if (_.pos < _.input.len && _.input[_.pos] == '=') {
            _.pos += 1;
            if (!_.dispatch(ParseEvent.makeKeyValueSeparator())) return false;
            return _.parseValue();
        }
        if (_.pos >= _.input.len ||
            _.input[_.pos] == '\n' ||
            (_.pos + 1 < _.input.len && _.input[_.pos] == '\r' && _.input[_.pos + 1] == '\n'))
        {
            return _.dispatch(ParseEvent.makeValue(Span.empty()));
        }
        return false;
    }

    /// Parse a config value with full quote, escape, line continuation, and whitespace trimming rules.
    fn parseValue(*_): bool {
        let value_start = _.pos;
        let is_in_quotes = false;
        let partial_value_found = false;
        let value_is_empty_so_far = true;

        while (true) {
            if (value_is_empty_so_far && !is_in_quotes && _.pos == value_start) {
                if (ws := _.takeGitWhitespace1()) {
                    if (!_.dispatch(ParseEvent.makeWhitespace(ws))) return false;
                    value_start = _.pos;
                    continue;
                }
            }

            if (_.pos >= _.input.len) break;
            const byte = _.input[_.pos];

            if (byte == '\n') break;
            if (byte == '\r' && _.pos + 1 < _.input.len && _.input[_.pos + 1] == '\n') break;
            if ((byte == ';' || byte == '#') && !is_in_quotes) break;

            if (byte == '\\') {
                // Trailing backslash at EOF
                if (_.pos + 1 >= _.input.len) {
                    if (is_in_quotes) return false;
                    const v_span = _.makeSpan(value_start, _.pos - value_start);
                    if (!_.dispatch(ParseEvent.makeValueNotDone(v_span))) return false;
                    if (!_.dispatch(ParseEvent.makeValueDone(Span.empty()))) return false;
                    _.pos += 1;
                    return true;
                }

                const escaped = _.input[_.pos + 1];
                // Line continuation: `\` followed by `\n` or `\r\n`
                if (escaped == '\n') {
                    partial_value_found = true;
                    const v_span = _.makeSpan(value_start, _.pos - value_start);
                    if (!_.dispatch(ParseEvent.makeValueNotDone(v_span))) return false;
                    const nl_span = _.makeSpan(_.pos + 1, 1);
                    if (!_.dispatch(ParseEvent.makeNewline(nl_span))) return false;
                    _.pos += 2;
                    value_start = _.pos;
                    continue;
                }
                if (escaped == '\r') {
                    if (_.pos + 2 >= _.input.len || _.input[_.pos + 2] != '\n') {
                        return false;
                    }
                    partial_value_found = true;
                    const v_span = _.makeSpan(value_start, _.pos - value_start);
                    if (!_.dispatch(ParseEvent.makeValueNotDone(v_span))) return false;
                    const nl_span = _.makeSpan(_.pos + 1, 2);
                    if (!_.dispatch(ParseEvent.makeNewline(nl_span))) return false;
                    _.pos += 3;
                    value_start = _.pos;
                    continue;
                }

                // Standard value escapes: \n, \t, \\, \b, \"
                if (escaped != 'n' && escaped != 't' && escaped != '\\' && escaped != 'b' && escaped != '"') {
                    return false;
                }
                value_is_empty_so_far = false;
                _.pos += 2;
            } else if (byte == '"') {
                is_in_quotes = !is_in_quotes;
                _.pos += 1;
            } else if (!gitIsSpace(byte) || is_in_quotes) {
                value_is_empty_so_far = false;
                _.pos += 1;
            } else {
                _.pos += 1;
            }
        }

        if (is_in_quotes) return false;

        // Trim trailing Git whitespace from the logical value.
        let value_end = _.pos;
        while (value_end > value_start && gitIsSpace(_.input[value_end - 1])) {
            value_end -= 1;
        }
        const final_span = _.makeSpan(value_start, value_end - value_start);
        if (partial_value_found) {
            if (!_.dispatch(ParseEvent.makeValueDone(final_span))) return false;
        } else {
            if (!_.dispatch(ParseEvent.makeValue(final_span))) return false;
        }
        _.pos = value_end;
        return true;
    }

    /// Parse a section header and all following items until the next section or EOF.
    fn parseSection(*_): bool {
        _.node = ParseNode.SectionHeader;
        const header = _.parseSectionHeader() ?? return false;
        if (!_.dispatch(ParseEvent.makeSectionHeader(header))) return false;

        while (true) {
            const before = _.pos;

            if (ws := _.takeSpaces1()) {
                if (!_.dispatch(ParseEvent.makeWhitespace(ws))) return false;
            }
            if (nl := _.takeNewlines1()) {
                if (!_.dispatch(ParseEvent.makeNewline(nl))) return false;
            }

            if (!_.parseKeyValuePair()) return false;

            if (c := _.parseComment()) {
                if (!_.dispatch(ParseEvent.makeComment(c))) return false;
            }

            if (_.pos == before) break;
        }

        return true;
    }
}

/// A borrowed view of a parsed section within `Events`.
pub struct SectionParseRef {
    pub header: *const HeaderData,
    pub events: []const ParseEvent,
    pub backing: []const u8,

    /// Return the section header as an `EventRef`.
    pub fn headerEvent(): EventRef {
        let sep_ref: ([]const u8)? = null;
        if (sep := _.header.separator) {
            sep_ref = sep.asSliceIn(_.backing);
        }
        return EventRef {
            kind: EventKind.SectionHeader,
            bytes: _.header.name.asSliceIn(_.backing),
            header_separator: sep_ref,
            header_subsection: _.header.subsectionNameOriginal(_.backing),
        };
    }

    /// Return the number of body events in this section.
    pub fn bodyLen(): usize {
        return _.events.len;
    }

    /// Return body event at `idx` as an `EventRef`.
    pub fn bodyEventAt(idx: usize): EventRef {
        return _.events[idx].asRefIn(_.backing);
    }
}

/// Self-contained parsed syntactic event stream of a `git-config` file.
pub struct Events {
    pub backing: std.ArrayList(u8) = std.ArrayList(u8).empty,
    pub frontmatter: std.ArrayList(ParseEvent) = std.ArrayList(ParseEvent).empty,
    pub sections: std.ArrayList(ParsedSectionData) = std.ArrayList(ParsedSectionData).empty,

    /// Parse `input` into a self-contained `Events` instance with optional event `filter`.
    pub static fn fromBytes(
        alloc: std.mem.Allocator,
        input: []const u8,
        filter: EventFilterFn?,
    ): EventsResult {
        if (input.len > MAX_SPAN_SIZE) {
            return EventsResult { err: ParseError.inputTooLarge(input.len) };
        }

        let state = ParserState {
            alloc: alloc,
            input: input,
            pos: bomLen(input),
            node: ParseNode.SectionHeader,
            filter: filter,
        };

        // Parse frontmatter (comments, whitespace, newlines, and Git-compatible global key/value pairs)
        while (!state.isEof()) {
            const before = state.pos;
            if (c := state.parseComment()) {
                if (!state.dispatch(ParseEvent.makeComment(c))) {
                    state.deinitOnError();
                    return EventsResult { err: ParseError.outOfMemory() };
                }
            } else if (ws := state.takeSpaces1()) {
                if (!state.dispatch(ParseEvent.makeWhitespace(ws))) {
                    state.deinitOnError();
                    return EventsResult { err: ParseError.outOfMemory() };
                }
            } else if (nl := state.takeNewlines1()) {
                if (!state.dispatch(ParseEvent.makeNewline(nl))) {
                    state.deinitOnError();
                    return EventsResult { err: ParseError.outOfMemory() };
                }
            } else if (state.input[state.pos] != '[') {
                state.node = ParseNode.SectionHeader;
                if (!state.parseKeyValuePair()) {
                    const is_oom = state.oom;
                    const err_line = countNewlinesBefore(input, state.pos);
                    const err_node = state.node;
                    const err_rem = state.remaining();
                    state.deinitOnError();
                    if (is_oom) return EventsResult { err: ParseError.outOfMemory() };
                    return EventsResult { err: ParseError.parse(alloc, err_line, err_node, err_rem) };
                }
            }

            if (state.pos == before) break;
        }

        // Parse sections until EOF
        while (!state.isEof()) {
            if (!state.parseSection()) {
                const is_oom = state.oom;
                const err_line = countNewlinesBefore(input, state.pos);
                const err_node = state.node;
                const err_rem = state.remaining();
                state.deinitOnError();
                if (is_oom) return EventsResult { err: ParseError.outOfMemory() };
                return EventsResult { err: ParseError.parse(alloc, err_line, err_node, err_rem) };
            }
        }

        if (!state.finalize()) {
            state.deinitOnError();
            return EventsResult { err: ParseError.outOfMemory() };
        }

        let backing = OwnedBytes.init(alloc);
        backing.appendSlice(input) catch {
            state.deinitOnError();
            return EventsResult { err: ParseError.outOfMemory() };
        };

        return EventsResult {
            value: Events {
                backing: backing,
                frontmatter: state.frontmatter,
                sections: state.sections,
            },
        };
    }

    /// Convenience wrapper matching `Events::from_str`.
    pub static fn fromStr(alloc: std.mem.Allocator, input: []const u8): EventsResult {
        return Events.fromBytes(alloc, input, null);
    }

    /// Return the number of frontmatter events.
    pub fn frontmatterLen(): usize {
        return _.frontmatter.items.len;
    }

    /// Return frontmatter event at `idx` as a borrowed `EventRef`.
    pub fn frontmatterAt(idx: usize): EventRef {
        return _.frontmatter.items[idx].asRefIn(_.backing.items);
    }

    /// Return the number of parsed sections.
    pub fn sectionsLen(): usize {
        return _.sections.items.len;
    }

    /// Return a borrowed view of section at `idx`.
    pub fn sectionAt(*_, idx: usize): SectionParseRef {
        return SectionParseRef {
            header: &_.sections.items[idx].header,
            events: _.sections.items[idx].events.items,
            backing: _.backing.items,
        };
    }

    /// Collect all events (frontmatter + all sections with headers) into an owned `ArrayList(EventRef)`.
    pub fn collectAllEvents(*_, alloc: std.mem.Allocator): std.ArrayList(EventRef)? {
        let out = std.ArrayList(EventRef).empty;
        errdefer out.deinit(alloc);

        for (i of 0.._.frontmatter.items.len) {
            out.append(alloc, _.frontmatter.items[i].asRefIn(_.backing.items)) catch return null;
        }
        let s: usize = 0;
        while (s < _.sections.items.len) : (s += 1) {
            const sec = _.sectionAt(s);
            out.append(alloc, sec.headerEvent()) catch return null;
            for (j of 0..sec.events.len) {
                out.append(alloc, sec.events[j].asRefIn(_.backing.items)) catch return null;
            }
        }
        return out;
    }

    /// Reconstruct the entire parsed config file back into bytes.
    pub fn toOwnedBytes(alloc: std.mem.Allocator): ([]u8)? {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);

        for (i of 0.._.frontmatter.items.len) {
            if (!_.frontmatter.items[i].writeToIn(alloc, _.backing.items, &out)) return null;
        }
        for (s of 0.._.sections.items.len) {
            const sec = &_.sections.items[s];
            if (!sec.header.writeToIn(alloc, _.backing.items, &out)) return null;
            for (j of 0..sec.events.items.len) {
                if (!sec.events.items[j].writeToIn(alloc, _.backing.items, &out)) return null;
            }
        }
        return out.toOwnedSlice(alloc) catch null;
    }

    /// Release all memory owned by this `Events` instance.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.backing.deinit(alloc);
        for (i of 0.._.frontmatter.items.len) {
            _.frontmatter.items[i].deinit(alloc);
        }
        _.frontmatter.deinit(alloc);
        for (i of 0.._.sections.items.len) {
            _.sections.items[i].deinit(alloc);
        }
        _.sections.deinit(alloc);
    }
}

/// Result wrapper for `Events.fromBytes` and `Events.fromStr`.
pub struct EventsResult {
    pub value: Events = Events {},
    pub err: ParseError = ParseError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}
