// descriptor.cp — Standard google.protobuf.FileDescriptorProto & FileDescriptorSet types
// Mirrors google/protobuf/descriptor.proto for pure CP protobuf-parse output

const std = @import("std");
import { ManagedVec } from "cap:col";

/// `FieldDescriptorProto.Type` (1-based wire descriptor enum matching descriptor.proto).
pub enum FieldDescriptorType: i32 {
    TypeDouble = 1,
    TypeFloat = 2,
    TypeInt64 = 3,
    TypeUint64 = 4,
    TypeInt32 = 5,
    TypeFixed64 = 6,
    TypeFixed32 = 7,
    TypeBool = 8,
    TypeString = 9,
    TypeGroup = 10,
    TypeMessage = 11,
    TypeBytes = 12,
    TypeUint32 = 13,
    TypeEnum = 14,
    TypeSfixed32 = 15,
    TypeSfixed64 = 16,
    TypeSint32 = 17,
    TypeSint64 = 18,
}

/// `FieldDescriptorProto.Label` (matching descriptor.proto).
pub enum FieldDescriptorLabel: i32 {
    LabelOptional = 1,
    LabelRequired = 2,
    LabelRepeated = 3,
}

/// `FileOptions.OptimizeMode`
pub enum OptimizeMode: i32 {
    Speed = 1,
    CodeSize = 2,
    LiteRuntime = 3,
}

/// `FieldOptions.CType`
pub enum FieldCType: i32 {
    String = 0,
    Cord = 1,
    StringPiece = 2,
}

/// `FieldOptions.JSType`
pub enum FieldJsType: i32 {
    JsNormal = 0,
    JsString = 1,
    JsNumber = 2,
}

/// `MethodOptions.IdempotencyLevel`
pub enum IdempotencyLevel: i32 {
    IdempotencyUnknown = 0,
    NoSideEffects = 1,
    Idempotent = 2,
}

pub struct UninterpretedOptionNamePart {
    name_part: []u8,
    is_extension: bool,

    pub fn deinit(*_: UninterpretedOptionNamePart, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name_part); }
    }
}

pub struct UninterpretedOption {
    name: ManagedVec<UninterpretedOptionNamePart>,
    identifier_value: ([]u8)?,
    positive_int_value: u64?,
    negative_int_value: i64?,
    double_value: f64?,
    string_value: ([]u8)?,
    aggregate_value: ([]u8)?,

    pub static fn empty(): UninterpretedOption {
        return UninterpretedOption.emptyWithAllocator(std.heap.page_allocator);
    }

    pub static fn emptyWithAllocator(allocator: std.mem.Allocator): UninterpretedOption {
        return UninterpretedOption{
            .name = ManagedVec<UninterpretedOptionNamePart>.init(allocator),
            .identifier_value = null,
            .positive_int_value = null,
            .negative_int_value = null,
            .double_value = null,
            .string_value = null,
            .aggregate_value = null,
        };
    }

    pub fn deinit(*_: UninterpretedOption, allocator: std.mem.Allocator) {
        for (*p of _.name.items) {
            p.deinit(allocator);
        }
        _.name.deinit();
        if (v := _.identifier_value) unsafe { allocator.free(v); }
        if (v := _.string_value) unsafe { allocator.free(v); }
        if (v := _.aggregate_value) unsafe { allocator.free(v); }
    }
}

pub struct FileOptions {
    java_package: ([]u8)?,
    java_outer_classname: ([]u8)?,
    java_multiple_files: bool?,
    java_generate_equals_and_hash: bool?,
    java_string_check_utf8: bool?,
    optimize_for: OptimizeMode?,
    go_package: ([]u8)?,
    cc_generic_services: bool?,
    java_generic_services: bool?,
    py_generic_services: bool?,
    deprecated: bool?,
    cc_enable_arenas: bool?,
    objc_class_prefix: ([]u8)?,
    csharp_namespace: ([]u8)?,
    swift_prefix: ([]u8)?,
    php_class_prefix: ([]u8)?,
    php_namespace: ([]u8)?,
    ruby_package: ([]u8)?,
    uninterpreted_option: ManagedVec<UninterpretedOption>,

    pub static fn empty(): FileOptions {
        return FileOptions.emptyWithAllocator(std.heap.page_allocator);
    }

