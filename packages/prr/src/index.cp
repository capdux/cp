// Source: npm/prr@1.0.1 (https://github.com/rvagg/prr, MIT) | Upstream LOC: 62 -> CP LOC: 73 (117.7%)
const std = @import("std");
import { JsonValue } from "cap:json";

pub struct DescriptorOptions {
    enumerable: bool = false,
    configurable: bool = false,
    writable: bool = false,
}

pub struct PropertyDescriptor {
    key: []const u8 = "",
    value: JsonValue = .{},
    enumerable: bool = false,
    configurable: bool = false,
    writable: bool = false,
}

pub fn parseFlags(spec: []const u8): DescriptorOptions {
    let opts = DescriptorOptions {};
    for (ch of spec) {
        if (ch == 'e') opts.enumerable = true;
        if (ch == 'c') opts.configurable = true;
        if (ch == 'w') opts.writable = true;
    }
    return opts;
}

pub fn makeOptions(value: JsonValue, opts: DescriptorOptions): PropertyDescriptor {
    return PropertyDescriptor { value: value, enumerable: opts.enumerable, configurable: opts.configurable, writable: opts.writable };
}

pub fn makeOptionsStr(value: JsonValue, spec: []const u8): PropertyDescriptor {
    return makeOptions(value, parseFlags(spec));
}

pub struct PropertyStore {
    alloc: std.mem.Allocator,
    props: std.ArrayList(PropertyDescriptor) = .empty,

    pub static fn init(alloc: std.mem.Allocator): PropertyStore { return PropertyStore { alloc: alloc }; }
    pub fn deinit(*_) { _.props.deinit(_.alloc); }

    pub fn define(*_, key: []const u8, value: JsonValue, opts: DescriptorOptions): !void {
        let desc = makeOptions(value, opts);
        desc.key = key;
        for (i of 0.._.props.items.len) {
            if (std.mem.eql(u8, _.props.items[i].key, key)) { _.props.items[i] = desc; return; }
        }
        try _.props.append(_.alloc, desc);
    }

    pub fn get(key: []const u8): PropertyDescriptor? {
        for (item of _.props.items) { if (std.mem.eql(u8, item.key, key)) return item; }
        return null;
    }
}

pub fn prr(store: *PropertyStore, key: []const u8, value: JsonValue, spec: []const u8): !*PropertyStore {
    try store.define(key, value, parseFlags(spec));
    return store;
}

pub fn prrOpts(store: *PropertyStore, key: []const u8, value: JsonValue, opts: DescriptorOptions): !*PropertyStore {
    try store.define(key, value, opts);
    return store;
}

pub fn prrMany(store: *PropertyStore, obj: JsonValue, spec: []const u8): !*PropertyStore {
    const opts = parseFlags(spec);
    if (fields := obj.asObject()) { for (f of fields) { try store.define(f.key, f.value, opts); } }
    return store;
}
