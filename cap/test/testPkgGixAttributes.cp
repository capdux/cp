// cap/test/testPkgGixAttributes.cp — Comprehensive tests for `gix-attributes`
const std = @import("std");
import { expect, expect_eq } from "cap:test";
import {
    parse,
    NameRef,
    StateRef,
    Source,
    Case,
    Search,
    MetadataCollection,
    Outcome,
} from "gix-attributes";

fn main(): !void {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // 1. Attribute name validation
    {
        const ok_name = NameRef.tryFrom("eol-lf_1.0")?;
        expect(std.mem.eql(u8, ok_name.asStr(), "eol-lf_1.0"));
        expect(NameRef.tryFrom("") == error.InvalidAttributeName);
        expect(NameRef.tryFrom("-leading-dash") == error.InvalidAttributeName);
        expect(NameRef.tryFrom("bad space") == error.InvalidAttributeName);
    }

    // 2. Line-by-line parsing (BOM, comments, quoted patterns, macros, states)
    {
        const input = "\xEF\xBB\xBF# comment\n*.sh text eol=lf -crlf !custom\n\"a\\tb.txt\" diff=python\n[attr]mybin -diff -merge -text\n";
        let lines = parse(input);

        let l1 = (lines.next(alloc)?).?;
        defer l1.deinit(alloc);
        expect_eq(l1.line_no, 2);
        const a1 = (l1.attrs.next()?).?;
        expect(std.mem.eql(u8, a1.name.asStr(), "text"));
        expect(a1.state.isSet());
        const a2 = (l1.attrs.next()?).?;
        expect(std.mem.eql(u8, a2.name.asStr(), "eol"));
        expect(std.mem.eql(u8, a2.state.asBytes().?, "lf"));
        const a3 = (l1.attrs.next()?).?;
        expect(std.mem.eql(u8, a3.name.asStr(), "crlf"));
        expect(a3.state.isUnset());
        const a4 = (l1.attrs.next()?).?;
        expect(std.mem.eql(u8, a4.name.asStr(), "custom"));
        expect(a4.state.isUnspecified());

        let l2 = (lines.next(alloc)?).?;
        defer l2.deinit(alloc);
        expect_eq(l2.line_no, 3);
        expect(std.mem.eql(u8, l2.kind.pattern.text, "a\tb.txt"));

        let l3 = (lines.next(alloc)?).?;
        defer l3.deinit(alloc);
        expect_eq(l3.line_no, 4);
        expect(std.mem.eql(u8, l3.kind.macro.asStr(), "mybin"));
    }

    // 3. Negative pattern rejection & reserved builtin_ prefix rejection
    {
        let lines = parse("!negated.txt text\n");
        expect(lines.next(alloc) == error.NegativePatternNotAllowed);

        let lines2 = parse("*.txt builtin_foo\n");
        let l = (lines2.next(alloc)?).?;
        defer l.deinit(alloc);
        expect(l.attrs.next() == error.ReservedBuiltinPrefix);
    }

    // 4. Search + Selection + Precedence (upstream doc example)
    {
        let search = Search.init();
        defer search.deinit(alloc);
        let collection = MetadataCollection.init(alloc);
        defer collection.deinit(alloc);

        search.addPatternsBuffer(alloc, "*.sh text eol=lf\n", "<memory>", null, &collection, true)?;

        let out = Outcome.init();
        defer out.deinit(alloc);
        const sel: [2][]const u8 = .{ "text", "eol" };
        out.initializeWithSelection(alloc, &collection, &sel)?;

        const matched = search.patternMatchingRelativePath(alloc, "script.sh", Case.Sensitive, false, &out)?;
        expect(matched);

        let results = out.collectSelected(alloc)?;
        defer results.deinit(alloc);
        expect_eq(results.items.len, 2);
        const s0 = results.items[0].assignment.toString(alloc)?;
        const s1 = results.items[1].assignment.toString(alloc)?;
        expect(std.mem.eql(u8, s0, "text"));
        expect(std.mem.eql(u8, s1, "eol=lf"));
    }

    // 5. Built-in `[attr]binary` macro expansion via `Search.newGlobals`
    {
        let io_impl = std.Io.Threaded.init(std.heap.page_allocator, .{});
        defer io_impl.deinit();
        const io = io_impl.io();

        let collection = MetadataCollection.init(alloc);
        defer collection.deinit(alloc);
        let search = Search.newGlobals(alloc, io, &.{}, &collection)?;
        defer search.deinit(alloc);

        search.addPatternsBuffer(alloc, "*.png binary\n", ".gitattributes", null, &collection, true)?;

        let out = Outcome.init();
        defer out.deinit(alloc);
        const sel: [4][]const u8 = .{ "binary", "diff", "merge", "text" };
        out.initializeWithSelection(alloc, &collection, &sel)?;

        const matched = search.patternMatchingRelativePath(alloc, "assets/logo.png", Case.Sensitive, false, &out)?;
        expect(matched);

        let results = out.collectSelected(alloc)?;
        defer results.deinit(alloc);
        expect(results.items[0].assignment.state.isSet());
        expect(results.items[1].assignment.state.isUnset());
        expect(results.items[2].assignment.state.isUnset());
        expect(results.items[3].assignment.state.isUnset());
        // Expanded attributes record their parent macro ID
        expect(results.items[1].kind.sourceId() != null);
    }

    // 6. Source storage location resolution
    {
        const local_path = Source.Local.storageLocation(alloc, false, null, null, null)?;
        expect(std.mem.eql(u8, local_path.?, "info/attributes"));
        const sys_disabled = Source.System.storageLocation(alloc, true, null, null, null)?;
        expect(sys_disabled == null);
        const xdg_path = Source.Git.storageLocation(alloc, false, "/tmp/xdg", null, null)?;
        expect(std.mem.eql(u8, xdg_path.?, "/tmp/xdg/git/attributes"));
    }
}
