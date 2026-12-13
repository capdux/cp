use diesel::connection::SimpleConnection;
use diesel::prelude::*;
use diesel::sql_types::{BigInt, Text};
use diesel::sqlite::{Sqlite, SqliteConnection};
use std::slice;

diesel::table! {
    cp_kv (k) {
        k -> Text,
        v -> Text,
    }
}

#[derive(Insertable)]
#[diesel(table_name = cp_kv)]
struct NewKv<'a> {
    k: &'a str,
    v: &'a str,
}

#[derive(QueryableByName)]
struct ScalarI64 {
    #[diesel(sql_type = BigInt)]
    val: i64,
}

#[derive(QueryableByName)]
struct ScalarText {
    #[diesel(sql_type = Text)]
    val: String,
}

pub struct DieselConn {
    conn: SqliteConnection,
}

unsafe fn write_out(s: String, out_ptr: *mut *mut u8, out_len: *mut usize) {
    let mut b = s.into_bytes().into_boxed_slice();
    let ptr = b.as_mut_ptr();
    let len = b.len();
    std::mem::forget(b);
    *out_ptr = ptr;
    *out_len = len;
}

unsafe fn read_str<'a>(ptr: *const u8, len: usize) -> &'a str {
    if ptr.is_null() || len == 0 {
        ""
    } else {
        std::str::from_utf8(slice::from_raw_parts(ptr, len)).unwrap_or("")
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_diesel_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    let v = b"diesel 2.4.1";
    *out_ptr = v.as_ptr();
    *out_len = v.len();
}

#[no_mangle]
pub unsafe extern "C" fn cp_diesel_open_memory() -> *mut DieselConn {
    match SqliteConnection::establish(":memory:") {
        Ok(conn) => Box::into_raw(Box::new(DieselConn { conn })),
        Err(_) => std::ptr::null_mut(),
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_diesel_close(handle: *mut DieselConn) {
    if !handle.is_null() {
        let _ = Box::from_raw(handle);
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_diesel_exec(
    handle: *mut DieselConn,
    sql_ptr: *const u8,
    sql_len: usize,
) -> i32 {
    if handle.is_null() {
        return -1;
    }
    let sql = read_str(sql_ptr, sql_len);
    match (*handle).conn.batch_execute(sql) {
        Ok(()) => 0,
        Err(_) => -2,
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_diesel_query_scalar_i64(
    handle: *mut DieselConn,
    sql_ptr: *const u8,
    sql_len: usize,
    out_val: *mut i64,
) -> i32 {
    if handle.is_null() || out_val.is_null() {
        return -1;
    }
    let sql = read_str(sql_ptr, sql_len);
    match diesel::sql_query(sql).get_result::<ScalarI64>(&mut (*handle).conn) {
        Ok(row) => {
            *out_val = row.val;
            0
        }
        Err(_) => -2,
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_diesel_query_scalar_text(
    handle: *mut DieselConn,
    sql_ptr: *const u8,
    sql_len: usize,
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    if handle.is_null() || out_ptr.is_null() || out_len.is_null() {
        return -1;
    }
    let sql = read_str(sql_ptr, sql_len);
    match diesel::sql_query(sql).get_result::<ScalarText>(&mut (*handle).conn) {
        Ok(row) => {
            write_out(row.val, out_ptr, out_len);
            0
        }
        Err(_) => -2,
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_diesel_kv_init(handle: *mut DieselConn) -> i32 {
    if handle.is_null() {
        return -1;
    }
    match (*handle)
        .conn
        .batch_execute("CREATE TABLE IF NOT EXISTS cp_kv (k TEXT PRIMARY KEY NOT NULL, v TEXT NOT NULL);")
    {
        Ok(()) => 0,
        Err(_) => -2,
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_diesel_kv_put(
    handle: *mut DieselConn,
    k_ptr: *const u8,
    k_len: usize,
    v_ptr: *const u8,
    v_len: usize,
) -> i32 {
    if handle.is_null() {
        return -1;
    }
    let key = read_str(k_ptr, k_len);
    let val = read_str(v_ptr, v_len);
    let row = NewKv { k: key, v: val };
    match diesel::replace_into(cp_kv::table)
        .values(&row)
        .execute(&mut (*handle).conn)
    {
        Ok(_) => 0,
        Err(_) => -2,
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_diesel_kv_get(
    handle: *mut DieselConn,
    k_ptr: *const u8,
    k_len: usize,
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    if handle.is_null() || out_ptr.is_null() || out_len.is_null() {
        return -1;
    }
    let key = read_str(k_ptr, k_len);
    match cp_kv::table
        .filter(cp_kv::k.eq(key))
        .select(cp_kv::v)
        .first::<String>(&mut (*handle).conn)
    {
        Ok(val) => {
            write_out(val, out_ptr, out_len);
            0
        }
        Err(diesel::result::Error::NotFound) => 1,
        Err(_) => -2,
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_diesel_kv_debug_sql(
    k_ptr: *const u8,
    k_len: usize,
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    if out_ptr.is_null() || out_len.is_null() {
        return -1;
    }
    let key = read_str(k_ptr, k_len);
    let query = cp_kv::table.filter(cp_kv::k.eq(key)).select(cp_kv::v);
    let sql = diesel::debug_query::<Sqlite, _>(&query).to_string();
    write_out(sql, out_ptr, out_len);
    0
}

#[no_mangle]
pub unsafe extern "C" fn cp_diesel_free(ptr: *mut u8, len: usize) {
    if !ptr.is_null() && len > 0 {
        let _ = Box::from_raw(slice::from_raw_parts_mut(ptr, len));
    }
}
