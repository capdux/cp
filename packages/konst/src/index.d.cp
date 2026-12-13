// Type definitions for CP

export class ArrayBuilderU8 {
    buf: []u8,
    cap: usize,
    fn new(cap_n: usize): ArrayBuilderU8;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn push(_: auto, v: u8): bool;
    fn extendFromSlice(_: auto, s: &[]u8): usize;
    fn fillRemaining(_: auto, val: u8);
    fn asSlice(): &[]u8;
    fn build(): []u8;
}

export class ArrayIntoIterU8 {
    buf: []u8,
    front: usize,
    back: usize,
    fn fromSlice(s: &[]u8): ArrayIntoIterU8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): u8?;
    fn nextBack(_: auto): u8?;
    fn asSlice(): &[]u8;
}

export fn arrayFromFnU8(n: usize, f: (usize) => u8): []u8;
export fn arrayRepeatU8(val: u8, n: usize): []u8;
export fn arrayConcatU8(a: &[]u8, b: &[]u8): []u8;
export class ArrayBuilderU16 {
    buf: []u16,
    cap: usize,
    fn new(cap_n: usize): ArrayBuilderU16;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn push(_: auto, v: u16): bool;
    fn extendFromSlice(_: auto, s: &[]u16): usize;
    fn fillRemaining(_: auto, val: u16);
    fn asSlice(): &[]u16;
    fn build(): []u16;
}

export class ArrayIntoIterU16 {
    buf: []u16,
    front: usize,
    back: usize,
    fn fromSlice(s: &[]u16): ArrayIntoIterU16;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): u16?;
    fn nextBack(_: auto): u16?;
    fn asSlice(): &[]u16;
}

export fn arrayFromFnU16(n: usize, f: (usize) => u16): []u16;
export fn arrayRepeatU16(val: u16, n: usize): []u16;
export fn arrayConcatU16(a: &[]u16, b: &[]u16): []u16;
export class ArrayBuilderU32 {
    buf: []u32,
    cap: usize,
    fn new(cap_n: usize): ArrayBuilderU32;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn push(_: auto, v: u32): bool;
    fn extendFromSlice(_: auto, s: &[]u32): usize;
    fn fillRemaining(_: auto, val: u32);
    fn asSlice(): &[]u32;
    fn build(): []u32;
}

export class ArrayIntoIterU32 {
    buf: []u32,
    front: usize,
    back: usize,
    fn fromSlice(s: &[]u32): ArrayIntoIterU32;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): u32?;
    fn nextBack(_: auto): u32?;
    fn asSlice(): &[]u32;
}

export fn arrayFromFnU32(n: usize, f: (usize) => u32): []u32;
export fn arrayRepeatU32(val: u32, n: usize): []u32;
export fn arrayConcatU32(a: &[]u32, b: &[]u32): []u32;
export class ArrayBuilderU64 {
    buf: []u64,
    cap: usize,
    fn new(cap_n: usize): ArrayBuilderU64;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn push(_: auto, v: u64): bool;
    fn extendFromSlice(_: auto, s: &[]u64): usize;
    fn fillRemaining(_: auto, val: u64);
    fn asSlice(): &[]u64;
    fn build(): []u64;
}

export class ArrayIntoIterU64 {
    buf: []u64,
    front: usize,
    back: usize,
    fn fromSlice(s: &[]u64): ArrayIntoIterU64;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): u64?;
    fn nextBack(_: auto): u64?;
    fn asSlice(): &[]u64;
}

export fn arrayFromFnU64(n: usize, f: (usize) => u64): []u64;
export fn arrayRepeatU64(val: u64, n: usize): []u64;
export fn arrayConcatU64(a: &[]u64, b: &[]u64): []u64;
export class ArrayBuilderUsize {
    buf: []usize,
    cap: usize,
    fn new(cap_n: usize): ArrayBuilderUsize;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn push(_: auto, v: usize): bool;
    fn extendFromSlice(_: auto, s: &[]usize): usize;
    fn fillRemaining(_: auto, val: usize);
    fn asSlice(): &[]usize;
    fn build(): []usize;
}

export class ArrayIntoIterUsize {
    buf: []usize,
    front: usize,
    back: usize,
    fn fromSlice(s: &[]usize): ArrayIntoIterUsize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): usize?;
    fn nextBack(_: auto): usize?;
    fn asSlice(): &[]usize;
}

export fn arrayFromFnUsize(n: usize, f: (usize) => usize): []usize;
export fn arrayRepeatUsize(val: usize, n: usize): []usize;
export fn arrayConcatUsize(a: &[]usize, b: &[]usize): []usize;
export class ArrayBuilderI8 {
    buf: []i8,
    cap: usize,
    fn new(cap_n: usize): ArrayBuilderI8;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn push(_: auto, v: i8): bool;
    fn extendFromSlice(_: auto, s: &[]i8): usize;
    fn fillRemaining(_: auto, val: i8);
    fn asSlice(): &[]i8;
    fn build(): []i8;
}

export class ArrayIntoIterI8 {
    buf: []i8,
    front: usize,
    back: usize,
    fn fromSlice(s: &[]i8): ArrayIntoIterI8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): i8?;
    fn nextBack(_: auto): i8?;
    fn asSlice(): &[]i8;
}

export fn arrayFromFnI8(n: usize, f: (usize) => i8): []i8;
export fn arrayRepeatI8(val: i8, n: usize): []i8;
export fn arrayConcatI8(a: &[]i8, b: &[]i8): []i8;
export class ArrayBuilderI16 {
    buf: []i16,
    cap: usize,
    fn new(cap_n: usize): ArrayBuilderI16;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn push(_: auto, v: i16): bool;
    fn extendFromSlice(_: auto, s: &[]i16): usize;
    fn fillRemaining(_: auto, val: i16);
    fn asSlice(): &[]i16;
    fn build(): []i16;
}

export class ArrayIntoIterI16 {
    buf: []i16,
    front: usize,
    back: usize,
    fn fromSlice(s: &[]i16): ArrayIntoIterI16;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): i16?;
    fn nextBack(_: auto): i16?;
    fn asSlice(): &[]i16;
}

export fn arrayFromFnI16(n: usize, f: (usize) => i16): []i16;
export fn arrayRepeatI16(val: i16, n: usize): []i16;
export fn arrayConcatI16(a: &[]i16, b: &[]i16): []i16;
export class ArrayBuilderI32 {
    buf: []i32,
    cap: usize,
    fn new(cap_n: usize): ArrayBuilderI32;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn push(_: auto, v: i32): bool;
    fn extendFromSlice(_: auto, s: &[]i32): usize;
    fn fillRemaining(_: auto, val: i32);
    fn asSlice(): &[]i32;
    fn build(): []i32;
}

export class ArrayIntoIterI32 {
    buf: []i32,
    front: usize,
    back: usize,
    fn fromSlice(s: &[]i32): ArrayIntoIterI32;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): i32?;
    fn nextBack(_: auto): i32?;
    fn asSlice(): &[]i32;
}

export fn arrayFromFnI32(n: usize, f: (usize) => i32): []i32;
export fn arrayRepeatI32(val: i32, n: usize): []i32;
export fn arrayConcatI32(a: &[]i32, b: &[]i32): []i32;
export class ArrayBuilderI64 {
    buf: []i64,
    cap: usize,
    fn new(cap_n: usize): ArrayBuilderI64;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn push(_: auto, v: i64): bool;
    fn extendFromSlice(_: auto, s: &[]i64): usize;
    fn fillRemaining(_: auto, val: i64);
    fn asSlice(): &[]i64;
    fn build(): []i64;
}

export class ArrayIntoIterI64 {
    buf: []i64,
    front: usize,
    back: usize,
    fn fromSlice(s: &[]i64): ArrayIntoIterI64;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): i64?;
    fn nextBack(_: auto): i64?;
    fn asSlice(): &[]i64;
}

export fn arrayFromFnI64(n: usize, f: (usize) => i64): []i64;
export fn arrayRepeatI64(val: i64, n: usize): []i64;
export fn arrayConcatI64(a: &[]i64, b: &[]i64): []i64;
export class ArrayBuilderIsize {
    buf: []isize,
    cap: usize,
    fn new(cap_n: usize): ArrayBuilderIsize;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn push(_: auto, v: isize): bool;
    fn extendFromSlice(_: auto, s: &[]isize): usize;
    fn fillRemaining(_: auto, val: isize);
    fn asSlice(): &[]isize;
    fn build(): []isize;
}

export class ArrayIntoIterIsize {
    buf: []isize,
    front: usize,
    back: usize,
    fn fromSlice(s: &[]isize): ArrayIntoIterIsize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): isize?;
    fn nextBack(_: auto): isize?;
    fn asSlice(): &[]isize;
}

export fn arrayFromFnIsize(n: usize, f: (usize) => isize): []isize;
export fn arrayRepeatIsize(val: isize, n: usize): []isize;
export fn arrayConcatIsize(a: &[]isize, b: &[]isize): []isize;
export fn arr2EqU8(a: [2]u8, b: [2]u8): bool;
export fn arr2CmpU8(a: [2]u8, b: [2]u8): Ordering;
export fn arr2FillU8(val: u8): [2]u8;
export fn arr2FromFnU8(f: (usize) => u8): [2]u8;
export fn arr2MapU8(a: [2]u8, f: (u8) => u8): [2]u8;
export fn arr2ReverseU8(a: [2]u8): [2]u8;
export fn arr2SumU8(a: [2]u8): i64;
export fn arr2MinU8(a: [2]u8): u8;
export fn arr2MaxU8(a: [2]u8): u8;
export fn arr4EqU8(a: [4]u8, b: [4]u8): bool;
export fn arr4CmpU8(a: [4]u8, b: [4]u8): Ordering;
export fn arr4FillU8(val: u8): [4]u8;
export fn arr4FromFnU8(f: (usize) => u8): [4]u8;
export fn arr4MapU8(a: [4]u8, f: (u8) => u8): [4]u8;
export fn arr4ReverseU8(a: [4]u8): [4]u8;
export fn arr4SumU8(a: [4]u8): i64;
export fn arr4MinU8(a: [4]u8): u8;
export fn arr4MaxU8(a: [4]u8): u8;
export fn arr8EqU8(a: [8]u8, b: [8]u8): bool;
export fn arr8CmpU8(a: [8]u8, b: [8]u8): Ordering;
export fn arr8FillU8(val: u8): [8]u8;
export fn arr8FromFnU8(f: (usize) => u8): [8]u8;
export fn arr8MapU8(a: [8]u8, f: (u8) => u8): [8]u8;
export fn arr8ReverseU8(a: [8]u8): [8]u8;
export fn arr8SumU8(a: [8]u8): i64;
export fn arr8MinU8(a: [8]u8): u8;
export fn arr8MaxU8(a: [8]u8): u8;
export fn arr16EqU8(a: [16]u8, b: [16]u8): bool;
export fn arr16CmpU8(a: [16]u8, b: [16]u8): Ordering;
export fn arr16FillU8(val: u8): [16]u8;
export fn arr16FromFnU8(f: (usize) => u8): [16]u8;
export fn arr16MapU8(a: [16]u8, f: (u8) => u8): [16]u8;
export fn arr16ReverseU8(a: [16]u8): [16]u8;
export fn arr16SumU8(a: [16]u8): i64;
export fn arr16MinU8(a: [16]u8): u8;
export fn arr16MaxU8(a: [16]u8): u8;
export fn arr2EqU16(a: [2]u16, b: [2]u16): bool;
export fn arr2CmpU16(a: [2]u16, b: [2]u16): Ordering;
export fn arr2FillU16(val: u16): [2]u16;
export fn arr2FromFnU16(f: (usize) => u16): [2]u16;
export fn arr2MapU16(a: [2]u16, f: (u16) => u16): [2]u16;
export fn arr2ReverseU16(a: [2]u16): [2]u16;
export fn arr2SumU16(a: [2]u16): i64;
export fn arr2MinU16(a: [2]u16): u16;
export fn arr2MaxU16(a: [2]u16): u16;
export fn arr4EqU16(a: [4]u16, b: [4]u16): bool;
export fn arr4CmpU16(a: [4]u16, b: [4]u16): Ordering;
export fn arr4FillU16(val: u16): [4]u16;
export fn arr4FromFnU16(f: (usize) => u16): [4]u16;
export fn arr4MapU16(a: [4]u16, f: (u16) => u16): [4]u16;
export fn arr4ReverseU16(a: [4]u16): [4]u16;
export fn arr4SumU16(a: [4]u16): i64;
export fn arr4MinU16(a: [4]u16): u16;
export fn arr4MaxU16(a: [4]u16): u16;
export fn arr8EqU16(a: [8]u16, b: [8]u16): bool;
export fn arr8CmpU16(a: [8]u16, b: [8]u16): Ordering;
export fn arr8FillU16(val: u16): [8]u16;
export fn arr8FromFnU16(f: (usize) => u16): [8]u16;
export fn arr8MapU16(a: [8]u16, f: (u16) => u16): [8]u16;
export fn arr8ReverseU16(a: [8]u16): [8]u16;
export fn arr8SumU16(a: [8]u16): i64;
export fn arr8MinU16(a: [8]u16): u16;
export fn arr8MaxU16(a: [8]u16): u16;
export fn arr16EqU16(a: [16]u16, b: [16]u16): bool;
export fn arr16CmpU16(a: [16]u16, b: [16]u16): Ordering;
export fn arr16FillU16(val: u16): [16]u16;
export fn arr16FromFnU16(f: (usize) => u16): [16]u16;
export fn arr16MapU16(a: [16]u16, f: (u16) => u16): [16]u16;
export fn arr16ReverseU16(a: [16]u16): [16]u16;
export fn arr16SumU16(a: [16]u16): i64;
export fn arr16MinU16(a: [16]u16): u16;
export fn arr16MaxU16(a: [16]u16): u16;
export fn arr2EqU32(a: [2]u32, b: [2]u32): bool;
export fn arr2CmpU32(a: [2]u32, b: [2]u32): Ordering;
export fn arr2FillU32(val: u32): [2]u32;
export fn arr2FromFnU32(f: (usize) => u32): [2]u32;
export fn arr2MapU32(a: [2]u32, f: (u32) => u32): [2]u32;
export fn arr2ReverseU32(a: [2]u32): [2]u32;
export fn arr2SumU32(a: [2]u32): i64;
export fn arr2MinU32(a: [2]u32): u32;
export fn arr2MaxU32(a: [2]u32): u32;
export fn arr4EqU32(a: [4]u32, b: [4]u32): bool;
export fn arr4CmpU32(a: [4]u32, b: [4]u32): Ordering;
export fn arr4FillU32(val: u32): [4]u32;
export fn arr4FromFnU32(f: (usize) => u32): [4]u32;
export fn arr4MapU32(a: [4]u32, f: (u32) => u32): [4]u32;
export fn arr4ReverseU32(a: [4]u32): [4]u32;
export fn arr4SumU32(a: [4]u32): i64;
export fn arr4MinU32(a: [4]u32): u32;
export fn arr4MaxU32(a: [4]u32): u32;
export fn arr8EqU32(a: [8]u32, b: [8]u32): bool;
export fn arr8CmpU32(a: [8]u32, b: [8]u32): Ordering;
export fn arr8FillU32(val: u32): [8]u32;
export fn arr8FromFnU32(f: (usize) => u32): [8]u32;
export fn arr8MapU32(a: [8]u32, f: (u32) => u32): [8]u32;
export fn arr8ReverseU32(a: [8]u32): [8]u32;
export fn arr8SumU32(a: [8]u32): i64;
export fn arr8MinU32(a: [8]u32): u32;
export fn arr8MaxU32(a: [8]u32): u32;
export fn arr16EqU32(a: [16]u32, b: [16]u32): bool;
export fn arr16CmpU32(a: [16]u32, b: [16]u32): Ordering;
export fn arr16FillU32(val: u32): [16]u32;
export fn arr16FromFnU32(f: (usize) => u32): [16]u32;
export fn arr16MapU32(a: [16]u32, f: (u32) => u32): [16]u32;
export fn arr16ReverseU32(a: [16]u32): [16]u32;
export fn arr16SumU32(a: [16]u32): i64;
export fn arr16MinU32(a: [16]u32): u32;
export fn arr16MaxU32(a: [16]u32): u32;
export fn arr2EqU64(a: [2]u64, b: [2]u64): bool;
export fn arr2CmpU64(a: [2]u64, b: [2]u64): Ordering;
export fn arr2FillU64(val: u64): [2]u64;
export fn arr2FromFnU64(f: (usize) => u64): [2]u64;
export fn arr2MapU64(a: [2]u64, f: (u64) => u64): [2]u64;
export fn arr2ReverseU64(a: [2]u64): [2]u64;
export fn arr2SumU64(a: [2]u64): i64;
export fn arr2MinU64(a: [2]u64): u64;
export fn arr2MaxU64(a: [2]u64): u64;
export fn arr4EqU64(a: [4]u64, b: [4]u64): bool;
export fn arr4CmpU64(a: [4]u64, b: [4]u64): Ordering;
export fn arr4FillU64(val: u64): [4]u64;
export fn arr4FromFnU64(f: (usize) => u64): [4]u64;
export fn arr4MapU64(a: [4]u64, f: (u64) => u64): [4]u64;
export fn arr4ReverseU64(a: [4]u64): [4]u64;
export fn arr4SumU64(a: [4]u64): i64;
export fn arr4MinU64(a: [4]u64): u64;
export fn arr4MaxU64(a: [4]u64): u64;
export fn arr8EqU64(a: [8]u64, b: [8]u64): bool;
export fn arr8CmpU64(a: [8]u64, b: [8]u64): Ordering;
export fn arr8FillU64(val: u64): [8]u64;
export fn arr8FromFnU64(f: (usize) => u64): [8]u64;
export fn arr8MapU64(a: [8]u64, f: (u64) => u64): [8]u64;
export fn arr8ReverseU64(a: [8]u64): [8]u64;
export fn arr8SumU64(a: [8]u64): i64;
export fn arr8MinU64(a: [8]u64): u64;
export fn arr8MaxU64(a: [8]u64): u64;
export fn arr16EqU64(a: [16]u64, b: [16]u64): bool;
export fn arr16CmpU64(a: [16]u64, b: [16]u64): Ordering;
export fn arr16FillU64(val: u64): [16]u64;
export fn arr16FromFnU64(f: (usize) => u64): [16]u64;
export fn arr16MapU64(a: [16]u64, f: (u64) => u64): [16]u64;
export fn arr16ReverseU64(a: [16]u64): [16]u64;
export fn arr16SumU64(a: [16]u64): i64;
export fn arr16MinU64(a: [16]u64): u64;
export fn arr16MaxU64(a: [16]u64): u64;
export fn arr2EqUsize(a: [2]usize, b: [2]usize): bool;
export fn arr2CmpUsize(a: [2]usize, b: [2]usize): Ordering;
export fn arr2FillUsize(val: usize): [2]usize;
export fn arr2FromFnUsize(f: (usize) => usize): [2]usize;
export fn arr2MapUsize(a: [2]usize, f: (usize) => usize): [2]usize;
export fn arr2ReverseUsize(a: [2]usize): [2]usize;
export fn arr2SumUsize(a: [2]usize): i64;
export fn arr2MinUsize(a: [2]usize): usize;
export fn arr2MaxUsize(a: [2]usize): usize;
export fn arr4EqUsize(a: [4]usize, b: [4]usize): bool;
export fn arr4CmpUsize(a: [4]usize, b: [4]usize): Ordering;
export fn arr4FillUsize(val: usize): [4]usize;
export fn arr4FromFnUsize(f: (usize) => usize): [4]usize;
export fn arr4MapUsize(a: [4]usize, f: (usize) => usize): [4]usize;
export fn arr4ReverseUsize(a: [4]usize): [4]usize;
export fn arr4SumUsize(a: [4]usize): i64;
export fn arr4MinUsize(a: [4]usize): usize;
export fn arr4MaxUsize(a: [4]usize): usize;
export fn arr8EqUsize(a: [8]usize, b: [8]usize): bool;
export fn arr8CmpUsize(a: [8]usize, b: [8]usize): Ordering;
export fn arr8FillUsize(val: usize): [8]usize;
export fn arr8FromFnUsize(f: (usize) => usize): [8]usize;
export fn arr8MapUsize(a: [8]usize, f: (usize) => usize): [8]usize;
export fn arr8ReverseUsize(a: [8]usize): [8]usize;
export fn arr8SumUsize(a: [8]usize): i64;
export fn arr8MinUsize(a: [8]usize): usize;
export fn arr8MaxUsize(a: [8]usize): usize;
export fn arr16EqUsize(a: [16]usize, b: [16]usize): bool;
export fn arr16CmpUsize(a: [16]usize, b: [16]usize): Ordering;
export fn arr16FillUsize(val: usize): [16]usize;
export fn arr16FromFnUsize(f: (usize) => usize): [16]usize;
export fn arr16MapUsize(a: [16]usize, f: (usize) => usize): [16]usize;
export fn arr16ReverseUsize(a: [16]usize): [16]usize;
export fn arr16SumUsize(a: [16]usize): i64;
export fn arr16MinUsize(a: [16]usize): usize;
export fn arr16MaxUsize(a: [16]usize): usize;
export fn arr2EqI32(a: [2]i32, b: [2]i32): bool;
export fn arr2CmpI32(a: [2]i32, b: [2]i32): Ordering;
export fn arr2FillI32(val: i32): [2]i32;
export fn arr2FromFnI32(f: (usize) => i32): [2]i32;
export fn arr2MapI32(a: [2]i32, f: (i32) => i32): [2]i32;
export fn arr2ReverseI32(a: [2]i32): [2]i32;
export fn arr2SumI32(a: [2]i32): i64;
export fn arr2MinI32(a: [2]i32): i32;
export fn arr2MaxI32(a: [2]i32): i32;
export fn arr4EqI32(a: [4]i32, b: [4]i32): bool;
export fn arr4CmpI32(a: [4]i32, b: [4]i32): Ordering;
export fn arr4FillI32(val: i32): [4]i32;
export fn arr4FromFnI32(f: (usize) => i32): [4]i32;
export fn arr4MapI32(a: [4]i32, f: (i32) => i32): [4]i32;
export fn arr4ReverseI32(a: [4]i32): [4]i32;
export fn arr4SumI32(a: [4]i32): i64;
export fn arr4MinI32(a: [4]i32): i32;
export fn arr4MaxI32(a: [4]i32): i32;
export fn arr8EqI32(a: [8]i32, b: [8]i32): bool;
export fn arr8CmpI32(a: [8]i32, b: [8]i32): Ordering;
export fn arr8FillI32(val: i32): [8]i32;
export fn arr8FromFnI32(f: (usize) => i32): [8]i32;
export fn arr8MapI32(a: [8]i32, f: (i32) => i32): [8]i32;
export fn arr8ReverseI32(a: [8]i32): [8]i32;
export fn arr8SumI32(a: [8]i32): i64;
export fn arr8MinI32(a: [8]i32): i32;
export fn arr8MaxI32(a: [8]i32): i32;
export fn arr16EqI32(a: [16]i32, b: [16]i32): bool;
export fn arr16CmpI32(a: [16]i32, b: [16]i32): Ordering;
export fn arr16FillI32(val: i32): [16]i32;
export fn arr16FromFnI32(f: (usize) => i32): [16]i32;
export fn arr16MapI32(a: [16]i32, f: (i32) => i32): [16]i32;
export fn arr16ReverseI32(a: [16]i32): [16]i32;
export fn arr16SumI32(a: [16]i32): i64;
export fn arr16MinI32(a: [16]i32): i32;
export fn arr16MaxI32(a: [16]i32): i32;
export fn arr2EqI64(a: [2]i64, b: [2]i64): bool;
export fn arr2CmpI64(a: [2]i64, b: [2]i64): Ordering;
export fn arr2FillI64(val: i64): [2]i64;
export fn arr2FromFnI64(f: (usize) => i64): [2]i64;
export fn arr2MapI64(a: [2]i64, f: (i64) => i64): [2]i64;
export fn arr2ReverseI64(a: [2]i64): [2]i64;
export fn arr2SumI64(a: [2]i64): i64;
export fn arr2MinI64(a: [2]i64): i64;
export fn arr2MaxI64(a: [2]i64): i64;
export fn arr4EqI64(a: [4]i64, b: [4]i64): bool;
export fn arr4CmpI64(a: [4]i64, b: [4]i64): Ordering;
export fn arr4FillI64(val: i64): [4]i64;
export fn arr4FromFnI64(f: (usize) => i64): [4]i64;
export fn arr4MapI64(a: [4]i64, f: (i64) => i64): [4]i64;
export fn arr4ReverseI64(a: [4]i64): [4]i64;
export fn arr4SumI64(a: [4]i64): i64;
export fn arr4MinI64(a: [4]i64): i64;
export fn arr4MaxI64(a: [4]i64): i64;
export fn arr8EqI64(a: [8]i64, b: [8]i64): bool;
export fn arr8CmpI64(a: [8]i64, b: [8]i64): Ordering;
export fn arr8FillI64(val: i64): [8]i64;
export fn arr8FromFnI64(f: (usize) => i64): [8]i64;
export fn arr8MapI64(a: [8]i64, f: (i64) => i64): [8]i64;
export fn arr8ReverseI64(a: [8]i64): [8]i64;
export fn arr8SumI64(a: [8]i64): i64;
export fn arr8MinI64(a: [8]i64): i64;
export fn arr8MaxI64(a: [8]i64): i64;
export fn arr16EqI64(a: [16]i64, b: [16]i64): bool;
export fn arr16CmpI64(a: [16]i64, b: [16]i64): Ordering;
export fn arr16FillI64(val: i64): [16]i64;
export fn arr16FromFnI64(f: (usize) => i64): [16]i64;
export fn arr16MapI64(a: [16]i64, f: (i64) => i64): [16]i64;
export fn arr16ReverseI64(a: [16]i64): [16]i64;
export fn arr16SumI64(a: [16]i64): i64;
export fn arr16MinI64(a: [16]i64): i64;
export fn arr16MaxI64(a: [16]i64): i64;
export class EncodedChar {
    buf: [4]u8,
    len: usize,
    fn asBytes(): &[]u8;
    fn asStr(): &[]u8;
    fn byteLen(): usize;
}

