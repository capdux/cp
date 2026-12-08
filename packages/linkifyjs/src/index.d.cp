// Type definitions for CP

import { IANA_TLDS, EXTRA_IANA_TLDS, TAIL_IANA_TLDS, EXTRA_END_TLDS, CustomScheme, DEFAULT_SLASH_SCHEMES, DEFAULT_NO_SLASH_SCHEMES, isPunycodeTld, isKnownTld, isValidSchemeName, eqAsciiIgnoreCase, isKnownSlashScheme, isKnownNoSlashScheme } from "./tlds.cp";
import { TextTokenKind, TextToken, isNonAsciiWordCodepoint, scanTokens, isWordLikeToken, isDomainPartToken, isEmailLocalToken, isUrlTailToken } from "./scanner.cp";
import { MultiTokenKind, MultiToken, DomainScanResult, parseMultiTokens } from "./parser.cp";
import { LinkifyOptions, LinkMatch, tokenKindName, parseKindFilter, formatHref, formatDisplayValue, appendHtmlEscaped, renderAnchorTag, shouldLinkifyToken } from "./options.cp";
import { Transition, FsmState, FsmGraph, isValidHostnameLabel } from "./state.cp";
import { DEFAULT_IGNORED_HTML_TAGS, linkifyStr, linkifyHtml } from "./html.cp";
import { PluginMatchKind, PluginMatch, findHashtags, findMentions, findTickets, findIpv4Addresses, stripProtocol, extractDomain, stripTrailingSlash } from "./plugins.cp";
export class LinkifyContext {
    alloc: std.mem.Allocator,
    custom_schemes: std.ArrayList(CustomScheme),
    fn init(alloc: std.mem.Allocator): LinkifyContext;
    fn registerCustomProtocol(_: auto, scheme: &[]u8, optional_slash_slash: bool): !void;
    fn reset(_: auto);
    fn tokenize(input: &[]u8): ![]MultiToken;
    fn find(input: &[]u8, type_filter: MultiTokenKind?, opts: LinkifyOptions): ![]LinkMatch;
    fn testLink(input: &[]u8, type_filter: MultiTokenKind?): !bool;
}

export fn tokenize(alloc: std.mem.Allocator, input: &[]u8): ![]MultiToken;
export fn findWithOptions(alloc: std.mem.Allocator, input: &[]u8, type_filter: MultiTokenKind?, opts: LinkifyOptions): ![]LinkMatch;
export fn find(alloc: std.mem.Allocator, input: &[]u8, opts: LinkifyOptions): ![]LinkMatch;
export fn findByType(alloc: std.mem.Allocator, input: &[]u8, kind: MultiTokenKind, opts: LinkifyOptions): ![]LinkMatch;
export fn testLink(alloc: std.mem.Allocator, input: &[]u8, type_filter: MultiTokenKind?): !bool;
