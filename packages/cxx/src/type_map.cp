// packages/cxx/src/type_map.cp — Rust/CP <-> C++ primitive and container ABI type mapping & validation
// Ported 1:1 from crates.io/cxx@1.0.206 (src/lib.rs type bridge contract)

import { CpVec } from "cap:collections";

/// Classification of a bridged type across the Rust/CP <-> C++ boundary.
pub enum BridgeTypeCategory {
    Primitive,
    StringLike,
    SliceLike,
    VectorLike,
    SmartPointer,
    SharedStruct,
    SharedEnum,
    OpaqueExtern,
    ResultWrapper,
    Unknown,
}

/// Complete ABI mapping entry between a Rust/CP type and its C++ counterpart.
pub struct TypeMapping {
    pub rust_name: string;
    pub cpp_name: string;
    pub category: BridgeTypeCategory;
    pub size_bytes_64: usize;
    pub align_bytes_64: usize;
    pub pass_by_value: bool;
    pub requires_pin_mut: bool;
}

/// Maps a standard Rust/CP primitive or built-in bridge type name to its C++ counterpart.
pub fn lookupBuiltinTypeMapping(rust_name: string): TypeMapping? {
    if (rust_name == "bool") {
        return TypeMapping { rust_name: "bool", cpp_name: "bool", category: BridgeTypeCategory.Primitive, size_bytes_64: 1, align_bytes_64: 1, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "u8") {
        return TypeMapping { rust_name: "u8", cpp_name: "uint8_t", category: BridgeTypeCategory.Primitive, size_bytes_64: 1, align_bytes_64: 1, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "u16") {
        return TypeMapping { rust_name: "u16", cpp_name: "uint16_t", category: BridgeTypeCategory.Primitive, size_bytes_64: 2, align_bytes_64: 2, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "u32") {
        return TypeMapping { rust_name: "u32", cpp_name: "uint32_t", category: BridgeTypeCategory.Primitive, size_bytes_64: 4, align_bytes_64: 4, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "u64") {
        return TypeMapping { rust_name: "u64", cpp_name: "uint64_t", category: BridgeTypeCategory.Primitive, size_bytes_64: 8, align_bytes_64: 8, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "usize") {
        return TypeMapping { rust_name: "usize", cpp_name: "size_t", category: BridgeTypeCategory.Primitive, size_bytes_64: 8, align_bytes_64: 8, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "i8") {
        return TypeMapping { rust_name: "i8", cpp_name: "int8_t", category: BridgeTypeCategory.Primitive, size_bytes_64: 1, align_bytes_64: 1, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "i16") {
        return TypeMapping { rust_name: "i16", cpp_name: "int16_t", category: BridgeTypeCategory.Primitive, size_bytes_64: 2, align_bytes_64: 2, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "i32") {
        return TypeMapping { rust_name: "i32", cpp_name: "int32_t", category: BridgeTypeCategory.Primitive, size_bytes_64: 4, align_bytes_64: 4, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "i64") {
        return TypeMapping { rust_name: "i64", cpp_name: "int64_t", category: BridgeTypeCategory.Primitive, size_bytes_64: 8, align_bytes_64: 8, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "isize") {
        return TypeMapping { rust_name: "isize", cpp_name: "ptrdiff_t", category: BridgeTypeCategory.Primitive, size_bytes_64: 8, align_bytes_64: 8, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "f32") {
        return TypeMapping { rust_name: "f32", cpp_name: "float", category: BridgeTypeCategory.Primitive, size_bytes_64: 4, align_bytes_64: 4, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "f64") {
        return TypeMapping { rust_name: "f64", cpp_name: "double", category: BridgeTypeCategory.Primitive, size_bytes_64: 8, align_bytes_64: 8, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "String" || rust_name == "RustString") {
        return TypeMapping { rust_name: "String", cpp_name: "rust::String", category: BridgeTypeCategory.StringLike, size_bytes_64: 24, align_bytes_64: 8, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "&str" || rust_name == "RustStr" || rust_name == "string") {
        return TypeMapping { rust_name: "&str", cpp_name: "rust::Str", category: BridgeTypeCategory.StringLike, size_bytes_64: 16, align_bytes_64: 8, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "CxxString") {
        return TypeMapping { rust_name: "CxxString", cpp_name: "std::string", category: BridgeTypeCategory.StringLike, size_bytes_64: 32, align_bytes_64: 8, pass_by_value: false, requires_pin_mut: true };
    }
    if (rust_name == "CxxVector") {
        return TypeMapping { rust_name: "CxxVector", cpp_name: "std::vector", category: BridgeTypeCategory.VectorLike, size_bytes_64: 24, align_bytes_64: 8, pass_by_value: false, requires_pin_mut: true };
    }
    if (rust_name == "UniquePtr") {
        return TypeMapping { rust_name: "UniquePtr", cpp_name: "std::unique_ptr", category: BridgeTypeCategory.SmartPointer, size_bytes_64: 8, align_bytes_64: 8, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "SharedPtr") {
        return TypeMapping { rust_name: "SharedPtr", cpp_name: "std::shared_ptr", category: BridgeTypeCategory.SmartPointer, size_bytes_64: 16, align_bytes_64: 8, pass_by_value: true, requires_pin_mut: false };
    }
    if (rust_name == "WeakPtr") {
        return TypeMapping { rust_name: "WeakPtr", cpp_name: "std::weak_ptr", category: BridgeTypeCategory.SmartPointer, size_bytes_64: 16, align_bytes_64: 8, pass_by_value: true, requires_pin_mut: false };
    }
    return null;
}

/// Maps a standard C++ type name back to its canonical Rust/CP bridge type name.
pub fn cppToRustTypeName(cpp_name: string): string? {
    if (cpp_name == "bool") return "bool";
    if (cpp_name == "uint8_t") return "u8";
    if (cpp_name == "uint16_t") return "u16";
    if (cpp_name == "uint32_t") return "u32";
    if (cpp_name == "uint64_t") return "u64";
    if (cpp_name == "size_t") return "usize";
    if (cpp_name == "int8_t") return "i8";
    if (cpp_name == "int16_t") return "i16";
    if (cpp_name == "int32_t") return "i32";
    if (cpp_name == "int64_t") return "i64";
    if (cpp_name == "ptrdiff_t") return "isize";
    if (cpp_name == "float") return "f32";
    if (cpp_name == "double") return "f64";
    if (cpp_name == "rust::String") return "String";
    if (cpp_name == "rust::Str") return "&str";
    if (cpp_name == "std::string") return "CxxString";
    if (cpp_name == "void") return "()";
    return null;
}

/// Returns true if a given Rust/CP type is a built-in primitive supported by `cxx`.
pub fn isCxxPrimitive(rust_name: string): bool {
    if (m := lookupBuiltinTypeMapping(rust_name)) {
        return m.category == BridgeTypeCategory.Primitive;
    }
    return false;
}

/// Returns true if a C++ type requires `Pin<&mut T>` for mutable access in Rust/CP.
pub fn requiresPinnedMut(rust_name: string): bool {
    if (m := lookupBuiltinTypeMapping(rust_name)) {
        return m.requires_pin_mut;
    }
    return false;
}

/// Computes the standard C struct size & alignment (following System V / MSVC natural alignment rules)
/// for a sequence of field type names.
pub struct ComputedStructLayout {
    pub total_size: usize;
    pub max_align: usize;
    pub field_count: usize;
    pub all_fields_known: bool;
}

fn alignUpSize(offset: usize, alignment: usize): usize {
    if (alignment <= 1) {
        return offset;
    }
    const rem = offset % alignment;
    if (rem == 0) {
        return offset;
    }
    return offset + (alignment - rem);
}

/// Computes the ABI `sizeof` and `alignof` for a list of primitive/built-in field type names.
pub fn computeSharedStructLayout(field_types: []const string): ComputedStructLayout {
    let offset: usize = 0;
    let max_align: usize = 1;
    let all_known = true;
    let i: usize = 0;
    while (i < field_types.len) {
        if (m := lookupBuiltinTypeMapping(field_types[i])) {
            if (m.align_bytes_64 > max_align) {
                max_align = m.align_bytes_64;
            }
            offset = alignUpSize(offset, m.align_bytes_64);
            offset += m.size_bytes_64;
        } else {
            all_known = false;
        }
        i += 1;
    }
    const final_size = alignUpSize(offset, max_align);
    return ComputedStructLayout {
        total_size: final_size,
        max_align: max_align,
        field_count: field_types.len,
        all_fields_known: all_known,
    };
}

/// Namespace path splitter (`"org::example::Widget"` -> `["org", "example", "Widget"]`).
pub fn splitCppNamespace(qualified: string): CpVec<string> {
    let out = CpVec<string>.new();
    let start: usize = 0;
    let i: usize = 0;
    while (i < qualified.len) {
        if (i + 1 < qualified.len && qualified[i] == 58 && qualified[i + 1] == 58) {
            if (i > start) {
                out.push(qualified[start..i]);
            }
            i += 2;
            start = i;
        } else {
            i += 1;
        }
    }
    if (start < qualified.len) {
        out.push(qualified[start..qualified.len]);
    }
    return out;
}

/// Returns true if a C++ identifier is a reserved C++ keyword (prevents invalid bridge names).
pub fn isCppReservedKeyword(name: string): bool {
    if (name == "class" || name == "namespace" || name == "template" || name == "typename") return true;
    if (name == "virtual" || name == "private" || name == "protected" || name == "public") return true;
    if (name == "delete" || name == "new" || name == "operator" || name == "nullptr") return true;
    if (name == "noexcept" || name == "constexpr" || name == "decltype" || name == "friend") return true;
    if (name == "catch" || name == "throw" || name == "try" || name == "this") return true;
    if (name == "auto" || name == "register" || name == "volatile" || name == "mutable") return true;
    if (name == "explicit" || name == "inline" || name == "extern" || name == "static_cast") return true;
    return false;
}

/// Returns a list of all 13 built-in primitive Rust type names supported by `cxx`.
pub fn allPrimitiveTypeNames(): [13]string {
    return [
        "bool", "u8", "u16", "u32", "u64", "usize",
        "i8", "i16", "i32", "i64", "isize", "f32", "f64",
    ];
}

/// Self-checks roundtrip consistency of all 13 primitive Rust <-> C++ type mappings.
pub fn verifyPrimitiveTypeMappings(): bool {
    const names = allPrimitiveTypeNames();
    let i: usize = 0;
    while (i < 13) {
        const rn = names[i];
        const m = lookupBuiltinTypeMapping(rn) ?? return false;
        const back = cppToRustTypeName(m.cpp_name) ?? return false;
        if (back != rn) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Validates a `TypeMapping` for safe by-value return across C++ FFI.
pub fn canReturnByValue(rust_name: string): bool {
    if (m := lookupBuiltinTypeMapping(rust_name)) {
        return m.pass_by_value;
    }
    return false;
}

/// Returns the expected 64-bit size in bytes for a built-in bridge type, or `null` if unknown.
pub fn builtinSizeBytes64(rust_name: string): usize? {
    if (m := lookupBuiltinTypeMapping(rust_name)) {
        return m.size_bytes_64;
    }
    return null;
}

/// Returns the expected 64-bit alignment in bytes for a built-in bridge type, or `null` if unknown.
pub fn builtinAlignBytes64(rust_name: string): usize? {
    if (m := lookupBuiltinTypeMapping(rust_name)) {
        return m.align_bytes_64;
    }
    return null;
}

/// Diagnostic result emitted by `CxxTypeChecker` when validating bridged signatures.
pub struct TypeCheckIssue {
    pub code: string;
    pub symbol: string;
    pub reason: string;
}

/// Validates C++/Rust type compatibility, reserved keywords, and by-value safety rules.
pub struct CxxTypeChecker {
    pub issues: CpVec<TypeCheckIssue>;
    pub checked_count: usize;

    pub static fn new(): CxxTypeChecker {
        return CxxTypeChecker {
            issues: CpVec<TypeCheckIssue>.new(),
            checked_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.issues.deinit();
    }

    pub fn isClean(): bool {
        return _.issues.len == 0;
    }

    pub fn issueCount(): usize {
        return _.issues.len;
    }

    /// Checks whether an identifier is safe to emit in generated C++ headers.
    pub fn checkIdentifier(*_, ident: string): bool {
        _.checked_count += 1;
        if (ident.len == 0) {
            _.issues.push(TypeCheckIssue {
                code: "CXX_ID_EMPTY",
                symbol: ident,
                reason: "identifier cannot be empty in C++ bridge",
            });
            return false;
        }
        if (isCppReservedKeyword(ident)) {
            _.issues.push(TypeCheckIssue {
                code: "CXX_ID_KEYWORD",
                symbol: ident,
                reason: "identifier collides with a C++ reserved keyword",
            });
            return false;
        }
        return true;
    }

    /// Checks whether a Rust/CP type is allowed to be passed by value across `extern "C++"`.
    pub fn checkByValueParam(*_, param_name: string, rust_type: string): bool {
        _.checked_count += 1;
        if (!_.checkIdentifier(param_name)) {
            return false;
        }
        if (m := lookupBuiltinTypeMapping(rust_type)) {
            if (!m.pass_by_value) {
                _.issues.push(TypeCheckIssue {
                    code: "CXX_BY_VALUE_OPAQUE",
                    symbol: param_name,
                    reason: "non-relocatable C++ type cannot be passed by value; use reference or UniquePtr",
                });
                return false;
            }
            return true;
        }
        return true;
    }

    /// Checks whether a Rust/CP type and C++ type pair agree on built-in ABI mapping.
    pub fn checkTypePair(*_, symbol: string, rust_type: string, cpp_type: string): bool {
        _.checked_count += 1;
        if (m := lookupBuiltinTypeMapping(rust_type)) {
            if (m.cpp_name != cpp_type) {
                _.issues.push(TypeCheckIssue {
                    code: "CXX_TYPE_MISMATCH",
                    symbol: symbol,
                    reason: "C++ type does not match canonical cxx ABI mapping for Rust type",
                });
                return false;
            }
        }
        return true;
    }

    /// Validates a full namespace path (`"org::example::foo"`) ensuring each segment is legal C++.
    pub fn checkNamespace(*_, ns: string): bool {
        _.checked_count += 1;
        if (ns.len == 0) {
            return true;
        }
        let segs = splitCppNamespace(ns);
        defer segs.deinit();
        let all_ok = true;
        let i: usize = 0;
        while (i < segs.len) {
            if (seg := segs.get(i)) {
                if (!_.checkIdentifier(seg)) {
                    all_ok = false;
                }
            }
            i += 1;
        }
        return all_ok;
    }

    pub fn clear(*_) {
        _.issues.clear();
        _.checked_count = 0;
    }
}
