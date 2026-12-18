// konst/src/array_builder.cp — Const ArrayBuilder, ArrayIntoIter, array_from_fn, array_map, array_zip.
// Ported 1:1 from crates.io/konst@0.4.3 (`src/array.rs`, `src/array/array_builder.rs`, `src/array/array_into_iter.rs`).

import { CpVec } from "cap:col";

// ==================== U8 (u8) ArrayBuilder & ArrayIntoIter ====================
pub struct ArrayBuilderU8 {
    buf: CpVec<u8> = CpVec<u8>.new();
    cap: usize = 0;
    pub static fn new(cap_n: usize): ArrayBuilderU8 {
        return ArrayBuilderU8{ buf: CpVec<u8>.withCapacity(cap_n), cap: cap_n };
    }
    pub fn len(): usize { return _.buf.len; }
    pub fn capacity(): usize { return _.cap; }
    pub fn isEmpty(): bool { return _.buf.len == 0; }
    pub fn isFull(): bool { return _.buf.len >= _.cap; }
    pub fn push(*_, v: u8): bool {
        if (_.buf.len >= _.cap) { return false; }
        _.buf.push(v);
        return true;
    }
    pub fn extendFromSlice(*_, s: []const u8): usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < s.len && _.buf.len < _.cap) {
            _.buf.push(s[i]);
            added += 1;
            i += 1;
        }
        return added;
    }
    pub fn fillRemaining(*_, val: u8) {
        while (_.buf.len < _.cap) { _.buf.push(val); }
    }
    pub fn asSlice(): []const u8 { return _.buf.asSlice(); }
    pub fn build(): CpVec<u8> { return _.buf; }
}

pub struct ArrayIntoIterU8 {
    buf: CpVec<u8> = CpVec<u8>.new();
    front: usize = 0;
    back: usize = 0;
    pub static fn fromSlice(s: []const u8): ArrayIntoIterU8 {
        let v = CpVec<u8>.withCapacity(s.len);
        let i: usize = 0;
        while (i < s.len) { v.push(s[i]); i += 1; }
        return ArrayIntoIterU8{ buf: v, front: 0, back: s.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn next(*_): u8? {
        if (_.front >= _.back) { return null; }
        const v = _.buf.get(_.front);
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): u8? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.buf.get(_.back);
    }
    pub fn asSlice(): []const u8 { return _.buf.asSlice()[_.front .. _.back]; }
}

pub fn arrayFromFnU8(n: usize, f: fn(usize): u8): CpVec<u8> {
    let b = ArrayBuilderU8.new(n);
    let i: usize = 0;
    while (i < n) { * = b.push(f(i)); i += 1; }
    return b.build();
}
pub fn arrayRepeatU8(val: u8, n: usize): CpVec<u8> {
    let b = ArrayBuilderU8.new(n);
    b.fillRemaining(val);
    return b.build();
}
pub fn arrayConcatU8(a: []const u8, b: []const u8): CpVec<u8> {
    let out = ArrayBuilderU8.new(a.len + b.len);
    * = out.extendFromSlice(a);
    * = out.extendFromSlice(b);
    return out.build();
}

// ==================== U16 (u16) ArrayBuilder & ArrayIntoIter ====================
pub struct ArrayBuilderU16 {
    buf: CpVec<u16> = CpVec<u16>.new();
    cap: usize = 0;
    pub static fn new(cap_n: usize): ArrayBuilderU16 {
        return ArrayBuilderU16{ buf: CpVec<u16>.withCapacity(cap_n), cap: cap_n };
    }
    pub fn len(): usize { return _.buf.len; }
    pub fn capacity(): usize { return _.cap; }
    pub fn isEmpty(): bool { return _.buf.len == 0; }
    pub fn isFull(): bool { return _.buf.len >= _.cap; }
    pub fn push(*_, v: u16): bool {
        if (_.buf.len >= _.cap) { return false; }
        _.buf.push(v);
        return true;
    }
    pub fn extendFromSlice(*_, s: []const u16): usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < s.len && _.buf.len < _.cap) {
            _.buf.push(s[i]);
            added += 1;
            i += 1;
        }
        return added;
    }
    pub fn fillRemaining(*_, val: u16) {
        while (_.buf.len < _.cap) { _.buf.push(val); }
    }
    pub fn asSlice(): []const u16 { return _.buf.asSlice(); }
    pub fn build(): CpVec<u16> { return _.buf; }
}

