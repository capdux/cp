// Origin: Ported from _ref/blood/pkg/ui/web/js/abi_check.js (MIT, anomalyco/blood, commit 302a713fa5f2)
// Verifies `packages/@cap/ui-host/web/abi.js` matches CP's C ABI (`cap_ui_types.h`),
// `packages/@cap/ui/src/gpu/abi.cp`, `packages/@cap/ui/src/a11y.cp`,
// `packages/@cap/ui/src/field/textField.cp`, `packages/@cap/ui/src/window/coreEvents.cp`,
// and `packages/@cap/ui/src/web/surface.cp`.
// Run directly: `node packages/@cap/ui-host/web/abi_check.js` (or `bun`).
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { fileURLToPath } from 'node:url'
import { dirname, resolve } from 'node:path'
import * as abi from './abi.js'

const SCALAR_LAYOUT = {
  u8: [1, 1], i8: [1, 1], bool: [1, 1],
  u16: [2, 2], i16: [2, 2],
  u32: [4, 4], i32: [4, 4], f32: [4, 4],
  u64: [8, 8], i64: [8, 8], f64: [8, 8],
  usize: [4, 4],
}

function parseCpConsts(src) {
  const out = new Map()
  for (const m of src.matchAll(/^pub const ([A-Z0-9_]+)\s*:\s*[a-z0-9_]+\s*=\s*(\d+|0x[0-9a-fA-F_]+)\s*;/gm)) {
    out.set(m[1], Number(m[2].replaceAll('_', '')))
  }
  return out
}

function parseCpStringConsts(src) {
  const out = new Map()
  for (const m of src.matchAll(/^pub const ([A-Z0-9_]+)\s*:\s*string\s*=\s*"([^"]+)"\s*;/gm)) {
    out.set(m[1], m[2])
  }
  return out
}

