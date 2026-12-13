// HTTP/SQL/Vector admin request builders for Analytics & Search modules (ClickHouse, ElasticSearch, Meilisearch, Weaviate, Solr, VictoriaMetrics).

const std = @import("std");

/// ClickHouse & Databend HTTP query URL and payload helpers.
pub struct OlapAdmin {
    pub static fn clickhouseHttpUrl(alloc: std.mem.Allocator, host: []const u8, port: u16, db: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/?database={s}", .{ host, port, db });
    }

    pub static fn databendDsn(alloc: std.mem.Allocator, host: []const u8, port: u16, user: []const u8, pass: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "databend://{s}:{s}@{s}:{d}/default?sslmode=disable", .{ user, pass, host, port });
    }

    pub static fn flightSqlUri(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "grpc://{s}:{d}", .{ host, port });
    }
}

/// ElasticSearch & Meilisearch index/search JSON payload helpers.
pub struct SearchAdmin {
    pub static fn elasticIndexCreateJson(alloc: std.mem.Allocator, shards: u32, replicas: u32): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"settings\":{{\"number_of_shards\":{d},\"number_of_replicas\":{d}}}}}",
            .{ shards, replicas },
        );
    }

    pub static fn elasticClusterHealthUrl(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/_cluster/health", .{ host, port });
    }

    pub static fn meiliCreateIndexJson(alloc: std.mem.Allocator, uid: []const u8, primary_key: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{{\"uid\":\"{s}\",\"primaryKey\":\"{s}\"}}", .{ uid, primary_key });
    }

    pub static fn meiliSearchJson(alloc: std.mem.Allocator, query: []const u8, limit: u32): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{{\"q\":\"{s}\",\"limit\":{d}}}", .{ query, limit });
    }

    pub static fn solrSelectUrl(alloc: std.mem.Allocator, host: []const u8, port: u16, core: []const u8, query: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/solr/{s}/select?q={s}&wt=json", .{ host, port, core, query });
    }
}

/// Weaviate vector DB schema & VictoriaMetrics time-series ingestion helpers.
pub struct VectorMetricsAdmin {
    pub static fn weaviateClassJson(alloc: std.mem.Allocator, class_name: []const u8, vectorizer: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"class\":\"{s}\",\"vectorizer\":\"{s}\"}}",
            .{ class_name, if (vectorizer.len > 0) vectorizer else "none" },
        );
    }

    pub static fn weaviateReadyUrl(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/v1/.well-known/ready", .{ host, port });
    }

    pub static fn victoriaImportPrometheusUrl(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/api/v1/import/prometheus", .{ host, port });
    }

    pub static fn victoriaQueryUrl(alloc: std.mem.Allocator, host: []const u8, port: u16, promql: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/api/v1/query?query={s}", .{ host, port, promql });
    }

    pub static fn formatPrometheusLine(alloc: std.mem.Allocator, metric: []const u8, value: f64, timestamp_ms: i64): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{s} {d:.4} {d}\n", .{ metric, value, timestamp_ms });
    }
}
