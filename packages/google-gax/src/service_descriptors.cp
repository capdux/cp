// packages/google-gax/src/service_descriptors.cp
// Protobuf Service / Method / Message Descriptor Registry (`src/protobuf.js` + `src/grpc.js` `loadProtoJSON`).

const std = @import("std");
import { ManagedVec } from "cap:col";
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
    pub fields: ManagedVec<ProtoFieldDesc>? = null;

    pub static fn init(fullName: string): ProtoMessageDesc {
        return ProtoMessageDesc{
            fullName: fullName,
            fields: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.fields != null) {
            const v = &_.fields.?;
            v.deinit();
            _.fields = null;
        }
    }

    pub fn addField(*_, alloc: std.mem.Allocator, f: ProtoFieldDesc): void! {
        if (_.fields == null) {
            _.fields = ManagedVec<ProtoFieldDesc>.init(alloc);
        }
        const v = &_.fields.?;
        try v.push(f);
    }

    pub fn findByNumber(num: u32): ProtoFieldDesc? {
        if (_.fields == null) return null;
        const v = &_.fields.?;
        const slice = v.asSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (slice[i].number == num) return slice[i];
            i += 1;
        }
        return null;
    }

    pub fn findByName(name: string): ProtoFieldDesc? {
        if (_.fields == null) return null;
        const v = &_.fields.?;
        const slice = v.asSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (std.mem.eql(u8, slice[i].name, name) || std.mem.eql(u8, slice[i].jsonName, name)) {
                return slice[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn fieldCount(): usize {
        if (_.fields == null) return 0;
        const v = &_.fields.?;
        return v.length();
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
    pub oauthScopes: ManagedVec<string>? = null;
    pub methods: ManagedVec<ProtoMethodDesc>? = null;

    pub static fn init(fullName: string, defaultHost: string): ProtoServiceDesc {
        return ProtoServiceDesc{
            fullName: fullName,
            defaultHost: defaultHost,
            oauthScopes: null,
            methods: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.oauthScopes != null) {
            const v = &_.oauthScopes.?;
            v.deinit();
            _.oauthScopes = null;
        }
        if (_.methods != null) {
            const v = &_.methods.?;
            v.deinit();
            _.methods = null;
        }
    }

    pub fn addScope(*_, alloc: std.mem.Allocator, scope: string): void! {
        if (_.oauthScopes == null) {
            _.oauthScopes = ManagedVec<string>.init(alloc);
        }
        const v = &_.oauthScopes.?;
        try v.push(scope);
    }

    pub fn addMethod(*_, alloc: std.mem.Allocator, m: ProtoMethodDesc): void! {
        if (_.methods == null) {
            _.methods = ManagedVec<ProtoMethodDesc>.init(alloc);
        }
        const v = &_.methods.?;
        try v.push(m);
    }

    pub fn findMethod(name: string): ProtoMethodDesc? {
        if (_.methods == null) return null;
        const v = &_.methods.?;
        const slice = v.asSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (eqIgnoreCase(slice[i].name, name)) return slice[i];
            i += 1;
        }
        return null;
    }
}

/// Root Protobuf descriptor pool (`protobuf.Root` in `src/protobuf.js`).
pub struct ProtoDescriptorPool {
    pub messages: ManagedVec<ProtoMessageDesc>? = null;
    pub services: ManagedVec<ProtoServiceDesc>? = null;

    pub static fn init(): ProtoDescriptorPool {
        return ProtoDescriptorPool{
            messages: null,
            services: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.messages != null) {
            const mv = &_.messages.?;
            const mslice = mv.asMutSlice();
            let i: usize = 0;
            while (i < mslice.len) {
                mslice[i].deinit(alloc);
                i += 1;
            }
            mv.deinit();
            _.messages = null;
        }
        if (_.services != null) {
            const sv = &_.services.?;
            const sslice = sv.asMutSlice();
            let i: usize = 0;
            while (i < sslice.len) {
                sslice[i].deinit(alloc);
                i += 1;
            }
            sv.deinit();
            _.services = null;
        }
    }

    pub fn registerMessage(*_, alloc: std.mem.Allocator, desc: ProtoMessageDesc): void! {
        if (_.messages == null) {
            _.messages = ManagedVec<ProtoMessageDesc>.init(alloc);
        }
        const v = &_.messages.?;
        try v.push(desc);
    }

    pub fn registerService(*_, alloc: std.mem.Allocator, svc: ProtoServiceDesc): void! {
        if (_.services == null) {
            _.services = ManagedVec<ProtoServiceDesc>.init(alloc);
        }
        const v = &_.services.?;
        try v.push(svc);
    }

    pub fn lookupMessage(fullName: string): usize? {
        if (_.messages == null) return null;
        const v = &_.messages.?;
        const slice = v.asSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (std.mem.eql(u8, slice[i].fullName, fullName)) return i;
            i += 1;
        }
        return null;
    }

    pub fn lookupService(fullName: string): usize? {
        if (_.services == null) return null;
        const v = &_.services.?;
        const slice = v.asSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (std.mem.eql(u8, slice[i].fullName, fullName)) return i;
            i += 1;
        }
        return null;
    }

    /// Resolve an RPC method by `"package.Service/Method"` or `"package.Service.Method"`.
    pub fn resolveRpcMethod(fullMethodPath: string): ProtoMethodDesc? {
        if (_.services == null) return null;
        const clean = if (fullMethodPath.len > 0 && fullMethodPath[0] == '/') fullMethodPath[1..] else fullMethodPath;
        if (slash := std.mem.lastIndexOfScalar(u8, clean, '/')) {
            const svcName = clean[0..slash];
            const methName = clean[slash + 1 ..];
            if (sIdx := _.lookupService(svcName)) {
                const v = &_.services.?;
                const slice = v.asSlice();
                return slice[sIdx].findMethod(methName);
            }
        }
        return null;
    }
}
