// packages/cxx/src/symbols.cp — cxxbridge1$ ABI symbol catalog and low-level runtime shims
// Ported 1:1 from crates.io/cxx@1.0.206 (src/symbols/{mod,exception,rust_slice,rust_str,rust_string,rust_vec}.rs & build.rs)

import { CpVec } from "cap:collections";
import { CxxString } from "./cxx_string.cp";
import { RustString, RustStr, RustSlice, RustVec } from "./rust_types.cp";
import { CxxException, PtrLen } from "./exception.cp";
import { isValidUtf8 } from "./lossy.cp";

/// Canonical `cxxbridge1$` FFI symbol names exported by the `cxx` runtime (mirrors `src/symbols/*.rs`).
pub const SYM_EXCEPTION: string = "cxxbridge1$exception";
pub const SYM_STRING_NEW: string = "cxxbridge1$string$new";
pub const SYM_STRING_CLONE: string = "cxxbridge1$string$clone";
pub const SYM_STRING_FROM_UTF8: string = "cxxbridge1$string$from_utf8";
pub const SYM_STRING_FROM_UTF16: string = "cxxbridge1$string$from_utf16";
pub const SYM_STRING_FROM_UTF8_LOSSY: string = "cxxbridge1$string$from_utf8_lossy";
pub const SYM_STRING_FROM_UTF16_LOSSY: string = "cxxbridge1$string$from_utf16_lossy";
pub const SYM_STRING_DROP: string = "cxxbridge1$string$drop";
pub const SYM_STRING_PTR: string = "cxxbridge1$string$ptr";
pub const SYM_STRING_LEN: string = "cxxbridge1$string$len";
pub const SYM_STRING_CAPACITY: string = "cxxbridge1$string$capacity";
pub const SYM_STRING_RESERVE_ADDITIONAL: string = "cxxbridge1$string$reserve_additional";
pub const SYM_STRING_RESERVE_TOTAL: string = "cxxbridge1$string$reserve_total";
pub const SYM_STR_VALID: string = "cxxbridge1$str$valid";
pub const SYM_STR_FROM: string = "cxxbridge1$str$from";
pub const SYM_STR_PTR: string = "cxxbridge1$str$ptr";
pub const SYM_STR_LEN: string = "cxxbridge1$str$len";
pub const SYM_SLICE_NEW: string = "cxxbridge1$slice$new";
pub const SYM_SLICE_PTR: string = "cxxbridge1$slice$ptr";
pub const SYM_SLICE_LEN: string = "cxxbridge1$slice$len";
pub const SYM_CXX_STRING_INIT: string = "cxxbridge1$cxx_string$init";
pub const SYM_CXX_STRING_DESTROY: string = "cxxbridge1$cxx_string$destroy";
pub const SYM_CXX_STRING_DATA: string = "cxxbridge1$cxx_string$data";
pub const SYM_CXX_STRING_LENGTH: string = "cxxbridge1$cxx_string$length";
pub const SYM_CXX_STRING_CLEAR: string = "cxxbridge1$cxx_string$clear";
pub const SYM_CXX_STRING_RESERVE_TOTAL: string = "cxxbridge1$cxx_string$reserve_total";
pub const SYM_CXX_STRING_PUSH: string = "cxxbridge1$cxx_string$push";
pub const SYM_ERROR: string = "cxxbridge1$error";

/// Symbol category in the `cxxbridge1` runtime ABI table.
pub enum SymbolCategory {
    Exception,
    RustString,
    RustStr,
    RustSlice,
    RustVec,
    CxxString,
    CxxVector,
    SmartPtr,
}

/// Entry describing one exported C ABI symbol in the `cxx` runtime.
pub struct BridgeSymbol {
    pub name: string;
    pub category: SymbolCategory;
    pub c_signature: string;
    pub is_noexcept: bool;

    pub static fn create(name: string, cat: SymbolCategory, sig: string, noexcept: bool): BridgeSymbol {
        return BridgeSymbol {
            name: name,
            category: cat,
            c_signature: sig,
            is_noexcept: noexcept,
        };
    }
}

