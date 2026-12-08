// Comprehensive test suite for packages/kysely (kysely@0.29.9 pure-CP port).
import {
    SqlValue,
    SqlField,
    SqlRow,
    QueryResult,
    OrderByDirection,
    OnModifyForeignAction,
    EmptyInListStrategy,
    Dialect,
    Kysely,
    KyselyConfig,
    KyselyPlugin,
    CamelCasePlugin,
    WithSchemaPlugin,
    DeduplicateJoinsPlugin,
    HandleEmptyInListsPlugin,
    SafeNullComparisonPlugin,
    ParseJSONResultsPlugin,
    OnConflictBuilder,
    ColumnDefinitionBuilder,
    AlterColumnBuilder,
    ExpressionBuilder,
    JsonObjectField,
    Migrator,
    MigratorProps,
    Migration,
    MigrationContext,
    NO_MIGRATIONS,
    AstValidator,
    ValidationCode,
    InMemoryDatabase,
    ConnectionPool,
    PoolConfig,
    SqlFormatOptions,
    snakeCase,
    camelCase,
    sqlRaw,
    sqlId,
    sqlVal,
    jsonArrayFrom,
    jsonObjectFrom,
    jsonBuildObject,
    interpolateCompiledQuery,
    formatSqlPretty,
    normalizeQueryFingerprint,
} from "../../packages/kysely/src/index.cp";
import { strEq } from "cap:ascii";
const std = @import("std");

fn expect(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        return err.TestAssertionFailed;
    }
}

fn expectStrEq(actual: string, expected: string, label: string)! {
    if (!strEq(actual, expected)) {
        std.debug.print("FAIL [{s}]:\n  actual:   {s}\n  expected: {s}\n", .{ label, actual, expected });
        return err.TestAssertionFailed;
    }
}

fn migration1Up(ctx: *MigrationContext)! {
    let ct = try ctx.schema().createTable("users");
    ct = try ct.addColumnDef(ColumnDefinitionBuilder.create(ctx.allocator, "id", "serial").primaryKey());
    ct = try ct.addColumnDef(ColumnDefinitionBuilder.create(ctx.allocator, "email", "varchar(255)").notNull().unique());
    try ctx.executeCompiled(try ct.compile());
}

fn migration1Down(ctx: *MigrationContext)! {
    const dt0 = try ctx.schema().dropTable("users");
    const dt = dt0.ifExists();
    try ctx.executeCompiled(try dt.compile());
}

fn migration2Up(ctx: *MigrationContext)! {
    let ct = try ctx.schema().createTable("posts");
    ct = try ct.addColumnDef(ColumnDefinitionBuilder.create(ctx.allocator, "id", "serial").primaryKey());
    ct = try ct.addColumnDef(ColumnDefinitionBuilder.create(ctx.allocator, "user_id", "integer").notNull());
    try ctx.executeCompiled(try ct.compile());
}

fn migration2Down(ctx: *MigrationContext)! {
    const dt0 = try ctx.schema().dropTable("posts");
    const dt = dt0.ifExists();
    try ctx.executeCompiled(try dt.compile());
}

