// packages/lalrpop/src/lexer_scanner_ext.cp
// Streaming token cursor (`StreamingLexer`), multi-token lookahead buffer (`PeekableTokenStream`),
// line/column position tracker, and lexical statistics analyzer for lalrpop@0.23.2.

import { LalrpopError, Span, LineCol, FileText } from "./session.cp";
import { LexedToken, LexerDfa } from "./lexer_dfa.cp";

/// Enriched token carrying resolved 1-based line and column coordinates.
pub struct PositionedToken {
    token: LexedToken;
    start_lc: LineCol;
    end_lc: LineCol;
}

/// Pull-based streaming lexer over a `LexerDfa` and input buffer (zero upfront token-array allocation).
pub struct StreamingLexer {
    dfa: *const LexerDfa;
    input: []const u8;
    pos: usize;
    line: usize;
    col: usize;
    tokens_emitted: usize;
    skipped_bytes: usize;

    pub static fn init(dfa: *const LexerDfa, input: []const u8): StreamingLexer {
        return StreamingLexer {
            dfa: dfa,
            input: input,
            pos: 0,
            line: 1,
            col: 1,
            tokens_emitted: 0,
            skipped_bytes: 0,
        };
    }

    fn advancePos(*_, new_pos: usize) {
        let i = _.pos;
        while (i < new_pos && i < _.input.len) {
            if (_.input[i] == '\n') {
                _.line += 1;
                _.col = 1;
            } else {
                _.col += 1;
            }
            i += 1;
        }
        _.pos = new_pos;
    }

    /// Pull the next non-skip token with 1-based line/column coordinates, or `null` at EOF.
    pub fn next(*_): LalrpopError!PositionedToken? {
        while (_.pos < _.input.len) {
            let start_pos = _.pos;
            let start_lc = LineCol { line: _.line, col: _.col };

            let state: usize = 0;
            let best_end = _.pos;
            let best_tok: usize? = null;
            let best_skip = false;

            let cur = _.pos;
            while (cur < _.input.len) {
                let c = _.input[cur];
                if (c >= 128) break;
                let nxt = _.dfa.states[state].transitions[@as(usize, c)];
                if (nxt < 0) break;
                state = @intCast(nxt);
                cur += 1;
                if (_.dfa.states[state].accept_token != null) {
                    best_end = cur;
                    best_tok = _.dfa.states[state].accept_token;
                    best_skip = _.dfa.states[state].is_skip;
                }
            }

            if (best_tok == null || best_end == start_pos) {
                let ch = _.input[start_pos];
                if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') {
                    _.skipped_bytes += 1;
                    _.advancePos(start_pos + 1);
                    continue;
                }
                return LalrpopError.LexError;
            }

            _.advancePos(best_end);
            if (best_skip) {
                _.skipped_bytes += (best_end - start_pos);
                continue;
            }

            _.tokens_emitted += 1;
            let end_lc = LineCol { line: _.line, col: _.col };
            return PositionedToken {
                token: LexedToken {
                    token_id: best_tok.?,
                    span: Span.new(start_pos, best_end),
                    text: _.input[start_pos..best_end],
                },
                start_lc: start_lc,
                end_lc: end_lc,
            };
        }
        return null;
    }

    pub fn isAtEof(): bool {
        return _.pos >= _.input.len;
    }
}

/// Lookahead-buffered token stream supporting arbitrary `peek(k)` and `consume()` over a `LexedToken` slice.
pub struct PeekableTokenStream {
    tokens: []const LexedToken;
    pos: usize;

    pub static fn init(tokens: []const LexedToken): PeekableTokenStream {
        return PeekableTokenStream { tokens: tokens, pos: 0 };
    }

    pub fn peek(offset: usize): LexedToken? {
        if (_.pos + offset >= _.tokens.len) return null;
        return _.tokens[_.pos + offset];
    }

    pub fn next(*_): LexedToken? {
        if (_.pos >= _.tokens.len) return null;
        let t = _.tokens[_.pos];
        _.pos += 1;
        return t;
    }

    pub fn remaining(): usize {
        if (_.pos >= _.tokens.len) return 0;
        return _.tokens.len - _.pos;
    }

    pub fn rewind(*_, saved_pos: usize) {
        if (saved_pos <= _.tokens.len) {
            _.pos = saved_pos;
        }
    }
}

/// Aggregate statistics over a tokenized input stream.
pub struct TokenStreamStats {
    total_tokens: usize;
    total_bytes: usize;
    longest_token_len: usize;
    shortest_token_len: usize;
    unique_token_ids: usize;
}

pub fn computeTokenStreamStats(tokens: []const LexedToken): TokenStreamStats {
    if (tokens.len == 0) {
        return TokenStreamStats {
            total_tokens: 0,
            total_bytes: 0,
            longest_token_len: 0,
            shortest_token_len: 0,
            unique_token_ids: 0,
        };
    }
    let total_bytes: usize = 0;
    let longest: usize = 0;
    let shortest: usize = tokens[0].text.len;
    let unique: usize = 0;

    let i: usize = 0;
    while (i < tokens.len) {
        let tlen = tokens[i].text.len;
        total_bytes += tlen;
        if (tlen > longest) longest = tlen;
        if (tlen < shortest) shortest = tlen;

        // Check if token_id appeared earlier
        let seen = false;
        let j: usize = 0;
        while (j < i) {
            if (tokens[j].token_id == tokens[i].token_id) {
                seen = true;
                break;
            }
            j += 1;
        }
        if (!seen) unique += 1;
        i += 1;
    }

    return TokenStreamStats {
        total_tokens: tokens.len,
        total_bytes: total_bytes,
        longest_token_len: longest,
        shortest_token_len: shortest,
        unique_token_ids: unique,
    };
}
