// Recursive-descent parser for `#[cxx::bridge]` Rust source files.
// Parses module attributes (`namespace = "..."`), `struct`, `enum`, `extern "Rust"`,
// `unsafe extern "C++"`, `include!("...")`, `type`, `fn`, `impl`, and all CXX types.
// 1:1 port of dtolnay/cxx syntax/parse.rs and bridge/file.rs.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
import { Atom, DeriveTrait, Doc, IncludeKind, Lang, Namespace, Pair, Safety, Span } from "./syntax_atom.cp";
import { CfgExpr, ParsedAttrs } from "./syntax_cfg.cp";
import {
    ApiItem,
    ApiKind,
    BridgeFile,
    CxxType,
    DiscriminantSet,
    EnumItem,
    ExternFnItem,
    ExternTypeItem,
    ImplItem,
    IncludeItem,
    ReceiverItem,
    StructItem,
    TypeAliasItem,
    TypeKind,
    VarItem,
    VariantItem,
} from "./syntax_types.cp";

struct BridgeParser {
    src: []const u8;
    pos: usize;
    line: usize;
    col: usize;
    alloc: std.mem.Allocator;

    pub static fn init(alloc: std.mem.Allocator, src: []const u8): BridgeParser {
        return BridgeParser{
            .src = src,
            .pos = 0,
            .line = 1,
            .col = 1,
            .alloc = alloc,
        };
    }

    fn isEof(): bool {
        return _.pos >= _.src.len;
    }

    fn peek(): u8 {
        if (_.pos >= _.src.len) return 0;
        return _.src[_.pos];
    }

    fn peekAt(off: usize): u8 {
        if (_.pos + off >= _.src.len) return 0;
        return _.src[_.pos + off];
    }

    fn span(): Span {
        return Span.at(_.line, _.col);
    }

    fn advance(*_): u8 {
        if (_.pos >= _.src.len) return 0;
        const c = _.src[_.pos];
        _.pos += 1;
        if (c == '\n') {
            _.line += 1;
            _.col = 1;
        } else {
            _.col += 1;
        }
        return c;
    }

