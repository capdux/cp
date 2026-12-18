// askama/src/values.cp — Runtime dynamic template values and Values context store.
// Ported 1:1 from crates.io/askama@0.16.1 (`src/values.rs`).

import { CpVec } from "cap:collections";
import {
    AskamaError,
    AskamaResult,
    strEq,
    appendStr,
    appendI64,
    appendU64,
    appendF64,
} from "./error.cp";

pub enum ValueKind {
    Null,
    Bool,
    Int,
    Uint,
    Float,
    Str,
    SafeStr,
    List,
    Map,
}

pub struct ValueNode {
    kind: ValueKind = ValueKind.Null;
    bool_val: bool = false;
    int_val: i64 = 0;
    uint_val: u64 = 0;
    float_val: f64 = 0.0;
    str_start: usize = 0;
    str_len: usize = 0;
    start: usize = 0;
    len: usize = 0;

    pub fn isNull(): bool {
        return _.kind == ValueKind.Null;
    }

    pub fn isBool(): bool {
        return _.kind == ValueKind.Bool;
    }

    pub fn isInt(): bool {
        return _.kind == ValueKind.Int;
    }

    pub fn isUint(): bool {
        return _.kind == ValueKind.Uint;
    }

    pub fn isFloat(): bool {
        return _.kind == ValueKind.Float;
    }

    pub fn isStr(): bool {
        return _.kind == ValueKind.Str || _.kind == ValueKind.SafeStr;
    }

    pub fn isSafeStr(): bool {
        return _.kind == ValueKind.SafeStr;
    }

    pub fn isList(): bool {
        return _.kind == ValueKind.List;
    }

    pub fn isMap(): bool {
        return _.kind == ValueKind.Map;
    }

    pub fn isTruthy(): bool {
        match (_.kind) {
            ValueKind.Null => return false,
            ValueKind.Bool => return _.bool_val,
            ValueKind.Int => return _.int_val != 0,
            ValueKind.Uint => return _.uint_val != 0,
            ValueKind.Float => return _.float_val != 0.0,
            ValueKind.Str => return _.str_len > 0,
            ValueKind.SafeStr => return _.str_len > 0,
            ValueKind.List => return _.len > 0,
            ValueKind.Map => return _.len > 0,
        }
    }
}

pub struct MapEntry {
    key_start: usize = 0;
    key_len: usize = 0;
    val_id: usize = 0;
}

pub struct ValuesStore {
    nodes: CpVec<ValueNode> = CpVec<ValueNode>.new();
    strings: CpVec<u8> = CpVec<u8>.new();
    list_items: CpVec<usize> = CpVec<usize>.new();
    map_entries: CpVec<MapEntry> = CpVec<MapEntry>.new();
    root_entries: CpVec<MapEntry> = CpVec<MapEntry>.new();

    pub static fn new(): ValuesStore {
        return ValuesStore{
            nodes: CpVec<ValueNode>.new(),
            strings: CpVec<u8>.new(),
            list_items: CpVec<usize>.new(),
            map_entries: CpVec<MapEntry>.new(),
            root_entries: CpVec<MapEntry>.new(),
        };
    }

    pub fn allocStr(*_, s: []const u8): [usize, usize] {
        const start = _.strings.len;
        let i: usize = 0;
        while (i < s.len) {
            _.strings.push(s[i]);
            i += 1;
        }
        return [start, s.len];
    }

    pub fn sliceStr(start: usize, len: usize): []const u8 {
        if (start + len > _.strings.len) {
            return "";
        }
        return _.strings.asSlice()[start .. start + len];
    }

    pub fn get(id: usize): ValueNode {
        if (id >= _.nodes.len) {
            return ValueNode{};
        }
        return _.nodes.at(id);
    }

    pub fn getStr(id: usize): []const u8 {
        const n = _.get(id);
        if (n.kind == ValueKind.Str || n.kind == ValueKind.SafeStr) {
            return _.sliceStr(n.str_start, n.str_len);
        }
        return "";
    }

    pub fn addNull(*_): usize {
        const id = _.nodes.len;
        _.nodes.push(ValueNode{ kind: ValueKind.Null });
        return id;
    }

    pub fn addBool(*_, v: bool): usize {
        const id = _.nodes.len;
        _.nodes.push(ValueNode{ kind: ValueKind.Bool, bool_val: v });
        return id;
    }

    pub fn addInt(*_, v: i64): usize {
        const id = _.nodes.len;
        _.nodes.push(ValueNode{ kind: ValueKind.Int, int_val: v });
        return id;
    }

    pub fn addUint(*_, v: u64): usize {
        const id = _.nodes.len;
        _.nodes.push(ValueNode{ kind: ValueKind.Uint, uint_val: v });
        return id;
    }

