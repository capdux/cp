// pure_parser.cp — Pure CP recursive-descent .proto parser (proto2 & proto3)
// Ported from crates.io/protobuf-parse@3.7.2 src/pure/parser.rs

const std = @import("std");
import { Loc, Token, TokenKind, StrLit, Tokenizer, LexerError } from "./lexer.cp";
import { ProtobufAbsPath, ProtobufPath, ProtoPath, PathError } from "./ident.cp";
import {
    RangeInclusive,
    Syntax,
    Rule,
    ImportVis,
    Import,
    AnyTypeUrl,
    ConstantMessageFieldName,
    ConstantMessageEntry,
    ProtobufConstantMessage,
    ProtobufConstant,
    OptionNamePart,
    ProtobufOptionName,
    ProtobufOption,
    FieldTypeTag,
    Group,
    FieldType,
    Field,
    OneOf,
    EnumValue,
    Enumeration,
    Extension,
    ProtoMessage,
    Method,
    Service,
    FileDescriptor,
} from "./model.cp";

pub const MAX_FIELD_NUMBER: i32 = 536870911; // (1 << 29) - 1
pub const RESERVED_RANGE_START: i32 = 19000;
pub const RESERVED_RANGE_END: i32 = 19999;

pub err ParseError {
    UnexpectedEof,
    UnexpectedToken,
    UnexpectedChar,
    UnterminatedString,
    UnterminatedBlockComment,
    InvalidEscapeSequence,
    InvalidNumberLiteral,
    IntegerOverflow,
    UnknownSyntax,
    InvalidFieldNumber,
    InvalidMapKeyType,
    GroupNameMustBeCapitalized,
    DuplicateSyntax,
    DuplicatePackage,
    ExpectedFieldRuleInProto2,
    RequiredFieldNotAllowedInProto3,
    GroupNotAllowedInProto3,
    InvalidRange,
    EmptyIdent,
    InvalidIdentChar,
    InvalidAbsPath,
    InvalidRelPath,
    InvalidProtoPath,
    OutOfMemory,
}

/// Detailed parse error paired with 1-based line and column location.
pub struct ParseErrorInfo {
    err_kind: ParseError,
    loc: Loc,
}

/// Pure CP `.proto` recursive-descent parser.
pub struct PureParser {
    allocator: std.mem.Allocator,
    tokenizer: Tokenizer,
    syntax: Syntax,
    last_error_loc: Loc,

    pub static fn init(allocator: std.mem.Allocator, input: []const u8): PureParser {
        return PureParser{
            .allocator = allocator,
            .tokenizer = Tokenizer.init(input),
            .syntax = Syntax.Proto2,
            .last_error_loc = Loc.start(),
        };
    }

    pub fn currentLoc(_: PureParser): Loc {
        return _.tokenizer.loc();
    }

    /// Parses an entire `.proto` file into a `model.FileDescriptor`.
    pub fn parseFile(*_: PureParser): FileDescriptor! {
        let fd = try FileDescriptor.init(_.allocator);
        errdefer fd.deinit(_.allocator);

        let seen_syntax: bool = false;
        let seen_package: bool = false;

        while (!(try _.tokenizer.isEof())) {
            _.last_error_loc = _.tokenizer.loc();

            // Skip stray top-level semicolons
            if (try _.tokenizer.nextSymbolIfEq(';')) {
                continue;
            }

            if (try _.tokenizer.nextIdentIfEq("syntax")) {
                if (seen_syntax) return error.DuplicateSyntax;
                seen_syntax = true;
                try _.tokenizer.nextSymbolExpectEq('=');
                const syn_str = try _.tokenizer.nextStrLitDecoded(_.allocator);
                defer _.allocator.free(syn_str);
                if (std.mem.eql(u8, syn_str, "proto2")) {
                    _.syntax = Syntax.Proto2;
                    fd.syntax = Syntax.Proto2;
                } else if (std.mem.eql(u8, syn_str, "proto3")) {
                    _.syntax = Syntax.Proto3;
                    fd.syntax = Syntax.Proto3;
                } else {
                    return error.UnknownSyntax;
                }
                try _.tokenizer.nextSymbolExpectEq(';');
                continue;
            }

            if (try _.tokenizer.nextIdentIfEq("edition")) {
                if (seen_syntax) return error.DuplicateSyntax;
                seen_syntax = true;
                try _.tokenizer.nextSymbolExpectEq('=');
                const ed_str = try _.tokenizer.nextStrLitDecoded(_.allocator);
                fd.edition = ed_str;
                _.syntax = Syntax.Proto3;
                fd.syntax = Syntax.Proto3;
                try _.tokenizer.nextSymbolExpectEq(';');
                continue;
            }

            if (try _.tokenizer.nextIdentIfEq("package")) {
                if (seen_package) return error.DuplicatePackage;
                seen_package = true;
                const pkg_str = try _.nextFullIdent();
                defer _.allocator.free(pkg_str);
                fd.package.deinit(_.allocator);
                fd.package = try ProtobufAbsPath.fromPackage(_.allocator, pkg_str);
                try _.tokenizer.nextSymbolExpectEq(';');
                continue;
            }

            if (try _.tokenizer.nextIdentIfEq("import")) {
                const imp = try _.parseImportAfterKeyword();
                try fd.imports.append(_.allocator, imp);
                continue;
            }

            if (try _.tokenizer.nextIdentIfEq("option")) {
                const opt = try _.parseOptionAfterKeyword();
                try fd.options.append(_.allocator, opt);
                continue;
            }

            if (try _.tokenizer.nextIdentIfEq("message")) {
                const msg = try _.parseMessageAfterKeyword();
                try fd.messages.append(_.allocator, msg);
                continue;
            }

            if (try _.tokenizer.nextIdentIfEq("enum")) {
                const en = try _.parseEnumAfterKeyword();
                try fd.enums.append(_.allocator, en);
                continue;
            }

            if (try _.tokenizer.nextIdentIfEq("extend")) {
                try _.parseExtendAfterKeyword(&fd.extensions);
                continue;
            }

            if (try _.tokenizer.nextIdentIfEq("service")) {
                const svc = try _.parseServiceAfterKeyword();
                try fd.services.append(_.allocator, svc);
                continue;
            }

            return error.UnexpectedToken;
        }

        return fd;
    }

