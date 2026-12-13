// packages/utoipa-gen/src/openapi_merge.cp — NestOpenApi document merger, prefixing, and schema deduplication
// Ported from crates.io/utoipa-gen@6.0.1 (src/openapi.rs::NestOpenApi & Modify pipeline)

import { Vec } from "cap:collections";
import { TextBuf, strEq, strStartsWith, strEndsWith } from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";
import { OpenApiDocument, ServerSpec, TagSpec, SecuritySchemeSpec } from "./openapi_info_server.cp";

/// Configuration for nesting a child `OpenApiDocument` under a parent path prefix
/// (`#[openapi(nest((path = "/api/v1", api = SubApi)))]`).
pub struct NestConfig {
    pub path_prefix: string;
    pub tag_override: string;
    pub override_existing_schemas: bool;

    pub static fn new(path_prefix: string): NestConfig {
        return NestConfig {
            path_prefix: path_prefix,
            tag_override: "",
            override_existing_schemas: false,
        };
    }
}

/// Joins a nest prefix (e.g. `"/api/v1"`) with a child path template (e.g. `"/users/{id}"`)
/// avoiding duplicate slashes into `out`.
pub fn joinOpenApiPaths(prefix: string, child_path: string, out: *TextBuf) {
    out.clear();
    let p = prefix;
    if (p.len > 1 && strEndsWith(p, "/")) {
        p = p[0..p.len - 1];
    }
    if (p.len > 0 && !strStartsWith(p, "/")) {
        out.pushByte(47);
    }
    out.pushStr(p);
    if (child_path.len > 0) {
        if (!strStartsWith(child_path, "/")) {
            out.pushByte(47);
        }
        out.pushStr(child_path);
    }
    if (out.len() == 0) {
        out.pushByte(47);
    }
}

/// Result statistics of merging a nested OpenAPI document into a parent document.
pub struct MergeStats {
    pub paths_merged: usize;
    pub tags_merged: usize;
    pub servers_merged: usize;
    pub security_schemes_merged: usize;
    pub conflicts: usize;

    pub static fn zero(): MergeStats {
        return MergeStats {
            paths_merged: 0,
            tags_merged: 0,
            servers_merged: 0,
            security_schemes_merged: 0,
            conflicts: 0,
        };
    }
}

/// Checks if `tag_name` is already present in `doc.tags`.
pub fn docHasTag(doc: OpenApiDocument, tag_name: string): bool {
    let i: usize = 0;
    while (i < doc.tags.len) {
        if (strEq(doc.tags.data[i].name, tag_name)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Checks if `server_url` is already present in `doc.servers`.
pub fn docHasServer(doc: OpenApiDocument, server_url: string): bool {
    let i: usize = 0;
    while (i < doc.servers.len) {
        if (strEq(doc.servers.data[i].url, server_url)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Checks if `scheme_key` is already present in `doc.security_schemes`.
pub fn docHasSecurityScheme(doc: OpenApiDocument, scheme_key: string): bool {
    let i: usize = 0;
    while (i < doc.security_schemes.len) {
        if (strEq(doc.security_schemes.data[i].key, scheme_key)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Merges metadata (tags, servers, security schemes) from `child` into `parent` without duplicates.
pub fn mergeDocumentMetadata(parent: *OpenApiDocument, child: OpenApiDocument, diags: *DiagnosticBag): MergeStats {
    * = diags;
    let stats = MergeStats.zero();

    let i: usize = 0;
    while (i < child.tags.len) {
        let t = child.tags.data[i];
        if (!docHasTag(*parent, t.name)) {
            parent.addTag(t);
            stats.tags_merged += 1;
        }
        i += 1;
    }

    i = 0;
    while (i < child.servers.len) {
        let s = child.servers.data[i];
        if (!docHasServer(*parent, s.url)) {
            parent.addServer(ServerSpec.new(s.url, s.description));
            stats.servers_merged += 1;
        }
        i += 1;
    }

    i = 0;
    while (i < child.security_schemes.len) {
        let ss = child.security_schemes.data[i];
        if (!docHasSecurityScheme(*parent, ss.key)) {
            parent.addSecurityScheme(ss);
            stats.security_schemes_merged += 1;
        } else {
            stats.conflicts += 1;
        }
        i += 1;
    }

    return stats;
}

/// Rewrites a generic schema name (e.g. `Page<User>` -> `Page_User`) following utoipa's
/// generic schema name mangling convention.
pub fn mangleGenericSchemaName(base_name: string, type_args: []const string, out: *TextBuf) {
    out.clear();
    out.pushStr(base_name);
    let i: usize = 0;
    while (i < type_args.len) {
        out.pushByte(95); // '_'
        out.pushStr(type_args[i]);
        i += 1;
    }
}
