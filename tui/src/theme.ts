import { RGBA } from "@opentui/core"
import { SyntaxStyle } from "@opentui/core"

export const theme = {
  bg: {
    app: "#0a0a0a",
    panel: "#141414",
    element: "#232323",
  },
  fg: {
    strong: "#eeeeee",
    primary: "#c8c8c8",
    muted: "#808080",
    code: "#d4d4d4",
  },
  accent: "#63a088",
  danger: "#e06c75",
  success: "#7fd88f",
  bar: "#2e2e2e",
  current: {
    arrow: "#e5c07b",
    line: RGBA.fromInts(229, 192, 123, 20),
  },
  cursorLine: RGBA.fromInts(255, 255, 255, 14),
  selected: {
    bg: "#63a088",
    fg: "#0a0a0a",
  },
  backdrop: RGBA.fromInts(0, 0, 0, 150),
}

// Mirrors ui_token_colors in src/ui.c, keyed by tree-sitter capture base
// names (SyntaxStyle falls back from "keyword.repeat" to "keyword").
export const syntaxStyle = SyntaxStyle.fromStyles({
  default: { fg: RGBA.fromHex("#d4d4d4") },
  variable: { fg: RGBA.fromHex("#d4d4d4") },
  punctuation: { fg: RGBA.fromHex("#d4d4d4") },
  operator: { fg: RGBA.fromHex("#d4d4d4") },
  property: { fg: RGBA.fromHex("#d4d4d4") },
  keyword: { fg: RGBA.fromHex("#569cd6") },
  boolean: { fg: RGBA.fromHex("#569cd6") },
  type: { fg: RGBA.fromHex("#4ec9b0") },
  module: { fg: RGBA.fromHex("#4ec9b0") },
  function: { fg: RGBA.fromHex("#dcdcaa") },
  string: { fg: RGBA.fromHex("#ce9178") },
  character: { fg: RGBA.fromHex("#ce9178") },
  number: { fg: RGBA.fromHex("#b5cea8") },
  comment: { fg: RGBA.fromHex("#6a9955"), italic: true },
  "keyword.directive": { fg: RGBA.fromHex("#c586c0") },
  "keyword.import": { fg: RGBA.fromHex("#c586c0") },
  constant: { fg: RGBA.fromHex("#4fc1ff") },
  label: { fg: RGBA.fromHex("#4fc1ff") },
})

export const searchStyle = { bg: RGBA.fromInts(99, 160, 136, 80) }