    pub fn addFloat(*_, v: f64): usize {
        const id = _.nodes.len;
        _.nodes.push(ValueNode{ kind: ValueKind.Float, float_val: v });
        return id;
    }

    pub fn addStr(*_, s: []const u8): usize {
        const [start, len] = _.allocStr(s);
        const id = _.nodes.len;
        _.nodes.push(ValueNode{
            kind: ValueKind.Str,
            str_start: start,
            str_len: len,
        });
        return id;
    }

    pub fn addSafeStr(*_, s: []const u8): usize {
        const [start, len] = _.allocStr(s);
        const id = _.nodes.len;
        _.nodes.push(ValueNode{
            kind: ValueKind.SafeStr,
            str_start: start,
            str_len: len,
        });
        return id;
    }

    pub fn addList(*_, items: []const usize): usize {
        const start = _.list_items.len;
        let i: usize = 0;
        while (i < items.len) {
            _.list_items.push(items[i]);
            i += 1;
        }
        const id = _.nodes.len;
        _.nodes.push(ValueNode{
            kind: ValueKind.List,
            start: start,
            len: items.len,
        });
        return id;
    }

    pub fn addMap(*_, keys: []const []const u8, vals: []const usize): usize {
        let count = keys.len;
        if (vals.len < count) {
            count = vals.len;
        }
        const start = _.map_entries.len;
        let i: usize = 0;
        while (i < count) {
            const [ks, kl] = _.allocStr(keys[i]);
            _.map_entries.push(MapEntry{
                key_start: ks,
                key_len: kl,
                val_id: vals[i],
            });
            i += 1;
        }
        const id = _.nodes.len;
        _.nodes.push(ValueNode{
            kind: ValueKind.Map,
            start: start,
            len: count,
        });
        return id;
    }

    pub fn setRoot(*_, key: []const u8, val_id: usize) {
        let i: usize = 0;
        while (i < _.root_entries.len) {
            const e = _.root_entries.at(i);
            if (strEq(_.sliceStr(e.key_start, e.key_len), key)) {
                _.root_entries.set(i, MapEntry{
                    key_start: e.key_start,
                    key_len: e.key_len,
                    val_id: val_id,
                });
                return;
            }
            i += 1;
        }
        const [ks, kl] = _.allocStr(key);
        _.root_entries.push(MapEntry{
            key_start: ks,
            key_len: kl,
            val_id: val_id,
        });
    }

    pub fn setStr(*_, key: []const u8, val: []const u8) {
        const id = _.addStr(val);
        _.setRoot(key, id);
    }

    pub fn setSafeStr(*_, key: []const u8, val: []const u8) {
        const id = _.addSafeStr(val);
        _.setRoot(key, id);
    }

    pub fn setInt(*_, key: []const u8, val: i64) {
        const id = _.addInt(val);
        _.setRoot(key, id);
    }

    pub fn setUint(*_, key: []const u8, val: u64) {
        const id = _.addUint(val);
        _.setRoot(key, id);
    }

    pub fn setBool(*_, key: []const u8, val: bool) {
        const id = _.addBool(val);
        _.setRoot(key, id);
    }

    pub fn setFloat(*_, key: []const u8, val: f64) {
        const id = _.addFloat(val);
        _.setRoot(key, id);
    }

    pub fn getRoot(key: []const u8): usize? {
        let i = _.root_entries.len;
        while (i > 0) {
            i -= 1;
            const e = _.root_entries.at(i);
            if (strEq(_.sliceStr(e.key_start, e.key_len), key)) {
                return e.val_id;
            }
        }
        return null;
    }

    pub fn getValue(key: []const u8): AskamaResult<usize> {
        if (id := _.getRoot(key)) {
            return AskamaResult<usize>.success(id);
        }
        return AskamaResult<usize>.fail(AskamaError.keyMissing(key));
    }

    pub fn mapGet(map_id: usize, key: []const u8): usize? {
        const n = _.get(map_id);
        if (n.kind != ValueKind.Map) {
            return null;
        }
        let i: usize = 0;
        while (i < n.len) {
            const e = _.map_entries.at(n.start + i);
            if (strEq(_.sliceStr(e.key_start, e.key_len), key)) {
                return e.val_id;
            }
            i += 1;
        }
        return null;
    }

    pub fn mapEntryKey(map_id: usize, idx: usize): []const u8 {
        const n = _.get(map_id);
        if (n.kind != ValueKind.Map || idx >= n.len) {
            return "";
        }
        const e = _.map_entries.at(n.start + idx);
        return _.sliceStr(e.key_start, e.key_len);
    }

    pub fn mapEntryVal(map_id: usize, idx: usize): usize? {
        const n = _.get(map_id);
        if (n.kind != ValueKind.Map || idx >= n.len) {
            return null;
        }
        return _.map_entries.at(n.start + idx).val_id;
    }

