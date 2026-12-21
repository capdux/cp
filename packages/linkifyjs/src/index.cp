// Source: npm/linkifyjs@4.4.0 (https://github.com/nfrasser/linkifyjs, MIT) | Upstream LOC: 1913 -> CP LOC: 1584 (82.8%)
import {
    IANA_TLDS,
    EXTRA_IANA_TLDS,
    TAIL_IANA_TLDS,
    EXTRA_END_TLDS,
    CustomScheme,
    DEFAULT_SLASH_SCHEMES,
    DEFAULT_NO_SLASH_SCHEMES,
    isPunycodeTld,
    isKnownTld,
    isValidSchemeName,
    eqAsciiIgnoreCase,
    isKnownSlashScheme,
    isKnownNoSlashScheme,
} from "./tlds.cp";
import {
    TextTokenKind,
    TextToken,
    isNonAsciiWordCodepoint,
    scanTokens,
    isWordLikeToken,
    isDomainPartToken,
    isEmailLocalToken,
    isUrlTailToken,
} from "./scanner.cp";
import {
    MultiTokenKind,
    MultiToken,
    DomainScanResult,
    parseMultiTokens,
} from "./parser.cp";
import {
    LinkifyOptions,
    LinkMatch,
    tokenKindName,
    parseKindFilter,
    formatHref,
    formatDisplayValue,
    appendHtmlEscaped,
    renderAnchorTag,
    shouldLinkifyToken,
} from "./options.cp";
import {
    Transition,
    FsmState,
    FsmGraph,
    isValidHostnameLabel,
} from "./state.cp";
import {
    DEFAULT_IGNORED_HTML_TAGS,
    linkifyStr,
    linkifyHtml,
} from "./html.cp";
import {
    PluginMatchKind,
    PluginMatch,
    findHashtags,
    findMentions,
    findTickets,
    findIpv4Addresses,
    stripProtocol,
    extractDomain,
    stripTrailingSlash,
} from "./plugins.cp";
const std = @import("std");

/// Stateful LinkifyJS instance supporting custom protocol registration and reset.
pub struct LinkifyContext {
    alloc: std.mem.Allocator;
    custom_schemes: std.ArrayList(CustomScheme) = .empty;

    pub static fn init(alloc: std.mem.Allocator): LinkifyContext {
        return LinkifyContext{ alloc: alloc };
    }

    pub fn registerCustomProtocol(*_, scheme: []const u8, optional_slash_slash: bool): !void {
        if (!isValidSchemeName(scheme)) return;
        for (existing of _.custom_schemes.items) {
            if (eqAsciiIgnoreCase(existing.name, scheme)) return;
        }
        try _.custom_schemes.append(_.alloc, CustomScheme{
            name: scheme,
            optional_slash_slash: optional_slash_slash,
        });
    }

    pub fn reset(*_) {
        _.custom_schemes.clearRetainingCapacity();
    }

    pub fn tokenize(input: []const u8): ![]MultiToken {
        const raw = try scanTokens(_.alloc, input, _.custom_schemes.items);
        defer { unsafe { _.alloc.free(raw); } }
        return parseMultiTokens(_.alloc, input, raw);
    }

    pub fn find(input: []const u8, type_filter: MultiTokenKind?, opts: LinkifyOptions): ![]LinkMatch {
        let effective = LinkifyOptions{
            default_protocol: opts.default_protocol,
            class_name: opts.class_name,
            rel: opts.rel,
            target: opts.target,
            nl2br: opts.nl2br,
            truncate: opts.truncate,
            validate_url: opts.validate_url,
            validate_email: opts.validate_email,
            custom_schemes: _.custom_schemes.items,
        };
        return findWithOptions(_.alloc, input, type_filter, effective);
    }

    pub fn testLink(input: []const u8, type_filter: MultiTokenKind?): !bool {
        const tokens = try _.tokenize(input);
        defer { unsafe { _.alloc.free(tokens); } }
        if (tokens.len != 1) return false;
        const tok = tokens[0];
        if (!tok.is_link) return false;
        if (tf := type_filter) {
            return tok.kind == tf;
        }
        return true;
    }
}

