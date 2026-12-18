// packages/postgres/src/schema_introspect.cp
// PostgreSQL catalog introspection (fetchTypes pg_type bootstrap, table/column metadata),
// LISTEN/NOTIFY channel router, and Cloudflare Workers socket adapter config (`src/cf.js`).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { NotificationMsg } from "./protocol.cp";

/// Bootstrap SQL matching `postgres@4.2.0` `fetchTypes` query against `pg_catalog.pg_type`.
pub const FETCH_ARRAY_TYPES_SQL: string =
    "select b.oid, b.typarray from pg_catalog.pg_type a " ++
    "left join pg_catalog.pg_type b on b.oid = a.typelem " ++
    "where a.typcategory = 'A' group by b.oid, b.typarray order by b.oid";

/// Catalog SQL to list user tables in a schema.
pub const LIST_TABLES_SQL: string =
    "select table_schema, table_name, table_type from information_schema.tables " ++
    "where table_schema not in ('pg_catalog', 'information_schema') order by table_schema, table_name";

/// Catalog SQL to inspect columns of a given table.
pub const LIST_COLUMNS_SQL: string =
    "select column_name, data_type, is_nullable, column_default, udt_name " ++
    "from information_schema.columns where table_schema = $1 and table_name = $2 order by ordinal_position";

/// Entry from `pg_type` mapping element OID <-> array OID.
pub struct PgTypeMapping {
    pub elemOid: u32 = 0;
    pub arrayOid: u32 = 0;
    pub typeName: string = "";
    pub isEnum: bool = false;
}

/// Dynamic OID cache populated from `pg_type` on connection startup (`fetchTypes`).
pub struct PgTypeCatalog {
    pub mappings: std.ArrayListUnmanaged(PgTypeMapping);

    pub static fn init(): PgTypeCatalog {
        return PgTypeCatalog{ mappings: .{} };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.mappings.deinit(alloc);
    }

    pub fn addMapping(*_, alloc: std.mem.Allocator, elemOid: u32, arrayOid: u32, typeName: string, isEnum: bool): void! {
        try _.mappings.append(alloc, PgTypeMapping{
            elemOid: elemOid,
            arrayOid: arrayOid,
            typeName: typeName,
            isEnum: isEnum,
        });
    }

    pub fn arrayOidFor(elemOid: u32): u32? {
        let i: usize = 0;
        while (i < _.mappings.items.len) {
            if (_.mappings.items[i].elemOid == elemOid) return _.mappings.items[i].arrayOid;
            i += 1;
        }
        return null;
    }

    pub fn elemOidFor(arrayOid: u32): u32? {
        let i: usize = 0;
        while (i < _.mappings.items.len) {
            if (_.mappings.items[i].arrayOid == arrayOid) return _.mappings.items[i].elemOid;
            i += 1;
        }
        return null;
    }

    pub fn findByName(name: string): PgTypeMapping? {
        let i: usize = 0;
        while (i < _.mappings.items.len) {
            if (eqIgnoreCase(_.mappings.items[i].typeName, name)) return _.mappings.items[i];
            i += 1;
        }
        return null;
    }
}

/// Table column schema descriptor.
pub struct TableColumnInfo {
    pub name: string = "";
    pub dataType: string = "";
    pub nullable: bool = true;
    pub hasDefault: bool = false;
    pub isPrimaryKey: bool = false;
}

/// Table schema descriptor with column lookup helpers.
pub struct TableSchema {
    pub schemaName: string;
    pub tableName: string;
    pub columns: std.ArrayListUnmanaged(TableColumnInfo);

    pub static fn init(schemaName: string, tableName: string): TableSchema {
        return TableSchema{
            schemaName: schemaName,
            tableName: tableName,
            columns: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.columns.deinit(alloc);
    }

    pub fn addColumn(*_, alloc: std.mem.Allocator, col: TableColumnInfo): void! {
        try _.columns.append(alloc, col);
    }

    pub fn findColumn(name: string): TableColumnInfo? {
        let i: usize = 0;
        while (i < _.columns.items.len) {
            if (std.mem.eql(u8, _.columns.items[i].name, name)) return _.columns.items[i];
            i += 1;
        }
        return null;
    }

    pub fn primaryKeyCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.columns.items.len) {
            if (_.columns.items[i].isPrimaryKey) count += 1;
            i += 1;
        }
        return count;
    }
}

/// Active LISTEN channel subscription (`sql.listen(channel, onNotify)`).
pub struct ListenChannel {
    pub id: u64 = 0;
    pub channel: string = "";
    pub active: bool = true;
    pub receivedCount: u64 = 0;
    pub lastPayload: string = "";
}

/// LISTEN / NOTIFY channel fan-out router (`src/index.js` `listen()`).
pub struct NotificationRouter {
    pub listeners: std.ArrayListUnmanaged(ListenChannel);
    pub nextId: u64;
    pub totalDelivered: u64;

    pub static fn init(): NotificationRouter {
        return NotificationRouter{
            listeners: .{},
            nextId: 1,
            totalDelivered: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.listeners.deinit(alloc);
    }

    pub fn listen(*_, alloc: std.mem.Allocator, channel: string): u64! {
        const id = _.nextId;
        _.nextId += 1;
        try _.listeners.append(alloc, ListenChannel{
            id: id,
            channel: channel,
            active: true,
        });
        return id;
    }

    pub fn unlisten(*_, id: u64): bool {
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (_.listeners.items[i].id == id) {
                _.listeners.items[i].active = false;
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Count active listeners on a channel (when 0, client can emit `UNLISTEN`).
    pub fn activeCountFor(channel: string): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (_.listeners.items[i].active && std.mem.eql(u8, _.listeners.items[i].channel, channel)) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    /// Deliver an incoming `NotificationMsg` to all active listeners on that channel.
    pub fn deliver(*_, msg: NotificationMsg): usize {
        let delivered: usize = 0;
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (_.listeners.items[i].active && std.mem.eql(u8, _.listeners.items[i].channel, msg.channel)) {
                _.listeners.items[i].receivedCount += 1;
                _.listeners.items[i].lastPayload = msg.payload;
                delivered += 1;
                _.totalDelivered += 1;
            }
            i += 1;
        }
        return delivered;
    }
}

/// Cloudflare Workers / WinterCG TCP socket transport options (`src/cf.js`).
pub enum CfSecureTransport {
    Off = 0,
    On = 1,
    StartTls = 2,
}

pub struct CfSocketOptions {
    pub hostname: string = "localhost";
    pub port: u16 = 5432;
    pub secureTransport: CfSecureTransport = CfSecureTransport.StartTls;
    pub allowHalfOpen: bool = false;
}

/// Map `SslMode` boolean/string preference to Cloudflare Workers `secureTransport` mode (`src/cf.js`).
pub fn resolveCfSocketOptions(host: string, port: u16, requireTls: bool, directTls: bool): CfSocketOptions {
    let mode = CfSecureTransport.Off;
    if (directTls) {
        mode = CfSecureTransport.On;
    } else if (requireTls) {
        mode = CfSecureTransport.StartTls;
    }
    return CfSocketOptions{
        hostname: host,
        port: port,
        secureTransport: mode,
        allowHalfOpen: false,
    };
}
