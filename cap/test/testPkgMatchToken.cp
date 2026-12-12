const std = @import("std");
import * as mt from "../../packages/match-token/src/index.cp";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    const input =
        \\token {
        \\    CommentToken(text) => 1,
        \\    tag @ <base> <link> <meta> => 2,
        \\    </head> => 3,
        \\    </body> </html> </br> => else,
        \\    tag @ </_> => 4,
        \\    token => 5,
        \\}
    ;
    const expanded = try mt.matchToken(allocator, input);
    defer allocator.free(expanded);

    if (std.mem.indexOf(u8, expanded, "match token {") == null) return error.MissingMatch;
    if (std.mem.indexOf(u8, expanded, "CommentToken(text) => 1,") == null) return error.MissingCommentArm;
    if (std.mem.indexOf(u8, expanded, "local_name!(\"base\")") == null) return error.MissingBaseTag;
    if (std.mem.indexOf(u8, expanded, "local_name!(\"body\")") == null) return error.MissingElseBody;
    if (std.mem.indexOf(u8, expanded, "(true, crate::tree_builder::types::Token::Tag(tag @ crate::tokenizer::Tag { kind: crate::tokenizer::EndTag, .. })) => 4,") == null) {
        return error.MissingWildcardEndTag;
    }
    if (std.mem.indexOf(u8, expanded, "(_, token) => 5,") == null) return error.MissingLastArm;

    // Duplicate tag rejected
    const dup_input = "token { <a> => 1, <a> => 2, _ => 3 }";
    const dup_res = mt.matchToken(allocator, dup_input);
    try std.testing.expectError(mt.MatchTokenError.DuplicateTag, dup_res);

    // Wildcard combined with specific tag rejected
    const bad_wild = "token { <_> <a> => 1, _ => 2 }";
    const wild_res = mt.matchToken(allocator, bad_wild);
    try std.testing.expectError(mt.MatchTokenError.WildcardMustAppearAlone, wild_res);

    std.debug.print("testPkgMatchToken: PASS\n", .{});
}
