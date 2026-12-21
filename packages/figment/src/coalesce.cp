// Conflict resolution & coalescing strategies: `Order`, `merge`, `join`, `admerge`, `adjoin`.
// Mirrors `figment::coalesce`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Profile } from "./profile.cp";
import { Value, FigmentDict, ProfileMap } from "./value/value.cp";

/// Conflict resolution strategy when combining two configuration sources.
///
/// | Strategy  | Dictionaries   | Arrays        | All Others    |
/// |-----------|----------------|---------------|---------------|
/// | `Join`    | Union, Recurse | Keep Existing | Keep Existing |
/// | `Adjoin`  | Union, Recurse | Concatenate   | Keep Existing |
/// | `Merge`   | Union, Recurse | Use Incoming  | Use Incoming  |
/// | `Admerge` | Union, Recurse | Concatenate   | Use Incoming  |
pub enum Order {
    Merge,
    Join,
    Adjoin,
    Admerge,

    /// Returns `true` if incoming values win over existing values (`Merge` or `Admerge`).
    fn prefersIncoming(): bool {
        return _ == .Merge || _ == .Admerge;
    }

    /// Returns `true` if existing values win over incoming values (`Join` or `Adjoin`).
    fn prefersExisting(): bool {
        return _ == .Join || _ == .Adjoin;
    }

    /// Returns `true` if conflicting arrays are concatenated (`Adjoin` or `Admerge`).
    fn concatenatesArrays(): bool {
        return _ == .Adjoin || _ == .Admerge;
    }
}

/// Coalesces two `Profile` values according to `order`:
/// - `Join` / `Adjoin` keep `existing`
/// - `Merge` / `Admerge` take `incoming`
pub fn coalesceProfile(alloc: std.mem.Allocator, existing: Profile, incoming: Profile, order: Order): Profile! {
    if (order.prefersExisting()) {
        return existing.clone(alloc);
    }
    return incoming.clone(alloc);
}

/// Coalesces two `Value`s according to `order`, producing a fresh owned `Value`.
pub fn coalesceValue(alloc: std.mem.Allocator, existing: Value, incoming: Value, order: Order): Value! {
    // Both are Dicts: union and recurse
    if (existing.kind == .Dict && incoming.kind == .Dict) {
        const merged_dict = coalesceDict(alloc, existing.dict_val, incoming.dict_val, order)?;
        let res = Value.fromDict(merged_dict);
        res.setTag(if (order.prefersExisting()) existing.tag() else incoming.tag());
        return res;
    }

    // Both are Arrays and order is Adjoin/Admerge: concatenate
    if (existing.kind == .Array && incoming.kind == .Array && order.concatenatesArrays()) {
        let arr = ManagedVec<Value>.init(alloc);
        errdefer {
            for (*item of arr.items) item.deinit(alloc);
            arr.deinit();
        }
        const total = existing.array_val.items.len + incoming.array_val.items.len;
        arr.reserve(total)?;
        for (item of existing.array_val.items) {
            const c = item.clone(alloc)?;
            arr.appendAssumeCapacity(c);
        }
        for (item of incoming.array_val.items) {
            const c = item.clone(alloc)?;
            arr.appendAssumeCapacity(c);
        }
        let res = Value.fromArray(arr);
        res.setTag(existing.tag());
        return res;
    }

    // All other cases: Join/Adjoin keeps existing, Merge/Admerge takes incoming
    if (order.prefersExisting()) {
        return existing.clone(alloc);
    }
    return incoming.clone(alloc);
}

/// Coalesces two `FigmentDict`s according to `order`, returning a new owned `FigmentDict`.
pub fn coalesceDict(alloc: std.mem.Allocator, existing: FigmentDict, incoming: FigmentDict, order: Order): FigmentDict! {
    let out = FigmentDict.init();
    errdefer out.deinit(alloc);

    // Process all keys in `existing`
    for (entry of existing.items()) {
        if (inc_val := incoming.get(entry.key)) {
            const combined = coalesceValue(alloc, entry.value, inc_val, order)?;
            out.insert(alloc, entry.key, combined)?;
        } else {
            const cloned = entry.value.clone(alloc)?;
            out.insert(alloc, entry.key, cloned)?;
        }
    }

    // Add keys only in `incoming`
    for (entry of incoming.items()) {
        if (!existing.containsKey(entry.key)) {
            const cloned = entry.value.clone(alloc)?;
            out.insert(alloc, entry.key, cloned)?;
        }
    }

    return out;
}

/// Coalesces two `ProfileMap`s according to `order`, returning a new owned `ProfileMap`.
pub fn coalesceProfileMap(alloc: std.mem.Allocator, existing: ProfileMap, incoming: ProfileMap, order: Order): ProfileMap! {
    let out = ProfileMap.init();
    errdefer out.deinit(alloc);

    for (entry of existing.items()) {
        if (inc_dict := incoming.get(entry.profile)) {
            const combined = coalesceDict(alloc, entry.dict, inc_dict, order)?;
            out.insert(alloc, entry.profile, combined)?;
        } else {
            const cloned = entry.dict.clone(alloc)?;
            out.insert(alloc, entry.profile, cloned)?;
        }
    }

    for (entry of incoming.items()) {
        if (!existing.contains(entry.profile)) {
            const cloned = entry.dict.clone(alloc)?;
            out.insert(alloc, entry.profile, cloned)?;
        }
    }

    return out;
}

/// Convenience helper: merges `incoming` into `existing` (`Order.Merge`).
pub fn mergeDict(alloc: std.mem.Allocator, existing: FigmentDict, incoming: FigmentDict): FigmentDict! {
    return coalesceDict(alloc, existing, incoming, .Merge);
}

/// Convenience helper: joins `incoming` into `existing` (`Order.Join`).
pub fn joinDict(alloc: std.mem.Allocator, existing: FigmentDict, incoming: FigmentDict): FigmentDict! {
    return coalesceDict(alloc, existing, incoming, .Join);
}

/// Convenience helper: admerges `incoming` into `existing` (`Order.Admerge`).
pub fn admergeDict(alloc: std.mem.Allocator, existing: FigmentDict, incoming: FigmentDict): FigmentDict! {
    return coalesceDict(alloc, existing, incoming, .Admerge);
}

/// Convenience helper: adjoins `incoming` into `existing` (`Order.Adjoin`).
pub fn adjoinDict(alloc: std.mem.Allocator, existing: FigmentDict, incoming: FigmentDict): FigmentDict! {
    return coalesceDict(alloc, existing, incoming, .Adjoin);
}