    fn parseImportAfterKeyword(*_: PureParser): Import! {
        let vis = ImportVis.Default;
        if (try _.tokenizer.nextIdentIfEq("public")) {
            vis = ImportVis.Public;
        } else if (try _.tokenizer.nextIdentIfEq("weak")) {
            vis = ImportVis.Weak;
        }
        const raw_path = try _.tokenizer.nextStrLitDecoded(_.allocator);
        defer _.allocator.free(raw_path);
        const proto_path = try ProtoPath.fromSlice(_.allocator, raw_path);
        try _.tokenizer.nextSymbolExpectEq(';');
        return Import{
            .path = proto_path,
            .vis = vis,
        };
    }

    /// Parses a dotted identifier `foo.bar.baz` (relative, no leading dot).
    fn nextFullIdent(*_: PureParser): []u8! {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(_.allocator);
        const first = try _.tokenizer.nextIdent();
        try out.appendSlice(_.allocator, first);
        while (try _.tokenizer.nextSymbolIfEq('.')) {
            try out.append(_.allocator, '.');
            const part = try _.tokenizer.nextIdent();
            try out.appendSlice(_.allocator, part);
        }
        return try out.toOwnedSlice(_.allocator);
    }

    /// Parses a possibly absolute protobuf type path: `.foo.Bar` or `foo.Bar`.
    fn nextTypePath(*_: PureParser): ProtobufPath! {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(_.allocator);
        if (try _.tokenizer.nextSymbolIfEq('.')) {
            try out.append(_.allocator, '.');
        }
        const first = try _.tokenizer.nextIdent();
        try out.appendSlice(_.allocator, first);
        while (try _.tokenizer.nextSymbolIfEq('.')) {
            try out.append(_.allocator, '.');
            const part = try _.tokenizer.nextIdent();
            try out.appendSlice(_.allocator, part);
        }
        const slice = try out.toOwnedSlice(_.allocator);
        defer _.allocator.free(slice);
        return ProtobufPath.fromSlice(_.allocator, slice);
    }

    /// Parses an option name: `foo` or `(ext).bar.(baz)`.
    fn parseOptionName(*_: PureParser): ProtobufOptionName! {
        let parts = std.ArrayListUnmanaged(OptionNamePart).empty;
        errdefer {
            for (*p of parts.items) {
                p.deinit(_.allocator);
            }
            parts.deinit(_.allocator);
        }

        while (true) {
            if (try _.tokenizer.nextSymbolIfEq('(')) {
                let p = try _.nextTypePath();
                defer p.deinit(_.allocator);
                try _.tokenizer.nextSymbolExpectEq(')');
                const part = try OptionNamePart.ext(_.allocator, p.asStr());
                try parts.append(_.allocator, part);
            } else {
                const ident = try _.tokenizer.nextIdent();
                const part = try OptionNamePart.direct(_.allocator, ident);
                try parts.append(_.allocator, part);
            }
            if (!(try _.tokenizer.nextSymbolIfEq('.'))) {
                break;
            }
        }

        if (parts.items.len == 1 and !parts.items[0].is_extension) {
            const name = try _.allocator.dupe(u8, parts.items[0].name);
            parts.items[0].deinit(_.allocator);
            parts.deinit(_.allocator);
            return ProtobufOptionName{
                .is_builtin = true,
                .builtin_name = name,
                .ext_parts = std.ArrayListUnmanaged(OptionNamePart).empty,
            };
        }
        return ProtobufOptionName.ext(parts);
    }

