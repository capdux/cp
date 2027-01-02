// packages/google-gax/src/resource_patterns.cp
// AIP-122 / AIP-123 Google Cloud Resource Name parsing, validation, multi-pattern matching,
// and GCS (`gs://`) / BigQuery / Spanner / PubSub / KMS resource name helpers.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { trim } from "cap:ascii";
import { PathTemplate, TemplateSegment, PathBinding, lookupBinding } from "./path_template.cp";

/// Validate a Google Cloud project ID per AIP-122 / GCP rules:
/// 6..30 chars, lowercase letters, digits, hyphens; starts with letter, does not end with hyphen.
pub fn isValidProjectId(id: string): bool {
    if (id.len < 6 || id.len > 30) return false;
    if (!(id[0] >= 'a' && id[0] <= 'z')) return false;
    if (id[id.len - 1] == '-') return false;
    let i: usize = 0;
    while (i < id.len) {
        const ch = id[i];
        const ok = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-';
        if (!ok) return false;
        i += 1;
    }
    return true;
}

/// Validate a Google Cloud Storage bucket name (3..63 chars, lowercase/digits/hyphens/dots/underscores).
pub fn isValidGcsBucketName(name: string): bool {
    if (name.len < 3 || name.len > 63) return false;
    const first = name[0];
    const last = name[name.len - 1];
    const firstOk = (first >= 'a' && first <= 'z') || (first >= '0' && first <= '9');
    const lastOk = (last >= 'a' && last <= 'z') || (last >= '0' && last <= '9');
    if (!firstOk || !lastOk) return false;
    let i: usize = 0;
    while (i < name.len) {
        const ch = name[i];
        const ok = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.';
        if (!ok) return false;
        i += 1;
    }
    return true;
}

/// Parsed `gs://<bucket>/<object>` Cloud Storage URI.
pub struct GcsUri {
    pub bucket: string = "";
    pub objectName: string = "";
    pub valid: bool = false;

    pub fn format(alloc: std.mem.Allocator): []u8! {
        if (_.objectName.len == 0) {
            return std.fmt.allocPrint(alloc, "gs://{s}", .{ _.bucket });
        }
        return std.fmt.allocPrint(alloc, "gs://{s}/{s}", .{ _.bucket, _.objectName });
    }
}

/// Parse a `gs://bucket/path/to/object` URI.
pub fn parseGcsUri(raw: string): GcsUri {
    const s = trim(raw);
    if (!std.mem.startsWith(u8, s, "gs://")) return GcsUri{};
    const rest = s["gs://".len..];
    if (rest.len == 0) return GcsUri{};
    if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
        const b = rest[0..slash];
        if (!isValidGcsBucketName(b)) return GcsUri{};
        return GcsUri{
            bucket: b,
            objectName: rest[slash + 1 ..],
            valid: true,
        };
    }
    if (!isValidGcsBucketName(rest)) return GcsUri{};
    return GcsUri{ bucket: rest, objectName: "", valid: true };
}

/// Parsed BigQuery table reference (`project:dataset.table` or `project.dataset.table`).
pub struct BigQueryTableRef {
    pub projectId: string = "";
    pub datasetId: string = "";
    pub tableId: string = "";
    pub valid: bool = false;

    pub fn formatStandardSql(alloc: std.mem.Allocator): []u8! {
        return std.fmt.allocPrint(alloc, "`{s}.{s}.{s}`", .{ _.projectId, _.datasetId, _.tableId });
    }
}

