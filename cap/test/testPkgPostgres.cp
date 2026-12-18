// cap/test/testPkgPostgres.cp — Comprehensive tests for postgres@4.2.0
import { test, expect_eq } from "cap:test";
import {
    VERSION,
    Errors,
    parseErrorFields,
    describeSqlStateClass,
    OID_INT4,
    OID_TEXT,
    OID_BOOL,
    OID_JSONB,
    PgValue,
    WireFormat,
    encodeBinaryValue,
    decodeBinaryValue,
    encodeByteaHex,
    decodeByteaHex,
    encodeUuidBinary,
    decodeUuidBinary,
    parsePgTextArray,
    toCamel,
    fromCamel,
    WireWriter,
    readBackendFrame,
    ColumnMeta,
    TxIndicator,
    SqlBuilder,
    ColumnValue,
    escapeIdentifier,
    buildTemplate,
    stripSqlComments,
    parsePostgresUrl,
    SslMode,
    computeMd5Password,
    ScramClient,
    StartupSession,
    StartupPhase,
    Connection,
    QueryOpts,
    QueryPhase,
    Pool,
    PgDate,
    PgTime,
    PgInterval,
    encodeCopyTextRow,
    decodeCopyTextRow,
    parseWalKind,
    WalMessageKind,
    encodeStandbyStatusUpdate,
    SubscribeRouter,
    WalRelation,
    buildUpsertQuery,
    NamedParam,
    rewriteNamedParams,
    parseExplainLine,
    NotificationRouter,
    NotificationMsg,
    BackendFrameBuilder,
    formatPostgresUrl,
    lookupPgPass,
    parseLibpqConnString,
    SqlClient,
} from "../../packages/postgres/src/index.cp";

test("postgres types, codecs, bytea, uuid, arrays, and case transforms", () => {
    const alloc = std.heap.page_allocator;
    expect_eq(VERSION, "4.2.0");

    const iv = PgValue.fromInt4(42);
    const enc = (try encodeBinaryValue(alloc, iv)).?;
    defer alloc.free(enc);
    const decoded = decodeBinaryValue(OID_INT4, enc);
    expect_eq(decoded.intVal, 42);

    const bhex = try encodeByteaHex(alloc, "PG");
    defer alloc.free(bhex);
    expect_eq(bhex, "\\x5047");
    const braw = try decodeByteaHex(alloc, bhex);
    defer alloc.free(braw);
    expect_eq(braw, "PG");

    const ubin = try encodeUuidBinary(alloc, "550e8400-e29b-41d4-a716-446655440000");
    defer alloc.free(ubin);
    const ustr = try decodeUuidBinary(alloc, ubin);
    defer alloc.free(ustr);
    expect_eq(ustr, "550e8400-e29b-41d4-a716-446655440000");

    let arr = try parsePgTextArray(alloc, "{alpha,\"beta,2\",NULL}");
    defer {
        let i: usize = 0;
        while (i < arr.items.len) {
            if (s := arr.items[i]) alloc.free(s);
            i += 1;
        }
        arr.deinit(alloc);
    }
    expect_eq(arr.items.len, 3);
    expect_eq(arr.items[0].?, "alpha");
    expect_eq(arr.items[1].?, "beta,2");
    expect_eq(arr.items[2] == null, true);

    const cam = try toCamel(alloc, "user_first_name");
    defer alloc.free(cam);
    expect_eq(cam, "userFirstName");
    const snk = try fromCamel(alloc, "userFirstName");
    defer alloc.free(snk);
    expect_eq(snk, "user_first_name");

    const d = PgDate{ year: 2026, month: 12, day: 8 };
    const d2 = PgDate.fromPgDays(d.toPgDays());
    expect_eq(d2.year, 2026);
    expect_eq(d2.month, 12);
    expect_eq(d2.day, 8);

    const t = PgTime{ hour: 14, minute: 30, second: 5, microsecond: 123456 };
    const t2 = PgTime.fromMicros(t.toMicros());
    expect_eq(t2.hour, 14);
    expect_eq(t2.microsecond, 123456);
});