export fn isValidScalar(cp: u32): bool;
export fn fromU32(cp: u32): u32?;
export fn lenUtf8(cp: u32): usize;
export fn encodeUtf8(cp: u32): EncodedChar;
export class DecodedChar {
    cp: u32,
    byte_len: usize,
}

export fn decodeUtf8First(s: &[]u8): DecodedChar?;
export fn decodeUtf8Last(s: &[]u8): DecodedChar?;
export fn isCharBoundary(s: &[]u8, idx: usize): bool;
export fn isAscii(cp: u32): bool;
export fn isAsciiAlphabetic(cp: u32): bool;
export fn isAsciiUppercase(cp: u32): bool;
export fn isAsciiLowercase(cp: u32): bool;
export fn isAsciiDigit(cp: u32): bool;
export fn isAsciiHexDigit(cp: u32): bool;
export fn isAsciiAlphanumeric(cp: u32): bool;
export fn isAsciiWhitespace(cp: u32): bool;
export fn isAsciiControl(cp: u32): bool;
export fn toAsciiLowercase(cp: u32): u32;
export fn toAsciiUppercase(cp: u32): u32;
export fn toDigit(cp: u32, radix: u32): u32?;
export fn fromDigit(num: u32, radix: u32): u32?;
export class RevSliceIterU8 {
    data: &[]u8,
    rem: usize,
    fn new(slice: &[]u8): RevSliceIterU8;
    fn next(_: auto): u8?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class PeekableIterU8 {
    data: &[]u8,
    pos: usize,
    fn new(slice: &[]u8): PeekableIterU8;
    fn peek(): u8?;
    fn next(_: auto): u8?;
    fn nextIfEq(_: auto, expected: u8): u8?;
    fn remaining(): usize;
}

export class CycleIterU8 {
    data: &[]u8,
    pos: usize,
    fn new(slice: &[]u8): CycleIterU8;
    fn next(_: auto): u8?;
}

export class IntersperseIterU8 {
    data: &[]u8,
    sep: u8,
    pos: usize,
    emit_sep: bool,
    fn new(slice: &[]u8, sep: u8): IntersperseIterU8;
    fn next(_: auto): u8?;
}

export class SuccessorsIterU8 {
    cur: u8?,
    step_fn: (u8) => u8?,
    fn new(first: u8?, f: (u8) => u8?): SuccessorsIterU8;
    fn next(_: auto): u8?;
}

export class EmptyIterU8 {
    fn new(): EmptyIterU8;
    fn next(_: auto): u8?;
    fn len(): usize;
}

export class RevSliceIterU16 {
    data: &[]u16,
    rem: usize,
    fn new(slice: &[]u16): RevSliceIterU16;
    fn next(_: auto): u16?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class PeekableIterU16 {
    data: &[]u16,
    pos: usize,
    fn new(slice: &[]u16): PeekableIterU16;
    fn peek(): u16?;
    fn next(_: auto): u16?;
    fn nextIfEq(_: auto, expected: u16): u16?;
    fn remaining(): usize;
}

export class CycleIterU16 {
    data: &[]u16,
    pos: usize,
    fn new(slice: &[]u16): CycleIterU16;
    fn next(_: auto): u16?;
}

export class IntersperseIterU16 {
    data: &[]u16,
    sep: u16,
    pos: usize,
    emit_sep: bool,
    fn new(slice: &[]u16, sep: u16): IntersperseIterU16;
    fn next(_: auto): u16?;
}

export class SuccessorsIterU16 {
    cur: u16?,
    step_fn: (u16) => u16?,
    fn new(first: u16?, f: (u16) => u16?): SuccessorsIterU16;
    fn next(_: auto): u16?;
}

export class EmptyIterU16 {
    fn new(): EmptyIterU16;
    fn next(_: auto): u16?;
    fn len(): usize;
}

export class RevSliceIterU32 {
    data: &[]u32,
    rem: usize,
    fn new(slice: &[]u32): RevSliceIterU32;
    fn next(_: auto): u32?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class PeekableIterU32 {
    data: &[]u32,
    pos: usize,
    fn new(slice: &[]u32): PeekableIterU32;
    fn peek(): u32?;
    fn next(_: auto): u32?;
    fn nextIfEq(_: auto, expected: u32): u32?;
    fn remaining(): usize;
}

export class CycleIterU32 {
    data: &[]u32,
    pos: usize,
    fn new(slice: &[]u32): CycleIterU32;
    fn next(_: auto): u32?;
}

export class IntersperseIterU32 {
    data: &[]u32,
    sep: u32,
    pos: usize,
    emit_sep: bool,
    fn new(slice: &[]u32, sep: u32): IntersperseIterU32;
    fn next(_: auto): u32?;
}

export class SuccessorsIterU32 {
    cur: u32?,
    step_fn: (u32) => u32?,
    fn new(first: u32?, f: (u32) => u32?): SuccessorsIterU32;
    fn next(_: auto): u32?;
}

export class EmptyIterU32 {
    fn new(): EmptyIterU32;
    fn next(_: auto): u32?;
    fn len(): usize;
}

export class RevSliceIterU64 {
    data: &[]u64,
    rem: usize,
    fn new(slice: &[]u64): RevSliceIterU64;
    fn next(_: auto): u64?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class PeekableIterU64 {
    data: &[]u64,
    pos: usize,
    fn new(slice: &[]u64): PeekableIterU64;
    fn peek(): u64?;
    fn next(_: auto): u64?;
    fn nextIfEq(_: auto, expected: u64): u64?;
    fn remaining(): usize;
}

export class CycleIterU64 {
    data: &[]u64,
    pos: usize,
    fn new(slice: &[]u64): CycleIterU64;
    fn next(_: auto): u64?;
}

export class IntersperseIterU64 {
    data: &[]u64,
    sep: u64,
    pos: usize,
    emit_sep: bool,
    fn new(slice: &[]u64, sep: u64): IntersperseIterU64;
    fn next(_: auto): u64?;
}

export class SuccessorsIterU64 {
    cur: u64?,
    step_fn: (u64) => u64?,
    fn new(first: u64?, f: (u64) => u64?): SuccessorsIterU64;
    fn next(_: auto): u64?;
}

export class EmptyIterU64 {
    fn new(): EmptyIterU64;
    fn next(_: auto): u64?;
    fn len(): usize;
}

export class RevSliceIterUsize {
    data: &[]usize,
    rem: usize,
    fn new(slice: &[]usize): RevSliceIterUsize;
    fn next(_: auto): usize?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class PeekableIterUsize {
    data: &[]usize,
    pos: usize,
    fn new(slice: &[]usize): PeekableIterUsize;
    fn peek(): usize?;
    fn next(_: auto): usize?;
    fn nextIfEq(_: auto, expected: usize): usize?;
    fn remaining(): usize;
}

export class CycleIterUsize {
    data: &[]usize,
    pos: usize,
    fn new(slice: &[]usize): CycleIterUsize;
    fn next(_: auto): usize?;
}

export class IntersperseIterUsize {
    data: &[]usize,
    sep: usize,
    pos: usize,
    emit_sep: bool,
    fn new(slice: &[]usize, sep: usize): IntersperseIterUsize;
    fn next(_: auto): usize?;
}

export class SuccessorsIterUsize {
    cur: usize?,
    step_fn: (usize) => usize?,
    fn new(first: usize?, f: (usize) => usize?): SuccessorsIterUsize;
    fn next(_: auto): usize?;
}

export class EmptyIterUsize {
    fn new(): EmptyIterUsize;
    fn next(_: auto): usize?;
    fn len(): usize;
}

export class RevSliceIterI8 {
    data: &[]i8,
    rem: usize,
    fn new(slice: &[]i8): RevSliceIterI8;
    fn next(_: auto): i8?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class PeekableIterI8 {
    data: &[]i8,
    pos: usize,
    fn new(slice: &[]i8): PeekableIterI8;
    fn peek(): i8?;
    fn next(_: auto): i8?;
    fn nextIfEq(_: auto, expected: i8): i8?;
    fn remaining(): usize;
}

export class CycleIterI8 {
    data: &[]i8,
    pos: usize,
    fn new(slice: &[]i8): CycleIterI8;
    fn next(_: auto): i8?;
}

export class IntersperseIterI8 {
    data: &[]i8,
    sep: i8,
    pos: usize,
    emit_sep: bool,
    fn new(slice: &[]i8, sep: i8): IntersperseIterI8;
    fn next(_: auto): i8?;
}

export class SuccessorsIterI8 {
    cur: i8?,
    step_fn: (i8) => i8?,
    fn new(first: i8?, f: (i8) => i8?): SuccessorsIterI8;
    fn next(_: auto): i8?;
}

export class EmptyIterI8 {
    fn new(): EmptyIterI8;
    fn next(_: auto): i8?;
    fn len(): usize;
}

export class RevSliceIterI16 {
    data: &[]i16,
    rem: usize,
    fn new(slice: &[]i16): RevSliceIterI16;
    fn next(_: auto): i16?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class PeekableIterI16 {
    data: &[]i16,
    pos: usize,
    fn new(slice: &[]i16): PeekableIterI16;
    fn peek(): i16?;
    fn next(_: auto): i16?;
    fn nextIfEq(_: auto, expected: i16): i16?;
    fn remaining(): usize;
}

export class CycleIterI16 {
    data: &[]i16,
    pos: usize,
    fn new(slice: &[]i16): CycleIterI16;
    fn next(_: auto): i16?;
}

export class IntersperseIterI16 {
    data: &[]i16,
    sep: i16,
    pos: usize,
    emit_sep: bool,
    fn new(slice: &[]i16, sep: i16): IntersperseIterI16;
    fn next(_: auto): i16?;
}

export class SuccessorsIterI16 {
    cur: i16?,
    step_fn: (i16) => i16?,
    fn new(first: i16?, f: (i16) => i16?): SuccessorsIterI16;
    fn next(_: auto): i16?;
}

export class EmptyIterI16 {
    fn new(): EmptyIterI16;
    fn next(_: auto): i16?;
    fn len(): usize;
}

export class RevSliceIterI32 {
    data: &[]i32,
    rem: usize,
    fn new(slice: &[]i32): RevSliceIterI32;
    fn next(_: auto): i32?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class PeekableIterI32 {
    data: &[]i32,
    pos: usize,
    fn new(slice: &[]i32): PeekableIterI32;
    fn peek(): i32?;
    fn next(_: auto): i32?;
    fn nextIfEq(_: auto, expected: i32): i32?;
    fn remaining(): usize;
}

export class CycleIterI32 {
    data: &[]i32,
    pos: usize,
    fn new(slice: &[]i32): CycleIterI32;
    fn next(_: auto): i32?;
}

export class IntersperseIterI32 {
    data: &[]i32,
    sep: i32,
    pos: usize,
    emit_sep: bool,
    fn new(slice: &[]i32, sep: i32): IntersperseIterI32;
    fn next(_: auto): i32?;
}

export class SuccessorsIterI32 {
    cur: i32?,
    step_fn: (i32) => i32?,
    fn new(first: i32?, f: (i32) => i32?): SuccessorsIterI32;
    fn next(_: auto): i32?;
}

export class EmptyIterI32 {
    fn new(): EmptyIterI32;
    fn next(_: auto): i32?;
    fn len(): usize;
}

export class RevSliceIterI64 {
    data: &[]i64,
    rem: usize,
    fn new(slice: &[]i64): RevSliceIterI64;
    fn next(_: auto): i64?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class PeekableIterI64 {
    data: &[]i64,
    pos: usize,
    fn new(slice: &[]i64): PeekableIterI64;
    fn peek(): i64?;
    fn next(_: auto): i64?;
    fn nextIfEq(_: auto, expected: i64): i64?;
    fn remaining(): usize;
}

export class CycleIterI64 {
    data: &[]i64,
    pos: usize,
    fn new(slice: &[]i64): CycleIterI64;
    fn next(_: auto): i64?;
}

export class IntersperseIterI64 {
    data: &[]i64,
    sep: i64,
    pos: usize,
    emit_sep: bool,
    fn new(slice: &[]i64, sep: i64): IntersperseIterI64;
    fn next(_: auto): i64?;
}

export class SuccessorsIterI64 {
    cur: i64?,
    step_fn: (i64) => i64?,
    fn new(first: i64?, f: (i64) => i64?): SuccessorsIterI64;
    fn next(_: auto): i64?;
}

export class EmptyIterI64 {
    fn new(): EmptyIterI64;
    fn next(_: auto): i64?;
    fn len(): usize;
}

export class RevSliceIterIsize {
    data: &[]isize,
    rem: usize,
    fn new(slice: &[]isize): RevSliceIterIsize;
    fn next(_: auto): isize?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class PeekableIterIsize {
    data: &[]isize,
    pos: usize,
    fn new(slice: &[]isize): PeekableIterIsize;
    fn peek(): isize?;
    fn next(_: auto): isize?;
    fn nextIfEq(_: auto, expected: isize): isize?;
    fn remaining(): usize;
}

export class CycleIterIsize {
    data: &[]isize,
    pos: usize,
    fn new(slice: &[]isize): CycleIterIsize;
    fn next(_: auto): isize?;
}

export class IntersperseIterIsize {
    data: &[]isize,
    sep: isize,
    pos: usize,
    emit_sep: bool,
    fn new(slice: &[]isize, sep: isize): IntersperseIterIsize;
    fn next(_: auto): isize?;
}

export class SuccessorsIterIsize {
    cur: isize?,
    step_fn: (isize) => isize?,
    fn new(first: isize?, f: (isize) => isize?): SuccessorsIterIsize;
    fn next(_: auto): isize?;
}

export class EmptyIterIsize {
    fn new(): EmptyIterIsize;
    fn next(_: auto): isize?;
    fn len(): usize;
}

export fn iterFoldI8(slice: &[]i8, init: i64, f: (i64, i8) => i64): i64;
export fn iterRFoldI8(slice: &[]i8, init: i64, f: (i64, i8) => i64): i64;
export fn iterReduceI8(slice: &[]i8, f: (i8, i8) => i8): i8?;
export fn iterMapI8(slice: &[]i8, f: (i8) => i8): []i8;
export fn iterFilterI8(slice: &[]i8, pred: (i8) => bool): []i8;
export fn iterFilterMapI8(slice: &[]i8, f: (i8) => i8?): []i8;
export fn iterFindI8(slice: &[]i8, pred: (i8) => bool): i8?;
export fn iterRFindI8(slice: &[]i8, pred: (i8) => bool): i8?;
export fn iterPositionI8(slice: &[]i8, pred: (i8) => bool): usize?;
export fn iterRPositionI8(slice: &[]i8, pred: (i8) => bool): usize?;
export fn iterAnyI8(slice: &[]i8, pred: (i8) => bool): bool;
export fn iterAllI8(slice: &[]i8, pred: (i8) => bool): bool;
export fn iterCountIfI8(slice: &[]i8, pred: (i8) => bool): usize;
export fn iterSumI8(slice: &[]i8): i64;
export fn iterProductI8(slice: &[]i8): i64;
export fn iterTakeWhileI8(slice: &[]i8, pred: (i8) => bool): []i8;
export fn iterSkipWhileI8(slice: &[]i8, pred: (i8) => bool): []i8;
export fn iterDedupI8(slice: &[]i8): []i8;
export fn iterScanSumI8(slice: &[]i8): []i64;
export fn iterZipWithI8(a: &[]i8, b: &[]i8, f: (i8, i8) => i8): []i8;
export fn iterFoldI16(slice: &[]i16, init: i64, f: (i64, i16) => i64): i64;
export fn iterRFoldI16(slice: &[]i16, init: i64, f: (i64, i16) => i64): i64;
export fn iterReduceI16(slice: &[]i16, f: (i16, i16) => i16): i16?;
export fn iterMapI16(slice: &[]i16, f: (i16) => i16): []i16;
export fn iterFilterI16(slice: &[]i16, pred: (i16) => bool): []i16;
export fn iterFilterMapI16(slice: &[]i16, f: (i16) => i16?): []i16;
export fn iterFindI16(slice: &[]i16, pred: (i16) => bool): i16?;
export fn iterRFindI16(slice: &[]i16, pred: (i16) => bool): i16?;
export fn iterPositionI16(slice: &[]i16, pred: (i16) => bool): usize?;
export fn iterRPositionI16(slice: &[]i16, pred: (i16) => bool): usize?;
export fn iterAnyI16(slice: &[]i16, pred: (i16) => bool): bool;
export fn iterAllI16(slice: &[]i16, pred: (i16) => bool): bool;
export fn iterCountIfI16(slice: &[]i16, pred: (i16) => bool): usize;
export fn iterSumI16(slice: &[]i16): i64;
export fn iterProductI16(slice: &[]i16): i64;
export fn iterTakeWhileI16(slice: &[]i16, pred: (i16) => bool): []i16;
export fn iterSkipWhileI16(slice: &[]i16, pred: (i16) => bool): []i16;
export fn iterDedupI16(slice: &[]i16): []i16;
export fn iterScanSumI16(slice: &[]i16): []i64;
export fn iterZipWithI16(a: &[]i16, b: &[]i16, f: (i16, i16) => i16): []i16;
export fn iterFoldI32(slice: &[]i32, init: i64, f: (i64, i32) => i64): i64;
export fn iterRFoldI32(slice: &[]i32, init: i64, f: (i64, i32) => i64): i64;
export fn iterReduceI32(slice: &[]i32, f: (i32, i32) => i32): i32?;
export fn iterMapI32(slice: &[]i32, f: (i32) => i32): []i32;
export fn iterFilterI32(slice: &[]i32, pred: (i32) => bool): []i32;
export fn iterFilterMapI32(slice: &[]i32, f: (i32) => i32?): []i32;
export fn iterFindI32(slice: &[]i32, pred: (i32) => bool): i32?;
export fn iterRFindI32(slice: &[]i32, pred: (i32) => bool): i32?;
export fn iterPositionI32(slice: &[]i32, pred: (i32) => bool): usize?;
export fn iterRPositionI32(slice: &[]i32, pred: (i32) => bool): usize?;
export fn iterAnyI32(slice: &[]i32, pred: (i32) => bool): bool;
export fn iterAllI32(slice: &[]i32, pred: (i32) => bool): bool;
export fn iterCountIfI32(slice: &[]i32, pred: (i32) => bool): usize;
export fn iterSumI32(slice: &[]i32): i64;
export fn iterProductI32(slice: &[]i32): i64;
export fn iterTakeWhileI32(slice: &[]i32, pred: (i32) => bool): []i32;
export fn iterSkipWhileI32(slice: &[]i32, pred: (i32) => bool): []i32;
export fn iterDedupI32(slice: &[]i32): []i32;
export fn iterScanSumI32(slice: &[]i32): []i64;
export fn iterZipWithI32(a: &[]i32, b: &[]i32, f: (i32, i32) => i32): []i32;
export fn iterFoldI64(slice: &[]i64, init: i64, f: (i64, i64) => i64): i64;
export fn iterRFoldI64(slice: &[]i64, init: i64, f: (i64, i64) => i64): i64;
export fn iterReduceI64(slice: &[]i64, f: (i64, i64) => i64): i64?;
export fn iterMapI64(slice: &[]i64, f: (i64) => i64): []i64;
export fn iterFilterI64(slice: &[]i64, pred: (i64) => bool): []i64;
export fn iterFilterMapI64(slice: &[]i64, f: (i64) => i64?): []i64;
export fn iterFindI64(slice: &[]i64, pred: (i64) => bool): i64?;
export fn iterRFindI64(slice: &[]i64, pred: (i64) => bool): i64?;
export fn iterPositionI64(slice: &[]i64, pred: (i64) => bool): usize?;
export fn iterRPositionI64(slice: &[]i64, pred: (i64) => bool): usize?;
export fn iterAnyI64(slice: &[]i64, pred: (i64) => bool): bool;
export fn iterAllI64(slice: &[]i64, pred: (i64) => bool): bool;
export fn iterCountIfI64(slice: &[]i64, pred: (i64) => bool): usize;
export fn iterSumI64(slice: &[]i64): i64;
export fn iterProductI64(slice: &[]i64): i64;
export fn iterTakeWhileI64(slice: &[]i64, pred: (i64) => bool): []i64;
export fn iterSkipWhileI64(slice: &[]i64, pred: (i64) => bool): []i64;
export fn iterDedupI64(slice: &[]i64): []i64;
export fn iterScanSumI64(slice: &[]i64): []i64;
export fn iterZipWithI64(a: &[]i64, b: &[]i64, f: (i64, i64) => i64): []i64;
export fn iterFoldIsize(slice: &[]isize, init: i64, f: (i64, isize) => i64): i64;
export fn iterRFoldIsize(slice: &[]isize, init: i64, f: (i64, isize) => i64): i64;
export fn iterReduceIsize(slice: &[]isize, f: (isize, isize) => isize): isize?;
export fn iterMapIsize(slice: &[]isize, f: (isize) => isize): []isize;
export fn iterFilterIsize(slice: &[]isize, pred: (isize) => bool): []isize;
export fn iterFilterMapIsize(slice: &[]isize, f: (isize) => isize?): []isize;
export fn iterFindIsize(slice: &[]isize, pred: (isize) => bool): isize?;
export fn iterRFindIsize(slice: &[]isize, pred: (isize) => bool): isize?;
export fn iterPositionIsize(slice: &[]isize, pred: (isize) => bool): usize?;
export fn iterRPositionIsize(slice: &[]isize, pred: (isize) => bool): usize?;
export fn iterAnyIsize(slice: &[]isize, pred: (isize) => bool): bool;
export fn iterAllIsize(slice: &[]isize, pred: (isize) => bool): bool;
export fn iterCountIfIsize(slice: &[]isize, pred: (isize) => bool): usize;
export fn iterSumIsize(slice: &[]isize): i64;
export fn iterProductIsize(slice: &[]isize): i64;
export fn iterTakeWhileIsize(slice: &[]isize, pred: (isize) => bool): []isize;
export fn iterSkipWhileIsize(slice: &[]isize, pred: (isize) => bool): []isize;
export fn iterDedupIsize(slice: &[]isize): []isize;
export fn iterScanSumIsize(slice: &[]isize): []i64;
export fn iterZipWithIsize(a: &[]isize, b: &[]isize, f: (isize, isize) => isize): []isize;
export fn iterFoldU8(slice: &[]u8, init: i64, f: (i64, u8) => i64): i64;
export fn iterRFoldU8(slice: &[]u8, init: i64, f: (i64, u8) => i64): i64;
export fn iterReduceU8(slice: &[]u8, f: (u8, u8) => u8): u8?;
export fn iterMapU8(slice: &[]u8, f: (u8) => u8): []u8;
export fn iterFilterU8(slice: &[]u8, pred: (u8) => bool): []u8;
export fn iterFilterMapU8(slice: &[]u8, f: (u8) => u8?): []u8;
export fn iterFindU8(slice: &[]u8, pred: (u8) => bool): u8?;
export fn iterRFindU8(slice: &[]u8, pred: (u8) => bool): u8?;
export fn iterPositionU8(slice: &[]u8, pred: (u8) => bool): usize?;
export fn iterRPositionU8(slice: &[]u8, pred: (u8) => bool): usize?;
export fn iterAnyU8(slice: &[]u8, pred: (u8) => bool): bool;
export fn iterAllU8(slice: &[]u8, pred: (u8) => bool): bool;
export fn iterCountIfU8(slice: &[]u8, pred: (u8) => bool): usize;
export fn iterSumU8(slice: &[]u8): i64;
export fn iterProductU8(slice: &[]u8): i64;
export fn iterTakeWhileU8(slice: &[]u8, pred: (u8) => bool): []u8;
export fn iterSkipWhileU8(slice: &[]u8, pred: (u8) => bool): []u8;
export fn iterDedupU8(slice: &[]u8): []u8;
export fn iterScanSumU8(slice: &[]u8): []i64;
export fn iterZipWithU8(a: &[]u8, b: &[]u8, f: (u8, u8) => u8): []u8;
export fn iterFoldU16(slice: &[]u16, init: i64, f: (i64, u16) => i64): i64;
export fn iterRFoldU16(slice: &[]u16, init: i64, f: (i64, u16) => i64): i64;
export fn iterReduceU16(slice: &[]u16, f: (u16, u16) => u16): u16?;
export fn iterMapU16(slice: &[]u16, f: (u16) => u16): []u16;
export fn iterFilterU16(slice: &[]u16, pred: (u16) => bool): []u16;
export fn iterFilterMapU16(slice: &[]u16, f: (u16) => u16?): []u16;
export fn iterFindU16(slice: &[]u16, pred: (u16) => bool): u16?;
export fn iterRFindU16(slice: &[]u16, pred: (u16) => bool): u16?;
export fn iterPositionU16(slice: &[]u16, pred: (u16) => bool): usize?;
export fn iterRPositionU16(slice: &[]u16, pred: (u16) => bool): usize?;
export fn iterAnyU16(slice: &[]u16, pred: (u16) => bool): bool;
export fn iterAllU16(slice: &[]u16, pred: (u16) => bool): bool;
export fn iterCountIfU16(slice: &[]u16, pred: (u16) => bool): usize;
export fn iterSumU16(slice: &[]u16): i64;
export fn iterProductU16(slice: &[]u16): i64;
export fn iterTakeWhileU16(slice: &[]u16, pred: (u16) => bool): []u16;
export fn iterSkipWhileU16(slice: &[]u16, pred: (u16) => bool): []u16;
export fn iterDedupU16(slice: &[]u16): []u16;
export fn iterScanSumU16(slice: &[]u16): []i64;
export fn iterZipWithU16(a: &[]u16, b: &[]u16, f: (u16, u16) => u16): []u16;
export fn iterFoldU32(slice: &[]u32, init: i64, f: (i64, u32) => i64): i64;
export fn iterRFoldU32(slice: &[]u32, init: i64, f: (i64, u32) => i64): i64;
export fn iterReduceU32(slice: &[]u32, f: (u32, u32) => u32): u32?;
export fn iterMapU32(slice: &[]u32, f: (u32) => u32): []u32;
export fn iterFilterU32(slice: &[]u32, pred: (u32) => bool): []u32;
export fn iterFilterMapU32(slice: &[]u32, f: (u32) => u32?): []u32;
export fn iterFindU32(slice: &[]u32, pred: (u32) => bool): u32?;
export fn iterRFindU32(slice: &[]u32, pred: (u32) => bool): u32?;
export fn iterPositionU32(slice: &[]u32, pred: (u32) => bool): usize?;
export fn iterRPositionU32(slice: &[]u32, pred: (u32) => bool): usize?;
export fn iterAnyU32(slice: &[]u32, pred: (u32) => bool): bool;
export fn iterAllU32(slice: &[]u32, pred: (u32) => bool): bool;
export fn iterCountIfU32(slice: &[]u32, pred: (u32) => bool): usize;
export fn iterSumU32(slice: &[]u32): i64;
export fn iterProductU32(slice: &[]u32): i64;
export fn iterTakeWhileU32(slice: &[]u32, pred: (u32) => bool): []u32;
export fn iterSkipWhileU32(slice: &[]u32, pred: (u32) => bool): []u32;
export fn iterDedupU32(slice: &[]u32): []u32;
export fn iterScanSumU32(slice: &[]u32): []i64;
export fn iterZipWithU32(a: &[]u32, b: &[]u32, f: (u32, u32) => u32): []u32;
export fn iterFoldU64(slice: &[]u64, init: i64, f: (i64, u64) => i64): i64;
export fn iterRFoldU64(slice: &[]u64, init: i64, f: (i64, u64) => i64): i64;
export fn iterReduceU64(slice: &[]u64, f: (u64, u64) => u64): u64?;
export fn iterMapU64(slice: &[]u64, f: (u64) => u64): []u64;
export fn iterFilterU64(slice: &[]u64, pred: (u64) => bool): []u64;
export fn iterFilterMapU64(slice: &[]u64, f: (u64) => u64?): []u64;
export fn iterFindU64(slice: &[]u64, pred: (u64) => bool): u64?;
export fn iterRFindU64(slice: &[]u64, pred: (u64) => bool): u64?;
export fn iterPositionU64(slice: &[]u64, pred: (u64) => bool): usize?;
export fn iterRPositionU64(slice: &[]u64, pred: (u64) => bool): usize?;
export fn iterAnyU64(slice: &[]u64, pred: (u64) => bool): bool;
export fn iterAllU64(slice: &[]u64, pred: (u64) => bool): bool;
export fn iterCountIfU64(slice: &[]u64, pred: (u64) => bool): usize;
export fn iterSumU64(slice: &[]u64): i64;
export fn iterProductU64(slice: &[]u64): i64;
export fn iterTakeWhileU64(slice: &[]u64, pred: (u64) => bool): []u64;
export fn iterSkipWhileU64(slice: &[]u64, pred: (u64) => bool): []u64;
export fn iterDedupU64(slice: &[]u64): []u64;
export fn iterScanSumU64(slice: &[]u64): []i64;
export fn iterZipWithU64(a: &[]u64, b: &[]u64, f: (u64, u64) => u64): []u64;
export fn iterFoldUsize(slice: &[]usize, init: i64, f: (i64, usize) => i64): i64;
export fn iterRFoldUsize(slice: &[]usize, init: i64, f: (i64, usize) => i64): i64;
export fn iterReduceUsize(slice: &[]usize, f: (usize, usize) => usize): usize?;
export fn iterMapUsize(slice: &[]usize, f: (usize) => usize): []usize;
export fn iterFilterUsize(slice: &[]usize, pred: (usize) => bool): []usize;
export fn iterFilterMapUsize(slice: &[]usize, f: (usize) => usize?): []usize;
export fn iterFindUsize(slice: &[]usize, pred: (usize) => bool): usize?;
export fn iterRFindUsize(slice: &[]usize, pred: (usize) => bool): usize?;
export fn iterPositionUsize(slice: &[]usize, pred: (usize) => bool): usize?;
export fn iterRPositionUsize(slice: &[]usize, pred: (usize) => bool): usize?;
export fn iterAnyUsize(slice: &[]usize, pred: (usize) => bool): bool;
export fn iterAllUsize(slice: &[]usize, pred: (usize) => bool): bool;
export fn iterCountIfUsize(slice: &[]usize, pred: (usize) => bool): usize;
export fn iterSumUsize(slice: &[]usize): i64;
export fn iterProductUsize(slice: &[]usize): i64;
export fn iterTakeWhileUsize(slice: &[]usize, pred: (usize) => bool): []usize;
export fn iterSkipWhileUsize(slice: &[]usize, pred: (usize) => bool): []usize;
export fn iterDedupUsize(slice: &[]usize): []usize;
export fn iterScanSumUsize(slice: &[]usize): []i64;
export fn iterZipWithUsize(a: &[]usize, b: &[]usize, f: (usize, usize) => usize): []usize;
export enum DropFlavorKind {
    MayDrop,
    NonDrop
}

export class DropFlavor {
    kind: DropFlavorKind,
    fn mayDrop(): DropFlavor;
    fn nonDrop(): DropFlavor;
    fn isMayDrop(): bool;
    fn isNonDrop(): bool;
}

export class ManuallyDrop {
    value: T,
    dropped: bool,
    fn new(val: T): ManuallyDrop<T>;
    fn get(): T;
    fn intoInner(): T;
    fn isDropped(): bool;
    fn markDropped(_: auto);
}

export class MaybeUninit {
    value: T,
    initialized: bool,
    fn uninit(): MaybeUninit<T>;
    fn new(val: T): MaybeUninit<T>;
    fn isInit(): bool;
    fn write(_: auto, val: T): T;
    fn assumeInit(): T;
    fn tryAssumeInit(): T?;
}

export fn stepForwardU8(start: u8, count: usize): u8;
export fn stepBackwardU8(start: u8, count: usize): u8;
export fn stepsBetweenU8(start: u8, end: u8): usize?;
export fn eqPairU8(a: [u8, u8], b: [u8, u8]): bool;
export fn cmpPairU8(a: [u8, u8], b: [u8, u8]): Ordering;
export fn min3U8(a: u8, b: u8, c: u8): u8;
export fn max3U8(a: u8, b: u8, c: u8): u8;
export fn inRangeU8(v: u8, lo: u8, hi: u8): bool;
export fn inRangeInclusiveU8(v: u8, lo: u8, hi: u8): bool;
export fn checkEqU8(a: u8, b: u8): bool;
export fn checkNeU8(a: u8, b: u8): bool;
export fn checkLtU8(a: u8, b: u8): bool;
export fn checkLeU8(a: u8, b: u8): bool;
export fn checkGtU8(a: u8, b: u8): bool;
export fn checkGeU8(a: u8, b: u8): bool;
export fn stepForwardU16(start: u16, count: usize): u16;
export fn stepBackwardU16(start: u16, count: usize): u16;
export fn stepsBetweenU16(start: u16, end: u16): usize?;
export fn eqPairU16(a: [u16, u16], b: [u16, u16]): bool;
export fn cmpPairU16(a: [u16, u16], b: [u16, u16]): Ordering;
export fn min3U16(a: u16, b: u16, c: u16): u16;
export fn max3U16(a: u16, b: u16, c: u16): u16;
export fn inRangeU16(v: u16, lo: u16, hi: u16): bool;
export fn inRangeInclusiveU16(v: u16, lo: u16, hi: u16): bool;
export fn checkEqU16(a: u16, b: u16): bool;
export fn checkNeU16(a: u16, b: u16): bool;
export fn checkLtU16(a: u16, b: u16): bool;
export fn checkLeU16(a: u16, b: u16): bool;
export fn checkGtU16(a: u16, b: u16): bool;
export fn checkGeU16(a: u16, b: u16): bool;
export fn stepForwardU32(start: u32, count: usize): u32;
export fn stepBackwardU32(start: u32, count: usize): u32;
export fn stepsBetweenU32(start: u32, end: u32): usize?;
export fn eqPairU32(a: [u32, u32], b: [u32, u32]): bool;
export fn cmpPairU32(a: [u32, u32], b: [u32, u32]): Ordering;
export fn min3U32(a: u32, b: u32, c: u32): u32;
export fn max3U32(a: u32, b: u32, c: u32): u32;
export fn inRangeU32(v: u32, lo: u32, hi: u32): bool;
export fn inRangeInclusiveU32(v: u32, lo: u32, hi: u32): bool;
export fn checkEqU32(a: u32, b: u32): bool;
export fn checkNeU32(a: u32, b: u32): bool;
export fn checkLtU32(a: u32, b: u32): bool;
export fn checkLeU32(a: u32, b: u32): bool;
export fn checkGtU32(a: u32, b: u32): bool;
export fn checkGeU32(a: u32, b: u32): bool;
export fn stepForwardU64(start: u64, count: usize): u64;
export fn stepBackwardU64(start: u64, count: usize): u64;
export fn stepsBetweenU64(start: u64, end: u64): usize?;
export fn eqPairU64(a: [u64, u64], b: [u64, u64]): bool;
export fn cmpPairU64(a: [u64, u64], b: [u64, u64]): Ordering;
export fn min3U64(a: u64, b: u64, c: u64): u64;
export fn max3U64(a: u64, b: u64, c: u64): u64;
export fn inRangeU64(v: u64, lo: u64, hi: u64): bool;
export fn inRangeInclusiveU64(v: u64, lo: u64, hi: u64): bool;
export fn checkEqU64(a: u64, b: u64): bool;
export fn checkNeU64(a: u64, b: u64): bool;
export fn checkLtU64(a: u64, b: u64): bool;
export fn checkLeU64(a: u64, b: u64): bool;
export fn checkGtU64(a: u64, b: u64): bool;
export fn checkGeU64(a: u64, b: u64): bool;
export fn stepForwardUsize(start: usize, count: usize): usize;
export fn stepBackwardUsize(start: usize, count: usize): usize;
export fn stepsBetweenUsize(start: usize, end: usize): usize?;
export fn eqPairUsize(a: [usize, usize], b: [usize, usize]): bool;
export fn cmpPairUsize(a: [usize, usize], b: [usize, usize]): Ordering;
export fn min3Usize(a: usize, b: usize, c: usize): usize;
export fn max3Usize(a: usize, b: usize, c: usize): usize;
export fn inRangeUsize(v: usize, lo: usize, hi: usize): bool;
export fn inRangeInclusiveUsize(v: usize, lo: usize, hi: usize): bool;
export fn checkEqUsize(a: usize, b: usize): bool;
export fn checkNeUsize(a: usize, b: usize): bool;
export fn checkLtUsize(a: usize, b: usize): bool;
export fn checkLeUsize(a: usize, b: usize): bool;
export fn checkGtUsize(a: usize, b: usize): bool;
export fn checkGeUsize(a: usize, b: usize): bool;
export fn stepForwardI8(start: i8, count: usize): i8;
export fn stepBackwardI8(start: i8, count: usize): i8;
export fn stepsBetweenI8(start: i8, end: i8): usize?;
export fn eqPairI8(a: [i8, i8], b: [i8, i8]): bool;
export fn cmpPairI8(a: [i8, i8], b: [i8, i8]): Ordering;
export fn min3I8(a: i8, b: i8, c: i8): i8;
export fn max3I8(a: i8, b: i8, c: i8): i8;
export fn inRangeI8(v: i8, lo: i8, hi: i8): bool;
export fn inRangeInclusiveI8(v: i8, lo: i8, hi: i8): bool;
export fn checkEqI8(a: i8, b: i8): bool;
export fn checkNeI8(a: i8, b: i8): bool;
export fn checkLtI8(a: i8, b: i8): bool;
export fn checkLeI8(a: i8, b: i8): bool;
export fn checkGtI8(a: i8, b: i8): bool;
export fn checkGeI8(a: i8, b: i8): bool;
export fn stepForwardI16(start: i16, count: usize): i16;
export fn stepBackwardI16(start: i16, count: usize): i16;
export fn stepsBetweenI16(start: i16, end: i16): usize?;
export fn eqPairI16(a: [i16, i16], b: [i16, i16]): bool;
export fn cmpPairI16(a: [i16, i16], b: [i16, i16]): Ordering;
export fn min3I16(a: i16, b: i16, c: i16): i16;
export fn max3I16(a: i16, b: i16, c: i16): i16;
export fn inRangeI16(v: i16, lo: i16, hi: i16): bool;
export fn inRangeInclusiveI16(v: i16, lo: i16, hi: i16): bool;
export fn checkEqI16(a: i16, b: i16): bool;
export fn checkNeI16(a: i16, b: i16): bool;
export fn checkLtI16(a: i16, b: i16): bool;
export fn checkLeI16(a: i16, b: i16): bool;
export fn checkGtI16(a: i16, b: i16): bool;
export fn checkGeI16(a: i16, b: i16): bool;
export fn stepForwardI32(start: i32, count: usize): i32;
export fn stepBackwardI32(start: i32, count: usize): i32;
export fn stepsBetweenI32(start: i32, end: i32): usize?;
export fn eqPairI32(a: [i32, i32], b: [i32, i32]): bool;
export fn cmpPairI32(a: [i32, i32], b: [i32, i32]): Ordering;
export fn min3I32(a: i32, b: i32, c: i32): i32;
export fn max3I32(a: i32, b: i32, c: i32): i32;
export fn inRangeI32(v: i32, lo: i32, hi: i32): bool;
export fn inRangeInclusiveI32(v: i32, lo: i32, hi: i32): bool;
export fn checkEqI32(a: i32, b: i32): bool;
export fn checkNeI32(a: i32, b: i32): bool;
export fn checkLtI32(a: i32, b: i32): bool;
export fn checkLeI32(a: i32, b: i32): bool;
export fn checkGtI32(a: i32, b: i32): bool;
export fn checkGeI32(a: i32, b: i32): bool;
export fn stepForwardI64(start: i64, count: usize): i64;
export fn stepBackwardI64(start: i64, count: usize): i64;
export fn stepsBetweenI64(start: i64, end: i64): usize?;
export fn eqPairI64(a: [i64, i64], b: [i64, i64]): bool;
export fn cmpPairI64(a: [i64, i64], b: [i64, i64]): Ordering;
export fn min3I64(a: i64, b: i64, c: i64): i64;
export fn max3I64(a: i64, b: i64, c: i64): i64;
export fn inRangeI64(v: i64, lo: i64, hi: i64): bool;
export fn inRangeInclusiveI64(v: i64, lo: i64, hi: i64): bool;
export fn checkEqI64(a: i64, b: i64): bool;
export fn checkNeI64(a: i64, b: i64): bool;
export fn checkLtI64(a: i64, b: i64): bool;
export fn checkLeI64(a: i64, b: i64): bool;
export fn checkGtI64(a: i64, b: i64): bool;
export fn checkGeI64(a: i64, b: i64): bool;
export fn stepForwardIsize(start: isize, count: usize): isize;
export fn stepBackwardIsize(start: isize, count: usize): isize;
export fn stepsBetweenIsize(start: isize, end: isize): usize?;
export fn eqPairIsize(a: [isize, isize], b: [isize, isize]): bool;
export fn cmpPairIsize(a: [isize, isize], b: [isize, isize]): Ordering;
export fn min3Isize(a: isize, b: isize, c: isize): isize;
export fn max3Isize(a: isize, b: isize, c: isize): isize;
export fn inRangeIsize(v: isize, lo: isize, hi: isize): bool;
export fn inRangeInclusiveIsize(v: isize, lo: isize, hi: isize): bool;
export fn checkEqIsize(a: isize, b: isize): bool;
export fn checkNeIsize(a: isize, b: isize): bool;
export fn checkLtIsize(a: isize, b: isize): bool;
export fn checkLeIsize(a: isize, b: isize): bool;
export fn checkGtIsize(a: isize, b: isize): bool;
export fn checkGeIsize(a: isize, b: isize): bool;
export class NonZeroU8 {
    value: u8,
    fn new(n: u8): NonZeroU8?;
    fn newUnchecked(n: u8): NonZeroU8;
    fn one(): NonZeroU8;
    fn get(): u8;
    fn eq(other: NonZeroU8): bool;
    fn ne(other: NonZeroU8): bool;
    fn lt(other: NonZeroU8): bool;
    fn le(other: NonZeroU8): bool;
    fn gt(other: NonZeroU8): bool;
    fn ge(other: NonZeroU8): bool;
    fn cmp(other: NonZeroU8): Ordering;
    fn min(other: NonZeroU8): NonZeroU8;
    fn max(other: NonZeroU8): NonZeroU8;
    fn clamp(lo: NonZeroU8, hi: NonZeroU8): NonZeroU8;
    fn isPowerOfTwo(): bool;
    fn checkedAdd(rhs: u8): NonZeroU8?;
    fn saturatingAdd(rhs: u8): NonZeroU8;
}

export fn eqNonZeroU8(a: NonZeroU8, b: NonZeroU8): bool;
export fn cmpNonZeroU8(a: NonZeroU8, b: NonZeroU8): Ordering;
export class NonZeroU16 {
    value: u16,
    fn new(n: u16): NonZeroU16?;
    fn newUnchecked(n: u16): NonZeroU16;
    fn one(): NonZeroU16;
    fn get(): u16;
    fn eq(other: NonZeroU16): bool;
    fn ne(other: NonZeroU16): bool;
    fn lt(other: NonZeroU16): bool;
    fn le(other: NonZeroU16): bool;
    fn gt(other: NonZeroU16): bool;
    fn ge(other: NonZeroU16): bool;
    fn cmp(other: NonZeroU16): Ordering;
    fn min(other: NonZeroU16): NonZeroU16;
    fn max(other: NonZeroU16): NonZeroU16;
    fn clamp(lo: NonZeroU16, hi: NonZeroU16): NonZeroU16;
    fn isPowerOfTwo(): bool;
    fn checkedAdd(rhs: u16): NonZeroU16?;
    fn saturatingAdd(rhs: u16): NonZeroU16;
}

export fn eqNonZeroU16(a: NonZeroU16, b: NonZeroU16): bool;
export fn cmpNonZeroU16(a: NonZeroU16, b: NonZeroU16): Ordering;
export class NonZeroU32 {
    value: u32,
    fn new(n: u32): NonZeroU32?;
    fn newUnchecked(n: u32): NonZeroU32;
    fn one(): NonZeroU32;
    fn get(): u32;
    fn eq(other: NonZeroU32): bool;
    fn ne(other: NonZeroU32): bool;
    fn lt(other: NonZeroU32): bool;
    fn le(other: NonZeroU32): bool;
    fn gt(other: NonZeroU32): bool;
    fn ge(other: NonZeroU32): bool;
    fn cmp(other: NonZeroU32): Ordering;
    fn min(other: NonZeroU32): NonZeroU32;
    fn max(other: NonZeroU32): NonZeroU32;
    fn clamp(lo: NonZeroU32, hi: NonZeroU32): NonZeroU32;
    fn isPowerOfTwo(): bool;
    fn checkedAdd(rhs: u32): NonZeroU32?;
    fn saturatingAdd(rhs: u32): NonZeroU32;
}

export fn eqNonZeroU32(a: NonZeroU32, b: NonZeroU32): bool;
export fn cmpNonZeroU32(a: NonZeroU32, b: NonZeroU32): Ordering;
export class NonZeroU64 {
    value: u64,
    fn new(n: u64): NonZeroU64?;
    fn newUnchecked(n: u64): NonZeroU64;
    fn one(): NonZeroU64;
    fn get(): u64;
    fn eq(other: NonZeroU64): bool;
    fn ne(other: NonZeroU64): bool;
    fn lt(other: NonZeroU64): bool;
    fn le(other: NonZeroU64): bool;
    fn gt(other: NonZeroU64): bool;
    fn ge(other: NonZeroU64): bool;
    fn cmp(other: NonZeroU64): Ordering;
    fn min(other: NonZeroU64): NonZeroU64;
    fn max(other: NonZeroU64): NonZeroU64;
    fn clamp(lo: NonZeroU64, hi: NonZeroU64): NonZeroU64;
    fn isPowerOfTwo(): bool;
    fn checkedAdd(rhs: u64): NonZeroU64?;
    fn saturatingAdd(rhs: u64): NonZeroU64;
}

export fn eqNonZeroU64(a: NonZeroU64, b: NonZeroU64): bool;
export fn cmpNonZeroU64(a: NonZeroU64, b: NonZeroU64): Ordering;
export class NonZeroUsize {
    value: usize,
    fn new(n: usize): NonZeroUsize?;
    fn newUnchecked(n: usize): NonZeroUsize;
    fn one(): NonZeroUsize;
    fn get(): usize;
    fn eq(other: NonZeroUsize): bool;
    fn ne(other: NonZeroUsize): bool;
    fn lt(other: NonZeroUsize): bool;
    fn le(other: NonZeroUsize): bool;
    fn gt(other: NonZeroUsize): bool;
    fn ge(other: NonZeroUsize): bool;
    fn cmp(other: NonZeroUsize): Ordering;
    fn min(other: NonZeroUsize): NonZeroUsize;
    fn max(other: NonZeroUsize): NonZeroUsize;
    fn clamp(lo: NonZeroUsize, hi: NonZeroUsize): NonZeroUsize;
    fn isPowerOfTwo(): bool;
    fn checkedAdd(rhs: usize): NonZeroUsize?;
    fn saturatingAdd(rhs: usize): NonZeroUsize;
}

export fn eqNonZeroUsize(a: NonZeroUsize, b: NonZeroUsize): bool;
export fn cmpNonZeroUsize(a: NonZeroUsize, b: NonZeroUsize): Ordering;
export class NonZeroI8 {
    value: i8,
    fn new(n: i8): NonZeroI8?;
    fn newUnchecked(n: i8): NonZeroI8;
    fn one(): NonZeroI8;
    fn get(): i8;
    fn eq(other: NonZeroI8): bool;
    fn ne(other: NonZeroI8): bool;
    fn lt(other: NonZeroI8): bool;
    fn le(other: NonZeroI8): bool;
    fn gt(other: NonZeroI8): bool;
    fn ge(other: NonZeroI8): bool;
    fn cmp(other: NonZeroI8): Ordering;
    fn min(other: NonZeroI8): NonZeroI8;
    fn max(other: NonZeroI8): NonZeroI8;
    fn clamp(lo: NonZeroI8, hi: NonZeroI8): NonZeroI8;
    fn isPositive(): bool;
    fn isNegative(): bool;
    fn checkedNeg(): NonZeroI8?;
}

export fn eqNonZeroI8(a: NonZeroI8, b: NonZeroI8): bool;
export fn cmpNonZeroI8(a: NonZeroI8, b: NonZeroI8): Ordering;
export class NonZeroI16 {
    value: i16,
    fn new(n: i16): NonZeroI16?;
    fn newUnchecked(n: i16): NonZeroI16;
    fn one(): NonZeroI16;
    fn get(): i16;
    fn eq(other: NonZeroI16): bool;
    fn ne(other: NonZeroI16): bool;
    fn lt(other: NonZeroI16): bool;
    fn le(other: NonZeroI16): bool;
    fn gt(other: NonZeroI16): bool;
    fn ge(other: NonZeroI16): bool;
    fn cmp(other: NonZeroI16): Ordering;
    fn min(other: NonZeroI16): NonZeroI16;
    fn max(other: NonZeroI16): NonZeroI16;
    fn clamp(lo: NonZeroI16, hi: NonZeroI16): NonZeroI16;
    fn isPositive(): bool;
    fn isNegative(): bool;
    fn checkedNeg(): NonZeroI16?;
}

export fn eqNonZeroI16(a: NonZeroI16, b: NonZeroI16): bool;
export fn cmpNonZeroI16(a: NonZeroI16, b: NonZeroI16): Ordering;
export class NonZeroI32 {
    value: i32,
    fn new(n: i32): NonZeroI32?;
    fn newUnchecked(n: i32): NonZeroI32;
    fn one(): NonZeroI32;
    fn get(): i32;
    fn eq(other: NonZeroI32): bool;
    fn ne(other: NonZeroI32): bool;
    fn lt(other: NonZeroI32): bool;
    fn le(other: NonZeroI32): bool;
    fn gt(other: NonZeroI32): bool;
    fn ge(other: NonZeroI32): bool;
    fn cmp(other: NonZeroI32): Ordering;
    fn min(other: NonZeroI32): NonZeroI32;
    fn max(other: NonZeroI32): NonZeroI32;
    fn clamp(lo: NonZeroI32, hi: NonZeroI32): NonZeroI32;
    fn isPositive(): bool;
    fn isNegative(): bool;
    fn checkedNeg(): NonZeroI32?;
}

export fn eqNonZeroI32(a: NonZeroI32, b: NonZeroI32): bool;
export fn cmpNonZeroI32(a: NonZeroI32, b: NonZeroI32): Ordering;
export class NonZeroI64 {
    value: i64,
    fn new(n: i64): NonZeroI64?;
    fn newUnchecked(n: i64): NonZeroI64;
    fn one(): NonZeroI64;
    fn get(): i64;
    fn eq(other: NonZeroI64): bool;
    fn ne(other: NonZeroI64): bool;
    fn lt(other: NonZeroI64): bool;
    fn le(other: NonZeroI64): bool;
    fn gt(other: NonZeroI64): bool;
    fn ge(other: NonZeroI64): bool;
    fn cmp(other: NonZeroI64): Ordering;
    fn min(other: NonZeroI64): NonZeroI64;
    fn max(other: NonZeroI64): NonZeroI64;
    fn clamp(lo: NonZeroI64, hi: NonZeroI64): NonZeroI64;
    fn isPositive(): bool;
    fn isNegative(): bool;
    fn checkedNeg(): NonZeroI64?;
}

export fn eqNonZeroI64(a: NonZeroI64, b: NonZeroI64): bool;
export fn cmpNonZeroI64(a: NonZeroI64, b: NonZeroI64): Ordering;
export class NonZeroIsize {
    value: isize,
    fn new(n: isize): NonZeroIsize?;
    fn newUnchecked(n: isize): NonZeroIsize;
    fn one(): NonZeroIsize;
    fn get(): isize;
    fn eq(other: NonZeroIsize): bool;
    fn ne(other: NonZeroIsize): bool;
    fn lt(other: NonZeroIsize): bool;
    fn le(other: NonZeroIsize): bool;
    fn gt(other: NonZeroIsize): bool;
    fn ge(other: NonZeroIsize): bool;
    fn cmp(other: NonZeroIsize): Ordering;
    fn min(other: NonZeroIsize): NonZeroIsize;
    fn max(other: NonZeroIsize): NonZeroIsize;
    fn clamp(lo: NonZeroIsize, hi: NonZeroIsize): NonZeroIsize;
    fn isPositive(): bool;
    fn isNegative(): bool;
    fn checkedNeg(): NonZeroIsize?;
}

export fn eqNonZeroIsize(a: NonZeroIsize, b: NonZeroIsize): bool;
export fn cmpNonZeroIsize(a: NonZeroIsize, b: NonZeroIsize): Ordering;
export class Opt {
    has_value: bool,
    value: T,
    fn some(v: T): Opt<T>;
    fn none(): Opt<T>;
    fn fromNullable(v: T?): Opt<T>;
    fn isSome(): bool;
    fn isNone(): bool;
    fn unwrapOr(default_val: T): T;
    fn toNullable(): T?;
    fn orOpt(other: Opt<T>): Opt<T>;
    fn andOpt(other: Opt<T>): Opt<T>;
    fn xorOpt(other: Opt<T>): Opt<T>;
    fn take(_: auto): Opt<T>;
    fn replace(_: auto, val: T): Opt<T>;
    fn insert(_: auto, val: T): T;
    fn getOrInsert(_: auto, val: T): T;
    fn iter(): OptIter<T>;
}

export class OptIter {
    item: Opt<T>,
    fn next(_: auto): T?;
    fn nextBack(_: auto): T?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export fn optStrUnwrapOr(opt: (&[]u8)?, fallback: &[]u8): &[]u8;
export fn optStrIsSomeAndNonEmpty(opt: (&[]u8)?): bool;
export fn optStrEq(a: (&[]u8)?, b: (&[]u8)?): bool;
export fn optStrCmp(a: (&[]u8)?, b: (&[]u8)?): Ordering;
export fn optU8IsSome(o: u8?): bool;
export fn optU8IsNone(o: u8?): bool;
export fn optU8UnwrapOr(o: u8?, fallback: u8): u8;
export fn optU8Or(a: u8?, b: u8?): u8?;
export fn optU8And(a: u8?, b: u8?): u8?;
export fn optU8Xor(a: u8?, b: u8?): u8?;
export fn optU8Map(o: u8?, f: (u8) => u8): u8?;
export fn optU8MapOr(o: u8?, default_val: u8, f: (u8) => u8): u8;
export fn optU8AndThen(o: u8?, f: (u8) => u8?): u8?;
export fn optU8Filter(o: u8?, pred: (u8) => bool): u8?;
export fn optU8IsSomeAnd(o: u8?, pred: (u8) => bool): bool;
export fn optU8Zip(a: u8?, b: u8?): [u8, u8]?;
export fn optU16IsSome(o: u16?): bool;
export fn optU16IsNone(o: u16?): bool;
export fn optU16UnwrapOr(o: u16?, fallback: u16): u16;
export fn optU16Or(a: u16?, b: u16?): u16?;
export fn optU16And(a: u16?, b: u16?): u16?;
export fn optU16Xor(a: u16?, b: u16?): u16?;
export fn optU16Map(o: u16?, f: (u16) => u16): u16?;
export fn optU16MapOr(o: u16?, default_val: u16, f: (u16) => u16): u16;
export fn optU16AndThen(o: u16?, f: (u16) => u16?): u16?;
export fn optU16Filter(o: u16?, pred: (u16) => bool): u16?;
export fn optU16IsSomeAnd(o: u16?, pred: (u16) => bool): bool;
export fn optU16Zip(a: u16?, b: u16?): [u16, u16]?;
export fn optU32IsSome(o: u32?): bool;
export fn optU32IsNone(o: u32?): bool;
export fn optU32UnwrapOr(o: u32?, fallback: u32): u32;
export fn optU32Or(a: u32?, b: u32?): u32?;
export fn optU32And(a: u32?, b: u32?): u32?;
export fn optU32Xor(a: u32?, b: u32?): u32?;
export fn optU32Map(o: u32?, f: (u32) => u32): u32?;
export fn optU32MapOr(o: u32?, default_val: u32, f: (u32) => u32): u32;
export fn optU32AndThen(o: u32?, f: (u32) => u32?): u32?;
export fn optU32Filter(o: u32?, pred: (u32) => bool): u32?;
export fn optU32IsSomeAnd(o: u32?, pred: (u32) => bool): bool;
export fn optU32Zip(a: u32?, b: u32?): [u32, u32]?;
export fn optU64IsSome(o: u64?): bool;
export fn optU64IsNone(o: u64?): bool;
export fn optU64UnwrapOr(o: u64?, fallback: u64): u64;
export fn optU64Or(a: u64?, b: u64?): u64?;
export fn optU64And(a: u64?, b: u64?): u64?;
export fn optU64Xor(a: u64?, b: u64?): u64?;
export fn optU64Map(o: u64?, f: (u64) => u64): u64?;
export fn optU64MapOr(o: u64?, default_val: u64, f: (u64) => u64): u64;
export fn optU64AndThen(o: u64?, f: (u64) => u64?): u64?;
export fn optU64Filter(o: u64?, pred: (u64) => bool): u64?;
export fn optU64IsSomeAnd(o: u64?, pred: (u64) => bool): bool;
export fn optU64Zip(a: u64?, b: u64?): [u64, u64]?;
export fn optUsizeIsSome(o: usize?): bool;
export fn optUsizeIsNone(o: usize?): bool;
export fn optUsizeUnwrapOr(o: usize?, fallback: usize): usize;
export fn optUsizeOr(a: usize?, b: usize?): usize?;
export fn optUsizeAnd(a: usize?, b: usize?): usize?;
export fn optUsizeXor(a: usize?, b: usize?): usize?;
export fn optUsizeMap(o: usize?, f: (usize) => usize): usize?;
export fn optUsizeMapOr(o: usize?, default_val: usize, f: (usize) => usize): usize;
export fn optUsizeAndThen(o: usize?, f: (usize) => usize?): usize?;
export fn optUsizeFilter(o: usize?, pred: (usize) => bool): usize?;
export fn optUsizeIsSomeAnd(o: usize?, pred: (usize) => bool): bool;
export fn optUsizeZip(a: usize?, b: usize?): [usize, usize]?;
export fn optI8IsSome(o: i8?): bool;
export fn optI8IsNone(o: i8?): bool;
export fn optI8UnwrapOr(o: i8?, fallback: i8): i8;
export fn optI8Or(a: i8?, b: i8?): i8?;
export fn optI8And(a: i8?, b: i8?): i8?;
export fn optI8Xor(a: i8?, b: i8?): i8?;
export fn optI8Map(o: i8?, f: (i8) => i8): i8?;
export fn optI8MapOr(o: i8?, default_val: i8, f: (i8) => i8): i8;
export fn optI8AndThen(o: i8?, f: (i8) => i8?): i8?;
export fn optI8Filter(o: i8?, pred: (i8) => bool): i8?;
export fn optI8IsSomeAnd(o: i8?, pred: (i8) => bool): bool;
export fn optI8Zip(a: i8?, b: i8?): [i8, i8]?;
export fn optI16IsSome(o: i16?): bool;
export fn optI16IsNone(o: i16?): bool;
export fn optI16UnwrapOr(o: i16?, fallback: i16): i16;
export fn optI16Or(a: i16?, b: i16?): i16?;
export fn optI16And(a: i16?, b: i16?): i16?;
export fn optI16Xor(a: i16?, b: i16?): i16?;
export fn optI16Map(o: i16?, f: (i16) => i16): i16?;
export fn optI16MapOr(o: i16?, default_val: i16, f: (i16) => i16): i16;
export fn optI16AndThen(o: i16?, f: (i16) => i16?): i16?;
export fn optI16Filter(o: i16?, pred: (i16) => bool): i16?;
export fn optI16IsSomeAnd(o: i16?, pred: (i16) => bool): bool;
export fn optI16Zip(a: i16?, b: i16?): [i16, i16]?;
export fn optI32IsSome(o: i32?): bool;
export fn optI32IsNone(o: i32?): bool;
export fn optI32UnwrapOr(o: i32?, fallback: i32): i32;
export fn optI32Or(a: i32?, b: i32?): i32?;
export fn optI32And(a: i32?, b: i32?): i32?;
export fn optI32Xor(a: i32?, b: i32?): i32?;
export fn optI32Map(o: i32?, f: (i32) => i32): i32?;
export fn optI32MapOr(o: i32?, default_val: i32, f: (i32) => i32): i32;
export fn optI32AndThen(o: i32?, f: (i32) => i32?): i32?;
export fn optI32Filter(o: i32?, pred: (i32) => bool): i32?;
export fn optI32IsSomeAnd(o: i32?, pred: (i32) => bool): bool;
export fn optI32Zip(a: i32?, b: i32?): [i32, i32]?;
export fn optI64IsSome(o: i64?): bool;
export fn optI64IsNone(o: i64?): bool;
export fn optI64UnwrapOr(o: i64?, fallback: i64): i64;
export fn optI64Or(a: i64?, b: i64?): i64?;
export fn optI64And(a: i64?, b: i64?): i64?;
export fn optI64Xor(a: i64?, b: i64?): i64?;
export fn optI64Map(o: i64?, f: (i64) => i64): i64?;
export fn optI64MapOr(o: i64?, default_val: i64, f: (i64) => i64): i64;
export fn optI64AndThen(o: i64?, f: (i64) => i64?): i64?;
export fn optI64Filter(o: i64?, pred: (i64) => bool): i64?;
export fn optI64IsSomeAnd(o: i64?, pred: (i64) => bool): bool;
export fn optI64Zip(a: i64?, b: i64?): [i64, i64]?;
export fn optIsizeIsSome(o: isize?): bool;
export fn optIsizeIsNone(o: isize?): bool;
export fn optIsizeUnwrapOr(o: isize?, fallback: isize): isize;
export fn optIsizeOr(a: isize?, b: isize?): isize?;
export fn optIsizeAnd(a: isize?, b: isize?): isize?;
export fn optIsizeXor(a: isize?, b: isize?): isize?;
export fn optIsizeMap(o: isize?, f: (isize) => isize): isize?;
export fn optIsizeMapOr(o: isize?, default_val: isize, f: (isize) => isize): isize;
export fn optIsizeAndThen(o: isize?, f: (isize) => isize?): isize?;
export fn optIsizeFilter(o: isize?, pred: (isize) => bool): isize?;
export fn optIsizeIsSomeAnd(o: isize?, pred: (isize) => bool): bool;
export fn optIsizeZip(a: isize?, b: isize?): [isize, isize]?;
export enum Ordering {
    Less,
    Equal,
    Greater
}

export fn orderingIsEq(o: Ordering): bool;
export fn orderingIsNe(o: Ordering): bool;
export fn orderingIsLt(o: Ordering): bool;
export fn orderingIsLe(o: Ordering): bool;
export fn orderingIsGt(o: Ordering): bool;
export fn orderingIsGe(o: Ordering): bool;
export fn orderingReverse(o: Ordering): Ordering;
export fn orderingThen(a: Ordering, b: Ordering): Ordering;
export fn eqBool(a: bool, b: bool): bool;
export fn neBool(a: bool, b: bool): bool;
export fn cmpBool(a: bool, b: bool): Ordering;
export fn minBool(a: bool, b: bool): bool;
export fn maxBool(a: bool, b: bool): bool;
export fn eqF32(a: f32, b: f32): bool;
export fn neF32(a: f32, b: f32): bool;
export fn minF32(a: f32, b: f32): f32;
export fn maxF32(a: f32, b: f32): f32;
export fn clampF32(v: f32, lo: f32, hi: f32): f32;
export fn eqF64(a: f64, b: f64): bool;
export fn neF64(a: f64, b: f64): bool;
export fn minF64(a: f64, b: f64): f64;
export fn maxF64(a: f64, b: f64): f64;
export fn clampF64(v: f64, lo: f64, hi: f64): f64;
export fn eqBytes(a: &[]u8, b: &[]u8): bool;
export fn neBytes(a: &[]u8, b: &[]u8): bool;
export fn cmpBytes(a: &[]u8, b: &[]u8): Ordering;
export fn ltBytes(a: &[]u8, b: &[]u8): bool;
export fn leBytes(a: &[]u8, b: &[]u8): bool;
export fn gtBytes(a: &[]u8, b: &[]u8): bool;
export fn geBytes(a: &[]u8, b: &[]u8): bool;
export fn minBytes(a: &[]u8, b: &[]u8): &[]u8;
export fn maxBytes(a: &[]u8, b: &[]u8): &[]u8;
export fn eqU8(a: u8, b: u8): bool;
export fn neU8(a: u8, b: u8): bool;
export fn ltU8(a: u8, b: u8): bool;
export fn leU8(a: u8, b: u8): bool;
export fn gtU8(a: u8, b: u8): bool;
export fn geU8(a: u8, b: u8): bool;
export fn cmpU8(a: u8, b: u8): Ordering;
export fn minU8(a: u8, b: u8): u8;
export fn maxU8(a: u8, b: u8): u8;
export fn clampU8(v: u8, lo: u8, hi: u8): u8;
export fn midpointU8(a: u8, b: u8): u8;
export fn eqOptU8(a: u8?, b: u8?): bool;
export fn cmpOptU8(a: u8?, b: u8?): Ordering;
export class CmpWrapperU8 {
    value: u8,
    fn new(v: u8): CmpWrapperU8;
    fn get(): u8;
    fn constEq(other: u8): bool;
    fn constCmp(other: u8): Ordering;
    fn minWith(other: u8): u8;
    fn maxWith(other: u8): u8;
    fn clampBetween(lo: u8, hi: u8): u8;
}

export fn eqU16(a: u16, b: u16): bool;
export fn neU16(a: u16, b: u16): bool;
export fn ltU16(a: u16, b: u16): bool;
export fn leU16(a: u16, b: u16): bool;
export fn gtU16(a: u16, b: u16): bool;
export fn geU16(a: u16, b: u16): bool;
export fn cmpU16(a: u16, b: u16): Ordering;
export fn minU16(a: u16, b: u16): u16;
export fn maxU16(a: u16, b: u16): u16;
export fn clampU16(v: u16, lo: u16, hi: u16): u16;
export fn midpointU16(a: u16, b: u16): u16;
export fn eqOptU16(a: u16?, b: u16?): bool;
export fn cmpOptU16(a: u16?, b: u16?): Ordering;
export class CmpWrapperU16 {
    value: u16,
    fn new(v: u16): CmpWrapperU16;
    fn get(): u16;
    fn constEq(other: u16): bool;
    fn constCmp(other: u16): Ordering;
    fn minWith(other: u16): u16;
    fn maxWith(other: u16): u16;
    fn clampBetween(lo: u16, hi: u16): u16;
}

export fn eqU32(a: u32, b: u32): bool;
export fn neU32(a: u32, b: u32): bool;
export fn ltU32(a: u32, b: u32): bool;
export fn leU32(a: u32, b: u32): bool;
export fn gtU32(a: u32, b: u32): bool;
export fn geU32(a: u32, b: u32): bool;
export fn cmpU32(a: u32, b: u32): Ordering;
export fn minU32(a: u32, b: u32): u32;
export fn maxU32(a: u32, b: u32): u32;
export fn clampU32(v: u32, lo: u32, hi: u32): u32;
export fn midpointU32(a: u32, b: u32): u32;
export fn eqOptU32(a: u32?, b: u32?): bool;
export fn cmpOptU32(a: u32?, b: u32?): Ordering;
export class CmpWrapperU32 {
    value: u32,
    fn new(v: u32): CmpWrapperU32;
    fn get(): u32;
    fn constEq(other: u32): bool;
    fn constCmp(other: u32): Ordering;
    fn minWith(other: u32): u32;
    fn maxWith(other: u32): u32;
    fn clampBetween(lo: u32, hi: u32): u32;
}

export fn eqU64(a: u64, b: u64): bool;
export fn neU64(a: u64, b: u64): bool;
export fn ltU64(a: u64, b: u64): bool;
export fn leU64(a: u64, b: u64): bool;
export fn gtU64(a: u64, b: u64): bool;
export fn geU64(a: u64, b: u64): bool;
export fn cmpU64(a: u64, b: u64): Ordering;
export fn minU64(a: u64, b: u64): u64;
export fn maxU64(a: u64, b: u64): u64;
export fn clampU64(v: u64, lo: u64, hi: u64): u64;
export fn midpointU64(a: u64, b: u64): u64;
export fn eqOptU64(a: u64?, b: u64?): bool;
export fn cmpOptU64(a: u64?, b: u64?): Ordering;
export class CmpWrapperU64 {
    value: u64,
    fn new(v: u64): CmpWrapperU64;
    fn get(): u64;
    fn constEq(other: u64): bool;
    fn constCmp(other: u64): Ordering;
    fn minWith(other: u64): u64;
    fn maxWith(other: u64): u64;
    fn clampBetween(lo: u64, hi: u64): u64;
}

export fn eqUsize(a: usize, b: usize): bool;
export fn neUsize(a: usize, b: usize): bool;
export fn ltUsize(a: usize, b: usize): bool;
export fn leUsize(a: usize, b: usize): bool;
export fn gtUsize(a: usize, b: usize): bool;
export fn geUsize(a: usize, b: usize): bool;
export fn cmpUsize(a: usize, b: usize): Ordering;
export fn minUsize(a: usize, b: usize): usize;
export fn maxUsize(a: usize, b: usize): usize;
export fn clampUsize(v: usize, lo: usize, hi: usize): usize;
export fn midpointUsize(a: usize, b: usize): usize;
export fn eqOptUsize(a: usize?, b: usize?): bool;
export fn cmpOptUsize(a: usize?, b: usize?): Ordering;
export class CmpWrapperUsize {
    value: usize,
    fn new(v: usize): CmpWrapperUsize;
    fn get(): usize;
    fn constEq(other: usize): bool;
    fn constCmp(other: usize): Ordering;
    fn minWith(other: usize): usize;
    fn maxWith(other: usize): usize;
    fn clampBetween(lo: usize, hi: usize): usize;
}

export fn eqI8(a: i8, b: i8): bool;
export fn neI8(a: i8, b: i8): bool;
export fn ltI8(a: i8, b: i8): bool;
export fn leI8(a: i8, b: i8): bool;
export fn gtI8(a: i8, b: i8): bool;
export fn geI8(a: i8, b: i8): bool;
export fn cmpI8(a: i8, b: i8): Ordering;
export fn minI8(a: i8, b: i8): i8;
export fn maxI8(a: i8, b: i8): i8;
export fn clampI8(v: i8, lo: i8, hi: i8): i8;
export fn midpointI8(a: i8, b: i8): i8;
export fn eqOptI8(a: i8?, b: i8?): bool;
export fn cmpOptI8(a: i8?, b: i8?): Ordering;
export class CmpWrapperI8 {
    value: i8,
    fn new(v: i8): CmpWrapperI8;
    fn get(): i8;
    fn constEq(other: i8): bool;
    fn constCmp(other: i8): Ordering;
    fn minWith(other: i8): i8;
    fn maxWith(other: i8): i8;
    fn clampBetween(lo: i8, hi: i8): i8;
}

export fn eqI16(a: i16, b: i16): bool;
export fn neI16(a: i16, b: i16): bool;
export fn ltI16(a: i16, b: i16): bool;
export fn leI16(a: i16, b: i16): bool;
export fn gtI16(a: i16, b: i16): bool;
export fn geI16(a: i16, b: i16): bool;
export fn cmpI16(a: i16, b: i16): Ordering;
export fn minI16(a: i16, b: i16): i16;
export fn maxI16(a: i16, b: i16): i16;
export fn clampI16(v: i16, lo: i16, hi: i16): i16;
export fn midpointI16(a: i16, b: i16): i16;
export fn eqOptI16(a: i16?, b: i16?): bool;
export fn cmpOptI16(a: i16?, b: i16?): Ordering;
export class CmpWrapperI16 {
    value: i16,
    fn new(v: i16): CmpWrapperI16;
    fn get(): i16;
    fn constEq(other: i16): bool;
    fn constCmp(other: i16): Ordering;
    fn minWith(other: i16): i16;
    fn maxWith(other: i16): i16;
    fn clampBetween(lo: i16, hi: i16): i16;
}

export fn eqI32(a: i32, b: i32): bool;
export fn neI32(a: i32, b: i32): bool;
export fn ltI32(a: i32, b: i32): bool;
export fn leI32(a: i32, b: i32): bool;
export fn gtI32(a: i32, b: i32): bool;
export fn geI32(a: i32, b: i32): bool;
export fn cmpI32(a: i32, b: i32): Ordering;
export fn minI32(a: i32, b: i32): i32;
export fn maxI32(a: i32, b: i32): i32;
export fn clampI32(v: i32, lo: i32, hi: i32): i32;
export fn midpointI32(a: i32, b: i32): i32;
export fn eqOptI32(a: i32?, b: i32?): bool;
export fn cmpOptI32(a: i32?, b: i32?): Ordering;
export class CmpWrapperI32 {
    value: i32,
    fn new(v: i32): CmpWrapperI32;
    fn get(): i32;
    fn constEq(other: i32): bool;
    fn constCmp(other: i32): Ordering;
    fn minWith(other: i32): i32;
    fn maxWith(other: i32): i32;
    fn clampBetween(lo: i32, hi: i32): i32;
}

export fn eqI64(a: i64, b: i64): bool;
export fn neI64(a: i64, b: i64): bool;
export fn ltI64(a: i64, b: i64): bool;
export fn leI64(a: i64, b: i64): bool;
export fn gtI64(a: i64, b: i64): bool;
export fn geI64(a: i64, b: i64): bool;
export fn cmpI64(a: i64, b: i64): Ordering;
export fn minI64(a: i64, b: i64): i64;
export fn maxI64(a: i64, b: i64): i64;
export fn clampI64(v: i64, lo: i64, hi: i64): i64;
export fn midpointI64(a: i64, b: i64): i64;
export fn eqOptI64(a: i64?, b: i64?): bool;
export fn cmpOptI64(a: i64?, b: i64?): Ordering;
export class CmpWrapperI64 {
    value: i64,
    fn new(v: i64): CmpWrapperI64;
    fn get(): i64;
    fn constEq(other: i64): bool;
    fn constCmp(other: i64): Ordering;
    fn minWith(other: i64): i64;
    fn maxWith(other: i64): i64;
    fn clampBetween(lo: i64, hi: i64): i64;
}

export fn eqIsize(a: isize, b: isize): bool;
export fn neIsize(a: isize, b: isize): bool;
export fn ltIsize(a: isize, b: isize): bool;
export fn leIsize(a: isize, b: isize): bool;
export fn gtIsize(a: isize, b: isize): bool;
export fn geIsize(a: isize, b: isize): bool;
export fn cmpIsize(a: isize, b: isize): Ordering;
export fn minIsize(a: isize, b: isize): isize;
export fn maxIsize(a: isize, b: isize): isize;
export fn clampIsize(v: isize, lo: isize, hi: isize): isize;
export fn midpointIsize(a: isize, b: isize): isize;
export fn eqOptIsize(a: isize?, b: isize?): bool;
export fn cmpOptIsize(a: isize?, b: isize?): Ordering;
export class CmpWrapperIsize {
    value: isize,
    fn new(v: isize): CmpWrapperIsize;
    fn get(): isize;
    fn constEq(other: isize): bool;
    fn constCmp(other: isize): Ordering;
    fn minWith(other: isize): isize;
    fn maxWith(other: isize): isize;
    fn clampBetween(lo: isize, hi: isize): isize;
}

export class Parser {
    str_data: &[]u8,
    parse_direction: ParseDirection,
    start_offset: usize,
    fn new(s: &[]u8): Parser;
    fn fromStr(s: &[]u8): Parser;
    fn copy(): Parser;
    fn remainder(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn startOffset(): usize;
    fn parseDirection(): ParseDirection;
    fn eq(other: Parser): bool;
    fn cmp(other: Parser): Ordering;
    fn skip(_: auto, byte_count: usize): &mut Parser;
    fn skipBack(_: auto, byte_count: usize): &mut Parser;
    fn trim(_: auto): &mut Parser;
    fn trimStart(_: auto): &mut Parser;
    fn trimEnd(_: auto): &mut Parser;
    fn trimStartMatchesByte(_: auto, b: u8): &mut Parser;
    fn trimEndMatchesByte(_: auto, b: u8): &mut Parser;
    fn stripPrefix(_: auto, prefix: &[]u8): ParseResult<bool>;
    fn stripSuffix(_: auto, suffix: &[]u8): ParseResult<bool>;
    fn split(_: auto, delim: &[]u8): ParseResult<[]const u8>;
    fn splitLast(_: auto, delim: &[]u8): ParseResult<[]const u8>;
    fn splitKeep(_: auto, delim: &[]u8): ParseResult<[]const u8>;
    fn splitOrRemaining(_: auto, delim: &[]u8): &[]u8;
    fn takeIntToken(_: auto, signed: bool, radix: u32): &[]u8;
    fn parseU8(_: auto): ParseResult<u8>;
    fn parseU16(_: auto): ParseResult<u16>;
    fn parseU32(_: auto): ParseResult<u32>;
    fn parseU64(_: auto): ParseResult<u64>;
    fn parseUsize(_: auto): ParseResult<usize>;
    fn parseI8(_: auto): ParseResult<i8>;
    fn parseI16(_: auto): ParseResult<i16>;
    fn parseI32(_: auto): ParseResult<i32>;
    fn parseI64(_: auto): ParseResult<i64>;
    fn parseIsize(_: auto): ParseResult<isize>;
    fn parseU8Radix(_: auto, radix: u32): ParseResult<u8>;
    fn parseU16Radix(_: auto, radix: u32): ParseResult<u16>;
    fn parseU32Radix(_: auto, radix: u32): ParseResult<u32>;
    fn parseU64Radix(_: auto, radix: u32): ParseResult<u64>;
    fn parseUsizeRadix(_: auto, radix: u32): ParseResult<usize>;
    fn parseI8Radix(_: auto, radix: u32): ParseResult<i8>;
    fn parseI16Radix(_: auto, radix: u32): ParseResult<i16>;
    fn parseI32Radix(_: auto, radix: u32): ParseResult<i32>;
    fn parseI64Radix(_: auto, radix: u32): ParseResult<i64>;
    fn parseIsizeRadix(_: auto, radix: u32): ParseResult<isize>;
    fn parseBool(_: auto): ParseResult<bool>;
    fn parseIdent(_: auto): ParseResult<[]const u8>;
}

export class ParserBookmark {
    saved_str: &[]u8,
    saved_offset: usize,
    saved_dir: ParseDirection,
    fn capture(p: Parser): ParserBookmark;
    fn restore(p: &mut Parser);
}

export class KvPair {
    key: &[]u8,
    val: &[]u8,
}

export fn parseKvPair(p: &mut Parser, sep: &[]u8): ParseResult<KvPair>;
export fn sliceEqStrs(a: &[]&[]u8, b: &[]&[]u8): bool;
export fn sliceCmpStrs(a: &[]&[]u8, b: &[]&[]u8): Ordering;
export fn sliceFindStr(s: &[]&[]u8, target: &[]u8): usize?;
export fn sliceContainsStr(s: &[]&[]u8, target: &[]u8): bool;
export fn sliceIsSortedStrs(s: &[]&[]u8): bool;
export fn parseDelimitedU8(src: &[]u8, delim: &[]u8): ParseResult<ParsedVecU8>;
export fn parseDelimitedRadixU8(src: &[]u8, delim: &[]u8, radix: u32): ParseResult<ParsedVecU8>;
export fn parseWithPrefixU8(src: &[]u8, prefix: &[]u8): ParseResult<u8>;
export fn parseBracketedListU8(src: &[]u8): ParseResult<ParsedVecU8>;
export fn parsePairU8(src: &[]u8, sep: &[]u8): ParseResult<[u8, u8]>;
export fn parseTripleU8(src: &[]u8, sep: &[]u8): ParseResult<[u8, u8, u8]>;
export fn parseRangeExprU8(src: &[]u8): ParseResult<[u8, u8]>;
export fn parseDelimitedU16(src: &[]u8, delim: &[]u8): ParseResult<ParsedVecU16>;
export fn parseDelimitedRadixU16(src: &[]u8, delim: &[]u8, radix: u32): ParseResult<ParsedVecU16>;
export fn parseWithPrefixU16(src: &[]u8, prefix: &[]u8): ParseResult<u16>;
export fn parseBracketedListU16(src: &[]u8): ParseResult<ParsedVecU16>;
export fn parsePairU16(src: &[]u8, sep: &[]u8): ParseResult<[u16, u16]>;
export fn parseTripleU16(src: &[]u8, sep: &[]u8): ParseResult<[u16, u16, u16]>;
export fn parseRangeExprU16(src: &[]u8): ParseResult<[u16, u16]>;
export fn parseDelimitedU32(src: &[]u8, delim: &[]u8): ParseResult<ParsedVecU32>;
export fn parseDelimitedRadixU32(src: &[]u8, delim: &[]u8, radix: u32): ParseResult<ParsedVecU32>;
export fn parseWithPrefixU32(src: &[]u8, prefix: &[]u8): ParseResult<u32>;
export fn parseBracketedListU32(src: &[]u8): ParseResult<ParsedVecU32>;
export fn parsePairU32(src: &[]u8, sep: &[]u8): ParseResult<[u32, u32]>;
export fn parseTripleU32(src: &[]u8, sep: &[]u8): ParseResult<[u32, u32, u32]>;
export fn parseRangeExprU32(src: &[]u8): ParseResult<[u32, u32]>;
export fn parseDelimitedU64(src: &[]u8, delim: &[]u8): ParseResult<ParsedVecU64>;
export fn parseDelimitedRadixU64(src: &[]u8, delim: &[]u8, radix: u32): ParseResult<ParsedVecU64>;
export fn parseWithPrefixU64(src: &[]u8, prefix: &[]u8): ParseResult<u64>;
export fn parseBracketedListU64(src: &[]u8): ParseResult<ParsedVecU64>;
export fn parsePairU64(src: &[]u8, sep: &[]u8): ParseResult<[u64, u64]>;
export fn parseTripleU64(src: &[]u8, sep: &[]u8): ParseResult<[u64, u64, u64]>;
export fn parseRangeExprU64(src: &[]u8): ParseResult<[u64, u64]>;
export fn parseDelimitedUsize(src: &[]u8, delim: &[]u8): ParseResult<ParsedVecUsize>;
export fn parseDelimitedRadixUsize(src: &[]u8, delim: &[]u8, radix: u32): ParseResult<ParsedVecUsize>;
export fn parseWithPrefixUsize(src: &[]u8, prefix: &[]u8): ParseResult<usize>;
export fn parseBracketedListUsize(src: &[]u8): ParseResult<ParsedVecUsize>;
export fn parsePairUsize(src: &[]u8, sep: &[]u8): ParseResult<[usize, usize]>;
export fn parseTripleUsize(src: &[]u8, sep: &[]u8): ParseResult<[usize, usize, usize]>;
export fn parseRangeExprUsize(src: &[]u8): ParseResult<[usize, usize]>;
export fn parseDelimitedI8(src: &[]u8, delim: &[]u8): ParseResult<ParsedVecI8>;
export fn parseDelimitedRadixI8(src: &[]u8, delim: &[]u8, radix: u32): ParseResult<ParsedVecI8>;
export fn parseWithPrefixI8(src: &[]u8, prefix: &[]u8): ParseResult<i8>;
export fn parseBracketedListI8(src: &[]u8): ParseResult<ParsedVecI8>;
export fn parsePairI8(src: &[]u8, sep: &[]u8): ParseResult<[i8, i8]>;
export fn parseTripleI8(src: &[]u8, sep: &[]u8): ParseResult<[i8, i8, i8]>;
export fn parseRangeExprI8(src: &[]u8): ParseResult<[i8, i8]>;
export fn parseDelimitedI16(src: &[]u8, delim: &[]u8): ParseResult<ParsedVecI16>;
export fn parseDelimitedRadixI16(src: &[]u8, delim: &[]u8, radix: u32): ParseResult<ParsedVecI16>;
export fn parseWithPrefixI16(src: &[]u8, prefix: &[]u8): ParseResult<i16>;
export fn parseBracketedListI16(src: &[]u8): ParseResult<ParsedVecI16>;
export fn parsePairI16(src: &[]u8, sep: &[]u8): ParseResult<[i16, i16]>;
export fn parseTripleI16(src: &[]u8, sep: &[]u8): ParseResult<[i16, i16, i16]>;
export fn parseRangeExprI16(src: &[]u8): ParseResult<[i16, i16]>;
export fn parseDelimitedI32(src: &[]u8, delim: &[]u8): ParseResult<ParsedVecI32>;
export fn parseDelimitedRadixI32(src: &[]u8, delim: &[]u8, radix: u32): ParseResult<ParsedVecI32>;
export fn parseWithPrefixI32(src: &[]u8, prefix: &[]u8): ParseResult<i32>;
export fn parseBracketedListI32(src: &[]u8): ParseResult<ParsedVecI32>;
export fn parsePairI32(src: &[]u8, sep: &[]u8): ParseResult<[i32, i32]>;
export fn parseTripleI32(src: &[]u8, sep: &[]u8): ParseResult<[i32, i32, i32]>;
export fn parseRangeExprI32(src: &[]u8): ParseResult<[i32, i32]>;
export fn parseDelimitedI64(src: &[]u8, delim: &[]u8): ParseResult<ParsedVecI64>;
export fn parseDelimitedRadixI64(src: &[]u8, delim: &[]u8, radix: u32): ParseResult<ParsedVecI64>;
export fn parseWithPrefixI64(src: &[]u8, prefix: &[]u8): ParseResult<i64>;
export fn parseBracketedListI64(src: &[]u8): ParseResult<ParsedVecI64>;
export fn parsePairI64(src: &[]u8, sep: &[]u8): ParseResult<[i64, i64]>;
export fn parseTripleI64(src: &[]u8, sep: &[]u8): ParseResult<[i64, i64, i64]>;
export fn parseRangeExprI64(src: &[]u8): ParseResult<[i64, i64]>;
export fn parseDelimitedIsize(src: &[]u8, delim: &[]u8): ParseResult<ParsedVecIsize>;
export fn parseDelimitedRadixIsize(src: &[]u8, delim: &[]u8, radix: u32): ParseResult<ParsedVecIsize>;
export fn parseWithPrefixIsize(src: &[]u8, prefix: &[]u8): ParseResult<isize>;
export fn parseBracketedListIsize(src: &[]u8): ParseResult<ParsedVecIsize>;
export fn parsePairIsize(src: &[]u8, sep: &[]u8): ParseResult<[isize, isize]>;
export fn parseTripleIsize(src: &[]u8, sep: &[]u8): ParseResult<[isize, isize, isize]>;
export fn parseRangeExprIsize(src: &[]u8): ParseResult<[isize, isize]>;
export enum ParseDirection {
    FromStart,
    FromEnd
}

export enum ParseErrorKind {
    ParseInteger,
    ParseBool,
    DelimiterNotFound,
    Strip,
    SplitExhausted,
    InvalidRadix,
    EmptyInput,
    Overflow,
    InvalidDigit,
    Other
}

export class ParseError {
    kind: ParseErrorKind,
    offset: usize,
    direction: ParseDirection,
    message: &[]u8,
    fn new(kind: ParseErrorKind, offset: usize, direction: ParseDirection, msg: &[]u8): ParseError;
    fn parseInteger(offset: usize, msg: &[]u8): ParseError;
    fn parseBool(offset: usize): ParseError;
    fn stripFailed(offset: usize, dir: ParseDirection): ParseError;
    fn delimiterNotFound(offset: usize): ParseError;
    fn overflow(offset: usize): ParseError;
    fn emptyInput(offset: usize): ParseError;
    fn errorOffset(): usize;
    fn errorDirection(): ParseDirection;
    fn errorKind(): ParseErrorKind;
}

export class ParseResult {
    ok: bool,
    value: T,
    err: ParseError,
    fn success(v: T): ParseResult<T>;
    fn fail(e: ParseError): ParseResult<T>;
    fn isOk(): bool;
    fn isErr(): bool;
    fn unwrapOr(fallback: T): T;
}

export fn digitValue(c: u8): u8?;
export fn parseBool(s: &[]u8): ParseResult<bool>;
export fn parseU8Radix(s: &[]u8, radix: u32): ParseResult<u8>;
export fn parseU8(s: &[]u8): ParseResult<u8>;
export fn parseU8Hex(s: &[]u8): ParseResult<u8>;
export fn parseU8Bin(s: &[]u8): ParseResult<u8>;
export fn parseU8Oct(s: &[]u8): ParseResult<u8>;
export fn parseU16Radix(s: &[]u8, radix: u32): ParseResult<u16>;
export fn parseU16(s: &[]u8): ParseResult<u16>;
export fn parseU16Hex(s: &[]u8): ParseResult<u16>;
export fn parseU16Bin(s: &[]u8): ParseResult<u16>;
export fn parseU16Oct(s: &[]u8): ParseResult<u16>;
export fn parseU32Radix(s: &[]u8, radix: u32): ParseResult<u32>;
export fn parseU32(s: &[]u8): ParseResult<u32>;
export fn parseU32Hex(s: &[]u8): ParseResult<u32>;
export fn parseU32Bin(s: &[]u8): ParseResult<u32>;
export fn parseU32Oct(s: &[]u8): ParseResult<u32>;
export fn parseU64Radix(s: &[]u8, radix: u32): ParseResult<u64>;
export fn parseU64(s: &[]u8): ParseResult<u64>;
export fn parseU64Hex(s: &[]u8): ParseResult<u64>;
export fn parseU64Bin(s: &[]u8): ParseResult<u64>;
export fn parseU64Oct(s: &[]u8): ParseResult<u64>;
export fn parseUsizeRadix(s: &[]u8, radix: u32): ParseResult<usize>;
export fn parseUsize(s: &[]u8): ParseResult<usize>;
export fn parseUsizeHex(s: &[]u8): ParseResult<usize>;
export fn parseUsizeBin(s: &[]u8): ParseResult<usize>;
export fn parseUsizeOct(s: &[]u8): ParseResult<usize>;
export fn parseI8Radix(s: &[]u8, radix: u32): ParseResult<i8>;
export fn parseI8(s: &[]u8): ParseResult<i8>;
export fn parseI8Hex(s: &[]u8): ParseResult<i8>;
export fn parseI8Bin(s: &[]u8): ParseResult<i8>;
export fn parseI8Oct(s: &[]u8): ParseResult<i8>;
export fn parseI16Radix(s: &[]u8, radix: u32): ParseResult<i16>;
export fn parseI16(s: &[]u8): ParseResult<i16>;
export fn parseI16Hex(s: &[]u8): ParseResult<i16>;
export fn parseI16Bin(s: &[]u8): ParseResult<i16>;
export fn parseI16Oct(s: &[]u8): ParseResult<i16>;
export fn parseI32Radix(s: &[]u8, radix: u32): ParseResult<i32>;
export fn parseI32(s: &[]u8): ParseResult<i32>;
export fn parseI32Hex(s: &[]u8): ParseResult<i32>;
export fn parseI32Bin(s: &[]u8): ParseResult<i32>;
export fn parseI32Oct(s: &[]u8): ParseResult<i32>;
export fn parseI64Radix(s: &[]u8, radix: u32): ParseResult<i64>;
export fn parseI64(s: &[]u8): ParseResult<i64>;
export fn parseI64Hex(s: &[]u8): ParseResult<i64>;
export fn parseI64Bin(s: &[]u8): ParseResult<i64>;
export fn parseI64Oct(s: &[]u8): ParseResult<i64>;
export fn parseIsizeRadix(s: &[]u8, radix: u32): ParseResult<isize>;
export fn parseIsize(s: &[]u8): ParseResult<isize>;
export fn parseIsizeHex(s: &[]u8): ParseResult<isize>;
export fn parseIsizeBin(s: &[]u8): ParseResult<isize>;
export fn parseIsizeOct(s: &[]u8): ParseResult<isize>;
export class RangeU8 {
    start: u8,
    end: u8,
    fn new(start: u8, end: u8): RangeU8;
    fn isEmpty(): bool;
    fn contains(v: u8): bool;
    fn len(): usize;
    fn eq(other: RangeU8): bool;
    fn cmp(other: RangeU8): Ordering;
    fn next(_: auto): u8?;
    fn nextBack(_: auto): u8?;
    fn nth(_: auto, n: usize): u8?;
    fn sum(): i64;
}

export class RangeInclusiveU8 {
    start: u8,
    end: u8,
    exhausted: bool,
    fn new(start: u8, end: u8): RangeInclusiveU8;
    fn isEmpty(): bool;
    fn contains(v: u8): bool;
    fn len(): usize;
    fn eq(other: RangeInclusiveU8): bool;
    fn next(_: auto): u8?;
    fn nextBack(_: auto): u8?;
}

export class RangeFromU8 {
    start: u8,
    fn new(start: u8): RangeFromU8;
    fn contains(v: u8): bool;
    fn next(_: auto): u8;
}

export class RangeToU8 {
    end: u8,
    fn new(end: u8): RangeToU8;
    fn contains(v: u8): bool;
}

export class RangeU16 {
    start: u16,
    end: u16,
    fn new(start: u16, end: u16): RangeU16;
    fn isEmpty(): bool;
    fn contains(v: u16): bool;
    fn len(): usize;
    fn eq(other: RangeU16): bool;
    fn cmp(other: RangeU16): Ordering;
    fn next(_: auto): u16?;
    fn nextBack(_: auto): u16?;
    fn nth(_: auto, n: usize): u16?;
    fn sum(): i64;
}

export class RangeInclusiveU16 {
    start: u16,
    end: u16,
    exhausted: bool,
    fn new(start: u16, end: u16): RangeInclusiveU16;
    fn isEmpty(): bool;
    fn contains(v: u16): bool;
    fn len(): usize;
    fn eq(other: RangeInclusiveU16): bool;
    fn next(_: auto): u16?;
    fn nextBack(_: auto): u16?;
}

export class RangeFromU16 {
    start: u16,
    fn new(start: u16): RangeFromU16;
    fn contains(v: u16): bool;
    fn next(_: auto): u16;
}

export class RangeToU16 {
    end: u16,
    fn new(end: u16): RangeToU16;
    fn contains(v: u16): bool;
}

export class RangeU32 {
    start: u32,
    end: u32,
    fn new(start: u32, end: u32): RangeU32;
    fn isEmpty(): bool;
    fn contains(v: u32): bool;
    fn len(): usize;
    fn eq(other: RangeU32): bool;
    fn cmp(other: RangeU32): Ordering;
    fn next(_: auto): u32?;
    fn nextBack(_: auto): u32?;
    fn nth(_: auto, n: usize): u32?;
    fn sum(): i64;
}

export class RangeInclusiveU32 {
    start: u32,
    end: u32,
    exhausted: bool,
    fn new(start: u32, end: u32): RangeInclusiveU32;
    fn isEmpty(): bool;
    fn contains(v: u32): bool;
    fn len(): usize;
    fn eq(other: RangeInclusiveU32): bool;
    fn next(_: auto): u32?;
    fn nextBack(_: auto): u32?;
}

export class RangeFromU32 {
    start: u32,
    fn new(start: u32): RangeFromU32;
    fn contains(v: u32): bool;
    fn next(_: auto): u32;
}

export class RangeToU32 {
    end: u32,
    fn new(end: u32): RangeToU32;
    fn contains(v: u32): bool;
}

export class RangeU64 {
    start: u64,
    end: u64,
    fn new(start: u64, end: u64): RangeU64;
    fn isEmpty(): bool;
    fn contains(v: u64): bool;
    fn len(): usize;
    fn eq(other: RangeU64): bool;
    fn cmp(other: RangeU64): Ordering;
    fn next(_: auto): u64?;
    fn nextBack(_: auto): u64?;
    fn nth(_: auto, n: usize): u64?;
    fn sum(): i64;
}

export class RangeInclusiveU64 {
    start: u64,
    end: u64,
    exhausted: bool,
    fn new(start: u64, end: u64): RangeInclusiveU64;
    fn isEmpty(): bool;
    fn contains(v: u64): bool;
    fn len(): usize;
    fn eq(other: RangeInclusiveU64): bool;
    fn next(_: auto): u64?;
    fn nextBack(_: auto): u64?;
}

export class RangeFromU64 {
    start: u64,
    fn new(start: u64): RangeFromU64;
    fn contains(v: u64): bool;
    fn next(_: auto): u64;
}

export class RangeToU64 {
    end: u64,
    fn new(end: u64): RangeToU64;
    fn contains(v: u64): bool;
}

export class RangeUsize {
    start: usize,
    end: usize,
    fn new(start: usize, end: usize): RangeUsize;
    fn isEmpty(): bool;
    fn contains(v: usize): bool;
    fn len(): usize;
    fn eq(other: RangeUsize): bool;
    fn cmp(other: RangeUsize): Ordering;
    fn next(_: auto): usize?;
    fn nextBack(_: auto): usize?;
    fn nth(_: auto, n: usize): usize?;
    fn sum(): i64;
}

export class RangeInclusiveUsize {
    start: usize,
    end: usize,
    exhausted: bool,
    fn new(start: usize, end: usize): RangeInclusiveUsize;
    fn isEmpty(): bool;
    fn contains(v: usize): bool;
    fn len(): usize;
    fn eq(other: RangeInclusiveUsize): bool;
    fn next(_: auto): usize?;
    fn nextBack(_: auto): usize?;
}

export class RangeFromUsize {
    start: usize,
    fn new(start: usize): RangeFromUsize;
    fn contains(v: usize): bool;
    fn next(_: auto): usize;
}

export class RangeToUsize {
    end: usize,
    fn new(end: usize): RangeToUsize;
    fn contains(v: usize): bool;
}

export class RangeI8 {
    start: i8,
    end: i8,
    fn new(start: i8, end: i8): RangeI8;
    fn isEmpty(): bool;
    fn contains(v: i8): bool;
    fn len(): usize;
    fn eq(other: RangeI8): bool;
    fn cmp(other: RangeI8): Ordering;
    fn next(_: auto): i8?;
    fn nextBack(_: auto): i8?;
    fn nth(_: auto, n: usize): i8?;
    fn sum(): i64;
}

export class RangeInclusiveI8 {
    start: i8,
    end: i8,
    exhausted: bool,
    fn new(start: i8, end: i8): RangeInclusiveI8;
    fn isEmpty(): bool;
    fn contains(v: i8): bool;
    fn len(): usize;
    fn eq(other: RangeInclusiveI8): bool;
    fn next(_: auto): i8?;
    fn nextBack(_: auto): i8?;
}

export class RangeFromI8 {
    start: i8,
    fn new(start: i8): RangeFromI8;
    fn contains(v: i8): bool;
    fn next(_: auto): i8;
}

export class RangeToI8 {
    end: i8,
    fn new(end: i8): RangeToI8;
    fn contains(v: i8): bool;
}

export class RangeI16 {
    start: i16,
    end: i16,
    fn new(start: i16, end: i16): RangeI16;
    fn isEmpty(): bool;
    fn contains(v: i16): bool;
    fn len(): usize;
    fn eq(other: RangeI16): bool;
    fn cmp(other: RangeI16): Ordering;
    fn next(_: auto): i16?;
    fn nextBack(_: auto): i16?;
    fn nth(_: auto, n: usize): i16?;
    fn sum(): i64;
}

export class RangeInclusiveI16 {
    start: i16,
    end: i16,
    exhausted: bool,
    fn new(start: i16, end: i16): RangeInclusiveI16;
    fn isEmpty(): bool;
    fn contains(v: i16): bool;
    fn len(): usize;
    fn eq(other: RangeInclusiveI16): bool;
    fn next(_: auto): i16?;
    fn nextBack(_: auto): i16?;
}

export class RangeFromI16 {
    start: i16,
    fn new(start: i16): RangeFromI16;
    fn contains(v: i16): bool;
    fn next(_: auto): i16;
}

export class RangeToI16 {
    end: i16,
    fn new(end: i16): RangeToI16;
    fn contains(v: i16): bool;
}

export class RangeI32 {
    start: i32,
    end: i32,
    fn new(start: i32, end: i32): RangeI32;
    fn isEmpty(): bool;
    fn contains(v: i32): bool;
    fn len(): usize;
    fn eq(other: RangeI32): bool;
    fn cmp(other: RangeI32): Ordering;
    fn next(_: auto): i32?;
    fn nextBack(_: auto): i32?;
    fn nth(_: auto, n: usize): i32?;
    fn sum(): i64;
}

export class RangeInclusiveI32 {
    start: i32,
    end: i32,
    exhausted: bool,
    fn new(start: i32, end: i32): RangeInclusiveI32;
    fn isEmpty(): bool;
    fn contains(v: i32): bool;
    fn len(): usize;
    fn eq(other: RangeInclusiveI32): bool;
    fn next(_: auto): i32?;
    fn nextBack(_: auto): i32?;
}

export class RangeFromI32 {
    start: i32,
    fn new(start: i32): RangeFromI32;
    fn contains(v: i32): bool;
    fn next(_: auto): i32;
}

export class RangeToI32 {
    end: i32,
    fn new(end: i32): RangeToI32;
    fn contains(v: i32): bool;
}

export class RangeI64 {
    start: i64,
    end: i64,
    fn new(start: i64, end: i64): RangeI64;
    fn isEmpty(): bool;
    fn contains(v: i64): bool;
    fn len(): usize;
    fn eq(other: RangeI64): bool;
    fn cmp(other: RangeI64): Ordering;
    fn next(_: auto): i64?;
    fn nextBack(_: auto): i64?;
    fn nth(_: auto, n: usize): i64?;
    fn sum(): i64;
}

export class RangeInclusiveI64 {
    start: i64,
    end: i64,
    exhausted: bool,
    fn new(start: i64, end: i64): RangeInclusiveI64;
    fn isEmpty(): bool;
    fn contains(v: i64): bool;
    fn len(): usize;
    fn eq(other: RangeInclusiveI64): bool;
    fn next(_: auto): i64?;
    fn nextBack(_: auto): i64?;
}

export class RangeFromI64 {
    start: i64,
    fn new(start: i64): RangeFromI64;
    fn contains(v: i64): bool;
    fn next(_: auto): i64;
}

export class RangeToI64 {
    end: i64,
    fn new(end: i64): RangeToI64;
    fn contains(v: i64): bool;
}

export class RangeIsize {
    start: isize,
    end: isize,
    fn new(start: isize, end: isize): RangeIsize;
    fn isEmpty(): bool;
    fn contains(v: isize): bool;
    fn len(): usize;
    fn eq(other: RangeIsize): bool;
    fn cmp(other: RangeIsize): Ordering;
    fn next(_: auto): isize?;
    fn nextBack(_: auto): isize?;
    fn nth(_: auto, n: usize): isize?;
    fn sum(): i64;
}

export class RangeInclusiveIsize {
    start: isize,
    end: isize,
    exhausted: bool,
    fn new(start: isize, end: isize): RangeInclusiveIsize;
    fn isEmpty(): bool;
    fn contains(v: isize): bool;
    fn len(): usize;
    fn eq(other: RangeInclusiveIsize): bool;
    fn next(_: auto): isize?;
    fn nextBack(_: auto): isize?;
}

export class RangeFromIsize {
    start: isize,
    fn new(start: isize): RangeFromIsize;
    fn contains(v: isize): bool;
    fn next(_: auto): isize;
}

export class RangeToIsize {
    end: isize,
    fn new(end: isize): RangeToIsize;
    fn contains(v: isize): bool;
}

export class KonstResult {
    is_ok: bool,
    ok_val: T,
    err_val: E,
    fn ok(v: T): KonstResult<T, E>;
    fn err(e: E): KonstResult<T, E>;
    fn isOk(): bool;
    fn isErr(): bool;
    fn okOpt(): T?;
    fn errOpt(): E?;
    fn unwrapOr(default_val: T): T;
    fn unwrapErrOr(default_err: E): E;
    fn orRes(other: KonstResult<T, E>): KonstResult<T, E>;
    fn andRes(other: KonstResult<T, E>): KonstResult<T, E>;
}

export fn resU8Ok(v: u8): ResU8;
export fn resU8Err(msg: &[]u8): ResU8;
export fn resU8Map(r: ResU8, f: (u8) => u8): ResU8;
export fn resU8MapOr(r: ResU8, fallback: u8, f: (u8) => u8): u8;
export fn resU8AndThen(r: ResU8, f: (u8) => ResU8): ResU8;
export fn resU8OrElse(r: ResU8, f: (&[]u8) => ResU8): ResU8;
export fn resU8IsOkAnd(r: ResU8, pred: (u8) => bool): bool;
export fn resU16Ok(v: u16): ResU16;
export fn resU16Err(msg: &[]u8): ResU16;
export fn resU16Map(r: ResU16, f: (u16) => u16): ResU16;
export fn resU16MapOr(r: ResU16, fallback: u16, f: (u16) => u16): u16;
export fn resU16AndThen(r: ResU16, f: (u16) => ResU16): ResU16;
export fn resU16OrElse(r: ResU16, f: (&[]u8) => ResU16): ResU16;
export fn resU16IsOkAnd(r: ResU16, pred: (u16) => bool): bool;
export fn resU32Ok(v: u32): ResU32;
export fn resU32Err(msg: &[]u8): ResU32;
export fn resU32Map(r: ResU32, f: (u32) => u32): ResU32;
export fn resU32MapOr(r: ResU32, fallback: u32, f: (u32) => u32): u32;
export fn resU32AndThen(r: ResU32, f: (u32) => ResU32): ResU32;
export fn resU32OrElse(r: ResU32, f: (&[]u8) => ResU32): ResU32;
export fn resU32IsOkAnd(r: ResU32, pred: (u32) => bool): bool;
export fn resU64Ok(v: u64): ResU64;
export fn resU64Err(msg: &[]u8): ResU64;
export fn resU64Map(r: ResU64, f: (u64) => u64): ResU64;
export fn resU64MapOr(r: ResU64, fallback: u64, f: (u64) => u64): u64;
export fn resU64AndThen(r: ResU64, f: (u64) => ResU64): ResU64;
export fn resU64OrElse(r: ResU64, f: (&[]u8) => ResU64): ResU64;
export fn resU64IsOkAnd(r: ResU64, pred: (u64) => bool): bool;
export fn resUsizeOk(v: usize): ResUsize;
export fn resUsizeErr(msg: &[]u8): ResUsize;
export fn resUsizeMap(r: ResUsize, f: (usize) => usize): ResUsize;
export fn resUsizeMapOr(r: ResUsize, fallback: usize, f: (usize) => usize): usize;
export fn resUsizeAndThen(r: ResUsize, f: (usize) => ResUsize): ResUsize;
export fn resUsizeOrElse(r: ResUsize, f: (&[]u8) => ResUsize): ResUsize;
export fn resUsizeIsOkAnd(r: ResUsize, pred: (usize) => bool): bool;
export fn resI8Ok(v: i8): ResI8;
export fn resI8Err(msg: &[]u8): ResI8;
export fn resI8Map(r: ResI8, f: (i8) => i8): ResI8;
export fn resI8MapOr(r: ResI8, fallback: i8, f: (i8) => i8): i8;
export fn resI8AndThen(r: ResI8, f: (i8) => ResI8): ResI8;
export fn resI8OrElse(r: ResI8, f: (&[]u8) => ResI8): ResI8;
export fn resI8IsOkAnd(r: ResI8, pred: (i8) => bool): bool;
export fn resI16Ok(v: i16): ResI16;
export fn resI16Err(msg: &[]u8): ResI16;
export fn resI16Map(r: ResI16, f: (i16) => i16): ResI16;
export fn resI16MapOr(r: ResI16, fallback: i16, f: (i16) => i16): i16;
export fn resI16AndThen(r: ResI16, f: (i16) => ResI16): ResI16;
export fn resI16OrElse(r: ResI16, f: (&[]u8) => ResI16): ResI16;
export fn resI16IsOkAnd(r: ResI16, pred: (i16) => bool): bool;
export fn resI32Ok(v: i32): ResI32;
export fn resI32Err(msg: &[]u8): ResI32;
export fn resI32Map(r: ResI32, f: (i32) => i32): ResI32;
export fn resI32MapOr(r: ResI32, fallback: i32, f: (i32) => i32): i32;
export fn resI32AndThen(r: ResI32, f: (i32) => ResI32): ResI32;
export fn resI32OrElse(r: ResI32, f: (&[]u8) => ResI32): ResI32;
export fn resI32IsOkAnd(r: ResI32, pred: (i32) => bool): bool;
export fn resI64Ok(v: i64): ResI64;
export fn resI64Err(msg: &[]u8): ResI64;
export fn resI64Map(r: ResI64, f: (i64) => i64): ResI64;
export fn resI64MapOr(r: ResI64, fallback: i64, f: (i64) => i64): i64;
export fn resI64AndThen(r: ResI64, f: (i64) => ResI64): ResI64;
export fn resI64OrElse(r: ResI64, f: (&[]u8) => ResI64): ResI64;
export fn resI64IsOkAnd(r: ResI64, pred: (i64) => bool): bool;
export fn resIsizeOk(v: isize): ResIsize;
export fn resIsizeErr(msg: &[]u8): ResIsize;
export fn resIsizeMap(r: ResIsize, f: (isize) => isize): ResIsize;
export fn resIsizeMapOr(r: ResIsize, fallback: isize, f: (isize) => isize): isize;
export fn resIsizeAndThen(r: ResIsize, f: (isize) => ResIsize): ResIsize;
export fn resIsizeOrElse(r: ResIsize, f: (&[]u8) => ResIsize): ResIsize;
export fn resIsizeIsOkAnd(r: ResIsize, pred: (isize) => bool): bool;
export class RChunksI8 {
    rem: &[]i8,
    chunk_size: usize,
    fn new(slice: &[]i8, size: usize): RChunksI8;
    fn next(_: auto): (&[]i8)?;
    fn remaining(): usize;
}

export class RChunksExactI8 {
    rem: &[]i8,
    remainder_slice: &[]i8,
    chunk_size: usize,
    fn new(slice: &[]i8, size: usize): RChunksExactI8;
    fn remainder(): &[]i8;
    fn next(_: auto): (&[]i8)?;
}

export class SliceSplitI8 {
    rem: &[]i8,
    sep: i8,
    finished: bool,
    fn new(slice: &[]i8, sep: i8): SliceSplitI8;
    fn next(_: auto): (&[]i8)?;
}

export class SliceRSplitI8 {
    rem: &[]i8,
    sep: i8,
    finished: bool,
    fn new(slice: &[]i8, sep: i8): SliceRSplitI8;
    fn next(_: auto): (&[]i8)?;
}

export class SliceSplitNI8 {
    rem: &[]i8,
    sep: i8,
    remaining_splits: usize,
    fn new(slice: &[]i8, sep: i8, max_parts: usize): SliceSplitNI8;
    fn next(_: auto): (&[]i8)?;
}

export class SliceSplitOffI8 {
    rem: &[]i8,
    fn new(slice: &[]i8): SliceSplitOffI8;
    fn splitOffFirst(_: auto): i8?;
    fn splitOffLast(_: auto): i8?;
    fn splitOffPrefix(_: auto, n: usize): (&[]i8)?;
    fn splitOffSuffix(_: auto, n: usize): (&[]i8)?;
    fn remaining(): &[]i8;
}

export fn sliceIsSortedDescI8(s: &[]i8): bool;
export fn sliceIsStrictlySortedI8(s: &[]i8): bool;
export fn sliceCountEqI8(s: &[]i8, target: i8): usize;
export fn sliceLowerBoundI8(s: &[]i8, target: i8): usize;
export fn sliceUpperBoundI8(s: &[]i8, target: i8): usize;
export fn slicePartitionPointI8(s: &[]i8, pred: (i8) => bool): usize;
export fn sliceRotateLeftCopyI8(s: &[]i8, mid: usize): []i8;
export fn sliceRotateRightCopyI8(s: &[]i8, k_raw: usize): []i8;
export fn sliceSortCopyI8(s: &[]i8): []i8;
export fn sliceUniqueCopyI8(s: &[]i8): []i8;
export class RChunksI16 {
    rem: &[]i16,
    chunk_size: usize,
    fn new(slice: &[]i16, size: usize): RChunksI16;
    fn next(_: auto): (&[]i16)?;
    fn remaining(): usize;
}

export class RChunksExactI16 {
    rem: &[]i16,
    remainder_slice: &[]i16,
    chunk_size: usize,
    fn new(slice: &[]i16, size: usize): RChunksExactI16;
    fn remainder(): &[]i16;
    fn next(_: auto): (&[]i16)?;
}

export class SliceSplitI16 {
    rem: &[]i16,
    sep: i16,
    finished: bool,
    fn new(slice: &[]i16, sep: i16): SliceSplitI16;
    fn next(_: auto): (&[]i16)?;
}

export class SliceRSplitI16 {
    rem: &[]i16,
    sep: i16,
    finished: bool,
    fn new(slice: &[]i16, sep: i16): SliceRSplitI16;
    fn next(_: auto): (&[]i16)?;
}

export class SliceSplitNI16 {
    rem: &[]i16,
    sep: i16,
    remaining_splits: usize,
    fn new(slice: &[]i16, sep: i16, max_parts: usize): SliceSplitNI16;
    fn next(_: auto): (&[]i16)?;
}

export class SliceSplitOffI16 {
    rem: &[]i16,
    fn new(slice: &[]i16): SliceSplitOffI16;
    fn splitOffFirst(_: auto): i16?;
    fn splitOffLast(_: auto): i16?;
    fn splitOffPrefix(_: auto, n: usize): (&[]i16)?;
    fn splitOffSuffix(_: auto, n: usize): (&[]i16)?;
    fn remaining(): &[]i16;
}

export fn sliceIsSortedDescI16(s: &[]i16): bool;
export fn sliceIsStrictlySortedI16(s: &[]i16): bool;
export fn sliceCountEqI16(s: &[]i16, target: i16): usize;
export fn sliceLowerBoundI16(s: &[]i16, target: i16): usize;
export fn sliceUpperBoundI16(s: &[]i16, target: i16): usize;
export fn slicePartitionPointI16(s: &[]i16, pred: (i16) => bool): usize;
export fn sliceRotateLeftCopyI16(s: &[]i16, mid: usize): []i16;
export fn sliceRotateRightCopyI16(s: &[]i16, k_raw: usize): []i16;
export fn sliceSortCopyI16(s: &[]i16): []i16;
export fn sliceUniqueCopyI16(s: &[]i16): []i16;
export class RChunksI32 {
    rem: &[]i32,
    chunk_size: usize,
    fn new(slice: &[]i32, size: usize): RChunksI32;
    fn next(_: auto): (&[]i32)?;
    fn remaining(): usize;
}

export class RChunksExactI32 {
    rem: &[]i32,
    remainder_slice: &[]i32,
    chunk_size: usize,
    fn new(slice: &[]i32, size: usize): RChunksExactI32;
    fn remainder(): &[]i32;
    fn next(_: auto): (&[]i32)?;
}

export class SliceSplitI32 {
    rem: &[]i32,
    sep: i32,
    finished: bool,
    fn new(slice: &[]i32, sep: i32): SliceSplitI32;
    fn next(_: auto): (&[]i32)?;
}

export class SliceRSplitI32 {
    rem: &[]i32,
    sep: i32,
    finished: bool,
    fn new(slice: &[]i32, sep: i32): SliceRSplitI32;
    fn next(_: auto): (&[]i32)?;
}

export class SliceSplitNI32 {
    rem: &[]i32,
    sep: i32,
    remaining_splits: usize,
    fn new(slice: &[]i32, sep: i32, max_parts: usize): SliceSplitNI32;
    fn next(_: auto): (&[]i32)?;
}

export class SliceSplitOffI32 {
    rem: &[]i32,
    fn new(slice: &[]i32): SliceSplitOffI32;
    fn splitOffFirst(_: auto): i32?;
    fn splitOffLast(_: auto): i32?;
    fn splitOffPrefix(_: auto, n: usize): (&[]i32)?;
    fn splitOffSuffix(_: auto, n: usize): (&[]i32)?;
    fn remaining(): &[]i32;
}

export fn sliceIsSortedDescI32(s: &[]i32): bool;
export fn sliceIsStrictlySortedI32(s: &[]i32): bool;
export fn sliceCountEqI32(s: &[]i32, target: i32): usize;
export fn sliceLowerBoundI32(s: &[]i32, target: i32): usize;
export fn sliceUpperBoundI32(s: &[]i32, target: i32): usize;
export fn slicePartitionPointI32(s: &[]i32, pred: (i32) => bool): usize;
export fn sliceRotateLeftCopyI32(s: &[]i32, mid: usize): []i32;
export fn sliceRotateRightCopyI32(s: &[]i32, k_raw: usize): []i32;
export fn sliceSortCopyI32(s: &[]i32): []i32;
export fn sliceUniqueCopyI32(s: &[]i32): []i32;
export class RChunksI64 {
    rem: &[]i64,
    chunk_size: usize,
    fn new(slice: &[]i64, size: usize): RChunksI64;
    fn next(_: auto): (&[]i64)?;
    fn remaining(): usize;
}

export class RChunksExactI64 {
    rem: &[]i64,
    remainder_slice: &[]i64,
    chunk_size: usize,
    fn new(slice: &[]i64, size: usize): RChunksExactI64;
    fn remainder(): &[]i64;
    fn next(_: auto): (&[]i64)?;
}

export class SliceSplitI64 {
    rem: &[]i64,
    sep: i64,
    finished: bool,
    fn new(slice: &[]i64, sep: i64): SliceSplitI64;
    fn next(_: auto): (&[]i64)?;
}

export class SliceRSplitI64 {
    rem: &[]i64,
    sep: i64,
    finished: bool,
    fn new(slice: &[]i64, sep: i64): SliceRSplitI64;
    fn next(_: auto): (&[]i64)?;
}

export class SliceSplitNI64 {
    rem: &[]i64,
    sep: i64,
    remaining_splits: usize,
    fn new(slice: &[]i64, sep: i64, max_parts: usize): SliceSplitNI64;
    fn next(_: auto): (&[]i64)?;
}

export class SliceSplitOffI64 {
    rem: &[]i64,
    fn new(slice: &[]i64): SliceSplitOffI64;
    fn splitOffFirst(_: auto): i64?;
    fn splitOffLast(_: auto): i64?;
    fn splitOffPrefix(_: auto, n: usize): (&[]i64)?;
    fn splitOffSuffix(_: auto, n: usize): (&[]i64)?;
    fn remaining(): &[]i64;
}

export fn sliceIsSortedDescI64(s: &[]i64): bool;
export fn sliceIsStrictlySortedI64(s: &[]i64): bool;
export fn sliceCountEqI64(s: &[]i64, target: i64): usize;
export fn sliceLowerBoundI64(s: &[]i64, target: i64): usize;
export fn sliceUpperBoundI64(s: &[]i64, target: i64): usize;
export fn slicePartitionPointI64(s: &[]i64, pred: (i64) => bool): usize;
export fn sliceRotateLeftCopyI64(s: &[]i64, mid: usize): []i64;
export fn sliceRotateRightCopyI64(s: &[]i64, k_raw: usize): []i64;
export fn sliceSortCopyI64(s: &[]i64): []i64;
export fn sliceUniqueCopyI64(s: &[]i64): []i64;
export class RChunksIsize {
    rem: &[]isize,
    chunk_size: usize,
    fn new(slice: &[]isize, size: usize): RChunksIsize;
    fn next(_: auto): (&[]isize)?;
    fn remaining(): usize;
}

export class RChunksExactIsize {
    rem: &[]isize,
    remainder_slice: &[]isize,
    chunk_size: usize,
    fn new(slice: &[]isize, size: usize): RChunksExactIsize;
    fn remainder(): &[]isize;
    fn next(_: auto): (&[]isize)?;
}

export class SliceSplitIsize {
    rem: &[]isize,
    sep: isize,
    finished: bool,
    fn new(slice: &[]isize, sep: isize): SliceSplitIsize;
    fn next(_: auto): (&[]isize)?;
}

export class SliceRSplitIsize {
    rem: &[]isize,
    sep: isize,
    finished: bool,
    fn new(slice: &[]isize, sep: isize): SliceRSplitIsize;
    fn next(_: auto): (&[]isize)?;
}

export class SliceSplitNIsize {
    rem: &[]isize,
    sep: isize,
    remaining_splits: usize,
    fn new(slice: &[]isize, sep: isize, max_parts: usize): SliceSplitNIsize;
    fn next(_: auto): (&[]isize)?;
}

export class SliceSplitOffIsize {
    rem: &[]isize,
    fn new(slice: &[]isize): SliceSplitOffIsize;
    fn splitOffFirst(_: auto): isize?;
    fn splitOffLast(_: auto): isize?;
    fn splitOffPrefix(_: auto, n: usize): (&[]isize)?;
    fn splitOffSuffix(_: auto, n: usize): (&[]isize)?;
    fn remaining(): &[]isize;
}

export fn sliceIsSortedDescIsize(s: &[]isize): bool;
export fn sliceIsStrictlySortedIsize(s: &[]isize): bool;
export fn sliceCountEqIsize(s: &[]isize, target: isize): usize;
export fn sliceLowerBoundIsize(s: &[]isize, target: isize): usize;
export fn sliceUpperBoundIsize(s: &[]isize, target: isize): usize;
export fn slicePartitionPointIsize(s: &[]isize, pred: (isize) => bool): usize;
export fn sliceRotateLeftCopyIsize(s: &[]isize, mid: usize): []isize;
export fn sliceRotateRightCopyIsize(s: &[]isize, k_raw: usize): []isize;
export fn sliceSortCopyIsize(s: &[]isize): []isize;
export fn sliceUniqueCopyIsize(s: &[]isize): []isize;
export class RChunksU8 {
    rem: &[]u8,
    chunk_size: usize,
    fn new(slice: &[]u8, size: usize): RChunksU8;
    fn next(_: auto): (&[]u8)?;
    fn remaining(): usize;
}

export class RChunksExactU8 {
    rem: &[]u8,
    remainder_slice: &[]u8,
    chunk_size: usize,
    fn new(slice: &[]u8, size: usize): RChunksExactU8;
    fn remainder(): &[]u8;
    fn next(_: auto): (&[]u8)?;
}

export class SliceSplitU8 {
    rem: &[]u8,
    sep: u8,
    finished: bool,
    fn new(slice: &[]u8, sep: u8): SliceSplitU8;
    fn next(_: auto): (&[]u8)?;
}

export class SliceRSplitU8 {
    rem: &[]u8,
    sep: u8,
    finished: bool,
    fn new(slice: &[]u8, sep: u8): SliceRSplitU8;
    fn next(_: auto): (&[]u8)?;
}

export class SliceSplitNU8 {
    rem: &[]u8,
    sep: u8,
    remaining_splits: usize,
    fn new(slice: &[]u8, sep: u8, max_parts: usize): SliceSplitNU8;
    fn next(_: auto): (&[]u8)?;
}

export class SliceSplitOffU8 {
    rem: &[]u8,
    fn new(slice: &[]u8): SliceSplitOffU8;
    fn splitOffFirst(_: auto): u8?;
    fn splitOffLast(_: auto): u8?;
    fn splitOffPrefix(_: auto, n: usize): (&[]u8)?;
    fn splitOffSuffix(_: auto, n: usize): (&[]u8)?;
    fn remaining(): &[]u8;
}

export fn sliceIsSortedDescU8(s: &[]u8): bool;
export fn sliceIsStrictlySortedU8(s: &[]u8): bool;
export fn sliceCountEqU8(s: &[]u8, target: u8): usize;
export fn sliceLowerBoundU8(s: &[]u8, target: u8): usize;
export fn sliceUpperBoundU8(s: &[]u8, target: u8): usize;
export fn slicePartitionPointU8(s: &[]u8, pred: (u8) => bool): usize;
export fn sliceRotateLeftCopyU8(s: &[]u8, mid: usize): []u8;
export fn sliceRotateRightCopyU8(s: &[]u8, k_raw: usize): []u8;
export fn sliceSortCopyU8(s: &[]u8): []u8;
export fn sliceUniqueCopyU8(s: &[]u8): []u8;
export class RChunksU16 {
    rem: &[]u16,
    chunk_size: usize,
    fn new(slice: &[]u16, size: usize): RChunksU16;
    fn next(_: auto): (&[]u16)?;
    fn remaining(): usize;
}

export class RChunksExactU16 {
    rem: &[]u16,
    remainder_slice: &[]u16,
    chunk_size: usize,
    fn new(slice: &[]u16, size: usize): RChunksExactU16;
    fn remainder(): &[]u16;
    fn next(_: auto): (&[]u16)?;
}

export class SliceSplitU16 {
    rem: &[]u16,
    sep: u16,
    finished: bool,
    fn new(slice: &[]u16, sep: u16): SliceSplitU16;
    fn next(_: auto): (&[]u16)?;
}

export class SliceRSplitU16 {
    rem: &[]u16,
    sep: u16,
    finished: bool,
    fn new(slice: &[]u16, sep: u16): SliceRSplitU16;
    fn next(_: auto): (&[]u16)?;
}

export class SliceSplitNU16 {
    rem: &[]u16,
    sep: u16,
    remaining_splits: usize,
    fn new(slice: &[]u16, sep: u16, max_parts: usize): SliceSplitNU16;
    fn next(_: auto): (&[]u16)?;
}

export class SliceSplitOffU16 {
    rem: &[]u16,
    fn new(slice: &[]u16): SliceSplitOffU16;
    fn splitOffFirst(_: auto): u16?;
    fn splitOffLast(_: auto): u16?;
    fn splitOffPrefix(_: auto, n: usize): (&[]u16)?;
    fn splitOffSuffix(_: auto, n: usize): (&[]u16)?;
    fn remaining(): &[]u16;
}

export fn sliceIsSortedDescU16(s: &[]u16): bool;
export fn sliceIsStrictlySortedU16(s: &[]u16): bool;
export fn sliceCountEqU16(s: &[]u16, target: u16): usize;
export fn sliceLowerBoundU16(s: &[]u16, target: u16): usize;
export fn sliceUpperBoundU16(s: &[]u16, target: u16): usize;
export fn slicePartitionPointU16(s: &[]u16, pred: (u16) => bool): usize;
export fn sliceRotateLeftCopyU16(s: &[]u16, mid: usize): []u16;
export fn sliceRotateRightCopyU16(s: &[]u16, k_raw: usize): []u16;
export fn sliceSortCopyU16(s: &[]u16): []u16;
export fn sliceUniqueCopyU16(s: &[]u16): []u16;
export class RChunksU32 {
    rem: &[]u32,
    chunk_size: usize,
    fn new(slice: &[]u32, size: usize): RChunksU32;
    fn next(_: auto): (&[]u32)?;
    fn remaining(): usize;
}

export class RChunksExactU32 {
    rem: &[]u32,
    remainder_slice: &[]u32,
    chunk_size: usize,
    fn new(slice: &[]u32, size: usize): RChunksExactU32;
    fn remainder(): &[]u32;
    fn next(_: auto): (&[]u32)?;
}

export class SliceSplitU32 {
    rem: &[]u32,
    sep: u32,
    finished: bool,
    fn new(slice: &[]u32, sep: u32): SliceSplitU32;
    fn next(_: auto): (&[]u32)?;
}

export class SliceRSplitU32 {
    rem: &[]u32,
    sep: u32,
    finished: bool,
    fn new(slice: &[]u32, sep: u32): SliceRSplitU32;
    fn next(_: auto): (&[]u32)?;
}

export class SliceSplitNU32 {
    rem: &[]u32,
    sep: u32,
    remaining_splits: usize,
    fn new(slice: &[]u32, sep: u32, max_parts: usize): SliceSplitNU32;
    fn next(_: auto): (&[]u32)?;
}

export class SliceSplitOffU32 {
    rem: &[]u32,
    fn new(slice: &[]u32): SliceSplitOffU32;
    fn splitOffFirst(_: auto): u32?;
    fn splitOffLast(_: auto): u32?;
    fn splitOffPrefix(_: auto, n: usize): (&[]u32)?;
    fn splitOffSuffix(_: auto, n: usize): (&[]u32)?;
    fn remaining(): &[]u32;
}

export fn sliceIsSortedDescU32(s: &[]u32): bool;
export fn sliceIsStrictlySortedU32(s: &[]u32): bool;
export fn sliceCountEqU32(s: &[]u32, target: u32): usize;
export fn sliceLowerBoundU32(s: &[]u32, target: u32): usize;
export fn sliceUpperBoundU32(s: &[]u32, target: u32): usize;
export fn slicePartitionPointU32(s: &[]u32, pred: (u32) => bool): usize;
export fn sliceRotateLeftCopyU32(s: &[]u32, mid: usize): []u32;
export fn sliceRotateRightCopyU32(s: &[]u32, k_raw: usize): []u32;
export fn sliceSortCopyU32(s: &[]u32): []u32;
export fn sliceUniqueCopyU32(s: &[]u32): []u32;
export class RChunksU64 {
    rem: &[]u64,
    chunk_size: usize,
    fn new(slice: &[]u64, size: usize): RChunksU64;
    fn next(_: auto): (&[]u64)?;
    fn remaining(): usize;
}

export class RChunksExactU64 {
    rem: &[]u64,
    remainder_slice: &[]u64,
    chunk_size: usize,
    fn new(slice: &[]u64, size: usize): RChunksExactU64;
    fn remainder(): &[]u64;
    fn next(_: auto): (&[]u64)?;
}

export class SliceSplitU64 {
    rem: &[]u64,
    sep: u64,
    finished: bool,
    fn new(slice: &[]u64, sep: u64): SliceSplitU64;
    fn next(_: auto): (&[]u64)?;
}

export class SliceRSplitU64 {
    rem: &[]u64,
    sep: u64,
    finished: bool,
    fn new(slice: &[]u64, sep: u64): SliceRSplitU64;
    fn next(_: auto): (&[]u64)?;
}

export class SliceSplitNU64 {
    rem: &[]u64,
    sep: u64,
    remaining_splits: usize,
    fn new(slice: &[]u64, sep: u64, max_parts: usize): SliceSplitNU64;
    fn next(_: auto): (&[]u64)?;
}

export class SliceSplitOffU64 {
    rem: &[]u64,
    fn new(slice: &[]u64): SliceSplitOffU64;
    fn splitOffFirst(_: auto): u64?;
    fn splitOffLast(_: auto): u64?;
    fn splitOffPrefix(_: auto, n: usize): (&[]u64)?;
    fn splitOffSuffix(_: auto, n: usize): (&[]u64)?;
    fn remaining(): &[]u64;
}

export fn sliceIsSortedDescU64(s: &[]u64): bool;
export fn sliceIsStrictlySortedU64(s: &[]u64): bool;
export fn sliceCountEqU64(s: &[]u64, target: u64): usize;
export fn sliceLowerBoundU64(s: &[]u64, target: u64): usize;
export fn sliceUpperBoundU64(s: &[]u64, target: u64): usize;
export fn slicePartitionPointU64(s: &[]u64, pred: (u64) => bool): usize;
export fn sliceRotateLeftCopyU64(s: &[]u64, mid: usize): []u64;
export fn sliceRotateRightCopyU64(s: &[]u64, k_raw: usize): []u64;
export fn sliceSortCopyU64(s: &[]u64): []u64;
export fn sliceUniqueCopyU64(s: &[]u64): []u64;
export class RChunksUsize {
    rem: &[]usize,
    chunk_size: usize,
    fn new(slice: &[]usize, size: usize): RChunksUsize;
    fn next(_: auto): (&[]usize)?;
    fn remaining(): usize;
}

export class RChunksExactUsize {
    rem: &[]usize,
    remainder_slice: &[]usize,
    chunk_size: usize,
    fn new(slice: &[]usize, size: usize): RChunksExactUsize;
    fn remainder(): &[]usize;
    fn next(_: auto): (&[]usize)?;
}

export class SliceSplitUsize {
    rem: &[]usize,
    sep: usize,
    finished: bool,
    fn new(slice: &[]usize, sep: usize): SliceSplitUsize;
    fn next(_: auto): (&[]usize)?;
}

export class SliceRSplitUsize {
    rem: &[]usize,
    sep: usize,
    finished: bool,
    fn new(slice: &[]usize, sep: usize): SliceRSplitUsize;
    fn next(_: auto): (&[]usize)?;
}

export class SliceSplitNUsize {
    rem: &[]usize,
    sep: usize,
    remaining_splits: usize,
    fn new(slice: &[]usize, sep: usize, max_parts: usize): SliceSplitNUsize;
    fn next(_: auto): (&[]usize)?;
}

export class SliceSplitOffUsize {
    rem: &[]usize,
    fn new(slice: &[]usize): SliceSplitOffUsize;
    fn splitOffFirst(_: auto): usize?;
    fn splitOffLast(_: auto): usize?;
    fn splitOffPrefix(_: auto, n: usize): (&[]usize)?;
    fn splitOffSuffix(_: auto, n: usize): (&[]usize)?;
    fn remaining(): &[]usize;
}

export fn sliceIsSortedDescUsize(s: &[]usize): bool;
export fn sliceIsStrictlySortedUsize(s: &[]usize): bool;
export fn sliceCountEqUsize(s: &[]usize, target: usize): usize;
export fn sliceLowerBoundUsize(s: &[]usize, target: usize): usize;
export fn sliceUpperBoundUsize(s: &[]usize, target: usize): usize;
export fn slicePartitionPointUsize(s: &[]usize, pred: (usize) => bool): usize;
export fn sliceRotateLeftCopyUsize(s: &[]usize, mid: usize): []usize;
export fn sliceRotateRightCopyUsize(s: &[]usize, k_raw: usize): []usize;
export fn sliceSortCopyUsize(s: &[]usize): []usize;
export fn sliceUniqueCopyUsize(s: &[]usize): []usize;
export fn findSubslice(haystack: &[]u8, needle: &[]u8): usize?;
export fn rfindSubslice(haystack: &[]u8, needle: &[]u8): usize?;
export class BytesChunks {
    rem: &[]u8,
    chunk_size: usize,
    fn new(data: &[]u8, chunk_size: usize): BytesChunks;
    fn next(_: auto): (&[]u8)?;
    fn nextBack(_: auto): (&[]u8)?;
}

export class BytesChunksExact {
    rem: &[]u8,
    remainder_slice: &[]u8,
    chunk_size: usize,
    fn new(data: &[]u8, chunk_size: usize): BytesChunksExact;
    fn remainder(): &[]u8;
    fn next(_: auto): (&[]u8)?;
    fn nextBack(_: auto): (&[]u8)?;
}

export class BytesWindows {
    data: &[]u8,
    window_size: usize,
    pos: usize,
    fn new(data: &[]u8, window_size: usize): BytesWindows;
    fn next(_: auto): (&[]u8)?;
    fn remaining(): usize;
}

export class BytesSplitOff {
    slice: &[]u8,
    fn new(data: &[]u8): BytesSplitOff;
    fn splitOffFirst(_: auto): u8?;
    fn splitOffLast(_: auto): u8?;
    fn splitOffPrefix(_: auto, n: usize): (&[]u8)?;
    fn splitOffSuffix(_: auto, n: usize): (&[]u8)?;
    fn remaining(): &[]u8;
}

export class CStrView {
    bytes_with_nul: &[]u8,
    fn fromBytesWithNul(bytes: &[]u8): CStrView?;
    fn fromBytesUntilNul(bytes: &[]u8): CStrView?;
    fn toBytes(): &[]u8;
    fn toBytesWithNul(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn eq(other: CStrView): bool;
    fn cmp(other: CStrView): Ordering;
}

export class SliceIterI8 {
    data: &[]i8,
    front: usize,
    back: usize,
    fn new(slice: &[]i8): SliceIterI8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]i8;
    fn next(_: auto): i8?;
    fn nextBack(_: auto): i8?;
    fn peek(): i8?;
    fn nth(_: auto, n: usize): i8?;
    fn collectVec(_: auto): []i8;
}

export class ChunksI8 {
    data: &[]i8,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]i8, size: usize): ChunksI8;
    fn next(_: auto): (&[]i8)?;
    fn remaining(): usize;
}

export class ChunksExactI8 {
    data: &[]i8,
    exact_end: usize,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]i8, size: usize): ChunksExactI8;
    fn remainder(): &[]i8;
    fn next(_: auto): (&[]i8)?;
}

export class WindowsI8 {
    data: &[]i8,
    pos: usize,
    win_size: usize,
    fn new(slice: &[]i8, size: usize): WindowsI8;
    fn next(_: auto): (&[]i8)?;
    fn remaining(): usize;
}

export class StepByI8 {
    data: &[]i8,
    pos: usize,
    step: usize,
    fn new(slice: &[]i8, step: usize): StepByI8;
    fn next(_: auto): i8?;
}

export class TakeI8 {
    data: &[]i8,
    pos: usize,
    limit: usize,
    fn new(slice: &[]i8, n: usize): TakeI8;
    fn next(_: auto): i8?;
    fn remaining(): usize;
}

export class SkipI8 {
    data: &[]i8,
    pos: usize,
    fn new(slice: &[]i8, n: usize): SkipI8;
    fn next(_: auto): i8?;
    fn remaining(): usize;
}

export class ChainI8 {
    first: &[]i8,
    second: &[]i8,
    idx: usize,
    fn new(a: &[]i8, b: &[]i8): ChainI8;
    fn next(_: auto): i8?;
    fn remaining(): usize;
}

export class ZipI8 {
    a: &[]i8,
    b: &[]i8,
    pos: usize,
    limit: usize,
    fn new(a: &[]i8, b: &[]i8): ZipI8;
    fn next(_: auto): [i8, i8]?;
    fn remaining(): usize;
}

export class EnumerateI8 {
    data: &[]i8,
    pos: usize,
    fn new(slice: &[]i8): EnumerateI8;
    fn next(_: auto): [usize, i8]?;
}

export class RepeatNI8 {
    val: i8,
    rem: usize,
    fn new(val: i8, count: usize): RepeatNI8;
    fn next(_: auto): i8?;
    fn remaining(): usize;
}

export class OnceI8 {
    val: i8,
    done: bool,
    fn new(val: i8): OnceI8;
    fn next(_: auto): i8?;
}

export class SliceIterI16 {
    data: &[]i16,
    front: usize,
    back: usize,
    fn new(slice: &[]i16): SliceIterI16;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]i16;
    fn next(_: auto): i16?;
    fn nextBack(_: auto): i16?;
    fn peek(): i16?;
    fn nth(_: auto, n: usize): i16?;
    fn collectVec(_: auto): []i16;
}

export class ChunksI16 {
    data: &[]i16,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]i16, size: usize): ChunksI16;
    fn next(_: auto): (&[]i16)?;
    fn remaining(): usize;
}

export class ChunksExactI16 {
    data: &[]i16,
    exact_end: usize,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]i16, size: usize): ChunksExactI16;
    fn remainder(): &[]i16;
    fn next(_: auto): (&[]i16)?;
}

export class WindowsI16 {
    data: &[]i16,
    pos: usize,
    win_size: usize,
    fn new(slice: &[]i16, size: usize): WindowsI16;
    fn next(_: auto): (&[]i16)?;
    fn remaining(): usize;
}

export class StepByI16 {
    data: &[]i16,
    pos: usize,
    step: usize,
    fn new(slice: &[]i16, step: usize): StepByI16;
    fn next(_: auto): i16?;
}

export class TakeI16 {
    data: &[]i16,
    pos: usize,
    limit: usize,
    fn new(slice: &[]i16, n: usize): TakeI16;
    fn next(_: auto): i16?;
    fn remaining(): usize;
}

export class SkipI16 {
    data: &[]i16,
    pos: usize,
    fn new(slice: &[]i16, n: usize): SkipI16;
    fn next(_: auto): i16?;
    fn remaining(): usize;
}

export class ChainI16 {
    first: &[]i16,
    second: &[]i16,
    idx: usize,
    fn new(a: &[]i16, b: &[]i16): ChainI16;
    fn next(_: auto): i16?;
    fn remaining(): usize;
}

export class ZipI16 {
    a: &[]i16,
    b: &[]i16,
    pos: usize,
    limit: usize,
    fn new(a: &[]i16, b: &[]i16): ZipI16;
    fn next(_: auto): [i16, i16]?;
    fn remaining(): usize;
}

export class EnumerateI16 {
    data: &[]i16,
    pos: usize,
    fn new(slice: &[]i16): EnumerateI16;
    fn next(_: auto): [usize, i16]?;
}

export class RepeatNI16 {
    val: i16,
    rem: usize,
    fn new(val: i16, count: usize): RepeatNI16;
    fn next(_: auto): i16?;
    fn remaining(): usize;
}

export class OnceI16 {
    val: i16,
    done: bool,
    fn new(val: i16): OnceI16;
    fn next(_: auto): i16?;
}

export class SliceIterI32 {
    data: &[]i32,
    front: usize,
    back: usize,
    fn new(slice: &[]i32): SliceIterI32;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]i32;
    fn next(_: auto): i32?;
    fn nextBack(_: auto): i32?;
    fn peek(): i32?;
    fn nth(_: auto, n: usize): i32?;
    fn collectVec(_: auto): []i32;
}

export class ChunksI32 {
    data: &[]i32,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]i32, size: usize): ChunksI32;
    fn next(_: auto): (&[]i32)?;
    fn remaining(): usize;
}

