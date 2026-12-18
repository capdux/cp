// packages/cxx/src/bridge_spec.cp — #[cxx::bridge] declaration AST, shared structs/enums, and safety validation
// Ported 1:1 from crates.io/cxx@1.0.206 (src/lib.rs bridge contract & UI safety rules)

import { CpVec } from "cap:collections";
import { ExternTypeKind, CxxTypeId } from "./extern_type.cp";

/// Language side for an `extern` block inside `#[cxx::bridge]`.
pub enum BridgeLang {
    Rust,
    Cxx,
}

/// Header include kind (`#include "foo.h"` vs `#include <vector>`).
pub enum IncludeKind {
    Quoted,
    Bracketed,
}

/// Header inclusion directive (`include!("path/to/header.h")`).
pub struct BridgeInclude {
    pub path: string;
    pub kind: IncludeKind;

    pub static fn quoted(path: string): BridgeInclude {
        return BridgeInclude { path: path, kind: IncludeKind.Quoted };
    }

    pub static fn bracketed(path: string): BridgeInclude {
        return BridgeInclude { path: path, kind: IncludeKind.Bracketed };
    }
}

/// Field inside a shared `#[cxx::bridge]` struct.
pub struct BridgeField {
    pub name: string;
    pub rust_type: string;
    pub cpp_type: string;

    pub static fn create(name: string, rust_type: string, cpp_type: string): BridgeField {
        return BridgeField {
            name: name,
            rust_type: rust_type,
            cpp_type: cpp_type,
        };
    }
}

/// Shared data struct visible to both Rust/CP and C++ (passed by value with identical layout).
pub struct SharedStructSpec {
    pub name: string;
    pub namespace: string;
    pub fields: CpVec<BridgeField>;
    pub derive_clone: bool;
    pub derive_debug: bool;
    pub derive_partial_eq: bool;

    pub static fn new(name: string, namespace: string): SharedStructSpec {
        return SharedStructSpec {
            name: name,
            namespace: namespace,
            fields: CpVec<BridgeField>.new(),
            derive_clone: false,
            derive_debug: false,
            derive_partial_eq: false,
        };
    }

    pub fn deinit(*_) {
        _.fields.deinit();
    }

    pub fn addField(*_, name: string, rust_type: string, cpp_type: string) {
        _.fields.push(BridgeField.create(name, rust_type, cpp_type));
    }

    pub fn fieldCount(): usize {
        return _.fields.len;
    }
}

/// Variant inside a shared `#[cxx::bridge]` enum.
pub struct SharedEnumVariant {
    pub name: string;
    pub value: i64;
}

/// Shared C-like enum visible to both Rust/CP and C++ (`enum class Name : uint8_t`).
pub struct SharedEnumSpec {
    pub name: string;
    pub namespace: string;
    pub repr_cpp: string;
    pub repr_rust: string;
    pub variants: CpVec<SharedEnumVariant>;

    pub static fn new(name: string, namespace: string, repr_rust: string, repr_cpp: string): SharedEnumSpec {
        return SharedEnumSpec {
            name: name,
            namespace: namespace,
            repr_cpp: repr_cpp,
            repr_rust: repr_rust,
            variants: CpVec<SharedEnumVariant>.new(),
        };
    }

    pub fn deinit(*_) {
        _.variants.deinit();
    }

    pub fn addVariant(*_, name: string, value: i64) {
        _.variants.push(SharedEnumVariant { name: name, value: value });
    }

    pub fn variantCount(): usize {
        return _.variants.len;
    }
}

/// Parameter of a bridged function.
pub struct BridgeParam {
    pub name: string;
    pub rust_type: string;
    pub cpp_type: string;
}

/// Function declaration inside `extern "Rust"` or `extern "C++"` block.
pub struct BridgeFnSpec {
    pub lang: BridgeLang;
    pub name: string;
    pub namespace: string;
    pub receiver: string;
    pub params: CpVec<BridgeParam>;
    pub ret_rust: string;
    pub ret_cpp: string;
    pub is_unsafe: bool;
    pub throws_exception: bool;

    pub static fn new(lang: BridgeLang, name: string, ret_rust: string, ret_cpp: string): BridgeFnSpec {
        return BridgeFnSpec {
            lang: lang,
            name: name,
            namespace: "",
            receiver: "",
            params: CpVec<BridgeParam>.new(),
            ret_rust: ret_rust,
            ret_cpp: ret_cpp,
            is_unsafe: false,
            throws_exception: false,
        };
    }

    pub fn deinit(*_) {
        _.params.deinit();
    }

    pub fn addParam(*_, name: string, rust_type: string, cpp_type: string) {
        _.params.push(BridgeParam {
            name: name,
            rust_type: rust_type,
            cpp_type: cpp_type,
        });
    }

