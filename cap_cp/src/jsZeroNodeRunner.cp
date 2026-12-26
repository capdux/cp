// cap_cp/src/jsZeroNodeRunner.cp
// Pure-CP Strict-RAII Zero-Node JS/TS Test Execution Engine.
// Powered by dynamically loaded @cap/quickjs (QuickJS-NG ES2024) + @cap/swc (Rust TS/TSX/JSX transpiler).
// Provides built-in `node:test`, `node:assert`, `node:assert/strict`, `node:path`, `node:fs`, `node:url`,
// `node:child_process` shims and Web globals so frontend tests run with 0 Node.js dependency.

import std from "std";
import { OwnedBytes } from "cap:col";
import { exists } from "cap:fs";
import { readFileOwned } from "./fastfs.cp";
import {
    ensureQuickJsLoaded,
    ensureSwcLoaded,
    qjsNew,
    qjsFree,
    qjsSetTimeoutMs,
    qjsAllocModuleBuffer,
    qjsAddVirtualModule,
    qjsSetModuleLoader,
    qjsEnableFsRead,
    qjsEval,
    swcTransform,
} from "./_jsFfi.cp";

pub enum ZeroNodeOutcome {
    Passed,
    Failed,
    UnsupportedBuiltin,
    RuntimeUnavailable,
}

fn isTsPath(path: []const u8): bool {
    return std.mem.endsWith(u8, path, ".ts") ||
        std.mem.endsWith(u8, path, ".tsx") ||
        std.mem.endsWith(u8, path, ".mts") ||
        std.mem.endsWith(u8, path, ".cts");
}

fn isJsxPath(path: []const u8): bool {
    return std.mem.endsWith(u8, path, ".jsx") || std.mem.endsWith(u8, path, ".tsx");
}

fn needsSwcTranspile(path: []const u8): bool {
    return isTsPath(path) || isJsxPath(path);
}

fn swcModuleLoaderCb(
    userdata: usize,
    name_ptr: [*]const u8,
    name_len: usize,
    out_code: *([*]u8)?,
    out_len: *usize,
): i32 callconv(.c) {
    * = userdata;
    const mod_name = unsafe { name_ptr[0..name_len] };
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // Handle TS ESM convention where `.js` import resolves to sibling `.ts` / `.tsx`
    let resolved_path = OwnedBytes.init(alloc);
    let actual_path = mod_name;
    if (!exists(mod_name) && std.mem.endsWith(u8, mod_name, ".js") && mod_name.len > 3) {
        const stem = mod_name[0..(mod_name.len - 3)];
        resolved_path.appendSlice(stem) catch return -1;
        resolved_path.appendSlice(".ts") catch return -1;
        if (exists(resolved_path.asSlice())) {
            actual_path = resolved_path.asSlice();
        } else {
            resolved_path.clear();
            resolved_path.appendSlice(stem) catch return -1;
            resolved_path.appendSlice(".tsx") catch return -1;
            if (exists(resolved_path.asSlice())) {
                actual_path = resolved_path.asSlice();
            } else {
                return -1;
            }
        }
    }

    if (!needsSwcTranspile(actual_path)) {
        return -1;
    }

    const src = readFileOwned(alloc, actual_path) catch return -1;
    let out_js = OwnedBytes.init(alloc);
    let out_err = OwnedBytes.init(alloc);
    if (!swcTransform(alloc, src.asSlice(), actual_path, isTsPath(actual_path), isJsxPath(actual_path), &out_js, &out_err)) {
        return -1;
    }

    const buf = qjsAllocModuleBuffer(out_js.asSlice()) ?? return -1;
    out_code.* = buf;
    out_len.* = out_js.asSlice().len;
    return 0;
}

