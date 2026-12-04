// Source: crates.io/zerotrie (https://github.com/unicode-org/icu4x)
// Byte Perfect Hash Function (PHF) lookup, builder, and owned cache.
// Mirrors Rust `zerotrie-0.2.4/src/byte_phf/{mod.rs, builder.rs, cached_owned.rs}`.
//
// Standard layout of `PerfectByteHashMap`:
//   [p (1 byte), q_0..q_(N-1) (N bytes), k_0..k_(N-1) (N bytes)]
// Lookup algorithm for `key`:
//   1. `t = f1(key, p, N)`
//   2. `i = f2(key, q_t, N)`
//   3. If `key == k_i`, return `i`; else return `null`.

const FEATURE_ALLOC: bool = true;
import {
    ZeroTrieBuildError,
    bytesEqual,
    debugSplitAt,
    getByteChecked,
    splitFirstByte,
} from "./error.cp";

/// The cutoff for the fast version of `f1`.
/// Mirrors Rust `zerotrie::byte_phf::P_FAST_MAX`.
@cfg(FEATURE_ALLOC)
pub const P_FAST_MAX: u8 = 95;

/// The cutoff for the fast version of `f2`.
/// Mirrors Rust `zerotrie::byte_phf::Q_FAST_MAX`.
pub const Q_FAST_MAX: u8 = 95;

/// The maximum allowable value of `p`.
/// Mirrors Rust `zerotrie::byte_phf::P_REAL_MAX`.
@cfg(FEATURE_ALLOC)
pub const P_REAL_MAX: u8 = P_FAST_MAX;

/// The maximum allowable value of `q`.
/// Mirrors Rust `zerotrie::byte_phf::Q_REAL_MAX`.
@cfg(FEATURE_ALLOC)
pub const Q_REAL_MAX: u8 = 127;

/// Maximum number of times the level-2 parameter (`q`) can hit its max value
/// before advancing to the next level-1 parameter (`p`).
/// Mirrors Rust `zerotrie::byte_phf::builder::MAX_L2_SEARCH_MISSES`.
@cfg(FEATURE_ALLOC)
pub const MAX_L2_SEARCH_MISSES: usize = 24;

/// Maximum encoded byte length of a `PerfectByteHashMap` (`1 + 256 + 256 = 513`).
pub const MAX_PHF_BYTES: usize = 513;

/// Calculates the level-1 hash function `f1` for the byte PHF.
///
/// When `p == 0`, the operation is a simple modulus `byte % n`.
/// When `n == 0` (meaning `N = 256`), returns `byte` unchanged.
///
/// Mirrors Rust `zerotrie::byte_phf::f1`.
pub fn f1(byte: u8, p: u8, n: u8): u8 {
    if (n == 0) {
        return byte;
    }
    if (p == 0) {
        return byte % n;
    }
    let shift: u3 = (p & 7) as u3;
    let result: u8 = byte ^ p ^ (byte >> shift);
    return result % n;
}

/// Calculates the level-2 hash function `f2` for the byte PHF.
///
/// When `q == 0`, the operation is a simple modulus `byte % n`.
/// When `q > Q_FAST_MAX`, falls back to the iterative bit-mixing loop to
/// resolve hard bucket collisions.
///
/// Mirrors Rust `zerotrie::byte_phf::f2`.
pub fn f2(byte: u8, q: u8, n: u8): u8 {
    if (n == 0) {
        return byte;
    }
    let result: u8 = byte ^ q;
    let step: u8 = Q_FAST_MAX;
    while (step < q) {
        result = result ^ (result << 1) ^ (result >> 1);
        step = step + 1;
    }
    return result % n;
}

/// Diagnostic pair `(p, q_max)` returned by `PerfectByteHashMap.pQmax()`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PhfDiagnostics {
    /// Level-1 parameter `p`.
    pub p: u8,
    /// Maximum level-2 parameter `q` across all buckets.
    pub q_max: u8,
}