    pub static fn emptyWithAllocator(allocator: std.mem.Allocator): FileOptions {
        return FileOptions{
            .java_package = null,
            .java_outer_classname = null,
            .java_multiple_files = null,
            .java_generate_equals_and_hash = null,
            .java_string_check_utf8 = null,
            .optimize_for = null,
            .go_package = null,
            .cc_generic_services = null,
            .java_generic_services = null,
            .py_generic_services = null,
            .deprecated = null,
            .cc_enable_arenas = null,
            .objc_class_prefix = null,
            .csharp_namespace = null,
            .swift_prefix = null,
            .php_class_prefix = null,
            .php_namespace = null,
            .ruby_package = null,
            .uninterpreted_option = ManagedVec<UninterpretedOption>.init(allocator),
        };
    }

    pub fn deinit(*_: FileOptions, allocator: std.mem.Allocator) {
        if (v := _.java_package) unsafe { allocator.free(v); }
        if (v := _.java_outer_classname) unsafe { allocator.free(v); }
        if (v := _.go_package) unsafe { allocator.free(v); }
        if (v := _.objc_class_prefix) unsafe { allocator.free(v); }
        if (v := _.csharp_namespace) unsafe { allocator.free(v); }
        if (v := _.swift_prefix) unsafe { allocator.free(v); }
        if (v := _.php_class_prefix) unsafe { allocator.free(v); }
        if (v := _.php_namespace) unsafe { allocator.free(v); }
        if (v := _.ruby_package) unsafe { allocator.free(v); }
        for (*u of _.uninterpreted_option.items) {
            u.deinit(allocator);
        }
        _.uninterpreted_option.deinit();
    }
}

pub struct MessageOptions {
    message_set_wire_format: bool?,
    no_standard_descriptor_accessor: bool?,
    deprecated: bool?,
    map_entry: bool?,
    uninterpreted_option: ManagedVec<UninterpretedOption>,

    pub static fn empty(): MessageOptions {
        return MessageOptions.emptyWithAllocator(std.heap.page_allocator);
    }

    pub static fn emptyWithAllocator(allocator: std.mem.Allocator): MessageOptions {
        return MessageOptions{
            .message_set_wire_format = null,
            .no_standard_descriptor_accessor = null,
            .deprecated = null,
            .map_entry = null,
            .uninterpreted_option = ManagedVec<UninterpretedOption>.init(allocator),
        };
    }

    pub fn deinit(*_: MessageOptions, allocator: std.mem.Allocator) {
        for (*u of _.uninterpreted_option.items) {
            u.deinit(allocator);
        }
        _.uninterpreted_option.deinit();
    }
}

pub struct FieldOptions {
    ctype: FieldCType?,
    is_packed: bool?,
    jstype: FieldJsType?,
    lazy: bool?,
    unverified_lazy: bool?,
    deprecated: bool?,
    weak: bool?,
    uninterpreted_option: ManagedVec<UninterpretedOption>,

    pub static fn empty(): FieldOptions {
        return FieldOptions.emptyWithAllocator(std.heap.page_allocator);
    }

    pub static fn emptyWithAllocator(allocator: std.mem.Allocator): FieldOptions {
        return FieldOptions{
            .ctype = null,
            .is_packed = null,
            .jstype = null,
            .lazy = null,
            .unverified_lazy = null,
            .deprecated = null,
            .weak = null,
            .uninterpreted_option = ManagedVec<UninterpretedOption>.init(allocator),
        };
    }

    pub fn deinit(*_: FieldOptions, allocator: std.mem.Allocator) {
        for (*u of _.uninterpreted_option.items) {
            u.deinit(allocator);
        }
        _.uninterpreted_option.deinit();
    }
}

pub struct OneofOptions {
    uninterpreted_option: ManagedVec<UninterpretedOption>,

    pub static fn empty(): OneofOptions {
        return OneofOptions.emptyWithAllocator(std.heap.page_allocator);
    }

    pub static fn emptyWithAllocator(allocator: std.mem.Allocator): OneofOptions {
        return OneofOptions{
            .uninterpreted_option = ManagedVec<UninterpretedOption>.init(allocator),
        };
    }

    pub fn deinit(*_: OneofOptions, allocator: std.mem.Allocator) {
        for (*u of _.uninterpreted_option.items) {
            u.deinit(allocator);
        }
        _.uninterpreted_option.deinit();
    }
}

pub struct EnumOptions {
    allow_alias: bool?,
    deprecated: bool?,
    uninterpreted_option: ManagedVec<UninterpretedOption>,

    pub static fn empty(): EnumOptions {
        return EnumOptions.emptyWithAllocator(std.heap.page_allocator);
    }

    pub static fn emptyWithAllocator(allocator: std.mem.Allocator): EnumOptions {
        return EnumOptions{
            .allow_alias = null,
            .deprecated = null,
            .uninterpreted_option = ManagedVec<UninterpretedOption>.init(allocator),
        };
    }

