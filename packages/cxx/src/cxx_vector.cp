// packages/cxx/src/cxx_vector.cp — Binding to C++ std::vector<T>
// Ported 1:1 from crates.io/cxx@1.0.206 (src/cxx_vector.rs & src/vector.rs)

import { CpVec } from "cap:collections";

/// Supported C++ `std::vector<T>` element ABI classifications (mirrors `cxx::vector::VectorElement`).
pub enum VectorElementKind {
    U8,
    U16,
    U32,
    U64,
    Usize,
    I8,
    I16,
    I32,
    I64,
    Isize,
    F32,
    F64,
    CxxString,
    ExternTrivial,
    ExternOpaque,
}

/// Returns the C++ type name for a `VectorElementKind` (e.g., `"uint8_t"`, `"std::string"`).
pub fn vectorElementCppName(kind: VectorElementKind): string {
    match (kind) {
        VectorElementKind.U8 => return "uint8_t",
        VectorElementKind.U16 => return "uint16_t",
        VectorElementKind.U32 => return "uint32_t",
        VectorElementKind.U64 => return "uint64_t",
        VectorElementKind.Usize => return "size_t",
        VectorElementKind.I8 => return "int8_t",
        VectorElementKind.I16 => return "int16_t",
        VectorElementKind.I32 => return "int32_t",
        VectorElementKind.I64 => return "int64_t",
        VectorElementKind.Isize => return "ptrdiff_t",
        VectorElementKind.F32 => return "float",
        VectorElementKind.F64 => return "double",
        VectorElementKind.CxxString => return "std::string",
        VectorElementKind.ExternTrivial => return "extern_trivial",
        VectorElementKind.ExternOpaque => return "extern_opaque",
    }
}

/// Forward iterator over elements of a `CxxVector<T>` (mirrors `cxx::vector::Iter`).
pub struct CxxVectorIter<T> {
    pub slice: []const T;
    pub index: usize;

    pub static fn fromSlice(slice: []const T): CxxVectorIter<T> {
        return CxxVectorIter<T> { slice: slice, index: 0 };
    }

    pub fn next(*_): T? {
        if (_.index >= _.slice.len) {
            return null;
        }
        const item = _.slice[_.index];
        _.index += 1;
        return item;
    }

    pub fn remaining(): usize {
        if (_.index >= _.slice.len) {
            return 0;
        }
        return _.slice.len - _.index;
    }
}

/// Binding to C++ `std::vector<T>` (mirrors `cxx::CxxVector<T>`).
pub struct CxxVector<T> {
    pub items: CpVec<T>;

    /// Creates an empty `CxxVector<T>` (mirrors `CxxVector::new()`).
    pub static fn new(): CxxVector<T> {
        return CxxVector<T> {
            items: CpVec<T>.new(),
        };
    }

    /// Creates an empty `CxxVector<T>` with pre-allocated capacity.
    pub static fn withCapacity(cap: usize): CxxVector<T> {
        return CxxVector<T> {
            items: CpVec<T>.withCapacity(cap),
        };
    }

    /// Creates a `CxxVector<T>` populated from a slice.
    pub static fn fromSlice(src: []const T): CxxVector<T> {
        let v = CpVec<T>.withCapacity(src.len);
        let i: usize = 0;
        while (i < src.len) {
            v.push(src[i]);
            i += 1;
        }
        return CxxVector<T> { items: v };
    }

    pub fn deinit(*_) {
        _.items.deinit();
    }

    /// Returns the number of elements in the vector (`std::vector::size()`).
    pub fn len(): usize {
        return _.items.len;
    }

    /// Returns true if the vector contains no elements (`std::vector::empty()`).
    pub fn isEmpty(): bool {
        return _.items.len == 0;
    }

    /// Returns a copy of the element at `index`, or `null` if out of bounds (`CxxVector::get`).
    pub fn get(index: usize): T? {
        if (index >= _.items.len) {
            return null;
        }
        return _.items.get(index);
    }

    /// Returns a mutable borrow to the element at `index`, or `null` if out of bounds (`CxxVector::index_mut`).
    pub fn getMut(*_, index: usize): (*T)? {
        if (index >= _.items.len) {
            return null;
        }
        return _.items.getMut(index);
    }

    /// Sets the element at `index`. Returns `false` if out of bounds.
    pub fn set(*_, index: usize, value: T): bool {
        if (index >= _.items.len) {
            return false;
        }
        _.items.set(index, value);
        return true;
    }

    /// Returns the first element, or `null` if empty.
    pub fn first(): T? {
        return _.get(0);
    }

    /// Returns the last element, or `null` if empty.
    pub fn last(): T? {
        if (_.items.len == 0) {
            return null;
        }
        return _.get(_.items.len - 1);
    }

    /// Appends an element to the back of the vector (`std::vector::push_back`).
    pub fn push(*_, value: T) {
        _.items.push(value);
    }

    /// Removes and returns the last element, or `null` if empty (`std::vector::pop_back`).
    pub fn pop(*_): T? {
        return _.items.pop();
    }

    /// Removes all elements from the vector (`std::vector::clear`).
    pub fn clear(*_) {
        _.items.clear();
    }

    /// Returns a contiguous read-only slice over the elements (`CxxVector::as_slice`).
    pub fn asSlice(): []const T {
        return _.items.asSlice();
    }

    /// Returns a forward iterator over the elements (`CxxVector::iter`).
    pub fn iter(): CxxVectorIter<T> {
        return CxxVectorIter<T>.fromSlice(_.items.asSlice());
    }

    /// Reverses the elements in place.
    pub fn reverse(*_) {
        if (_.items.len <= 1) {
            return;
        }
        let lo: usize = 0;
        let hi: usize = _.items.len - 1;
        while (lo < hi) {
            const a = _.items.get(lo);
            const b = _.items.get(hi);
            if (va := a) {
                if (vb := b) {
                    _.items.set(lo, vb);
                    _.items.set(hi, va);
                }
            }
            lo += 1;
            hi -= 1;
        }
    }

    /// Swaps the contents of two `CxxVector<T>` instances.
    pub fn swapWith(*_, other: *CxxVector<T>) {
        let tmp = CpVec<T>.withCapacity(_.items.len);
        let i: usize = 0;
        while (i < _.items.len) {
            if (v := _.items.get(i)) {
                tmp.push(v);
            }
            i += 1;
        }
        _.items.clear();
        let j: usize = 0;
        while (j < other.items.len) {
            if (v := other.items.get(j)) {
                _.items.push(v);
            }
            j += 1;
        }
        other.items.clear();
        let k: usize = 0;
        while (k < tmp.len) {
            if (v := tmp.get(k)) {
                other.items.push(v);
            }
            k += 1;
        }
        tmp.deinit();
    }
}