const SHIM_GLOBALS_JS: []const u8 =
    "(function(){\n" ++
    "const g = globalThis;\n" ++
    "const __t0 = Date.now();\n" ++
    "g.__cap_logs = [];\n" ++
    "g.__cap_timers = [];\n" ++
    "let __nextTimerId = 1;\n" ++
    "g.__cap_step_timer = function(){\n" ++
    "  while (g.__cap_timers.length > 0) {\n" ++
    "    g.__cap_timers.sort((a, b) => a.due - b.due || a.id - b.id);\n" ++
    "    const t = g.__cap_timers.shift();\n" ++
    "    if (!t || t.cancelled) continue;\n" ++
    "    try { t.fn(...t.args); } catch (e) { g.__cap_unhandled_err = e; }\n" ++
    "    return true;\n" ++
    "  }\n" ++
    "  return false;\n" ++
    "};\n" ++
    "g.__cap_clear_all_timers = function(){ g.__cap_timers.length = 0; };\n" ++
    "if (!g.setTimeout) {\n" ++
    "  g.setTimeout = function(fn, ms, ...args){\n" ++
    "    const id = __nextTimerId++;\n" ++
    "    const delay = Math.max(0, Number(ms) || 0);\n" ++
    "    const item = { id, fn: typeof fn === 'function' ? fn : () => {}, args, due: Date.now() + delay, cancelled: false };\n" ++
    "    g.__cap_timers.push(item);\n" ++
    "    return id;\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.clearTimeout) {\n" ++
    "  g.clearTimeout = function(id){\n" ++
    "    for (let i = 0; i < g.__cap_timers.length; i++) {\n" ++
    "      if (g.__cap_timers[i].id === id) { g.__cap_timers[i].cancelled = true; g.__cap_timers.splice(i, 1); break; }\n" ++
    "    }\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.setInterval) { g.setInterval = function(fn, ms, ...args){ return g.setTimeout(fn, ms, ...args); }; }\n" ++
    "if (!g.clearInterval) { g.clearInterval = function(id){ g.clearTimeout(id); }; }\n" ++
    "if (!g.queueMicrotask) { g.queueMicrotask = (fn) => Promise.resolve().then(fn); }\n" ++
    "if (!g.performance) { g.performance = { now: () => Date.now() - __t0, timeOrigin: __t0 }; }\n" ++
    "if (!g.console) {\n" ++
    "  const fmt = (a) => typeof a === 'string' ? a : (a instanceof Error ? (a.stack || a.message) : (function(){ try { return JSON.stringify(a); } catch { return String(a); } })());\n" ++
    "  const rec = (lvl) => (...args) => { g.__cap_logs.push('[' + lvl + '] ' + args.map(fmt).join(' ')); };\n" ++
    "  g.console = { log: rec('log'), info: rec('info'), warn: rec('warn'), error: rec('error'), debug: rec('debug'), assert: (c, ...a) => { if (!c) rec('assert')(...a); }, time: () => {}, timeEnd: () => {} };\n" ++
    "}\n" ++
    "if (!g.TextEncoder) {\n" ++
    "  g.TextEncoder = class TextEncoder {\n" ++
    "    encode(str = '') {\n" ++
    "      const s = String(str);\n" ++
    "      const out = [];\n" ++
    "      for (let i = 0; i < s.length; i++) {\n" ++
    "        let c = s.charCodeAt(i);\n" ++
    "        if (c < 0x80) out.push(c);\n" ++
    "        else if (c < 0x800) out.push(0xc0 | (c >> 6), 0x80 | (c & 0x3f));\n" ++
    "        else if (c >= 0xd800 && c <= 0xdbff && i + 1 < s.length) {\n" ++
    "          const c2 = s.charCodeAt(++i);\n" ++
    "          const cp = 0x10000 + (((c - 0xd800) << 10) | (c2 - 0xdc00));\n" ++
    "          out.push(0xf0 | (cp >> 18), 0x80 | ((cp >> 12) & 0x3f), 0x80 | ((cp >> 6) & 0x3f), 0x80 | (cp & 0x3f));\n" ++
    "        } else out.push(0xe0 | (c >> 12), 0x80 | ((c >> 6) & 0x3f), 0x80 | (c & 0x3f));\n" ++
    "      }\n" ++
    "      return new Uint8Array(out);\n" ++
    "    }\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.TextDecoder) {\n" ++
    "  g.TextDecoder = class TextDecoder {\n" ++
    "    constructor() { this._pending = []; }\n" ++
    "    decode(input, opts = {}) {\n" ++
    "      const stream = Boolean(opts && opts.stream);\n" ++
    "      let raw = [];\n" ++
    "      if (this._pending.length > 0) { raw = this._pending; this._pending = []; }\n" ++
    "      if (input) {\n" ++
    "        const view = input instanceof Uint8Array ? input : (ArrayBuffer.isView(input) ? new Uint8Array(input.buffer, input.byteOffset, input.byteLength) : new Uint8Array(input));\n" ++
    "        for (let j = 0; j < view.length; j++) raw.push(view[j]);\n" ++
    "      }\n" ++
    "      let out = '';\n" ++
    "      let i = 0;\n" ++
    "      while (i < raw.length) {\n" ++
    "        const b0 = raw[i];\n" ++
    "        if (b0 < 0x80) { out += String.fromCharCode(b0); i += 1; }\n" ++
    "        else if ((b0 & 0xe0) === 0xc0) {\n" ++
    "          if (i + 1 >= raw.length) { if (stream) { this._pending = raw.slice(i); break; } out += '\\ufffd'; i += 1; }\n" ++
    "          else { out += String.fromCharCode(((b0 & 0x1f) << 6) | (raw[i + 1] & 0x3f)); i += 2; }\n" ++
    "        } else if ((b0 & 0xf0) === 0xe0) {\n" ++
    "          if (i + 2 >= raw.length) { if (stream) { this._pending = raw.slice(i); break; } out += '\\ufffd'; i += 1; }\n" ++
    "          else { out += String.fromCharCode(((b0 & 0x0f) << 12) | ((raw[i + 1] & 0x3f) << 6) | (raw[i + 2] & 0x3f)); i += 3; }\n" ++
    "        } else if ((b0 & 0xf8) === 0xf0) {\n" ++
    "          if (i + 3 >= raw.length) { if (stream) { this._pending = raw.slice(i); break; } out += '\\ufffd'; i += 1; }\n" ++
    "          else {\n" ++
    "            let cp = ((b0 & 0x07) << 18) | ((raw[i + 1] & 0x3f) << 12) | ((raw[i + 2] & 0x3f) << 6) | (raw[i + 3] & 0x3f);\n" ++
    "            cp -= 0x10000;\n" ++
    "            out += String.fromCharCode(0xd800 + (cp >> 10), 0xdc00 + (cp & 0x3ff));\n" ++
    "            i += 4;\n" ++
    "          }\n" ++
    "        } else { out += '\\ufffd'; i += 1; }\n" ++
    "      }\n" ++
    "      return out;\n" ++
    "    }\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.URLSearchParams) {\n" ++
    "  g.URLSearchParams = class URLSearchParams {\n" ++
    "    constructor(init = '') {\n" ++
    "      this._entries = [];\n" ++
    "      if (typeof init === 'string') {\n" ++
    "        const s = init.startsWith('?') ? init.slice(1) : init;\n" ++
    "        if (s) for (const part of s.split('&')) {\n" ++
    "          const eq = part.indexOf('=');\n" ++
    "          const k = decodeURIComponent((eq >= 0 ? part.slice(0, eq) : part).replace(/\\+/g, ' '));\n" ++
    "          const v = eq >= 0 ? decodeURIComponent(part.slice(eq + 1).replace(/\\+/g, ' ')) : '';\n" ++
    "          this._entries.push([k, v]);\n" ++
    "        }\n" ++
    "      } else if (Array.isArray(init)) {\n" ++
    "        for (const [k, v] of init) this._entries.push([String(k), String(v)]);\n" ++
    "      } else if (init && typeof init === 'object') {\n" ++
    "        for (const k of Object.keys(init)) this._entries.push([k, String(init[k])]);\n" ++
    "      }\n" ++
    "    }\n" ++
    "    append(k, v) { this._entries.push([String(k), String(v)]); }\n" ++
    "    set(k, v) { k = String(k); this.delete(k); this._entries.push([k, String(v)]); }\n" ++
    "    get(k) { const f = this._entries.find(e => e[0] === String(k)); return f ? f[1] : null; }\n" ++
    "    getAll(k) { return this._entries.filter(e => e[0] === String(k)).map(e => e[1]); }\n" ++
    "    has(k) { return this._entries.some(e => e[0] === String(k)); }\n" ++
    "    delete(k) { this._entries = this._entries.filter(e => e[0] !== String(k)); }\n" ++
    "    entries() { return this._entries[Symbol.iterator](); }\n" ++
    "    keys() { return this._entries.map(e => e[0])[Symbol.iterator](); }\n" ++
    "    values() { return this._entries.map(e => e[1])[Symbol.iterator](); }\n" ++
    "    forEach(cb) { for (const [k, v] of this._entries) cb(v, k, this); }\n" ++
    "    [Symbol.iterator]() { return this.entries(); }\n" ++
    "    toString() { return this._entries.map(([k, v]) => encodeURIComponent(k) + '=' + encodeURIComponent(v)).join('&'); }\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.URL) {\n" ++
    "  g.URL = class URL {\n" ++
    "    constructor(input, base) {\n" ++
    "      let raw = String(input);\n" ++
    "      if (base && !/^[a-zA-Z][a-zA-Z0-9+.-]*:/.test(raw)) {\n" ++
    "        const b = new URL(base);\n" ++
    "        if (raw.startsWith('//')) raw = b.protocol + raw;\n" ++
    "        else if (raw.startsWith('/')) raw = b.origin + raw;\n" ++
    "        else raw = b.origin + b.pathname.replace(/[^/]*$/, '') + raw;\n" ++
    "      }\n" ++
    "      const m = raw.match(/^([a-zA-Z][a-zA-Z0-9+.-]*:)\\/\\/([^/?#]*)([^?#]*)(\\?[^#]*)?(#.*)?$/);\n" ++
    "      if (!m) throw new TypeError('Invalid URL: ' + raw);\n" ++
    "      this.protocol = m[1].toLowerCase();\n" ++
    "      this.host = m[2];\n" ++
    "      const col = this.host.lastIndexOf(':');\n" ++
    "      this.hostname = col >= 0 ? this.host.slice(0, col) : this.host;\n" ++
    "      this.port = col >= 0 ? this.host.slice(col + 1) : '';\n" ++
    "      this.pathname = m[3] || '/';\n" ++
    "      this.search = m[4] || '';\n" ++
    "      this.hash = m[5] || '';\n" ++
    "      this.origin = this.protocol + '//' + this.host;\n" ++
    "      this.searchParams = new g.URLSearchParams(this.search);\n" ++
    "    }\n" ++
    "    get href() { const qs = this.searchParams.toString(); return this.origin + this.pathname + (qs ? '?' + qs : '') + this.hash; }\n" ++
    "    toString() { return this.href; }\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.AbortSignal) {\n" ++
    "  g.AbortSignal = class AbortSignal {\n" ++
    "    constructor() { this.aborted = false; this.reason = undefined; this._ls = []; }\n" ++
    "    addEventListener(t, fn) { if (t === 'abort' && typeof fn === 'function') this._ls.push(fn); }\n" ++
    "    removeEventListener(t, fn) { if (t === 'abort') this._ls = this._ls.filter(x => x !== fn); }\n" ++
    "    throwIfAborted() { if (this.aborted) throw this.reason; }\n" ++
    "    _abort(reason) {\n" ++
    "      if (this.aborted) return;\n" ++
    "      this.aborted = true;\n" ++
    "      this.reason = reason !== undefined ? reason : new Error('The operation was aborted');\n" ++
    "      for (const fn of [...this._ls]) { try { fn({ type: 'abort', target: this }); } catch {} }\n" ++
    "    }\n" ++
    "    static abort(reason) { const s = new AbortSignal(); s._abort(reason); return s; }\n" ++
    "    static timeout(ms) { const s = new AbortSignal(); g.setTimeout(() => s._abort(new Error('TimeoutError')), ms); return s; }\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.AbortController) {\n" ++
    "  g.AbortController = class AbortController {\n" ++
    "    constructor() { this.signal = new g.AbortSignal(); }\n" ++
    "    abort(reason) { this.signal._abort(reason); }\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.Headers) {\n" ++
    "  g.Headers = class Headers {\n" ++
    "    constructor(init) {\n" ++
    "      this._m = new Map();\n" ++
    "      if (init instanceof Headers) init.forEach((v, k) => this.set(k, v));\n" ++
    "      else if (Array.isArray(init)) for (const [k, v] of init) this.append(k, v);\n" ++
    "      else if (init && typeof init === 'object') for (const k of Object.keys(init)) this.set(k, init[k]);\n" ++
    "    }\n" ++
    "    get(k) { const v = this._m.get(String(k).toLowerCase()); return v === undefined ? null : v; }\n" ++
    "    set(k, v) { this._m.set(String(k).toLowerCase(), String(v)); }\n" ++
    "    append(k, v) { const lk = String(k).toLowerCase(); const cur = this._m.get(lk); this._m.set(lk, cur ? cur + ', ' + String(v) : String(v)); }\n" ++
    "    has(k) { return this._m.has(String(k).toLowerCase()); }\n" ++
    "    delete(k) { this._m.delete(String(k).toLowerCase()); }\n" ++
    "    entries() { return this._m.entries(); }\n" ++
    "    keys() { return this._m.keys(); }\n" ++
    "    values() { return this._m.values(); }\n" ++
    "    forEach(cb) { for (const [k, v] of this._m.entries()) cb(v, k, this); }\n" ++
    "    [Symbol.iterator]() { return this._m.entries(); }\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.ReadableStream) {\n" ++
    "  g.ReadableStream = class ReadableStream {\n" ++
    "    constructor(src = {}) {\n" ++
    "      this._src = src; this._q = []; this._waiters = []; this._closed = false; this._errored = false; this._err = null; this.locked = false;\n" ++
    "      const ctrl = {\n" ++
    "        enqueue: (chunk) => {\n" ++
    "          if (this._waiters.length > 0) { const w = this._waiters.shift(); w.resolve({ value: chunk, done: false }); }\n" ++
    "          else this._q.push(chunk);\n" ++
    "        },\n" ++
    "        close: () => {\n" ++
    "          this._closed = true;\n" ++
    "          while (this._waiters.length > 0) { const w = this._waiters.shift(); w.resolve({ value: undefined, done: true }); }\n" ++
    "        },\n" ++
    "        error: (e) => {\n" ++
    "          this._errored = true; this._err = e;\n" ++
    "          while (this._waiters.length > 0) { const w = this._waiters.shift(); w.reject(e); }\n" ++
    "        }\n" ++
    "      };\n" ++
    "      this._ctrl = ctrl;\n" ++
    "      if (typeof src.start === 'function') { try { src.start(ctrl); } catch (e) { ctrl.error(e); } }\n" ++
    "    }\n" ++
    "    getReader() {\n" ++
    "      this.locked = true;\n" ++
    "      const self = this;\n" ++
    "      return {\n" ++
    "        read() {\n" ++
    "          if (self._q.length > 0) return Promise.resolve({ value: self._q.shift(), done: false });\n" ++
    "          if (self._errored) return Promise.reject(self._err);\n" ++
    "          if (self._closed) return Promise.resolve({ value: undefined, done: true });\n" ++
    "          if (typeof self._src.pull === 'function') {\n" ++
    "            try {\n" ++
    "              const r = self._src.pull(self._ctrl);\n" ++
    "              if (self._q.length > 0) return Promise.resolve({ value: self._q.shift(), done: false });\n" ++
    "              if (self._closed) return Promise.resolve({ value: undefined, done: true });\n" ++
    "              if (r && typeof r.then === 'function') return r.then(() => this.read());\n" ++
    "            } catch (e) { return Promise.reject(e); }\n" ++
    "          }\n" ++
    "          return new Promise((resolve, reject) => self._waiters.push({ resolve, reject }));\n" ++
    "        },\n" ++
    "        cancel(reason) { self._closed = true; if (typeof self._src.cancel === 'function') self._src.cancel(reason); return Promise.resolve(); },\n" ++
    "        releaseLock() { self.locked = false; }\n" ++
    "      };\n" ++
    "    }\n" ++
    "    async *[Symbol.asyncIterator]() {\n" ++
    "      const r = this.getReader();\n" ++
    "      try { while (true) { const { value, done } = await r.read(); if (done) break; yield value; } } finally { r.releaseLock(); }\n" ++
    "    }\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.Request) {\n" ++
    "  g.Request = class Request {\n" ++
    "    constructor(input, init = {}) {\n" ++
    "      if (input instanceof Request) {\n" ++
    "        this.url = input.url; this.method = init.method || input.method; this.headers = new g.Headers(init.headers || input.headers); this._body = init.body !== undefined ? init.body : input._body;\n" ++
    "      } else {\n" ++
    "        this.url = String(input); this.method = (init.method || 'GET').toUpperCase(); this.headers = new g.Headers(init.headers); this._body = init.body !== undefined ? init.body : null;\n" ++
    "      }\n" ++
    "    }\n" ++
    "    async text() { return this._body == null ? '' : (typeof this._body === 'string' ? this._body : new g.TextDecoder().decode(this._body)); }\n" ++
    "    async json() { return JSON.parse(await this.text()); }\n" ++
    "    clone() { return new Request(this.url, { method: this.method, headers: this.headers, body: this._body }); }\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.Response) {\n" ++
    "  g.Response = class Response {\n" ++
    "    constructor(body = null, init = {}) {\n" ++
    "      this._raw = body;\n" ++
    "      this.status = init.status !== undefined ? init.status : 200;\n" ++
    "      this.statusText = init.statusText || (this.status === 200 ? 'OK' : '');\n" ++
    "      this.ok = this.status >= 200 && this.status < 300;\n" ++
    "      this.headers = new g.Headers(init.headers);\n" ++
    "      this.bodyUsed = false;\n" ++
    "      this.body = body instanceof g.ReadableStream ? body : (body == null ? null : new g.ReadableStream({ start(c) { c.enqueue(typeof body === 'string' ? new g.TextEncoder().encode(body) : body); c.close(); } }));\n" ++
    "    }\n" ++
    "    async text() {\n" ++
    "      this.bodyUsed = true;\n" ++
    "      if (this._raw == null) return '';\n" ++
    "      if (typeof this._raw === 'string') return this._raw;\n" ++
    "      if (this._raw instanceof g.ReadableStream) {\n" ++
    "        const dec = new g.TextDecoder(); let out = '';\n" ++
    "        for await (const ch of this._raw) out += typeof ch === 'string' ? ch : dec.decode(ch);\n" ++
    "        return out;\n" ++
    "      }\n" ++
    "      return new g.TextDecoder().decode(this._raw);\n" ++
    "    }\n" ++
    "    async json() { return JSON.parse(await this.text()); }\n" ++
    "    async arrayBuffer() { const t = await this.text(); return new g.TextEncoder().encode(t).buffer; }\n" ++
    "    clone() { return new Response(this._raw, { status: this.status, statusText: this.statusText, headers: this.headers }); }\n" ++
    "    static json(data, init = {}) {\n" ++
    "      const h = new g.Headers(init.headers); if (!h.has('content-type')) h.set('content-type', 'application/json');\n" ++
    "      return new Response(JSON.stringify(data), { ...init, headers: h });\n" ++
    "    }\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.structuredClone) {\n" ++
    "  g.structuredClone = function structuredClone(val, seen = new WeakMap()) {\n" ++
    "    if (val === null || typeof val !== 'object') return val;\n" ++
    "    if (seen.has(val)) return seen.get(val);\n" ++
    "    if (val instanceof Date) return new Date(val.getTime());\n" ++
    "    if (val instanceof RegExp) return new RegExp(val.source, val.flags);\n" ++
    "    if (ArrayBuffer.isView(val)) return new val.constructor(val.buffer.slice(val.byteOffset, val.byteOffset + val.byteLength));\n" ++
    "    if (val instanceof ArrayBuffer) return val.slice(0);\n" ++
    "    if (val instanceof Map) { const m = new Map(); seen.set(val, m); for (const [k, v] of val) m.set(structuredClone(k, seen), structuredClone(v, seen)); return m; }\n" ++
    "    if (val instanceof Set) { const s = new Set(); seen.set(val, s); for (const v of val) s.add(structuredClone(v, seen)); return s; }\n" ++
    "    if (Array.isArray(val)) { const a = []; seen.set(val, a); for (let i = 0; i < val.length; i++) a[i] = structuredClone(val[i], seen); return a; }\n" ++
    "    const o = {}; seen.set(val, o); for (const k of Object.keys(val)) o[k] = structuredClone(val[k], seen); return o;\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.btoa) {\n" ++
    "  const B64 = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';\n" ++
    "  g.btoa = function(s) {\n" ++
    "    s = String(s); let o = '';\n" ++
    "    for (let i = 0; i < s.length; i += 3) {\n" ++
    "      const a = s.charCodeAt(i), b = i + 1 < s.length ? s.charCodeAt(i + 1) : 0, c = i + 2 < s.length ? s.charCodeAt(i + 2) : 0;\n" ++
    "      const n = (a << 16) | (b << 8) | c;\n" ++
    "      o += B64[(n >> 18) & 63] + B64[(n >> 12) & 63] + (i + 1 < s.length ? B64[(n >> 6) & 63] : '=') + (i + 2 < s.length ? B64[n & 63] : '=');\n" ++
    "    }\n" ++
    "    return o;\n" ++
    "  };\n" ++
    "  g.atob = function(s) {\n" ++
    "    s = String(s).replace(/=+$/, ''); let o = '';\n" ++
    "    for (let i = 0; i < s.length; i += 4) {\n" ++
    "      const a = B64.indexOf(s[i]), b = B64.indexOf(s[i + 1]), c = i + 2 < s.length ? B64.indexOf(s[i + 2]) : 0, d = i + 3 < s.length ? B64.indexOf(s[i + 3]) : 0;\n" ++
    "      const n = (a << 18) | (b << 12) | (c << 6) | d;\n" ++
    "      o += String.fromCharCode((n >> 16) & 255);\n" ++
    "      if (i + 2 < s.length) o += String.fromCharCode((n >> 8) & 255);\n" ++
    "      if (i + 3 < s.length) o += String.fromCharCode(n & 255);\n" ++
    "    }\n" ++
    "    return o;\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.crypto) {\n" ++
    "  g.crypto = {\n" ++
    "    getRandomValues(arr) { for (let i = 0; i < arr.length; i++) arr[i] = (Math.random() * 256) | 0; return arr; },\n" ++
    "    randomUUID() {\n" ++
    "      const b = new Uint8Array(16); g.crypto.getRandomValues(b);\n" ++
    "      b[6] = (b[6] & 0x0f) | 0x40; b[8] = (b[8] & 0x3f) | 0x80;\n" ++
    "      const h = Array.from(b, x => x.toString(16).padStart(2, '0')).join('');\n" ++
    "      return h.slice(0,8)+'-'+h.slice(8,12)+'-'+h.slice(12,16)+'-'+h.slice(16,20)+'-'+h.slice(20);\n" ++
    "    }\n" ++
    "  };\n" ++
    "}\n" ++
    "if (!g.process) {\n" ++
    "  g.process = { env: {}, argv: ['cap'], platform: 'linux', arch: 'x64', version: 'v22.0.0-cap-qjs', versions: { node: '22.0.0', quickjs: '0.18.0' }, cwd: () => '.', nextTick: (fn, ...a) => Promise.resolve().then(() => fn(...a)) };\n" ++
    "}\n" ++
    "if (!g.Buffer) {\n" ++
    "  class CapBuffer extends Uint8Array {\n" ++
    "    static from(v, enc = 'utf8') {\n" ++
    "      if (typeof v === 'string') {\n" ++
    "        if (enc === 'base64') { const s = g.atob(v); const u = new CapBuffer(s.length); for (let i = 0; i < s.length; i++) u[i] = s.charCodeAt(i); return u; }\n" ++
    "        if (enc === 'hex') { const u = new CapBuffer(v.length >> 1); for (let i = 0; i < u.length; i++) u[i] = parseInt(v.slice(i * 2, i * 2 + 2), 16); return u; }\n" ++
    "        return new CapBuffer(new g.TextEncoder().encode(v));\n" ++
    "      }\n" ++
    "      return new CapBuffer(v);\n" ++
    "    }\n" ++
    "    static alloc(n, fill = 0) { const u = new CapBuffer(n); if (fill) u.fill(fill); return u; }\n" ++
    "    static isBuffer(x) { return x instanceof CapBuffer || x instanceof Uint8Array; }\n" ++
    "    static concat(list) { let t = 0; for (const b of list) t += b.length; const o = new CapBuffer(t); let off = 0; for (const b of list) { o.set(b, off); off += b.length; } return o; }\n" ++
    "    toString(enc = 'utf8') {\n" ++
    "      if (enc === 'hex') return Array.from(this, x => x.toString(16).padStart(2, '0')).join('');\n" ++
    "      if (enc === 'base64') { let s = ''; for (let i = 0; i < this.length; i++) s += String.fromCharCode(this[i]); return g.btoa(s); }\n" ++
    "      return new g.TextDecoder().decode(this);\n" ++
    "    }\n" ++
    "  }\n" ++
    "  g.Buffer = CapBuffer;\n" ++
    "}\n" ++
    "})();\n";

