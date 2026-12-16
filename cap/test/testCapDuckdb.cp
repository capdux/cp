// End-to-end native C++ engine regression test for @cap/duckdb (DuckDB v1.2.1)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    DuckDatabase,
    libraryVersion,
} from "@cap/duckdb";

test("1. @cap/duckdb — libraryVersion reports DuckDB v1.x", () => {
    const ver = libraryVersion();
    expect(ver.len > 0).toBe(true);
    expect(std.mem.startsWith(u8, ver, "v1.")).toBe(true);
});

test("2. @cap/duckdb — in-memory table DDL, INSERT, aggregate SUM/AVG/COUNT & string queries", () => {
    let db = DuckDatabase.open(":memory:")?;
    let conn = db.connect()?;

    conn.exec("CREATE TABLE t (id INTEGER, label VARCHAR, v INTEGER, weight DOUBLE)")?;
    conn.exec("INSERT INTO t VALUES (1, 'alpha', 10, 1.5), (2, 'beta', 25, 2.5), (3, 'gamma', 65, 5.0)")?;

    // Aggregate query: COUNT, SUM, AVG
    {
        let agg = conn.query("SELECT COUNT(*), SUM(v), AVG(weight) FROM t")?;
        expect_eq(agg.rowCount(), 1 as u64);
        expect_eq(agg.colCount(), 3 as u64);
        expect_eq(agg.valueI64(0, 0), 3 as i64);
        expect_eq(agg.valueI64(1, 0), 100 as i64);
        expect_eq(agg.valueF64(2, 0), 3.0 as f64);
    }

    // Ordered row projection including VARCHAR retrieval via RAII DuckString
    {
        let rows = conn.query("SELECT label, v FROM t ORDER BY id ASC")?;
        expect_eq(rows.rowCount(), 3 as u64);
        expect_eq(rows.colCount(), 2 as u64);

        let s0 = rows.valueString(0, 0);
        let s1 = rows.valueString(0, 1);
        let s2 = rows.valueString(0, 2);

        expect(std.mem.eql(u8, s0.asSlice(), "alpha")).toBe(true);
        expect(std.mem.eql(u8, s1.asSlice(), "beta")).toBe(true);
        expect(std.mem.eql(u8, s2.asSlice(), "gamma")).toBe(true);

        expect_eq(rows.valueI64(1, 0), 10 as i64);
        expect_eq(rows.valueI64(1, 1), 25 as i64);
        expect_eq(rows.valueI64(1, 2), 65 as i64);
    }
});
