// convert.cp — Converts parsed model.FileDescriptor AST into google.protobuf.FileDescriptorProto
// Ported from crates.io/protobuf-parse@3.7.2 src/pure/convert/mod.rs

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { jsonName, mapEntryMessageName, syntheticOneofName } from "./case_convert.cp";
import {
    Syntax,
    Rule,
    ImportVis,
    FieldType,
    FieldTypeTag,
    Field,
    OneOf,
    Enumeration,
    Extension,
    ProtoMessage,
    Service,
    FileDescriptor,
} from "./model.cp";
import {
    FieldDescriptorType,
    FieldDescriptorLabel,
    DescriptorRange,
    FieldDescriptorProto,
    OneofOptions,
    OneofDescriptorProto,
    EnumValueDescriptorProto,
    EnumDescriptorProto,
    DescriptorProto,
    MethodDescriptorProto,
    ServiceDescriptorProto,
    FileDescriptorProto,
} from "./descriptor.cp";
import { TypeResolver, joinScope, scalarToDescriptorType, ResolveError } from "./type_resolver.cp";
import {
    resolveFileOptions,
    resolveMessageOptions,
    resolveFieldOptions,
    resolveOneofOptions,
    resolveEnumOptions,
    resolveEnumValueOptions,
    resolveServiceOptions,
    resolveMethodOptions,
    OptionError,
} from "./option_resolver.cp";

pub err ConvertError {
    TypeNotFound,
    ExpectedMessageType,
    ExpectedEnumType,
    DuplicateSymbol,
    InvalidTypePath,
    InvalidOptionValue,
    UnknownBuiltinOption,
    InvalidEscapeSequence,
    Proto3EnumMustStartWithZero,
    DuplicateEnumValueWithoutAllowAlias,
    DuplicateFieldNumber,
    DuplicateFieldName,
    ReservedFieldNumberUsed,
    ReservedFieldNameUsed,
    OutOfMemory,
}

/// Converts a single parsed `model.FileDescriptor` into a `FileDescriptorProto`
/// using a pre-populated `TypeResolver` containing this file and all its imports.
pub struct Converter {
    allocator: std.mem.Allocator,
    resolver: *const TypeResolver,
    syntax: Syntax,

    pub static fn init(allocator: std.mem.Allocator, resolver: *const TypeResolver, syntax: Syntax): Converter {
        return Converter{
            .allocator = allocator,
            .resolver = resolver,
            .syntax = syntax,
        };
    }

    /// Converts the top-level file AST into a `FileDescriptorProto`.
    pub fn convertFile(*_: Converter, file_name: []const u8, fd: FileDescriptor): FileDescriptorProto! {
        let out = FileDescriptorProto.initWithAllocator(_.allocator, try dupeBytes(_.allocator, file_name));
        errdefer out.deinit(_.allocator);

        if (!fd.package.isRoot()) {
            out.package = try dupeBytes(_.allocator, fd.package.asRelativeStr());
        }
        if (fd.syntax == Syntax.Proto3) {
            out.syntax = try dupeBytes(_.allocator, "proto3");
        } else {
            out.syntax = try dupeBytes(_.allocator, "proto2");
        }

        // Dependencies (direct, public, weak)
        let idx: usize = 0;
        while (idx < fd.imports.items.len) {
            const imp = fd.imports.items[idx];
            try out.dependency.push(try dupeBytes(_.allocator, imp.path.asStr()));
            if (imp.vis == ImportVis.Public) {
                try out.public_dependency.push(@as(i32, @intCast(idx)));
            } else if (imp.vis == ImportVis.Weak) {
                try out.weak_dependency.push(@as(i32, @intCast(idx)));
            }
            idx += 1;
        }

        // File options
        out.options = try resolveFileOptions(_.allocator, fd.options.items);

        const pkg_scope = fd.package.asStr();

        // Top-level enums
        for (en of fd.enums.items) {
            const edp = try _.convertEnum(en);
            try out.enum_type.push(edp);
        }

        // Top-level messages
        for (msg of fd.messages.items) {
            const dp = try _.convertMessage(pkg_scope, msg);
            try out.message_type.push(dp);
        }

        // Top-level extensions
        for (ext of fd.extensions.items) {
            const ext_field = try _.convertExtension(pkg_scope, ext);
            try out.extension.push(ext_field);
        }

        // Services
        for (svc of fd.services.items) {
            const sdp = try _.convertService(pkg_scope, svc);
            try out.service.push(sdp);
        }

        return out;
    }