    pub fn deinit(*_: EnumOptions, allocator: std.mem.Allocator) {
        for (*u of _.uninterpreted_option.items) {
            u.deinit(allocator);
        }
        _.uninterpreted_option.deinit();
    }
}

pub struct EnumValueOptions {
    deprecated: bool?,
    uninterpreted_option: ManagedVec<UninterpretedOption>,

    pub static fn empty(): EnumValueOptions {
        return EnumValueOptions.emptyWithAllocator(std.heap.page_allocator);
    }

    pub static fn emptyWithAllocator(allocator: std.mem.Allocator): EnumValueOptions {
        return EnumValueOptions{
            .deprecated = null,
            .uninterpreted_option = ManagedVec<UninterpretedOption>.init(allocator),
        };
    }

    pub fn deinit(*_: EnumValueOptions, allocator: std.mem.Allocator) {
        for (*u of _.uninterpreted_option.items) {
            u.deinit(allocator);
        }
        _.uninterpreted_option.deinit();
    }
}

pub struct ServiceOptions {
    deprecated: bool?,
    uninterpreted_option: ManagedVec<UninterpretedOption>,

    pub static fn empty(): ServiceOptions {
        return ServiceOptions.emptyWithAllocator(std.heap.page_allocator);
    }

    pub static fn emptyWithAllocator(allocator: std.mem.Allocator): ServiceOptions {
        return ServiceOptions{
            .deprecated = null,
            .uninterpreted_option = ManagedVec<UninterpretedOption>.init(allocator),
        };
    }

    pub fn deinit(*_: ServiceOptions, allocator: std.mem.Allocator) {
        for (*u of _.uninterpreted_option.items) {
            u.deinit(allocator);
        }
        _.uninterpreted_option.deinit();
    }
}

pub struct MethodOptions {
    deprecated: bool?,
    idempotency_level: IdempotencyLevel?,
    uninterpreted_option: ManagedVec<UninterpretedOption>,

    pub static fn empty(): MethodOptions {
        return MethodOptions.emptyWithAllocator(std.heap.page_allocator);
    }

    pub static fn emptyWithAllocator(allocator: std.mem.Allocator): MethodOptions {
        return MethodOptions{
            .deprecated = null,
            .idempotency_level = null,
            .uninterpreted_option = ManagedVec<UninterpretedOption>.init(allocator),
        };
    }

    pub fn deinit(*_: MethodOptions, allocator: std.mem.Allocator) {
        for (*u of _.uninterpreted_option.items) {
            u.deinit(allocator);
        }
        _.uninterpreted_option.deinit();
    }
}

/// Half-open range `[start, end)` used in descriptor.proto for ExtensionRange / ReservedRange.
pub struct DescriptorRange {
    start: i32,
    end: i32,
}

pub struct FieldDescriptorProto {
    name: []u8,
    number: i32,
    label: FieldDescriptorLabel,
    typ: FieldDescriptorType,
    type_name: ([]u8)?,
    extendee: ([]u8)?,
    default_value: ([]u8)?,
    oneof_index: i32?,
    json_name: ([]u8)?,
    proto3_optional: bool,
    options: FieldOptions,

    pub static fn init(name: []u8, number: i32, label: FieldDescriptorLabel, typ: FieldDescriptorType): FieldDescriptorProto {
        return FieldDescriptorProto{
            .name = name,
            .number = number,
            .label = label,
            .typ = typ,
            .type_name = null,
            .extendee = null,
            .default_value = null,
            .oneof_index = null,
            .json_name = null,
            .proto3_optional = false,
            .options = FieldOptions.empty(),
        };
    }

    pub fn deinit(*_: FieldDescriptorProto, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        if (v := _.type_name) unsafe { allocator.free(v); }
        if (v := _.extendee) unsafe { allocator.free(v); }
        if (v := _.default_value) unsafe { allocator.free(v); }
        if (v := _.json_name) unsafe { allocator.free(v); }
        _.options.deinit(allocator);
    }
}

pub struct OneofDescriptorProto {
    name: []u8,
    options: OneofOptions,

    pub fn deinit(*_: OneofDescriptorProto, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        _.options.deinit(allocator);
    }
}

pub struct EnumValueDescriptorProto {
    name: []u8,
    number: i32,
    options: EnumValueOptions,

    pub fn deinit(*_: EnumValueDescriptorProto, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        _.options.deinit(allocator);
    }
}

pub struct EnumDescriptorProto {
    name: []u8,
    value: ManagedVec<EnumValueDescriptorProto>,
    options: EnumOptions,
    reserved_range: ManagedVec<DescriptorRange>,
    reserved_name: ManagedVec<[]u8>,

