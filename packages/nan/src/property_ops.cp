// nan::property_ops — Nan::Set, Nan::Get, Nan::Has, Nan::Delete, Nan::DefineOwnProperty & Private props
const std = @import("std");
import { NanMaybeBool, NanMaybeLocal, NanValue } from "./value.cp";

/// Property attribute bitmask matching `v8::PropertyAttribute`.
pub const PROP_ATTR_NONE: u8 = 0;
pub const PROP_ATTR_READ_ONLY: u8 = 1 << 0;
pub const PROP_ATTR_DONT_ENUM: u8 = 1 << 1;
pub const PROP_ATTR_DONT_DELETE: u8 = 1 << 2;

/// Stored property entry on a `NanObjectRecord`.
pub struct NanPropertyEntry {
    pub key: []const u8,
    pub value: NanValue,
    pub attributes: u8,
    pub is_private: bool,

    pub fn isReadOnly(): bool { return (_.attributes & PROP_ATTR_READ_ONLY) != 0; }
    pub fn isEnumerable(): bool { return (_.attributes & PROP_ATTR_DONT_ENUM) == 0; }
    pub fn isConfigurable(): bool { return (_.attributes & PROP_ATTR_DONT_DELETE) == 0; }
}

/// In-memory JS object backing `Nan::Set` / `Nan::Get` / `Nan::Has` / `Nan::Delete` / `Nan::DefineOwnProperty`.
pub struct NanObjectRecord {
    pub id: u64,
    pub prototype_id: u64,
    pub props: std.ArrayList(NanPropertyEntry),
    pub elements: std.ArrayList(NanValue),
    pub frozen: bool,
    pub sealed: bool,

    pub static fn init(id: u64): NanObjectRecord {
        return NanObjectRecord{
            id: id,
            prototype_id: 0,
            props: .empty,
            elements: .empty,
            frozen: false,
            sealed: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.props.deinit(allocator);
        _.elements.deinit(allocator);
    }

    /// `Nan::Set(object, key, value)`
    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, val: NanValue): !NanMaybeBool {
        for (i of 0.._.props.items.len) {
            if (!_.props.items[i].is_private and std.mem.eql(u8, _.props.items[i].key, key)) {
                if (_.frozen or _.props.items[i].isReadOnly()) {
                    return NanMaybeBool.just(false);
                }
                _.props.items[i].value = val;
                return NanMaybeBool.just(true);
            }
        }
        if (_.frozen or _.sealed) return NanMaybeBool.just(false);
        try _.props.append(allocator, NanPropertyEntry{
            key: key,
            value: val,
            attributes: PROP_ATTR_NONE,
            is_private: false,
        });
        return NanMaybeBool.just(true);
    }

    /// `Nan::DefineOwnProperty(object, key, value, attribs)`
    pub fn defineOwnProperty(*_, allocator: std.mem.Allocator, key: []const u8, val: NanValue, attribs: u8): !NanMaybeBool {
        for (i of 0.._.props.items.len) {
            if (!_.props.items[i].is_private and std.mem.eql(u8, _.props.items[i].key, key)) {
                if (!_.props.items[i].isConfigurable()) return NanMaybeBool.just(false);
                _.props.items[i].value = val;
                _.props.items[i].attributes = attribs;
                return NanMaybeBool.just(true);
            }
        }
        if (_.frozen or _.sealed) return NanMaybeBool.just(false);
        try _.props.append(allocator, NanPropertyEntry{
            key: key,
            value: val,
            attributes: attribs,
            is_private: false,
        });
        return NanMaybeBool.just(true);
    }

    /// `Nan::ForceSet(object, key, value, attribs)`
    pub fn forceSet(*_, allocator: std.mem.Allocator, key: []const u8, val: NanValue, attribs: u8): !NanMaybeBool {
        for (i of 0.._.props.items.len) {
            if (!_.props.items[i].is_private and std.mem.eql(u8, _.props.items[i].key, key)) {
                _.props.items[i].value = val;
                _.props.items[i].attributes = attribs;
                return NanMaybeBool.just(true);
            }
        }
        try _.props.append(allocator, NanPropertyEntry{
            key: key,
            value: val,
            attributes: attribs,
            is_private: false,
        });
        return NanMaybeBool.just(true);
    }