    fn convertEnum(*_: Converter, en: Enumeration): EnumDescriptorProto! {
        let out = EnumDescriptorProto.initWithAllocator(_.allocator, try dupeBytes(_.allocator, en.name));
        errdefer out.deinit(_.allocator);

        out.options = try resolveEnumOptions(_.allocator, en.options.items);
        const allow_alias = out.options.allow_alias orelse false;

        if (_.syntax == Syntax.Proto3 and en.values.items.len > 0) {
            if (en.values.items[0].number != 0) {
                return error.Proto3EnumMustStartWithZero;
            }
        }

        let idx: usize = 0;
        while (idx < en.values.items.len) {
            const v = en.values.items[idx];
            if (!allow_alias) {
                let prev: usize = 0;
                while (prev < idx) {
                    if (en.values.items[prev].number == v.number) {
                        return error.DuplicateEnumValueWithoutAllowAlias;
                    }
                    prev += 1;
                }
            }
            const vopts = try resolveEnumValueOptions(_.allocator, v.options.items);
            try out.value.push(EnumValueDescriptorProto{
                .name = try dupeBytes(_.allocator, v.name),
                .number = v.number,
                .options = vopts,
            });
            idx += 1;
        }

        for (r of en.reserved_nums.items) {
            try out.reserved_range.push(DescriptorRange{
                .start = r.start,
                .end = r.end,
            });
        }
        for (rn of en.reserved_names.items) {
            try out.reserved_name.push(try dupeBytes(_.allocator, rn));
        }

        return out;
    }

