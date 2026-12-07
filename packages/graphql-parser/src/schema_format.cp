// GraphQL Schema Definition Language (SDL) pretty-printer matching upstream `graphql_parser::schema::format`.

const std = @import("std");
import { Style, Formatter } from "./format.cp";
import {
    SchemaDocument,
    SchemaDefinitionItem,
    SchemaDefinition,
    DirectiveDefinition,
    TypeDefinition,
    ScalarType,
    ObjectType,
    InterfaceType,
    UnionType,
    EnumType,
    EnumValue,
    InputObjectType,
    FieldDef,
    InputValue,
    TypeExtension,
    SchemaExtension,
    ScalarTypeExtension,
    ObjectTypeExtension,
    InterfaceTypeExtension,
    UnionTypeExtension,
    EnumTypeExtension,
    InputObjectTypeExtension,
} from "./schema_ast.cp";

/// Formats a parsed `SchemaDocument` using the default 2-space style.
pub fn formatSchema(allocator: std.mem.Allocator, doc: *const SchemaDocument): ([]u8)! {
    return formatSchemaWithStyle(allocator, doc, Style.defaultStyle());
}

/// Formats a parsed `SchemaDocument` using a custom `Style`.
pub fn formatSchemaWithStyle(allocator: std.mem.Allocator, doc: *const SchemaDocument, style: Style): ([]u8)! {
    let f = Formatter.init(allocator, style);
    errdefer f.deinit();

    for (i of 0..doc.definitions.len) {
        if (i > 0) try f.margin();
        try formatSchemaItem(&f, doc.definitions[i]);
    }
    return f.toOwnedSlice();
}

fn formatSchemaItem(f: *Formatter, item: SchemaDefinitionItem): (void)! {
    switch (item) {
        .SchemaDefinition => |sd| try formatSchemaDef(f, sd),
        .TypeDefinition => |td| try formatTypeDef(f, td),
        .TypeExtension => |te| try formatTypeExt(f, te),
        .DirectiveDefinition => |dd| try formatDirectiveDef(f, dd),
    }
}

fn formatSchemaDef(f: *Formatter, sd: SchemaDefinition): (void)! {
    try f.startLine();
    try f.writeStr("schema");
    try f.formatDirectives(sd.directives);
    try f.writeByte(' ');
    try f.startBlock();
    if (q := sd.query) {
        try f.startLine();
        try f.writeStr("query: ");
        try f.writeStr(q);
        try f.endLine();
    }
    if (m := sd.mutation) {
        try f.startLine();
        try f.writeStr("mutation: ");
        try f.writeStr(m);
        try f.endLine();
    }
    if (s := sd.subscription) {
        try f.startLine();
        try f.writeStr("subscription: ");
        try f.writeStr(s);
        try f.endLine();
    }
    try f.endBlock();
}

fn formatTypeDef(f: *Formatter, td: TypeDefinition): (void)! {
    switch (td) {
        .Scalar => |sc| try formatScalarType(f, sc),
        .Object => |obj| try formatObjectType(f, obj),
        .Interface => |iface| try formatInterfaceType(f, iface),
        .Union => |un| try formatUnionType(f, un),
        .Enum => |en| try formatEnumType(f, en),
        .InputObject => |io| try formatInputObjectType(f, io),
    }
}

fn formatScalarType(f: *Formatter, sc: ScalarType): (void)! {
    try f.writeDescription(sc.description);
    try f.startLine();
    try f.writeStr("scalar ");
    try f.writeStr(sc.name);
    try f.formatDirectives(sc.directives);
    try f.endLine();
}

fn formatImplements(f: *Formatter, ifaces: []const []const u8): (void)! {
    if (ifaces.len == 0) return;
    try f.writeStr(" implements ");
    for (i of 0..ifaces.len) {
        if (i > 0) try f.writeStr(" & ");
        try f.writeStr(ifaces[i]);
    }
}

