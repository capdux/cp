// Type definitions for CP

import { ELEMENT_NODE, TEXT_NODE, DOCUMENT_NODE, WINDOW_NODE, CAN_USE_DOM, DomRect, KvEntry, DomEventFn, DomEventListener, DomNode, isDocument, isWindow, isInput, isVisible, ownerDocument, ownerWindow, activeElement } from "./dom.cp";
import { camelize, camelizeStyleName, hyphenate, hyphenateStyleName, isTransform, getStyle, setStyle, getComputedStyle, parsePx } from "./style.cp";
import { hasClass, addClass, removeClass, toggleClass, getAttribute, setAttribute, getText, setText, clear, remove, prepend, insertAfter } from "./classes_attrs.cp";
import { matches, contains, closest, querySelectorAll, childNodes, childElements, parents, siblings, nextUntil } from "./traversal.cp";
import { offset, width, height, offsetParent, position, scrollTop, setScrollTop, scrollLeft, setScrollLeft, scrollParent, scrollTo, scrollbarSize } from "./geometry.cp";
import { addEventListener, removeEventListener, triggerEvent, AnimationFrameEntry, AnimationFrameQueue, parseDurationMs, AnimateProp, animate, resetTransition } from "./events_anim.cp";
