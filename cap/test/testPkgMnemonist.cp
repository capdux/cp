// Comprehensive Test Suite for `mnemonist@0.40.8` Pure-CP Package
// Covers all data structure families, spatial/metric trees, text indices,
// caches, bitsets, tries, crit-bit trees, suffix arrays, and utilities.

import {
    // Utilities & Sort
    compareI64,
    compareStrings,
    clz32,
    ctz32,
    popcount32,
    nextPowerOfTwo,
    bitRank32,
    bitSelect32,
    murmurHash3,
    fnv1a32,
    binarySearch,
    lowerBound,
    upperBound,
    gallopingSearch,
    insertionSort,
    quickSort,
    radixSortU32,
    mergeSortedSlices,
    intersectSorted,
    levenshteinDistance,
    damerauLevenshteinDistance,
    euclideanDistance,
    // Stacks, Queues, Buffers, Lists, DSU
    Stack,
    FixedStack,
    Queue,
    FixedDeque,
    CircularBuffer,
    LinkedList,
    HashedArrayTree,
    StaticDisjointSet,
    MultiArray,
    FixedQueue,
    RingDeque,
    // Vectors & Sparse
    Vector,
    Uint32Vector,
    SparseSet,
    SparseQueueSet,
    SparseMap,
    // Heaps & Interval Tree
    Heap,
    MinHeap,
    MaxHeap,
    FixedReverseHeap,
    FibonacciHeap,
    createMinFibonacciHeapI64,
    nsmallest,
    nlargest,
    Interval,
    StaticIntervalTree,
    // Maps, MultiMaps, MultiSets & Set Algebra
    BiMap,
    StringBiMap,
    StringDefaultMap,
    DefaultWeakMap,
    defaultFuzzyNormalize,
    FuzzyMap,
    FuzzyMultiMap,
    StringMultiMap,
    MultiSet,
    StringMultiSet,
    StringSet,
    SetOps,
    IntSet,
    IntSetOps,
    OrderedSet,
    OrderedMap,
    MultiSetOps,
    // Caches & Probabilistic
    LRUCache,
    LRUCacheWithDelete,
    IntLRUCache,
    LRUStack,
    BloomFilter,
    CountingBloomFilter,
    // Bit Structures
    BitSet,
    BitVector,
    // Tries & Crit-bit
    Trie,
    TrieMap,
    SemiDynamicTrie,
    CritbitTreeMap,
    FixedCritbitTreeMap,
    RadixTree,
    // Suffix Arrays
    SuffixArray,
    GeneralizedSuffixArray,
    // Spatial & Metric Trees
    BKTree,
    KDPoint,
    KDTree,
    VPTree,
    // Text & Fuzzy Indices
    InvertedIndex,
    PassjoinIndex,
    SymSpell,
    SymSpellOptions,
    // Advanced Indices
    FenwickTree,
    SegmentTree,
    SkipList,
} from "../../packages/mnemonist/src/index.cp";

const std = @import("std");

fn defaultZeroStr(k: []const u8): i64 {
    * = k;
    return 0;
}

fn defaultHandleVal(h: usize): usize {
    return h * 10;
}

fn eqI64(a: i64, b: i64): bool {
    return a == b;
}

fn absDiffF64(a: f64, b: f64): f64 {
    return @abs(a - b);
}

