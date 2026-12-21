// WHATWG URLPattern Constructor String Parser state machine.
// Mirrors crates.io/urlpattern@0.6.0 src/constructor_parser.rs.

const std = @import("std");
import { UrlPatternErr } from "./error.cp";
import { Token, TokenType, TokenizePolicy, tokenize } from "./tokenizer.cp";
import { isSpecialScheme } from "./quirks.cp";

/// Dictionary of optional URLPattern component strings (mirrors `URLPatternInit`).
pub struct UrlPatternInit {
    protocol: ([]const u8)? = null;
    username: ([]const u8)? = null;
    password: ([]const u8)? = null;
    hostname: ([]const u8)? = null;
    port: ([]const u8)? = null;
    pathname: ([]const u8)? = null;
    search: ([]const u8)? = null;
    hash: ([]const u8)? = null;
    base_url: ([]const u8)? = null;

    pub static fn empty(): UrlPatternInit {
        return .{};
    }

    pub fn hasAnyComponent(): bool {
        return _.protocol != null or
            _.username != null or
            _.password != null or
            _.hostname != null or
            _.port != null or
            _.pathname != null or
            _.search != null or
            _.hash != null;
    }
}

/// Owned version of `UrlPatternInit` produced by `parseConstructorString`.
pub struct OwnedPatternInit {
    protocol: ([]u8)? = null;
    username: ([]u8)? = null;
    password: ([]u8)? = null;
    hostname: ([]u8)? = null;
    port: ([]u8)? = null;
    pathname: ([]u8)? = null;
    search: ([]u8)? = null;
    hash: ([]u8)? = null;
    base_url: ([]u8)? = null;

    pub fn asInit(): UrlPatternInit {
        return UrlPatternInit {
            .protocol = _.protocol,
            .username = _.username,
            .password = _.password,
            .hostname = _.hostname,
            .port = _.port,
            .pathname = _.pathname,
            .search = _.search,
            .hash = _.hash,
            .base_url = _.base_url,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (v := _.protocol) unsafe { allocator.free(v); }
        if (v := _.username) unsafe { allocator.free(v); }
        if (v := _.password) unsafe { allocator.free(v); }
        if (v := _.hostname) unsafe { allocator.free(v); }
        if (v := _.port) unsafe { allocator.free(v); }
        if (v := _.pathname) unsafe { allocator.free(v); }
        if (v := _.search) unsafe { allocator.free(v); }
        if (v := _.hash) unsafe { allocator.free(v); }
        if (v := _.base_url) unsafe { allocator.free(v); }
        _.protocol = null;
        _.username = null;
        _.password = null;
        _.hostname = null;
        _.port = null;
        _.pathname = null;
        _.search = null;
        _.hash = null;
        _.base_url = null;
    }
}

enum CtorState: u8 {
    Init = 0,
    Authority = 1,
    Protocol = 2,
    Username = 3,
    Password = 4,
    Hostname = 5,
    Port = 6,
    Pathname = 7,
    Search = 8,
    Hash = 9,
    Done = 10,
}

struct ConstructorParser {
    input: []const u8;
    tokens: []const Token;
    result: OwnedPatternInit = .{};
    component_start: usize = 0;
    token_index: usize = 0;
    token_increment: usize = 1;
    group_depth: usize = 0;
    hostname_ipv6_depth: usize = 0;
    protocol_matches_special: bool = false;
    state: CtorState = CtorState.Init;

    fn isNonSpecialPatternChar(index: usize, value: u8): bool {
        if (index >= _.tokens.len) return false;
        const tok = _.tokens[index];
        if (tok.value.len != 1 or tok.value[0] != value) return false;
        return tok.kind == TokenType.Char or
            tok.kind == TokenType.EscapedChar or
            tok.kind == TokenType.InvalidChar;
    }

    fn isProtocolSuffix(): bool {
        return _.isNonSpecialPatternChar(_.token_index, ':');
    }

    fn nextIsAuthoritySlashes(): bool {
        return _.isNonSpecialPatternChar(_.token_index + 1, '/') and
            _.isNonSpecialPatternChar(_.token_index + 2, '/');
    }

    fn isIdentityTerminator(): bool {
        return _.isNonSpecialPatternChar(_.token_index, '@');
    }

    fn isPasswordPrefix(): bool {
        return _.isNonSpecialPatternChar(_.token_index, ':');
    }

    fn isPortPrefix(): bool {
        return _.isNonSpecialPatternChar(_.token_index, ':');
    }

    fn isPathnameStart(): bool {
        return _.isNonSpecialPatternChar(_.token_index, '/');
    }

