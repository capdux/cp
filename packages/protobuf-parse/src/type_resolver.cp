// type_resolver.cp — Protobuf lexical scope & symbol table type resolver
// Ported from crates.io/protobuf-parse@3.7.2 src/pure/convert/type_resolver.rs

const std = @import("std");
import { ProtobufAbsPath, ProtobufPath } from "./ident.cp";
import { FileDescriptor, ProtoMessage, Enumeration, FieldTypeTag } from "./model.cp";
import { FieldDescriptorType } from "./descriptor.cp";

pub err ResolveError {
    TypeNotFound,
    ExpectedMessageType,
    ExpectedEnumType,
    DuplicateSymbol,
    InvalidTypePath,
    OutOfMemory,
}

/// Kind of symbol registered in the protobuf type table.
pub enum ResolvedSymbolKind {
    ProtoMessage,
    Enum,
}

/// A resolved protobuf message or enum symbol with its fully-qualified name (`.pkg.Msg`).
pub struct ResolvedSymbol {
    kind: ResolvedSymbolKind,
    full_name: []u8,
    file_index: usize,

    pub fn deinit(*_: ResolvedSymbol, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.full_name); }
    }

    pub fn toFieldDescriptorType(_: ResolvedSymbol): FieldDescriptorType {
        return switch (_.kind) {
            .ProtoMessage => FieldDescriptorType.TypeMessage,
            .Enum => FieldDescriptorType.TypeEnum,
        };
    }
}

/// Holds all symbols indexed across a `.proto` file and its transitive/direct imports.
pub struct TypeResolver {
    allocator: std.mem.Allocator,
    symbols: std.ArrayListUnmanaged(ResolvedSymbol),

    pub static fn init(allocator: std.mem.Allocator): TypeResolver {
        return TypeResolver{
            .allocator = allocator,
            .symbols = std.ArrayListUnmanaged(ResolvedSymbol).empty,
        };
    }

    pub fn deinit(*_: TypeResolver) {
        for (*sym of _.symbols.items) {
            sym.deinit(_.allocator);
        }
        _.symbols.deinit(_.allocator);
    }

    /// Registers all top-level and nested messages and enums from a parsed `FileDescriptor`.
    pub fn registerFile(*_: TypeResolver, fd: FileDescriptor, file_index: usize): void! {
        let pkg = try fd.package.clone(_.allocator);
        defer pkg.deinit(_.allocator);

        for (en of fd.enums.items) {
            try _.registerEnum(pkg.asStr(), en, file_index);
        }
        for (msg of fd.messages.items) {
            try _.registerMessage(pkg.asStr(), msg, file_index);
        }
    }

    fn registerEnum(*_: TypeResolver, scope: []const u8, en: Enumeration, file_index: usize): void! {
        const full = try joinScope(_.allocator, scope, en.name);
        errdefer { unsafe { _.allocator.free(full); } }
        if (_.findExact(full) != null) {
            unsafe { _.allocator.free(full); }
            return;
        }
        try _.symbols.append(_.allocator, ResolvedSymbol{
            .kind = ResolvedSymbolKind.Enum,
            .full_name = full,
            .file_index = file_index,
        });
    }

    fn registerMessage(*_: TypeResolver, scope: []const u8, msg: ProtoMessage, file_index: usize): void! {
        const full = try joinScope(_.allocator, scope, msg.name);
        errdefer { unsafe { _.allocator.free(full); } }
        if (_.findExact(full) == null) {
            try _.symbols.append(_.allocator, ResolvedSymbol{
                .kind = ResolvedSymbolKind.ProtoMessage,
                .full_name = full,
                .file_index = file_index,
            });
        } else {
            unsafe { _.allocator.free(full); }
        }
        const child_scope = try joinScope(_.allocator, scope, msg.name);
        defer { unsafe { _.allocator.free(child_scope); } }

        for (en of msg.enums.items) {
            try _.registerEnum(child_scope, en, file_index);
        }
        for (nested of msg.messages.items) {
            try _.registerMessage(child_scope, nested, file_index);
        }

        // Also register synthetic group message types if present
        for (f of msg.fields.items) {
            if (f.typ.tag == FieldTypeTag.Group) {
                if (g := f.typ.group) {
                    const gfull = try joinScope(_.allocator, child_scope, g.name);
                    if (_.findExact(gfull) == null) {
                        try _.symbols.append(_.allocator, ResolvedSymbol{
                            .kind = ResolvedSymbolKind.ProtoMessage,
                            .full_name = gfull,
                            .file_index = file_index,
                        });
                    } else {
                        unsafe { _.allocator.free(gfull); }
                    }
                }
            }
        }
    }