pub struct ArrayIntoIterU16 {
    buf: CpVec<u16> = CpVec<u16>.new();
    front: usize = 0;
    back: usize = 0;
    pub static fn fromSlice(s: []const u16): ArrayIntoIterU16 {
        let v = CpVec<u16>.withCapacity(s.len);
        let i: usize = 0;
        while (i < s.len) { v.push(s[i]); i += 1; }
        return ArrayIntoIterU16{ buf: v, front: 0, back: s.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn next(*_): u16? {
        if (_.front >= _.back) { return null; }
        const v = _.buf.get(_.front);
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): u16? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.buf.get(_.back);
    }
    pub fn asSlice(): []const u16 { return _.buf.asSlice()[_.front .. _.back]; }
}

pub fn arrayFromFnU16(n: usize, f: fn(usize): u16): CpVec<u16> {
    let b = ArrayBuilderU16.new(n);
    let i: usize = 0;
    while (i < n) { * = b.push(f(i)); i += 1; }
    return b.build();
}
pub fn arrayRepeatU16(val: u16, n: usize): CpVec<u16> {
    let b = ArrayBuilderU16.new(n);
    b.fillRemaining(val);
    return b.build();
}
pub fn arrayConcatU16(a: []const u16, b: []const u16): CpVec<u16> {
    let out = ArrayBuilderU16.new(a.len + b.len);
    * = out.extendFromSlice(a);
    * = out.extendFromSlice(b);
    return out.build();
}

// ==================== U32 (u32) ArrayBuilder & ArrayIntoIter ====================
pub struct ArrayBuilderU32 {
    buf: CpVec<u32> = CpVec<u32>.new();
    cap: usize = 0;
    pub static fn new(cap_n: usize): ArrayBuilderU32 {
        return ArrayBuilderU32{ buf: CpVec<u32>.withCapacity(cap_n), cap: cap_n };
    }
    pub fn len(): usize { return _.buf.len; }
    pub fn capacity(): usize { return _.cap; }
    pub fn isEmpty(): bool { return _.buf.len == 0; }
    pub fn isFull(): bool { return _.buf.len >= _.cap; }
    pub fn push(*_, v: u32): bool {
        if (_.buf.len >= _.cap) { return false; }
        _.buf.push(v);
        return true;
    }
    pub fn extendFromSlice(*_, s: []const u32): usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < s.len && _.buf.len < _.cap) {
            _.buf.push(s[i]);
            added += 1;
            i += 1;
        }
        return added;
    }
    pub fn fillRemaining(*_, val: u32) {
        while (_.buf.len < _.cap) { _.buf.push(val); }
    }
    pub fn asSlice(): []const u32 { return _.buf.asSlice(); }
    pub fn build(): CpVec<u32> { return _.buf; }
}

