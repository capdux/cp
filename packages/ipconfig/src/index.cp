// Source: crates.io/ipconfig@0.3.5 (https://github.com/liranringel/ipconfig, MIT OR Apache-2.0) | Upstream LOC: 869 -> CP LOC: 709 (81.6%)
// Network adapters, IP/gateway/DNS/prefix inspection, and computer DNS configuration.

const std = @import("std");
export * from "./error.cp";
export * from "./bindings.cp";
export * from "./computer.cp";
export * from "./adapter.cp";

import { Adapter, getDefaultLoopbackAdapter } from "./adapter.cp";

/// Enumerate network adapters (returns at least the loopback adapter on POSIX hosts).
pub fn getAdapters(allocator: std.mem.Allocator): ![]Adapter {
    let list: std.ArrayListUnmanaged(Adapter) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < list.items.len) {
            list.items[i].deinit(allocator);
            i += 1;
        }
        list.deinit(allocator);
    }
    try list.append(allocator, try getDefaultLoopbackAdapter(allocator));
    return list.toOwnedSlice(allocator);
}

/// Free a slice of `Adapter` structs returned by `getAdapters`.
pub fn freeAdapters(allocator: std.mem.Allocator, adapters: []Adapter) {
    let i: usize = 0;
    while (i < adapters.len) {
        adapters[i].deinit(allocator);
        i += 1;
    }
    unsafe { allocator.free(adapters); }
}