    fn parseOptionAfterKeyword(*_: PureParser): ProtobufOption! {
        let name = try _.parseOptionName();
        errdefer name.deinit(_.allocator);
        try _.tokenizer.nextSymbolExpectEq('=');
        let val = try _.parseConstant();
        errdefer val.deinit(_.allocator);
        try _.tokenizer.nextSymbolExpectEq(';');
        return ProtobufOption{
            .name = name,
            .value = val,
        };
    }

    /// Parses inline field/enum-value options `[k = v, k2 = v2]`.
    fn parseInlineOptions(*_: PureParser, out: *std.ArrayListUnmanaged(ProtobufOption)): void! {
        if (!(try _.tokenizer.nextSymbolIfEq('['))) {
            return;
        }
        if (try _.tokenizer.nextSymbolIfEq(']')) {
            return;
        }
        while (true) {
            let name = try _.parseOptionName();
            errdefer name.deinit(_.allocator);
            try _.tokenizer.nextSymbolExpectEq('=');
            let val = try _.parseConstant();
            errdefer val.deinit(_.allocator);
            try out.append(_.allocator, ProtobufOption{
                .name = name,
                .value = val,
            });
            if (try _.tokenizer.nextSymbolIfEq(',')) {
                continue;
            }
            try _.tokenizer.nextSymbolExpectEq(']');
            break;
        }
    }

    /// Parses a protobuf constant value (scalar, ident, string, message literal, or list).
    pub fn parseConstant(*_: PureParser): ProtobufConstant! {
        // ProtoMessage literal `{ ... }` or `< ... >`
        if (try _.tokenizer.lookaheadIsSymbol('{')) {
            const msg = try _.parseConstantMessage('{', '}');
            return ProtobufConstant.fromMessage(_.allocator, msg);
        }
        if (try _.tokenizer.lookaheadIsSymbol('<')) {
            const msg = try _.parseConstantMessage('<', '>');
            return ProtobufConstant.fromMessage(_.allocator, msg);
        }

        // Repeated array literal `[ ... ]`
        if (try _.tokenizer.nextSymbolIfEq('[')) {
            let items = std.ArrayListUnmanaged(ProtobufConstant).empty;
            errdefer {
                for (*item of items.items) {
                    item.deinit(_.allocator);
                }
                items.deinit(_.allocator);
            }
            if (!(try _.tokenizer.lookaheadIsSymbol(']'))) {
                while (true) {
                    const elem = try _.parseConstant();
                    try items.append(_.allocator, elem);
                    if (try _.tokenizer.nextSymbolIfEq(',')) {
                        if (try _.tokenizer.lookaheadIsSymbol(']')) break;
                        continue;
                    }
                    break;
                }
            }
            try _.tokenizer.nextSymbolExpectEq(']');
            return ProtobufConstant.fromRepeated(items);
        }

        // String literal (including adjacent concatenation)
        if (try _.tokenizer.lookaheadIsStrLit()) {
            const lit = try _.tokenizer.nextStrLit(_.allocator);
            return ProtobufConstant.fromString(lit);
        }

        // Signed number or `-inf` / `+inf` / `-nan`
        if (try _.tokenizer.nextSymbolIfEq('-')) {
            const tok = try _.tokenizer.next();
            if (tok.kind == TokenKind.IntLit) {
                if (tok.int_val > 9223372036854775808) return error.IntegerOverflow;
                if (tok.int_val == 9223372036854775808) {
                    return ProtobufConstant.fromI64(-9223372036854775808);
                }
                return ProtobufConstant.fromI64(-@as(i64, @intCast(tok.int_val)));
            }
            if (tok.kind == TokenKind.FloatLit) {
                return ProtobufConstant.fromF64(-tok.float_val);
            }
            if (tok.isIdent("inf") or tok.isIdent("infinity")) {
                return ProtobufConstant.fromF64(-std.math.inf(f64));
            }
            if (tok.isIdent("nan")) {
                return ProtobufConstant.fromF64(-std.math.nan(f64));
            }
            return error.UnexpectedToken;
        }
        if (try _.tokenizer.nextSymbolIfEq('+')) {
            const tok = try _.tokenizer.next();
            if (tok.kind == TokenKind.IntLit) {
                return ProtobufConstant.fromU64(tok.int_val);
            }
            if (tok.kind == TokenKind.FloatLit) {
                return ProtobufConstant.fromF64(tok.float_val);
            }
            if (tok.isIdent("inf") or tok.isIdent("infinity")) {
                return ProtobufConstant.fromF64(std.math.inf(f64));
            }
            if (tok.isIdent("nan")) {
                return ProtobufConstant.fromF64(std.math.nan(f64));
            }
            return error.UnexpectedToken;
        }

        // Unsigned int or float
        const peeked = try _.tokenizer.peek();
        if (peeked.kind == TokenKind.IntLit) {
            const tok = try _.tokenizer.next();
            return ProtobufConstant.fromU64(tok.int_val);
        }
        if (peeked.kind == TokenKind.FloatLit) {
            const tok = try _.tokenizer.next();
            return ProtobufConstant.fromF64(tok.float_val);
        }

        // Booleans / special floats / identifiers
        if (peeked.isIdent("true")) {
            * = try _.tokenizer.next();
            return ProtobufConstant.fromBool(true);
        }
        if (peeked.isIdent("false")) {
            * = try _.tokenizer.next();
            return ProtobufConstant.fromBool(false);
        }
        if (peeked.isIdent("inf") or peeked.isIdent("infinity")) {
            * = try _.tokenizer.next();
            return ProtobufConstant.fromF64(std.math.inf(f64));
        }
        if (peeked.isIdent("nan")) {
            * = try _.tokenizer.next();
            return ProtobufConstant.fromF64(std.math.nan(f64));
        }

        const path = try _.nextTypePath();
        return ProtobufConstant.fromIdent(path);
    }