    pub fn listLen(list_id: usize): usize {
        const n = _.get(list_id);
        if (n.kind != ValueKind.List) {
            return 0;
        }
        return n.len;
    }

    pub fn listGet(list_id: usize, idx: usize): usize? {
        const n = _.get(list_id);
        if (n.kind != ValueKind.List || idx >= n.len) {
            return null;
        }
        return _.list_items.at(n.start + idx);
    }

    // Resolve dotted path like "user.profile.name"
    pub fn resolvePath(path: []const u8): usize? {
        let seg_start: usize = 0;
        let cur_id: usize? = null;
        let first = true;
        let i: usize = 0;
        while (i <= path.len) {
            if (i == path.len || path[i] == '.') {
                const seg = path[seg_start .. i];
                if (first) {
                    cur_id = _.getRoot(seg);
                    first = false;
                } else {
                    if (cid := cur_id) {
                        cur_id = _.mapGet(cid, seg);
                    } else {
                        return null;
                    }
                }
                seg_start = i + 1;
            }
            i += 1;
        }
        return cur_id;
    }

    pub fn displayInto(id: usize, out: *CpVec<u8>) {
        const n = _.get(id);
        match (n.kind) {
            ValueKind.Null => {},
            ValueKind.Bool => {
                if (n.bool_val) {
                    appendStr(out, "true");
                } else {
                    appendStr(out, "false");
                }
            },
            ValueKind.Int => appendI64(out, n.int_val),
            ValueKind.Uint => appendU64(out, n.uint_val),
            ValueKind.Float => appendF64(out, n.float_val),
            ValueKind.Str => appendStr(out, _.sliceStr(n.str_start, n.str_len)),
            ValueKind.SafeStr => appendStr(out, _.sliceStr(n.str_start, n.str_len)),
            ValueKind.List => {
                out.push('[');
                let i: usize = 0;
                while (i < n.len) {
                    if (i > 0) {
                        appendStr(out, ", ");
                    }
                    _.displayInto(_.list_items.at(n.start + i), out);
                    i += 1;
                }
                out.push(']');
            },
            ValueKind.Map => {
                out.push('{');
                let i: usize = 0;
                while (i < n.len) {
                    if (i > 0) {
                        appendStr(out, ", ");
                    }
                    const e = _.map_entries.at(n.start + i);
                    appendStr(out, _.sliceStr(e.key_start, e.key_len));
                    appendStr(out, ": ");
                    _.displayInto(e.val_id, out);
                    i += 1;
                }
                out.push('}');
            },
        }
    }

    pub fn displayToString(id: usize): CpVec<u8> {
        let out = CpVec<u8>.new();
        _.displayInto(id, *out);
        return out;
    }

    pub fn asI64(id: usize): i64? {
        const n = _.get(id);
        if (n.kind == ValueKind.Int) {
            return n.int_val;
        }
        if (n.kind == ValueKind.Uint) {
            return i64(n.uint_val);
        }
        return null;
    }

    pub fn asU64(id: usize): u64? {
        const n = _.get(id);
        if (n.kind == ValueKind.Uint) {
            return n.uint_val;
        }
        if (n.kind == ValueKind.Int && n.int_val >= 0) {
            return u64(n.int_val);
        }
        return null;
    }

    pub fn equalValues(a_id: usize, b_id: usize): bool {
        const a = _.get(a_id);
        const b = _.get(b_id);
        if (a.kind == b.kind) {
            match (a.kind) {
                ValueKind.Null => return true,
                ValueKind.Bool => return a.bool_val == b.bool_val,
                ValueKind.Int => return a.int_val == b.int_val,
                ValueKind.Uint => return a.uint_val == b.uint_val,
                ValueKind.Float => return a.float_val == b.float_val,
                ValueKind.Str => return strEq(_.getStr(a_id), _.getStr(b_id)),
                ValueKind.SafeStr => return strEq(_.getStr(a_id), _.getStr(b_id)),
                ValueKind.List => {
                    if (a.len != b.len) {
                        return false;
                    }
                    let i: usize = 0;
                    while (i < a.len) {
                        if (!_.equalValues(_.list_items.at(a.start + i), _.list_items.at(b.start + i))) {
                            return false;
                        }
                        i += 1;
                    }
                    return true;
                },
                ValueKind.Map => return a.len == b.len,
            }
        }
        if (a.isStr() && b.isStr()) {
            return strEq(_.getStr(a_id), _.getStr(b_id));
        }
        if (ai := _.asI64(a_id)) {
            if (bi := _.asI64(b_id)) {
                return ai == bi;
            }
        }
        return false;
    }
}