pub struct ArrayIntoIterU32 {
    buf: CpVec<u32> = CpVec<u32>.new();
    front: usize = 0;
    back: usize = 0;
    pub static fn fromSlice(s: []const u32): ArrayIntoIterU32 {
        let v = CpVec<u32>.withCapacity(s.len);
        let i: usize = 0;
        while (i < s.len) { v.push(s[i]); i += 1; }
        return ArrayIntoIterU32{ buf: v, front: 0, back: s.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn next(*_): u32? {
        if (_.front >= _.back) { return null; }
        const v = _.buf.get(_.front);
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): u32? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.buf.get(_.back);
    }
    pub fn asSlice(): []const u32 { return _.buf.asSlice()[_.front .. _.back]; }
}

pub fn arrayFromFnU32(n: usize, f: fn(usize): u32): CpVec<u32> {
    let b = ArrayBuilderU32.new(n);
    let i: usize = 0;
    while (i < n) { * = b.push(f(i)); i += 1; }
    return b.build();
}
pub fn arrayRepeatU32(val: u32, n: usize): CpVec<u32> {
    let b = ArrayBuilderU32.new(n);
    b.fillRemaining(val);
    return b.build();
}
pub fn arrayConcatU32(a: []const u32, b: []const u32): CpVec<u32> {
    let out = ArrayBuilderU32.new(a.len + b.len);
    * = out.extendFromSlice(a);
    * = out.extendFromSlice(b);
    return out.build();
}

// ==================== U64 (u64) ArrayBuilder & ArrayIntoIter ====================
pub struct ArrayBuilderU64 {
    buf: CpVec<u64> = CpVec<u64>.new();
    cap: usize = 0;
    pub static fn new(cap_n: usize): ArrayBuilderU64 {
        return ArrayBuilderU64{ buf: CpVec<u64>.withCapacity(cap_n), cap: cap_n };
    }
    pub fn len(): usize { return _.buf.len; }
    pub fn capacity(): usize { return _.cap; }
    pub fn isEmpty(): bool { return _.buf.len == 0; }
    pub fn isFull(): bool { return _.buf.len >= _.cap; }
    pub fn push(*_, v: u64): bool {
        if (_.buf.len >= _.cap) { return false; }
        _.buf.push(v);
        return true;
    }
    pub fn extendFromSlice(*_, s: []const u64): usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < s.len && _.buf.len < _.cap) {
            _.buf.push(s[i]);
            added += 1;
            i += 1;
        }
        return added;
    }
    pub fn fillRemaining(*_, val: u64) {
        while (_.buf.len < _.cap) { _.buf.push(val); }
    }
    pub fn asSlice(): []const u64 { return _.buf.asSlice(); }
    pub fn build(): CpVec<u64> { return _.buf; }
}

pub struct ArrayIntoIterU64 {
    buf: CpVec<u64> = CpVec<u64>.new();
    front: usize = 0;
    back: usize = 0;
    pub static fn fromSlice(s: []const u64): ArrayIntoIterU64 {
        let v = CpVec<u64>.withCapacity(s.len);
        let i: usize = 0;
        while (i < s.len) { v.push(s[i]); i += 1; }
        return ArrayIntoIterU64{ buf: v, front: 0, back: s.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn next(*_): u64? {
        if (_.front >= _.back) { return null; }
        const v = _.buf.get(_.front);
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): u64? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.buf.get(_.back);
    }
    pub fn asSlice(): []const u64 { return _.buf.asSlice()[_.front .. _.back]; }
}

pub fn arrayFromFnU64(n: usize, f: fn(usize): u64): CpVec<u64> {
    let b = ArrayBuilderU64.new(n);
    let i: usize = 0;
    while (i < n) { * = b.push(f(i)); i += 1; }
    return b.build();
}
pub fn arrayRepeatU64(val: u64, n: usize): CpVec<u64> {
    let b = ArrayBuilderU64.new(n);
    b.fillRemaining(val);
    return b.build();
}
pub fn arrayConcatU64(a: []const u64, b: []const u64): CpVec<u64> {
    let out = ArrayBuilderU64.new(a.len + b.len);
    * = out.extendFromSlice(a);
    * = out.extendFromSlice(b);
    return out.build();
}

// ==================== Usize (usize) ArrayBuilder & ArrayIntoIter ====================
pub struct ArrayBuilderUsize {
    buf: CpVec<usize> = CpVec<usize>.new();
    cap: usize = 0;
    pub static fn new(cap_n: usize): ArrayBuilderUsize {
        return ArrayBuilderUsize{ buf: CpVec<usize>.withCapacity(cap_n), cap: cap_n };
    }
    pub fn len(): usize { return _.buf.len; }
    pub fn capacity(): usize { return _.cap; }
    pub fn isEmpty(): bool { return _.buf.len == 0; }
    pub fn isFull(): bool { return _.buf.len >= _.cap; }
    pub fn push(*_, v: usize): bool {
        if (_.buf.len >= _.cap) { return false; }
        _.buf.push(v);
        return true;
    }
    pub fn extendFromSlice(*_, s: []const usize): usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < s.len && _.buf.len < _.cap) {
            _.buf.push(s[i]);
            added += 1;
            i += 1;
        }
        return added;
    }
    pub fn fillRemaining(*_, val: usize) {
        while (_.buf.len < _.cap) { _.buf.push(val); }
    }
    pub fn asSlice(): []const usize { return _.buf.asSlice(); }
    pub fn build(): CpVec<usize> { return _.buf; }
}