fn testSelectQueries(allocator: std.mem.Allocator)! {
    let db = try Kysely.postgres(allocator);
    defer db.deinit();

    // Basic SELECT + JOIN + WHERE + GROUP BY + HAVING + ORDER BY + LIMIT + OFFSET
    const sel_cols: []const string = ["person.id", "person.first_name as name", "pet.name as pet_name"];
    let q = try db.selectFrom("person");
    q = try q.innerJoin("pet", "pet.owner_id", "person.id");
    q = try q.selectMany(sel_cols);
    q = try q.where("person.age", ">=", SqlValue.fromInt(18));
    q = try q.where("person.active", "=", SqlValue.fromBool(true));
    q = try q.groupBy("person.id");
    q = try q.having("person.age", ">", SqlValue.fromInt(20));
    q = try q.orderBy("person.id", .Desc);
    q = try q.limit(10);
    q = try q.offset(5);

    const compiled = try q.compile();
    try expectStrEq(
        compiled.sql,
        "select \"person\".\"id\", \"person\".\"first_name\" as \"name\", \"pet\".\"name\" as \"pet_name\" from \"person\" inner join \"pet\" on \"pet\".\"owner_id\" = \"person\".\"id\" where \"person\".\"age\" >= $1 and \"person\".\"active\" = $2 group by \"person\".\"id\" having \"person\".\"age\" > $3 order by \"person\".\"id\" desc limit $4 offset $5",
        "pg full select",
    );
    try expect(compiled.parameters.len == 5, "pg select should have 5 params");
    try expect(compiled.parameters[0].int_val == 18, "param 1 = 18");
    try expect(compiled.parameters[1].bool_val == true, "param 2 = true");
    try expect(compiled.parameters[2].int_val == 20, "param 3 = 20");
    try expect(compiled.parameters[3].int_val == 10, "param 4 = 10");
    try expect(compiled.parameters[4].int_val == 5, "param 5 = 5");

    // CTE (WITH) + UNION ALL
    let cte_q = try db.selectFrom("person");
    cte_q = try cte_q.select("id");
    cte_q = try cte_q.where("active", "=", SqlValue.fromBool(true));

    let union_rhs = try db.selectFrom("archived_person");
    union_rhs = try union_rhs.select("id");

    let main_q = try db.selectFrom("active_users");
    main_q = try main_q.withCte("active_users", cte_q);
    main_q = try main_q.select("id");
    main_q = try main_q.unionAll(union_rhs);

    const cte_compiled = try main_q.compile();
    try expectStrEq(
        cte_compiled.sql,
        "with \"active_users\" as (select \"id\" from \"person\" where \"active\" = $1) select \"id\" from \"active_users\" union all select \"id\" from \"archived_person\"",
        "cte + union all",
    );
    try expect(cte_compiled.parameters.len == 1, "cte union has 1 param");

    // DISTINCT + WHERE IN + WHERE NULL + FOR UPDATE + SKIP LOCKED
    const status_vals: []const SqlValue = [SqlValue.fromString("open"), SqlValue.fromString("pending")];
    let lock_q = try db.selectFrom("jobs");
    lock_q = try lock_q.distinct();
    lock_q = try lock_q.selectAll();
    lock_q = try lock_q.whereIn("status", status_vals);
    lock_q = try lock_q.whereNull("deleted_at");
    lock_q = try lock_q.forUpdate();
    lock_q = try lock_q.skipLocked();
    const lock_compiled = try lock_q.compile();
    try expectStrEq(
        lock_compiled.sql,
        "select distinct * from \"jobs\" where \"status\" in ($1, $2) and \"deleted_at\" is null for update skip locked",
        "distinct + in + is null + for update skip locked",
    );
    try expect(lock_compiled.parameters.len == 2, "in list has 2 params");
}

