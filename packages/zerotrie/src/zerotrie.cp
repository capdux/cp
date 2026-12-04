// Source: crates.io/zerotrie (https://github.com/unicode-org/icu4x)
// Public `ZeroTrie` family (`ZeroTrie`, `ZeroTrieSimpleAscii`, `ZeroAsciiIgnoreCaseTrie`,
// `ZeroTriePerfectHash`, `ZeroTrieExtendedCapacity`) and binary/wire Serde support.
// Mirrors Rust `zerotrie-0.2.4/src/{zerotrie.rs, serde.rs}`, including full migration of
// `macro_rules! impl_zerotrie_subtype!` and `macro_rules! impl_dispatch!`.

const FEATURE_ALLOC: bool = true;
const FEATURE_LITEMAP: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_ZEROFROM: bool = true;
const FEATURE_ZEROVEC: bool = true;

import {
    FLAGS_ASCII_IGNORE_CASE,
    FLAGS_EXTENDED_CAPACITY,
    FLAGS_PERFECT_HASH,
    FLAGS_SIMPLE_ASCII,
    ZeroTrieBuildError,
    ZeroTrieBuilderOptions,
    ZeroTrieWithOptions,
    splitFirstByte,
} from "./error.cp";
import {
    ZeroTrieIterator,
    ZeroTrieStringIterator,
    getAsciiIgnoreCase,
    getExtendedCapacity,
    getIterAscii,
    getIterPhf,
    getParameterized,
    getPerfectHash,
    getSimpleAscii,
} from "./reader.cp";
import {
    ZeroAsciiIgnoreCaseTrieCursor,
    ZeroTrieSimpleAsciiCursor,
} from "./cursor.cp";
import {
    ByteSliceWithIndices,
    KeyValuePair,
    LiteMap,
    ZeroTrieBuilder,
    ZeroTrieBuilderConst,
} from "./builder.cp";

// ============================================================================
// Common Subtype Trait (Migrated Rust `macro_rules! impl_zerotrie_subtype!`)
// ============================================================================

/// Common read-only interface implemented by all four `ZeroTrie` subtypes and
/// the dynamic `ZeroTrie` wrapper.
///
/// Ported from Rust `macro_rules! impl_zerotrie_subtype!` (`zerotrie.rs:286-697`).
pub trait ZeroTrieLike {
    /// Queries the trie for a byte-slice key, returning its associated `usize` value or `null`.
    fn get(key: []const u8): usize?;

    /// Returns `true` if the trie contains zero bytes.
    fn isEmpty(): bool;

    /// Returns the size of the trie in bytes.
    fn byteLen(): usize;

    /// Returns the raw backing byte slice of the trie.
    fn asBytes(): []const u8;
}

/// Trait mirroring Rust `zerovec::ule::VarULE` byte-slice validation contract.
@cfg(FEATURE_ZEROVEC)
pub trait VarUleValidatable {
    /// Validates that `bytes` can be safely viewed as this `repr(transparent)` trie type.
    fn validateBytes(bytes: []const u8): bool;
}

/// Trait mirroring Rust `zerofrom::ZeroFrom` zero-copy borrowing contract.
@cfg(FEATURE_ZEROFROM)
pub trait ZeroFromBytes {
    /// Returns a borrowed view of the underlying byte slice without copying.
    fn zeroFromBytes(): []const u8;
}

// ============================================================================
// Owned Result Wrappers
// ============================================================================

/// Build result for `ZeroTrieSimpleAsciiOwned`.
@cfg(FEATURE_ALLOC)
pub struct SimpleAsciiBuildResult {
    /// Built owned trie (valid only when `ok == true`).
    pub trie: ZeroTrieSimpleAsciiOwned,
    /// Build error (non-null when `ok == false`).
    pub err: ZeroTrieBuildError?,
    /// `true` on success.
    pub ok: bool,
}

/// Build result for `ZeroAsciiIgnoreCaseTrieOwned`.
@cfg(FEATURE_ALLOC)
pub struct IgnoreCaseBuildResult {
    /// Built owned trie (valid only when `ok == true`).
    pub trie: ZeroAsciiIgnoreCaseTrieOwned,
    /// Build error (non-null when `ok == false`).
    pub err: ZeroTrieBuildError?,
    /// `true` on success.
    pub ok: bool,
}

/// Build result for `ZeroTriePerfectHashOwned`.
@cfg(FEATURE_ALLOC)
pub struct PerfectHashBuildResult {
    /// Built owned trie (valid only when `ok == true`).
    pub trie: ZeroTriePerfectHashOwned,
    /// Build error (non-null when `ok == false`).
    pub err: ZeroTrieBuildError?,
    /// `true` on success.
    pub ok: bool,
}

/// Build result for `ZeroTrieExtendedCapacityOwned`.
@cfg(FEATURE_ALLOC)
pub struct ExtendedCapacityBuildResult {
    /// Built owned trie (valid only when `ok == true`).
    pub trie: ZeroTrieExtendedCapacityOwned,
    /// Build error (non-null when `ok == false`).
    pub err: ZeroTrieBuildError?,
    /// `true` on success.
    pub ok: bool,
}

/// Build result for dynamic `ZeroTrieOwned`.
@cfg(FEATURE_ALLOC)
pub struct ZeroTrieBuildResult {
    /// Built owned trie (valid only when `ok == true`).
    pub trie: ZeroTrieOwned,
    /// Build error (non-null when `ok == false`).
    pub err: ZeroTrieBuildError?,
    /// `true` on success.
    pub ok: bool,
}

// ============================================================================
// ZeroTrieSimpleAscii (borrowed & owned)
// ============================================================================

