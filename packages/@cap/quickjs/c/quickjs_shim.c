// @cap/quickjs — Lightweight C-ABI shim over QuickJS-NG (MIT)
// Supports script & ES module eval, microtask draining (Promise/async), JSON stringify bridge,
// memory/stack limits, and wall-clock execution timeout sandboxing.

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <time.h>

#include "quickjs.h"

typedef struct {
    JSRuntime *rt;
    JSContext *ctx;
    uint64_t timeout_ms;
    uint64_t deadline_ms;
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

static void write_err(const char *msg, uint8_t **out_err_ptr, size_t *out_err_len) {
    if (!out_err_ptr || !out_err_len) return;
    if (!msg) msg = "unknown quickjs error";
    size_t len = strlen(msg);
    char *p = dup_bytes(msg, len);
    *out_err_ptr = (uint8_t *)p;
    *out_err_len = p ? len : 0;
}

static void capture_exception(JSContext *ctx, uint8_t **out_err_ptr, size_t *out_err_len) {
    JSValue exc = JS_GetException(ctx);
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
                JS_FreeValue(ctx, exc);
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
    JS_SetInterruptHandler(rt, cp_qjs_interrupt_handler, eng);
    return (uintptr_t)eng;
}

void cp_qjs_free(uintptr_t handle) {
    if (!handle) return;
    CpQjsEngine *eng = (CpQjsEngine *)handle;
    if (eng->ctx) JS_FreeContext(eng->ctx);
    if (eng->rt) JS_FreeRuntime(eng->rt);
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
    JSValue val = JS_Eval(eng->ctx, (const char *)code, code_len, fname, flags);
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
