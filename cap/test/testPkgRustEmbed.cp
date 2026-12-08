import * as rust_embed from "../../packages/rust-embed/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;
    let store = rust_embed.EmbedStore.init(alloc);
    defer store.deinit();

    try store.insert("index.html", "<h1>Hello</h1>", "text/html");
    try store.insert("app.js", "console.log(1);", "application/javascript");

    const f = store.get("index.html") orelse return error.MissingIndexHtml;
    if (!std.mem.eql(u8, f.data, "<h1>Hello</h1>")) return error.DataMismatch;
    if (!std.mem.eql(u8, f.metadata.mimetype(), "text/html")) return error.MimeMismatch;
    if (store.get("missing.txt") != null) return error.UnexpectedHit;

    let it = store.iter();
    let count: usize = 0;
    while (p := it.next()) {
        * = p;
        count += 1;
    }
    if (count != 2) return error.IterCountMismatch;

    const all_names = try store.names(alloc);
    defer alloc.free(all_names);
    if (all_names.len != 2 or !std.mem.eql(u8, all_names[0], "index.html")) return error.NamesMismatch;

    print("testPkgRustEmbed: ALL PASSED\n");
}