pub struct ArrayIntoIterUsize {
    buf: CpVec<usize> = CpVec<usize>.new();
    front: usize = 0;
    back: usize = 0;
    pub static fn fromSlice(s: []const usize): ArrayIntoIterUsize {
        let v = CpVec<usize>.withCapacity(s.len);
        let i: usize = 0;
        while (i < s.len) { v.push(s[i]); i += 1; }
        return ArrayIntoIterUsize{ buf: v, front: 0, back: s.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn next(*_): usize? {
        if (_.front >= _.back) { return null; }
        const v = _.buf.get(_.front);
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): usize? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.buf.get(_.back);
    }
    pub fn asSlice(): []const usize { return _.buf.asSlice()[_.front .. _.back]; }
}

pub fn arrayFromFnUsize(n: usize, f: fn(usize): usize): CpVec<usize> {
    let b = ArrayBuilderUsize.new(n);
    let i: usize = 0;
    while (i < n) { * = b.push(f(i)); i += 1; }
    return b.build();
}
pub fn arrayRepeatUsize(val: usize, n: usize): CpVec<usize> {
    let b = ArrayBuilderUsize.new(n);
    b.fillRemaining(val);
    return b.build();
}
pub fn arrayConcatUsize(a: []const usize, b: []const usize): CpVec<usize> {
    let out = ArrayBuilderUsize.new(a.len + b.len);
    * = out.extendFromSlice(a);
    * = out.extendFromSlice(b);
    return out.build();
}

// ==================== I8 (i8) ArrayBuilder & ArrayIntoIter ====================
pub struct ArrayBuilderI8 {
    buf: CpVec<i8> = CpVec<i8>.new();
    cap: usize = 0;
    pub static fn new(cap_n: usize): ArrayBuilderI8 {
        return ArrayBuilderI8{ buf: CpVec<i8>.withCapacity(cap_n), cap: cap_n };
    }
    pub fn len(): usize { return _.buf.len; }
    pub fn capacity(): usize { return _.cap; }
    pub fn isEmpty(): bool { return _.buf.len == 0; }
    pub fn isFull(): bool { return _.buf.len >= _.cap; }
    pub fn push(*_, v: i8): bool {
        if (_.buf.len >= _.cap) { return false; }
        _.buf.push(v);
        return true;
    }
    pub fn extendFromSlice(*_, s: []const i8): usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < s.len && _.buf.len < _.cap) {
            _.buf.push(s[i]);
            added += 1;
            i += 1;
        }
        return added;
    }
    pub fn fillRemaining(*_, val: i8) {
        while (_.buf.len < _.cap) { _.buf.push(val); }
    }
    pub fn asSlice(): []const i8 { return _.buf.asSlice(); }
    pub fn build(): CpVec<i8> { return _.buf; }
}

