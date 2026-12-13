use std::slice;
use wasmtime::{Engine, Instance, Module, Store};

pub struct WasmEngine {
    engine: Engine,
}

pub struct WasmModule {
    module: Module,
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
pub unsafe extern "C" fn cp_wasmtime_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    let v = b"wasmtime 51.0.1";
    *out_ptr = v.as_ptr();
    *out_len = v.len();
}

#[no_mangle]
pub unsafe extern "C" fn cp_wasmtime_engine_new() -> *mut WasmEngine {
    Box::into_raw(Box::new(WasmEngine {
        engine: Engine::default(),
    }))
}

#[no_mangle]
pub unsafe extern "C" fn cp_wasmtime_engine_free(engine: *mut WasmEngine) {
    if !engine.is_null() {
        let _ = Box::from_raw(engine);
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_wasmtime_module_compile(
    engine: *mut WasmEngine,
    src_ptr: *const u8,
    src_len: usize,
) -> *mut WasmModule {
    if engine.is_null() || src_ptr.is_null() || src_len == 0 {
        return std::ptr::null_mut();
    }
    let bytes = slice::from_raw_parts(src_ptr, src_len);
    match Module::new(&(*engine).engine, bytes) {
        Ok(module) => Box::into_raw(Box::new(WasmModule { module })),
        Err(_) => std::ptr::null_mut(),
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_wasmtime_module_free(module: *mut WasmModule) {
    if !module.is_null() {
        let _ = Box::from_raw(module);
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_wasmtime_module_exports(
    module: *mut WasmModule,
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    if module.is_null() || out_ptr.is_null() || out_len.is_null() {
        return -1;
    }
    let names: Vec<&str> = (*module).module.exports().map(|e| e.name()).collect();
    write_out(names.join(","), out_ptr, out_len);
    0
}

#[no_mangle]
pub unsafe extern "C" fn cp_wasmtime_call_i32_0(
    engine: *mut WasmEngine,
    module: *mut WasmModule,
    fn_ptr: *const u8,
    fn_len: usize,
    out_res: *mut i32,
) -> i32 {
    if engine.is_null() || module.is_null() || out_res.is_null() {
        return -1;
    }
    let name = read_str(fn_ptr, fn_len);
    let mut store = Store::new(&(*engine).engine, ());
    let instance = match Instance::new(&mut store, &(*module).module, &[]) {
        Ok(i) => i,
        Err(_) => return -2,
    };
    let func = match instance.get_typed_func::<(), i32>(&mut store, name) {
        Ok(f) => f,
        Err(_) => return -3,
    };
    match func.call(&mut store, ()) {
        Ok(val) => {
            *out_res = val;
            0
        }
        Err(_) => -4,
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_wasmtime_call_i32_2(
    engine: *mut WasmEngine,
    module: *mut WasmModule,
    fn_ptr: *const u8,
    fn_len: usize,
    a: i32,
    b: i32,
    out_res: *mut i32,
) -> i32 {
    if engine.is_null() || module.is_null() || out_res.is_null() {
        return -1;
    }
    let name = read_str(fn_ptr, fn_len);
    let mut store = Store::new(&(*engine).engine, ());
    let instance = match Instance::new(&mut store, &(*module).module, &[]) {
        Ok(i) => i,
        Err(_) => return -2,
    };
    let func = match instance.get_typed_func::<(i32, i32), i32>(&mut store, name) {
        Ok(f) => f,
        Err(_) => return -3,
    };
    match func.call(&mut store, (a, b)) {
        Ok(val) => {
            *out_res = val;
            0
        }
        Err(_) => -4,
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_wasmtime_call_i64_1(
    engine: *mut WasmEngine,
    module: *mut WasmModule,
    fn_ptr: *const u8,
    fn_len: usize,
    a: i64,
    out_res: *mut i64,
) -> i32 {
    if engine.is_null() || module.is_null() || out_res.is_null() {
        return -1;
    }
    let name = read_str(fn_ptr, fn_len);
    let mut store = Store::new(&(*engine).engine, ());
    let instance = match Instance::new(&mut store, &(*module).module, &[]) {
        Ok(i) => i,
        Err(_) => return -2,
    };
    let func = match instance.get_typed_func::<i64, i64>(&mut store, name) {
        Ok(f) => f,
        Err(_) => return -3,
    };
    match func.call(&mut store, a) {
        Ok(val) => {
            *out_res = val;
            0
        }
        Err(_) => -4,
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_wasmtime_free(ptr: *mut u8, len: usize) {
    if !ptr.is_null() && len > 0 {
        let _ = Box::from_raw(slice::from_raw_parts_mut(ptr, len));
    }
}
