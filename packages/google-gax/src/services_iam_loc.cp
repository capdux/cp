// packages/google-gax/src/services_iam_loc.cp
// Pure-CP port of `google-gax@6.18.0` `iamService.js`, `locationService.js`,
// `featureDetection.js`, and `util.js`.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { eqIgnoreCase } from "cap:ascii";

/// `google.type.Expr` CEL condition attached to an IAM binding.
pub struct CelExpr {
    pub expression: string = "";
    pub title: string = "";
    pub description: string = "";
    pub location: string = "";
}

/// `google.iam.v1.Binding` associating a role with members and optional CEL condition.
pub struct IamBinding {
    pub role: string = "";
    pub members: ManagedVec<string>? = null;
    pub condition: CelExpr? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.members != null) {
            const v = &_.members.?;
            v.deinit();
            _.members = null;
        }
    }

    pub fn addMember(*_, alloc: std.mem.Allocator, member: string): void! {
        if (_.members == null) {
            _.members = ManagedVec<string>.init(alloc);
        }
        const v = &_.members.?;
        try v.push(member);
    }

    pub fn hasMember(member: string): bool {
        if (_.members == null) return false;
        const v = &_.members.?;
        const slice = v.asSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (std.mem.eql(u8, slice[i], member)) return true;
            i += 1;
        }
        return false;
    }
}

/// `google.iam.v1.Policy` (`src/iamService.js`).
pub struct IamPolicy {
    pub version: i32;
    pub etag: string;
    pub bindings: ManagedVec<IamBinding>;

    pub static fn init(version: i32, etag: string): IamPolicy {
        return IamPolicy{
            version: if (version > 0) version else 1,
            etag: etag,
            bindings: ManagedVec<IamBinding>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        const slice = _.bindings.asMutSlice();
        let i: usize = 0;
        while (i < slice.len) {
            slice[i].deinit(alloc);
            i += 1;
        }
        _.bindings.deinit();
    }

    pub fn addBinding(*_, alloc: std.mem.Allocator, binding: IamBinding): void! {
        if (_.bindings.buf.len == 0) {
            _.bindings.alloc = alloc;
        }
        if (binding.condition != null && _.version < 3) {
            _.version = 3;
        }
        try _.bindings.push(binding);
    }

    /// Check whether `member` holds `role` in this policy.
    pub fn hasRole(role: string, member: string): bool {
        const slice = _.bindings.asSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (std.mem.eql(u8, slice[i].role, role) && slice[i].hasMember(member)) {
                return true;
            }
            i += 1;
        }
        return false;
    }
}

/// `google.cloud.location.Location` (`src/locationService.js`).
pub struct CloudLocation {
    pub name: string = "";
    pub locationId: string = "";
    pub displayName: string = "";
    pub labelsCount: usize = 0;
}

/// In-memory `LocationsClient` (`src/locationService.js`).
pub struct LocationsClient {
    pub locations: ManagedVec<CloudLocation>? = null;

    pub static fn init(): LocationsClient {
        return LocationsClient{ locations: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.locations != null) {
            const v = &_.locations.?;
            v.deinit();
            _.locations = null;
        }
    }

    pub fn registerLocation(*_, alloc: std.mem.Allocator, loc: CloudLocation): void! {
        if (_.locations == null) {
            _.locations = ManagedVec<CloudLocation>.init(alloc);
        }
        const v = &_.locations.?;
        try v.push(loc);
    }

    pub fn getLocation(name: string): CloudLocation? {
        if (_.locations == null) return null;
        const v = &_.locations.?;
        const slice = v.asSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (std.mem.eql(u8, slice[i].name, name)) return slice[i];
            i += 1;
        }
        return null;
    }

    pub fn listLocationsForProject(alloc: std.mem.Allocator, projectPrefix: string): ManagedVec<CloudLocation>! {
        let out = ManagedVec<CloudLocation>.init(alloc);
        errdefer out.deinit();
        if (_.locations != null) {
            const v = &_.locations.?;
            const slice = v.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.startsWith(u8, slice[i].name, projectPrefix)) {
                    try out.push(slice[i]);
                }
                i += 1;
            }
        }
        return out;
    }
}

/// Runtime capability flags (`src/featureDetection.js`).
pub struct RuntimeCapabilities {
    pub isNativeCp: bool = true;
    pub supportsHttp2: bool = true;
    pub supportsMtls: bool = true;
    pub supportsStreaming: bool = true;
    pub supportsCompression: bool = true;
}

pub fn detectCapabilities(): RuntimeCapabilities {
    return RuntimeCapabilities{};
}

/// Convert `camelCase` field name to `snake_case` (`src/util.js` `camelToSnakeCase`).
pub fn camelToSnakeCase(alloc: std.mem.Allocator, input: string): []u8! {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        if (ch >= 'A' && ch <= 'Z') {
            if (i > 0) try out.appendByte('_');
            try out.appendByte(ch + 32);
        } else {
            try out.appendByte(ch);
        }
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Convert `snake_case` field name to `camelCase` (`src/util.js` `snakeToCamelCase`).
pub fn snakeToCamelCase(alloc: std.mem.Allocator, input: string): []u8! {
    let out = OwnedBytes.init(alloc);
    let upperNext = false;
    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        if (ch == '_') {
            upperNext = true;
        } else if (upperNext && ch >= 'a' && ch <= 'z') {
            try out.appendByte(ch - 32);
            upperNext = false;
        } else {
            try out.appendByte(ch);
            upperNext = false;
        }
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Normalize HTTP/gRPC header key to lowercase (`normalizeHeaderKey`).
pub fn normalizeHeaderKey(alloc: std.mem.Allocator, key: string): []u8! {
    let out = try unsafe { alloc.dupe(u8, key) };
    let i: usize = 0;
    while (i < out.len) {
        if (out[i] >= 'A' && out[i] <= 'Z') out[i] += 32;
        i += 1;
    }
    return out;
}