/// A data structure that compactly maps from ASCII strings to integers.
///
/// All branch nodes use binary search and there are no span nodes.
/// Mirrors Rust `zerotrie::ZeroTrieSimpleAscii<&[u8]>` / `ZeroTrieSimpleAscii<[u8]>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ZeroTrieSimpleAscii {
    /// Backing byte slice (public to mirror Rust `#[doc(hidden)] pub store`).
    pub store: []const u8,

    /// Creates a trie directly from a byte store slice.
    pub static fn fromStore(raw: []const u8): ZeroTrieSimpleAscii {
        return ZeroTrieSimpleAscii { store: raw };
    }

    /// Casts from a byte slice to a `ZeroTrieSimpleAscii`.
    pub static fn fromBytes(raw: []const u8): ZeroTrieSimpleAscii {
        return ZeroTrieSimpleAscii { store: raw };
    }

    /// Creates an empty `ZeroTrieSimpleAscii`.
    pub static fn empty(): ZeroTrieSimpleAscii {
        return ZeroTrieSimpleAscii { store: "" };
    }

    /// Returns the compile-time options for `ZeroTrieSimpleAscii`.
    pub static fn options(): ZeroTrieBuilderOptions {
        return ZeroTrieBuilderOptions.simpleAscii();
    }

    /// Returns the canonical Serde binary tag byte (`0x00`).
    @cfg(FEATURE_SERDE)
    pub static fn flags(): u8 {
        return FLAGS_SIMPLE_ASCII;
    }

    /// Extracts the underlying byte slice store.
    pub fn intoStore(): []const u8 {
        return _.store;
    }

    /// Wraps this specific `ZeroTrieSimpleAscii` into a polymorphic `ZeroTrie`.
    pub fn intoZerotrie(): ZeroTrie {
        return ZeroTrie {
            flavor: ZeroTrieFlavor.SimpleAscii(_),
        };
    }

    /// Queries the trie for a byte-slice key.
    pub fn get(key: []const u8): usize? {
        return getSimpleAscii(_.store, key);
    }

    /// Queries the trie for a string key.
    pub fn getStr(key: string): usize? {
        return getSimpleAscii(_.store, key);
    }

    /// Returns `true` if the trie is empty.
    pub fn isEmpty(): bool {
        return _.store.len == 0;
    }

    /// Returns the size of the trie in bytes.
    pub fn byteLen(): usize {
        return _.store.len;
    }

    /// Returns the underlying byte slice.
    pub fn asBytes(): []const u8 {
        return _.store;
    }

    /// Returns a borrowed view of this trie.
    pub fn asBorrowed(): ZeroTrieSimpleAscii {
        return ZeroTrieSimpleAscii.fromBytes(_.store);
    }

    /// Returns a slice-backed view of this trie.
    pub fn asBorrowedSlice(): ZeroTrieSimpleAscii {
        return ZeroTrieSimpleAscii.fromStore(_.store);
    }

    /// Gets a stepwise cursor positioned at the root of this trie.
    /// Mirrors Rust `ZeroTrieSimpleAscii::cursor`.
    pub fn cursor(): ZeroTrieSimpleAsciiCursor {
        return ZeroTrieSimpleAsciiCursor.fromBytes(_.store);
    }

    /// Consumes this trie view and returns a stepwise cursor.
    /// Mirrors Rust `ZeroTrieSimpleAscii::into_cursor`.
    pub fn intoCursor(): ZeroTrieSimpleAsciiCursor {
        return ZeroTrieSimpleAsciiCursor.fromBytes(_.store);
    }

    /// Returns an iterator over all ASCII key/value pairs in this trie.
    @cfg(FEATURE_ALLOC)
    pub fn iter(): ZeroTrieStringIterator {
        return getIterAscii(_.store);
    }

    /// Clones the backing bytes into a heap-owned `ZeroTrieSimpleAsciiOwned`.
    @cfg(FEATURE_ALLOC)
    pub fn toOwned(alloc: std.mem.Allocator): ZeroTrieSimpleAsciiOwned? {
        let buf = std.ArrayListUnmanaged(u8).empty;
        buf.appendSlice(alloc, _.store) catch {
            return null;
        };
        return ZeroTrieSimpleAsciiOwned { store: buf };
    }
}

impl ZeroTrieWithOptions for ZeroTrieSimpleAscii {
    fn trieOptions(): ZeroTrieBuilderOptions {
        return ZeroTrieBuilderOptions.simpleAscii();
    }

    fn trieFlags(): u8 {
        return FLAGS_SIMPLE_ASCII;
    }
}

impl ZeroTrieLike for ZeroTrieSimpleAscii {
    fn get(key: []const u8): usize? {
        return _.get(key);
    }

    fn isEmpty(): bool {
        return _.isEmpty();
    }

    fn byteLen(): usize {
        return _.byteLen();
    }

    fn asBytes(): []const u8 {
        return _.asBytes();
    }
}

@cfg(FEATURE_ZEROVEC)
impl VarUleValidatable for ZeroTrieSimpleAscii {
    fn validateBytes(bytes: []const u8): bool {
        let _b = bytes;
        return true;
    }
}

@cfg(FEATURE_ZEROFROM)
impl ZeroFromBytes for ZeroTrieSimpleAscii {
    fn zeroFromBytes(): []const u8 {
        return _.store;
    }
}

/// Heap-owned `ZeroTrieSimpleAscii<Vec<u8>>`.
@cfg(FEATURE_ALLOC)
pub struct ZeroTrieSimpleAsciiOwned {
    /// Owned byte buffer.
    pub store: std.ArrayListUnmanaged(u8),

    /// Creates an empty owned `ZeroTrieSimpleAsciiOwned`.
    pub static fn empty(): ZeroTrieSimpleAsciiOwned {
        return ZeroTrieSimpleAsciiOwned {
            store: std.ArrayListUnmanaged(u8).empty,
        };
    }