fn formatInputValueInline(f: *Formatter, iv: InputValue): (void)! {
    try f.writeStr(iv.name);
    try f.writeStr(": ");
    try f.formatType(iv.value_type);
    if (dv := iv.default_value) {
        try f.writeStr(" = ");
        try f.formatValue(dv);
    }
    try f.formatDirectives(iv.directives);
}

fn formatInputValueBlock(f: *Formatter, iv: InputValue): (void)! {
    try f.writeDescription(iv.description);
    try f.startLine();
    try formatInputValueInline(f, iv);
    try f.endLine();
}

fn formatFieldArguments(f: *Formatter, args: []const InputValue): (void)! {
    if (args.len == 0) return;
    let has_desc = false;
    for (a of args) {
        if (a.description != null) {
            has_desc = true;
            break;
        }
    }
    if (has_desc) {
        try f.writeStr("(\n");
        f.indent += 1;
        for (a of args) {
            try formatInputValueBlock(f, a);
        }
        if (f.indent > 0) f.indent -= 1;
        try f.startLine();
        try f.writeByte(')');
    } else {
        try f.writeByte('(');
        for (i of 0..args.len) {
            if (i > 0) try f.writeStr(", ");
            try formatInputValueInline(f, args[i]);
        }
        try f.writeByte(')');
    }
}

fn formatFieldDef(f: *Formatter, fld: FieldDef): (void)! {
    try f.writeDescription(fld.description);
    try f.startLine();
    try f.writeStr(fld.name);
    try formatFieldArguments(f, fld.arguments);
    try f.writeStr(": ");
    try f.formatType(fld.field_type);
    try f.formatDirectives(fld.directives);
    try f.endLine();
}

fn formatFieldsBlock(f: *Formatter, fields: []const FieldDef): (void)! {
    if (fields.len == 0) {
        try f.endLine();
        return;
    }
    try f.writeByte(' ');
    try f.startBlock();
    for (fld of fields) {
        try formatFieldDef(f, fld);
    }
    try f.endBlock();
}

fn formatObjectType(f: *Formatter, obj: ObjectType): (void)! {
    try f.writeDescription(obj.description);
    try f.startLine();
    try f.writeStr("type ");
    try f.writeStr(obj.name);
    try formatImplements(f, obj.implements_interfaces);
    try f.formatDirectives(obj.directives);
    try formatFieldsBlock(f, obj.fields);
}

fn formatInterfaceType(f: *Formatter, iface: InterfaceType): (void)! {
    try f.writeDescription(iface.description);
    try f.startLine();
    try f.writeStr("interface ");
    try f.writeStr(iface.name);
    try formatImplements(f, iface.implements_interfaces);
    try f.formatDirectives(iface.directives);
    try formatFieldsBlock(f, iface.fields);
}

fn formatUnionType(f: *Formatter, un: UnionType): (void)! {
    try f.writeDescription(un.description);
    try f.startLine();
    try f.writeStr("union ");
    try f.writeStr(un.name);
    try f.formatDirectives(un.directives);
    if (un.types.len > 0) {
        try f.writeStr(" = ");
        for (i of 0..un.types.len) {
            if (i > 0) try f.writeStr(" | ");
            try f.writeStr(un.types[i]);
        }
    }
    try f.endLine();
}

fn formatEnumValues(f: *Formatter, vals: []const EnumValue): (void)! {
    if (vals.len == 0) {
        try f.endLine();
        return;
    }
    try f.writeByte(' ');
    try f.startBlock();
    for (v of vals) {
        try f.writeDescription(v.description);
        try f.startLine();
        try f.writeStr(v.name);
        try f.formatDirectives(v.directives);
        try f.endLine();
    }
    try f.endBlock();
}

fn formatEnumType(f: *Formatter, en: EnumType): (void)! {
    try f.writeDescription(en.description);
    try f.startLine();
    try f.writeStr("enum ");
    try f.writeStr(en.name);
    try f.formatDirectives(en.directives);
    try formatEnumValues(f, en.values);
}

