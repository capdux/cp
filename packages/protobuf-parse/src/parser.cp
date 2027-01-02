// parser.cp — High-level Parser builder, dependency resolution, and Protoc command builder
// Ported from crates.io/protobuf-parse@3.7.2:
//   parser.rs, which_parser.rs, parse_and_typecheck.rs, pure/parse_and_typecheck.rs,
//   pure/parse_dependencies.rs, protoc/command.rs

const std = @import("std");
import { ManagedVec } from "cap:col";

import { ProtoPath, stripIncludePrefix } from "./ident.cp";
import { FileDescriptor } from "./model.cp";
import { FileDescriptorProto, FileDescriptorSet } from "./descriptor.cp";
import { PureParser, parseProtoFile } from "./pure_parser.cp";
import { TypeResolver } from "./type_resolver.cp";
import { Converter } from "./convert.cp";

pub enum WhichParser {
    Pure,
    Protoc,
}

/// An in-memory `.proto` source file (path + UTF-8 source text).
pub struct ProtoSource {
    path: []const u8,
    content: []const u8,
}

/// Output of `parseAndTypecheck`: resolved relative paths and converted `FileDescriptorProto`s.
pub struct ParsedAndTypechecked {
    relative_paths: ManagedVec<ProtoPath>,
    file_descriptors: ManagedVec<FileDescriptorProto>,

    pub static fn empty(): ParsedAndTypechecked {
        return ParsedAndTypechecked.init(std.heap.page_allocator);
    }

    pub static fn init(allocator: std.mem.Allocator): ParsedAndTypechecked {
        return ParsedAndTypechecked{
            .relative_paths = ManagedVec<ProtoPath>.init(allocator),
            .file_descriptors = ManagedVec<FileDescriptorProto>.init(allocator),
        };
    }

    pub fn deinit(*_: ParsedAndTypechecked, allocator: std.mem.Allocator) {
        for (*p of _.relative_paths.items) {
            p.deinit(allocator);
        }
        _.relative_paths.deinit();
        for (*fd of _.file_descriptors.items) {
            fd.deinit(allocator);
        }
        _.file_descriptors.deinit();
    }

    /// Converts into a `FileDescriptorSet` containing all parsed descriptors.
    pub fn intoFileDescriptorSet(*_: ParsedAndTypechecked, allocator: std.mem.Allocator): FileDescriptorSet {
        let fds = FileDescriptorSet.emptyWithAllocator(allocator);
        fds.file = _.file_descriptors;
        _.file_descriptors = ManagedVec<FileDescriptorProto>.init(allocator);
        for (*p of _.relative_paths.items) {
            p.deinit(allocator);
        }
        _.relative_paths.deinit();
        _.relative_paths = ManagedVec<ProtoPath>.init(allocator);
        return fds;
    }
}

/// High-level `.proto` parser configuration builder matching `protobuf_parse::Parser`.
pub struct Parser {
    allocator: std.mem.Allocator,
    which_parser: WhichParser,
    includes: ManagedVec<[]u8>,
    inputs: ManagedVec<[]u8>,
    in_memory_sources: ManagedVec<OwnedProtoSource>,
    protoc_path_override: ([]u8)?,
    protoc_extra_args: ManagedVec<[]u8>,
    capture_stderr: bool,

    pub static fn init(allocator: std.mem.Allocator): Parser {
        return Parser{
            .allocator = allocator,
            .which_parser = WhichParser.Pure,
            .includes = ManagedVec<[]u8>.init(allocator),
            .inputs = ManagedVec<[]u8>.init(allocator),
            .in_memory_sources = ManagedVec<OwnedProtoSource>.init(allocator),
            .protoc_path_override = null,
            .protoc_extra_args = ManagedVec<[]u8>.init(allocator),
            .capture_stderr = false,
        };
    }

    pub fn deinit(*_: Parser) {
        for (inc of _.includes.items) unsafe { _.allocator.free(inc); }
        _.includes.deinit();
        for (inp of _.inputs.items) unsafe { _.allocator.free(inp); }
        _.inputs.deinit();
        for (*src of _.in_memory_sources.items) src.deinit(_.allocator);
        _.in_memory_sources.deinit();
        if (p := _.protoc_path_override) unsafe { _.allocator.free(p); }
        for (arg of _.protoc_extra_args.items) unsafe { _.allocator.free(arg); }
        _.protoc_extra_args.deinit();
    }

    pub fn pure(*_: Parser): *Parser {
        _.which_parser = WhichParser.Pure;
        return _;
    }

    pub fn protoc(*_: Parser): *Parser {
        _.which_parser = WhichParser.Protoc;
        return _;
    }

    pub fn include(*_: Parser, dir: []const u8): !*Parser {
        try _.includes.push(try unsafe { _.allocator.dupe(u8, dir) });
        return _;
    }

    pub fn input(*_: Parser, file_path: []const u8): !*Parser {
        try _.inputs.push(try unsafe { _.allocator.dupe(u8, file_path) });
        return _;
    }

    pub fn addSource(*_: Parser, path: []const u8, content: []const u8): !*Parser {
        try _.in_memory_sources.push(OwnedProtoSource{
            .path = try unsafe { _.allocator.dupe(u8, path) },
            .content = try unsafe { _.allocator.dupe(u8, content) },
        });
        return _;
    }

    pub fn protocPath(*_: Parser, path: []const u8): !*Parser {
        if (old := _.protoc_path_override) unsafe { _.allocator.free(old); }
        _.protoc_path_override = try unsafe { _.allocator.dupe(u8, path) };
        return _;
    }