    /// Exact lookup by fully-qualified leading-dot name (e.g. `".foo.bar.Baz"`).
    pub fn findExact(_: TypeResolver, abs_name: []const u8): ResolvedSymbol? {
        for (sym of _.symbols.items) {
            if (std.mem.eql(u8, sym.full_name, abs_name)) {
                return sym;
            }
        }
        return null;
    }

    /// Resolves a protobuf type reference (absolute `.pkg.Msg` or relative `Msg` / `Sub.Msg`)
    /// from the given lexical scope (e.g. `".pkg.OuterMsg"` or `".pkg"` or `""`),
    /// following Protocol Buffers' innermost-to-outermost scoping algorithm.
    pub fn resolve(_: TypeResolver, current_scope: []const u8, ref_path: ProtobufPath): ResolvedSymbol! {
        const raw = ref_path.asStr();
        if (raw.len == 0) return error.InvalidTypePath;

        // Absolute path: exact lookup only
        if (ref_path.isAbs()) {
            if (sym := _.findExact(raw)) {
                return sym;
            }
            return error.TypeNotFound;
        }

        // Relative path: walk from `current_scope` up through enclosing scopes to root `""`
        let scope: []const u8 = current_scope;
        while (true) {
            const candidate = try joinScope(_.allocator, scope, raw);
            defer { unsafe { _.allocator.free(candidate); } }
            if (sym := _.findExact(candidate)) {
                return sym;
            }
            if (scope.len == 0) break;
            if (last_dot := std.mem.lastIndexOfScalar(u8, scope, '.')) {
                scope = scope[0..last_dot];
            } else {
                break;
            }
        }

        return error.TypeNotFound;
    }

    /// Resolves a type reference and asserts that it is a `ProtoMessage` (e.g. for `extend` or `rpc`).
    pub fn resolveMessage(_: TypeResolver, current_scope: []const u8, ref_path: ProtobufPath): ResolvedSymbol! {
        const sym = try _.resolve(current_scope, ref_path);
        if (sym.kind != ResolvedSymbolKind.ProtoMessage) {
            return error.ExpectedMessageType;
        }
        return sym;
    }

    /// Resolves a type reference and asserts that it is an `Enum`.
    pub fn resolveEnum(_: TypeResolver, current_scope: []const u8, ref_path: ProtobufPath): ResolvedSymbol! {
        const sym = try _.resolve(current_scope, ref_path);
        if (sym.kind != ResolvedSymbolKind.Enum) {
            return error.ExpectedEnumType;
        }
        return sym;
    }

    /// Returns the total number of registered symbols.
    pub fn symbolCount(_: TypeResolver): usize {
        return _.symbols.items.len;
    }
}

/// Joins an absolute scope (e.g. `""` or `".a.b"`) with a relative path (e.g. `"C"` or `"C.D"`).
pub fn joinScope(allocator: std.mem.Allocator, scope: []const u8, rel: []const u8): []u8! {
    if (scope.len == 0) {
        let out = try unsafe { allocator.alloc(u8, 1 + rel.len) };
        out[0] = '.';
        @memcpy(out[1..], rel);
        return out;
    }
    let out = try unsafe { allocator.alloc(u8, scope.len + 1 + rel.len) };
    @memcpy(out[0..scope.len], scope);
    out[scope.len] = '.';
    @memcpy(out[scope.len + 1 ..], rel);
    return out;
}

/// Maps a primitive `FieldTypeTag` to its `FieldDescriptorType`.
pub fn scalarToDescriptorType(tag: FieldTypeTag): FieldDescriptorType? {
    return switch (tag) {
        .Double => FieldDescriptorType.TypeDouble,
        .Float => FieldDescriptorType.TypeFloat,
        .Int64 => FieldDescriptorType.TypeInt64,
        .Uint64 => FieldDescriptorType.TypeUint64,
        .Int32 => FieldDescriptorType.TypeInt32,
        .Fixed64 => FieldDescriptorType.TypeFixed64,
        .Fixed32 => FieldDescriptorType.TypeFixed32,
        .Bool => FieldDescriptorType.TypeBool,
        .String => FieldDescriptorType.TypeString,
        .Bytes => FieldDescriptorType.TypeBytes,
        .Uint32 => FieldDescriptorType.TypeUint32,
        .Sfixed32 => FieldDescriptorType.TypeSfixed32,
        .Sfixed64 => FieldDescriptorType.TypeSfixed64,
        .Sint32 => FieldDescriptorType.TypeSint32,
        .Sint64 => FieldDescriptorType.TypeSint64,
        else => null,
    };
}