fn formatInputFields(f: *Formatter, fields: []const InputValue): (void)! {
    if (fields.len == 0) {
        try f.endLine();
        return;
    }
    try f.writeByte(' ');
    try f.startBlock();
    for (iv of fields) {
        try formatInputValueBlock(f, iv);
    }
    try f.endBlock();
}

fn formatInputObjectType(f: *Formatter, io: InputObjectType): (void)! {
    try f.writeDescription(io.description);
    try f.startLine();
    try f.writeStr("input ");
    try f.writeStr(io.name);
    try f.formatDirectives(io.directives);
    try formatInputFields(f, io.fields);
}

fn formatDirectiveDef(f: *Formatter, dd: DirectiveDefinition): (void)! {
    try f.writeDescription(dd.description);
    try f.startLine();
    try f.writeStr("directive @");
    try f.writeStr(dd.name);
    try formatFieldArguments(f, dd.arguments);
    if (dd.repeatable) try f.writeStr(" repeatable");
    try f.writeStr(" on ");
    for (i of 0..dd.locations.len) {
        if (i > 0) try f.writeStr(" | ");
        try f.writeStr(dd.locations[i].asStr());
    }
    try f.endLine();
}

fn formatTypeExt(f: *Formatter, te: TypeExtension): (void)! {
    switch (te) {
        .Schema => |se| {
            try f.startLine();
            try f.writeStr("extend schema");
            try f.formatDirectives(se.directives);
            if (se.query != null or se.mutation != null or se.subscription != null) {
                try f.writeByte(' ');
                try f.startBlock();
                if (q := se.query) {
                    try f.startLine();
                    try f.writeStr("query: ");
                    try f.writeStr(q);
                    try f.endLine();
                }
                if (m := se.mutation) {
                    try f.startLine();
                    try f.writeStr("mutation: ");
                    try f.writeStr(m);
                    try f.endLine();
                }
                if (s := se.subscription) {
                    try f.startLine();
                    try f.writeStr("subscription: ");
                    try f.writeStr(s);
                    try f.endLine();
                }
                try f.endBlock();
            } else {
                try f.endLine();
            }
        },
        .Scalar => |sc| {
            try f.startLine();
            try f.writeStr("extend scalar ");
            try f.writeStr(sc.name);
            try f.formatDirectives(sc.directives);
            try f.endLine();
        },
        .Object => |obj| {
            try f.startLine();
            try f.writeStr("extend type ");
            try f.writeStr(obj.name);
            try formatImplements(f, obj.implements_interfaces);
            try f.formatDirectives(obj.directives);
            try formatFieldsBlock(f, obj.fields);
        },
        .Interface => |iface| {
            try f.startLine();
            try f.writeStr("extend interface ");
            try f.writeStr(iface.name);
            try formatImplements(f, iface.implements_interfaces);
            try f.formatDirectives(iface.directives);
            try formatFieldsBlock(f, iface.fields);
        },
        .Union => |un| {
            try f.startLine();
            try f.writeStr("extend union ");
            try f.writeStr(un.name);
            try f.formatDirectives(un.directives);
            if (un.types.len > 0) {
                try f.writeStr(" = ");
                for (i of 0..un.types.len) {
                    if (i > 0) try f.writeStr(" | ");
                    try f.writeStr(un.types[i]);
                }
            }
            try f.endLine();
        },
        .Enum => |en| {
            try f.startLine();
            try f.writeStr("extend enum ");
            try f.writeStr(en.name);
            try f.formatDirectives(en.directives);
            try formatEnumValues(f, en.values);
        },
        .InputObject => |io| {
            try f.startLine();
            try f.writeStr("extend input ");
            try f.writeStr(io.name);
            try f.formatDirectives(io.directives);
            try formatInputFields(f, io.fields);
        },
    }
}
