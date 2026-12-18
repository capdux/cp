// packages/cxx/src/bridge_codegen.cp — C++ header (.h) and source (.cc) bridge code generator
// Emits standard C++11/17 cxxbridge1 headers and extern "C" thunks from a BridgeModule

import { CpVec } from "cap:collections";
import {
    BridgeModule,
    BridgeLang,
    IncludeKind,
    SharedStructSpec,
    SharedEnumSpec,
    BridgeFnSpec,
} from "./bridge_spec.cp";

/// Growable text buffer for generated C++ header/source code.
pub struct CppCodeBuf {
    pub bytes: CpVec<u8>;

    pub static fn new(): CppCodeBuf {
        return CppCodeBuf { bytes: CpVec<u8>.withCapacity(512) };
    }

    pub fn deinit(*_) {
        _.bytes.deinit();
    }

    pub fn pushStr(*_, s: string) {
        let i: usize = 0;
        while (i < s.len) {
            _.bytes.push(s[i]);
            i += 1;
        }
    }

    pub fn pushLine(*_, s: string) {
        _.pushStr(s);
        _.bytes.push(@as(u8, 10));
    }

    pub fn pushI64(*_, value: i64) {
        let uv: u64 = 0;
        if (value < 0) {
            _.bytes.push(@as(u8, 45));
            uv = @intCast(-value);
        } else {
            uv = @intCast(value);
        }
        if (uv == 0) {
            _.bytes.push(@as(u8, 48));
            return;
        }
        let digits: [24]u8 = [0; 24];
        let count: usize = 0;
        while (uv > 0 && count < 24) {
            digits[count] = @intCast(48 + (uv % 10));
            uv = uv / 10;
            count += 1;
        }
        while (count > 0) {
            count -= 1;
            _.bytes.push(digits[count]);
        }
    }

    pub fn asString(): string {
        return _.bytes.asSlice();
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn contains(needle: string): bool {
        const hay = _.bytes.asSlice();
        if (needle.len == 0) return true;
        if (needle.len > hay.len) return false;
        let i: usize = 0;
        const limit = hay.len - needle.len;
        while (i <= limit) {
            let j: usize = 0;
            let ok = true;
            while (j < needle.len) {
                if (hay[i + j] != needle[j]) {
                    ok = false;
                    break;
                }
                j += 1;
            }
            if (ok) return true;
            i += 1;
        }
        return false;
    }
}

/// Generated C++ header + implementation pair produced by `generateBridgeCpp`.
pub struct GeneratedBridgeCpp {
    pub header: CppCodeBuf;
    pub source: CppCodeBuf;

    pub fn deinit(*_) {
        _.header.deinit();
        _.source.deinit();
    }

    pub fn headerText(): string {
        return _.header.asString();
    }