const VMOD_NODE_ASSERT_COMMON_JS: []const u8 =
    "export class AssertionError extends Error {\n" ++
    "  constructor(opts = {}) {\n" ++
    "    const msg = opts.message || ('Assertion failed: ' + (opts.operator || 'assert') + ' actual=' + safeStr(opts.actual) + ' expected=' + safeStr(opts.expected));\n" ++
    "    super(msg);\n" ++
    "    this.name = 'AssertionError';\n" ++
    "    this.actual = opts.actual;\n" ++
    "    this.expected = opts.expected;\n" ++
    "    this.operator = opts.operator || 'assert';\n" ++
    "  }\n" ++
    "}\n" ++
    "function safeStr(v) {\n" ++
    "  try { return typeof v === 'string' ? JSON.stringify(v) : (v instanceof Error ? v.message : JSON.stringify(v)); } catch { return String(v); }\n" ++
    "}\n" ++
    "function deepEq(a, b, strict, seen = new Map()) {\n" ++
    "  if (strict ? Object.is(a, b) : a == b) return true;\n" ++
    "  if (a === null || b === null || typeof a !== 'object' || typeof b !== 'object') return false;\n" ++
    "  if (seen.get(a) === b) return true;\n" ++
    "  seen.set(a, b);\n" ++
    "  if (strict && Object.getPrototypeOf(a) !== Object.getPrototypeOf(b)) return false;\n" ++
    "  if (a instanceof Date && b instanceof Date) return Object.is(a.getTime(), b.getTime());\n" ++
    "  if (a instanceof RegExp && b instanceof RegExp) return a.source === b.source && a.flags === b.flags;\n" ++
    "  if (ArrayBuffer.isView(a) && ArrayBuffer.isView(b)) {\n" ++
    "    if (a.byteLength !== b.byteLength) return false;\n" ++
    "    const ua = new Uint8Array(a.buffer, a.byteOffset, a.byteLength);\n" ++
    "    const ub = new Uint8Array(b.buffer, b.byteOffset, b.byteLength);\n" ++
    "    for (let i = 0; i < ua.length; i++) if (ua[i] !== ub[i]) return false;\n" ++
    "    return true;\n" ++
    "  }\n" ++
    "  if (a instanceof Map && b instanceof Map) {\n" ++
    "    if (a.size !== b.size) return false;\n" ++
    "    for (const [k, v] of a) if (!b.has(k) || !deepEq(v, b.get(k), strict, seen)) return false;\n" ++
    "    return true;\n" ++
    "  }\n" ++
    "  if (a instanceof Set && b instanceof Set) {\n" ++
    "    if (a.size !== b.size) return false;\n" ++
    "    for (const v of a) if (!b.has(v)) return false;\n" ++
    "    return true;\n" ++
    "  }\n" ++
    "  if (Array.isArray(a) !== Array.isArray(b)) return false;\n" ++
    "  if (Array.isArray(a)) {\n" ++
    "    if (a.length !== b.length) return false;\n" ++
    "    for (let i = 0; i < a.length; i++) if (!deepEq(a[i], b[i], strict, seen)) return false;\n" ++
    "    return true;\n" ++
    "  }\n" ++
    "  const ka = Object.keys(a), kb = Object.keys(b);\n" ++
    "  if (ka.length !== kb.length) return false;\n" ++
    "  for (const k of ka) {\n" ++
    "    if (!Object.prototype.hasOwnProperty.call(b, k)) return false;\n" ++
    "    if (!deepEq(a[k], b[k], strict, seen)) return false;\n" ++
    "  }\n" ++
    "  return true;\n" ++
    "}\n" ++
    "function matchErr(err, expected) {\n" ++
    "  if (!expected) return true;\n" ++
    "  if (expected instanceof RegExp) return expected.test(err && err.message ? err.message : String(err));\n" ++
    "  if (typeof expected === 'function') {\n" ++
    "    if (expected.prototype) { try { if (err instanceof expected) return true; } catch {} }\n" ++
    "    try { return Boolean(expected(err)); } catch { return false; }\n" ++
    "  }\n" ++
    "  if (typeof expected === 'object') {\n" ++
    "    for (const k of Object.keys(expected)) {\n" ++
    "      const exp = expected[k], act = err ? err[k] : undefined;\n" ++
    "      if (exp instanceof RegExp ? !exp.test(String(act)) : act !== exp) return false;\n" ++
    "    }\n" ++
    "    return true;\n" ++
    "  }\n" ++
    "  return true;\n" ++
    "}\n" ++
    "export function ok(val, msg) { if (!val) throw new AssertionError({ actual: val, expected: true, operator: 'ok', message: msg }); }\n" ++
    "export function strictEqual(a, b, msg) { if (!Object.is(a, b)) throw new AssertionError({ actual: a, expected: b, operator: 'strictEqual', message: msg }); }\n" ++
    "export function notStrictEqual(a, b, msg) { if (Object.is(a, b)) throw new AssertionError({ actual: a, expected: b, operator: 'notStrictEqual', message: msg }); }\n" ++
    "export function deepStrictEqual(a, b, msg) { if (!deepEq(a, b, true)) throw new AssertionError({ actual: a, expected: b, operator: 'deepStrictEqual', message: msg }); }\n" ++
    "export function notDeepStrictEqual(a, b, msg) { if (deepEq(a, b, true)) throw new AssertionError({ actual: a, expected: b, operator: 'notDeepStrictEqual', message: msg }); }\n" ++
    "export function throws(fn, errSpec, msg) {\n" ++
    "  let threw = false, caught;\n" ++
    "  try { fn(); } catch (e) { threw = true; caught = e; }\n" ++
    "  if (!threw) throw new AssertionError({ operator: 'throws', message: msg || 'Missing expected exception' });\n" ++
    "  if (errSpec && !matchErr(caught, errSpec)) throw new AssertionError({ actual: caught, expected: errSpec, operator: 'throws', message: msg || ('Exception did not match: ' + caught) });\n" ++
    "}\n" ++
    "export function doesNotThrow(fn, msg) {\n" ++
    "  try { fn(); } catch (e) { throw new AssertionError({ actual: e, operator: 'doesNotThrow', message: msg || ('Got unwanted exception: ' + e) }); }\n" ++
    "}\n" ++
    "export async function rejects(fnOrPromise, errSpec, msg) {\n" ++
    "  let threw = false, caught;\n" ++
    "  try { await (typeof fnOrPromise === 'function' ? fnOrPromise() : fnOrPromise); } catch (e) { threw = true; caught = e; }\n" ++
    "  if (!threw) throw new AssertionError({ operator: 'rejects', message: msg || 'Missing expected rejection' });\n" ++
    "  if (errSpec && !matchErr(caught, errSpec)) throw new AssertionError({ actual: caught, expected: errSpec, operator: 'rejects', message: msg || ('Rejection did not match: ' + caught) });\n" ++
    "}\n" ++
    "export async function doesNotReject(fnOrPromise, msg) {\n" ++
    "  try { await (typeof fnOrPromise === 'function' ? fnOrPromise() : fnOrPromise); } catch (e) { throw new AssertionError({ actual: e, operator: 'doesNotReject', message: msg || ('Got unwanted rejection: ' + e) }); }\n" ++
    "}\n" ++
    "export function match(str, re, msg) { if (!(re instanceof RegExp) || !re.test(String(str))) throw new AssertionError({ actual: str, expected: re, operator: 'match', message: msg }); }\n" ++
    "export function doesNotMatch(str, re, msg) { if (re instanceof RegExp && re.test(String(str))) throw new AssertionError({ actual: str, expected: re, operator: 'doesNotMatch', message: msg }); }\n" ++
    "export function fail(msg) { throw new AssertionError({ operator: 'fail', message: typeof msg === 'string' ? msg : 'Failed' }); }\n" ++
    "export function ifError(v) { if (v !== null && v !== undefined) throw v; }\n";