export class ChunksExactI32 {
    data: &[]i32,
    exact_end: usize,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]i32, size: usize): ChunksExactI32;
    fn remainder(): &[]i32;
    fn next(_: auto): (&[]i32)?;
}

export class WindowsI32 {
    data: &[]i32,
    pos: usize,
    win_size: usize,
    fn new(slice: &[]i32, size: usize): WindowsI32;
    fn next(_: auto): (&[]i32)?;
    fn remaining(): usize;
}

export class StepByI32 {
    data: &[]i32,
    pos: usize,
    step: usize,
    fn new(slice: &[]i32, step: usize): StepByI32;
    fn next(_: auto): i32?;
}

export class TakeI32 {
    data: &[]i32,
    pos: usize,
    limit: usize,
    fn new(slice: &[]i32, n: usize): TakeI32;
    fn next(_: auto): i32?;
    fn remaining(): usize;
}

export class SkipI32 {
    data: &[]i32,
    pos: usize,
    fn new(slice: &[]i32, n: usize): SkipI32;
    fn next(_: auto): i32?;
    fn remaining(): usize;
}

export class ChainI32 {
    first: &[]i32,
    second: &[]i32,
    idx: usize,
    fn new(a: &[]i32, b: &[]i32): ChainI32;
    fn next(_: auto): i32?;
    fn remaining(): usize;
}