test("postgres SQL builder, named params, upsert, and URL/pgpass parsing", () => {
    const alloc = std.heap.page_allocator;
    const esc = try escapeIdentifier(alloc, "public.user\"tbl");
    defer alloc.free(esc);
    expect_eq(esc, "\"public\".\"user\"\"tbl\"");

    let cols: std.ArrayListUnmanaged(ColumnValue) = .empty;
    defer cols.deinit(alloc);
    try cols.append(alloc, ColumnValue{ column: "id", value: PgValue.fromInt4(7) });
    try cols.append(alloc, ColumnValue{ column: "name", value: PgValue.fromText("Alice") });

    let conflict: std.ArrayListUnmanaged(string) = .empty;
    defer conflict.deinit(alloc);
    try conflict.append(alloc, "id");
    let upd: std.ArrayListUnmanaged(string) = .empty;
    defer upd.deinit(alloc);
    try upd.append(alloc, "name");
    let ret: std.ArrayListUnmanaged(string) = .empty;
    defer ret.deinit(alloc);
    try ret.append(alloc, "id");

    let up = try buildUpsertQuery(alloc, "users", cols.items, conflict.items, upd.items, ret.items);
    defer up.deinit(alloc);
    expect_eq(std.mem.indexOf(u8, up.sql, "ON CONFLICT (\"id\") DO UPDATE SET \"name\" = EXCLUDED.\"name\" RETURNING \"id\"") != null, true);
    expect_eq(up.params.items.len, 2);

    let named: std.ArrayListUnmanaged(NamedParam) = .empty;
    defer named.deinit(alloc);
    try named.append(alloc, NamedParam{ name: "id", value: PgValue.fromInt4(9) });
    let rw = try rewriteNamedParams(alloc, "SELECT :id::int4, :id", named.items);
    defer rw.deinit(alloc);
    expect_eq(rw.sql, "SELECT $1::int4, $1");
    expect_eq(rw.values.items.len, 1);

    const opts = parsePostgresUrl("postgres://alice:secret@db.example.com:5433/appdb?sslmode=require&application_name=cp");
    expect_eq(opts.user, "alice");
    expect_eq(opts.password, "secret");
    expect_eq(opts.host, "db.example.com");
    expect_eq(opts.port, 5433);
    expect_eq(opts.database, "appdb");
    expect_eq(opts.ssl == SslMode.Require, true);

    const redacted = try formatPostgresUrl(alloc, opts, true);
    defer alloc.free(redacted);
    expect_eq(std.mem.indexOf(u8, redacted, "alice:***@db.example.com:5433/appdb") != null, true);

    const pw = lookupPgPass("db.example.com:5433:appdb:alice:topsecret\n", "db.example.com", 5433, "appdb", "alice");
    expect_eq(pw != null, true);
    expect_eq(pw.?, "topsecret");

    const dsnOpts = parseLibpqConnString("host=127.0.0.1 port=5434 dbname=testdb user=pg");
    expect_eq(dsnOpts.port, 5434);
    expect_eq(dsnOpts.database, "testdb");
});

