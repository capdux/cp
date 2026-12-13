use std::ptr;
use std::slice;

use sea_query::{
    Alias, Expr, ExprTrait, MysqlQueryBuilder, PostgresQueryBuilder, Query, SqliteQueryBuilder,
};

unsafe fn write_out_string(s: String, out_ptr: *mut *mut u8, out_len: *mut usize) {
    if out_ptr.is_null() || out_len.is_null() {
        return;
    }
    let mut boxed: Box<[u8]> = s.into_bytes().into_boxed_slice();
    let len = boxed.len();
    let ptr = boxed.as_mut_ptr();
    std::mem::forget(boxed);
    *out_ptr = ptr;
    *out_len = len;
}

unsafe fn write_out_empty(out_ptr: *mut *mut u8, out_len: *mut usize) {
    if !out_ptr.is_null() {
        *out_ptr = ptr::null_mut();
    }
    if !out_len.is_null() {
        *out_len = 0;
    }
}

unsafe fn read_utf8<'a>(ptr: *const u8, len: usize) -> Result<&'a str, String> {
    if len == 0 {
        return Ok("");
    }
    if ptr.is_null() {
        return Err("null pointer with non-zero length".to_string());
    }
    let bytes = slice::from_raw_parts(ptr, len);
    std::str::from_utf8(bytes).map_err(|e| format!("invalid utf-8: {}", e))
}

#[no_mangle]
pub unsafe extern "C" fn cp_sea_query_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_sea_query_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "sea-query-1.0.2";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

fn render_select(stmt: &sea_query::SelectStatement, dialect: u32) -> String {
    match dialect {
        1 => stmt.to_string(MysqlQueryBuilder),
        2 => stmt.to_string(SqliteQueryBuilder),
        _ => stmt.to_string(PostgresQueryBuilder),
    }
}

fn render_insert(stmt: &sea_query::InsertStatement, dialect: u32) -> String {
    match dialect {
        1 => stmt.to_string(MysqlQueryBuilder),
        2 => stmt.to_string(SqliteQueryBuilder),
        _ => stmt.to_string(PostgresQueryBuilder),
    }
}

fn render_delete(stmt: &sea_query::DeleteStatement, dialect: u32) -> String {
    match dialect {
        1 => stmt.to_string(MysqlQueryBuilder),
        2 => stmt.to_string(SqliteQueryBuilder),
        _ => stmt.to_string(PostgresQueryBuilder),
    }
}

/// Build a SELECT SQL query using sea-query.
/// dialect: 0 = Postgres, 1 = MySQL, 2 = SQLite
#[no_mangle]
pub unsafe extern "C" fn cp_sea_query_select(
    dialect: u32,
    table_ptr: *const u8,
    table_len: usize,
    cols_csv_ptr: *const u8,
    cols_csv_len: usize,
    where_col_ptr: *const u8,
    where_col_len: usize,
    where_val_ptr: *const u8,
    where_val_len: usize,
    limit: u64,
    out_sql_ptr: *mut *mut u8,
    out_sql_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_sql_ptr, out_sql_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let table = read_utf8(table_ptr, table_len)?;
        let cols_csv = read_utf8(cols_csv_ptr, cols_csv_len)?;
        let where_col = read_utf8(where_col_ptr, where_col_len)?;
        let where_val = read_utf8(where_val_ptr, where_val_len)?;

        if table.is_empty() {
            return Err("table name cannot be empty".to_string());
        }

        let mut stmt = Query::select();
        let cols: Vec<&str> = cols_csv
            .split(',')
            .map(|s| s.trim())
            .filter(|s| !s.is_empty())
            .collect();
        if cols.is_empty() {
            stmt.column(sea_query::Asterisk);
        } else {
            for col in cols {
                if col == "*" {
                    stmt.column(sea_query::Asterisk);
                } else {
                    stmt.column(Alias::new(col));
                }
            }
        }
        stmt.from(Alias::new(table));

        if !where_col.is_empty() {
            stmt.and_where(Expr::col(Alias::new(where_col)).eq(where_val));
        }
        if limit > 0 {
            stmt.limit(limit);
        }

        Ok(render_select(&stmt, dialect))
    });

    match result {
        Ok(Ok(sql)) => {
            write_out_string(sql, out_sql_ptr, out_sql_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string("sea-query panic during select".to_string(), out_err_ptr, out_err_len);
            2
        }
    }
}

/// Build an INSERT SQL query using sea-query.
/// dialect: 0 = Postgres, 1 = MySQL, 2 = SQLite
#[no_mangle]
pub unsafe extern "C" fn cp_sea_query_insert(
    dialect: u32,
    table_ptr: *const u8,
    table_len: usize,
    cols_csv_ptr: *const u8,
    cols_csv_len: usize,
    vals_csv_ptr: *const u8,
    vals_csv_len: usize,
    out_sql_ptr: *mut *mut u8,
    out_sql_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_sql_ptr, out_sql_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let table = read_utf8(table_ptr, table_len)?;
        let cols_csv = read_utf8(cols_csv_ptr, cols_csv_len)?;
        let vals_csv = read_utf8(vals_csv_ptr, vals_csv_len)?;

        if table.is_empty() {
            return Err("table name cannot be empty".to_string());
        }

        let cols: Vec<Alias> = cols_csv
            .split(',')
            .map(|s| s.trim())
            .filter(|s| !s.is_empty())
            .map(Alias::new)
            .collect();
        let vals: Vec<sea_query::SimpleExpr> = vals_csv
            .split(',')
            .map(|s| Expr::val(s.trim()).into())
            .collect();

        if cols.is_empty() || cols.len() != vals.len() {
            return Err(format!(
                "column count ({}) must match value count ({})",
                cols.len(),
                vals.len()
            ));
        }

        let mut stmt = Query::insert();
        stmt.into_table(Alias::new(table))
            .columns(cols)
            .values(vals)
            .map_err(|e| format!("sea-query insert error: {}", e))?;

        Ok(render_insert(&stmt, dialect))
    });

    match result {
        Ok(Ok(sql)) => {
            write_out_string(sql, out_sql_ptr, out_sql_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string("sea-query panic during insert".to_string(), out_err_ptr, out_err_len);
            2
        }
    }
}

/// Build a DELETE SQL query using sea-query.
/// dialect: 0 = Postgres, 1 = MySQL, 2 = SQLite
#[no_mangle]
pub unsafe extern "C" fn cp_sea_query_delete(
    dialect: u32,
    table_ptr: *const u8,
    table_len: usize,
    where_col_ptr: *const u8,
    where_col_len: usize,
    where_val_ptr: *const u8,
    where_val_len: usize,
    out_sql_ptr: *mut *mut u8,
    out_sql_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_sql_ptr, out_sql_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let table = read_utf8(table_ptr, table_len)?;
        let where_col = read_utf8(where_col_ptr, where_col_len)?;
        let where_val = read_utf8(where_val_ptr, where_val_len)?;

        if table.is_empty() {
            return Err("table name cannot be empty".to_string());
        }

        let mut stmt = Query::delete();
        stmt.from_table(Alias::new(table));
        if !where_col.is_empty() {
            stmt.and_where(Expr::col(Alias::new(where_col)).eq(where_val));
        }

        Ok(render_delete(&stmt, dialect))
    });

    match result {
        Ok(Ok(sql)) => {
            write_out_string(sql, out_sql_ptr, out_sql_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string("sea-query panic during delete".to_string(), out_err_ptr, out_err_len);
            2
        }
    }
}