/// Diagnostic verification error returned by `PerfectByteHashMap.check()`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PhfCheckErrorKind {
    /// Expected to find a key that is present in `keys()`, but `get()` returned `null`.
    ExpectedToFind,
    /// Two distinct keys mapped to the same slot index.
    DuplicateSlot,
    /// A byte not in `keys()` was erroneously matched by `get()`.
    UnexpectedMatch,
}

/// Verification report from `PerfectByteHashMap.check()`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PhfCheckError {
    /// Kind of invariant violation detected.
    pub kind: PhfCheckErrorKind,
    /// Offending byte value.
    pub byte: u8,
}

/// Trait unifying borrowed, fixed-buffer, and heap-owned `PerfectByteHashMap` views.
pub trait ByteHashMap {
    /// Looks up `key` in constant time, returning its slot index `0..N` or `null`.
    fn get(key: u8): usize?;

    /// Returns the number of items `N` in the map.
    fn numItems(): usize;

    /// Returns the slice of `N` keys in the order stored in the map.
    fn keys(): []const u8;

    /// Returns the raw underlying PHF byte slice `[p, q..., keys...]`.
    fn asBytes(): []const u8;
}

/// A constant-time map from bytes to unique indices (`0..N`) backed by a borrowed byte slice.
///
/// Standard layout: `p` (1 byte), `N` bytes of `q`, `N` bytes of expected keys.
/// Mirrors Rust `zerotrie::byte_phf::PerfectByteHashMap<[u8]>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PerfectByteHashMap {
    /// Raw PHF buffer: `[p, q_0..q_(N-1), k_0..k_(N-1)]`.
    pub store: []const u8,

    /// Creates an instance from pre-existing bytes. See `asBytes`.
    pub static fn fromBytes(raw: []const u8): PerfectByteHashMap {
        return PerfectByteHashMap { store: raw };
    }

    /// Creates an instance from a pre-existing store slice. See `asBytes`.
    pub static fn fromStore(raw: []const u8): PerfectByteHashMap {
        return PerfectByteHashMap { store: raw };
    }

    /// Gets the slot index for the given byte, or `null` if it is not in the map.
    pub fn get(key: u8): usize? {
        let head = splitFirstByte(_.store);
        if (!head.ok) {
            return null;
        }
        let p: u8 = head.first;
        let buffer: []const u8 = head.rest;
        let n_usize: usize = buffer.len / 2;
        if (n_usize == 0) {
            return null;
        }
        let n: u8 = (n_usize & 0xFF) as u8;
        let split = debugSplitAt(buffer, n_usize);
        let qq: []const u8 = split.left;
        let eks: []const u8 = split.right;
        let l1: usize = f1(key, p, n) as usize;
        let q_opt: u8? = getByteChecked(qq, l1);
        if (q := q_opt) {
            let l2: usize = f2(key, q, n) as usize;
            let ek_opt: u8? = getByteChecked(eks, l2);
            if (ek := ek_opt) {
                if (ek == key) {
                    return l2;
                }
            }
        }
        return null;
    }

    /// Returns `true` if `key` is present in this PHF map.
    pub fn containsKey(key: u8): bool {
        if (_v := _.get(key)) {
            return true;
        }
        return false;
    }

    /// Returns the number of items `N` stored in the map (`store.len / 2`).
    pub fn numItems(): usize {
        return _.store.len / 2;
    }

    /// Returns `true` if the map has zero entries.
    pub fn isEmpty(): bool {
        return _.numItems() == 0;
    }

    /// Returns the level-1 parameter `p`, or `null` if the store is empty.
    pub fn paramP(): u8? {
        let head = splitFirstByte(_.store);
        if (!head.ok) {
            return null;
        }
        return head.first;
    }

    /// Returns the slice of `N` level-2 parameters `q_0..q_(N-1)`.
    pub fn paramQSlice(): []const u8 {
        let n: usize = _.numItems();
        if (_.store.len < 1 + n) {
            return _.store[0..0];
        }
        return _.store[1..(1 + n)];
    }

    /// Returns the slice of `N` keys in the permuted order stored in the map.
    pub fn keys(): []const u8 {
        let n: usize = _.numItems();
        return debugSplitAt(_.store, 1 + n).right;
    }

    /// Returns the key stored at slot `index`, or `null` if out of bounds.
    pub fn keyAt(index: usize): u8? {
        return getByteChecked(_.keys(), index);
    }

    /// Finds the position of `key` in `keys()` via linear scan, or `null` if absent.
    pub fn findKeyPosition(key: u8): usize? {
        let ks: []const u8 = _.keys();
        let i: usize = 0;
        while (i < ks.len) {
            if (ks[i] == key) {
                return i;
            }
            i = i + 1;
        }
        return null;
    }

    /// Returns the map as raw bytes.
    pub fn asBytes(): []const u8 {
        return _.store;
    }

    /// Returns a borrowed view of this map (identity for slice-backed map).
    pub fn asBorrowed(): PerfectByteHashMap {
        return PerfectByteHashMap.fromBytes(_.store);
    }

    /// Diagnostic function returning `p` and the maximum value of `q`.
    pub fn pQmax(): PhfDiagnostics? {
        let head = splitFirstByte(_.store);
        if (!head.ok) {
            return null;
        }
        let n: usize = head.rest.len / 2;
        if (n == 0) {
            return null;
        }
        let qq: []const u8 = debugSplitAt(head.rest, n).left;
        let max_q: u8 = 0;
        let i: usize = 0;
        while (i < qq.len) {
            if (qq[i] > max_q) {
                max_q = qq[i];
            }
            i = i + 1;
        }
        return PhfDiagnostics {
            p: head.first,
            q_max: max_q,
        };
    }

    /// Exhaustively validates all 256 possible byte values against this PHF map.
    /// Returns `null` if valid, or a `PhfCheckError` describing the first mismatch.
    pub fn check(): PhfCheckError? {
        let n: usize = _.numItems();
        let seen: [256]bool = [false; 256];
        let ks: []const u8 = _.keys();
        let b_idx: usize = 0;
        while (b_idx < 256) {
            let b: u8 = b_idx as u8;
            let res: usize? = _.get(b);
            let in_keys: bool = false;
            let k_idx: usize = 0;
            while (k_idx < ks.len) {
                if (ks[k_idx] == b) {
                    in_keys = true;
                    break;
                }
                k_idx = k_idx + 1;
            }
            if (in_keys) {
                if (slot := res) {
                    if (slot >= n || seen[slot]) {
                        return PhfCheckError {
                            kind: PhfCheckErrorKind.DuplicateSlot,
                            byte: b,
                        };
                    }
                    seen[slot] = true;
                } else {
                    return PhfCheckError {
                        kind: PhfCheckErrorKind.ExpectedToFind,
                        byte: b,
                    };
                }
            } else {
                if (_slot := res) {
                    return PhfCheckError {
                        kind: PhfCheckErrorKind.UnexpectedMatch,
                        byte: b,
                    };
                }
            }
            b_idx = b_idx + 1;
        }
        return null;
    }
}

