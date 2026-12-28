// Origin: Ported from _ref/blood/pkg/ui/web/js/window.js (MIT, anomalyco/blood, commit 302a713fa5f2)
// Zero-import WebAssembly window loader for `@cap/ui/web` modules built with
// `cap build app.cp --wasm=lib` (`cap_web_*` exports, with fallback to Blood export names).
import {
  ABI_VERSION, HEADER_WORDS, HEADER_BYTES, MAX_EDIT_BYTES, CAP_WEB_EXPORTS,
  FLAG_RING, FLAG_QUIT, FLAG_HAS_FOCUS_VALUE, FLAG_MODAL, SURFACE_VISIBLE, SURFACE_OVERLAY, CTRL_OVERLAY,
  HEADER, STRIDE, A11Y, SURFACE, decodeWakeup,
} from './abi.js'
import { readRuns } from './render.js'
import { formatTrap } from './trap.js'

export { ABI_VERSION, HEADER_WORDS, MAX_EDIT_BYTES, CAP_WEB_EXPORTS }

const EMPTY_U8 = new Uint8Array(0)
const MAX_I32 = 0x7fffffff
const MAX_U64 = 0xffffffffffffffffn
const MAX_U64_MS = Number(MAX_U64) / 1e6
const decoder = new TextDecoder('utf-8', { ignoreBOM: true })
const encoder = new TextEncoder()

// Converts milliseconds to a non-negative u64 nanosecond timestamp.
function msToNs(now) {
  if (typeof now !== 'number' || !Number.isFinite(now) || now <= 0) return 0n
  if (now >= MAX_U64_MS) return MAX_U64
  const ns = BigInt(Math.round(now * 1e6))
  return ns <= 0n ? 0n : ns > MAX_U64 ? MAX_U64 : ns
}

function toBasisU64(basis, fallback) {
  if (basis === undefined || basis === null) return fallback
  if (typeof basis === 'bigint') {
    if (basis < 0n || basis > MAX_U64) throw RangeError(`Invalid edit basis (${basis})`)
    return basis
  }
  if (typeof basis === 'number' && Number.isSafeInteger(basis) && basis >= 0) return BigInt(basis)
  throw RangeError(`Invalid edit basis (${basis})`)
}

// Resolves canonical CP `cap_web_*` WASM exports first, falling back to legacy Blood names.
function resolveBindings(e) {
  const pick = (primary, fallback) => {
    if (typeof e[primary] === 'function') return e[primary]
    if (typeof e[fallback] === 'function') return e[fallback]
    throw Error(`Missing required WASM export: ${primary}`)
  }
  return {
    alloc: pick(CAP_WEB_EXPORTS.alloc, 'blood_alloc'),
    free: pick(CAP_WEB_EXPORTS.free, 'blood_free'),
    openSurface: pick(CAP_WEB_EXPORTS.openSurface, 'open_surface'),
    closeSurface: pick(CAP_WEB_EXPORTS.closeSurface, 'close_surface'),
    stepSurface: pick(CAP_WEB_EXPORTS.stepSurface, 'step_surface'),
    editSurface: pick(CAP_WEB_EXPORTS.editSurface, 'edit_surface'),
    readQuads: pick(CAP_WEB_EXPORTS.readQuads, 'read_surface_quads'),
    readTris: pick(CAP_WEB_EXPORTS.readTris, 'read_surface_tris'),
    readIcons: pick(CAP_WEB_EXPORTS.readIcons, 'read_surface_icons'),
    readRuns: pick(CAP_WEB_EXPORTS.readRuns, 'read_surface_runs'),
    readGlyphs: pick(CAP_WEB_EXPORTS.readGlyphs, 'read_surface_glyphs'),
    readStrokes: pick(CAP_WEB_EXPORTS.readStrokes, 'read_surface_strokes'),
    readImages: pick(CAP_WEB_EXPORTS.readImages, 'read_surface_images'),
    readClips: pick(CAP_WEB_EXPORTS.readClips, 'read_surface_clips'),
    readText: pick(CAP_WEB_EXPORTS.readText, 'read_surface_text'),
    readControls: pick(CAP_WEB_EXPORTS.readControls, 'read_surface_controls'),
    readNames: pick(CAP_WEB_EXPORTS.readNames, 'read_surface_names'),
    readSurfaces: pick(CAP_WEB_EXPORTS.readSurfaces, 'read_surface_surfaces'),
  }
}

