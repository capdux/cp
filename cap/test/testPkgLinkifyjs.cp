import {
    find,
    findByType,
    tokenize,
    testLink,
    linkifyStr,
    linkifyHtml,
    isKnownTld,
    LinkifyOptions,
    LinkifyContext,
    MultiTokenKind,
    FsmGraph,
    findHashtags,
    findMentions,
    findTickets,
    findIpv4Addresses,
    extractDomain,
    stripProtocol,
} from "../../packages/linkifyjs/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;

    // 1. Find URLs & emails with balanced parens and stripped trailing punctuation
    const text = "Visit https://en.wikipedia.org/wiki/CP_(lang), github.com/cp-lang/cp, or email dev+team@example.org!";
    const links = try find(alloc, text, LinkifyOptions{ default_protocol: "https" });
    try std.testing.expectEqual(@as(usize, 3), links.len);
    try std.testing.expectEqual(MultiTokenKind.url, links[0].kind);
    try std.testing.expectEqualStrings("https://en.wikipedia.org/wiki/CP_(lang)", links[0].href);
    try std.testing.expectEqual(MultiTokenKind.url, links[1].kind);
    try std.testing.expectEqualStrings("https://github.com/cp-lang/cp", links[1].href);
    try std.testing.expectEqual(MultiTokenKind.email, links[2].kind);
    try std.testing.expectEqualStrings("mailto:dev+team@example.org", links[2].href);

    // 2. Type filtering & testLink
    const emails = try findByType(alloc, text, .email, LinkifyOptions{});
    try std.testing.expectEqual(@as(usize, 1), emails.len);
    try std.testing.expect(try testLink(alloc, "https://example.com/ok", .url));
    try std.testing.expect(try testLink(alloc, "alice@example.io", .email));
    try std.testing.expect(!(try testLink(alloc, "not a link", null)));

    // 3. TLD validation & punycode
    try std.testing.expect(isKnownTld("com"));
    try std.testing.expect(isKnownTld("DEV"));
    try std.testing.expect(isKnownTld("xn--p1ai"));
    try std.testing.expect(!isKnownTld("notarealtldxyz"));

    // 4. Custom protocols via LinkifyContext
    let lctx = LinkifyContext.init(alloc);
    try lctx.registerCustomProtocol("slack", false);
    const custom = try lctx.find("Open slack://channel/general now", null, LinkifyOptions{});
    try std.testing.expectEqual(@as(usize, 1), custom.len);
    try std.testing.expectEqualStrings("slack://channel/general", custom[0].href);

    // 5. HTML linkification skips existing <a> and <code> tags
    const html_in = "<p>See example.com and <a href=\"https://a.io\">a.io</a> plus <code>b.com</code></p>";
    const html_out = try linkifyHtml(alloc, html_in, LinkifyOptions{ default_protocol: "https", class_name: "lnk" }, &.{});
    try std.testing.expect(std.mem.indexOf(u8, html_out, "<a href=\"https://example.com\" class=\"lnk\">example.com</a>") != null);
    try std.testing.expect(std.mem.indexOf(u8, html_out, "<code>b.com</code>") != null);

    // 6. Plugins: hashtags, mentions, tickets, IPv4 & domain helpers
    const tags = try findHashtags(alloc, "Hello #cplang and #zig", "/tags/");
    try std.testing.expectEqual(@as(usize, 2), tags.len);
    try std.testing.expectEqualStrings("/tags/cplang", tags[0].href);

    const mentions = try findMentions(alloc, "Ping @alice_dev please", "/u/");
    try std.testing.expectEqual(@as(usize, 1), mentions.len);
    try std.testing.expectEqualStrings("/u/alice_dev", mentions[0].href);

    const tickets = try findTickets(alloc, "Fixes #42 and #108", "/issues/");
    try std.testing.expectEqual(@as(usize, 2), tickets.len);

    const ips = try findIpv4Addresses(alloc, "Server at 192.168.1.10:8080 ready", "http");
    try std.testing.expectEqual(@as(usize, 1), ips.len);
    try std.testing.expectEqualStrings("http://192.168.1.10:8080", ips[0].href);

    try std.testing.expectEqualStrings("example.com", extractDomain("https://user@example.com:8443/path"));
    try std.testing.expectEqualStrings("example.com/a", stripProtocol("https://example.com/a"));

    // 7. FSM graph trie
    let fsm = try FsmGraph.init(alloc);
    * = try fsm.insertWord("https", 1);
    try std.testing.expectEqual(@as(u16, 1), fsm.matchExactIgnoreCase("HTTPS").?);
    try std.testing.expect(fsm.matchExactIgnoreCase("ftp") == null);
}