impl ByteHashMap for PerfectByteHashMap {
    fn get(key: u8): usize? {
        return _.get(key);
    }

    fn numItems(): usize {
        return _.numItems();
    }

    fn keys(): []const u8 {
        return _.keys();
    }

    fn asBytes(): []const u8 {
        return _.asBytes();
    }
}

// ============================================================================
// PHF Builder Algorithm (byte_phf/builder.rs)
// ============================================================================

/// Fixed-capacity bucket used during PHF construction (at most 256 bytes total).
@[Copy, Clone, Debug]
struct PhfBucket {
    /// Original bucket index `0..N`.
    index: usize,
    /// Number of keys hashed into this bucket.
    count: usize,
    /// Offset into the flat bucket storage array.
    offset: usize,
}

/// Result of `findPhf`: `(p, [q_0..q_(N-1)])` or a `ZeroTrieBuildError`.
@[Copy, Clone, Debug]
pub struct PhfFindResult {
    /// Solved level-1 parameter `p`.
    pub p: u8,
    /// Solved level-2 parameters `q_0..q_(N-1)`.
    pub qq: [256]u8,
    /// Number of entries `N`.
    pub len: usize,
    /// Error if the PHF could not be solved.
    pub err: ZeroTrieBuildError?,
    /// `true` on success.
    pub ok: bool,