    fn parseConstantMessage(*_: PureParser, open: u8, close: u8): ProtobufConstantMessage! {
        try _.tokenizer.nextSymbolExpectEq(open);
        let msg = ProtobufConstantMessage.empty();
        errdefer msg.deinit(_.allocator);

        while (!(try _.tokenizer.lookaheadIsSymbol(close))) {
            let fname = try _.parseConstantMessageFieldName();
            errdefer fname.deinit(_.allocator);

            // Colon is optional before `{` or `<` message values in protobuf text format
            const has_colon = try _.tokenizer.nextSymbolIfEq(':');
            if (!has_colon and !(try _.tokenizer.lookaheadIsSymbol('{')) and !(try _.tokenizer.lookaheadIsSymbol('<'))) {
                return error.UnexpectedToken;
            }

            let val = try _.parseConstant();
            errdefer val.deinit(_.allocator);

            try msg.fields.append(_.allocator, ConstantMessageEntry{
                .name = fname,
                .value = val,
            });

            // Optional `,` or `;` separator between fields
            if (!(try _.tokenizer.nextSymbolIfEq(','))) {
                * = try _.tokenizer.nextSymbolIfEq(';');
            }
        }
        try _.tokenizer.nextSymbolExpectEq(close);
        return msg;
    }

    fn parseConstantMessageFieldName(*_: PureParser): ConstantMessageFieldName! {
        if (try _.tokenizer.nextSymbolIfEq('[')) {
            let first = try _.nextTypePath();
            if (try _.tokenizer.nextSymbolIfEq('/')) {
                const prefix = try _.allocator.dupe(u8, first.asStr());
                first.deinit(_.allocator);
                errdefer _.allocator.free(prefix);
                const full_type = try _.nextTypePath();
                try _.tokenizer.nextSymbolExpectEq(']');
                return ConstantMessageFieldName.initAnyTypeUrl(AnyTypeUrl{
                    .prefix = prefix,
                    .full_type_name = full_type,
                });
            }
            try _.tokenizer.nextSymbolExpectEq(']');
            return ConstantMessageFieldName.initExtension(first);
        }
        const ident = try _.tokenizer.nextIdent();
        return ConstantMessageFieldName.initRegular(_.allocator, ident);
    }

    fn parseMessageAfterKeyword(*_: PureParser): ProtoMessage! {
        const loc = _.tokenizer.loc();
        const name_slice = try _.tokenizer.nextIdent();
        const name = try _.allocator.dupe(u8, name_slice);
        let msg = ProtoMessage.init(loc, name);
        errdefer msg.deinit(_.allocator);

        try _.tokenizer.nextSymbolExpectEq('{');
        while (!(try _.tokenizer.lookaheadIsSymbol('}'))) {
            _.last_error_loc = _.tokenizer.loc();
            if (try _.tokenizer.nextSymbolIfEq(';')) {
                continue;
            }
            if (try _.tokenizer.nextIdentIfEq("message")) {
                const nested = try _.parseMessageAfterKeyword();
                try msg.messages.append(_.allocator, nested);
                continue;
            }
            if (try _.tokenizer.nextIdentIfEq("enum")) {
                const en = try _.parseEnumAfterKeyword();
                try msg.enums.append(_.allocator, en);
                continue;
            }
            if (try _.tokenizer.nextIdentIfEq("option")) {
                const opt = try _.parseOptionAfterKeyword();
                try msg.options.append(_.allocator, opt);
                continue;
            }
            if (try _.tokenizer.nextIdentIfEq("oneof")) {
                const oo = try _.parseOneOfAfterKeyword();
                try msg.oneofs.append(_.allocator, oo);
                continue;
            }
            if (try _.tokenizer.nextIdentIfEq("reserved")) {
                try _.parseReservedAfterKeyword(&msg.reserved_nums, &msg.reserved_names);
                continue;
            }
            if (try _.tokenizer.nextIdentIfEq("extensions")) {
                try _.parseExtensionRangesAfterKeyword(&msg.extension_ranges);
                continue;
            }
            if (try _.tokenizer.nextIdentIfEq("extend")) {
                try _.parseExtendAfterKeyword(&msg.extensions);
                continue;
            }
            const field = try _.parseField(false);
            try msg.fields.append(_.allocator, field);
        }
        try _.tokenizer.nextSymbolExpectEq('}');
        return msg;
    }