fn testDmlQueries(allocator: std.mem.Allocator)! {
    let db = try Kysely.postgres(allocator);
    defer db.deinit();

    // INSERT with VALUES + ON CONFLICT DO UPDATE + RETURNING
    const ins_fields: []const SqlField = [
        SqlField{ key: "first_name", value: SqlValue.fromString("Jennifer") },
        SqlField{ key: "email", value: SqlValue.fromString("jen@example.com") },
    ];
    const upd_fields: []const SqlField = [
        SqlField{ key: "first_name", value: SqlValue.fromString("Jenny") },
    ];
    let oc = try OnConflictBuilder.create(allocator).column("email");
    oc = try oc.doUpdateSet(upd_fields);
    let ins_q = try db.insertInto("person").values(ins_fields);
    ins_q = ins_q.onConflict(oc);
    ins_q = try ins_q.returning("id");
    const ins_compiled = try ins_q.compile();
    try expectStrEq(
        ins_compiled.sql,
        "insert into \"person\" (\"first_name\", \"email\") values ($1, $2) on conflict (\"email\") do update set \"first_name\" = $3 returning \"id\"",
        "pg insert on conflict returning",
    );
    try expect(ins_compiled.parameters.len == 3, "insert on conflict has 3 params");

    // UPDATE with SET + WHERE + RETURNING
    const set_fields: []const SqlField = [
        SqlField{ key: "first_name", value: SqlValue.fromString("Alice") },
        SqlField{ key: "age", value: SqlValue.fromInt(31) },
    ];
    let upd_q = try db.updateTable("person");
    upd_q = try upd_q.set(set_fields);
    upd_q = try upd_q.where("id", "=", SqlValue.fromInt(42));
    upd_q = try upd_q.returningAll();
    const upd_compiled = try upd_q.compile();
    try expectStrEq(
        upd_compiled.sql,
        "update \"person\" set \"first_name\" = $1, \"age\" = $2 where \"id\" = $3 returning *",
        "pg update returning *",
    );
    try expect(upd_compiled.parameters.len == 3, "update has 3 params");

    // DELETE with WHERE + RETURNING
    let del_q = try db.deleteFrom("person");
    del_q = try del_q.where("id", "=", SqlValue.fromInt(99));
    del_q = try del_q.returning("id");
    const del_compiled = try del_q.compile();
    try expectStrEq(
        del_compiled.sql,
        "delete from \"person\" where \"id\" = $1 returning \"id\"",
        "pg delete returning",
    );
    try expect(del_compiled.parameters.len == 1, "delete has 1 param");

    // MERGE INTO
    const merge_upd: []const SqlField = [SqlField{ key: "balance", value: SqlValue.fromInt(500) }];
    const merge_ins: []const SqlField = [
        SqlField{ key: "id", value: SqlValue.fromInt(7) },
        SqlField{ key: "balance", value: SqlValue.fromInt(100) },
    ];
    let merge_q = try db.mergeInto("accounts as t");
    merge_q = try merge_q.using("staging as s", "t.id", "s.id");
    merge_q = try merge_q.whenMatchedThenUpdateSet(merge_upd);
    merge_q = try merge_q.whenNotMatchedThenInsertValues(merge_ins);
    const merge_compiled = try merge_q.compile();
    try expectStrEq(
        merge_compiled.sql,
        "merge into \"accounts\" as \"t\" using \"staging\" as \"s\" on \"t\".\"id\" = \"s\".\"id\" when matched then update set \"balance\" = $1 when not matched then insert (\"id\", \"balance\") values ($2, $3)",
        "pg merge into",
    );
}

fn testMultiDialectCompilation(allocator: std.mem.Allocator)! {
    // PostgreSQL ($1, "id")
    let pg = try Kysely.postgres(allocator);
    defer pg.deinit();
    let pg_q = try pg.selectFrom("users");
    pg_q = try pg_q.select("id");
    pg_q = try pg_q.where("email", "=", SqlValue.fromString("a@b.com"));
    pg_q = try pg_q.limit(5);
    const pg_c = try pg_q.compile();
    try expectStrEq(pg_c.sql, "select \"id\" from \"users\" where \"email\" = $1 limit $2", "postgres dialect");

    // MySQL (?, `id`)
    let my = try Kysely.mysql(allocator);
    defer my.deinit();
    let my_q = try my.selectFrom("users");
    my_q = try my_q.select("id");
    my_q = try my_q.where("email", "=", SqlValue.fromString("a@b.com"));
    my_q = try my_q.limit(5);
    const my_c = try my_q.compile();
    try expectStrEq(my_c.sql, "select `id` from `users` where `email` = ? limit ?", "mysql dialect");

    // SQLite (?, "id")
    let sq = try Kysely.sqlite(allocator);
    defer sq.deinit();
    let sq_q = try sq.selectFrom("users");
    sq_q = try sq_q.select("id");
    sq_q = try sq_q.where("email", "=", SqlValue.fromString("a@b.com"));
    sq_q = try sq_q.limit(5);
    const sq_c = try sq_q.compile();
    try expectStrEq(sq_c.sql, "select \"id\" from \"users\" where \"email\" = ? limit ?", "sqlite dialect");

    // MSSQL (@1, [id], offset 0 rows fetch next @2 rows only)
    let ms = try Kysely.mssql(allocator);
    defer ms.deinit();
    let ms_q = try ms.selectFrom("users");
    ms_q = try ms_q.select("id");
    ms_q = try ms_q.where("email", "=", SqlValue.fromString("a@b.com"));
    ms_q = try ms_q.limit(5);
    const ms_c = try ms_q.compile();
    try expectStrEq(ms_c.sql, "select [id] from [users] where [email] = @1 offset 0 rows fetch next @2 rows only", "mssql dialect");
}

