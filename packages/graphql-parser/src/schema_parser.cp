// GraphQL Schema Definition Language (SDL) parser matching upstream `graphql_parser::schema::grammar`.

const std = @import("std");
import { Pos } from "./position.cp";
import { TokenStream } from "./tokenizer.cp";
import {
    ParseError,
    mapTokenErr,
    parseDirectives,
    parseType,
    parseDefaultValue,
    parseOptionalDescription,
} from "./common.cp";
import {
    SchemaDocument,
    SchemaDefinitionItem,
    SchemaDefinition,
    DirectiveLocation,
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

/// Parses a GraphQL Schema Definition Language (SDL) document with default recursion limit (50).
pub fn parseSchema(allocator: std.mem.Allocator, src: []const u8): ParseError!SchemaDocument {
    return parseSchemaWithLimit(allocator, src, 50);
}

/// Parses a GraphQL SDL document with an explicit recursion limit.
pub fn parseSchemaWithLimit(allocator: std.mem.Allocator, src: []const u8, recursion_limit: usize): ParseError!SchemaDocument {
    let arena = allocator.create(std.heap.ArenaAllocator) catch return ParseError.OutOfMemory;
    arena.* = std.heap.ArenaAllocator.init(allocator);
    errdefer {
        arena.deinit();
        allocator.destroy(arena);
    }
    const aa = arena.allocator();

    let ts = TokenStream.initWithRecursionLimit(src, recursion_limit);
    let defs = std.ArrayList(SchemaDefinitionItem).empty;

    while (!ts.isEof()) {
        const item = try parseSchemaItem(aa, &ts);
        defs.append(aa, item) catch return ParseError.OutOfMemory;
    }

    const slice = defs.toOwnedSlice(aa) catch return ParseError.OutOfMemory;
    return SchemaDocument{
        .backing = allocator,
        .arena = arena,
        .definitions = slice,
    };
}

fn parseSchemaItem(aa: std.mem.Allocator, ts: *TokenStream): ParseError!SchemaDefinitionItem {
    const desc = try parseOptionalDescription(aa, ts);
    const next_opt = ts.peek() catch |e| return mapTokenErr(e);
    const tok = next_opt orelse return ParseError.UnexpectedEof;

    if (tok.isName("schema")) {
        const sd = try parseSchemaDefinition(aa, ts);
        return SchemaDefinitionItem{ .SchemaDefinition = sd };
    }
    if (tok.isName("scalar")) {
        const sc = try parseScalarType(aa, ts, desc);
        return SchemaDefinitionItem{ .TypeDefinition = TypeDefinition{ .Scalar = sc } };
    }
    if (tok.isName("type")) {
        const obj = try parseObjectType(aa, ts, desc);
        return SchemaDefinitionItem{ .TypeDefinition = TypeDefinition{ .Object = obj } };
    }
    if (tok.isName("interface")) {
        const iface = try parseInterfaceType(aa, ts, desc);
        return SchemaDefinitionItem{ .TypeDefinition = TypeDefinition{ .Interface = iface } };
    }
    if (tok.isName("union")) {
        const un = try parseUnionType(aa, ts, desc);
        return SchemaDefinitionItem{ .TypeDefinition = TypeDefinition{ .Union = un } };
    }
    if (tok.isName("enum")) {
        const en = try parseEnumType(aa, ts, desc);
        return SchemaDefinitionItem{ .TypeDefinition = TypeDefinition{ .Enum = en } };
    }
    if (tok.isName("input")) {
        const inp = try parseInputObjectType(aa, ts, desc);
        return SchemaDefinitionItem{ .TypeDefinition = TypeDefinition{ .InputObject = inp } };
    }
    if (tok.isName("directive")) {
        const dd = try parseDirectiveDefinition(aa, ts, desc);
        return SchemaDefinitionItem{ .DirectiveDefinition = dd };
    }
    if (tok.isName("extend")) {
        if (desc != null) return ParseError.UnexpectedToken;
        const ext = try parseTypeExtension(aa, ts);
        return SchemaDefinitionItem{ .TypeExtension = ext };
    }
    return ParseError.UnexpectedToken;
}

const RootOps = struct {
    query: ([]const u8)? = null,
    mutation: ([]const u8)? = null,
    subscription: ([]const u8)? = null,
};

fn parseRootOperationTypes(ts: *TokenStream): ParseError!RootOps {
    * = ts.expectPunct("{") catch |e| return mapTokenErr(e);
    let ops = RootOps{};
    let count: usize = 0;
    while (!ts.eatPunct("}")) {
        const op_tok = ts.expectName() catch |e| return mapTokenErr(e);
        * = ts.expectPunct(":") catch |e| return mapTokenErr(e);
        const type_tok = ts.expectName() catch |e| return mapTokenErr(e);
        if (std.mem.eql(u8, op_tok.value, "query")) {
            if (ops.query != null) return ParseError.UnexpectedToken;
            ops.query = type_tok.value;
        } else if (std.mem.eql(u8, op_tok.value, "mutation")) {
            if (ops.mutation != null) return ParseError.UnexpectedToken;
            ops.mutation = type_tok.value;
        } else if (std.mem.eql(u8, op_tok.value, "subscription")) {
            if (ops.subscription != null) return ParseError.UnexpectedToken;
            ops.subscription = type_tok.value;
        } else {
            return ParseError.UnexpectedToken;
        }
        count += 1;
    }
    if (count == 0) return ParseError.UnexpectedToken;
    return ops;
}

fn parseSchemaDefinition(aa: std.mem.Allocator, ts: *TokenStream): ParseError!SchemaDefinition {
    const kw = ts.expectKeyword("schema") catch |e| return mapTokenErr(e);
    const dirs = try parseDirectives(aa, ts, true);
    const ops = try parseRootOperationTypes(ts);
    return SchemaDefinition{
        .position = kw.pos,
        .directives = dirs,
        .query = ops.query,
        .mutation = ops.mutation,
        .subscription = ops.subscription,
    };
}

fn parseScalarType(aa: std.mem.Allocator, ts: *TokenStream, desc: ([]const u8)?): ParseError!ScalarType {
    const kw = ts.expectKeyword("scalar") catch |e| return mapTokenErr(e);
    const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
    const dirs = try parseDirectives(aa, ts, true);
    return ScalarType{
        .position = kw.pos,
        .description = desc,
        .name = name_tok.value,
        .directives = dirs,
    };
}

fn parseImplementsInterfaces(aa: std.mem.Allocator, ts: *TokenStream): ParseError![][]const u8 {
    if (!ts.eatName("implements")) return aa.alloc([]const u8, 0) catch return ParseError.OutOfMemory;
    * = ts.eatPunct("&");
    let list = std.ArrayList([]const u8).empty;
    const first = ts.expectName() catch |e| return mapTokenErr(e);
    list.append(aa, first.value) catch return ParseError.OutOfMemory;
    while (ts.eatPunct("&")) {
        const next = ts.expectName() catch |e| return mapTokenErr(e);
        list.append(aa, next.value) catch return ParseError.OutOfMemory;
    }
    return list.toOwnedSlice(aa) catch return ParseError.OutOfMemory;
}

fn parseInputValue(aa: std.mem.Allocator, ts: *TokenStream): ParseError!InputValue {
    const desc = try parseOptionalDescription(aa, ts);
    const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
    * = ts.expectPunct(":") catch |e| return mapTokenErr(e);
    const ty = try parseType(aa, ts);
    const def_val = try parseDefaultValue(aa, ts);
    const dirs = try parseDirectives(aa, ts, true);
    return InputValue{
        .position = name_tok.pos,
        .description = desc,
        .name = name_tok.value,
        .value_type = ty,
        .default_value = def_val,
        .directives = dirs,
    };
}

fn parseArgumentsDefinition(aa: std.mem.Allocator, ts: *TokenStream): ParseError![]InputValue {
    if (!ts.eatPunct("(")) return aa.alloc(InputValue, 0) catch return ParseError.OutOfMemory;
    let args = std.ArrayList(InputValue).empty;
    while (!ts.eatPunct(")")) {
        const iv = try parseInputValue(aa, ts);
        args.append(aa, iv) catch return ParseError.OutOfMemory;
    }
    return args.toOwnedSlice(aa) catch return ParseError.OutOfMemory;
}

fn parseFieldsDefinition(aa: std.mem.Allocator, ts: *TokenStream): ParseError![]FieldDef {
    if (!ts.eatPunct("{")) return aa.alloc(FieldDef, 0) catch return ParseError.OutOfMemory;
    let fields = std.ArrayList(FieldDef).empty;
    while (!ts.eatPunct("}")) {
        const desc = try parseOptionalDescription(aa, ts);
        const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
        const args = try parseArgumentsDefinition(aa, ts);
        * = ts.expectPunct(":") catch |e| return mapTokenErr(e);
        const ty = try parseType(aa, ts);
        const dirs = try parseDirectives(aa, ts, true);
        fields.append(aa, .{
            .position = name_tok.pos,
            .description = desc,
            .name = name_tok.value,
            .arguments = args,
            .field_type = ty,
            .directives = dirs,
        }) catch return ParseError.OutOfMemory;
    }
    return fields.toOwnedSlice(aa) catch return ParseError.OutOfMemory;
}

fn parseObjectType(aa: std.mem.Allocator, ts: *TokenStream, desc: ([]const u8)?): ParseError!ObjectType {
    const kw = ts.expectKeyword("type") catch |e| return mapTokenErr(e);
    const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
    const ifaces = try parseImplementsInterfaces(aa, ts);
    const dirs = try parseDirectives(aa, ts, true);
    const fields = try parseFieldsDefinition(aa, ts);
    return ObjectType{
        .position = kw.pos,
        .description = desc,
        .name = name_tok.value,
        .implements_interfaces = ifaces,
        .directives = dirs,
        .fields = fields,
    };
}

fn parseInterfaceType(aa: std.mem.Allocator, ts: *TokenStream, desc: ([]const u8)?): ParseError!InterfaceType {
    const kw = ts.expectKeyword("interface") catch |e| return mapTokenErr(e);
    const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
    const ifaces = try parseImplementsInterfaces(aa, ts);
    const dirs = try parseDirectives(aa, ts, true);
    const fields = try parseFieldsDefinition(aa, ts);
    return InterfaceType{
        .position = kw.pos,
        .description = desc,
        .name = name_tok.value,
        .implements_interfaces = ifaces,
        .directives = dirs,
        .fields = fields,
    };
}

fn parseUnionMemberTypes(aa: std.mem.Allocator, ts: *TokenStream): ParseError![][]const u8 {
    if (!ts.eatPunct("=")) return aa.alloc([]const u8, 0) catch return ParseError.OutOfMemory;
    * = ts.eatPunct("|");
    let types = std.ArrayList([]const u8).empty;
    const first = ts.expectName() catch |e| return mapTokenErr(e);
    types.append(aa, first.value) catch return ParseError.OutOfMemory;
    while (ts.eatPunct("|")) {
        const next = ts.expectName() catch |e| return mapTokenErr(e);
        types.append(aa, next.value) catch return ParseError.OutOfMemory;
    }
    return types.toOwnedSlice(aa) catch return ParseError.OutOfMemory;
}

fn parseUnionType(aa: std.mem.Allocator, ts: *TokenStream, desc: ([]const u8)?): ParseError!UnionType {
    const kw = ts.expectKeyword("union") catch |e| return mapTokenErr(e);
    const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
    const dirs = try parseDirectives(aa, ts, true);
    const types = try parseUnionMemberTypes(aa, ts);
    return UnionType{
        .position = kw.pos,
        .description = desc,
        .name = name_tok.value,
        .directives = dirs,
        .types = types,
    };
}

fn parseEnumValuesDefinition(aa: std.mem.Allocator, ts: *TokenStream): ParseError![]EnumValue {
    if (!ts.eatPunct("{")) return aa.alloc(EnumValue, 0) catch return ParseError.OutOfMemory;
    let vals = std.ArrayList(EnumValue).empty;
    while (!ts.eatPunct("}")) {
        const desc = try parseOptionalDescription(aa, ts);
        const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
        if (std.mem.eql(u8, name_tok.value, "true") or
            std.mem.eql(u8, name_tok.value, "false") or
            std.mem.eql(u8, name_tok.value, "null"))
        {
            return ParseError.UnexpectedToken;
        }
        const dirs = try parseDirectives(aa, ts, true);
        vals.append(aa, .{
            .position = name_tok.pos,
            .description = desc,
            .name = name_tok.value,
            .directives = dirs,
        }) catch return ParseError.OutOfMemory;
    }
    return vals.toOwnedSlice(aa) catch return ParseError.OutOfMemory;
}

fn parseEnumType(aa: std.mem.Allocator, ts: *TokenStream, desc: ([]const u8)?): ParseError!EnumType {
    const kw = ts.expectKeyword("enum") catch |e| return mapTokenErr(e);
    const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
    const dirs = try parseDirectives(aa, ts, true);
    const vals = try parseEnumValuesDefinition(aa, ts);
    return EnumType{
        .position = kw.pos,
        .description = desc,
        .name = name_tok.value,
        .directives = dirs,
        .values = vals,
    };
}

fn parseInputFieldsDefinition(aa: std.mem.Allocator, ts: *TokenStream): ParseError![]InputValue {
    if (!ts.eatPunct("{")) return aa.alloc(InputValue, 0) catch return ParseError.OutOfMemory;
    let fields = std.ArrayList(InputValue).empty;
    while (!ts.eatPunct("}")) {
        const iv = try parseInputValue(aa, ts);
        fields.append(aa, iv) catch return ParseError.OutOfMemory;
    }
    return fields.toOwnedSlice(aa) catch return ParseError.OutOfMemory;
}

fn parseInputObjectType(aa: std.mem.Allocator, ts: *TokenStream, desc: ([]const u8)?): ParseError!InputObjectType {
    const kw = ts.expectKeyword("input") catch |e| return mapTokenErr(e);
    const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
    const dirs = try parseDirectives(aa, ts, true);
    const fields = try parseInputFieldsDefinition(aa, ts);
    return InputObjectType{
        .position = kw.pos,
        .description = desc,
        .name = name_tok.value,
        .directives = dirs,
        .fields = fields,
    };
}

fn parseDirectiveDefinition(aa: std.mem.Allocator, ts: *TokenStream, desc: ([]const u8)?): ParseError!DirectiveDefinition {
    const kw = ts.expectKeyword("directive") catch |e| return mapTokenErr(e);
    * = ts.expectPunct("@") catch |e| return mapTokenErr(e);
    const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
    const args = try parseArgumentsDefinition(aa, ts);
    const repeatable = ts.eatName("repeatable");
    * = ts.expectKeyword("on") catch |e| return mapTokenErr(e);
    * = ts.eatPunct("|");

    let locs = std.ArrayList(DirectiveLocation).empty;
    const first = ts.expectName() catch |e| return mapTokenErr(e);
    const first_loc = DirectiveLocation.fromStr(first.value) orelse return ParseError.InvalidDirectiveLocation;
    locs.append(aa, first_loc) catch return ParseError.OutOfMemory;

    while (ts.eatPunct("|")) {
        const next = ts.expectName() catch |e| return mapTokenErr(e);
        const loc = DirectiveLocation.fromStr(next.value) orelse return ParseError.InvalidDirectiveLocation;
        locs.append(aa, loc) catch return ParseError.OutOfMemory;
    }

    const loc_slice = locs.toOwnedSlice(aa) catch return ParseError.OutOfMemory;
    return DirectiveDefinition{
        .position = kw.pos,
        .description = desc,
        .name = name_tok.value,
        .arguments = args,
        .repeatable = repeatable,
        .locations = loc_slice,
    };
}

fn parseTypeExtension(aa: std.mem.Allocator, ts: *TokenStream): ParseError!TypeExtension {
    const kw = ts.expectKeyword("extend") catch |e| return mapTokenErr(e);
    const next_opt = ts.peek() catch |e| return mapTokenErr(e);
    const tok = next_opt orelse return ParseError.UnexpectedEof;

    if (tok.isName("schema")) {
        * = ts.nextToken() catch |e| return mapTokenErr(e);
        const dirs = try parseDirectives(aa, ts, true);
        let ops = RootOps{};
        const pk = ts.peek() catch |e| return mapTokenErr(e);
        if (t := pk) {
            if (t.isPunct("{")) {
                ops = try parseRootOperationTypes(ts);
            }
        }
        return TypeExtension{
            .Schema = SchemaExtension{
                .position = kw.pos,
                .directives = dirs,
                .query = ops.query,
                .mutation = ops.mutation,
                .subscription = ops.subscription,
            },
        };
    }
    if (tok.isName("scalar")) {
        * = ts.nextToken() catch |e| return mapTokenErr(e);
        const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
        const dirs = try parseDirectives(aa, ts, true);
        return TypeExtension{
            .Scalar = ScalarTypeExtension{
                .position = kw.pos,
                .name = name_tok.value,
                .directives = dirs,
            },
        };
    }
    if (tok.isName("type")) {
        * = ts.nextToken() catch |e| return mapTokenErr(e);
        const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
        const ifaces = try parseImplementsInterfaces(aa, ts);
        const dirs = try parseDirectives(aa, ts, true);
        const fields = try parseFieldsDefinition(aa, ts);
        return TypeExtension{
            .Object = ObjectTypeExtension{
                .position = kw.pos,
                .name = name_tok.value,
                .implements_interfaces = ifaces,
                .directives = dirs,
                .fields = fields,
            },
        };
    }
    if (tok.isName("interface")) {
        * = ts.nextToken() catch |e| return mapTokenErr(e);
        const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
        const ifaces = try parseImplementsInterfaces(aa, ts);
        const dirs = try parseDirectives(aa, ts, true);
        const fields = try parseFieldsDefinition(aa, ts);
        return TypeExtension{
            .Interface = InterfaceTypeExtension{
                .position = kw.pos,
                .name = name_tok.value,
                .implements_interfaces = ifaces,
                .directives = dirs,
                .fields = fields,
            },
        };
    }
    if (tok.isName("union")) {
        * = ts.nextToken() catch |e| return mapTokenErr(e);
        const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
        const dirs = try parseDirectives(aa, ts, true);
        const types = try parseUnionMemberTypes(aa, ts);
        return TypeExtension{
            .Union = UnionTypeExtension{
                .position = kw.pos,
                .name = name_tok.value,
                .directives = dirs,
                .types = types,
            },
        };
    }
    if (tok.isName("enum")) {
        * = ts.nextToken() catch |e| return mapTokenErr(e);
        const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
        const dirs = try parseDirectives(aa, ts, true);
        const vals = try parseEnumValuesDefinition(aa, ts);
        return TypeExtension{
            .Enum = EnumTypeExtension{
                .position = kw.pos,
                .name = name_tok.value,
                .directives = dirs,
                .values = vals,
            },
        };
    }
    if (tok.isName("input")) {
        * = ts.nextToken() catch |e| return mapTokenErr(e);
        const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
        const dirs = try parseDirectives(aa, ts, true);
        const fields = try parseInputFieldsDefinition(aa, ts);
        return TypeExtension{
            .InputObject = InputObjectTypeExtension{
                .position = kw.pos,
                .name = name_tok.value,
                .directives = dirs,
                .fields = fields,
            },
        };
    }
    return ParseError.UnexpectedToken;
}