pub struct ArrayIntoIterI8 {
    buf: CpVec<i8> = CpVec<i8>.new();
    front: usize = 0;
    back: usize = 0;
    pub static fn fromSlice(s: []const i8): ArrayIntoIterI8 {
        let v = CpVec<i8>.withCapacity(s.len);
        let i: usize = 0;
        while (i < s.len) { v.push(s[i]); i += 1; }
        return ArrayIntoIterI8{ buf: v, front: 0, back: s.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn next(*_): i8? {
        if (_.front >= _.back) { return null; }
        const v = _.buf.get(_.front);
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): i8? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.buf.get(_.back);
    }
    pub fn asSlice(): []const i8 { return _.buf.asSlice()[_.front .. _.back]; }
}

pub fn arrayFromFnI8(n: usize, f: fn(usize): i8): CpVec<i8> {
    let b = ArrayBuilderI8.new(n);
    let i: usize = 0;
    while (i < n) { * = b.push(f(i)); i += 1; }
    return b.build();
}
pub fn arrayRepeatI8(val: i8, n: usize): CpVec<i8> {
    let b = ArrayBuilderI8.new(n);
    b.fillRemaining(val);
    return b.build();
}
pub fn arrayConcatI8(a: []const i8, b: []const i8): CpVec<i8> {
    let out = ArrayBuilderI8.new(a.len + b.len);
    * = out.extendFromSlice(a);
    * = out.extendFromSlice(b);
    return out.build();
}

// ==================== I16 (i16) ArrayBuilder & ArrayIntoIter ====================
pub struct ArrayBuilderI16 {
    buf: CpVec<i16> = CpVec<i16>.new();
    cap: usize = 0;
    pub static fn new(cap_n: usize): ArrayBuilderI16 {
        return ArrayBuilderI16{ buf: CpVec<i16>.withCapacity(cap_n), cap: cap_n };
    }
    pub fn len(): usize { return _.buf.len; }
    pub fn capacity(): usize { return _.cap; }
    pub fn isEmpty(): bool { return _.buf.len == 0; }
    pub fn isFull(): bool { return _.buf.len >= _.cap; }
    pub fn push(*_, v: i16): bool {
        if (_.buf.len >= _.cap) { return false; }
        _.buf.push(v);
        return true;
    }
    pub fn extendFromSlice(*_, s: []const i16): usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < s.len && _.buf.len < _.cap) {
            _.buf.push(s[i]);
            added += 1;
            i += 1;
        }
        return added;
    }
    pub fn fillRemaining(*_, val: i16) {
        while (_.buf.len < _.cap) { _.buf.push(val); }
    }
    pub fn asSlice(): []const i16 { return _.buf.asSlice(); }
    pub fn build(): CpVec<i16> { return _.buf; }
}

pub struct ArrayIntoIterI16 {
    buf: CpVec<i16> = CpVec<i16>.new();
    front: usize = 0;
    back: usize = 0;
    pub static fn fromSlice(s: []const i16): ArrayIntoIterI16 {
        let v = CpVec<i16>.withCapacity(s.len);
        let i: usize = 0;
        while (i < s.len) { v.push(s[i]); i += 1; }
        return ArrayIntoIterI16{ buf: v, front: 0, back: s.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn next(*_): i16? {
        if (_.front >= _.back) { return null; }
        const v = _.buf.get(_.front);
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): i16? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.buf.get(_.back);
    }
    pub fn asSlice(): []const i16 { return _.buf.asSlice()[_.front .. _.back]; }
}

pub fn arrayFromFnI16(n: usize, f: fn(usize): i16): CpVec<i16> {
    let b = ArrayBuilderI16.new(n);
    let i: usize = 0;
    while (i < n) { * = b.push(f(i)); i += 1; }
    return b.build();
}
pub fn arrayRepeatI16(val: i16, n: usize): CpVec<i16> {
    let b = ArrayBuilderI16.new(n);
    b.fillRemaining(val);
    return b.build();
}
pub fn arrayConcatI16(a: []const i16, b: []const i16): CpVec<i16> {
    let out = ArrayBuilderI16.new(a.len + b.len);
    * = out.extendFromSlice(a);
    * = out.extendFromSlice(b);
    return out.build();
}

// ==================== I32 (i32) ArrayBuilder & ArrayIntoIter ====================
pub struct ArrayBuilderI32 {
    buf: CpVec<i32> = CpVec<i32>.new();
    cap: usize = 0;
    pub static fn new(cap_n: usize): ArrayBuilderI32 {
        return ArrayBuilderI32{ buf: CpVec<i32>.withCapacity(cap_n), cap: cap_n };
    }
    pub fn len(): usize { return _.buf.len; }
    pub fn capacity(): usize { return _.cap; }
    pub fn isEmpty(): bool { return _.buf.len == 0; }
    pub fn isFull(): bool { return _.buf.len >= _.cap; }
    pub fn push(*_, v: i32): bool {
        if (_.buf.len >= _.cap) { return false; }
        _.buf.push(v);
        return true;
    }
    pub fn extendFromSlice(*_, s: []const i32): usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < s.len && _.buf.len < _.cap) {
            _.buf.push(s[i]);
            added += 1;
            i += 1;
        }
        return added;
    }
    pub fn fillRemaining(*_, val: i32) {
        while (_.buf.len < _.cap) { _.buf.push(val); }
    }
    pub fn asSlice(): []const i32 { return _.buf.asSlice(); }
    pub fn build(): CpVec<i32> { return _.buf; }
}