    fn parseOneOfAfterKeyword(*_: PureParser): OneOf! {
        const loc = _.tokenizer.loc();
        const name_slice = try _.tokenizer.nextIdent();
        const name = try _.allocator.dupe(u8, name_slice);
        let oo = OneOf{
            .loc = loc,
            .name = name,
            .fields = std.ArrayListUnmanaged(Field).empty,
            .options = std.ArrayListUnmanaged(ProtobufOption).empty,
        };
        errdefer oo.deinit(_.allocator);

        try _.tokenizer.nextSymbolExpectEq('{');
        while (!(try _.tokenizer.lookaheadIsSymbol('}'))) {
            if (try _.tokenizer.nextSymbolIfEq(';')) continue;
            if (try _.tokenizer.nextIdentIfEq("option")) {
                const opt = try _.parseOptionAfterKeyword();
                try oo.options.append(_.allocator, opt);
                continue;
            }
            const field = try _.parseField(true);
            try oo.fields.append(_.allocator, field);
        }
        try _.tokenizer.nextSymbolExpectEq('}');
        return oo;
    }

    fn parseField(*_: PureParser, in_oneof: bool): Field! {
        const loc = _.tokenizer.loc();
        let rule: Rule? = null;
        if (!in_oneof) {
            if (try _.tokenizer.nextIdentIfEq("optional")) {
                rule = Rule.Optional;
            } else if (try _.tokenizer.nextIdentIfEq("repeated")) {
                rule = Rule.Repeated;
            } else if (try _.tokenizer.nextIdentIfEq("required")) {
                if (_.syntax == Syntax.Proto3) return error.RequiredFieldNotAllowedInProto3;
                rule = Rule.Required;
            }
        }

        // Check `map<K, V>`
        if (rule == null and !in_oneof and try _.tokenizer.nextIdentIfEq("map")) {
            try _.tokenizer.nextSymbolExpectEq('<');
            let key_ty = try _.parseFieldType();
            errdefer key_ty.deinit(_.allocator);
            if (!key_ty.isValidMapKey()) return error.InvalidMapKeyType;
            try _.tokenizer.nextSymbolExpectEq(',');
            let val_ty = try _.parseFieldType();
            errdefer val_ty.deinit(_.allocator);
            try _.tokenizer.nextSymbolExpectEq('>');
            const fname_slice = try _.tokenizer.nextIdent();
            const fname = try _.allocator.dupe(u8, fname_slice);
            errdefer _.allocator.free(fname);
            try _.tokenizer.nextSymbolExpectEq('=');
            const num = try _.parseFieldNumber();
            let opts = std.ArrayListUnmanaged(ProtobufOption).empty;
            errdefer {
                for (*o of opts.items) o.deinit(_.allocator);
                opts.deinit(_.allocator);
            }
            try _.parseInlineOptions(&opts);
            try _.tokenizer.nextSymbolExpectEq(';');
            const map_ty = try FieldType.map(_.allocator, key_ty, val_ty);
            return Field{
                .loc = loc,
                .name = fname,
                .rule = Rule.Repeated,
                .typ = map_ty,
                .number = num,
                .options = opts,
            };
        }

        // Check proto2 `group`
        if (try _.tokenizer.nextIdentIfEq("group")) {
            if (_.syntax == Syntax.Proto3) return error.GroupNotAllowedInProto3;
            const gname_slice = try _.tokenizer.nextIdent();
            if (gname_slice.len == 0 or !std.ascii.isUpper(gname_slice[0])) {
                return error.GroupNameMustBeCapitalized;
            }
            const gname = try _.allocator.dupe(u8, gname_slice);
            errdefer _.allocator.free(gname);
            try _.tokenizer.nextSymbolExpectEq('=');
            const num = try _.parseFieldNumber();
            let opts = std.ArrayListUnmanaged(ProtobufOption).empty;
            errdefer {
                for (*o of opts.items) o.deinit(_.allocator);
                opts.deinit(_.allocator);
            }
            try _.parseInlineOptions(&opts);
            try _.tokenizer.nextSymbolExpectEq('{');
            let gfields = std.ArrayListUnmanaged(Field).empty;
            errdefer {
                for (*gf of gfields.items) gf.deinit(_.allocator);
                gfields.deinit(_.allocator);
            }
            while (!(try _.tokenizer.lookaheadIsSymbol('}'))) {
                if (try _.tokenizer.nextSymbolIfEq(';')) continue;
                const gf = try _.parseField(false);
                try gfields.append(_.allocator, gf);
            }
            try _.tokenizer.nextSymbolExpectEq('}');
            let lower_name = try _.allocator.alloc(u8, gname.len);
            let idx: usize = 0;
            while (idx < gname.len) {
                lower_name[idx] = std.ascii.toLower(gname[idx]);
                idx += 1;
            }
            const gty = try FieldType.groupType(_.allocator, Group{
                .name = gname,
                .fields = gfields,
            });
            return Field{
                .loc = loc,
                .name = lower_name,
                .rule = rule,
                .typ = gty,
                .number = num,
                .options = opts,
            };
        }

        if (!in_oneof and rule == null and _.syntax == Syntax.Proto2) {
            return error.ExpectedFieldRuleInProto2;
        }

        let fty = try _.parseFieldType();
        errdefer fty.deinit(_.allocator);

        const fname_slice = try _.tokenizer.nextIdent();
        const fname = try _.allocator.dupe(u8, fname_slice);
        errdefer _.allocator.free(fname);

        try _.tokenizer.nextSymbolExpectEq('=');
        const num = try _.parseFieldNumber();

        let opts = std.ArrayListUnmanaged(ProtobufOption).empty;
        errdefer {
            for (*o of opts.items) o.deinit(_.allocator);
            opts.deinit(_.allocator);
        }
        try _.parseInlineOptions(&opts);
        try _.tokenizer.nextSymbolExpectEq(';');

        return Field{
            .loc = loc,
            .name = fname,
            .rule = rule,
            .typ = fty,
            .number = num,
            .options = opts,
        };
    }

