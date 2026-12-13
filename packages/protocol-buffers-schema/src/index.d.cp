// Type definitions for CP

export fn tokenize(alloc: std.mem.Allocator, input: &[]u8): ![][]u8;
export fn freeTokens(alloc: std.mem.Allocator, tokens: [][]u8);
export class OptionEntry {
    key: &[]u8,
    value: OptionValue,
}

export class MapType {
    from: &[]u8,
    to: &[]u8,
}

export class Extensions {
    from: i64,
    to: i64,
}

export class Field {
    name: &[]u8,
    field_type: &[]u8,
    tag: i64,
    map: MapType?,
    oneof: (&[]u8)?,
    required: bool,
    repeated: bool,
    options: &[]OptionEntry,
}

export class EnumValue {
    name: &[]u8,
    value: i64,
    options: &[]OptionEntry,
}

export class Enum {
    name: &[]u8,
    values: &[]EnumValue,
    options: &[]OptionEntry,
}

export class Extend {
    name: &[]u8,
    message: ProtoMessage,
}

export class ProtoMessage {
    name: &[]u8,
    options: &[]OptionEntry,
    enums: &[]Enum,
    extends_list: &[]Extend,
    messages: &[]ProtoMessage,
    fields: &[]Field,
    extensions: Extensions?,
}

export class RpcMethod {
    name: &[]u8,
    input_type: &[]u8,
    output_type: &[]u8,
    client_streaming: bool,
    server_streaming: bool,
    options: &[]OptionEntry,
}

export class Service {
    name: &[]u8,
    methods: &[]RpcMethod,
    options: &[]OptionEntry,
}

export class Schema {
    syntax: u8,
    package: (&[]u8)?,
    imports: &[]&[]u8,
    enums: &[]Enum,
    messages: &[]ProtoMessage,
    options: &[]OptionEntry,
    extends_list: &[]Extend,
    services: &[]Service,
    arena: &mut std.heap.ArenaAllocator,
    backing: std.mem.Allocator,
    fn deinit(_: auto);
}

export fn findOption(entries: &[]OptionEntry, key: &[]u8): OptionValue?;
export fn parse(backing: std.mem.Allocator, input: &[]u8): !Schema;
export fn stringify(alloc: std.mem.Allocator, schema: Schema): ![]u8;
