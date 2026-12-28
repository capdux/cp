// Origin: Ported from _ref/blood/pkg/ui/web/js/trap.js (MIT, anomalyco/blood, commit 302a713fa5f2)
// Decodes freestanding wasm32 trap descriptors (`__cap_last_trap_ptr` / `__blood_last_trap_ptr`,
// 16 bytes, align 4: `{ u32 kind, u32 expr_id, u32 fn_ptr_or_id, u32 fn_len }`).
const decoder = new TextDecoder()

export function decodeTrap(exports) {
  if (!exports || !exports.memory) return null
  const getPtr = typeof exports.__cap_last_trap_ptr === 'function'
    ? exports.__cap_last_trap_ptr
    : typeof exports.__blood_last_trap_ptr === 'function'
      ? exports.__blood_last_trap_ptr
      : null
  if (!getPtr) return null
  const ptr = getPtr() >>> 0
  const buf = exports.memory.buffer
  if (!ptr || ptr + 16 > buf.byteLength) return null
  const view = new DataView(buf, ptr, 16)
  const kind = view.getUint32(0, true)
  const exprId = view.getUint32(4, true)
  const fnWord = view.getUint32(8, true)
  const fnLen = view.getUint32(12, true)
  let fn = ''
  if (fnLen > 0 && fnWord + fnLen <= buf.byteLength) {
    fn = decoder.decode(new Uint8Array(buf, fnWord, fnLen))
  }
  return { kind, exprId, fnWord, fnLen, fn }
}

export function formatTrap(exports, err) {
  const trap = decodeTrap(exports)
  if (!trap || (!trap.kind && !trap.exprId && !trap.fnWord && !trap.fnLen)) {
    return err instanceof Error ? err : Error(String(err))
  }
  const where = trap.fn ? ` in ${trap.fn}` : trap.fnWord ? ` (fn #${trap.fnWord})` : ''
  return Error(`CP Wasm trap kind=${trap.kind} expr=${trap.exprId}${where}`)
}
