// @cap/wamr — Lightweight C-ABI shim over WebAssembly Micro Runtime (WAMR)
// License: Apache-2.0 WITH LLVM-exception

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <pthread.h>

#include "wasm_export.h"

static pthread_mutex_t g_init_mu = PTHREAD_MUTEX_INITIALIZER;
static bool g_runtime_inited = false;

static void set_err(char *err_buf, size_t err_cap, const char *msg) {
    if (!err_buf || err_cap == 0) return;
    if (!msg) msg = "unknown wamr error";
    size_t n = strlen(msg);
    if (n >= err_cap) n = err_cap - 1;
    memcpy(err_buf, msg, n);
    err_buf[n] = '\0';
}

static bool ensure_runtime_init(char *err_buf, size_t err_cap) {
    pthread_mutex_lock(&g_init_mu);
    if (!g_runtime_inited) {
        RuntimeInitArgs init_args;
        memset(&init_args, 0, sizeof(init_args));
        init_args.mem_alloc_type = Alloc_With_System_Allocator;
        if (!wasm_runtime_full_init(&init_args)) {
            pthread_mutex_unlock(&g_init_mu);
            set_err(err_buf, err_cap, "wasm_runtime_full_init failed");
            return false;
        }
        g_runtime_inited = true;
    }
    pthread_mutex_unlock(&g_init_mu);
    return true;
}

typedef struct {
    uint8_t *wasm_copy;
    uint32_t wasm_len;
    wasm_module_t module;
} CpWamrModule;

typedef struct {
    wasm_module_inst_t inst;
    wasm_exec_env_t env;
} CpWamrInstance;

void cp_wamr_version(const uint8_t **out_ptr, size_t *out_len) {
    static char ver_buf[64];
    uint32_t major = 0, minor = 0, patch = 0;
    wasm_runtime_get_version(&major, &minor, &patch);
    int n = snprintf(ver_buf, sizeof(ver_buf), "wamr-%u.%u.%u", major, minor, patch);
    if (n < 0) n = 0;
    if (out_ptr) *out_ptr = (const uint8_t *)ver_buf;
    if (out_len) *out_len = (size_t)n;
}

uintptr_t cp_wamr_module_load(
    const uint8_t *wasm_bytes,
    size_t wasm_len,
    char *err_buf,
    size_t err_cap
) {
    if (!wasm_bytes || wasm_len == 0) {
        set_err(err_buf, err_cap, "empty wasm buffer");
        return 0;
    }
    if (!ensure_runtime_init(err_buf, err_cap)) {
        return 0;
    }

    CpWamrModule *m = (CpWamrModule *)calloc(1, sizeof(CpWamrModule));
    if (!m) {
        set_err(err_buf, err_cap, "out of memory");
        return 0;
    }
    m->wasm_copy = (uint8_t *)malloc(wasm_len);
    if (!m->wasm_copy) {
        free(m);
        set_err(err_buf, err_cap, "out of memory");
        return 0;
    }
    memcpy(m->wasm_copy, wasm_bytes, wasm_len);
    m->wasm_len = (uint32_t)wasm_len;

    char wamr_err[256] = {0};
    m->module = wasm_runtime_load(m->wasm_copy, m->wasm_len, wamr_err, sizeof(wamr_err));
    if (!m->module) {
        set_err(err_buf, err_cap, wamr_err[0] ? wamr_err : "wasm_runtime_load failed");
        free(m->wasm_copy);
        free(m);
        return 0;
    }
    return (uintptr_t)m;
}

void cp_wamr_module_free(uintptr_t mod_handle) {
    if (!mod_handle) return;
    CpWamrModule *m = (CpWamrModule *)mod_handle;
    if (m->module) wasm_runtime_unload(m->module);
    free(m->wasm_copy);
    free(m);
}

uintptr_t cp_wamr_instantiate(
    uintptr_t mod_handle,
    uint32_t stack_size,
    uint32_t heap_size,
    char *err_buf,
    size_t err_cap
) {
    if (!mod_handle) {
        set_err(err_buf, err_cap, "null module handle");
        return 0;
    }
    CpWamrModule *m = (CpWamrModule *)mod_handle;
    if (stack_size == 0) stack_size = 64 * 1024;
    if (heap_size == 0) heap_size = 64 * 1024;

    char wamr_err[256] = {0};
    wasm_module_inst_t inst = wasm_runtime_instantiate(m->module, stack_size, heap_size, wamr_err, sizeof(wamr_err));
    if (!inst) {
        set_err(err_buf, err_cap, wamr_err[0] ? wamr_err : "wasm_runtime_instantiate failed");
        return 0;
    }
    wasm_exec_env_t env = wasm_runtime_create_exec_env(inst, stack_size);
    if (!env) {
        wasm_runtime_deinstantiate(inst);
        set_err(err_buf, err_cap, "wasm_runtime_create_exec_env failed");
        return 0;
    }

    CpWamrInstance *ci = (CpWamrInstance *)calloc(1, sizeof(CpWamrInstance));
    if (!ci) {
        wasm_runtime_destroy_exec_env(env);
        wasm_runtime_deinstantiate(inst);
        set_err(err_buf, err_cap, "out of memory");
        return 0;
    }
    ci->inst = inst;
    ci->env = env;
    return (uintptr_t)ci;
}