/// Tokenizes `input` into `MultiToken`s (`text`, `url`, `email`, `nl`).
pub fn tokenize(alloc: std.mem.Allocator, input: []const u8): ![]MultiToken {
    const raw = try scanTokens(alloc, input, &.{});
    defer { unsafe { alloc.free(raw); } }
    return parseMultiTokens(alloc, input, raw);
}

/// Finds all links (optionally filtered by `type_filter`) in `input`.
pub fn findWithOptions(alloc: std.mem.Allocator, input: []const u8, type_filter: MultiTokenKind?, opts: LinkifyOptions): ![]LinkMatch {
    const raw = try scanTokens(alloc, input, opts.custom_schemes);
    defer { unsafe { alloc.free(raw); } }
    const multi = try parseMultiTokens(alloc, input, raw);
    defer { unsafe { alloc.free(multi); } }

    let matches: std.ArrayList(LinkMatch) = .empty;
    for (tok of multi) {
        if (!shouldLinkifyToken(tok, opts)) continue;
        if (tf := type_filter) {
            if (tok.kind != tf) continue;
        }
        const href = try formatHref(alloc, tok, opts);
        try matches.append(alloc, LinkMatch{
            kind: tok.kind,
            value: tok.value,
            href: href,
            is_link: true,
            start: tok.start,
            end: tok.end,
        });
    }
    return matches.toOwnedSlice(alloc);
}

pub fn find(alloc: std.mem.Allocator, input: []const u8, opts: LinkifyOptions): ![]LinkMatch {
    return findWithOptions(alloc, input, null, opts);
}

pub fn findByType(alloc: std.mem.Allocator, input: []const u8, kind: MultiTokenKind, opts: LinkifyOptions): ![]LinkMatch {
    return findWithOptions(alloc, input, kind, opts);
}

/// Returns true if the entire `input` string is a single valid link (optionally of `type_filter`).
pub fn testLink(alloc: std.mem.Allocator, input: []const u8, type_filter: MultiTokenKind?): !bool {
    const tokens = try tokenize(alloc, input);
    defer { unsafe { alloc.free(tokens); } }
    if (tokens.len != 1) return false;
    if (!tokens[0].is_link) return false;
    if (tf := type_filter) {
        return tokens[0].kind == tf;
    }
    return true;
}

export {
    IANA_TLDS,
    EXTRA_IANA_TLDS,
    TAIL_IANA_TLDS,
    EXTRA_END_TLDS,
    CustomScheme,
    DEFAULT_SLASH_SCHEMES,
    DEFAULT_NO_SLASH_SCHEMES,
    isPunycodeTld,
    isKnownTld,
    isValidSchemeName,
    eqAsciiIgnoreCase,
    isKnownSlashScheme,
    isKnownNoSlashScheme,
    TextTokenKind,
    TextToken,
    isNonAsciiWordCodepoint,
    scanTokens,
    isWordLikeToken,
    isDomainPartToken,
    isEmailLocalToken,
    isUrlTailToken,
    MultiTokenKind,
    MultiToken,
    DomainScanResult,
    parseMultiTokens,
    LinkifyOptions,
    LinkMatch,
    tokenKindName,
    parseKindFilter,
    formatHref,
    formatDisplayValue,
    appendHtmlEscaped,
    renderAnchorTag,
    shouldLinkifyToken,
    Transition,
    FsmState,
    FsmGraph,
    isValidHostnameLabel,
    DEFAULT_IGNORED_HTML_TAGS,
    linkifyStr,
    linkifyHtml,
    PluginMatchKind,
    PluginMatch,
    findHashtags,
    findMentions,
    findTickets,
    findIpv4Addresses,
    stripProtocol,
    extractDomain,
    stripTrailingSlash,
};