    fn parseFieldType(*_: PureParser): FieldType! {
        if (try _.tokenizer.lookaheadIsSymbol('.')) {
            const p = try _.nextTypePath();
            return FieldType.messageOrEnum(p);
        }
        const peeked = try _.tokenizer.peek();
        if (peeked.kind != TokenKind.Ident) return error.UnexpectedToken;

        // Check scalar type keywords only if NOT followed by `.`
        const prim = scalarFieldTypeFromName(peeked.text);
        if (prim != null) {
            * = try _.tokenizer.next();
            if (!(try _.tokenizer.lookaheadIsSymbol('.'))) {
                return FieldType.primitive(prim.?);
            }
            // Followed by `.` -> qualified path starting with a scalar keyword name
            let out = std.ArrayListUnmanaged(u8).empty;
            errdefer out.deinit(_.allocator);
            try out.appendSlice(_.allocator, peeked.text);
            while (try _.tokenizer.nextSymbolIfEq('.')) {
                try out.append(_.allocator, '.');
                const seg = try _.tokenizer.nextIdent();
                try out.appendSlice(_.allocator, seg);
            }
            const slice = try out.toOwnedSlice(_.allocator);
            defer _.allocator.free(slice);
            return FieldType.messageOrEnum(try ProtobufPath.fromSlice(_.allocator, slice));
        }

        const p = try _.nextTypePath();
        return FieldType.messageOrEnum(p);
    }

    fn parseFieldNumber(*_: PureParser): i32! {
        const v = try _.tokenizer.nextIntLit();
        if (v < 1 or v > @as(u64, @intCast(MAX_FIELD_NUMBER))) {
            return error.InvalidFieldNumber;
        }
        const n: i32 = @as(i32, @intCast(v));
        if (n >= RESERVED_RANGE_START and n <= RESERVED_RANGE_END) {
            return error.InvalidFieldNumber;
        }
        return n;
    }

    fn parseSignedI32(*_: PureParser): i32! {
        const neg = try _.tokenizer.nextSymbolIfEq('-');
        const v = try _.tokenizer.nextIntLit();
        if (neg) {
            if (v > 2147483648) return error.IntegerOverflow;
            if (v == 2147483648) return -2147483648;
            return -@as(i32, @intCast(v));
        }
        if (v > 2147483647) return error.IntegerOverflow;
        return @as(i32, @intCast(v));
    }