    pub static fn init(name: []u8): EnumDescriptorProto {
        return EnumDescriptorProto.initWithAllocator(std.heap.page_allocator, name);
    }

    pub static fn initWithAllocator(allocator: std.mem.Allocator, name: []u8): EnumDescriptorProto {
        return EnumDescriptorProto{
            .name = name,
            .value = ManagedVec<EnumValueDescriptorProto>.init(allocator),
            .options = EnumOptions.emptyWithAllocator(allocator),
            .reserved_range = ManagedVec<DescriptorRange>.init(allocator),
            .reserved_name = ManagedVec<[]u8>.init(allocator),
        };
    }

    pub fn deinit(*_: EnumDescriptorProto, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        for (*v of _.value.items) {
            v.deinit(allocator);
        }
        _.value.deinit();
        _.options.deinit(allocator);
        _.reserved_range.deinit();
        for (rn of _.reserved_name.items) {
            unsafe { allocator.free(rn); }
        }
        _.reserved_name.deinit();
    }
}

pub struct DescriptorProto {
    name: []u8,
    field: ManagedVec<FieldDescriptorProto>,
    extension: ManagedVec<FieldDescriptorProto>,
    nested_type: ManagedVec<DescriptorProto>,
    enum_type: ManagedVec<EnumDescriptorProto>,
    extension_range: ManagedVec<DescriptorRange>,
    oneof_decl: ManagedVec<OneofDescriptorProto>,
    options: MessageOptions,
    reserved_range: ManagedVec<DescriptorRange>,
    reserved_name: ManagedVec<[]u8>,

    pub static fn init(name: []u8): DescriptorProto {
        return DescriptorProto.initWithAllocator(std.heap.page_allocator, name);
    }

    pub static fn initWithAllocator(allocator: std.mem.Allocator, name: []u8): DescriptorProto {
        return DescriptorProto{
            .name = name,
            .field = ManagedVec<FieldDescriptorProto>.init(allocator),
            .extension = ManagedVec<FieldDescriptorProto>.init(allocator),
            .nested_type = ManagedVec<DescriptorProto>.init(allocator),
            .enum_type = ManagedVec<EnumDescriptorProto>.init(allocator),
            .extension_range = ManagedVec<DescriptorRange>.init(allocator),
            .oneof_decl = ManagedVec<OneofDescriptorProto>.init(allocator),
            .options = MessageOptions.emptyWithAllocator(allocator),
            .reserved_range = ManagedVec<DescriptorRange>.init(allocator),
            .reserved_name = ManagedVec<[]u8>.init(allocator),
        };
    }

    pub fn deinit(*_: DescriptorProto, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        for (*f of _.field.items) {
            f.deinit(allocator);
        }
        _.field.deinit();
        for (*e of _.extension.items) {
            e.deinit(allocator);
        }
        _.extension.deinit();
        for (*nt of _.nested_type.items) {
            nt.deinit(allocator);
        }
        _.nested_type.deinit();
        for (*et of _.enum_type.items) {
            et.deinit(allocator);
        }
        _.enum_type.deinit();
        _.extension_range.deinit();
        for (*od of _.oneof_decl.items) {
            od.deinit(allocator);
        }
        _.oneof_decl.deinit();
        _.options.deinit(allocator);
        _.reserved_range.deinit();
        for (rn of _.reserved_name.items) {
            unsafe { allocator.free(rn); }
        }
        _.reserved_name.deinit();
    }

    pub fn fieldByName(_: DescriptorProto, name: []const u8): FieldDescriptorProto? {
        for (f of _.field.items) {
            if (std.mem.eql(u8, f.name, name)) return f;
        }
        return null;
    }

    pub fn nestedTypeByName(_: DescriptorProto, name: []const u8): DescriptorProto? {
        for (nt of _.nested_type.items) {
            if (std.mem.eql(u8, nt.name, name)) return nt;
        }
        return null;
    }
}

pub struct MethodDescriptorProto {
    name: []u8,
    input_type: []u8,
    output_type: []u8,
    options: MethodOptions,
    client_streaming: bool,
    server_streaming: bool,

    pub fn deinit(*_: MethodDescriptorProto, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.input_type); }
        unsafe { allocator.free(_.output_type); }
        _.options.deinit(allocator);
    }
}

pub struct ServiceDescriptorProto {
    name: []u8,
    method: ManagedVec<MethodDescriptorProto>,
    options: ServiceOptions,

