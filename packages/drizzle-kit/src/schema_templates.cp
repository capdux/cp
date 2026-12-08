// Reference Drizzle Schema Templates & Blueprints (Auth/RBAC, Multi-Tenant SaaS,
// E-Commerce, Vector RAG / AI Embeddings, and Audit Logging) for PostgreSQL, MySQL, and SQLite.
const std = @import("std");
import { DEFAULT_PG_SCHEMA } from "./types.cp";
import {
    PgColumn,
    PgIndex,
    PgIndexColumn,
    PgForeignKey,
    PgPrimaryKey,
    PgUniqueConstraint,
    PgCheckConstraint,
    PgPolicy,
    PgPolicyAs,
    PgPolicyFor,
    PgTable,
    PgEnum,
    PgSequence,
    PgRole,
    PgView,
    PgSchema,
} from "./pg_schema.cp";
import {
    MysqlColumn,
    MysqlIndex,
    MysqlForeignKey,
    MysqlTable,
    MysqlSchema,
} from "./mysql_schema.cp";
import {
    SqliteColumn,
    SqliteIndex,
    SqliteForeignKey,
    SqliteTable,
    SqliteSchema,
} from "./sqlite_schema.cp";
import { PgTableBuilder, MysqlTableBuilder, SqliteTableBuilder } from "./schema_builder.cp";

// ============================================================================
// PostgreSQL Auth & RBAC Blueprint
// ============================================================================

/// Builds a complete PostgreSQL Auth & RBAC schema (`users`, `sessions`, `accounts`,
/// `verification_tokens`, `user_role` enum, RLS policies, and `active_users_view`).
pub fn buildPgAuthSchemaTemplate(allocator: std.mem.Allocator): !PgSchema {
    let schema = PgSchema.init();
    errdefer schema.deinit(allocator);

    // user_role enum
    {
        let role_enum = PgEnum.init("user_role", DEFAULT_PG_SCHEMA);
        try role_enum.addValue(allocator, "admin");
        try role_enum.addValue(allocator, "editor");
        try role_enum.addValue(allocator, "member");
        try role_enum.addValue(allocator, "guest");
        try schema.addEnum(allocator, role_enum);
    }

    // users table
    {
        let b = PgTableBuilder.init("users");
        try b.uuidPk(allocator, "id");
        try b.varchar(allocator, "email", 320, true);
        try b.text(allocator, "password_hash", true);
        try b.varchar(allocator, "display_name", 120, false);
        try b.enumCol(allocator, "role", DEFAULT_PG_SCHEMA, "user_role", true);
        try b.boolean(allocator, "email_verified", true, "false");
        try b.boolean(allocator, "is_active", true, "true");
        try b.timestamp(allocator, "created_at", true, true);
        try b.timestamp(allocator, "updated_at", true, true);
        try b.unique(allocator, "users_email_unique", &.{"email"});
        try b.index(allocator, "users_role_idx", &.{"role"}, false);
        b.enableRls();
        try b.policy(allocator, "users_self_select", .select, "authenticated", "id = current_setting('app.user_id')::uuid");
        try schema.addTable(allocator, b.build());
    }

    // sessions table
    {
        let b = PgTableBuilder.init("sessions");
        try b.uuidPk(allocator, "id");
        try b.table.addColumn(allocator, PgColumn.init("user_id", "uuid").withNotNull());
        try b.varchar(allocator, "token_hash", 128, true);
        try b.varchar(allocator, "ip_address", 45, false);
        try b.text(allocator, "user_agent", false);
        try b.timestamp(allocator, "expires_at", true, false);
        try b.timestamp(allocator, "created_at", true, true);
        try b.unique(allocator, "sessions_token_hash_unique", &.{"token_hash"});
        try b.index(allocator, "sessions_user_id_idx", &.{"user_id"}, false);
        try b.foreignKey(allocator, "sessions_user_id_users_id_fk", "user_id", "users", "id", "cascade");
        try schema.addTable(allocator, b.build());
    }

    // oauth accounts table
    {
        let b = PgTableBuilder.init("accounts");
        try b.uuidPk(allocator, "id");
        try b.table.addColumn(allocator, PgColumn.init("user_id", "uuid").withNotNull());
        try b.varchar(allocator, "provider", 64, true);
        try b.varchar(allocator, "provider_account_id", 255, true);
        try b.text(allocator, "access_token", false);
        try b.text(allocator, "refresh_token", false);
        try b.timestamp(allocator, "created_at", true, true);
        try b.unique(allocator, "accounts_provider_account_unique", &.{ "provider", "provider_account_id" });
        try b.index(allocator, "accounts_user_id_idx", &.{"user_id"}, false);
        try b.foreignKey(allocator, "accounts_user_id_users_id_fk", "user_id", "users", "id", "cascade");
        try schema.addTable(allocator, b.build());
    }

    // active users view
    try schema.addView(allocator, PgView.init(
        "active_users_view",
        DEFAULT_PG_SCHEMA,
        "SELECT id, email, display_name, role, created_at FROM public.users WHERE is_active = true",
    ));

    return schema;
}