    fn parseEnumAfterKeyword(*_: PureParser): Enumeration! {
        const loc = _.tokenizer.loc();
        const name_slice = try _.tokenizer.nextIdent();
        const name = try _.allocator.dupe(u8, name_slice);
        let en = Enumeration{
            .loc = loc,
            .name = name,
            .values = std.ArrayListUnmanaged(EnumValue).empty,
            .options = std.ArrayListUnmanaged(ProtobufOption).empty,
            .reserved_nums = std.ArrayListUnmanaged(RangeInclusive).empty,
            .reserved_names = std.ArrayListUnmanaged([]u8).empty,
        };
        errdefer en.deinit(_.allocator);

        try _.tokenizer.nextSymbolExpectEq('{');
        while (!(try _.tokenizer.lookaheadIsSymbol('}'))) {
            if (try _.tokenizer.nextSymbolIfEq(';')) continue;
            if (try _.tokenizer.nextIdentIfEq("option")) {
                const opt = try _.parseOptionAfterKeyword();
                try en.options.append(_.allocator, opt);
                continue;
            }
            if (try _.tokenizer.nextIdentIfEq("reserved")) {
                try _.parseReservedAfterKeyword(&en.reserved_nums, &en.reserved_names);
                continue;
            }
            const vloc = _.tokenizer.loc();
            const vname_slice = try _.tokenizer.nextIdent();
            const vname = try _.allocator.dupe(u8, vname_slice);
            errdefer _.allocator.free(vname);
            try _.tokenizer.nextSymbolExpectEq('=');
            const num = try _.parseSignedI32();
            let vopts = std.ArrayListUnmanaged(ProtobufOption).empty;
            errdefer {
                for (*o of vopts.items) o.deinit(_.allocator);
                vopts.deinit(_.allocator);
            }
            try _.parseInlineOptions(&vopts);
            try _.tokenizer.nextSymbolExpectEq(';');
            try en.values.append(_.allocator, EnumValue{
                .loc = vloc,
                .name = vname,
                .number = num,
                .options = vopts,
            });
        }
        try _.tokenizer.nextSymbolExpectEq('}');
        return en;
    }

    fn parseReservedAfterKeyword(
        *_: PureParser,
        nums: *std.ArrayListUnmanaged(RangeInclusive),
        names: *std.ArrayListUnmanaged([]u8),
    ): void! {
        if (try _.tokenizer.lookaheadIsStrLit()) {
            while (true) {
                const s = try _.tokenizer.nextStrLitDecoded(_.allocator);
                try names.append(_.allocator, s);
                if (!(try _.tokenizer.nextSymbolIfEq(','))) break;
            }
            try _.tokenizer.nextSymbolExpectEq(';');
            return;
        }
        while (true) {
            const start = try _.parseSignedI32();
            let end_val: i32 = start;
            if (try _.tokenizer.nextIdentIfEq("to")) {
                if (try _.tokenizer.nextIdentIfEq("max")) {
                    end_val = MAX_FIELD_NUMBER;
                } else {
                    end_val = try _.parseSignedI32();
                }
            }
            if (end_val < start) return error.InvalidRange;
            try nums.append(_.allocator, RangeInclusive.init(start, end_val));
            if (!(try _.tokenizer.nextSymbolIfEq(','))) break;
        }
        try _.tokenizer.nextSymbolExpectEq(';');
    }

    fn parseExtensionRangesAfterKeyword(
        *_: PureParser,
        ranges: *std.ArrayListUnmanaged(RangeInclusive),
    ): void! {
        while (true) {
            const start = try _.parseFieldNumber();
            let end_val: i32 = start;
            if (try _.tokenizer.nextIdentIfEq("to")) {
                if (try _.tokenizer.nextIdentIfEq("max")) {
                    end_val = MAX_FIELD_NUMBER;
                } else {
                    end_val = try _.parseFieldNumber();
                }
            }
            if (end_val < start) return error.InvalidRange;
            try ranges.append(_.allocator, RangeInclusive.init(start, end_val));
            if (!(try _.tokenizer.nextSymbolIfEq(','))) break;
        }
        // Optional inline extension range options `[declaration = ...]`
        let ignored_opts = std.ArrayListUnmanaged(ProtobufOption).empty;
        defer {
            for (*o of ignored_opts.items) o.deinit(_.allocator);
            ignored_opts.deinit(_.allocator);
        }
        try _.parseInlineOptions(&ignored_opts);
        try _.tokenizer.nextSymbolExpectEq(';');
    }

    fn parseExtendAfterKeyword(*_: PureParser, out: *std.ArrayListUnmanaged(Extension)): void! {
        let extendee = try _.nextTypePath();
        defer extendee.deinit(_.allocator);
        try _.tokenizer.nextSymbolExpectEq('{');
        while (!(try _.tokenizer.lookaheadIsSymbol('}'))) {
            if (try _.tokenizer.nextSymbolIfEq(';')) continue;
            const loc = _.tokenizer.loc();
            const field = try _.parseField(false);
            const ext_path = try extendee.clone(_.allocator);
            try out.append(_.allocator, Extension{
                .loc = loc,
                .extendee = ext_path,
                .field = field,
            });
        }
        try _.tokenizer.nextSymbolExpectEq('}');
    }

