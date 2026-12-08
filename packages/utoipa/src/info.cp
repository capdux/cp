// Implements OpenAPI Metadata (Info, Contact, License) types
// mirroring `crates.io/utoipa@6.0.0/src/openapi/info.rs`.

const std = @import("std");
import { Extensions, JsonWriter, optStrEql, optExtensionsEql } from "./extensions.cp";

// ============================================================================
// Contact & ContactBuilder
// ============================================================================

/// OpenAPI Contact information of the API.
pub struct Contact {
    /// Identifying name of the contact person or organization of the API.
    pub name: ([]const u8)? = null,
    /// URL pointing to contact information of the API.
    pub url: ([]const u8)? = null,
    /// Email of the contact person or organization of the API.
    pub email: ([]const u8)? = null,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    /// Construct a new empty `Contact`.
    pub static fn new(): Contact {
        return Contact {};
    }

    /// Release any owned extension memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.extensions != null) {
            _.extensions.?.deinit(alloc);
        }
        _.extensions = null;
    }

    /// Create a `ContactBuilder` pre-populated with this `Contact`.
    pub fn toBuilder(): ContactBuilder {
        return ContactBuilder { inner: _ };
    }

    /// Equality comparison against another `Contact`.
    pub fn eql(other: Contact): bool {
        return optStrEql(_.name, other.name) and
            optStrEql(_.url, other.url) and
            optStrEql(_.email, other.email) and
            optExtensionsEql(_.extensions, other.extensions);
    }

    /// Write this `Contact` object into a `JsonWriter`.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeOptStringField(&first, "name", _.name);
        try w.writeOptStringField(&first, "url", _.url);
        try w.writeOptStringField(&first, "email", _.email);
        if (ext := _.extensions) {
            try ext.writeFlattenedJson(w, &first);
        }
        try w.endObject(!first);
    }

    /// Serialize to compact JSON.
    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    /// Serialize to pretty-printed JSON.
    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}

/// Builder for constructing `Contact`.
pub struct ContactBuilder {
    pub inner: Contact = .{},

    /// Construct a new `ContactBuilder`.
    pub static fn new(): ContactBuilder {
        return ContactBuilder {};
    }

    /// Set name of the contact person or organization.
    pub fn name(val: ([]const u8)?): ContactBuilder {
        let next = ContactBuilder { inner: _.inner };
        next.inner.name = val;
        return next;
    }

    /// Set URL pointing to the contact information.
    pub fn url(val: ([]const u8)?): ContactBuilder {
        let next = ContactBuilder { inner: _.inner };
        next.inner.url = val;
        return next;
    }

    /// Set email of the contact person or organization.
    pub fn email(val: ([]const u8)?): ContactBuilder {
        let next = ContactBuilder { inner: _.inner };
        next.inner.email = val;
        return next;
    }

    /// Set OpenAPI extensions (`x-something`).
    pub fn extensions(ext: Extensions?): ContactBuilder {
        let next = ContactBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    /// Build and return the `Contact`.
    pub fn build(): Contact {
        return _.inner;
    }
}

// ============================================================================
// License & LicenseBuilder
// ============================================================================

/// OpenAPI License information of the API.
pub struct License {
    /// Name of the license used, e.g., `MIT` or `Apache-2.0`.
    pub name: []const u8 = "",
    /// Optional URL pointing to the license.
    pub url: ([]const u8)? = null,
    /// SPDX license expression for the API (mutually exclusive with `url`).
    pub identifier: ([]const u8)? = null,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    /// Construct a new `License` with the given license name.
    pub static fn new(name: []const u8): License {
        return License {
            name: name,
        };
    }

    /// Construct an empty default `License`.
    pub static fn defaultValue(): License {
        return License {};
    }

    /// Release any owned extension memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.extensions != null) {
            _.extensions.?.deinit(alloc);
        }
        _.extensions = null;
    }

    /// Create a `LicenseBuilder` pre-populated with this `License`.
    pub fn toBuilder(): LicenseBuilder {
        return LicenseBuilder { inner: _ };
    }

    /// Equality comparison against another `License`.
    pub fn eql(other: License): bool {
        return std.mem.eql(u8, _.name, other.name) and
            optStrEql(_.url, other.url) and
            optStrEql(_.identifier, other.identifier) and
            optExtensionsEql(_.extensions, other.extensions);
    }

    /// Write this `License` object into a `JsonWriter`.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "name");
        try w.writeString(_.name);
        try w.writeOptStringField(&first, "url", _.url);
        try w.writeOptStringField(&first, "identifier", _.identifier);
        if (ext := _.extensions) {
            try ext.writeFlattenedJson(w, &first);
        }
        try w.endObject(!first);
    }

    /// Serialize to compact JSON.
    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    /// Serialize to pretty-printed JSON.
    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}

/// Builder for constructing `License`.
pub struct LicenseBuilder {
    pub inner: License = .{},

    /// Construct a new `LicenseBuilder`.
    pub static fn new(): LicenseBuilder {
        return LicenseBuilder {};
    }

    /// Set name of the license.
    pub fn name(val: []const u8): LicenseBuilder {
        let next = LicenseBuilder { inner: _.inner };
        next.inner.name = val;
        return next;
    }