const VMOD_NODE_ASSERT_STRICT_TAIL_JS: []const u8 =
    "export const equal = strictEqual;\n" ++
    "export const notEqual = notStrictEqual;\n" ++
    "export const deepEqual = deepStrictEqual;\n" ++
    "export const notDeepEqual = notDeepStrictEqual;\n" ++
    "function assert(val, msg) { ok(val, msg); }\n" ++
    "Object.assign(assert, { AssertionError, ok, strictEqual, notStrictEqual, equal, notEqual, deepStrictEqual, notDeepStrictEqual, deepEqual, notDeepEqual, throws, doesNotThrow, rejects, doesNotReject, match, doesNotMatch, fail, ifError, strict: null });\n" ++
    "assert.strict = assert;\n" ++
    "export const strict = assert;\n" ++
    "export default assert;\n";

const VMOD_NODE_ASSERT_LOOSE_TAIL_JS: []const u8 =
    "export function equal(a, b, msg) { if (a != b) throw new AssertionError({ actual: a, expected: b, operator: '==', message: msg }); }\n" ++
    "export function notEqual(a, b, msg) { if (a == b) throw new AssertionError({ actual: a, expected: b, operator: '!=', message: msg }); }\n" ++
    "export function deepEqual(a, b, msg) { if (!deepEq(a, b, false)) throw new AssertionError({ actual: a, expected: b, operator: 'deepEqual', message: msg }); }\n" ++
    "export function notDeepEqual(a, b, msg) { if (deepEq(a, b, false)) throw new AssertionError({ actual: a, expected: b, operator: 'notDeepEqual', message: msg }); }\n" ++
    "function assert(val, msg) { ok(val, msg); }\n" ++
    "const strictApi = Object.assign(function(v, m){ ok(v, m); }, { AssertionError, ok, strictEqual, notStrictEqual, equal: strictEqual, notEqual: notStrictEqual, deepStrictEqual, notDeepStrictEqual, deepEqual: deepStrictEqual, notDeepEqual: notDeepStrictEqual, throws, doesNotThrow, rejects, doesNotReject, match, doesNotMatch, fail, ifError });\n" ++
    "strictApi.strict = strictApi;\n" ++
    "Object.assign(assert, { AssertionError, ok, strictEqual, notStrictEqual, equal, notEqual, deepStrictEqual, notDeepStrictEqual, deepEqual, notDeepEqual, throws, doesNotThrow, rejects, doesNotReject, match, doesNotMatch, fail, ifError, strict: strictApi });\n" ++
    "export const strict = strictApi;\n" ++
    "export default assert;\n";