    /// Releases the owned byte buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.store.deinit(alloc);
    }

    /// Borrows this owned trie as a `ZeroTrieSimpleAscii`.
    pub fn asBorrowed(): ZeroTrieSimpleAscii {
        return ZeroTrieSimpleAscii.fromBytes(_.store.items);
    }

    /// Queries the trie for a key.
    pub fn get(key: []const u8): usize? {
        return _.asBorrowed().get(key);
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.store.items.len == 0;
    }

    /// Returns the size in bytes.
    pub fn byteLen(): usize {
        return _.store.items.len;
    }

    /// Returns the raw byte slice.
    pub fn asBytes(): []const u8 {
        return _.store.items;
    }

    /// Gets a stepwise cursor into this trie.
    pub fn cursor(): ZeroTrieSimpleAsciiCursor {
        return _.asBorrowed().cursor();
    }

    /// Returns an iterator over all entries in this trie.
    pub fn iter(): ZeroTrieStringIterator {
        return _.asBorrowed().iter();
    }

    /// Builds a `ZeroTrieSimpleAsciiOwned` from sorted `(key, value)` pairs.
    pub static fn tryFromTupleSlice(
        alloc: std.mem.Allocator,
        items: ByteSliceWithIndices,
    ): SimpleAsciiBuildResult {
        let built = ZeroTrieBuilder.buildFromSorted(
            alloc,
            items,
            ZeroTrieBuilderOptions.simpleAscii(),
        );
        return SimpleAsciiBuildResult {
            trie: ZeroTrieSimpleAsciiOwned { store: built.bytes },
            err: built.err,
            ok: built.ok,
        };
    }

    /// Builds a `ZeroTrieSimpleAsciiOwned` from unsorted `(key, value)` pairs.
    pub static fn tryFromUnsorted(
        alloc: std.mem.Allocator,
        entries: []const KeyValuePair,
    ): SimpleAsciiBuildResult {
        let built = ZeroTrieBuilder.buildFromUnsorted(
            alloc,
            entries,
            ZeroTrieBuilderOptions.simpleAscii(),
        );
        return SimpleAsciiBuildResult {
            trie: ZeroTrieSimpleAsciiOwned { store: built.bytes },
            err: built.err,
            ok: built.ok,
        };
    }

    /// Builds a `ZeroTrieSimpleAsciiOwned` from a `LiteMap`.
    @cfg(FEATURE_LITEMAP)
    pub static fn tryFromLiteMap(alloc: std.mem.Allocator, map: LiteMap): SimpleAsciiBuildResult {
        return ZeroTrieSimpleAsciiOwned.tryFromTupleSlice(alloc, map.asByteSliceWithIndices());
    }

    /// Builds a `ZeroTrieSimpleAsciiOwned` from a `LiteMap` using the const builder.
    /// Mirrors Rust `ZeroTrieSimpleAscii::try_from_litemap_with_const_builder`.
    @cfg(FEATURE_LITEMAP)
    pub static fn tryFromLiteMapWithConstBuilder(
        alloc: std.mem.Allocator,
        map: LiteMap,
    ): SimpleAsciiBuildResult {
        let res = ZeroTrieBuilderConst.fromTupleSlice(map.asByteSliceWithIndices());
        if (!res.ok) {
            return SimpleAsciiBuildResult {
                trie: ZeroTrieSimpleAsciiOwned.empty(),
                err: res.err,
                ok: false,
            };
        }
        let buf = std.ArrayListUnmanaged(u8).empty;
        buf.appendSlice(alloc, res.builder.asBytes()) catch {
            return SimpleAsciiBuildResult {
                trie: ZeroTrieSimpleAsciiOwned.empty(),
                err: ZeroTrieBuildError.CapacityExceeded,
                ok: false,
            };
        };
        return SimpleAsciiBuildResult {
            trie: ZeroTrieSimpleAsciiOwned { store: buf },
            err: null,
            ok: true,
        };
    }
}

// ============================================================================
// ZeroAsciiIgnoreCaseTrie (borrowed & owned)
// ============================================================================

/// A data structure that compactly maps from ASCII strings to integers
/// in a case-insensitive way.
///
/// Mirrors Rust `zerotrie::ZeroAsciiIgnoreCaseTrie<&[u8]>` / `ZeroAsciiIgnoreCaseTrie<[u8]>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ZeroAsciiIgnoreCaseTrie {
    /// Backing byte slice.
    pub store: []const u8,

    /// Creates a trie directly from a byte store slice.
    pub static fn fromStore(raw: []const u8): ZeroAsciiIgnoreCaseTrie {
        return ZeroAsciiIgnoreCaseTrie { store: raw };
    }

    /// Casts from a byte slice to a `ZeroAsciiIgnoreCaseTrie`.
    pub static fn fromBytes(raw: []const u8): ZeroAsciiIgnoreCaseTrie {
        return ZeroAsciiIgnoreCaseTrie { store: raw };
    }

    /// Creates an empty `ZeroAsciiIgnoreCaseTrie`.
    pub static fn empty(): ZeroAsciiIgnoreCaseTrie {
        return ZeroAsciiIgnoreCaseTrie { store: "" };
    }

    /// Returns the compile-time options for `ZeroAsciiIgnoreCaseTrie`.
    pub static fn options(): ZeroTrieBuilderOptions {
        return ZeroTrieBuilderOptions.asciiIgnoreCase();
    }

    /// Returns the canonical Serde binary tag byte (`0x08`).
    @cfg(FEATURE_SERDE)
    pub static fn flags(): u8 {
        return FLAGS_ASCII_IGNORE_CASE;
    }

    /// Extracts the underlying byte slice store.
    pub fn intoStore(): []const u8 {
        return _.store;
    }

    /// Queries the trie case-insensitively for a byte-slice key.
    pub fn get(key: []const u8): usize? {
        return getAsciiIgnoreCase(_.store, key);
    }

    /// Queries the trie case-insensitively for a string key.
    pub fn getStr(key: string): usize? {
        return getAsciiIgnoreCase(_.store, key);
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.store.len == 0;
    }

    /// Returns the size of the trie in bytes.
    pub fn byteLen(): usize {
        return _.store.len;
    }

    /// Returns the underlying byte slice.
    pub fn asBytes(): []const u8 {
        return _.store;
    }

    /// Returns a borrowed view of this trie.
    pub fn asBorrowed(): ZeroAsciiIgnoreCaseTrie {
        return ZeroAsciiIgnoreCaseTrie.fromBytes(_.store);
    }

    /// Returns a slice-backed view of this trie.
    pub fn asBorrowedSlice(): ZeroAsciiIgnoreCaseTrie {
        return ZeroAsciiIgnoreCaseTrie.fromStore(_.store);
    }

    /// Gets a case-insensitive stepwise cursor into this trie.
    /// Mirrors Rust `ZeroAsciiIgnoreCaseTrie::cursor`.
    pub fn cursor(): ZeroAsciiIgnoreCaseTrieCursor {
        return ZeroAsciiIgnoreCaseTrieCursor.fromBytes(_.store);
    }

    /// Consumes this trie view and returns a case-insensitive stepwise cursor.
    /// Mirrors Rust `ZeroAsciiIgnoreCaseTrie::into_cursor`.
    pub fn intoCursor(): ZeroAsciiIgnoreCaseTrieCursor {
        return ZeroAsciiIgnoreCaseTrieCursor.fromBytes(_.store);
    }

    /// Returns an iterator over all entries in this trie.
    @cfg(FEATURE_ALLOC)
    pub fn iter(): ZeroTrieStringIterator {
        return getIterAscii(_.store);
    }

    /// Clones the backing bytes into a heap-owned `ZeroAsciiIgnoreCaseTrieOwned`.
    @cfg(FEATURE_ALLOC)
    pub fn toOwned(alloc: std.mem.Allocator): ZeroAsciiIgnoreCaseTrieOwned? {
        let buf = std.ArrayListUnmanaged(u8).empty;
        buf.appendSlice(alloc, _.store) catch {
            return null;
        };
        return ZeroAsciiIgnoreCaseTrieOwned { store: buf };
    }
}

impl ZeroTrieWithOptions for ZeroAsciiIgnoreCaseTrie {
    fn trieOptions(): ZeroTrieBuilderOptions {
        return ZeroTrieBuilderOptions.asciiIgnoreCase();
    }

    fn trieFlags(): u8 {
        return FLAGS_ASCII_IGNORE_CASE;
    }
}

impl ZeroTrieLike for ZeroAsciiIgnoreCaseTrie {
    fn get(key: []const u8): usize? {
        return _.get(key);
    }