export class ZipI32 {
    a: &[]i32,
    b: &[]i32,
    pos: usize,
    limit: usize,
    fn new(a: &[]i32, b: &[]i32): ZipI32;
    fn next(_: auto): [i32, i32]?;
    fn remaining(): usize;
}

export class EnumerateI32 {
    data: &[]i32,
    pos: usize,
    fn new(slice: &[]i32): EnumerateI32;
    fn next(_: auto): [usize, i32]?;
}

export class RepeatNI32 {
    val: i32,
    rem: usize,
    fn new(val: i32, count: usize): RepeatNI32;
    fn next(_: auto): i32?;
    fn remaining(): usize;
}

export class OnceI32 {
    val: i32,
    done: bool,
    fn new(val: i32): OnceI32;
    fn next(_: auto): i32?;
}

export class SliceIterI64 {
    data: &[]i64,
    front: usize,
    back: usize,
    fn new(slice: &[]i64): SliceIterI64;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]i64;
    fn next(_: auto): i64?;
    fn nextBack(_: auto): i64?;
    fn peek(): i64?;
    fn nth(_: auto, n: usize): i64?;
    fn collectVec(_: auto): []i64;
}

export class ChunksI64 {
    data: &[]i64,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]i64, size: usize): ChunksI64;
    fn next(_: auto): (&[]i64)?;
    fn remaining(): usize;
}