function parseHeaderAsserts(src) {
  const sizes = new Map()
  const offsets = new Map()
  for (const m of src.matchAll(/_Static_assert\(sizeof\((\w+)\)\s*==\s*(\d+)/g)) {
    sizes.set(m[1], Number(m[2]))
  }
  for (const m of src.matchAll(/_Static_assert\(offsetof\((\w+),\s*(\w+)\)\s*==\s*(\d+)/g)) {
    offsets.set(`${m[1]}.${m[2]}`, Number(m[3]))
  }
  return { sizes, offsets }
}

function parseCpCStruct(src, name) {
  const re = new RegExp(`pub @c struct ${name}\\s*\\{([\\s\\S]*?)\\n\\}`)
  const m = src.match(re)
  assert.ok(m, `Could not find pub @c struct ${name}`)
  const offsets = new Map()
  let off = 0
  let maxAlign = 1
  for (const raw of m[1].split('\n')) {
    const line = raw.replace(/\/\/.*$/, '').trim()
    if (!line) continue
    if (line.startsWith('fn ') || line.startsWith('static fn ') || line.startsWith('pub fn ') || line.startsWith('~init')) break
    // Support comma-separated fields on one line (e.g. `id: u64, parent: u64,`)
    for (const part of line.split(',')) {
      const seg = part.trim()
      if (!seg) continue
      const arr = seg.match(/^([a-z0-9_]+)\s*:\s*\[(\d+)\]([a-z0-9_]+)(?:\s*=\s*.*)?$/)
      if (arr) {
        const count = Number(arr[2])
        const spec = SCALAR_LAYOUT[arr[3]]
        assert.ok(spec, `Unsupported array element type ${arr[3]} in ${name}.${arr[1]}`)
        const [size, align] = spec
        assert.equal(off % align, 0, `Implicit padding before ${name}.${arr[1]} at ${off}`)
        offsets.set(arr[1], off)
        off += size * count
        if (align > maxAlign) maxAlign = align
        continue
      }
      const fm = seg.match(/^([a-z0-9_]+)\s*:\s*([a-z0-9_]+)(?:\s*=\s*.*)?$/)
      assert.ok(fm, `Unrecognized field in ${name}: ${seg}`)
      const spec = SCALAR_LAYOUT[fm[2]]
      assert.ok(spec, `Unsupported scalar type ${fm[2]} in ${name}.${fm[1]}`)
      const [size, align] = spec
      assert.equal(off % align, 0, `Implicit padding before ${name}.${fm[1]} at ${off}`)
      offsets.set(fm[1], off)
      off += size
      if (align > maxAlign) maxAlign = align
    }
  }
  assert.equal(off % maxAlign, 0, `Implicit tail padding in ${name} (${off})`)
  return { size: off, offsets }
}

export async function assertAbiSync(repoRoot = resolve(dirname(fileURLToPath(import.meta.url)), '../../../..')) {
  const read = rel => readFile(resolve(repoRoot, rel), 'utf8')
  const [capTypes, gpuAbi, clipIndex, a11y, textField, coreEvents, surface] = await Promise.all([
    read('packages/@cap/ui-host/native/include/cap_ui_types.h'),
    read('packages/@cap/ui/src/gpu/abi.cp'),
    read('packages/@cap/ui/src/gpu/clipIndex.cp'),
    read('packages/@cap/ui/src/a11y.cp'),
    read('packages/@cap/ui/src/field/textField.cp'),
    read('packages/@cap/ui/src/window/coreEvents.cp'),
    read('packages/@cap/ui/src/web/surface.cp'),
  ])

  // 1. Validate C ABI GPU instance strides & field offsets against `cap_ui_types.h`
  const { sizes, offsets } = parseHeaderAsserts(capTypes)
  const checkSize = (cName, actual) => assert.equal(actual, sizes.get(cName), `sizeof(${cName}) drift`)
  const checkOff = (cName, field, actual) => {
    if (offsets.has(`${cName}.${field}`)) {
      assert.equal(actual, offsets.get(`${cName}.${field}`), `offsetof(${cName}, ${field}) drift`)
    }
  }

  checkSize('CapQuadInst', abi.STRIDE.quad)
  checkSize('CapTriInst', abi.STRIDE.tri)
  checkSize('CapIconRun', abi.STRIDE.icon)
  checkSize('CapTextRun', abi.STRIDE.run)
  checkSize('CapGlyphInst', abi.STRIDE.glyph)
  checkSize('CapStrokeInst', abi.STRIDE.stroke)
  checkSize('CapImageInst', abi.STRIDE.image)
  checkSize('CapClipRect', abi.STRIDE.clip)
  checkSize('CapA11yNode', abi.STRIDE.control)

  for (const [k, f] of [
    ['rect', 'rect'], ['clip', 'clip'], ['kind', 'kind'], ['flags', 'flags'],
    ['radii', 'radii'], ['border', 'border'], ['fill', 'fill'],
    ['secondInk', 'second_ink'], ['shadow', 'shadow'],
  ]) checkOff('CapQuadInst', f, abi.QUAD[k])

  for (const [k, f] of [
    ['b', 'b'], ['c', 'c'], ['inkA', 'ink_a'], ['meta', 'meta'],
  ]) checkOff('CapTriInst', f, abi.TRI[k])

  for (const [k, f] of [
    ['uv', 'uv'], ['tint', 'tint'], ['image', 'image'], ['flags', 'flags'],
  ]) checkOff('CapImageInst', f, abi.IMAGE[k])

  for (const [k, f] of [
    ['byteOff', 'byte_off'], ['sizeMilli', 'size_milli'], ['rgba', 'rgba'],
    ['shift', 'shift'], ['fadeY', 'fade_y'],
  ]) checkOff('CapTextRun', f, abi.RUN[k])

  for (const [k, f] of [
    ['endW', 'end_w'], ['arc', 'arc'], ['ink', 'ink'], ['meta', 'meta'],
  ]) checkOff('CapStrokeInst', f, abi.STROKE[k])

  // 2. Validate `@c struct A11yNode` (64B) in `packages/@cap/ui/src/a11y.cp`
  const a11yLayout = parseCpCStruct(a11y, 'A11yNode')
  assert.equal(abi.STRIDE.control, a11yLayout.size, 'sizeof(A11yNode) drift')
  for (const [k, f] of [
    ['id', 'id'], ['parent', 'parent'], ['x', 'x'], ['y', 'y'], ['w', 'w'], ['h', 'h'],
    ['labelAt', 'label_at'], ['labelLen', 'label_len'], ['valueAt', 'value_at'], ['valueLen', 'value_len'],
    ['posInSet', 'pos_in_set'], ['setSize', 'set_size'], ['role', 'role'], ['flags', 'flags'],
    ['reserved', 'reserved'], ['pad', 'pad'],
  ]) assert.equal(abi.A11Y[k], a11yLayout.offsets.get(f), `offsetof(A11yNode, ${f}) drift`)

  // 3. Validate `@c struct SurfaceWire` (64B) in `packages/@cap/ui/src/web/surface.cp`
  const surfLayout = parseCpCStruct(surface, 'SurfaceWire')
  assert.equal(abi.STRIDE.surface, surfLayout.size, 'sizeof(SurfaceWire) drift')
  for (const [k, f] of [
    ['slotId', 'slot_id'], ['flags', 'flags'],
    ['x', 'x'], ['y', 'y'], ['w', 'w'], ['h', 'h'],
    ['tl', 'tl'], ['tr', 'tr'], ['br', 'br'], ['bl', 'bl'],
    ['clipX', 'clip_x'], ['clipY', 'clip_y'], ['clipW', 'clip_w'], ['clipH', 'clip_h'],
    ['pad0', 'pad0'], ['pad1', 'pad1'],
  ]) assert.equal(abi.SURFACE[k], surfLayout.offsets.get(f), `offsetof(SurfaceWire, ${f}) drift`)

  // 4. Validate `@c struct WebFrameHeader` (128B) in `packages/@cap/ui/src/web/surface.cp`
  const hdrLayout = parseCpCStruct(surface, 'WebFrameHeader')
  assert.equal(abi.HEADER_BYTES, hdrLayout.size, 'sizeof(WebFrameHeader) drift')
  for (const [k, f] of [
    ['abi', 'abi'], ['flags', 'flags'], ['quads', 'quads'], ['tris', 'tris'],
    ['icons', 'icons'], ['runs', 'runs'], ['glyphs', 'glyphs'], ['strokes', 'strokes'],
    ['images', 'images'], ['clips', 'clips'], ['textBytes', 'text_bytes'],
    ['controls', 'controls'], ['nameBytes', 'name_bytes'], ['surfaces', 'surfaces'],
    ['focus', 'focus_lo'], ['deadlineNs', 'deadline_lo'],
    ['selectionAnchor', 'selection_anchor'], ['selectionCaret', 'selection_caret'],
    ['glassLayers', 'glass_layers'], ['glyphLayers', 'glyph_layers'],
    ['focusRev', 'focus_rev_lo'], ['focusValueAt', 'focus_value_at'], ['focusValueLen', 'focus_value_len'],
  ]) assert.equal(abi.HEADER[k], hdrLayout.offsets.get(f), `offsetof(WebFrameHeader, ${f}) drift`)

  // 5. Validate all wire constants in `packages/@cap/ui/src/web/surface.cp`
  const surfConsts = parseCpConsts(surface)
  assert.equal(abi.ABI_VERSION, 2)
  assert.equal(abi.ABI_VERSION, surfConsts.get('ABI_VERSION'))
  assert.equal(abi.HEADER_WORDS, surfConsts.get('HEADER_WORDS'))
  assert.equal(abi.HEADER_BYTES, surfConsts.get('HEADER_BYTES'))
  assert.equal(abi.HEADER_BYTES, surfConsts.get('HEADER_WORDS') * 4)
  assert.equal(abi.MAX_EDIT_BYTES, surfConsts.get('MAX_EDIT_BYTES'))
  assert.equal(abi.FLAG_BUSY, surfConsts.get('FLAG_BUSY'))
  assert.equal(abi.FLAG_RING, surfConsts.get('FLAG_RING'))
  assert.equal(abi.FLAG_ANIMATING, surfConsts.get('FLAG_ANIMATING'))
  assert.equal(abi.FLAG_HAS_DEADLINE, surfConsts.get('FLAG_HAS_DEADLINE'))
  assert.equal(abi.FLAG_QUIT, surfConsts.get('FLAG_QUIT'))
  assert.equal(abi.FLAG_HAS_FOCUS_VALUE, surfConsts.get('FLAG_HAS_FOCUS_VALUE'))
  assert.equal(abi.FLAG_MODAL, surfConsts.get('FLAG_MODAL'))
  assert.equal(abi.SURFACE_VISIBLE, surfConsts.get('SURFACE_VISIBLE'))
  assert.equal(abi.SURFACE_OVERLAY, surfConsts.get('SURFACE_OVERLAY'))
  assert.equal(abi.CTRL_OVERLAY, surfConsts.get('CTRL_OVERLAY'))
  assert.ok(abi.CTRL_OVERLAY > 0 && abi.CTRL_OVERLAY <= 255, 'CTRL_OVERLAY must fit in u8')

  const surfStrings = parseCpStringConsts(surface)
  assert.equal(abi.CAP_WEB_EXPORTS.alloc, surfStrings.get('WASM_EXPORT_ALLOC'))
  assert.equal(abi.CAP_WEB_EXPORTS.free, surfStrings.get('WASM_EXPORT_FREE'))
  assert.equal(abi.CAP_WEB_EXPORTS.openSurface, surfStrings.get('WASM_EXPORT_OPEN'))
  assert.equal(abi.CAP_WEB_EXPORTS.closeSurface, surfStrings.get('WASM_EXPORT_CLOSE'))
  assert.equal(abi.CAP_WEB_EXPORTS.stepSurface, surfStrings.get('WASM_EXPORT_STEP'))
  assert.equal(abi.CAP_WEB_EXPORTS.editSurface, surfStrings.get('WASM_EXPORT_EDIT'))

  // 6. Validate `FieldOperation` variants vs `EDIT_*` constants & `decodeEditOp`
  const foMatch = textField.match(/^pub enum FieldOperation\s*:\s*u8\s*\{([^}]+)\}/m)
  assert.ok(foMatch, 'Could not find pub enum FieldOperation')
  const foVariants = foMatch[1].split(',').map(s => s.trim().split(/\s*=\s*/)[0]).filter(Boolean)
  const editOpPairs = [
    ['select', 'EDIT_SELECT', 'Select'],
    ['type', 'EDIT_TYPE', 'Type'],
    ['paste', 'EDIT_PASTE', 'Paste'],
    ['backspace', 'EDIT_BACKSPACE', 'Backspace'],
    ['forwardDelete', 'EDIT_FORWARD_DELETE', 'ForwardDelete'],
    ['cut', 'EDIT_CUT', 'Cut'],
    ['undo', 'EDIT_UNDO', 'Undo'],
    ['redo', 'EDIT_REDO', 'Redo'],
    ['commit', 'EDIT_COMMIT', 'Commit'],
  ]
  assert.deepEqual([...foVariants].sort(), editOpPairs.map(p => p[2]).sort(), 'FieldOperation variant drift')
  const editCodes = new Set()
  for (const [k, c, variant] of editOpPairs) {
    const val = surfConsts.get(c)
    assert.equal(abi.EDIT_OP[k], val, `${c} drift`)
    assert.ok(!editCodes.has(val), `Duplicate EDIT_OP code ${val}`)
    editCodes.add(val)
    assert.match(surface, new RegExp(`\\b${c}\\s*=>\\s*return FieldOperation\\.${variant}\\b`), `decodeEditOp arm missing for ${c}`)
  }

  // 7. Validate `writeHeader` word slots 0..25 match `abi.HEADER` byte offsets
  const whMatch = surface.match(/pub fn writeHeader[\s\S]*?\n\}/)
  assert.ok(whMatch, 'Could not find pub fn writeHeader')
  const slots = new Map()
  for (const m of whMatch[0].matchAll(/out\[(\d+)\]\s*=\s*([^;\n]+)/g)) {
    slots.set(Number(m[1]), m[2].trim())
  }
  const expectedWords = [
    ['abi', 0, 'ABI_VERSION'],
    ['flags', 1, 'flags'],
    ['quads', 2, 'h.quads'],
    ['tris', 3, 'h.tris'],
    ['icons', 4, 'h.icons'],
    ['runs', 5, 'h.runs'],
    ['glyphs', 6, 'h.glyphs'],
    ['strokes', 7, 'h.strokes'],
    ['images', 8, 'h.images'],
    ['clips', 9, 'h.clips'],
    ['textBytes', 10, 'h.text_bytes'],
    ['controls', 11, 'h.controls'],
    ['nameBytes', 12, 'h.name_bytes'],
    ['surfaces', 13, 'h.surfaces'],
    ['focus', 14, '(h.focus & 0xFFFF_FFFF) as u32'],
    ['deadlineNs', 16, '(deadline_ns & 0xFFFF_FFFF) as u32'],
    ['selectionAnchor', 18, 'h.selection_anchor'],
    ['selectionCaret', 19, 'h.selection_caret'],
    ['glassLayers', 20, 'h.glass_layers'],
    ['glyphLayers', 21, 'h.glyph_layers'],
    ['focusRev', 22, '(h.focus_rev & 0xFFFF_FFFF) as u32'],
    ['focusValueAt', 24, 'fv_at'],
    ['focusValueLen', 25, 'fv_len'],
  ]
  for (const [k, word, expr] of expectedWords) {
    assert.equal(abi.HEADER[k], word * 4, `HEADER.${k} byte offset drift`)
    assert.equal(slots.get(word), expr, `writeHeader word ${word} (${k}) drift`)
  }
  assert.equal(slots.get(15), '((h.focus >> 32) & 0xFFFF_FFFF) as u32')
  assert.equal(slots.get(17), '((deadline_ns >> 32) & 0xFFFF_FFFF) as u32')
  assert.equal(slots.get(23), '((h.focus_rev >> 32) & 0xFFFF_FFFF) as u32')

  // 8. Validate GPU instance flags, stroke flags, faces, clip sentinel in `gpu/abi.cp` + `clipIndex.cp`
  const gpuConsts = parseCpConsts(`${gpuAbi}\n${clipIndex}`)
  for (const [k, c] of [
    ['rect', 'QUAD_RECT'], ['vibrancy', 'QUAD_VIBRANCY'], ['glass', 'QUAD_GLASS'],
    ['glassPill', 'QUAD_GLASS_PILL'], ['glow', 'QUAD_GLOW'], ['gradient', 'QUAD_GRADIENT'],
  ]) assert.equal(abi.QUAD_KIND[k], gpuConsts.get(c), `${c} drift`)
  assert.equal(abi.QUAD_OVERLAY, gpuConsts.get('QUAD_OVERLAY'))
  assert.equal(abi.QUAD_FROST, gpuConsts.get('QUAD_FROST'))
  assert.equal(abi.QUAD_CLIP_INDEX, gpuConsts.get('QUAD_CLIP_INDEX'))
  assert.equal(abi.QUAD_FIELD_MARK, gpuConsts.get('QUAD_FIELD_MARK'))
  assert.equal(abi.QUAD_OVERLAY_BAND_SHIFT, gpuConsts.get('QUAD_OVERLAY_BAND_SHIFT'))
  assert.equal(abi.QUAD_OVERLAY_BAND_MASK, gpuConsts.get('QUAD_OVERLAY_BAND_MASK'))
  assert.equal(gpuConsts.get('IMAGE_OVERLAY_BAND_SHIFT'), abi.QUAD_OVERLAY_BAND_SHIFT)
  assert.equal(gpuConsts.get('IMAGE_OVERLAY_BAND_MASK'), abi.QUAD_OVERLAY_BAND_MASK)
  assert.equal(gpuConsts.get('STROKE_OVERLAY'), abi.QUAD_OVERLAY)
  for (const [k, c] of [
    ['line', 'STROKE_LINE'], ['bezier', 'STROKE_BEZIER'], ['arc', 'STROKE_ARC'],
  ]) assert.equal(abi.STROKE_KIND[k], gpuConsts.get(c), `${c} drift`)
  assert.equal(abi.CAP_ROUND, gpuConsts.get('CAP_ROUND'))
  assert.equal(abi.CAP_DASH, gpuConsts.get('CAP_DASH'))
  assert.equal(gpuConsts.get('STROKE_BAND_SHIFT'), abi.QUAD_OVERLAY_BAND_SHIFT)
  assert.equal(gpuConsts.get('STROKE_BAND_MASK'), abi.QUAD_OVERLAY_BAND_MASK)
  assert.equal(abi.RUN_BANDED, gpuConsts.get('RUN_BANDED'))
  assert.equal(abi.RUN_CLIP_INDEX, gpuConsts.get('RUN_CLIP_INDEX'))
  assert.equal(abi.RUN_OVERLAY, gpuConsts.get('RUN_OVERLAY'))
  assert.equal(abi.NO_CLIP, gpuConsts.get('NO_CLIP'))
  assert.equal(abi.ICON_CLIP_INDEX, gpuConsts.get('ICON_CLIP_INDEX'))
  assert.equal(abi.ICON_OVERLAY, gpuConsts.get('ICON_OVERLAY'))
  assert.equal(abi.IMAGE_CLIP_INDEX, gpuConsts.get('IMAGE_CLIP_INDEX'))
  for (const [k, c] of [
    ['regular', 'FACE_REGULAR'], ['medium', 'FACE_MEDIUM'], ['semibold', 'FACE_SEMIBOLD'],
    ['bold', 'FACE_BOLD'], ['mono', 'FACE_MONO'], ['light', 'FACE_LIGHT'],
    ['tabularMono', 'FACE_TABULAR_MONO'], ['user', 'FACE_USER'],
  ]) assert.equal(abi.FACE[k], gpuConsts.get(c), `${c} drift`)

  // 9. Validate A11y flags and 14 semantic Role codes in `a11y.cp`
  const a11yConsts = parseCpConsts(a11y)
  for (const [k, c] of [
    ['checked', 'CHECKED'], ['expanded', 'EXPANDED'], ['selected', 'SELECTED'],
    ['disabled', 'DISABLED'], ['selectable', 'SELECTABLE'], ['readOnly', 'READ_ONLY'],
  ]) {
    const v = a11yConsts.get(c)
    assert.equal(abi.A11Y_FLAG[k], v, `${c} drift`)
    assert.equal(abi.CTRL_OVERLAY & v, 0, `CTRL_OVERLAY collides with a11y.${c}`)
  }
  const roleBlock = a11y.match(/pub enum Role\s*:\s*u8\s*\{([\s\S]*?)\n\n/)
  assert.ok(roleBlock, 'Could not find pub enum Role in a11y.cp')
  const roleMap = new Map()
  for (const m of roleBlock[1].matchAll(/(\w+)\s*=\s*(\d+)/g)) {
    roleMap.set(m[1], Number(m[2]))
  }
  for (const [k, v] of [
    ['group', 'Group'], ['grid', 'Grid'], ['scrollView', 'ScrollView'], ['list', 'List'],
    ['listItem', 'ListItem'], ['heading', 'Heading'], ['label', 'Label'], ['button', 'Button'],
    ['textField', 'TextField'], ['switch', 'Switch'], ['dialog', 'Dialog'], ['embed', 'Embed'],
    ['radioButton', 'RadioButton'], ['image', 'Image'],
  ]) assert.equal(abi.ROLE[k], roleMap.get(v), `Role.${v} drift`)

  // 10. Validate HostEvent wire codes in `window/coreEvents.cp`
  const evConsts = parseCpConsts(coreEvents)
  for (const [k, c] of [
    ['tick', 'EV_TICK'], ['resize', 'EV_RESIZE'], ['move', 'EV_MOVE'], ['down', 'EV_DOWN'],
    ['up', 'EV_UP'], ['scroll', 'EV_SCROLL'], ['key', 'EV_KEY'], ['text', 'EV_TEXT'],
    ['menu', 'EV_MENU'], ['quit', 'EV_QUIT'], ['hotkey', 'EV_HOTKEY'], ['blur', 'EV_BLUR'],
    ['focus', 'EV_FOCUS'], ['mods', 'EV_MODS'], ['preedit', 'EV_PREEDIT'],
    ['commit', 'EV_COMMIT'], ['a11yAction', 'EV_A11Y_ACTION'],
  ]) assert.equal(abi.EV[k], evConsts.get(c), `${c} drift`)
  for (const [k, c] of [
    ['press', 'A11Y_ACT_PRESS'], ['focus', 'A11Y_ACT_FOCUS'], ['voice', 'A11Y_ACT_VOICE'],
  ]) assert.equal(abi.A11Y_ACT[k], evConsts.get(c), `${c} drift`)

  // 11. Verify decodeWakeup collapses flags into a single legal state (Quit > Now > At > Idle)
  assert.deepEqual(abi.decodeWakeup(0, 0n), { kind: 'idle' })
  assert.deepEqual(abi.decodeWakeup(abi.FLAG_RING, 123n), { kind: 'idle' })
  assert.deepEqual(abi.decodeWakeup(abi.FLAG_BUSY | abi.FLAG_HAS_DEADLINE, 5_000_000n), { kind: 'at', deadline: 5 })
  assert.deepEqual(abi.decodeWakeup(abi.FLAG_BUSY | abi.FLAG_ANIMATING, 5_000_000n), { kind: 'now' })
  assert.deepEqual(abi.decodeWakeup(abi.FLAG_ANIMATING | abi.FLAG_HAS_DEADLINE, 5_000_000n), { kind: 'now' })
  assert.deepEqual(abi.decodeWakeup(abi.FLAG_QUIT | abi.FLAG_ANIMATING | abi.FLAG_HAS_DEADLINE, 5_000_000n), { kind: 'idle' })
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  await assertAbiSync()
  console.log('abi_check: ok (0 ABI drift between surface.cp and abi.js)')
}
