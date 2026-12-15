// @cap/quickjs — Lightweight C-ABI shim over QuickJS-NG (MIT)
// Supports script & ES module eval, microtask draining (Promise/async), JSON stringify bridge,
// built-in filesystem ESM module loader (./, ../, extension probing, node_modules/package.json),
// virtual modules (addVirtualModule), custom loader/transpiler callback (setModuleLoader),
// memory/stack limits, and wall-clock execution timeout sandboxing.

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <time.h>
#include <sys/stat.h>

#include "quickjs.h"

typedef int32_t (*CpQjsModuleLoaderCb)(
    uintptr_t userdata,
    const uint8_t *name,
    size_t name_len,
    uint8_t **out_code,
    size_t *out_len
);

typedef struct {
    char *name;
    char *code;
    size_t len;
} CpVirtualMod;

typedef struct {
    JSRuntime *rt;
    JSContext *ctx;
    uint64_t timeout_ms;
    uint64_t deadline_ms;
    CpVirtualMod *vmods;
    size_t vmod_count;
    size_t vmod_cap;
    CpQjsModuleLoaderCb custom_loader;
    uintptr_t custom_userdata;
} CpQjsEngine;

static uint64_t now_monotonic_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000ULL);
}

static int cp_qjs_interrupt_handler(JSContext *ctx, void *opaque) {
    (void)ctx;
    CpQjsEngine *eng = (CpQjsEngine *)opaque;
    if (!eng || eng->deadline_ms == 0) return 0;
    return now_monotonic_ms() >= eng->deadline_ms ? 1 : 0;
}

static char *dup_bytes(const char *s, size_t len) {
    char *p = (char *)malloc(len + 1);
    if (!p) return NULL;
    if (len > 0 && s) memcpy(p, s, len);
    p[len] = '\0';
    return p;
}

static bool file_exists_regular(const char *path) {
    struct stat st;
    if (stat(path, &st) != 0) return false;
    return S_ISREG(st.st_mode);
}

static char *read_file_all(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    long sz = ftell(f);
    if (sz < 0) {
        fclose(f);
        return NULL;
    }
    rewind(f);
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[n] = '\0';
    if (out_len) *out_len = n;
    return buf;
}

static CpVirtualMod *find_virtual_mod(CpQjsEngine *eng, const char *name) {
    if (!eng || !name) return NULL;
    for (size_t i = 0; i < eng->vmod_count; i++) {
        if (strcmp(eng->vmods[i].name, name) == 0) {
            return &eng->vmods[i];
        }
    }
    return NULL;
}

/* Normalize a POSIX path by resolving `.` and `..` segments. */
static void normalize_posix_path(const char *in, char *out, size_t out_cap) {
    const char *segs[128];
    size_t seg_lens[128];
    size_t depth = 0;
    bool is_abs = (in[0] == '/');

    const char *p = in;
    while (*p) {
        while (*p == '/') p++;
        if (!*p) break;
        const char *start = p;
        while (*p && *p != '/') p++;
        size_t len = (size_t)(p - start);
        if (len == 1 && start[0] == '.') {
            continue;
        }
        if (len == 2 && start[0] == '.' && start[1] == '.') {
            if (depth > 0 && !(seg_lens[depth - 1] == 2 && segs[depth - 1][0] == '.' && segs[depth - 1][1] == '.')) {
                depth--;
            } else if (!is_abs && depth < 128) {
                segs[depth] = start;
                seg_lens[depth] = len;
                depth++;
            }
            continue;
        }
        if (depth < 128) {
            segs[depth] = start;
            seg_lens[depth] = len;
            depth++;
        }
    }

    size_t pos = 0;
    if (is_abs && pos + 1 < out_cap) {
        out[pos++] = '/';
    }
    for (size_t i = 0; i < depth; i++) {
        if (i > 0 && pos + 1 < out_cap) out[pos++] = '/';
        size_t copy = seg_lens[i];
        if (pos + copy >= out_cap) copy = out_cap - pos - 1;
        memcpy(out + pos, segs[i], copy);
        pos += copy;
    }
    if (pos == 0 && out_cap >= 2) {
        out[pos++] = '.';
    }
    out[pos] = '\0';
}