export class ChunksExactI64 {
    data: &[]i64,
    exact_end: usize,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]i64, size: usize): ChunksExactI64;
    fn remainder(): &[]i64;
    fn next(_: auto): (&[]i64)?;
}

export class WindowsI64 {
    data: &[]i64,
    pos: usize,
    win_size: usize,
    fn new(slice: &[]i64, size: usize): WindowsI64;
    fn next(_: auto): (&[]i64)?;
    fn remaining(): usize;
}

export class StepByI64 {
    data: &[]i64,
    pos: usize,
    step: usize,
    fn new(slice: &[]i64, step: usize): StepByI64;
    fn next(_: auto): i64?;
}

export class TakeI64 {
    data: &[]i64,
    pos: usize,
    limit: usize,
    fn new(slice: &[]i64, n: usize): TakeI64;
    fn next(_: auto): i64?;
    fn remaining(): usize;
}

export class SkipI64 {
    data: &[]i64,
    pos: usize,
    fn new(slice: &[]i64, n: usize): SkipI64;
    fn next(_: auto): i64?;
    fn remaining(): usize;
}

export class ChainI64 {
    first: &[]i64,
    second: &[]i64,
    idx: usize,
    fn new(a: &[]i64, b: &[]i64): ChainI64;
    fn next(_: auto): i64?;
    fn remaining(): usize;
}