    pub fn isMethod(): bool {
        return _.receiver.len > 0;
    }
}

/// Opaque or trivial extern type declared inside `extern "C++"` or `extern "Rust"`.
pub struct BridgeExternType {
    pub lang: BridgeLang;
    pub name: string;
    pub namespace: string;
    pub kind: ExternTypeKind;
    pub type_id: CxxTypeId;

    pub static fn create(lang: BridgeLang, name: string, namespace: string, kind: ExternTypeKind): BridgeExternType {
        return BridgeExternType {
            lang: lang,
            name: name,
            namespace: namespace,
            kind: kind,
            type_id: CxxTypeId.of(name),
        };
    }
}

/// Validation error reported when checking a `BridgeModule` against `cxx` safety rules.
pub struct BridgeValidationError {
    pub code: string;
    pub message: string;
    pub symbol: string;
}

/// Complete `#[cxx::bridge]` module specification.
pub struct BridgeModule {
    pub module_name: string;
    pub namespace: string;
    pub includes: CpVec<BridgeInclude>;
    pub shared_structs: CpVec<SharedStructSpec>;
    pub shared_enums: CpVec<SharedEnumSpec>;
    pub extern_types: CpVec<BridgeExternType>;
    pub functions: CpVec<BridgeFnSpec>;

    pub static fn new(module_name: string, namespace: string): BridgeModule {
        return BridgeModule {
            module_name: module_name,
            namespace: namespace,
            includes: CpVec<BridgeInclude>.new(),
            shared_structs: CpVec<SharedStructSpec>.new(),
            shared_enums: CpVec<SharedEnumSpec>.new(),
            extern_types: CpVec<BridgeExternType>.new(),
            functions: CpVec<BridgeFnSpec>.new(),
        };
    }

    pub fn deinit(*_) {
        _.includes.deinit();
        while (_.shared_structs.len > 0) {
            const last = _.shared_structs.len - 1;
            if (s := _.shared_structs.getMut(last)) {
                s.deinit();
            }
            * = _.shared_structs.pop();
        }
        _.shared_structs.deinit();
        while (_.shared_enums.len > 0) {
            const last = _.shared_enums.len - 1;
            if (e := _.shared_enums.getMut(last)) {
                e.deinit();
            }
            * = _.shared_enums.pop();
        }
        _.shared_enums.deinit();
        _.extern_types.deinit();
        while (_.functions.len > 0) {
            const last = _.functions.len - 1;
            if (f := _.functions.getMut(last)) {
                f.deinit();
            }
            * = _.functions.pop();
        }
        _.functions.deinit();
    }

    pub fn addInclude(*_, inc: BridgeInclude) {
        _.includes.push(inc);
    }

    pub fn addSharedStruct(*_, spec: SharedStructSpec) {
        _.shared_structs.push(spec);
    }

    pub fn addSharedEnum(*_, spec: SharedEnumSpec) {
        _.shared_enums.push(spec);
    }

    pub fn addExternType(*_, ty: BridgeExternType) {
        _.extern_types.push(ty);
    }

    pub fn addFunction(*_, func: BridgeFnSpec) {
        _.functions.push(func);
    }

    /// Validates `cxx` bridge invariants (no empty shared structs/enums, no duplicate function names).
    pub fn validate(): CpVec<BridgeValidationError> {
        let errs = CpVec<BridgeValidationError>.new();

        // Check shared structs have at least one field
        let i: usize = 0;
        while (i < _.shared_structs.len) {
            if (s := _.shared_structs.get(i)) {
                if (s.fields.len == 0) {
                    errs.push(BridgeValidationError {
                        code: "CXX001",
                        message: "shared struct must have at least one field",
                        symbol: s.name,
                    });
                }
            }
            i += 1;
        }

        // Check shared enums have at least one variant
        let ei: usize = 0;
        while (ei < _.shared_enums.len) {
            if (e := _.shared_enums.get(ei)) {
                if (e.variants.len == 0) {
                    errs.push(BridgeValidationError {
                        code: "CXX002",
                        message: "shared enum must have at least one variant",
                        symbol: e.name,
                    });
                }
            }
            ei += 1;
        }

        // Check duplicate function names within same language & receiver
        let fi: usize = 0;
        while (fi < _.functions.len) {
            if (f1 := _.functions.get(fi)) {
                let fj = fi + 1;
                while (fj < _.functions.len) {
                    if (f2 := _.functions.get(fj)) {
                        if (f1.name == f2.name && f1.receiver == f2.receiver && f1.lang == f2.lang) {
                            errs.push(BridgeValidationError {
                                code: "CXX003",
                                message: "duplicate function declaration in cxx::bridge",
                                symbol: f1.name,
                            });
                        }
                    }
                    fj += 1;
                }
            }
            fi += 1;
        }

        return errs;
    }
}