/* Try exact path, then common JS/TS extensions and index files. */
static bool resolve_fs_candidate(const char *base_path, char *resolved, size_t cap) {
    if (file_exists_regular(base_path)) {
        snprintf(resolved, cap, "%s", base_path);
        return true;
    }
    static const char *exts[] = {
        ".js", ".mjs", ".ts", ".tsx", ".jsx",
        "/index.js", "/index.mjs", "/index.ts", "/index.tsx"
    };
    for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); i++) {
        snprintf(resolved, cap, "%s%s", base_path, exts[i]);
        if (file_exists_regular(resolved)) {
            return true;
        }
    }
    return false;
}

/* Tiny helper to extract a top-level string field ("module" or "main") from package.json. */
static bool extract_pkg_json_field(const char *json, const char *key, char *out, size_t out_cap) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(json, pat);
    if (!p) return false;
    p += strlen(pat);
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != ':') return false;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != '"') return false;
    p++;
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < out_cap) {
        if (*p == '\\' && p[1]) p++;
        out[i++] = *p++;
    }
    out[i] = '\0';
    return i > 0;
}

/* Walk parent dirs from `base_dir` to resolve bare specifier in node_modules/<name>/package.json. */
static bool resolve_node_modules(const char *base_dir, const char *spec, char *resolved, size_t cap) {
    char cur[1024];
    snprintf(cur, sizeof(cur), "%s", base_dir[0] ? base_dir : ".");
    for (int depth = 0; depth < 16; depth++) {
        char pkg_dir[1280];
        snprintf(pkg_dir, sizeof(pkg_dir), "%s/node_modules/%s", cur, spec);
        char pkg_json_path[1408];
        snprintf(pkg_json_path, sizeof(pkg_json_path), "%s/package.json", pkg_dir);
        if (file_exists_regular(pkg_json_path)) {
            size_t jlen = 0;
            char *jtxt = read_file_all(pkg_json_path, &jlen);
            if (jtxt) {
                char entry[256];
                bool ok = extract_pkg_json_field(jtxt, "module", entry, sizeof(entry))
                       || extract_pkg_json_field(jtxt, "main", entry, sizeof(entry));
                free(jtxt);
                if (ok) {
                    char joined[1600];
                    snprintf(joined, sizeof(joined), "%s/%s", pkg_dir, entry);
                    char norm[1600];
                    normalize_posix_path(joined, norm, sizeof(norm));
                    if (resolve_fs_candidate(norm, resolved, cap)) {
                        return true;
                    }
                }
            }
        }
        if (resolve_fs_candidate(pkg_dir, resolved, cap)) {
            return true;
        }
        char *slash = strrchr(cur, '/');
        if (!slash || slash == cur) break;
        *slash = '\0';
    }
    return false;
}