    fn isEmpty(): bool {
        return _.isEmpty();
    }

    fn byteLen(): usize {
        return _.byteLen();
    }

    fn asBytes(): []const u8 {
        return _.asBytes();
    }
}

/// Heap-owned `ZeroAsciiIgnoreCaseTrie<Vec<u8>>`.
@cfg(FEATURE_ALLOC)
pub struct ZeroAsciiIgnoreCaseTrieOwned {
    /// Owned byte buffer.
    pub store: std.ArrayListUnmanaged(u8),

    /// Creates an empty owned trie.
    pub static fn empty(): ZeroAsciiIgnoreCaseTrieOwned {
        return ZeroAsciiIgnoreCaseTrieOwned {
            store: std.ArrayListUnmanaged(u8).empty,
        };
    }

    /// Releases heap memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.store.deinit(alloc);
    }

    /// Borrows as a `ZeroAsciiIgnoreCaseTrie`.
    pub fn asBorrowed(): ZeroAsciiIgnoreCaseTrie {
        return ZeroAsciiIgnoreCaseTrie.fromBytes(_.store.items);
    }

    /// Queries the trie case-insensitively.
    pub fn get(key: []const u8): usize? {
        return _.asBorrowed().get(key);
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.store.items.len == 0;
    }

    /// Returns the size in bytes.
    pub fn byteLen(): usize {
        return _.store.items.len;
    }

    /// Returns the raw byte slice.
    pub fn asBytes(): []const u8 {
        return _.store.items;
    }

    /// Gets a stepwise cursor.
    pub fn cursor(): ZeroAsciiIgnoreCaseTrieCursor {
        return _.asBorrowed().cursor();
    }

    /// Returns an iterator over all entries.
    pub fn iter(): ZeroTrieStringIterator {
        return _.asBorrowed().iter();
    }

    /// Builds a `ZeroAsciiIgnoreCaseTrieOwned` from `(key, value)` pairs.
    pub static fn tryFromTupleSlice(
        alloc: std.mem.Allocator,
        items: ByteSliceWithIndices,
    ): IgnoreCaseBuildResult {
        let built = ZeroTrieBuilder.buildFromSorted(
            alloc,
            items,
            ZeroTrieBuilderOptions.asciiIgnoreCase(),
        );
        return IgnoreCaseBuildResult {
            trie: ZeroAsciiIgnoreCaseTrieOwned { store: built.bytes },
            err: built.err,
            ok: built.ok,
        };
    }

    /// Builds from unsorted `(key, value)` pairs.
    pub static fn tryFromUnsorted(
        alloc: std.mem.Allocator,
        entries: []const KeyValuePair,
    ): IgnoreCaseBuildResult {
        let built = ZeroTrieBuilder.buildFromUnsorted(
            alloc,
            entries,
            ZeroTrieBuilderOptions.asciiIgnoreCase(),
        );
        return IgnoreCaseBuildResult {
            trie: ZeroAsciiIgnoreCaseTrieOwned { store: built.bytes },
            err: built.err,
            ok: built.ok,
        };
    }

    /// Builds from a `LiteMap`.
    @cfg(FEATURE_LITEMAP)
    pub static fn tryFromLiteMap(alloc: std.mem.Allocator, map: LiteMap): IgnoreCaseBuildResult {
        return ZeroAsciiIgnoreCaseTrieOwned.tryFromTupleSlice(alloc, map.asByteSliceWithIndices());
    }
}

// ============================================================================
// ZeroTriePerfectHash (borrowed & owned)
// ============================================================================

/// A data structure that compactly maps from arbitrary byte strings to integers
/// using binary search for small branches (`N < 16`) and a byte PHF for large
/// branches (`N >= 16`).
///
/// Mirrors Rust `zerotrie::ZeroTriePerfectHash<&[u8]>` / `ZeroTriePerfectHash<[u8]>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ZeroTriePerfectHash {
    /// Backing byte slice.
    pub store: []const u8,

    /// Creates a trie directly from a byte store slice.
    pub static fn fromStore(raw: []const u8): ZeroTriePerfectHash {
        return ZeroTriePerfectHash { store: raw };
    }

    /// Casts from a byte slice to a `ZeroTriePerfectHash`.
    pub static fn fromBytes(raw: []const u8): ZeroTriePerfectHash {
        return ZeroTriePerfectHash { store: raw };
    }

    /// Creates an empty `ZeroTriePerfectHash`.
    pub static fn empty(): ZeroTriePerfectHash {
        return ZeroTriePerfectHash { store: "" };
    }

    /// Returns the compile-time options for `ZeroTriePerfectHash`.
    pub static fn options(): ZeroTrieBuilderOptions {
        return ZeroTrieBuilderOptions.perfectHash();
    }

    /// Returns the canonical Serde binary tag byte (`0x03`).
    @cfg(FEATURE_SERDE)
    pub static fn flags(): u8 {
        return FLAGS_PERFECT_HASH;
    }

    /// Extracts the underlying byte slice store.
    pub fn intoStore(): []const u8 {
        return _.store;
    }

    /// Wraps this specific `ZeroTriePerfectHash` into a polymorphic `ZeroTrie`.
    pub fn intoZerotrie(): ZeroTrie {
        return ZeroTrie {
            flavor: ZeroTrieFlavor.PerfectHash(_),
        };
    }

    /// Queries the trie for a byte-slice key.
    pub fn get(key: []const u8): usize? {
        return getPerfectHash(_.store, key);
    }

    /// Queries the trie for a string key.
    pub fn getStr(key: string): usize? {
        return getPerfectHash(_.store, key);
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.store.len == 0;
    }

    /// Returns the size of the trie in bytes.
    pub fn byteLen(): usize {
        return _.store.len;
    }

    /// Returns the underlying byte slice.
    pub fn asBytes(): []const u8 {
        return _.store;
    }

    /// Returns a borrowed view of this trie.
    pub fn asBorrowed(): ZeroTriePerfectHash {
        return ZeroTriePerfectHash.fromBytes(_.store);
    }

    /// Returns a slice-backed view of this trie.
    pub fn asBorrowedSlice(): ZeroTriePerfectHash {
        return ZeroTriePerfectHash.fromStore(_.store);
    }

    /// Returns an iterator over all `(key, value)` pairs in this trie.
    @cfg(FEATURE_ALLOC)
    pub fn iter(): ZeroTrieIterator {
        return getIterPhf(_.store);
    }

    /// Clones the backing bytes into a heap-owned `ZeroTriePerfectHashOwned`.
    @cfg(FEATURE_ALLOC)
    pub fn toOwned(alloc: std.mem.Allocator): ZeroTriePerfectHashOwned? {
        let buf = std.ArrayListUnmanaged(u8).empty;
        buf.appendSlice(alloc, _.store) catch {
            return null;
        };
        return ZeroTriePerfectHashOwned { store: buf };
    }
}

