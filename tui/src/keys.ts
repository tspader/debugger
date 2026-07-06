import type { KeyEvent } from "@opentui/core"
import { Key } from "./ffi"

const SPECIAL: Record<string, number> = {
  escape: Key.Escape,
  return: Key.Enter,
  enter: Key.Enter,
  linefeed: Key.Enter,
  backspace: Key.Backspace,
  up: Key.Up,
  down: Key.Down,
  tab: Key.Tab,
  space: 0x20,
}

// KeyEvent -> in_key_t fields, mirroring app_key_from_sdl in src/main.c.
export function translateKey(ev: KeyEvent): { code: number; ctrl: boolean; alt: boolean } | null {
  if (ev.eventType === "release") return null

  const ctrl = !!ev.ctrl
  // Legacy input reports alt as meta (ESC prefix); kitty reports super/meta
  // distinctly, and those should not act as alt.
  const alt = !!ev.option || (ev.source !== "kitty" && !!ev.meta)

  const special = SPECIAL[ev.name]
  if (special !== undefined) return { code: special, ctrl, alt }

  let ch: string | undefined
  const seq = ev.sequence
  if (!ctrl && !alt && seq && seq.length === 1 && seq >= " " && seq <= "~") {
    ch = seq
  } else if (ev.name.length === 1 && ev.name >= " " && ev.name <= "~") {
    ch = ev.shift ? ev.name.toUpperCase() : ev.name
  }
  if (!ch) return null
  return { code: ch.charCodeAt(0), ctrl, alt }
}