// Control names, ordering, values and clipped positions all come from `@cap/ui/web`.
// Every plane buffer grows lazily on demand via `cap_web_alloc` / `cap_web_free` so no
// fixed item cap exists and unused planes allocate nothing.
export async function openWindow(bytes, width, height, reduced) {
  const { module, instance: { exports: e } } = await WebAssembly.instantiate(bytes, {})
  if (WebAssembly.Module.imports(module).length) throw Error('Unexpected WASM imports (must be zero-import)')
  const api = resolveBindings(e)
  let dead = false
  let lastFocus = 0n
  let lastFocusRev = 0n

  function guard(fn) {
    if (dead) throw Error('CP Wasm surface trapped and must be reopened')
    try {
      return fn()
    } catch (err) {
      if (err instanceof WebAssembly.RuntimeError) {
        dead = true
        throw formatTrap(e, err)
      }
      throw err
    }
  }

  function alloc(bytesLen) {
    if (!Number.isSafeInteger(bytesLen) || bytesLen <= 0 || bytesLen > MAX_I32) {
      throw RangeError(`Wasm allocation size exceeds 32-bit limit (${bytesLen} bytes)`)
    }
    const ptr = api.alloc(bytesLen, 16) >>> 0
    if (!ptr) throw Error(`Wasm allocation failed (${bytesLen} bytes)`)
    if (ptr + bytesLen > e.memory.buffer.byteLength) {
      throw RangeError(`Wasm allocation out of bounds (${bytesLen} bytes at ${ptr})`)
    }
    return ptr
  }

  function makePlane(stride, readFn) {
    return { stride, readFn, ptr: 0, cap: 0 }
  }

  function ensurePlane(plane, count) {
    if (!Number.isSafeInteger(count) || count < 0 || count > 0xffffffff) {
      throw RangeError(`Invalid plane count (${count})`)
    }
    if (count <= plane.cap) return
    let next = plane.cap > 0 ? plane.cap : 16
    while (next < count) next *= 2
    let bytesLen = next * plane.stride
    if (!Number.isSafeInteger(bytesLen) || bytesLen > MAX_I32) {
      const exact = count * plane.stride
      if (!Number.isSafeInteger(exact) || exact > MAX_I32) {
        throw RangeError(`Plane byte size exceeds 32-bit limit (${count} * ${plane.stride})`)
      }
      next = count
      bytesLen = exact
    }
    if (plane.ptr) {
      api.free(plane.ptr, plane.cap * plane.stride)
      plane.ptr = 0
      plane.cap = 0
    }
    const ptr = alloc(bytesLen)
    plane.ptr = ptr
    plane.cap = next
  }

  function pull(plane, count) {
    if (count === 0) return 0
    ensurePlane(plane, count)
    const got = plane.readFn(handle, plane.ptr, plane.cap) >>> 0
    if (got > plane.cap) return 0
    return got < count ? got : count
  }

  if (typeof e.__wasm_call_ctors === 'function') guard(() => e.__wasm_call_ctors())
  const handle = guard(() => api.openSurface(width, height, reduced ? 1 : 0))
  if (!handle) throw Error('Failed to open window')

  let headerPtr
  try {
    headerPtr = guard(() => alloc(HEADER_BYTES))
  } catch (err) {
    if (!dead) {
      try { api.closeSurface(handle) } catch {}
    }
    throw err
  }
  const planes = {
    quads: makePlane(STRIDE.quad, api.readQuads),
    tris: makePlane(STRIDE.tri, api.readTris),
    icons: makePlane(STRIDE.icon, api.readIcons),
    runs: makePlane(STRIDE.run, api.readRuns),
    glyphs: makePlane(STRIDE.glyph, api.readGlyphs),
    strokes: makePlane(STRIDE.stroke, api.readStrokes),
    images: makePlane(STRIDE.image, api.readImages),
    clips: makePlane(STRIDE.clip, api.readClips),
    text: makePlane(1, api.readText),
    controls: makePlane(STRIDE.control, api.readControls),
    names: makePlane(1, api.readNames),
    surfaces: makePlane(STRIDE.surface, api.readSurfaces),
    input: makePlane(1, null),
  }

  function viewBytes(plane, count) {
    if (count === 0 || !plane.ptr) return EMPTY_U8
    return new Uint8Array(e.memory.buffer, plane.ptr, count * plane.stride)
  }

  function readControls(buffer, count, nameBytes) {
    const controls = []
    for (let i = 0; i < count; i++) {
      const p = planes.controls.ptr + i * STRIDE.control
      const d = new DataView(buffer, p, STRIDE.control)
      const at = d.getUint32(A11Y.labelAt, true), len = d.getUint32(A11Y.labelLen, true)
      const vat = d.getUint32(A11Y.valueAt, true), vlen = d.getUint32(A11Y.valueLen, true)
      if (at + len > nameBytes || vat + vlen > nameBytes) throw Error('Invalid name range')
      const flags = d.getUint8(A11Y.flags)
      controls.push({
        id: d.getBigUint64(A11Y.id, true),
        role: d.getUint8(A11Y.role),
        flags,
        overlay: !!(flags & CTRL_OVERLAY),
        posInSet: d.getUint32(A11Y.posInSet, true),
        setSize: d.getUint32(A11Y.setSize, true),
        value: decoder.decode(new Uint8Array(buffer, planes.names.ptr + vat, vlen)),
        name: decoder.decode(new Uint8Array(buffer, planes.names.ptr + at, len)),
        rect: new Float32Array(buffer, p + A11Y.x, 4).slice(),
      })
    }
    return controls
  }

  function readSurfaces(buffer, count) {
    const out = []
    for (let i = 0; i < count; i++) {
      const p = planes.surfaces.ptr + i * STRIDE.surface
      const d = new DataView(buffer, p, STRIDE.surface)
      const flags = d.getUint32(SURFACE.flags, true)
      out.push({
        slotId: d.getUint32(SURFACE.slotId, true),
        visible: !!(flags & SURFACE_VISIBLE),
        overlay: !!(flags & SURFACE_OVERLAY),
        rect: [d.getFloat32(SURFACE.x, true), d.getFloat32(SURFACE.y, true), d.getFloat32(SURFACE.w, true), d.getFloat32(SURFACE.h, true)],
        radii: [d.getFloat32(SURFACE.tl, true), d.getFloat32(SURFACE.tr, true), d.getFloat32(SURFACE.br, true), d.getFloat32(SURFACE.bl, true)],
        clip: [d.getFloat32(SURFACE.clipX, true), d.getFloat32(SURFACE.clipY, true), d.getFloat32(SURFACE.clipW, true), d.getFloat32(SURFACE.clipH, true)],
      })
    }
    return out
  }

  return {
    get dead() { return dead },
    edit(now, id, command, anchor, caret, data = '', basis = undefined) {
      const payload = encoder.encode(data)
      if (payload.length > MAX_EDIT_BYTES) return false
      const nowNs = msToNs(now)
      const basisRev = toBasisU64(basis, id === lastFocus ? lastFocusRev : 0n)
      return guard(() => {
        ensurePlane(planes.input, Math.max(payload.length, 1))
        if (payload.length > 0) new Uint8Array(e.memory.buffer, planes.input.ptr, payload.length).set(payload)
        return !!api.editSurface(
          handle, id, nowNs, basisRev, command, anchor, caret,
          planes.input.ptr, payload.length,
        )
      })
    },
    close() {
      if (dead) return
      dead = true
      api.closeSurface(handle)
      api.free(headerPtr, HEADER_BYTES)
      for (const plane of Object.values(planes)) {
        if (plane.ptr) {
          api.free(plane.ptr, plane.cap * plane.stride)
          plane.ptr = 0
          plane.cap = 0
        }
      }
    },
    step(now, kind = 0, mods = 0, a = 0, b = 0) {
      const nowNs = msToNs(now)
      return guard(() => {
        const ok = api.stepSurface(
          handle, nowNs, kind, mods, a, b, headerPtr, HEADER_WORDS,
        )
        if (!ok) throw Error('Surface rejected frame')
        const hv = new DataView(e.memory.buffer, headerPtr, HEADER_BYTES)
        const abiVersion = hv.getUint32(HEADER.abi, true)
        if (abiVersion !== ABI_VERSION) throw Error(`Unsupported cap_web ABI version ${abiVersion}`)
        const flags = hv.getUint32(HEADER.flags, true)
        const wantQuads = hv.getUint32(HEADER.quads, true)
        const wantTris = hv.getUint32(HEADER.tris, true)
        const wantIcons = hv.getUint32(HEADER.icons, true)
        const wantRuns = hv.getUint32(HEADER.runs, true)
        const wantGlyphs = hv.getUint32(HEADER.glyphs, true)
        const wantStrokes = hv.getUint32(HEADER.strokes, true)
        const wantImages = hv.getUint32(HEADER.images, true)
        const wantClips = hv.getUint32(HEADER.clips, true)
        const wantText = hv.getUint32(HEADER.textBytes, true)
        const wantCtrl = hv.getUint32(HEADER.controls, true)
        const wantNames = hv.getUint32(HEADER.nameBytes, true)
        const wantSurf = hv.getUint32(HEADER.surfaces, true)
        const focus = hv.getBigUint64(HEADER.focus, true)
        const deadlineNs = hv.getBigUint64(HEADER.deadlineNs, true)
        const anchor = hv.getUint32(HEADER.selectionAnchor, true)
        const caret = hv.getUint32(HEADER.selectionCaret, true)
        const glassLayers = hv.getUint32(HEADER.glassLayers, true)
        const glyphLayers = hv.getUint32(HEADER.glyphLayers, true)
        const focusRev = hv.getBigUint64(HEADER.focusRev, true)
        const hasFocusValue = !(flags & FLAG_QUIT) && !!(flags & FLAG_HAS_FOCUS_VALUE)
        const focusValueAt = hasFocusValue ? hv.getUint32(HEADER.focusValueAt, true) : 0
        const focusValueLen = hasFocusValue ? hv.getUint32(HEADER.focusValueLen, true) : 0

        const nq = pull(planes.quads, wantQuads)
        const nt = pull(planes.tris, wantTris)
        const ni = pull(planes.icons, wantIcons)
        const nr = pull(planes.runs, wantRuns)
        const ng = pull(planes.glyphs, wantGlyphs)
        const ns = pull(planes.strokes, wantStrokes)
        const nim = pull(planes.images, wantImages)
        const nc = pull(planes.clips, wantClips)
        const ntext = pull(planes.text, wantText)
        const nctrl = pull(planes.controls, wantCtrl)
        const nnames = pull(planes.names, wantNames)
        const nsurf = pull(planes.surfaces, wantSurf)

        const buffer = e.memory.buffer
        const clips = viewBytes(planes.clips, nc)
        const controls = readControls(buffer, nctrl, nnames)
        const surfaces = readSurfaces(buffer, nsurf)
        const runs = readRuns(buffer, planes.runs.ptr, nr, planes.text.ptr, ntext, clips, nc)
        let focusValue = null
        if (hasFocusValue) {
          if (focusValueAt + focusValueLen > ntext) throw Error('Invalid focus value range')
          focusValue = focusValueLen > 0
            ? decoder.decode(new Uint8Array(buffer, planes.text.ptr + focusValueAt, focusValueLen))
            : ''
        }
        lastFocus = focus
        lastFocusRev = focusRev
        return {
          abi: abiVersion,
          quit: !!(flags & FLAG_QUIT),
          selection: [anchor, caret],
          controls,
          surfaces,
          ring: !!(flags & FLAG_RING),
          modal: !(flags & FLAG_QUIT) && !!(flags & FLAG_MODAL),
          wakeup: decodeWakeup(flags, deadlineNs),
          focus,
          focusRev,
          focusValue,
          glassLayers,
          glyphLayers,
          memoryBytes: buffer.byteLength,
          quads: viewBytes(planes.quads, nq), count: nq,
          tris: viewBytes(planes.tris, nt), triCount: nt,
          icons: viewBytes(planes.icons, ni), iconCount: ni,
          glyphs: viewBytes(planes.glyphs, ng), glyphCount: ng,
          strokes: viewBytes(planes.strokes, ns), strokeCount: ns,
          images: viewBytes(planes.images, nim), imageCount: nim,
          clips, clipCount: nc,
          text: viewBytes(planes.text, ntext), textBytes: ntext,
          names: viewBytes(planes.names, nnames), nameBytes: nnames,
          runBytes: viewBytes(planes.runs, nr),
          runs,
        }
      })
    },
  }
}