test("postgres wire protocol, startup handshake, connection query, COPY, and replication", () => {
    const alloc = std.heap.page_allocator;

    // 1. Startup handshake loopback
    const opts = parsePostgresUrl("postgres://postgres:pw@localhost:5432/mydb");
    let sess = StartupSession.init(opts, "nonce123");
    defer sess.deinit(alloc);
    let fe = WireWriter.init();
    defer fe.deinit(alloc);
    try sess.beginStartup(alloc, &fe);
    expect_eq(fe.buf.items.len > 20, true);

    let be = BackendFrameBuilder.init();
    defer be.deinit(alloc);
    try be.writeAuthOk(alloc);
    try be.writeParamStatus(alloc, "server_version", "16.4");
    try be.writeBackendKeyData(alloc, 1234, 5678);
    try be.writeReadyForQuery(alloc, 'I');

    let pos: usize = 0;
    while (pos < be.buf.items.len) {
        const fr = readBackendFrame(be.buf.items[pos..]).?;
        try sess.handleFrame(alloc, fr, &fe);
        pos += fr.bytesConsumed;
    }
    expect_eq(sess.phase == StartupPhase.Ready, true);
    expect_eq(sess.processId, 1234);
    expect_eq(sess.serverVersion, "16.4");

    // 2. Connection query + RowDescription + DataRow + CommandComplete + ReadyForQuery
    let conn = Connection.init(1, 1000, 100);
    defer conn.deinit(alloc);

    let segs: std.ArrayListUnmanaged(string) = .empty;
    defer segs.deinit(alloc);
    try segs.append(alloc, "SELECT id, name FROM users WHERE id = ");
    try segs.append(alloc, "");
    let vals: std.ArrayListUnmanaged(PgValue) = .empty;
    defer vals.deinit(alloc);
    try vals.append(alloc, PgValue.fromInt4(1));

    let bq = try buildTemplate(alloc, segs.items, vals.items);
    defer bq.deinit(alloc);
    * = try conn.sendQuery(alloc, bq, QueryOpts{ prepare: true }, 1001);

    be.clear();
    let cols: std.ArrayListUnmanaged(ColumnMeta) = .empty;
    defer cols.deinit(alloc);
    try cols.append(alloc, ColumnMeta{ name: "id", typeOid: OID_INT4, format: WireFormat.Text });
    try cols.append(alloc, ColumnMeta{ name: "name", typeOid: OID_TEXT, format: WireFormat.Text });
    try be.writeParseComplete(alloc);
    try be.writeBindComplete(alloc);
    try be.writeRowDescription(alloc, cols.items);
    let rowCells: std.ArrayListUnmanaged(([]const u8)?) = .empty;
    defer rowCells.deinit(alloc);
    try rowCells.append(alloc, "1");
    try rowCells.append(alloc, "Alice");
    try be.writeDataRow(alloc, rowCells.items);
    try be.writeCommandComplete(alloc, "SELECT 1");
    try be.writeReadyForQuery(alloc, 'I');

    pos = 0;
    while (pos < be.buf.items.len) {
        const fr = readBackendFrame(be.buf.items[pos..]).?;
        try conn.handleBackendFrame(alloc, fr, 1002);
        pos += fr.bytesConsumed;
    }
    let finished = conn.popFinished().?;
    defer finished.deinit(alloc);
    expect_eq(finished.phase == QueryPhase.Completed, true);
    expect_eq(finished.result.command, "SELECT");
    expect_eq(finished.result.rows.items.len, 1);
    expect_eq(finished.result.getCell(0, "id").?.intVal, 1);
    expect_eq(finished.result.getCell(0, "name").?.bytesVal, "Alice");

    // 3. COPY text row roundtrip
    let cfields: std.ArrayListUnmanaged(string?) = .empty;
    defer cfields.deinit(alloc);
    try cfields.append(alloc, "a\tb");
    try cfields.append(alloc, null);
    const crow = try encodeCopyTextRow(alloc, cfields.items);
    defer alloc.free(crow);
    let decRow = try decodeCopyTextRow(alloc, crow);
    defer {
        let k: usize = 0;
        while (k < decRow.items.len) {
            if (s := decRow.items[k]) alloc.free(s);
            k += 1;
        }
        decRow.deinit(alloc);
    }
    expect_eq(decRow.items.len, 2);
    expect_eq(decRow.items[0].?, "a\tb");
    expect_eq(decRow.items[1] == null, true);

    // 4. Replication router & standby status
    let sub = SubscribeRouter.init();
    defer sub.deinit(alloc);
    try sub.registerRelation(alloc, WalRelation{ relationId: 16384, namespace: "public", name: "users" });
    * = try sub.subscribe(alloc, "insert:public.users");
    expect_eq(sub.dispatchEvent("insert", 16384), 1);
    const statusPkt = encodeStandbyStatusUpdate(0x100, 0x100, 0x100, 0, true);
    expect_eq(statusPkt[0], 'r');
    expect_eq(statusPkt[33], 1);

    // 5. SqlClient pool & transactions
    let client = SqlClient.fromUrl("postgres://postgres@localhost:5432/test");
    defer client.deinit(alloc);
    let tx = (try client.begin(alloc, "SERIALIZABLE", 2000)).?;
    const sp = try tx.nextSavepointSql(alloc);
    defer alloc.free(sp);
    expect_eq(sp, "SAVEPOINT sp_1");
    client.end(alloc);
    expect_eq(client.poolStats().ending, true);
});