fn testSchemaDdl(allocator: std.mem.Allocator)! {
    let db = try Kysely.postgres(allocator);
    defer db.deinit();

    // CREATE TABLE
    let ct = try db.schema().createTable("person");
    ct = ct.ifNotExists();
    ct = try ct.addColumnDef(ColumnDefinitionBuilder.create(allocator, "id", "serial").primaryKey());
    ct = try ct.addColumnDef(ColumnDefinitionBuilder.create(allocator, "first_name", "varchar(255)").notNull());
    ct = try ct.addColumnDef(try ColumnDefinitionBuilder.create(allocator, "email", "varchar(255)").notNull().unique().defaultTo(SqlValue.fromString("")));
    const ct_compiled = try ct.compile();
    try expectStrEq(
        ct_compiled.sql,
        "create table if not exists \"person\" (\"id\" serial primary key, \"first_name\" varchar(255) not null, \"email\" varchar(255) default '' not null unique)",
        "create table ddl",
    );

    // ALTER TABLE
    let at = try db.schema().alterTable("person");
    at = try at.addColumnDef(ColumnDefinitionBuilder.create(allocator, "bio", "text"));
    at = try at.renameColumn("first_name", "given_name");
    const at_compiled = try at.compile();
    try expectStrEq(
        at_compiled.sql,
        "alter table \"person\" add column \"bio\" text, rename column \"first_name\" to \"given_name\"",
        "alter table ddl",
    );

    // CREATE UNIQUE INDEX
    const idx_cols: []const string = ["email", "given_name"];
    const ci = try db.schema().createIndex("idx_person_email").unique().ifNotExists().on("person").columns(idx_cols);
    const ci_compiled = try ci.compile();
    try expectStrEq(
        ci_compiled.sql,
        "create unique index if not exists \"idx_person_email\" on \"person\" (\"email\", \"given_name\")",
        "create index ddl",
    );

    // CREATE TYPE ENUM
    const roles: []const string = ["admin", "member", "guest"];
    const ctype0 = try db.schema().createType("user_role");
    const ctype = ctype0.asEnum(roles);
    const ctype_compiled = try ctype.compile();
    try expectStrEq(
        ctype_compiled.sql,
        "create type \"user_role\" as enum ('admin', 'member', 'guest')",
        "create type enum ddl",
    );
}