    /// `Nan::Get(object, key)`
    pub fn get(key: []const u8): NanMaybeLocal {
        for (p of _.props.items) {
            if (!p.is_private and std.mem.eql(u8, p.key, key)) {
                return NanMaybeLocal.of(p.value);
            }
        }
        return NanMaybeLocal.of(NanValue.undefinedVal());
    }

    /// `Nan::HasOwnProperty(object, key)`
    pub fn hasOwnProperty(key: []const u8): NanMaybeBool {
        for (p of _.props.items) {
            if (!p.is_private and std.mem.eql(u8, p.key, key)) {
                return NanMaybeBool.just(true);
            }
        }
        return NanMaybeBool.just(false);
    }

    /// `Nan::Delete(object, key)`
    pub fn deleteProp(*_, key: []const u8): NanMaybeBool {
        for (i of 0.._.props.items.len) {
            if (!_.props.items[i].is_private and std.mem.eql(u8, _.props.items[i].key, key)) {
                if (_.frozen or _.sealed or !_.props.items[i].isConfigurable()) {
                    return NanMaybeBool.just(false);
                }
                * = _.props.orderedRemove(i);
                return NanMaybeBool.just(true);
            }
        }
        return NanMaybeBool.just(true);
    }

    /// `Nan::SetPrivate(object, key, value)`
    pub fn setPrivate(*_, allocator: std.mem.Allocator, key: []const u8, val: NanValue): !NanMaybeBool {
        for (i of 0.._.props.items.len) {
            if (_.props.items[i].is_private and std.mem.eql(u8, _.props.items[i].key, key)) {
                _.props.items[i].value = val;
                return NanMaybeBool.just(true);
            }
        }
        try _.props.append(allocator, NanPropertyEntry{
            key: key,
            value: val,
            attributes: PROP_ATTR_DONT_ENUM,
            is_private: true,
        });
        return NanMaybeBool.just(true);
    }

    /// `Nan::GetPrivate(object, key)`
    pub fn getPrivate(key: []const u8): NanMaybeLocal {
        for (p of _.props.items) {
            if (p.is_private and std.mem.eql(u8, p.key, key)) {
                return NanMaybeLocal.of(p.value);
            }
        }
        return NanMaybeLocal.of(NanValue.undefinedVal());
    }

    /// `Nan::DeletePrivate(object, key)`
    pub fn deletePrivate(*_, key: []const u8): NanMaybeBool {
        for (i of 0.._.props.items.len) {
            if (_.props.items[i].is_private and std.mem.eql(u8, _.props.items[i].key, key)) {
                * = _.props.orderedRemove(i);
                return NanMaybeBool.just(true);
            }
        }
        return NanMaybeBool.just(true);
    }

    /// `Nan::Set(object, index, value)`
    pub fn setIndex(*_, allocator: std.mem.Allocator, idx: usize, val: NanValue): !NanMaybeBool {
        if (_.frozen) return NanMaybeBool.just(false);
        while (_.elements.items.len <= idx) {
            try _.elements.append(allocator, NanValue.undefinedVal());
        }
        _.elements.items[idx] = val;
        return NanMaybeBool.just(true);
    }

    /// `Nan::Get(object, index)`
    pub fn getIndex(idx: usize): NanMaybeLocal {
        if (idx >= _.elements.items.len) return NanMaybeLocal.of(NanValue.undefinedVal());
        return NanMaybeLocal.of(_.elements.items[idx]);
    }

    /// `Nan::GetOwnPropertyNames(object)`
    pub fn getOwnPropertyNames(allocator: std.mem.Allocator): ![][]const u8 {
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(allocator);
        for (p of _.props.items) {
            if (!p.is_private and p.isEnumerable()) {
                try out.append(allocator, p.key);
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn freeze(*_) {
        _.frozen = true;
        _.sealed = true;
    }

    pub fn seal(*_) {
        _.sealed = true;
    }
}
