use std::fs::File;
use std::path::Path;
use std::ptr;
use std::slice;
use std::sync::Arc;

use parquet::column::writer::ColumnWriter;
use parquet::data_type::ByteArray;
use parquet::file::properties::WriterProperties;
use parquet::file::reader::{FileReader, SerializedFileReader};
use parquet::file::writer::SerializedFileWriter;
use parquet::schema::parser::parse_message_type;
use serde_json::json;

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
pub unsafe extern "C" fn cp_parquet_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_parquet_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "parquet-54.0.0";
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
pub unsafe extern "C" fn cp_parquet_inspect(
    path_ptr: *const u8,
    path_len: usize,
    out_json_ptr: *mut *mut u8,
    out_json_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_json_ptr, out_json_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let path_str = read_utf8(path_ptr, path_len)?;
        if path_str.is_empty() {
            return Err("empty file path".to_string());
        }
        let file = File::open(Path::new(path_str))
            .map_err(|e| format!("failed to open parquet file '{}': {}", path_str, e))?;
        let reader = SerializedFileReader::new(file)
            .map_err(|e| format!("failed to read parquet metadata: {}", e))?;

        let meta = reader.metadata();
        let file_meta = meta.file_metadata();
        let schema_columns: Vec<serde_json::Value> = file_meta
            .schema_descr()
            .columns()
            .iter()
            .map(|col| {
                json!({
                    "name": col.name(),
                    "path": col.path().string(),
                    "physical_type": format!("{:?}", col.physical_type()),
                    "max_def_level": col.max_def_level(),
                    "max_rep_level": col.max_rep_level(),
                })
            })
            .collect();

        let out = json!({
            "version": file_meta.version(),
            "num_rows": file_meta.num_rows(),
            "num_row_groups": meta.num_row_groups(),
            "created_by": file_meta.created_by(),
            "schema_columns": schema_columns,
        });
        serde_json::to_string(&out).map_err(|e| format!("json serialize error: {}", e))
    });

    match result {
        Ok(Ok(json_str)) => {
            write_out_string(json_str, out_json_ptr, out_json_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "parquet panic during inspect".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_parquet_read_json(
    path_ptr: *const u8,
    path_len: usize,
    max_rows: usize,
    out_json_ptr: *mut *mut u8,
    out_json_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_json_ptr, out_json_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let path_str = read_utf8(path_ptr, path_len)?;
        if path_str.is_empty() {
            return Err("empty file path".to_string());
        }
        let file = File::open(Path::new(path_str))
            .map_err(|e| format!("failed to open parquet file '{}': {}", path_str, e))?;
        let reader = SerializedFileReader::new(file)
            .map_err(|e| format!("failed to read parquet file: {}", e))?;

        let iter = reader
            .get_row_iter(None)
            .map_err(|e| format!("failed to create row iterator: {}", e))?;

        let mut rows: Vec<serde_json::Value> = Vec::new();
        for row_res in iter {
            let row = row_res.map_err(|e| format!("failed to read parquet row: {}", e))?;
            rows.push(row.to_json_value());
            if max_rows > 0 && rows.len() >= max_rows {
                break;
            }
        }
        serde_json::to_string(&rows).map_err(|e| format!("json serialize error: {}", e))
    });

    match result {
        Ok(Ok(json_str)) => {
            write_out_string(json_str, out_json_ptr, out_json_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "parquet panic during read_json".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_parquet_write_sample(
    path_ptr: *const u8,
    path_len: usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<(), String> {
        let path_str = read_utf8(path_ptr, path_len)?;
        if path_str.is_empty() {
            return Err("empty file path".to_string());
        }
        let path = Path::new(path_str);
        if let Some(parent) = path.parent() {
            if !parent.as_os_str().is_empty() {
                std::fs::create_dir_all(parent)
                    .map_err(|e| format!("failed to create parent dir: {}", e))?;
            }
        }

        let schema_str = "
            message sample_schema {
                REQUIRED INT64 id;
                REQUIRED BYTE_ARRAY name (UTF8);
                REQUIRED DOUBLE score;
            }
        ";
        let schema = Arc::new(
            parse_message_type(schema_str)
                .map_err(|e| format!("failed to parse parquet schema: {}", e))?,
        );
        let props = Arc::new(WriterProperties::builder().build());
        let file = File::create(path)
            .map_err(|e| format!("failed to create parquet file '{}': {}", path_str, e))?;
        let mut writer = SerializedFileWriter::new(file, schema, props)
            .map_err(|e| format!("failed to create parquet writer: {}", e))?;

        let mut row_group_writer = writer
            .next_row_group()
            .map_err(|e| format!("failed to start row group: {}", e))?;

        let ids: [i64; 3] = [1, 2, 3];
        let names: [ByteArray; 3] = [
            ByteArray::from("alice"),
            ByteArray::from("bob"),
            ByteArray::from("carol"),
        ];
        let scores: [f64; 3] = [98.5, 87.25, 92.0];

        let mut col_idx = 0;
        while let Some(mut col_writer) = row_group_writer
            .next_column()
            .map_err(|e| format!("failed to get next column: {}", e))?
        {
            match (col_idx, col_writer.untyped()) {
                (0, ColumnWriter::Int64ColumnWriter(ref mut typed)) => {
                    typed
                        .write_batch(&ids, None, None)
                        .map_err(|e| format!("failed to write id column: {}", e))?;
                }
                (1, ColumnWriter::ByteArrayColumnWriter(ref mut typed)) => {
                    typed
                        .write_batch(&names, None, None)
                        .map_err(|e| format!("failed to write name column: {}", e))?;
                }
                (2, ColumnWriter::DoubleColumnWriter(ref mut typed)) => {
                    typed
                        .write_batch(&scores, None, None)
                        .map_err(|e| format!("failed to write score column: {}", e))?;
                }
                _ => {
                    return Err(format!("unexpected column writer at index {}", col_idx));
                }
            }
            col_writer
                .close()
                .map_err(|e| format!("failed to close column {}: {}", col_idx, e))?;
            col_idx += 1;
        }

        row_group_writer
            .close()
            .map_err(|e| format!("failed to close row group: {}", e))?;
        writer
            .close()
            .map_err(|e| format!("failed to close parquet writer: {}", e))?;
        Ok(())
    });

    match result {
        Ok(Ok(())) => 0,
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "parquet panic during write_sample".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