fn addI64(a: i64, b: i64): i64 {
    return a + b;
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;

    // 1. Utilities, Binary Search, Sort, Merge & Levenshtein
    const sorted_arr: [6]i64 = [ 1, 3, 5, 5, 7, 9 ];
    try std.testing.expectEqual(@as(i64, 5), sorted_arr[binarySearch(i64, &sorted_arr, 5).?]);
    try std.testing.expectEqual(@as(usize, 4), binarySearch(i64, &sorted_arr, 7).?);
    try std.testing.expect(binarySearch(i64, &sorted_arr, 4) == null);
    try std.testing.expectEqual(@as(usize, 2), lowerBound(i64, &sorted_arr, 5));
    try std.testing.expectEqual(@as(usize, 4), upperBound(i64, &sorted_arr, 5));
    try std.testing.expectEqual(@as(usize, 5), gallopingSearch(i64, &sorted_arr, 9).?);

    let to_sort: [5]i64 = [ 50, 10, 40, 20, 30 ];
    insertionSort(i64, &to_sort);
    try std.testing.expectEqual(@as(i64, 10), to_sort[0]);
    try std.testing.expectEqual(@as(i64, 50), to_sort[4]);

    let q_arr: [6]i64 = [ 9, 2, 7, 1, 8, 3 ];
    quickSort(i64, &q_arr);
    try std.testing.expectEqual(@as(i64, 1), q_arr[0]);
    try std.testing.expectEqual(@as(i64, 9), q_arr[5]);

    let r_arr: [6]u32 = [ 300, 10, 5000, 2, 99, 1000 ];
    try radixSortU32(alloc, &r_arr);
    try std.testing.expectEqual(@as(u32, 2), r_arr[0]);
    try std.testing.expectEqual(@as(u32, 5000), r_arr[5]);

    const m_a: [3]i64 = [ 1, 4, 7 ];
    const m_b: [3]i64 = [ 2, 4, 8 ];
    const merged = try mergeSortedSlices(i64, alloc, &m_a, &m_b);
    defer alloc.free(merged);
    try std.testing.expectEqual(@as(usize, 6), merged.len);
    try std.testing.expectEqual(@as(i64, 1), merged[0]);
    try std.testing.expectEqual(@as(i64, 8), merged[5]);

    const inter = try intersectSorted(i64, alloc, &m_a, &m_b);
    defer alloc.free(inter);
    try std.testing.expectEqual(@as(usize, 1), inter.len);
    try std.testing.expectEqual(@as(i64, 4), inter[0]);

    try std.testing.expectEqual(@as(usize, 3), levenshteinDistance("kitten", "sitting"));
    try std.testing.expectEqual(@as(usize, 1), damerauLevenshteinDistance("ca", "ac"));
    try std.testing.expectEqual(@as(u32, 3), popcount32(0b10110));
    try std.testing.expectEqual(@as(usize, 16), nextPowerOfTwo(13));
    try std.testing.expectEqual(@as(u32, 2), bitRank32(0b10110, 4));
    try std.testing.expectEqual(@as(u32, 2), bitSelect32(0b10110, 2).?);
    try std.testing.expect(murmurHash3("mnemonist", 0) != 0);
    try std.testing.expect(fnv1a32("mnemonist") != 0);
    try std.testing.expectEqual(@as(u32, 31), clz32(1));
    try std.testing.expectEqual(@as(u32, 3), ctz32(8));

    // 2. Stack, FixedStack, Queue, FixedDeque, CircularBuffer, FixedQueue, RingDeque
    let st = Stack<i64>.init(alloc);
    defer st.deinit();
    * = try st.push(10);
    * = try st.push(20);
    * = try st.push(30);
    try std.testing.expectEqual(@as(usize, 3), st.size());
    try std.testing.expectEqual(@as(i64, 30), st.peek().?);
    try std.testing.expectEqual(@as(i64, 30), st.pop().?);
    try std.testing.expectEqual(@as(i64, 20), st.pop().?);

    let fst = try FixedStack<i64>.init(alloc, 2);
    defer fst.deinit();
    * = try fst.push(1);
    * = try fst.push(2);
    try std.testing.expect(fst.isFull());
    try std.testing.expect(!fst.tryPush(3));
    try std.testing.expectEqual(@as(i64, 2), fst.pop().?);

    let q = Queue<i64>.init(alloc);
    defer q.deinit();
    * = try q.enqueue(100);
    * = try q.enqueue(200);
    * = try q.enqueue(300);
    try std.testing.expectEqual(@as(i64, 100), q.dequeue().?);
    try std.testing.expectEqual(@as(i64, 200), q.peek().?);
    try std.testing.expectEqual(@as(i64, 300), q.peekLast().?);

    let fd = try FixedDeque<i64>.init(alloc, 4);
    defer fd.deinit();
    * = try fd.push(2);
    * = try fd.push(3);
    * = try fd.unshift(1);
    * = try fd.unshift(0);
    try std.testing.expectEqual(@as(i64, 0), fd.shift().?);
    try std.testing.expectEqual(@as(i64, 3), fd.pop().?);

    let cb = try CircularBuffer<i64>.init(alloc, 3);
    defer cb.deinit();
    try std.testing.expect(cb.push(1) == null);
    try std.testing.expect(cb.push(2) == null);
    try std.testing.expect(cb.push(3) == null);
    try std.testing.expectEqual(@as(i64, 1), cb.push(4).?); // overwrites 1
    try std.testing.expectEqual(@as(i64, 2), cb.peekFirst().?);
    try std.testing.expectEqual(@as(i64, 4), cb.peekLast().?);

    let fq = try FixedQueue<i64>.init(alloc, 3);
    defer fq.deinit();
    * = try fq.enqueue(7);
    * = try fq.enqueue(8);
    try std.testing.expectEqual(@as(i64, 7), fq.dequeue().?);

    let rd = RingDeque<i64>.init(alloc);
    defer rd.deinit();
    * = try rd.push(2);
    * = try rd.unshift(1);
    * = try rd.push(3);
    try std.testing.expectEqual(@as(i64, 1), rd.shift().?);
    try std.testing.expectEqual(@as(i64, 3), rd.pop().?);

    // 3. LinkedList, HashedArrayTree, StaticDisjointSet, MultiArray
    let ll = LinkedList<i64>.init(alloc);
    defer ll.deinit();
    * = try ll.push(1);
    * = try ll.push(2);
    * = try ll.unshift(0);
    try std.testing.expectEqual(@as(usize, 3), ll.size());
    try std.testing.expectEqual(@as(i64, 0), ll.peek().?);
    try std.testing.expectEqual(@as(i64, 2), ll.peekLast().?);
    ll.reverse();
    try std.testing.expectEqual(@as(i64, 2), ll.shift().?);
    try std.testing.expectEqual(@as(i64, 0), ll.pop().?);

    let hat = try HashedArrayTree<i64>.init(alloc, 2);
    defer hat.deinit();
    let hi: i64 = 0;
    while (hi < 25) : (hi += 1) {
        * = try hat.push(hi * 2);
    }
    try std.testing.expectEqual(@as(usize, 25), hat.size());
    try std.testing.expectEqual(@as(i64, 40), hat.get(20).?);

    let dsu = try StaticDisjointSet.init(alloc, 6);
    defer dsu.deinit();
    * = dsu.unionSets(0, 1);
    * = dsu.unionSets(1, 2);
    * = dsu.unionSets(3, 4);
    try std.testing.expect(dsu.connected(0, 2));
    try std.testing.expect(!dsu.connected(0, 3));
    try std.testing.expectEqual(@as(usize, 3), dsu.subsetCount());

    let ma = try MultiArray<i64>.init(alloc, 5);
    defer ma.deinit();
    * = try ma.set(2, 100);
    * = try ma.set(2, 200);
    try std.testing.expectEqual(@as(usize, 2), ma.count(2));
    try std.testing.expectEqual(@as(usize, 1), ma.dimension());

    // 4. Vector, SparseSet, SparseQueueSet, SparseMap
    let vec = try Uint32Vector.init(alloc);
    defer vec.deinit();
    * = try vec.push(11);
    * = try vec.push(22);
    * = try vec.push(33);
    try std.testing.expectEqual(@as(u32, 22), vec.get(1).?);
    try std.testing.expectEqual(@as(u32, 33), vec.pop().?);

    let sset = try SparseSet.init(alloc, 32);
    defer sset.deinit();
    * = sset.add(5);
    * = sset.add(12);
    try std.testing.expect(sset.has(5));
    try std.testing.expect(!sset.has(7));
    * = sset.delete(5);
    try std.testing.expect(!sset.has(5));
    try std.testing.expectEqual(@as(usize, 1), sset.size());

    let sqs = try SparseQueueSet.init(alloc, 16);
    defer sqs.deinit();
    * = sqs.add(3);
    * = sqs.add(1);
    * = sqs.add(3); // duplicate ignored
    try std.testing.expectEqual(@as(usize, 2), sqs.size());
    try std.testing.expectEqual(@as(usize, 3), sqs.dequeue().?);
    try std.testing.expectEqual(@as(usize, 1), sqs.dequeue().?);

    let smap = try SparseMap<i64>.init(alloc, 16);
    defer smap.deinit();
    * = smap.set(4, 42);
    * = smap.set(9, 99);
    try std.testing.expectEqual(@as(i64, 42), smap.get(4).?);
    * = smap.delete(4);
    try std.testing.expect(smap.get(4) == null);

    // 5. Heap, MinHeap, MaxHeap, FixedReverseHeap, FibonacciHeap & StaticIntervalTree
    let heap = Heap<i64>.init(alloc, compareI64);
    defer heap.deinit();
    * = try heap.push(5);
    * = try heap.push(1);
    * = try heap.push(9);
    * = try heap.push(3);
    try std.testing.expectEqual(@as(i64, 1), heap.pop().?);
    try std.testing.expectEqual(@as(i64, 3), heap.pop().?);

    let minh = MinHeap<i64>.init(alloc);
    defer minh.deinit();
    * = try minh.push(8);
    * = try minh.push(2);
    try std.testing.expectEqual(@as(i64, 2), minh.pop().?);

    let maxh = MaxHeap<i64>.init(alloc);
    defer maxh.deinit();
    * = try maxh.push(8);
    * = try maxh.push(2);
    * = try maxh.push(15);
    try std.testing.expectEqual(@as(i64, 15), maxh.pop().?);

    let frh = try FixedReverseHeap<i64>.init(alloc, 3, compareI64);
    defer frh.deinit();
    * = frh.push(50);
    * = frh.push(10);
    * = frh.push(40);
    * = frh.push(5);
    * = frh.push(20);
    const top3 = try frh.consume(alloc);
    defer alloc.free(top3);
    try std.testing.expectEqual(@as(i64, 5), top3[0]);
    try std.testing.expectEqual(@as(i64, 10), top3[1]);
    try std.testing.expectEqual(@as(i64, 20), top3[2]);

    let fib = createMinFibonacciHeapI64(alloc);
    defer fib.deinit();
    * = try fib.push(25);
    * = try fib.push(4);
    * = try fib.push(17);
    * = try fib.push(9);
    try std.testing.expectEqual(@as(i64, 4), fib.pop().?);
    try std.testing.expectEqual(@as(i64, 9), fib.pop().?);
    try std.testing.expectEqual(@as(i64, 17), fib.pop().?);

    const sample_nums: [6]i64 = [ 12, 3, 19, 7, 1, 25 ];
    const sm2 = try nsmallest(i64, alloc, 2, &sample_nums, compareI64);
    defer alloc.free(sm2);
    try std.testing.expectEqual(@as(i64, 1), sm2[0]);
    try std.testing.expectEqual(@as(i64, 3), sm2[1]);
    const lg2 = try nlargest(i64, alloc, 2, &sample_nums, compareI64);
    defer alloc.free(lg2);
    try std.testing.expectEqual(@as(i64, 25), lg2[0]);
    try std.testing.expectEqual(@as(i64, 19), lg2[1]);

    const ivs: [4]Interval<i64> = [
        Interval<i64>.init(1.0, 5.0, 1),
        Interval<i64>.init(3.0, 8.0, 2),
        Interval<i64>.init(10.0, 15.0, 3),
        Interval<i64>.init(2.0, 12.0, 4),
    ];
    let itree = try StaticIntervalTree<i64>.fromIntervals(alloc, &ivs);
    defer itree.deinit();
    try std.testing.expectEqual(@as(usize, 3), itree.pointCount(4.0));
    try std.testing.expectEqual(@as(usize, 2), itree.pointCount(11.0));
    try std.testing.expectEqual(@as(usize, 0), itree.pointCount(20.0));

    // 6. BiMap, DefaultMap, DefaultWeakMap, FuzzyMap, MultiMap, MultiSet & SetOps
    let bimap = StringBiMap.init(alloc);
    defer bimap.deinit();
    try bimap.set("one", "1");
    try bimap.set("two", "2");
    try std.testing.expect(std.mem.eql(u8, "1", bimap.get("one").?));
    try std.testing.expect(std.mem.eql(u8, "two", bimap.inverseGet("2").?));

    let dmap = StringDefaultMap<i64>.init(alloc, defaultZeroStr);
    defer dmap.deinit();
    try std.testing.expectEqual(@as(i64, 0), try dmap.get("missing"));
    try std.testing.expect(dmap.has("missing"));

    let dwm = DefaultWeakMap<usize>.init(alloc, defaultHandleVal);
    defer dwm.deinit();
    try std.testing.expectEqual(@as(usize, 70), try dwm.get(7));

    let fmap = FuzzyMap<i64>.init(alloc);
    defer fmap.deinit();
    try fmap.set("  Hello  ", 42);
    try std.testing.expectEqual(@as(i64, 42), (try fmap.get("hello")).?);

    let fmmap = FuzzyMultiMap<i64>.init(alloc);
    defer fmmap.deinit();
    try fmmap.set("Rust", 1);
    try fmmap.set("  RUST ", 2);
    try std.testing.expectEqual(@as(usize, 2), try fmmap.count("rust"));

    let mmap = StringMultiMap<i64>.init(alloc);
    defer mmap.deinit();
    try mmap.set("fruit", 1);
    try mmap.set("fruit", 2);
    try std.testing.expectEqual(@as(usize, 2), mmap.count("fruit"));

    let mset = StringMultiSet.init(alloc);
    defer mset.deinit();
    try mset.add("apple", 3);
    try mset.add("banana", 2);
    try std.testing.expectEqual(@as(usize, 5), mset.size());
    try std.testing.expectEqual(@as(usize, 3), mset.get("apple"));
    * = mset.remove("apple", 1);
    try std.testing.expectEqual(@as(usize, 2), mset.get("apple"));

    const s1_arr: [3]string = ["a", "b", "c"];
    let s1 = try StringSet.fromSlice(alloc, s1_arr[0..3]);
    defer s1.deinit();
    const s2_arr: [3]string = ["b", "c", "d"];
    let s2 = try StringSet.fromSlice(alloc, s2_arr[0..3]);
    defer s2.deinit();
    try std.testing.expectEqual(@as(usize, 2), SetOps.intersectionSize(s1, s2));
    try std.testing.expectEqual(@as(usize, 4), SetOps.unionSize(s1, s2));
    try std.testing.expect(SetOps.jaccard(s1, s2) == 0.5);

    const is1_arr: [3]u64 = [1, 2, 3];
    let is1 = try IntSet.fromSlice(alloc, is1_arr[0..3]);
    defer is1.deinit();
    const is2_arr: [2]u64 = [2, 3];
    let is2 = try IntSet.fromSlice(alloc, is2_arr[0..2]);
    defer is2.deinit();
    try std.testing.expect(IntSetOps.isSuperset(is1, is2));

    let oset = OrderedSet<i64>.init(alloc, compareI64);
    defer oset.deinit();
    * = try oset.add(30);
    * = try oset.add(10);
    * = try oset.add(20);
    try std.testing.expectEqual(@as(i64, 10), oset.min().?);
    try std.testing.expectEqual(@as(i64, 20), oset.floor(25).?);
    try std.testing.expectEqual(@as(i64, 30), oset.ceil(25).?);

    let omap = OrderedMap<i64, i64>.init(alloc, compareI64);
    defer omap.deinit();
    try omap.set(2, 200);
    try omap.set(1, 100);
    try std.testing.expectEqual(@as(i64, 100), omap.get(1).?);

    try std.testing.expect(MultiSetOps.shannonEntropy(mset) > 0.9);

    // 7. LRUCache, LRUCacheWithDelete, IntLRUCache, LRUStack, BloomFilter & CountingBloomFilter
    let lru = try LRUCache<i64>.init(alloc, 2);
    defer lru.deinit();
    try lru.set("a", 1);
    try lru.set("b", 2);
    try std.testing.expectEqual(@as(i64, 1), lru.get("a").?); // promotes "a"
    const ev = try lru.setpop("c", 3); // evicts "b"
    try std.testing.expect(ev.evicted);
    try std.testing.expect(std.mem.eql(u8, "b", ev.key));
    try std.testing.expect(!lru.has("b"));
    try std.testing.expect(lru.has("a"));

    let lrud = try LRUCacheWithDelete<i64>.init(alloc, 3);
    defer lrud.deinit();
    try lrud.set("x", 10);
    try lrud.set("y", 20);
    try std.testing.expectEqual(@as(i64, 10), lrud.removePop("x").?);
    try std.testing.expectEqual(@as(usize, 1), lrud.size());

    let ilru = try IntLRUCache<i64>.init(alloc, 2);
    defer ilru.deinit();
    try ilru.set(1, 100);
    try ilru.set(2, 200);
    try ilru.set(3, 300);
    try std.testing.expect(!ilru.has(1));
    try std.testing.expectEqual(@as(i64, 300), ilru.get(3).?);

    let lstack = try LRUStack.init(alloc, 2);
    defer lstack.deinit();
    try lstack.push("p1");
    try lstack.push("p2");
    try lstack.push("p3");
    try std.testing.expect(!lstack.has("p1"));
    try std.testing.expect(lstack.has("p3"));

    let bf = try BloomFilter.init(alloc, 100, 0.01);
    defer bf.deinit();
    bf.add("alpha");
    bf.add("beta");
    try std.testing.expect(bf.testItem("alpha"));
    try std.testing.expect(bf.testItem("beta"));
    try std.testing.expect(!bf.testItem("definitely-not-added-xyz-999"));
    try std.testing.expect(bf.rate() < 0.01);

    let cbf = try CountingBloomFilter.init(alloc, 100, 0.01);
    defer cbf.deinit();
    cbf.add("token");
    try std.testing.expect(cbf.testItem("token"));
    * = cbf.remove("token");
    try std.testing.expect(!cbf.testItem("token"));

    // 8. BitSet & BitVector
    let bs = try BitSet.init(alloc, 128);
    defer bs.deinit();
    bs.set(3, 1);
    bs.set(10, 1);
    bs.set(65, 1);
    try std.testing.expectEqual(@as(usize, 3), bs.count());
    try std.testing.expectEqual(@as(usize, 2), bs.rank(65));
    try std.testing.expectEqual(@as(usize, 65), bs.select(3).?);
    try std.testing.expectEqual(@as(usize, 3), bs.firstSet().?);
    try std.testing.expectEqual(@as(usize, 65), bs.lastSet().?);
    bs.flip(10);
    try std.testing.expect(!bs.testBit(10));

    let bv = try BitVector.init(alloc, 8);
    defer bv.deinit();
    * = try bv.push(1);
    * = try bv.push(0);
    * = try bv.push(1);
    try std.testing.expectEqual(@as(usize, 3), bv.bitLength());
    try std.testing.expectEqual(@as(usize, 2), bv.count());
    try std.testing.expectEqual(@as(u1, 1), bv.pop().?);

    // 9. Trie, TrieMap, SemiDynamicTrie, CritbitTreeMap, FixedCritbitTreeMap & RadixTree
    let trie = try Trie.init(alloc);
    defer trie.deinit();
    * = try trie.add("cat");
    * = try trie.add("car");
    * = try trie.add("cart");
    try std.testing.expect(trie.has("car"));
    try std.testing.expect(!trie.has("ca"));
    try std.testing.expectEqual(@as(usize, 3), trie.countPrefix("ca"));
    try std.testing.expect(std.mem.eql(u8, "cart", trie.longestPrefix("cartoon").?));

    let tmap = try TrieMap<i64>.init(alloc);
    defer tmap.deinit();
    try tmap.set("foo", 1);
    try tmap.set("foobar", 2);
    try std.testing.expectEqual(@as(i64, 2), tmap.get("foobar").?);

    let sdt = try SemiDynamicTrie.init(alloc);
    defer sdt.deinit();
    * = try sdt.add("hello");
    * = try sdt.add("help");
    try std.testing.expect(sdt.has("hello"));
    try std.testing.expect(!sdt.has("hell"));

    let cbmap = CritbitTreeMap<i64>.init(alloc);
    defer cbmap.deinit();
    try cbmap.set("banana", 2);
    try cbmap.set("apple", 1);
    try cbmap.set("apricot", 3);
    try std.testing.expectEqual(@as(i64, 1), cbmap.get("apple").?);
    try std.testing.expect(std.mem.eql(u8, "apple", cbmap.minKey().?));
    try std.testing.expect(std.mem.eql(u8, "banana", cbmap.maxKey().?));
    const ap_hits = try cbmap.findPrefix(alloc, "ap");
    defer alloc.free(ap_hits);
    try std.testing.expectEqual(@as(usize, 2), ap_hits.len);
    try std.testing.expect(cbmap.delete("apple"));
    try std.testing.expect(!cbmap.has("apple"));

    let fcb = try FixedCritbitTreeMap<i64>.init(alloc, 4);
    defer fcb.deinit();
    try fcb.set("k1", 10);
    try fcb.set("k2", 20);
    try std.testing.expectEqual(@as(i64, 20), fcb.get("k2").?);

    let rtree = try RadixTree<i64>.init(alloc);
    defer rtree.deinit();
    try rtree.set("romane", 1);
    try rtree.set("romanus", 2);
    try rtree.set("romulus", 3);
    try std.testing.expectEqual(@as(i64, 2), rtree.get("romanus").?);

    // 10. SuffixArray & GeneralizedSuffixArray
    let sa = try SuffixArray.init(alloc, "banana");
    defer sa.deinit();
    try std.testing.expect(sa.has("ana"));
    try std.testing.expect(!sa.has("xyz"));
    try std.testing.expectEqual(@as(usize, 2), sa.countOccurrences("ana"));
    try std.testing.expect(std.mem.eql(u8, "ana", sa.longestRepeatedSubstring()));

    const gsa_docs: [3][]const u8 = [ "abcdefg", "zbcdefy", "xxbcdefq" ];
    let gsa = try GeneralizedSuffixArray.init(alloc, &gsa_docs);
    defer gsa.deinit();
    const lcs = try gsa.longestCommonSubstring(alloc);
    try std.testing.expect(std.mem.eql(u8, "bcdef", lcs));

    // 11. BKTree, KDTree & VPTree
    let bk = BKTree.init(alloc);
    defer bk.deinit();
    try bk.add("book");
    try bk.add("books");
    try bk.add("cake");
    try bk.add("boo");
    const bk_hits = try bk.search(alloc, "book", 1);
    defer alloc.free(bk_hits);
    try std.testing.expectEqual(@as(usize, 3), bk_hits.len);

    const p0: [2]f64 = [ 0.0, 0.0 ];
    const p1: [2]f64 = [ 5.0, 4.0 ];
    const p2: [2]f64 = [ 2.0, 3.0 ];
    const p3: [2]f64 = [ 9.0, 6.0 ];
    const kd_pts: [4]KDPoint<i64> = [
        KDPoint<i64>{ coords: &p0, value: 0 },
        KDPoint<i64>{ coords: &p1, value: 1 },
        KDPoint<i64>{ coords: &p2, value: 2 },
        KDPoint<i64>{ coords: &p3, value: 3 },
    ];
    let kdt = try KDTree<i64>.init(alloc, &kd_pts, 2);
    defer kdt.deinit();
    const q_pt: [2]f64 = [ 2.1, 2.9 ];
    const nn = kdt.nearestNeighbor(&q_pt).?;
    try std.testing.expectEqual(@as(i64, 2), nn.value);

    const vp_vals: [5]f64 = [ 1.0, 4.0, 7.0, 10.0, 15.0 ];
    let vpt = try VPTree<f64>.init(alloc, &vp_vals, absDiffF64);
    defer vpt.deinit();
    const vp_hits = try vpt.nearestNeighbors(alloc, 2, 6.5);
    defer alloc.free(vp_hits);
    try std.testing.expectEqual(@as(usize, 2), vp_hits.len);
    try std.testing.expectEqual(@as(f64, 7.0), vp_hits[0].item);

    // 12. InvertedIndex, PassjoinIndex & SymSpell
    let inv = InvertedIndex<i64>.init(alloc);
    defer inv.deinit();
    try inv.add("The quick brown fox", 1);
    try inv.add("The lazy brown dog", 2);
    try inv.add("Quick silver fox", 3);
    const and_res = try inv.andQuery(alloc, "quick fox");
    defer alloc.free(and_res);
    try std.testing.expectEqual(@as(usize, 2), and_res.len);

    let pj = PassjoinIndex.init(alloc, 1);
    defer pj.deinit();
    try pj.add("hello");
    try pj.add("hallo");
    try pj.add("world");
    const pj_hits = try pj.search(alloc, "hello");
    defer alloc.free(pj_hits);
    try std.testing.expectEqual(@as(usize, 2), pj_hits.len);

    let sym = SymSpell.init(alloc, SymSpellOptions{ max_distance: 2, prefix_length: 7 });
    defer sym.deinit();
    try sym.add("algorithm", 10);
    try sym.add("logarithm", 5);
    try sym.add("elephant", 20);
    const sym_best = (try sym.bestSuggestion(alloc, "algoritm", 2)).?;
    try std.testing.expect(std.mem.eql(u8, "algorithm", sym_best.term));
    try std.testing.expectEqual(@as(usize, 1), sym_best.distance);

    // 13. FenwickTree, SegmentTree & SkipList
    const ft_init: [5]i64 = [ 1, 2, 3, 4, 5 ];
    let ft = try FenwickTree.fromSlice(alloc, &ft_init);
    defer ft.deinit();
    try std.testing.expectEqual(@as(i64, 15), ft.prefixSum(4));
    try std.testing.expectEqual(@as(i64, 9), ft.rangeSum(1, 3));
    ft.add(2, 10);
    try std.testing.expectEqual(@as(i64, 25), ft.prefixSum(4));

    let seg = try SegmentTree<i64>.fromSlice(alloc, &ft_init, 0, addI64);
    defer seg.deinit();
    try std.testing.expectEqual(@as(i64, 15), seg.query(0, 5));
    seg.update(2, 13);
    try std.testing.expectEqual(@as(i64, 25), seg.query(0, 5));

    let sl = try SkipList<i64, i64>.init(alloc, compareI64);
    defer sl.deinit();
    try sl.set(30, 300);
    try sl.set(10, 100);
    try sl.set(20, 200);
    try std.testing.expectEqual(@as(i64, 10), sl.minKey().?);
    try std.testing.expectEqual(@as(i64, 200), sl.get(20).?);
    try std.testing.expect(sl.delete(20));
    try std.testing.expect(!sl.has(20));

    // Keep unused imports referenced cleanly
    * = compareStrings("a", "b");
    * = euclideanDistance(&p0, &p1);
    let _bm = BiMap<i64, i64>.init(alloc, eqI64, eqI64);
    _bm.deinit();
    let _ms = MultiSet<i64>.init(alloc, eqI64);
    _ms.deinit();
    let _v = try Vector<i64>.init(alloc);
    _v.deinit();
    let _fh = FibonacciHeap<i64>.init(alloc, compareI64);
    _fh.deinit();
}