impl ZeroTrieWithOptions for ZeroTriePerfectHash {
    fn trieOptions(): ZeroTrieBuilderOptions {
        return ZeroTrieBuilderOptions.perfectHash();
    }

    fn trieFlags(): u8 {
        return FLAGS_PERFECT_HASH;
    }
}

impl ZeroTrieLike for ZeroTriePerfectHash {
    fn get(key: []const u8): usize? {
        return _.get(key);
    }

    fn isEmpty(): bool {
        return _.isEmpty();
    }

    fn byteLen(): usize {
        return _.byteLen();
    }

    fn asBytes(): []const u8 {
        return _.asBytes();
    }
}

/// Heap-owned `ZeroTriePerfectHash<Vec<u8>>`.
@cfg(FEATURE_ALLOC)
pub struct ZeroTriePerfectHashOwned {
    /// Owned byte buffer.
    pub store: std.ArrayListUnmanaged(u8),

    /// Creates an empty owned trie.
    pub static fn empty(): ZeroTriePerfectHashOwned {
        return ZeroTriePerfectHashOwned {
            store: std.ArrayListUnmanaged(u8).empty,
        };
    }

    /// Releases heap memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.store.deinit(alloc);
    }

    /// Borrows as a `ZeroTriePerfectHash`.
    pub fn asBorrowed(): ZeroTriePerfectHash {
        return ZeroTriePerfectHash.fromBytes(_.store.items);
    }

    /// Queries the trie for a key.
    pub fn get(key: []const u8): usize? {
        return _.asBorrowed().get(key);
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.store.items.len == 0;
    }

    /// Returns the size in bytes.
    pub fn byteLen(): usize {
        return _.store.items.len;
    }

    /// Returns the raw byte slice.
    pub fn asBytes(): []const u8 {
        return _.store.items;
    }

    /// Returns an iterator over all entries.
    pub fn iter(): ZeroTrieIterator {
        return _.asBorrowed().iter();
    }

    /// Builds a `ZeroTriePerfectHashOwned` from sorted `(key, value)` pairs.
    pub static fn tryFromTupleSlice(
        alloc: std.mem.Allocator,
        items: ByteSliceWithIndices,
    ): PerfectHashBuildResult {
        let built = ZeroTrieBuilder.buildFromSorted(
            alloc,
            items,
            ZeroTrieBuilderOptions.perfectHash(),
        );
        return PerfectHashBuildResult {
            trie: ZeroTriePerfectHashOwned { store: built.bytes },
            err: built.err,
            ok: built.ok,
        };
    }

    /// Builds from unsorted `(key, value)` pairs.
    pub static fn tryFromUnsorted(
        alloc: std.mem.Allocator,
        entries: []const KeyValuePair,
    ): PerfectHashBuildResult {
        let built = ZeroTrieBuilder.buildFromUnsorted(
            alloc,
            entries,
            ZeroTrieBuilderOptions.perfectHash(),
        );
        return PerfectHashBuildResult {
            trie: ZeroTriePerfectHashOwned { store: built.bytes },
            err: built.err,
            ok: built.ok,
        };
    }

    /// Builds from a `LiteMap`.
    @cfg(FEATURE_LITEMAP)
    pub static fn tryFromLiteMap(alloc: std.mem.Allocator, map: LiteMap): PerfectHashBuildResult {
        return ZeroTriePerfectHashOwned.tryFromTupleSlice(alloc, map.asByteSliceWithIndices());
    }
}

// ============================================================================
// ZeroTrieExtendedCapacity (borrowed & owned)
// ============================================================================

/// A data structure that maps from a very large number of byte strings (> 2^32 bytes)
/// to integers without enforcing the `w <= 3` capacity cap.
///
/// Mirrors Rust `zerotrie::ZeroTrieExtendedCapacity<&[u8]>` / `ZeroTrieExtendedCapacity<[u8]>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ZeroTrieExtendedCapacity {
    /// Backing byte slice.
    pub store: []const u8,

    /// Creates a trie directly from a byte store slice.
    pub static fn fromStore(raw: []const u8): ZeroTrieExtendedCapacity {
        return ZeroTrieExtendedCapacity { store: raw };
    }

    /// Casts from a byte slice to a `ZeroTrieExtendedCapacity`.
    pub static fn fromBytes(raw: []const u8): ZeroTrieExtendedCapacity {
        return ZeroTrieExtendedCapacity { store: raw };
    }

    /// Creates an empty `ZeroTrieExtendedCapacity`.
    pub static fn empty(): ZeroTrieExtendedCapacity {
        return ZeroTrieExtendedCapacity { store: "" };
    }

    /// Returns the compile-time options for `ZeroTrieExtendedCapacity`.
    pub static fn options(): ZeroTrieBuilderOptions {
        return ZeroTrieBuilderOptions.extendedCapacity();
    }

    /// Returns the canonical Serde binary tag byte (`0x07`).
    @cfg(FEATURE_SERDE)
    pub static fn flags(): u8 {
        return FLAGS_EXTENDED_CAPACITY;
    }

    /// Extracts the underlying byte slice store.
    pub fn intoStore(): []const u8 {
        return _.store;
    }

    /// Wraps this specific `ZeroTrieExtendedCapacity` into a polymorphic `ZeroTrie`.
    pub fn intoZerotrie(): ZeroTrie {
        return ZeroTrie {
            flavor: ZeroTrieFlavor.ExtendedCapacity(_),
        };
    }

    /// Queries the trie for a byte-slice key.
    pub fn get(key: []const u8): usize? {
        return getExtendedCapacity(_.store, key);
    }

    /// Queries the trie for a string key.
    pub fn getStr(key: string): usize? {
        return getExtendedCapacity(_.store, key);
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.store.len == 0;
    }

    /// Returns the size of the trie in bytes.
    pub fn byteLen(): usize {
        return _.store.len;
    }

    /// Returns the underlying byte slice.
    pub fn asBytes(): []const u8 {
        return _.store;
    }

    /// Returns a borrowed view of this trie.
    pub fn asBorrowed(): ZeroTrieExtendedCapacity {
        return ZeroTrieExtendedCapacity.fromBytes(_.store);
    }

    /// Returns a slice-backed view of this trie.
    pub fn asBorrowedSlice(): ZeroTrieExtendedCapacity {
        return ZeroTrieExtendedCapacity.fromStore(_.store);
    }

    /// Returns an iterator over all `(key, value)` pairs in this trie.
    @cfg(FEATURE_ALLOC)
    pub fn iter(): ZeroTrieIterator {
        return getIterPhf(_.store);
    }

    /// Clones the backing bytes into a heap-owned `ZeroTrieExtendedCapacityOwned`.
    @cfg(FEATURE_ALLOC)
    pub fn toOwned(alloc: std.mem.Allocator): ZeroTrieExtendedCapacityOwned? {
        let buf = std.ArrayListUnmanaged(u8).empty;
        buf.appendSlice(alloc, _.store) catch {
            return null;
        };
        return ZeroTrieExtendedCapacityOwned { store: buf };
    }
}