    fn skipWsAndComments(*_) {
        while (!_.isEof()) {
            const c = _.peek();
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                * = _.advance();
            } else if (c == '/' && _.peekAt(1) == '/' && _.peekAt(2) != '/') {
                while (!_.isEof() && _.peek() != '\n') {
                    * = _.advance();
                }
            } else if (c == '/' && _.peekAt(1) == '*') {
                * = _.advance();
                * = _.advance();
                let depth: usize = 1;
                while (!_.isEof() && depth > 0) {
                    if (_.peek() == '/' && _.peekAt(1) == '*') {
                        depth += 1;
                        * = _.advance();
                        * = _.advance();
                    } else if (_.peek() == '*' && _.peekAt(1) == '/') {
                        depth -= 1;
                        * = _.advance();
                        * = _.advance();
                    } else {
                        * = _.advance();
                    }
                }
            } else {
                break;
            }
        }
    }

    fn matchesAt(lit: []const u8): bool {
        if (_.pos + lit.len > _.src.len) return false;
        return std.mem.eql(u8, _.src[_.pos .. _.pos + lit.len], lit);
    }

    fn consumeStr(*_, lit: []const u8): bool {
        _.skipWsAndComments();
        if (!_.matchesAt(lit)) return false;
        let i: usize = 0;
        while (i < lit.len) {
            * = _.advance();
            i += 1;
        }
        return true;
    }

    fn isIdentStart(c: u8): bool {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
    }

    fn isIdentCont(c: u8): bool {
        return _.isIdentStart(c) || (c >= '0' && c <= '9');
    }

    fn parseIdent(*_): ![]const u8 {
        _.skipWsAndComments();
        if (_.matchesAt("r#")) {
            * = _.advance();
            * = _.advance();
        }
        const start = _.pos;
        if (_.isEof() || !_.isIdentStart(_.peek())) {
            return error.ExpectedIdentifier;
        }
        while (!_.isEof() && _.isIdentCont(_.peek())) {
            * = _.advance();
        }
        return _.src[start.._.pos];
    }

    fn peekIdent(): ([]const u8)? {
        let p = _.pos;
        while (p < _.src.len) {
            const c = _.src[p];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                p += 1;
            } else {
                break;
            }
        }
        if (p >= _.src.len || !_.isIdentStart(_.src[p])) {
            return null;
        }
        const start = p;
        while (p < _.src.len && _.isIdentCont(_.src[p])) {
            p += 1;
        }
        return _.src[start..p];
    }

    fn parseStringLiteral(*_): ![]u8 {
        _.skipWsAndComments();
        if (_.peek() != '"') {
            return error.ExpectedStringLiteral;
        }
        * = _.advance();
        let buf = OwnedBytes.init(_.alloc);
        while (!_.isEof()) {
            const c = _.advance();
            if (c == '"') {
                return try buf.toOwnedSlice();
            }
            if (c == '\\' && !_.isEof()) {
                const esc = _.advance();
                switch (esc) {
                    'n' => try buf.appendByte('\n'),
                    'r' => try buf.appendByte('\r'),
                    't' => try buf.appendByte('\t'),
                    '\\' => try buf.appendByte('\\'),
                    '"' => try buf.appendByte('"'),
                    else => try buf.appendByte(esc),
                }
            } else {
                try buf.appendByte(c);
            }
        }
        return error.UnterminatedStringLiteral;
    }

    fn parseInteger(*_): !i128 {
        _.skipWsAndComments();
        let neg = false;
        if (_.peek() == '-') {
            neg = true;
            * = _.advance();
        }
        const start = _.pos;
        let radix: u8 = 10;
        if (_.matchesAt("0x") || _.matchesAt("0X")) {
            radix = 16;
            * = _.advance();
            * = _.advance();
        } else if (_.matchesAt("0b") || _.matchesAt("0B")) {
            radix = 2;
            * = _.advance();
            * = _.advance();
        } else if (_.matchesAt("0o") || _.matchesAt("0O")) {
            radix = 8;
            * = _.advance();
            * = _.advance();
        }
        const num_start = _.pos;
        while (!_.isEof()) {
            const c = _.peek();
            const ok = (c >= '0' && c <= '9') || (radix == 16 && ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) || c == '_';
            if (ok) {
                * = _.advance();
            } else {
                break;
            }
        }
        if (_.pos == num_start && _.pos == start) {
            return error.ExpectedInteger;
        }
        let clean = OwnedBytes.init(_.alloc);
        for (b of _.src[num_start.._.pos]) {
            if (b != '_') try clean.appendByte(b);
        }
        const mag = std.fmt.parseInt(i128, clean.items, radix) catch return error.InvalidInteger;
        return if (neg) -mag else mag;
    }

    fn parseAttrs(*_, attrs: *ParsedAttrs): !void {
        while (true) {
            _.skipWsAndComments();
            if (_.matchesAt("///")) {
                * = _.advance();
                * = _.advance();
                * = _.advance();
                const start = _.pos;
                while (!_.isEof() && _.peek() != '\n') {
                    * = _.advance();
                }
                const doc_line = std.mem.trim(u8, _.src[start.._.pos], " \t\r");
                try attrs.doc.push(_.alloc, doc_line);
                continue;
            }
            if (_.peek() == '#' && _.peekAt(1) == '[') {
                * = _.advance(); // '#'
                * = _.advance(); // '['
                const start = _.pos;
                let depth: usize = 1;
                while (!_.isEof() && depth > 0) {
                    const c = _.advance();
                    if (c == '[') depth += 1;
                    if (c == ']') depth -= 1;
                }
                const end_pos = if (_.pos > 0) _.pos - 1 else _.pos;
                const inner = _.src[start..end_pos];
                try attrs.parseAttrLine(_.alloc, inner);
                continue;
            }
            break;
        }
    }

    fn skipLifetimeIfPresent(*_): !([]u8)? {
        _.skipWsAndComments();
        if (_.peek() == '\'') {
            * = _.advance();
            const ident = try _.parseIdent();
            return try unsafe { _.alloc.dupe(u8, ident) };
        }
        return null;
    }

    fn parseType(*_): !CxxType {
        _.skipWsAndComments();
        if (_.peek() == '(') {
            * = _.advance();
            _.skipWsAndComments();
            if (_.peek() == ')') {
                * = _.advance();
                return CxxType.makeVoid();
            }
            return error.UnsupportedTupleType;
        }

        if (_.peek() == '&') {
            * = _.advance();
            const lt = try _.skipLifetimeIfPresent();
            defer {
                if (l := lt) unsafe { _.alloc.free(l); }
            }
            _.skipWsAndComments();
            let is_mut = false;
            if (id := _.peekIdent()) {
                if (std.mem.eql(u8, id, "mut")) {
                    * = try _.parseIdent();
                    is_mut = true;
                }
            }
            _.skipWsAndComments();
            if (_.peek() == '[') {
                * = _.advance();
                const elem = try _.parseType();
                _.skipWsAndComments();
                if (_.peek() != ']') return error.ExpectedCloseBracket;
                * = _.advance();
                return try CxxType.makeSliceRef(_.alloc, elem, is_mut);
            }
            if (id := _.peekIdent()) {
                if (std.mem.eql(u8, id, "str") && !is_mut) {
                    * = try _.parseIdent();
                    return try CxxType.makeStr(_.alloc, (lt) orelse null);
                }
            }
            const inner = try _.parseType();
            return try CxxType.makeRef(_.alloc, inner, is_mut, false);
        }

        if (_.peek() == '*') {
            * = _.advance();
            const kw = try _.parseIdent();
            const is_mut = std.mem.eql(u8, kw, "mut");
            const inner = try _.parseType();
            return try CxxType.makePtr(_.alloc, inner, is_mut);
        }

        if (_.peek() == '[') {
            * = _.advance();
            const elem = try _.parseType();
            _.skipWsAndComments();
            if (_.peek() != ';') return error.ExpectedSemicolon;
            * = _.advance();
            const len_i = try _.parseInteger();
            _.skipWsAndComments();
            if (_.peek() != ']') return error.ExpectedCloseBracket;
            * = _.advance();
            return try CxxType.makeArray(_.alloc, elem, @intCast(len_i));
        }

        const ident = try _.parseIdent();
        // Skip module path prefixes like cxx::UniquePtr or std::pin::Pin
        let last_ident = ident;
        while (_.matchesAt("::")) {
            * = _.advance();
            * = _.advance();
            last_ident = try _.parseIdent();
        }

        if (std.mem.eql(u8, last_ident, "fn")) {
            _.skipWsAndComments();
            if (_.peek() != '(') return error.ExpectedOpenParen;
            * = _.advance();
            let fn_ty = CxxType.makeVoid();
            fn_ty.kind = TypeKind.Fn;
            fn_ty.fn_args.alloc = _.alloc;
            errdefer fn_ty.deinit(_.alloc);

            _.skipWsAndComments();
            while (!_.isEof() && _.peek() != ')') {
                let arg = try unsafe { _.alloc.create(CxxType) };
                arg.* = try _.parseType();
                try fn_ty.fn_args.push(arg);
                _.skipWsAndComments();
                if (_.peek() == ',') {
                    * = _.advance();
                    _.skipWsAndComments();
                } else {
                    break;
                }
            }
            if (_.peek() != ')') return error.ExpectedCloseParen;
            * = _.advance();
            if (_.consumeStr("->")) {
                let ret_ptr = try unsafe { _.alloc.create(CxxType) };
                ret_ptr.* = try _.parseType();
                fn_ty.fn_ret = ret_ptr;
            }
            return fn_ty;
        }

        _.skipWsAndComments();
        if (_.peek() == '<') {
            * = _.advance();
            if (std.mem.eql(u8, last_ident, "Pin")) {
                let inner = try _.parseType();
                _.skipWsAndComments();
                if (_.peek() != '>') return error.ExpectedCloseAngle;
                * = _.advance();
                inner.pinned = true;
                return inner;
            }
            if (std.mem.eql(u8, last_ident, "Box")) {
                const inner = try _.parseType();
                _.skipWsAndComments();
                if (_.peek() != '>') return error.ExpectedCloseAngle;
                * = _.advance();
                return try CxxType.makeWrapper(_.alloc, TypeKind.RustBox, inner);
            }
            if (std.mem.eql(u8, last_ident, "Vec")) {
                const inner = try _.parseType();
                _.skipWsAndComments();
                if (_.peek() != '>') return error.ExpectedCloseAngle;
                * = _.advance();
                return try CxxType.makeWrapper(_.alloc, TypeKind.RustVec, inner);
            }
            if (std.mem.eql(u8, last_ident, "UniquePtr")) {
                const inner = try _.parseType();
                _.skipWsAndComments();
                if (_.peek() != '>') return error.ExpectedCloseAngle;
                * = _.advance();
                return try CxxType.makeWrapper(_.alloc, TypeKind.UniquePtr, inner);
            }
            if (std.mem.eql(u8, last_ident, "SharedPtr")) {
                const inner = try _.parseType();
                _.skipWsAndComments();
                if (_.peek() != '>') return error.ExpectedCloseAngle;
                * = _.advance();
                return try CxxType.makeWrapper(_.alloc, TypeKind.SharedPtr, inner);
            }
            if (std.mem.eql(u8, last_ident, "WeakPtr")) {
                const inner = try _.parseType();
                _.skipWsAndComments();
                if (_.peek() != '>') return error.ExpectedCloseAngle;
                * = _.advance();
                return try CxxType.makeWrapper(_.alloc, TypeKind.WeakPtr, inner);
            }
            if (std.mem.eql(u8, last_ident, "CxxVector")) {
                const inner = try _.parseType();
                _.skipWsAndComments();
                if (_.peek() != '>') return error.ExpectedCloseAngle;
                * = _.advance();
                return try CxxType.makeWrapper(_.alloc, TypeKind.CxxVector, inner);
            }
            if (std.mem.eql(u8, last_ident, "Result")) {
                let inner = try _.parseType();
                _.skipWsAndComments();
                if (_.peek() == ',') {
                    // skip error type
                    let depth: usize = 0;
                    while (!_.isEof()) {
                        if (_.peek() == '<') depth += 1;
                        if (_.peek() == '>') {
                            if (depth == 0) break;
                            depth -= 1;
                        }
                        * = _.advance();
                    }
                }
                if (_.peek() != '>') return error.ExpectedCloseAngle;
                * = _.advance();
                inner.fn_throws = true;
                return inner;
            }
            // Generic lifetime or type arguments on custom ident: skip `<...>`
            let depth: usize = 1;
            while (!_.isEof() && depth > 0) {
                const c = _.advance();
                if (c == '<') depth += 1;
                if (c == '>') depth -= 1;
            }
        }

        return try CxxType.makeIdent(_.alloc, last_ident);
    }

    fn parseStruct(*_, ns: Namespace, attrs: *ParsedAttrs): !ApiItem {
        const sp = _.span();
        const name_str = try _.parseIdent();
        const eff_ns = if (attrs.namespace != null) attrs.namespace.? else ns;
        const cxx_n = if (attrs.cxx_name != null) attrs.cxx_name.?.text else name_str;
        const rust_n = (attrs.rust_name) orelse name_str;

        let st = StructItem{
            .cfg = try attrs.cfg.clone(_.alloc),
            .doc = try attrs.doc.clone(_.alloc),
            .derives = ManagedVec<DeriveTrait>.init(_.alloc),
            .name = try Pair.create(_.alloc, eff_ns, cxx_n, rust_n),
            .fields = ManagedVec<VarItem>.init(_.alloc),
            .span = sp,
        };
        errdefer st.deinit(_.alloc);

        for (d of attrs.derives.items) {
            try st.derives.push(d);
        }

        _.skipWsAndComments();
        if (_.peek() != '{') return error.ExpectedOpenBrace;
        * = _.advance();

        while (true) {
            _.skipWsAndComments();
            if (_.isEof()) return error.UnexpectedEof;
            if (_.peek() == '}') {
                * = _.advance();
                break;
            }
            let fattrs = ParsedAttrs.empty();
            defer fattrs.deinit(_.alloc);
            try _.parseAttrs(&fattrs);

            // Optional `pub` visibility
            if (id := _.peekIdent()) {
                if (std.mem.eql(u8, id, "pub")) {
                    * = try _.parseIdent();
                }
            }
            const fspan = _.span();
            const fname = try _.parseIdent();
            _.skipWsAndComments();
            if (_.peek() != ':') return error.ExpectedColon;
            * = _.advance();
            const fty = try _.parseType();

            const f_cxx = if (fattrs.cxx_name != null) fattrs.cxx_name.?.text else fname;
            const f_rust = (fattrs.rust_name) orelse fname;

            try st.fields.push(VarItem{
                .cfg = try fattrs.cfg.clone(_.alloc),
                .doc = try fattrs.doc.clone(_.alloc),
                .name = try Pair.create(_.alloc, Namespace.root(), f_cxx, f_rust),
                .ty = fty,
                .span = fspan,
            });

            _.skipWsAndComments();
            if (_.peek() == ',') {
                * = _.advance();
            }
        }

        return ApiItem{
            .kind = ApiKind.Struct,
            .include_item = null,
            .struct_item = st,
            .enum_item = null,
            .extern_type = null,
            .extern_fn = null,
            .type_alias = null,
            .impl_item = null,
        };
    }

    fn parseEnum(*_, ns: Namespace, attrs: *ParsedAttrs): !ApiItem {
        const sp = _.span();
        const name_str = try _.parseIdent();
        const eff_ns = if (attrs.namespace != null) attrs.namespace.? else ns;
        const cxx_n = if (attrs.cxx_name != null) attrs.cxx_name.?.text else name_str;
        const rust_n = (attrs.rust_name) orelse name_str;
        const repr_atom = attrs.repr orelse Atom.U8;

        let en = EnumItem{
            .cfg = try attrs.cfg.clone(_.alloc),
            .doc = try attrs.doc.clone(_.alloc),
            .derives = ManagedVec<DeriveTrait>.init(_.alloc),
            .name = try Pair.create(_.alloc, eff_ns, cxx_n, rust_n),
            .variants = ManagedVec<VariantItem>.init(_.alloc),
            .repr = repr_atom,
            .explicit_repr = attrs.repr != null,
            .span = sp,
        };
        errdefer en.deinit(_.alloc);

        for (d of attrs.derives.items) {
            try en.derives.push(d);
        }

        _.skipWsAndComments();
        if (_.peek() != '{') return error.ExpectedOpenBrace;
        * = _.advance();

        let disc_set = DiscriminantSet.init(repr_atom);
        defer disc_set.deinit(_.alloc);

        while (true) {
            _.skipWsAndComments();
            if (_.isEof()) return error.UnexpectedEof;
            if (_.peek() == '}') {
                * = _.advance();
                break;
            }
            let vattrs = ParsedAttrs.empty();
            defer vattrs.deinit(_.alloc);
            try _.parseAttrs(&vattrs);

            const vspan = _.span();
            const vname = try _.parseIdent();
            _.skipWsAndComments();
            let explicit_val: i128? = null;
            if (_.peek() == '=') {
                * = _.advance();
                explicit_val = try _.parseInteger();
            }
            const disc = try disc_set.insert(_.alloc, explicit_val);
            const v_cxx = if (vattrs.cxx_name != null) vattrs.cxx_name.?.text else vname;
            const v_rust = (vattrs.rust_name) orelse vname;

            try en.variants.push(VariantItem{
                .cfg = try vattrs.cfg.clone(_.alloc),
                .doc = try vattrs.doc.clone(_.alloc),
                .name = try Pair.create(_.alloc, Namespace.root(), v_cxx, v_rust),
                .discriminant = disc,
                .explicit_discriminant = explicit_val != null,
                .span = vspan,
            });

            _.skipWsAndComments();
            if (_.peek() == ',') {
                * = _.advance();
            }
        }

        return ApiItem{
            .kind = ApiKind.Enum,
            .include_item = null,
            .struct_item = null,
            .enum_item = en,
            .extern_type = null,
            .extern_fn = null,
            .type_alias = null,
            .impl_item = null,
        };
    }

    fn parseExternBlock(
        *_,
        bridge: *BridgeFile,
        base_ns: Namespace,
        block_attrs: *ParsedAttrs,
        block_safety: Safety,
    ): !void {
        const lang_str = try _.parseStringLiteral();
        defer unsafe { _.alloc.free(lang_str); }

        let lang = Lang.Rust;
        if (std.mem.eql(u8, lang_str, "C++")) {
            lang = Lang.Cxx;
        } else if (std.mem.eql(u8, lang_str, "Rust")) {
            lang = Lang.Rust;
        } else {
            return error.UnsupportedExternAbi;
        }

        const block_ns = if (block_attrs.namespace != null) block_attrs.namespace.? else base_ns;

        _.skipWsAndComments();
        if (_.peek() != '{') return error.ExpectedOpenBrace;
        * = _.advance();

        while (true) {
            _.skipWsAndComments();
            if (_.isEof()) return error.UnexpectedEof;
            if (_.peek() == '}') {
                * = _.advance();
                break;
            }

            let iattrs = ParsedAttrs.empty();
            defer iattrs.deinit(_.alloc);
            try _.parseAttrs(&iattrs);
            try iattrs.cfg.merge(_.alloc, block_attrs.cfg);

            let item_safety = block_safety;
            if (id := _.peekIdent()) {
                if (std.mem.eql(u8, id, "pub")) {
                    * = try _.parseIdent();
                }
            }
            if (id := _.peekIdent()) {
                if (std.mem.eql(u8, id, "unsafe")) {
                    * = try _.parseIdent();
                    item_safety = Safety.Unsafe;
                }
            }

            const kw = try _.parseIdent();
            if (std.mem.eql(u8, kw, "include")) {
                _.skipWsAndComments();
                if (_.peek() == '!') * = _.advance();
                if (_.peek() != '(') return error.ExpectedOpenParen;
                * = _.advance();
                const inc_path = try _.parseStringLiteral();
                defer unsafe { _.alloc.free(inc_path); }
                _.skipWsAndComments();
                if (_.peek() != ')') return error.ExpectedCloseParen;
                * = _.advance();
                _.skipWsAndComments();
                if (_.peek() == ';') * = _.advance();

                let inc = try IncludeItem.create(_.alloc, inc_path, IncludeKind.Quoted, _.span());
                inc.cfg = try iattrs.cfg.clone(_.alloc);
                try bridge.apis.push(ApiItem{
                    .kind = ApiKind.Include,
                    .include_item = inc,
                    .struct_item = null,
                    .enum_item = null,
                    .extern_type = null,
                    .extern_fn = null,
                    .type_alias = null,
                    .impl_item = null,
                });
            } else if (std.mem.eql(u8, kw, "type")) {
                const sp = _.span();
                const tname = try _.parseIdent();
                let bounds_send = false;
                let bounds_sync = false;
                let target_alias: ([]u8)? = null;

                _.skipWsAndComments();
                if (_.peek() == '<') {
                    let depth: usize = 1;
                    * = _.advance();
                    while (!_.isEof() && depth > 0) {
                        const c = _.advance();
                        if (c == '<') depth += 1;
                        if (c == '>') depth -= 1;
                    }
                }
                _.skipWsAndComments();
                if (_.peek() == ':') {
                    * = _.advance();
                    while (!_.isEof() && _.peek() != ';' && _.peek() != '=') {
                        const b = try _.parseIdent();
                        if (std.mem.eql(u8, b, "Send")) bounds_send = true;
                        if (std.mem.eql(u8, b, "Sync")) bounds_sync = true;
                        _.skipWsAndComments();
                        if (_.peek() == '+') * = _.advance();
                    }
                }
                if (_.peek() == '=') {
                    * = _.advance();
                    const start = _.pos;
                    while (!_.isEof() && _.peek() != ';') {
                        * = _.advance();
                    }
                    const raw_rhs = std.mem.trim(u8, _.src[start.._.pos], " \t\r\n");
                    target_alias = try unsafe { _.alloc.dupe(u8, raw_rhs) };
                }
                if (_.peek() == ';') * = _.advance();

                const eff_ns = if (iattrs.namespace != null) iattrs.namespace.? else block_ns;
                const cxx_n = if (iattrs.cxx_name != null) iattrs.cxx_name.?.text else tname;
                const rust_n = (iattrs.rust_name) orelse tname;

                if (rhs := target_alias) {
                    const ta = TypeAliasItem{
                        .cfg = try iattrs.cfg.clone(_.alloc),
                        .doc = try iattrs.doc.clone(_.alloc),
                        .name = try Pair.create(_.alloc, eff_ns, cxx_n, rust_n),
                        .target_cpp = rhs,
                        .span = sp,
                    };
                    try bridge.apis.push(ApiItem{
                        .kind = ApiKind.TypeAlias,
                        .include_item = null,
                        .struct_item = null,
                        .enum_item = null,
                        .extern_type = null,
                        .extern_fn = null,
                        .type_alias = ta,
                        .impl_item = null,
                    });
                } else {
                    const et = ExternTypeItem{
                        .cfg = try iattrs.cfg.clone(_.alloc),
                        .lang = lang,
                        .doc = try iattrs.doc.clone(_.alloc),
                        .name = try Pair.create(_.alloc, eff_ns, cxx_n, rust_n),
                        .bounds_send = bounds_send,
                        .bounds_sync = bounds_sync,
                        .is_trivial = false,
                        .span = sp,
                    };
                    try bridge.apis.push(ApiItem{
                        .kind = if (lang.isCxx()) ApiKind.CxxType else ApiKind.RustType,
                        .include_item = null,
                        .struct_item = null,
                        .enum_item = null,
                        .extern_type = et,
                        .extern_fn = null,
                        .type_alias = null,
                        .impl_item = null,
                    });
                }
            } else if (std.mem.eql(u8, kw, "fn")) {
                const fn_item = try _.parseExternFn(lang, block_ns, &iattrs, item_safety);
                try bridge.apis.push(ApiItem{
                    .kind = if (lang.isCxx()) ApiKind.CxxFunction else ApiKind.RustFunction,
                    .include_item = null,
                    .struct_item = null,
                    .enum_item = null,
                    .extern_type = null,
                    .extern_fn = fn_item,
                    .type_alias = null,
                    .impl_item = null,
                });
            } else if (std.mem.eql(u8, kw, "impl")) {
                const sp = _.span();
                const start = _.pos;
                while (!_.isEof() && _.peek() != '{' && _.peek() != ';') {
                    * = _.advance();
                }
                const header = std.mem.trim(u8, _.src[start.._.pos], " \t\r\n");
                if (_.peek() == '{') {
                    let depth: usize = 1;
                    * = _.advance();
                    while (!_.isEof() && depth > 0) {
                        const c = _.advance();
                        if (c == '{') depth += 1;
                        if (c == '}') depth -= 1;
                    }
                } else if (_.peek() == ';') {
                    * = _.advance();
                }
                const impl_ty = try CxxType.makeIdent(_.alloc, header);
                try bridge.apis.push(ApiItem{
                    .kind = ApiKind.Impl,
                    .include_item = null,
                    .struct_item = null,
                    .enum_item = null,
                    .extern_type = null,
                    .extern_fn = null,
                    .type_alias = null,
                    .impl_item = ImplItem{
                        .cfg = try iattrs.cfg.clone(_.alloc),
                        .ty = impl_ty,
                        .negative = false,
                        .span = sp,
                    },
                });
            } else {
                // Skip unknown item gracefully until ';'
                while (!_.isEof() && _.peek() != ';' && _.peek() != '}') {
                    * = _.advance();
                }
                if (_.peek() == ';') * = _.advance();
            }
        }
    }

    fn parseExternFn(*_, lang: Lang, block_ns: Namespace, attrs: *ParsedAttrs, safety: Safety): !ExternFnItem {
        const sp = _.span();
        const fname = try _.parseIdent();
        _.skipWsAndComments();
        // Skip generic lifetimes `<'a>`
        if (_.peek() == '<') {
            let depth: usize = 1;
            * = _.advance();
            while (!_.isEof() && depth > 0) {
                const c = _.advance();
                if (c == '<') depth += 1;
                if (c == '>') depth -= 1;
            }
        }
        _.skipWsAndComments();
        if (_.peek() != '(') return error.ExpectedOpenParen;
        * = _.advance();

        const eff_ns = if (attrs.namespace != null) attrs.namespace.? else block_ns;
        const cxx_n = if (attrs.cxx_name != null) attrs.cxx_name.?.text else fname;
        const rust_n = (attrs.rust_name) orelse fname;

        let efn = ExternFnItem{
            .cfg = try attrs.cfg.clone(_.alloc),
            .lang = lang,
            .doc = try attrs.doc.clone(_.alloc),
            .name = try Pair.create(_.alloc, eff_ns, cxx_n, rust_n),
            .safety = safety,
            .is_async = false,
            .receiver = null,
            .self_type = if (attrs.self_type != null) try unsafe { _.alloc.dupe(u8, attrs.self_type.?) } else null,
            .args = ManagedVec<VarItem>.init(_.alloc),
            .ret = null,
            .throws = false,
            .must_use = attrs.must_use,
            .span = sp,
        };
        errdefer efn.deinit(_.alloc);

        while (true) {
            _.skipWsAndComments();
            if (_.isEof()) return error.UnexpectedEof;
            if (_.peek() == ')') {
                * = _.advance();
                break;
            }

            const aspan = _.span();
            // Handle `&self`, `&mut self`, `self: Pin<&mut Foo>`, `self: &Foo`
            if (_.peek() == '&') {
                * = _.advance();
                let is_mut = false;
                if (id := _.peekIdent()) {
                    if (std.mem.eql(u8, id, "mut")) {
                        * = try _.parseIdent();
                        is_mut = true;
                    }
                }
                const s_kw = try _.parseIdent();
                if (std.mem.eql(u8, s_kw, "self")) {
                    efn.receiver = ReceiverItem{
                        .pinned = false,
                        .mutable = is_mut,
                        .ty_name = try unsafe { _.alloc.dupe(u8, "Self") },
                    };
                }
            } else {
                const aname = try _.parseIdent();
                _.skipWsAndComments();
                if (_.peek() != ':') return error.ExpectedColon;
                * = _.advance();
                let aty = try _.parseType();

                if (std.mem.eql(u8, aname, "self")) {
                    let rec_name: []const u8 = "Self";
                    if (aty.kind == TypeKind.Ref) {
                        if (inn := aty.inner) {
                            if (inn.kind == TypeKind.Ident) {
                                rec_name = inn.ident;
                            }
                        }
                    }
                    efn.receiver = ReceiverItem{
                        .pinned = aty.pinned,
                        .mutable = aty.mutable,
                        .ty_name = try unsafe { _.alloc.dupe(u8, rec_name) },
                    };
                    aty.deinit(_.alloc);
                } else {
                    try efn.args.push(VarItem{
                        .cfg = CfgExpr.unconditional(),
                        .doc = Doc.empty(),
                        .name = try Pair.simple(_.alloc, Namespace.root(), aname),
                        .ty = aty,
                        .span = aspan,
                    });
                }
            }

            _.skipWsAndComments();
            if (_.peek() == ',') {
                * = _.advance();
            }
        }

        if (_.consumeStr("->")) {
            let ret_ty = try _.parseType();
            if (ret_ty.fn_throws) {
                efn.throws = true;
            }
            if (!ret_ty.isVoid()) {
                efn.ret = ret_ty;
            } else {
                ret_ty.deinit(_.alloc);
            }
        }
        _.skipWsAndComments();
        if (_.peek() == ';') * = _.advance();
        return efn;
    }

    pub fn parseFile(*_): !BridgeFile {
        // Locate `#[cxx::bridge...]` attribute and `mod <name> { ... }`
        let mod_ns = Namespace.root();
        errdefer mod_ns.deinit(_.alloc);
        let found_bridge = false;

        while (!_.isEof()) {
            _.skipWsAndComments();
            if (_.matchesAt("#[cxx::bridge")) {
                found_bridge = true;
                * = _.advance(); // '#'
                * = _.advance(); // '['
                const start = _.pos;
                let depth: usize = 1;
                while (!_.isEof() && depth > 0) {
                    const c = _.advance();
                    if (c == '[') depth += 1;
                    if (c == ']') depth -= 1;
                }
                const attr_text = _.src[start .. _.pos - 1];
                if (ns_pos := std.mem.indexOf(u8, attr_text, "namespace")) {
                    if (eq := std.mem.indexOfScalarPos(u8, attr_text, ns_pos, '=')) {
                        const rest = std.mem.trim(u8, attr_text[eq + 1 ..], " \t)");
                        if (rest.len >= 2 && rest[0] == '"') {
                            if (end_q := std.mem.indexOfScalarPos(u8, rest, 1, '"')) {
                                mod_ns.deinit(_.alloc);
                                mod_ns = try Namespace.parse(_.alloc, rest[1..end_q]);
                            }
                        }
                    }
                }
                break;
            }
            * = _.advance();
        }

        if (!found_bridge) {
            return error.NoCxxBridgeFound;
        }

        // Skip any additional attributes between #[cxx::bridge] and `mod`
        let mod_attrs = ParsedAttrs.empty();
        defer mod_attrs.deinit(_.alloc);
        try _.parseAttrs(&mod_attrs);

        if (id := _.peekIdent()) {
            if (std.mem.eql(u8, id, "pub")) {
                * = try _.parseIdent();
            }
        }
        const mod_kw = try _.parseIdent();
        if (!std.mem.eql(u8, mod_kw, "mod")) {
            return error.ExpectedModKeyword;
        }
        const mod_name = try _.parseIdent();
        _.skipWsAndComments();
        if (_.peek() != '{') return error.ExpectedOpenBrace;
        * = _.advance();

        let bridge = try BridgeFile.init(_.alloc, mod_name, mod_ns);
        mod_ns = Namespace.root();
        errdefer bridge.deinit(_.alloc);

        while (true) {
            _.skipWsAndComments();
            if (_.isEof()) break;
            if (_.peek() == '}') {
                * = _.advance();
                break;
            }

            let attrs = ParsedAttrs.empty();
            defer attrs.deinit(_.alloc);
            try _.parseAttrs(&attrs);

            let safety = Safety.Safe;
            if (id := _.peekIdent()) {
                if (std.mem.eql(u8, id, "pub")) {
                    * = try _.parseIdent();
                }
            }
            if (id := _.peekIdent()) {
                if (std.mem.eql(u8, id, "unsafe")) {
                    * = try _.parseIdent();
                    safety = Safety.Unsafe;
                }
            }

            const kw = try _.parseIdent();
            if (std.mem.eql(u8, kw, "struct")) {
                const item = try _.parseStruct(bridge.namespace, &attrs);
                try bridge.apis.push(item);
            } else if (std.mem.eql(u8, kw, "enum")) {
                const item = try _.parseEnum(bridge.namespace, &attrs);
                try bridge.apis.push(item);
            } else if (std.mem.eql(u8, kw, "extern")) {
                try _.parseExternBlock(&bridge, bridge.namespace, &attrs, safety);
            } else {
                // Skip unrecognized top-level items
                while (!_.isEof() && _.peek() != ';' && _.peek() != '}') {
                    * = _.advance();
                }
                if (_.peek() == ';') * = _.advance();
            }
        }

        return bridge;
    }
}

pub fn parseBridgeSource(alloc: std.mem.Allocator, src: []const u8): !BridgeFile {
    let parser = BridgeParser.init(alloc, src);
    return try parser.parseFile();
}