    fn convertMessage(*_: Converter, parent_scope: []const u8, msg: ProtoMessage): DescriptorProto! {
        let out = DescriptorProto.initWithAllocator(_.allocator, try dupeBytes(_.allocator, msg.name));
        errdefer out.deinit(_.allocator);

        const scope = try joinScope(_.allocator, parent_scope, msg.name);
        defer { unsafe { _.allocator.free(scope); } }

        out.options = try resolveMessageOptions(_.allocator, msg.options.items);

        // Nested enums
        for (en of msg.enums.items) {
            const edp = try _.convertEnum(en);
            try out.enum_type.push(edp);
        }

        // Nested messages
        for (nested of msg.messages.items) {
            const dp = try _.convertMessage(scope, nested);
            try out.nested_type.push(dp);
        }

        // Reserved ranges (half-open [start, end + 1) in descriptor.proto for messages)
        for (r of msg.reserved_nums.items) {
            try out.reserved_range.push(DescriptorRange{
                .start = r.start,
                .end = r.end + 1,
            });
        }
        for (rn of msg.reserved_names.items) {
            try out.reserved_name.push(try dupeBytes(_.allocator, rn));
        }

        // Extension ranges (half-open [start, end + 1))
        for (r of msg.extension_ranges.items) {
            try out.extension_range.push(DescriptorRange{
                .start = r.start,
                .end = r.end + 1,
            });
        }

        // Regular fields (validate reserved numbers/names and handle map/group/proto3_optional)
        for (f of msg.fields.items) {
            try _.validateFieldAgainstMessage(msg, f);

            if (f.typ.tag == FieldTypeTag.Map) {
                const map_ptr = f.typ.map_type.?;
                const entry_name = try mapEntryMessageName(_.allocator, f.name);
                defer { unsafe { _.allocator.free(entry_name); } }

                // Synthesize nested MapEntry message
                let entry_msg = DescriptorProto.initWithAllocator(_.allocator, try dupeBytes(_.allocator, entry_name));
                errdefer entry_msg.deinit(_.allocator);
                entry_msg.options.map_entry = true;

                const key_fd = try _.buildSyntheticField(scope, "key", 1, map_ptr.key);
                try entry_msg.field.push(key_fd);
                const val_fd = try _.buildSyntheticField(scope, "value", 2, map_ptr.value);
                try entry_msg.field.push(val_fd);
                try out.nested_type.push(entry_msg);

                // Emit repeated field referencing the MapEntry message
                const entry_full = try joinScope(_.allocator, scope, entry_name);
                let field_dp = FieldDescriptorProto.init(
                    try dupeBytes(_.allocator, f.name),
                    f.number,
                    FieldDescriptorLabel.LabelRepeated,
                    FieldDescriptorType.TypeMessage,
                );
                errdefer field_dp.deinit(_.allocator);
                field_dp.type_name = entry_full;
                let rfopts = try resolveFieldOptions(_.allocator, f.options.items);
                field_dp.options = rfopts.options;
                if (jn := rfopts.json_name_override) {
                    field_dp.json_name = jn;
                } else {
                    field_dp.json_name = try jsonName(_.allocator, f.name);
                }
                if (dv := rfopts.default_value) {
                    field_dp.default_value = dv;
                }
                try out.field.push(field_dp);
                continue;
            }

            if (f.typ.tag == FieldTypeTag.Group) {
                const g = f.typ.group.?;
                // Emit synthetic group message
                let gmsg = DescriptorProto.initWithAllocator(_.allocator, try dupeBytes(_.allocator, g.name));
                errdefer gmsg.deinit(_.allocator);
                const gscope = try joinScope(_.allocator, scope, g.name);
                defer { unsafe { _.allocator.free(gscope); } }
                for (gf of g.fields.items) {
                    const gfd = try _.convertRegularField(gscope, gf, null, false);
                    try gmsg.field.push(gfd);
                }
                try out.nested_type.push(gmsg);

                const gfull = try joinScope(_.allocator, scope, g.name);
                const label = ruleToLabel(f.rule);
                let field_dp = FieldDescriptorProto.init(
                    try dupeBytes(_.allocator, f.name),
                    f.number,
                    label,
                    FieldDescriptorType.TypeGroup,
                );
                errdefer field_dp.deinit(_.allocator);
                field_dp.type_name = gfull;
                field_dp.json_name = try jsonName(_.allocator, f.name);
                try out.field.push(field_dp);
                continue;
            }

            // Proto3 explicit `optional` creates a synthetic oneof
            if (_.syntax == Syntax.Proto3 and f.rule != null and f.rule.? == Rule.Optional) {
                const oneof_idx: i32 = @as(i32, @intCast(out.oneof_decl.items.len));
                const syn_name = try syntheticOneofName(_.allocator, f.name);
                try out.oneof_decl.push(OneofDescriptorProto{
                    .name = syn_name,
                    .options = OneofOptions.emptyWithAllocator(_.allocator),
                });
                const fdp = try _.convertRegularField(scope, f, oneof_idx, true);
                try out.field.push(fdp);
                continue;
            }

            const fdp = try _.convertRegularField(scope, f, null, false);
            try out.field.push(fdp);
        }

        // Explicit oneof declarations and their fields
        for (oo of msg.oneofs.items) {
            const oneof_idx: i32 = @as(i32, @intCast(out.oneof_decl.items.len));
            const oopts = try resolveOneofOptions(_.allocator, oo.options.items);
            try out.oneof_decl.push(OneofDescriptorProto{
                .name = try dupeBytes(_.allocator, oo.name),
                .options = oopts,
            });
            for (ofield of oo.fields.items) {
                try _.validateFieldAgainstMessage(msg, ofield);
                const fdp = try _.convertRegularField(scope, ofield, oneof_idx, false);
                try out.field.push(fdp);
            }
        }

        // Nested extensions
        for (ext of msg.extensions.items) {
            const efd = try _.convertExtension(scope, ext);
            try out.extension.push(efd);
        }

        return out;
    }

    fn validateFieldAgainstMessage(_: Converter, msg: ProtoMessage, f: Field): void! {
        for (r of msg.reserved_nums.items) {
            if (r.contains(f.number)) return error.ReservedFieldNumberUsed;
        }
        for (rn of msg.reserved_names.items) {
            if (std.mem.eql(u8, rn, f.name)) return error.ReservedFieldNameUsed;
        }
    }