impl ZeroTrieWithOptions for ZeroTrieExtendedCapacity {
    fn trieOptions(): ZeroTrieBuilderOptions {
        return ZeroTrieBuilderOptions.extendedCapacity();
    }

    fn trieFlags(): u8 {
        return FLAGS_EXTENDED_CAPACITY;
    }
}

impl ZeroTrieLike for ZeroTrieExtendedCapacity {
    fn get(key: []const u8): usize? {
        return _.get(key);
    }

    fn isEmpty(): bool {
        return _.isEmpty();
    }

    fn byteLen(): usize {
        return _.byteLen();
    }

    fn asBytes(): []const u8 {
        return _.asBytes();
    }
}

/// Heap-owned `ZeroTrieExtendedCapacity<Vec<u8>>`.
@cfg(FEATURE_ALLOC)
pub struct ZeroTrieExtendedCapacityOwned {
    /// Owned byte buffer.
    pub store: std.ArrayListUnmanaged(u8),

    /// Creates an empty owned trie.
    pub static fn empty(): ZeroTrieExtendedCapacityOwned {
        return ZeroTrieExtendedCapacityOwned {
            store: std.ArrayListUnmanaged(u8).empty,
        };
    }

    /// Releases heap memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.store.deinit(alloc);
    }

    /// Borrows as a `ZeroTrieExtendedCapacity`.
    pub fn asBorrowed(): ZeroTrieExtendedCapacity {
        return ZeroTrieExtendedCapacity.fromBytes(_.store.items);
    }

    /// Queries the trie for a key.
    pub fn get(key: []const u8): usize? {
        return _.asBorrowed().get(key);
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.store.items.len == 0;
    }

    /// Returns the size in bytes.
    pub fn byteLen(): usize {
        return _.store.items.len;
    }

    /// Returns the raw byte slice.
    pub fn asBytes(): []const u8 {
        return _.store.items;
    }

    /// Returns an iterator over all entries.
    pub fn iter(): ZeroTrieIterator {
        return _.asBorrowed().iter();
    }

    /// Builds a `ZeroTrieExtendedCapacityOwned` from sorted `(key, value)` pairs.
    pub static fn tryFromTupleSlice(
        alloc: std.mem.Allocator,
        items: ByteSliceWithIndices,
    ): ExtendedCapacityBuildResult {
        let built = ZeroTrieBuilder.buildFromSorted(
            alloc,
            items,
            ZeroTrieBuilderOptions.extendedCapacity(),
        );
        return ExtendedCapacityBuildResult {
            trie: ZeroTrieExtendedCapacityOwned { store: built.bytes },
            err: built.err,
            ok: built.ok,
        };
    }

    /// Builds from unsorted `(key, value)` pairs.
    pub static fn tryFromUnsorted(
        alloc: std.mem.Allocator,
        entries: []const KeyValuePair,
    ): ExtendedCapacityBuildResult {
        let built = ZeroTrieBuilder.buildFromUnsorted(
            alloc,
            entries,
            ZeroTrieBuilderOptions.extendedCapacity(),
        );
        return ExtendedCapacityBuildResult {
            trie: ZeroTrieExtendedCapacityOwned { store: built.bytes },
            err: built.err,
            ok: built.ok,
        };
    }

    /// Builds from a `LiteMap`.
    @cfg(FEATURE_LITEMAP)
    pub static fn tryFromLiteMap(alloc: std.mem.Allocator, map: LiteMap): ExtendedCapacityBuildResult {
        return ZeroTrieExtendedCapacityOwned.tryFromTupleSlice(alloc, map.asByteSliceWithIndices());
    }
}

// ============================================================================
// Polymorphic ZeroTrie & ZeroTrieFlavor (Migrated `macro_rules! impl_dispatch!`)
// ============================================================================

/// Discriminant tag identifying which concrete `ZeroTrie` flavor backs a `ZeroTrie`.
/// Mirrors Rust `zerotrie::zerotrie::ZeroTrieFlavor<Store>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum ZeroTrieFlavor {
    /// ASCII-only binary-search trie (`flags = 0x00`).
    SimpleAscii(ZeroTrieSimpleAscii),
    /// Arbitrary-byte PHF trie (`flags = 0x03`).
    PerfectHash(ZeroTriePerfectHash),
    /// Extended-capacity arbitrary-byte PHF trie (`flags = 0x07`).
    ExtendedCapacity(ZeroTrieExtendedCapacity),
}

/// Tag-only discriminator for owned `ZeroTrieOwned`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ZeroTrieFlavorTag {
    /// Backed by `ZeroTrieSimpleAscii` format.
    SimpleAscii,
    /// Backed by `ZeroTriePerfectHash` format.
    PerfectHash,
    /// Backed by `ZeroTrieExtendedCapacity` format.
    ExtendedCapacity,

    /// Returns the Serde binary format tag byte (`0x00`, `0x03`, or `0x07`).
    pub fn toTagByte(): u8 {
        match (_) {
            ZeroTrieFlavorTag.SimpleAscii => {
                return FLAGS_SIMPLE_ASCII;
            }
            ZeroTrieFlavorTag.PerfectHash => {
                return FLAGS_PERFECT_HASH;
            }
            ZeroTrieFlavorTag.ExtendedCapacity => {
                return FLAGS_EXTENDED_CAPACITY;
            }
        }
    }

    /// Reconstructs a `ZeroTrieFlavorTag` from a Serde binary tag byte.
    pub static fn fromTagByte(tag: u8): ZeroTrieFlavorTag? {
        if (tag == FLAGS_SIMPLE_ASCII) {
            return ZeroTrieFlavorTag.SimpleAscii;
        }
        if (tag == FLAGS_PERFECT_HASH) {
            return ZeroTrieFlavorTag.PerfectHash;
        }
        if (tag == FLAGS_EXTENDED_CAPACITY) {
            return ZeroTrieFlavorTag.ExtendedCapacity;
        }
        return null;
    }
}