/// Returns the standard catalog of `cxxbridge1$` runtime ABI symbols.
pub fn standardRuntimeSymbols(): CpVec<BridgeSymbol> {
    let syms = CpVec<BridgeSymbol>.withCapacity(24);
    syms.push(BridgeSymbol.create(SYM_EXCEPTION, SymbolCategory.Exception, "const char* (const char*, size_t)", true));
    syms.push(BridgeSymbol.create(SYM_ERROR, SymbolCategory.Exception, "PtrLen (const char*, size_t)", true));
    syms.push(BridgeSymbol.create(SYM_STRING_NEW, SymbolCategory.RustString, "void (rust::String*)", true));
    syms.push(BridgeSymbol.create(SYM_STRING_CLONE, SymbolCategory.RustString, "void (rust::String*, const rust::String&)", true));
    syms.push(BridgeSymbol.create(SYM_STRING_FROM_UTF8, SymbolCategory.RustString, "bool (rust::String*, const char*, size_t)", true));
    syms.push(BridgeSymbol.create(SYM_STRING_FROM_UTF8_LOSSY, SymbolCategory.RustString, "void (rust::String*, const char*, size_t)", true));
    syms.push(BridgeSymbol.create(SYM_STRING_DROP, SymbolCategory.RustString, "void (rust::String*)", true));
    syms.push(BridgeSymbol.create(SYM_STRING_PTR, SymbolCategory.RustString, "const char* (const rust::String*)", true));
    syms.push(BridgeSymbol.create(SYM_STRING_LEN, SymbolCategory.RustString, "size_t (const rust::String*)", true));
    syms.push(BridgeSymbol.create(SYM_STRING_CAPACITY, SymbolCategory.RustString, "size_t (const rust::String*)", true));
    syms.push(BridgeSymbol.create(SYM_STR_VALID, SymbolCategory.RustStr, "bool (const char*, size_t)", true));
    syms.push(BridgeSymbol.create(SYM_STR_PTR, SymbolCategory.RustStr, "const char* (const rust::Str*)", true));
    syms.push(BridgeSymbol.create(SYM_STR_LEN, SymbolCategory.RustStr, "size_t (const rust::Str*)", true));
    syms.push(BridgeSymbol.create(SYM_SLICE_NEW, SymbolCategory.RustSlice, "void (void*, const void*, size_t)", true));
    syms.push(BridgeSymbol.create(SYM_SLICE_PTR, SymbolCategory.RustSlice, "const void* (const void*)", true));
    syms.push(BridgeSymbol.create(SYM_SLICE_LEN, SymbolCategory.RustSlice, "size_t (const void*)", true));
    syms.push(BridgeSymbol.create(SYM_CXX_STRING_INIT, SymbolCategory.CxxString, "void (std::string*, const char*, size_t)", true));
    syms.push(BridgeSymbol.create(SYM_CXX_STRING_DESTROY, SymbolCategory.CxxString, "void (std::string*)", true));
    syms.push(BridgeSymbol.create(SYM_CXX_STRING_DATA, SymbolCategory.CxxString, "const char* (const std::string*)", true));
    syms.push(BridgeSymbol.create(SYM_CXX_STRING_LENGTH, SymbolCategory.CxxString, "size_t (const std::string*)", true));
    syms.push(BridgeSymbol.create(SYM_CXX_STRING_CLEAR, SymbolCategory.CxxString, "void (std::string*)", true));
    syms.push(BridgeSymbol.create(SYM_CXX_STRING_PUSH, SymbolCategory.CxxString, "void (std::string*, const char*, size_t)", true));
    return syms;
}

/// Validates a byte slice for `cxxbridge1$str$valid`.
pub fn symbolStrValid(bytes: []const u8): bool {
    return isValidUtf8(bytes);
}

/// Decodes a UTF-16 slice (with surrogate pair handling) into a UTF-8 `RustString`,
/// matching `cxxbridge1$string$from_utf16` and `from_utf16_lossy`.
pub fn decodeUtf16ToRustString(units: []const u16, lossy: bool): RustString? {
    let out = RustString.new();
    let i: usize = 0;
    while (i < units.len) {
        const u = units[i];
        let cp: u32 = 0;
        if (u >= 0xD800 && u <= 0xDBFF) {
            // High surrogate
            if (i + 1 < units.len) {
                const low = units[i + 1];
                if (low >= 0xDC00 && low <= 0xDFFF) {
                    cp = 0x10000 + (((u - 0xD800) as u32) << 10) + ((low - 0xDC00) as u32);
                    i += 2;
                } else if (lossy) {
                    cp = 0xFFFD;
                    i += 1;
                } else {
                    out.deinit();
                    return null;
                }
            } else if (lossy) {
                cp = 0xFFFD;
                i += 1;
            } else {
                out.deinit();
                return null;
            }
        } else if (u >= 0xDC00 && u <= 0xDFFF) {
            // Unpaired low surrogate
            if (lossy) {
                cp = 0xFFFD;
                i += 1;
            } else {
                out.deinit();
                return null;
            }
        } else {
            cp = u as u32;
            i += 1;
        }

        // Encode `cp` as UTF-8
        if (cp < 0x80) {
            out.buf.push(cp as u8);
        } else if (cp < 0x800) {
            out.buf.push((0xC0 | (cp >> 6)) as u8);
            out.buf.push((0x80 | (cp & 0x3F)) as u8);
        } else if (cp < 0x10000) {
            out.buf.push((0xE0 | (cp >> 12)) as u8);
            out.buf.push((0x80 | ((cp >> 6) & 0x3F)) as u8);
            out.buf.push((0x80 | (cp & 0x3F)) as u8);
        } else {
            out.buf.push((0xF0 | (cp >> 18)) as u8);
            out.buf.push((0x80 | ((cp >> 12) & 0x3F)) as u8);
            out.buf.push((0x80 | ((cp >> 6) & 0x3F)) as u8);
            out.buf.push((0x80 | (cp & 0x3F)) as u8);
        }
    }
    return out;
}

/// Converts a `CxxString` into a `RustString` if valid UTF-8, or returns `null` on invalid UTF-8.
pub fn cxxStringToRustString(s: CxxString): RustString? {
    const r = s.toStr();
    if (!r.isOk()) {
        return null;
    }
    return RustString.fromStr(r.text);
}

/// Converts a `RustStr` into a `CxxString`.
pub fn rustStrToCxxString(s: RustStr): CxxString {
    return CxxString.fromStr(s.asStr());
}

/// Build configuration metadata matching `cxx/build.rs`.
pub struct CxxBuildConfig {
    pub cxx_standard: string;
    pub include_dir: string;
    pub cpp_source: string;
    pub version: string;

    pub static fn defaultConfig(): CxxBuildConfig {
        return CxxBuildConfig {
            cxx_standard: "c++11",
            include_dir: "include/cxx.h",
            cpp_source: "src/cxx.cc",
            version: "1.0.206",
        };
    }
}