export class ZipI64 {
    a: &[]i64,
    b: &[]i64,
    pos: usize,
    limit: usize,
    fn new(a: &[]i64, b: &[]i64): ZipI64;
    fn next(_: auto): [i64, i64]?;
    fn remaining(): usize;
}

export class EnumerateI64 {
    data: &[]i64,
    pos: usize,
    fn new(slice: &[]i64): EnumerateI64;
    fn next(_: auto): [usize, i64]?;
}

export class RepeatNI64 {
    val: i64,
    rem: usize,
    fn new(val: i64, count: usize): RepeatNI64;
    fn next(_: auto): i64?;
    fn remaining(): usize;
}

export class OnceI64 {
    val: i64,
    done: bool,
    fn new(val: i64): OnceI64;
    fn next(_: auto): i64?;
}

export class SliceIterIsize {
    data: &[]isize,
    front: usize,
    back: usize,
    fn new(slice: &[]isize): SliceIterIsize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]isize;
    fn next(_: auto): isize?;
    fn nextBack(_: auto): isize?;
    fn peek(): isize?;
    fn nth(_: auto, n: usize): isize?;
    fn collectVec(_: auto): []isize;
}

export class ChunksIsize {
    data: &[]isize,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]isize, size: usize): ChunksIsize;
    fn next(_: auto): (&[]isize)?;
    fn remaining(): usize;
}