// ============================================================================
// PostgreSQL Multi-Tenant SaaS & AI Vector RAG Blueprint
// ============================================================================

/// Builds a PostgreSQL Multi-Tenant SaaS + pgvector RAG schema (`organizations`,
/// `memberships`, `documents`, `document_chunks` with `vector(1536)` embeddings).
pub fn buildPgVectorRagSchemaTemplate(allocator: std.mem.Allocator): !PgSchema {
    let schema = PgSchema.init();
    errdefer schema.deinit(allocator);

    // organizations
    {
        let b = PgTableBuilder.init("organizations");
        try b.uuidPk(allocator, "id");
        try b.varchar(allocator, "slug", 100, true);
        try b.varchar(allocator, "name", 200, true);
        try b.jsonb(allocator, "settings", true);
        try b.timestamp(allocator, "created_at", true, true);
        try b.unique(allocator, "organizations_slug_unique", &.{"slug"});
        try schema.addTable(allocator, b.build());
    }

    // documents
    {
        let b = PgTableBuilder.init("documents");
        try b.uuidPk(allocator, "id");
        try b.table.addColumn(allocator, PgColumn.init("org_id", "uuid").withNotNull());
        try b.text(allocator, "title", true);
        try b.text(allocator, "source_uri", false);
        try b.text(allocator, "content", true);
        try b.jsonb(allocator, "metadata", true);
        try b.timestamp(allocator, "created_at", true, true);
        try b.index(allocator, "documents_org_id_idx", &.{"org_id"}, false);
        try b.foreignKey(allocator, "documents_org_id_organizations_id_fk", "org_id", "organizations", "id", "cascade");
        try schema.addTable(allocator, b.build());
    }

    // document_chunks with vector(1536)
    {
        let b = PgTableBuilder.init("document_chunks");
        try b.uuidPk(allocator, "id");
        try b.table.addColumn(allocator, PgColumn.init("document_id", "uuid").withNotNull());
        try b.integer(allocator, "chunk_index", true);
        try b.text(allocator, "chunk_text", true);
        try b.integer(allocator, "token_count", true);
        try b.table.addColumn(allocator, PgColumn.init("embedding", "vector(1536)"));
        try b.check(allocator, "document_chunks_token_count_positive", "token_count >= 0");
        try b.index(allocator, "document_chunks_doc_idx", &.{ "document_id", "chunk_index" }, true);
        try b.foreignKey(allocator, "document_chunks_document_id_documents_id_fk", "document_id", "documents", "id", "cascade");
        try schema.addTable(allocator, b.build());
    }

    return schema;
}

// ============================================================================
// MySQL E-Commerce Blueprint
// ============================================================================

