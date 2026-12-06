use std::path::Path;
use std::ptr;
use std::slice;

use oxc_resolver::{ResolveOptions, Resolver};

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
pub unsafe extern "C" fn cp_resolver_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_resolver_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "oxc_resolver-11.25.0";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Resolve a module specifier from a directory using `oxc_resolver::Resolver`.
/// Supports ESM, CJS, `package.json` `exports`, and `.ts`/`.tsx`/`.js`/`.jsx`/`.json` extensions.
/// Thread-safe: pure per-call resolver instance, safe for multi-threaded CP pipelines.
#[no_mangle]
pub unsafe extern "C" fn cp_resolver_resolve(
    dir_ptr: *const u8,
    dir_len: usize,
    specifier_ptr: *const u8,
    specifier_len: usize,
    out_path_ptr: *mut *mut u8,
    out_path_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_path_ptr, out_path_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let dir_str = read_utf8(dir_ptr, dir_len)?;
        let specifier = read_utf8(specifier_ptr, specifier_len)?;

        if dir_str.is_empty() {
            return Err("directory path must not be empty".to_string());
        }
        if specifier.is_empty() {
            return Err("specifier must not be empty".to_string());
        }

        let dir_path = Path::new(dir_str);
        let abs_dir = if dir_path.is_absolute() {
            dir_path.to_path_buf()
        } else {
            std::env::current_dir()
                .map_err(|e| format!("failed to get cwd: {}", e))?
                .join(dir_path)
        };

        let options = ResolveOptions {
            extensions: vec![
                ".ts".into(),
                ".tsx".into(),
                ".js".into(),
                ".jsx".into(),
                ".json".into(),
                ".mjs".into(),
                ".cjs".into(),
            ],
            extension_alias: vec![
                (".js".into(), vec![".ts".into(), ".tsx".into(), ".js".into()]),
                (".jsx".into(), vec![".tsx".into(), ".jsx".into()]),
                (".mjs".into(), vec![".mts".into(), ".mjs".into()]),
                (".cjs".into(), vec![".cts".into(), ".cjs".into()]),
            ],
            condition_names: vec![
                "node".into(),
                "import".into(),
                "require".into(),
                "default".into(),
            ],
            main_fields: vec!["module".into(), "main".into()],
            exports_fields: vec![vec!["exports".into()]],
            ..ResolveOptions::default()
        };

        let resolver = Resolver::new(options);
        let resolution = resolver
            .resolve(&abs_dir, specifier)
            .map_err(|e| format!("resolve error: {}", e))?;

        Ok(resolution.full_path().to_string_lossy().into_owned())
    });

    match result {
        Ok(Ok(resolved)) => {
            write_out_string(resolved, out_path_ptr, out_path_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "oxc_resolver panic during resolve".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
