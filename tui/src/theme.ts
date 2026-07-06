import { RGBA } from "@opentui/core"
import { SyntaxStyle } from "@opentui/core"

// Mirrors ui_theme in src/ui.c.
export const theme = {
  bg: {
    app: "#1e1e1e",
    panel: "#252526",
    header: "#2d2d30",
  },
  border: {
    strong: "#3f3f46",
    subtle: "#2d2d30",
  },
  fg: {
    strong: "#ffffff",
    primary: "#cccccc",
    muted: "#858585",
    code: "#d4d4d4",
  },
  danger: "#e51400",
  accent: "#007acc",
  current: {
    arrow: "#ffcc00",
    line: RGBA.fromInts(255, 235, 120, 24),
  },
  cursorLine: RGBA.fromInts(255, 255, 255, 16),
  pickSelected: RGBA.fromInts(0, 122, 204, 70),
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
  comment: { fg: RGBA.fromHex("#6a9955") },
  "keyword.directive": { fg: RGBA.fromHex("#c586c0") },
  "keyword.import": { fg: RGBA.fromHex("#c586c0") },
  constant: { fg: RGBA.fromHex("#4fc1ff") },
  label: { fg: RGBA.fromHex("#4fc1ff") },
})