    /// Returns the active `q` slice `[0..len]`.
    pub fn qSlice(): []const u8 {
        return _.qq[0.._.len];
    }
}

/// Directly computes the perfect hash function parameters `(p, qq)` for `bytes`.
///
/// Mirrors Rust `zerotrie::byte_phf::builder::find` 1:1, including descending
/// bucket-size sorting, backtracking over `q`, `MAX_L2_SEARCH_MISSES`, and
/// slow-path `Q_REAL_MAX` fallback.
@cfg(FEATURE_ALLOC)
pub fn findPhf(bytes: []const u8): PhfFindResult {
    let n_usize: usize = bytes.len;
    let p: u8 = 0;
    let qq: [256]u8 = [0; 256];

    if (n_usize == 0 || n_usize >= 256) {
        return PhfFindResult {
            p: 0,
            qq: qq,
            len: if (n_usize <= 256) { n_usize } else { 256 },
            err: null,
            ok: true,
        };
    }

    let n_u8: u8 = n_usize as u8;
    let max_allowable_p: u8 = P_FAST_MAX;
    let max_allowable_q: u8 = Q_FAST_MAX;

    let bqs: [256]u8 = [0; 256];
    let seen: [256]bool = [false; 256];
    let counts: [256]usize = [0; 256];
    let write_pos: [256]usize = [0; 256];
    let bucket_data: [256]u8 = [0; 256];
    let buckets: [256]PhfBucket = [PhfBucket { index: 0, count: 0, offset: 0 }; 256];

    while (true) {
        // Count keys per level-1 bucket
        let c_idx: usize = 0;
        while (c_idx < n_usize) {
            counts[c_idx] = 0;
            c_idx = c_idx + 1;
        }
        let b_idx: usize = 0;
        while (b_idx < n_usize) {
            let l1: usize = f1(bytes[b_idx], p, n_u8) as usize;
            counts[l1] = counts[l1] + 1;
            b_idx = b_idx + 1;
        }

        // Compute prefix offsets for flat bucket storage
        let running: usize = 0;
        let o_idx: usize = 0;
        while (o_idx < n_usize) {
            buckets[o_idx] = PhfBucket {
                index: o_idx,
                count: counts[o_idx],
                offset: running,
            };
            write_pos[o_idx] = running;
            running = running + counts[o_idx];
            o_idx = o_idx + 1;
        }

        // Populate flat bucket data
        let fill_idx: usize = 0;
        while (fill_idx < n_usize) {
            let byte: u8 = bytes[fill_idx];
            let l1: usize = f1(byte, p, n_u8) as usize;
            bucket_data[write_pos[l1]] = byte;
            write_pos[l1] = write_pos[l1] + 1;
            fill_idx = fill_idx + 1;
        }

        // Insertion sort buckets by descending count (stable, matches Rust sort_by_key(-(len as isize)))
        let s_i: usize = 1;
        while (s_i < n_usize) {
            let key_bucket: PhfBucket = buckets[s_i];
            let s_j: usize = s_i;
            while (s_j > 0 && buckets[s_j - 1].count < key_bucket.count) {
                buckets[s_j] = buckets[s_j - 1];
                s_j = s_j - 1;
            }
            buckets[s_j] = key_bucket;
            s_i = s_i + 1;
        }

        // Reset q search state
        let r_idx: usize = 0;
        while (r_idx < n_usize) {
            bqs[r_idx] = 0;
            seen[r_idx] = false;
            r_idx = r_idx + 1;
        }

        let i: usize = 0;
        let num_max_q: usize = 0;
        let restart_p: bool = false;

        while (!restart_p) {
            if (i == n_usize) {
                let local_j: usize = 0;
                while (local_j < n_usize) {
                    let real_j: usize = buckets[local_j].index;
                    qq[real_j] = bqs[local_j];
                    local_j = local_j + 1;
                }
                return PhfFindResult {
                    p: p,
                    qq: qq,
                    len: n_usize,
                    err: null,
                    ok: true,
                };
            }

            let cur_bucket: PhfBucket = buckets[i];
            let collision: bool = false;
            let j: usize = 0;
            while (j < cur_bucket.count) {
                let byte: u8 = bucket_data[cur_bucket.offset + j];
                let l2: usize = f2(byte, bqs[i], n_u8) as usize;
                if (seen[l2]) {
                    // Undo marks placed so far in this bucket
                    let k: usize = 0;
                    while (k < j) {
                        let k_byte: u8 = bucket_data[cur_bucket.offset + k];
                        let k_l2: usize = f2(k_byte, bqs[i], n_u8) as usize;
                        seen[k_l2] = false;
                        k = k + 1;
                    }
                    collision = true;
                    break;
                } else {
                    seen[l2] = true;
                }
                j = j + 1;
            }

            if (!collision) {
                i = i + 1;
                continue;
            }

            // Backtrack / advance q ('reset_loop)
            while (true) {
                if (bqs[i] < max_allowable_q) {
                    bqs[i] = bqs[i] + 1;
                    break;
                }
                num_max_q = num_max_q + 1;
                bqs[i] = 0;
                if (i == 0 || num_max_q > MAX_L2_SEARCH_MISSES) {
                    if (p == max_allowable_p && max_allowable_q != Q_REAL_MAX) {
                        max_allowable_q = Q_REAL_MAX;
                        p = 0;
                        restart_p = true;
                        break;
                    } else if (p == max_allowable_p) {
                        return PhfFindResult {
                            p: 0,
                            qq: qq,
                            len: n_usize,
                            err: ZeroTrieBuildError.CouldNotSolvePerfectHash,
                            ok: false,
                        };
                    } else {
                        p = p + 1;
                        restart_p = true;
                        break;
                    }
                }
                i = i - 1;
                let prev_bucket: PhfBucket = buckets[i];
                let u: usize = 0;
                while (u < prev_bucket.count) {
                    let prev_byte: u8 = bucket_data[prev_bucket.offset + u];
                    let prev_l2: usize = f2(prev_byte, bqs[i], n_u8) as usize;
                    seen[prev_l2] = false;
                    u = u + 1;
                }
            }
        }
    }
}

