// packages/google-gax/src/locations_manager.cp
// Extended `google.cloud.location.Locations` service manager (`src/locationService.js`):
// pagination, label filtering, region/zone/multi-region classification, and resource name helpers.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { trim, eqIgnoreCase } from "cap:ascii";
import { CloudLocation } from "./services_iam_loc.cp";

/// Geographic tier of a Google Cloud location identifier.
pub enum LocationTier {
    MultiRegion = 0, // e.g. "us", "eu", "asia"
    Region = 1,      // e.g. "us-central1", "europe-west4"
    Zone = 2,        // e.g. "us-central1-a"
    Global = 3,      // "global"
}

/// Classify a Google Cloud `locationId` into `Global` / `MultiRegion` / `Region` / `Zone`.
pub fn classifyLocationTier(locationId: string): LocationTier {
    if (eqIgnoreCase(locationId, "global")) return LocationTier.Global;
    let dashCount: usize = 0;
    let i: usize = 0;
    while (i < locationId.len) {
        if (locationId[i] == '-') dashCount += 1;
        i += 1;
    }
    if (dashCount == 0) return LocationTier.MultiRegion;
    if (dashCount == 1) return LocationTier.Region;
    return LocationTier.Zone;
}

/// Extract parent region from a zone (`"us-central1-a"` -> `"us-central1"`).
pub fn zoneToRegion(zoneId: string): string {
    if (classifyLocationTier(zoneId) != LocationTier.Zone) return zoneId;
    if (lastDash := std.mem.lastIndexOfScalar(u8, zoneId, '-')) {
        return zoneId[0..lastDash];
    }
    return zoneId;
}

/// Label attached to a `CloudLocation`.
pub struct LocationLabel {
    pub key: string = "";
    pub value: string = "";
}

/// Enriched `google.cloud.location.Location` record with labels & metadata.
pub struct EnrichedLocation {
    pub base: CloudLocation = CloudLocation{},
    pub labels: ManagedVec<LocationLabel>? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.labels != null) {
            const v = &_.labels.?;
            v.deinit();
            _.labels = null;
        }
    }

    pub fn addLabel(*_, alloc: std.mem.Allocator, k: string, v: string): void! {
        if (_.labels == null) {
            _.labels = ManagedVec<LocationLabel>.init(alloc);
        }
        const lv = &_.labels.?;
        try lv.push(LocationLabel{ key: k, value: v });
        _.base.labelsCount = lv.length();
    }

    pub fn getLabel(k: string): string? {
        if (_.labels != null) {
            const slice = _.labels.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].key, k)) return slice[i].value;
                i += 1;
            }
        }
        return null;
    }
}

/// Paginated response from `LocationsManager.listLocations`.
pub struct ListLocationsPage {
    pub locations: ManagedVec<CloudLocation>? = null;
    pub nextPageToken: []u8 = "";

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.locations != null) {
            const v = &_.locations.?;
            v.deinit();
            _.locations = null;
        }
        if (_.nextPageToken.len > 0) unsafe { alloc.free(_.nextPageToken); }
    }
}

/// Full `google.cloud.location.Locations` directory with pagination and filter evaluation.
pub struct LocationsManager {
    pub entries: ManagedVec<EnrichedLocation>? = null;

    pub static fn init(): LocationsManager {
        return LocationsManager{ entries: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.entries != null) {
            const v = &_.entries.?;
            const slice = v.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) {
                slice[i].deinit(alloc);
                i += 1;
            }
            v.deinit();
            _.entries = null;
        }
    }

    pub fn addLocation(*_, alloc: std.mem.Allocator, loc: EnrichedLocation): void! {
        if (_.entries == null) {
            _.entries = ManagedVec<EnrichedLocation>.init(alloc);
        }
        const v = &_.entries.?;
        try v.push(loc);
    }

    pub fn getLocation(name: string): CloudLocation? {
        if (_.entries != null) {
            const slice = _.entries.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].base.name, name)) return slice[i].base;
                i += 1;
            }
        }
        return null;
    }

    /// List locations for `projectName` (`"projects/my-proj"`) with optional `filter`, `pageSize`, and numeric `pageToken`.
    pub fn listLocations(
        alloc: std.mem.Allocator,
        projectName: string,
        filter: string,
        pageSize: usize,
        pageToken: string,
    ): ListLocationsPage! {
        let page = ListLocationsPage{
            locations: ManagedVec<CloudLocation>.init(alloc),
        };
        errdefer page.deinit(alloc);

        const startOffset: usize = if (pageToken.len > 0)
            std.fmt.parseInt(usize, trim(pageToken), 10) catch 0
        else
            0;

        let matched: usize = 0;
        if (_.entries != null) {
            const slice = _.entries.?.asSlice();
            const lv = &page.locations.?;
            let i: usize = 0;
            while (i < slice.len) {
                const e = slice[i];
                const projOk = projectName.len == 0 || std.mem.startsWith(u8, e.base.name, projectName);
                const filtOk = matchesLocationFilter(e, filter);
                if (projOk && filtOk) {
                    if (matched >= startOffset) {
                        if (pageSize > 0 && lv.length() >= pageSize) {
                            page.nextPageToken = try std.fmt.allocPrint(alloc, "{d}", .{ matched });
                            return page;
                        }
                        try lv.push(e.base);
                    }
                    matched += 1;
                }
                i += 1;
            }
        }
        return page;
    }
}

fn matchesLocationFilter(loc: EnrichedLocation, filter: string): bool {
    const f = trim(filter);
    if (f.len == 0) return true;
    if (std.mem.startsWith(u8, f, "locationId=")) {
        return std.mem.eql(u8, loc.base.locationId, trim(f["locationId=".len..]));
    }
    if (std.mem.startsWith(u8, f, "labels.")) {
        const rest = f["labels.".len..];
        const eq = std.mem.indexOfScalar(u8, rest, '=') orelse return false;
        const k = trim(rest[0..eq]);
        const v = trim(rest[eq + 1 ..]);
        if (actual := loc.getLabel(k)) {
            return std.mem.eql(u8, actual, v);
        }
        return false;
    }
    return std.mem.indexOf(u8, loc.base.name, f) != null || std.mem.indexOf(u8, loc.base.locationId, f) != null;
}

/// Format canonical location resource name (`projects/{project}/locations/{locationId}`).
pub fn formatLocationName(alloc: std.mem.Allocator, project: string, locationId: string): []u8! {
    return std.fmt.allocPrint(alloc, "projects/{s}/locations/{s}", .{ project, locationId });
}