void cp_wamr_instance_free(uintptr_t inst_handle) {
    if (!inst_handle) return;
    CpWamrInstance *ci = (CpWamrInstance *)inst_handle;
    if (ci->env) wasm_runtime_destroy_exec_env(ci->env);
    if (ci->inst) wasm_runtime_deinstantiate(ci->inst);
    free(ci);
}

int32_t cp_wamr_call_i32(
    uintptr_t inst_handle,
    const char *func_name,
    const int32_t *args,
    uint32_t argc,
    int32_t *out_result,
    char *err_buf,
    size_t err_cap
) {
    if (!inst_handle || !func_name || !func_name[0]) {
        set_err(err_buf, err_cap, "invalid instance or function name");
        return -1;
    }
    CpWamrInstance *ci = (CpWamrInstance *)inst_handle;
    wasm_function_inst_t fn = wasm_runtime_lookup_function(ci->inst, func_name);
    if (!fn) {
        set_err(err_buf, err_cap, "exported function not found");
        return -1;
    }
    uint32_t argv[16];
    if (argc > 16) {
        set_err(err_buf, err_cap, "too many arguments (max 16)");
        return -1;
    }
    for (uint32_t i = 0; i < argc; i++) {
        argv[i] = (uint32_t)args[i];
    }
    if (!wasm_runtime_call_wasm(ci->env, fn, argc, argv)) {
        const char *exc = wasm_runtime_get_exception(ci->inst);
        set_err(err_buf, err_cap, exc ? exc : "wasm trap");
        wasm_runtime_clear_exception(ci->inst);
        return -1;
    }
    if (out_result) {
        *out_result = (int32_t)argv[0];
    }
    return 0;
}

int32_t cp_wamr_memory_read(
    uintptr_t inst_handle,
    uint32_t offset,
    uint8_t *dst,
    uint32_t len,
    char *err_buf,
    size_t err_cap
) {
    if (!inst_handle || !dst) {
        set_err(err_buf, err_cap, "invalid handle or dst");
        return -1;
    }
    CpWamrInstance *ci = (CpWamrInstance *)inst_handle;
    if (!wasm_runtime_validate_app_addr(ci->inst, (uint64_t)offset, (uint64_t)len)) {
        set_err(err_buf, err_cap, "wasm memory read out of bounds");
        return -1;
    }
    void *native = wasm_runtime_addr_app_to_native(ci->inst, (uint64_t)offset);
    if (!native) {
        set_err(err_buf, err_cap, "null linear memory");
        return -1;
    }
    memcpy(dst, native, len);
    return 0;
}

int32_t cp_wamr_memory_write(
    uintptr_t inst_handle,
    uint32_t offset,
    const uint8_t *src,
    uint32_t len,
    char *err_buf,
    size_t err_cap
) {
    if (!inst_handle || !src) {
        set_err(err_buf, err_cap, "invalid handle or src");
        return -1;
    }
    CpWamrInstance *ci = (CpWamrInstance *)inst_handle;
    if (!wasm_runtime_validate_app_addr(ci->inst, (uint64_t)offset, (uint64_t)len)) {
        set_err(err_buf, err_cap, "wasm memory write out of bounds");
        return -1;
    }
    void *native = wasm_runtime_addr_app_to_native(ci->inst, (uint64_t)offset);
    if (!native) {
        set_err(err_buf, err_cap, "null linear memory");
        return -1;
    }
    memcpy(native, src, len);
    return 0;
}

int32_t cp_wamr_run_wasi_main(
    const uint8_t *wasm_bytes,
    size_t wasm_len,
    uint32_t stack_size,
    uint32_t heap_size,
    int32_t *out_exit_code,
    char *err_buf,
    size_t err_cap
) {
    uintptr_t mh = cp_wamr_module_load(wasm_bytes, wasm_len, err_buf, err_cap);
    if (!mh) return -1;
    CpWamrModule *m = (CpWamrModule *)mh;
    wasm_runtime_set_wasi_args(m->module, NULL, 0, NULL, 0, NULL, 0, NULL, 0);

    uintptr_t ih = cp_wamr_instantiate(mh, stack_size, heap_size, err_buf, err_cap);
    if (!ih) {
        cp_wamr_module_free(mh);
        return -1;
    }
    CpWamrInstance *ci = (CpWamrInstance *)ih;
    bool ok = wasm_application_execute_main(ci->inst, 0, NULL);
    int32_t rc = 0;
    if (!ok) {
        const char *exc = wasm_runtime_get_exception(ci->inst);
        set_err(err_buf, err_cap, exc ? exc : "wasi _start execution failed");
        rc = -1;
    } else if (out_exit_code) {
        *out_exit_code = (int32_t)wasm_runtime_get_wasi_exit_code(ci->inst);
    }
    cp_wamr_instance_free(ih);
    cp_wamr_module_free(mh);
    return rc;
}