fn testPlugins(allocator: std.mem.Allocator)! {
    // snakeCase & camelCase helpers
    try expectStrEq(try snakeCase(allocator, "firstName"), "first_name", "snakeCase firstName");
    try expectStrEq(try snakeCase(allocator, "userID"), "user_id", "snakeCase userID");
    try expectStrEq(try camelCase(allocator, "first_name"), "firstName", "camelCase first_name");

    // CamelCasePlugin: query identifiers camelCase -> snake_case, result rows snake_case -> camelCase
    const plugins: []const KyselyPlugin = [KyselyPlugin.camelCase()];
    let db = try Kysely.init(allocator, KyselyConfig{
        dialect: Dialect.postgres(),
        plugins: plugins,
    });
    defer db.deinit();

    let q = try db.selectFrom("userProfile");
    q = try q.select("firstName");
    q = try q.where("createdAt", ">", SqlValue.fromString("2026-01-01"));
    const compiled = try db.compileSelect(q);
    try expectStrEq(
        compiled.sql,
        "select \"first_name\" from \"user_profile\" where \"created_at\" > $1",
        "CamelCasePlugin query transform",
    );

    const raw_fields: []const SqlField = [
        SqlField{ key: "user_id", value: SqlValue.fromInt(7) },
        SqlField{ key: "first_name", value: SqlValue.fromString("Ada") },
    ];
    const raw_rows: []const SqlRow = [SqlRow.fromFields(raw_fields)];
    const transformed_res = try db.transformResult(QueryResult.withRows(raw_rows));
    try expect(transformed_res.rows.len == 1, "CamelCasePlugin result rows len");
    try expect(transformed_res.rows[0].getInt("userId").? == 7, "CamelCasePlugin userId");
    try expectStrEq(transformed_res.rows[0].getString("firstName").?, "Ada", "CamelCasePlugin firstName");

    // WithSchemaPlugin
    const schema_plugins: []const KyselyPlugin = [KyselyPlugin.withSchema("app_schema")];
    let sdb = try Kysely.init(allocator, KyselyConfig{
        dialect: Dialect.postgres(),
        plugins: schema_plugins,
    });
    defer sdb.deinit();

    let sq = try sdb.selectFrom("orders");
    sq = try sq.select("id");
    const sc = try sdb.compileSelect(sq);
    try expectStrEq(
        sc.sql,
        "select \"id\" from \"app_schema\".\"orders\"",
        "WithSchemaPlugin query transform",
    );

    // SafeNullComparisonPlugin + DeduplicateJoinsPlugin
    const extra_plugins: []const KyselyPlugin = [
        KyselyPlugin.safeNullComparison(),
        KyselyPlugin.deduplicateJoins(),
    ];
    let edb = try Kysely.init(allocator, KyselyConfig{
        dialect: Dialect.postgres(),
        plugins: extra_plugins,
    });
    defer edb.deinit();

    let eq_q = try edb.selectFrom("person");
    eq_q = try eq_q.innerJoin("pet", "pet.owner_id", "person.id");
    eq_q = try eq_q.innerJoin("pet", "pet.owner_id", "person.id");
    eq_q = try eq_q.select("person.id");
    eq_q = try eq_q.where("deleted_at", "=", SqlValue.nil());
    const ec = try edb.compileSelect(eq_q);
    try expectStrEq(
        ec.sql,
        "select \"person\".\"id\" from \"person\" inner join \"pet\" on \"pet\".\"owner_id\" = \"person\".\"id\" where \"deleted_at\" is $1",
        "SafeNullComparison + DeduplicateJoins",
    );
}

fn testMigrator(allocator: std.mem.Allocator)! {
    let migrator = Migrator.init(allocator, MigratorProps{
        dialect: Dialect.postgres(),
    });
    defer migrator.deinit();

    // Register out-of-order to verify lexicographical sorting
    try migrator.registerMigration(Migration.fromFunctions("2026_02_create_posts", &migration2Up, &migration2Down));
    try migrator.registerMigration(Migration.fromFunctions("2026_01_create_users", &migration1Up, &migration1Down));

    const up_res = try migrator.migrateToLatest();
    try expect(!up_res.hasError(), "migrateToLatest should succeed");
    try expect(up_res.successCount() == 2, "migrateToLatest should run 2 migrations");
    try expectStrEq(up_res.results[0].migration_name, "2026_01_create_users", "first migration sorted");
    try expectStrEq(up_res.results[1].migration_name, "2026_02_create_posts", "second migration sorted");

    const infos = try migrator.getMigrations();
    try expect(infos.len == 2, "2 migration infos");
    try expect(infos[0].isExecuted(), "migration 1 executed");
    try expect(infos[1].isExecuted(), "migration 2 executed");

    const down_one = try migrator.migrateDown();
    try expect(!down_one.hasError(), "migrateDown should succeed");
    try expect(down_one.successCount() == 1, "migrateDown rolls back 1");
    try expectStrEq(down_one.results[0].migration_name, "2026_02_create_posts", "rolled back latest migration");

    const down_all = try migrator.migrateTo(NO_MIGRATIONS);
    try expect(!down_all.hasError(), "migrateTo NO_MIGRATIONS should succeed");
    try expect(down_all.successCount() == 1, "rolled back remaining 1 migration");
}