    fn isSearchPrefix(): bool {
        if (_.isNonSpecialPatternChar(_.token_index, '?')) return true;
        if (_.token_index >= _.tokens.len) return false;
        const tok = _.tokens[_.token_index];
        if (tok.value.len != 1 or tok.value[0] != '?') return false;
        if (_.token_index == 0) return true;
        const prev = _.tokens[_.token_index - 1];
        return prev.kind != TokenType.Name and
            prev.kind != TokenType.Regexp and
            prev.kind != TokenType.Close and
            prev.kind != TokenType.Asterisk;
    }

    fn isHashPrefix(): bool {
        return _.isNonSpecialPatternChar(_.token_index, '#');
    }

    fn isGroupOpen(): bool {
        return _.token_index < _.tokens.len and _.tokens[_.token_index].kind == TokenType.Open;
    }

    fn isGroupClose(): bool {
        return _.token_index < _.tokens.len and _.tokens[_.token_index].kind == TokenType.Close;
    }

    fn isIpv6Open(): bool {
        return _.isNonSpecialPatternChar(_.token_index, '[');
    }

    fn isIpv6Close(): bool {
        return _.isNonSpecialPatternChar(_.token_index, ']');
    }

    fn makeComponentString(allocator: std.mem.Allocator): ([]u8)! {
        const start_tok = _.tokens[_.component_start];
        const end_tok = _.tokens[_.token_index];
        return unsafe { allocator.dupe(u8, _.input[start_tok.index..end_tok.index]) };
    }

    fn rewind(*_) {
        _.token_index = _.component_start;
        _.token_increment = 0;
    }

    fn rewindAndSetState(*_, new_state: CtorState) {
        _.rewind();
        _.state = new_state;
    }

    fn computeProtocolMatchesSpecial(*_) {
        if (proto := _.result.protocol) {
            // Check if literal protocol is special, or if wildcard `*` could match special scheme
            if (isSpecialScheme(proto) or std.mem.eql(u8, proto, "*")) {
                _.protocol_matches_special = true;
            }
        }
    }

    fn changeState(*_, allocator: std.mem.Allocator, new_state: CtorState, skip: usize): void! {
        if (_.state != CtorState.Init and _.state != CtorState.Authority and _.state != CtorState.Done) {
            const val = try _.makeComponentString(allocator);
            switch (_.state) {
                CtorState.Protocol => {
                    if (old := _.result.protocol) unsafe { allocator.free(old); }
                    _.result.protocol = val;
                },
                CtorState.Username => {
                    if (old := _.result.username) unsafe { allocator.free(old); }
                    _.result.username = val;
                },
                CtorState.Password => {
                    if (old := _.result.password) unsafe { allocator.free(old); }
                    _.result.password = val;
                },
                CtorState.Hostname => {
                    if (old := _.result.hostname) unsafe { allocator.free(old); }
                    _.result.hostname = val;
                },
                CtorState.Port => {
                    if (old := _.result.port) unsafe { allocator.free(old); }
                    _.result.port = val;
                },
                CtorState.Pathname => {
                    if (old := _.result.pathname) unsafe { allocator.free(old); }
                    _.result.pathname = val;
                },
                CtorState.Search => {
                    if (old := _.result.search) unsafe { allocator.free(old); }
                    _.result.search = val;
                },
                CtorState.Hash => {
                    if (old := _.result.hash) unsafe { allocator.free(old); }
                    _.result.hash = val;
                },
                else => unsafe { allocator.free(val) },
            }
        }

        if (_.state != CtorState.Init and new_state != CtorState.Done) {
            if ((_.state == CtorState.Protocol or _.state == CtorState.Authority or _.state == CtorState.Username or _.state == CtorState.Password) and
                (new_state == CtorState.Pathname or new_state == CtorState.Search or new_state == CtorState.Hash))
            {
                if (_.result.hostname == null) {
                    _.result.hostname = try unsafe { allocator.alloc(u8, 0) };
                }
            }
            if ((_.state == CtorState.Protocol or _.state == CtorState.Authority or _.state == CtorState.Username or _.state == CtorState.Password or _.state == CtorState.Hostname or _.state == CtorState.Port) and
                (new_state == CtorState.Search or new_state == CtorState.Hash))
            {
                if (_.result.pathname == null) {
                    if (_.protocol_matches_special) {
                        _.result.pathname = try unsafe { allocator.dupe(u8, "/") };
                    } else {
                        _.result.pathname = try unsafe { allocator.alloc(u8, 0) };
                    }
                }
            }
            if (_.state != CtorState.Search and new_state == CtorState.Hash) {
                if (_.result.search == null) {
                    _.result.search = try unsafe { allocator.alloc(u8, 0) };
                }
            }
        }

        _.state = new_state;
        _.token_index += skip;
        _.component_start = _.token_index;
        _.token_increment = 0;
    }