    fn buildSyntheticField(*_: Converter, scope: []const u8, name: []const u8, number: i32, fty: FieldType): FieldDescriptorProto! {
        if (scalar_ty := scalarToDescriptorType(fty.tag)) {
            let dp = FieldDescriptorProto.init(
                try dupeBytes(_.allocator, name),
                number,
                FieldDescriptorLabel.LabelOptional,
                scalar_ty,
            );
            dp.json_name = try jsonName(_.allocator, name);
            return dp;
        }
        const sym = try _.resolver.resolve(scope, fty.path.?);
        let dp = FieldDescriptorProto.init(
            try dupeBytes(_.allocator, name),
            number,
            FieldDescriptorLabel.LabelOptional,
            sym.toFieldDescriptorType(),
        );
        dp.type_name = try dupeBytes(_.allocator, sym.full_name);
        dp.json_name = try jsonName(_.allocator, name);
        return dp;
    }

    fn convertRegularField(
        *_: Converter,
        scope: []const u8,
        f: Field,
        oneof_index: i32?,
        proto3_optional: bool,
    ): FieldDescriptorProto! {
        const label = ruleToLabel(f.rule);
        let fd_type = FieldDescriptorType.TypeInt32;
        let type_name: ([]u8)? = null;
        errdefer {
            if (tn := type_name) unsafe { _.allocator.free(tn); }
        }

        if (scalar_ty := scalarToDescriptorType(f.typ.tag)) {
            fd_type = scalar_ty;
        } else if (f.typ.tag == FieldTypeTag.MessageOrEnum) {
            const sym = try _.resolver.resolve(scope, f.typ.path.?);
            fd_type = sym.toFieldDescriptorType();
            type_name = try dupeBytes(_.allocator, sym.full_name);
        }

        let dp = FieldDescriptorProto.init(
            try dupeBytes(_.allocator, f.name),
            f.number,
            label,
            fd_type,
        );
        errdefer dp.deinit(_.allocator);
        dp.type_name = type_name;
        type_name = null;
        dp.oneof_index = oneof_index;
        dp.proto3_optional = proto3_optional;

        let rfopts = try resolveFieldOptions(_.allocator, f.options.items);
        dp.options = rfopts.options;
        dp.default_value = rfopts.default_value;
        if (jn := rfopts.json_name_override) {
            dp.json_name = jn;
        } else {
            dp.json_name = try jsonName(_.allocator, f.name);
        }

        return dp;
    }

    fn convertExtension(*_: Converter, scope: []const u8, ext: Extension): FieldDescriptorProto! {
        const extendee_sym = try _.resolver.resolveMessage(scope, ext.extendee);
        let fdp = try _.convertRegularField(scope, ext.field, null, false);
        errdefer fdp.deinit(_.allocator);
        fdp.extendee = try dupeBytes(_.allocator, extendee_sym.full_name);
        return fdp;
    }

    fn convertService(*_: Converter, scope: []const u8, svc: Service): ServiceDescriptorProto! {
        let out = ServiceDescriptorProto.initWithAllocator(_.allocator, try dupeBytes(_.allocator, svc.name));
        errdefer out.deinit(_.allocator);
        out.options = try resolveServiceOptions(_.allocator, svc.options.items);

        for (m of svc.methods.items) {
            const in_sym = try _.resolver.resolveMessage(scope, m.input_type);
            const out_sym = try _.resolver.resolveMessage(scope, m.output_type);
            const mopts = try resolveMethodOptions(_.allocator, m.options.items);
            try out.method.push(MethodDescriptorProto{
                .name = try dupeBytes(_.allocator, m.name),
                .input_type = try dupeBytes(_.allocator, in_sym.full_name),
                .output_type = try dupeBytes(_.allocator, out_sym.full_name),
                .options = mopts,
                .client_streaming = m.client_streaming,
                .server_streaming = m.server_streaming,
            });
        }
        return out;
    }
}

fn dupeBytes(allocator: std.mem.Allocator, s: []const u8): []u8! {
    let buf = try OwnedBytes.fromSlice(allocator, s);
    return try buf.toOwnedSlice();
}

fn ruleToLabel(rule: Rule?): FieldDescriptorLabel {
    if (r := rule) {
        return switch (r) {
            .Optional => FieldDescriptorLabel.LabelOptional,
            .Required => FieldDescriptorLabel.LabelRequired,
            .Repeated => FieldDescriptorLabel.LabelRepeated,
        };
    }
    return FieldDescriptorLabel.LabelOptional;
}