/// A data structure that compactly maps from byte sequences to integers,
/// dispatching transparently across `SimpleAscii`, `PerfectHash`, and
/// `ExtendedCapacity`.
///
/// Mirrors Rust `zerotrie::ZeroTrie<Store>` (migrating `macro_rules! impl_dispatch!`
/// from `zerotrie.rs:739-781`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ZeroTrie {
    /// Active trie flavor variant.
    pub flavor: ZeroTrieFlavor,

    /// Wraps a `ZeroTrieSimpleAscii` into a `ZeroTrie`.
    pub static fn fromSimpleAscii(t: ZeroTrieSimpleAscii): ZeroTrie {
        return ZeroTrie { flavor: ZeroTrieFlavor.SimpleAscii(t) };
    }

    /// Wraps a `ZeroTriePerfectHash` into a `ZeroTrie`.
    pub static fn fromPerfectHash(t: ZeroTriePerfectHash): ZeroTrie {
        return ZeroTrie { flavor: ZeroTrieFlavor.PerfectHash(t) };
    }

    /// Wraps a `ZeroTrieExtendedCapacity` into a `ZeroTrie`.
    pub static fn fromExtendedCapacity(t: ZeroTrieExtendedCapacity): ZeroTrie {
        return ZeroTrie { flavor: ZeroTrieFlavor.ExtendedCapacity(t) };
    }

    /// Deserializes a `ZeroTrie` from a tagged binary slice `[tag_byte, trie_bytes...]`.
    /// Mirrors Rust `impl Deserialize for ZeroTrie<Store>` (`serde.rs:280-313`).
    @cfg(FEATURE_SERDE)
    pub static fn fromTaggedBytes(tagged: []const u8): ZeroTrie? {
        let head = splitFirstByte(tagged);
        if (!head.ok) {
            return null;
        }
        let tag: u8 = head.first;
        let payload: []const u8 = head.rest;
        if (tag == FLAGS_SIMPLE_ASCII) {
            return ZeroTrie.fromSimpleAscii(ZeroTrieSimpleAscii.fromBytes(payload));
        }
        if (tag == FLAGS_PERFECT_HASH) {
            return ZeroTrie.fromPerfectHash(ZeroTriePerfectHash.fromBytes(payload));
        }
        if (tag == FLAGS_EXTENDED_CAPACITY) {
            return ZeroTrie.fromExtendedCapacity(ZeroTrieExtendedCapacity.fromBytes(payload));
        }
        return null;
    }

    /// Returns the flavor tag of this trie.
    pub fn flavorTag(): ZeroTrieFlavorTag {
        match (_.flavor) {
            ZeroTrieFlavor.SimpleAscii(_) => {
                return ZeroTrieFlavorTag.SimpleAscii;
            }
            ZeroTrieFlavor.PerfectHash(_) => {
                return ZeroTrieFlavorTag.PerfectHash;
            }
            ZeroTrieFlavor.ExtendedCapacity(_) => {
                return ZeroTrieFlavorTag.ExtendedCapacity;
            }
        }
    }

    /// Returns the Serde binary tag byte for this trie's active flavor.
    @cfg(FEATURE_SERDE)
    pub fn flags(): u8 {
        return _.flavorTag().toTagByte();
    }

    /// Dispatches `intoStore()` across all `ZeroTrieFlavor` variants.
    pub fn intoStore(): []const u8 {
        match (_.flavor) {
            ZeroTrieFlavor.SimpleAscii(t) => {
                return t.intoStore();
            }
            ZeroTrieFlavor.PerfectHash(t) => {
                return t.intoStore();
            }
            ZeroTrieFlavor.ExtendedCapacity(t) => {
                return t.intoStore();
            }
        }
    }

    /// Dispatches `get(key)` across all `ZeroTrieFlavor` variants.
    pub fn get(key: []const u8): usize? {
        match (_.flavor) {
            ZeroTrieFlavor.SimpleAscii(t) => {
                return t.get(key);
            }
            ZeroTrieFlavor.PerfectHash(t) => {
                return t.get(key);
            }
            ZeroTrieFlavor.ExtendedCapacity(t) => {
                return t.get(key);
            }
        }
    }

    /// Dispatches `getStr(key)` across all `ZeroTrieFlavor` variants.
    pub fn getStr(key: string): usize? {
        return _.get(key);
    }

    /// Dispatches `isEmpty()` across all `ZeroTrieFlavor` variants.
    pub fn isEmpty(): bool {
        match (_.flavor) {
            ZeroTrieFlavor.SimpleAscii(t) => {
                return t.isEmpty();
            }
            ZeroTrieFlavor.PerfectHash(t) => {
                return t.isEmpty();
            }
            ZeroTrieFlavor.ExtendedCapacity(t) => {
                return t.isEmpty();
            }
        }
    }

    /// Dispatches `byteLen()` across all `ZeroTrieFlavor` variants.
    pub fn byteLen(): usize {
        match (_.flavor) {
            ZeroTrieFlavor.SimpleAscii(t) => {
                return t.byteLen();
            }
            ZeroTrieFlavor.PerfectHash(t) => {
                return t.byteLen();
            }
            ZeroTrieFlavor.ExtendedCapacity(t) => {
                return t.byteLen();
            }
        }
    }

    /// Dispatches `asBytes()` across all `ZeroTrieFlavor` variants.
    pub fn asBytes(): []const u8 {
        match (_.flavor) {
            ZeroTrieFlavor.SimpleAscii(t) => {
                return t.asBytes();
            }
            ZeroTrieFlavor.PerfectHash(t) => {
                return t.asBytes();
            }
            ZeroTrieFlavor.ExtendedCapacity(t) => {
                return t.asBytes();
            }
        }
    }

    /// Returns an iterator over all `(key, value)` pairs in this trie.
    @cfg(FEATURE_ALLOC)
    pub fn iter(): ZeroTrieIterator {
        match (_.flavor) {
            ZeroTrieFlavor.SimpleAscii(t) => {
                return ZeroTrieIterator.newAscii(t.asBytes());
            }
            ZeroTrieFlavor.PerfectHash(t) => {
                return ZeroTrieIterator.newPhf(t.asBytes());
            }
            ZeroTrieFlavor.ExtendedCapacity(t) => {
                return ZeroTrieIterator.newPhf(t.asBytes());
            }
        }
    }

    /// Serializes this `ZeroTrie` to `[tag_byte, trie_bytes...]` for binary wire transport.
    /// Mirrors Rust `impl Serialize for ZeroTrie<Store>` (`serde.rs:315-347`).
    @cfg(FEATURE_SERDE)
    pub fn serializeTaggedBytes(alloc: std.mem.Allocator): std.ArrayListUnmanaged(u8)? {
        let raw: []const u8 = _.asBytes();
        let out = std.ArrayListUnmanaged(u8).empty;
        out.ensureTotalCapacity(alloc, raw.len + 1) catch {
            return null;
        };
        out.append(alloc, _.flags()) catch {
            out.deinit(alloc);
            return null;
        };
        out.appendSlice(alloc, raw) catch {
            out.deinit(alloc);
            return null;
        };
        return out;
    }
}