export class ChunksExactIsize {
    data: &[]isize,
    exact_end: usize,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]isize, size: usize): ChunksExactIsize;
    fn remainder(): &[]isize;
    fn next(_: auto): (&[]isize)?;
}

export class WindowsIsize {
    data: &[]isize,
    pos: usize,
    win_size: usize,
    fn new(slice: &[]isize, size: usize): WindowsIsize;
    fn next(_: auto): (&[]isize)?;
    fn remaining(): usize;
}

export class StepByIsize {
    data: &[]isize,
    pos: usize,
    step: usize,
    fn new(slice: &[]isize, step: usize): StepByIsize;
    fn next(_: auto): isize?;
}

export class TakeIsize {
    data: &[]isize,
    pos: usize,
    limit: usize,
    fn new(slice: &[]isize, n: usize): TakeIsize;
    fn next(_: auto): isize?;
    fn remaining(): usize;
}

export class SkipIsize {
    data: &[]isize,
    pos: usize,
    fn new(slice: &[]isize, n: usize): SkipIsize;
    fn next(_: auto): isize?;
    fn remaining(): usize;
}

export class ChainIsize {
    first: &[]isize,
    second: &[]isize,
    idx: usize,
    fn new(a: &[]isize, b: &[]isize): ChainIsize;
    fn next(_: auto): isize?;
    fn remaining(): usize;
}

export class ZipIsize {
    a: &[]isize,
    b: &[]isize,
    pos: usize,
    limit: usize,
    fn new(a: &[]isize, b: &[]isize): ZipIsize;
    fn next(_: auto): [isize, isize]?;
    fn remaining(): usize;
}

export class EnumerateIsize {
    data: &[]isize,
    pos: usize,
    fn new(slice: &[]isize): EnumerateIsize;
    fn next(_: auto): [usize, isize]?;
}

export class RepeatNIsize {
    val: isize,
    rem: usize,
    fn new(val: isize, count: usize): RepeatNIsize;
    fn next(_: auto): isize?;
    fn remaining(): usize;
}

export class OnceIsize {
    val: isize,
    done: bool,
    fn new(val: isize): OnceIsize;
    fn next(_: auto): isize?;
}

export class SliceIterU8 {
    data: &[]u8,
    front: usize,
    back: usize,
    fn new(slice: &[]u8): SliceIterU8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]u8;
    fn next(_: auto): u8?;
    fn nextBack(_: auto): u8?;
    fn peek(): u8?;
    fn nth(_: auto, n: usize): u8?;
    fn collectVec(_: auto): []u8;
}

export class ChunksU8 {
    data: &[]u8,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]u8, size: usize): ChunksU8;
    fn next(_: auto): (&[]u8)?;
    fn remaining(): usize;
}

export class ChunksExactU8 {
    data: &[]u8,
    exact_end: usize,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]u8, size: usize): ChunksExactU8;
    fn remainder(): &[]u8;
    fn next(_: auto): (&[]u8)?;
}

export class WindowsU8 {
    data: &[]u8,
    pos: usize,
    win_size: usize,
    fn new(slice: &[]u8, size: usize): WindowsU8;
    fn next(_: auto): (&[]u8)?;
    fn remaining(): usize;
}

export class StepByU8 {
    data: &[]u8,
    pos: usize,
    step: usize,
    fn new(slice: &[]u8, step: usize): StepByU8;
    fn next(_: auto): u8?;
}

export class TakeU8 {
    data: &[]u8,
    pos: usize,
    limit: usize,
    fn new(slice: &[]u8, n: usize): TakeU8;
    fn next(_: auto): u8?;
    fn remaining(): usize;
}

export class SkipU8 {
    data: &[]u8,
    pos: usize,
    fn new(slice: &[]u8, n: usize): SkipU8;
    fn next(_: auto): u8?;
    fn remaining(): usize;
}

export class ChainU8 {
    first: &[]u8,
    second: &[]u8,
    idx: usize,
    fn new(a: &[]u8, b: &[]u8): ChainU8;
    fn next(_: auto): u8?;
    fn remaining(): usize;
}

export class ZipU8 {
    a: &[]u8,
    b: &[]u8,
    pos: usize,
    limit: usize,
    fn new(a: &[]u8, b: &[]u8): ZipU8;
    fn next(_: auto): [u8, u8]?;
    fn remaining(): usize;
}

export class EnumerateU8 {
    data: &[]u8,
    pos: usize,
    fn new(slice: &[]u8): EnumerateU8;
    fn next(_: auto): [usize, u8]?;
}

export class RepeatNU8 {
    val: u8,
    rem: usize,
    fn new(val: u8, count: usize): RepeatNU8;
    fn next(_: auto): u8?;
    fn remaining(): usize;
}

export class OnceU8 {
    val: u8,
    done: bool,
    fn new(val: u8): OnceU8;
    fn next(_: auto): u8?;
}

export class SliceIterU16 {
    data: &[]u16,
    front: usize,
    back: usize,
    fn new(slice: &[]u16): SliceIterU16;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]u16;
    fn next(_: auto): u16?;
    fn nextBack(_: auto): u16?;
    fn peek(): u16?;
    fn nth(_: auto, n: usize): u16?;
    fn collectVec(_: auto): []u16;
}

export class ChunksU16 {
    data: &[]u16,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]u16, size: usize): ChunksU16;
    fn next(_: auto): (&[]u16)?;
    fn remaining(): usize;
}

export class ChunksExactU16 {
    data: &[]u16,
    exact_end: usize,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]u16, size: usize): ChunksExactU16;
    fn remainder(): &[]u16;
    fn next(_: auto): (&[]u16)?;
}

export class WindowsU16 {
    data: &[]u16,
    pos: usize,
    win_size: usize,
    fn new(slice: &[]u16, size: usize): WindowsU16;
    fn next(_: auto): (&[]u16)?;
    fn remaining(): usize;
}

export class StepByU16 {
    data: &[]u16,
    pos: usize,
    step: usize,
    fn new(slice: &[]u16, step: usize): StepByU16;
    fn next(_: auto): u16?;
}

export class TakeU16 {
    data: &[]u16,
    pos: usize,
    limit: usize,
    fn new(slice: &[]u16, n: usize): TakeU16;
    fn next(_: auto): u16?;
    fn remaining(): usize;
}

export class SkipU16 {
    data: &[]u16,
    pos: usize,
    fn new(slice: &[]u16, n: usize): SkipU16;
    fn next(_: auto): u16?;
    fn remaining(): usize;
}

export class ChainU16 {
    first: &[]u16,
    second: &[]u16,
    idx: usize,
    fn new(a: &[]u16, b: &[]u16): ChainU16;
    fn next(_: auto): u16?;
    fn remaining(): usize;
}

export class ZipU16 {
    a: &[]u16,
    b: &[]u16,
    pos: usize,
    limit: usize,
    fn new(a: &[]u16, b: &[]u16): ZipU16;
    fn next(_: auto): [u16, u16]?;
    fn remaining(): usize;
}

export class EnumerateU16 {
    data: &[]u16,
    pos: usize,
    fn new(slice: &[]u16): EnumerateU16;
    fn next(_: auto): [usize, u16]?;
}

export class RepeatNU16 {
    val: u16,
    rem: usize,
    fn new(val: u16, count: usize): RepeatNU16;
    fn next(_: auto): u16?;
    fn remaining(): usize;
}

export class OnceU16 {
    val: u16,
    done: bool,
    fn new(val: u16): OnceU16;
    fn next(_: auto): u16?;
}

export class SliceIterU32 {
    data: &[]u32,
    front: usize,
    back: usize,
    fn new(slice: &[]u32): SliceIterU32;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]u32;
    fn next(_: auto): u32?;
    fn nextBack(_: auto): u32?;
    fn peek(): u32?;
    fn nth(_: auto, n: usize): u32?;
    fn collectVec(_: auto): []u32;
}

export class ChunksU32 {
    data: &[]u32,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]u32, size: usize): ChunksU32;
    fn next(_: auto): (&[]u32)?;
    fn remaining(): usize;
}

export class ChunksExactU32 {
    data: &[]u32,
    exact_end: usize,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]u32, size: usize): ChunksExactU32;
    fn remainder(): &[]u32;
    fn next(_: auto): (&[]u32)?;
}

