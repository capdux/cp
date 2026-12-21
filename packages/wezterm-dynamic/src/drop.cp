// packages/wezterm-dynamic/src/drop.cp
// Iterative non-recursive destructor for deeply nested Values (prevents stack overflow)

import { Value } from "./value.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

/// Iteratively drops a Value tree without risking stack overflow on deeply nested containers.
pub fn dropSafely(alloc: std.mem.Allocator, root: *Value) {
    let stack = ManagedVec<Value>.init(alloc);

    stack.push(root.*) catch {
        root.deinit(alloc);
        return;
    };
    root.* = Value.Null;

    while (stack.items.len > 0) {
        let cur = stack.pop().?;
        switch (cur) {
            Value.String => |s| {
                unsafe { alloc.free(s); }
            },
            Value.Array => |*arr| {
                for (item of arr.items_list.items) {
                    stack.push(item) catch {
                        let tmp = item;
                        tmp.deinit(alloc);
                    };
                }
                arr.items_list.deinit(alloc);
            },
            Value.Object => |*obj| {
                for (entry of obj.entries_list.items) {
                    stack.push(entry.key) catch {
                        let tk = entry.key;
                        tk.deinit(alloc);
                    };
                    stack.push(entry.value) catch {
                        let tv = entry.value;
                        tv.deinit(alloc);
                    };
                }
                obj.entries_list.deinit(alloc);
            },
            else => {},
        }
    }
}