    pub fn sourceText(): string {
        return _.source.asString();
    }
}

fn emitSharedStructCpp(buf: *CppCodeBuf, spec: SharedStructSpec) {
    buf.pushStr("struct ");
    buf.pushStr(spec.name);
    buf.pushLine(" final {");
    let i: usize = 0;
    while (i < spec.fields.len) {
        if (f := spec.fields.get(i)) {
            buf.pushStr("  ");
            buf.pushStr(f.cpp_type);
            buf.pushStr(" ");
            buf.pushStr(f.name);
            buf.pushLine(";");
        }
        i += 1;
    }
    buf.pushLine("  using IsRelocatable = ::std::true_type;");
    buf.pushLine("};");
    buf.pushLine("");
}

fn emitSharedEnumCpp(buf: *CppCodeBuf, spec: SharedEnumSpec) {
    buf.pushStr("enum class ");
    buf.pushStr(spec.name);
    buf.pushStr(" : ");
    buf.pushStr(spec.repr_cpp);
    buf.pushLine(" {");
    let i: usize = 0;
    while (i < spec.variants.len) {
        if (v := spec.variants.get(i)) {
            buf.pushStr("  ");
            buf.pushStr(v.name);
            buf.pushStr(" = ");
            buf.pushI64(v.value);
            buf.pushLine(",");
        }
        i += 1;
    }
    buf.pushLine("};");
    buf.pushLine("");
}

fn emitFnDeclCpp(buf: *CppCodeBuf, func: BridgeFnSpec) {
    buf.pushStr(func.ret_cpp);
    buf.pushStr(" ");
    buf.pushStr(func.name);
    buf.pushStr("(");
    let i: usize = 0;
    while (i < func.params.len) {
        if (p := func.params.get(i)) {
            if (i > 0) buf.pushStr(", ");
            buf.pushStr(p.cpp_type);
            buf.pushStr(" ");
            buf.pushStr(p.name);
        }
        i += 1;
    }
    if (func.throws_exception) {
        buf.pushLine(");");
    } else {
        buf.pushLine(") noexcept;");
    }
}

/// Generates C++ `.h` header and `.cc` bridge source from a `BridgeModule`.
pub fn generateBridgeCpp(mod: BridgeModule): GeneratedBridgeCpp {
    let hdr = CppCodeBuf.new();
    let src = CppCodeBuf.new();

    hdr.pushLine("#pragma once");
    hdr.pushLine("#include \"rust/cxx.h\"");
    let ii: usize = 0;
    while (ii < mod.includes.len) {
        if (inc := mod.includes.get(ii)) {
            if (inc.kind == IncludeKind.Quoted) {
                hdr.pushStr("#include \"");
                hdr.pushStr(inc.path);
                hdr.pushLine("\"");
            } else {
                hdr.pushStr("#include <");
                hdr.pushStr(inc.path);
                hdr.pushLine(">");
            }
        }
        ii += 1;
    }
    hdr.pushLine("");

    if (mod.namespace.len > 0) {
        hdr.pushStr("namespace ");
        hdr.pushStr(mod.namespace);
        hdr.pushLine(" {");
    }

    // Shared structs
    let si: usize = 0;
    while (si < mod.shared_structs.len) {
        if (s := mod.shared_structs.get(si)) {
            emitSharedStructCpp(*hdr, s);
        }
        si += 1;
    }

    // Shared enums
    let ei: usize = 0;
    while (ei < mod.shared_enums.len) {
        if (e := mod.shared_enums.get(ei)) {
            emitSharedEnumCpp(*hdr, e);
        }
        ei += 1;
    }

    // Extern "Rust" declarations in header
    let fi: usize = 0;
    while (fi < mod.functions.len) {
        if (f := mod.functions.get(fi)) {
            if (f.lang == BridgeLang.Rust) {
                emitFnDeclCpp(*hdr, f);
            }
        }
        fi += 1;
    }

    if (mod.namespace.len > 0) {
        hdr.pushStr("} // namespace ");
        hdr.pushLine(mod.namespace);
    }

    // Generate .cc extern "C" trampoline thunks
    src.pushStr("// Generated cxxbridge1 source for module: ");
    src.pushLine(mod.module_name);
    src.pushLine("extern \"C\" {");
    let ci: usize = 0;
    while (ci < mod.functions.len) {
        if (f := mod.functions.get(ci)) {
            src.pushStr("  ");
            src.pushStr(f.ret_cpp);
            src.pushStr(" cxxbridge1$");
            src.pushStr(mod.module_name);
            src.pushStr("$");
            src.pushStr(f.name);
            src.pushStr("(");
            let pi: usize = 0;
            while (pi < f.params.len) {
                if (p := f.params.get(pi)) {
                    if (pi > 0) src.pushStr(", ");
                    src.pushStr(p.cpp_type);
                    src.pushStr(" ");
                    src.pushStr(p.name);
                }
                pi += 1;
            }
            src.pushLine(") noexcept;");
        }
        ci += 1;
    }
    src.pushLine("} // extern \"C\"");

    return GeneratedBridgeCpp {
        header: hdr,
        source: src,
    };
}