const VMOD_NODE_TEST_JS: []const u8 =
    "const g = globalThis;\n" ++
    "if (!g.__cap_test_root) {\n" ++
    "  g.__cap_test_root = { name: '', tests: [], suites: [], before: [], after: [], beforeEach: [], afterEach: [], skip: false };\n" ++
    "}\n" ++
    "let currentSuite = g.__cap_test_root;\n" ++
    "function parseArgs(name, optsOrFn, maybeFn) {\n" ++
    "  let n = typeof name === 'string' ? name : '<anonymous>';\n" ++
    "  let opts = {};\n" ++
    "  let fn = null;\n" ++
    "  if (typeof name === 'function') { fn = name; n = name.name || '<anonymous>'; }\n" ++
    "  else if (typeof optsOrFn === 'function') { fn = optsOrFn; }\n" ++
    "  else { opts = optsOrFn || {}; fn = maybeFn || null; }\n" ++
    "  return { name: n, opts, fn };\n" ++
    "}\n" ++
    "export function test(name, optsOrFn, maybeFn) {\n" ++
    "  const a = parseArgs(name, optsOrFn, maybeFn);\n" ++
    "  currentSuite.tests.push({ name: a.name, fn: a.fn, skip: Boolean(a.opts.skip || a.opts.todo), only: Boolean(a.opts.only) });\n" ++
    "}\n" ++
    "test.skip = function(name, optsOrFn, maybeFn) {\n" ++
    "  const a = parseArgs(name, optsOrFn, maybeFn);\n" ++
    "  currentSuite.tests.push({ name: a.name, fn: a.fn, skip: true, only: false });\n" ++
    "};\n" ++
    "test.todo = test.skip;\n" ++
    "test.only = function(name, optsOrFn, maybeFn) {\n" ++
    "  const a = parseArgs(name, optsOrFn, maybeFn);\n" ++
    "  currentSuite.tests.push({ name: a.name, fn: a.fn, skip: false, only: true });\n" ++
    "};\n" ++
    "export const it = test;\n" ++
    "export function describe(name, optsOrFn, maybeFn) {\n" ++
    "  const a = parseArgs(name, optsOrFn, maybeFn);\n" ++
    "  const s = { name: a.name, tests: [], suites: [], before: [], after: [], beforeEach: [], afterEach: [], skip: Boolean(a.opts.skip || a.opts.todo) };\n" ++
    "  currentSuite.suites.push(s);\n" ++
    "  const prev = currentSuite;\n" ++
    "  currentSuite = s;\n" ++
    "  try { if (typeof a.fn === 'function') a.fn(); } finally { currentSuite = prev; }\n" ++
    "}\n" ++
    "describe.skip = function(name, optsOrFn, maybeFn) {\n" ++
    "  const a = parseArgs(name, optsOrFn, maybeFn);\n" ++
    "  currentSuite.suites.push({ name: a.name, tests: [], suites: [], before: [], after: [], beforeEach: [], afterEach: [], skip: true });\n" ++
    "};\n" ++
    "describe.todo = describe.skip;\n" ++
    "describe.only = describe;\n" ++
    "export const suite = describe;\n" ++
    "export function before(fn) { if (typeof fn === 'function') currentSuite.before.push(fn); }\n" ++
    "export function after(fn) { if (typeof fn === 'function') currentSuite.after.push(fn); }\n" ++
    "export function beforeEach(fn) { if (typeof fn === 'function') currentSuite.beforeEach.push(fn); }\n" ++
    "export function afterEach(fn) { if (typeof fn === 'function') currentSuite.afterEach.push(fn); }\n" ++
    "export default test;\n";

