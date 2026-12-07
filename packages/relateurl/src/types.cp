// Core data structures for relateurl

pub const RelateError = error {
    FromNotDefined,
    FromNotAbsolute,
    OutOfMemory,
};

pub struct PortEntry {
    pub scheme: []const u8,
    pub port: u16,
}

pub struct HostInfo {
    pub full: ([]const u8)? = null,
    pub stripped: ([]const u8)? = null,
}

pub struct PathSegment {
    pub array: []const []const u8 = &.{},
    pub has_array: bool = false,
    pub string: ([]const u8)? = null,
}

pub struct PathInfo {
    pub absolute: PathSegment = PathSegment {},
    pub relative: PathSegment = PathSegment {},
}

pub struct QueryEntry {
    pub key: []const u8,
    pub value: []const u8,
}

pub struct QueryStrings {
    pub full: []const u8 = "",
    pub stripped: []const u8 = "",
}

pub struct QueryInfo {
    pub entries: []const QueryEntry = &.{},
    pub string: QueryStrings = QueryStrings {},
}

pub struct HrefInfo {
    pub minimum_path_only: bool = false,
    pub minimum_resource_only: bool = false,
    pub minimum_query_only: bool = false,
    pub minimum_hash_only: bool = false,
    pub empty: bool = false,
    pub separator_only_query: bool = false,
}

pub struct RelationInfo {
    pub maximum_scheme: bool = false,
    pub maximum_auth: bool = false,
    pub maximum_host: bool = false,
    pub maximum_port: bool = false,
    pub maximum_path: bool = false,
    pub maximum_resource: bool = false,
    pub maximum_query: bool = false,
    pub maximum_hash: bool = false,

    pub minimum_scheme: bool = false,
    pub minimum_auth: bool = false,
    pub minimum_host: bool = false,
    pub minimum_port: bool = false,
    pub minimum_path: bool = false,
    pub minimum_resource: bool = false,
    pub minimum_query: bool = false,
    pub minimum_hash: bool = false,

    pub overrides_query: bool = false,
}

pub struct ExtraInfo {
    pub href_info: HrefInfo = HrefInfo {},
    pub port_is_default: bool = false,
    pub relation: RelationInfo = RelationInfo {},
    pub resource_is_index: bool = false,
    pub slashes: bool = false,
}

pub struct UrlObj {
    pub href: []const u8 = "",
    pub valid: bool = true,
    pub scheme: ([]const u8)? = null,
    pub auth: ([]const u8)? = null,
    pub host: HostInfo = HostInfo {},
    pub port: ([]const u8)? = null,
    pub path: PathInfo = PathInfo {},
    pub resource: ([]const u8)? = null,
    pub query: QueryInfo = QueryInfo {},
    pub hash: ([]const u8)? = null,
    pub extra: ExtraInfo = ExtraInfo {},
}