    fn run(*_, allocator: std.mem.Allocator): void! {
        while (_.token_index < _.tokens.len) {
            _.token_increment = 1;
            const tok = _.tokens[_.token_index];

            if (tok.kind == TokenType.End) {
                if (_.state == CtorState.Init) {
                    _.rewind();
                    if (_.isHashPrefix()) {
                        try _.changeState(allocator, CtorState.Hash, 1);
                    } else if (_.isSearchPrefix()) {
                        try _.changeState(allocator, CtorState.Search, 1);
                    } else {
                        try _.changeState(allocator, CtorState.Pathname, 0);
                    }
                    continue;
                }
                if (_.state == CtorState.Authority) {
                    _.rewindAndSetState(CtorState.Hostname);
                    continue;
                }
                try _.changeState(allocator, CtorState.Done, 0);
                break;
            }

            if (_.isGroupOpen()) {
                _.group_depth += 1;
                _.token_index += _.token_increment;
                continue;
            }
            if (_.group_depth > 0) {
                if (_.isGroupClose()) {
                    _.group_depth -= 1;
                }
                _.token_index += _.token_increment;
                continue;
            }

            switch (_.state) {
                CtorState.Init => {
                    if (_.isProtocolSuffix()) {
                        _.rewindAndSetState(CtorState.Protocol);
                    }
                },
                CtorState.Protocol => {
                    if (_.isProtocolSuffix()) {
                        const proto_val = try _.makeComponentString(allocator);
                        if (old := _.result.protocol) unsafe { allocator.free(old); }
                        _.result.protocol = proto_val;
                        _.computeProtocolMatchesSpecial();

                        let next_state = CtorState.Pathname;
                        let skip: usize = 1;
                        if (_.nextIsAuthoritySlashes()) {
                            next_state = CtorState.Authority;
                            skip = 3;
                        } else if (_.protocol_matches_special) {
                            next_state = CtorState.Authority;
                            skip = 1;
                        }
                        _.state = next_state;
                        _.token_index += skip;
                        _.component_start = _.token_index;
                        _.token_increment = 0;
                    }
                },
                CtorState.Authority => {
                    if (_.isIdentityTerminator()) {
                        _.rewindAndSetState(CtorState.Username);
                    } else if (_.isPathnameStart() or _.isSearchPrefix() or _.isHashPrefix()) {
                        _.rewindAndSetState(CtorState.Hostname);
                    }
                },
                CtorState.Username => {
                    if (_.isPasswordPrefix()) {
                        try _.changeState(allocator, CtorState.Password, 1);
                    } else if (_.isIdentityTerminator()) {
                        try _.changeState(allocator, CtorState.Hostname, 1);
                    }
                },
                CtorState.Password => {
                    if (_.isIdentityTerminator()) {
                        try _.changeState(allocator, CtorState.Hostname, 1);
                    }
                },
                CtorState.Hostname => {
                    if (_.isIpv6Open()) {
                        _.hostname_ipv6_depth += 1;
                    } else if (_.isIpv6Close() and _.hostname_ipv6_depth > 0) {
                        _.hostname_ipv6_depth -= 1;
                    } else if (_.isPortPrefix() and _.hostname_ipv6_depth == 0) {
                        try _.changeState(allocator, CtorState.Port, 1);
                    } else if (_.isPathnameStart()) {
                        try _.changeState(allocator, CtorState.Pathname, 0);
                    } else if (_.isSearchPrefix()) {
                        try _.changeState(allocator, CtorState.Search, 1);
                    } else if (_.isHashPrefix()) {
                        try _.changeState(allocator, CtorState.Hash, 1);
                    }
                },
                CtorState.Port => {
                    if (_.isPathnameStart()) {
                        try _.changeState(allocator, CtorState.Pathname, 0);
                    } else if (_.isSearchPrefix()) {
                        try _.changeState(allocator, CtorState.Search, 1);
                    } else if (_.isHashPrefix()) {
                        try _.changeState(allocator, CtorState.Hash, 1);
                    }
                },
                CtorState.Pathname => {
                    if (_.isSearchPrefix()) {
                        try _.changeState(allocator, CtorState.Search, 1);
                    } else if (_.isHashPrefix()) {
                        try _.changeState(allocator, CtorState.Hash, 1);
                    }
                },
                CtorState.Search => {
                    if (_.isHashPrefix()) {
                        try _.changeState(allocator, CtorState.Hash, 1);
                    }
                },
                CtorState.Hash => {},
                CtorState.Done => break,
            }

            _.token_index += _.token_increment;
        }
    }
}

/// Parses a WHATWG URLPattern constructor string (e.g. `"https://example.com/books/:id?q=*"`)
/// into an `OwnedPatternInit` dictionary.
pub fn parseConstructorString(allocator: std.mem.Allocator, input: []const u8): OwnedPatternInit! {
    const tokens = try tokenize(allocator, input, TokenizePolicy.Lenient);
    defer { unsafe { allocator.free(tokens); } }

    let parser = ConstructorParser {
        .input = input,
        .tokens = tokens,
    };
    errdefer parser.result.deinit(allocator);
    try parser.run(allocator);
    return parser.result;
}