static char *cp_qjs_module_normalize(
    JSContext *ctx,
    const char *base_name,
    const char *name,
    void *opaque
) {
    CpQjsEngine *eng = (CpQjsEngine *)opaque;
    if (find_virtual_mod(eng, name) != NULL) {
        return js_strdup(ctx, name);
    }

    char base_dir[1024];
    base_dir[0] = '\0';
    if (base_name && base_name[0] && base_name[0] != '<') {
        const char *slash = strrchr(base_name, '/');
        if (slash) {
            size_t dlen = (size_t)(slash - base_name);
            if (dlen == 0) {
                snprintf(base_dir, sizeof(base_dir), "/");
            } else {
                if (dlen >= sizeof(base_dir)) dlen = sizeof(base_dir) - 1;
                memcpy(base_dir, base_name, dlen);
                base_dir[dlen] = '\0';
            }
        } else {
            snprintf(base_dir, sizeof(base_dir), ".");
        }
    } else {
        snprintf(base_dir, sizeof(base_dir), ".");
    }

    if (name[0] == '/' || (name[0] == '.' && (name[1] == '/' || (name[1] == '.' && name[2] == '/')))) {
        char joined[1536];
        if (name[0] == '/') {
            snprintf(joined, sizeof(joined), "%s", name);
        } else {
            snprintf(joined, sizeof(joined), "%s/%s", base_dir, name);
        }
        char norm[1536];
        normalize_posix_path(joined, norm, sizeof(norm));
        char resolved[1600];
        if (resolve_fs_candidate(norm, resolved, sizeof(resolved))) {
            return js_strdup(ctx, resolved);
        }
        return js_strdup(ctx, norm);
    }

    char nm_resolved[1600];
    if (resolve_node_modules(base_dir, name, nm_resolved, sizeof(nm_resolved))) {
        return js_strdup(ctx, nm_resolved);
    }

    return js_strdup(ctx, name);
}

static JSModuleDef *cp_qjs_module_loader(
    JSContext *ctx,
    const char *module_name,
    void *opaque
) {
    CpQjsEngine *eng = (CpQjsEngine *)opaque;
    const char *src_code = NULL;
    size_t src_len = 0;
    char *owned_buf = NULL;

    /* 1. Virtual module registry (highest priority, e.g. node:test / node:assert) */
    CpVirtualMod *vm = find_virtual_mod(eng, module_name);
    if (vm) {
        src_code = vm->code;
        src_len = vm->len;
    }

    /* 2. Custom module loader / transpiler callback (e.g. .ts/.tsx -> @cap/swc) */
    if (!src_code && eng && eng->custom_loader) {
        uint8_t *cb_buf = NULL;
        size_t cb_len = 0;
        int32_t rc = eng->custom_loader(
            eng->custom_userdata,
            (const uint8_t *)module_name,
            strlen(module_name),
            &cb_buf,
            &cb_len
        );
        if (rc == 0 && cb_buf) {
            owned_buf = (char *)cb_buf;
            src_code = owned_buf;
            src_len = cb_len;
        }
    }

    /* 3. Default local filesystem ESM loader */
    if (!src_code) {
        owned_buf = read_file_all(module_name, &src_len);
        if (!owned_buf) {
            JS_ThrowReferenceError(ctx, "could not load module '%s'", module_name);
            return NULL;
        }
        src_code = owned_buf;
    }

    JSValue func_val = JS_Eval(
        ctx,
        src_code,
        src_len,
        module_name,
        JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY
    );
    if (owned_buf) free(owned_buf);

    if (JS_IsException(func_val)) {
        return NULL;
    }
    JSModuleDef *m = (JSModuleDef *)JS_VALUE_GET_PTR(func_val);
    JS_FreeValue(ctx, func_val);
    return m;
}

static void write_err(const char *msg, uint8_t **out_err_ptr, size_t *out_err_len) {
    if (!out_err_ptr || !out_err_len) return;
    if (!msg) msg = "unknown quickjs error";
    size_t len = strlen(msg);
    char *p = dup_bytes(msg, len);
    *out_err_ptr = (uint8_t *)p;
    *out_err_len = p ? len : 0;
}