const VMOD_NODE_PATH_JS: []const u8 =
    "export const sep = '/';\n" ++
    "export const delimiter = ':';\n" ++
    "export function isAbsolute(p) { return typeof p === 'string' && p.startsWith('/'); }\n" ++
    "export function normalize(p) {\n" ++
    "  if (!p) return '.';\n" ++
    "  const abs = p.startsWith('/');\n" ++
    "  const segs = [];\n" ++
    "  for (const part of p.split('/')) {\n" ++
    "    if (!part || part === '.') continue;\n" ++
    "    if (part === '..') { if (segs.length > 0 && segs[segs.length - 1] !== '..') segs.pop(); else if (!abs) segs.push('..'); }\n" ++
    "    else segs.push(part);\n" ++
    "  }\n" ++
    "  const res = (abs ? '/' : '') + segs.join('/');\n" ++
    "  return res || (abs ? '/' : '.');\n" ++
    "}\n" ++
    "export function join(...parts) { return normalize(parts.filter(Boolean).join('/')); }\n" ++
    "export function resolve(...parts) {\n" ++
    "  let cur = '';\n" ++
    "  for (let i = parts.length - 1; i >= 0; i--) {\n" ++
    "    const p = parts[i]; if (!p) continue;\n" ++
    "    cur = cur ? p + '/' + cur : p;\n" ++
    "    if (p.startsWith('/')) break;\n" ++
    "  }\n" ++
    "  return normalize(cur || '.');\n" ++
    "}\n" ++
    "export function dirname(p) {\n" ++
    "  if (!p) return '.';\n" ++
    "  const s = p.replace(/\\/+$/, '');\n" ++
    "  const idx = s.lastIndexOf('/');\n" ++
    "  if (idx < 0) return '.';\n" ++
    "  return idx === 0 ? '/' : s.slice(0, idx);\n" ++
    "}\n" ++
    "export function basename(p, ext) {\n" ++
    "  const s = String(p).replace(/\\/+$/, '');\n" ++
    "  const idx = s.lastIndexOf('/');\n" ++
    "  let b = idx >= 0 ? s.slice(idx + 1) : s;\n" ++
    "  if (ext && b.endsWith(ext)) b = b.slice(0, -ext.length);\n" ++
    "  return b;\n" ++
    "}\n" ++
    "export function extname(p) {\n" ++
    "  const b = basename(p);\n" ++
    "  const idx = b.lastIndexOf('.');\n" ++
    "  return idx > 0 ? b.slice(idx) : '';\n" ++
    "}\n" ++
    "export const posix = { sep, delimiter, isAbsolute, normalize, join, resolve, dirname, basename, extname };\n" ++
    "export default posix;\n";

const VMOD_NODE_FS_JS: []const u8 =
    "export function existsSync(p) {\n" ++
    "  if (typeof globalThis.__cap_read_file_sync !== 'function') return false;\n" ++
    "  return globalThis.__cap_read_file_sync(String(p)) !== null;\n" ++
    "}\n" ++
    "export function readFileSync(p, opts) {\n" ++
    "  if (typeof globalThis.__cap_read_file_sync !== 'function') throw new Error('CAP_UNSUPPORTED_NODE_BUILTIN:node:fs');\n" ++
    "  const content = globalThis.__cap_read_file_sync(String(p));\n" ++
    "  if (content === null) { const e = new Error('ENOENT: no such file: ' + p); e.code = 'ENOENT'; throw e; }\n" ++
    "  if (opts === undefined || opts === null) return globalThis.Buffer ? globalThis.Buffer.from(content) : new TextEncoder().encode(content);\n" ++
    "  return content;\n" ++
    "}\n" ++
    "export default { existsSync, readFileSync };\n";