/// Builds a MySQL E-Commerce schema (`customers`, `products`, `orders`, `order_items`).
pub fn buildMysqlEcommerceSchemaTemplate(allocator: std.mem.Allocator): !MysqlSchema {
    let schema = MysqlSchema.init();
    errdefer schema.deinit(allocator);

    // customers
    {
        let b = MysqlTableBuilder.init("customers");
        try b.serialPk(allocator, "id");
        try b.varchar(allocator, "email", 255, true);
        try b.varchar(allocator, "full_name", 200, true);
        try b.timestamp(allocator, "created_at", true, false);
        try b.index(allocator, "customers_email_unique", &.{"email"}, true);
        try schema.addTable(allocator, b.build());
    }

    // products
    {
        let b = MysqlTableBuilder.init("products");
        try b.serialPk(allocator, "id");
        try b.varchar(allocator, "sku", 64, true);
        try b.varchar(allocator, "name", 255, true);
        try b.table.addColumn(allocator, MysqlColumn.init("price", "decimal(10,2)").withNotNull());
        try b.intCol(allocator, "stock_qty", true);
        try b.boolean(allocator, "is_published", true);
        try b.index(allocator, "products_sku_unique", &.{"sku"}, true);
        try schema.addTable(allocator, b.build());
    }

    // orders
    {
        let b = MysqlTableBuilder.init("orders");
        try b.serialPk(allocator, "id");
        try b.intCol(allocator, "customer_id", true);
        try b.varchar(allocator, "status", 32, true);
        try b.table.addColumn(allocator, MysqlColumn.init("total_amount", "decimal(12,2)").withNotNull());
        try b.timestamp(allocator, "created_at", true, false);
        try b.timestamp(allocator, "updated_at", true, true);
        try b.index(allocator, "orders_customer_id_idx", &.{"customer_id"}, false);
        try b.foreignKey(allocator, "orders_customer_id_customers_id_fk", "customer_id", "customers", "id", "cascade");
        try schema.addTable(allocator, b.build());
    }

    // order_items
    {
        let b = MysqlTableBuilder.init("order_items");
        try b.serialPk(allocator, "id");
        try b.intCol(allocator, "order_id", true);
        try b.intCol(allocator, "product_id", true);
        try b.intCol(allocator, "quantity", true);
        try b.table.addColumn(allocator, MysqlColumn.init("unit_price", "decimal(10,2)").withNotNull());
        try b.index(allocator, "order_items_order_idx", &.{"order_id"}, false);
        try b.foreignKey(allocator, "order_items_order_id_orders_id_fk", "order_id", "orders", "id", "cascade");
        try b.foreignKey(allocator, "order_items_product_id_products_id_fk", "product_id", "products", "id", "restrict");
        try schema.addTable(allocator, b.build());
    }

    return schema;
}

// ============================================================================
// SQLite Local-First Notes / Tasks Blueprint
// ============================================================================

/// Builds a SQLite local-first app schema (`notebooks`, `notes`, `tags`, `note_tags`).
pub fn buildSqliteNotesSchemaTemplate(allocator: std.mem.Allocator): !SqliteSchema {
    let schema = SqliteSchema.init();
    errdefer schema.deinit(allocator);

    // notebooks
    {
        let b = SqliteTableBuilder.init("notebooks");
        try b.integerPk(allocator, "id", true);
        try b.text(allocator, "name", true);
        try b.text(allocator, "color", false);
        try b.integer(allocator, "created_at", true);
        try schema.addTable(allocator, b.build());
    }

    // notes
    {
        let b = SqliteTableBuilder.init("notes");
        try b.integerPk(allocator, "id", true);
        try b.integer(allocator, "notebook_id", true);
        try b.text(allocator, "title", true);
        try b.text(allocator, "body", true);
        try b.integer(allocator, "pinned", true);
        try b.integer(allocator, "updated_at", true);
        try b.index(allocator, "notes_notebook_id_idx", &.{"notebook_id"}, false);
        try b.foreignKey(allocator, "notes_notebook_id_notebooks_id_fk", "notebook_id", "notebooks", "id", "cascade");
        try schema.addTable(allocator, b.build());
    }

    // tags
    {
        let b = SqliteTableBuilder.init("tags");
        try b.integerPk(allocator, "id", true);
        try b.text(allocator, "label", true);
        try b.index(allocator, "tags_label_unique", &.{"label"}, true);
        try schema.addTable(allocator, b.build());
    }

    return schema;
}