/// Stack-allocated owned `PerfectByteHashMap` (up to 256 keys, 513 bytes max).
///
/// Avoids heap allocation when building a single branch node PHF.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PerfectByteHashMapFixed {
    /// Fixed backing buffer `[p, q_0..q_(N-1), k_0..k_(N-1)]`.
    pub data: [MAX_PHF_BYTES]u8,
    /// Active byte length (`2 * N + 1` for non-empty maps, or `1` for empty).
    pub len: usize,

    /// Computes a new `PerfectByteHashMapFixed` for the given byte `keys`.
    ///
    /// Mirrors Rust `PerfectByteHashMap::<Vec<u8>>::try_new`.
    @cfg(FEATURE_ALLOC)
    pub static fn tryNew(key_slice: []const u8): PerfectByteHashMapFixed? {
        let found = findPhf(key_slice);
        if (!found.ok) {
            return null;
        }
        let n_usize: usize = key_slice.len;
        let n_u8: u8 = (n_usize & 0xFF) as u8;
        let out: [MAX_PHF_BYTES]u8 = [0; MAX_PHF_BYTES];
        out[0] = found.p;
        let i: usize = 0;
        while (i < n_usize) {
            out[1 + i] = found.qq[i];
            i = i + 1;
        }
        let k_idx: usize = 0;
        while (k_idx < n_usize) {
            let key: u8 = key_slice[k_idx];
            let l1: usize = f1(key, found.p, n_u8) as usize;
            let q: u8 = found.qq[l1];
            let l2: usize = f2(key, q, n_u8) as usize;
            out[1 + n_usize + l2] = key;
            k_idx = k_idx + 1;
        }
        return PerfectByteHashMapFixed {
            data: out,
            len: n_usize * 2 + 1,
        };
    }

    /// Returns a borrowed `PerfectByteHashMap` view over this fixed buffer.
    pub fn asBorrowed(): PerfectByteHashMap {
        return PerfectByteHashMap.fromBytes(_.data[0.._.len]);
    }

    /// Returns the raw PHF bytes.
    pub fn asBytes(): []const u8 {
        return _.data[0.._.len];
    }

    /// Gets the slot index for `key`, or `null` if absent.
    pub fn get(key: u8): usize? {
        return _.asBorrowed().get(key);
    }

    /// Returns the number of keys stored in this map.
    pub fn numItems(): usize {
        return _.asBorrowed().numItems();
    }

    /// Returns the permuted key slice.
    pub fn keys(): []const u8 {
        return _.asBorrowed().keys();
    }
}