static void format_js_error_value(JSContext *ctx, JSValue exc, uint8_t **out_err_ptr, size_t *out_err_len) {
    const char *msg = JS_ToCString(ctx, exc);
    if (msg) {
        JSValue stack = JS_GetPropertyStr(ctx, exc, "stack");
        if (!JS_IsUndefined(stack) && !JS_IsNull(stack)) {
            const char *st = JS_ToCString(ctx, stack);
            if (st && st[0]) {
                size_t total = strlen(msg) + strlen(st) + 2;
                char *buf = (char *)malloc(total + 1);
                if (buf) {
                    int n = snprintf(buf, total + 1, "%s\n%s", msg, st);
                    if (out_err_ptr) *out_err_ptr = (uint8_t *)buf;
                    if (out_err_len) *out_err_len = (n > 0) ? (size_t)n : 0;
                }
                JS_FreeCString(ctx, st);
                JS_FreeValue(ctx, stack);
                JS_FreeCString(ctx, msg);
                return;
            }
            if (st) JS_FreeCString(ctx, st);
        }
        JS_FreeValue(ctx, stack);
        write_err(msg, out_err_ptr, out_err_len);
        JS_FreeCString(ctx, msg);
    } else {
        write_err("JavaScript exception", out_err_ptr, out_err_len);
    }
}

static void capture_exception(JSContext *ctx, uint8_t **out_err_ptr, size_t *out_err_len) {
    JSValue exc = JS_GetException(ctx);
    format_js_error_value(ctx, exc, out_err_ptr, out_err_len);
    JS_FreeValue(ctx, exc);
}

static int drain_jobs(JSRuntime *rt, JSContext *ctx, uint8_t **out_err_ptr, size_t *out_err_len) {
    JSContext *ctx1 = NULL;
    for (;;) {
        int err = JS_ExecutePendingJob(rt, &ctx1);
        if (err < 0) {
            capture_exception(ctx1 ? ctx1 : ctx, out_err_ptr, out_err_len);
            return -1;
        }
        if (err == 0) break;
    }
    return 0;
}

void cp_qjs_version(const uint8_t **out_ptr, size_t *out_len) {
    const char *v = JS_GetVersion();
    if (!v) v = "quickjs-ng";
    if (out_ptr) *out_ptr = (const uint8_t *)v;
    if (out_len) *out_len = strlen(v);
}

uint8_t *cp_qjs_alloc(size_t size) {
    uint8_t *p = (uint8_t *)malloc(size + 1);
    if (p) p[size] = '\0';
    return p;
}

void cp_qjs_free_str(uintptr_t ptr) {
    if (ptr != 0) free((void *)ptr);
}

uintptr_t cp_qjs_new(size_t memory_limit_bytes, size_t max_stack_bytes) {
    JSRuntime *rt = JS_NewRuntime();
    if (!rt) return 0;
    if (memory_limit_bytes > 0) {
        JS_SetMemoryLimit(rt, memory_limit_bytes);
    }
    if (max_stack_bytes > 0) {
        JS_SetMaxStackSize(rt, max_stack_bytes);
    }
    JSContext *ctx = JS_NewContext(rt);
    if (!ctx) {
        JS_FreeRuntime(rt);
        return 0;
    }
    CpQjsEngine *eng = (CpQjsEngine *)calloc(1, sizeof(CpQjsEngine));
    if (!eng) {
        JS_FreeContext(ctx);
        JS_FreeRuntime(rt);
        return 0;
    }
    eng->rt = rt;
    eng->ctx = ctx;
    JS_SetContextOpaque(ctx, eng);
    JS_SetInterruptHandler(rt, cp_qjs_interrupt_handler, eng);
    JS_SetModuleLoaderFunc(rt, cp_qjs_module_normalize, cp_qjs_module_loader, eng);
    return (uintptr_t)eng;
}

void cp_qjs_free(uintptr_t handle) {
    if (!handle) return;
    CpQjsEngine *eng = (CpQjsEngine *)handle;
    if (eng->ctx) JS_FreeContext(eng->ctx);
    if (eng->rt) JS_FreeRuntime(eng->rt);
    for (size_t i = 0; i < eng->vmod_count; i++) {
        free(eng->vmods[i].name);
        free(eng->vmods[i].code);
    }
    free(eng->vmods);
    free(eng);
}

void cp_qjs_set_timeout_ms(uintptr_t handle, uint64_t timeout_ms) {
    if (!handle) return;
    CpQjsEngine *eng = (CpQjsEngine *)handle;
    eng->timeout_ms = timeout_ms;
}