pub struct ArrayIntoIterI32 {
    buf: CpVec<i32> = CpVec<i32>.new();
    front: usize = 0;
    back: usize = 0;
    pub static fn fromSlice(s: []const i32): ArrayIntoIterI32 {
        let v = CpVec<i32>.withCapacity(s.len);
        let i: usize = 0;
        while (i < s.len) { v.push(s[i]); i += 1; }
        return ArrayIntoIterI32{ buf: v, front: 0, back: s.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn next(*_): i32? {
        if (_.front >= _.back) { return null; }
        const v = _.buf.get(_.front);
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): i32? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.buf.get(_.back);
    }
    pub fn asSlice(): []const i32 { return _.buf.asSlice()[_.front .. _.back]; }
}

pub fn arrayFromFnI32(n: usize, f: fn(usize): i32): CpVec<i32> {
    let b = ArrayBuilderI32.new(n);
    let i: usize = 0;
    while (i < n) { * = b.push(f(i)); i += 1; }
    return b.build();
}
pub fn arrayRepeatI32(val: i32, n: usize): CpVec<i32> {
    let b = ArrayBuilderI32.new(n);
    b.fillRemaining(val);
    return b.build();
}
pub fn arrayConcatI32(a: []const i32, b: []const i32): CpVec<i32> {
    let out = ArrayBuilderI32.new(a.len + b.len);
    * = out.extendFromSlice(a);
    * = out.extendFromSlice(b);
    return out.build();
}

// ==================== I64 (i64) ArrayBuilder & ArrayIntoIter ====================
pub struct ArrayBuilderI64 {
    buf: CpVec<i64> = CpVec<i64>.new();
    cap: usize = 0;
    pub static fn new(cap_n: usize): ArrayBuilderI64 {
        return ArrayBuilderI64{ buf: CpVec<i64>.withCapacity(cap_n), cap: cap_n };
    }
    pub fn len(): usize { return _.buf.len; }
    pub fn capacity(): usize { return _.cap; }
    pub fn isEmpty(): bool { return _.buf.len == 0; }
    pub fn isFull(): bool { return _.buf.len >= _.cap; }
    pub fn push(*_, v: i64): bool {
        if (_.buf.len >= _.cap) { return false; }
        _.buf.push(v);
        return true;
    }
    pub fn extendFromSlice(*_, s: []const i64): usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < s.len && _.buf.len < _.cap) {
            _.buf.push(s[i]);
            added += 1;
            i += 1;
        }
        return added;
    }
    pub fn fillRemaining(*_, val: i64) {
        while (_.buf.len < _.cap) { _.buf.push(val); }
    }
    pub fn asSlice(): []const i64 { return _.buf.asSlice(); }
    pub fn build(): CpVec<i64> { return _.buf; }
}