    pub fn protocExtraArg(*_: Parser, arg: []const u8): !*Parser {
        try _.protoc_extra_args.push(try unsafe { _.allocator.dupe(u8, arg) });
        return _;
    }

    pub fn setCaptureStderr(*_: Parser): *Parser {
        _.capture_stderr = true;
        return _;
    }

    /// Parses and typechecks all configured in-memory sources into `ParsedAndTypechecked`.
    pub fn parseAndTypecheckInMemory(_: Parser): ParsedAndTypechecked! {
        let slices = ManagedVec<ProtoSource>.init(_.allocator);
        for (s of _.in_memory_sources.items) {
            try slices.push(ProtoSource{
                .path = s.path,
                .content = s.content,
            });
        }
        return parseAndTypecheckSources(_.allocator, slices.items);
    }

    /// Builds a `FileDescriptorSet` from all configured in-memory sources.
    pub fn fileDescriptorSetInMemory(_: Parser): FileDescriptorSet! {
        let res = try _.parseAndTypecheckInMemory();
        return res.intoFileDescriptorSet(_.allocator);
    }

    /// Builds CLI arguments that would be passed to `protoc --descriptor_set_out=...`.
    pub fn buildProtocArgs(_: Parser, descriptor_set_out: []const u8): ManagedVec<[]u8>! {
        let args = ManagedVec<[]u8>.init(_.allocator);
        errdefer {
            for (a of args.items) unsafe { _.allocator.free(a); }
            args.deinit();
        }
        const bin = _.protoc_path_override orelse "protoc";
        try args.push(try unsafe { _.allocator.dupe(u8, bin) });
        try args.push(try std.fmt.allocPrint(_.allocator, "--descriptor_set_out={s}", .{descriptor_set_out}));
        try args.push(try unsafe { _.allocator.dupe(u8, "--include_imports") });
        try args.push(try unsafe { _.allocator.dupe(u8, "--include_source_info") });
        for (inc of _.includes.items) {
            try args.push(try std.fmt.allocPrint(_.allocator, "-I{s}", .{inc}));
        }
        for (extra of _.protoc_extra_args.items) {
            try args.push(try unsafe { _.allocator.dupe(u8, extra) });
        }
        for (inp of _.inputs.items) {
            try args.push(try unsafe { _.allocator.dupe(u8, inp) });
        }
        return args;
    }
}

pub struct OwnedProtoSource {
    path: []u8,
    content: []u8,

    pub fn deinit(*_: OwnedProtoSource, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
        unsafe { allocator.free(_.content); }
    }
}

/// Owned list of `ProtoPath` entries backed by `ManagedVec<ProtoPath>`.
pub struct ProtoPathList {
    vec: ManagedVec<ProtoPath>,
    items: []ProtoPath,

    pub fn deinit(*_: ProtoPathList, allocator: std.mem.Allocator) {
        * = allocator;
        _.vec.deinit();
        _.items = &.{};
    }

    ~init() {
        _.vec.deinit();
        _.items = &.{};
    }
}

/// Parses and typechecks a slice of in-memory `.proto` files (resolving cross-file imports & types).
pub fn parseAndTypecheckSources(allocator: std.mem.Allocator, sources: []const ProtoSource): ParsedAndTypechecked! {
    let parsed_files = ManagedVec<FileDescriptor>.init(allocator);
    defer {
        for (*pf of parsed_files.items) pf.deinit(allocator);
        parsed_files.deinit();
    }

    let resolver = TypeResolver.init(allocator);
    defer resolver.deinit();

    // Pass 1: Parse all files and register every message/enum symbol in TypeResolver
    let idx1: usize = 0;
    while (idx1 < sources.len) {
        const src = sources[idx1];
        const fd = try parseProtoFile(allocator, src.content);
        try parsed_files.push(fd);
        try resolver.registerFile(parsed_files.items[idx1], idx1);
        idx1 += 1;
    }

    // Pass 2: Convert each parsed AST into a fully-resolved FileDescriptorProto
    let result = ParsedAndTypechecked.init(allocator);
    errdefer result.deinit(allocator);

    let idx2: usize = 0;
    while (idx2 < sources.len) {
        const src = sources[idx2];
        const rel = try ProtoPath.fromSlice(allocator, src.path);
        try result.relative_paths.push(rel);

        let conv = Converter.init(allocator, &resolver, parsed_files.items[idx2].syntax);
        const fdp = try conv.convertFile(src.path, parsed_files.items[idx2]);
        try result.file_descriptors.push(fdp);
        idx2 += 1;
    }

    return result;
}

/// Convenience helper: parses and typechecks a single `.proto` source string into a `FileDescriptorProto`.
pub fn parseSingleProto(allocator: std.mem.Allocator, file_name: []const u8, content: []const u8): FileDescriptorProto! {
    let fd = try parseProtoFile(allocator, content);
    defer fd.deinit(allocator);

    let resolver = TypeResolver.init(allocator);
    defer resolver.deinit();
    try resolver.registerFile(fd, 0);

    let conv = Converter.init(allocator, &resolver, fd.syntax);
    return conv.convertFile(file_name, fd);
}

/// Extracts the list of imported `.proto` paths from a single `.proto` source string.
pub fn parseDependencies(allocator: std.mem.Allocator, content: []const u8): ProtoPathList! {
    let fd = try parseProtoFile(allocator, content);
    defer fd.deinit(allocator);

    let deps = ManagedVec<ProtoPath>.init(allocator);
    errdefer {
        for (*d of deps.items) d.deinit(allocator);
        deps.deinit();
    }
    for (imp of fd.imports.items) {
        try deps.push(try imp.path.clone(allocator));
    }
    const items = deps.items;
    return ProtoPathList{
        .vec = deps,
        .items = items,
    };
}