    /// Set URL pointing to the license.
    pub fn url(val: ([]const u8)?): LicenseBuilder {
        let next = LicenseBuilder { inner: _.inner };
        next.inner.url = val;
        return next;
    }

    /// Set SPDX license identifier (mutually exclusive with `url`).
    pub fn identifier(val: ([]const u8)?): LicenseBuilder {
        let next = LicenseBuilder { inner: _.inner };
        next.inner.identifier = val;
        return next;
    }

    /// Set OpenAPI extensions (`x-something`).
    pub fn extensions(ext: Extensions?): LicenseBuilder {
        let next = LicenseBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    /// Build and return the `License`.
    pub fn build(): License {
        return _.inner;
    }
}

// ============================================================================
// Info & InfoBuilder
// ============================================================================

/// OpenAPI Info object representing metadata of the API.
pub struct Info {
    /// Title of the API.
    pub title: []const u8 = "",
    /// Optional description of the API (supports markdown syntax).
    pub description: ([]const u8)? = null,
    /// Optional URL for terms of service.
    pub terms_of_service: ([]const u8)? = null,
    /// Contact information of the exposed API.
    pub contact: Contact? = null,
    /// License information of the API.
    pub license: License? = null,
    /// Document version, typically the API version.
    pub version: []const u8 = "",
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    /// Construct a new `Info` object with title and version.
    pub static fn new(title: []const u8, version: []const u8): Info {
        return Info {
            title: title,
            version: version,
        };
    }

    /// Construct an empty default `Info`.
    pub static fn defaultValue(): Info {
        return Info {};
    }

    /// Release any owned extension memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.contact != null) {
            _.contact.?.deinit(alloc);
        }
        if (_.license != null) {
            _.license.?.deinit(alloc);
        }
        if (_.extensions != null) {
            _.extensions.?.deinit(alloc);
        }
        _.contact = null;
        _.license = null;
        _.extensions = null;
    }

    /// Create an `InfoBuilder` pre-populated with this `Info`.
    pub fn toBuilder(): InfoBuilder {
        return InfoBuilder { inner: _ };
    }

    /// Equality comparison against another `Info`.
    pub fn eql(other: Info): bool {
        if (!std.mem.eql(u8, _.title, other.title)) return false;
        if (!optStrEql(_.description, other.description)) return false;
        if (!optStrEql(_.terms_of_service, other.terms_of_service)) return false;
        if (_.contact == null and other.contact != null) return false;
        if (_.contact != null and other.contact == null) return false;
        if (_.contact != null and !_.contact.?.eql(other.contact.?)) return false;
        if (_.license == null and other.license != null) return false;
        if (_.license != null and other.license == null) return false;
        if (_.license != null and !_.license.?.eql(other.license.?)) return false;
        if (!std.mem.eql(u8, _.version, other.version)) return false;
        return optExtensionsEql(_.extensions, other.extensions);
    }

    /// Write this `Info` object into a `JsonWriter`.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "title");
        try w.writeString(_.title);
        try w.writeOptStringField(&first, "description", _.description);
        try w.writeOptStringField(&first, "termsOfService", _.terms_of_service);
        if (c := _.contact) {
            try w.writeFieldKey(&first, "contact");
            try c.writeJson(w);
        }
        if (lic := _.license) {
            try w.writeFieldKey(&first, "license");
            try lic.writeJson(w);
        }
        try w.writeFieldKey(&first, "version");
        try w.writeString(_.version);
        if (ext := _.extensions) {
            try ext.writeFlattenedJson(w, &first);
        }
        try w.endObject(!first);
    }

    /// Serialize to compact JSON.
    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    /// Serialize to pretty-printed JSON.
    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}

/// Builder for constructing `Info`.
pub struct InfoBuilder {
    pub inner: Info = .{},

    /// Construct a new `InfoBuilder`.
    pub static fn new(): InfoBuilder {
        return InfoBuilder {};
    }

    /// Set title of the API.
    pub fn title(val: []const u8): InfoBuilder {
        let next = InfoBuilder { inner: _.inner };
        next.inner.title = val;
        return next;
    }

    /// Set version of the API document.
    pub fn version(val: []const u8): InfoBuilder {
        let next = InfoBuilder { inner: _.inner };
        next.inner.version = val;
        return next;
    }

    /// Set description of the API.
    pub fn description(val: ([]const u8)?): InfoBuilder {
        let next = InfoBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    /// Set URL for terms of service.
    pub fn termsOfService(val: ([]const u8)?): InfoBuilder {
        let next = InfoBuilder { inner: _.inner };
        next.inner.terms_of_service = val;
        return next;
    }

    /// Set contact information of the API.
    pub fn contact(val: Contact?): InfoBuilder {
        let next = InfoBuilder { inner: _.inner };
        next.inner.contact = val;
        return next;
    }

    /// Set license information of the API.
    pub fn license(val: License?): InfoBuilder {
        let next = InfoBuilder { inner: _.inner };
        next.inner.license = val;
        return next;
    }

    /// Set OpenAPI extensions (`x-something`).
    pub fn extensions(ext: Extensions?): InfoBuilder {
        let next = InfoBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    /// Build and return the `Info`.
    pub fn build(): Info {
        return _.inner;
    }
}