void cp_qjs_run_gc(uintptr_t handle) {
    if (!handle) return;
    CpQjsEngine *eng = (CpQjsEngine *)handle;
    JS_RunGC(eng->rt);
}

int32_t cp_qjs_add_virtual_module(
    uintptr_t handle,
    const char *name,
    const uint8_t *code,
    size_t code_len
) {
    if (!handle || !name || !name[0]) return -1;
    CpQjsEngine *eng = (CpQjsEngine *)handle;
    char *code_copy = dup_bytes(code ? (const char *)code : "", code_len);
    if (!code_copy) return -1;

    CpVirtualMod *existing = find_virtual_mod(eng, name);
    if (existing) {
        free(existing->code);
        existing->code = code_copy;
        existing->len = code_len;
        return 0;
    }

    if (eng->vmod_count == eng->vmod_cap) {
        size_t new_cap = (eng->vmod_cap == 0) ? 8 : eng->vmod_cap * 2;
        CpVirtualMod *nv = (CpVirtualMod *)realloc(eng->vmods, new_cap * sizeof(CpVirtualMod));
        if (!nv) {
            free(code_copy);
            return -1;
        }
        eng->vmods = nv;
        eng->vmod_cap = new_cap;
    }
    char *name_copy = dup_bytes(name, strlen(name));
    if (!name_copy) {
        free(code_copy);
        return -1;
    }
    eng->vmods[eng->vmod_count].name = name_copy;
    eng->vmods[eng->vmod_count].code = code_copy;
    eng->vmods[eng->vmod_count].len = code_len;
    eng->vmod_count++;
    return 0;
}

void cp_qjs_set_module_loader(
    uintptr_t handle,
    CpQjsModuleLoaderCb cb,
    uintptr_t userdata
) {
    if (!handle) return;
    CpQjsEngine *eng = (CpQjsEngine *)handle;
    eng->custom_loader = cb;
    eng->custom_userdata = userdata;
}

int32_t cp_qjs_set_global_str(
    uintptr_t handle,
    const char *key,
    const uint8_t *val,
    size_t val_len
) {
    if (!handle || !key || !key[0]) return -1;
    CpQjsEngine *eng = (CpQjsEngine *)handle;
    JSValue global = JS_GetGlobalObject(eng->ctx);
    JSValue js_val = JS_NewStringLen(eng->ctx, val ? (const char *)val : "", val_len);
    int rc = JS_SetPropertyStr(eng->ctx, global, key, js_val);
    JS_FreeValue(eng->ctx, global);
    return rc >= 0 ? 0 : -1;
}

static JSValue js_cap_read_file_sync(JSContext *ctx, JSValue this_val, int argc, JSValue *argv) {
    (void)this_val;
    if (argc < 1) return JS_NULL;
    const char *path = JS_ToCString(ctx, argv[0]);
    if (!path) return JS_EXCEPTION;
    if (!file_exists_regular(path)) {
        JS_FreeCString(ctx, path);
        return JS_NULL;
    }

    CpQjsEngine *eng = (CpQjsEngine *)JS_GetContextOpaque(ctx);
    if (eng && eng->custom_loader) {
        uint8_t *cb_buf = NULL;
        size_t cb_len = 0;
        int32_t rc = eng->custom_loader(
            eng->custom_userdata,
            (const uint8_t *)path,
            strlen(path),
            &cb_buf,
            &cb_len
        );
        if (rc == 0 && cb_buf) {
            JS_FreeCString(ctx, path);
            JSValue res = JS_NewStringLen(ctx, (const char *)cb_buf, cb_len);
            free(cb_buf);
            return res;
        }
    }

    size_t len = 0;
    char *buf = read_file_all(path, &len);
    JS_FreeCString(ctx, path);
    if (!buf) return JS_NULL;
    JSValue res = JS_NewStringLen(ctx, buf, len);
    free(buf);
    return res;
}

