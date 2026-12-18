// packages/google-gax/src/services_iam_loc.cp
// Pure-CP port of `google-gax@6.18.0` `iamService.js`, `locationService.js`,
// `featureDetection.js`, and `util.js`.

const std = @import("std");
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
    pub members: std.ArrayListUnmanaged(string) = .empty,
    pub condition: CelExpr? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.members.deinit(alloc);
    }

    pub fn addMember(*_, alloc: std.mem.Allocator, member: string): void! {
        try _.members.append(alloc, member);
    }

    pub fn hasMember(member: string): bool {
        let i: usize = 0;
        while (i < _.members.items.len) {
            if (std.mem.eql(u8, _.members.items[i], member)) return true;
            i += 1;
        }
        return false;
    }
}

/// `google.iam.v1.Policy` (`src/iamService.js`).
pub struct IamPolicy {
    pub version: i32;
    pub etag: string;
    pub bindings: std.ArrayListUnmanaged(IamBinding);

    pub static fn init(version: i32, etag: string): IamPolicy {
        return IamPolicy{
            version: if (version > 0) version else 1,
            etag: etag,
            bindings: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            _.bindings.items[i].deinit(alloc);
            i += 1;
        }
        _.bindings.deinit(alloc);
    }

    pub fn addBinding(*_, alloc: std.mem.Allocator, binding: IamBinding): void! {
        if (binding.condition != null && _.version < 3) {
            _.version = 3;
        }
        try _.bindings.append(alloc, binding);
    }

    /// Check whether `member` holds `role` in this policy.
    pub fn hasRole(role: string, member: string): bool {
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            if (std.mem.eql(u8, _.bindings.items[i].role, role) && _.bindings.items[i].hasMember(member)) {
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
    pub locations: std.ArrayListUnmanaged(CloudLocation);

    pub static fn init(): LocationsClient {
        return LocationsClient{ locations: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.locations.deinit(alloc);
    }

    pub fn registerLocation(*_, alloc: std.mem.Allocator, loc: CloudLocation): void! {
        try _.locations.append(alloc, loc);
    }

    pub fn getLocation(name: string): CloudLocation? {
        let i: usize = 0;
        while (i < _.locations.items.len) {
            if (std.mem.eql(u8, _.locations.items[i].name, name)) return _.locations.items[i];
            i += 1;
        }
        return null;
    }

    pub fn listLocationsForProject(alloc: std.mem.Allocator, projectPrefix: string): std.ArrayListUnmanaged(CloudLocation)! {
        let out: std.ArrayListUnmanaged(CloudLocation) = .empty;
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.locations.items.len) {
            if (std.mem.startsWith(u8, _.locations.items[i].name, projectPrefix)) {
                try out.append(alloc, _.locations.items[i]);
            }
            i += 1;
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
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        if (ch >= 'A' && ch <= 'Z') {
            if (i > 0) try out.append(alloc, '_');
            try out.append(alloc, ch + 32);
        } else {
            try out.append(alloc, ch);
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Convert `snake_case` field name to `camelCase` (`src/util.js` `snakeToCamelCase`).
pub fn snakeToCamelCase(alloc: std.mem.Allocator, input: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let upperNext = false;
    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        if (ch == '_') {
            upperNext = true;
        } else if (upperNext && ch >= 'a' && ch <= 'z') {
            try out.append(alloc, ch - 32);
            upperNext = false;
        } else {
            try out.append(alloc, ch);
            upperNext = false;
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Normalize HTTP/gRPC header key to lowercase (`normalizeHeaderKey`).
pub fn normalizeHeaderKey(alloc: std.mem.Allocator, key: string): []u8! {
    let out = try alloc.dupe(u8, key);
    let i: usize = 0;
    while (i < out.len) {
        if (out[i] >= 'A' && out[i] <= 'Z') out[i] += 32;
        i += 1;
    }
    return out;
}
