// packages/cxx/src/extern_type.cp — ExternType, TypeId, Opaque, and C++/Rust bridge type registry
// Ported 1:1 from crates.io/cxx@1.0.206 (src/extern_type.rs, src/type_id.rs, src/opaque.rs, src/macros/assert.rs)

import { CpVec } from "cap:collections";
import { cxxHashBytes } from "./lossy.cp";

/// Extern C++ type passing convention (mirrors `cxx::kind::Trivial` vs `cxx::kind::Opaque`).
pub enum ExternTypeKind {
    /// Relocatable value type that may be passed by value across the FFI boundary.
    Trivial,
    /// Non-movable / pinned C++ type that may only cross FFI behind references or smart pointers.
    Opaque,
}

/// Canonical type identifier computed from a C++ qualified name (mirrors `cxx::type_id!`).
pub struct CxxTypeId {
    pub qualified_name: string;
    pub hash_id: u64;

    /// Computes a `CxxTypeId` for a C++ qualified name (e.g., `"org::example::Widget"`).
    pub static fn of(qualified_name: string): CxxTypeId {
        return CxxTypeId {
            qualified_name: qualified_name,
            hash_id: cxxHashBytes(qualified_name),
        };
    }

    pub fn eq(other: CxxTypeId): bool {
        return _.hash_id == other.hash_id && _.qualified_name == other.qualified_name;
    }

    pub fn hash(): u64 {
        return _.hash_id;
    }
}

/// Descriptor for a registered C++ `ExternType` (mirrors `unsafe impl ExternType for T`).
pub struct ExternTypeEntry {
    pub type_id: CxxTypeId;
    pub kind: ExternTypeKind;
    pub size_bytes: usize;
    pub align_bytes: usize;
    pub is_send: bool;
    pub is_sync: bool;

    pub static fn trivial(name: string, size_bytes: usize, align_bytes: usize): ExternTypeEntry {
        return ExternTypeEntry {
            type_id: CxxTypeId.of(name),
            kind: ExternTypeKind.Trivial,
            size_bytes: size_bytes,
            align_bytes: align_bytes,
            is_send: true,
            is_sync: true,
        };
    }

    pub static fn opaqueType(name: string): ExternTypeEntry {
        return ExternTypeEntry {
            type_id: CxxTypeId.of(name),
            kind: ExternTypeKind.Opaque,
            size_bytes: 0,
            align_bytes: 1,
            is_send: false,
            is_sync: false,
        };
    }

    pub fn isTrivial(): bool {
        return _.kind == ExternTypeKind.Trivial;
    }

    pub fn isOpaque(): bool {
        return _.kind == ExternTypeKind.Opaque;
    }

    /// Validates that a trivial `ExternType` matches the expected C++ `sizeof` and `alignof`.
    pub fn verifyTrivialLayout(expected_size: usize, expected_align: usize): bool {
        if (_.kind != ExternTypeKind.Trivial) {
            return false;
        }
        return _.size_bytes == expected_size && _.align_bytes == expected_align;
    }
}

/// Marker handle for an opaque C++ type that cannot be moved by value (mirrors `cxx::Opaque`).
pub struct OpaqueHandle {
    pub type_id: CxxTypeId;
    pub raw_address: usize;
    pub pinned: bool;

    pub static fn create(cpp_type_name: string, raw_address: usize): OpaqueHandle {
        return OpaqueHandle {
            type_id: CxxTypeId.of(cpp_type_name),
            raw_address: raw_address,
            pinned: true,
        };
    }

    pub fn isNull(): bool {
        return _.raw_address == 0;
    }

    pub fn isPinned(): bool {
        return _.pinned;
    }
}

/// Registry of `ExternType` declarations in a `#[cxx::bridge]` module.
pub struct ExternTypeRegistry {
    pub entries: CpVec<ExternTypeEntry>;

    pub static fn new(): ExternTypeRegistry {
        return ExternTypeRegistry {
            entries: CpVec<ExternTypeEntry>.new(),
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
    }

    /// Registers an `ExternTypeEntry`. Returns `false` if a type with the same `CxxTypeId` already exists.
    pub fn register(*_, entry: ExternTypeEntry): bool {
        if (_.findByName(entry.type_id.qualified_name) != null) {
            return false;
        }
        _.entries.push(entry);
        return true;
    }

    /// Looks up a registered `ExternTypeEntry` by qualified C++ name.
    pub fn findByName(name: string): ExternTypeEntry? {
        const target = CxxTypeId.of(name);
        let i: usize = 0;
        while (i < _.entries.len) {
            if (e := _.entries.get(i)) {
                if (e.type_id.eq(target)) {
                    return e;
                }
            }
            i += 1;
        }
        return null;
    }

    /// Looks up a registered `ExternTypeEntry` by 64-bit `CxxTypeId` hash.
    pub fn findById(id: CxxTypeId): ExternTypeEntry? {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (e := _.entries.get(i)) {
                if (e.type_id.eq(id)) {
                    return e;
                }
            }
            i += 1;
        }
        return null;
    }

    pub fn len(): usize {
        return _.entries.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.len == 0;
    }
}

/// Static layout assertion result mirroring `cxx::private::verify_extern_type`.
pub struct LayoutAssertion {
    pub passed: bool;
    pub type_name: string;
    pub expected_size: usize;
    pub actual_size: usize;
    pub expected_align: usize;
    pub actual_align: usize;
}

/// Verifies `size` and `align` of a trivial `ExternType` against C++ ABI expectations.
pub fn verifyExternTypeLayout(
    entry: ExternTypeEntry,
    expected_size: usize,
    expected_align: usize,
): LayoutAssertion {
    const ok = entry.verifyTrivialLayout(expected_size, expected_align);
    return LayoutAssertion {
        passed: ok,
        type_name: entry.type_id.qualified_name,
        expected_size: expected_size,
        actual_size: entry.size_bytes,
        expected_align: expected_align,
        actual_align: entry.align_bytes,
    };
}