impl ByteHashMap for PerfectByteHashMapFixed {
    fn get(key: u8): usize? {
        return _.get(key);
    }

    fn numItems(): usize {
        return _.numItems();
    }

    fn keys(): []const u8 {
        return _.keys();
    }

    fn asBytes(): []const u8 {
        return _.asBytes();
    }
}

// ============================================================================
// Owned PHF Cache (byte_phf/cached_owned.rs)
// ============================================================================

/// A single cached `(input_keys -> PerfectByteHashMapFixed)` entry.
@cfg(FEATURE_ALLOC)
@[Copy, Clone, Debug]
struct PhfCacheEntry {
    /// Original unsorted/sorted input key bytes used as cache lookup key.
    keys: [256]u8,
    /// Number of bytes in `keys`.
    key_len: usize,
    /// Computed perfect hash map for `keys[0..key_len]`.
    phf: PerfectByteHashMapFixed,
}

/// Helper class for caching the results of multiple `PerfectByteHashMap` calculations.
///
/// Mirrors Rust `zerotrie::byte_phf::PerfectByteHashMapCacheOwned`.
@cfg(FEATURE_ALLOC)
pub struct PerfectByteHashMapCacheOwned {
    /// Dynamic list of cached PHF entries.
    entries: std.ArrayListUnmanaged(PhfCacheEntry),

    /// Creates a new empty cache.
    pub static fn newEmpty(): PerfectByteHashMapCacheOwned {
        return PerfectByteHashMapCacheOwned {
            entries: std.ArrayListUnmanaged(PhfCacheEntry).empty,
        };
    }

    /// Releases all heap memory owned by this cache.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    /// Returns the number of cached PHF maps.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Returns `true` if no PHF maps have been cached yet.
    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Clears all cached entries while retaining allocated capacity.
    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    /// Returns `true` if `key_slice` is already present in the cache.
    pub fn contains(key_slice: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            let entry = _.entries.items[i];
            if (entry.key_len == key_slice.len && bytesEqual(entry.keys[0..entry.key_len], key_slice)) {
                return true;
            }
            i = i + 1;
        }
        return false;
    }

    /// Gets the `PerfectByteHashMapFixed` for `key_slice`, computing and caching it
    /// on a miss. Returns `null` if the PHF could not be solved or allocation failed.
    ///
    /// Mirrors Rust `PerfectByteHashMapCacheOwned::try_get_or_insert`.
    pub fn tryGetOrInsert(*_, alloc: std.mem.Allocator, key_slice: []const u8): PerfectByteHashMapFixed? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            let entry = _.entries.items[i];
            if (entry.key_len == key_slice.len && bytesEqual(entry.keys[0..entry.key_len], key_slice)) {
                return entry.phf;
            }
            i = i + 1;
        }
        let phf_opt: PerfectByteHashMapFixed? = PerfectByteHashMapFixed.tryNew(key_slice);
        if (computed := phf_opt) {
            let key_buf: [256]u8 = [0; 256];
            let copy_len: usize = if (key_slice.len <= 256) { key_slice.len } else { 256 };
            let j: usize = 0;
            while (j < copy_len) {
                key_buf[j] = key_slice[j];
                j = j + 1;
            }
            let new_entry = PhfCacheEntry {
                keys: key_buf,
                key_len: copy_len,
                phf: computed,
            };
            _.entries.append(alloc, new_entry) catch {
                return computed;
            };
            return computed;
        }
        return null;
    }
}