    pub static fn init(name: []u8): ServiceDescriptorProto {
        return ServiceDescriptorProto.initWithAllocator(std.heap.page_allocator, name);
    }

    pub static fn initWithAllocator(allocator: std.mem.Allocator, name: []u8): ServiceDescriptorProto {
        return ServiceDescriptorProto{
            .name = name,
            .method = ManagedVec<MethodDescriptorProto>.init(allocator),
            .options = ServiceOptions.emptyWithAllocator(allocator),
        };
    }

    pub fn deinit(*_: ServiceDescriptorProto, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        for (*m of _.method.items) {
            m.deinit(allocator);
        }
        _.method.deinit();
        _.options.deinit(allocator);
    }
}

pub struct FileDescriptorProto {
    name: []u8,
    package: ([]u8)?,
    dependency: ManagedVec<[]u8>,
    public_dependency: ManagedVec<i32>,
    weak_dependency: ManagedVec<i32>,
    message_type: ManagedVec<DescriptorProto>,
    enum_type: ManagedVec<EnumDescriptorProto>,
    service: ManagedVec<ServiceDescriptorProto>,
    extension: ManagedVec<FieldDescriptorProto>,
    options: FileOptions,
    syntax: ([]u8)?,

    pub static fn init(name: []u8): FileDescriptorProto {
        return FileDescriptorProto.initWithAllocator(std.heap.page_allocator, name);
    }

    pub static fn initWithAllocator(allocator: std.mem.Allocator, name: []u8): FileDescriptorProto {
        return FileDescriptorProto{
            .name = name,
            .package = null,
            .dependency = ManagedVec<[]u8>.init(allocator),
            .public_dependency = ManagedVec<i32>.init(allocator),
            .weak_dependency = ManagedVec<i32>.init(allocator),
            .message_type = ManagedVec<DescriptorProto>.init(allocator),
            .enum_type = ManagedVec<EnumDescriptorProto>.init(allocator),
            .service = ManagedVec<ServiceDescriptorProto>.init(allocator),
            .extension = ManagedVec<FieldDescriptorProto>.init(allocator),
            .options = FileOptions.emptyWithAllocator(allocator),
            .syntax = null,
        };
    }

    pub fn deinit(*_: FileDescriptorProto, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        if (v := _.package) unsafe { allocator.free(v); }
        for (d of _.dependency.items) {
            unsafe { allocator.free(d); }
        }
        _.dependency.deinit();
        _.public_dependency.deinit();
        _.weak_dependency.deinit();
        for (*m of _.message_type.items) {
            m.deinit(allocator);
        }
        _.message_type.deinit();
        for (*e of _.enum_type.items) {
            e.deinit(allocator);
        }
        _.enum_type.deinit();
        for (*s of _.service.items) {
            s.deinit(allocator);
        }
        _.service.deinit();
        for (*ext of _.extension.items) {
            ext.deinit(allocator);
        }
        _.extension.deinit();
        _.options.deinit(allocator);
        if (v := _.syntax) unsafe { allocator.free(v); }
    }

    pub fn messageByName(_: FileDescriptorProto, name: []const u8): DescriptorProto? {
        for (m of _.message_type.items) {
            if (std.mem.eql(u8, m.name, name)) return m;
        }
        return null;
    }

    pub fn enumByName(_: FileDescriptorProto, name: []const u8): EnumDescriptorProto? {
        for (e of _.enum_type.items) {
            if (std.mem.eql(u8, e.name, name)) return e;
        }
        return null;
    }

    pub fn serviceByName(_: FileDescriptorProto, name: []const u8): ServiceDescriptorProto? {
        for (s of _.service.items) {
            if (std.mem.eql(u8, s.name, name)) return s;
        }
        return null;
    }
}

pub struct FileDescriptorSet {
    file: ManagedVec<FileDescriptorProto>,

    pub static fn empty(): FileDescriptorSet {
        return FileDescriptorSet.emptyWithAllocator(std.heap.page_allocator);
    }

    pub static fn emptyWithAllocator(allocator: std.mem.Allocator): FileDescriptorSet {
        return FileDescriptorSet{
            .file = ManagedVec<FileDescriptorProto>.init(allocator),
        };
    }

    pub fn deinit(*_: FileDescriptorSet, allocator: std.mem.Allocator) {
        for (*f of _.file.items) {
            f.deinit(allocator);
        }
        _.file.deinit();
    }

    pub fn fileByName(_: FileDescriptorSet, name: []const u8): FileDescriptorProto? {
        for (f of _.file.items) {
            if (std.mem.eql(u8, f.name, name)) return f;
        }
        return null;
    }
}