int32_t cp_qjs_enable_fs_read(uintptr_t handle) {
    if (!handle) return -1;
    CpQjsEngine *eng = (CpQjsEngine *)handle;
    JSValue global = JS_GetGlobalObject(eng->ctx);
    JSValue fn = JS_NewCFunction(eng->ctx, js_cap_read_file_sync, "__cap_read_file_sync", 1);
    int rc = JS_SetPropertyStr(eng->ctx, global, "__cap_read_file_sync", fn);
    JS_FreeValue(eng->ctx, global);
    return rc >= 0 ? 0 : -1;
}

int32_t cp_qjs_eval(
    uintptr_t handle,
    const uint8_t *code,
    size_t code_len,
    const char *filename,
    int32_t is_module,
    int32_t as_json,
    uint8_t **out_val_ptr,
    size_t *out_val_len,
    uint8_t **out_err_ptr,
    size_t *out_err_len
) {
    if (!handle || !code) {
        write_err("invalid quickjs handle or code", out_err_ptr, out_err_len);
        return -1;
    }
    CpQjsEngine *eng = (CpQjsEngine *)handle;
    eng->deadline_ms = (eng->timeout_ms > 0) ? (now_monotonic_ms() + eng->timeout_ms) : 0;

    int flags = is_module ? JS_EVAL_TYPE_MODULE : JS_EVAL_TYPE_GLOBAL;
    const char *fname = (filename && filename[0]) ? filename : "<eval>";
    /* QuickJS JS_Eval strictly requires input[input_len] == '\0'. */
    char *code_z = (char *)malloc(code_len + 1);
    if (!code_z) {
        eng->deadline_ms = 0;
        write_err("out of memory", out_err_ptr, out_err_len);
        return -1;
    }
    if (code_len > 0) memcpy(code_z, code, code_len);
    code_z[code_len] = '\0';

    JSValue val = JS_Eval(eng->ctx, code_z, code_len, fname, flags);
    free(code_z);
    if (JS_IsException(val)) {
        eng->deadline_ms = 0;
        capture_exception(eng->ctx, out_err_ptr, out_err_len);
        JS_FreeValue(eng->ctx, val);
        return -1;
    }

    if (drain_jobs(eng->rt, eng->ctx, out_err_ptr, out_err_len) != 0) {
        eng->deadline_ms = 0;
        JS_FreeValue(eng->ctx, val);
        return -1;
    }
    eng->deadline_ms = 0;

    /* For ES modules, JS_Eval returns a Promise; surface rejected promises as eval errors */
    if (is_module && JS_PromiseState(eng->ctx, val) == JS_PROMISE_REJECTED) {
        JSValue reason = JS_PromiseResult(eng->ctx, val);
        format_js_error_value(eng->ctx, reason, out_err_ptr, out_err_len);
        JS_FreeValue(eng->ctx, reason);
        JS_FreeValue(eng->ctx, val);
        return -1;
    }

    JSValue out_v = val;
    if (as_json) {
        out_v = JS_JSONStringify(eng->ctx, val, JS_UNDEFINED, JS_UNDEFINED);
        JS_FreeValue(eng->ctx, val);
        if (JS_IsException(out_v)) {
            capture_exception(eng->ctx, out_err_ptr, out_err_len);
            JS_FreeValue(eng->ctx, out_v);
            return -1;
        }
    }

    size_t slen = 0;
    const char *s = JS_ToCStringLen(eng->ctx, &slen, out_v);
    if (s) {
        char *copy = dup_bytes(s, slen);
        if (out_val_ptr) *out_val_ptr = (uint8_t *)copy;
        if (out_val_len) *out_val_len = copy ? slen : 0;
        JS_FreeCString(eng->ctx, s);
    } else {
        if (out_val_ptr) *out_val_ptr = NULL;
        if (out_val_len) *out_val_len = 0;
    }
    JS_FreeValue(eng->ctx, out_v);
    return 0;
}
