// packages/bon/src/collections.cp — Ergonomic collection builders (bon::vec!, bon::map!, bon::set!)
// Ported 1:1 from crates.io/bon@3.10.3 (src/collections.rs)

import { CpVec } from "cap:collections";

/// Key-value entry for `MapBuilder` (equivalent to `bon::map! { k: v }`).
pub struct MapEntry {
    pub key: string;
    pub value: string;
}

/// Fluent builder for constructing string maps with deduplicated keys.
pub struct MapBuilder {
    pub entries: CpVec<MapEntry>;

    pub static fn new(): MapBuilder {
        return MapBuilder {
            entries: CpVec<MapEntry>.new(),
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
    }

    pub fn insert(*_, key: string, value: string): bool {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (_.entries.data[i].key == key) {
                _.entries.data[i].value = value;
                return false;
            }
            i += 1;
        }
        _.entries.push(MapEntry { key: key, value: value });
        return true;
    }

    pub fn get(key: string): string? {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (_.entries.data[i].key == key) {
                return _.entries.data[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn containsKey(key: string): bool {
        return _.get(key) != null;
    }

    pub fn len(): usize {
        return _.entries.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.len == 0;
    }
}

/// Fluent builder for constructing deduplicated sets (equivalent to `bon::set! [ ... ]`).
pub struct SetBuilder {
    pub items: CpVec<string>;

    pub static fn new(): SetBuilder {
        return SetBuilder {
            items: CpVec<string>.new(),
        };
    }

    pub fn deinit(*_) {
        _.items.deinit();
    }

    pub fn insert(*_, item: string): bool {
        let i: usize = 0;
        while (i < _.items.len) {
            if (_.items.data[i] == item) {
                return false;
            }
            i += 1;
        }
        _.items.push(item);
        return true;
    }

    pub fn contains(item: string): bool {
        let i: usize = 0;
        while (i < _.items.len) {
            if (_.items.data[i] == item) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.len == 0;
    }
}

/// Constructs a `Vec<string>` from a slice of items (equivalent to `bon::vec![...]`).
pub fn bonVec(items: []const string): CpVec<string> {
    let out = CpVec<string>.new();
    let i: usize = 0;
    while (i < items.len) {
        out.push(items[i]);
        i += 1;
    }
    return out;
}

/// Constructs a `SetBuilder` from a slice of items (equivalent to `bon::set![...]`).
pub fn bonSet(items: []const string): SetBuilder {
    let out = SetBuilder.new();
    let i: usize = 0;
    while (i < items.len) {
        * = out.insert(items[i]);
        i += 1;
    }
    return out;
}
