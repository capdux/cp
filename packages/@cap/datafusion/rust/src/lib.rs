use datafusion::arrow::array::{Int32Array, Int64Array, UInt64Array};
use datafusion::arrow::util::pretty::pretty_format_batches;
use datafusion::prelude::{CsvReadOptions, SessionContext};
use std::slice;
use tokio::runtime::{Builder, Runtime};

pub struct DfSession {
    rt: Runtime,
    ctx: SessionContext,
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
pub unsafe extern "C" fn cp_datafusion_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    let v = b"datafusion 56.0.0";
    *out_ptr = v.as_ptr();
    *out_len = v.len();
}

#[no_mangle]
pub unsafe extern "C" fn cp_datafusion_ctx_new() -> *mut DfSession {
    let rt = match Builder::new_current_thread().enable_all().build() {
        Ok(r) => r,
        Err(_) => return std::ptr::null_mut(),
    };
    let ctx = SessionContext::new();
    Box::into_raw(Box::new(DfSession { rt, ctx }))
}

#[no_mangle]
pub unsafe extern "C" fn cp_datafusion_ctx_free(handle: *mut DfSession) {
    if !handle.is_null() {
        let _ = Box::from_raw(handle);
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_datafusion_sql_explain(
    handle: *mut DfSession,
    sql_ptr: *const u8,
    sql_len: usize,
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    if handle.is_null() || out_ptr.is_null() || out_len.is_null() {
        return -1;
    }
    let sql = read_str(sql_ptr, sql_len);
    let sess = &*handle;
    let res = sess.rt.block_on(async {
        let df = sess.ctx.sql(sql).await?;
        let s = df.logical_plan().display_indent().to_string();
        Ok::<String, datafusion::error::DataFusionError>(s)
    });
    match res {
        Ok(plan) => {
            write_out(plan, out_ptr, out_len);
            0
        }
        Err(_) => -2,
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_datafusion_sql_to_pretty(
    handle: *mut DfSession,
    sql_ptr: *const u8,
    sql_len: usize,
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    if handle.is_null() || out_ptr.is_null() || out_len.is_null() {
        return -1;
    }
    let sql = read_str(sql_ptr, sql_len);
    let sess = &*handle;
    let res = sess.rt.block_on(async {
        let df = sess.ctx.sql(sql).await?;
        let batches = df.collect().await?;
        let formatted = pretty_format_batches(&batches)?;
        Ok::<String, datafusion::error::DataFusionError>(formatted.to_string())
    });
    match res {
        Ok(table) => {
            write_out(table, out_ptr, out_len);
            0
        }
        Err(_) => -2,
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_datafusion_sql_scalar_i64(
    handle: *mut DfSession,
    sql_ptr: *const u8,
    sql_len: usize,
    out_val: *mut i64,
) -> i32 {
    if handle.is_null() || out_val.is_null() {
        return -1;
    }
    let sql = read_str(sql_ptr, sql_len);
    let sess = &*handle;
    let res = sess.rt.block_on(async {
        let df = sess.ctx.sql(sql).await?;
        df.collect().await
    });
    let batches = match res {
        Ok(b) => b,
        Err(_) => return -2,
    };
    for batch in &batches {
        if batch.num_rows() > 0 && batch.num_columns() > 0 {
            let col = batch.column(0);
            if let Some(arr) = col.as_any().downcast_ref::<Int64Array>() {
                *out_val = arr.value(0);
                return 0;
            }
            if let Some(arr) = col.as_any().downcast_ref::<Int32Array>() {
                *out_val = arr.value(0) as i64;
                return 0;
            }
            if let Some(arr) = col.as_any().downcast_ref::<UInt64Array>() {
                *out_val = arr.value(0) as i64;
                return 0;
            }
            return -3;
        }
    }
    -4
}

#[no_mangle]
pub unsafe extern "C" fn cp_datafusion_register_csv(
    handle: *mut DfSession,
    name_ptr: *const u8,
    name_len: usize,
    path_ptr: *const u8,
    path_len: usize,
) -> i32 {
    if handle.is_null() {
        return -1;
    }
    let name = read_str(name_ptr, name_len);
    let path = read_str(path_ptr, path_len);
    let sess = &*handle;
    match sess
        .rt
        .block_on(sess.ctx.register_csv(name, path, CsvReadOptions::new()))
    {
        Ok(()) => 0,
        Err(_) => -2,
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_datafusion_free(ptr: *mut u8, len: usize) {
    if !ptr.is_null() && len > 0 {
        let _ = Box::from_raw(slice::from_raw_parts_mut(ptr, len));
    }
}
