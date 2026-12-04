// Type definitions for CP

import { ALL_ONES_U64, BITS } from "./range.cp";
import { BIT_MASK_LUT, popcount64, ctz64, clz64, setRangeWords, clearRangeWords, toggleRangeWords, countOnesRangeWords, containsAllRangeWords, containsAnyRangeWords } from "./block.cp";
import { Ones, Zeroes } from "./iter.cp";
import { BitSetFormat } from "./fixed_bitset.cp";
export class BitSet256 {
    words: [4]u64,
    fn init(): BitSet256;
    fn full(): BitSet256;
    fn len(): usize;
    fn clear(_: auto);
    fn contains(bit: usize): bool;
    fn insert(_: auto, bit: usize): bool;
    fn put(_: auto, bit: usize): bool;
    fn set(_: auto, bit: usize, enabled: bool);
    fn copyBit(_: auto, src_bit: usize, to: usize);
    fn remove(_: auto, bit: usize): bool;
    fn toggle(_: auto, bit: usize);
    fn setRange(_: auto, start: usize, end: usize);
    fn clearRange(_: auto, start: usize, end: usize);
    fn toggleRange(_: auto, start: usize, end: usize);
    fn countOnes(): usize;
    fn countZeroes(): usize;
    fn countOnesInRange(start: usize, end: usize): usize;
    fn containsAllInRange(start: usize, end: usize): bool;
    fn containsAnyInRange(start: usize, end: usize): bool;
    fn isEmpty(): bool;
    fn isClear(): bool;
    fn isFull(): bool;
    fn firstOne(): usize?;
    fn minimum(): usize?;
    fn maximum(): usize?;
    fn nextOne(from_bit: usize): usize?;
    fn unionWith(_: auto, other: BitSet256);
    fn intersectWith(_: auto, other: BitSet256);
    fn differenceWith(_: auto, other: BitSet256);
    fn symmetricDiffWith(_: auto, other: BitSet256);
    fn unionCount(other: BitSet256): usize;
    fn intersectionCount(other: BitSet256): usize;
    fn differenceCount(other: BitSet256): usize;
    fn symmetricDifferenceCount(other: BitSet256): usize;
    fn isSubsetOf(other: BitSet256): bool;
    fn isSupersetOf(other: BitSet256): bool;
    fn isDisjoint(other: BitSet256): bool;
    fn equals(other: BitSet256): bool;
}

export class BitSet1024 {
    words: [16]u64,
    fn init(): BitSet1024;
    fn full(): BitSet1024;
    fn len(): usize;
    fn clear(_: auto);
    fn contains(bit: usize): bool;
    fn insert(_: auto, bit: usize): bool;
    fn put(_: auto, bit: usize): bool;
    fn set(_: auto, bit: usize, enabled: bool);
    fn copyBit(_: auto, src_bit: usize, to: usize);
    fn remove(_: auto, bit: usize): bool;
    fn toggle(_: auto, bit: usize);
    fn setRange(_: auto, start: usize, end: usize);
    fn clearRange(_: auto, start: usize, end: usize);
    fn toggleRange(_: auto, start: usize, end: usize);
    fn countOnes(): usize;
    fn countZeroes(): usize;
    fn countOnesInRange(start: usize, end: usize): usize;
    fn containsAllInRange(start: usize, end: usize): bool;
    fn containsAnyInRange(start: usize, end: usize): bool;
    fn isEmpty(): bool;
    fn isClear(): bool;
    fn isFull(): bool;
    fn firstOne(): usize?;
    fn minimum(): usize?;
    fn maximum(): usize?;
    fn nextOne(from_bit: usize): usize?;
    fn unionWith(_: auto, other: BitSet1024);
    fn intersectWith(_: auto, other: BitSet1024);
    fn differenceWith(_: auto, other: BitSet1024);
    fn symmetricDiffWith(_: auto, other: BitSet1024);
    fn unionCount(other: BitSet1024): usize;
    fn intersectionCount(other: BitSet1024): usize;
    fn differenceCount(other: BitSet1024): usize;
    fn symmetricDifferenceCount(other: BitSet1024): usize;
    fn isSubsetOf(other: BitSet1024): bool;
    fn isSupersetOf(other: BitSet1024): bool;
    fn isDisjoint(other: BitSet1024): bool;
    fn equals(other: BitSet1024): bool;
}

