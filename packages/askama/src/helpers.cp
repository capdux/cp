// askama/src/helpers.cp — TemplateLoop, LoopItem, Empty, Concat, and primitive helpers.
// Ported 1:1 from crates.io/askama@0.16.1 (`src/helpers.rs`).

import { CpVec } from "cap:collections";
import { appendStr } from "./error.cp";

pub struct LoopItem {
    index: usize = 1;
    index0: usize = 0;
    first: bool = true;
    last: bool = false;
    revindex: usize = 1;
    revindex0: usize = 0;
    length: usize = 0;

    pub static fn at(idx0: usize, total: usize): LoopItem {
        let rev0: usize = 0;
        if (total > idx0 + 1) {
            rev0 = total - idx0 - 1;
        }
        return LoopItem{
            index: idx0 + 1,
            index0: idx0,
            first: idx0 == 0,
            last: idx0 + 1 >= total,
            revindex: rev0 + 1,
            revindex0: rev0,
            length: total,
        };
    }

    pub fn isFirst(): bool {
        return _.first;
    }

    pub fn isLast(): bool {
        return _.last;
    }

    pub fn isEven(): bool {
        return (_.index % 2) == 0;
    }

    pub fn isOdd(): bool {
        return (_.index % 2) == 1;
    }
}

pub struct TemplateLoop {
    total: usize = 0;
    cursor: usize = 0;

    pub static fn new(total: usize): TemplateLoop {
        return TemplateLoop{ total: total, cursor: 0 };
    }

    pub fn hasNext(): bool {
        return _.cursor < _.total;
    }

    pub fn next(*_): LoopItem? {
        if (_.cursor >= _.total) {
            return null;
        }
        const item = LoopItem.at(_.cursor, _.total);
        _.cursor += 1;
        return item;
    }

    pub fn remaining(): usize {
        if (_.cursor >= _.total) {
            return 0;
        }
        return _.total - _.cursor;
    }
}

pub struct Empty {
    pub static fn new(): Empty {
        return Empty{};
    }

    pub fn writeTo(out: *CpVec<u8>) {
        * = out;
    }
}

pub struct Concat {
    left: []const u8 = "";
    right: []const u8 = "";

    pub static fn new(left: []const u8, right: []const u8): Concat {
        return Concat{ left: left, right: right };
    }

    pub fn writeTo(out: *CpVec<u8>) {
        appendStr(out, _.left);
        appendStr(out, _.right);
    }

    pub fn toString(): CpVec<u8> {
        let out = CpVec<u8>.withCapacity(_.left.len + _.right.len);
        _.writeTo(*out);
        return out;
    }

    pub fn totalLen(): usize {
        return _.left.len + _.right.len;
    }
}

pub fn asBoolI64(v: i64): bool {
    return v != 0;
}

pub fn asBoolStr(s: []const u8): bool {
    return s.len > 0;
}

pub fn asBoolBool(b: bool): bool {
    return b;
}