export class WindowsU32 {
    data: &[]u32,
    pos: usize,
    win_size: usize,
    fn new(slice: &[]u32, size: usize): WindowsU32;
    fn next(_: auto): (&[]u32)?;
    fn remaining(): usize;
}

export class StepByU32 {
    data: &[]u32,
    pos: usize,
    step: usize,
    fn new(slice: &[]u32, step: usize): StepByU32;
    fn next(_: auto): u32?;
}

export class TakeU32 {
    data: &[]u32,
    pos: usize,
    limit: usize,
    fn new(slice: &[]u32, n: usize): TakeU32;
    fn next(_: auto): u32?;
    fn remaining(): usize;
}

export class SkipU32 {
    data: &[]u32,
    pos: usize,
    fn new(slice: &[]u32, n: usize): SkipU32;
    fn next(_: auto): u32?;
    fn remaining(): usize;
}

export class ChainU32 {
    first: &[]u32,
    second: &[]u32,
    idx: usize,
    fn new(a: &[]u32, b: &[]u32): ChainU32;
    fn next(_: auto): u32?;
    fn remaining(): usize;
}

export class ZipU32 {
    a: &[]u32,
    b: &[]u32,
    pos: usize,
    limit: usize,
    fn new(a: &[]u32, b: &[]u32): ZipU32;
    fn next(_: auto): [u32, u32]?;
    fn remaining(): usize;
}

export class EnumerateU32 {
    data: &[]u32,
    pos: usize,
    fn new(slice: &[]u32): EnumerateU32;
    fn next(_: auto): [usize, u32]?;
}

export class RepeatNU32 {
    val: u32,
    rem: usize,
    fn new(val: u32, count: usize): RepeatNU32;
    fn next(_: auto): u32?;
    fn remaining(): usize;
}

export class OnceU32 {
    val: u32,
    done: bool,
    fn new(val: u32): OnceU32;
    fn next(_: auto): u32?;
}

export class SliceIterU64 {
    data: &[]u64,
    front: usize,
    back: usize,
    fn new(slice: &[]u64): SliceIterU64;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]u64;
    fn next(_: auto): u64?;
    fn nextBack(_: auto): u64?;
    fn peek(): u64?;
    fn nth(_: auto, n: usize): u64?;
    fn collectVec(_: auto): []u64;
}

export class ChunksU64 {
    data: &[]u64,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]u64, size: usize): ChunksU64;
    fn next(_: auto): (&[]u64)?;
    fn remaining(): usize;
}

export class ChunksExactU64 {
    data: &[]u64,
    exact_end: usize,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]u64, size: usize): ChunksExactU64;
    fn remainder(): &[]u64;
    fn next(_: auto): (&[]u64)?;
}

export class WindowsU64 {
    data: &[]u64,
    pos: usize,
    win_size: usize,
    fn new(slice: &[]u64, size: usize): WindowsU64;
    fn next(_: auto): (&[]u64)?;
    fn remaining(): usize;
}

export class StepByU64 {
    data: &[]u64,
    pos: usize,
    step: usize,
    fn new(slice: &[]u64, step: usize): StepByU64;
    fn next(_: auto): u64?;
}

export class TakeU64 {
    data: &[]u64,
    pos: usize,
    limit: usize,
    fn new(slice: &[]u64, n: usize): TakeU64;
    fn next(_: auto): u64?;
    fn remaining(): usize;
}

export class SkipU64 {
    data: &[]u64,
    pos: usize,
    fn new(slice: &[]u64, n: usize): SkipU64;
    fn next(_: auto): u64?;
    fn remaining(): usize;
}

export class ChainU64 {
    first: &[]u64,
    second: &[]u64,
    idx: usize,
    fn new(a: &[]u64, b: &[]u64): ChainU64;
    fn next(_: auto): u64?;
    fn remaining(): usize;
}

export class ZipU64 {
    a: &[]u64,
    b: &[]u64,
    pos: usize,
    limit: usize,
    fn new(a: &[]u64, b: &[]u64): ZipU64;
    fn next(_: auto): [u64, u64]?;
    fn remaining(): usize;
}

export class EnumerateU64 {
    data: &[]u64,
    pos: usize,
    fn new(slice: &[]u64): EnumerateU64;
    fn next(_: auto): [usize, u64]?;
}

export class RepeatNU64 {
    val: u64,
    rem: usize,
    fn new(val: u64, count: usize): RepeatNU64;
    fn next(_: auto): u64?;
    fn remaining(): usize;
}

export class OnceU64 {
    val: u64,
    done: bool,
    fn new(val: u64): OnceU64;
    fn next(_: auto): u64?;
}

export class SliceIterUsize {
    data: &[]usize,
    front: usize,
    back: usize,
    fn new(slice: &[]usize): SliceIterUsize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]usize;
    fn next(_: auto): usize?;
    fn nextBack(_: auto): usize?;
    fn peek(): usize?;
    fn nth(_: auto, n: usize): usize?;
    fn collectVec(_: auto): []usize;
}

export class ChunksUsize {
    data: &[]usize,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]usize, size: usize): ChunksUsize;
    fn next(_: auto): (&[]usize)?;
    fn remaining(): usize;
}

export class ChunksExactUsize {
    data: &[]usize,
    exact_end: usize,
    pos: usize,
    chunk_size: usize,
    fn new(slice: &[]usize, size: usize): ChunksExactUsize;
    fn remainder(): &[]usize;
    fn next(_: auto): (&[]usize)?;
}

export class WindowsUsize {
    data: &[]usize,
    pos: usize,
    win_size: usize,
    fn new(slice: &[]usize, size: usize): WindowsUsize;
    fn next(_: auto): (&[]usize)?;
    fn remaining(): usize;
}

export class StepByUsize {
    data: &[]usize,
    pos: usize,
    step: usize,
    fn new(slice: &[]usize, step: usize): StepByUsize;
    fn next(_: auto): usize?;
}

export class TakeUsize {
    data: &[]usize,
    pos: usize,
    limit: usize,
    fn new(slice: &[]usize, n: usize): TakeUsize;
    fn next(_: auto): usize?;
    fn remaining(): usize;
}

export class SkipUsize {
    data: &[]usize,
    pos: usize,
    fn new(slice: &[]usize, n: usize): SkipUsize;
    fn next(_: auto): usize?;
    fn remaining(): usize;
}

export class ChainUsize {
    first: &[]usize,
    second: &[]usize,
    idx: usize,
    fn new(a: &[]usize, b: &[]usize): ChainUsize;
    fn next(_: auto): usize?;
    fn remaining(): usize;
}

export class ZipUsize {
    a: &[]usize,
    b: &[]usize,
    pos: usize,
    limit: usize,
    fn new(a: &[]usize, b: &[]usize): ZipUsize;
    fn next(_: auto): [usize, usize]?;
    fn remaining(): usize;
}

export class EnumerateUsize {
    data: &[]usize,
    pos: usize,
    fn new(slice: &[]usize): EnumerateUsize;
    fn next(_: auto): [usize, usize]?;
}

export class RepeatNUsize {
    val: usize,
    rem: usize,
    fn new(val: usize, count: usize): RepeatNUsize;
    fn next(_: auto): usize?;
    fn remaining(): usize;
}

export class OnceUsize {
    val: usize,
    done: bool,
    fn new(val: usize): OnceUsize;
    fn next(_: auto): usize?;
}

export fn sliceEqU8(a: &[]u8, b: &[]u8): bool;
export fn sliceCmpU8(a: &[]u8, b: &[]u8): Ordering;
export fn sliceGetU8(s: &[]u8, idx: usize): u8?;
export fn sliceFirstU8(s: &[]u8): u8?;
export fn sliceLastU8(s: &[]u8): u8?;
export fn sliceGetFromU8(s: &[]u8, start: usize): &[]u8;
export fn sliceGetUpToU8(s: &[]u8, end: usize): &[]u8;
export fn sliceSplitAtU8(s: &[]u8, mid: usize): [&[]u8, &[]u8];
export fn sliceStartsWithU8(s: &[]u8, prefix: &[]u8): bool;
export fn sliceEndsWithU8(s: &[]u8, suffix: &[]u8): bool;
export fn sliceStripPrefixU8(s: &[]u8, prefix: &[]u8): (&[]u8)?;
export fn sliceStripSuffixU8(s: &[]u8, suffix: &[]u8): (&[]u8)?;
export fn sliceFindU8(s: &[]u8, target: u8): usize?;
export fn sliceRFindU8(s: &[]u8, target: u8): usize?;
export fn sliceContainsU8(s: &[]u8, target: u8): bool;
export fn sliceIsSortedU8(s: &[]u8): bool;
export fn sliceBinarySearchU8(s: &[]u8, target: u8): usize?;
export fn sliceMinU8(s: &[]u8): u8?;
export fn sliceMaxU8(s: &[]u8): u8?;
export fn sliceReverseCopyU8(s: &[]u8): []u8;
export fn sliceEqU16(a: &[]u16, b: &[]u16): bool;
export fn sliceCmpU16(a: &[]u16, b: &[]u16): Ordering;
export fn sliceGetU16(s: &[]u16, idx: usize): u16?;
export fn sliceFirstU16(s: &[]u16): u16?;
export fn sliceLastU16(s: &[]u16): u16?;
export fn sliceGetFromU16(s: &[]u16, start: usize): &[]u16;
export fn sliceGetUpToU16(s: &[]u16, end: usize): &[]u16;
export fn sliceSplitAtU16(s: &[]u16, mid: usize): [&[]u16, &[]u16];
export fn sliceStartsWithU16(s: &[]u16, prefix: &[]u16): bool;
export fn sliceEndsWithU16(s: &[]u16, suffix: &[]u16): bool;
export fn sliceStripPrefixU16(s: &[]u16, prefix: &[]u16): (&[]u16)?;
export fn sliceStripSuffixU16(s: &[]u16, suffix: &[]u16): (&[]u16)?;
export fn sliceFindU16(s: &[]u16, target: u16): usize?;
export fn sliceRFindU16(s: &[]u16, target: u16): usize?;
export fn sliceContainsU16(s: &[]u16, target: u16): bool;
export fn sliceIsSortedU16(s: &[]u16): bool;
export fn sliceBinarySearchU16(s: &[]u16, target: u16): usize?;
export fn sliceMinU16(s: &[]u16): u16?;
export fn sliceMaxU16(s: &[]u16): u16?;
export fn sliceReverseCopyU16(s: &[]u16): []u16;
export fn sliceEqU32(a: &[]u32, b: &[]u32): bool;
export fn sliceCmpU32(a: &[]u32, b: &[]u32): Ordering;
export fn sliceGetU32(s: &[]u32, idx: usize): u32?;
export fn sliceFirstU32(s: &[]u32): u32?;
export fn sliceLastU32(s: &[]u32): u32?;
export fn sliceGetFromU32(s: &[]u32, start: usize): &[]u32;
export fn sliceGetUpToU32(s: &[]u32, end: usize): &[]u32;
export fn sliceSplitAtU32(s: &[]u32, mid: usize): [&[]u32, &[]u32];
export fn sliceStartsWithU32(s: &[]u32, prefix: &[]u32): bool;
export fn sliceEndsWithU32(s: &[]u32, suffix: &[]u32): bool;
export fn sliceStripPrefixU32(s: &[]u32, prefix: &[]u32): (&[]u32)?;
export fn sliceStripSuffixU32(s: &[]u32, suffix: &[]u32): (&[]u32)?;
export fn sliceFindU32(s: &[]u32, target: u32): usize?;
export fn sliceRFindU32(s: &[]u32, target: u32): usize?;
export fn sliceContainsU32(s: &[]u32, target: u32): bool;
export fn sliceIsSortedU32(s: &[]u32): bool;
export fn sliceBinarySearchU32(s: &[]u32, target: u32): usize?;
export fn sliceMinU32(s: &[]u32): u32?;
export fn sliceMaxU32(s: &[]u32): u32?;
export fn sliceReverseCopyU32(s: &[]u32): []u32;
export fn sliceEqU64(a: &[]u64, b: &[]u64): bool;
export fn sliceCmpU64(a: &[]u64, b: &[]u64): Ordering;
export fn sliceGetU64(s: &[]u64, idx: usize): u64?;
export fn sliceFirstU64(s: &[]u64): u64?;
export fn sliceLastU64(s: &[]u64): u64?;
export fn sliceGetFromU64(s: &[]u64, start: usize): &[]u64;
export fn sliceGetUpToU64(s: &[]u64, end: usize): &[]u64;
export fn sliceSplitAtU64(s: &[]u64, mid: usize): [&[]u64, &[]u64];
export fn sliceStartsWithU64(s: &[]u64, prefix: &[]u64): bool;
export fn sliceEndsWithU64(s: &[]u64, suffix: &[]u64): bool;
export fn sliceStripPrefixU64(s: &[]u64, prefix: &[]u64): (&[]u64)?;
export fn sliceStripSuffixU64(s: &[]u64, suffix: &[]u64): (&[]u64)?;
export fn sliceFindU64(s: &[]u64, target: u64): usize?;
export fn sliceRFindU64(s: &[]u64, target: u64): usize?;
export fn sliceContainsU64(s: &[]u64, target: u64): bool;
export fn sliceIsSortedU64(s: &[]u64): bool;
export fn sliceBinarySearchU64(s: &[]u64, target: u64): usize?;
export fn sliceMinU64(s: &[]u64): u64?;
export fn sliceMaxU64(s: &[]u64): u64?;
export fn sliceReverseCopyU64(s: &[]u64): []u64;
export fn sliceEqUsize(a: &[]usize, b: &[]usize): bool;
export fn sliceCmpUsize(a: &[]usize, b: &[]usize): Ordering;
export fn sliceGetUsize(s: &[]usize, idx: usize): usize?;
export fn sliceFirstUsize(s: &[]usize): usize?;
export fn sliceLastUsize(s: &[]usize): usize?;
export fn sliceGetFromUsize(s: &[]usize, start: usize): &[]usize;
export fn sliceGetUpToUsize(s: &[]usize, end: usize): &[]usize;
export fn sliceSplitAtUsize(s: &[]usize, mid: usize): [&[]usize, &[]usize];
export fn sliceStartsWithUsize(s: &[]usize, prefix: &[]usize): bool;
export fn sliceEndsWithUsize(s: &[]usize, suffix: &[]usize): bool;
export fn sliceStripPrefixUsize(s: &[]usize, prefix: &[]usize): (&[]usize)?;
export fn sliceStripSuffixUsize(s: &[]usize, suffix: &[]usize): (&[]usize)?;
export fn sliceFindUsize(s: &[]usize, target: usize): usize?;
export fn sliceRFindUsize(s: &[]usize, target: usize): usize?;
export fn sliceContainsUsize(s: &[]usize, target: usize): bool;
export fn sliceIsSortedUsize(s: &[]usize): bool;
export fn sliceBinarySearchUsize(s: &[]usize, target: usize): usize?;
export fn sliceMinUsize(s: &[]usize): usize?;
export fn sliceMaxUsize(s: &[]usize): usize?;
export fn sliceReverseCopyUsize(s: &[]usize): []usize;
export fn sliceEqI8(a: &[]i8, b: &[]i8): bool;
export fn sliceCmpI8(a: &[]i8, b: &[]i8): Ordering;
export fn sliceGetI8(s: &[]i8, idx: usize): i8?;
export fn sliceFirstI8(s: &[]i8): i8?;
export fn sliceLastI8(s: &[]i8): i8?;
export fn sliceGetFromI8(s: &[]i8, start: usize): &[]i8;
export fn sliceGetUpToI8(s: &[]i8, end: usize): &[]i8;
export fn sliceSplitAtI8(s: &[]i8, mid: usize): [&[]i8, &[]i8];
export fn sliceStartsWithI8(s: &[]i8, prefix: &[]i8): bool;
export fn sliceEndsWithI8(s: &[]i8, suffix: &[]i8): bool;
export fn sliceStripPrefixI8(s: &[]i8, prefix: &[]i8): (&[]i8)?;
export fn sliceStripSuffixI8(s: &[]i8, suffix: &[]i8): (&[]i8)?;
export fn sliceFindI8(s: &[]i8, target: i8): usize?;
export fn sliceRFindI8(s: &[]i8, target: i8): usize?;
export fn sliceContainsI8(s: &[]i8, target: i8): bool;
export fn sliceIsSortedI8(s: &[]i8): bool;
export fn sliceBinarySearchI8(s: &[]i8, target: i8): usize?;
export fn sliceMinI8(s: &[]i8): i8?;
export fn sliceMaxI8(s: &[]i8): i8?;
export fn sliceReverseCopyI8(s: &[]i8): []i8;
export fn sliceEqI16(a: &[]i16, b: &[]i16): bool;
export fn sliceCmpI16(a: &[]i16, b: &[]i16): Ordering;
export fn sliceGetI16(s: &[]i16, idx: usize): i16?;
export fn sliceFirstI16(s: &[]i16): i16?;
export fn sliceLastI16(s: &[]i16): i16?;
export fn sliceGetFromI16(s: &[]i16, start: usize): &[]i16;
export fn sliceGetUpToI16(s: &[]i16, end: usize): &[]i16;
export fn sliceSplitAtI16(s: &[]i16, mid: usize): [&[]i16, &[]i16];
export fn sliceStartsWithI16(s: &[]i16, prefix: &[]i16): bool;
export fn sliceEndsWithI16(s: &[]i16, suffix: &[]i16): bool;
export fn sliceStripPrefixI16(s: &[]i16, prefix: &[]i16): (&[]i16)?;
export fn sliceStripSuffixI16(s: &[]i16, suffix: &[]i16): (&[]i16)?;
export fn sliceFindI16(s: &[]i16, target: i16): usize?;
export fn sliceRFindI16(s: &[]i16, target: i16): usize?;
export fn sliceContainsI16(s: &[]i16, target: i16): bool;
export fn sliceIsSortedI16(s: &[]i16): bool;
export fn sliceBinarySearchI16(s: &[]i16, target: i16): usize?;
export fn sliceMinI16(s: &[]i16): i16?;
export fn sliceMaxI16(s: &[]i16): i16?;
export fn sliceReverseCopyI16(s: &[]i16): []i16;
export fn sliceEqI32(a: &[]i32, b: &[]i32): bool;
export fn sliceCmpI32(a: &[]i32, b: &[]i32): Ordering;
export fn sliceGetI32(s: &[]i32, idx: usize): i32?;
export fn sliceFirstI32(s: &[]i32): i32?;
export fn sliceLastI32(s: &[]i32): i32?;
export fn sliceGetFromI32(s: &[]i32, start: usize): &[]i32;
export fn sliceGetUpToI32(s: &[]i32, end: usize): &[]i32;
export fn sliceSplitAtI32(s: &[]i32, mid: usize): [&[]i32, &[]i32];
export fn sliceStartsWithI32(s: &[]i32, prefix: &[]i32): bool;
export fn sliceEndsWithI32(s: &[]i32, suffix: &[]i32): bool;
export fn sliceStripPrefixI32(s: &[]i32, prefix: &[]i32): (&[]i32)?;
export fn sliceStripSuffixI32(s: &[]i32, suffix: &[]i32): (&[]i32)?;
export fn sliceFindI32(s: &[]i32, target: i32): usize?;
export fn sliceRFindI32(s: &[]i32, target: i32): usize?;
export fn sliceContainsI32(s: &[]i32, target: i32): bool;
export fn sliceIsSortedI32(s: &[]i32): bool;
export fn sliceBinarySearchI32(s: &[]i32, target: i32): usize?;
export fn sliceMinI32(s: &[]i32): i32?;
export fn sliceMaxI32(s: &[]i32): i32?;
export fn sliceReverseCopyI32(s: &[]i32): []i32;
export fn sliceEqI64(a: &[]i64, b: &[]i64): bool;
export fn sliceCmpI64(a: &[]i64, b: &[]i64): Ordering;
export fn sliceGetI64(s: &[]i64, idx: usize): i64?;
export fn sliceFirstI64(s: &[]i64): i64?;
export fn sliceLastI64(s: &[]i64): i64?;
export fn sliceGetFromI64(s: &[]i64, start: usize): &[]i64;
export fn sliceGetUpToI64(s: &[]i64, end: usize): &[]i64;
export fn sliceSplitAtI64(s: &[]i64, mid: usize): [&[]i64, &[]i64];
export fn sliceStartsWithI64(s: &[]i64, prefix: &[]i64): bool;
export fn sliceEndsWithI64(s: &[]i64, suffix: &[]i64): bool;
export fn sliceStripPrefixI64(s: &[]i64, prefix: &[]i64): (&[]i64)?;
export fn sliceStripSuffixI64(s: &[]i64, suffix: &[]i64): (&[]i64)?;
export fn sliceFindI64(s: &[]i64, target: i64): usize?;
export fn sliceRFindI64(s: &[]i64, target: i64): usize?;
export fn sliceContainsI64(s: &[]i64, target: i64): bool;
export fn sliceIsSortedI64(s: &[]i64): bool;
export fn sliceBinarySearchI64(s: &[]i64, target: i64): usize?;
export fn sliceMinI64(s: &[]i64): i64?;
export fn sliceMaxI64(s: &[]i64): i64?;
export fn sliceReverseCopyI64(s: &[]i64): []i64;
export fn sliceEqIsize(a: &[]isize, b: &[]isize): bool;
export fn sliceCmpIsize(a: &[]isize, b: &[]isize): Ordering;
export fn sliceGetIsize(s: &[]isize, idx: usize): isize?;
export fn sliceFirstIsize(s: &[]isize): isize?;
export fn sliceLastIsize(s: &[]isize): isize?;
export fn sliceGetFromIsize(s: &[]isize, start: usize): &[]isize;
export fn sliceGetUpToIsize(s: &[]isize, end: usize): &[]isize;
export fn sliceSplitAtIsize(s: &[]isize, mid: usize): [&[]isize, &[]isize];
export fn sliceStartsWithIsize(s: &[]isize, prefix: &[]isize): bool;
export fn sliceEndsWithIsize(s: &[]isize, suffix: &[]isize): bool;
export fn sliceStripPrefixIsize(s: &[]isize, prefix: &[]isize): (&[]isize)?;
export fn sliceStripSuffixIsize(s: &[]isize, suffix: &[]isize): (&[]isize)?;
export fn sliceFindIsize(s: &[]isize, target: isize): usize?;
export fn sliceRFindIsize(s: &[]isize, target: isize): usize?;
export fn sliceContainsIsize(s: &[]isize, target: isize): bool;
export fn sliceIsSortedIsize(s: &[]isize): bool;
export fn sliceBinarySearchIsize(s: &[]isize, target: isize): usize?;
export fn sliceMinIsize(s: &[]isize): isize?;
export fn sliceMaxIsize(s: &[]isize): isize?;
export fn sliceReverseCopyIsize(s: &[]isize): []isize;
export fn strEq(a: &[]u8, b: &[]u8): bool;
export fn strCmp(a: &[]u8, b: &[]u8): Ordering;
export fn strGet(s: &[]u8, start: usize, end: usize): (&[]u8)?;
export fn strGetFrom(s: &[]u8, start: usize): (&[]u8)?;
export fn strGetUpTo(s: &[]u8, end: usize): (&[]u8)?;
export fn strSplitAt(s: &[]u8, mid: usize): [&[]u8, &[]u8]?;
export fn strStartsWith(s: &[]u8, pat: &[]u8): bool;
export fn strEndsWith(s: &[]u8, pat: &[]u8): bool;
export fn strStripPrefix(s: &[]u8, pat: &[]u8): (&[]u8)?;
export fn strStripSuffix(s: &[]u8, pat: &[]u8): (&[]u8)?;
export fn strTrimStart(s: &[]u8): &[]u8;
export fn strTrimEnd(s: &[]u8): &[]u8;
export fn strTrim(s: &[]u8): &[]u8;
export fn strTrimStartMatches(s: &[]u8, pat: &[]u8): &[]u8;
export fn strTrimEndMatches(s: &[]u8, pat: &[]u8): &[]u8;
export fn strTrimMatches(s: &[]u8, pat: &[]u8): &[]u8;
export fn strFind(s: &[]u8, pat: &[]u8): usize?;
export fn strRFind(s: &[]u8, pat: &[]u8): usize?;
export fn strContains(s: &[]u8, pat: &[]u8): bool;
export fn strSplitOnce(s: &[]u8, pat: &[]u8): [&[]u8, &[]u8]?;
export fn strRSplitOnce(s: &[]u8, pat: &[]u8): [&[]u8, &[]u8]?;
export class StrSplit {
    rem: &[]u8,
    pat: &[]u8,
    finished: bool,
    fn new(s: &[]u8, pat: &[]u8): StrSplit;
    fn next(_: auto): (&[]u8)?;
}

export class StrRSplit {
    rem: &[]u8,
    pat: &[]u8,
    finished: bool,
    fn new(s: &[]u8, pat: &[]u8): StrRSplit;
    fn next(_: auto): (&[]u8)?;
}

export class StrSplitTerminator {
    rem: &[]u8,
    pat: &[]u8,
    finished: bool,
    fn new(s: &[]u8, pat: &[]u8): StrSplitTerminator;
    fn next(_: auto): (&[]u8)?;
}

export class StrChars {
    rem: &[]u8,
    fn new(s: &[]u8): StrChars;
    fn asStr(): &[]u8;
    fn next(_: auto): u32?;
    fn nextBack(_: auto): u32?;
    fn count(_: auto): usize;
}

export class CharIndex {
    index: usize,
    ch: u32,
}

export class StrCharIndices {
    rem: &[]u8,
    offset: usize,
    fn new(s: &[]u8): StrCharIndices;
    fn next(_: auto): CharIndex?;
}

export class StrLines {
    rem: &[]u8,
    fn new(s: &[]u8): StrLines;
    fn next(_: auto): (&[]u8)?;
}

export fn concatStrs(parts: &[]&[]u8): []u8;
export fn joinStrs(sep: &[]u8, parts: &[]&[]u8): []u8;
export fn repeatStr(s: &[]u8, count: usize): []u8;