const VMOD_NODE_URL_JS: []const u8 =
    "export const URL = globalThis.URL;\n" ++
    "export const URLSearchParams = globalThis.URLSearchParams;\n" ++
    "export function fileURLToPath(u) { const s = String(u); return s.startsWith('file://') ? decodeURIComponent(s.slice(7)) : s; }\n" ++
    "export function pathToFileURL(p) { return new URL('file://' + encodeURI(String(p))); }\n" ++
    "export default { URL, URLSearchParams, fileURLToPath, pathToFileURL };\n";

const VMOD_NODE_CHILD_PROCESS_JS: []const u8 =
    "function unsupported(fn) { throw new Error('CAP_UNSUPPORTED_NODE_BUILTIN:node:child_process.' + fn); }\n" ++
    "export function spawn() { unsupported('spawn'); }\n" ++
    "export function exec() { unsupported('exec'); }\n" ++
    "export function execSync() { unsupported('execSync'); }\n" ++
    "export function spawnSync() { unsupported('spawnSync'); }\n" ++
    "export function fork() { unsupported('fork'); }\n" ++
    "export default { spawn, exec, execSync, spawnSync, fork };\n";

const RUNNER_DRIVER_JS: []const u8 =
    "const g = globalThis;\n" ++
    "const root = g.__cap_test_root || { name: '', tests: [], suites: [], before: [], after: [], beforeEach: [], afterEach: [], skip: false };\n" ++
    "const summary = { passed: 0, failed: 0, skipped: 0, errors: [] };\n" ++
    "async function awaitWithTimers(promiseLike) {\n" ++
    "  if (!promiseLike || typeof promiseLike.then !== 'function') return promiseLike;\n" ++
    "  let settled = false, hasErr = false, res, err;\n" ++
    "  promiseLike.then(v => { settled = true; res = v; }, e => { settled = true; hasErr = true; err = e; });\n" ++
    "  let guard = 0;\n" ++
    "  while (!settled && guard < 4096) {\n" ++
    "    guard++;\n" ++
    "    for (let k = 0; k < 8 && !settled; k++) await Promise.resolve();\n" ++
    "    if (settled) break;\n" ++
    "    if (!g.__cap_step_timer || !g.__cap_step_timer()) break;\n" ++
    "  }\n" ++
    "  if (!settled) return await promiseLike;\n" ++
    "  if (hasErr) throw err;\n" ++
    "  return res;\n" ++
    "}\n" ++
    "function makeCtx(name, subTests) {\n" ++
    "  const afterHooks = [];\n" ++
    "  const ctx = {\n" ++
    "    name,\n" ++
    "    diagnostic() {},\n" ++
    "    skip() { ctx._skipped = true; },\n" ++
    "    after(fn) { if (typeof fn === 'function') afterHooks.push(fn); },\n" ++
    "    _afterHooks: afterHooks,\n" ++
    "    test(subName, optsOrFn, maybeFn) {\n" ++
    "      let fn = typeof optsOrFn === 'function' ? optsOrFn : maybeFn;\n" ++
    "      let opts = typeof optsOrFn === 'object' && optsOrFn ? optsOrFn : {};\n" ++
    "      const p = (async () => {\n" ++
    "        if (opts.skip || opts.todo || !fn) { summary.skipped++; return; }\n" ++
    "        const full = name ? (name + ' > ' + subName) : subName;\n" ++
    "        const childSub = [];\n" ++
    "        const childCtx = makeCtx(full, childSub);\n" ++
    "        try {\n" ++
    "          await awaitWithTimers(fn(childCtx));\n" ++
    "          for (const sp of childSub) await awaitWithTimers(sp);\n" ++
    "          for (const ah of childCtx._afterHooks) await awaitWithTimers(ah());\n" ++
    "          summary.passed++;\n" ++
    "        } catch (err) {\n" ++
    "          summary.failed++;\n" ++
    "          summary.errors.push(full + ': ' + (err && err.message ? err.message + ' ' : '') + (err && err.stack ? err.stack : String(err)));\n" ++
    "        }\n" ++
    "      })();\n" ++
    "      subTests.push(p);\n" ++
    "      return p;\n" ++
    "    }\n" ++
    "  };\n" ++
    "  return ctx;\n" ++
    "}\n" ++
    "async function runSuite(suite, prefix, parentBeforeEach, parentAfterEach) {\n" ++
    "  if (suite.skip) return;\n" ++
    "  const sPrefix = suite.name ? (prefix ? prefix + ' > ' + suite.name : suite.name) : prefix;\n" ++
    "  const be = parentBeforeEach.concat(suite.beforeEach || []);\n" ++
    "  const ae = (suite.afterEach || []).concat(parentAfterEach);\n" ++
    "  for (const h of (suite.before || [])) await awaitWithTimers(h());\n" ++
    "  for (const t of (suite.tests || [])) {\n" ++
    "    if (t.skip || !t.fn) { summary.skipped++; continue; }\n" ++
    "    const full = sPrefix ? (sPrefix + ' > ' + t.name) : t.name;\n" ++
    "    const subTests = [];\n" ++
    "    const ctx = makeCtx(full, subTests);\n" ++
    "    g.__cap_unhandled_err = null;\n" ++
    "    try {\n" ++
    "      for (const h of be) await awaitWithTimers(h());\n" ++
    "      await awaitWithTimers(t.fn(ctx));\n" ++
    "      for (const sp of subTests) await awaitWithTimers(sp);\n" ++
    "      for (const ah of ctx._afterHooks) await awaitWithTimers(ah());\n" ++
    "      for (const h of ae) await awaitWithTimers(h());\n" ++
    "      if (g.__cap_clear_all_timers) g.__cap_clear_all_timers();\n" ++
    "      if (g.__cap_unhandled_err) { const ue = g.__cap_unhandled_err; g.__cap_unhandled_err = null; throw ue; }\n" ++
    "      summary.passed++;\n" ++
    "    } catch (err) {\n" ++
    "      if (g.__cap_clear_all_timers) g.__cap_clear_all_timers();\n" ++
    "      for (const h of ae) { try { await awaitWithTimers(h()); } catch {} }\n" ++
    "      summary.failed++;\n" ++
    "      summary.errors.push(full + ': ' + (err && err.message ? err.message + ' ' : '') + (err && err.stack ? err.stack : String(err)));\n" ++
    "    }\n" ++
    "  }\n" ++
    "  for (const sub of (suite.suites || [])) {\n" ++
    "    await runSuite(sub, sPrefix, be, ae);\n" ++
    "  }\n" ++
    "  for (const h of (suite.after || [])) await awaitWithTimers(h());\n" ++
    "}\n" ++
    "await runSuite(root, '', [], []);\n" ++
    "g.__cap_test_failed = summary.failed;\n" ++
    "g.__cap_test_passed = summary.passed;\n" ++
    "g.__cap_test_report = JSON.stringify(summary);\n";

fn containsUnsupportedHint(msg: []const u8): bool {
    if (std.mem.indexOf(u8, msg, "CAP_UNSUPPORTED_NODE_BUILTIN:") != null) return true;
    if (std.mem.indexOf(u8, msg, "could not load module 'node:") != null) return true;
    return false;
}