pub fn parseBigQueryTableRef(raw: string): BigQueryTableRef {
    const s = trim(raw);
    if (colon := std.mem.indexOfScalar(u8, s, ':')) {
        const proj = s[0..colon];
        const rest = s[colon + 1 ..];
        const dot = std.mem.indexOfScalar(u8, rest, '.') orelse return BigQueryTableRef{};
        const ds = rest[0..dot];
        const tbl = rest[dot + 1 ..];
        if (proj.len == 0 || ds.len == 0 || tbl.len == 0) return BigQueryTableRef{};
        return BigQueryTableRef{ projectId: proj, datasetId: ds, tableId: tbl, valid: true };
    }
    const dot1 = std.mem.indexOfScalar(u8, s, '.') orelse return BigQueryTableRef{};
    const rest1 = s[dot1 + 1 ..];
    const dot2 = std.mem.indexOfScalar(u8, rest1, '.') orelse return BigQueryTableRef{};
    const proj = s[0..dot1];
    const ds = rest1[0..dot2];
    const tbl = rest1[dot2 + 1 ..];
    if (proj.len == 0 || ds.len == 0 || tbl.len == 0) return BigQueryTableRef{};
    return BigQueryTableRef{ projectId: proj, datasetId: ds, tableId: tbl, valid: true };
}

/// Multi-pattern resource name matcher (`google.api.resource.pattern` with multiple patterns).
pub struct NamedResourcePattern {
    pub patternId: string = "";
    pub template: PathTemplate = PathTemplate{ raw: "", segments: ManagedVec<TemplateSegment>.init(std.heap.page_allocator), bindingCount: 0 },

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.template.deinit(alloc);
    }
}

/// Result of matching a resource name against a `MultiPatternResourceMatcher`.
pub struct PatternMatchResult {
    pub patternId: string = "";
    pub bindings: ManagedVec<PathBinding>? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.bindings != null) {
            const v = &_.bindings.?;
            v.deinit();
            _.bindings = null;
        }
    }

    pub fn get(name: string): string? {
        if (_.bindings == null) return null;
        const v = &_.bindings.?;
        return lookupBinding(v.asSlice(), name);
    }
}

pub struct MultiPatternResourceMatcher {
    pub resourceType: string;
    pub patterns: ManagedVec<NamedResourcePattern>? = null;

    pub static fn init(resourceType: string): MultiPatternResourceMatcher {
        return MultiPatternResourceMatcher{
            resourceType: resourceType,
            patterns: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.patterns != null) {
            const v = &_.patterns.?;
            const slice = v.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) {
                slice[i].deinit(alloc);
                i += 1;
            }
            v.deinit();
            _.patterns = null;
        }
    }

    pub fn addPattern(*_, alloc: std.mem.Allocator, patternId: string, templateStr: string): void! {
        const pt = try PathTemplate.parse(alloc, templateStr);
        if (_.patterns == null) {
            _.patterns = ManagedVec<NamedResourcePattern>.init(alloc);
        }
        const v = &_.patterns.?;
        try v.push(NamedResourcePattern{
            patternId: patternId,
            template: pt,
        });
    }

    pub fn matchAny(alloc: std.mem.Allocator, resourceName: string): PatternMatchResult?! {
        if (_.patterns == null) return null;
        const v = &_.patterns.?;
        const slice = v.asSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (b := try slice[i].template.match(alloc, resourceName)) {
                return PatternMatchResult{
                    patternId: slice[i].patternId,
                    bindings: b,
                };
            }
            i += 1;
        }
        return null;
    }
}

/// Build a canonical Pub/Sub topic resource name (`projects/{project}/topics/{topic}`).
pub fn formatPubSubTopic(alloc: std.mem.Allocator, project: string, topic: string): []u8! {
    return std.fmt.allocPrint(alloc, "projects/{s}/topics/{s}", .{ project, topic });
}

/// Build a canonical Cloud KMS CryptoKey resource name.
pub fn formatKmsCryptoKey(
    alloc: std.mem.Allocator,
    project: string,
    location: string,
    keyRing: string,
    cryptoKey: string,
): []u8! {
    return std.fmt.allocPrint(
        alloc,
        "projects/{s}/locations/{s}/keyRings/{s}/cryptoKeys/{s}",
        .{ project, location, keyRing, cryptoKey },
    );
}

/// Build a canonical Cloud Spanner Database resource name.
pub fn formatSpannerDatabase(alloc: std.mem.Allocator, project: string, instance: string, database: string): []u8! {
    return std.fmt.allocPrint(alloc, "projects/{s}/instances/{s}/databases/{s}", .{ project, instance, database });
}
