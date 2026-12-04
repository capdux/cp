// cap/test/testCapZerotrie.cp
// 1:1 official Rust `zerotrie` API regression tests (`ZeroTrieSimpleAscii`, `ZeroAsciiIgnoreCaseTrie`, `ZeroTrieSimpleAsciiCursor`)

import std from "std";
import { test, expect_eq } from "cap:test";
import {
    KeyValuePair,
    ZeroTrieSimpleAscii,
    ZeroTrieSimpleAsciiOwned,
    ZeroAsciiIgnoreCaseTrieOwned,
} from "../../packages/zerotrie/src/index.cp";

fn main() {
    test("1. @cap/zerotrie — ZeroTrieSimpleAsciiOwned build & exact lookup", () => {
        const alloc: std.mem.Allocator = std.heap.page_allocator;
        const entries: [4]KeyValuePair = [
            KeyValuePair { key: "GET", value: 1 },
            KeyValuePair { key: "POST", value: 2 },
            KeyValuePair { key: "PUT", value: 3 },
            KeyValuePair { key: "DELETE", value: 4 },
        ];
        let res = ZeroTrieSimpleAsciiOwned.tryFromUnsorted(alloc, entries[0..4]);
        expect_eq(res.ok, true);
        expect_eq(res.trie.get("GET") ?? 999, 1 as usize);
        expect_eq(res.trie.get("POST") ?? 999, 2 as usize);
        expect_eq(res.trie.get("PUT") ?? 999, 3 as usize);
        expect_eq(res.trie.get("DELETE") ?? 999, 4 as usize);
        expect_eq(res.trie.get("PATCH") ?? 999, 999 as usize);
    });

    test("2. @cap/zerotrie — shared prefix keys a / ab / abc stay independent", () => {
        const alloc: std.mem.Allocator = std.heap.page_allocator;
        const entries: [3]KeyValuePair = [
            KeyValuePair { key: "a", value: 10 },
            KeyValuePair { key: "ab", value: 20 },
            KeyValuePair { key: "abc", value: 30 },
        ];
        let res = ZeroTrieSimpleAsciiOwned.tryFromUnsorted(alloc, entries[0..3]);
        expect_eq(res.ok, true);
        expect_eq(res.trie.get("a") ?? 0, 10 as usize);
        expect_eq(res.trie.get("ab") ?? 0, 20 as usize);
        expect_eq(res.trie.get("abc") ?? 0, 30 as usize);
        expect_eq(res.trie.get("abcd") ?? 0, 0 as usize);
    });

    test("3. @cap/zerotrie — ZeroTrieSimpleAsciiCursor incremental step & takeValue", () => {
        const alloc: std.mem.Allocator = std.heap.page_allocator;
        const entries: [2]KeyValuePair = [
            KeyValuePair { key: "foo", value: 42 },
            KeyValuePair { key: "foobar", value: 99 },
        ];
        let res = ZeroTrieSimpleAsciiOwned.tryFromUnsorted(alloc, entries[0..2]);
        expect_eq(res.ok, true);
        let cur = res.trie.cursor();
        cur.stepBytes("foo");
        expect_eq(cur.takeValue() ?? 0, 42 as usize);
        cur.stepBytes("bar");
        expect_eq(cur.takeValue() ?? 0, 99 as usize);
    });

    test("4. @cap/zerotrie — ZeroAsciiIgnoreCaseTrieOwned case-insensitive lookup", () => {
        const alloc: std.mem.Allocator = std.heap.page_allocator;
        const entries: [2]KeyValuePair = [
            KeyValuePair { key: "Content-Type", value: 7 },
            KeyValuePair { key: "Accept", value: 8 },
        ];
        let res = ZeroAsciiIgnoreCaseTrieOwned.tryFromUnsorted(alloc, entries[0..2]);
        expect_eq(res.ok, true);
        expect_eq(res.trie.get("content-type") ?? 0, 7 as usize);
        expect_eq(res.trie.get("CONTENT-TYPE") ?? 0, 7 as usize);
        expect_eq(res.trie.get("accept") ?? 0, 8 as usize);
        expect_eq(ZeroTrieSimpleAscii.empty().isEmpty(), true);
    });
}