impl ZeroTrieLike for ZeroTrie {
    fn get(key: []const u8): usize? {
        return _.get(key);
    }

    fn isEmpty(): bool {
        return _.isEmpty();
    }

    fn byteLen(): usize {
        return _.byteLen();
    }

    fn asBytes(): []const u8 {
        return _.asBytes();
    }
}

/// Heap-owned polymorphic `ZeroTrie<Vec<u8>>`.
@cfg(FEATURE_ALLOC)
pub struct ZeroTrieOwned {
    /// Active flavor tag.
    pub tag: ZeroTrieFlavorTag,
    /// Owned backing byte buffer.
    pub store: std.ArrayListUnmanaged(u8),

    /// Creates an empty owned `ZeroTrieOwned` (defaults to `SimpleAscii`).
    pub static fn empty(): ZeroTrieOwned {
        return ZeroTrieOwned {
            tag: ZeroTrieFlavorTag.SimpleAscii,
            store: std.ArrayListUnmanaged(u8).empty,
        };
    }

    /// Releases heap memory owned by this trie.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.store.deinit(alloc);
    }

    /// Borrows this owned trie as a polymorphic `ZeroTrie`.
    pub fn asBorrowed(): ZeroTrie {
        match (_.tag) {
            ZeroTrieFlavorTag.SimpleAscii => {
                return ZeroTrie.fromSimpleAscii(ZeroTrieSimpleAscii.fromBytes(_.store.items));
            }
            ZeroTrieFlavorTag.PerfectHash => {
                return ZeroTrie.fromPerfectHash(ZeroTriePerfectHash.fromBytes(_.store.items));
            }
            ZeroTrieFlavorTag.ExtendedCapacity => {
                return ZeroTrie.fromExtendedCapacity(ZeroTrieExtendedCapacity.fromBytes(_.store.items));
            }
        }
    }

    /// Queries the trie for a key.
    pub fn get(key: []const u8): usize? {
        return _.asBorrowed().get(key);
    }

    /// Queries the trie for a string key.
    pub fn getStr(key: string): usize? {
        return _.asBorrowed().getStr(key);
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.store.items.len == 0;
    }

    /// Returns the size in bytes.
    pub fn byteLen(): usize {
        return _.store.items.len;
    }

    /// Returns the raw byte slice.
    pub fn asBytes(): []const u8 {
        return _.store.items;
    }

    /// Returns an iterator over all `(key, value)` pairs.
    pub fn iter(): ZeroTrieIterator {
        return _.asBorrowed().iter();
    }

    /// Automatically selects `ZeroTrieSimpleAscii` when all keys are ASCII and
    /// `items.len() < 512`, otherwise selects `ZeroTriePerfectHash`.
    ///
    /// Mirrors Rust `ZeroTrie::<Vec<u8>>::try_from_tuple_slice` (`zerotrie.rs:854-863`).
    pub static fn tryFromTupleSlice(
        alloc: std.mem.Allocator,
        items: ByteSliceWithIndices,
    ): ZeroTrieBuildResult {
        if (items.isAllAscii() && items.len() < 512) {
            let built = ZeroTrieSimpleAsciiOwned.tryFromTupleSlice(alloc, items);
            return ZeroTrieBuildResult {
                trie: ZeroTrieOwned {
                    tag: ZeroTrieFlavorTag.SimpleAscii,
                    store: built.trie.store,
                },
                err: built.err,
                ok: built.ok,
            };
        }
        let built = ZeroTriePerfectHashOwned.tryFromTupleSlice(alloc, items);
        return ZeroTrieBuildResult {
            trie: ZeroTrieOwned {
                tag: ZeroTrieFlavorTag.PerfectHash,
                store: built.trie.store,
            },
            err: built.err,
            ok: built.ok,
        };
    }

    /// Builds a `ZeroTrieOwned` from unsorted `(key, value)` pairs, automatically
    /// choosing `SimpleAscii` or `PerfectHash`.
    pub static fn tryFromUnsorted(
        alloc: std.mem.Allocator,
        entries: []const KeyValuePair,
    ): ZeroTrieBuildResult {
        let all_ascii: bool = ByteSliceWithIndices.fromByteSlice(entries).isAllAscii();
        if (all_ascii && entries.len < 512) {
            let built = ZeroTrieSimpleAsciiOwned.tryFromUnsorted(alloc, entries);
            return ZeroTrieBuildResult {
                trie: ZeroTrieOwned {
                    tag: ZeroTrieFlavorTag.SimpleAscii,
                    store: built.trie.store,
                },
                err: built.err,
                ok: built.ok,
            };
        }
        let built = ZeroTriePerfectHashOwned.tryFromUnsorted(alloc, entries);
        return ZeroTrieBuildResult {
            trie: ZeroTrieOwned {
                tag: ZeroTrieFlavorTag.PerfectHash,
                store: built.trie.store,
            },
            err: built.err,
            ok: built.ok,
        };
    }

    /// Builds a `ZeroTrieOwned` from a `LiteMap`.
    @cfg(FEATURE_LITEMAP)
    pub static fn tryFromLiteMap(alloc: std.mem.Allocator, map: LiteMap): ZeroTrieBuildResult {
        return ZeroTrieOwned.tryFromTupleSlice(alloc, map.asByteSliceWithIndices());
    }
}

// ============================================================================
// Serde Binary Wire Helpers (serde.rs)
// ============================================================================

/// Owned byte string wrapper used for Serde human-readable vs. binary serialization.
/// Mirrors Rust `zerotrie::serde::SerdeByteStrOwned`.
@cfg(FEATURE_SERDE)
pub struct SerdeByteStrOwned {
    /// Owned byte payload.
    pub data: std.ArrayListUnmanaged(u8),

    /// Creates a `SerdeByteStrOwned` by copying `bytes`.
    pub static fn fromSlice(alloc: std.mem.Allocator, bytes: []const u8): SerdeByteStrOwned? {
        let buf = std.ArrayListUnmanaged(u8).empty;
        buf.appendSlice(alloc, bytes) catch {
            return null;
        };
        return SerdeByteStrOwned { data: buf };
    }

    /// Releases owned memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.data.deinit(alloc);
    }

    /// Returns the underlying byte slice.
    pub fn asBytes(): []const u8 {
        return _.data.items;
    }
}

/// Validates a `(flags, payload)` binary Serde pair against an expected trie tag byte.
/// Mirrors the binary deserialization tag check in `serde.rs`.
@cfg(FEATURE_SERDE)
pub fn validateSerdeSubtypeTag(expected_flags: u8, actual_flags: u8): bool {
    return expected_flags == actual_flags;
}
