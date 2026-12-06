use std::ptr;
use std::slice;

use sqlparser::dialect::{
    AnsiDialect, BigQueryDialect, ClickHouseDialect, Dialect, GenericDialect, MySqlDialect,
    PostgreSqlDialect, SQLiteDialect, SnowflakeDialect,
};
use sqlparser::parser::Parser;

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

fn select_dialect(name: &str) -> Result<Box<dyn Dialect>, String> {
    match name.trim().to_ascii_lowercase().as_str() {
        "" | "generic" => Ok(Box::new(GenericDialect {})),
        "postgres" | "postgresql" | "pg" => Ok(Box::new(PostgreSqlDialect {})),
        "mysql" => Ok(Box::new(MySqlDialect {})),
        "sqlite" => Ok(Box::new(SQLiteDialect {})),
        "ansi" => Ok(Box::new(AnsiDialect {})),
        "snowflake" => Ok(Box::new(SnowflakeDialect {})),
        "bigquery" => Ok(Box::new(BigQueryDialect {})),
        "clickhouse" => Ok(Box::new(ClickHouseDialect {})),
        other => Err(format!("unsupported sql dialect: '{}'", other)),
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_sqlparser_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_sqlparser_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "sqlparser-0.55.0";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_sqlparser_parse(
    sql_ptr: *const u8,
    sql_len: usize,
    dialect_ptr: *const u8,
    dialect_len: usize,
    out_json_ptr: *mut *mut u8,
    out_json_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_json_ptr, out_json_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let sql = read_utf8(sql_ptr, sql_len)?;
        let dialect_name = read_utf8(dialect_ptr, dialect_len)?;
        let dialect = select_dialect(dialect_name)?;

        let stmts = Parser::parse_sql(dialect.as_ref(), sql)
            .map_err(|e| format!("sql parse error: {}", e))?;
        serde_json::to_string(&stmts).map_err(|e| format!("json serialize error: {}", e))
    });

    match result {
        Ok(Ok(json)) => {
            write_out_string(json, out_json_ptr, out_json_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "sqlparser panic during parse".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_sqlparser_format(
    sql_ptr: *const u8,
    sql_len: usize,
    dialect_ptr: *const u8,
    dialect_len: usize,
    out_sql_ptr: *mut *mut u8,
    out_sql_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_sql_ptr, out_sql_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let sql = read_utf8(sql_ptr, sql_len)?;
        let dialect_name = read_utf8(dialect_ptr, dialect_len)?;
        let dialect = select_dialect(dialect_name)?;

        let stmts = Parser::parse_sql(dialect.as_ref(), sql)
            .map_err(|e| format!("sql parse error: {}", e))?;
        let formatted: Vec<String> = stmts.iter().map(|s| s.to_string()).collect();
        Ok(formatted.join(";\n"))
    });

    match result {
        Ok(Ok(formatted)) => {
            write_out_string(formatted, out_sql_ptr, out_sql_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "sqlparser panic during format".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