/// Runs a single JS/TS/JSX/TSX test file natively inside QuickJS-NG + SWC (zero Node.js dependency).
pub fn runJsTestZeroNode(
    alloc: std.mem.Allocator,
    file_path: []const u8,
    timeout_sec: usize,
    quiet: bool,
): ZeroNodeOutcome {
    if (!ensureQuickJsLoaded(alloc)) {
        if (!quiet) {
            std.debug.print("  [zero-node] libcp_quickjs.so not found.\n", .{});
        }
        return .RuntimeUnavailable;
    }

    const src = readFileOwned(alloc, file_path) catch {
        if (!quiet) {
            std.debug.print("  [zero-node] Failed to read test file: {s}\n", .{file_path});
        }
        return .Failed;
    };

    // Transpile entry file via SWC if TS/TSX/JSX
    let entry_code = OwnedBytes.init(alloc);
    if (needsSwcTranspile(file_path)) {
        if (!ensureSwcLoaded(alloc)) {
            if (!quiet) {
                std.debug.print("  [zero-node] libcp_swc.so not found for TS/JSX transpilation.\n", .{});
            }
            return .RuntimeUnavailable;
        }
        let swc_err = OwnedBytes.init(alloc);
        if (!swcTransform(alloc, src.asSlice(), file_path, isTsPath(file_path), isJsxPath(file_path), &entry_code, &swc_err)) {
            if (!quiet) {
                std.debug.print("  [zero-node swc error] {s}\n", .{swc_err.asSlice()});
            }
            return .Failed;
        }
    } else {
        entry_code.appendSlice(src.asSlice()) catch return .Failed;
    }

    // Create isolated QuickJS runtime (256 MB memory cap, 4 MB stack)
    const handle = qjsNew(256 * 1024 * 1024, 4 * 1024 * 1024);
    if (handle == 0) return .RuntimeUnavailable;
    defer qjsFree(handle);

    if (timeout_sec > 0) {
        qjsSetTimeoutMs(handle, @as(u64, @intCast(timeout_sec)) * 1000);
    }

    * = qjsEnableFsRead(handle);
    qjsSetModuleLoader(handle, &swcModuleLoaderCb, 0);

    // Build assert strict & loose virtual module sources
    let assert_strict = OwnedBytes.init(alloc);
    assert_strict.appendSlice(VMOD_NODE_ASSERT_COMMON_JS) catch return .Failed;
    assert_strict.appendSlice(VMOD_NODE_ASSERT_STRICT_TAIL_JS) catch return .Failed;

    let assert_loose = OwnedBytes.init(alloc);
    assert_loose.appendSlice(VMOD_NODE_ASSERT_COMMON_JS) catch return .Failed;
    assert_loose.appendSlice(VMOD_NODE_ASSERT_LOOSE_TAIL_JS) catch return .Failed;

    // Register built-in virtual modules
    * = qjsAddVirtualModule(alloc, handle, "node:test", VMOD_NODE_TEST_JS);
    * = qjsAddVirtualModule(alloc, handle, "node:assert/strict", assert_strict.asSlice());
    * = qjsAddVirtualModule(alloc, handle, "node:assert", assert_loose.asSlice());
    * = qjsAddVirtualModule(alloc, handle, "assert", assert_loose.asSlice());
    * = qjsAddVirtualModule(alloc, handle, "assert/strict", assert_strict.asSlice());
    * = qjsAddVirtualModule(alloc, handle, "node:path", VMOD_NODE_PATH_JS);
    * = qjsAddVirtualModule(alloc, handle, "path", VMOD_NODE_PATH_JS);
    * = qjsAddVirtualModule(alloc, handle, "node:fs", VMOD_NODE_FS_JS);
    * = qjsAddVirtualModule(alloc, handle, "fs", VMOD_NODE_FS_JS);
    * = qjsAddVirtualModule(alloc, handle, "node:url", VMOD_NODE_URL_JS);
    * = qjsAddVirtualModule(alloc, handle, "url", VMOD_NODE_URL_JS);
    * = qjsAddVirtualModule(alloc, handle, "node:child_process", VMOD_NODE_CHILD_PROCESS_JS);
    * = qjsAddVirtualModule(alloc, handle, "child_process", VMOD_NODE_CHILD_PROCESS_JS);

    // 1. Install global Web/Node shims
    let out_val = OwnedBytes.init(alloc);
    let out_err = OwnedBytes.init(alloc);
    if (!qjsEval(alloc, handle, SHIM_GLOBALS_JS, "<cap-globals>", false, false, &out_val, &out_err)) {
        if (!quiet) {
            std.debug.print("  [zero-node shim error] {s}\n", .{out_err.asSlice()});
        }
        return .Failed;
    }

    // Ensure relative filename has a path prefix so QuickJS normalizes `./` imports cleanly
    let eval_fname = OwnedBytes.init(alloc);
    if (std.mem.indexOfScalar(u8, file_path, '/') == null) {
        eval_fname.appendSlice("./") catch return .Failed;
    }
    eval_fname.appendSlice(file_path) catch return .Failed;

    // Support Node 21.2+ `import.meta.dirname` in entry test files
    if (std.mem.indexOf(u8, entry_code.asSlice(), "import.meta.dirname") != null) {
        const ef = eval_fname.asSlice();
        const dir_slice = if (slash := std.mem.lastIndexOfScalar(u8, ef, '/'))
            (if (slash == 0) "/" else ef[0..slash])
        else
            ".";
        let dir_js = OwnedBytes.init(alloc);
        dir_js.appendSlice("globalThis.__cap_entry_dirname = \"") catch return .Failed;
        let di: usize = 0;
        while (di < dir_slice.len) : (di += 1) {
            const ch = dir_slice[di];
            if (ch == '\\' || ch == '"') dir_js.appendByte('\\') catch return .Failed;
            dir_js.appendByte(ch) catch return .Failed;
        }
        dir_js.appendSlice("\";") catch return .Failed;
        out_val.clear();
        out_err.clear();
        * = qjsEval(alloc, handle, dir_js.asSlice(), "<cap-dirname>", false, false, &out_val, &out_err);

        let patched = OwnedBytes.init(alloc);
        const orig = entry_code.asSlice();
        const needle = "import.meta.dirname";
        let pos: usize = 0;
        while (pos < orig.len) {
            if (idx := std.mem.indexOfPos(u8, orig, pos, needle)) {
                patched.appendSlice(orig[pos..idx]) catch return .Failed;
                patched.appendSlice("globalThis.__cap_entry_dirname") catch return .Failed;
                pos = idx + needle.len;
            } else {
                patched.appendSlice(orig[pos..]) catch return .Failed;
                break;
            }
        }
        entry_code = move patched;
    }

    // 2. Evaluate the test file as an ES module (registers tests & runs top-level code)
    out_val.clear();
    out_err.clear();
    if (!qjsEval(alloc, handle, entry_code.asSlice(), eval_fname.asSlice(), true, false, &out_val, &out_err)) {
        if (containsUnsupportedHint(out_err.asSlice())) {
            return .UnsupportedBuiltin;
        }
        if (!quiet) {
            std.debug.print("  [zero-node error] {s}\n", .{out_err.asSlice()});
        }
        return .Failed;
    }

    // 3. Run registered test suites & tests (supports async/await and nested t.test())
    out_val.clear();
    out_err.clear();
    if (!qjsEval(alloc, handle, RUNNER_DRIVER_JS, "<cap-test-driver>", true, false, &out_val, &out_err)) {
        if (containsUnsupportedHint(out_err.asSlice())) {
            return .UnsupportedBuiltin;
        }
        if (!quiet) {
            std.debug.print("  [zero-node driver error] {s}\n", .{out_err.asSlice()});
        }
        return .Failed;
    }

    // 4. Inspect test summary
    out_val.clear();
    out_err.clear();
    if (!qjsEval(alloc, handle, "String(globalThis.__cap_test_failed || 0)", "<cap-check>", false, false, &out_val, &out_err)) {
        return .Failed;
    }
    const failed_str = std.mem.trim(u8, out_val.asSlice(), " \t\r\n");
    const failed_num = std.fmt.parseInt(usize, failed_str, 10) catch 1;

    if (failed_num == 0) {
        return .Passed;
    }

    // Check if any failure was due to an unsupported Node builtin (for auto fallback)
    let rep_val = OwnedBytes.init(alloc);
    let rep_err = OwnedBytes.init(alloc);
    * = qjsEval(alloc, handle, "globalThis.__cap_test_report || ''", "<cap-report>", false, false, &rep_val, &rep_err);
    if (containsUnsupportedHint(rep_val.asSlice())) {
        return .UnsupportedBuiltin;
    }

    if (!quiet && rep_val.asSlice().len > 0) {
        std.debug.print("  [zero-node failures] {s}\n", .{rep_val.asSlice()});
    }
    return .Failed;
}