pub struct ArrayIntoIterI64 {
    buf: CpVec<i64> = CpVec<i64>.new();
    front: usize = 0;
    back: usize = 0;
    pub static fn fromSlice(s: []const i64): ArrayIntoIterI64 {
        let v = CpVec<i64>.withCapacity(s.len);
        let i: usize = 0;
        while (i < s.len) { v.push(s[i]); i += 1; }
        return ArrayIntoIterI64{ buf: v, front: 0, back: s.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn next(*_): i64? {
        if (_.front >= _.back) { return null; }
        const v = _.buf.get(_.front);
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): i64? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.buf.get(_.back);
    }
    pub fn asSlice(): []const i64 { return _.buf.asSlice()[_.front .. _.back]; }
}

pub fn arrayFromFnI64(n: usize, f: fn(usize): i64): CpVec<i64> {
    let b = ArrayBuilderI64.new(n);
    let i: usize = 0;
    while (i < n) { * = b.push(f(i)); i += 1; }
    return b.build();
}
pub fn arrayRepeatI64(val: i64, n: usize): CpVec<i64> {
    let b = ArrayBuilderI64.new(n);
    b.fillRemaining(val);
    return b.build();
}
pub fn arrayConcatI64(a: []const i64, b: []const i64): CpVec<i64> {
    let out = ArrayBuilderI64.new(a.len + b.len);
    * = out.extendFromSlice(a);
    * = out.extendFromSlice(b);
    return out.build();
}

// ==================== Isize (isize) ArrayBuilder & ArrayIntoIter ====================
pub struct ArrayBuilderIsize {
    buf: CpVec<isize> = CpVec<isize>.new();
    cap: usize = 0;
    pub static fn new(cap_n: usize): ArrayBuilderIsize {
        return ArrayBuilderIsize{ buf: CpVec<isize>.withCapacity(cap_n), cap: cap_n };
    }
    pub fn len(): usize { return _.buf.len; }
    pub fn capacity(): usize { return _.cap; }
    pub fn isEmpty(): bool { return _.buf.len == 0; }
    pub fn isFull(): bool { return _.buf.len >= _.cap; }
    pub fn push(*_, v: isize): bool {
        if (_.buf.len >= _.cap) { return false; }
        _.buf.push(v);
        return true;
    }
    pub fn extendFromSlice(*_, s: []const isize): usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < s.len && _.buf.len < _.cap) {
            _.buf.push(s[i]);
            added += 1;
            i += 1;
        }
        return added;
    }
    pub fn fillRemaining(*_, val: isize) {
        while (_.buf.len < _.cap) { _.buf.push(val); }
    }
    pub fn asSlice(): []const isize { return _.buf.asSlice(); }
    pub fn build(): CpVec<isize> { return _.buf; }
}

pub struct ArrayIntoIterIsize {
    buf: CpVec<isize> = CpVec<isize>.new();
    front: usize = 0;
    back: usize = 0;
    pub static fn fromSlice(s: []const isize): ArrayIntoIterIsize {
        let v = CpVec<isize>.withCapacity(s.len);
        let i: usize = 0;
        while (i < s.len) { v.push(s[i]); i += 1; }
        return ArrayIntoIterIsize{ buf: v, front: 0, back: s.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn next(*_): isize? {
        if (_.front >= _.back) { return null; }
        const v = _.buf.get(_.front);
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): isize? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.buf.get(_.back);
    }
    pub fn asSlice(): []const isize { return _.buf.asSlice()[_.front .. _.back]; }
}

pub fn arrayFromFnIsize(n: usize, f: fn(usize): isize): CpVec<isize> {
    let b = ArrayBuilderIsize.new(n);
    let i: usize = 0;
    while (i < n) { * = b.push(f(i)); i += 1; }
    return b.build();
}
pub fn arrayRepeatIsize(val: isize, n: usize): CpVec<isize> {
    let b = ArrayBuilderIsize.new(n);
    b.fillRemaining(val);
    return b.build();
}
pub fn arrayConcatIsize(a: []const isize, b: []const isize): CpVec<isize> {
    let out = ArrayBuilderIsize.new(a.len + b.len);
    * = out.extendFromSlice(a);
    * = out.extendFromSlice(b);
    return out.build();
}