fn testInMemoryAndExtras(allocator: std.mem.Allocator)! {
    let db = try Kysely.postgres(allocator);
    defer db.deinit();

    // End-to-end InMemoryDatabase execution of Kysely builders
    let mem = InMemoryDatabase.init(allocator);
    defer mem.deinit();

    let ct = try db.schema().createTable("items");
    ct = try ct.addColumn("id", "integer");
    ct = try ct.addColumn("name", "text");
    ct = try ct.addColumn("price", "integer");
    * = try mem.runCreateTable(ct);

    const row1: []const SqlField = [
        SqlField{ key: "id", value: SqlValue.fromInt(1) },
        SqlField{ key: "name", value: SqlValue.fromString("Keyboard") },
        SqlField{ key: "price", value: SqlValue.fromInt(120) },
    ];
    const row2: []const SqlField = [
        SqlField{ key: "id", value: SqlValue.fromInt(2) },
        SqlField{ key: "name", value: SqlValue.fromString("Mouse") },
        SqlField{ key: "price", value: SqlValue.fromInt(60) },
    ];
    * = try mem.runInsert(try db.insertInto("items").values(row1));
    * = try mem.runInsert(try db.insertInto("items").values(row2));

    let mem_q = try db.selectFrom("items");
    mem_q = try mem_q.select("name");
    mem_q = try mem_q.where("price", ">", SqlValue.fromInt(80));
    mem_q = try mem_q.orderByDesc("price");
    const sel_res = try mem.runSelect(mem_q);
    try expect(sel_res.rowCount() == 1, "in-memory select returns 1 row");
    try expectStrEq(sel_res.rows[0].getString("name").?, "Keyboard", "in-memory select matched Keyboard");

    // AstValidator
    const validator = AstValidator.createStrict(allocator, Dialect.mysql());
    const unguarded_del = try db.deleteFrom("items");
    const val_res = try validator.validate(unguarded_del.toOperationNode());
    try expect(!val_res.isValid(), "strict validator flags unguarded DELETE");
    try expect(val_res.hasCode(.UnguardedDelete), "UnguardedDelete code present");

    // Parameter interpolation & JSON helper
    let item_sel = try db.selectFrom("items");
    item_sel = try item_sel.select("name");
    item_sel = try item_sel.where("id", "=", SqlValue.fromInt(1));
    const compiled_sel = try item_sel.compile();
    const interp = try interpolateCompiledQuery(allocator, compiled_sel);
    try expectStrEq(interp, "select \"name\" from \"items\" where \"id\" = 1", "interpolateCompiledQuery");

    const jfields: []const JsonObjectField = [
        try JsonObjectField.fromRef(allocator, "itemName", "items.name"),
    ];
    const jbuild = try jsonBuildObject(allocator, Dialect.postgres(), jfields);
    const jbuild_compiled = try jbuild.compile(Dialect.postgres());
    try expectStrEq(jbuild_compiled.sql, "json_build_object('itemName', \"items\".\"name\")", "jsonBuildObject pg");

    // ConnectionPool
    let pool = try ConnectionPool.init(allocator, PoolConfig{ min_connections: 1, max_connections: 2 });
    defer pool.deinit();
    const cid = try pool.acquire();
    try expect(pool.stats().active_connections == 1, "pool active = 1");
    try pool.release(cid);
    try expect(pool.stats().idle_connections == 1, "pool idle = 1");
}

pub fn main()! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const allocator = arena.allocator();

    try testSelectQueries(allocator);
    try testDmlQueries(allocator);
    try testMultiDialectCompilation(allocator);
    try testSchemaDdl(allocator);
    try testPlugins(allocator);
    try testMigrator(allocator);
    try testInMemoryAndExtras(allocator);

    std.debug.print("testPkgKysely: ALL TESTS PASSED!\n", .{});
}