    fn parseServiceAfterKeyword(*_: PureParser): Service! {
        const loc = _.tokenizer.loc();
        const name_slice = try _.tokenizer.nextIdent();
        const name = try _.allocator.dupe(u8, name_slice);
        let svc = Service{
            .loc = loc,
            .name = name,
            .methods = std.ArrayListUnmanaged(Method).empty,
            .options = std.ArrayListUnmanaged(ProtobufOption).empty,
        };
        errdefer svc.deinit(_.allocator);

        try _.tokenizer.nextSymbolExpectEq('{');
        while (!(try _.tokenizer.lookaheadIsSymbol('}'))) {
            if (try _.tokenizer.nextSymbolIfEq(';')) continue;
            if (try _.tokenizer.nextIdentIfEq("option")) {
                const opt = try _.parseOptionAfterKeyword();
                try svc.options.append(_.allocator, opt);
                continue;
            }
            if (try _.tokenizer.nextIdentIfEq("rpc")) {
                const method = try _.parseRpcAfterKeyword();
                try svc.methods.append(_.allocator, method);
                continue;
            }
            return error.UnexpectedToken;
        }
        try _.tokenizer.nextSymbolExpectEq('}');
        return svc;
    }

    fn parseRpcAfterKeyword(*_: PureParser): Method! {
        const loc = _.tokenizer.loc();
        const name_slice = try _.tokenizer.nextIdent();
        const name = try _.allocator.dupe(u8, name_slice);
        errdefer _.allocator.free(name);

        try _.tokenizer.nextSymbolExpectEq('(');
        const client_streaming = try _.tokenizer.nextIdentIfEq("stream");
        let input_type = try _.nextTypePath();
        errdefer input_type.deinit(_.allocator);
        try _.tokenizer.nextSymbolExpectEq(')');

        try _.tokenizer.nextIdentExpectEq("returns");

        try _.tokenizer.nextSymbolExpectEq('(');
        const server_streaming = try _.tokenizer.nextIdentIfEq("stream");
        let output_type = try _.nextTypePath();
        errdefer output_type.deinit(_.allocator);
        try _.tokenizer.nextSymbolExpectEq(')');

        let opts = std.ArrayListUnmanaged(ProtobufOption).empty;
        errdefer {
            for (*o of opts.items) o.deinit(_.allocator);
            opts.deinit(_.allocator);
        }

        if (try _.tokenizer.nextSymbolIfEq('{')) {
            while (!(try _.tokenizer.lookaheadIsSymbol('}'))) {
                if (try _.tokenizer.nextSymbolIfEq(';')) continue;
                if (try _.tokenizer.nextIdentIfEq("option")) {
                    const opt = try _.parseOptionAfterKeyword();
                    try opts.append(_.allocator, opt);
                    continue;
                }
                return error.UnexpectedToken;
            }
            try _.tokenizer.nextSymbolExpectEq('}');
        } else {
            try _.tokenizer.nextSymbolExpectEq(';');
        }

        return Method{
            .loc = loc,
            .name = name,
            .input_type = input_type,
            .output_type = output_type,
            .client_streaming = client_streaming,
            .server_streaming = server_streaming,
            .options = opts,
        };
    }
}

/// Maps a protobuf scalar type keyword to its `FieldTypeTag`, or null if not scalar.
pub fn scalarFieldTypeFromName(name: []const u8): FieldTypeTag? {
    if (std.mem.eql(u8, name, "double")) return FieldTypeTag.Double;
    if (std.mem.eql(u8, name, "float")) return FieldTypeTag.Float;
    if (std.mem.eql(u8, name, "int32")) return FieldTypeTag.Int32;
    if (std.mem.eql(u8, name, "int64")) return FieldTypeTag.Int64;
    if (std.mem.eql(u8, name, "uint32")) return FieldTypeTag.Uint32;
    if (std.mem.eql(u8, name, "uint64")) return FieldTypeTag.Uint64;
    if (std.mem.eql(u8, name, "sint32")) return FieldTypeTag.Sint32;
    if (std.mem.eql(u8, name, "sint64")) return FieldTypeTag.Sint64;
    if (std.mem.eql(u8, name, "fixed32")) return FieldTypeTag.Fixed32;
    if (std.mem.eql(u8, name, "fixed64")) return FieldTypeTag.Fixed64;
    if (std.mem.eql(u8, name, "sfixed32")) return FieldTypeTag.Sfixed32;
    if (std.mem.eql(u8, name, "sfixed64")) return FieldTypeTag.Sfixed64;
    if (std.mem.eql(u8, name, "bool")) return FieldTypeTag.Bool;
    if (std.mem.eql(u8, name, "string")) return FieldTypeTag.String;
    if (std.mem.eql(u8, name, "bytes")) return FieldTypeTag.Bytes;
    return null;
}

/// Convenience helper: parses a `.proto` source string directly into `model.FileDescriptor`.
pub fn parseProtoFile(allocator: std.mem.Allocator, input: []const u8): FileDescriptor! {
    let parser = PureParser.init(allocator, input);
    return parser.parseFile();
}
