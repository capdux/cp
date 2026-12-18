// packages/google-gax/src/service_descriptors.cp
// Protobuf Service / Method / Message Descriptor Registry (`src/protobuf.js` + `src/grpc.js` `loadProtoJSON`).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { HttpRule } from "./routing_header.cp";

/// Protobuf field cardinality.
pub enum FieldCardinality {
    Optional = 1,
    Required = 2,
    Repeated = 3,
}

/// Protobuf scalar/composite field type.
pub enum ProtoType {
    Double = 1,
    Float = 2,
    Int64 = 3,
    UInt64 = 4,
    Int32 = 5,
    Fixed64 = 6,
    Fixed32 = 7,
    Bool = 8,
    String = 9,
    Message = 11,
    Bytes = 12,
    UInt32 = 13,
    Enum = 14,
    SFixed32 = 15,
    SFixed64 = 16,
    SInt32 = 17,
    SInt64 = 18,
}

/// Field descriptor inside a `ProtoMessageDesc`.
pub struct ProtoFieldDesc {
    pub name: string = "";
    pub jsonName: string = "";
    pub number: u32 = 0;
    pub fieldType: ProtoType = ProtoType.String;
    pub cardinality: FieldCardinality = FieldCardinality.Optional;
    pub typeName: string = ""; // for Message / Enum references
    pub isOneof: bool = false;
    pub oneofName: string = "";
}

/// Message descriptor (`protobuf.Type` in `src/protobuf.js`).
pub struct ProtoMessageDesc {
    pub fullName: string;
    pub fields: std.ArrayListUnmanaged(ProtoFieldDesc);

    pub static fn init(fullName: string): ProtoMessageDesc {
        return ProtoMessageDesc{
            fullName: fullName,
            fields: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.fields.deinit(alloc);
    }

    pub fn addField(*_, alloc: std.mem.Allocator, f: ProtoFieldDesc): void! {
        try _.fields.append(alloc, f);
    }

    pub fn findByNumber(num: u32): ProtoFieldDesc? {
        let i: usize = 0;
        while (i < _.fields.items.len) {
            if (_.fields.items[i].number == num) return _.fields.items[i];
            i += 1;
        }
        return null;
    }

    pub fn findByName(name: string): ProtoFieldDesc? {
        let i: usize = 0;
        while (i < _.fields.items.len) {
            if (std.mem.eql(u8, _.fields.items[i].name, name) || std.mem.eql(u8, _.fields.items[i].jsonName, name)) {
                return _.fields.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn fieldCount(): usize {
        return _.fields.items.len;
    }
}

/// RPC method descriptor inside a `ProtoServiceDesc` (`protobuf.Method`).
pub struct ProtoMethodDesc {
    pub name: string = "";
    pub requestType: string = "";
    pub responseType: string = "";
    pub clientStreaming: bool = false;
    pub serverStreaming: bool = false;
    pub httpRule: HttpRule? = null;
    pub isLongRunning: bool = false;
    pub isDeprecated: bool = false;

    pub fn isUnary(): bool {
        return !_.clientStreaming && !_.serverStreaming;
    }

    pub fn isBidi(): bool {
        return _.clientStreaming && _.serverStreaming;
    }
}

/// Service descriptor (`protobuf.Service`).
pub struct ProtoServiceDesc {
    pub fullName: string;
    pub defaultHost: string;
    pub oauthScopes: std.ArrayListUnmanaged(string);
    pub methods: std.ArrayListUnmanaged(ProtoMethodDesc);

    pub static fn init(fullName: string, defaultHost: string): ProtoServiceDesc {
        return ProtoServiceDesc{
            fullName: fullName,
            defaultHost: defaultHost,
            oauthScopes: .empty,
            methods: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.oauthScopes.deinit(alloc);
        _.methods.deinit(alloc);
    }

    pub fn addScope(*_, alloc: std.mem.Allocator, scope: string): void! {
        try _.oauthScopes.append(alloc, scope);
    }

    pub fn addMethod(*_, alloc: std.mem.Allocator, m: ProtoMethodDesc): void! {
        try _.methods.append(alloc, m);
    }

    pub fn findMethod(name: string): ProtoMethodDesc? {
        let i: usize = 0;
        while (i < _.methods.items.len) {
            if (eqIgnoreCase(_.methods.items[i].name, name)) return _.methods.items[i];
            i += 1;
        }
        return null;
    }
}

/// Root Protobuf descriptor pool (`protobuf.Root` in `src/protobuf.js`).
pub struct ProtoDescriptorPool {
    pub messages: std.ArrayListUnmanaged(ProtoMessageDesc);
    pub services: std.ArrayListUnmanaged(ProtoServiceDesc);

    pub static fn init(): ProtoDescriptorPool {
        return ProtoDescriptorPool{
            messages: .empty,
            services: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.messages.items.len) {
            _.messages.items[i].deinit(alloc);
            i += 1;
        }
        _.messages.deinit(alloc);
        i = 0;
        while (i < _.services.items.len) {
            _.services.items[i].deinit(alloc);
            i += 1;
        }
        _.services.deinit(alloc);
    }

    pub fn registerMessage(*_, alloc: std.mem.Allocator, desc: ProtoMessageDesc): void! {
        try _.messages.append(alloc, desc);
    }

    pub fn registerService(*_, alloc: std.mem.Allocator, svc: ProtoServiceDesc): void! {
        try _.services.append(alloc, svc);
    }

    pub fn lookupMessage(fullName: string): usize? {
        let i: usize = 0;
        while (i < _.messages.items.len) {
            if (std.mem.eql(u8, _.messages.items[i].fullName, fullName)) return i;
            i += 1;
        }
        return null;
    }

    pub fn lookupService(fullName: string): usize? {
        let i: usize = 0;
        while (i < _.services.items.len) {
            if (std.mem.eql(u8, _.services.items[i].fullName, fullName)) return i;
            i += 1;
        }
        return null;
    }

    /// Resolve an RPC method by `"package.Service/Method"` or `"package.Service.Method"`.
    pub fn resolveRpcMethod(fullMethodPath: string): ProtoMethodDesc? {
        const clean = if (fullMethodPath.len > 0 && fullMethodPath[0] == '/') fullMethodPath[1..] else fullMethodPath;
        if (slash := std.mem.lastIndexOfScalar(u8, clean, '/')) {
            const svcName = clean[0..slash];
            const methName = clean[slash + 1 ..];
            if (sIdx := _.lookupService(svcName)) {
                return _.services.items[sIdx].findMethod(methName);
            }
        }
        return null;
    }
}
