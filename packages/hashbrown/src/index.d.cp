// Type definitions for CP

import { HashMapU64V } from "./map_specialized.cp";
import { HashSetU64V } from "./set_specialized.cp";
export class HbGetResult {
    found: bool,
    value: i64,
}

export class HbInsertResult {
    ok: bool,
    replaced: bool,
    old_value: i64,
}

export class HashMapU64 {
    inner: HashMapU64V<i64>,
    fn new(): HashMapU64;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn containsKey(key: u64): bool;
    fn get(key: u64): HbGetResult;
    fn insert(_: auto, key: u64, value: i64): HbInsertResult;
    fn remove(_: auto, key: u64): HbGetResult;
}

export class HashSetU64 {
    inner: HashSetU64V,
    fn new(): HashSetU64;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn insert(_: auto, key: u64): bool;
    fn contains(key: u64): bool;
    fn remove(_: auto, key: u64): bool;
}

